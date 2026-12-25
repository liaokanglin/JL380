/**
 * @file ani_player.c
 * @brief ANI playback loop: demux units -> TinyH264 -> display sink, paced by
 *        the SPS VUI rate; ANI1 feeds the whole Annex-B payload as one unit.
 */
#include "ani_player.h"
#include "ani_demux.h"
#include "ani_mem.h"
#include "video_1_decode_api.h"
#include "os/os_api.h"
#include "system/task.h"
#include "asm/wdt.h"
#include "asm/psram_api.h"

#define LOG_TAG_CONST       VIDEO_ANI
#define LOG_TAG             "[ANI]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

#define ANI_TASK_NAME           "ani_player"
/* 优先级 / 内核绑定 / 栈大小在 task_info_table 注册 (apps/watch/app_main.c) */
/* os_time_dly() unit is 10 ms. */
#define ANI_TICK_MS             10u
#define ANI_MS_TO_TICKS(ms)     (((ms) + ANI_TICK_MS - 1) / ANI_TICK_MS)

/* Fallback frame duration when the stream carries no usable VUI timing. */
#define ANI_FRAME_MS_DEFAULT    40u
#define ANI_FRAME_MS_MIN        5u
#define ANI_FRAME_MS_MAX        200u

/* Nothing consumed from the current buffer after this many calls == stall. */
#define ANI_DEC_ZERO_LIMIT      4u
/* Consecutive decode/demux errors without a picture before playback aborts. */
#define ANI_STEP_ERR_LIMIT      30u
/* Statistics line interval, in pushed pictures. */
#define ANI_LOG_FRAME_STEP      30u
/* 统计分类开关：默认只输出整体解码信息，按需打开细分项。 */
#ifndef ANI_STAT_DEMUX
#define ANI_STAT_DEMUX          0       /* 容器读取耗时 */
#endif
#ifndef ANI_STAT_SINK
#define ANI_STAT_SINK           0       /* 上屏耗时（含 blit 细分） */
#endif
#ifndef ANI_STAT_FPS
#define ANI_STAT_FPS            0       /* 实测帧率 */
#endif
/* Pause polling interval. */
#define ANI_PAUSE_TICKS         2u

struct ani_player_ctx {
    struct ani_demux demux;
    struct ani_sink sink;
    void *dec;

    volatile u8 exit_flag;
    volatile u8 paused;
    u8 running;
    u8 opened;

    int repeat;
    u32 frame_ms;

    u8 *cur_buf;        /* container unit (ANI0/2) or whole stream (ANI1) */
    u32 cur_len;
    u32 cur_off;

    u32 zero_read;      /* consecutive no-progress decode calls */
    u32 err_run;        /* consecutive errors without a pushed picture */
    u32 frames;
    u32 errors;
    u32 eof_frames;     /* frames at the previous rewind (loop-progress guard) */

    /* Per-module timing of the current step, sampled with jiffies_usec(). */
    u32 last_dec_us;    /* video_1_decode()/get_picture() time in this step */
    u32 last_demux_us;  /* container I/O done by the current step */
    u32 last_sink_us;   /* sink cost of the most recent picture */
    u32 last_blit_us;   /* blit-only slice inside that sink push */

    /* Report window, ANI_LOG_FRAME_STEP pictures. */
    u32 stat_dec_us;    /* accumulated decoder time in the report window */
    u32 stat_dec_max_us;
    u32 stat_demux_us;
    u32 stat_sink_us;
    u32 stat_blit_us;   /* blit-only time accumulated in the report window */
    u32 stat_frames;    /* pictures in the report window */
    u32 stat_t0_us;     /* window start timestamp */
    u32 stat_cw;        /* geometry of the most recent picture */
    u32 stat_ch;
    u32 stat_dw;
    u32 stat_dh;

    /* Last completed window, published for ani_player_get_stats(). */
    u32 pub_seq;
    u32 pub_win_frames;
    u32 pub_dec_avg_us;
    u32 pub_dec_max_us;
    u32 pub_demux_avg_us;
    u32 pub_sink_avg_us;
    u32 pub_blit_avg_us;
    u32 pub_fps10;
    u32 pub_cw;
    u32 pub_ch;
    u32 pub_dw;
    u32 pub_dh;
};

static struct ani_player_ctx g_ani;
static u8 g_dec_alloc_registered;

