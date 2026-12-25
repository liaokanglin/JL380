
/**
 * @brief  KWT Video — Camera → JPEG encode → vstream sender bridge.
 *
 *         Opens the camera, sets up a VPSS→VENC(JPEG) hardware pipeline,
 *         polls encoded frames, and feeds them into vstream_send_frame()
 *         for transmission over SPP to the remote KWT device.
 *
 *         On-screen layout (KEY 4 cycles, see video_intercom_display_swap_toggle):
 *           0 remote full : HW JPEG VDEC → fb5 (full),  local camera → fb6 (PIP)
 *           1 local full  : HW JPEG VDEC → fb5 (staging only), 4x decimate → fb6
 *                           (remote PIP), local camera NV12 → fb5 (full)
 *           2 remote only : HW JPEG VDEC → fb5 (full), fb6 widget hidden
 *
 *         Layout changes never rebuild the pipeline: they flip a flag on the
 *         "ui" task behind a Q_CALLBACK barrier (same as the H264 path).  The
 *         shared JPEG hardware is used through the existing per-frame arbiter;
 *         the single fb5 buffer doubles as the decode staging buffer in layout
 *         1, so no extra 320x240 frame allocation is needed.
 *
 *         Reference: apps/common/video/mpi_app/camera/app_camera_net_stream.c
 *         (Uses the same hardware pipeline; net_rt_send_frame→UDP replaced
 *          by vstream_send_frame→SPP.)
 */

#include "system/includes.h"
#include "app_config.h"
#include "app_camera_mpi.h"
#include "app_camera_mpi_priv.h"   /* for direct access to ctx->vpss_grp */
#include "mpi_common.h"
#include "mpi_sys.h"
#include "mpi_vpss.h"
#include "mpi_venc.h"
#include "mpi_vdec.h"
#include "vstream_common.h"
#include "kid_wt_app.h"    /* kwt_get_spp_connect() — gate TX on the SPP link */
#include "kid_mem_dbg.h"   /* KWT_MEM_STATS — heap marker at each alloc step */
#include "lvgl_video_init.h"
#include "lv_port_video_disp.h"   /* lv_port_video_disp_get_instance_by_fb_index() */
#include "asm/dcache.h"   /* DcuFlushinvRegion — flush CPU-written fb before putmap */
#include "fb.h"           /* fb_draw_open/getmap/putmap/close */
#include "spp_transfer.h"
#include "vstream_cmd.h"      /* video end-to-end latency stat */

#define LOG_TAG             "[KWT_VIDEO]"
#define LOG_ERROR_ENABLE
//#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#if TCFG_VSTREAM_TRANSFER && !KWT_USE_H264
#include "kid_wt_video_common.h"

extern u32 timer_get_ms(void);

typedef struct {
    app_camera_handle_t cam_handle;     /* camera context from app_camera_open() */
    mpi_vpss_grp_t      vpss_grp;       /* cached VPSS group for worker thread */
    mpi_vpss_chn_t      vpss_chn;       /* VPSS output channel (OFFLINE 420SP) -> VENC */
    mpi_venc_chn_t      venc_chn;       /* JPEG encoder channel */
    void               *pip_fb_draw;    /* software fb6 producer (local/remote PIP) */
    u8                  exit_flag;      /* signal worker thread to stop */
    int                 thread_pid;     /* worker thread handle */
} video_intercom_encoder_ctx_t;

typedef struct {
    void               *fb_draw;                 /* fb5 producer (remote decode + staging) */
    u8                  exit_flag;               /* signal worker thread to stop */
    int                 is_running;              /* worker thread running */
    mpi_vdec_chn_t      vdec_chn;                /* HW JPEG VDEC channel (-1 = none) */
    struct fb_map_user  hw_map;                  /* fb map borrowed by the direct VDEC output */
    u8                  hw_map_valid;            /* hw_map holds a not-yet-putmap'd buffer */
    u8                  hw_dec_started;          /* HW VDEC is live (all layouts) */
} video_intercom_decoder_ctx_t;

/* xsmt (local camera TX) and recv (remote decode RX) share one module context.
 * They run concurrently, so each direction keeps its own sub-context. */
typedef struct {
    video_intercom_encoder_ctx_t xsmt;
    video_intercom_decoder_ctx_t recv;
} video_intercom_ctx_t;

static video_intercom_ctx_t g_ctx;

/* ============================================================================
 * Layout (KEY 4) and the fb5 borrow window.
 *
 * Layout 1 keeps the HW VDEC target on fb5 (so the VDEC channel is never
 * torn down) and uses fb5 as the staging buffer inside the existing ui-task
 * ownership window:
 *     HW decode remote -> fb5
 *     4x decimate fb5 -> fb6 (the remote PIP)
 *     copy the pristine local camera frame into fb5 (full-screen self view)
 *     one flush/putmap for fb5 (+ one for fb6)
 * The transient remote picture in fb5 is never sampled by the renderer
 * because decode and LVGL render both run on the "ui" task.
 *
 * No 320x240 staging buffer is allocated: fb5 itself is the staging buffer.
 * The local camera frame is borrowed from the encoder worker's VPSS frame
 * (still pristine NV12) under a short lease, mirroring the H264 path.
 * ========================================================================== */
#define KWT_LAYOUT_REMOTE_FULL   0
#define KWT_LAYOUT_LOCAL_FULL    1
#define KWT_LAYOUT_REMOTE_ONLY   2
#define KWT_LAYOUT_COUNT         3

static volatile u8 g_disp_layout;       /* written on "ui" only */
static volatile u8 g_layout_next;       /* target carried into the ui callback */
static volatile u32 g_layout_epoch;     /* session epoch the target belongs to */

#define KWT_BORROW_IDLE        0
#define KWT_BORROW_PUBLISHED   1
#define KWT_BORROW_READER      2
#define KWT_BORROW_WAIT_TICKS  15       /* 150 ms: wait for a reader to arrive */
#define KWT_BORROW_READER_TICKS 500     /* 5 s: a reader is actively copying */
#define KWT_LOCAL_REFRESH_MS   60u      /* self-view fill-in period */
#define KWT_REMOTE_ACTIVE_MS   300u     /* decode seen within this -> no refresh */
#define KWT_DEC_LEASE_WAIT_TICKS 60     /* decoder worker waits for a publication */

static volatile u8  g_borrow_state;
static volatile u8  g_borrow_want;      /* 1 while a decode/refresh reader is expected */
static mpi_video_frame_info_t g_borrow_desc;

static OS_MUTEX g_fb6_lock;
static u8       g_fb6_lock_created;

/* Shared with the decoder worker / ui decode callback (declared here because
 * the encoder worker above them in this file reads the gates). */
static volatile u8  g_dec_inflight;
static volatile u8  g_dec_waiting;      /* decoder worker is waiting for a lease */
static volatile u8  g_refresh_pending;
static volatile u32 g_last_refresh_ms;
static volatile u32 g_last_decode_ms;
static volatile u32 g_recv_epoch;       /* bumped on recv start/stop (ui) */

static volatile u32 g_ui_sync_gen;
static volatile u32 g_ui_sync_done;

static void video_intercom_local_refresh_ui(int arg);

/* ui-task barrier: same Q_CALLBACK FIFO as the decode/refresh posts, so any
 * queued decode callback has completed when this returns.  Every entry point
 * that frees fb5/fb6 or the VDEC channel must run behind it. */
static void video_intercom_ui_sync_fn(int gen)
{
    g_ui_sync_done = (u32)gen;
}

static int video_intercom_ui_sync(void (*fn)(int))
{
    u32 gen;
    int msg[3];

    if (!strcmp(os_current_task(), "ui")) {
        fn((int)++g_ui_sync_gen);
        return 0;
    }

    gen = ++g_ui_sync_gen;
    msg[0] = (int)fn;
    msg[1] = 1;
    msg[2] = (int)gen;

    if (os_taskq_post_type("ui", Q_CALLBACK, 3, msg)) {
        log_error("%s: post ui failed\n", __func__);
        return -1;
    }
    for (int i = 0; i < 100; i++) {         /* 100 x 1 tick = 1 s bound */
        if (g_ui_sync_done == gen) {
            return 0;
        }
        os_time_dly(1);
    }
    log_error("%s: ui sync timeout\n", __func__);
    return -1;
}

/* Returns 0 only when the ui task confirmed it drained every callback that was
 * queued before the barrier.  Callers that free fb5/fb6 or destroy the VDEC
 * must fail closed (keep the resource) when this returns -1. */
static int video_intercom_ui_barrier(void)
{
    return video_intercom_ui_sync(video_intercom_ui_sync_fn);
}

/* Session start resets the layout to 0.  If the fb6 widget survived a previous
 * layout-2 session (hidden + first_frame_shown==1), the render path will not
 * auto-show it again, so explicitly resume it on "ui". */
static void video_intercom_pip_resume_ui(int arg)
{
    lv_video_disp_handle_t *pip;

    (void)arg;
    pip = lv_port_video_disp_get_instance_by_fb_index(6);
    if (pip) {
        lv_port_video_disp_resume(pip);
    }
}

static void video_intercom_pip_resume_post(void)
{
    int msg[3] = { (int)video_intercom_pip_resume_ui, 1, 0 };

    if (os_taskq_post_type("ui", Q_CALLBACK, 3, msg)) {
        log_error("%s: post ui failed\n", __func__);
    }
}

