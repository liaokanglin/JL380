/**
 * @file lv_ffmpeg_player.c
 * @brief lv_ffmpeg 兼容播放器实现（ANI / MP4，LVGL v9）。
 *
 * LV_USE_FFMPEG_PLAYER=1、LV_USE_FFMPEG=0 时提供与 lv_ffmpeg.c 同名的
 * 函数和 lv_ffmpeg_player_class。底层走 ANI/MP4 的 callback sink 输出
 * NV12，lv_image_dsc_t 直接给 jlgpu 采样（零拷贝）。
 *
 * START 从头播放；STOP 暂停并保留最后画面；PAUSE/RESUME 原地冻结/继续；
 * auto_restart 为 true 循环，否则播完发 LV_EVENT_READY。
 */
#include "app_config.h"
#include "system/includes.h"

#if (defined CONFIG_LVGL_UI_ENABLE && CONFIG_LVGL_UI_ENABLE)

#include "lvgl.h"
#include "ani_player.h"
#include "ani_demux.h"
#include "mp4_player.h"
#include "mp4_demux.h"

#define LOG_TAG_CONST       VIDEO_ANI
#define LOG_TAG             "[LV-FFMPEG]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DEBUG_ENABLE
#include "debug.h"

#if LV_USE_FFMPEG_PLAYER

#if LV_USE_FFMPEG
#error "LV_USE_FFMPEG and LV_USE_FFMPEG_PLAYER are mutually exclusive"
#endif

/* 轮询周期 (ms) */
#ifndef LV_FFMPEG_PLAYER_POLL_MS
#define LV_FFMPEG_PLAYER_POLL_MS       10
#endif
/* NV12 ring 深度 */
#ifndef LV_FFMPEG_PLAYER_BUF_NUM
#define LV_FFMPEG_PLAYER_BUF_NUM       ANI_SINK_CB_BUF_NUM
#endif
/* MP4 音轨开关：0 = 只播视频；1 = 同时播 AAC/MP3 */
#ifndef LV_FFMPEG_PLAYER_MP4_AUDIO
#define LV_FFMPEG_PLAYER_MP4_AUDIO     1
#endif

/* 反初始化时先排空 LIST==2 的异步 GPU 渲染，再释放 sink 的 NV12 缓冲。 */
extern void lv_jlgpu_run_disp_drain(void);

enum lv_ffmpeg_backend {
    LV_FFMPEG_BACKEND_NONE = 0,
    LV_FFMPEG_BACKEND_ANI,
    LV_FFMPEG_BACKEND_MP4,
};

struct _lv_ffmpeg_player_t {
    lv_image_t img;
    lv_timer_t *poll;
    lv_image_dsc_t dsc;
    lv_yuv_buf_t yuv;
    char *path;
    u8 auto_restart;
    u8 backend;         /* enum lv_ffmpeg_backend，当前会话后端 */
    u8 opened;          /* open 成功，sink 缓冲有效 */
    u8 ever_started;    /* 至少 START 过一次，之后的 START 重新 open 从头播 */
    u8 started;         /* 播放任务在跑（暂停也算） */
    u8 paused;
    u16 img_w;
    u16 img_h;
    u32 applied_seq;
    u32 applied_frames;
    /* 解码任务写、LVGL 线程读，用 seq 做无锁快照 */
    const u8 *volatile pub_y;
    const u8 *volatile pub_uv;
    u32 volatile pub_w;
    u32 volatile pub_h;
    u32 volatile pub_seq;
};

static void lv_ffmpeg_player_constructor(const lv_obj_class_t *class_p, lv_obj_t *obj);
static void lv_ffmpeg_player_destructor(const lv_obj_class_t *class_p, lv_obj_t *obj);

const lv_obj_class_t lv_ffmpeg_player_class = {
    .constructor_cb = lv_ffmpeg_player_constructor,
    .destructor_cb = lv_ffmpeg_player_destructor,
    .instance_size = sizeof(lv_ffmpeg_player_t),
    .base_class = &lv_image_class,
    .name = "lv_ffmpeg_player",
};

/* ------------------------------------------------------------------ */
/* 帧回调 -> LVGL                                                       */
/* ------------------------------------------------------------------ */

