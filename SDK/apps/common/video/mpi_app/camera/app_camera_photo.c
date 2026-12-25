#include "app_camera_mpi_priv.h"
#include "app_config.h"
#include "asm/dcache.h"
#include "fb.h"
#include "jpeg_codec.h"
#if ((defined CONFIG_JL_UI_ENABLE)&& CONFIG_JL_UI_ENABLE)
#include "jlgpu_def.h"
#include "jlgpu_image_filters.h"
#endif
#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
#include "jlgpu_image_filters.h"
#include "lv_port_video_disp.h"
/* 拍照 VENC 编码期间暂停/恢复 LVGL 刷屏 (lv_port_disp.c), 防 GPU top 联动渲染卡死 */
extern void disp_disable_update(void);
extern void disp_enable_update(void);
/* 拍照编码期间持有 JLGPU 互斥锁, 阻止 LVGL C3/JLGPU 中途复位 JPEG 硬件 */
extern void lv_jlgpu_mutex_pend(void);
extern void lv_jlgpu_mutex_post(void);
#endif

static u8 *g_photo_stream_reserve;

#define APP_CAMERA_PHOTO_STREAM_RESERVE    (24u * 1024u + 512u)

#define APP_CAMERA_PHOTO_FORMAT             MPI_PIXEL_FMT_YUV422_PACKED
#define APP_CAMERA_PHOTO_YUV_ORDER          MPI_YUV_ORDER_UYVY
#define APP_CAMERA_PHOTO_DEFAULT_QUALITY    80u
#define APP_CAMERA_PHOTO_THUMB_QUALITY      50u
#define APP_CAMERA_PHOTO_STREAM_BUF_SIZE    (100* 1024u)
#define APP_CAMERA_PHOTO_STREAM_BUF_SIZE_HD (384u * 1024u)
#define APP_CAMERA_PHOTO_TIMEOUT_MS         2000
#define APP_CAMERA_PHOTO_DONE_TIMEOUT_MS    5000
/* 在线行缓冲高度: 必须严格大于一个 MCU 行高。MCU 行高 = vert_sample*8: 420 为 16 行,
 * 422 为 8 行。低于这个值编码器凑不齐整行, 会一直等不到数据(表现为 JPEG speed err)。
 * 环满时硬件有背压(VBUS_TAR_EXCP 目标挂起位, 会摁住前级 IMC 的 dst 写), 环高本身只是
 * "最小可用"的下限。 */
#define APP_CAMERA_PHOTO_ONLINE_LINE_NUM_420    32u
#define APP_CAMERA_PHOTO_ONLINE_LINE_NUM_422    16u
#define APP_CAMERA_PHOTO_LBUF_EXTRA             1024u
/* 软解通路(JPEG 中转)的在线行缓冲高度, 与 small/legacy 通路分开取值。
 * 本段是纯放大(变焦已在第一段裁掉), 结构与 legacy 同构, 故 422 取与 legacy 相同的 16 行。
 * 420 必须 > 一个 MCU 行高(420 是 16 行), 16 行环是死锁点, 故取 32。 */
#define APP_CAMERA_OVERSIZE_ONLINE_LINE_NUM_420  32u
#define APP_CAMERA_OVERSIZE_ONLINE_LINE_NUM_422  16u
#define APP_CAMERA_PHOTO_VENC_HW_DEV        0
#define APP_CAMERA_PHOTO_THUMB_WIDTH        320u
#define APP_CAMERA_PHOTO_THUMB_HEIGHT       240u
#define APP_CAMERA_PHOTO_THUMB_BUF_SIZE     (32 * 1024u)
#define APP_CAMERA_PHOTO_APP1_BUF_SIZE      (32 * 1024u)
/* 大尺寸拍照(JPEG 中转): 第一段 sensor 中转图的编码质量, 写死高质量。
 * 它是第二段 6x 放大的输入源, 在输入端一旦有损就再也补不回来, 故不受
 * attr->quality 影响; 目标大图的质量由调用方通过 attr->quality 控制。 */
#define APP_CAMERA_PHOTO_MIN_FREE_AFTER_SRC (128 * 1024u)
#define APP_CAMERA_PHOTO_OVERSIZE_SENSOR_QUALITY 80u
/* 大图通路(legacy: 抓一帧整 YUV → replay 缩放 → 编码)的抓帧尺寸。
 * 无 PSRAM 时整帧 YUV 只给得起 QVGA(320x240x2 ≈ 151KB), 一律钳到 QVGA 再靠
 * replay/IMC 放大回目标尺寸; 有 PSRAM 则按 sensor 尺寸抓。 */
#define APP_CAMERA_PHOTO_QVGA_WIDTH         320u
#define APP_CAMERA_PHOTO_QVGA_HEIGHT        240u
#define APP_CAMERA_PHOTO_SRC_WIDTH          480u
#define APP_CAMERA_PHOTO_SRC_HEIGHT         360u

/*
 * 拍照内存受限方案(无 PSRAM)走三分支方案, 有 PSRAM 方案保持原逻辑。
 * 判定见 board_config.h CONFIG_CAMERA_PHOTO_MEM_LIMIT。
 */
#ifndef CONFIG_CAMERA_PHOTO_MEM_LIMIT
#define CONFIG_CAMERA_PHOTO_MEM_LIMIT   0
#endif
/* small 通路前端是摄像头直通(VPSS ONLINE + VENC INPUT_ONLINE), 分块输出会在池空时
 * 停住编码器, 反压前端 IMC 导致带宽报错, 故无论有无 PSRAM 都必须整帧输出。 */
#define APP_CAMERA_PHOTO_SMALL_WHOLE_FRAME     1


static int photo_temp_bufs_alloc(app_camera_handle_t ctx)
{
    if (!ctx) {
        return -1;
    }
    if (ctx->photo_thumb_buf && ctx->photo_app1_buf) {
        return 0;
    }
    ctx->photo_thumb_buf = malloc(APP_CAMERA_PHOTO_THUMB_BUF_SIZE);
    ctx->photo_app1_buf = malloc(APP_CAMERA_PHOTO_APP1_BUF_SIZE + 128);
    if (!ctx->photo_thumb_buf || !ctx->photo_app1_buf) {
        free(ctx->photo_thumb_buf);
        ctx->photo_thumb_buf = NULL;
        free(ctx->photo_app1_buf);
        ctx->photo_app1_buf = NULL;
        return -1;
    }
    ctx->photo_app1_len = 0;
    return 0;
}


#ifdef CONFIG_LVGL_UI_ENABLE
static int app_camera_photo_gpu_format(int format)
{
    return format == MPI_PIXEL_FMT_YUV420SP ? JLGPU_FORMAT_YUV420_BT601 : JLGPU_FORMAT_YUV422_BT601;
}

static void app_camera_photo_dump_frame(const char *path, const mpi_video_frame_info_t *frame)
{
    if (!path || !frame || !frame->y_addr || frame->y_len == 0) {
        return;
    }

    FILE *fp = fopen(path, "wb");
    if (!fp) {
        printf("open %s failed\n", path);
        return;
    }
    fwrite(frame->y_addr, 1, frame->y_len, fp);
    if (frame->c_addr && frame->c_len) {
        fwrite(frame->c_addr, 1, frame->c_len, fp);
    }
    fclose(fp);
    printf("dump %s w=%u h=%u fmt=%d y=%u c=%u\n", path, frame->width, frame->height,
           frame->format, frame->y_len, frame->c_len);
}


static void app_camera_photo_apply_effect(mpi_video_frame_info_t *frame, const app_camera_photo_attr_t *attr)
{
    int mode;
    const char *sticker_path = NULL;

    if (!frame || !frame->y_addr || !attr) {
        return;
    }

    mode = attr->effect;
    if (mode < 0) {
        return;
    }

    if (mode == JLGPU_FILTER_STICKER) {
        sticker_path = attr->sticker_path;
        if (!sticker_path || !sticker_path[0]) {
            sticker_path = "storage/res_nor_mode/C/lvgl/4b000013.zip";
        }
    }

#if 0
    app_camera_photo_dump_frame("storage/sd1/C/filter_before.yuv", frame);
#endif
#if CONFIG_LVGL_UI_ENABLE && LV_USE_DRAW_JLGPU_LIST
    int gpu_format = app_camera_photo_gpu_format(frame->format);
    jlgpu_filter_session_t *sess = jlgpu_filter_session_init(frame->width, frame->height, gpu_format, gpu_format);
    if (!sess) {
        printf("photo filter session init failed\n");
        return;
    }

    jlgpu_sticker_t sticker = {
        .x = 0,
        .y = 0,
        .dst_w = frame->width,
        .dst_h = frame->height,
        .path = sticker_path,
    };
    jlgpu_filter_session_process(sess, (const uint8_t *)frame->y_addr, (uint8_t *)frame->y_addr, (jlgpu_filter_mode_t)mode,
                                 mode == JLGPU_FILTER_STICKER ? &sticker : NULL);
#if 0
    app_camera_photo_dump_frame("storage/sd1/C/filter_after.yuv", frame);
#endif
    jlgpu_filter_session_uninit(sess);
#endif
}
#endif

static uint32_t photo_calc_frame_buf_size(uint16_t width, uint16_t height, int format)
{
    if (format == MPI_PIXEL_FMT_YUV420SP) {
        return (uint32_t)width * height * 3u / 2u + APP_CAMERA_PHOTO_LBUF_EXTRA;
    } else {
        return (uint32_t)width * height * 2u + APP_CAMERA_PHOTO_LBUF_EXTRA;
    }
}

static uint32_t photo_calc_online_buf_size_lines(uint16_t width, int format, uint32_t lines)
{
    if (format == MPI_PIXEL_FMT_YUV420SP) {
        return (uint32_t)width * lines * 3u / 2u;
    } else {
        return (uint32_t)width * lines * 2u;
    }
}

static uint32_t photo_calc_online_buf_size(uint16_t width, int format)
{
    return photo_calc_online_buf_size_lines(width, format,
                                            format == MPI_PIXEL_FMT_YUV420SP ?
                                            APP_CAMERA_PHOTO_ONLINE_LINE_NUM_420 :
                                            APP_CAMERA_PHOTO_ONLINE_LINE_NUM_422);
}

/* 720p JPEG 在默认质量下约 150~300KB, 超过 VGA 使用的 100KB 码流池;
 * 池太小会让编码器丢弃整帧。 */
static uint32_t photo_default_stream_buf_size(uint16_t width, uint16_t height)
{
    if ((uint32_t)width * height > 640u * 480u) {
        return APP_CAMERA_PHOTO_STREAM_BUF_SIZE_HD;
    }

    return APP_CAMERA_PHOTO_STREAM_BUF_SIZE;
}

/* 暂停显示通路: unbind VO → stop/destroy VO → disable VPSS display chn,
 * 释放 IMC SRC0 的 UB。
 * 返回 1=暂停成功(需 resume), 0=无显示可拆(安全, 无需 resume), -1=失败。 */