static void *ani_player_dec_alloc(int size, u32 ram_type, u32 module_type)
{
    /* ram_type is ignored on purpose: the decoder's working set must follow the
     * board's PSRAM availability, exactly like kid_wt_video_h264.c does. */
    return ani_malloc(size);
}

static void ani_player_dec_free(void *buf, u32 ram_type, u32 module_type)
{
    (void)ram_type;
    (void)module_type;

    if (buf == NULL) {
        return;
    }
    /* bsdAlloc 的句柄由 calloc(SRAM) 分配，其他缓冲由 alloc 回调分配(PSRAM)；
     * bsdFree 对两者都回调本函数，按指针实际区域释放。 */
#if TCFG_PSRAM_DEV_ENABLE
    if (psram_cache_check(buf)) {
        free_psram(buf);
        return;
    }
#endif
    free(buf);
}

static void ani_player_update_frame_ms(void)
{
    u32 ts = 0;
    u32 nu = 0;
    u32 ms;

    if (!video_1_decode_get_timing(g_ani.dec, &ts, &nu)) {
        return;
    }
    if (nu == 0 || nu > (0xFFFFFFFFu / 2000u)) {
        return;
    }

    /* Frame duration: 1000 * numunits * 2 / timescale (ms). */
    ms = 2000u * nu / ts;
    if (ms < ANI_FRAME_MS_MIN) {
        ms = ANI_FRAME_MS_MIN;
    } else if (ms > ANI_FRAME_MS_MAX) {
        ms = ANI_FRAME_MS_MAX;
    }
    g_ani.frame_ms = ms;
}

/* jiffies_usec() wraps every ~21.8 min; a span beyond half a cycle comes back
 * negative, so clamp it instead of casting a bogus huge value. */
static u32 ani_us_since(u32 t0_us)
{
    int off_us = jiffies_usec2offset((unsigned long)t0_us, jiffies_usec());

    return (off_us > 0) ? (u32)off_us : 0;
}

/* Restart the report window (a pause must not count as playback time). */
static void ani_player_stat_reset(void)
{
    g_ani.stat_dec_us = 0;
    g_ani.stat_dec_max_us = 0;
    g_ani.stat_demux_us = 0;
    g_ani.stat_sink_us = 0;
    g_ani.stat_blit_us = 0;
    g_ani.stat_frames = 0;
    g_ani.last_dec_us = 0;
    g_ani.last_sink_us = 0;
    g_ani.last_blit_us = 0;
    g_ani.last_demux_us = 0;
    g_ani.stat_t0_us = (u32)jiffies_usec();
}

/* Emit the current window and restart it. */
static void ani_player_stat_report(void)
{
    u32 cnt = g_ani.stat_frames;
#if ANI_STAT_FPS
    u32 span_us;
    u32 fps10;
#endif

    if (cnt == 0) {
        return;
    }

#if ANI_STAT_FPS
    span_us = ani_us_since(g_ani.stat_t0_us);
    /* 0.1 fps units; cnt is one window, so the product cannot overflow. */
    fps10 = span_us ? (cnt * 10000000u / span_us) : 0;
#endif

    /* Publish the window for ani_player_get_stats(). */
    g_ani.pub_win_frames = cnt;
    g_ani.pub_dec_avg_us = g_ani.stat_dec_us / cnt;
    g_ani.pub_dec_max_us = g_ani.stat_dec_max_us;
#if ANI_STAT_DEMUX
    g_ani.pub_demux_avg_us = g_ani.stat_demux_us / cnt;
#endif
#if ANI_STAT_SINK
    g_ani.pub_sink_avg_us = g_ani.stat_sink_us / cnt;
    g_ani.pub_blit_avg_us = g_ani.stat_blit_us / cnt;
#endif
#if ANI_STAT_FPS
    g_ani.pub_fps10 = fps10;
#endif
    g_ani.pub_cw = g_ani.stat_cw;
    g_ani.pub_ch = g_ani.stat_ch;
    g_ani.pub_dw = g_ani.stat_dw;
    g_ani.pub_dh = g_ani.stat_dh;
    g_ani.pub_seq++;

    log_info("frames=%u err=%u %ux%u->%ux%u %ums | dec avg=%uus max=%uus"
#if ANI_STAT_DEMUX
             " | demux avg=%uus"
#endif
#if ANI_STAT_SINK
             " | sink avg=%uus (blit %uus)"
#endif
#if ANI_STAT_FPS
             " | %u.%ufps"
#endif
             ,
             g_ani.frames, g_ani.errors,
             g_ani.stat_cw, g_ani.stat_ch, g_ani.stat_dw, g_ani.stat_dh,
             g_ani.frame_ms,
             g_ani.pub_dec_avg_us, g_ani.pub_dec_max_us
#if ANI_STAT_DEMUX
             , g_ani.pub_demux_avg_us
#endif
#if ANI_STAT_SINK
             , g_ani.pub_sink_avg_us, g_ani.pub_blit_avg_us
#endif
#if ANI_STAT_FPS
             , fps10 / 10u, fps10 % 10u
#endif
            );

    ani_player_stat_reset();
}

