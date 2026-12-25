/**
 * @brief  KWT Video H264 — full-duplex H264 intercom video.
 *
 *         The persisted pairing role (CFG_KWT_MASTER_ROLE_INFO via syscfg_read)
 *         still selects BT paging/reconnect behaviour, but media residency is
 *         no longer role-gated: during an intercom session both encode and
 *         decode run on every device.
 *
 *         Both roles:
 *           app_camera_open -> app_camera_src_open (VI + VPSS group)
 *             -> VPSS OFFLINE 320x240 NV12 channel
 *             -> MPI VENC SOFT_264 (manual feed)
 *             -> vstream_send_frame(VSTREAM_H264_TYPE_VIDEO)
 *           plus a local camera PIP: the same VPSS NV12 frame is 4x-decimated
 *           into fb6 (software fb_draw producer) before it is released.
 *
 *         Both roles also decode the remote stream:
 *           vstream_recv_acquire_frame(VIDEO_FRAME)
 *             -> video_1_* (TinyH264) software decode
 *             -> I420 -> NV12 -> fb5 (software fb_draw producer)
 *
 *         Both code paths are linked and started on both images. The previous
 *         half-duplex XOR (master encodes only / slave decodes only) was a
 *         memory workaround; the current buffer sizes (VPSS single frame,
 *         20 KiB VENC ring, 17.5 KiB sender queue, fb5-shared decoder output)
 *         are sized for the full-duplex working set.
 *
 *         Decode deliberately does NOT go through MPI VDEC: on this board
 *         TCFG_PSRAM_DEV_ENABLE==0, and mpi_vdec_h264_malloc routes every
 *         TinyH264 allocation to malloc_psram() unconditionally
 *         (lib/video/mpi/vdec/mpi_vdec_soft_h264.c:55-67) — with a zero-length
 *         PSRAM heap that returns a bogus non-NULL pointer.  The video_1_* path
 *         used here registers its own allocator that honours
 *         TCFG_PSRAM_DEV_ENABLE, mirroring
 *         apps/watch/screen_mirror/screen_mirror_bt_h264.c:729-784.
 */

#include "system/includes.h"
#include "app_config.h"
#include "app_camera_mpi.h"
#include "app_camera_mpi_priv.h"   /* app_camera_src_open/close, ctx->vpss_grp */
#include "mpi_common.h"
#include "mpi_sys.h"
#include "mpi_vpss.h"
#include "mpi_venc.h"
#include "vstream_common.h"
#include "kid_wt_app.h"           /* kwt_get_spp_connect() */
#include "kid_mem_dbg.h"          /* KWT_MEM_STATS — heap marker at each alloc step */
#include "video_1_decode_api.h"   /* video_1_* software H264 decoder */
#include "lvgl_video_init.h"
#include "lv_port_video_disp.h"   /* lv_port_video_disp_get_instance_by_fb_index() */
#include "asm/dcache.h"           /* DcuFlushinvRegion — flush CPU-written fb */
#include "fb.h"                   /* fb_draw_open/getmap/putmap/close */


#define LOG_TAG             "[KWT_H264]"
#define LOG_ERROR_ENABLE
//#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#if TCFG_VSTREAM_TRANSFER && KWT_USE_H264
#include "kid_wt_video_common.h"
#include "vstream_cmd.h"

extern u32 timer_get_ms(void);

typedef struct {
    void *dec_storage;      /* video_1_alloc() handle */
    u8    decoder_inited;
    void *fb5_draw;         /* fb_draw producer handle for fb5 */
    u8    exit_flag;        /* signal worker thread to stop */
    int   is_running;       /* worker thread created */
    /* 解码器外部"当前重建帧"缓冲(= fb5 的 map.baddr)。注册成功后解码器
     * 直接写 fb5, 省掉一帧内部内存; 失败则走内部帧 + I420->NV12 转换。
     * 所有权: fb_draw_getmap() 后缓冲归应用, 解码器可写; fb_draw_putmap()
     * 后归 UI, 解码器不再写。每次解码都包在这个窗口里。 */
    u8   *ext_buf;
    u32   ext_buf_size;
    u8    ext_buf_active;
    struct fb_map_user ext_map;     /* 当前持有的 map(attach 后到首次解码) */
    u8    ext_map_held;
    u32   ext_w, ext_h;             /* 本帧解码尺寸(flush 用) */
    u8    ext_frame_valid;          /* 本次 decode 有新图写进 ext_buf, 需重排 */
} video_intercom_h264_decoder_ctx_t;

typedef struct {
    app_camera_handle_t cam_handle;     /* camera context from app_camera_open() */
    mpi_vpss_grp_t      vpss_grp;       /* cached VPSS group for the worker thread */
    mpi_vpss_chn_t      vpss_chn;       /* VPSS OFFLINE 320x240 NV12 channel */
    mpi_venc_chn_t      venc_chn;       /* SOFT_264 encoder channel */
    u8                  vpss_chn_enabled;
    u8                  venc_started;
    void               *pip_fb_draw;    /* fb_draw producer for the local PIP (fb6) */
    u8                  exit_flag;      /* signal worker thread to stop */
    int                 thread_pid;     /* worker thread handle */
} video_intercom_h264_encoder_ctx_t;

/* xsmt (local camera TX) and recv (remote decode RX) share one module context.
 * They run concurrently, so each direction keeps its own sub-context. */
typedef struct {
    video_intercom_h264_encoder_ctx_t xsmt;
    video_intercom_h264_decoder_ctx_t recv;
} video_intercom_h264_ctx_t;

static video_intercom_h264_ctx_t g_h264_ctx;

/* ============================================================================
 * Purely local full-screen/PIP swap (KEY 4) — no peer protocol, no rebuild,
 * no extra buffer, both devices independent.
 *
 * Swapped layout keeps the remote decode target on fb5 (so the decoder is NOT
 * re-initialised).  Inside the existing single ui-task fb5 ownership window
 * the decode callback additionally:
 *     decode remote -> fb5
 *     I420 -> NV12 in place
 *     decimate fb5 -> fb6 (the remote PIP)
 *     copy the local camera frame into fb5 (full-screen self view)
 *     exactly one flush/putmap for fb5 (+ one for fb6)
 * Because decode and renderer are both the "ui" task, the transient remote
 * picture in fb5 is never sampled by the renderer.
 *
 * The local camera frame is copied in place, so no new buffer is allocated.
 * The encoder worker publishes its currently held VPSS frame (still pristine
 * NV12) to the ui reader under a lease.  mpi_venc_soft264_encode_frame()
 * rewrites that same frame's chroma in place (NV12 -> planar I420) after
 * mpi_venc_send_frame() (lib/video/mpi/venc/mpi_venc_soft264.c:553,435-461),
 * so the lease MUST be closed before send_frame().  That is what bounds the
 * encoder-side wait; the reader itself never blocks the ui task.
 *
 * A throttled local-refresh callback keeps the self view live when the peer
 * is silent (no remote frames -> no decode callback).
 *
 * All fb5/fb6 access stays on the ui task; every entry point re-validates the
 * session epoch and the layout so a queued callback cannot outlive fb5/fb6.
 * ============================================================================ */

#define KWT_BORROW_IDLE        0
#define KWT_BORROW_PUBLISHED   1
#define KWT_BORROW_READER      2
#define KWT_BORROW_WAIT_TICKS  15       /* 150 ms: wait for a reader to arrive */
#define KWT_BORROW_READER_TICKS 500     /* 5 s: a reader is actively copying/decoding */
#define KWT_LOCAL_REFRESH_MS   60u      /* self-view fill-in period */
#define KWT_REMOTE_ACTIVE_MS   300u     /* decode seen within this -> no refresh */

static volatile u8  g_h264_swapped;     /* written on "ui" only */
static volatile u8  g_h264_prev_swapped;/* layout captured by the stop barrier */
static volatile u32 g_h264_swap_gen;
static volatile u32 g_h264_recv_epoch;  /* bumped on recv start/stop (ui) */
static volatile u8  g_h264_swap_result;

static volatile u8  g_borrow_state;
static volatile u8  g_borrow_want;      /* 1 while a decode/refresh reader is expected */
static mpi_video_frame_info_t g_borrow_desc;

static OS_MUTEX g_fb6_lock;
static u8       g_fb6_lock_created;

static volatile u32 g_ui_sync_gen;
static volatile u32 g_ui_sync_done;

static volatile u8  g_refresh_pending;
static volatile u32 g_last_refresh_ms;
static volatile u8  g_dec_inflight;     /* read by the refresh gate */
static volatile u8  g_dec_waiting;      /* decoder worker is waiting for a lease */
static volatile u32 g_last_decode_ms;   /* last time a remote frame reached ui */
static volatile u32 g_dec_repack_ms;    /* decode latency stat: repack done */

static void video_intercom_h264_local_refresh_ui(int arg);

/* Publish the pristine NV12 VPSS frame.  Called by the encoder worker right
 * after mpi_vpss_get_chn_frame(), i.e. before anything can mutate the frame. */
static void video_intercom_h264_borrow_publish(const mpi_video_frame_info_t *frame)
{
    /* Only a fully formed 320x240 NV12 frame (stride == width) is copyable. */
    if (frame->width != KWT_CAMERA_WIDTH || frame->height != KWT_CAMERA_HEIGHT ||
        frame->stride != KWT_CAMERA_WIDTH ||
        frame->y_addr == NULL || frame->c_addr == NULL) {
        return;
    }

    local_irq_disable();
    if (g_borrow_state == KWT_BORROW_IDLE) {
        g_borrow_desc  = *frame;
        g_borrow_state = KWT_BORROW_PUBLISHED;
    }
    local_irq_enable();
}

/* Close the publication before mpi_venc_send_frame(): the VENC converts NV12
 * to planar I420 inside the same frame buffer.  If a reader was expected,
 * wait for it to take and release the frame.  Polling (1 tick) avoids any
 * counting-semaphore token accounting: the bound is always wall-clock. */
static void video_intercom_h264_borrow_close(void)
{
    u32 waited = 0;
    u8  logged = 0;

    for (;;) {
        u8 st;

        local_irq_disable();
        st = g_borrow_state;
        local_irq_enable();

        if (st == KWT_BORROW_IDLE) {
            g_borrow_want = 0;
            return;
        }
        if (st == KWT_BORROW_PUBLISHED && !g_borrow_want) {
            local_irq_disable();
            if (g_borrow_state == KWT_BORROW_PUBLISHED) {
                g_borrow_state = KWT_BORROW_IDLE;
            }
            local_irq_enable();
            return;
        }
        if (st == KWT_BORROW_PUBLISHED && waited >= KWT_BORROW_WAIT_TICKS) {
            /* No reader showed up: nobody is using the frame, safe to drop. */
            local_irq_disable();
            if (g_borrow_state == KWT_BORROW_PUBLISHED) {
                g_borrow_state = KWT_BORROW_IDLE;
                local_irq_enable();
                g_borrow_want = 0;
                return;
            }
            local_irq_enable();
            continue;               /* a reader took it under us: re-evaluate */
        }
        if (st == KWT_BORROW_READER && !logged && waited >= KWT_BORROW_READER_TICKS) {
            /* The reader is the ui task and must finish; keep waiting rather
             * than aborting the encoder (which would leak the VPSS frame). */
            log_error("%s: reader active for %u ticks\n", __func__, waited);
            logged = 1;
        }
        os_time_dly(1);
        ++waited;
    }
}

