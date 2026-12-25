/**
 * @file mp4_player.c
 * @brief MP4 播放主循环：mp4_demux 取样本 → AVCC 转 Annex-B → TinyH264 软解
 *        → ani_sink 直写 fb（NV12）；音频由 mp4_audio 独立线程走 jlstream。
 *        结构对齐 ani_player.c（同一套播放源接口与统计口径）。
 */
#include "system/includes.h"
#include "app_config.h"
#include "os/os_api.h"
#include "system/task.h"
#include "asm/wdt.h"
#include "video_1_decode_api.h"
#include "asm/psram_api.h"

#include "ani_mem.h"        /* 解码器分配策略与 ANI 一致（PSRAM 感知） */
#include "ani_player.h"
#include "ani_sink.h"

#include "mp4_mem.h"
#include "mp4_file_io.h"
#include "mp4_demux.h"
#include "mp4_annexb.h"
#include "mp4_audio.h"
#include "mp4_player.h"

#define LOG_TAG_CONST       VIDEO_MP4
#define LOG_TAG             "[MP4]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

/* 优先级 / 内核绑定 / 栈大小在 task_info_table 注册 (apps/watch/app_main.c) */
#define MP4_TASK_NAME           "mp4_player"
#define MP4_TICK_MS             10u
#define MP4_MS_TO_TICKS(ms)     (((ms) + MP4_TICK_MS - 1) / MP4_TICK_MS)

#define MP4_FRAME_MS_DEFAULT    40u
#define MP4_FRAME_MS_MIN        5u
#define MP4_FRAME_MS_MAX        200u

#define MP4_DEC_ZERO_LIMIT      4u      /* 连续无进度解码调用上限 */
#define MP4_STEP_ERR_LIMIT      30u     /* 连续错误（无画面）上限 */
#define MP4_SINK_ERR_LIMIT      30u     /* 连续上屏失败上限（防黑屏当成功） */
#define MP4_LOG_FRAME_STEP      30u     /* 统计行间隔（画面数） */
#define MP4_PAUSE_TICKS         2
#define MP4_MAX_PIC_MBS         400u    /* 无 PSRAM 时 DPB 走内部堆：按宏块数限幅，
                                         * 320x240=300 / 352x288=396 可播，
                                         * VGA=1200(DPB ~1MB) 必 OOM，提前拒绝 */
#define MP4_CLOSE_WAIT_TICKS    200u    /* close 等任务退出上限（10ms/tick → 2s） */

struct mp4_player_ctx {
    struct mp4_demux *demux;
    struct mp4_demux_info info;
    struct mp4_file *fp;        /* 视频样本读句柄（与音频句柄独立） */

    struct ani_sink sink;
    void *dec;

    struct mp4_annexb annexb;
    u8 *raw;                    /* 当前样本原始 AVCC 数据 */
    u32 raw_cap;
    u8 *cur_buf;                /* 当前待喂给解码器的 Annex-B */
    u32 cur_off;
    u32 cur_len;

    volatile u8 exit_flag;
    volatile u8 paused;
    u8 running;
    u8 ended_by_error;          /* 任务因错误退出(非 close / 非正常 EOF) */
    u8 task_created;            /* task_create 成功过; 未建任务时 close 不能等 del_req */
    u8 opened;
    u8 dec_inited;
    u8 audio_on;
    u8 audio_req;               /* cfg.audio 请求（audio_defer 时等 start 再起） */
    char audio_path[256];       /* audio_defer 用: 路径副本 */
    u8 bframe_warned;
    int repeat;

    /* 零拷贝共享输出：fb5 双缓冲两块显存 = 解码器当前帧 + 参考帧。
     * 解码/重排/putmap 必须与 LVGL 消费者串行，因此全部放到 "ui" 任务执行。 */
    u8 ext_requested;           /* cfg 请求且几何预检通过 */
    u8 ext_active;              /* video_1_set_output_buffer 已成功 */
    u8 ext_disabled;            /* 运行时 setup 失败, 本次会话回退拷贝路径 */
    u8 ui_jobs_used;            /* 已向 ui 投递过解码 job */
    u8 *ext_curr;
    u8 *ext_ref;
    u32 ext_slot_size;
    u32 ref_alloc_size;         /* 解码器内部参考帧分配请求大小(用于分配器匹配) */
    u32 sps_w;                  /* SPS 解析出的 coded 宽高(几何预检依据) */
    u32 sps_h;
    u8  sps_ok;                 /* SPS 尺寸解析成功 */
    u8  sps_crop;               /* SPS 带 frame_cropping(原地重排无法裁剪) */
    u32 session_gen;            /* 会话代际：防止残留 ui job 访问新会话 */
    volatile u8 ui_job_busy;
    volatile int ui_job_result;

    u32 idx;                    /* 下一个视频样本序号 */
    u32 frame_ms;
    volatile u32 last_pts_ms;   /* 当前播放位置（钳到时长, 仅供进度显示） */
    volatile u32 pace_pts_ms;   /* 节拍时钟: 未钳制的单调 pts, 只用于墙钟节拍 */

    u8 pace_active;             /* 1 = 播放任务已起, 按音频/墙钟节拍 */
    u8 pace_first;              /* 首次启动: 锚点重定到当前帧, 首帧立即显示 */
    u8 pace_rewind;             /* 循环重绕: 新一轮首帧推迟一个帧周期, 不立即显示 */
    u8 audio_ref_ok;            /* 1 = 已建立 视频pts -> 音频时钟 映射 */
    u8 align_origin;            /* 映射未建时: 按媒体原点对齐(首帧/新一圈) */
    u8 align_rewind;            /* 重绕后首次建映射: 首帧再推迟一个帧周期 */
    volatile u8 resume_rebase;  /* 暂停恢复: 时间基准重锚(对齐 AVI video_resume_rebase) */
    u32 base_ms;                /* 无音频时的墙钟锚点: 帧目标 = base_ms + pace_pts_ms */
    u32 audio_ref_ms;           /* 视频 pts=0 对应的音频播放位置(ms) */
    u32 last_audio_pos_ms;      /* 上次读到的音频位置: 检测音频重绕回跳 */
    u32 pace_late_run;          /* 连续"一秒都等不到"的帧数: 判定帧率超出解码能力 */
    u32 pace_ready_ms;          /* 上一次节拍等待结束时刻: 之后到 step 结束即解码+上屏耗时 */
    u32 pace_busy_ms;           /* 上一帧实测解码+上屏耗时, 供帧率告警打印 */
    u32 audio_prog_ms;          /* 音频时钟最近一次前进的时刻(检测音轨提前结束) */
    u32 audio_prog_pos;         /* 音频时钟最近一次前进到的位置 */
    u32 av_log_seq;             /* 音画对齐诊断的已打印序号(每 30 帧一条) */
    u8  audio_stalled;          /* 音频时钟已停: 后续帧直接用墙钟, 不再逐帧等超时 */

    u32 zero_read;
    u32 err_run;
    u32 sink_err;
    u32 frames;
    u32 errors;
    u32 eof_frames;             /* 上次重绕时的画面数（循环进度守卫） */

    u32 last_dec_us;
    u32 last_demux_us;
    u32 last_sink_us;
    u32 last_blit_us;