/* Accumulate this step's per-module timing, emit one line per window.  The
 * decoder time is measured around the video_1_* calls themselves, so it does
 * not include pacing or task scheduling. */
static void ani_player_stat(const struct ani_frame *f)
{
    g_ani.stat_cw = f->coded_w;
    g_ani.stat_ch = f->coded_h;
    g_ani.stat_dw = f->disp_w;
    g_ani.stat_dh = f->disp_h;
    g_ani.stat_dec_us += g_ani.last_dec_us;
#if ANI_STAT_DEMUX
    g_ani.stat_demux_us += g_ani.last_demux_us;
#endif
#if ANI_STAT_SINK
    g_ani.stat_sink_us += g_ani.last_sink_us;
    g_ani.stat_blit_us += g_ani.last_blit_us;
#endif
    if (g_ani.last_dec_us > g_ani.stat_dec_max_us) {
        g_ani.stat_dec_max_us = g_ani.last_dec_us;
    }

    if (++g_ani.stat_frames >= ANI_LOG_FRAME_STEP) {
        ani_player_stat_report();
    }
}

/* Push one decoded picture if the DPB has one.  A picture pending at step
 * entry is drained here; its decode cost was already counted by the step that
 * produced it, so only the get_picture call lands in this step's dec time. */
static int ani_player_push_picture(void)
{
    struct video_1_output out;
    struct ani_frame f;
    u32 t_us;

    t_us = (u32)jiffies_usec();
    if (!video_1_decode_get_picture(g_ani.dec, &out)) {
        g_ani.last_dec_us += ani_us_since(t_us);
        return 0;
    }
    g_ani.last_dec_us += ani_us_since(t_us);

    f.yuv = out.frame_buf;
    f.coded_w = (u32)out.width;
    f.coded_h = (u32)out.height;
    f.disp_w = (u32)out.disp_width;
    f.disp_h = (u32)out.disp_height;

    ani_player_update_frame_ms();

#if ANI_STAT_SINK
    t_us = (u32)jiffies_usec();
#endif
    if (ani_sink_push(&g_ani.sink, &f) != 0) {
        log_warn("sink push failed");
    }
#if ANI_STAT_SINK
    g_ani.last_sink_us = ani_us_since(t_us);
    g_ani.last_blit_us = ani_sink_last_blit_us;
#endif

    g_ani.frames++;
    g_ani.err_run = 0;

    ani_player_stat(&f);
    log_debug("push %u: %ux%u->%ux%u dec=%uus frame=%ums", g_ani.frames,
              f.coded_w, f.coded_h, f.disp_w, f.disp_h,
              g_ani.last_dec_us, g_ani.frame_ms);
    return 1;
}

/* End-of-stream / bad-unit handling.  Returns 1 when playback should go on
 * (rewound for another loop), 0 when the stream is finished. */
static int ani_player_handle_eof(void)
{
    if (g_ani.repeat == 0) {
        g_ani.paused = 1;
        log_info("end of stream, %u frames, %u errors", g_ani.frames, g_ani.errors);
        return 0;
    }

    /* A whole pass without a single new picture means the stream is unusable;
     * rewinding again would spin this loop forever (repeat != 0). */
    if (g_ani.frames == g_ani.eof_frames) {
        log_error("no picture in a full pass, abort");
        return -1;
    }
    g_ani.eof_frames = g_ani.frames;

    if (g_ani.repeat > 0) {
        g_ani.repeat--;
    }

    ani_demux_rewind(&g_ani.demux);
    g_ani.cur_buf = NULL;
    g_ani.cur_len = 0;
    g_ani.cur_off = 0;
    log_debug("loop restart: frames=%u repeat=%d", g_ani.frames, g_ani.repeat);
    return 1;
}

