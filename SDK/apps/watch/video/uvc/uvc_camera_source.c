/**
 * @brief  UVC 从机的本地相机图源
 *
 *  相机 -> VI -> VPSS(在线) -> VENC(JPEG 硬件在线编码) -> 取流线程 -> cb()
 */

#include "system/includes.h"
#include "app_config.h"

#if TCFG_USB_SLAVE_UVC_ENABLE && TCFG_VIDEO0_ENABLE

#include "app_camera_mpi.h"
#include "app_camera_mpi_priv.h"   /* app_camera_src_open() / ctx->vpss_grp */
#include "mpi_common.h"
#include "mpi_sys.h"
#include "mpi_vpss.h"
#include "mpi_venc.h"
#include "os/os_api.h"

#define LOG_TAG_CONST       USB
#define LOG_TAG             "[USB_UVC]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

/* 主/备 sensor: kid camera 产品线的拍照/录像走 GC0308, board 级
 * TCFG_VIDEO_SENSOR_NAME 是 NT99141。实物是哪一颗先按 GC0308 试, 起不来再退到
 * NT99141 -- 两颗驱动都已编进 apps/watch/Makefile。 */
#ifndef UVC_CAM_SENSOR_NAME
#define UVC_CAM_SENSOR_NAME         "GC0308"
#endif
#ifndef UVC_CAM_SENSOR_FALLBACK
#define UVC_CAM_SENSOR_FALLBACK     "NT99141"
#endif

#ifndef UVC_CAM_JPEG_QUALITY
#define UVC_CAM_JPEG_QUALITY        70
#endif

#define UVC_CAM_VPSS_LINE_NUM       16u
#define UVC_CAM_THREAD_PRIO         20
#define UVC_CAM_THREAD_STACK        2048
#define UVC_CAM_THREAD_NAME         "uvc_cam_src"
/* VENC 码流池: 编码器按 w*h*quality/100 预留空间, 且池里要同时存在当前帧和
 * 还没释放的上一帧, 故按 2*w*h 给。实测 q70 一帧只有 ~5KB, 池子大头是余量;
 * 给少了日志会报 "jpg video buf not enough" 并丢帧。 */
#define UVC_CAM_VENC_POOL_SIZE(w, h)    ((u32)(w) * (u32)(h) * 2u)
/* 本地拷帧缓冲: 实测 q70 一帧 ~5KB (0.52bpp), 但编码器的理论上限是 w*h
 * (quality=100 时), 按上限给 —— 以后调 quality 不会静默丢帧。
 * 超限时会丢帧并在日志里报 frame too big。 */
#define UVC_CAM_FRAME_BUF_SIZE(w, h)    ((u32)(w) * (u32)(h))

struct uvc_cam_src {
    app_camera_handle_t cam;
    mpi_vpss_chn_t vpss_chn;
    mpi_venc_chn_t venc_chn;
    u8 vpss_chn_created;
    u8 vpss_chn_enabled;
    u8 venc_chn_created;
    u8 venc_chn_started;
    u8 bound;
    u16 width;
    u16 height;
    u32 fps;
    u8 *frame_buf;
    u32 frame_buf_size;
    u32(*cb)(void *priv, u8 *buf, u32 len);
    void *cb_priv;
    volatile u8 exit;
    int pid;
};

static struct uvc_cam_src g_uvc_cam;

/* ------------------------------------------------------------------ */
/*                           VPSS + VENC 通路                          */
/* ------------------------------------------------------------------ */

static void uvc_cam_pipeline_stop(struct uvc_cam_src *s);
static void uvc_cam_pipeline_close(struct uvc_cam_src *s);

