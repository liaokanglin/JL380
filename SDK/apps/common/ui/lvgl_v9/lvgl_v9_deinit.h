/**
 * @file lvgl_v9_deinit.h
 * @brief LVGL v9 整体卸载 / 重初始化接口（A1 完整卸载 + B1 记忆页号）
 *
 * 设计要点：
 *  - 卸载/重初始化全部在 "ui" 任务内执行：lv_port_disp/indev/jlgpu 的静态状态、
 *    推屏消费线程、GPU 上下文都必须在 LVGL 自己的线程上下文里收尾，跨线程操作会
 *    与推屏/渲染竞态。
 *  - 对外线程通过 lvgl_ui_deinit() 投递 UI_MSG_DEINIT 并等待 ui 任务完成、任务退出；
 *    重建由 lvgl_ui_init() 重新 task_create("ui") 完成（见 lvgl_v9_main.c）。
 *  - 当前页号：卸载前由 app 侧(强 jl_gui_deinit)记录，重初始化时 jl_gui_init 读回后
 *    直接切到该页（B1）。
 */

#ifndef __LVGL_V9_DEINIT_H__
#define __LVGL_V9_DEINIT_H__

#include "typedef.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LVGL_TASK_NAME_STR  "ui"

/**
 * @brief 初始化/重新初始化 LVGL：创建(或重建) "ui" 任务，任务内完成 lv_init、disp/indev/fs、
 *        jl_gui_init（含 B1 记忆页号恢复）。首次上电由 app_main 调用；卸载后重新加载也用它。
 *
 * @return 0 成功；<0 失败
 */
int lvgl_ui_init(void);

/**
 * @brief 请求卸载 LVGL（在调用线程上下文发起，内部投递到 "ui" 任务执行真正的卸载序列）。
 *
 * 同步阻塞：等 ui 任务完成卸载并退出后才返回（超时会有打印）。
 * 返回后 LVGL 相关内存（框架/页面/帧缓冲/jlgpu）已释放，"ui" 任务已结束。
 * 下一次 lvgl_ui_init() 即重新初始化。
 *
 * @param timeout_ms 等待 ui 任务完成的最大毫秒数，0 表示用默认(2000ms)
 * @return 0 成功；<0 失败/超时
 */
int lvgl_ui_deinit(uint32_t timeout_ms);

/**
 * @brief "ui" 任务当前是否存活（已初始化且未卸载）。
 * @return 1 存活；0 未启动/已卸载
 */
int lvgl_ui_is_alive(void);

#ifdef __cplusplus
}
#endif

#endif /* __LVGL_V9_DEINIT_H__ */
