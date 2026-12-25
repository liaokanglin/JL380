#include "app_camera_mpi_priv.h"
#include "app_config.h"
#include "power_manage.h"

/*
 * 流媒体出流: VI → VPSS(online) → VENC(JPEG) → 回调
 *
 * 供 RCSP 0x37 实时图传等流媒体通路使用。与 app_camera_net_stream.c 的
 * UDP 出流是同一套 VPSS/VENC 取流链路, 只是把发送端换成上层回调。
 */

#define APP_CAMERA_STREAM_MEDIA_FORMAT           MPI_PIXEL_FMT_YUV422_PACKED
#define APP_CAMERA_STREAM_MEDIA_YUV_ORDER        MPI_YUV_ORDER_YUYV
#define APP_CAMERA_STREAM_MEDIA_LINE_NUM         16u
#define APP_CAMERA_STREAM_MEDIA_DEFAULT_QUALITY  40u
#define APP_CAMERA_STREAM_MEDIA_DEFAULT_FPS      15u
#define APP_CAMERA_STREAM_MEDIA_DEFAULT_ABR_KBPS 1000u
#define APP_CAMERA_STREAM_MEDIA_DEFAULT_BUF_SIZE (64u * 1024u)
#define APP_CAMERA_STREAM_MEDIA_VENC_HW_DEV      0

/*
 * 出流期间保持系统不进低功耗。
 *
 * ISC/VPSS/JPEG 都挂在 EVA/VDO 域上, 深睡(poff)会掉该域的电, 编码器寄存器
 * 与块时钟状态全部丢失, 唤醒后必须重新初始化才能继续出流。所以开始出流时
 * 通过 REGISTER_LP_REQUEST 拦截一次低功耗请求, 停止出流后放开。
 */
static volatile u8 stream_media_lp_refcnt;

static u8 stream_media_lp_request_enter(u32 timeout)
{
    (void)timeout;
    return stream_media_lp_refcnt ? 1 : 0;
}

REGISTER_LP_REQUEST(stream_media) = {
    .name = "stream_media",
    .request_enter = stream_media_lp_request_enter,
};

static uint32_t stream_media_chn_buf_size(uint16_t width, mpi_pixel_format_t format)
{
    if (format == MPI_PIXEL_FMT_YUV422_PACKED) {
        return (uint32_t)width * APP_CAMERA_STREAM_MEDIA_LINE_NUM * 2u;
    } else if (format == MPI_PIXEL_FMT_YUV420SP) {
        return (uint32_t)width * APP_CAMERA_STREAM_MEDIA_LINE_NUM * 3u / 2u;
    } else if (format == MPI_PIXEL_FMT_YUV444_PACKED) {
        return (uint32_t)width * APP_CAMERA_STREAM_MEDIA_LINE_NUM * 3u;
    }
    return (uint32_t)width * APP_CAMERA_STREAM_MEDIA_LINE_NUM;
}

