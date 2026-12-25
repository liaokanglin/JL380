#ifndef APP_CAMERA_MPI_H
#define APP_CAMERA_MPI_H

#include <stdint.h>

#define APP_CAMERA_REC_PATH_MAX 96

typedef void (*app_camera_video_file_open_cb_t)(void *args);
typedef void (*app_camera_photo_file_open_cb_t)(void *args);

typedef struct app_camera_ctx *app_camera_handle_t;

typedef enum {
    APP_CAMERA_OK = 0,
    APP_CAMERA_ERR_INVALID_ARG = -1,
    APP_CAMERA_ERR_NOMEM = -2,
    APP_CAMERA_ERR_BUSY = -3,
    APP_CAMERA_ERR_NOT_FOUND = -4,
    APP_CAMERA_ERR_NOT_READY = -5,
    APP_CAMERA_ERR_NOT_SUPPORT = -6,
    APP_CAMERA_ERR_EXIST = -7,
    APP_CAMERA_ERR_STATE = -8,
    APP_CAMERA_ERR_BIND = -9,
    APP_CAMERA_ERR_IO = -10,
} app_camera_ret_t;

typedef enum {
    APP_CAMERA_EVENT_REC_STARTED = 0,
    APP_CAMERA_EVENT_REC_TIME,
    APP_CAMERA_EVENT_REC_CYC_FILE,
    APP_CAMERA_EVENT_REC_STOPPED,
    APP_CAMERA_EVENT_REC_ERROR,
} app_camera_event_t;

typedef enum {
    APP_CAMERA_AUDIO_CODEC_PCM = 0,
    APP_CAMERA_AUDIO_CODEC_MP3 = 1,
} app_camera_audio_codec_t;

typedef void (*app_camera_event_handler_t)(void *priv,
        int argc,
        int *argv);

typedef struct {
    const char *fb_name;
    uint8_t fb_num;
    uint16_t width;
    uint16_t height;
    uint16_t left;
    uint16_t top;
    uint16_t rotate;
    uint16_t mirror;
    uint16_t fps;
} app_camera_display_attr_t;

typedef struct {
    char path[APP_CAMERA_REC_PATH_MAX];
    uint16_t width;
    uint16_t height;
    uint32_t fps;
    /* 容器(AVI 头)帧率, 0=跟随 fps; 只改容器头, 不参与 VPSS/VENC 对时。 */
    uint32_t playback_fps;
    uint8_t quality;
    uint16_t abr_kbps;
    uint32_t stream_buf_size;
    uint32_t cyc_sec;
    uint8_t audio_enable;
    uint32_t audio_buf_size;
    uint32_t audio_frame_interval_ms;
    app_camera_audio_codec_t audio_codec_type; /* 0=PCM, 1=MP3 */
    uint32_t audio_bit_rate;     /* codec bitrate, e.g. 64000 */
    uint32_t audio_sample_rate;  /* 0 = default (8000) */
    /* 容器音轨声明采样率, 0=跟随 audio_sample_rate; 采集率不变, 只改 AVI 头。 */
    uint32_t audio_playback_rate;
    /* VENC/JPEG 码控帧率, 0=跟随 fps; 只喂 ABR, 低 fps 会放大每帧字节撞输出池触发降质。 */
    uint16_t enc_fps;
} app_camera_rec_attr_t;

typedef struct {
    uint16_t x;
    uint16_t y;
    const char *text;
    /* 字号倍数(整数倍最近邻放大 16x32 点阵), 0 或 1 = 原始大小。
     * 仅拍照大图需要按目标分辨率放大, 显示/录像水印保持默认即可。 */
    uint8_t scale;
    /* 1 = 1bit 图层(2 色, 硬件宽度上限 4kp), 0 = 2bit(4 色, 上限 2kp)。
     * 字形仅用 0/1 两种像素值且颜色 1~3 同色, 故 1bit 与 2bit 观感一致, 内存减半;
     * 大图放大倍数超过 2bit 宽度上限时靠它兜住。 */
    uint8_t one_bit;
    /* 1 = 0.5 倍字号(8x16 点阵, 由 16x32 字库 2x2 取最大下采样), 与 scale=1 搭配。
     * 用于缩略图这类小画幅: 整数倍最小只能到 1x, 在 320x240 上占宽过大;
     * 0 = 只用整数倍(默认)。 */
    uint8_t scale_half;
} app_camera_osd_attr_t;