/* ============================================================================
 * Explicit per-frame arbitration for the single BR33 JPEG core.
 *
 * TX (hardware JPEG encode) and RX (hardware JPEG decode) must not overlap.
 * Each side acquires this binary semaphore with a bounded timeout, performs
 * exactly one frame, then releases it. On timeout the frame is abandoned
 * (no software fallback, no retry loop).
 * Timeout matches the existing get_stream timeout used below (30 ticks=300ms).
 * ============================================================================ */
#define KWT_JPEG_ARB_TIMEOUT_TICKS  30
static OS_SEM g_jpeg_arb_sem;
static u8 g_jpeg_arb_created;

static int video_intercom_jpeg_arb_init(void)
{
    if (!g_jpeg_arb_created) {
        if (os_sem_create(&g_jpeg_arb_sem, 1) != 0) {
            log_error("%s: sem create failed\n", __func__);
            return -1;
        }
        g_jpeg_arb_created = 1;
    }
    return 0;
}

static int video_intercom_jpeg_arb_acquire(void)
{
    return (os_sem_pend(&g_jpeg_arb_sem, KWT_JPEG_ARB_TIMEOUT_TICKS) == 0) ? 0 : -1;
}

static void video_intercom_jpeg_arb_release(void)
{
    os_sem_post(&g_jpeg_arb_sem);
}

static void *video_intercom_fb_draw_open(const char *name, u32 w, u32 h)
{
    struct fb_draw_info info;

    memset(&info, 0, sizeof(info));
    info.name        = (char *)name;
    info.width       = w;
    info.height      = h;
    info.real_width  = w;   /* v_xres/v_yres: fb consumers use them as the frame size */
    info.real_height = h;
    info.format      = FB_COLOR_FORMAT_YUV420P;   /* NV12, matches the LVGL widget */
    /* fb5 只用单缓冲: 生产(VDEC+本地覆盖)与消费(LVGL render)都在 ui 任务上串行,
     * 单缓冲同时就是布局 1 的解码暂存区 —— 不要再改成 2 缓冲。 */
    info.fb_num      = 1;
    info.combine     = 1;                         /* composite via fb_out */
    /* 单个连续 NV12 缓冲: Y 平面后紧跟 UV (uv_baddr == NULL)。尾部留 32B slack,
     * 供 HW VDEC OUTPUT_FRAME 整帧 (Y+UV) 直接写入而不越界。 */
    info.ysize       = (u32)w * h * 3u / 2u + 32u;
    info.uv_size     = 0;   /* keep fbvirtual's single contiguous NV12 path */

    void *fb = fb_draw_open(&info);
    if (fb == NULL) {
        log_error("%s: failed to open fb draw", __func__);
        return NULL;
    }

    dev_ioctl(fb, FBIOSET_REPLAY_MODE, 1);

    return fb;
}

/* --------------------------------------------------------------------------
 * Local PIP (fb6) — software producer, same model as the H264 path.
 *
 * The encoder worker decimates the very VPSS frame it is about to encode into
 * fb6 before releasing it.  In layout 1 the ui decode callback owns fb6
 * instead (the remote PIP), so all writers take g_fb6_lock and re-check the
 * layout after acquiring it.  The VPSS->VO hardware path is gone: it would
 * fight the decoder for fb5 in layout 1 and cannot be retargeted without
 * rebuilding channels (the operation that used to crash on KEY 4).
 * -------------------------------------------------------------------------- */

/* NV12 320x240 -> NV12 80x60, nearest-neighbour 4x decimation (same algorithm
 * as kid_wt_video_h264.c).  Source and destination are semi-planar: Y plane
 * followed by an interleaved UV plane; only the block origin is sampled. */
static void video_intercom_nv12_scale_down(const u8 *src_y, const u8 *src_uv,
        u32 src_w, u32 src_h, u32 src_stride,
        u8 *dst_y, u8 *dst_uv,
        u32 dst_w, u32 dst_h)
{
    u32 sx = src_w / dst_w;
    u32 sy = src_h / dst_h;
    u32 uv_w = dst_w / 2;
    u32 uv_h = dst_h / 2;
    u32 dy, dx;

    if (sx == 0 || sy == 0) {
        return;
    }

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

/* Copy a pristine NV12 frame into an fb5 map (stride == width for VPSS NV12
 * and for the single-block fb allocation, so both planes are contiguous). */
static int video_intercom_copy_local_to_fb5(const mpi_video_frame_info_t *f,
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

/* Publish the pristine NV12 VPSS frame.  Called by the encoder worker right
 * after mpi_vpss_get_chn_frame(), i.e. before anything can mutate the frame. */
static void video_intercom_borrow_publish(const mpi_video_frame_info_t *frame)
{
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

/* Close the publication before mpi_vpss_release_chn_frame()/VENC.  If a reader
 * was expected, wait for it to take and release the frame.  The wait is bounded:
 * the reader is the ui task, which must finish; on session stop or a wedged ui
 * we abandon the lease rather than block app_core forever. */
static void video_intercom_borrow_close(void)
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
            log_error("%s: reader active for %u ticks\n", __func__, waited);
            logged = 1;
        }
        /* 媒体停止时 ui 读者不保证还能推进; 有界放弃, 由 stop 的 ui barrier
         * 负责在拆 fb 前排空这次拷贝。 */
        if (g_ctx.xsmt.exit_flag || waited >= 5000u) {
            log_error("%s: abandon lease state=%u waited=%u\n", __func__, st, waited);
            local_irq_disable();
            g_borrow_state = KWT_BORROW_IDLE;
            local_irq_enable();
            g_borrow_want = 0;
            return;
        }
        os_time_dly(1);
        ++waited;
    }
}

/* Non-blocking: the ui reader must never stall the LVGL task. */
static int video_intercom_borrow_acquire(mpi_video_frame_info_t *out)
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

static void video_intercom_borrow_release(void)
{
    local_irq_disable();
    if (g_borrow_state == KWT_BORROW_READER) {
        g_borrow_state = KWT_BORROW_IDLE;
    }
    local_irq_enable();
}

/* Layout 1 self-view fill-in while the peer is silent (no decode callback
 * runs then).  Runs on "ui"; never touches fb6 or the stats ring. */
static void video_intercom_local_refresh_ui(int arg)
{
    struct fb_map_user map;
    mpi_video_frame_info_t local;

    g_refresh_pending = 0;

    if (g_dec_waiting || g_dec_inflight) {
        return;                 /* decode already owns the publication window */
    }
    if ((u32)arg != g_recv_epoch || g_disp_layout != KWT_LAYOUT_LOCAL_FULL ||
        g_ctx.recv.exit_flag || !g_ctx.recv.fb_draw) {
        g_borrow_want = 0;
        return;
    }
    if (video_intercom_borrow_acquire(&local) != 0) {
        g_borrow_want = 0;
        return;
    }
    g_borrow_want = 0;

    memset(&map, 0, sizeof(map));
    if (fb_draw_getmap(g_ctx.recv.fb_draw, &map) == 0 && map.baddr) {
        if (video_intercom_copy_local_to_fb5(&local, &map) == 0) {
            DcuFlushinvRegion((void *)map.baddr,
                              KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT * 3u / 2u);
            g_last_refresh_ms = timer_get_ms();
        }
        fb_draw_putmap(g_ctx.recv.fb_draw, &map);
    }
    video_intercom_borrow_release();
}

/* Post a throttled local refresh while layout 1 is active.  The decode
 * callback already refreshes fb5 on every remote frame, so only fill gaps. */