static int app_camera_photo_display_suspend(app_camera_handle_t ctx)
{
#if !TCFG_UI_ENABLE
    if (!app_camera_display_is_started(ctx)) {   // 即 !ctx->vpss_vo_enabled
        return 0;                                 // 无显示占用 UB, 整帧离线缓冲可直接用, 无需挂起/resume
    }
#endif
    mpi_chn_t vpss_ch = {.mod_id = MPI_MOD_ID_VPSS, .dev_id = ctx->vpss_grp, .chn_id = ctx->vpss_chn_display};
    mpi_chn_t vo_ch   = {.mod_id = MPI_MOD_ID_VO, .dev_id = 0, .chn_id = ctx->vo_chn};

#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
    /* 拆显示通路前先停 LVGL 刷屏: 编码窗口内任意一次 GPU top 联动渲染都会永久卡死 */
    {
        extern void lv_port_video_disp_suspend_frames(int on);

        lv_port_video_disp_suspend_frames(1);
    }
    disp_disable_update();
#endif

    // 先挂LVGL/退fb5控件(否则VO省不了225KB), 再停VO

#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
    extern void lvgl_video_exit_sync(void *handle);
    extern void lvgl_ui_task_suspend_resume(uint8_t state);
    lvgl_ui_task_suspend_resume(0);
    lv_video_disp_handle_t *v_hdl = lv_port_video_disp_get_instance_by_fb_index(5);   /* fb5 */
    if (v_hdl) {
        lvgl_video_exit_sync(v_hdl);
    }
#endif

    (void)mpi_sys_unbind(&vpss_ch, &vo_ch);
    (void)mpi_vo_stop_chn(ctx->vo_chn);
    (void)mpi_vo_destroy_chn(ctx->vo_chn);

    if (mpi_vpss_disable_chn(ctx->vpss_grp, ctx->vpss_chn_display) != MPI_SUCCESS) {
        printf("failed to disable display chn, UB may overflow\n");
#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
        extern void lvgl_ui_task_suspend_resume(uint8_t state);
        lvgl_ui_task_suspend_resume(1);   /* 失败抖底: 解挂LVGL防冻死 */
        {
            extern void lv_port_video_disp_suspend_frames(int on);

            lv_port_video_disp_suspend_frames(0);
        }
        disp_enable_update();
#endif
        return -1;
    }
    (void)mpi_vpss_disable_chn(ctx->vpss_grp, ctx->vpss_chn_display);
    return 1;
}

/* 供 photo 流程使用: 拉起拍照 VENC JPEG, 等待编码完成。
 * 落点由 app_camera_photo_set_output 决定(写文件或内存 sink), 两者都在 writer
 * 任务里完成后 post 完成信号量, 故统一等 wait_photo_done; jpeg_size 已由 sink 写好。 */
static mpi_ret_t app_camera_wait_photo_output(app_camera_handle_t ctx,
        const app_camera_photo_attr_t *attr)
{
    (void)attr;
    return mpi_venc_wait_photo_done(ctx->venc_chn_photo, APP_CAMERA_PHOTO_DONE_TIMEOUT_MS);
}

/* 用 display_attr 重建 VO chn, (重)开启 VPSS display chn, 并 bind */
static void photo_free_temp_before_resume(app_camera_handle_t ctx)
{
    if (ctx) {
        if (ctx->photo_thumb_buf) {
            free(ctx->photo_thumb_buf);
            ctx->photo_thumb_buf = NULL;
        }
        if (ctx->photo_app1_buf) {
            free(ctx->photo_app1_buf);
            ctx->photo_app1_buf = NULL;
        }
    }
}

static int app_camera_photo_display_resume(app_camera_handle_t ctx)
{
#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
    {
        extern void lv_port_video_disp_suspend_frames(int on);

        lv_port_video_disp_suspend_frames(0);
    }
#endif
    if (g_photo_stream_reserve != NULL) {
        free(g_photo_stream_reserve);
        g_photo_stream_reserve = NULL;
    }
#if !TCFG_UI_ENABLE
    if (!app_camera_display_is_started(ctx)) {
        return -1;   // 无显示可恢复
    }
#endif
    const app_camera_display_attr_t *da = &ctx->display_attr;
    mpi_vo_chn_attr_t vo_attr;

    if (mpi_vpss_enable_chn(ctx->vpss_grp, ctx->vpss_chn_display) != MPI_SUCCESS) {
        printf("failed to enable display chn\n");
        goto err_disp_enable;
    }

    memset(&vo_attr, 0, sizeof(vo_attr));
    vo_attr.fb_num        = da->fb_num;
    strncpy(vo_attr.fb_name, da->fb_name, sizeof(vo_attr.fb_name) - 1);
    vo_attr.fb_width      = da->width;
    vo_attr.fb_height     = da->height;
    vo_attr.window_width  = da->width;
    vo_attr.window_height = da->height;
    vo_attr.left          = da->left;
    vo_attr.top           = da->top;
    vo_attr.fb_format     = FB_COLOR_FORMAT_YUV420P;
    vo_attr.rotate        = da->rotate;
    vo_attr.mirror        = da->mirror;
    vo_attr.combine       = 1;

    if (mpi_vo_create_chn(ctx->vo_chn, &vo_attr) != MPI_SUCCESS) {
        (void)mpi_vo_find_free_chn(&ctx->vo_chn);
        if (mpi_vo_create_chn(ctx->vo_chn, &vo_attr) != MPI_SUCCESS) {
            printf("failed to create VO chn\n");
            goto err_disp_enable;
        }
    }
    (void)mpi_vo_start_chn(ctx->vo_chn);

    {
        mpi_chn_t vpss_ch = {.mod_id = MPI_MOD_ID_VPSS, .dev_id = ctx->vpss_grp, .chn_id = ctx->vpss_chn_display};
        mpi_chn_t vo_ch   = {.mod_id = MPI_MOD_ID_VO, .dev_id = 0, .chn_id = ctx->vo_chn};

        if (mpi_sys_bind(&vpss_ch, &vo_ch) != MPI_SUCCESS) {
            printf("failed to rebind display VPSS->VO\n");
            goto err_disp_enable;
        }
    }
    if (ctx->digital_zoom_enabled &&
        app_camera_set_digital_zoom(ctx, &ctx->digital_zoom_param) != APP_CAMERA_OK) {
        printf("failed to restore display crop\n");
        goto err_disp_enable;
    }

#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
    /* 恢复显示层: 先恢复LVGL任务(视频控件创建依赖rpc), 再重建fb5视频控件 */
    extern void lvgl_ui_task_suspend_resume(uint8_t state);
    extern void *lvgl_video_init(int32_t width, int32_t height, int32_t x, int32_t y, const char *fb_name);
    lvgl_ui_task_suspend_resume(1);
    void *new_v_hdl = lvgl_video_init(da->width, da->height, da->left, da->top, "fb5");
    printf("fb5 video overlay rebuilt for photo: %p\n", new_v_hdl);

    /* 显示通路重建完成后再恢复 LVGL 刷屏, 避免 flush 在显示未就绪时触发 GPU top 联动而永久超时 */
    disp_enable_update();
#endif
    return 0;

err_disp_enable:
#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
    extern void lvgl_ui_task_suspend_resume(uint8_t state);
    lvgl_ui_task_suspend_resume(1);   /* 兜底: 恢复失败也必须解挂LVGL, 防屏幕冻死 */
    disp_enable_update();
#endif
    return -1;
}