typedef struct {
    char path[APP_CAMERA_REC_PATH_MAX];
    uint16_t width;
    uint16_t height;
    uint8_t quality;
    uint32_t stream_buf_size;
    uint8_t effect;
    const char *sticker_path;
    uint8_t yuv420;
    uint8_t *jpeg_buf;
    uint32_t jpeg_buf_size;
    uint32_t *jpeg_size;
    uint8_t thumbnail_enable;
    /* 成片时间水印: osd_enable=1 时把 osd.text(支持时间模板) 叠到输出图的目标分辨率上,
     * 单帧渲染, 不做每秒刷新。坐标须 x%16==0 / y%4==0, 且完整落在输出幅面内。 */
    uint8_t osd_enable;
    app_camera_osd_attr_t osd;
} app_camera_photo_attr_t;

typedef struct {
    char path[APP_CAMERA_REC_PATH_MAX];  // "udp://192.168.1.100:1234"
    uint16_t width;
    uint16_t height;
    uint32_t fps;
    uint16_t abr_kbps;
    uint32_t stream_buf_size;
    uint8_t audio_enable;
} app_camera_net_stream_attr_t;

/* 摄像头数据源: DVP = 本地 sensor(经 VI); UVC = USB host 摄像头(经 VDEC)。
 * 必须在 display_start/rec_start 之前选定。 */
typedef enum {
    APP_CAMERA_SRC_DVP = 0,
    APP_CAMERA_SRC_UVC = 1,
} app_camera_src_type_t;

/* USB UVC 摄像头在线返回 1, 否则返回 0 */
int app_camera_uvc_is_online(void);

/* 在线 UVC 摄像头输出 H264(而非 MJPEG)时返回 1。
 * H264 摄像头在拍照/录像路径中不走 JPEG 编码: 录像直通为原始码流的 MP4,
 * 拍照保存原始 IDR(.H26), 调用方需要选择匹配的路径/扩展名。 */
int app_camera_uvc_is_h264(void);

/* UVC 热插拔通知。回调运行在 USB 设备管理任务上下文(不是 UI 任务),
 * 只能把工作投递给拥有预览状态的任务。传 NULL 注销。 */
typedef void (*app_camera_uvc_plug_cb_t)(int online);
void app_camera_uvc_set_plug_cb(app_camera_uvc_plug_cb_t cb);
void app_camera_uvc_notify_usb_event(int online);

app_camera_ret_t app_camera_open(uint8_t camera_id,
                                 const char *sensor_name,
                                 app_camera_handle_t *handle);
/* 打开绑定到 USB UVC 源的摄像头句柄 */
app_camera_ret_t app_camera_open_uvc(app_camera_handle_t *handle);
/* 在已打开的句柄上选择数据源(须在启动任何 pipeline 之前) */
app_camera_ret_t app_camera_set_src_type(app_camera_handle_t handle,
        app_camera_src_type_t type);
/* 请求 UVC 采集尺寸(如 VGA 用 640x480, 720p 用 1280x720)。
 * 驱动选择精确匹配的帧格式, 没有则取不超过请求的最大帧。
 * 须在数据源打开之前调用。 */
app_camera_ret_t app_camera_set_uvc_resolution(app_camera_handle_t handle,
        uint16_t width, uint16_t height);
/* 请求 UVC 帧率, 0 表示保持摄像头默认值。通过 dwFrameInterval 下发,
 * 摄像头必须支持该帧率。须在数据源打开之前调用。 */
app_camera_ret_t app_camera_set_uvc_fps(app_camera_handle_t handle,
                                        uint16_t fps);