static void video_intercom_encoder_post_refresh(void)
{
    int msg[3] = { (int)video_intercom_local_refresh_ui, 1, (int)g_recv_epoch };
    u32 now = timer_get_ms();

    if (g_dec_waiting || g_dec_inflight || g_refresh_pending ||
        !g_ctx.recv.fb_draw ||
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

static int video_intercom_pip_open(void)
{
    struct fb_draw_info info;

    if (g_ctx.xsmt.pip_fb_draw) {
        return 0;       /* a failed close kept the previous producer alive */
    }

    memset(&info, 0, sizeof(info));
    info.name    = KWT_PIP_FB_NAME;
    info.width   = KWT_PIP_WIDTH;
    info.height  = KWT_PIP_HEIGHT;
    info.real_width  = KWT_PIP_WIDTH;
    info.real_height = KWT_PIP_HEIGHT;
    info.format  = FB_COLOR_FORMAT_YUV420P;   /* NV12 semi-planar */
    info.fb_num  = 2;                         /* double buffering */
    info.combine = 1;                         /* composite via fb_out */

    g_ctx.xsmt.pip_fb_draw = fb_draw_open(&info);
    if (!g_ctx.xsmt.pip_fb_draw) {
        log_error("%s: fb_draw_open(%s) failed\n", __func__, KWT_PIP_FB_NAME);
        return -1;
    }
    /* 软件生产者走 replay 路径, 与 fb5 生产者一致: putmap 后立即可显示. */
    dev_ioctl(g_ctx.xsmt.pip_fb_draw, FBIOSET_REPLAY_MODE, 1);

    log_info("%s: software PIP %s %dx%d ok\n", __func__,
             KWT_PIP_FB_NAME, KWT_PIP_WIDTH, KWT_PIP_HEIGHT);
    return 0;
}

static void video_intercom_pip_close(void)
{
    void *pip;
    lv_video_disp_handle_t *handle;

    if (!g_ctx.xsmt.pip_fb_draw) {
        return;
    }

    /* 先排空 ui 侧刷新/解码回调; 再在 fb6 锁内摘掉生产者指针, 后续进入的
     * 解码回调只会看到 NULL 并跳过. 最后销毁控件并释放 buffer.
     * barrier 失败时保持现状(不释放), 由下一次 stop 重试, 避免 UAF。 */
    if (video_intercom_ui_barrier() != 0) {
        log_error("%s: ui barrier failed, keep %s producer\n", __func__, KWT_PIP_FB_NAME);
        return;
    }
    if (g_fb6_lock_created) {
        os_mutex_pend(&g_fb6_lock, 0);
        pip = g_ctx.xsmt.pip_fb_draw;
        g_ctx.xsmt.pip_fb_draw = NULL;
        os_mutex_post(&g_fb6_lock);
    } else {
        pip = g_ctx.xsmt.pip_fb_draw;
        g_ctx.xsmt.pip_fb_draw = NULL;
    }
    if (!pip) {
        return;
    }

    handle = lv_port_video_disp_get_instance_by_fb_index(6);
    if (handle) {
        lvgl_video_exit_drain(handle);
    }

    fb_draw_close(pip);
}

/* Layout 0: local camera PIP.  Reads the same VPSS frame the encoder is about
 * to consume, before mpi_vpss_release_chn_frame() recycles it. */
static void video_intercom_pip_push(const mpi_video_frame_info_t *frame)
{
    struct fb_map_user map;
    u8 *y_buf;
    u8 *uv_buf;

    if (!frame->y_addr || !frame->c_addr) {
        return;
    }
    /* No mutex => no safe way to share fb6 with the ui decode callback. */
    if (!g_fb6_lock_created) {
        return;
    }

    os_mutex_pend(&g_fb6_lock, 0);
    if (!g_ctx.xsmt.pip_fb_draw || g_disp_layout != KWT_LAYOUT_REMOTE_FULL) {
        os_mutex_post(&g_fb6_lock);
        return;                 /* closed / layout 1: ui owns fb6 / layout 2: hidden */
    }

    memset(&map, 0, sizeof(map));
    if (fb_draw_getmap(g_ctx.xsmt.pip_fb_draw, &map) != 0) {
        os_mutex_post(&g_fb6_lock);
        return;
    }

    y_buf  = map.baddr;
    uv_buf = map.uv_baddr ? map.uv_baddr
             : (map.baddr + KWT_PIP_WIDTH * KWT_PIP_HEIGHT);
    if (!y_buf || !uv_buf) {
        fb_draw_putmap(g_ctx.xsmt.pip_fb_draw, &map);
        os_mutex_post(&g_fb6_lock);
        return;
    }

    video_intercom_nv12_scale_down(frame->y_addr, frame->c_addr,
                                   KWT_CAMERA_WIDTH, KWT_CAMERA_HEIGHT, frame->stride,
                                   y_buf, uv_buf,
                                   KWT_PIP_WIDTH, KWT_PIP_HEIGHT);

    if (map.uv_baddr) {
        DcuFlushinvRegion((void *)map.baddr, KWT_PIP_WIDTH * KWT_PIP_HEIGHT);
        DcuFlushinvRegion((void *)map.uv_baddr, (KWT_PIP_WIDTH * KWT_PIP_HEIGHT) / 2);
    } else {
        DcuFlushinvRegion((void *)map.baddr, (KWT_PIP_WIDTH * KWT_PIP_HEIGHT * 3) / 2);
    }
    fb_draw_putmap(g_ctx.xsmt.pip_fb_draw, &map);
    os_mutex_post(&g_fb6_lock);
}

static int video_intercom_encoder_pipeline_open(app_camera_handle_t ctx)
{
    int ret;

    if (video_intercom_jpeg_arb_init() != 0) {
        return -1;
    }

    /* -------------------------- Main Display (encode) -------------------------- */
    ret = mpi_vpss_find_free_chn(ctx->vpss_grp, &g_ctx.xsmt.vpss_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: no free VPSS channel (ret=%d)\n", __func__, ret);
        goto exit;
    }

    /* OFFLINE 320x240 NV12: CPU-readable via mpi_vpss_get_chn_frame.  buf_size is
     * a POOL size (not a stride — the lib derives stride==width for
     * MPI_PIXEL_FMT_YUV420SP), sized as 2 whole frames + slop, mirroring
     * kid_wt_video_h264.c. */
    ret = mpi_vpss_create_chn(ctx->vpss_grp, g_ctx.xsmt.vpss_chn, &(mpi_vpss_chn_attr_t) {
        .width       = KWT_CAMERA_WIDTH,
        .height      = KWT_CAMERA_HEIGHT,
        .format      = MPI_PIXEL_FMT_YUV420SP,
        .yuv_order   = MPI_YUV_ORDER_YUYV,
        .output_mode = MPI_VPSS_OUTPUT_OFFLINE,
        .hw_id       = MPI_VPSS_HW_AUTO,
        .buf_addr    = NULL,
        .buf_size    = KWT_VPSS_OFFLINE_FRAME_POOL_SZ,
        .dst_fps     = KWT_CAMERA_FPS
    });
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_vpss_create_chn failed (ret=%d)\n", __func__, ret);
        goto exit;
    }

    ret = mpi_vpss_enable_chn(ctx->vpss_grp, g_ctx.xsmt.vpss_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_vpss_enable_chn failed (ret=%d)\n", __func__, ret);
        goto chn0_created;
    }

    /* -------------------------- software PIP (fb6) -------------------------- */
    ret = video_intercom_pip_open();
    if (ret != 0) {
        log_error("%s: video_intercom_pip_open failed\n", __func__);
        goto chn0_enabled;
    }

    /* -------------------------- JPEG encoder -------------------------- */
    ret = mpi_venc_find_free_chn(&g_ctx.xsmt.venc_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: no free VENC channel (ret=%d)\n", __func__, ret);
        goto pip_opened;
    }

    /* 应用手动喂帧: OFFLINE 输入, 由 encoder 线程从 VPSS 取帧后
     * mpi_venc_send_frame(); 不再做 VPSS->VENC bind。 */
    ret = mpi_venc_create_chn(g_ctx.xsmt.venc_chn, &(mpi_venc_chn_attr_t) {
        .hw_dev          = 0,
        .type            = MPI_VENC_TYPE_JPEG,
        .input_mode      = MPI_VENC_INPUT_OFFLINE,
        .quality         = 50,
        .in_width        = KWT_CAMERA_WIDTH,
        .in_height       = KWT_CAMERA_HEIGHT,
        .in_format       = MPI_PIXEL_FMT_YUV420SP,
        .in_yuv_order    = MPI_YUV_ORDER_YUYV,
        .fps             = KWT_CAMERA_FPS,
        .abr_kbps        = 480,
        .stream_buf_size = KWT_CAMERA_STREAM_BUF_SZ,
    });
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_venc_create_chn failed (ret=%d)\n", __func__, ret);
        goto pip_opened;
    }

    ret = mpi_venc_start_chn(g_ctx.xsmt.venc_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_venc_start_chn failed (ret=%d)\n", __func__, ret);
        (void)mpi_venc_destroy_chn(g_ctx.xsmt.venc_chn);
        goto pip_opened;
    }

    g_ctx.xsmt.vpss_grp = ctx->vpss_grp;

    log_info("%s: VPSS grp=%d chn=%d (OFFLINE 420SP) VENC chn=%d (OFFLINE 420SP) software PIP=%s ok\n",
             __func__, ctx->vpss_grp, g_ctx.xsmt.vpss_chn, g_ctx.xsmt.venc_chn, KWT_PIP_FB_NAME);

    return 0;

pip_opened:
    video_intercom_pip_close();
chn0_enabled:   /* chn0 enabled */
    (void)mpi_vpss_disable_chn(ctx->vpss_grp, g_ctx.xsmt.vpss_chn);
chn0_created:   /* chn0 created; enable failed */
    (void)mpi_vpss_destroy_chn(ctx->vpss_grp, g_ctx.xsmt.vpss_chn);
exit:           /* nothing acquired */
    return -1;
}

/* ============================================================================
 * Internal: camera/VI/VPSS + VENC + software PIP teardown
 * ============================================================================ */

/* Returns 0 when the whole pipeline was torn down; -1 when the ui barrier
 * failed and the teardown was deferred (caller must keep camera/VENC/VPSS and
 * retry on the next stop).  Fail-closed: never free what a ui callback may
 * still be reading. */