/* Non-blocking: the ui reader must never stall the LVGL task.  Returns 0 and
 * a NV12 descriptor while the lease is held. */
static int video_intercom_h264_borrow_acquire(mpi_video_frame_info_t *out)
{
    int ret = -1;

    local_irq_disable();
    if (g_borrow_state == KWT_BORROW_PUBLISHED) {
        *out           = g_borrow_desc;
        g_borrow_state = KWT_BORROW_READER;
        ret = 0;
    }
    local_irq_enable();
    return ret;
}

static void video_intercom_h264_borrow_release(void)
{
    local_irq_disable();
    if (g_borrow_state == KWT_BORROW_READER) {
        g_borrow_state = KWT_BORROW_IDLE;
    }
    local_irq_enable();
}

/* Copy a pristine NV12 frame into an fb5 map (stride == width for VPSS NV12
 * and for the single-block fb allocation, so both planes are contiguous). */
static int video_intercom_h264_copy_local_to_fb5(const mpi_video_frame_info_t *f,
        struct fb_map_user *map)
{
    u32 y_sz  = (u32)KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT;
    u32 uv_sz = y_sz / 2u;
    u8 *dst_y, *dst_uv;

    if (f == NULL || map == NULL || map->baddr == NULL ||
        f->y_addr == NULL || f->c_addr == NULL ||
        f->width != KWT_CAMERA_WIDTH || f->height != KWT_CAMERA_HEIGHT ||
        f->stride != KWT_CAMERA_WIDTH) {
        return -1;
    }

    dst_y  = map->baddr;
    dst_uv = map->uv_baddr ? map->uv_baddr : (map->baddr + y_sz);
    if (dst_uv == NULL) {
        return -1;
    }
    memcpy(dst_y,  f->y_addr, y_sz);
    memcpy(dst_uv, f->c_addr, uv_sz);
    return 0;
}

/* ui-task barrier: same Q_CALLBACK type as the decode/refresh posts, so it is
 * FIFO behind them and app_core may free fb5/fb6 once it completes.
 *
 * Both waits here and in the lease use bounded 1-tick polling rather than a
 * counting semaphore: os_sem_pend(sem, 0) means "wait forever" in this OS and
 * semaphore tokens would accumulate across calls, making a nominal tick bound
 * collapse to zero. A stale completion cannot satisfy a later call because the
 * callback carries the generation it belongs to. */
static void video_intercom_h264_ui_barrier_fn(int gen)
{
    g_h264_prev_swapped = g_h264_swapped;
    g_h264_swapped = 0;
    ++g_h264_recv_epoch;
    g_ui_sync_done = (u32)gen;
}

static int video_intercom_h264_ui_sync(void (*fn)(int))
{
    u32 gen;
    int msg[3];
    int i;

    gen = ++g_ui_sync_gen;
    msg[0] = (int)fn;
    msg[1] = 1;
    msg[2] = (int)gen;

    if (os_taskq_post_type("ui", Q_CALLBACK, 3, msg)) {
        log_error("%s: post ui failed\n", __func__);
        return -1;
    }
    for (i = 0; i < 100; i++) {         /* 100 x 1 tick = 1 s bound */
        if (g_ui_sync_done == gen) {
            return 0;
        }
        os_time_dly(1);
    }
    log_error("%s: ui sync timeout\n", __func__);
    return -1;
}

static void video_intercom_h264_ui_barrier(void)
{
    (void)video_intercom_h264_ui_sync(video_intercom_h264_ui_barrier_fn);
}

/* Toggle callback (runs on "ui"): flip the layout under the fb6 lock. */
static void video_intercom_h264_swap_apply_fn(int gen)
{
    os_mutex_pend(&g_fb6_lock, 0);   /* 0 = block until acquired (brief section) */
    g_h264_swapped = g_h264_swapped ? 0 : 1;
    g_h264_swap_result = g_h264_swapped;
    ++g_h264_swap_gen;
    os_mutex_post(&g_fb6_lock);
    g_ui_sync_done = (u32)gen;
}

static int video_intercom_h264_encoder_vpss_open(app_camera_handle_t ctx)
{
    int ret;

    ret = mpi_vpss_find_free_chn(ctx->vpss_grp, &g_h264_ctx.xsmt.vpss_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: no free VPSS channel (ret=%d)\n", __func__, ret);
        return -1;
    }

    /* OFFLINE 320x240 NV12: CPU-readable via mpi_vpss_get_chn_frame.  buf_size is
     * a POOL size (not a stride — the lib derives stride==width for
     * MPI_PIXEL_FMT_YUV420SP), sized as 2 whole frames + slop, mirroring
     * mpi_vi_vpss_h264.c:25-28. */
    ret = mpi_vpss_create_chn(ctx->vpss_grp, g_h264_ctx.xsmt.vpss_chn,
    &(mpi_vpss_chn_attr_t) {
        .width       = KWT_CAMERA_WIDTH,
        .height      = KWT_CAMERA_HEIGHT,
        .format      = MPI_PIXEL_FMT_YUV420SP,
        .output_mode = MPI_VPSS_OUTPUT_OFFLINE,
        .hw_id       = MPI_VPSS_HW_AUTO,
        .buf_addr    = NULL,
        .buf_size    = (u32)KWT_CAMERA_NV12_FRAME_SZ * 1u + 1024u,
        .dst_fps     = 30
    });
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_vpss_create_chn failed (ret=%d)\n", __func__, ret);
        return -1;
    }

    /* VPSS OFFLINE 帧池由 video lib 静态分配, 不占 mem_stats() 的 SRAM 堆。 */
    KWT_MEM_STATS("h264.xsmt.vpss_pool");

    ret = mpi_vpss_enable_chn(ctx->vpss_grp, g_h264_ctx.xsmt.vpss_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_vpss_enable_chn failed (ret=%d)\n", __func__, ret);
        mpi_vpss_destroy_chn(ctx->vpss_grp, g_h264_ctx.xsmt.vpss_chn);
        return -1;
    }
    g_h264_ctx.xsmt.vpss_chn_enabled = 1;

    g_h264_ctx.xsmt.vpss_grp = ctx->vpss_grp;

    log_info("%s: VPSS grp=%d chn=%d OFFLINE NV12 ok\n",
             __func__, ctx->vpss_grp, g_h264_ctx.xsmt.vpss_chn);
    return 0;
}

static void video_intercom_h264_encoder_vpss_close(app_camera_handle_t ctx)
{
    if (g_h264_ctx.xsmt.vpss_chn_enabled) {
        int ret = mpi_vpss_disable_chn(ctx->vpss_grp, g_h264_ctx.xsmt.vpss_chn);
        log_info("%s: vpss disable ret=%d\n", __func__, ret);
        g_h264_ctx.xsmt.vpss_chn_enabled = 0;
    }
    {
        int ret = mpi_vpss_destroy_chn(ctx->vpss_grp, g_h264_ctx.xsmt.vpss_chn);
        log_info("%s: vpss destroy ret=%d\n", __func__, ret);
    }
}

static int video_intercom_h264_encoder_venc_open(void)
{
    int ret;

    ret = mpi_venc_find_free_chn(&g_h264_ctx.xsmt.venc_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: no free VENC channel (ret=%d)\n", __func__, ret);
        return -1;
    }

    /* SOFT_264 is OFFLINE-only (input_mode must be 0) and YUV420SP-only
     * (in_format must be 2); in_width/in_height must be multiples of 16.
     * stream_buf_size must be non-zero — the generic layer rejects 0 with -1
     * before the codec's own "default to fps" logic can run. */
    ret = mpi_venc_create_chn(g_h264_ctx.xsmt.venc_chn,
    &(mpi_venc_chn_attr_t) {
        .hw_dev          = 0,
        .type            = MPI_VENC_TYPE_SOFT_264,
        .input_mode      = MPI_VENC_INPUT_OFFLINE,
        .in_width        = KWT_CAMERA_WIDTH,
        .in_height       = KWT_CAMERA_HEIGHT,
        .in_format       = MPI_PIXEL_FMT_YUV420SP,
        .fps             = 8,
        .abr_kbps        = 240,
        //.stream_buf_size = KWT_CAMERA_STREAM_BUF_SZ,
        .stream_buf_size = (17920),
        .gop             = 12,
        //.qp_min          = 10,
        //.qp_max          = 42,
        .qp_min          = 40,
        .qp_max          = 40,
        .thread_num      = KWT_CAMERA_H264_THREAD_NUM,
        .thread_prio     = KWT_CAMERA_H264_THREAD_PRIO,
    });
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_venc_create_chn failed (ret=%d)\n", __func__, ret);
        return -1;
    }

    /* soft264 融合块 (persist/scratch/v_tmp) 由 video lib 静态分配, 不占
     * mem_stats() 的 SRAM 堆。 */
    KWT_MEM_STATS("h264.xsmt.venc_open");

    ret = mpi_venc_start_chn(g_h264_ctx.xsmt.venc_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_venc_start_chn failed (ret=%d)\n", __func__, ret);
        mpi_venc_destroy_chn(g_h264_ctx.xsmt.venc_chn);
        return -1;
    }
    g_h264_ctx.xsmt.venc_started = 1;

    log_info("%s: VENC chn=%d SOFT_264 (OFFLINE/manual) ok\n",
             __func__, g_h264_ctx.xsmt.venc_chn);
    return 0;
}

static void video_intercom_h264_encoder_venc_close(void)
{
    mpi_stream_t stream;
    int i;
    int stop_ret = MPI_ERR_BUSY;

    /* Drain before stop: mpi_venc_stop_chn returns MPI_ERR_BUSY while any stream
     * obtained from get_stream is still un-released, or while the offline frame
     * queue is non-empty.  A failed stop then makes destroy_chn fail too, which
     * leaks the channel and the codec token — the next session's
     * mpi_venc_find_free_chn would not get this channel back. */
    for (i = 0; i < 100; i++) {
        while (mpi_venc_get_stream(g_h264_ctx.xsmt.venc_chn, &stream, 0) == MPI_SUCCESS) {
            mpi_venc_release_stream(g_h264_ctx.xsmt.venc_chn, &stream);
        }
        stop_ret = mpi_venc_stop_chn(g_h264_ctx.xsmt.venc_chn);
        if (stop_ret == MPI_SUCCESS) {
            break;
        }
        os_time_dly(1);
    }
    if (stop_ret != MPI_SUCCESS) {
        log_error("%s: venc stop still busy after retries (ret=%d)\n", __func__, stop_ret);
    }
    g_h264_ctx.xsmt.venc_started = 0;

    {
        int ret = mpi_venc_destroy_chn(g_h264_ctx.xsmt.venc_chn);
        if (ret != MPI_SUCCESS) {
            log_error("%s: venc destroy failed ret=%d (channel LEAKED)\n", __func__, ret);
        }
    }
}