/* 帧回调（解码任务上下文）：只记录快照，不调用 LVGL。 */
static void player_frame_cb(void *user, const struct ani_sink_frame *f)
{
    lv_ffmpeg_player_t *p = (lv_ffmpeg_player_t *)user;

    p->pub_y = f->y;
    p->pub_uv = f->uv;
    p->pub_w = f->width;
    p->pub_h = f->height;
    __sync_synchronize();
    p->pub_seq = f->seq;        /* 最后写 seq，读侧据此判断快照完整 */
}

/* LVGL 线程：把最新一帧交给 lv_image / jlgpu。 */
static void player_apply_frame(lv_ffmpeg_player_t *p, const u8 *y, const u8 *uv,
                               u32 w, u32 h)
{
    p->yuv.semi_planar.y.buf = (void *)y;
    p->yuv.semi_planar.y.stride = w;
    p->yuv.semi_planar.uv.buf = (void *)uv;
    p->yuv.semi_planar.uv.stride = w;

    if (p->img_w != w || p->img_h != h || lv_image_get_src(&p->img.obj) == NULL) {
        p->img_w = (u16)w;
        p->img_h = (u16)h;

        lv_memzero(&p->dsc, sizeof(p->dsc));
        p->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
        p->dsc.header.cf = LV_COLOR_FORMAT_NV12;
        /* 这个 LVGL fork 用 USER1 表示 data 指向 lv_yuv_buf_t，Y/UV 分开给 */
        p->dsc.header.flags = LV_IMAGE_FLAGS_USER1;
        p->dsc.header.w = w;
        p->dsc.header.h = h;
        p->dsc.header.stride = w;
        p->dsc.data_size = w * h * 3u / 2u;
        p->dsc.data = (const uint8_t *)&p->yuv;

        lv_image_set_src(&p->img.obj, &p->dsc);
        /* 控件尺寸变化时按比例拉伸 */
        lv_image_set_inner_align(&p->img.obj, LV_IMAGE_ALIGN_STRETCH);

        /* 默认跟视频尺寸；调用方显式设过大小则保留 */
        if (lv_obj_get_width(&p->img.obj) == 0 || lv_obj_get_height(&p->img.obj) == 0) {
            lv_obj_set_size(&p->img.obj, w, h);
        }
    }

    lv_image_cache_drop(lv_image_get_src(&p->img.obj));
    lv_obj_invalidate(&p->img.obj);
}

/* 取一帧已发布的快照并应用；返回 1 表示应用了新帧。 */
static int player_apply_pending(lv_ffmpeg_player_t *p)
{
    const u8 *y;
    const u8 *uv;
    u32 w;
    u32 h;
    u32 s1;

    s1 = p->pub_seq;
    if (s1 == 0 || s1 == p->applied_seq) {
        return 0;
    }
    __sync_synchronize();
    y = p->pub_y;
    uv = p->pub_uv;
    w = p->pub_w;
    h = p->pub_h;
    __sync_synchronize();
    if (p->pub_seq != s1) {
        return 0;       /* 写侧又更新了，下个 tick 再取 */
    }

    player_apply_frame(p, y, uv, w, h);
    p->applied_seq = s1;
    return 1;
}

/* ------------------------------------------------------------------ */
/* 后端识别 / 分发（ANI 或 MP4）                                          */
/* ------------------------------------------------------------------ */

static int player_path_ext_is(const char *path, const char *ext)
{
    const char *dot = strrchr(path, '.');

    if (dot == NULL) {
        return 0;
    }
    while (*dot && *ext) {
        char a = *dot;
        char b = *ext;

        if (a >= 'A' && a <= 'Z') {
            a = (char)(a - 'A' + 'a');
        }
        if (b >= 'A' && b <= 'Z') {
            b = (char)(b - 'A' + 'a');
        }
        if (a != b) {
            return 0;
        }
        dot++;
        ext++;
    }
    return *dot == '\0' && *ext == '\0';
}

static int player_sniff_backend(const char *path)
{
    FILE *fp;
    u8 hdr[12];
    u8 inv[4];
    int n;
    int i;

    fp = fopen(path, "r");
    if (fp == NULL) {
        return LV_FFMPEG_BACKEND_NONE;
    }
    n = (int)fread(hdr, 1, sizeof(hdr), fp);
    fclose(fp);
    if (n < 4) {
        return LV_FFMPEG_BACKEND_NONE;
    }

    /* ANI0/ANI1/ANI2；兼容整文件取反的素材（ANI_DEMUX_INVERT 默认 ALL） */
    if (memcmp(hdr, "ANI", 3) == 0 && hdr[3] >= '0' && hdr[3] <= '2') {
        return LV_FFMPEG_BACKEND_ANI;
    }
    for (i = 0; i < 4; i++) {
        inv[i] = (u8)~hdr[i];
    }
    if (memcmp(inv, "ANI", 3) == 0 && inv[3] >= '0' && inv[3] <= '2') {
        return LV_FFMPEG_BACKEND_ANI;
    }
    /* ISO BMFF: [size][ftyp] */
    if (n >= 8 && memcmp(hdr + 4, "ftyp", 4) == 0) {
        return LV_FFMPEG_BACKEND_MP4;
    }
    return LV_FFMPEG_BACKEND_NONE;
}

