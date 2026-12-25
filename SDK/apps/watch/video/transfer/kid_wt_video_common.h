#ifndef __KID_WT_VIDEO_COMMON_H__
#define __KID_WT_VIDEO_COMMON_H__

#include "app_config.h"   /* KWT_USE_H264 switch (default 0) */

/*
 * KWT video pipeline abstraction.
 *
 * The JPEG and H264 implementations live in kid_wt_video.c and
 * kid_wt_video_h264.c respectively.  Both are compiled, but each file is
 * wrapped in `#if TCFG_VSTREAM_TRANSFER && [KWT_USE_H264]` at the top, so the
 * KWT_USE_H264 switch leaves exactly one non-empty object defining video_ops.
 * Callers never reference an implementation-specific symbol — they go through
 * video_ops.
 *
 *   video_ops.xsmt : camera -> encoder -> vstream_send_frame (SPP TX)
 *   video_ops.recv : vstream_recv_acquire_frame -> decode -> fb5 display
 *
 * Both directions share one module context, but keep independent lifetimes:
 * xsmt runs from protocol init to deinit, recv from video-session start to
 * stop.  start/stop are idempotent and must run in the app_core context where
 * thread creation/teardown is safe.
 */
struct video_pipeline_ops {
    struct {
        int (*start)(void);
        void (*stop)(void);
        int (*get_status)(void);
        /* 对端丢帧后请求把下一个编码帧编成 IDR (SPS+PPS+Intra)。
         * 返回 0 = 已受理; -1 = 当前未编码/编码器不支持。
         * JPEG 实现可为 NULL。 */
        int (*request_idr)(u32 last_delivered_seq, u16 gop);
    } xsmt;
    struct {
        int (*start)(void);
        void (*stop)(void);
        int (*get_status)(void);
    } recv;
    /* Cycle the on-screen layouts (KEY 4):
     *   0 = remote full-screen (fb5) + local camera PIP (fb6)   [default]
     *   1 = local camera full-screen (fb5) + remote PIP (fb6)
     *   2 = remote full-screen (fb5), PIP hidden (fb6 widget hidden)
     * Both codecs flip a ui-owned layout flag only: no pipeline rebuild, no
     * decoder re-init and no extra frame buffer.
     *   JPEG (h/w TDM interleave path): every layout decodes the remote into
     *   fb5.  In layout 1 fb5 doubles as the staging buffer inside the single
     *   ui-task ownership window: decimate fb5 -> fb6, then copy the borrowed
     *   pristine local VPSS frame over fb5 before the one putmap.  Layout 2
     *   just hides the fb6 LVGL widget.
     *   H264: same flag-flip model; layout 2 is not implemented (returns 0/1).
     * The vstream sender/receiver queues keep running untouched.
     * Must run in app_core. Returns the new layout (0/1/2), or -1 on failure. */
    int (*display_swap_toggle)(void);

    /* Current layout 0/1/2 (or -1 when unknown).  Optional.  The UI calls this
     * after (re)creating the fb5/fb6 video widgets so a hidden PIP (layout 2)
     * stays hidden across page reloads/reconnects.  May be NULL. */
    int (*get_layout)(void);

    /* Optional: called from app_core after the persisted master/slave role
     * (CFG_KWT_MASTER_ROLE_INFO) changes during pairing.  The H264 pipeline
     * uses it to start/stop the encoder so a first-time pairing takes effect
     * without waiting for the next BT-mode init.  NULL for other codecs. */
    void (*role_changed)(void);
};

extern const struct video_pipeline_ops video_ops;

/* ============================================================================
 * Camera / display configuration shared by both codecs.
 * Codec-specific values are selected below.
 * ============================================================================ */

/* Master/slave role is a persisted runtime value (CFG_KWT_MASTER_ROLE_INFO via
 * syscfg_read), not a compile-time constant: see
 * video_intercom_h264_is_master(). */

#define KWT_CAMERA_SENSOR           "GC0308"
#define KWT_CAMERA_WIDTH            320
#define KWT_CAMERA_HEIGHT           240
#define KWT_CAMERA_ABR_KBPS         (80 * 8)    /* match s_info.abr_kbps */
#define KWT_VPSS_LINE_NUM           16u         /* rows buffered in VPSS chn */

#define KWT_CAMERA_NV12_FRAME_SZ    (KWT_CAMERA_WIDTH * KWT_CAMERA_HEIGHT * 3u / 2u)

/* VPSS OFFLINE 420SP frame pool: 2 whole NV12 frames + slop, mirroring the
 * H264 path (buf_size is a pool size, not a stride). */
#define KWT_VPSS_OFFLINE_FRAME_POOL_SZ  (2u * KWT_CAMERA_NV12_FRAME_SZ + 1024u)
/* Tail slack for the HW VDEC full-frame destination (Y + UV in one block). */
#define KWT_DEC_FRAME_EXTRA             32u

#define KWT_RECV_FB_NAME    "fb5"
#define KWT_PIP_FB_NAME     "fb6"
#define KWT_PIP_WIDTH       80
#define KWT_PIP_HEIGHT      60
#define KWT_PIP_LEFT        (KWT_CAMERA_WIDTH  - KWT_PIP_WIDTH)   /* 240 */
#define KWT_PIP_TOP         (KWT_CAMERA_HEIGHT - KWT_PIP_HEIGHT)  /* 180 */

#if KWT_USE_H264

#define KWT_CAMERA_FPS              20          /* match s_info.fps */
#define KWT_CAMERA_STREAM_BUF_SZ    (64 * 1024) /* soft264 output ring */

#define KWT_CAMERA_H264_GOP          40
#define KWT_CAMERA_H264_QP_MIN       10
#define KWT_CAMERA_H264_QP_MAX       42
#define KWT_CAMERA_H264_THREAD_NUM    0
#define KWT_CAMERA_H264_THREAD_PRIO   25

/* H264-only diagnostic helper. */
void video_intercom_h264_encoder_get_last_params(int *w, int *h, int *fps, int *abr);

#else /* !KWT_USE_H264 */

#define KWT_CAMERA_JPEG_QUALITY     40
#define KWT_CAMERA_STREAM_BUF_SZ    (64 * 1024)
#define KWT_CAMERA_FPS              8          /* match s_info.fps */

#endif /* KWT_USE_H264 */

#endif /* __KID_WT_VIDEO_COMMON_H__ */
