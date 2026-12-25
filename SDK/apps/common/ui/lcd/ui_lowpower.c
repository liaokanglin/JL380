#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".ui_lowpower.data.bss")
#pragma data_seg(".ui_lowpower.data")
#pragma const_seg(".ui_lowpower.text.const")
#pragma code_seg(".ui_lowpower.text")
#endif

#include "app_config.h"
#include "system/includes.h"
#include "ui_lowpower.h"
#include "lcd_panel_caps.h"
#include "ui_lp_policy.h"
#if TCFG_UI_LP_AUTOTEST && TCFG_UI_LP_STRESS_TEST
#include "ui_api.h"      /* struct touch_event / ui_touch_msg_post */
#include "ui_core.h"     /* ELM_EVENT_TOUCH_* */
#endif

#if TCFG_UI_LOWPOWER_EN

#include "system/timer.h"
#if TCFG_UI_LP_AUTOTEST
#include "power/power_manage.h"
#endif

#if (TCFG_UI_LP_TICK_MS <= 0) || (TCFG_UI_LP_ENTER_DELAY_MS < 0)
#error "TCFG_UI_LP_TICK_MS/TCFG_UI_LP_ENTER_DELAY_MS invalid"
#endif

#define UI_LP_TAG "[UI_LP]"
#define UI_LP_DELAY_CNT     (TCFG_UI_LP_ENTER_DELAY_MS / TCFG_UI_LP_TICK_MS)

/* 测试模式：保持亮屏（把自动息屏推远），与等级轮换解耦 */
#ifndef TCFG_UI_LP_TEST_KEEP_SCREEN_ON
#define TCFG_UI_LP_TEST_KEEP_SCREEN_ON 0
#endif

extern int lcd_sleep_status(void);
extern u8 get_screen_saver_status(void);

static volatile u32 s_last_activity_ms;
static volatile u16 s_idle_cnt;
static volatile u8 s_touch_down;
static volatile u8 s_key_down;
static volatile u8 s_display_on;
static volatile u8 s_inited;
static u16 s_tick_timer;
static volatile u8 s_timer_creating;
#if TCFG_TP_LP_WAKE_EN
static u16 s_up_lost_timer;
#endif
static struct ui_lp_stats s_stats;

#if TCFG_UI_LP_AUTOTEST
/* 自测用 LP target：level 回调把系统低功耗等级压到指定档位，
 * 用于验证 LIGHT_SLEEP/SLEEP/DEEP_SLEEP 下系统都能正常运行。
 * 默认 DEEP_SLEEP，不改变产品行为。 */
static volatile enum LOW_POWER_LEVEL s_test_lp_level = LOW_POWER_MODE_DEEP_SLEEP;

void ui_lp_test_level_set(enum LOW_POWER_LEVEL level)
{
    s_test_lp_level = level;
}

static enum LOW_POWER_LEVEL ui_lp_test_level_query(void)
{
    return s_test_lp_level;
}

REGISTER_LP_TARGET(ui_lp_test_level_target) = {
    .name = "ui_lp_test",
    .level = ui_lp_test_level_query,
};

#if (TCFG_UI_LP_TEST_LEVEL_CYCLE_S > 0)
static u16 s_level_cycle_timer;
static u8 s_level_cycle_idx;

static void ui_lp_test_level_cycle_cb(void *priv)
{
    static const enum LOW_POWER_LEVEL seq[] = {
        LOW_POWER_MODE_LIGHT_SLEEP,
        LOW_POWER_MODE_SLEEP,
        LOW_POWER_MODE_DEEP_SLEEP,
    };
    enum LOW_POWER_LEVEL lv = seq[s_level_cycle_idx];

    (void)priv;
    s_level_cycle_idx++;
    if (s_level_cycle_idx >= (u8)(sizeof(seq) / sizeof(seq[0]))) {
        s_level_cycle_idx = 0;
    }
    ui_lp_test_level_set(lv);
    printf("[UI_LP_TEST] TC=TC-S12 LEVEL=%d period=%ds\n", lv, TCFG_UI_LP_TEST_LEVEL_CYCLE_S);
}
#endif
#endif

