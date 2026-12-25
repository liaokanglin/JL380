#ifndef __DASHBOARD_I18N_H__
#define __DASHBOARD_I18N_H__

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * dashboard 多国语言：
 *   - lv_i18n 词条表在 generated/i18n/lv_i18n.c（zh_cn / en / ja / ko 四套）；
 *   - 本模块负责：开机从 VM 读回语言、在 app_select 页放置切换按钮、
 *     切语言时设置 locale 并刷新已创建页面的静态文本。
 *
 * 语言值掉电记忆在 VM_ID_DASHBOARD_LANG（见 apps/watch/include/user_cfg_id.h）。
 */

/* jl_gui_init 中、setup_ui() 之前调用：初始化 lv_i18n 语言包 */
void dashboard_i18n_boot(void);

/* custom_init 末尾调用：按 VM 里的语言值生效，并刷新已创建屏的文本 */
void dashboard_i18n_load(void);

/* app_select 页 LOAD 时调用：确保语言切换按钮存在并套用当前语言文本 */
void dashboard_i18n_on_app_select_load(void);

/* 切到下一个语言并持久化（须在 LVGL/ui 任务内调用） */
void dashboard_i18n_cycle(void);

#ifdef __cplusplus
}
#endif

#endif /* __DASHBOARD_I18N_H__ */