static int player_detect_backend(const char *path)
{
    int be;

    if (path == NULL) {
        return LV_FFMPEG_BACKEND_NONE;
    }
    if (player_path_ext_is(path, ".mp4")) {
        return LV_FFMPEG_BACKEND_MP4;
    }
    if (player_path_ext_is(path, ".ani")) {
        return LV_FFMPEG_BACKEND_ANI;
    }
    be = player_sniff_backend(path);
    if (be != LV_FFMPEG_BACKEND_NONE) {
        return be;
    }
    return LV_FFMPEG_BACKEND_ANI;      /* 无法判断时保持旧行为 */
}

static int player_backend_start(const lv_ffmpeg_player_t *p)
{
    return (p->backend == LV_FFMPEG_BACKEND_MP4) ? mp4_player_start()
           : ani_player_start();
}

static int player_backend_pause(const lv_ffmpeg_player_t *p)
{
    return (p->backend == LV_FFMPEG_BACKEND_MP4) ? mp4_player_pause()
           : ani_player_pause();
}

static int player_backend_resume(const lv_ffmpeg_player_t *p)
{
    return (p->backend == LV_FFMPEG_BACKEND_MP4) ? mp4_player_resume()
           : ani_player_resume();
}

static int player_backend_close(const lv_ffmpeg_player_t *p)
{
    return (p->backend == LV_FFMPEG_BACKEND_MP4) ? mp4_player_close()
           : ani_player_close();
}

static int player_backend_running(const lv_ffmpeg_player_t *p)
{
    return (p->backend == LV_FFMPEG_BACKEND_MP4) ? mp4_player_is_running()
           : ani_player_is_running();
}

/* ------------------------------------------------------------------ */
/* 会话管理                                                             */
/* ------------------------------------------------------------------ */

static void player_session_close(lv_ffmpeg_player_t *p)
{
    if (!p->opened) {
        return;
    }

    /* 先摘掉图像引用并排空 GPU，再释放 sink 缓冲 */
    lv_image_set_src(&p->img.obj, NULL);
    p->img_w = 0;
    p->img_h = 0;
    lv_jlgpu_run_disp_drain();

    player_backend_close(p);

    p->opened = 0;
    p->started = 0;
    p->paused = 0;
    p->applied_seq = 0;
    p->pub_seq = 0;
}

static int player_session_open(lv_ffmpeg_player_t *p)
{
    int ret;
    int be;

    if (p->path == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }

    be = player_detect_backend(p->path);
    p->backend = (u8)be;
    p->applied_seq = 0;
    p->pub_seq = 0;

    if (be == LV_FFMPEG_BACKEND_MP4) {
        struct mp4_player_cfg cfg;

        memset(&cfg, 0, sizeof(cfg));
        cfg.path = p->path;
        /* 循环由适配层在 EOF 处理 */
        cfg.repeat = 0;
        cfg.audio = LV_FFMPEG_PLAYER_MP4_AUDIO ? 1 : 0;
        cfg.audio_defer = 1;        /* 音频等 START 再起 */
        cfg.defer_first_frame = 0;  /* open 内预解首帧 */
        cfg.frame_cb = player_frame_cb;
        cfg.frame_user = p;
        cfg.frame_buf_num = LV_FFMPEG_PLAYER_BUF_NUM;
        ret = mp4_player_open(&cfg);
    } else {
        struct ani_player_cfg cfg;

        memset(&cfg, 0, sizeof(cfg));
        cfg.path = p->path;
        cfg.repeat = 0;
        cfg.sink.mode = ANI_SINK_MODE_CALLBACK;
        cfg.sink.frame_cb = player_frame_cb;
        cfg.sink.user = p;
        cfg.sink.buf_num = LV_FFMPEG_PLAYER_BUF_NUM;
        ret = ani_player_open(&cfg);
    }

    if (ret != 0) {
        log_error("open %s failed (%d %s)", p->path, ret,
                  video_player_err_str(ret));
        return ret;
    }
    p->opened = 1;
    log_info("open %s [%s] (auto_restart=%u)", p->path,
             (be == LV_FFMPEG_BACKEND_MP4) ? "mp4" : "ani", p->auto_restart);
    return 0;
}