app_camera_ret_t app_camera_close(app_camera_handle_t *handle);
app_camera_ret_t app_camera_display_start(app_camera_handle_t handle,
        const app_camera_display_attr_t *attr);
app_camera_ret_t app_camera_display_stop(app_camera_handle_t handle);
app_camera_ret_t app_camera_rec_start(app_camera_handle_t handle,
                                      const app_camera_rec_attr_t *attr);
app_camera_ret_t app_camera_rec_stop(app_camera_handle_t handle);
app_camera_ret_t app_camera_rec_set_path(app_camera_handle_t handle,
        const char *path);
app_camera_ret_t app_camera_rec_pause(app_camera_handle_t handle);
app_camera_ret_t app_camera_rec_resume(app_camera_handle_t handle);
app_camera_ret_t app_camera_take_photo(app_camera_handle_t handle,
                                       const app_camera_photo_attr_t *attr);
app_camera_ret_t app_camera_set_display_text_osd(app_camera_handle_t handle,
        const app_camera_osd_attr_t *attr);
app_camera_ret_t app_camera_enable_display_osd(app_camera_handle_t handle);
app_camera_ret_t app_camera_disable_display_osd(app_camera_handle_t handle);
app_camera_ret_t app_camera_set_record_text_osd(app_camera_handle_t handle,
        const app_camera_osd_attr_t *attr);
app_camera_ret_t app_camera_enable_record_osd(app_camera_handle_t handle);
app_camera_ret_t app_camera_disable_record_osd(app_camera_handle_t handle);
app_camera_ret_t app_camera_register_event_handler(
    app_camera_handle_t handle,
    void *priv,
    app_camera_event_handler_t handler);
app_camera_ret_t app_camera_net_stream_start(app_camera_handle_t handle,
        const app_camera_net_stream_attr_t *attr);
app_camera_ret_t app_camera_net_stream_stop(app_camera_handle_t handle);
int app_camera_net_stream_is_started(app_camera_handle_t handle);

/* small(整帧直编)通路的尺寸上限: 宽高都 ≤ 时走 small 分支(VPSS ONLINE + VENC 在线直编),
 * 超过则走大图通路。调用方(如拍照菜单)也用它决定质量与码流池大小,
 * 与 app_camera_photo.c 的判定同源, 避免两处各写一份魔数。 */
#define APP_CAMERA_PHOTO_MAX_SMALL_WIDTH    2560u
#define APP_CAMERA_PHOTO_MAX_SMALL_HEIGHT   1440u

/* app_camera_take_photo 是否会为该 attr 走 small(整帧直编)通路:
 * 无 jpeg_buf/无缩略图/无特效 且 尺寸在阈值内。调用方可据此决定质量与码流池大小
 * (small 通路整帧输出, 池必须装下整张 JPEG; 其余通路流式写文件, 只需装一个分块)。 */
int app_camera_photo_can_small(const app_camera_photo_attr_t *attr);

/* 受限内存大尺寸拍照 —— 第一段(sensor JPEG 中转)的缓冲大小。
 * 同时用作 venc 码流池 与 sensor JPEG 落点缓冲, 两者必须同源:
 * photo_mode=0 不能分块输出, 池必须装下整帧 JPEG, 超了 NO_BUFF 整帧作废。
 * W*H/4 (2bpp) 对 q80 约 4 倍余量(实测 VGA@q80 ≈ 0.44bpp), +16KB 给
 * JPEG 头/lbuf 管理头/32B 对齐留余量。 */
#define APP_CAMERA_OVERSIZE_SENSOR_BUF_SIZE(w, h) \
        (((uint32_t)(w) * (uint32_t)(h) / 4u) + 16u * 1024u)