/* ============================================================================
 * Local camera PIP (fb6) — both roles.
 *
 * The VPSS channel is OFFLINE/NV12 so the encoder can read it; there is no
 * hardware VO path to fb6 as in the JPEG build, so the PIP is produced in
 * software: nearest-neighbour 4x decimation of the same frame the encoder is
 * about to consume, written before mpi_vpss_release_chn_frame() recycles it.
 *
 * The fb6 LVGL widget is created by ui_action_video_intercom.c on the intercom
 * screen LOAD; fb_draw_open() is name-keyed and idempotent, so ordering between
 * the two does not matter.
 * ============================================================================ */

static int video_intercom_h264_encoder_pip_open(void)
{
    struct fb_draw_info info;

    memset(&info, 0, sizeof(info));
    info.name    = KWT_PIP_FB_NAME;
    info.width   = KWT_PIP_WIDTH;
    info.height  = KWT_PIP_HEIGHT;
    info.format  = FB_COLOR_FORMAT_YUV420P;   /* NV12 semi-planar */
    info.fb_num  = 2;                         /* double buffering */
    info.combine = 1;                         /* composite via fb_out */

    g_h264_ctx.xsmt.pip_fb_draw = fb_draw_open(&info);
    if (!g_h264_ctx.xsmt.pip_fb_draw) {
        log_error("%s: fb_draw_open(%s) failed\n", __func__, KWT_PIP_FB_NAME);
        return -1;
    }
    /* 软件生产者走 replay 路径, 与 fb5/JPEG 生产者一致: putmap 后立即可显示. */
    dev_ioctl(g_h264_ctx.xsmt.pip_fb_draw, FBIOSET_REPLAY_MODE, 1);

    log_info("%s: local PIP %s %dx%d@(%d,%d) ok (software)\n", __func__,
             KWT_PIP_FB_NAME, KWT_PIP_WIDTH, KWT_PIP_HEIGHT,
             KWT_PIP_LEFT, KWT_PIP_TOP);

    /* fb6 软件生产者: fb_draw_open 建 2 个 80x60 YUV420 虚拟缓冲 (~14.4 KB) +
     * struct fb_fh/out。数值小, 但它是 PIP 显存的唯一分配点, 记一笔便于对账。 */
    KWT_MEM_STATS("h264.xsmt.pip_fb6");
    return 0;
}

static void video_intercom_h264_encoder_pip_close(void)
{
    if (!g_h264_ctx.xsmt.pip_fb_draw) {
        return;
    }

    /* 先同步销毁 LVGL 视频控件并排空 LIST==2 在飞异步渲染, 再关 fb6 软件生产者:
     * 否则 fb_draw_close 释放 buffer 时, 在飞的异步渲染仍可能引用其内容
     * (use-after-free, 与 kid_wt_video.c 的 fb6 拆除同因)。 */
    {
        lv_video_disp_handle_t *handle = lv_port_video_disp_get_instance_by_fb_index(6);
        if (handle) {
            lvgl_video_exit_drain(handle);
        }
    }

    fb_draw_close(g_h264_ctx.xsmt.pip_fb_draw);
    g_h264_ctx.xsmt.pip_fb_draw = NULL;
}

/* NV12 320x240 -> NV12 80x60, nearest-neighbour 4x decimation.
 * Source is semi-planar: Y plane (stride x height) followed by an interleaved
 * UV plane at c_addr, same stride.  4x decimation samples the top-left of each
 * 4x4 source block for Y, and the corresponding source UV pair for chroma
 * (U/V are already 2x2-subsampled, so sampling the block origin is correct). */
static void video_intercom_h264_encoder_nv12_scale_down(const u8 *src_y, const u8 *src_uv,
        u32 src_w, u32 src_h, u32 src_stride,
        u8 *dst_y, u8 *dst_uv,
        u32 dst_w, u32 dst_h)
{
    u32 sx = src_w / dst_w;
    u32 sy = src_h / dst_h;
    u32 uv_w = dst_w / 2;
    u32 uv_h = dst_h / 2;
    u32 dy, dx;

    for (dy = 0; dy < dst_h; dy++) {
        const u8 *row = src_y + dy * sy * src_stride;
        u8 *y_out = dst_y + dy * dst_w;
        for (dx = 0; dx < dst_w; dx++) {
            y_out[dx] = row[dx * sx];
        }
    }

    for (dy = 0; dy < uv_h; dy++) {
        const u8 *row = src_uv + dy * sy * src_stride;
        u8 *uv_out = dst_uv + dy * uv_w * 2;
        for (dx = 0; dx < uv_w; dx++) {
            const u8 *p = row + (dx * sx) * 2;
            uv_out[dx * 2]     = p[0];   /* U */
            uv_out[dx * 2 + 1] = p[1];   /* V */
        }
    }
}

static void video_intercom_h264_encoder_pip_push(const mpi_video_frame_info_t *frame)
{
    struct fb_map_user map;
    u8 *y_buf;
    u8 *uv_buf;
    u8 locked = 0;

    if (!g_h264_ctx.xsmt.pip_fb_draw || !frame->y_addr || !frame->c_addr) {
        return;
    }

    /* fb6 has two producers only once the view-swap feature has been used
     * (this worker in the normal layout, the ui decode callback in the swapped
     * one).  Before the first swap this is exactly the original lock-free
     * producer — no mutex, no extra work — so the normal pipeline is unchanged. */
    if (g_h264_swap_gen && g_fb6_lock_created) {
        os_mutex_pend(&g_fb6_lock, 0);
        locked = 1;
        if (g_h264_swapped) {
            os_mutex_post(&g_fb6_lock);
            return;                 /* the ui decode owns fb6 while swapped */
        }
    }

    memset(&map, 0, sizeof(map));
    if (fb_draw_getmap(g_h264_ctx.xsmt.pip_fb_draw, &map) != 0) {
        if (locked) {
            os_mutex_post(&g_fb6_lock);
        }
        return;
    }

    y_buf  = map.baddr;
    uv_buf = map.uv_baddr ? map.uv_baddr
             : (map.baddr + KWT_PIP_WIDTH * KWT_PIP_HEIGHT);
    if (!y_buf || !uv_buf) {
        fb_draw_putmap(g_h264_ctx.xsmt.pip_fb_draw, &map);
        if (locked) {
            os_mutex_post(&g_fb6_lock);
        }
        return;
    }

    video_intercom_h264_encoder_nv12_scale_down(frame->y_addr, frame->c_addr,
            KWT_CAMERA_WIDTH, KWT_CAMERA_HEIGHT, frame->stride,
            y_buf, uv_buf,
            KWT_PIP_WIDTH, KWT_PIP_HEIGHT);

    /* flush CPU writes so the display DMA sees them (separate vs contiguous
     * Y/UV buffers) */
    if (map.uv_baddr) {
        DcuFlushinvRegion((void *)map.baddr, KWT_PIP_WIDTH * KWT_PIP_HEIGHT);
        DcuFlushinvRegion((void *)map.uv_baddr, (KWT_PIP_WIDTH * KWT_PIP_HEIGHT) / 2);
    } else {
        DcuFlushinvRegion((void *)map.baddr, (KWT_PIP_WIDTH * KWT_PIP_HEIGHT * 3) / 2);
    }
    fb_draw_putmap(g_h264_ctx.xsmt.pip_fb_draw, &map);
    if (locked) {
        os_mutex_post(&g_fb6_lock);
    }
}

/* Swapped layout: copy the pristine local frame into fb5 so the self view
 * stays live while the peer is silent (no decode callback runs then).
 * Runs on "ui"; never touches fb6 or the stats ring. */
static void video_intercom_h264_local_refresh_ui(int arg)
{
    struct fb_map_user map;
    mpi_video_frame_info_t local;

    g_refresh_pending = 0;

    if (g_dec_waiting || g_dec_inflight) {
        return;                 /* 解码已经拥有发布窗口: 不要清它的 want */
    }
    if ((u32)arg != g_h264_recv_epoch || !g_h264_swapped ||
        g_h264_ctx.recv.exit_flag || !g_h264_ctx.recv.fb5_draw ||
        g_h264_ctx.recv.ext_map_held) {
        g_borrow_want = 0;
        return;
    }
    if (video_intercom_h264_borrow_acquire(&local) != 0) {
        g_borrow_want = 0;      /* publication already closed: skip this frame */
        return;
    }
    g_borrow_want = 0;

    memset(&map, 0, sizeof(map));
    if (fb_draw_getmap(g_h264_ctx.recv.fb5_draw, &map) == 0 &&
        map.baddr == g_h264_ctx.recv.ext_buf) {
        if (video_intercom_h264_copy_local_to_fb5(&local, &map) == 0) {
            DcuFlushinvRegion((void *)map.baddr,
                              KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT * 3u / 2u);
            g_last_refresh_ms = timer_get_ms();
        }
        fb_draw_putmap(g_h264_ctx.recv.fb5_draw, &map);
    }
    video_intercom_h264_borrow_release();
}

/* Post a throttled local refresh while swapped.  The swapped decode callback
 * already refreshes fb5 on every decoded frame, so only fill the gaps. */
static void video_intercom_h264_encoder_post_refresh(void)
{
    int msg[3] = { (int)video_intercom_h264_local_refresh_ui, 1, (int)g_h264_recv_epoch };
    u32 now = timer_get_ms();

    if (g_dec_waiting || g_dec_inflight || g_refresh_pending ||
        !g_h264_ctx.recv.fb5_draw ||
        (now - g_last_decode_ms) < KWT_REMOTE_ACTIVE_MS ||
        (now - g_last_refresh_ms) < KWT_LOCAL_REFRESH_MS) {
        return;
    }
    g_refresh_pending = 1;
    g_borrow_want = 1;
    if (os_taskq_post_type("ui", Q_CALLBACK, 3, msg)) {
        g_refresh_pending = 0;
        g_borrow_want = 0;
    }
}

