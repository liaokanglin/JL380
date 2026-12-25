#ifndef _VIDEO_API_H_
#define _VIDEO_API_H_


#include  "generic/includes.h"

/* ---- video_api 编译开关 ----
 * 板载 SPI/DVP 摄像头或 UVC 外接摄像头(方案 A/B)任一启用时, video_api 才编入。
 * 拍照/录像入口以及 get_camera_status() 的所有使用点都必须统一用
 * VIDEO_API_ENABLE 判断, 不能只判断 TCFG_CAMERA_SPI_ENABLE/DVP_ENABLE,
 * 否则 UVC 方案下会出现"按键有打印但相机毫无动作"。
 *
 * 注意: 下面的宏只用于 #if 预处理, 不要写进 C 表达式; 且在 #if 展开时
 * TCFG_VIDEO_* 必须已由 sdk_config.h 定义(本头文件可能先于 app_config.h 被包含,
 * 因此不能在这里给 TCFG_VIDEO_API_UVC_MODE 兜底定义, 否则会与板级配置重定义冲突)。 */
#define VIDEO_API_UVC_MODE_A   1
#define VIDEO_API_UVC_MODE_B   2

#define VIDEO_API_UVC_ENABLE \
    (TCFG_VIDEO_API_UVC_MODE == VIDEO_API_UVC_MODE_A || \
     TCFG_VIDEO_API_UVC_MODE == VIDEO_API_UVC_MODE_B)

#define VIDEO_API_ENABLE \
    (TCFG_VIDEO0_ENABLE && (TCFG_CAMERA_SPI_ENABLE || TCFG_CAMERA_DVP_ENABLE || \
     VIDEO_API_UVC_ENABLE))

/* AI 识图需要 JPEG 图片: 板载 DVP/SPI 或 UVC B 方案(MJPEG)可用。
 * UVC A 方案(H264)拍照存的是原始 IDR(.H26), 不是 JPEG, 不能用于识图。 */
#define VIDEO_API_JPEG_PHOTO_ENABLE \
    (TCFG_VIDEO0_ENABLE && (TCFG_CAMERA_SPI_ENABLE || TCFG_CAMERA_DVP_ENABLE || \
     (VIDEO_API_UVC_ENABLE && TCFG_VIDEO_API_UVC_MODE == VIDEO_API_UVC_MODE_B)))

enum {
    CAMERA_STATE_IDLE = 0,
    CAMERA_STATE_PHOTO,
    CAMERA_STATE_VIDEO,
};

//开始录像
extern void camera_api_record_video();

//拍照or停止录像
extern void camera_api_take_photo_or_stop_rec();

/*
 * AI 识图拍照：只负责拍一张并落盘，不涉及任何 RCSP 交互。
 * on_done 在拍照结束后回调（result: 0 成功, -1 失败；成功时 path 为落盘路径）。
 * 相机忙（正在拍照/录像）时直接以 result=-1 回调。
 */
extern void camera_api_take_photo_ai(void (*on_done)(int result, const char *path));

//停止拍照or停止录像
extern void camera_api_stop_rec_photo();

/*
 * 通知 video_api 系统即将复位/关机。
 * 复位/关机路径不需要把被录像音频挂起的 MIC 还给 KWS，且重开语音识别的
 * clock_free/alloc 会切换系统时钟(停 CPU)，可能把正在播的提示音卡出断续。
 * 必须在调用 camera_api_stop_rec_photo() 之前调用。
 */
extern void video_api_notify_shutdown(void);

//获取摄像头状态
extern u8 get_camera_status();


#endif