static int uvc_cam_pipeline_open(struct uvc_cam_src *s)
{
    mpi_vpss_chn_attr_t vpss_attr;
    mpi_venc_chn_attr_t venc_attr;
    mpi_chn_t src;
    mpi_chn_t dst;
    mpi_ret_t ret;

    memset(&vpss_attr, 0, sizeof(vpss_attr));
    memset(&venc_attr, 0, sizeof(venc_attr));

    ret = mpi_vpss_find_free_chn(s->cam->vpss_grp, &s->vpss_chn);
    if (ret != MPI_SUCCESS) {
        log_error("[UVC_CAM] no free VPSS chn (%d)\n", ret);
        return -1;
    }

    vpss_attr.width       = s->width;
    vpss_attr.height      = s->height;
    vpss_attr.format      = MPI_PIXEL_FMT_YUV422_PACKED;
    vpss_attr.yuv_order   = MPI_YUV_ORDER_YUYV;
    vpss_attr.output_mode = MPI_VPSS_OUTPUT_ONLINE;
    vpss_attr.hw_id       = MPI_VPSS_HW_AUTO;
    /* dst_fps 留 0 = 跟随源帧率。SDK demo / KWT 都不设这一项, 自己塞值反而
     * 可能引入额外的帧率转换。 */
    vpss_attr.dst_fps     = 0;
    vpss_attr.buf_addr    = NULL;
    /* 与 VENC 实际申请的在线输入缓冲对齐(VENC 日志: line=32, 640B/行, 共 20480
     * = w*16*4)。注意: 曾怀疑这里给小了导致 "IMC destination error", 实测无关
     * —— 那个最终是 abr_kbps 引起的, 别再来这里找。 */
    vpss_attr.buf_size    = (u32)s->width * UVC_CAM_VPSS_LINE_NUM * 4u;

    ret = mpi_vpss_create_chn(s->cam->vpss_grp, s->vpss_chn, &vpss_attr);
    if (ret != MPI_SUCCESS) {
        log_error("[UVC_CAM] vpss_create_chn failed (%d)\n", ret);
        return -1;
    }
    s->vpss_chn_created = 1;

    ret = mpi_vpss_enable_chn(s->cam->vpss_grp, s->vpss_chn);
    if (ret != MPI_SUCCESS) {
        log_error("[UVC_CAM] vpss_enable_chn failed (%d)\n", ret);
        goto err;
    }
    s->vpss_chn_enabled = 1;

    ret = mpi_venc_find_free_chn(&s->venc_chn);
    if (ret != MPI_SUCCESS) {
        log_error("[UVC_CAM] no free VENC chn (%d)\n", ret);
        goto err;
    }

    venc_attr.hw_dev          = 0;
    venc_attr.type            = MPI_VENC_TYPE_JPEG;
    venc_attr.input_mode      = MPI_VENC_INPUT_ONLINE;
    venc_attr.quality         = UVC_CAM_JPEG_QUALITY;
    venc_attr.in_width        = s->width;
    venc_attr.in_height       = s->height;
    venc_attr.in_format       = MPI_PIXEL_FMT_YUV422_PACKED;
    venc_attr.in_yuv_order    = MPI_YUV_ORDER_YUYV;
    /* fps / abr_kbps 留 0: JPEG 的码率控制由 quality 单独决定, 再给 abr 会
     * 让编码器朝着一个够不着的目标码率反复报错重启(SDK demo 同样不设这两项)。 */
    venc_attr.fps             = 0;
    venc_attr.abr_kbps        = 0;
    venc_attr.stream_buf_size = UVC_CAM_VENC_POOL_SIZE(s->width, s->height);

    ret = mpi_venc_create_chn(s->venc_chn, &venc_attr);
    if (ret != MPI_SUCCESS) {
        log_error("[UVC_CAM] venc_create_chn failed (%d)\n", ret);
        goto err;
    }
    s->venc_chn_created = 1;

    ret = mpi_venc_start_chn(s->venc_chn);
    if (ret != MPI_SUCCESS) {
        log_error("[UVC_CAM] venc_start_chn failed (%d)\n", ret);
        goto err;
    }
    s->venc_chn_started = 1;

    memset(&src, 0, sizeof(src));
    memset(&dst, 0, sizeof(dst));
    src.mod_id = MPI_MOD_ID_VPSS;
    src.dev_id = s->cam->vpss_grp;
    src.chn_id = s->vpss_chn;
    dst.mod_id = MPI_MOD_ID_VENC;
    dst.dev_id = 0;
    dst.chn_id = s->venc_chn;

    ret = mpi_sys_bind(&src, &dst);
    if (ret != MPI_SUCCESS) {
        log_error("[UVC_CAM] bind vpss/venc failed (%d)\n", ret);
        goto err;
    }
    s->bound = 1;

    log_debug("[UVC_CAM] pipeline up: %ux%u @%u fps\n", s->width, s->height, s->fps);
    return 0;

err:
    uvc_cam_pipeline_close(s);
    return -1;
}