/* 受限内存大尺寸拍照 —— 第二段: 软解逐 16 行 → replay → IMC 放大 → 硬件编目标 JPEG。
 * 由 watch 层软解循环驱动: begin 建链 → feed×N 逐 16 行喂帧 → end 收尾。
 * src_w/src_h = 软解出的图尺寸(sensor 尺寸), dst_w/dst_h = 目标尺寸。
 * 落点: attr->jpeg_buf 非空 → 内存 sink(供 AI 取流), 否则写文件(attr->path)。
 * apply_zoom: 是否施加数字变焦裁剪。与 jpeg_buf 互斥 —— AI 取流要全图, 故 jpeg_buf
 * 调用方传 0。裁剪在 group src(sensor 尺寸)空间的 IMC 上做, 故第一段务必取完整 sensor 帧。
 * attr->thumbnail_enable 时, 缩略图 APP1 须由调用方先经 app_camera_oversize_make_thumb
 * 备好(存在 ctx 内部缓冲), begin 只负责把它注入主图头部; 未备好则主图照常输出, 无缩略图。 */
typedef void *app_camera_oversize_handle_t;
app_camera_oversize_handle_t app_camera_oversize_begin(
    app_camera_handle_t ctx, const app_camera_photo_attr_t *attr,
    uint16_t src_w, uint16_t src_h, uint16_t dst_w, uint16_t dst_h, uint8_t apply_zoom);
int app_camera_oversize_feed(app_camera_oversize_handle_t h,
                             const uint8_t *seg_y, const uint8_t *seg_uv,
                             uint32_t stride, uint32_t lines);
int app_camera_oversize_end(app_camera_oversize_handle_t h);

/* 缩略图源帧喂入回调: 把「与主图同一份源帧」逐 16 行喂进缩略图小链 h。返回 0 成功。
 * 用回调而非直接传 buffer, 是因为源帧格式由调用方决定(软解通路是 JPEG, 需边解边喂),
 * 上层只需保证喂的是主图那份源帧即可, common 侧不感知其格式。 */
typedef int (*app_camera_oversize_feed_cb)(app_camera_oversize_handle_t h, void *user);

/* 受限内存大尺寸拍照 —— 缩略图: 用同一份源帧(src_w×src_h)跑一遍 320x240 小链编出缩略图,
 * 并生成含它的 APP1 段存入 ctx 内部缓冲(photo_app1_buf/photo_app1_len)。
 * 必须在本拍照的 app_camera_oversize_begin 之前调用 —— 小链跑完即拆、不与主图链共存,
 * 排前面只是因为 APP1 只在主图 venc 创建时能挂入。要求调用方已按 attr->thumbnail_enable
 * 备好 ctx 内部缩略图缓冲(见 app_camera_take_photo)。
 * attr 传主图那份(与 begin 相同), 用于把 attr->osd 的字号/坐标换算到缩略图坐标系。
 * apply_zoom 必须与主图链一致, 否则缩略图与主图裁剪不符。返回 0 成功。 */
int app_camera_oversize_make_thumb(app_camera_handle_t ctx,
                                   const app_camera_photo_attr_t *attr,
                                   uint16_t src_w, uint16_t src_h,
                                   uint8_t apply_zoom, app_camera_oversize_feed_cb feed_cb,
                                   void *user);

/* 第一段(受限内存大尺寸拍照): 取 sensor 尺寸 / 在线编一张 sensor 尺寸 JPEG 到 RAM */
int app_camera_get_sensor_size(app_camera_handle_t ctx, uint16_t *w, uint16_t *h);
int app_camera_capture_sensor_jpeg(app_camera_handle_t ctx, const app_camera_photo_attr_t *attr,
                                   uint8_t *buf, uint32_t buf_size, uint32_t *out_len);

/* 受限内存大尺寸拍照(编 sensor JPEG + 软解逐 16 行放大), 由 watch 层提供强实现。
 * common 侧为弱实现(默认失败), take_large_photo 调用它; 失败/未提供则回退旧路径。
 * 返回 0 成功。 */
int app_camera_oversize_soft_photo(app_camera_handle_t ctx, const app_camera_photo_attr_t *attr,
                                   uint16_t dst_w, uint16_t dst_h);

/**
 * @brief Callback invoked just before the camera closes a created file.
 * @param fp       Open file handle (cast to FILE* in the callback) — all data
 *                 has been written, fclose is imminent.
 * @param dir_path Directory path (e.g. "DCIM/VIDEO/" or "DCIM/PHOTO/").
 * @param priv     Opaque caller-private pointer set during registration.
 */
