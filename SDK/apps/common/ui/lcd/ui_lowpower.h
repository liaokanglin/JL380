#ifndef __UI_LOWPOWER_H__
#define __UI_LOWPOWER_H__

#include "typedef.h"

/*
 * UI 亮屏低功耗策略（JLUI）。
 *
 * 默认 TCFG_UI_LOWPOWER_EN=0：不改变原行为；所有函数可作为空实现。
 * 只做 DEEP_SLEEP：是否放行由 lcd_panel_caps 的 ds_hold/ds_reinit 与
 * GPU/DBI/触摸/按键/动画/缓进入共同决定。
 */

enum ui_lp_activity {
    UI_LP_ACT_TOUCH = BIT(0),
    UI_LP_ACT_KEY   = BIT(1),
    UI_LP_ACT_PAGE  = BIT(2),
    UI_LP_ACT_ANIM  = BIT(3),
    UI_LP_ACT_GPU   = BIT(4),
};

struct ui_lp_stats {
    u32 activity_cnt;
    u32 allow_cnt;
    u32 busy_cnt;
    u32 timer_create_cnt;
    u32 timer_del_cnt;
    u32 screen_off_cnt;
};

void ui_lp_init(void);
void ui_lp_activity_notify(u32 src);       /* 任意上下文/ISR：只写 volatile 时间戳 */
void ui_lp_activity_refresh(u32 src);      /* 仅 UI 任务：刷新计数 + 按需 timer */
void ui_lp_touch_event(u8 down);           /* TP 任务/ISR：只写 volatile */
void ui_lp_set_key_down(u8 down);
void ui_lp_screen_on(void);
void ui_lp_screen_off(void);
u8 ui_lp_is_idle(void);                    /* 纯查询、幂等、无副作用 */
const struct ui_lp_stats *ui_lp_get_stats(void);

#endif