static void video_intercom_h264_encoder_thread(void *priv)
{
    mpi_video_frame_info_t vpss_frame;
    mpi_stream_t stream;
    int ret;
    int tx_frames = 0;
    u32 last_log = timer_get_ms();

    log_info("%s: started\n", __func__);

    while (!g_h264_ctx.xsmt.exit_flag) {
        memset(&vpss_frame, 0, sizeof(vpss_frame));

        u32 begin2 = timer_get_ms();

        ret = mpi_vpss_get_chn_frame(g_h264_ctx.xsmt.vpss_grp, g_h264_ctx.xsmt.vpss_chn, &vpss_frame, 300);
        if (ret != MPI_SUCCESS) {
            log_info("mpi_vpss_get_chn_frame failed; ret=%d", ret);
            os_time_dly(1);
            continue;
        }

        log_info("%s: mpi_vpss_get_chn_frame=%ums", __func__, timer_get_ms() - begin2);

        /* 端到端时延的 0 点: offline 帧取到的时刻。该时间戳一路作为帧头的
         * enc_ts 传到接收端, 后续 encode/send/receive/decode/disp 事件都相对它。 */
        u32 enc_ts = timer_get_ms();
        vstream_video_stat_encode_begin(enc_ts);

        /* 互换功能在 normal 布局下完全旁路: 不做发布/租约/刷新, 走原来的
         * PIP + 编码路径 (保证原有可用管线行为不变)。 */
        if (g_h264_swapped) {
            /* 发布 pristine NV12 帧给 ui 读者, 必须在任何可能改写该帧的
             * 操作之前发布。 */
            video_intercom_h264_borrow_publish(&vpss_frame);
            video_intercom_h264_encoder_post_refresh();
            /* 必须在 send_frame() 之前关闭发布窗口: VENC 在 send_frame 之后
             * 立刻把同一帧的色度原地改成平面 I420 (NV12 -> I420)。 */
            video_intercom_h264_borrow_close();
        } else {
            /* 本地 PIP 与编码共用同一个 VPSS 帧; 必须在 release_chn_frame()
             * 回收该帧之前完成 4x 抽取和 fb6 putmap。统计 0 点已在上面取好,
             * PIP 的 CPU 时间不计入编码延迟。 */
            video_intercom_h264_encoder_pip_push(&vpss_frame);
        }

        ret = mpi_venc_send_frame(g_h264_ctx.xsmt.venc_chn, &vpss_frame);
        if (ret != MPI_SUCCESS) {
            log_info("mpi_venc_send_frame failed; ret=%d", ret);
            mpi_vpss_release_chn_frame(g_h264_ctx.xsmt.vpss_grp, g_h264_ctx.xsmt.vpss_chn, &vpss_frame);
            os_time_dly(1);
            continue;
        }

        log_info("%s: mpi_venc_send_frame=%ums", __func__, timer_get_ms() - begin2);

        ret = mpi_venc_get_stream(g_h264_ctx.xsmt.venc_chn, &stream, 300);
        if (ret != MPI_SUCCESS) {
            log_info("mpi_venc_get_stream failed; ret=%d", ret);
            mpi_vpss_release_chn_frame(g_h264_ctx.xsmt.vpss_grp, g_h264_ctx.xsmt.vpss_chn, &vpss_frame);
            os_time_dly(1);
            continue;
        }

        log_info("%s: mpi_venc_get_stream=%ums", __func__, timer_get_ms() - begin2);


        mpi_vpss_release_chn_frame(g_h264_ctx.xsmt.vpss_grp, g_h264_ctx.xsmt.vpss_chn, &vpss_frame);
        log_info("%s: mpi_vpss_release_chn_frame=%ums", __func__, timer_get_ms() - begin2);

        if (kwt_get_spp_connect()) {
            log_info("stream.len=%u", stream.len);
            vstream_send_frame_ts((u8 *)stream.addr, stream.len,
                                  VSTREAM_H264_TYPE_VIDEO, enc_ts);
            ++tx_frames;
        }

        mpi_venc_release_stream(g_h264_ctx.xsmt.venc_chn, &stream);

        if (timer_get_ms() - last_log > 1000) {
            log_info("tx fps=%u", tx_frames);
            KWT_MEM_STATS(__func__);
            last_log = timer_get_ms();
            tx_frames = 0;
        }

        os_time_dly(1);
    }

    log_info("%s: completed\n", __func__);

    os_task_del_res(OS_TASK_SELF);
}

/* ============================================================================
 * Receive side (slave): SPP -> video_1_* decode -> I420 -> NV12 -> fb5
 * ============================================================================ */

/* Receiver context is part of g_h264_ctx (see top of file). */

#if TCFG_PSRAM_DEV_ENABLE
#define KWT_H264_DEC_RAM_PSRAM   1u   /* matches TinyH264's UI_RAM_PSRAM */
#endif

static void *video_intercom_h264_decoder_alloc(int size, u32 ram_type, u32 module_type)
{
    void *buf;

    (void)module_type;
    if (size <= 0) {
        return NULL;
    }
#if TCFG_PSRAM_DEV_ENABLE
    if (ram_type == KWT_H264_DEC_RAM_PSRAM) {
        buf = malloc_psram((size_t)size);
        KWT_MEM_STATS(__func__);
        return buf;
    }
#endif
    buf = KWT_MALLOC(size);
    KWT_MEM_STATS(__func__);
    return buf;
}

static void video_intercom_h264_decoder_free(void *buf, u32 ram_type, u32 module_type)
{
    (void)module_type;
    if (buf == NULL) {
        return;
    }
#if TCFG_PSRAM_DEV_ENABLE
    if (ram_type == KWT_H264_DEC_RAM_PSRAM) {
        free_psram(buf);
        return;
    }
#endif
    KWT_FREE(buf);
}

static int video_intercom_h264_decoder_open(void)
{
    if (g_h264_ctx.recv.decoder_inited) {
        return 0;
    }

    /* video_1_register_alloc() is process-global with no unregister; calling it
     * once per init is idempotent and keeps it set for the process lifetime. */
    video_1_register_alloc(video_intercom_h264_decoder_alloc, video_intercom_h264_decoder_free);

    g_h264_ctx.recv.dec_storage = video_1_alloc();
    if (!g_h264_ctx.recv.dec_storage) {
        log_error("%s: video_1_alloc failed\n", __func__);
        KWT_MEM_STATS("h264.recv.storage_alloc_fail");
        return -1;
    }

    if (video_1_init(g_h264_ctx.recv.dec_storage) != 0) {
        log_error("%s: video_1_init failed\n", __func__);
        video_1_free(g_h264_ctx.recv.dec_storage);
        g_h264_ctx.recv.dec_storage = NULL;
        KWT_MEM_STATS("h264.recv.init_fail");
        return -1;
    }

    g_h264_ctx.recv.decoder_inited = 1;
    log_info("%s: decoder inited\n", __func__);

    KWT_MEM_STATS("h264.recv.decoder_inited");

    return 0;
}

static u32 video_intercom_h264_decoder_drain_output(void);
static void video_intercom_h264_i420_to_nv12_inplace(u8 *frame, u32 w, u32 h);

/* 共享输出是硬性要求: 没有外部当前帧缓冲时, 新版解码库会为当前帧再分配
 * 一张 115,247 B 的 DPB 图. 这里不允许任何内部帧回退, 因此必须先把 fb5
 * 拿到手才允许第一次 Decode.
 *
 * fb5 是单缓冲且由 UI 异步渲染持有, 上一会话的渲染未归还时 getmap 会失败.
 * 允许有界等待(3s)到 UI 放回缓冲; 超时则让 decoder_start 失败, 而不是
 * 退回内部帧. 布局/对齐错误是永久性的, 不重试. */
#define KWT_H264_EXT_BUF_WAIT_MS    3000u

static int video_intercom_h264_decoder_attach_output(void)
{
    struct fb_map_user map;
    u32 need = (u32)KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT * 3u / 2u + 32u;
    u32 start_ms;
    u32 last_log_ms;

    if (!g_h264_ctx.recv.dec_storage || !g_h264_ctx.recv.fb5_draw) {
        return -1;
    }

    start_ms = timer_get_ms();
    last_log_ms = start_ms;

    for (;;) {
        memset(&map, 0, sizeof(map));
        if (fb_draw_getmap(g_h264_ctx.recv.fb5_draw, &map) == 0 && map.baddr != NULL) {
            if (map.uv_baddr != NULL) {
                log_error("%s: fb5 split Y/UV layout, decoder needs one block\n", __func__);
                fb_draw_putmap(g_h264_ctx.recv.fb5_draw, &map);
                return -1;
            }
            if (((u32)map.baddr & 15u) != 0u) {
                log_error("%s: fb5 buf %p not 16-byte aligned\n", __func__, map.baddr);
                fb_draw_putmap(g_h264_ctx.recv.fb5_draw, &map);
                return -1;
            }
            break;
        }

        if (!g_h264_ctx.recv.fb5_draw) {
            log_error("%s: fb5 closed while waiting\n", __func__);
            return -1;
        }
        if (timer_get_ms() - start_ms >= KWT_H264_EXT_BUF_WAIT_MS) {
            log_error("%s: fb5 buffer unavailable after %ums\n",
                      __func__, KWT_H264_EXT_BUF_WAIT_MS);
            return -1;
        }
        if (timer_get_ms() - last_log_ms >= 1000u) {
            log_info("%s: waiting for fb5 buffer...\n", __func__);
            last_log_ms = timer_get_ms();
        }
        os_time_dly(1);
    }

    if (video_1_set_output_buffer(g_h264_ctx.recv.dec_storage, map.baddr, need) != 0) {
        log_error("%s: set_output_buffer(%p, %u) failed\n", __func__, map.baddr, need);
        fb_draw_putmap(g_h264_ctx.recv.fb5_draw, &map);
        return -1;
    }

    g_h264_ctx.recv.ext_buf        = map.baddr;
    g_h264_ctx.recv.ext_buf_size   = need;
    g_h264_ctx.recv.ext_buf_active = 1;
    /* getmap 后缓冲所有权归应用: 第一次解码直接写, 解码完 putmap 交还 UI。 */
    g_h264_ctx.recv.ext_map        = map;
    g_h264_ctx.recv.ext_map_held   = 1;
    g_h264_ctx.recv.ext_w          = KWT_CAMERA_WIDTH;
    g_h264_ctx.recv.ext_h          = KWT_CAMERA_HEIGHT;
    log_info("%s: decoder -> fb5 %p, %u bytes (zero-copy)\n", __func__, map.baddr, need);
    return 0;
}

static void video_intercom_h264_decoder_close(void)
{
    if (g_h264_ctx.recv.dec_storage) {
        /* swapped 模式下 fb5 里是本地自视图, 刷 DPB 会把远端图写进 fb5,
         * 跳过收尾送显(即将拆会话, 最后一帧不显示无妨)。布局由 stop 前的
         * ui barrier 捕获(barrier 本身会把 g_h264_swapped 清 0)。 */
        if (!g_h264_prev_swapped) {
            video_1_flush_dpb(g_h264_ctx.recv.dec_storage);
            video_intercom_h264_decoder_drain_output();

            /* 外部帧模式下 drain 只记录尺寸, 这里补最后一次重排 + putmap,
             * 让收尾帧真正显示(与内部帧模式的 blit 行为一致)。此时已不在解码,
             * 不需要再等 UI 归还。 */
            if (g_h264_ctx.recv.ext_buf_active && g_h264_ctx.recv.ext_frame_valid &&
                g_h264_ctx.recv.fb5_draw) {
                struct fb_map_user map;
                u32 w = g_h264_ctx.recv.ext_w ? g_h264_ctx.recv.ext_w : KWT_CAMERA_WIDTH;
                u32 h = g_h264_ctx.recv.ext_h ? g_h264_ctx.recv.ext_h : KWT_CAMERA_HEIGHT;

                if (w == KWT_CAMERA_WIDTH && h == KWT_CAMERA_HEIGHT) {
                    video_intercom_h264_i420_to_nv12_inplace(g_h264_ctx.recv.ext_buf, w, h);
                    memset(&map, 0, sizeof(map));
                    if (fb_draw_getmap(g_h264_ctx.recv.fb5_draw, &map) == 0 &&
                        map.baddr == g_h264_ctx.recv.ext_buf) {
                        DcuFlushinvRegion((void *)g_h264_ctx.recv.ext_buf, w * h * 3u / 2u);
                        fb_draw_putmap(g_h264_ctx.recv.fb5_draw, &map);
                    }
                }
                g_h264_ctx.recv.ext_frame_valid = 0;
            }
        }

        video_1_deinit(g_h264_ctx.recv.dec_storage);
        video_1_free(g_h264_ctx.recv.dec_storage);
        g_h264_ctx.recv.dec_storage = NULL;
    }
    g_h264_ctx.recv.ext_buf        = NULL;
    g_h264_ctx.recv.ext_buf_size   = 0;
    g_h264_ctx.recv.ext_buf_active = 0;
    g_h264_ctx.recv.ext_map_held   = 0;
    g_h264_ctx.recv.decoder_inited = 0;
}