static void ui_lp_tick_cb(void *priv)
{
    u16 del_timer = 0;

    (void)priv;
    /* tick 回调与 UI/TP 任务并发访问，临界区只做计数与指针切换，
     * sys_timer_del 放到临界区外。 */
    OS_ENTER_CRITICAL();
    if (s_idle_cnt) {
        s_idle_cnt--;
    }
    if (s_idle_cnt == 0 && s_tick_timer) {
        del_timer = s_tick_timer;
        s_tick_timer = 0;
        s_stats.timer_del_cnt++;
    }
    OS_EXIT_CRITICAL();

    if (del_timer) {
        sys_timer_del(del_timer);
    }
}

static void ui_lp_start_timer(void)
{
    u16 t;

    OS_ENTER_CRITICAL();
    if (s_tick_timer || UI_LP_DELAY_CNT == 0 || s_timer_creating) {
        OS_EXIT_CRITICAL();
        return;
    }
    s_timer_creating = 1;
    OS_EXIT_CRITICAL();

    t = sys_timer_add_2_task(NULL, ui_lp_tick_cb, TCFG_UI_LP_TICK_MS, "ui");

    OS_ENTER_CRITICAL();
    s_timer_creating = 0;
    s_tick_timer = t;
    if (t) {
        s_stats.timer_create_cnt++;
    } else {
        /* 创建失败：清掉倒计时，避免策略被永久拒绝 */
        s_idle_cnt = 0;
    }
    OS_EXIT_CRITICAL();
}

#if TCFG_UI_LP_AUTOTEST && TCFG_UI_LP_STRESS_TEST
/* 定时压力自测：灭屏→亮屏循环 100 次，亮屏时注入一对 TP DOWN/UP。
 * 覆盖：屏保/灭屏流程、TP deinit/init、UI 页面重建、LP 缓进入。 */
static u16 s_stress_timer;
static u16 s_stress_off_cnt;
static void ui_lp_stress_cb(void *priv)
{
    extern void ui_backlight_close(void);
    extern void ui_backlight_open(u8 recover_cur_page);
    (void)priv;

    if (s_display_on) {
        ui_backlight_close();
        s_stress_off_cnt++;
        printf("[STRESS] off cnt=%d\n", s_stress_off_cnt);
    } else {
        struct touch_event ev = {0};

        ui_backlight_open(1);
        ev.event = ELM_EVENT_TOUCH_DOWN;
        ev.x = 8;
        ev.y = 8;
        ui_touch_msg_post(&ev);
        ev.event = ELM_EVENT_TOUCH_UP;
        ui_touch_msg_post(&ev);
        if (s_stress_off_cnt >= 100) {
            sys_timer_del(s_stress_timer);
            s_stress_timer = 0;
            printf("[STRESS] DONE off=%d\n", s_stress_off_cnt);
        }
    }
}
#endif