typedef void (*app_camera_file_done_cb)(void *fp, const char *dir_path, void *priv);

/**
 * @brief Register a callback to be called when a media file is fully written.
 *        Replaces the old buffer-pointer approach (app_camera_set_last_*_file_buffer).
 * @param handle   Camera handle.
 * @param dir_path Directory path associated with this camera session.
 * @param cb       Callback function (may be NULL to unregister).
 * @param priv     Opaque pointer passed through to cb.
 */
void app_camera_set_file_done_callback(app_camera_handle_t handle,
                                       const char *dir_path,
                                       app_camera_file_done_cb cb,
                                       void *priv);
void app_camera_set_last_video_file_buffer(app_camera_handle_t handle, char *ptr);
void app_camera_set_last_photo_file_buffer(app_camera_handle_t handle, char *ptr);

typedef enum {
    APP_CAMERA_ZOOM_TYPE_DISPLAY = 0,  /* For VI->VPSS->VO path */
    APP_CAMERA_ZOOM_TYPE_ENCODE  = 1,  /* For VI->VPSS->VENC path */
} app_camera_zoom_type_t;

typedef struct {
    uint16_t x_start;    /* crop start x */
    uint16_t y_start;    /* crop start y */
    uint16_t crop_w;     /* crop width */
    uint16_t crop_h;     /* crop height */
} app_camera_zoom_param_t;

app_camera_ret_t app_camera_set_digital_zoom(app_camera_handle_t handle,
        const app_camera_zoom_param_t *param);
app_camera_ret_t app_camera_disable_digital_zoom(app_camera_handle_t handle);

/*
 * 流媒体出流 (VI → VPSS → VENC/JPEG)，把摄像头画面实时送到外部 (RCSP 0x37 等)。
 * 与录像/拍照互斥：调用前相机不应处于录像/拍照状态。
 * 回调运行在出流线程上下文，可能阻塞该线程，回调内不要做耗时操作。
 */
typedef void (*app_camera_stream_media_frame_cb_t)(const uint8_t *data,
        uint32_t len, void *priv);

typedef struct {
    uint16_t width;
    uint16_t height;
    /* 出图帧率。0 = 按 sensor 帧率(查不到时退回默认 15fps)。
     * 超过 sensor 帧率会被收敛到 sensor 帧率; 低于 sensor 帧率时
     * 在 VPSS 通道上做硬件丢帧(dst_fps), 编码器只跑目标帧率。 */
    uint32_t fps;
    uint8_t quality;            /* 0 = 默认 40 */
    uint32_t stream_buf_size;   /* 0 = 默认 64KB */
} app_camera_stream_media_attr_t;

app_camera_ret_t app_camera_stream_media_start(app_camera_handle_t handle,
        const app_camera_stream_media_attr_t *attr,
        app_camera_stream_media_frame_cb_t cb,
        void *priv);
app_camera_ret_t app_camera_stream_media_stop(app_camera_handle_t handle);
int app_camera_stream_media_is_started(app_camera_handle_t handle);

/* 出流实际生效的帧率(已按 sensor 帧率收敛); 未在出流时返回 0。
 * 上层可据此向上报告"本设备实际会按多少帧推流"。 */
uint32_t app_camera_stream_media_get_fps(app_camera_handle_t handle);

/**
 * @brief 查询摄像头源(sensor)的出图参数
 *
 * 数据来自 VI 的 sensor 配置, 需相机已打开且 VI 已建链
 * (即 app_camera_stream_media_start 之后; 出流期间总是可用)。
 *
 * @param width/height/fps 输出参数, 允许传 NULL
 * @return APP_CAMERA_OK 成功; APP_CAMERA_ERR_NOT_READY 相机尚未建链
 */
app_camera_ret_t app_camera_get_video_info(app_camera_handle_t handle,
        uint16_t *width, uint16_t *height, uint32_t *fps);

#endif /* APP_CAMERA_MPI_H */