/* I420 (Y + U + V, stride == width) -> NV12 into the fb5 map.
 * 内部帧回退路径使用; 外部帧路径用 i420_to_nv12_inplace() 原地重排。
 * 解码器输出为平面 I420 (video_1_bsd_deblocking.c: U@+w*h, V@+w*h+w*h/4);
 * fb5 的消费者是 NV12 (Y + interleaved UV)。 */
static void video_intercom_h264_decoder_i420_to_nv12(const u8 *i420, struct fb_map_user *map,
        u32 w, u32 h)
{
    u8 *y_out  = map->baddr;
    u8 *uv_out = map->uv_baddr ? map->uv_baddr : (map->baddr + w * h);
    const u8 *u = i420 + w * h;
    const u8 *v = u + (w * h) / 4;
    u32 x, y;

    if (!y_out || !uv_out) {
        return;
    }

    memcpy(y_out, i420, w * h);

    for (y = 0; y < h / 2; y++) {
        const u8 *u_row = u + y * (w / 2);
        const u8 *v_row = v + y * (w / 2);
        u8 *uv_row = uv_out + y * w;
        for (x = 0; x < w / 2; x++) {
            uv_row[x * 2]     = u_row[x];
            uv_row[x * 2 + 1] = v_row[x];
        }
    }
}

/* 单块 I420 -> NV12 原地重排(解码器外部帧 = fb5, 显示消费端只认 NV12)。
 *
 * 布局: Y[w*h] | U[cw*ch] | V[cw*ch], cw=w/2, ch=h/2, 每行 stride=cw。
 * NV12: Y 不动, chroma 区每行 w 字节 = U0,V0,U1,V1...
 * 即: out[2*s] = U[s], out[2*s+1] = V[s] (s 为平面内线性下标)。
 *
 * 用环走做原地置换: 逆映射 g(p) = p/2 (p 偶) / half+(p-1)/2 (p 奇),
 * 每个环只占一个 1 字节临时变量, 不再需要 w*h/8 的 V 暂存区。
 * leader 表是 g 在 320x240 (N=38400) 下的全部 34 个环的最小元素; 只对
 * KWT_CAMERA_WIDTH x KWT_CAMERA_HEIGHT 成立, 调用点已有同条件守卫。 */
static const u16 g_i420_nv12_cycle_leader[] = {
    0, 1, 3, 5, 7, 9, 11, 13, 19, 21, 23, 29, 39, 43, 47, 53, 57,
    95, 133, 141, 209, 215, 235, 247, 329, 423, 817, 893, 987,
    2021, 2679, 4085, 6251, 38399,
};

static void video_intercom_h264_i420_to_nv12_inplace(u8 *frame, u32 w, u32 h)
{
    u32 n, half, k;
    u8 *a;

    if (w != KWT_CAMERA_WIDTH || h != KWT_CAMERA_HEIGHT) {
        return;             /* 环表只对固定几何有效 */
    }

    n = w * h / 2;          /* chroma 区字节数 (U 平面 + V 平面) */
    half = n / 2;           /* 单个色度平面大小 */
    a = frame + w * h;

    for (k = 0; k < ARRAY_SIZE(g_i420_nv12_cycle_leader); k++) {
        u32 start = g_i420_nv12_cycle_leader[k];
        u32 cur = start;
        u8 tmp = a[cur];

        /* out[cur] = in[g(cur)]: 沿环把元素搬进它的目标位置。 */
        for (;;) {
            u32 next = (cur & 1) ? (half + ((cur - 1) >> 1)) : (cur >> 1);

            if (next == start) {
                a[cur] = tmp;
                break;
            }
            a[cur] = a[next];
            cur = next;
        }
    }
}

/* Blit one decoded I420 picture into fb5 (NV12).  Split out of the decode loop
 * so the DPB drain below can push out more than one picture per PIC_RDY. */
static void video_intercom_h264_decoder_blit_picture(const u8 *i420, u32 w, u32 h)
{
    struct fb_map_user map;

    if (!g_h264_ctx.recv.fb5_draw || i420 == NULL || w == 0 || h == 0) {
        return;
    }

    /* 没有共享输出缓冲时不允许走内部帧显示路径: 走到这里说明解码库已经
     * 多分配了一张当前帧, 违反"不额外分配"的约束. 丢弃并停会话. */
    if (!g_h264_ctx.recv.ext_buf_active) {
        log_error("blit without shared ext buffer, stop decode session\n");
        g_h264_ctx.recv.exit_flag = 1;
        return;
    }

    if (w > KWT_CAMERA_WIDTH || h > KWT_CAMERA_HEIGHT) {
        /* The I420->NV12 writer uses a fixed KWT_CAMERA_WIDTH stride
         * and would write past fb5.  Reject remote frames that are
         * larger than the configured geometry. */
        log_error("decoded %ux%u > fb5 %dx%d, dropped\n",
                  w, h, KWT_CAMERA_WIDTH, KWT_CAMERA_HEIGHT);
        return;
    }

    /* 外部缓冲模式: 解码器已在本帧的 getmap/putmap 窗口内直接重建进 fb5,
     * 这里只记录尺寸; flush + putmap 在 decode() 循环结束后统一做一次,
     * 保证 putmap 之后解码器不再写这块缓冲。 */
    if (g_h264_ctx.recv.ext_buf_active && i420 == g_h264_ctx.recv.ext_buf) {
        g_h264_ctx.recv.ext_w = w;
        g_h264_ctx.recv.ext_h = h;
        g_h264_ctx.recv.ext_frame_valid = 1;
        return;
    }

    memset(&map, 0, sizeof(map));
    if (fb_draw_getmap(g_h264_ctx.recv.fb5_draw, &map) != 0) {
        log_error("fb5 getmap failed\n");
        return;
    }

    video_intercom_h264_decoder_i420_to_nv12(i420, &map, w, h);
    if (map.uv_baddr) {
        DcuFlushinvRegion((void *)map.baddr,
                          KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT);
        DcuFlushinvRegion((void *)map.uv_baddr,
                          KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT / 2);
    } else {
        DcuFlushinvRegion((void *)map.baddr,
                          KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT * 3 / 2);
    }
    fb_draw_putmap(g_h264_ctx.recv.fb5_draw, &map);
}

static u32 video_intercom_h264_decoder_drain_output(void)
{
    struct video_1_output out;
    u32 drained = 0;

    if (!g_h264_ctx.recv.dec_storage) {
        return 0;
    }

    while (video_1_decode_get_picture(g_h264_ctx.recv.dec_storage, &out)) {
        video_intercom_h264_decoder_blit_picture(out.frame_buf, (u32)out.width, (u32)out.height);
        drained++;
    }

    return drained;
}

/* Decode one reassembled H264 frame into fb5.  Mirrors the MP4 demuxer loop in
 * screen_mirror_bt_h264.c:970-1008: keep feeding video_1_decode() until the
 * buffer is consumed, draining every picture it produces. */