static int video_intercom_encoder_pipeline_close(app_camera_handle_t ctx)
{
    int ret;
    int arb_ok = 0;

    /* 先排空 ui 侧刷新/解码回调. 失败则完整保留现场(不拆 VENC/VPSS/fb6),
     * 由下一次 stop 重试; 带着在飞回调拆 VPSS 会导致 UAF。 */
    if (g_ctx.xsmt.pip_fb_draw && video_intercom_ui_barrier() != 0) {
        log_error("%s: ui barrier failed, defer encoder teardown\n", __func__);
        return -1;
    }

    /* VENC 与 VDEC 共享同一 JPEG 核; 编码线程已停, 但 RX 解码可能仍在跑,
     * 拆 VENC 前有界地抢一次共享核。 */
    arb_ok = (video_intercom_jpeg_arb_acquire() == 0) ? 1 : 0;
    if (!arb_ok) {
        log_error("%s: JPEG core busy, destroy VENC without arbitration\n", __func__);
    }

    ret = mpi_venc_stop_chn(g_ctx.xsmt.venc_chn);
    log_info("%s: venc stop ret=%d\n", __func__, ret);
    ret = mpi_venc_destroy_chn(g_ctx.xsmt.venc_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: venc destroy failed ret=%d (channel LEAKED)\n", __func__, ret);
    }
    if (arb_ok) {
        video_intercom_jpeg_arb_release();
    }

    /* software PIP 生产者: 内部再确认一次 ui 排空, 然后释放 fb6。 */
    video_intercom_pip_close();

    ret = mpi_vpss_disable_chn(ctx->vpss_grp, g_ctx.xsmt.vpss_chn);
    log_info("%s: vpss disable ret=%d\n", __func__, ret);
    ret = mpi_vpss_destroy_chn(ctx->vpss_grp, g_ctx.xsmt.vpss_chn);
    log_info("%s: vpss destroy ret=%d\n", __func__, ret);

    mpi_chn_t vi_src   = {.mod_id = MPI_MOD_ID_VI,   .dev_id = ctx->vi_dev,   .chn_id = 0};
    mpi_chn_t vpss_dst = {.mod_id = MPI_MOD_ID_VPSS, .dev_id = ctx->vpss_grp, .chn_id = 0};
    (void)mpi_sys_unbind(&vi_src, &vpss_dst);

    ret = mpi_vpss_stop_grp(ctx->vpss_grp);
    log_info("%s: vpss stop grp ret=%d\n", __func__, ret);
    ret = mpi_vpss_destroy_grp(ctx->vpss_grp);
    log_info("%s: vpss destroy grp ret=%d\n", __func__, ret);
    ret = mpi_vi_disable_dev(ctx->vi_dev);
    log_info("%s: vi disable dev ret=%d\n", __func__, ret);
    ctx->vi_vpss_src_enabled = 0;

    log_info("%s: done\n", __func__);
    return 0;
}

static void video_intercom_encoder_thread(void *priv)
{
    extern u32 timer_get_ms(void);

    mpi_video_frame_info_t vpss_frame;
    mpi_stream_t stream;
    int ret;
    int tx_frames = 0;
    int last_log = timer_get_ms();

    log_info("%s: started\n", __func__);

    while (!g_ctx.xsmt.exit_flag) {
        if (timer_get_ms() - last_log > 1000) {
            log_info("tx fps=%u", tx_frames);
            last_log = timer_get_ms();
            tx_frames = 0;
        }

        memset(&vpss_frame, 0, sizeof(vpss_frame));

        /* OFFLINE 420SP: 从 VPSS 帧池取一帧, 手动喂给 JPEG 编码器。
         * 每帧都要 release, 否则 2 帧的池会立刻耗尽。 */
        ret = mpi_vpss_get_chn_frame(g_ctx.xsmt.vpss_grp, g_ctx.xsmt.vpss_chn,
                                     &vpss_frame, 300);
        if (ret != MPI_SUCCESS) {
            os_time_dly(1);
            continue;
        }

        /* 端到端时延的 0 点: offline 帧取到的时刻 (随帧头传到接收端)。 */
        u32 enc_ts = timer_get_ms();

        u8 published = 0;

        if (g_disp_layout == KWT_LAYOUT_LOCAL_FULL) {
            /* 互换布局: 发布 pristine 帧给 ui 读者(远端解码后用来覆盖 fb5),
             * 并在远端静默时以节流周期补本地自视图。发布窗口一直保持到本帧
             * 编码结束、release_chn_frame 之前 —— 硬件 JPEG 编码只读该帧,
             * 与 ui 的拷贝并发安全, 这样仲裁等待期间 ui 也能拿到租约。 */
            video_intercom_borrow_publish(&vpss_frame);
            video_intercom_encoder_post_refresh();
            published = 1;
        } else if (g_disp_layout == KWT_LAYOUT_REMOTE_FULL) {
            /* 默认布局: 4x 抽取到 fb6, 必须在 release_chn_frame 之前完成。 */
            video_intercom_pip_push(&vpss_frame);
        }
        /* KWT_LAYOUT_REMOTE_ONLY: 不发 PIP, fb6 控件隐藏。 */

        /* 显式仲裁: 持有共享 JPEG 核期间完成本帧编码; 超时/失败则放弃本帧。 */
        if (video_intercom_jpeg_arb_acquire() != 0) {
            log_error("%s: TX arb timeout, drop frame", __func__);
            if (published) {
                video_intercom_borrow_close();
            }
            mpi_vpss_release_chn_frame(g_ctx.xsmt.vpss_grp, g_ctx.xsmt.vpss_chn, &vpss_frame);
            os_time_dly(1);
            continue;
        }

        memset(&stream, 0, sizeof(stream));
        ret = mpi_venc_send_frame(g_ctx.xsmt.venc_chn, &vpss_frame);
        if (ret == MPI_SUCCESS) {
            ret = mpi_venc_get_stream(g_ctx.xsmt.venc_chn, &stream, 300);
        }
        video_intercom_jpeg_arb_release();

        /* 关闭发布窗口: 若 ui 读者(远端解码/本地刷新)仍需要该帧, 有界等待其
         * 拷贝完成, 再允许 VPSS 回收。用本帧的 published 而不是当前布局,
         * 布局在编码期间翻转时也必须关闭。 */
        if (published) {
            video_intercom_borrow_close();
        }

        mpi_vpss_release_chn_frame(g_ctx.xsmt.vpss_grp, g_ctx.xsmt.vpss_chn, &vpss_frame);

        if (ret != MPI_SUCCESS || stream.len == 0) {
            log_error("%s: encode failed/dropped, ret=%d", __func__, ret);
            os_time_dly(1);
            continue;
        }

#if !DATA_TRANSFER_TEST
        if (kwt_get_spp_connect() && stream.len <= TCFG_JPEG_MAX_SIZE) {
            vstream_send_frame_ts((u8 *)stream.addr, stream.len,
                                  VSTREAM_JPEG_TYPE_VIDEO, enc_ts);
            tx_frames++;
        } else if (kwt_get_spp_connect()) {
            log_error("%s: frame to be transmitted is too large, drop; size=%u", __func__, stream.len);
        }
#endif
        mpi_venc_release_stream(g_ctx.xsmt.venc_chn, &stream);
        os_time_dly(1);
    }

    log_info("%s: completed\n", __func__);
}


/* ============================================================================
 * Public API
 * ============================================================================ */

static int video_intercom_encoder_get_status(void)
{
    return (g_ctx.xsmt.cam_handle != NULL) ? 1 : 0;
}

/* ----------------------------------------------------------------------------
 * Encoder lifecycle is split so the vstream layer can outlive a media restart:
 *
 *   pipeline open/teardown : camera + VI/VPSS + VENC + software PIP/fb
 *   thread start/stop      : the VENC -> vstream_send_frame worker
 *   start/stop             : pipeline + thread + vstream sender queue
 *
 * KEY-4 layout changes no longer touch any of this; they only flip a flag on
 * the "ui" task (see video_intercom_display_swap_toggle).  The old rebuild
 * path raced with a queued ui decode callback and crashed on apply.
 * -------------------------------------------------------------------------- */

/* camera + VI/VPSS + VENC + local display (no vstream, no worker thread). */
static int video_intercom_encoder_pipeline_open_all(void)
{
    int ret;

    if (g_ctx.xsmt.cam_handle != NULL) {
        return 0;
    }

    ret = app_camera_open(0, (char *)KWT_CAMERA_SENSOR, &g_ctx.xsmt.cam_handle);
    if (ret != APP_CAMERA_OK) {
        log_error("%s: app_camera_open failed (ret=%d)\n", __func__, ret);
        g_ctx.xsmt.cam_handle = NULL;
        goto exit;
    }

    if (!app_camera_src_is_opened(g_ctx.xsmt.cam_handle)) {
        ret = app_camera_src_open(g_ctx.xsmt.cam_handle);
        if (ret != APP_CAMERA_OK) {
            log_error("%s: app_camera_src_open failed (ret=%d)\n", __func__, ret);
            goto cam_opened;
        }
    }

    ret = video_intercom_encoder_pipeline_open(g_ctx.xsmt.cam_handle);
    if (ret != 0) {
        log_error("%s: video_intercom_encoder_pipeline_open failed\n", __func__);
        goto src_opened;
    }

    return 0;

src_opened:
    app_camera_src_close(g_ctx.xsmt.cam_handle);
cam_opened:
    app_camera_close(&g_ctx.xsmt.cam_handle);
    g_ctx.xsmt.cam_handle = NULL;
exit:
    memset(&g_ctx.xsmt, 0, sizeof(g_ctx.xsmt));
    return -1;
}

static int video_intercom_encoder_thread_start(void)
{
    int ret;

    g_ctx.xsmt.exit_flag = 0;
    ret = thread_fork("kwt_video_cap", 20, 2048, 0, &g_ctx.xsmt.thread_pid,
                      video_intercom_encoder_thread, NULL);
    if (ret != 0) {
        log_error("%s: thread_fork failed (ret=%d)\n", __func__, ret);
        return -1;
    }
    return 0;
}

static void video_intercom_encoder_thread_stop(void)
{
    if (g_ctx.xsmt.cam_handle == NULL || g_ctx.xsmt.thread_pid == 0) {
        return;
    }
    g_ctx.xsmt.exit_flag = 1;
    thread_kill(&g_ctx.xsmt.thread_pid, KILL_WAIT);
    g_ctx.xsmt.thread_pid = 0;
}

/* Tear down camera/VI/VPSS/VENC/software PIP; leaves the vstream queue alone.
 * Returns -1 (and keeps cam_handle) when the ui barrier deferred the teardown,
 * so a later stop can retry without losing the producer handles. */