/* Fetch the next container unit.  Returns 1 = unit ready, 0 = end, <0 = fatal. */
static int ani_player_next_unit(void)
{
    int ret = ani_demux_next_frame(&g_ani.demux, &g_ani.cur_buf, &g_ani.cur_len);

    if (ret > 0) {
        g_ani.cur_off = 0;
        log_debug("unit %u len=%u", g_ani.demux.unit_idx, g_ani.cur_len);
        return 1;
    }

    if (ret < 0) {
        g_ani.errors++;
        if (++g_ani.err_run > ANI_STEP_ERR_LIMIT) {
            log_error("too many demux errors, abort");
            return -1;
        }
    }

    return ani_player_handle_eof();
}

/* Decode until one picture is pushed.  1 = pushed, 0 = end, <0 = fatal. */
static int ani_player_step(void)
{
    u32 read_bytes;
    u32 ret;
    u32 t_us;

    g_ani.last_dec_us = 0;
    g_ani.last_demux_us = 0;
    g_ani.last_sink_us = 0;

    /* A picture may already be pending in the DPB (delayed output). */
    if (ani_player_push_picture()) {
        return 1;
    }

    for (;;) {
        if (g_ani.exit_flag) {
            return -1;
        }

        if (g_ani.cur_buf == NULL || g_ani.cur_off >= g_ani.cur_len) {
            int nr;
#if ANI_STAT_DEMUX
            t_us = (u32)jiffies_usec();
#endif
            nr = ani_player_next_unit();
#if ANI_STAT_DEMUX
            g_ani.last_demux_us += ani_us_since(t_us);
#endif
            if (nr <= 0) {
                return nr;
            }
            continue;
        }

        read_bytes = 0;
        t_us = (u32)jiffies_usec();
        ret = video_1_decode(g_ani.dec, g_ani.cur_buf + g_ani.cur_off,
                             g_ani.cur_len - g_ani.cur_off, &read_bytes, NULL);
        g_ani.last_dec_us += ani_us_since(t_us);
        log_debug("dec ret=%u rd=%u off=%u/%u", ret, read_bytes,
                  g_ani.cur_off, g_ani.cur_len);

        switch (ret) {
        case video_1_DEC_PIC_RDY:
            /* read_bytes is 0 here when the decoder concealed a picture at an
             * access-unit boundary and expects the same buffer again; if the
             * DPB yields nothing either, the progress check below must still
             * count it, otherwise a stuck decoder spins this loop forever. */
            g_ani.cur_off += read_bytes;
            if (ani_player_push_picture()) {
                return 1;
            }
            /* No output queued (concealment path): keep feeding. */
            break;

        case video_1_DEC_HDRS_RDY:
            if (read_bytes) {
                g_ani.cur_off += read_bytes;
            }
            break;

        case video_1_DEC_ERROR:
        case video_1_DEC_PARAM_SET_ERROR:
        case video_1_DEC_MEMALLOC_ERROR:
            log_error("decode ret %u", ret);
            g_ani.errors++;
            if (++g_ani.err_run > ANI_STEP_ERR_LIMIT) {
                log_error("too many decode errors, abort");
                return -1;
            }
            /* Drop the rest of this unit and move on. */
            g_ani.cur_off = g_ani.cur_len;
            g_ani.zero_read = 0;
            continue;

        default:    /* video_1_DEC_RDY and anything unknown */
            if (read_bytes) {
                g_ani.cur_off += read_bytes;
            }
            break;
        }

        if (read_bytes == 0) {
            if (++g_ani.zero_read > ANI_DEC_ZERO_LIMIT) {
                log_warn("decoder stuck on unit, dropped");
                g_ani.cur_off = g_ani.cur_len;
                g_ani.zero_read = 0;
            }
        } else {
            g_ani.zero_read = 0;
        }
    }
}

