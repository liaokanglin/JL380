/**
 * @file lvgl_v9_deinit.c
 * @brief LVGL v9 整体卸载实现（A1）——真正的卸载序列在 "ui" 任务内执行
 *
 * 卸载顺序（全部在 ui 任务上下文，保证与推屏/渲染线程无竞态）：
 *   1. lv_screen_manage_deinit()      停自动息屏/唤醒刷新定时器
 *   2. app 弱钩子 jl_gui_deinit()      强实现(各方案 ui_action.c)记录当前页号、停
 *                                      业务定时器、注销升级回调、释放音乐 BIP 锁等
 *   3. gui_scr_unload_all(&guider_ui)  逐页 unload_cb：释放 lv_ui_page_* 结构体与页面定时器
 *   4. 释放字体(各方案 free_gui_fonts)  通过弱钩子 jl_gui_free_fonts()
 *   5. lv_port_disp_deinit()          排干在飞帧、停推屏消费线程、释放帧缓冲/ping-pong
 *   6. lv_deinit()                    删 display/indev(→页对象)、draw/jlgpu、jieli(scr_ll/dyn)、内存
 *
 * lv_deinit 内部已经把 jlgpu 单元(含 unit2)、全局 path、互斥/信号量、display 页面对象
 * 全部释放；jieli 部分释放 scr_ll 描述符与 dyn 链表。所以上面 3 只负责"页面私有结构体"
 * (lv_ui_page_*)，不重复释放页对象。
 */

#include "lv_conf.h"
#include "system/includes.h"
#include "lvgl.h"
#include "lv_ui.h"
#include "lcd/lcd_lvgl_api.h"
#include "lvgl_v9_deinit.h"
#include "lvgl_v9_deinit_internal.h"
#include "lv_port_disp.h"
#ifdef CONFIG_VIDEO_CLK_ALONE
#include "clock_manager/clock_manager.h"
#endif

#define LVGL_TASK_NAME  "ui"

/* app 侧强实现可覆盖：
 *   - jl_gui_deinit: 卸载前的业务收尾 + 记录当前页号(B1)。仪表/watch 等方案各自实现。
 *   - jl_gui_free_fonts: 释放本方案动态加载的字库(通常直接调 free_gui_fonts())。
 * 默认弱实现为空，保证其它方案(未接入)也能链接通过。 */
_WEAK_ void jl_gui_deinit(void)
{
}

_WEAK_ void jl_gui_free_fonts(void)
{
}

/* ui 任务内执行真正的卸载序列。返回后由 lvgl_main_task 的任务循环 break 退出。 */
void lvgl_ui_teardown_in_task(void)
{
    printf("[LVGL] ui teardown begin\n");

#ifdef CONFIG_VIDEO_CLK_ALONE
    /* 释放基础时钟请求和触摸锁，保证卸载后可重新初始化 */
    clock_free("ui_show");
    clock_unlock("ui_show");
#endif

    /* 1. 停息屏管理定时器 */
    printf("[LVGL] step1 screen_manage_deinit\n");
    lv_screen_manage_deinit();

    /* 2. 业务层收尾（记录页号、停业务定时器、注销回调、释放模块锁） */
    printf("[LVGL] step2 jl_gui_deinit\n");
    jl_gui_deinit();

    /* 3. 逐页 unload：释放页面私有结构体与页面级定时器。
     *    guider_ui 是 app 侧全局，弱符号引用；其它方案若未定义会链接失败，
     *    因此这里不做强引用，由 jl_gui_deinit 里的方案实现自行调 gui_scr_unload_all。
     *    为了通用，这里不再直接引用 guider_ui。 */

    /* 4. 释放动态字库（方案强实现，默认空） */
    printf("[LVGL] step4 jl_gui_free_fonts\n");
    jl_gui_free_fonts();

    /* 5. 显示层：停推屏消费线程、释放帧缓冲/ping-pong。必须在 lv_deinit 之前，
     *    否则 lv_deinit 释放 display/unit 后消费线程仍持有旧指针会 use-after-free。 */
    printf("[LVGL] step5 lv_port_disp_deinit\n");
    lv_port_disp_deinit();

    /* 5.5 视频显示模块：注销 g_instances 注册表并释放本模块资源。
     *     lv_deinit 会删掉所有 lv 对象(含视频 img)，但不碰本模块静态表；
     *     不清表则重建后 async_flush 用悬空 img_obj 调 lv_obj_invalidate →
     *     CPU0 misalign_err / read hmem excption。必须在 lv_deinit 之前。 */
#if defined(LV_USE_VIDEO_DISP) && LV_USE_VIDEO_DISP
    printf("[LVGL] step5.5 lv_port_video_disp_reset_all\n");
    extern void lv_port_video_disp_reset_all(void);
    lv_port_video_disp_reset_all();
#endif

    /* 6. LVGL 核心卸载：删 display/indev(含页对象)、draw/jlgpu、jieli、内存 */
    printf("[LVGL] step6 lv_deinit begin\n");
    lv_deinit();
    printf("[LVGL] step6 lv_deinit done\n");

    printf("[LVGL] ui teardown done\n");
}