static void player_start(lv_ffmpeg_player_t *p)
{
    int ret;

    if (p->path == NULL) {
        return;
    }

    /* START 语义 = 从头播；已经播过/停过就先重开会话 */
    if (!p->opened || p->ever_started) {
        player_session_close(p);
        if (player_session_open(p) != 0) {
            return;
        }
    }
    player_apply_pending(p);    /* open 内已预解码首帧 */

    ret = player_backend_start(p);
    if (ret != 0) {
        log_error("start failed (%d %s)", ret, video_player_err_str(ret));
        return;
    }
    p->started = 1;
    p->ever_started = 1;
    p->paused = 0;
    lv_timer_resume(p->poll);
    log_info("start");
}

static void player_stop(lv_ffmpeg_player_t *p)
{
    if (p->started) {
        player_backend_pause(p);
        p->started = 0;
    }
    p->paused = 0;
    if (p->poll) {
        lv_timer_pause(p->poll);
    }
    log_info("stop");
}

/* ------------------------------------------------------------------ */
/* LVGL timer / object                                                  */
/* ------------------------------------------------------------------ */

static void player_poll_cb(lv_timer_t *timer)
{
    lv_ffmpeg_player_t *p = (lv_ffmpeg_player_t *)lv_timer_get_user_data(timer);

    if (p == NULL || !p->opened) {
        return;
    }

    if (player_apply_pending(p)) {
        if (p->applied_frames++ == 0) {
            log_info("first frame %ux%u", p->img_w, p->img_h);
        }
    }

    if (p->started && !p->paused && !player_backend_running(p)) {
        p->started = 0;
        if (p->auto_restart) {
            log_info("end of stream -> auto_restart");
            player_start(p);
        } else {
            lv_timer_pause(timer);
            log_info("playback finished -> LV_EVENT_READY");
            lv_obj_send_event(&p->img.obj, LV_EVENT_READY, NULL);
        }
    }
}

static void lv_ffmpeg_player_constructor(const lv_obj_class_t *class_p, lv_obj_t *obj)
{
    lv_ffmpeg_player_t *p = (lv_ffmpeg_player_t *)obj;

    LV_UNUSED(class_p);

    p->path = NULL;
    p->auto_restart = 0;
    p->backend = LV_FFMPEG_BACKEND_NONE;
    p->opened = 0;
    p->ever_started = 0;
    p->started = 0;
    p->paused = 0;
    p->img_w = 0;
    p->img_h = 0;
    p->applied_seq = 0;
    p->applied_frames = 0;
    p->pub_y = NULL;
    p->pub_uv = NULL;
    p->pub_w = 0;
    p->pub_h = 0;
    p->pub_seq = 0;

    p->poll = lv_timer_create(player_poll_cb, LV_FFMPEG_PLAYER_POLL_MS, p);
    if (p->poll) {
        lv_timer_pause(p->poll);
    }
}

static void lv_ffmpeg_player_destructor(const lv_obj_class_t *class_p, lv_obj_t *obj)
{
    lv_ffmpeg_player_t *p = (lv_ffmpeg_player_t *)obj;

    LV_UNUSED(class_p);

    if (p->poll) {
        lv_timer_delete(p->poll);
        p->poll = NULL;
    }
    player_session_close(p);

    if (p->path) {
        lv_free(p->path);
        p->path = NULL;
    }
}

/* ------------------------------------------------------------------ */
/* 与 lv_ffmpeg.c 同名的公开接口                                          */
/* ------------------------------------------------------------------ */

void lv_ffmpeg_init(void)
{
    /* 只做播放器时无需注册 image decoder；保留空实现以兼容上层调用。 */
    log_info("ANI backend for lv_ffmpeg");
}

void lv_ffmpeg_deinit(void)
{
}