static void ani_player_task(void *priv)
{
    u32 t0;
    u32 elapsed;
    int ret;

    g_ani.running = 1;

    while (!g_ani.exit_flag) {
        if (g_ani.paused) {
            /* A paused playback can last minutes: keep the WDT fed while
             * this task stays alive but idle.  Re-sample the window start
             * every tick so a pause never lands inside a later fps window. */
            ani_player_stat_reset();
            wdt_clear();
            os_time_dly(ANI_PAUSE_TICKS);
            continue;
        }

        t0 = sys_timer_get_ms();
        ret = ani_player_step();
        if (ret < 0) {
            log_error("playback aborted (%u frames, %u errors)",
                      g_ani.frames, g_ani.errors);
            break;
        }
        if (ret == 0) {
            break;      /* repeat == 0: last frame stays on screen */
        }

        elapsed = sys_timer_get_ms() - t0;
        log_debug("step cost=%ums budget=%ums", elapsed, g_ani.frame_ms);
        if (elapsed < g_ani.frame_ms) {
            os_time_dly(ANI_MS_TO_TICKS(g_ani.frame_ms - elapsed));
        }
        wdt_clear();
    }

    ani_player_stat_report();   /* flush a partial window (short clips) */
    log_info("task exit (%u frames, %u errors)", g_ani.frames, g_ani.errors);
    g_ani.running = 0;
    os_task_del_res(OS_TASK_SELF);
}