static app_camera_ret_t app_camera_stream_media_pipeline_open(app_camera_handle_t ctx,
        const app_camera_stream_media_attr_t *attr,
        uint32_t fps, uint32_t src_fps)
{
    mpi_ret_t ret;
    mpi_vpss_chn_attr_t chn_attr = {0};
    mpi_venc_chn_attr_t venc_attr = {0};
    mpi_chn_t vpss_chn_src;
    mpi_chn_t venc_chn_dst;

    ret = mpi_vpss_find_free_chn(ctx->vpss_grp, &ctx->vpss_chn_jpeg);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VPSS jpeg channel\n");
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    chn_attr.width = attr->width;
    chn_attr.height = attr->height;
    chn_attr.format = APP_CAMERA_STREAM_MEDIA_FORMAT;
    chn_attr.yuv_order = APP_CAMERA_STREAM_MEDIA_YUV_ORDER;
    chn_attr.mirror = 0;
    chn_attr.output_mode = MPI_VPSS_OUTPUT_ONLINE;
    chn_attr.hw_id = MPI_VPSS_HW_AUTO;
    /* 低于 sensor 帧率时由 VPSS 硬件丢帧: 被丢的帧进不了编码器,
     * 省编码功耗和码流。0 或 >= src_fps 表示不限制。 */
    chn_attr.dst_fps = (src_fps && fps && fps < src_fps) ? (uint16_t)fps : 0;
    chn_attr.buf_addr = NULL;
    chn_attr.buf_size = stream_media_chn_buf_size(chn_attr.width, chn_attr.format);
    ret = mpi_vpss_create_chn(ctx->vpss_grp, ctx->vpss_chn_jpeg, &chn_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to create VPSS jpeg channel\n");
        return APP_CAMERA_ERR_IO;
    }

    ret = mpi_vpss_enable_chn(ctx->vpss_grp, ctx->vpss_chn_jpeg);
    if (ret != MPI_SUCCESS) {
        printf("failed to enable VPSS jpeg channel\n");
        goto err_destroy_vpss_chn;
    }

    ctx->venc_dev_jpeg = APP_CAMERA_STREAM_MEDIA_VENC_HW_DEV;

    ret = mpi_venc_find_free_chn(&ctx->venc_chn_jpeg);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VENC channel for jpeg stream\n");
        goto err_disable_vpss_chn;
    }

    venc_attr.hw_dev = ctx->venc_dev_jpeg;
    venc_attr.type = MPI_VENC_TYPE_JPEG;
    venc_attr.input_mode = MPI_VENC_INPUT_ONLINE;
    venc_attr.quality = attr->quality ? attr->quality : APP_CAMERA_STREAM_MEDIA_DEFAULT_QUALITY;
    venc_attr.abr_kbps = APP_CAMERA_STREAM_MEDIA_DEFAULT_ABR_KBPS;
    /* 必须与实际出帧率一致, ABR 用它把每帧字节数换算成 kbps */
    venc_attr.fps = fps ? fps : APP_CAMERA_STREAM_MEDIA_DEFAULT_FPS;
    venc_attr.stream_buf_size = attr->stream_buf_size ?
                                attr->stream_buf_size : APP_CAMERA_STREAM_MEDIA_DEFAULT_BUF_SIZE;
    venc_attr.in_width = attr->width;
    venc_attr.in_height = attr->height;
    venc_attr.in_format = chn_attr.format;
    venc_attr.in_yuv_order = chn_attr.yuv_order;

    ret = mpi_venc_create_chn(ctx->venc_chn_jpeg, &venc_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to create VENC channel for jpeg stream\n");
        goto err_disable_vpss_chn;
    }

    ret = mpi_venc_start_chn(ctx->venc_chn_jpeg);
    if (ret != MPI_SUCCESS) {
        printf("failed to start VENC channel for jpeg stream\n");
        goto err_destroy_venc_chn;
    }

    vpss_chn_src.mod_id = MPI_MOD_ID_VPSS;
    vpss_chn_src.dev_id = ctx->vpss_grp;
    vpss_chn_src.chn_id = ctx->vpss_chn_jpeg;

    venc_chn_dst.mod_id = MPI_MOD_ID_VENC;
    venc_chn_dst.dev_id = ctx->venc_dev_jpeg;
    venc_chn_dst.chn_id = ctx->venc_chn_jpeg;

    ret = mpi_sys_bind(&vpss_chn_src, &venc_chn_dst);
    if (ret != MPI_SUCCESS) {
        printf("failed to bind VPSS jpeg channel and VENC channel\n");
        goto err_stop_venc_chn;
    }

    ctx->vpss_venc_stream_media_enabled = 1;
    return APP_CAMERA_OK;

err_stop_venc_chn:
    mpi_venc_stop_chn(ctx->venc_chn_jpeg);
err_destroy_venc_chn:
    mpi_venc_destroy_chn(ctx->venc_chn_jpeg);