static int video_intercom_h264_decoder_decode(u8 *buf, u32 len)
{
    u32 dec_off = 0;
    u32 zero_read_count = 0;
    u32 hdrs_retry = 0;      /* P2-6: HDRS_RDY 与"无进展"分开计数 */
    u32 drawn = 0;
    struct fb_map_user map;
    u8 map_held = 0;
    u8 swapped;
    u8 landed = 0;
    u8 local_ok = 0;
    mpi_video_frame_info_t local;

    if (!g_h264_ctx.recv.dec_storage) {
        return 0;
    }

    /* 共享输出不可协商: 没有 ext buffer 就绝不调用 video_1_decode(), 否则
     * 解码库会为当前帧另分配一张内部 DPB 图. 直接停掉本会话. */
    if (!g_h264_ctx.recv.ext_buf_active || !g_h264_ctx.recv.fb5_draw) {
        log_error("ext output inactive, stop decode session\n");
        g_h264_ctx.recv.exit_flag = 1;
        return 0;
    }

    swapped = g_h264_swapped;

    /* swapped: 先把本地 pristine 帧租约拿到手再解码. 拿不到就整帧丢弃,
     * 绝不能把"只有远端画面"的 fb5 交出去 —— fb5 是 fb_num=1 replay, 消费者
     * 不看 LOCK/PENDING 状态, 任何一次 LVGL 重绘都会把远端图整屏显示.
     * 租约跨整个解码窗口持有(此时编码 worker 在 send_frame 前有界等待). */
    if (swapped) {
        /* 先取租约再清 want: 清得太早会让编码 worker 关闭发布窗口. */
        if (video_intercom_h264_borrow_acquire(&local) != 0) {
            g_borrow_want = 0;
            log_info("%s: no pristine local frame, drop remote frame\n", __func__);
            return 0;
        }
        g_borrow_want = 0;
        local_ok = 1;
        /* 只有真正拿到本地帧才算"远端活跃", 掉帧不会永久压住自视图刷新. */
        g_last_decode_ms = timer_get_ms();
    } else {
        g_borrow_want = 0;
    }

    /* 所有权窗口开始: getmap 之后缓冲归应用, 解码器才能写。external buffer
     * 模式下整帧解码都包在这个窗口里, putmap 之后才交给 UI 渲染。 */
    if (g_h264_ctx.recv.ext_buf_active && g_h264_ctx.recv.fb5_draw) {
        g_h264_ctx.recv.ext_frame_valid = 0;
        if (g_h264_ctx.recv.ext_map_held) {
            map = g_h264_ctx.recv.ext_map;   /* attach 时已持有, 首次解码直接用 */
            g_h264_ctx.recv.ext_map_held = 0;
            map_held = 1;
        } else {
            memset(&map, 0, sizeof(map));
            if (fb_draw_getmap(g_h264_ctx.recv.fb5_draw, &map) == 0 &&
                map.baddr == g_h264_ctx.recv.ext_buf) {
                map_held = 1;
            } else {
                /* 没拿到所有权时不能让解码器写 ext_buf: 丢这一帧。 */
                log_error("ext buf getmap failed/mismatch\n");
                if (local_ok) {
                    video_intercom_h264_borrow_release();
                }
                return 0;
            }
        }
    }

    while (dec_off < len) {
        u32 read_bytes = 0;
        u32 ret = video_1_decode(g_h264_ctx.recv.dec_storage,
                                 buf + dec_off, len - dec_off,
                                 &read_bytes, NULL);

        if (ret == video_1_DEC_PIC_RDY) {
            zero_read_count = 0;
            drawn += video_intercom_h264_decoder_drain_output();
        } else if (ret == video_1_DEC_HDRS_RDY) {
            if (g_h264_ctx.recv.ext_buf_active) {
                u32 need = video_1_get_output_buffer_size(g_h264_ctx.recv.dec_storage);
                if (need > g_h264_ctx.recv.ext_buf_size) {
                    /* 共享输出不可协商: SPS 变大时库会为当前帧静默分配一张
                     * 内部图. 不允许, 停掉本会话 (不再喂后续 NAL). */
                    log_error("SPS needs %u > ext buf %u, stop (no internal fallback)\n",
                              need, g_h264_ctx.recv.ext_buf_size);
                    g_h264_ctx.recv.exit_flag = 1;
                    break;
                }
            }
            if (++hdrs_retry > 4) {
                log_error("decoder headers stuck\n");
                break;
            }
            /* 参考时序: HDRS_RDY 时库把 readBytes 置 0, 必须用同一指针重入
             * (decoder.c:322/350)。若库改为带消费字节返回, 这里也要推进, 否则
             * 同一段 SPS 会被反复喂入。 */
            if (read_bytes) {
                dec_off += read_bytes;
                zero_read_count = 0;
                hdrs_retry = 0;
            }
            continue;
        } else if (ret == video_1_DEC_ERROR ||
                   ret == video_1_DEC_PARAM_SET_ERROR ||
                   ret == video_1_DEC_MEMALLOC_ERROR) {
            log_error("decode fail ret=%lu\n", ret);
            break;
        }

        if (!read_bytes) {
            if (++zero_read_count > 4) {
                log_error("decoder no progress ret=%lu\n", ret);
                break;
            }
            continue;
        }

        dec_off += read_bytes;
        zero_read_count = 0;
        hdrs_retry = 0;
    }

    /* 所有权窗口结束: 刷 cache 后 putmap, 之后 UI 拥有该缓冲, 解码器不得再写。 */
    if (map_held) {
        u32 w = g_h264_ctx.recv.ext_w ? g_h264_ctx.recv.ext_w : KWT_CAMERA_WIDTH;
        u32 h = g_h264_ctx.recv.ext_h ? g_h264_ctx.recv.ext_h : KWT_CAMERA_HEIGHT;
        u8  geom_ok = (w == KWT_CAMERA_WIDTH && h == KWT_CAMERA_HEIGHT);

        /* 解码器写的是平面 I420, fb5 的消费者(LVGL/JLGPU)只认 NV12:
         * 原地重排色度, Y 不动。只有本次确实出了新图才重排, 否则会把
         * 上一帧已经排好的 NV12 再排一次(损坏画面)。 */
        if (g_h264_ctx.recv.ext_frame_valid) {
            if (geom_ok) {
                video_intercom_h264_i420_to_nv12_inplace(g_h264_ctx.recv.ext_buf, w, h);
                landed = 1;
            } else {
                log_error("ext frame %ux%u != %dx%d, skip repack\n",
                          w, h, KWT_CAMERA_WIDTH, KWT_CAMERA_HEIGHT);
            }
        }

        if (swapped) {
            g_dec_repack_ms = timer_get_ms();

            /* 远端 PIP: fb5 已是 NV12, 直接 4x 抽取进 fb6. 只有本回调确实
             * 落了 320x240 的远端图才写, 否则会把旧/本地内容缩进 PIP. */
            if (landed && g_fb6_lock_created && g_h264_ctx.xsmt.pip_fb_draw) {
                struct fb_map_user fmap;

                os_mutex_pend(&g_fb6_lock, 0);
                memset(&fmap, 0, sizeof(fmap));
                if (fb_draw_getmap(g_h264_ctx.xsmt.pip_fb_draw, &fmap) == 0 && fmap.baddr) {
                    u8 *dy = fmap.baddr;
                    u8 *du = fmap.uv_baddr ? fmap.uv_baddr
                             : (fmap.baddr + KWT_PIP_WIDTH * KWT_PIP_HEIGHT);
                    u8 *su = map.uv_baddr ? map.uv_baddr
                             : (map.baddr + KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT);

                    if (dy && du) {
                        video_intercom_h264_encoder_nv12_scale_down(
                            map.baddr, su, KWT_CAMERA_WIDTH, KWT_CAMERA_HEIGHT, KWT_CAMERA_WIDTH,
                            dy, du, KWT_PIP_WIDTH, KWT_PIP_HEIGHT);
                        if (fmap.uv_baddr) {
                            DcuFlushinvRegion((void *)dy, KWT_PIP_WIDTH * KWT_PIP_HEIGHT);
                            DcuFlushinvRegion((void *)du, KWT_PIP_WIDTH * KWT_PIP_HEIGHT / 2);
                        } else {
                            DcuFlushinvRegion((void *)dy,
                                              KWT_PIP_WIDTH * KWT_PIP_HEIGHT * 3 / 2);
                        }
                    }
                    fb_draw_putmap(g_h264_ctx.xsmt.pip_fb_draw, &fmap);
                }
                os_mutex_post(&g_fb6_lock);
            }

            /* fb5 最终必须是本地自视图: 用租约里的 pristine 帧覆盖远端图,
             * 整个过程 UI 拿不到该 buffer, 所以中间态不会被渲染. */
            if (local_ok && video_intercom_h264_copy_local_to_fb5(&local, &map) == 0) {
                g_last_refresh_ms = timer_get_ms();
            }

            DcuFlushinvRegion((void *)g_h264_ctx.recv.ext_buf,
                              KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT * 3u / 2u);
        } else {
            DcuFlushinvRegion((void *)g_h264_ctx.recv.ext_buf, w * h * 3u / 2u);
        }

        fb_draw_putmap(g_h264_ctx.recv.fb5_draw, &map);
    }

    if (local_ok) {
        video_intercom_h264_borrow_release();
    }

    /* Non-zero only when at least one picture was actually drained and drawn. */
    return (drawn > 0) ? 1 : 0;
}

/* Decode + fb5 write runs in the "ui" task (the LVGL thread), mirroring the
 * JPEG receiver path in kid_wt_video.c: the worker hands one acquired frame
 * node to the ui task and waits until that task has finished writing the frame
 * buffer, so the fb5 producer never races the LVGL consumer.
 *
 * The queue node stays owned by the worker until the ui task signals
 * completion (the node is released at the top of the next loop iteration), so
 * g_dec_node is never overwritten while decode is still reading it. */
static u8 *g_dec_node;
static u32 g_dec_len;
static u32 g_dec_seq;
static u32 g_dec_enc_ts;
static volatile u32 g_dec_begin_ms;
static OS_SEM g_dec_done_sem;
static u8 g_dec_sem_created;
#define KWT_H264_DEC_DONE_TICKS  20   /* 200 ms: 单帧解码应远小于此, 仅为有界等待 */

static void video_intercom_h264_decoder_decode_ui(int arg)
{
    u32 seq, ts, begin_ms, done_ms;
    int drawn;

    (void)arg;

    /* g_dec_* 在 inflight 期间不会被 worker 改写: 它正阻塞等待完成. */
    seq      = g_dec_seq;
    ts       = g_dec_enc_ts;
    begin_ms = g_dec_begin_ms;

    g_dec_repack_ms = 0;
    drawn = video_intercom_h264_decoder_decode(g_dec_node, g_dec_len);

    /* swapped 模式下解码后还会把本地帧覆盖进 fb5; 统计点取"重排完成"时刻,
     * 不把本地拷贝算进远端解码延迟. */
    done_ms = g_dec_repack_ms ? g_dec_repack_ms : timer_get_ms();
    if (drawn) {
        vstream_video_stat_decode_done(seq, ts, done_ms);
    }
    log_info("decode: %ums", done_ms - begin_ms);

    /* 先清 inflight 再唤醒 worker: 顺序反了的话被唤醒的线程会看到仍在解码,
     * 再 pend 一次却等不到下一次 post. */
    g_dec_inflight = 0;
    os_sem_post(&g_dec_done_sem);
}

static int video_intercom_h264_decoder_decode_post(void)
{
    int msg[3] = { (int)video_intercom_h264_decoder_decode_ui, 1, 0 };

    if (os_taskq_post_type("ui", Q_CALLBACK, 3, msg)) {
        log_error("%s: post ui failed\n", __func__);
        return -1;
    }
    return 0;
}

static void video_intercom_h264_decoder_thread(void *priv)
{
    int len = 0;
    int ret;
    u32 recv_cnt = 0;
    u32 last_log = timer_get_ms();
    u32 seq = 0, enc_ts = 0;

    log_info("thread start, pid=%s\n", os_current_task());

    /* 接收队列在 vstream_receiver_open() 已建好, 消费者不再创建/等待生产者对象。
     * 帧节点由本消费者独占, 直接原地解码, 不再为解码拷贝一份 len 字节的临时缓冲。 */
    while (!g_h264_ctx.recv.exit_flag) {
        /* 上一帧还在 ui 任务里解码时不能再取帧: 解码串行在 ui 线程, 且上一帧
         * 的队列节点由 ui 任务持有, 完成前不能归还(生产者会复用)。 */
        while (g_dec_inflight) {
            (void)os_sem_pend(&g_dec_done_sem, KWT_H264_DEC_DONE_TICKS);
        }

        /* ui 任务已完成解码并交还 fb5, 现在才能归还上一帧节点。 */
        if (g_dec_node) {
            video_stream_recv_release_frame(g_dec_node);
            g_dec_node = NULL;
        }

        if (g_h264_ctx.recv.exit_flag) {
            break;
        }

        ret = vstream_recv_acquire_frame_meta(0, &g_dec_node, &len, VIDEO_FRAME, &seq, &enc_ts);
        if (ret != 0) {
            os_time_dly(1);
            continue;
        }

        ++recv_cnt;
        g_dec_len      = (u32)len;
        g_dec_seq      = seq;
        g_dec_enc_ts   = enc_ts;
        g_dec_begin_ms = timer_get_ms();
        vstream_video_stat_decode_begin(seq, enc_ts, g_dec_begin_ms);

        if (g_h264_swapped) {
            /* 编码 worker 必须先发布一帧 pristine NV12 并保持到我们取用.
             * 等待发生在本 worker(独立线程), 不阻塞 ui; 取不到就丢这一帧
             * (绝不能解码到只有远端画面的 fb5). 等待期间置 g_dec_waiting,
             * 让本地刷新回调让路, 否则 refresh 会抢走唯一发布窗口导致远端
             * 解码一直失败(fb6 冻结)。 */
            u32 waited = 0;

            g_dec_waiting = 1;
            while (waited < 60u && !g_h264_ctx.recv.exit_flag) {
                g_borrow_want = 1;
                if (g_borrow_state == KWT_BORROW_PUBLISHED) {
                    break;
                }
                os_time_dly(1);
                ++waited;
            }
            if (g_borrow_state != KWT_BORROW_PUBLISHED) {
                g_dec_waiting = 0;
                g_borrow_want = 0;
                log_info("%s: no pristine frame from encoder, drop remote frame\n",
                         __func__);
                video_stream_recv_release_frame(g_dec_node);
                g_dec_node = NULL;
                continue;
            }
        }

        g_dec_waiting = 0;
        g_dec_inflight = 1;   /* 必须在 post 之前置位, ui 可能立刻执行并清除 */
        if (video_intercom_h264_decoder_decode_post() != 0) {
            /* 投递失败不会有完成回调, 不能等: 立即归还节点并丢帧。 */
            g_dec_inflight = 0;
            video_stream_recv_release_frame(g_dec_node);
            g_dec_node = NULL;
        }

        if (timer_get_ms() - last_log > 1000) {
            log_info("rx fps=%u\n", recv_cnt);
            last_log = timer_get_ms();
            recv_cnt = 0;
        }

        os_time_dly(1);
    }

    log_info("thread exit\n");
    os_task_del_res(OS_TASK_SELF);
}

