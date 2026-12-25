#include "app_camera_mpi_priv.h"
#include "app_config.h"

#if defined(CONFIG_BOARD_AC5617A_DEMO)
extern void camera_dual_select(u8 active_id);
#endif

static app_camera_ret_t app_camera_vi_open(app_camera_handle_t ctx, uint8_t camera_id, const char *sensor_name)
{
    mpi_vi_dev_attr_t vi_attr;
    mpi_ret_t ret;

    ret = mpi_vi_find_free_dev(&ctx->vi_dev);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VI device\n");
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    memset(&vi_attr, 0, sizeof(vi_attr));
    vi_attr.camera_id = camera_id;
    vi_attr.sensor_name = (char *)sensor_name;

    ret = mpi_vi_set_dev_attr(ctx->vi_dev, &vi_attr);
    if (ret != MPI_SUCCESS) {
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    ret = mpi_vi_enable_dev(ctx->vi_dev);
    if (ret != MPI_SUCCESS) {
        return APP_CAMERA_ERR_NOT_FOUND;
    }
    return APP_CAMERA_OK;
}

static app_camera_ret_t app_camera_vi_close(app_camera_handle_t ctx)
{
    mpi_ret_t ret;

    ret = mpi_vi_disable_dev(ctx->vi_dev);
    if (ret != MPI_SUCCESS) {
        printf("failed to disable VI device\n");
        return APP_CAMERA_ERR_IO;
    }
    return APP_CAMERA_OK;
}

static app_camera_ret_t app_camera_vi_close_force(app_camera_handle_t ctx)
{
    app_camera_ret_t ret = app_camera_vi_close(ctx);

    if (ret != APP_CAMERA_OK) {
        mpi_ret_t vi_ret = mpi_vi_disable_dev(ctx->vi_dev);
        if (vi_ret == MPI_SUCCESS) {
            printf("VI device disabled by retry\n");
            ret = APP_CAMERA_OK;
        } else {
            printf("force disable VI device failed: %d\n", vi_ret);
        }
    }
    return ret;
}

static app_camera_ret_t app_camera_vi_vpss_bind_open(app_camera_handle_t ctx)
{
    mpi_vpss_grp_attr_t vpss_grp_attr;
    mpi_vi_output_info_t vi_output_info;
    mpi_ret_t ret;
    mpi_chn_t vi_src;
    mpi_chn_t vpss_grp_dst;

    ret = mpi_vpss_find_free_grp(&ctx->vpss_grp);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VPSS group\n");
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    memset(&vpss_grp_attr, 0, sizeof(vpss_grp_attr));
    ret = mpi_vi_get_output_info(ctx->vi_dev, &vi_output_info);
    if (ret != MPI_SUCCESS) {
        printf("failed to get VI output info\n");
        mpi_vpss_stop_grp(ctx->vpss_grp);
        mpi_vpss_destroy_grp(ctx->vpss_grp);
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    printf("VI output info: enabled=%d, is_raw=%d, width=%d, height=%d, fps=%d\n",
           vi_output_info.enabled, vi_output_info.is_raw, vi_output_info.width, vi_output_info.height, vi_output_info.fps);

    vpss_grp_attr.src_width = vi_output_info.width;
    vpss_grp_attr.src_height = vi_output_info.height;
    vpss_grp_attr.src_format = vi_output_info.is_raw ? MPI_VPSS_SRC_FMT_RAW : MPI_VPSS_SRC_FMT_YUV;
    vpss_grp_attr.src_fps = vi_output_info.fps;

    ret = mpi_vpss_create_grp(ctx->vpss_grp, &vpss_grp_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to create VPSS group\n");
        return APP_CAMERA_ERR_NOT_FOUND;
    }
    ret = mpi_vpss_start_grp(ctx->vpss_grp);
    if (ret != MPI_SUCCESS) {
        printf("failed to start VPSS group\n");
        mpi_vpss_destroy_grp(ctx->vpss_grp);
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    vi_src.mod_id = MPI_MOD_ID_VI;
    vi_src.dev_id = ctx->vi_dev;
    vi_src.chn_id = 0;
    vpss_grp_dst.mod_id = MPI_MOD_ID_VPSS;
    vpss_grp_dst.dev_id = ctx->vpss_grp;
    vpss_grp_dst.chn_id = 0;

    ret = mpi_sys_bind(&vi_src, &vpss_grp_dst);
    if (ret != MPI_SUCCESS) {
        printf("failed to bind VI and VPSS group\n");
        mpi_vpss_stop_grp(ctx->vpss_grp);
        mpi_vpss_destroy_grp(ctx->vpss_grp);
        return APP_CAMERA_ERR_BIND;
    }

    printf("VI and VPSS group bound successfully\n");

    return APP_CAMERA_OK;
}

static app_camera_ret_t app_camera_vi_vpss_bind_close(app_camera_handle_t ctx)
{
    mpi_ret_t ret;
    app_camera_ret_t app_ret = APP_CAMERA_OK;
    mpi_chn_t vi_src;
    mpi_chn_t vpss_grp_dst;

    vi_src.mod_id = MPI_MOD_ID_VI;
    vi_src.dev_id = ctx->vi_dev;
    vi_src.chn_id = 0;
    vpss_grp_dst.mod_id = MPI_MOD_ID_VPSS;
    vpss_grp_dst.dev_id = ctx->vpss_grp;
    vpss_grp_dst.chn_id = 0;

    ret = mpi_sys_unbind(&vi_src, &vpss_grp_dst);
    if (ret != MPI_SUCCESS) {
        printf("failed to unbind VI and VPSS group\n");
        app_ret = APP_CAMERA_ERR_IO;
    }

    /* 尽力回收: 任一步失败都不能跳过后续 stop/destroy, 否则 VPSS grp 保持 created 泄漏。 */
    ret = mpi_vpss_stop_grp(ctx->vpss_grp);
    if (ret != MPI_SUCCESS) {
        printf("failed to stop VPSS group\n");
        if (app_ret == APP_CAMERA_OK) {
            app_ret = APP_CAMERA_ERR_IO;
        }
    }
    ret = mpi_vpss_destroy_grp(ctx->vpss_grp);
    if (ret != MPI_SUCCESS) {
        printf("failed to destroy VPSS group\n");
        if (app_ret == APP_CAMERA_OK) {
            app_ret = APP_CAMERA_ERR_IO;
        }
    }

    return app_ret;
}

app_camera_ret_t app_camera_src_open(app_camera_handle_t ctx)
{
    app_camera_ret_t app_ret;

    if (ctx->vi_vpss_src_enabled) {
        printf("camera source is already enabled\n");
        return APP_CAMERA_ERR_STATE;
    }

    if (ctx->src_type == APP_CAMERA_SRC_UVC) {
        app_ret = app_camera_uvc_src_open(ctx);
        if (app_ret != APP_CAMERA_OK) {
            printf("failed to open UVC source\n");
            return app_ret;
        }
        ctx->vi_vpss_src_enabled = 1;
        return APP_CAMERA_OK;
    }

#if defined(CONFIG_BOARD_AC5617A_DEMO)
    /* 双摄切换: 先把另一颗摄 XPD 拉高(power-down), 再开目标摄 VI/复位目标摄 */
    camera_dual_select(ctx->camera_id);
#endif
    app_ret = app_camera_vi_open(ctx, ctx->camera_id, ctx->sensor_name);
    if (app_ret != APP_CAMERA_OK) {
        printf("failed to open VI device\n");
        return app_ret;
    }
    app_ret = app_camera_vi_vpss_bind_open(ctx);
    if (app_ret != APP_CAMERA_OK) {
        app_camera_ret_t vi_ret;

        printf("failed to open VI to VPSS group binding\n");
        /* bind 失败必须回滚 VI, 否则 VI 保持 enabled, 下次 find_free_dev() 找不到空闲。 */
        vi_ret = app_camera_vi_close_force(ctx);
        if (vi_ret != APP_CAMERA_OK) {
            printf("failed to close VI device after bind failure: %d\n", vi_ret);
        }
        return app_ret;
    }
    ctx->vi_vpss_src_enabled = 1;

    printf("camera source open successfully\n");

    return APP_CAMERA_OK;
}

app_camera_ret_t app_camera_src_close(app_camera_handle_t ctx)
{
    app_camera_ret_t app_ret;

    if (!ctx->vi_vpss_src_enabled) {
        printf("camera source is not enabled\n");
        return APP_CAMERA_ERR_STATE;
    }

    if (ctx->src_type == APP_CAMERA_SRC_UVC) {
        app_ret = app_camera_uvc_src_close(ctx);
        if (app_ret != APP_CAMERA_OK) {
            printf("failed to close UVC source\n");
            return app_ret;
        }
        ctx->vi_vpss_src_enabled = 0;
        return APP_CAMERA_OK;
    }

    app_ret = app_camera_vi_vpss_bind_close(ctx);
    if (app_ret != APP_CAMERA_OK) {
        printf("failed to close VI to VPSS group binding (%d)\n", app_ret);
    }

    {
        app_camera_ret_t vi_ret = app_camera_vi_close_force(ctx);
        if (vi_ret != APP_CAMERA_OK) {
            printf("failed to close VI device (%d)\n", vi_ret);
            if (app_ret == APP_CAMERA_OK) {
                app_ret = vi_ret;
            }
        }
    }

    ctx->vi_vpss_src_enabled = 0;

    if (app_ret != APP_CAMERA_OK) {
        return app_ret;
    }

    printf("camera source close successfully\n");

    return APP_CAMERA_OK;
}

int app_camera_src_is_opened(app_camera_handle_t ctx)
{
    return ctx->vi_vpss_src_enabled;
}

int app_camera_src_need_stop(app_camera_handle_t ctx)
{
    return ctx->vi_vpss_src_enabled && !ctx->vpss_vo_enabled && !ctx->vpss_venc_rec_enabled && !ctx->vpss_venc_net_enabled;
}

app_camera_ret_t app_camera_get_video_info(app_camera_handle_t ctx,
        uint16_t *width, uint16_t *height, uint32_t *fps)
{
    mpi_vi_output_info_t info;

    if (ctx == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    /* sensor 在 VI 建链时解析, 未开源时这里会返回失败 */
    if (mpi_vi_get_output_info(ctx->vi_dev, &info) != MPI_SUCCESS) {
        return APP_CAMERA_ERR_NOT_READY;
    }

    if (width) {
        *width = info.width;
    }
    if (height) {
        *height = info.height;
    }
    if (fps) {
        *fps = info.fps;
    }
    return APP_CAMERA_OK;
}