    u32 stat_dec_us;
    u32 stat_dec_max_us;
    u32 stat_demux_us;
    u32 stat_sink_us;
    u32 stat_blit_us;
    u32 stat_frames;
    u32 stat_t0_us;
    u32 stat_cw;
    u32 stat_ch;
    u32 stat_dw;
    u32 stat_dh;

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

static struct mp4_player_ctx g_mp4;

/* 解码器内部唯一一张参考帧 DPB 的分配请求直接由 fb5 的第二块显存承接。
 * 分配器是进程级全局的；只有 MP4 播放期间 g_mp4_ref_slot 非空。 */
static u8 *g_mp4_ref_slot;
static u32 g_mp4_ref_alloc_size;
static u8 g_mp4_ref_taken;
/* 单调递增, 永不复用: 残留 ui 回调凭旧代际直接 no-op。 */
static u32 g_mp4_session_seq;

/* 绝对 pts 墙钟节拍（对齐 AVI wait_until）：目标时刻 = base_ms + pace_pts_ms。
 * u32 毫秒回绕用有符号差值比较, 半个周期内单调。 */
static int mp4_player_time_after_eq(u32 now_ms, u32 target_ms)
{
    return (int32_t)(now_ms - target_ms) >= 0;
}

/* 音频时钟回跳超过该值判定为音频重绕(新一轮) */
#define MP4_AUDIO_REWIND_JUMP_MS   100
/* 音频时钟连续多久不前进判定为音轨已结束/停播, 视频退回墙钟放完 */
#define MP4_AUDIO_STALL_MS         300u
/* 连续多少帧"一点都等不到"判定帧率超出解码能力并告警 */
#define MP4_SLOW_WARN_FRAMES       20u

/* 绝对节拍：音频为主时钟（视频 pts 对应音频已播位置），无音频时退回墙钟。
 * 在取到样本、尚未解码/上屏之前等待, 与 AVI wait_until 同位置。
 * 映射一旦建立就固定: 视频迟到时只是不再等待、由后续帧自然追上, 绝不因为
 * 一帧迟到就重锚 —— 重锚等于把这次的迟到量永久计入音画偏移, UI 卡顿几次后
 * 音轨就越超前越远。只有首帧/暂停恢复/音频重绕才重新建立映射。
 * 首帧按媒体原点对齐(视频 pts0 <-> 音频 0), 不拿"当前音频位置"当原点,
 * 否则音频先起播的那段会变成永久偏移。
 * 解码能力不足(连续多帧零等待)时限流告警: 帧率超过器件解码能力。
 * 音频时钟长时间不前进(音轨比视频短/停播)时退回墙钟把视频放完。
 * 用 os_time_dly(1) 轮询: close 置 exit_flag 后一拍内就能退出。 */
static void mp4_player_wait_target(void)
{
    u32 now;
    u32 audio_pos = 0;
    u32 target_ms;
    int audio_ok;
    int32_t late;

    if (g_mp4.pace_rewind) {
        g_mp4.pace_rewind = 0;
        /* 新一轮首帧 = 当前时刻 + 一个帧周期; 先减去首样本 pts 再定墙钟锚点。 */
        g_mp4.base_ms = sys_timer_get_ms() + g_mp4.frame_ms - g_mp4.pace_pts_ms;
        g_mp4.audio_ref_ok = 0;
        g_mp4.align_origin = 1;     /* 音频可能还在上一轮, 等其重绕后按原点对齐 */
        g_mp4.align_rewind = 1;
    } else if (g_mp4.pace_first) {
        g_mp4.pace_first = 0;
        g_mp4.base_ms = sys_timer_get_ms() - g_mp4.pace_pts_ms;
        g_mp4.audio_ref_ok = 0;     /* align_origin 在 start() 里已置位 */
    }

    now = sys_timer_get_ms();
    audio_ok = (mp4_audio_get_clock_ms(&audio_pos) == 0);
    /* 音画对齐诊断(每 30 帧一条): v=视频媒体位置, a=音频已播位置,
     * offset>0 表示视频超前音频, <0 表示音频超前。只在播放任务里读时钟。 */
    if (audio_ok && ((g_mp4.frames / 30u) != g_mp4.av_log_seq)) {
        g_mp4.av_log_seq = g_mp4.frames / 30u;
        log_info("av: v=%ums a=%ums offset=%dms",
                 (unsigned)g_mp4.pace_pts_ms, (unsigned)audio_pos,
                 (int)(g_mp4.pace_pts_ms - audio_pos) - (int)g_mp4.frame_ms);
    }
    if (audio_ok && g_mp4.audio_stalled) {
        if ((int32_t)(audio_pos - g_mp4.audio_prog_pos) > 0) {
            g_mp4.audio_stalled = 0;    /* 音频时钟恢复前进 */
        } else {
            audio_ok = 0;               /* 仍然停着: 本帧继续墙钟, 不再等超时 */
        }
    }
    if (audio_ok) {
        if (!g_mp4.audio_ref_ok) {
            if (g_mp4.align_rewind) {
                /* 循环重绕: 新一轮首帧推迟一个帧周期, 保住圈与圈之间的帧间隔。 */
                g_mp4.audio_ref_ms = audio_pos + g_mp4.frame_ms - g_mp4.pace_pts_ms;
            } else if (g_mp4.align_origin) {
                /* 首帧: 视频 pts 原点对齐音频媒体原点。 */
                g_mp4.audio_ref_ms = 0u - g_mp4.pace_pts_ms;
            } else {
                /* 暂停恢复: 两边都从停下处继续, 以恢复时的音频位置重锚。 */
                g_mp4.audio_ref_ms = audio_pos - g_mp4.pace_pts_ms;
            }
            g_mp4.align_origin = 0;
            g_mp4.align_rewind = 0;
            g_mp4.audio_ref_ok = 1;
            g_mp4.audio_stalled = 0;
            g_mp4.audio_prog_ms = now;
            g_mp4.audio_prog_pos = audio_pos;
        } else if ((int32_t)(audio_pos - g_mp4.last_audio_pos_ms) <
                   -(int32_t)MP4_AUDIO_REWIND_JUMP_MS) {
            /* 音频重绕: 时钟回跳, 按媒体原点重新对齐, 不把旧圈位置当目标。 */
            g_mp4.audio_ref_ms = 0u - g_mp4.pace_pts_ms;
            g_mp4.audio_stalled = 0;
            g_mp4.audio_prog_ms = now;
            g_mp4.audio_prog_pos = audio_pos;
        }
        g_mp4.last_audio_pos_ms = audio_pos;
        target_ms = g_mp4.audio_ref_ms + g_mp4.pace_pts_ms;
        late = (int32_t)(audio_pos - target_ms);
    } else {
        /* 无音频轨/音频未起播/时钟暂不可用: 退回墙钟节拍。 */
        g_mp4.audio_ref_ok = 0;
        target_ms = g_mp4.base_ms + g_mp4.pace_pts_ms;
        late = (int32_t)(now - target_ms);
    }

    /* 帧率超出解码能力: 连续多帧一点都等不到(解一帧已超过帧间隔), 限流告警。
     * 只告警, 不重锚: 重锚只会把落后的时间转成永久音画偏移。 */
    if (late > 0) {
        if (++g_mp4.pace_late_run == MP4_SLOW_WARN_FRAMES) {
            log_warn("video fps too high: %ums/frame needed, decode+display %ums,"
                     " cannot sustain %u fps, video is %dms behind",
                     (unsigned)g_mp4.frame_ms, (unsigned)g_mp4.pace_busy_ms,
                     (unsigned)(g_mp4.frame_ms ? (1000u / g_mp4.frame_ms) : 0u),
                     (int)late);
        } else if (g_mp4.pace_late_run > MP4_SLOW_WARN_FRAMES &&
                   (g_mp4.pace_late_run % 100u) == 0u) {
            log_warn("still behind audio by %dms (%ums/frame)",
                     (int)late, (unsigned)g_mp4.pace_busy_ms);
        }
    } else {
        g_mp4.pace_late_run = 0;
    }

    while (!g_mp4.exit_flag) {
        now = sys_timer_get_ms();
        if (audio_ok) {
            if (mp4_audio_get_clock_ms(&audio_pos) != 0) {
                /* 音频时钟中途失效(重绕/停止): 退回墙钟, 本帧不再等。 */
                g_mp4.audio_ref_ok = 0;
                g_mp4.base_ms = now - g_mp4.pace_pts_ms;
                break;
            }
            if (mp4_player_time_after_eq(audio_pos, target_ms)) {
                break;
            }
            if ((int32_t)(audio_pos - g_mp4.audio_prog_pos) > 0) {
                g_mp4.audio_prog_pos = audio_pos;
                g_mp4.audio_prog_ms = now;
            } else if ((u32)(now - g_mp4.audio_prog_ms) > MP4_AUDIO_STALL_MS) {
                /* 音频时钟长时间不动: 音轨已结束(比视频短)或停播, 视频按墙钟放完。
                 * 记下停滞状态, 后续帧直接用墙钟, 不再逐帧等这个超时。 */
                log_warn("audio clock stalled at %ums, fall back to wall clock",
                         (unsigned)audio_pos);
                g_mp4.audio_stalled = 1;
                g_mp4.audio_ref_ok = 0;
                g_mp4.base_ms = now - g_mp4.pace_pts_ms;
                break;
            }
        } else if (mp4_player_time_after_eq(now, target_ms)) {
            break;
        }
        os_time_dly(1);
    }
    g_mp4.pace_ready_ms = sys_timer_get_ms();
}

static void *mp4_player_dec_alloc(int size, u32 ram_type, u32 module_type)
{
    (void)ram_type;
    (void)module_type;

    if (g_mp4_ref_slot && !g_mp4_ref_taken &&
        (u32)size == g_mp4_ref_alloc_size) {
        g_mp4_ref_taken = 1;
        return g_mp4_ref_slot;
    }
    return ani_malloc(size);
}

static void mp4_player_dec_free(void *buf, u32 ram_type, u32 module_type)
{
    (void)ram_type;
    (void)module_type;

    /* 参考帧槽属于 fb 显存, 不归解码器释放。 */
    if (buf != NULL && buf == (void *)g_mp4_ref_slot) {
        g_mp4_ref_taken = 0;
        return;
    }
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

/* jiffies_usec() 约 21.8 min 回绕；跨半周期会算出负值，按 0 处理。 */
static u32 mp4_us_since(u32 t0_us)
{
    int off_us = jiffies_usec2offset((unsigned long)t0_us, jiffies_usec());

    return (off_us > 0) ? (u32)off_us : 0;
}

static void mp4_player_stat_reset(void)
{
    g_mp4.stat_dec_us = 0;
    g_mp4.stat_dec_max_us = 0;
    g_mp4.stat_demux_us = 0;
    g_mp4.stat_sink_us = 0;
    g_mp4.stat_blit_us = 0;
    g_mp4.stat_frames = 0;
    g_mp4.last_dec_us = 0;
    g_mp4.last_sink_us = 0;
    g_mp4.last_blit_us = 0;
    g_mp4.last_demux_us = 0;
    g_mp4.stat_t0_us = (u32)jiffies_usec();
}

static void mp4_player_stat_report(void)
{
    u32 cnt = g_mp4.stat_frames;
    u32 span_us;
    u32 fps10;

    if (cnt == 0) {
        return;
    }
    span_us = mp4_us_since(g_mp4.stat_t0_us);
    fps10 = span_us ? (cnt * 10000000u / span_us) : 0;

    g_mp4.pub_win_frames = cnt;
    g_mp4.pub_dec_avg_us = g_mp4.stat_dec_us / cnt;
    g_mp4.pub_dec_max_us = g_mp4.stat_dec_max_us;
    g_mp4.pub_demux_avg_us = g_mp4.stat_demux_us / cnt;
    g_mp4.pub_sink_avg_us = g_mp4.stat_sink_us / cnt;
    g_mp4.pub_blit_avg_us = g_mp4.stat_blit_us / cnt;
    g_mp4.pub_fps10 = fps10;
    g_mp4.pub_cw = g_mp4.stat_cw;
    g_mp4.pub_ch = g_mp4.stat_ch;
    g_mp4.pub_dw = g_mp4.stat_dw;
    g_mp4.pub_dh = g_mp4.stat_dh;
    g_mp4.pub_seq++;

    log_info("frames=%u err=%u %ux%u->%ux%u %ums | dec avg=%uus max=%uus"
             " | demux avg=%uus | sink avg=%uus (blit %uus) | %u.%ufps",
             g_mp4.frames, g_mp4.errors,
             g_mp4.stat_cw, g_mp4.stat_ch, g_mp4.stat_dw, g_mp4.stat_dh,
             g_mp4.frame_ms,
             g_mp4.pub_dec_avg_us, g_mp4.pub_dec_max_us,
             g_mp4.pub_demux_avg_us,
             g_mp4.pub_sink_avg_us, g_mp4.pub_blit_avg_us,
             fps10 / 10u, fps10 % 10u);

    mp4_player_stat_reset();
}

static void mp4_player_stat(const struct ani_frame *f)
{
    g_mp4.stat_cw = f->coded_w;
    g_mp4.stat_ch = f->coded_h;
    g_mp4.stat_dw = f->disp_w;
    g_mp4.stat_dh = f->disp_h;
    g_mp4.stat_dec_us += g_mp4.last_dec_us;
    g_mp4.stat_demux_us += g_mp4.last_demux_us;
    g_mp4.stat_sink_us += g_mp4.last_sink_us;
    g_mp4.stat_blit_us += g_mp4.last_blit_us;
    if (g_mp4.last_dec_us > g_mp4.stat_dec_max_us) {
        g_mp4.stat_dec_max_us = g_mp4.last_dec_us;
    }
    if (++g_mp4.stat_frames >= MP4_LOG_FRAME_STEP) {
        mp4_player_stat_report();
    }
}

/* 取一个已解码画面投递到 fb。返回 1 = 投了一帧。 */
static int mp4_player_push_picture(void)
{
    struct video_1_output out;
    struct ani_frame f;
    u32 t_us;

    t_us = (u32)jiffies_usec();
    if (!video_1_decode_get_picture(g_mp4.dec, &out)) {
        g_mp4.last_dec_us += mp4_us_since(t_us);
        return 0;
    }
    g_mp4.last_dec_us += mp4_us_since(t_us);

    f.yuv = out.frame_buf;
    f.coded_w = (u32)out.width;
    f.coded_h = (u32)out.height;
    f.disp_w = (u32)out.disp_width;
    f.disp_h = (u32)out.disp_height;

    t_us = (u32)jiffies_usec();
    if (g_mp4.ext_active) {
        int pr = ani_sink_ext_publish(&g_mp4.sink, &f);

        if (pr < 0) {
            /* -2: 解码器直接写进了当前槽但几何与 fb 不一致, 无法安全显示。 */
            log_error("ext publish failed (%d) %ux%u", pr,
                      (unsigned)f.coded_w, (unsigned)f.coded_h);
            g_mp4.errors++;
            return -1;
        }
        g_mp4.last_sink_us = mp4_us_since(t_us);
        g_mp4.last_blit_us = 0;
    } else if (ani_sink_push(&g_mp4.sink, &f) != 0) {
        /* 上屏失败不能当成功: 持续失败会黑屏到 EOF 还不跳过。 */
        log_warn("sink push failed");
        g_mp4.last_sink_us = mp4_us_since(t_us);
        g_mp4.errors++;
        if (++g_mp4.sink_err > MP4_SINK_ERR_LIMIT) {
            log_error("too many sink errors, abort");
            return -1;
        }
        return 0;
    } else {
        g_mp4.last_sink_us = mp4_us_since(t_us);
        g_mp4.last_blit_us = ani_sink_last_blit_us;
    }
    g_mp4.sink_err = 0;

    g_mp4.frames++;
    g_mp4.err_run = 0;
    log_debug("push #%u %ux%u->%ux%u dec=%uus sink=%uus(blit %uus)",
              (unsigned)g_mp4.frames, (unsigned)f.coded_w, (unsigned)f.coded_h,
              (unsigned)f.disp_w, (unsigned)f.disp_h,
              (unsigned)g_mp4.last_dec_us, (unsigned)g_mp4.last_sink_us,
              (unsigned)g_mp4.last_blit_us);
    mp4_player_stat(&f);
    return 1;
}

/* 一轮放完：repeat == 0 停在最后一帧；>0 递减；<0 无限。 */
static int mp4_player_handle_eof(void)
{
    if (g_mp4.repeat == 0) {
        /* 一帧都没解出来 = 不支持的码流(非 IDR 开头/损坏), 必须按错误退出,
         * 否则上层会当成正常播完, 停在黑屏且不跳过。 */
        if (g_mp4.frames == 0) {
            log_error("end of stream without any picture, %u errors",
                      (unsigned)g_mp4.errors);
            return -1;
        }
        g_mp4.paused = 1;
        log_info("end of stream, %u frames, %u errors", g_mp4.frames, g_mp4.errors);
        return 0;
    }
    if (g_mp4.frames == g_mp4.eof_frames) {
        log_error("no picture in a full pass, abort");
        return -1;
    }
    g_mp4.eof_frames = g_mp4.frames;

    if (g_mp4.repeat > 0) {
        g_mp4.repeat--;
    }
    g_mp4.idx = 0;
    g_mp4.cur_buf = NULL;
    g_mp4.cur_len = 0;
    g_mp4.cur_off = 0;
    g_mp4.last_pts_ms = 0;      /* 重绕，进度归零 */
    g_mp4.pace_pts_ms = 0;      /* 节拍时钟同步归零, 新一圈按首样本 pts 重新起算 */
    /* 循环重绕：文件首个样本 pts 未必为 0, 不能直接 base_ms = now; 由 pace_rewind
     * 在取到实际首帧时把目标定到"当前时刻 + 一个帧周期", 保住首尾帧间隔（否则每圈
     * 少一帧, 短循环会整体加速, 单帧循环更会空转不吃帧周期）。 */
    if (g_mp4.pace_active) {
        g_mp4.pace_first = 0;
        g_mp4.pace_rewind = 1;
    }
    log_debug("loop restart, repeat=%d frames=%u", g_mp4.repeat, (unsigned)g_mp4.frames);
    return 1;
}

/* B 帧（pts != dts）本解码器不重排，按 DTS 顺序播，只告警一次；顺带按样本时长定节拍。 */
static void mp4_player_note_sample(const struct mp4_sample *s)
{
    if (!g_mp4.bframe_warned && s->pts != s->dts) {
        log_warn("B-frame stream (pts=%u dts=%u), play in decode order",
                 (unsigned)s->pts, (unsigned)s->dts);
        g_mp4.bframe_warned = 1;
    }

    if (s->duration && g_mp4.info.video_timescale) {
        u32 ms = (u32)(((u64)s->duration * 1000u) / g_mp4.info.video_timescale);
        if (ms < MP4_FRAME_MS_MIN) {
            ms = MP4_FRAME_MS_MIN;
        } else if (ms > MP4_FRAME_MS_MAX) {
            ms = MP4_FRAME_MS_MAX;
        }
        g_mp4.frame_ms = ms;
    }

    /* 记录当前播放位置（供进度条显示） */
    {
        u32 pts_ms = (u32)(((u64)s->pts * 1000u) /
                           (g_mp4.info.video_timescale ? g_mp4.info.video_timescale : 1u));

        g_mp4.last_pts_ms = pts_ms;
        if (g_mp4.info.duration_ms &&
            g_mp4.last_pts_ms > g_mp4.info.duration_ms) {
            g_mp4.last_pts_ms = g_mp4.info.duration_ms;
        }
        /* 节拍时钟用未钳制的单调 pts: 进度时长只是显示值, 若拿它当节拍基准,
         * pts 超过 duration_ms 后目标会饱和, 余下帧全速快放。 */
        if ((int32_t)(pts_ms - g_mp4.pace_pts_ms) >= 0) {
            g_mp4.pace_pts_ms = pts_ms;
        }
    }
}

/* 取下一个视频样本并转成 Annex-B。1 = 就绪，0 = 结束，<0 = 致命。 */
static int mp4_player_next_unit(void)
{
    struct mp4_sample s = {0};
    int has_idr = 0;
    u32 t_us = (u32)jiffies_usec();
    int ret;

    for (;;) {
        if (g_mp4.idx >= g_mp4.info.video_samples) {
            g_mp4.last_demux_us = mp4_us_since(t_us);
            return mp4_player_handle_eof();
        }

        ret = mp4_demux_video_sample(g_mp4.demux, g_mp4.idx, &s);
        if (ret == 0) {
            if (s.size > g_mp4.raw_cap) {
                log_warn("sample %u too big (%u > %u)", g_mp4.idx, s.size, g_mp4.raw_cap);
                ret = VIDEO_PLAYER_ERR_UNIT;
            } else if (mp4_file_read_at(g_mp4.fp, s.offset, g_mp4.raw, s.size) != (int)s.size) {
                ret = VIDEO_PLAYER_ERR_READ;
            }
        }
        if (ret == 0) {
            /* 首帧与 IDR 帧在帧首补发 SPS/PPS */
            ret = mp4_annexb_convert(&g_mp4.annexb, g_mp4.raw, s.size,
                                     (g_mp4.idx == 0), &has_idr);
        }
        if (ret != 0) {
            g_mp4.errors++;
            log_error("unit err %s(%d) smp=%u/%u", video_player_err_str(ret), ret,
                      (unsigned)g_mp4.idx, (unsigned)g_mp4.info.video_samples);
            if (++g_mp4.err_run > MP4_STEP_ERR_LIMIT) {
                log_error("too many demux errors, abort");
                g_mp4.last_demux_us = mp4_us_since(t_us);
                return -1;
            }
            g_mp4.idx++;
            continue;
        }
        break;
    }

    g_mp4.last_demux_us = mp4_us_since(t_us);

    mp4_player_note_sample(&s);

    /* 绝对 pts 节拍：此处 pts 已更新、尚未解码/上屏, 与 AVI wait_until 同位置。
     * 同时覆盖 legacy 与 ext 两条路径（ext 在 ui 任务解码前也会先走这里）。
     * open() 预解首帧时 pace_active 仍为 0, 不会在 open 里阻塞。 */
    if (g_mp4.pace_active) {
        mp4_player_wait_target();
    }

    log_debug("unit %u/%u off=%u size=%u idr=%d pts=%u dts=%u dur=%u demux=%uus",
              (unsigned)g_mp4.idx, (unsigned)g_mp4.info.video_samples,
              (unsigned)s.offset, (unsigned)s.size, has_idr,
              (unsigned)s.pts, (unsigned)s.dts, (unsigned)s.duration,
              (unsigned)g_mp4.last_demux_us);

    g_mp4.idx++;
    g_mp4.cur_buf = (u8 *)mp4_annexb_data(&g_mp4.annexb);
    g_mp4.cur_len = mp4_annexb_len(&g_mp4.annexb);
    g_mp4.cur_off = 0;
    return 1;
}

/* 喂一次解码器：处理返回码与零进度守卫。1 = 推出一帧，0 = 继续，<0 = 致命。 */
static int mp4_player_decode_once(void)
{
    u32 read_bytes = 0;
    u32 t_us;
    u32 ret;

    t_us = (u32)jiffies_usec();
    ret = video_1_decode(g_mp4.dec, g_mp4.cur_buf + g_mp4.cur_off,
                         g_mp4.cur_len - g_mp4.cur_off, &read_bytes, NULL);
    g_mp4.last_dec_us += mp4_us_since(t_us);

    log_debug("dec ret=%u rd=%u off=%u/%u smp=%u", ret, (unsigned)read_bytes,
              (unsigned)g_mp4.cur_off, (unsigned)g_mp4.cur_len, (unsigned)g_mp4.idx);

    switch (ret) {
    case video_1_DEC_PIC_RDY:
        g_mp4.cur_off += read_bytes;
        {
            int pushed = mp4_player_push_picture();
            if (pushed < 0) {
                return -1;
            }
            if (pushed > 0) {
                return 1;
            }
        }
        break;

    case video_1_DEC_HDRS_RDY:
        if (read_bytes) {
            g_mp4.cur_off += read_bytes;
        }
        break;

    case video_1_DEC_ERROR:
    case video_1_DEC_PARAM_SET_ERROR:
    case video_1_DEC_MEMALLOC_ERROR:
        log_error("decode ret %u smp=%u/%u len=%u", ret, g_mp4.idx - 1,
                  (unsigned)g_mp4.info.video_samples, g_mp4.cur_len);
        g_mp4.errors++;
        if (++g_mp4.err_run > MP4_STEP_ERR_LIMIT) {
            log_error("too many decode errors, abort");
            return -1;
        }
        g_mp4.cur_off = g_mp4.cur_len;
        g_mp4.zero_read = 0;
        return 0;

    default:    /* video_1_DEC_RDY 及未知 */
        if (read_bytes) {
            g_mp4.cur_off += read_bytes;
        }
        break;
    }

    if (read_bytes == 0) {
        if (++g_mp4.zero_read > MP4_DEC_ZERO_LIMIT) {
            log_warn("decoder stuck on unit, dropped");
            g_mp4.cur_off = g_mp4.cur_len;
            g_mp4.zero_read = 0;
        }
    } else {
        g_mp4.zero_read = 0;
    }
    return 0;
}

/* ============================================================================
 * 零拷贝共享输出：解码/重排/putmap 放到 "ui" 任务
 *
 * fb5 是 fb_num=2 的双缓冲，两块显存分别交给解码器当"当前帧"和"参考帧"。
 * fbvirtual 在 fr_num<=1 的 replay 模式下不做所有权仲裁，且 LVGL 的视频 img
 * 在任意重绘都会读 fb5；因此解码任务绝不能与 ui 任务并发写 fb5。这里沿用
 * kid_wt_video_h264.c 的做法：mp4_player 任务只做解复用/读卡/转换，把
 * "喂解码器 + 排空 DPB + 重排 + putmap" 通过 Q_CALLBACK 投到 ui 任务并等待，
 * 使生产者与消费者按任务串行。
 * ============================================================================ */

/* ui 侧：把当前单元喂进解码器直到推出一帧/消费完。不碰文件 IO。 */
static int mp4_player_step_body(void)
{
    int ret;

    /* DPB 里可能还有延迟输出的画面 */
    {
        int pushed = mp4_player_push_picture();
        if (pushed < 0) {
            return -1;
        }
        if (pushed > 0) {
            return 1;
        }
    }

    for (;;) {
        if (g_mp4.exit_flag) {
            return -1;
        }
        if (g_mp4.cur_buf == NULL || g_mp4.cur_off >= g_mp4.cur_len) {
            return 0;       /* 需要 worker 取下一个单元 */
        }
        ret = mp4_player_decode_once();
        if (ret != 0) {
            return ret;
        }
    }
}

/* ui 侧：首次解码前建立共享输出（getmap 两块显存 + 注册外部当前帧）。 */
static int mp4_player_ext_setup_ui(void)
{
    u8 *curr = NULL;
    u8 *ref = NULL;
    u32 slot_size = 0;

    if (g_mp4.ref_alloc_size == 0) {
        return -1;
    }
    if (ani_sink_ext_setup(&g_mp4.sink, g_mp4.ref_alloc_size,
                           &curr, &ref, &slot_size) != 0) {
        return -1;
    }
    if (video_1_set_output_buffer(g_mp4.dec, curr, slot_size) != 0) {
        log_error("set_output_buffer(%p,%u) failed", curr, (unsigned)slot_size);
        ani_sink_ext_reset(&g_mp4.sink);
        return -1;
    }

    g_mp4_ref_slot = ref;
    g_mp4_ref_taken = 0;
    g_mp4.ext_curr = curr;
    g_mp4.ext_ref = ref;
    g_mp4.ext_slot_size = slot_size;
    g_mp4.ext_active = 1;
    log_info("ext output on: curr=%p ref=%p slot=%u ref_alloc=%u",
             curr, ref, (unsigned)slot_size, (unsigned)g_mp4.ref_alloc_size);
    return 0;
}

static void mp4_player_ui_job_fn(int arg)
{
    int ret;

    /* 残留的旧会话 job（worker 被强杀后仍在队列里）：直接返回, 不碰任何
     * g_mp4 状态, 尤其不能清掉新会话的 ui_job_busy。 */
    if ((u32)arg != g_mp4.session_gen) {
        return;
    }

    if (g_mp4.exit_flag) {
        g_mp4.ui_job_result = -1;
        goto out;
    }
    if (!g_mp4.ext_active) {
        if (mp4_player_ext_setup_ui() != 0) {
            g_mp4.ui_job_result = -2;   /* ext 不可用, worker 回退拷贝路径 */
            goto out;
        }
    }
    ret = mp4_player_step_body();
    g_mp4.ui_job_result = ret;

out:
    /* 先写 result 再清 busy; worker 只在 busy==0 后读 result。
     * 两个字段都是 volatile, 编译器不会重排这两次访问。 */
    g_mp4.ui_job_busy = 0;
}

/* worker 侧：投递一个 ui 解码 job 并有界等待。 */
static int mp4_player_run_ui_job(void)
{
    int msg[3];
    int i;

    /* 已经处于 ui 任务（例如非 defer 的同步首帧）时直接内联，避免自投递死锁。 */
    if (strcmp(os_current_task(), "ui") == 0) {
        mp4_player_ui_job_fn((int)g_mp4.session_gen);
        return g_mp4.ui_job_result;
    }

    g_mp4.ui_job_busy = 1;
    g_mp4.ui_job_result = -100;
    msg[0] = (int)mp4_player_ui_job_fn;
    msg[1] = 1;
    msg[2] = (int)g_mp4.session_gen;

    /* ui 队列与按键/RPC 共用，瞬时满会导致 post 失败；有界重试而不是直接
     * 判死整个文件（kid_wt 同样对 post 做重试）。 */
    for (i = 0; i < 50; i++) {
        if (os_taskq_post_type("ui", Q_CALLBACK, 3, msg) == 0) {
            break;
        }
        if (g_mp4.exit_flag) {
            g_mp4.ui_job_busy = 0;
            return -1;
        }
        os_time_dly(1);
    }
    if (i >= 50) {
        g_mp4.ui_job_busy = 0;
        log_error("post ui decode job failed after retries");
        return -1;
    }
    g_mp4.ui_jobs_used = 1;

    for (i = 0; i < 200; i++) {         /* 200 x 1 tick ≈ 2 s 上限 */
        if (!g_mp4.ui_job_busy) {
            return g_mp4.ui_job_result;
        }
        os_time_dly(1);
    }
    log_error("ui decode job timeout");
    return -1;
}

/* worker 侧：ext 模式的步进。文件 IO/解复用留在 worker，解码在 ui。 */
static int mp4_player_step_legacy(void);

static int mp4_player_step_ext(void)
{
    int ret;

    g_mp4.last_dec_us = 0;
    g_mp4.last_demux_us = 0;
    g_mp4.last_sink_us = 0;

    for (;;) {
        if (g_mp4.exit_flag) {
            return -1;
        }
        if (g_mp4.cur_buf == NULL || g_mp4.cur_off >= g_mp4.cur_len) {
            ret = mp4_player_next_unit();
            if (ret <= 0) {
                return ret;
            }
            /* 喂解码器前先看本单元自带的 in-band SPS：零拷贝要求整个会话
             * coded 恒定 320x240/无裁剪。首帧不一致就禁用 ext(尚未注册)；
             * 中途改变则干净地终止本文件, 避免解码器写进 ext 后才发现。 */
            if (g_mp4.ext_requested) {
                u32 uw = 0;
                u32 uh = 0;
                int uc = 0;
                int sr = mp4_annexb_sps_in_buffer(g_mp4.cur_buf, g_mp4.cur_len,
                                                  &uw, &uh, &uc);

                if (sr == 1 && (uw != 320u || uh != 240u || uc != 0)) {
                    if (!g_mp4.ext_active) {
                        g_mp4.ext_requested = 0;
                        g_mp4.ext_disabled = 1;
                        log_warn("in-band SPS %ux%u crop=%d, zero-copy disabled",
                                 (unsigned)uw, (unsigned)uh, uc);
                        return mp4_player_step_legacy();
                    }
                    log_error("mid-stream SPS %ux%u crop=%d unsupported, abort",
                              (unsigned)uw, (unsigned)uh, uc);
                    return -1;
                }
                if (sr < 0 && !g_mp4.ext_active) {
                    /* 解析不了 in-band SPS: 保守关闭零拷贝。 */
                    g_mp4.ext_requested = 0;
                    g_mp4.ext_disabled = 1;
                    log_warn("in-band SPS parse failed, zero-copy disabled");
                    return mp4_player_step_legacy();
                }
            }
            continue;       /* repeat 重绕时 cur_buf 仍为 NULL, 重新取单元 */
        }

        ret = mp4_player_run_ui_job();
        if (ret == -2) {
            /* 显存块不够大/布局不符：本次会话回退普通拷贝路径。 */
            g_mp4.ext_disabled = 1;
            g_mp4.ext_requested = 0;
            g_mp4_ref_slot = NULL;
            log_warn("ext output unavailable, fallback to copy path");
            return mp4_player_step_legacy();
        }
        if (ret != 0) {
            return ret;     /* 1 = 推出画面, <0 = 致命 */
        }
    }
}

/* 解码直到推出一帧。1 = 已推，0 = 结束，<0 = 致命。 */
static int mp4_player_step_legacy(void)
{
    int ret;

    g_mp4.last_dec_us = 0;
    g_mp4.last_demux_us = 0;
    g_mp4.last_sink_us = 0;

    /* DPB 里可能还有延迟输出的画面 */
    {
        int pushed = mp4_player_push_picture();
        if (pushed < 0) {
            return -1;
        }
        if (pushed > 0) {
            return 1;
        }
    }

    for (;;) {
        if (g_mp4.exit_flag) {
            return -1;
        }

        if (g_mp4.cur_buf == NULL || g_mp4.cur_off >= g_mp4.cur_len) {
            ret = mp4_player_next_unit();
            if (ret <= 0) {
                return ret;
            }
            continue;
        }

        ret = mp4_player_decode_once();
        if (ret != 0) {
            return ret;
        }
    }
}

static int mp4_player_step(void)
{
    if (g_mp4.ext_requested && !g_mp4.ext_disabled) {
        return mp4_player_step_ext();
    }
    return mp4_player_step_legacy();
}

static void mp4_player_task(void *priv)
{
    u32 t0;
    u32 elapsed;
    int ret;

    g_mp4.running = 1;

    while (!g_mp4.exit_flag) {
        if (g_mp4.paused) {
            mp4_player_stat_reset();
            wdt_clear();
            os_time_dly(MP4_PAUSE_TICKS);
            continue;
        }

        /* 暂停恢复：把基准重锚到当前帧, 避免恢复瞬间快进去追暂停期间的时间
         * (对齐 AVI video_resume_rebase, 不丢帧也不快进)。音频映射同时作废,
         * 下一帧按恢复后的音频时钟位置重新对齐。 */
        if (g_mp4.resume_rebase) {
            g_mp4.resume_rebase = 0;
            g_mp4.base_ms = sys_timer_get_ms() - g_mp4.pace_pts_ms;
            g_mp4.audio_ref_ok = 0;
            g_mp4.align_origin = 0;     /* 恢复: 以当前音频位置重锚, 不回原点 */
            g_mp4.align_rewind = 0;
            g_mp4.audio_stalled = 0;
        }

        t0 = sys_timer_get_ms();
        ret = mp4_player_step();
        if (ret < 0) {
            if (g_mp4.exit_flag) {
                log_info("playback stopped by close");
            } else {
                g_mp4.ended_by_error = 1;
                log_error("playback aborted (%u frames, %u errors)", g_mp4.frames, g_mp4.errors);
            }
            break;
        }
        if (ret == 0) {
            break;      /* repeat == 0：停在最后一帧 */
        }

        elapsed = sys_timer_get_ms() - t0;
        log_debug("step cost=%ums budget=%ums", (unsigned)elapsed, (unsigned)g_mp4.frame_ms);
        /* 节拍等待结束到本帧上屏完成的时间 = 实测解码+上屏耗时, 供帧率过高的告警打印。 */
        g_mp4.pace_busy_ms = sys_timer_get_ms() - g_mp4.pace_ready_ms;
        /* 节拍等待/供给不足重锚都在 mp4_player_wait_target()（取样后、解码前）完成,
         * 不在这里补睡: 否则解码已超一帧时还会再等一个 frame_ms, 播放变成
         * frame_ms+decode, 被独立时钟的音频越拉越远。这里不做 AVI 式丢帧:
         * H.264 迟到帧仍要解码做参考, 且 ext 零拷贝已把解码帧直接写进可见 fb。 */
        wdt_clear();
    }

    mp4_player_stat_report();
    log_info("task exit (%u frames, %u errors)", g_mp4.frames, g_mp4.errors);
    g_mp4.running = 0;
    os_task_del_res(OS_TASK_SELF);
}

/* 释放顺序：先停音频（它还握着 demux），再拆解码器/sink/缓冲/文件。
 * 解码器必须先于 sink 拆除：ext 模式下参考帧/当前帧就是 fb5 的两块显存，
 * 必须活到 video_1_deinit() 返回。 */
static void mp4_player_release(void)
{
    mp4_audio_stop();

    if (g_mp4.dec) {
        /* init 失败的解码器只释放实例，不能再 deinit（与 ANI 的 err_dec 同策略） */
        if (g_mp4.dec_inited) {
            video_1_deinit(g_mp4.dec);
            g_mp4.dec_inited = 0;
        }
        video_1_free(g_mp4.dec);
        g_mp4.dec = NULL;
    }
    /* 解码器已拆, 参考帧槽不再被引用; 分配器不能再把 fb 显存当堆块释放。 */
    g_mp4_ref_slot = NULL;
    g_mp4_ref_taken = 0;
    g_mp4.ext_active = 0;

    if (g_mp4.sink.ctx) {
        ani_sink_close(&g_mp4.sink);
    }
    mp4_annexb_exit(&g_mp4.annexb);
    if (g_mp4.raw) {
        mp4_mem_free(g_mp4.raw);
        g_mp4.raw = NULL;
    }
    if (g_mp4.fp) {
        mp4_file_close(g_mp4.fp);
        g_mp4.fp = NULL;
    }
    if (g_mp4.demux) {
        mp4_demux_close(g_mp4.demux);
        g_mp4.demux = NULL;
    }
}

static void mp4_player_log_info(const char *path)
{
    /* 拆两行：SDK 日志单条最多 14 个参数 */
    log_info("open %s: %u B, %ums, v #%u %ux%u %u smp ts=%u ls=%u%s",
             path, (unsigned)g_mp4.info.file_size, (unsigned)g_mp4.info.duration_ms,
             (unsigned)g_mp4.info.video_track, g_mp4.info.width, g_mp4.info.height,
             (unsigned)g_mp4.info.video_samples, (unsigned)g_mp4.info.video_timescale,
             (unsigned)g_mp4.info.length_size,
             (g_mp4.info.unsupported & MP4_DEMUX_MP3_FALLBACK) ? " (mp3 fallback)" : "");
    log_info("audio #%d %s %u Hz %u ch %u smp",
             (g_mp4.info.audio_track == MP4_DEMUX_TRACK_NONE) ? -1 : (int)g_mp4.info.audio_track,
             (g_mp4.info.audio_codec == MP4_AUDIO_MP3) ? "mp3" :
             (g_mp4.info.audio_codec == MP4_AUDIO_AAC) ? "aac" : "none",
             (unsigned)g_mp4.info.audio_sample_rate, (unsigned)g_mp4.info.audio_channels,
             (unsigned)g_mp4.info.audio_samples);
}

/* 解复用 + 视频读句柄 + raw/annexb 缓冲。 */
static int mp4_player_open_media(const struct mp4_player_cfg *cfg)
{
    const u8 *params;
    u32 param_len = 0;
    int ferr = VIDEO_PLAYER_OK;
    int ret;

    g_mp4.demux = mp4_demux_open(cfg->path, &ret);
    if (g_mp4.demux == NULL) {
        log_error("demux open: %s (%s)", video_player_err_str(ret), cfg->path);
        return ret;
    }
    mp4_demux_get_info(g_mp4.demux, &g_mp4.info);
    mp4_player_log_info(cfg->path);

    /* 无 PSRAM 时 DPB 走内部堆，且 fb5 只有 320x240 显示区。按宏块数限幅：
     * 320x240=300 / 352x288=396 可解；VGA=1200(DPB ~1MB)在 1MB 内部 SRAM 上
     * 必然失败。提前拒绝，交给上层按坏文件跳过，避免反复申请大块内存。 */
#if !TCFG_PSRAM_DEV_ENABLE
    {
        u32 mbs = (((u32)g_mp4.info.width + 15u) / 16u) *
                  (((u32)g_mp4.info.height + 15u) / 16u);

        if (mbs > MP4_MAX_PIC_MBS) {
            log_error("unsupported size %ux%u (%u MBs > %u), need PSRAM",
                      g_mp4.info.width, g_mp4.info.height,
                      (unsigned)mbs, (unsigned)MP4_MAX_PIC_MBS);
            return VIDEO_PLAYER_ERR_CODEC;
        }
    }
#endif

    /* 视频样本读句柄（音频线程用自己的一份，避免共享 seek 位置） */
    g_mp4.fp = mp4_file_open(cfg->path, MP4_FILE_CACHE_SIZE, &ferr);
    if (g_mp4.fp == NULL) {
        /* mp4_file_open 直接返回统一错误码，无需再映射。 */
        return ferr;
    }

    g_mp4.raw_cap = g_mp4.info.video_max_sample;
    g_mp4.raw = (u8 *)mp4_mem_alloc(g_mp4.raw_cap);
    if (g_mp4.raw == NULL) {
        return VIDEO_PLAYER_ERR_NO_MEM;
    }

    params = mp4_demux_param_sets(g_mp4.demux, &param_len);
    if (mp4_annexb_params_cabac(params, param_len)) {
        /* TinyH264 只支持 CAVLC（Baseline）；Main/High 档 CABAC 码流解不出，
         * 提前拒绝，避免进解码循环后每帧刷 decode ret 3。 */
        log_error("codec unsupported: CABAC (need baseline/CAVLC)");
        return VIDEO_PLAYER_ERR_CODEC;
    }
    /* 零拷贝共享输出的几何以 SPS 为准（容器 stsd 可能是显示尺寸，且同宏块数
     * 的 240x320 竖屏与 320x240 容器尺寸无法区分）。解析失败/带裁剪都不启用。 */
    if (cfg->ext_output) {
        int has_crop = 0;

        g_mp4.sps_ok = (mp4_annexb_params_sps_size(params, param_len,
                        &g_mp4.sps_w, &g_mp4.sps_h, &has_crop) == 0);
        g_mp4.sps_crop = (u8)(has_crop ? 1 : 0);
        if (!g_mp4.sps_ok) {
            log_warn("SPS size parse failed, zero-copy disabled");
        } else {
            log_info("SPS coded %ux%u crop=%u", (unsigned)g_mp4.sps_w,
                     (unsigned)g_mp4.sps_h, (unsigned)g_mp4.sps_crop);
        }
    }
    ret = mp4_annexb_init(&g_mp4.annexb, g_mp4.info.video_max_sample,
                          g_mp4.info.length_size, params, param_len);
    if (ret != VIDEO_PLAYER_OK) {
        log_error("annexb init %s(%d) (max=%u params=%u)", video_player_err_str(ret), ret,
                  (unsigned)g_mp4.info.video_max_sample, (unsigned)param_len);
        return VIDEO_PLAYER_ERR_NO_MEM;
    }
    log_debug("media ready: raw_cap=%u length_size=%u params=%u cache=%u",
              (unsigned)g_mp4.raw_cap, (unsigned)g_mp4.info.length_size,
              (unsigned)param_len, (unsigned)MP4_FILE_CACHE_SIZE);
    return VIDEO_PLAYER_OK;
}

/* 硬解码器 + fb 直写 sink。 */
static int mp4_player_open_pipeline(const struct mp4_player_cfg *cfg)
{
    struct ani_sink_cfg scfg;
    u8 use_ext = 0;
    int ret;

    /* video_1_register_alloc() 进程级全局，无注销接口。每次 open 都重装一次：
     * 若之前有 ANI/对讲等模块注册过自己的分配器，本次 MP4 的参考帧槽分配
     * 必须回到我们的包装器上（重复注册是幂等的）。 */
    video_1_register_alloc(mp4_player_dec_alloc, mp4_player_dec_free);
    g_mp4.dec = video_1_alloc();
    if (g_mp4.dec == NULL) {
        log_error("video_1_alloc failed");
        return VIDEO_PLAYER_ERR_DEC_ALLOC;
    }
    if (video_1_init(g_mp4.dec) != 0) {
        log_error("video_1_init failed");
        return VIDEO_PLAYER_ERR_DEC_INIT;
    }
    g_mp4.dec_inited = 1;

    /* 零拷贝共享输出仅用于 fb 模式；callback 模式不打开 fb。 */
    if (cfg->frame_cb) {
        use_ext = 0;
    } else if (cfg->ext_output && cfg->width == 320 && cfg->height == 240 &&
               g_mp4.sps_ok && g_mp4.sps_w == 320 && g_mp4.sps_h == 240 &&
               !g_mp4.sps_crop) {
        u32 mbs = (g_mp4.sps_w / 16u) * (g_mp4.sps_h / 16u);

        /* 解码器内部参考帧的分配请求: picSizeInMbs*384 + 32 + 15(对齐余量)。 */
        g_mp4.ref_alloc_size = mbs * 384u + 32u + 15u;
        use_ext = 1;
    }
    g_mp4.ext_requested = use_ext;

    memset(&scfg, 0, sizeof(scfg));
    if (cfg->frame_cb) {
        scfg.mode = ANI_SINK_MODE_CALLBACK;
        scfg.frame_cb = cfg->frame_cb;
        scfg.user = cfg->frame_user;
        scfg.buf_num = cfg->frame_buf_num;
    } else {
        scfg.mode = ANI_SINK_MODE_FB_DIRECT;
        scfg.width = cfg->width;
        scfg.height = cfg->height;
        scfg.fb_name = cfg->fb_name;
        scfg.ext_output = use_ext;
    }
    ret = ani_sink_create(&g_mp4.sink, &scfg);
    if (ret != 0) {
        return ret;
    }
    /* 外部帧缓冲下限见 docs/external_frame_buffer.md：w*h*3/2 + 32 B。
     * 注意无法用 video_1_get_output_buffer_size() 预检：第一次 decode 前
     * picSizeInMbs 还是 0，运行时由 ext_setup + 解码库自行校验。 */
    log_debug("pipeline: sink %s %ux%u ext=%u, out_buf >= %u",
              cfg->frame_cb ? "(callback)" : cfg->fb_name,
              cfg->width, cfg->height, (unsigned)use_ext,
              (unsigned)(cfg->width * cfg->height * 3u / 2u + 32u));
    return VIDEO_PLAYER_OK;
}

/* 音频失败不阻塞视频（无音轨/编码不支持都走这里）。 */
static void mp4_player_open_audio(const struct mp4_player_cfg *cfg)
{
    struct mp4_audio_cfg acfg;
    int ret;

    memset(&acfg, 0, sizeof(acfg));
    acfg.demux = g_mp4.demux;
    acfg.path = cfg->path;
    acfg.repeat = cfg->repeat;
    ret = mp4_audio_start(&acfg);
    if (ret == VIDEO_PLAYER_OK) {
        g_mp4.audio_on = 1;
    } else {
        log_warn("audio off (%s)", video_player_err_str(ret));
    }
}

int mp4_player_open(const struct mp4_player_cfg *cfg)
{
    int ret;

    if (cfg == NULL || cfg->path == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    if (g_mp4.opened) {
        log_warn("already opened");
        return VIDEO_PLAYER_ERR_STATE;
    }

    memset(&g_mp4, 0, sizeof(g_mp4));
    g_mp4_ref_slot = NULL;
    g_mp4_ref_alloc_size = 0;
    g_mp4_ref_taken = 0;
    mp4_audio_reset();
    g_mp4.session_gen = ++g_mp4_session_seq;
    g_mp4.repeat = cfg->repeat;
    g_mp4.frame_ms = MP4_FRAME_MS_DEFAULT;
    g_mp4.stat_t0_us = (u32)jiffies_usec();

    ret = mp4_player_open_media(cfg);
    if (ret != VIDEO_PLAYER_OK) {
        goto err;
    }
    ret = mp4_player_open_pipeline(cfg);
    if (ret != VIDEO_PLAYER_OK) {
        goto err;
    }

    /* 预解首帧，start() 不至于开在空白区（step 返回 1 = 成功，与 VIDEO_PLAYER_OK=0 不同）。
     * defer_first_frame: 首帧改由 8KB 的 mp4_player 任务去解，避免 TinyH264 软解深
     * 调用链在 app_core(3KB 栈)上爆栈；错误由任务置 ended_by_error 后上报。 */
    if (!cfg->defer_first_frame) {
        ret = mp4_player_step();
        if (ret <= 0) {
            log_error("first frame decode failed");
            ret = VIDEO_PLAYER_ERR_DEC_FRAME;
            goto err;
        }
    }

    if (cfg->audio) {
        if (cfg->audio_defer) {
            if (g_mp4.info.audio_track == MP4_DEMUX_TRACK_NONE) {
                log_info("no audio track, video only");
            } else {
                /* audio_defer: 音频线程等 start() 再起 */
                snprintf(g_mp4.audio_path, sizeof(g_mp4.audio_path), "%s", cfg->path);
                g_mp4.audio_req = 1;
            }
        } else {
            mp4_player_open_audio(cfg);
        }
    }

    g_mp4.opened = 1;
    log_info("opened: repeat=%d audio=%u%s max_sample=%u", cfg->repeat,
             (unsigned)g_mp4.audio_on,
             (cfg->audio_defer && g_mp4.audio_req) ? "(defer)" : "",
             (unsigned)g_mp4.info.video_max_sample);
    return VIDEO_PLAYER_OK;

err:
    mp4_player_release();
    memset(&g_mp4, 0, sizeof(g_mp4));
    g_mp4_ref_slot = NULL;
    g_mp4_ref_alloc_size = 0;
    g_mp4_ref_taken = 0;
    return ret;
}

/* audio_defer: start() 时起音频线程 */
static void mp4_player_start_deferred_audio(void)
{
    struct mp4_audio_cfg acfg;
    int ret;

    if (!g_mp4.audio_req || g_mp4.audio_on) {
        return;
    }
    g_mp4.audio_req = 0;
    memset(&acfg, 0, sizeof(acfg));
    acfg.demux = g_mp4.demux;
    acfg.path = g_mp4.audio_path;
    acfg.repeat = g_mp4.repeat;
    ret = mp4_audio_start(&acfg);
    if (ret == VIDEO_PLAYER_OK) {
        g_mp4.audio_on = 1;
    } else {
        log_warn("audio off (%s)", video_player_err_str(ret));
    }
}

int mp4_player_start(void)
{
    int ret;

    if (!g_mp4.opened) {
        return VIDEO_PLAYER_ERR_STATE;
    }
    if (g_mp4.running) {
        return 0;
    }

    g_mp4.exit_flag = 0;
    mp4_player_stat_reset();
    /* 绝对时间轴从任务启动时刻起算; 首帧由 pace_first 重锚到当前帧。
     * 有音频时以音频播放时钟为主时钟(见 mp4_player_wait_target), 无音频退回墙钟。
     * 只有 start() 之后才按节拍等待, open() 预解首帧不会等待。 */
    mp4_player_start_deferred_audio();
    g_mp4.base_ms = sys_timer_get_ms();
    g_mp4.pace_first = 1;
    g_mp4.pace_rewind = 0;
    g_mp4.pace_active = 1;
    g_mp4.audio_ref_ok = 0;
    g_mp4.align_origin = 1;     /* 首帧按媒体原点对齐音频 */
    g_mp4.align_rewind = 0;
    g_mp4.last_audio_pos_ms = 0;
    g_mp4.pace_late_run = 0;
    g_mp4.pace_ready_ms = sys_timer_get_ms();
    g_mp4.pace_busy_ms = 0;
    g_mp4.audio_prog_ms = sys_timer_get_ms();
    g_mp4.audio_prog_pos = 0;
    g_mp4.audio_stalled = 0;
    g_mp4.running = 1;      /* 先占住单实例，再建任务 */
    ret = task_create(mp4_player_task, NULL, MP4_TASK_NAME);
    if (ret != 0) {
        g_mp4.running = 0;
        g_mp4.pace_active = 0;
        g_mp4.pace_first = 0;
        g_mp4.pace_rewind = 0;
        log_error("task create failed (%d)", ret);
        return VIDEO_PLAYER_ERR_TASK;
    }
    g_mp4.task_created = 1;
    return VIDEO_PLAYER_OK;
}

int mp4_player_pause(void)
{
    if (!g_mp4.opened) {
        return VIDEO_PLAYER_ERR_STATE;
    }
    g_mp4.paused = 1;
    if (g_mp4.audio_on) {
        mp4_audio_set_paused(1);    /* 只停视频会让音轨继续跑, 恢复后永久不同步 */
    }
    return VIDEO_PLAYER_OK;
}

int mp4_player_resume(void)
{
    if (!g_mp4.opened) {
        return VIDEO_PLAYER_ERR_STATE;
    }
    if (g_mp4.repeat == 0 && !g_mp4.running) {
        return VIDEO_PLAYER_ERR_STATE;
    }
    g_mp4.paused = 0;
    /* 恢复后由任务把基准重锚到当前帧, 避免快进追暂停期间的时间轴。 */
    if (g_mp4.pace_active) {
        g_mp4.resume_rebase = 1;
    }
    if (g_mp4.audio_on) {
        mp4_audio_set_paused(0);
    }
    return VIDEO_PLAYER_OK;
}

/* close 前把已投递但未执行的 ui 解码 job 排空（FIFO 保证它先于本 barrier）。
 * 否则 worker 被强杀后, 残留 job 会在 g_mp4 清零后继续访问, 造成 UAF。 */
static volatile u32 g_mp4_ui_barrier_gen;

static void mp4_player_ui_barrier_fn(int gen)
{
    /* 只认本会话的 barrier；旧会话残留回调不写全局。 */
    if ((u32)gen != g_mp4.session_gen) {
        return;
    }
    g_mp4_ui_barrier_gen = (u32)gen;
}

static int mp4_player_ui_barrier(void)
{
    static u32 gen_seq;
    int msg[3];
    u32 gen;
    int i;

    gen = ++gen_seq;
    msg[0] = (int)mp4_player_ui_barrier_fn;
    msg[1] = 1;
    msg[2] = (int)g_mp4.session_gen;
    if (os_taskq_post_type("ui", Q_CALLBACK, 3, msg)) {
        log_error("post ui barrier failed");
        return -1;
    }
    /* 等待时间必须大于 worker 的 job 等待上限(2s), 保证再慢的 job 也能先跑完。 */
    for (i = 0; i < 300; i++) {         /* 3 s 上限 */
        if (g_mp4_ui_barrier_gen == (u32)g_mp4.session_gen) {
            return 0;
        }
        os_time_dly(1);
    }
    log_error("ui barrier timeout");
    return -1;
}

int mp4_player_close(void)
{
    u32 wait = 0;

    if (!g_mp4.opened) {
        return VIDEO_PLAYER_ERR_STATE;
    }

    g_mp4.exit_flag = 1;
    /* 任务没建成功时 xTaskGetHandle() 为空, os_task_del_req() 永远返回 0(不是
     * OS_TASK_NOT_EXIST), 原循环会死等。只有确实建过任务才进等待循环。 */
    if (g_mp4.task_created) {
        while (OS_TASK_NOT_EXIST != os_task_del_req(MP4_TASK_NAME)) {
            if (++wait > MP4_CLOSE_WAIT_TICKS) {
                /* 任务卡在解码/读卡里: 不能为了等它把 app_core 永久挂住。
                 * 与音频线程的超时强杀策略一致, 超时后强制删除任务再释放资源。 */
                log_error("close: task stuck %u ticks, force delete", (unsigned)wait);
                os_task_del(MP4_TASK_NAME);
                break;
            }
            if ((wait & 0x3F) == 0) {
                wdt_clear();
                log_warn("close: task still exiting (%u)", (unsigned)wait);
            }
            os_time_dly(1);
        }
        g_mp4.task_created = 0;
    }
    g_mp4.running = 0;

    /* ext 模式的解码/putmap 跑在 ui 任务上：等队列里残留的 job 执行完再拆。
     * video_dec 的停播在 app_core 上；ui 上的 stop 只来自 JLUI 路径(不使用 ext)。 */
    if (g_mp4.ui_jobs_used) {
        if (strcmp(os_current_task(), "ui") == 0) {
            log_error("close on ui with ext jobs, leak session to avoid UAF");
            mp4_audio_stop();
            g_mp4.running = 0;
            g_mp4.opened = 0;
            return VIDEO_PLAYER_OK;
        }
        if (mp4_player_ui_barrier() != 0) {
            /* 仍可能有 job 在跑/排队: 现在释放 decoder/sink/annexb 会被残留
             * 回调踩到(UAF)。宁可有界泄漏, 也不释放后崩溃。 */
            log_error("close: ui decode job still pending, leak session to avoid UAF");
            mp4_audio_stop();
            g_mp4.running = 0;
            g_mp4.opened = 0;
            g_mp4.exit_flag = 1;
            return VIDEO_PLAYER_OK;
        }
    }

    mp4_player_release();

    log_info("closed (%u frames, %u errors), mem live=%u",
             g_mp4.frames, g_mp4.errors, mp4_mem_live());
    memset(&g_mp4, 0, sizeof(g_mp4));
    g_mp4_ref_slot = NULL;
    g_mp4_ref_alloc_size = 0;
    g_mp4_ref_taken = 0;
    mp4_audio_reset();
    return VIDEO_PLAYER_OK;
}

int mp4_player_is_running(void)
{
    return g_mp4.running && !g_mp4.exit_flag;
}

int mp4_player_ended_with_error(void)
{
    return g_mp4.ended_by_error;
}

void mp4_player_get_stats(struct video_player_stats *st)
{
    if (st == NULL) {
        return;
    }
    st->seq = g_mp4.pub_seq;
    st->frames = g_mp4.frames;
    st->errors = g_mp4.errors + mp4_audio_errors();
    st->win_frames = g_mp4.pub_win_frames;
    st->dec_avg_us = g_mp4.pub_dec_avg_us;
    st->dec_max_us = g_mp4.pub_dec_max_us;
    st->demux_avg_us = g_mp4.pub_demux_avg_us;
    st->sink_avg_us = g_mp4.pub_sink_avg_us;
    st->sink_blit_avg_us = g_mp4.pub_blit_avg_us;
    st->fps10 = g_mp4.pub_fps10;
    st->coded_w = g_mp4.pub_cw;
    st->coded_h = g_mp4.pub_ch;
    st->disp_w = g_mp4.pub_dw;
    st->disp_h = g_mp4.pub_dh;
    st->frame_ms = g_mp4.frame_ms;
}

/* 当前播放位置/总时长(ms)。未打开返回 VIDEO_PLAYER_ERR_STATE；输出可为 NULL。 */
int mp4_player_get_progress(u32 *cur_ms, u32 *total_ms)
{
    u32 total;
    u32 cur;

    if (!g_mp4.opened) {
        return VIDEO_PLAYER_ERR_STATE;
    }
    total = g_mp4.info.duration_ms;
    cur = g_mp4.last_pts_ms;
    if (total && cur > total) {
        cur = total;
    }
    if (cur_ms) {
        *cur_ms = cur;
    }
    if (total_ms) {
        *total_ms = total;
    }
    return 0;
}

/* ------------------------- 通用播放源接口适配 -------------------------
 * 与 video_src_ani 同接口，UI 只改一处宏即可切换后端。 */
static int mp4_src_open(const struct video_player_cfg *cfg)
{
    struct mp4_player_cfg pcfg;

    if (cfg == NULL || cfg->path == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }

    memset(&pcfg, 0, sizeof(pcfg));
    pcfg.path = cfg->path;
    pcfg.fb_name = cfg->fb_name;
    pcfg.width = cfg->width;
    pcfg.height = cfg->height;
    pcfg.repeat = cfg->repeat;
    pcfg.audio = cfg->audio;

    return mp4_player_open(&pcfg);
}

const struct video_player_src video_src_mp4 = {
    .name = "mp4",
    .open = mp4_src_open,
    .start = mp4_player_start,
    .stop = mp4_player_close,
    .get_stats = mp4_player_get_stats,
    .err_str = video_player_err_str,
};