static int video_intercom_encoder_pipeline_teardown(void)
{
    if (g_ctx.xsmt.cam_handle == NULL) {
        return 0;
    }

    if (video_intercom_encoder_pipeline_close(g_ctx.xsmt.cam_handle) != 0) {
        return -1;
    }
    app_camera_src_close(g_ctx.xsmt.cam_handle);
    app_camera_close(&g_ctx.xsmt.cam_handle);
    memset(&g_ctx.xsmt, 0, sizeof(g_ctx.xsmt));
    return 0;
}

static int video_intercom_encoder_start(void)
{
    int ret;

    log_info("%s: enter\n", __func__);

    if (g_ctx.xsmt.cam_handle != NULL) {
        if (g_ctx.xsmt.thread_pid != 0) {
            log_info("%s: already started\n", __func__);
            return 0;
        }
        /* 上一次 stop 的 ui barrier 超时, 管线被推迟拆除: 先补拆再重启,
         * 否则会把"相机还在、编码线程已死"的状态当成正常运行。 */
        log_info("%s: complete deferred teardown before restart\n", __func__);
        if (video_intercom_encoder_pipeline_teardown() != 0) {
            return -1;
        }
        vstream_sender_queue_deinit(VSTREAM_QUEUE_VIDEO);
    }

    /* 布局与 fb5 租约状态: 每次编码会话从默认布局开始。 */
    ++g_recv_epoch;                 /* 作废旧会话残留的刷新/布局回调 */
    g_disp_layout     = KWT_LAYOUT_REMOTE_FULL;
    g_borrow_state    = KWT_BORROW_IDLE;
    g_borrow_want     = 0;
    g_refresh_pending = 0;
    g_last_refresh_ms = 0;
    g_last_decode_ms  = 0;
    g_dec_inflight    = 0;
    g_dec_waiting     = 0;
    if (!g_fb6_lock_created) {
        if (os_mutex_create(&g_fb6_lock) != OS_NO_ERR) {
            log_error("%s: fb6 mutex create failed, PIP/swap limited\n", __func__);
        } else {
            g_fb6_lock_created = 1;
        }
    }

    ret = video_intercom_encoder_pipeline_open_all();
    if (ret != 0) {
        return -1;
    }

    ret = vstream_sender_queue_init(VSTREAM_QUEUE_VIDEO);
    if (ret != 0) {
        log_error("%s: vstream_sender_queue_init(VIDEO) failed\n", __func__);
        goto pipeline_opened;
    }

    if (video_intercom_encoder_thread_start() != 0) {
        goto sender_opened;
    }

    /* 布局已复位为 0; 若 fb6 控件还停留在上一次 layout 2 的隐藏状态, 恢复显示。 */
    video_intercom_pip_resume_post();

    log_info("%s: done\n", __func__);
    return 0;

sender_opened:
    vstream_sender_queue_deinit(VSTREAM_QUEUE_VIDEO);
pipeline_opened:
    /* 启动失败路径没有活跃解码, teardown 的 barrier 正常会成功; 若被推迟,
     * cam_handle 保留, 下一次 xsmt.stop 会重试。 */
    (void)video_intercom_encoder_pipeline_teardown();
    return -1;
}

static void video_intercom_encoder_stop(void)
{
    log_info("%s: enter\n", __func__);

    if (g_ctx.xsmt.cam_handle == NULL) {
        return;
    }

    video_intercom_encoder_thread_stop();

    /* 作废任何在飞的刷新回调, 并关闭尚未取走的发布窗口。 */
    ++g_recv_epoch;
    g_borrow_state    = KWT_BORROW_IDLE;
    g_borrow_want     = 0;
    g_refresh_pending = 0;

    /* 先拆视频管线; barrier 失败时保留 camera/VPSS/VENC/fb6 与 sender 队列,
     * 由下一次 stop 重试, 避免带着在飞回调拆 VPSS (UAF)。 */
    if (video_intercom_encoder_pipeline_teardown() != 0) {
        log_error("%s: encoder teardown deferred, retry on next stop\n", __func__);
        return;
    }
    vstream_sender_queue_deinit(VSTREAM_QUEUE_VIDEO);

    log_info("%s: done\n", __func__);
}

/* ============================================================================
 * Receiver: vstream VIDEO_FRAME → JPEG decode → LVGL display
 *
 * Polls vstream_recv_acquire_frame(VIDEO_FRAME) for JPEG frames received
 * over SPP. Every layout uses the hardware JPEG VDEC writing directly into
 * fb5 (explicit per-frame arbitration with TX; failure = drop). In layout 1
 * that same buffer is the staging area: it is 4x-decimated into fb6 and then
 * overwritten with the local camera frame before the single putmap.
 * LVGL displays them through the fb5/fb6 widgets created by
 * ui_action_video_intercom.c (LVGL reads the fb via FBIOGET_FBUFFER_IDLE).
 * ============================================================================ */

/* Receiver context is part of g_ctx (see top of file). */

/* Decode + display runs in the "ui" task (the LVGL thread): the receiver worker
 * copies the frame into g_dec_frame and posts it, then waits until the ui task
 * signals completion, so g_dec_frame is never overwritten while decoding. */
static u8 g_dec_frame[TCFG_JPEG_MAX_SIZE] __attribute__((aligned(4)));
static volatile u32 g_dec_frame_len;
static volatile u32 g_dec_frame_seq;
static volatile u32 g_dec_frame_ts;

/* g_dec_frame 只有一个, 而解码在 ui 任务里异步执行. recv 线程在覆盖/投递下一帧
 * 之前必须等上一帧解码完成, 否则会一边解码一边被 memcpy 改写, 还会出现两个解码
 * 并发进入解码器/fb. 计数器配信号量: inflight 置/清在 recv/ui 各自的任务里,
 * 信号量只负责唤醒等待方. */
static OS_SEM g_dec_done_sem;
static u8 g_dec_sem_created;
#define KWT_DEC_DONE_TICKS  20   /* 200 ms: 单帧软解应远小于此, 仅用于让 recv 线程
                                  * 周期性检查 exit_flag */

static int video_intercom_decoder_decode_inner(u8 *buf, u32 len, u32 seq, u32 enc_ts);

static void video_intercom_decoder_decode_ui(int arg)
{
    extern u32 timer_get_ms(void);
    u32 seq, ts;

    (void)arg;

    /* 统计用的 seq/enc_ts 必须在本帧仍处于临界区内时取走: 一旦清除
     * g_dec_inflight, recv 线程就会取下一帧并改写这些全局量. 所以这里
     * 直接上报 decode_done, 不再投给 app_core 延迟读取(那时已被改写). */
    seq = g_dec_frame_seq;
    ts  = g_dec_frame_ts;

    video_intercom_decoder_decode_inner(g_dec_frame, g_dec_frame_len, seq, ts);
    vstream_video_stat_decode_done(seq, ts, timer_get_ms());

    /* 先清 inflight 再唤醒 recv 线程: 顺序反了的话被唤醒的线程会看到
     * 仍在解码, 再 pend 一次却等不到下一次 post. */
    g_dec_inflight = 0;
    os_sem_post(&g_dec_done_sem);
}

static int video_intercom_decoder_decode_post(void)
{
    int msg[3] = { (int)video_intercom_decoder_decode_ui, 1, 0 };

    if (os_taskq_post_type("ui", Q_CALLBACK, 3, msg)) {
        log_error("%s: post ui failed\n", __func__);
        return -1;
    }
    return 0;
}

/* --------------------------------------------------------------------------
 * HW JPEG VDEC direct output (full-screen remote layout only).
 *
 * The decoder writes one full 320x240 output block straight into fb5's
 * contiguous NV12 buffer (Y at map.baddr, UV right after 320*240 because
 * fbvirtual keeps uv_baddr == NULL).  get/put run synchronously inside
 * mpi_vdec_send_stream(), i.e. on the "ui" task, while the shared JPEG engine
 * lock is held -- so put() only invalidates caches and never touches fb
 * putmap/LVGL.
 * -------------------------------------------------------------------------- */