/* ============================================================================
 * Pipeline implementation — exposed through video_ops.xsmt / video_ops.recv
 * (see kid_wt_video_common.h).
 * ============================================================================ */

static int video_intercom_h264_encoder_get_status(void)
{
    return (g_h264_ctx.xsmt.cam_handle != NULL) ? 1 : 0;
}

typedef struct {
    void *malloc_fn;
    void *realloc_fn;
    void *free_fn;
} mpi_mem_outside_allocator_t;

extern int mpi_mem_set_outside_allocator(const mpi_mem_outside_allocator_t *allocator);

static void *video_intercom_h264_mpi_malloc(size_t sz)
{
    log_info("%s: sz=%u", __func__, sz);
    return KWT_MALLOC(sz);
}

static void video_intercom_h264_mpi_free(void *p)
{
    KWT_FREE(p);
}

static int video_intercom_h264_encoder_start(void)
{
    int ret;

    log_info("%s: enter\n", __func__);
    KWT_MEM_STATS("h264.xsmt.start enter");

    /* already started? */
    if (g_h264_ctx.xsmt.cam_handle != NULL) {
        log_info("%s: already started\n", __func__);
        return 0;
    }

#if KWT_DISABLE_ENCODE
    log_info("%s: encode disabled by KWT_DISABLE_ENCODE, skip\n", __func__);
    return 0;
#endif

    /* Full duplex: every device encodes. The persisted role only drives BT
     * paging/reconnect arbitration; it no longer gates media residency. */
    /* MPI outside allocator is process-global and is installed by the encoder
     * on every role. TinyH264 keeps its own video_1_register_alloc registry;
     * both ultimately allocate from the same SRAM heap in full duplex. */
    ret = mpi_mem_set_outside_allocator(&(mpi_mem_outside_allocator_t) {
        .malloc_fn = video_intercom_h264_mpi_malloc,
        .realloc_fn = NULL,
        .free_fn = video_intercom_h264_mpi_free
    });
    if (ret != 0) {
        log_error("mpi_mem_set_outside_allocator failed");
        return -1;
    }

    /* --- 1. open camera --- */
    ret = app_camera_open(0, (char *)KWT_CAMERA_SENSOR, &g_h264_ctx.xsmt.cam_handle);
    if (ret != APP_CAMERA_OK) {
        log_error("%s: app_camera_open failed (ret=%d)\n", __func__, ret);
        g_h264_ctx.xsmt.cam_handle = NULL;
        KWT_MEM_STATS("h264.xsmt.cam_open_fail");
        return -1;
    }
    KWT_MEM_STATS("h264.xsmt.cam_open");

    /* --- 2. open camera source (VI + VPSS group) --- */
    if (!app_camera_src_is_opened(g_h264_ctx.xsmt.cam_handle)) {
        ret = app_camera_src_open(g_h264_ctx.xsmt.cam_handle);
        if (ret != APP_CAMERA_OK) {
            log_error("%s: app_camera_src_open failed (ret=%d)\n", __func__, ret);
            app_camera_close(&g_h264_ctx.xsmt.cam_handle);
            KWT_MEM_STATS("h264.xsmt.cam_src_fail");
            return -1;
        }
    }
    KWT_MEM_STATS("h264.xsmt.cam_src");

    /* --- 3. VPSS OFFLINE NV12 channel --- */
    ret = video_intercom_h264_encoder_vpss_open(g_h264_ctx.xsmt.cam_handle);
    if (ret != 0) {
        log_error("%s: video_intercom_h264_encoder_vpss_open failed\n", __func__);
        app_camera_src_close(g_h264_ctx.xsmt.cam_handle);
        app_camera_close(&g_h264_ctx.xsmt.cam_handle);
        return -1;
    }
    KWT_MEM_STATS("h264.xsmt.vpss_open");

    /* --- 4. SOFT_264 encoder channel (manual feed, no VPSS->VENC bind) --- */
    ret = video_intercom_h264_encoder_venc_open();
    if (ret != 0) {
        log_error("%s: video_intercom_h264_encoder_venc_open failed\n", __func__);
        video_intercom_h264_encoder_vpss_close(g_h264_ctx.xsmt.cam_handle);
        app_camera_src_close(g_h264_ctx.xsmt.cam_handle);
        app_camera_close(&g_h264_ctx.xsmt.cam_handle);
        return -1;
    }

    KWT_MEM_STATS("h264.xsmt.venc_start");

    /* --- 5. local camera PIP producer (fb6) --- */
    ret = video_intercom_h264_encoder_pip_open();
    if (ret != 0) {
        log_error("%s: video_intercom_h264_encoder_pip_open failed\n", __func__);
        video_intercom_h264_encoder_venc_close();
        video_intercom_h264_encoder_vpss_close(g_h264_ctx.xsmt.cam_handle);
        app_camera_src_close(g_h264_ctx.xsmt.cam_handle);
        app_camera_close(&g_h264_ctx.xsmt.cam_handle);
        return -1;
    }

    /* --- 6. allocate video lbuf in the sender --- */
    ret = vstream_sender_queue_init(VSTREAM_QUEUE_VIDEO);
    if (ret != 0) {
        log_error("%s: vstream_sender_queue_init(VIDEO) failed\n", __func__);
        video_intercom_h264_encoder_pip_close();
        video_intercom_h264_encoder_venc_close();
        video_intercom_h264_encoder_vpss_close(g_h264_ctx.xsmt.cam_handle);
        app_camera_src_close(g_h264_ctx.xsmt.cam_handle);
        app_camera_close(&g_h264_ctx.xsmt.cam_handle);
        KWT_MEM_STATS("h264.xsmt.video_lbuf_fail");
        return -1;
    }
    /* 发送侧 video lbuf: 1 x (17,408 + 32) + 64 = 17,504 B; 单槽, 一帧在飞. */
    KWT_MEM_STATS("h264.xsmt.video_lbuf");

    /* --- 6b. 互换功能同步原语 (生命周期 = 编码会话; 会话内只建一次) ---
     * 创建失败只关闭"画面互换"功能, 绝不影响原有编码管线:
     * display_swap_toggle() 会检查这些标志并拒绝启用. */
    if (!g_fb6_lock_created) {
        if (os_mutex_create(&g_fb6_lock) != OS_NO_ERR) {
            log_error("%s: fb6 mutex create failed, swap disabled\n", __func__);
        } else {
            g_fb6_lock_created = 1;
        }
    }
    g_borrow_state    = KWT_BORROW_IDLE;
    g_borrow_want     = 0;
    g_h264_swapped    = 0;
    g_refresh_pending = 0;
    g_last_refresh_ms = 0;

    /* --- 7. launch worker thread --- */
    g_h264_ctx.xsmt.exit_flag = 0;
    /* stksize 以 4 字节 word 为单位: 512 words = 2048 B */
    ret = os_task_create_affinity_core(video_intercom_h264_encoder_thread, NULL, 20, 512, 0, "video_intercom_h264_enc", 1);
    if (ret != 0) {
        log_error("%s: thread_fork failed (ret=%d)\n", __func__, ret);
        vstream_sender_queue_deinit(VSTREAM_QUEUE_VIDEO);
        video_intercom_h264_encoder_pip_close();
        video_intercom_h264_encoder_venc_close();
        video_intercom_h264_encoder_vpss_close(g_h264_ctx.xsmt.cam_handle);
        app_camera_src_close(g_h264_ctx.xsmt.cam_handle);
        app_camera_close(&g_h264_ctx.xsmt.cam_handle);
        return -1;
    }

    KWT_MEM_STATS("h264.xsmt.thread");

    log_info("%s: done (full duplex)\n", __func__);
    KWT_MEM_STATS("h264.xsmt.start done");
    return 0;
}

static void video_intercom_h264_encoder_stop(void)
{
    /* Teardown is STATE-based, not role-based: if the persisted role changed
     * while the encoder was running, a role guard here would skip the teardown
     * and leak the camera/VPSS/VENC (and later UAF when the sender queues are
     * freed).  cam_handle==NULL is the real "never started" proof. */
    log_info("%s: enter\n", __func__);
    KWT_MEM_STATS("h264.xsmt.stop enter");

    if (g_h264_ctx.xsmt.cam_handle == NULL) {
        return;
    }

    /* 1. stop the worker first: it must not touch the VPSS/VENC channels or the
     *    fb6 producer after they are torn down. */
    g_h264_ctx.xsmt.exit_flag = 1;
    while (OS_TASK_NOT_EXIST != os_task_del_req("video_intercom_h264_enc")) {
        os_time_dly(1);
    }

    /* 2. 只有启用过互换的会话才需要排空 ui 侧刷新回调; 未启用时保持原
     *    拆除路径不变. */
    if (g_h264_swap_gen) {
        video_intercom_h264_ui_barrier();
    }
    g_borrow_state = KWT_BORROW_IDLE;
    g_borrow_want  = 0;

    /* 3. drain + tear down VENC, then the VPSS channel */
    video_intercom_h264_encoder_venc_close();
    video_intercom_h264_encoder_vpss_close(g_h264_ctx.xsmt.cam_handle);

    /* 3. stop the local PIP (fb6 software producer, then the LVGL widget) */
    video_intercom_h264_encoder_pip_close();

    /* 4. close the camera source (VI + VPSS group), then the camera */
    app_camera_src_close(g_h264_ctx.xsmt.cam_handle);
    app_camera_close(&g_h264_ctx.xsmt.cam_handle);

    /* 5. free the video lbuf in the sender */
    vstream_sender_queue_deinit(VSTREAM_QUEUE_VIDEO);

    memset(&g_h264_ctx.xsmt, 0, sizeof(g_h264_ctx.xsmt));

    log_info("%s: done\n", __func__);

    /* 与 h264.xsmt.start enter 配对: 两点之差 = 整个 encode 会话的净驻留。
     * 若两者不等, 说明有资源在拆除路径上泄漏 (历史问题是 VPSS 组/frame 未归还)。 */
    KWT_MEM_STATS("h264.xsmt.stop done");
}

static int video_intercom_h264_decoder_get_status(void)
{
    return (g_h264_ctx.recv.is_running != 0 && !g_h264_ctx.recv.exit_flag) ? 1 : 0;
}

static void video_intercom_h264_decoder_stop(void);