int ani_player_open(const struct ani_player_cfg *cfg)
{
    struct ani_demux_info info;
    int ret;

    if (cfg == NULL || cfg->path == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    if (g_ani.opened) {
        log_warn("already opened");
        return VIDEO_PLAYER_ERR_STATE;
    }

    memset(&g_ani, 0, sizeof(g_ani));
    g_ani.repeat = cfg->repeat;
    g_ani.frame_ms = ANI_FRAME_MS_DEFAULT;
    g_ani.stat_t0_us = (u32)jiffies_usec();

    /* demux / sink 的错误码在各自分段内，直接透出，日志能看出挂在哪一层 */
    ret = ani_demux_open(&g_ani.demux, cfg->path);
    if (ret != 0) {
        return ret;
    }
    ani_demux_get_info(&g_ani.demux, &info);
    log_debug("demux: fmt=%u frames=%u idx=%u@%u data=%u+%u file=%u",
              (unsigned)info.format, info.frame_cnt, info.idx_len, info.idx_pos,
              info.data_pos, info.data_len, info.file_size);

    /* video_1_register_alloc() is process-global with no unregister. */
    if (!g_dec_alloc_registered) {
        video_1_register_alloc(ani_player_dec_alloc, ani_player_dec_free);
        g_dec_alloc_registered = 1;
    }

    g_ani.dec = video_1_alloc();
    if (g_ani.dec == NULL) {
        log_error("video_1_alloc failed");
        ret = VIDEO_PLAYER_ERR_DEC_ALLOC;
        goto err_demux;
    }
    if (video_1_init(g_ani.dec) != 0) {
        log_error("video_1_init failed");
        ret = VIDEO_PLAYER_ERR_DEC_INIT;
        goto err_dec;
    }

    ret = ani_sink_create(&g_ani.sink, &cfg->sink);
    if (ret != 0) {
        goto err_deinit;
    }

    /* Predecode the first picture so start() does not open on a blank area.
     * ret == 0 means the stream ended without a single picture. */
    ret = ani_player_step();
    if (ret <= 0) {
        log_error("first frame decode failed");
        ret = VIDEO_PLAYER_ERR_DEC_FRAME;
        goto err_sink;
    }

    g_ani.opened = 1;
    log_info("opened %s: repeat=%d %u frames, %u bytes, first=%ums",
             cfg->path, cfg->repeat, info.frame_cnt, info.file_size, g_ani.frame_ms);
    return 0;

err_sink:
    ani_sink_close(&g_ani.sink);
err_deinit:
    video_1_deinit(g_ani.dec);
err_dec:
    video_1_free(g_ani.dec);
    g_ani.dec = NULL;
err_demux:
    ani_demux_close(&g_ani.demux);
    return ret;
}

int ani_player_start(void)
{
    int ret;

    if (!g_ani.opened) {
        return VIDEO_PLAYER_ERR_STATE;
    }
    if (g_ani.running) {
        return 0;
    }

    g_ani.exit_flag = 0;
    /* open() predecoded the first picture and warmed the decoder up; start the
     * report window here so the first line reflects steady-state playback. */
    ani_player_stat_reset();
    g_ani.running = 1;      /* claim the single instance before the task runs */
    ret = task_create(ani_player_task, NULL, ANI_TASK_NAME);
    if (ret != 0) {
        g_ani.running = 0;
        log_error("task create failed (%d)", ret);
        return VIDEO_PLAYER_ERR_TASK;
    }
    return 0;
}

int ani_player_pause(void)
{
    if (!g_ani.opened) {
        return VIDEO_PLAYER_ERR_STATE;
    }
    g_ani.paused = 1;
    log_debug("pause");
    return 0;
}

int ani_player_resume(void)
{
    if (!g_ani.opened) {
        return VIDEO_PLAYER_ERR_STATE;
    }
    /* repeat == 0 means the stream already played to its end. */
    if (g_ani.repeat == 0 && !g_ani.running) {
        return VIDEO_PLAYER_ERR_STATE;
    }
    g_ani.paused = 0;
    log_debug("resume");
    return 0;
}

int ani_player_close(void)
{
    if (!g_ani.opened) {
        return VIDEO_PLAYER_ERR_STATE;
    }

    g_ani.exit_flag = 1;
    while (OS_TASK_NOT_EXIST != os_task_del_req(ANI_TASK_NAME)) {
        os_time_dly(1);
    }
    g_ani.running = 0;

    /* Drain in-flight GPU renders before the sink releases its fb. */
    if (g_ani.sink.ctx) {
        ani_sink_close(&g_ani.sink);
    }
    if (g_ani.dec) {
        video_1_deinit(g_ani.dec);
        video_1_free(g_ani.dec);
        g_ani.dec = NULL;
    }
    ani_demux_close(&g_ani.demux);

    log_info("closed (%u frames, %u errors)", g_ani.frames, g_ani.errors);
    memset(&g_ani, 0, sizeof(g_ani));
    return 0;
}

int ani_player_is_running(void)
{
    return g_ani.running && !g_ani.exit_flag;
}

void ani_player_get_stats(struct video_player_stats *st)
{
    if (st == NULL) {
        return;
    }

    /* Display-only snapshot: each field is a single 32-bit load, so no lock
     * is taken; a read racing the player task may mix two windows. */
    st->seq = g_ani.pub_seq;
    st->frames = g_ani.frames;
    st->errors = g_ani.errors;
    st->win_frames = g_ani.pub_win_frames;
    st->dec_avg_us = g_ani.pub_dec_avg_us;
    st->dec_max_us = g_ani.pub_dec_max_us;
    st->demux_avg_us = g_ani.pub_demux_avg_us;
    st->sink_avg_us = g_ani.pub_sink_avg_us;
    st->sink_blit_avg_us = g_ani.pub_blit_avg_us;
    st->fps10 = g_ani.pub_fps10;
    st->coded_w = g_ani.pub_cw;
    st->coded_h = g_ani.pub_ch;
    st->disp_w = g_ani.pub_dw;
    st->disp_h = g_ani.pub_dh;
    st->frame_ms = g_ani.frame_ms;
}

/* ------------------------- 通用播放源接口适配 -------------------------
 * 调用方只认 struct video_player_src；这里把通用 cfg 翻成 ANI 自己的配置。
 * 新增其他解码器时另建一个 video_src_xxx 常量，本文件不用改。 */
static int ani_src_open(const struct video_player_cfg *cfg)
{
    struct ani_player_cfg pcfg;

    if (cfg == NULL || cfg->path == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }

    memset(&pcfg, 0, sizeof(pcfg));
    pcfg.path = cfg->path;
    pcfg.repeat = cfg->repeat;
    pcfg.sink.mode = ANI_SINK_MODE_FB_DIRECT;   /* 零拷贝：直接写 fb */
    pcfg.sink.x = 0;
    pcfg.sink.y = 0;
    pcfg.sink.width = cfg->width;
    pcfg.sink.height = cfg->height;
    pcfg.sink.fb_name = cfg->fb_name;

    return ani_player_open(&pcfg);
}

const struct video_player_src video_src_ani = {
    .name = "ani",
    .open = ani_src_open,
    .start = ani_player_start,
    .stop = ani_player_close,
    .get_stats = ani_player_get_stats,
    .err_str = video_player_err_str,
};