static mpi_ret_t video_intercom_hw_dec_get(void *priv, mpi_vdec_chn_t chn,
        mpi_vdec_out_frame_t *out)
{
    video_intercom_decoder_ctx_t *r = (video_intercom_decoder_ctx_t *)priv;
    extern u32 timer_get_ms(void);

    (void)chn;

    if (r == NULL || out == NULL || r->fb_draw == NULL) {
        return MPI_ERR_STATE;
    }

    /* fbvirtual 单缓冲路径只产出 NV12; 其他格式会按 2x/3x 字节写入并越界。 */
    if (out->format != MPI_PIXEL_FMT_YUV420SP) {
        log_error("%s: unexpected VDEC format %u, want 420SP\n", __func__, out->format);
        return MPI_ERR_NOT_SUPPORT;
    }
    /* fb5 的整帧写入假设 OUTPUT_FRAME 只产生一个块 (line_cnt == align_height).
     * 多块时偏移算法不再成立, 直接拒绝, 不做静默越界写。 */
    if (out->blk_count != 1) {
        log_error("%s: unexpected VDEC block_count=%u, want 1\n", __func__, out->blk_count);
        return MPI_ERR_NOT_SUPPORT;
    }
    /* fb5 固定 320x240 NV12; 远端 JPEG 的尺寸/stride/块大小必须落在缓冲区内。 */
    if (out->width != KWT_CAMERA_WIDTH || out->height != KWT_CAMERA_HEIGHT ||
        out->stride != KWT_CAMERA_WIDTH ||
        out->y_len + out->c_len > KWT_CAMERA_NV12_FRAME_SZ + KWT_DEC_FRAME_EXTRA) {
        log_error("%s: VDEC frame %ux%u stride=%u len=%u+%u exceeds fb5\n", __func__,
                  out->width, out->height, out->stride, out->y_len, out->c_len);
        return MPI_ERR_NOT_SUPPORT;
    }

    if (out->blk_index == 0) {
        struct fb_map_user map = {0};
        u32 begin;

        if (fb_draw_getmap(r->fb_draw, &map) != 0) {
            return MPI_ERR_BUSY;
        }

        begin = timer_get_ms();
        while (!map.baddr && ((timer_get_ms() - begin) < 20)) {
            fb_draw_putmap(r->fb_draw, &map);
            fb_draw_getmap(r->fb_draw, &map);
        }

        if (!map.baddr) {
            log_error("%s: fb map has no buffer\n", __func__);
            return MPI_ERR_BUSY;
        }

        r->hw_map = map;
        r->hw_map_valid = 1;
    } else if (!r->hw_map_valid) {
        return MPI_ERR_STATE;
    }

    out->y_addr = r->hw_map.baddr + out->blk_index * out->y_len;
    out->uv_addr = r->hw_map.uv_baddr ?
                   (r->hw_map.uv_baddr + out->blk_index * out->c_len) : NULL;
    return MPI_SUCCESS;
}

static void video_intercom_hw_dec_put(void *priv, mpi_vdec_chn_t chn,
                                      const mpi_vdec_out_frame_t *out,
                                      mpi_ret_t result)
{
    video_intercom_decoder_ctx_t *r = (video_intercom_decoder_ctx_t *)priv;

    (void)chn;
    (void)out;

    if (r == NULL || !r->hw_map_valid || !r->hw_map.baddr) {
        return;
    }

    /* 解码失败时保留 map, 由 decode_inner 统一 putmap 归还。共享 JPEG 引擎
     * 锁此时仍被持有, 这里绝不能 putmap / 重入 LVGL。 */
    if (result != MPI_SUCCESS) {
        return;
    }

    if (r->hw_map.uv_baddr) {
        DcuFlushinvRegion((void *)r->hw_map.baddr, KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT);
        DcuFlushinvRegion((void *)r->hw_map.uv_baddr,
                          KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT / 2);
    } else {
        DcuFlushinvRegion((void *)r->hw_map.baddr,
                          KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT * 3 / 2);
    }
}

static int video_intercom_hw_dec_start(void)
{
    mpi_ret_t ret;
    u8 created = 0;
    u8 started = 0;

    if (g_ctx.recv.hw_dec_started) {
        return 0;
    }

    g_ctx.recv.vdec_chn = -1;
    ret = mpi_vdec_find_free_chn(&g_ctx.recv.vdec_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: no free VDEC channel (ret=%d)\n", __func__, ret);
        return -1;
    }

    ret = mpi_vdec_create_chn(g_ctx.recv.vdec_chn, &(mpi_vdec_chn_attr_t) {
        .hw_dev         = 0,
        .type           = MPI_VDEC_TYPE_JPEG,
        .out_yuv_order  = MPI_YUV_ORDER_YUYV,
        .output_mode    = MPI_VDEC_OUTPUT_FRAME,
        .line_cnt       = KWT_CAMERA_HEIGHT,
        .frame_buf_addr = NULL,
        .frame_buf_size = KWT_CAMERA_NV12_FRAME_SZ + KWT_DEC_FRAME_EXTRA,
        .auto_dri       = MPI_VDEC_AUTO_DRI_AUTO,
    });
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_vdec_create_chn failed (ret=%d)\n", __func__, ret);
        goto fail;
    }
    created = 1;

    ret = mpi_vdec_set_out_frame_cb(g_ctx.recv.vdec_chn,
                                    video_intercom_hw_dec_get,
                                    video_intercom_hw_dec_put,
                                    &g_ctx.recv);
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_vdec_set_out_frame_cb failed (ret=%d)\n", __func__, ret);
        goto fail;
    }

    ret = mpi_vdec_start_chn(g_ctx.recv.vdec_chn);
    if (ret != MPI_SUCCESS) {
        log_error("%s: mpi_vdec_start_chn failed (ret=%d)\n", __func__, ret);
        goto fail;
    }
    started = 1;

    g_ctx.recv.hw_map_valid = 0;
    g_ctx.recv.hw_dec_started = 1;
    log_info("%s: HW JPEG VDEC chn=%d started (OUTPUT_FRAME 420SP)\n",
             __func__, g_ctx.recv.vdec_chn);
    return 0;

fail:
    if (started) {
        (void)mpi_vdec_stop_chn(g_ctx.recv.vdec_chn);
    }
    if (created) {
        (void)mpi_vdec_destroy_chn(g_ctx.recv.vdec_chn);
    }
    g_ctx.recv.vdec_chn = -1;
    return -1;
}

static void video_intercom_hw_dec_stop(void)
{
    if (!g_ctx.recv.hw_dec_started) {
        return;
    }

    /* 残留的 hw_map 由 decode_inner 的成功/失败路径统一 putmap; 若确实残留
     * (barrier 恰好失败后重试等), 在拆通道前归还, 避免挂着 fb5 的单缓冲。 */
    if (g_ctx.recv.hw_map_valid && g_ctx.recv.fb_draw && g_ctx.recv.hw_map.baddr) {
        fb_draw_putmap(g_ctx.recv.fb_draw, &g_ctx.recv.hw_map);
    }
    g_ctx.recv.hw_map_valid = 0;

    (void)mpi_vdec_stop_chn(g_ctx.recv.vdec_chn);
    (void)mpi_vdec_destroy_chn(g_ctx.recv.vdec_chn);
    g_ctx.recv.hw_dec_started = 0;
    g_ctx.recv.vdec_chn = -1;
    log_info("%s: HW JPEG VDEC stopped\n", __func__);
}

/* Decode one reassembled JPEG into fb5 and finish the layout-specific view:
 *   layout 0/2: fb5 already holds the remote full-screen picture.
 *   layout 1  : decimate fb5 -> fb6 (remote PIP), then overwrite fb5 with the
 *               borrowed local camera frame (full-screen self view).
 * fb5 is the only decode target in every layout, so KEY 4 never re-creates
 * the VDEC channel and can never race a decode with a teardown. */