static app_camera_ret_t app_camera_encode_offline_photo(app_camera_handle_t ctx,
        const app_camera_photo_attr_t *attr,
        const mpi_video_frame_info_t *frame)
{
    mpi_venc_chn_attr_t venc_attr = {0};
    mpi_ret_t ret;

    ctx->venc_dev_photo = APP_CAMERA_PHOTO_VENC_HW_DEV;
    ret = mpi_venc_find_free_chn(&ctx->venc_chn_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free offline photo VENC channel\n");
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    venc_attr.hw_dev = ctx->venc_dev_photo;
    venc_attr.type = MPI_VENC_TYPE_JPEG;
    venc_attr.input_mode = MPI_VENC_INPUT_OFFLINE;
    venc_attr.quality = attr->quality ? attr->quality : APP_CAMERA_PHOTO_DEFAULT_QUALITY;
    venc_attr.in_width = frame->width;
    venc_attr.in_height = frame->height;
    venc_attr.in_format = frame->format;
    venc_attr.in_yuv_order = frame->yuv_order;
    venc_attr.stream_buf_size = attr->stream_buf_size ? attr->stream_buf_size :
                                photo_default_stream_buf_size(frame->width, frame->height);
    ret = mpi_venc_create_chn(ctx->venc_chn_photo, &venc_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to create offline photo VENC channel\n");
        return APP_CAMERA_ERR_IO;
    }

    ret = mpi_venc_start_chn(ctx->venc_chn_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to start offline photo VENC channel\n");
        goto err_destroy_venc;
    }

    ret = mpi_venc_send_frame(ctx->venc_chn_photo, frame);
    if (ret != MPI_SUCCESS) {
        printf("failed to send frame to offline photo VENC\n");
        goto err_stop_venc;
    }

    ret = app_camera_wait_photo_output(ctx, attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to get offline encoded photo\n");
        goto err_stop_venc;
    }

    mpi_venc_stop_chn(ctx->venc_chn_photo);
    mpi_venc_destroy_chn(ctx->venc_chn_photo);
    return APP_CAMERA_OK;

err_stop_venc:
    mpi_venc_stop_chn(ctx->venc_chn_photo);
err_destroy_venc:
    mpi_venc_destroy_chn(ctx->venc_chn_photo);
    return APP_CAMERA_ERR_IO;
}

static void app_camera_photo_file_created(void *fp, void *priv)
{
    app_camera_handle_t ctx = (app_camera_handle_t)priv;
    if (ctx->last_photo_file) {
        fget_name((FILE *)fp, (u8 *)ctx->last_photo_file, 128);
    }
    if (ctx->file_done_cb) {
        ctx->file_done_cb((FILE *)fp, ctx->file_dir_path, ctx->file_done_priv);
    }
}

/* 照片落点: jpeg_buf 非空 → 内存 sink(photo_mem), 否则写文件(photo_path)。
 * 两者都走 photo_mode=1 的同一条分块交付通路(lib/video 的 photo writer 任务),
 * 内存 sink 只是把 fwrite 换成 memcpy。因此落点是内存并不妨碍分块:
 * whole_frame_flag=0 时码流池只需装下一个分块, 不再要求装下整张 JPEG。 */
static void app_camera_photo_set_output(mpi_venc_chn_attr_t *venc_attr,
                                        app_camera_handle_t ctx, const app_camera_photo_attr_t *attr)
{
    venc_attr->photo_mode = 1;
    venc_attr->photo_path = attr->jpeg_buf ? NULL : attr->path;
    venc_attr->photo_mem = attr->jpeg_buf;
    venc_attr->photo_mem_size = attr->jpeg_buf_size;
    venc_attr->photo_mem_len = attr->jpeg_size;
    /* 内存 sink 时 writer 不开文件, 回调自然不会触发 */
    venc_attr->photo_file_cb = app_camera_photo_file_created;
    venc_attr->photo_file_cb_priv = ctx;
}

/* ---------------- 成片水印 ----------------
 * 拍照水印是"拍一次叠一次": 每次拍照现渲染一张 bitmap, 绑到本次编码通道上, 拆链时释放。
 * 与录像 OSD 的区别是不跑 1Hz 刷新定时器(no_refresh), 时间戳就停在按下快门那一刻。 */
static uint8_t app_camera_photo_osd_want(app_camera_handle_t ctx,
        const app_camera_photo_attr_t *attr,
        uint16_t width, uint16_t height)
{
    uint16_t osd_w;
    uint16_t osd_h;

    if (!attr->osd_enable || attr->osd.text == NULL || attr->osd.text[0] == '\0') {
        return 0;
    }

    ctx->photo_osd.no_refresh = 1;
    if (app_camera_osd_set_text(&ctx->photo_osd, &attr->osd) != APP_CAMERA_OK ||
        app_camera_osd_text_size(&ctx->photo_osd, &osd_w, &osd_h) != APP_CAMERA_OK) {
        printf("photo osd text invalid: %s\n", attr->osd.text);
        return 0;
    }
    /* OSD 必须完整落在输出幅面内, 否则 mpi_vpss_check_osd_attr 会拒; 提前挡掉,
     * 免得把一次正常的拍照整体拉失败。 */
    if ((uint32_t)attr->osd.x + osd_w > width ||
        (uint32_t)attr->osd.y + osd_h > height) {
        printf("photo osd out of range: (%u,%u) osd=%ux%u out=%ux%u\n",
               attr->osd.x, attr->osd.y, osd_w, osd_h, width, height);
        return 0;
    }
    return 1;
}

/* 主图的 OSD 坐标/字号是按成片分辨率给的(24M 下是 9 倍字号), 直接套到 320x240 缩略图上
 * 必然越界。这里把配置换算到缩略图坐标系:
 *   - 左边距/底边距按缩略图与原图的尺寸比例映射;
 *   - 字号按高度比例换算(半倍为步进), 放不下再往下退到 0.5x;
 *   - 坐标再按硬件要求对齐(x 16 像素、y 4 行)。
 * 放得下返回 1 并写 *dst, 放不下返回 0(主图水印不受影响, 只是缩略图不叠)。 */
static uint8_t app_camera_photo_osd_fit_thumb(const app_camera_osd_attr_t *src,
        uint16_t main_w, uint16_t main_h,
        uint16_t thumb_w, uint16_t thumb_h,
        app_camera_osd_attr_t *dst)
{
    app_camera_text_osd_t probe = {0};
    app_camera_osd_attr_t osd;
    uint16_t main_osd_w;
    uint16_t main_osd_h;
    uint16_t osd_w;
    uint16_t osd_h;
    uint32_t margin_b_main;
    uint32_t desired;
    uint32_t u;
    uint8_t max_scale;

    if (src == NULL || dst == NULL || src->text == NULL || src->text[0] == '\0' ||
        main_w == 0 || main_h == 0 || thumb_w == 0 || thumb_h == 0) {
        return 0;
    }

    osd = *src;
    if (app_camera_osd_set_text(&probe, &osd) != APP_CAMERA_OK ||
        app_camera_osd_text_size(&probe, &main_osd_w, &main_osd_h) != APP_CAMERA_OK) {
        return 0;
    }
    (void)main_osd_w;
    margin_b_main = ((uint32_t)src->y + main_osd_h < main_h) ?
                    (uint32_t)main_h - src->y - main_osd_h : 0;

    /* 目标字号按高度比例换算, 以半倍为步进(24M 的 9 倍 → 缩略图上正好 0.5 倍),
     * 从目标值往下试到 0.5x。 */
    max_scale = src->scale ? src->scale : 1u;
    desired = ((uint32_t)max_scale * 2u * thumb_h) / main_h;
    if (desired < 1u) {
        desired = 1u;
    }
    if (desired > (uint32_t)max_scale * 2u) {
        desired = (uint32_t)max_scale * 2u;
    }

    /* 缩略图很窄, 2bit(4 色)足够, 不需要主图大字号的 1bit 模式 */
    osd.one_bit = 0;
    for (u = desired; u >= 1u; u--) {
        uint32_t x;
        uint32_t y;
        uint32_t margin_b;

        /* 只支持整数倍和 0.5x; 1.5x/2.5x 这类奇数半倍跳过, 落到下一个整数倍 */
        if (u > 1u && (u & 1u)) {
            continue;
        }
        osd.scale = (u == 1u) ? 1u : (uint8_t)(u / 2u);
        osd.scale_half = (u == 1u) ? 1u : 0u;
        if (app_camera_osd_set_text(&probe, &osd) != APP_CAMERA_OK ||
            app_camera_osd_text_size(&probe, &osd_w, &osd_h) != APP_CAMERA_OK) {
            continue;
        }
        if (osd_w > thumb_w || osd_h > thumb_h) {
            continue;
        }
        x = (uint32_t)src->x * thumb_w / main_w;
        x &= ~15u;
        if (x + osd_w > thumb_w) {
            x = (thumb_w - osd_w) & ~15u;
        }
        margin_b = margin_b_main * thumb_h / main_h;
        y = ((uint32_t)margin_b + osd_h < thumb_h) ?
            ((uint32_t)thumb_h - osd_h - margin_b) & ~3u : 0;
        if (x + osd_w > thumb_w || y + osd_h > thumb_h) {
            continue;
        }
        osd.x = (uint16_t)x;
        osd.y = (uint16_t)y;
        *dst = osd;
        return 1;
    }
    return 0;
}

/* 绑 VENC 前调用: 把水印渲染并挂到本通道上。失败只告警, 不阻断拍照(水印是附加物)。 */
static void app_camera_photo_osd_apply(app_camera_handle_t ctx,
                                       mpi_vpss_grp_t grp,
                                       mpi_vpss_chn_t chn)
{
    app_camera_ret_t ret;

    /* 文本已在 app_camera_photo_osd_want 里设好 */
    ret = app_camera_osd_enable(ctx, grp, &ctx->photo_osd, chn, 1);
    if (ret != APP_CAMERA_OK) {
        /* enable 失败可能留下半套 bitmap, 统一走 disable 清干净 */
        (void)app_camera_osd_disable(ctx, grp, &ctx->photo_osd, chn);
        printf("photo osd apply failed: %d (keep photo running)\n", ret);
    }
}

/* 拆链时调用: 先关 OSD 再 destroy 通道(imc dst 随通道释放)。未启用时是空操作。 */
static void app_camera_photo_osd_disable(app_camera_handle_t ctx,
        mpi_vpss_grp_t grp, mpi_vpss_chn_t chn)
{
    /* 通道还没建成时(如 begin 早期失败) group 可能无效, disable 要先判存在 */
    if (ctx->photo_osd.enable) {
        (void)app_camera_osd_disable(ctx, grp, &ctx->photo_osd, chn);
    }
}

/* 建拍照通道。水印必须落在 IMC DST0(BR33 只有 DST0 带 OSD), 而 IMC dst 要到 enable
 * 阶段才真正分配, 所以 DST0 被占(如网络取流通道 AUTO 抢到 DST0)只会在 enable 时暴露。
 * 此时丢掉水印、改默认 dst 重建通道再 enable 一次: 水印是附加物, 不能因此把整次拍照
 * 拉失败。返回时 *osd 为 0 表示本次已放弃水印, 调用方不要再 apply。 */
static mpi_ret_t app_camera_photo_enable_chn(mpi_vpss_grp_t grp, mpi_vpss_chn_t chn,
        const mpi_vpss_chn_attr_t *chn_attr, uint8_t *osd)
{
    mpi_vpss_chn_attr_t fallback;
    mpi_ret_t ret = mpi_vpss_enable_chn(grp, chn);

    if (ret == MPI_SUCCESS || !*osd) {
        return ret;
    }

    printf("photo osd: enable chn with IMC DST0 failed(%d), retry without osd\n", ret);
    *osd = 0;
    /* 此时 OSD 尚未 apply(apply 排在 enable 成功之后), 只需重建通道 */

    /* enable 失败时库内已回收 runtime 资源; 若仍处于 started/资源态, destroy 会 BUSY,
     * 那就保持原状按失败返回, 交给调用方的错误阶梯处理, 不冒险二次操作。 */
    if (mpi_vpss_destroy_chn(grp, chn) != MPI_SUCCESS) {
        return ret;
    }
    fallback = *chn_attr;
    fallback.hw_id = MPI_VPSS_HW_AUTO;
    if (mpi_vpss_create_chn(grp, chn, &fallback) != MPI_SUCCESS) {
        return ret;
    }
    return mpi_vpss_enable_chn(grp, chn);
}

/* 用 replay group 编一帧: VPSS channel(IMC缩放) + VENC + bind + send + wait。
 * 落点可为文件(attr->path)或内存(jpeg_buf, 供 AI 视觉等直接取流)。 */
static app_camera_ret_t app_camera_replay_encode_once(app_camera_handle_t ctx,
        const mpi_video_frame_info_t *frame,
        uint16_t out_width, uint16_t out_height,
        uint8_t thumbnail_create,
        uint8_t *head_app1, uint32_t head_app1_len,
        const app_camera_photo_attr_t *attr,
        uint8_t *jpeg_buf, uint32_t jpeg_buf_size, uint32_t *jpeg_size)
{
    mpi_ret_t ret;
    app_camera_ret_t app_ret = APP_CAMERA_ERR_IO;
    mpi_vpss_chn_attr_t chn_attr = {0};
    mpi_venc_chn_attr_t venc_attr = {0};
    app_camera_photo_attr_t out_attr;
    mpi_chn_t vpss_chn_src;
    mpi_chn_t venc_chn_dst;

    ret = mpi_vpss_find_free_chn(ctx->vpss_grp_photo, &ctx->vpss_chn_photo_large);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VPSS photo channel\n");
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    chn_attr.width = out_width;
    chn_attr.height = out_height;
    if (out_width > 1280u) {
        chn_attr.format = MPI_PIXEL_FMT_YUV422_PACKED;
        chn_attr.yuv_order = APP_CAMERA_PHOTO_YUV_ORDER;
    } else {
        chn_attr.format = frame->format;
        chn_attr.yuv_order = frame->yuv_order;
    }
    chn_attr.mirror = 0;
    chn_attr.output_mode = MPI_VPSS_OUTPUT_ONLINE;
    chn_attr.buf_size = photo_calc_online_buf_size(out_width, chn_attr.format);
    /* 缩略图那次编码按 320x240 重新换算水印坐标(主图坐标直接套会越界);
     * 内存取流(jpeg_buf)不叠水印。 */
    uint8_t osd = 0;

    if (thumbnail_create) {
        app_camera_photo_attr_t thumb_attr = *attr;

        if (app_camera_photo_osd_fit_thumb(&attr->osd, attr->width, attr->height,
                                           out_width, out_height, &thumb_attr.osd)) {
            osd = app_camera_photo_osd_want(ctx, &thumb_attr, out_width, out_height);
        }
    } else if (jpeg_buf == NULL) {
        osd = app_camera_photo_osd_want(ctx, attr, out_width, out_height);
    }
#if defined CONFIG_CPU_BR33
    chn_attr.hw_id = osd ? MPI_VPSS_HW_IMC_DST0 : MPI_VPSS_HW_AUTO;
#endif
    {
        u32 pre_free = (u32)memory_get_size(P_MEMORY_UNUSED);
        u32 pre_need = chn_attr.buf_size +
                       (attr->stream_buf_size ? attr->stream_buf_size : APP_CAMERA_PHOTO_STREAM_BUF_SIZE) +
                       16u * 1024u;

        if (pre_free < pre_need) {
            printf("photo encode: not enough mem, %ux%u free=%u need=%u\n",
                   out_width, out_height, pre_free, pre_need);
            return APP_CAMERA_ERR_NOMEM;
        }
    }
    ret = mpi_vpss_create_chn(ctx->vpss_grp_photo, ctx->vpss_chn_photo_large, &chn_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to create VPSS photo channel\n");
        return APP_CAMERA_ERR_IO;
    }

    ret = app_camera_photo_enable_chn(ctx->vpss_grp_photo, ctx->vpss_chn_photo_large,
                                      &chn_attr, &osd);
    if (ret != MPI_SUCCESS) {
        printf("failed to enable VPSS photo channel\n");
        /* 不能直接跳 err_destroy_vpss_chn: 那里不拆 OSD, 会漏 bitmap 且 photo_osd.enable
         * 停在 1, 之后每次 set_text 都 BUSY, 水印永久失效。走 disable 分支(通道已建未启动,
         * disable_chn 安全)顺带把 OSD 清干净。 */
        goto err_disable_vpss_chn;
    }
    /* 通道起来后再挂水印: enable 阶段才分配 IMC dst, 此时才知道 DST0 是否可用 */
    if (osd) {
        app_camera_photo_osd_apply(ctx, ctx->vpss_grp_photo, ctx->vpss_chn_photo_large);
    }

    ctx->venc_dev_photo = APP_CAMERA_PHOTO_VENC_HW_DEV;
    ret = mpi_venc_find_free_chn(&ctx->venc_chn_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VENC photo channel\n");
        goto err_disable_vpss_chn;
    }

    venc_attr.hw_dev = ctx->venc_dev_photo;
    venc_attr.type = MPI_VENC_TYPE_JPEG;
    venc_attr.input_mode = MPI_VENC_INPUT_ONLINE;
    venc_attr.quality = attr->quality ? attr->quality : APP_CAMERA_PHOTO_DEFAULT_QUALITY;
    venc_attr.in_width = out_width;
    venc_attr.in_height = out_height;
    venc_attr.in_format = chn_attr.format;
    venc_attr.in_yuv_order = chn_attr.yuv_order;
    venc_attr.stream_buf_size = attr->stream_buf_size ? attr->stream_buf_size :
                                photo_default_stream_buf_size(out_width, out_height);
    /* 落点用本次调用的 jpeg_buf 参数(可能不同于 attr->jpeg_buf, 如缩略图) */
    out_attr = *attr;
    out_attr.jpeg_buf = jpeg_buf;
    out_attr.jpeg_buf_size = jpeg_buf_size;
    out_attr.jpeg_size = jpeg_size;
    app_camera_photo_set_output(&venc_attr, ctx, &out_attr);
    venc_attr.whole_frame_flag = 0;
    venc_attr.thumbnail_create = thumbnail_create;
    venc_attr.head_app1 = head_app1;
    venc_attr.head_app1_len = head_app1_len;
    if (out_width > 1280u) {
        printf("photo main chain: buf=%u free=%u\n", chn_attr.buf_size,
               (u32)memory_get_size(P_MEMORY_UNUSED));
        if (g_photo_stream_reserve != NULL) {
            free(g_photo_stream_reserve);
            g_photo_stream_reserve = NULL;
            printf("photo stream reserve released, free=%u\n",
                   (u32)memory_get_size(P_MEMORY_UNUSED));
        }
    }
    ret = mpi_venc_create_chn(ctx->venc_chn_photo, &venc_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to create VENC photo channel\n");
        goto err_disable_vpss_chn;
    }

    ret = mpi_venc_start_chn(ctx->venc_chn_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to start VENC photo channel\n");
        goto err_destroy_venc_chn;
    }

    vpss_chn_src.mod_id = MPI_MOD_ID_VPSS;
    vpss_chn_src.dev_id = ctx->vpss_grp_photo;
    vpss_chn_src.chn_id = ctx->vpss_chn_photo_large;
    venc_chn_dst.mod_id = MPI_MOD_ID_VENC;
    venc_chn_dst.dev_id = ctx->venc_dev_photo;
    venc_chn_dst.chn_id = ctx->venc_chn_photo;

    ret = mpi_sys_bind(&vpss_chn_src, &venc_chn_dst);
    if (ret != MPI_SUCCESS) {
        printf("failed to bind VPSS and VENC photo channel\n");
        goto err_stop_venc_chn;
    }

    ret = mpi_vpss_send_frame(ctx->vpss_grp_photo, frame, APP_CAMERA_PHOTO_TIMEOUT_MS);
    if (ret != MPI_SUCCESS) {
        printf("failed to send frame to VPSS group\n");
        goto err_unbind_vpss_venc;
    }

    ret = mpi_venc_wait_photo_done(ctx->venc_chn_photo, APP_CAMERA_PHOTO_DONE_TIMEOUT_MS);
    if (ret != MPI_SUCCESS) {
        printf("failed to wait VENC photo done\n");
        goto err_unbind_vpss_venc;
    }

    app_ret = APP_CAMERA_OK;

    mpi_sys_unbind(&vpss_chn_src, &venc_chn_dst);
    mpi_venc_stop_chn(ctx->venc_chn_photo);
    mpi_venc_destroy_chn(ctx->venc_chn_photo);
    app_camera_photo_osd_disable(ctx, ctx->vpss_grp_photo, ctx->vpss_chn_photo_large);
    mpi_vpss_disable_chn(ctx->vpss_grp_photo, ctx->vpss_chn_photo_large);
    mpi_vpss_destroy_chn(ctx->vpss_grp_photo, ctx->vpss_chn_photo_large);
    return app_ret;

err_unbind_vpss_venc:
    mpi_sys_unbind(&vpss_chn_src, &venc_chn_dst);
err_stop_venc_chn:
    mpi_venc_stop_chn(ctx->venc_chn_photo);
err_destroy_venc_chn:
    mpi_venc_destroy_chn(ctx->venc_chn_photo);
err_disable_vpss_chn:
    app_camera_photo_osd_disable(ctx, ctx->vpss_grp_photo, ctx->vpss_chn_photo_large);
    mpi_vpss_disable_chn(ctx->vpss_grp_photo, ctx->vpss_chn_photo_large);
err_destroy_vpss_chn:
    mpi_vpss_destroy_chn(ctx->vpss_grp_photo, ctx->vpss_chn_photo_large);
    return APP_CAMERA_ERR_IO;
}

/* apply_zoom: 是否在本通路应用数字变焦裁剪。软解通路的第一段要的是完整 sensor 帧
 * (变焦统一留到第二段 oversize 链的 IMC 上裁), 故那里传 0, 否则会裁两次。 */
static app_camera_ret_t app_camera_take_small_photo(app_camera_handle_t ctx,
        const app_camera_photo_attr_t *attr, uint8_t apply_zoom)
{
    mpi_ret_t ret;
    app_camera_ret_t app_ret;
    mpi_vpss_chn_attr_t chn_attr = {0};
    mpi_venc_chn_attr_t venc_attr = {0};
    mpi_chn_t vpss_chn_src;
    mpi_chn_t venc_chn_dst;

    ret = mpi_vpss_find_free_chn(ctx->vpss_grp, &ctx->vpss_chn_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VPSS photo channel\n");
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    uint8_t osd = app_camera_photo_osd_want(ctx, attr, attr->width, attr->height);

    chn_attr.width = attr->width;
    chn_attr.height = attr->height;
    chn_attr.format = attr->yuv420 ? MPI_PIXEL_FMT_YUV420SP : APP_CAMERA_PHOTO_FORMAT;
    chn_attr.yuv_order = APP_CAMERA_PHOTO_YUV_ORDER;
    chn_attr.mirror = 0;
    chn_attr.output_mode = MPI_VPSS_OUTPUT_ONLINE;
    chn_attr.buf_size = photo_calc_online_buf_size(attr->width, chn_attr.format);
#if defined CONFIG_CPU_BR33
    /* BR33 只有 IMC DST0 带 OSD; 未启用水印时让硬件自动选 dst */
    chn_attr.hw_id = osd ? MPI_VPSS_HW_IMC_DST0 : MPI_VPSS_HW_AUTO;
#endif
    ret = mpi_vpss_create_chn(ctx->vpss_grp, ctx->vpss_chn_photo, &chn_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to set VPSS photo channel attributes\n");
        return APP_CAMERA_ERR_IO;
    }

    ret = app_camera_photo_enable_chn(ctx->vpss_grp, ctx->vpss_chn_photo, &chn_attr, &osd);
    if (ret != MPI_SUCCESS) {
        printf("failed to enable VPSS photo channel\n");
        /* 与 replay 通路同理: 走 disable 分支才能把已挂上的 OSD 一并拆掉 */
        goto err_disable_vpss_chn;
    }
    if (osd) {
        app_camera_photo_osd_apply(ctx, ctx->vpss_grp, ctx->vpss_chn_photo);
    }

    if (apply_zoom && ctx->digital_zoom_enabled) {
        mpi_vpss_crop_param_t crop_param = {0};
        crop_param.x_start = ctx->digital_zoom_param.x_start;
        crop_param.y_start = ctx->digital_zoom_param.y_start;
        crop_param.crop_w  = ctx->digital_zoom_param.crop_w;
        crop_param.crop_h  = ctx->digital_zoom_param.crop_h;
        ret = mpi_vpss_chn_set_crop(ctx->vpss_grp,
                                    ctx->vpss_chn_photo,
                                    &crop_param);
        if (ret != MPI_SUCCESS) {
            printf("failed to apply digital zoom to small photo: %d\n", ret);
            goto err_disable_vpss_chn;
        }
    }

    ctx->venc_dev_photo = APP_CAMERA_PHOTO_VENC_HW_DEV;
    ret = mpi_venc_find_free_chn(&ctx->venc_chn_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VENC photo channel\n");
        goto err_disable_vpss_chn;
    }

    venc_attr.hw_dev = ctx->venc_dev_photo;
    venc_attr.type = MPI_VENC_TYPE_JPEG;
    venc_attr.input_mode = MPI_VENC_INPUT_ONLINE;
    venc_attr.quality = attr->quality ? attr->quality : APP_CAMERA_PHOTO_DEFAULT_QUALITY;
    venc_attr.in_width = attr->width;
    venc_attr.in_height = attr->height;
    venc_attr.in_format = chn_attr.format;
    venc_attr.in_yuv_order = chn_attr.yuv_order;
    venc_attr.stream_buf_size = attr->stream_buf_size ? attr->stream_buf_size :
                                photo_default_stream_buf_size(attr->width, attr->height);
    app_camera_photo_set_output(&venc_attr, ctx, attr);
    venc_attr.whole_frame_flag = APP_CAMERA_PHOTO_SMALL_WHOLE_FRAME;
    ret = mpi_venc_create_chn(ctx->venc_chn_photo, &venc_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to create VENC photo channel\n");
        goto err_disable_vpss_chn;
    }

    ret = mpi_venc_start_chn(ctx->venc_chn_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to start VENC photo channel\n");
        goto err_destroy_venc_chn;
    }

    vpss_chn_src.mod_id = MPI_MOD_ID_VPSS;
    vpss_chn_src.dev_id = ctx->vpss_grp;
    vpss_chn_src.chn_id = ctx->vpss_chn_photo;
    venc_chn_dst.mod_id = MPI_MOD_ID_VENC;
    venc_chn_dst.dev_id = ctx->venc_dev_photo;
    venc_chn_dst.chn_id = ctx->venc_chn_photo;

    ret = mpi_sys_bind(&vpss_chn_src, &venc_chn_dst);
    if (ret != MPI_SUCCESS) {
        printf("failed to bind VPSS and VENC photo channel\n");
        goto err_stop_venc_chn;
    }

    ret = app_camera_wait_photo_output(ctx, attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to wait VENC photo done\n");
        goto err_unbind_vpss_venc;
    }

    app_ret = APP_CAMERA_OK;

    mpi_sys_unbind(&vpss_chn_src, &venc_chn_dst);
    mpi_venc_stop_chn(ctx->venc_chn_photo);
    mpi_venc_destroy_chn(ctx->venc_chn_photo);
    app_camera_photo_osd_disable(ctx, ctx->vpss_grp, ctx->vpss_chn_photo);
    mpi_vpss_disable_chn(ctx->vpss_grp, ctx->vpss_chn_photo);
    mpi_vpss_destroy_chn(ctx->vpss_grp, ctx->vpss_chn_photo);
    return app_ret;

err_unbind_vpss_venc:
    mpi_sys_unbind(&vpss_chn_src, &venc_chn_dst);
err_stop_venc_chn:
    mpi_venc_stop_chn(ctx->venc_chn_photo);
err_destroy_venc_chn:
    mpi_venc_destroy_chn(ctx->venc_chn_photo);
err_disable_vpss_chn:
    app_camera_photo_osd_disable(ctx, ctx->vpss_grp, ctx->vpss_chn_photo);
    mpi_vpss_disable_chn(ctx->vpss_grp, ctx->vpss_chn_photo);
err_destroy_vpss_chn:
    mpi_vpss_destroy_chn(ctx->vpss_grp, ctx->vpss_chn_photo);
    return APP_CAMERA_ERR_IO;
}

/* 受限内存大尺寸拍照(编 sensor JPEG + 软解逐 16 行放大): 默认弱实现(失败)。
 * watch 层(jpeg_soft_pipeline.c)提供强实现, 链接时覆盖。 */
__attribute__((weak)) int app_camera_oversize_soft_photo(app_camera_handle_t ctx,
        const app_camera_photo_attr_t *attr, uint16_t dst_w, uint16_t dst_h)
{
    (void)ctx;
    (void)attr;
    (void)dst_w;
    (void)dst_h;
    return -1;
}

static app_camera_ret_t app_camera_take_large_photo(app_camera_handle_t ctx,
        const app_camera_photo_attr_t *attr)
{
    mpi_ret_t ret;
    app_camera_ret_t app_ret;
    mpi_vpss_grp_attr_t src_grp_attr = {0};
    mpi_vpss_chn_attr_t src_chn_attr = {0};
    mpi_vpss_grp_attr_t photo_grp_attr = {0};
    mpi_video_frame_info_t frame = {0};
    int display_stopped = 0;
    u8 *src_buf_raw = NULL;
    u8 *src_buf = NULL;
#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
    int jlgpu_locked = 0;
#endif

#if CONFIG_CAMERA_PHOTO_MEM_LIMIT
    /* 受限内存: 走"编 sensor JPEG + 软解逐 16 行放大"中转, 替代 QVGA 抓帧
     * (放大源从 320x240 提升到 sensor 全分辨率)。
     * 软解由 watch 层提供强实现; 未提供/失败则回退旧路径。
     * 取帧/编码需先停显示释放 IMC SRC0 的 UB (与旧大图路径一致, 否则取帧即 IMC dst error)。
     * 能走到这里(can_small==0)且 effect==0 的一律走本通路: 尺寸越界、带缩略图、jpeg_buf
     * 取流(AI) 都适用 —— 第二段落点既可为文件也可为内存 sink, 由软解循环驱动。
     * 唯一排除 effect != 0: 软解第二段是 16 行流式喂 replay, 插不进 GPU 效果/贴纸。
     * 缩略图不受此限: 它由 oversize_begin 在建链前单独编好, 再作为 APP1 段注入第二段主图头部。 */
    if (attr->effect == 0) {
        int ds = app_camera_photo_display_suspend(ctx);
        if (ds < 0) {
            printf("oversize: display suspend failed\n");
        } else {
            int r = app_camera_oversize_soft_photo(ctx, attr, attr->width, attr->height);
            if (ds > 0) {
                app_camera_photo_display_resume(ctx);
            }
            if (r == 0) {
                return APP_CAMERA_OK;
            }
            printf("oversize soft photo failed, fallback to legacy large\n");
        }
    }
#endif

    ret = mpi_vpss_get_grp_attr(ctx->vpss_grp, &src_grp_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to get VPSS source group attributes\n");
        return APP_CAMERA_ERR_IO;
    }

    // 取帧需整帧离线缓冲(615KB), 先停显示否则取帧即P_MEM死机

    display_stopped = app_camera_photo_display_suspend(ctx);
    if (display_stopped < 0) {
        printf("failed to suspend display before large photo capture\n");
        return APP_CAMERA_ERR_IO;
    }
    if (display_stopped) {
        printf("display suspended before large photo, IMC SRC0 UB released\n");
    }
    if ((u32)attr->width * attr->height > 1280u * 720u && g_photo_stream_reserve == NULL) {
        g_photo_stream_reserve = malloc(APP_CAMERA_PHOTO_STREAM_RESERVE);
    }

    ret = mpi_vpss_find_free_chn(ctx->vpss_grp, &ctx->vpss_chn_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to find source photo channel\n");
        app_camera_photo_display_resume(ctx);  /* 入口已挂起显示, 失败必须恢复 */
        return APP_CAMERA_ERR_NOT_FOUND;
    }

#if CONFIG_CAMERA_PHOTO_MEM_LIMIT
    /* 无 PSRAM: 整帧 YUV 只给得起 QVGA, 一律先缩到 QVGA 抓整帧, 再靠
     * replay/IMC 放大回目标尺寸(attr->width/height)。 */
    src_chn_attr.width = APP_CAMERA_PHOTO_SRC_WIDTH;
    src_chn_attr.height = APP_CAMERA_PHOTO_SRC_HEIGHT;
#else
    /* 有 PSRAM: 按 sensor 尺寸抓整帧, replay 缩放到目标 */
    src_chn_attr.width = src_grp_attr.src_width;
    src_chn_attr.height = src_grp_attr.src_height;
#endif
#if CONFIG_CAMERA_PHOTO_MEM_LIMIT
    src_chn_attr.format = MPI_PIXEL_FMT_YUV420SP;
#else
    src_chn_attr.format = attr->yuv420 ? MPI_PIXEL_FMT_YUV420SP : APP_CAMERA_PHOTO_FORMAT;
#endif
    src_chn_attr.yuv_order = APP_CAMERA_PHOTO_YUV_ORDER;
    src_chn_attr.mirror = 0;
    src_chn_attr.output_mode = MPI_VPSS_OUTPUT_OFFLINE;
    src_chn_attr.buf_size = photo_calc_frame_buf_size(src_chn_attr.width,
                            src_chn_attr.height,
                            src_chn_attr.format);
    src_buf_raw = malloc(src_chn_attr.buf_size + 32u);
    if (src_buf_raw) {
        src_buf = (u8 *)(((u32)src_buf_raw + 31u) & ~31u);
        DcuFlushRegion((u32 *)src_buf, src_chn_attr.buf_size);
        src_chn_attr.buf_addr = src_buf;
    } else {
        printf("photo src buf alloc failed: %u, fallback\n", src_chn_attr.buf_size);
        src_chn_attr.buf_addr = NULL;
    }
    ret = mpi_vpss_create_chn(ctx->vpss_grp, ctx->vpss_chn_photo, &src_chn_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to set source photo channel attributes\n");
        if (src_buf_raw) {
            free(src_buf_raw);
            src_buf_raw = NULL;
        }
        app_camera_photo_display_resume(ctx);  /* 入口已挂起显示, 失败必须恢复 */
        return APP_CAMERA_ERR_IO;
    }

    ret = mpi_vpss_enable_chn(ctx->vpss_grp, ctx->vpss_chn_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to enable source photo channel\n");
        goto err_destroy_src_chn;
    }

    /* Crop the transient offline photo frame before GPU effects; replay only resizes. */
    if (!attr->jpeg_buf && ctx->digital_zoom_enabled) {
        mpi_vpss_crop_param_t crop_param = {0};
        crop_param.x_start = ctx->digital_zoom_param.x_start;
        crop_param.y_start = ctx->digital_zoom_param.y_start;
        crop_param.crop_w  = ctx->digital_zoom_param.crop_w;
        crop_param.crop_h  = ctx->digital_zoom_param.crop_h;
        ret = mpi_vpss_chn_set_crop(ctx->vpss_grp,
                                    ctx->vpss_chn_photo,
                                    &crop_param);
        if (ret != MPI_SUCCESS) {
            printf("failed to apply digital zoom before photo effect: %d\n", ret);
            goto err_disable_src_chn;
        }
    }
    ret = mpi_vpss_get_chn_frame(ctx->vpss_grp,
                                 ctx->vpss_chn_photo,
                                 &frame,
                                 APP_CAMERA_PHOTO_TIMEOUT_MS);
    if (ret != MPI_SUCCESS) {
        printf("failed to get source photo frame\n");
        goto err_disable_src_chn;
    }
    printf("got source photo frame, width=%u, height=%u, format=%d , yaddr=0x%p ysize=%u\n",
           frame.width, frame.height, frame.format, (void *)frame.y_addr, frame.y_len);
    DcuFlushinvRegion((u32 *)frame.y_addr, frame.y_len);
#ifdef CONFIG_LVGL_UI_ENABLE
    app_camera_photo_apply_effect(&frame, attr);
#endif

    ret = mpi_vpss_disable_chn(ctx->vpss_grp, ctx->vpss_chn_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to disable source photo channel\n");
        goto err_release_disable_src_frame;
    }

    /* 显示已在 take_large_photo 入口暂停(display_stopped==1), 此处不再二次挂起 */

#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
    /* 编码期间持有 JLGPU 互斥锁: LVGL C3 加载/重初始化会被阻塞,
     * 避免在 VENC 使用 EVA_JPG0 时被 lv_c3_hw_check_and_reinit() 复位打断 */
    lv_jlgpu_mutex_pend();
    jlgpu_locked = 1;
#endif

    ret = mpi_vpss_find_free_grp(&ctx->vpss_grp_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VPSS photo group\n");
        goto err_release_src_frame;
    }

    photo_grp_attr.src_width = frame.width;
    photo_grp_attr.src_height = frame.height;
    photo_grp_attr.src_format = MPI_VPSS_SRC_FMT_YUV;
    photo_grp_attr.src_pixel_format = frame.format;
    photo_grp_attr.src_yuv_order = frame.yuv_order;
    photo_grp_attr.replay_isp_mode = 0;
    ret = mpi_vpss_create_grp(ctx->vpss_grp_photo, &photo_grp_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to create VPSS photo group\n");
        goto err_release_src_frame;
    }

    ret = mpi_vpss_start_grp(ctx->vpss_grp_photo);
    if (ret != MPI_SUCCESS) {
        printf("failed to start VPSS photo group\n");
        goto err_destroy_photo_grp;
    }

    if (attr->thumbnail_enable && photo_temp_bufs_alloc(ctx) != 0) {
        printf("failed to alloc thumbnail/app1 buf\n");
        goto err_stop_photo_grp;
    }
    if (attr->thumbnail_enable) {
        uint32_t thumb_len = 0;
        uint32_t app1_len = 0;
        app_camera_photo_attr_t thumb_attr = *attr;

        thumb_attr.quality = APP_CAMERA_PHOTO_THUMB_QUALITY;
        /* 1. 编缩略图: thumbnail_create=1, 拿流到 photo_thumb_buf */
        app_ret = app_camera_replay_encode_once(ctx, &frame,
                                                APP_CAMERA_PHOTO_THUMB_WIDTH, APP_CAMERA_PHOTO_THUMB_HEIGHT,
                                                1, NULL, 0, &thumb_attr,
                                                ctx->photo_thumb_buf, APP_CAMERA_PHOTO_THUMB_BUF_SIZE, &thumb_len);
        if (app_ret != APP_CAMERA_OK) {
            printf("failed to encode thumbnail\n");
            goto err_stop_photo_grp;
        }

        /* 2. 生成 APP1 (含缩略图), IFD0 为空 */
        app1_len = mjpg_generate_app1(ctx->photo_app1_buf, NULL, 0,
                                      ctx->photo_thumb_buf, thumb_len);
        if (app1_len == 0 || app1_len > APP_CAMERA_PHOTO_APP1_BUF_SIZE) {
            printf("failed to generate app1\n");
            goto err_stop_photo_grp;
        }
        if (ctx->photo_thumb_buf) {
            free(ctx->photo_thumb_buf);
            ctx->photo_thumb_buf = NULL;
        }

        /* 3. 编主图: thumbnail_create=0, 带 head_app1, 写文件 */
        app_ret = app_camera_replay_encode_once(ctx, &frame,
                                                attr->width, attr->height,
                                                0, ctx->photo_app1_buf, app1_len, attr,
                                                NULL, 0, NULL);
        if (app_ret != APP_CAMERA_OK) {
            printf("failed to encode main photo\n");
            goto err_stop_photo_grp;
        }
    } else {
        /* 无缩略图: 单次编主图写文件 */
        app_ret = app_camera_replay_encode_once(ctx, &frame,
                                                attr->width, attr->height,
                                                0, NULL, 0, attr,
                                                NULL, 0, NULL);
        if (app_ret != APP_CAMERA_OK) {
            printf("failed to encode main photo\n");
            goto err_stop_photo_grp;
        }
    }

    mpi_vpss_stop_grp(ctx->vpss_grp_photo);
    mpi_vpss_destroy_grp(ctx->vpss_grp_photo);

    ret = mpi_vpss_release_chn_frame(ctx->vpss_grp, ctx->vpss_chn_photo, &frame);
    if (ret != MPI_SUCCESS) {
        printf("failed to release source photo frame after encode\n");
        app_ret = APP_CAMERA_ERR_IO;
    }
    if (mpi_vpss_destroy_chn(ctx->vpss_grp, ctx->vpss_chn_photo) != MPI_SUCCESS) {
        printf("failed to destroy source photo channel\n");
        app_ret = APP_CAMERA_ERR_IO;
    }
    if (src_buf_raw) {
        free(src_buf_raw);
        src_buf_raw = NULL;
    }

    if (display_stopped) {
        photo_free_temp_before_resume(ctx);
        int resume_ret = app_camera_photo_display_resume(ctx);
        if (resume_ret != 0) {
            printf("failed to resume display after large photo\n");
        } else {
            printf("display resumed after large photo\n");
        }
        display_stopped = 0;
    }

#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
    /* 显示通路恢复后再释放 JLGPU 互斥锁, 避免编码期间排队的贴纸切换 RPC
     * 在显示未就绪时执行 GPU top 联动而卡死 */
    if (jlgpu_locked) {
        lv_jlgpu_mutex_post();
        jlgpu_locked = 0;
    }
#endif

    return app_ret;

err_stop_photo_grp:
    mpi_vpss_stop_grp(ctx->vpss_grp_photo);
err_destroy_photo_grp:
    mpi_vpss_destroy_grp(ctx->vpss_grp_photo);
err_release_src_frame:
    // 错误路径: 先销毁取帧通道(held帧释放不掉)再恢复显示, 否则池不足恢复崩溃

    if (mpi_vpss_release_chn_frame(ctx->vpss_grp, ctx->vpss_chn_photo, &frame) != MPI_SUCCESS) {
        printf("failed to release source photo frame\n");
    }
#if ((defined CONFIG_LVGL_UI_ENABLE)&&CONFIG_LVGL_UI_ENABLE)
    if (jlgpu_locked) {
        lv_jlgpu_mutex_post();
        jlgpu_locked = 0;
    }
#endif
    goto err_destroy_src_chn;
err_release_disable_src_frame:
    if (mpi_vpss_release_chn_frame(ctx->vpss_grp, ctx->vpss_chn_photo, &frame) != MPI_SUCCESS) {
        printf("failed to release source photo frame\n");
    }
err_disable_src_chn:
    mpi_vpss_disable_chn(ctx->vpss_grp, ctx->vpss_chn_photo);
err_destroy_src_chn:
    mpi_vpss_destroy_chn(ctx->vpss_grp, ctx->vpss_chn_photo);
    if (src_buf_raw) {
        free(src_buf_raw);
        src_buf_raw = NULL;
    }
    if (display_stopped) {
        photo_free_temp_before_resume(ctx);
        int resume_ret = app_camera_photo_display_resume(ctx);
        if (resume_ret != 0) {
            printf("failed to resume display (error path)\n");
        }
        display_stopped = 0;
    }
    return APP_CAMERA_ERR_IO;
}

/*
 * 是否走 small 直编路径:
 * 无特殊处理(jpeg_buf/缩略图/特效) 且 尺寸在阈值内。
 * 阈值统一为 2K(APP_CAMERA_PHOTO_MAX_SMALL_WIDTH/HEIGHT), 与有无 PSRAM 无关:
 * small 通路是整帧输出, 容量天花板是"整张 JPEG 塞进 venc stream pool"。
 * 公开给调用方(如拍照菜单)复用同一判据, 避免两处各写一份。
 */
int app_camera_photo_can_small(const app_camera_photo_attr_t *attr)
{
    if (attr->jpeg_buf || attr->thumbnail_enable || attr->effect != 0) {
        return 0;
    }
    return attr->width <= APP_CAMERA_PHOTO_MAX_SMALL_WIDTH &&
           attr->height <= APP_CAMERA_PHOTO_MAX_SMALL_HEIGHT;
}

app_camera_ret_t app_camera_take_photo(app_camera_handle_t handle,
                                       const app_camera_photo_attr_t *attr)
{
    app_camera_ret_t app_ret;
    int once_open_src = 0;

    if (handle == NULL || attr == NULL) {
        printf("handle or photo attr is invalid\n");
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if ((attr->jpeg_buf && (!attr->jpeg_buf_size || !attr->jpeg_size)) ||
        (!attr->jpeg_buf && attr->path[0] == '\0')) {
        printf("photo output target is invalid\n");
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (attr->jpeg_size) {
        *attr->jpeg_size = 0;
    }
    if (attr->width == 0 || attr->height == 0) {
        printf("invalid photo size\n");
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (handle->photo_busy) {
        printf("photo is busy\n");
        return APP_CAMERA_ERR_BUSY;
    }
    if (handle->vpss_venc_rec_enabled) {
        printf("record is started, cannot take photo\n");
        return APP_CAMERA_ERR_BUSY;
    }

    if (!app_camera_src_is_opened(handle)) {
        printf("camera source is not opened, open it first\n");
        app_ret = app_camera_src_open(handle);
        if (app_ret != APP_CAMERA_OK) {
            printf("failed to open camera source\n");
            return app_ret;
        }
        once_open_src = 1;
    }

    if (memory_get_size(P_MEMORY_UNUSED) < APP_CAMERA_PHOTO_MIN_FREE_AFTER_SRC) {
        printf("photo: RAM exhausted after opening source, free=%d need>=%u\n",
               (int)memory_get_size(P_MEMORY_UNUSED), (u32)APP_CAMERA_PHOTO_MIN_FREE_AFTER_SRC);
        app_ret = APP_CAMERA_ERR_NOMEM;
        goto out;
    }

    handle->photo_busy = 1;

    /*
     * UVC MJPEG 帧本身就是 JPEG。直接保存一帧原始数据, 不再解码后经 VENC
     * 重新编码: BR33 上 JPEG 编解码共用一套硬件, 而预览解码器每秒占用约
     * 30 次。该路径下 width/height/quality 参数不生效。
     */
    if (handle->src_type == APP_CAMERA_SRC_UVC) {
        app_ret = app_camera_uvc_take_photo(handle, attr);
        goto out;
    }

    if (app_camera_photo_can_small(attr)) {
        app_ret = app_camera_take_small_photo(handle, attr, 1);
    } else {
        app_ret = app_camera_take_large_photo(handle, attr);
    }

out:
    if (handle->photo_thumb_buf) {
        free(handle->photo_thumb_buf);
        handle->photo_thumb_buf = NULL;
    }
    if (handle->photo_app1_buf) {
        free(handle->photo_app1_buf);
        handle->photo_app1_buf = NULL;
    }
    handle->photo_busy = 0;

    if (once_open_src && app_camera_src_need_stop(handle)) {
        app_camera_src_close(handle);
    }

    return app_ret;
}

/* ============================================================================
 * 受限内存大尺寸拍照 —— 第二段: 软解逐 16 行 → replay → IMC 放大 → 硬件编码
 *
 * 由 watch 层软解循环驱动: begin 建链 → feed×N 逐 16 行喂帧 → end 收尾。
 * 复用 mpi_vpss_send_frame 的分段语义: 累计行数到 src_height 才等 IMC frame-done,
 * 中间段只等 replay DMA-done (mpi_vpss_grp.c) —— 即"源数据已被 DMA 读完, 段缓冲可以复用"。
 * 本段的 IMC 必须是纯放大、不带 crop: 环上带 crop 会让 IMC 的产出脱开环的背压(实测
 * gap = dst - done 涨到 2000+, 而环只有 32 行), 环被写穿, 编码器在帧尾凑不满一个 MCU
 * 行原地等死。数字变焦因此在第一段(app_camera_capture_sensor_jpeg)就裁掉。
 * ============================================================================ */

typedef struct {
    app_camera_handle_t ctx;
    mpi_vpss_grp_t  grp_photo;
    mpi_vpss_chn_t  chn_photo;
    mpi_venc_chn_t  venc_chn;
    mpi_chn_t       vpss_chn_src;
    mpi_chn_t       venc_chn_dst;
    uint16_t src_w, src_h;      /* 软解出的图尺寸(sensor 尺寸) */
    uint16_t dst_w, dst_h;      /* 目标尺寸 */
    uint16_t crop_x, crop_y, crop_w, crop_h;  /* 数字变焦裁剪矩形(源空间); 无变焦 = 整帧 */
    uint16_t online_lines;      /* 在线行缓冲环高(行) */
    uint8_t  mcu_row;           /* 编码器一个 MCU 行的行数: 422 为 8, 420 为 16 */
    uint32_t seq;
    uint32_t sent_lines;
    uint32_t total_lines;
    uint8_t  started;
} app_camera_oversize_t;

static app_camera_oversize_t g_oversize;

/* 缩略图(受限内存大尺寸拍照): 用与主图同一份源帧跑一遍小链, 编出 320x240 缩略图
 * 并生成含它的 APP1 段, 存入 ctx->photo_app1_buf / ctx->photo_app1_len。
 *
 * 关键点: 缩略图必须与主图同帧、同裁剪。所以这里不复用 take_small_photo 另抓一帧,
 * 而是让调用方通过 feed_cb 把「同一份源帧」再喂一遍 —— 软解通路的调用方把同一张
 * sensor JPEG 再软解一遍喂进来, 于是缩略图与主图同源同裁剪, 尺寸只差在 IMC 放大倍数。
 * 数字变焦由 apply_zoom 控制, 调用方须与主图链传同一个值, 否则缩略图与主图裁剪不符。
 *
 * 顺序: 必须在主图链 app_camera_oversize_begin 之前调用。缩略图小链是完整建链→喂帧→拆链,
 * 跑完即释放, 与主图链不共存, 故峰值占用仍是一套 grp/chn/venc; 之所以要排在前面, 是因为
 * APP1 是主图 venc 创建时经 head_app1 一次性挂入的, 建完链就没机会再注入。
 * 缓冲用 ctx 的 photo_thumb_buf/photo_app1_buf(由 app_camera_take_photo 在
 * thumbnail_enable 时分配, 生命周期覆盖整个拍照)。返回 0 成功。 */
int app_camera_oversize_make_thumb(app_camera_handle_t ctx,
                                   const app_camera_photo_attr_t *attr,
                                   uint16_t src_w, uint16_t src_h,
                                   uint8_t apply_zoom, app_camera_oversize_feed_cb feed_cb,
                                   void *user)
{
    app_camera_photo_attr_t a;
    app_camera_oversize_handle_t h;
    uint32_t thumb_len = 0;
    int len;

    if (!ctx || !attr || !src_w || !src_h || !feed_cb) {
        return -1;
    }
    if (!ctx->photo_thumb_buf || !ctx->photo_app1_buf) {
        if (photo_temp_bufs_alloc(ctx) != 0) {
            return -1;
        }
    }

    a = *attr;
    a.width = APP_CAMERA_PHOTO_THUMB_WIDTH;
    a.height = APP_CAMERA_PHOTO_THUMB_HEIGHT;
    a.jpeg_buf = ctx->photo_thumb_buf;
    a.jpeg_buf_size = APP_CAMERA_PHOTO_THUMB_BUF_SIZE;
    a.jpeg_size = &thumb_len;
    a.thumbnail_enable = 0;
    a.effect = 0;
    a.quality = APP_CAMERA_PHOTO_THUMB_QUALITY;
    /* 缩略图恒 422: 与第一段中转图同格式(见 app_camera_capture_sensor_jpeg) */
    a.yuv420 = 0;
    /* 小链整帧输出, 池必须装下整张缩略图 JPEG; 与落点缓冲同源 */
    a.stream_buf_size = APP_CAMERA_PHOTO_THUMB_BUF_SIZE;
    /* 缩略图水印: 主图的字号/坐标按成片分辨率算, 直接套会越界, 先换算成 320x240
     * 坐标系; 放不下就只给主图叠。 */
    a.osd_enable = attr->osd_enable ?
                   app_camera_photo_osd_fit_thumb(&attr->osd, attr->width, attr->height,
                       APP_CAMERA_PHOTO_THUMB_WIDTH,
                       APP_CAMERA_PHOTO_THUMB_HEIGHT,
                       &a.osd) : 0;

    h = app_camera_oversize_begin(ctx, &a, src_w, src_h,
                                  APP_CAMERA_PHOTO_THUMB_WIDTH, APP_CAMERA_PHOTO_THUMB_HEIGHT,
                                  apply_zoom);
    if (!h) {
        printf("oversize: thumb chain begin failed\n");
        return -1;
    }
    if (feed_cb(h, user) != 0) {
        printf("oversize: thumb feed failed\n");
        app_camera_oversize_end(h);
        return -1;
    }
    if (app_camera_oversize_end(h) != 0 || !thumb_len) {
        printf("oversize: thumb encode failed\n");
        return -1;
    }
    len = mjpg_generate_app1(ctx->photo_app1_buf, NULL, 0, ctx->photo_thumb_buf, thumb_len);
    if (len <= 0 || len > APP_CAMERA_PHOTO_APP1_BUF_SIZE) {
        printf("oversize: generate app1 failed\n");
        return -1;
    }
    ctx->photo_app1_len = (uint32_t)len;
    printf("oversize: thumb %u bytes, app1 %d bytes\n", thumb_len, len);
    if (ctx->photo_thumb_buf) {
        free(ctx->photo_thumb_buf);
        ctx->photo_thumb_buf = NULL;
    }
    return 0;
}

app_camera_oversize_handle_t app_camera_oversize_begin(
    app_camera_handle_t ctx, const app_camera_photo_attr_t *attr,
    uint16_t src_w, uint16_t src_h, uint16_t dst_w, uint16_t dst_h, uint8_t apply_zoom)
{
    app_camera_oversize_t *o = &g_oversize;
    mpi_vpss_grp_attr_t grp_attr = {0};
    mpi_vpss_chn_attr_t chn_attr = {0};
    mpi_venc_chn_attr_t venc_attr = {0};
    uint8_t *head_app1 = NULL;
    uint32_t head_app1_len = 0;
    int step = 0;   /* 建链进度: 错误路径按此逐级回退(见 err) */

    if (!ctx || !attr || !src_w || !src_h || !dst_w || !dst_h) {
        return NULL;
    }
    memset(o, 0, sizeof(*o));
    o->ctx = ctx;
    o->src_w = src_w;
    o->src_h = src_h;
    o->dst_w = dst_w;
    o->dst_h = dst_h;
    o->total_lines = src_h;

    /* 缩略图 APP1 由调用方在建链前备好(见 app_camera_oversize_make_thumb: 它用同一份源帧
     * 跑一遍小链, 跑完即拆, 不与本链共存; 排在建链前是因为 APP1 只在 venc 创建时能挂入),
     * 存在 ctx->photo_app1_buf/photo_app1_len。
     * 这里只把它挂到 venc 头部注入主图; 没有则主图照常出, 只是缺 EXIF 缩略图。 */
    if (attr->thumbnail_enable && ctx->photo_app1_len) {
        head_app1 = ctx->photo_app1_buf;
        head_app1_len = ctx->photo_app1_len;
    }

    /* 显示已在 take_large_photo 分支挂起(取帧/编码需释放 IMC SRC0 的 UB),
     * 失败时由调用方负责 resume, 本函数只管把已建的 grp/chn/venc 拆干净 */

    /* 1. replay group: src = 软解出的图尺寸 */
    if (mpi_vpss_find_free_grp(&o->grp_photo) != MPI_SUCCESS) {
        printf("oversize: no free grp\n");
        goto err;
    }
    grp_attr.src_width = src_w;
    grp_attr.src_height = src_h;
    grp_attr.src_format = MPI_VPSS_SRC_FMT_YUV;
    grp_attr.src_pixel_format = MPI_PIXEL_FMT_YUV422_PACKED;   /* 与 app_camera_oversize_feed 送帧格式一致 */
    grp_attr.src_yuv_order = MPI_YUV_ORDER_UYVY;
    grp_attr.replay_isp_mode = 0;
    if (mpi_vpss_create_grp(o->grp_photo, &grp_attr) != MPI_SUCCESS) {
        printf("oversize: create grp failed\n");
        goto err;
    }
    step = 1;
    if (mpi_vpss_start_grp(o->grp_photo) != MPI_SUCCESS) {
        printf("oversize: start grp failed\n");
        goto err;
    }
    step = 2;

    /* 2. chn (ONLINE, IMC 放大到目标尺寸) */
    if (mpi_vpss_find_free_chn(o->grp_photo, &o->chn_photo) != MPI_SUCCESS) {
        printf("oversize: no free chn\n");
        goto err;
    }
    chn_attr.width = dst_w;
    chn_attr.height = dst_h;
    /* 目标大图格式跟随 attr->yuv420。源恒为 replay 喂进来的 422 packed, 由 IMC 转成目标格式 */
    chn_attr.format = attr->yuv420 ? MPI_PIXEL_FMT_YUV420SP : MPI_PIXEL_FMT_YUV422_PACKED;
    chn_attr.yuv_order = MPI_YUV_ORDER_UYVY;
    chn_attr.mirror = 0;
    chn_attr.output_mode = MPI_VPSS_OUTPUT_ONLINE;
    /* 环高见 APP_CAMERA_OVERSIZE_ONLINE_LINE_NUM_422 的注释。 */
    chn_attr.buf_size = photo_calc_online_buf_size_lines(dst_w, chn_attr.format,
                        chn_attr.format == MPI_PIXEL_FMT_YUV420SP ?
                        APP_CAMERA_OVERSIZE_ONLINE_LINE_NUM_420 :
                        APP_CAMERA_OVERSIZE_ONLINE_LINE_NUM_422);
    /* 是否叠水印由 attr->osd_enable 决定: 主链用成片坐标, 缩略图小链由
     * app_camera_oversize_make_thumb 先换算成 320x240 坐标; 内存取流(AI)的
     * 调用方不置 osd_enable, 自然不叠。 */
    uint8_t osd = app_camera_photo_osd_want(ctx, attr, dst_w, dst_h);
#if defined CONFIG_CPU_BR33
    /* BR33 只有 IMC DST0 带 OSD; 本链建在临时 photo group 上, 显示通道此时已挂起,
     * DST0/DST1 都不会被预览占用。 */
    chn_attr.hw_id = osd ? MPI_VPSS_HW_IMC_DST0 : MPI_VPSS_HW_AUTO;
#else
    chn_attr.hw_id = MPI_VPSS_HW_AUTO;
#endif
    if (mpi_vpss_create_chn(o->grp_photo, o->chn_photo, &chn_attr) != MPI_SUCCESS) {
        printf("oversize: create chn failed\n");
        goto err;
    }
    step = 3;
    if (app_camera_photo_enable_chn(o->grp_photo, o->chn_photo, &chn_attr, &osd) != MPI_SUCCESS) {
        printf("oversize: enable chn failed\n");
        goto err;
    }
    /* 通道起来后再挂水印: enable 阶段才分配 IMC dst, 此时才知道 DST0 是否可用 */
    if (osd) {
        app_camera_photo_osd_apply(ctx, o->grp_photo, o->chn_photo);
    }
    step = 4;

    /* 数字变焦: 与 small/大图取帧路径一致, 裁 group src(sensor 尺寸)空间的矩形再由 IMC 放大到
     * 目标尺寸。crop 坐标与 ctx->digital_zoom_param 同源(见 video_photo.c 的 photo_zoom_apply,
     * 按 PHOTO_SENSOR_* 居中计算), 而本 group 的 src 正是 sensor 尺寸, 故可直接套用。
     * IMC 仍按 src 高度取满整帧, 裁剪只改变取的是哪一块 —— 软解照旧喂满行数, 不受影响。
     * apply_zoom 由调用方给: jpeg_buf(AI 取流)要全图, 与裁剪互斥, 那种调用方传 0
     * (不能在此处用 attr->jpeg_buf 判断 —— 缩略图小链的落点也是 jpeg_buf, 但它要跟随主图裁剪)。 */
    if (apply_zoom && ctx->digital_zoom_enabled) {
        mpi_vpss_crop_param_t crop_param = {0};
        crop_param.x_start = ctx->digital_zoom_param.x_start;
        crop_param.y_start = ctx->digital_zoom_param.y_start;
        crop_param.crop_w  = ctx->digital_zoom_param.crop_w;
        crop_param.crop_h  = ctx->digital_zoom_param.crop_h;
        if (mpi_vpss_chn_set_crop(o->grp_photo, o->chn_photo, &crop_param) != MPI_SUCCESS) {
            printf("oversize: set digital zoom crop failed\n");
            goto err;
        }
        o->crop_x = crop_param.x_start;
        o->crop_y = crop_param.y_start;
        o->crop_w = crop_param.crop_w;
        o->crop_h = crop_param.crop_h;
    } else {
        /* 不变焦: IMC 取满整帧, 折算倍率即 dst_h/src_h */
        o->crop_x = 0;
        o->crop_y = 0;
        o->crop_w = src_w;
        o->crop_h = src_h;
    }

    /* 3. venc (JPEG, ONLINE, 目标尺寸) */
    if (mpi_venc_find_free_chn(&o->venc_chn) != MPI_SUCCESS) {
        printf("oversize: no free venc\n");
        goto err;
    }
    venc_attr.hw_dev = APP_CAMERA_PHOTO_VENC_HW_DEV;
    venc_attr.type = MPI_VENC_TYPE_JPEG;
    venc_attr.input_mode = MPI_VENC_INPUT_ONLINE;
    /* 目标大图质量由调用方决定; 未指定时用默认值(与 small/large 路径一致) */
    venc_attr.quality = attr->quality ? attr->quality : APP_CAMERA_PHOTO_DEFAULT_QUALITY;
    venc_attr.in_width = dst_w;
    venc_attr.in_height = dst_h;
    venc_attr.in_format = chn_attr.format;      /* 与 chn 输出格式一致 */
    venc_attr.in_yuv_order = MPI_YUV_ORDER_UYVY;
    venc_attr.stream_buf_size = attr->stream_buf_size ? attr->stream_buf_size :
                                photo_default_stream_buf_size(dst_w, dst_h);
    app_camera_photo_set_output(&venc_attr, ctx, attr);   /* 落点: 文件(attr->path) */
    venc_attr.whole_frame_flag = 0;
    venc_attr.thumbnail_create = 0;
    venc_attr.head_app1 = head_app1;          /* 缩略图 APP1 段, 无缩略图时为 NULL */
    venc_attr.head_app1_len = head_app1_len;
    if (mpi_venc_create_chn(o->venc_chn, &venc_attr) != MPI_SUCCESS) {
        printf("oversize: create venc failed\n");
        goto err;
    }
    step = 5;
    if (mpi_venc_start_chn(o->venc_chn) != MPI_SUCCESS) {
        printf("oversize: start venc failed\n");
        goto err;
    }
    step = 6;

    /* 4. bind chn → venc */
    o->vpss_chn_src.mod_id = MPI_MOD_ID_VPSS;
    o->vpss_chn_src.dev_id = o->grp_photo;
    o->vpss_chn_src.chn_id = o->chn_photo;
    o->venc_chn_dst.mod_id = MPI_MOD_ID_VENC;
    o->venc_chn_dst.dev_id = APP_CAMERA_PHOTO_VENC_HW_DEV;
    o->venc_chn_dst.chn_id = o->venc_chn;
    if (mpi_sys_bind(&o->vpss_chn_src, &o->venc_chn_dst) != MPI_SUCCESS) {
        printf("oversize: bind failed\n");
        goto err;
    }
    step = 7;

    o->online_lines = (chn_attr.format == MPI_PIXEL_FMT_YUV420SP) ?
                      APP_CAMERA_OVERSIZE_ONLINE_LINE_NUM_420 :
                      APP_CAMERA_OVERSIZE_ONLINE_LINE_NUM_422;
    o->mcu_row = (chn_attr.format == MPI_PIXEL_FMT_YUV420SP) ? 16u : 8u;
    o->seq = 0;
    o->sent_lines = 0;
    o->started = 1;
    printf("oversize: begin ok grp=%d chn=%d venc=%d src=%ux%u dst=%ux%u\n",
           o->grp_photo, o->chn_photo, o->venc_chn, src_w, src_h, dst_w, dst_h);
    return o;

    /* 逐级回退, 顺序与 app_camera_oversize_end 的拆链一致。
     * 必须先 stop/disable 再 destroy: destroy_* 在对象仍 started/bound 时返回 MPI_ERR_BUSY
     * 且不会自动停, 直接 destroy 会把 grp/chn/venc 槽位漏掉。 */
err:
    if (step >= 7) {
        mpi_sys_unbind(&o->vpss_chn_src, &o->venc_chn_dst);
    }
    if (step >= 6) {
        mpi_venc_stop_chn(o->venc_chn);
    }
    if (step >= 5) {
        mpi_venc_destroy_chn(o->venc_chn);
    }
    if (step >= 4) {
        app_camera_photo_osd_disable(o->ctx, o->grp_photo, o->chn_photo);
        mpi_vpss_disable_chn(o->grp_photo, o->chn_photo);
    }
    if (step >= 3) {
        /* enable 失败(step==4 之前的回退没走到)时通道已建但未启动, 兜底释放 OSD;
         * 已释放过的再调一次是空操作。 */
        app_camera_photo_osd_disable(o->ctx, o->grp_photo, o->chn_photo);
        mpi_vpss_destroy_chn(o->grp_photo, o->chn_photo);
    }
    if (step >= 2) {
        mpi_vpss_stop_grp(o->grp_photo);
    }
    if (step >= 1) {
        mpi_vpss_destroy_grp(o->grp_photo);
    }
    memset(o, 0, sizeof(*o));
    return NULL;
}

/* 喂一段(软解器每段吐 16 源行)。段内一次交给 replay, 段与段之间不做节流:
 * 本段的 IMC 是纯放大(变焦已在第一段裁掉), 背压生效, dst 的领先量被环吃住。 */
int app_camera_oversize_feed(app_camera_oversize_handle_t h,
                             const uint8_t *seg_y, const uint8_t *seg_uv,
                             uint32_t stride, uint32_t lines)
{
    app_camera_oversize_t *o = (app_camera_oversize_t *)h;
    mpi_video_frame_info_t seg = {0};

    (void)seg_uv;       /* 422 packed UYVY 单平面, 无独立 c 平面 */

    if (!o || !o->started || !seg_y || !lines) {
        return -1;
    }
    if (o->sent_lines + lines > o->total_lines) {
        printf("oversize: feed overflow sent=%u lines=%u total=%u\n",
               o->sent_lines, lines, o->total_lines);
        return -1;
    }

    /* 段缓冲是软解 CPU 写的, replay DMA 读; 422 packed UYVY: 单平面 2 字节/像素 */
    seg.c_addr = NULL;
    seg.c_len  = 0;
    seg.width  = stride;
    seg.stride = stride;
    seg.format = MPI_PIXEL_FMT_YUV422_PACKED;
    seg.yuv_order = MPI_YUV_ORDER_UYVY;
    seg.seq    = o->seq;        /* 恒定: 分段喂帧必须同 seq */
    seg.y_addr = (uint8_t *)seg_y;
    seg.y_len  = stride * 2u * lines;
    seg.height = lines;

    if (mpi_vpss_send_frame(o->grp_photo, &seg, APP_CAMERA_PHOTO_TIMEOUT_MS) != MPI_SUCCESS) {
        printf("oversize: send_frame failed @line %u\n", o->sent_lines);
        return -1;
    }
    o->sent_lines += lines;

    return 0;
}

int app_camera_oversize_end(app_camera_oversize_handle_t h)
{
    app_camera_oversize_t *o = (app_camera_oversize_t *)h;
    mpi_ret_t ret;
    int err = 0;

    if (!o || !o->started) {
        return -1;
    }
    o->started = 0;

    if (o->sent_lines != o->total_lines) {
        printf("oversize: end with %u/%u lines sent\n", o->sent_lines, o->total_lines);
        err = -1;
    }

    /* 等编码输出: 落点(文件/内存 sink)由 begin 设好, 都在 writer 任务里完成并 post 信号量 */
    if (err == 0) {
        ret = mpi_venc_wait_photo_done(o->venc_chn, APP_CAMERA_PHOTO_DONE_TIMEOUT_MS);
        if (ret != MPI_SUCCESS) {
            printf("oversize: wait_photo_done failed %d\n", ret);
            err = -1;
        }
    }

    /* 拆链 (顺序与 begin 的 err 回退一致; 显示恢复由调用方 take_large_photo 负责) */
    mpi_sys_unbind(&o->vpss_chn_src, &o->venc_chn_dst);
    mpi_venc_stop_chn(o->venc_chn);
    mpi_venc_destroy_chn(o->venc_chn);
    app_camera_photo_osd_disable(o->ctx, o->grp_photo, o->chn_photo);
    mpi_vpss_disable_chn(o->grp_photo, o->chn_photo);
    mpi_vpss_destroy_chn(o->grp_photo, o->chn_photo);
    mpi_vpss_stop_grp(o->grp_photo);
    mpi_vpss_destroy_grp(o->grp_photo);

    memset(o, 0, sizeof(*o));
    return err;
}

/* 取相机 sensor(源)尺寸 */
int app_camera_get_sensor_size(app_camera_handle_t ctx, uint16_t *w, uint16_t *h)
{
    mpi_vpss_grp_attr_t grp_attr = {0};

    if (!ctx || !w || !h) {
        return -1;
    }
    if (mpi_vpss_get_grp_attr(ctx->vpss_grp, &grp_attr) != MPI_SUCCESS) {
        return -1;
    }
    *w = grp_attr.src_width;
    *h = grp_attr.src_height;
    return 0;
}

/* 第一段: 在线编一张 sensor 尺寸的 JPEG 到 RAM(buf)。
 * 复用 take_small_photo 的在线链路, 目标尺寸=sensor 尺寸, 输出到 jpeg_buf。 */
int app_camera_capture_sensor_jpeg(app_camera_handle_t ctx, const app_camera_photo_attr_t *attr,
                                   uint8_t *buf, uint32_t buf_size, uint32_t *out_len)
{
    app_camera_photo_attr_t a;
    mpi_vpss_grp_attr_t grp_attr = {0};
    app_camera_ret_t r;

    if (!ctx || !attr || !buf || !out_len || !buf_size) {
        return -1;
    }
    if (mpi_vpss_get_grp_attr(ctx->vpss_grp, &grp_attr) != MPI_SUCCESS) {
        return -1;
    }

    a = *attr;
    a.width = grp_attr.src_width;
    a.height = grp_attr.src_height;
    a.jpeg_buf = buf;
    a.jpeg_buf_size = buf_size;
    a.jpeg_size = out_len;
    a.thumbnail_enable = 0;
    a.effect = 0;
    /* 中转图不叠水印: osd 坐标按目标大图分辨率给, 塞进 sensor 尺寸的中转图必然越界。
     * 水印在第二段(oversize)按目标分辨率叠。 */
    a.osd_enable = 0;
    /* 中转图写死高质量, 不跟随 attr->quality: 它是放大的输入源, 降了就回不来 */
    a.quality = APP_CAMERA_PHOTO_OVERSIZE_SENSOR_QUALITY;
    /* 中转图写死 422, 不跟随 attr->yuv420(那是目标大图的格式), 三个理由:
     * 1) 信息量: 它是第二段 6x 放大的输入源, 420 会砍掉一半色度垂直分辨率,
     *    放大后色度模糊被一起放大, 不可逆;
     * 2) 内存: 420 需 32 行环高(见 APP_CAMERA_PHOTO_ONLINE_LINE_NUM_420), 行缓冲
     *    w*48 反而比 422 的 w*32 大, 抵掉中转 JPEG 本身省下的那点;
     * 3) 软解: 422(msy=1) 是已跑通的路径。 */
    a.yuv420 = 0;
    /* 第一段码流缓冲: 与调用方的 sensor JPEG 落点缓冲同源(见
     * APP_CAMERA_OVERSIZE_SENSOR_BUF_SIZE)。走 small 通路故恒整帧输出,
     * 池必须装下整帧 JPEG, 超了会 NO_BUFF 整帧作废。
     * 不用 attr->stream_buf_size: 它按目标大图尺寸配, 对 sensor 尺寸过大。 */
    a.stream_buf_size = APP_CAMERA_OVERSIZE_SENSOR_BUF_SIZE(grp_attr.src_width,
                        grp_attr.src_height);

    /* 数字变焦在第一段(取 sensor 帧这一级)一次裁掉, 第二段退化成纯放大。
     * 判据: 喂 JPEG 那一级的 IMC 上带 crop 会破坏环的背压(实测 1.5x/2.1x/3.0x 超时,
     * 无 crop 的 legacy 与软解 1.0x 都正常)。裁在第一段与 small(整帧)通路同源(它一直裁,
     * 且正常), 不是新开一条没人验证过的路径。
     * 第一段输出仍是 sensor 尺寸: crop 由 IMC 放大回 sensor 尺寸, 总倍率不变;
     * jpeg_buf(AI 取流)要全图, 与裁剪互斥, 那种调用方传 0(与第二段的判据一致)。 */
    r = app_camera_take_small_photo(ctx, &a, attr->jpeg_buf ? 0 : 1);
    return (r == APP_CAMERA_OK) ? 0 : -1;
}