static int video_intercom_h264_decoder_start(void)
{
    int ret;

#if KWT_DISABLE_DECODE
    log_info("%s: decode disabled by KWT_DISABLE_DECODE, skip\n", __func__);
    return 0;
#endif

    /* idempotent */
    if (video_intercom_h264_decoder_get_status()) {
        log_info("already started\n");
        return 0;
    }

    /* 新会话从 normal 布局开始. 用全局 IRQ 锁与 core 1 上的 ui/worker 串行
     * (br33 的 local_irq_disable 是跨核 test-set 锁). 放在 idempotent 检查
     * 之后: 重复 start 不会把已互换的布局复位. */
    local_irq_disable();
    g_h264_swapped      = 0;
    g_h264_prev_swapped = 0;
    ++g_h264_recv_epoch;
    local_irq_enable();

    /* Full duplex: every device decodes the remote stream. */
    log_info("%s: enter\n", __func__);
    KWT_MEM_STATS("h264.recv.start enter");

    /* --- 1. fb5 software producer (LVGL widget created by the intercom UI;
     *        fb_draw_open is name-keyed and idempotent).
     *        必须先于解码器打开: 解码器的外部"当前帧"缓冲就是 fb5 的
     *        buffer, 注册发生在 Init 之后、第一次 Decode 之前。 --- */
    {
        struct fb_draw_info info;

        memset(&info, 0, sizeof(info));
        info.name    = KWT_RECV_FB_NAME;
        info.width   = KWT_CAMERA_WIDTH;
        info.height  = KWT_CAMERA_HEIGHT;
        info.format  = FB_COLOR_FORMAT_YUV420P;   /* 12bpp, 单块 Y+UV */
        info.fb_num  = 1;                         /* single buffer, mirrors JPEG path */
        info.combine = 1;
        /* 解码器外部帧要求 w*h*3/2 + 32 (帧尾可越界读 32B); uv_size=0 保持
         * fbvirtual 单块分配路径(uv_baddr == NULL)。 */
        info.ysize   = (u32)KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT * 3u / 2u + 32u;
        g_h264_ctx.recv.fb5_draw = fb_draw_open(&info);
        if (!g_h264_ctx.recv.fb5_draw) {
            log_error("%s: fb_draw_open(%s) failed\n", __func__, KWT_RECV_FB_NAME);
            KWT_MEM_STATS("h264.recv.fb5_fail");
            return -1;
        }
        /* 与 kid_wt_video.c 的 fb5/fb6 软件生产者一致: 单缓冲走 replay 路径,
         * 所有权判定交给应用层串行 (解码+getmap/putmap 由 ui 任务独占执行)。 */
        dev_ioctl(g_h264_ctx.recv.fb5_draw, FBIOSET_REPLAY_MODE, 1);
    }
    /* fb5 远端画面 320x240 YUV420 单缓冲 (~115.2 KB), slave 侧仅次于解码器
     * DPB 的一笔。 */
    KWT_MEM_STATS("h264.recv.fb5");

    /* --- 2. software H264 decoder --- */
    if (video_intercom_h264_decoder_open() != 0) {
        fb_draw_close(g_h264_ctx.recv.fb5_draw);
        g_h264_ctx.recv.fb5_draw = NULL;
        return -1;
    }

    /* --- 3. decoder external current-frame buffer = fb5.  MANDATORY: when
     *        registered, the new decoder lib allocates only one DPB picture
     *        (the reference) and writes the current picture straight into fb5,
     *        saving 115,247 B.  Never proceed to decode without it — the lib
     *        would silently allocate a second picture. --- */
    if (video_intercom_h264_decoder_attach_output() != 0) {
        log_error("%s: fb5 shared output unavailable, refusing to decode\n", __func__);
        video_intercom_h264_decoder_close();
        fb_draw_close(g_h264_ctx.recv.fb5_draw);
        g_h264_ctx.recv.fb5_draw = NULL;
        return -1;
    }

    /* --- 3. worker thread --- */
    /* 信号量跨 start/stop 存活, 不能删: 已投递给 ui 任务但尚未执行的解码回调
     * 仍会在结束时 post 它. 重复 start (KEY-4 互换) 只需创建一次。 */
    if (!g_dec_sem_created) {
        if (os_sem_create(&g_dec_done_sem, 0) != 0) {
            log_error("%s: os_sem_create failed\n", __func__);
            video_intercom_h264_decoder_close();
            fb_draw_close(g_h264_ctx.recv.fb5_draw);
            g_h264_ctx.recv.fb5_draw = NULL;
            return -1;
        }
        g_dec_sem_created = 1;
    }
    g_dec_node     = NULL;
    g_dec_inflight = 0;

    g_h264_ctx.recv.exit_flag = 0;
    /* stksize 以 4 字节 word 为单位: 512 words = 2048 B */
    ret = os_task_create_affinity_core(video_intercom_h264_decoder_thread, NULL, 20, 512, 0, "video_intercom_h264_dec", 1);
    if (ret != 0) {
        log_error("%s: task create failed (ret=%d)\n", __func__, ret);
        /* 外部帧缓冲(fb5)必须活到 video_1_deinit() 返回: 先关解码器再关 fb5。 */
        video_intercom_h264_decoder_close();
        fb_draw_close(g_h264_ctx.recv.fb5_draw);
        g_h264_ctx.recv.fb5_draw = NULL;
        return -1;
    }

    KWT_MEM_STATS("h264.recv.thread");

    g_h264_ctx.recv.is_running = 1;

    /* 消费者(worker 线程 + fb5)已就绪, 才允许接收端把 VIDEO 帧入队 */
    if (vstream_recv_subscribe(VSTREAM_RX_MASK_VIDEO) != 0) {
        log_error("%s: vstream subscribe VIDEO failed\n", __func__);
        video_intercom_h264_decoder_stop();   /* 线程/fb5/解码器回滚 */
        return -1;
    }

    log_info("%s: done (full duplex)\n", __func__);
    KWT_MEM_STATS("h264.recv.start done");
    return 0;
}

static void video_intercom_h264_decoder_stop(void)
{
    /* Teardown is STATE-based, not role-based: a role change while the decoder
     * is running must not leave fb5/the decoder/the worker alive while the
     * receiver queues are freed (UAF).  The state check below is the real guard. */

    /* 生产者先于消费者: 退订 ack 即证明接收端不会再向 VIDEO 队列入帧.
     * 退订失败(ack 超时/投递失败)时生产者可能仍在入队, 此时拆线程/fb5/解码器
     * 会把帧留给下一会话(新的解码器会先消费到旧帧), 故保留现场待下次 stop. */
    if (vstream_recv_unsubscribe(VSTREAM_RX_MASK_VIDEO) != 0) {
        log_error("%s: unsubscribe VIDEO failed, keep consumer\n", __func__);
        return;
    }

    if (!video_intercom_h264_decoder_get_status() &&
        !g_h264_ctx.recv.decoder_inited && !g_h264_ctx.recv.fb5_draw) {
        return;
    }

    g_h264_ctx.recv.exit_flag = 1;
    while (OS_TASK_NOT_EXIST != os_task_del_req("video_intercom_h264_dec")) {
        os_time_dly(1);
    }
    log_info("thread killed\n");

    g_h264_ctx.recv.is_running = 0;

    /* 排空 ui 侧在飞的 decode/refresh 回调, 之后才能 deinit 解码器并关 fb5
     * (否则回调可能在 fb5 释放后仍去 getmap/写). 未启用过互换时保持原拆除
     * 路径不变. */
    if (g_h264_swap_gen) {
        video_intercom_h264_ui_barrier();
    }

    /* 解码器先于 fb5 拆除: 外部当前帧缓冲(fb5)必须活到 video_1_deinit()
     * (Shutdown)返回, 且 close 里会 FlushDpb + 排空最后一帧到 fb5。 */
    video_intercom_h264_decoder_close();

    /* 拆 fb5 前先排空 LIST==2 在飞异步渲染, 否则释放 buffer 后异步渲染线程仍读
     * 该 buffer -> use-after-free (与 kid_wt_video.c 的 fb5 拆除同因)。 */
    {
        lv_video_disp_handle_t *handle = lv_port_video_disp_get_instance_by_fb_index(5);
        if (handle) {
            lvgl_video_exit_drain(handle);
            log_info("lvgl_video_exit_drain done\n");
        }
    }

    if (g_h264_ctx.recv.fb5_draw) {
        fb_draw_close(g_h264_ctx.recv.fb5_draw);
        g_h264_ctx.recv.fb5_draw = NULL;
        log_info("fb5 software producer closed\n");
    }

    memset(&g_h264_ctx.recv, 0, sizeof(g_h264_ctx.recv));

    /* 与 h264.recv.start enter 配对: 两点之差 = 整个 decode 会话的净驻留。 */
    KWT_MEM_STATS("h264.recv.stop done");
}

/* ============================================================================
 * Pipeline operations — the only external interface of this module.
 * ============================================================================ */

static int video_intercom_h264_display_swap_toggle(void)
{
    /* 纯本地布局切换: 只翻转一个 ui-owned 标志, 不重建线程/解码器/VENC/控件.
     * 需要 recv(fb5) 与 xsmt(fb6) 都活着, 否则拒绝. */
    if (!video_intercom_h264_decoder_get_status() ||
        !video_intercom_h264_encoder_get_status() ||
        !g_h264_ctx.xsmt.pip_fb_draw || !g_h264_ctx.recv.fb5_draw ||
        !g_fb6_lock_created) {
        log_info("%s: pipeline not running, refuse\n", __func__);
        return -1;
    }

    if (video_intercom_h264_ui_sync(video_intercom_h264_swap_apply_fn) != 0) {
        return -1;
    }

    log_info("%s: layout=%u (0 remote full / 1 local full)\n",
             __func__, g_h264_swap_result);
    return g_h264_swap_result ? 1 : 0;
}

/* 对端丢帧后请求: 只置 VENC 的 sticky 标志, 由 venc 工作线程在下一帧消费。
 * 本函数运行在对端的 vstream_recv_task, 不碰编码器内部状态。 */
static int video_intercom_h264_request_idr(u32 last_delivered_seq, u16 gop)
{
    if (!g_h264_ctx.xsmt.venc_started) {
        log_info("%s: not encoding, ignore (seq=%u gop=%u)",
                 __func__, last_delivered_seq, gop);
        return -1;
    }
    log_info("%s: peer idr_req seq=%u gop=%u -> force key",
             __func__, last_delivered_seq, gop);
    return (mpi_venc_request_keyframe(g_h264_ctx.xsmt.venc_chn) == MPI_SUCCESS) ? 0 : -1;
}

const struct video_pipeline_ops video_ops = {
    .xsmt = {
        .start      = video_intercom_h264_encoder_start,
        .stop       = video_intercom_h264_encoder_stop,
        .get_status = video_intercom_h264_encoder_get_status,
        .request_idr = video_intercom_h264_request_idr,
    },
    .recv = {
        .start      = video_intercom_h264_decoder_start,
        .stop       = video_intercom_h264_decoder_stop,
        .get_status = video_intercom_h264_decoder_get_status,
    },
    .display_swap_toggle = video_intercom_h264_display_swap_toggle,
    .role_changed        = NULL,
};

#endif /* TCFG_VSTREAM_TRANSFER && KWT_USE_H264 */
