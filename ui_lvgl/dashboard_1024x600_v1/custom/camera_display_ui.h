#ifndef CAMERA_DISPLAY_UI_H
#define CAMERA_DISPLAY_UI_H

/**
 * @file camera_display_ui.h
 * @brief 摄像头推屏到LVGL的注册/卸载接口
 *
 * 使用示例:
 *   // 在进入摄像头屏幕时:
 *   camera_display_ui_init(1024, 600, 0, 0);
 *
 *   // 在退出摄像头屏幕时:
 *   camera_display_ui_deinit();
 */

#include <stdint.h>
#include "app_camera_mpi.h"

/**
 * @brief 初始化摄像头推屏
 * @param width   显示区域宽度
 * @param height  显示区域高度
 * @param x       显示区域左上角 X 坐标
 * @param y       显示区域左上角 Y 坐标
 * @return 0 成功, 负数失败
 */
int camera_display_ui_init(int width, int height, int x, int y);

/**
 * @brief 初始化摄像头推屏, 同时指定 UVC 采集分辨率
 * @param width   显示区域宽度
 * @param height  显示区域高度
 * @param x       显示区域左上角 X 坐标
 * @param y       显示区域左上角 Y 坐标
 * @param uvc_w   UVC 采集宽度, 0 表示用默认值(1280x720)
 * @param uvc_h   UVC 采集高度, 0 表示用默认值(1280x720)
 * @return 0 成功, 负数失败
 *
 * 分辨率必须在数据源打开(display_start)之前设定, 所以只能由 init 传入。
 * 仅在 UVC 源生效, DVP 源忽略。
 */
int camera_display_ui_init_ex(int width, int height, int x, int y,
                              int uvc_w, int uvc_h);

/**
 * @brief 获取当前摄像头句柄
 * @return 句柄; 未激活时为 NULL
 *
 * 供应用层调用 app_camera_take_photo / app_camera_rec_start 等接口。
 */
app_camera_handle_t camera_display_ui_get_handle(void);

/**
 * @brief 卸载摄像头推屏, 释放所有资源
 */
void camera_display_ui_deinit(void);

/**
 * @brief 查询摄像头推屏是否已激活
 * @return 1=已激活, 0=未激活
 */
int camera_display_ui_is_active(void);

/**
 * @brief 查询当前预览是否来自 USB UVC 摄像头
 * @return 1=UVC 源, 0=DVP 源或未激活
 *
 * 用于热插拔时判断是否需要重建预览; 与 camera_display_ui_is_active() 配合使用。
 */
int camera_display_ui_is_uvc(void);

#endif /* CAMERA_DISPLAY_UI_H */