#if TCFG_UI_LP_AUTOTEST
static void ui_lp_selftest(void)
{
    int pass = 0;
    int fail = 0;
    const struct lcd_panel_caps *caps = lcd_get_panel_caps();

    if (caps) {
        printf("[UI_LP_TEST] TC=TC-S01 RESULT=PASS reason=caps\n");
        pass++;
    } else {
        printf("[UI_LP_TEST] TC=TC-S01 RESULT=FAIL reason=no_caps\n");
        fail++;
    }

    if (caps && (lcd_panel_is_ramless() == caps->ramless)) {
        printf("[UI_LP_TEST] TC=TC-S02 RESULT=PASS reason=ramless_consistent\n");
        pass++;
    } else {
        printf("[UI_LP_TEST] TC=TC-S02 RESULT=FAIL reason=ramless_mismatch\n");
        fail++;
    }

    {
        struct ui_lp_policy_input in = {
            .enabled = 1, .display_on = 1, .ds_hold = 1,
            .elapsed_ms = 1000, .delay_ms = 1000,
        };
        if (ui_lp_policy_allow(&in) == 1) {
            printf("[UI_LP_TEST] TC=TC-S04 RESULT=PASS reason=policy_hold\n");
            pass++;
        } else {
            printf("[UI_LP_TEST] TC=TC-S04 RESULT=FAIL reason=policy_hold\n");
            fail++;
        }
        in.touch_down = 1;
        if (ui_lp_policy_allow(&in) == 0) {
            printf("[UI_LP_TEST] TC=TC-S05 RESULT=PASS reason=policy_touch_busy\n");
            pass++;
        } else {
            printf("[UI_LP_TEST] TC=TC-S05 RESULT=FAIL reason=policy_touch_busy\n");
            fail++;
        }
        in.touch_down = 0;
        in.display_on = 0;
        if (ui_lp_policy_allow(&in) == 1) {
            printf("[UI_LP_TEST] TC=TC-S06 RESULT=PASS reason=policy_display_off\n");
            pass++;
        } else {
            printf("[UI_LP_TEST] TC=TC-S06 RESULT=FAIL reason=policy_display_off\n");
            fail++;
        }
    }

    if (caps && TCFG_UI_LP_TEST_DS_HOLD && !caps->ds_hold_supported) {
        printf("[UI_LP_TEST] TC=TC-S08 RESULT=FAIL reason=test_hold_forced_but_caps_0\n");
        fail++;
    } else {
        printf("[UI_LP_TEST] TC=TC-S08 RESULT=PASS reason=hold_flag\n");
        pass++;
    }

    {
        extern u8 jlgpu_scheduler_is_idle(void) __attribute__((weak));

        /* GPU 空闲门必须真实链接且启动时为空闲 */
        if (jlgpu_scheduler_is_idle && jlgpu_scheduler_is_idle()) {
            printf("[UI_LP_TEST] TC=TC-S10 RESULT=PASS reason=gpu_idle_gate\n");
            pass++;
        } else {
            printf("[UI_LP_TEST] TC=TC-S10 RESULT=FAIL reason=gpu_idle_gate\n");
            fail++;
        }
    }

    {
        const enum LOW_POWER_LEVEL seq[] = {
            LOW_POWER_MODE_LIGHT_SLEEP,
            LOW_POWER_MODE_SLEEP,
            LOW_POWER_MODE_DEEP_SLEEP,
        };
        enum LOW_POWER_LEVEL base;
        u8 ok = 1;
        int i;

        /* 基线可能被 LED 等其它 target 压低，期望值取 min(基线, 请求档) */
        ui_lp_test_level_set(LOW_POWER_MODE_DEEP_SLEEP);
        base = low_power_level();
        for (i = 0; i < (int)(sizeof(seq) / sizeof(seq[0])); i++) {
            enum LOW_POWER_LEVEL expect = (seq[i] < base) ? seq[i] : base;
            ui_lp_test_level_set(seq[i]);
            if (low_power_level() != expect) {
                ok = 0;
            }
        }
        ui_lp_test_level_set(LOW_POWER_MODE_DEEP_SLEEP);
        printf("[UI_LP_TEST] TC=TC-S11 RESULT=%s reason=lp_level_ctrl\n", ok ? "PASS" : "FAIL");
        if (ok) {
            pass++;
        } else {
            fail++;
        }
    }

    printf("[UI_LP_TEST] SUMMARY pass=%d fail=%d total=%d\n", pass, fail, pass + fail);
}
#endif