int lv_ffmpeg_get_frame_num(const char *path)
{
    int be;

    if (path == NULL) {
        return -1;
    }
    be = player_detect_backend(path);

    if (be == LV_FFMPEG_BACKEND_MP4) {
        struct mp4_demux *demux;
        struct mp4_demux_info info;
        int err = 0;

        demux = mp4_demux_open(path, &err);
        if (demux == NULL) {
            return -1;
        }
        mp4_demux_get_info(demux, &info);
        mp4_demux_close(demux);
        return (int)info.video_samples;
    }

    {
        struct ani_demux demux;
        struct ani_demux_info info;

        if (ani_demux_open(&demux, path) != 0) {
            return -1;
        }
        ani_demux_get_info(&demux, &info);
        ani_demux_close(&demux);

        /* ANI0 是索引项数（可能包含 SPS/PPS 单元）；ANI1/ANI2 未知，返回 0 */
        return (int)info.frame_cnt;
    }
}

lv_obj_t *lv_ffmpeg_player_create(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_class_create_obj(&lv_ffmpeg_player_class, parent);

    lv_obj_class_init_obj(obj);
    return obj;
}

lv_result_t lv_ffmpeg_player_set_src(lv_obj_t *obj, const char *path)
{
    lv_ffmpeg_player_t *p;
    char *dup;

    if (obj == NULL || path == NULL ||
        !lv_obj_check_type(obj, &lv_ffmpeg_player_class)) {
        return LV_RESULT_INVALID;
    }
    p = (lv_ffmpeg_player_t *)obj;

    player_session_close(p);
    if (p->path) {
        lv_free(p->path);
        p->path = NULL;
    }

    dup = lv_strdup(path);
    if (dup == NULL) {
        return LV_RESULT_INVALID;
    }
    p->path = dup;
    p->ever_started = 0;
    p->applied_frames = 0;

    if (player_session_open(p) != 0) {
        lv_free(p->path);
        p->path = NULL;
        return LV_RESULT_INVALID;
    }

    /* 首帧已在 open 内解出：立即显示并确定图像尺寸 */
    player_apply_pending(p);
    return LV_RESULT_OK;
}

void lv_ffmpeg_player_set_cmd(lv_obj_t *obj, lv_ffmpeg_player_cmd_t cmd)
{
    lv_ffmpeg_player_t *p;
    static const char *const cmd_name[] = { "START", "STOP", "PAUSE", "RESUME" };

    if (obj == NULL || !lv_obj_check_type(obj, &lv_ffmpeg_player_class)) {
        return;
    }
    p = (lv_ffmpeg_player_t *)obj;

    log_info("cmd %s (opened=%u started=%u paused=%u)",
             (cmd < LV_FFMPEG_PLAYER_CMD_LAST) ? cmd_name[cmd] : "?",
             p->opened, p->started, p->paused);

    switch (cmd) {
    case LV_FFMPEG_PLAYER_CMD_START:
        player_start(p);
        break;
    case LV_FFMPEG_PLAYER_CMD_STOP:
        player_stop(p);
        break;
    case LV_FFMPEG_PLAYER_CMD_PAUSE:
        if (p->started && !p->paused) {
            player_backend_pause(p);
            p->paused = 1;
            if (p->poll) {
                lv_timer_pause(p->poll);
            }
            log_info("pause ok");
        } else {
            log_info("pause ignored: not playing or already paused");
        }
        break;
    case LV_FFMPEG_PLAYER_CMD_RESUME:
        if (p->started && p->paused) {
            player_backend_resume(p);
            p->paused = 0;
            if (p->poll) {
                lv_timer_resume(p->poll);
            }
            log_info("resume ok");
        } else {
            log_info("resume ignored: not paused");
        }
        break;
    default:
        log_error("bad cmd %d", cmd);
        break;
    }
}

void lv_ffmpeg_player_set_auto_restart(lv_obj_t *obj, bool en)
{
    lv_ffmpeg_player_t *p;

    if (obj == NULL || !lv_obj_check_type(obj, &lv_ffmpeg_player_class)) {
        return;
    }
    p = (lv_ffmpeg_player_t *)obj;
    p->auto_restart = en ? 1 : 0;
    log_info("auto_restart=%u", p->auto_restart);
}

void lv_ffmpeg_player_set_decoder(lv_obj_t *obj, const char *decoder_name)
{
    LV_UNUSED(obj);
    log_info("decoder '%s' ignored: ANI uses the built-in TinyH264",
             decoder_name ? decoder_name : "-");
}

#endif /* LV_USE_FFMPEG_PLAYER */

#endif /* CONFIG_LVGL_UI_ENABLE */