/* 先断流: 断开 VPSS->VENC, 再停编码器。
 * 必须在杀掉取流线程【之前】调用 —— 否则编码器出的帧没人取, 池子溢出会报
 * "mjpg err" / "VPSS dst error", 还会触发一次无谓的编码器重启。 */
static void uvc_cam_pipeline_stop(struct uvc_cam_src *s)
{
    mpi_chn_t src;
    mpi_chn_t dst;

    if (!s->cam) {
        return;
    }

    if (s->bound) {
        memset(&src, 0, sizeof(src));
        memset(&dst, 0, sizeof(dst));
        src.mod_id = MPI_MOD_ID_VPSS;
        src.dev_id = s->cam->vpss_grp;
        src.chn_id = s->vpss_chn;
        dst.mod_id = MPI_MOD_ID_VENC;
        dst.dev_id = 0;
        dst.chn_id = s->venc_chn;
        (void)mpi_sys_unbind(&src, &dst);
        s->bound = 0;
    }
    if (s->venc_chn_started) {
        (void)mpi_venc_stop_chn(s->venc_chn);
        s->venc_chn_started = 0;
    }
}

static void uvc_cam_pipeline_close(struct uvc_cam_src *s)
{
    uvc_cam_pipeline_stop(s);

    if (!s->cam) {
        return;
    }

    if (s->venc_chn_created) {
        (void)mpi_venc_destroy_chn(s->venc_chn);
        s->venc_chn_created = 0;
    }
    if (s->vpss_chn_enabled) {
        (void)mpi_vpss_disable_chn(s->cam->vpss_grp, s->vpss_chn);
        s->vpss_chn_enabled = 0;
    }
    if (s->vpss_chn_created) {
        (void)mpi_vpss_destroy_chn(s->cam->vpss_grp, s->vpss_chn);
        s->vpss_chn_created = 0;
    }
}

/* ------------------------------------------------------------------ */
/*                              取流线程                                */
/* ------------------------------------------------------------------ */

static void uvc_cam_capture_thread(void *priv)
{
    struct uvc_cam_src *s = (struct uvc_cam_src *)priv;
    mpi_stream_t stream;
    u32 len;
    u32 frames = 0;
    u32 bytes = 0;

    log_debug("[UVC_CAM] capture thread start\n");

    while (!s->exit) {
        len = 0;

        memset(&stream, 0, sizeof(stream));
        if (mpi_venc_get_stream(s->venc_chn, &stream, 0) == MPI_SUCCESS &&
            stream.addr != NULL && stream.len > 0) {
            if (stream.len <= s->frame_buf_size) {
                memcpy(s->frame_buf, (const void *)stream.addr, stream.len);
                len = stream.len;
            } else {
                log_error("[UVC_CAM] frame too big: %u > %u\n", stream.len, s->frame_buf_size);
            }
            (void)mpi_venc_release_stream(s->venc_chn, &stream);
        }

        if (len == 0) {
            os_time_dly(1);
            continue;
        }

        /* 阻塞到整帧进 USB */
        (void)s->cb(s->cb_priv, s->frame_buf, len);

        /* 存活心跳: 每 256 帧一条, 20fps 下约 13s 一行, 不刷屏 */
        bytes += len;
        if ((++frames & 0xff) == 0) {
            log_debug("[UVC_CAM] %u frames sent, avg %u B/frame\n", frames, bytes / frames);
        }
    }

    log_debug("[UVC_CAM] capture thread exit\n");
}

/* ------------------------------------------------------------------ */
/*                             对外接口                                 */
/* ------------------------------------------------------------------ */