void ui_lp_init(void)
{
    if (s_inited) {
        return;
    }
    s_inited = 1;
    s_display_on = 1;
    /* 启动后同样要满足缓进入延迟，不能把 last_activity=0 当作已等待满 */
    s_last_activity_ms = jiffies_msec();
#if TCFG_UI_LP_AUTOTEST
    printf("%s boot en=%d ramless=%d delay=%d tick=%d sidebar=%d te_gate=%d tp=%d rdec=%d\n",
           UI_LP_TAG, TCFG_UI_LOWPOWER_EN, lcd_panel_is_ramless(),
           TCFG_UI_LP_ENTER_DELAY_MS, TCFG_UI_LP_TICK_MS,
           TCFG_UI_LP_SIDEBAR_ONDEMAND, TCFG_LCD_LP_TE_GATE_EN,
           TCFG_TP_LP_WAKE_EN, TCFG_RDEC_LP_WAKE_EN);
#endif
    lcd_panel_caps_dump();
#if TCFG_UI_LP_AUTOTEST
    ui_lp_selftest();
#if TCFG_UI_LP_STRESS_TEST
    if (!s_stress_timer) {
        s_stress_timer = sys_timer_add_2_task(NULL, ui_lp_stress_cb, 3000, "ui");
    }
#endif
#if (TCFG_UI_LP_TEST_LEVEL_CYCLE_S > 0) || TCFG_UI_LP_TEST_KEEP_SCREEN_ON
    /* 测试模式保持亮屏：把自动息屏时间推远（不触发屏保/灭屏） */
#if TCFG_UI_SHUT_DOWN_TIME
    {
        extern void ui_set_shut_down_time(u16 time);
        extern void ui_auto_shut_down_modify(void);
        ui_set_shut_down_time(600);
        ui_auto_shut_down_modify();
    }
#endif
#endif
#if (TCFG_UI_LP_TEST_LEVEL_CYCLE_S > 0)
    if (!s_level_cycle_timer) {
        s_level_cycle_timer = sys_timer_add_2_task(NULL, ui_lp_test_level_cycle_cb,
                              TCFG_UI_LP_TEST_LEVEL_CYCLE_S * 1000, "ui");
    }
#endif
#endif
}

void ui_lp_activity_notify(u32 src)
{
    s_last_activity_ms = jiffies_msec();
    s_stats.activity_cnt++;
    if (src == UI_LP_ACT_TOUCH) {
        /* touch down 由 ui_lp_touch_event 单独维护 */
    }
}

void ui_lp_activity_refresh(u32 src)
{
    (void)src;
    /* 熄屏后不再重建节拍 timer（UI_MSG_HIDE 等仍可能调到这里） */
    if (!s_display_on) {
        return;
    }
    s_last_activity_ms = jiffies_msec();
    s_idle_cnt = UI_LP_DELAY_CNT;
    ui_lp_start_timer();
}

#if TCFG_TP_LP_WAKE_EN
static void ui_lp_up_lost_cb(void *priv)
{
    extern void tp_force_release(void) __attribute__((weak));
    extern u32 tp_common_last_alive_ms(void) __attribute__((weak));
    (void)priv;
    s_up_lost_timer = 0;

    /* 超时窗口内仍有有效触摸上报 => 真正的长按，不补 UP，按“剩余时间”续期；
     * 只有 TP 长时间无上报（丢 UP/INT）才兜底释放。 */
    if (s_touch_down && tp_common_last_alive_ms) {
        u32 since = (u32)(jiffies_msec() - tp_common_last_alive_ms());

        if (since < TCFG_TP_UP_LOST_TIMEOUT_MS) {
            s_up_lost_timer = sys_timeout_add(NULL, ui_lp_up_lost_cb,
                                              TCFG_TP_UP_LOST_TIMEOUT_MS - since + 10);
            return;
        }
    }

    if (tp_force_release) {
        tp_force_release();
    }
    /* 看门狗兜底：强制释放后必须清掉 down，否则策略会一直拒绝低功耗 */
    s_touch_down = 0;
}
#endif

void ui_lp_touch_event(u8 down)
{
    s_touch_down = down ? 1 : 0;
    s_last_activity_ms = jiffies_msec();
#if TCFG_TP_LP_WAKE_EN
    if (down) {
        if (!s_up_lost_timer) {
            s_up_lost_timer = sys_timeout_add(NULL, ui_lp_up_lost_cb, TCFG_TP_UP_LOST_TIMEOUT_MS);
        }
    } else if (s_up_lost_timer) {
        sys_timeout_del(s_up_lost_timer);
        s_up_lost_timer = 0;
    }
#endif
}

void ui_lp_set_key_down(u8 down)
{
    s_key_down = down ? 1 : 0;
    s_last_activity_ms = jiffies_msec();
}

