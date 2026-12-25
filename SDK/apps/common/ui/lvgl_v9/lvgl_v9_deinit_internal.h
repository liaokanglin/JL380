/**
 * @file lvgl_v9_deinit_internal.h
 * @brief LVGL v9 卸载内部接口（仅 ui 任务实现内部使用，不对外）
 */

#ifndef __LVGL_V9_DEINIT_INTERNAL_H__
#define __LVGL_V9_DEINIT_INTERNAL_H__

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 在 "ui" 任务内执行真正的卸载序列。由 lvgl_main_task 收到 UI_MSG_DEINIT 后调用；
 *        返回后任务循环 break 退出。实现见 lvgl_v9_deinit.c。
 */
void lvgl_ui_teardown_in_task(void);

#ifdef __cplusplus
}
#endif

#endif /* __LVGL_V9_DEINIT_INTERNAL_H__ */
