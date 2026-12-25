/**
 * @file lv_port_disp_templ.h
 *
 */

/*Copy this file as "lv_port_disp.h" and set this value to "1" to enable content*/
#if 1

#ifndef LV_PORT_DISP_TEMPL_H
#define LV_PORT_DISP_TEMPL_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#if defined(LV_LVGL_H_INCLUDE_SIMPLE)
#include "lvgl.h"
#else
#include "../../lvgl.h"
#endif

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/
/* Initialize low level display driver */
void lv_port_disp_init(void);

/* Deinitialize low level display driver: 释放帧缓冲、停推屏消费线程。
 * 仅供 LVGL 整体卸载前调用，须在 lv_deinit 内部、display 删除之后执行。 */
void lv_port_disp_deinit(void);

/* Enable updating the screen (the flushing process) when disp_flush() is called by LVGL
 */
void disp_enable_update(void);

/* Disable updating the screen (the flushing process) when disp_flush() is called by LVGL
 */
void disp_disable_update(void);

void lv_port_disp_draw_lcd(const lv_area_t *area, uint8_t *px_map);

u8 lv_jl_lcd_get_need_gxdma(void);
u8 lv_jl_lcd_get_need_gpu_link_dbi(void);

/* 本帧是否按脏区收窄 GPU 输出窗口(走 TOP->GXDMA 且没有 JSTC/GPU-DBI 联动时为真)。
 * 为真时驱动自己做脏区同步、窗口只覆盖脏区, LVGL 那套同步/整屏渲染都要让开。 */
u8 lv_jl_lcd_get_partial_render(void);

/* 旋转角度(LCD_ROTATE_*)。特效内部用它判断坐标基准是否需要与 pitch 分开。 */
u8 lv_jl_lcd_get_rotate(void);

/* 真实可见宽(未 8 对齐, 即 UI 逻辑宽)。仅供坐标计算使用:
 * lcd_align_width 是硬件 pitch 要求的对齐宽, 拿去做分界/镜像会差出对齐量。 */
uint16_t lv_jl_lcd_get_lcd_width(void);

/* 把上一帧的真实脏区并进本帧的 bbox, 并记下本帧的真实脏区供下一帧用。
 * lv_refr.c 合并完本帧脏区后调它, 再调 lv_jl_lcd_align_render_area() 对齐。 */
void lv_jl_lcd_join_prev_dirty(lv_area_t *dirty);

/* 把脏区扩成"映射到物理后落点正好 tile 对齐"的逻辑矩形(按旋转模式做映射, 非旋转时不动)。
 * lv_refr.c 把脏区并成 bbox 后调它, 保证驱动用的渲染窗口和 LVGL 实际渲染的区域一致。 */
void lv_jl_lcd_align_render_area(lv_area_t *area);

/* GPU run 完成回调: GPU 跑完、推屏开始前, 由执行 GPU run 的线程直接调用
 * (单链表=LVGL 线程, 双链表=推屏线程), 每次 run 一次(DIRECT 脏区可能多次)。
 * 回调内禁止调用 LVGL、禁止阻塞; 适合归还 fb/源图、唤醒自己的任务。
 * 需要操作 LVGL 时请唤醒任务后用 lvgl_rpc_post_func() 回 UI 线程。
 * 由 LV_JLGPU_RUN_DONE_CB_EN 控制, 默认关闭(关闭时 register 返回 -1)。 */

typedef void (*lv_jlgpu_run_done_cb_t)(void *user_data);

/* 返回槽位下标(>=0); -1 表示槽位满/参数错/功能未开启。
 * 注册需在 lv_port_disp_init() 之后; 注销后可能还有一次在途回调。 */
int lv_jlgpu_run_done_cb_register(lv_jlgpu_run_done_cb_t cb, void *user_data);
void lv_jlgpu_run_done_cb_unregister(lv_jlgpu_run_done_cb_t cb, void *user_data);

/* 等待 LIST==2 异步渲染线程(_jlgpu_run_disp_cb)排空在飞的渲染任务。
 * 释放被渲染引用过的显示 buffer 前调用: 先删除/停用相关控件, 再调用本函数,
 * 返回后不再有渲染引用, 可安全释放 buffer 或拆显示通路。 */
void lv_jlgpu_run_disp_drain(void);

/* 等待 DBI 空闲(上一帧 tgen_done 已到)。dbi_busy 长期为 1 说明该帧的 tgen_done
 * 丢了(插卡等长时间阻塞/关中断)，此时强制断联动+释放 lcd_sem 恢复，返回后 DBI 可用。
 * 有界(2s)，可在 sys timer 任务里安全调用。息屏清屏前后都要用它，
 * 不能用无界的 lcd_wait_busy()。 */
void lv_jl_lcd_wait_or_recover_stuck(void);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_PORT_DISP_TEMPL_H*/

#endif /*Disable/Enable content*/