err_disable_vpss_chn:
    mpi_vpss_disable_chn(ctx->vpss_grp, ctx->vpss_chn_jpeg);
err_destroy_vpss_chn:
    mpi_vpss_destroy_chn(ctx->vpss_grp, ctx->vpss_chn_jpeg);
    return APP_CAMERA_ERR_IO;
}

static void app_camera_stream_media_pipeline_close(app_camera_handle_t ctx)
{
    mpi_chn_t vpss_chn_src = {
        .mod_id = MPI_MOD_ID_VPSS,
        .dev_id = ctx->vpss_grp,
        .chn_id = ctx->vpss_chn_jpeg
    };
    mpi_chn_t venc_chn_dst = {
        .mod_id = MPI_MOD_ID_VENC,
        .dev_id = ctx->venc_dev_jpeg,
        .chn_id = ctx->venc_chn_jpeg
    };

    if (mpi_sys_unbind(&vpss_chn_src, &venc_chn_dst) != MPI_SUCCESS) {
        printf("failed to unbind VPSS jpeg and VENC\n");
    }
    if (mpi_venc_stop_chn(ctx->venc_chn_jpeg) != MPI_SUCCESS) {
        printf("failed to stop VENC jpeg channel\n");
    }
    if (mpi_venc_destroy_chn(ctx->venc_chn_jpeg) != MPI_SUCCESS) {
        printf("failed to destroy VENC jpeg channel\n");
    }
    if (mpi_vpss_disable_chn(ctx->vpss_grp, ctx->vpss_chn_jpeg) != MPI_SUCCESS) {
        printf("failed to disable VPSS jpeg channel\n");
    }
    if (mpi_vpss_destroy_chn(ctx->vpss_grp, ctx->vpss_chn_jpeg) != MPI_SUCCESS) {
        printf("failed to destroy VPSS jpeg channel\n");
    }

    ctx->vpss_venc_stream_media_enabled = 0;
}

static void app_camera_stream_media_thread(void *parm)
{
    app_camera_handle_t ctx = (app_camera_handle_t)parm;

    while (!ctx->stream_media_thread_exit_flag) {
        mpi_stream_t stream = {0};
        mpi_ret_t ret;
        int got_frame = 0;

        ret = mpi_venc_get_stream(ctx->venc_chn_jpeg, &stream, 0);
        if (ret == MPI_SUCCESS) {
            if (stream.addr != NULL && stream.len > 0) {
                got_frame = 1;
            } else if (mpi_venc_release_stream(ctx->venc_chn_jpeg, &stream) != MPI_SUCCESS) {
                printf("failed to release empty VENC jpeg stream\n");
                break;
            }
        } else if (ret != MPI_ERR_EMPTY && ret != MPI_ERR_NOT_READY) {
            printf("failed to get VENC jpeg stream, ret=%d\n", ret);
            break;
        }

        if (got_frame) {
            if (ctx->stream_media_cb) {
                ctx->stream_media_cb(stream.addr, stream.len, ctx->stream_media_priv);
            }
            if (mpi_venc_release_stream(ctx->venc_chn_jpeg, &stream) != MPI_SUCCESS) {
                printf("failed to release VENC jpeg stream\n");
                break;
            }
            continue;
        }

        os_time_dly(1);
    }
}