static int video_intercom_decoder_decode_inner(u8 *buf, u32 len, u32 seq, u32 enc_ts)
{
    mpi_stream_t stream;
    mpi_ret_t vret;
    mpi_video_frame_info_t local;
    u8 local_ok = 0;
    u8 layout = g_disp_layout;
    struct fb_map_user map;
    u8 *y, *uv;

    if (!g_ctx.recv.fb_draw) {
        log_error("%s: fb_draw is not opened", __func__);
        return -1;
    }

    /* 解码目标固定是 fb5 (320x240); 远端若发其他分辨率会越界。 */
    {
        mpi_vdec_probe_info_t pinfo;
        mpi_stream_t probe;

        memset(&probe, 0, sizeof(probe));
        probe.addr = buf;
        probe.len = len;
        probe.type = MPI_STREAM_TYPE_JPEG;
        if (mpi_vdec_probe_pic_info(&probe, &pinfo) != MPI_SUCCESS ||
            pinfo.width != KWT_CAMERA_WIDTH || pinfo.height != KWT_CAMERA_HEIGHT ||
            pinfo.format != MPI_PIXEL_FMT_YUV420SP) {
            log_error("%s: unexpected JPEG geometry/format, drop", __func__);
            return -1;
        }
    }

    if (!g_ctx.recv.hw_dec_started) {
        log_error("%s: HW VDEC not started, drop frame", __func__);
        return -1;
    }

    /* layout 1: 先拿本地 pristine 帧租约再解码. 拿不到就整帧丢弃 —— 绝不能把
     * "只有远端画面"的 fb5 交出去, fb5 是单缓冲 replay, 消费者不看 LOCK 状态.
     * 租约跨整个解码窗口持有 (编码 worker 在 release 帧之前有界等待). */
    if (layout == KWT_LAYOUT_LOCAL_FULL) {
        if (video_intercom_borrow_acquire(&local) != 0) {
            g_borrow_want = 0;
            log_info("%s: no pristine local frame, drop remote frame\n", __func__);
            return -1;
        }
        g_borrow_want = 0;
        local_ok = 1;
        g_last_decode_ms = timer_get_ms();
    }

    /* 显式仲裁: 每帧先拿共享 JPEG 核, 超时/失败直接丢帧, 不做软件回退。 */
    if (video_intercom_jpeg_arb_acquire() != 0) {
        log_error("%s: RX arb timeout, drop frame", __func__);
        if (local_ok) {
            video_intercom_borrow_release();
        }
        return -1;
    }

    memset(&stream, 0, sizeof(stream));
    stream.addr = buf;
    stream.len  = len;
    stream.type = MPI_STREAM_TYPE_JPEG;

    vret = mpi_vdec_send_stream(g_ctx.recv.vdec_chn, &stream);
    video_intercom_jpeg_arb_release();

    if (vret == MPI_SUCCESS && g_ctx.recv.hw_map_valid) {
        map = g_ctx.recv.hw_map;
        g_ctx.recv.hw_map_valid = 0;

        if (layout == KWT_LAYOUT_LOCAL_FULL) {
            y  = map.baddr;
            uv = map.uv_baddr ? map.uv_baddr
                 : (map.baddr + KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT);

            /* 远端 PIP: fb5 已是 NV12, 直接 4x 抽取进 fb6. 与编码 worker 的
             * 本地 PIP 共用 fb6, 用同一把锁串行化; 生产者指针在锁内检查,
             * 避免与软件 PIP 的拆除竞态. */
            if (uv && g_fb6_lock_created) {
                struct fb_map_user fmap;
                void *pip;

                os_mutex_pend(&g_fb6_lock, 0);
                pip = g_ctx.xsmt.pip_fb_draw;
                memset(&fmap, 0, sizeof(fmap));
                if (pip && fb_draw_getmap(pip, &fmap) == 0 && fmap.baddr) {
                    u8 *dy = fmap.baddr;
                    u8 *du = fmap.uv_baddr ? fmap.uv_baddr
                             : (fmap.baddr + KWT_PIP_WIDTH * KWT_PIP_HEIGHT);

                    if (du) {
                        video_intercom_nv12_scale_down(
                            y, uv, KWT_CAMERA_WIDTH, KWT_CAMERA_HEIGHT, KWT_CAMERA_WIDTH,
                            dy, du, KWT_PIP_WIDTH, KWT_PIP_HEIGHT);
                        if (fmap.uv_baddr) {
                            DcuFlushinvRegion((void *)dy, KWT_PIP_WIDTH * KWT_PIP_HEIGHT);
                            DcuFlushinvRegion((void *)du, KWT_PIP_WIDTH * KWT_PIP_HEIGHT / 2);
                        } else {
                            DcuFlushinvRegion((void *)dy,
                                              KWT_PIP_WIDTH * KWT_PIP_HEIGHT * 3 / 2);
                        }
                    }
                    fb_draw_putmap(pip, &fmap);
                }
                os_mutex_post(&g_fb6_lock);
            }

            /* fb5 最终必须是本地自视图: 用租约里的 pristine 帧覆盖远端图,
             * 整个过程 ui 拿不到该 buffer, 中间态不会被渲染. */
            if (local_ok && video_intercom_copy_local_to_fb5(&local, &map) == 0) {
                g_last_refresh_ms = timer_get_ms();
            } else {
                /* 拷贝失败时不丢帧, 但 fb5 会短暂显示远端图; publish 已按
                 * 几何/stride 校验, 正常路径不会走到这里。 */
                log_error("%s: local frame copy failed, keep remote picture\n", __func__);
            }
            DcuFlushinvRegion((void *)map.baddr,
                              KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT * 3u / 2u);
        }

        fb_draw_putmap(g_ctx.recv.fb_draw, &map);

        /* layout 1 的 fb5 是本地画面, 不登记为远端显示完成点。 */
        if (layout != KWT_LAYOUT_LOCAL_FULL) {
            vstream_video_stat_dec_putmap(map.baddr, seq, enc_ts);
        }

        if (local_ok) {
            video_intercom_borrow_release();
        }
        return 0;
    }

    /* 失败: 保留 map 的归还责任在这里, 并丢弃本帧。 */
    if (g_ctx.recv.hw_map_valid) {
        fb_draw_putmap(g_ctx.recv.fb_draw, &g_ctx.recv.hw_map);
        g_ctx.recv.hw_map_valid = 0;
    }
    if (local_ok) {
        video_intercom_borrow_release();
    }
    log_error("%s: HW VDEC failed (ret=%d), drop frame", __func__, vret);
    return -1;
}

static void video_intercom_decoder_thread(void *priv)
{
    extern u32 timer_get_ms(void);

    u8 *frame = NULL;
    int len = 0;
    int ret;
    u32 recv_cnt = 0;
    u32 last_log = timer_get_ms();
    u32 frame_drop_cnt = 0;
    u32 seq = 0, enc_ts = 0;

    log_info("%s: thread start, pid=%s\n", __func__, os_current_task());

    /* 接收队列在 vstream_receiver_open() 已建好, 消费者不再创建/等待生产者对象 */
    while (!g_ctx.recv.exit_flag) {
        if (timer_get_ms() - last_log > 1000) {
            log_info("%s: rx fps=%u, drop due to no fb map: %u", __func__, recv_cnt, frame_drop_cnt);
            last_log = timer_get_ms();
            recv_cnt = 0;
            frame_drop_cnt = 0;
        }

        /* 上一帧还在 ui 任务里软解时不要再取帧: g_dec_frame 只有一份, 取到后
         * 必须 memcpy 进去, 会改写解码器正在读的缓冲; 同时保证同一时刻只有
         * 一个解码在跑. 有界等待只为周期性检查 exit_flag, 超时继续等. */
        while (g_dec_inflight && !g_ctx.recv.exit_flag) {
            (void)os_sem_pend(&g_dec_done_sem, KWT_DEC_DONE_TICKS);
        }

        if (g_ctx.recv.exit_flag) {
            break;
        }

        ret = vstream_recv_acquire_frame_meta(0, &frame, &len, VIDEO_FRAME, &seq, &enc_ts);
        if (ret != 0) {
            os_time_dly(1);
            continue;
        }


        if (len > sizeof(g_dec_frame)) {
            log_error("%s: received frame is too large, drop; size=%u", __func__, len);
            video_stream_recv_release_frame(frame);
            os_time_dly(1);
            continue;
        }

        memcpy(g_dec_frame, frame, len);
        g_dec_frame_len = len;
        g_dec_frame_seq = seq;
        g_dec_frame_ts = enc_ts;

        video_stream_recv_release_frame(frame);
        recv_cnt++;

        if (g_disp_layout == KWT_LAYOUT_LOCAL_FULL) {
            /* 编码 worker 必须先发布一帧 pristine NV12 并保持到我们取用.
             * 等待发生在本 worker(独立线程), 不阻塞 ui; 取不到就丢这一帧.
             * 等待期间置 g_dec_waiting, 让本地刷新回调让路, 否则 refresh 会
             * 抢走唯一发布窗口导致远端解码一直失败(fb6 冻结)。 */
            u32 waited = 0;

            g_dec_waiting = 1;
            while (waited < KWT_DEC_LEASE_WAIT_TICKS && !g_ctx.recv.exit_flag) {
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
                frame_drop_cnt++;
                log_info("%s: no pristine frame from encoder, drop remote frame\n",
                         __func__);
                continue;
            }
        }
        u32 begin_decode = timer_get_ms();
        vstream_video_stat_decode_begin(seq, enc_ts, begin_decode);
        /* 先置 inflight 再清 waiting: 两个标志之间若有空隙, 本地刷新回调会
         * 抢走唯一的发布窗口, 导致本帧远端解码拿不到租约而丢弃。 */
        g_dec_inflight = 1;   /* 必须在 post 之前置位, ui 可能立刻执行并清除 */
        g_dec_waiting  = 0;
        if (video_intercom_decoder_decode_post() != 0) {
            g_dec_inflight = 0;   /* 投递失败不会有完成回调, 不能等 */
            frame_drop_cnt++;
        }

        os_time_dly(1);
    }

    log_info("%s: thread exit\n", __func__);

    os_task_del_res(OS_TASK_SELF);
}

static int video_intercom_decoder_get_status(void)
{
    return (g_ctx.recv.is_running != 0 && !g_ctx.recv.exit_flag) ? 1 : 0;
}

/* Display side: the fb5 producer.  Every layout decodes into fb5; fb6 is the
 * PIP and is produced by software (encoder worker or ui decode callback). */
static int video_intercom_decoder_display_open(void)
{
    if (g_ctx.recv.fb_draw) {
        return 0;
    }

    g_ctx.recv.fb_draw = video_intercom_fb_draw_open(KWT_RECV_FB_NAME,
                         KWT_CAMERA_WIDTH, KWT_CAMERA_HEIGHT);
    if (!g_ctx.recv.fb_draw) {
        log_error("%s: fb_draw_open(%s) failed\n", __func__, KWT_RECV_FB_NAME);
        return -1;
    }

    log_info("%s: remote -> %s %ux%u\n", __func__, KWT_RECV_FB_NAME,
             KWT_CAMERA_WIDTH, KWT_CAMERA_HEIGHT);
    return 0;
}

static void video_intercom_decoder_display_close(void)
{
    /* 拆 fb 前先排空在飞异步渲染(并销毁 fb5 的 LVGL 视频控件), 否则释放
     * buffer 后异步渲染线程仍读该 buffer -> use-after-free。控件由 UI 侧
     * walkie_talkie_unblank_remote() 按 fb 名幂等重建。 */
    lv_video_disp_handle_t *handle =
        lv_port_video_disp_get_instance_by_fb_index(5);
    if (handle) {
        lvgl_video_exit_drain(handle);
        log_info("lvgl_video_exit_drain done\n");
    }

    if (g_ctx.recv.fb_draw) {
        fb_draw_close(g_ctx.recv.fb_draw);
        g_ctx.recv.fb_draw = NULL;
        log_info("remote fb producer closed\n");
    }
}

/* 统一的接收端资源拆除: 先确认 ui 侧在飞/排队的解码回调已排空, 再拆 VDEC
 * 与 fb5. 任何调用点都必须走这里; barrier 失败时保留消费者并返回 -1,
 * 由下一次 stop 重试 (fail-closed, 绝不带着在飞回调释放资源)。 */