static int uvc_cam_camera_open(struct uvc_cam_src *s)
{
    app_camera_ret_t ret;

    ret = app_camera_open(0, UVC_CAM_SENSOR_NAME, &s->cam);
    if (ret == APP_CAMERA_OK) {
        ret = app_camera_src_open(s->cam);
        if (ret == APP_CAMERA_OK) {
            log_debug("[UVC_CAM] sensor %s up\n", UVC_CAM_SENSOR_NAME);
            return 0;
        }
        log_error("[UVC_CAM] sensor %s src_open failed (%d), try fallback\n",
                  UVC_CAM_SENSOR_NAME, ret);
    } else {
        log_error("[UVC_CAM] sensor %s open failed (%d), try fallback\n",
                  UVC_CAM_SENSOR_NAME, ret);
    }
    if (s->cam) {
        app_camera_close(&s->cam);
        s->cam = NULL;
    }

    ret = app_camera_open(0, UVC_CAM_SENSOR_FALLBACK, &s->cam);
    if (ret != APP_CAMERA_OK) {
        log_error("[UVC_CAM] sensor %s open failed (%d)\n", UVC_CAM_SENSOR_FALLBACK, ret);
        s->cam = NULL;
        return -1;
    }
    ret = app_camera_src_open(s->cam);
    if (ret != APP_CAMERA_OK) {
        log_error("[UVC_CAM] sensor %s src_open failed (%d)\n", UVC_CAM_SENSOR_FALLBACK, ret);
        app_camera_close(&s->cam);
        s->cam = NULL;
        return -1;
    }
    log_debug("[UVC_CAM] sensor %s up (fallback)\n", UVC_CAM_SENSOR_FALLBACK);
    return 0;
}

int uvc_camera_source_open(u32(*cb)(void *priv, u8 *buf, u32 len), void *priv,
                           u16 width, u16 height, u32 fps)
{
    struct uvc_cam_src *s = &g_uvc_cam;

    if (cb == NULL || width == 0 || height == 0) {
        return -1;
    }
    if (s->cam != NULL) {
        log_debug("[UVC_CAM] already running, ignore open\n");
        return -1;
    }

    memset(s, 0, sizeof(*s));
    s->cb = cb;
    s->cb_priv = priv;
    s->width = width;
    s->height = height;
    s->fps = fps ? fps : 20;

    s->frame_buf_size = UVC_CAM_FRAME_BUF_SIZE(width, height);
    s->frame_buf = malloc(s->frame_buf_size);
    if (s->frame_buf == NULL) {
        log_error("[UVC_CAM] frame buf malloc(%u) failed\n", s->frame_buf_size);
        return -1;
    }

    if (uvc_cam_camera_open(s) != 0) {
        goto err_free_buf;
    }

    if (uvc_cam_pipeline_open(s) != 0) {
        goto err_close_cam;
    }

    s->exit = 0;
    if (thread_fork(UVC_CAM_THREAD_NAME, UVC_CAM_THREAD_PRIO, UVC_CAM_THREAD_STACK,
                    0, &s->pid, uvc_cam_capture_thread, s) != 0) {
        log_error("[UVC_CAM] thread_fork failed\n");
        goto err_close_pipeline;
    }

    return 0;

err_close_pipeline:
    uvc_cam_pipeline_close(s);
err_close_cam:
    app_camera_src_close(s->cam);
    app_camera_close(&s->cam);
    s->cam = NULL;
err_free_buf:
    free(s->frame_buf);
    s->frame_buf = NULL;
    return -1;
}

void uvc_camera_source_close(void)
{
    struct uvc_cam_src *s = &g_uvc_cam;

    if (s->cam == NULL) {
        return;
    }

    s->exit = 1;
    /* 先断流再杀线程: 否则编码器出帧没人取, 关流瞬间会刷 mjpg err / VPSS dst error */
    uvc_cam_pipeline_stop(s);
    if (s->pid) {
        thread_kill(&s->pid, KILL_WAIT);
        s->pid = 0;
    }

    uvc_cam_pipeline_close(s);
    app_camera_src_close(s->cam);
    app_camera_close(&s->cam);
    s->cam = NULL;

    if (s->frame_buf) {
        free(s->frame_buf);
        s->frame_buf = NULL;
    }

    log_debug("[UVC_CAM] closed\n");
}

int uvc_camera_source_is_running(void)
{
    return g_uvc_cam.cam != NULL;
}

#else  /* 没开 UVC 从机或没有摄像头: 提供空实现, 保证两种配置都能链接 */

int uvc_camera_source_open(u32(*cb)(void *priv, u8 *buf, u32 len), void *priv,
                           u16 width, u16 height, u32 fps)
{
    (void)cb;
    (void)priv;
    (void)width;
    (void)height;
    (void)fps;
    return -1;
}

void uvc_camera_source_close(void)
{
}

int uvc_camera_source_is_running(void)
{
    return 0;
}

#endif