void ui_lp_screen_on(void)
{
    s_display_on = 1;
#if (TCFG_UI_LP_TEST_LEVEL_CYCLE_S > 0) || TCFG_UI_LP_TEST_KEEP_SCREEN_ON
    /* 测试模式：UI 参数会在页面初始化时改写息屏时间，这里在每次亮屏重新压回 */
#if TCFG_UI_SHUT_DOWN_TIME
    {
        extern void ui_set_shut_down_time(u16 time);
        extern void ui_auto_shut_down_modify(void);
        ui_set_shut_down_time(600);
        ui_auto_shut_down_modify();
    }
#endif
#endif
#if TCFG_RDEC_LP_WAKE_EN
    {
        extern void rdec_lp_set_enable(u8 enable) __attribute__((weak));
        if (rdec_lp_set_enable) {
            rdec_lp_set_enable(1);
        }
    }
#endif
    ui_lp_activity_refresh(UI_LP_ACT_PAGE);
}

void ui_lp_screen_off(void)
{
    s_display_on = 0;
#if TCFG_RDEC_LP_WAKE_EN
    {
        extern void rdec_lp_set_enable(u8 enable) __attribute__((weak));
        if (rdec_lp_set_enable) {
            rdec_lp_set_enable(0);
        }
    }
#endif
    s_touch_down = 0;
    s_key_down = 0;
#if TCFG_TP_LP_WAKE_EN
    if (s_up_lost_timer) {
        sys_timeout_del(s_up_lost_timer);
        s_up_lost_timer = 0;
    }
#endif
    {
        u16 del_timer = 0;

        OS_ENTER_CRITICAL();
        s_idle_cnt = 0;
        if (s_tick_timer) {
            del_timer = s_tick_timer;
            s_tick_timer = 0;
            s_stats.timer_del_cnt++;
        }
        OS_EXIT_CRITICAL();
        if (del_timer) {
            sys_timer_del(del_timer);
        }
    }
    s_stats.screen_off_cnt++;
}

u8 ui_lp_is_idle(void)
{
    const struct lcd_panel_caps *caps;
    struct ui_lp_policy_input in;
    u32 elapsed;

    if (!s_inited || !s_display_on) {
        return 1;
    }
    if (lcd_sleep_status() || get_screen_saver_status()) {
        return 1;
    }

    caps = lcd_get_panel_caps();
    if (!caps) {
        return 0;
    }

    {
        extern u8 jlgpu_scheduler_is_idle(void) __attribute__((weak));

        /* GPU/DBI 流水线纯查询门：忙时拒绝；此处禁止等待/延时，避免与 LP hook 互锁 */
        if (jlgpu_scheduler_is_idle && !jlgpu_scheduler_is_idle()) {
            return 0;
        }
    }

    elapsed = s_last_activity_ms ? (jiffies_msec() - s_last_activity_ms) : TCFG_UI_LP_ENTER_DELAY_MS;
    in.enabled = 1;
    in.display_on = s_display_on;
    in.ramless = caps->ramless;
    in.ds_hold = caps->ds_hold_supported;
    in.ds_reinit = caps->ds_reinit_supported;
    in.touch_down = s_touch_down;
    in.key_down = s_key_down;
    in.idle_cnt = s_idle_cnt;
    in.elapsed_ms = elapsed;
    in.delay_ms = TCFG_UI_LP_ENTER_DELAY_MS;

    return ui_lp_policy_allow(&in);
}

const struct ui_lp_stats *ui_lp_get_stats(void)
{
    return &s_stats;
}

#else

void ui_lp_init(void)
{
}

void ui_lp_activity_notify(u32 src)
{
    (void)src;
}

void ui_lp_activity_refresh(u32 src)
{
    (void)src;
}

void ui_lp_touch_event(u8 down)
{
    (void)down;
}

void ui_lp_set_key_down(u8 down)
{
    (void)down;
}

void ui_lp_screen_on(void)
{
}

void ui_lp_screen_off(void)
{
}

u8 ui_lp_is_idle(void)
{
    return 0;
}

const struct ui_lp_stats *ui_lp_get_stats(void)
{
    return NULL;
}

#endif