static int video_intercom_decoder_release(void)
{
    if (video_intercom_ui_barrier() != 0) {
        log_error("%s: ui barrier failed, keep VDEC/fb\n", __func__);
        return -1;
    }
    for (int i = 0; i < 100 && g_dec_inflight; i++) {
        (void)os_sem_pend(&g_dec_done_sem, KWT_DEC_DONE_TICKS);
    }
    ++g_recv_epoch;
    g_dec_waiting = 0;
    g_borrow_want = 0;
    g_refresh_pending = 0;

    /* VDEC 回调会写 fb, 必须先于 fb 关闭拆除。 */
    video_intercom_hw_dec_stop();
    video_intercom_decoder_display_close();

    memset(&g_ctx.recv, 0, sizeof(g_ctx.recv));
    g_ctx.recv.vdec_chn = -1;
    return 0;
}

static int video_intercom_decoder_thread_start(void)
{
    int ret;

    /* 信号量跨 start/stop 存活, 不能删: 已投递给 ui 任务但尚未执行的解码回调
     * 仍会在结束时 post 它. 重复 start 只需创建一次. */
    if (!g_dec_sem_created) {
        if (os_sem_create(&g_dec_done_sem, 0) != 0) {
            log_error("%s: os_sem_create failed\n", __func__);
            return -1;
        }
        g_dec_sem_created = 1;
    }

    g_ctx.recv.exit_flag = 0;
    ret = os_task_create_affinity_core(video_intercom_decoder_thread, NULL, 24, 2048, 0,
                                       "kwt_video_recv", 0);
    log_info("thread_fork ret=%d\n", ret);
    if (ret != 0) {
        return -1;
    }

    g_ctx.recv.is_running = 1;
    return 0;
}

static void video_intercom_decoder_thread_stop(void)
{
    if (!g_ctx.recv.is_running) {
        return;
    }

    g_ctx.recv.exit_flag = 1;
    while (OS_TASK_NOT_EXIST != os_task_del_req("kwt_video_recv")) {
        os_time_dly(1);
    }
    g_ctx.recv.is_running = 0;
    log_info("thread killed\n");
}

static int video_intercom_decoder_start(void)
{
    if (video_intercom_decoder_get_status()) {
        log_info("already started\n");
        return 0;
    }

    /* 新的 recv 会话: 作废上一会话残留的 ui 刷新回调与租约状态。 */
    ++g_recv_epoch;
    g_dec_inflight = 0;
    g_dec_waiting  = 0;
    g_borrow_want  = 0;
    g_refresh_pending = 0;

    if (video_intercom_decoder_display_open() != 0) {
        return -1;
    }

    if (video_intercom_jpeg_arb_init() != 0) {
        (void)video_intercom_decoder_release();
        return -1;
    }

    /* 所有布局都创建 HW VDEC; 失败即丢帧(不做软件回退)。 */
    if (video_intercom_hw_dec_start() != 0) {
        log_error("%s: HW VDEC unavailable, remote frames will be dropped\n", __func__);
    }

    if (video_intercom_decoder_thread_start() != 0) {
        (void)video_intercom_decoder_release();
        return -1;
    }

    /* 消费者(解码线程+fb)已就绪, 才允许接收端把 VIDEO 帧入队. */
    if (vstream_recv_subscribe(VSTREAM_RX_MASK_VIDEO) != 0) {
        log_error("vstream subscribe VIDEO failed\n");
        /* 订阅可能已经(迟到)生效, 所以拆消费者之前必须先退订.
         * 退订都失败时保留消费者: 生产者可能仍在入队, 此时拆线程/fb 会把
         * 帧留给下一会话. 消费者仍在, 迟到的 SUB 也不会造成无消费者入队. */
        if (vstream_recv_unsubscribe(VSTREAM_RX_MASK_VIDEO) == 0) {
            video_intercom_decoder_thread_stop();
            (void)video_intercom_decoder_release();
        } else {
            log_error("%s: unsubscribe after failed subscribe failed, keep consumer\n", __func__);
        }
        return -1;
    }
    return 0;
}

static void video_intercom_decoder_stop(void)
{
    /* 生产者先于消费者: 退订 ack 即证明接收端不会再向 VIDEO 队列入帧, 之后才
     * 拆解码线程/fb. 未启动/已关闭时退订是 no-op.
     * 退订失败(ack 超时/投递失败)时生产者可能仍在入队, 不能拆消费者: 保留现场,
     * 由下一次 stop 重试. */
    if (vstream_recv_unsubscribe(VSTREAM_RX_MASK_VIDEO) != 0) {
        log_error("%s: unsubscribe VIDEO failed, keep consumer\n", __func__);
        return;
    }

    if (!video_intercom_decoder_get_status()) {
        /* 线程未起时 HW VDEC 理论上也没起; 防御性收尾, 避免通道泄漏。
         * release 内部先过 ui barrier: 上一轮 stop 的 barrier 可能失败并留下
         * 在飞回调。 */
        (void)video_intercom_decoder_release();
        return;
    }

    video_intercom_decoder_thread_stop();

    /* thread_stop 只等 worker 退出, 不会等已经投递到 ui 队列的解码回调.
     * release 先做 ui barrier 把在飞/排队的 decode 回调排空, 再拆 VDEC/fb;
     * 否则 decode_inner 会在已销毁的通道/已释放的 fb 上运行 (KEY-4 立即死机
     * 的根因)。barrier 失败时保留消费者, 由下一次 stop 重试。 */
    (void)video_intercom_decoder_release();
}

/* ============================================================================
 * KEY-4 layout cycle — purely local, no pipeline rebuild.
 *
 * Runs in app_core (posted by kwt_video_display_swap_req) but applies the new
 * layout on the "ui" task behind a Q_CALLBACK barrier, so it can never race a
 * decode callback that is writing fb5/fb6:
 *
 *   0 remote full : remote HW decode → fb5, local camera software PIP → fb6
 *   1 local full  : remote HW decode → fb5 (staging), decimate → fb6,
 *                   local camera borrowed frame → fb5
 *   2 remote only : remote HW decode → fb5, fb6 LVGL widget hidden
 *
 * Nothing is torn down: the VDEC channel, fb producers, camera, VPSS, VENC,
 * encoder/decoder workers and vstream queues all keep running.  This is also
 * the crash fix — the old implementation destroyed the VDEC channel and fb5
 * while a queued decode callback could still be running on the ui task.
 * ============================================================================ */
static void video_intercom_layout_apply_ui(int gen)
{
    lv_video_disp_handle_t *pip;

    /* 会话已重启: 上一会话排队/超时后才执行的 apply 必须作废。 */
    if (g_layout_epoch != g_recv_epoch) {
        g_ui_sync_done = (u32)gen;
        return;
    }

    if (g_fb6_lock_created) {
        os_mutex_pend(&g_fb6_lock, 0);
    }

    g_disp_layout = g_layout_next;
    if (g_disp_layout == KWT_LAYOUT_LOCAL_FULL) {
        g_last_refresh_ms = 0;          /* 下一帧编码时补一次本地自视图 */
    } else {
        /* 离开 layout 1: 任意未取走的发布窗口都作废, 避免编码 worker 空等. */
        local_irq_disable();
        g_borrow_state = KWT_BORROW_IDLE;
        g_borrow_want  = 0;
        local_irq_enable();
    }

    /* layout 2 hides the PIP widget; the other layouts show it.  The widget is
     * created by ui_action_video_intercom.c; if it does not exist yet the
     * create path re-applies the layout via video_ops.get_layout(). */
    pip = lv_port_video_disp_get_instance_by_fb_index(6);
    if (pip) {
        if (g_disp_layout == KWT_LAYOUT_REMOTE_ONLY) {
            lv_port_video_disp_hide_sticky(pip);
        } else {
            lv_port_video_disp_resume(pip);
        }
    }

    if (g_fb6_lock_created) {
        os_mutex_post(&g_fb6_lock);
    }
    g_ui_sync_done = (u32)gen;
}

static int video_intercom_display_swap_toggle(void)
{
    if (!video_intercom_decoder_get_status() ||
        !video_intercom_encoder_get_status() ||
        !g_ctx.xsmt.pip_fb_draw || !g_ctx.recv.fb_draw ||
        !g_fb6_lock_created) {
        log_info("%s: pipeline not running, refuse\n", __func__);
        return -1;
    }

    g_layout_next = (u8)((g_disp_layout + 1u) % KWT_LAYOUT_COUNT);
    g_layout_epoch = g_recv_epoch;
    if (video_intercom_ui_sync(video_intercom_layout_apply_ui) != 0) {
        return -1;
    }

    log_info("%s: layout=%u (0 remote full / 1 local full / 2 remote only)\n",
             __func__, g_disp_layout);
    return (int)g_disp_layout;
}

/* Current layout 0/1/2; used by the UI when it (re)creates the video widgets. */
static int video_intercom_layout_get(void)
{
    return (int)g_disp_layout;
}

/* ============================================================================
 * Pipeline operations — the only external interface of this module.
 * ============================================================================ */

const struct video_pipeline_ops video_ops = {
    .xsmt = {
        .start      = video_intercom_encoder_start,
        .stop       = video_intercom_encoder_stop,
        .get_status = video_intercom_encoder_get_status,
    },
    .recv = {
        .start      = video_intercom_decoder_start,
        .stop       = video_intercom_decoder_stop,
        .get_status = video_intercom_decoder_get_status,
    },
    .display_swap_toggle = video_intercom_display_swap_toggle,
    .get_layout          = video_intercom_layout_get,
};

#endif /* TCFG_VSTREAM_TRANSFER */