app_camera_ret_t app_camera_stream_media_start(app_camera_handle_t handle,
        const app_camera_stream_media_attr_t *attr,
        app_camera_stream_media_frame_cb_t cb,
        void *priv)
{
    app_camera_ret_t app_ret;
    int once_open_src = 0;
    uint32_t src_fps = 0;
    uint32_t fps;

    if (handle == NULL || attr == NULL || cb == NULL) {
        printf("stream media: invalid argument\n");
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (attr->width == 0 || attr->height == 0) {
        printf("stream media: invalid size\n");
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (handle->vpss_venc_stream_media_enabled) {
        printf("stream media already started\n");
        return APP_CAMERA_ERR_EXIST;
    }

    /* 从打开 sensor 开始就压住低功耗, 避免初始化到一半掉 EVA 域 */
    stream_media_lp_refcnt++;

    if (!app_camera_src_is_opened(handle)) {
        app_ret = app_camera_src_open(handle);
        if (app_ret != APP_CAMERA_OK) {
            printf("stream media: failed to open camera source\n");
            stream_media_lp_refcnt--;
            return app_ret;
        }
        once_open_src = 1;
    }

    /* 上限取 sensor 实际帧率: 配置超过它没有意义, 只能按 sensor 出图;
     * 配置低于它则由 VPSS 丢帧, 别让编码器空跑。 */
    if (app_camera_get_video_info(handle, NULL, NULL, &src_fps) != APP_CAMERA_OK) {
        src_fps = 0;
    }
    fps = attr->fps ? attr->fps : src_fps;
    if (src_fps && (fps == 0 || fps > src_fps)) {
        fps = src_fps;
    }
    if (fps == 0) {
        fps = APP_CAMERA_STREAM_MEDIA_DEFAULT_FPS;
    }

    app_ret = app_camera_stream_media_pipeline_open(handle, attr, fps, src_fps);
    if (app_ret != APP_CAMERA_OK) {
        printf("stream media: failed to open pipeline\n");
        goto err_close_src;
    }

    handle->stream_media_cb = cb;
    handle->stream_media_priv = priv;
    handle->stream_media_fps = fps;
    handle->stream_media_owns_src = once_open_src;
    handle->stream_media_thread_exit_flag = 0;

    snprintf(handle->stream_media_thread_name, sizeof(handle->stream_media_thread_name),
             "stm_media_%d", handle->camera_id);
    if (thread_fork(handle->stream_media_thread_name,
                    20,
                    2048,
                    0,
                    &handle->stream_media_thread_pid,
                    app_camera_stream_media_thread,
                    (void *)handle) != 0) {
        printf("stream media: failed to create thread\n");
        goto err_close_pipeline;
    }

    return APP_CAMERA_OK;

err_close_pipeline:
    handle->stream_media_cb = NULL;
    handle->stream_media_priv = NULL;
    handle->stream_media_owns_src = 0;
    handle->stream_media_fps = 0;
    app_camera_stream_media_pipeline_close(handle);
err_close_src:
    stream_media_lp_refcnt--;
    if (once_open_src) {
        app_camera_src_close(handle);
    }
    return APP_CAMERA_ERR_IO;
}

app_camera_ret_t app_camera_stream_media_stop(app_camera_handle_t handle)
{
    if (handle == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (!handle->vpss_venc_stream_media_enabled) {
        return APP_CAMERA_ERR_NOT_READY;
    }

    /* 先停线程，确保回调不再运行，再拆管线 */
    if (handle->stream_media_thread_pid) {
        handle->stream_media_thread_exit_flag = 1;
        thread_kill(&handle->stream_media_thread_pid, KILL_WAIT);
        handle->stream_media_thread_pid = 0;
    }

    app_camera_stream_media_pipeline_close(handle);

    handle->stream_media_cb = NULL;
    handle->stream_media_priv = NULL;
    handle->stream_media_fps = 0;

    if (handle->stream_media_owns_src) {
        app_camera_src_close(handle);
        handle->stream_media_owns_src = 0;
    }

    /* 出流结束, 放开低功耗 */
    if (stream_media_lp_refcnt) {
        stream_media_lp_refcnt--;
    }

    return APP_CAMERA_OK;
}

int app_camera_stream_media_is_started(app_camera_handle_t handle)
{
    if (handle == NULL) {
        return 0;
    }
    return handle->vpss_venc_stream_media_enabled;
}

uint32_t app_camera_stream_media_get_fps(app_camera_handle_t handle)
{
    if (handle == NULL || !handle->vpss_venc_stream_media_enabled) {
        return 0;
    }
    return handle->stream_media_fps;
}
