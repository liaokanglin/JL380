#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".tp_common.data.bss")
#pragma data_seg(".tp_common.data")
#pragma const_seg(".tp_common.text.const")
#pragma code_seg(".tp_common.text")
#endif

#include "app_config.h"
#include "system/includes.h"
#include "gpio.h"
#include "ui/ui_api.h"
#include "tp_api.h"
#include "tp_drive.h"
#include "tp_i2c.h"
#include "tp_common.h"

#if TCFG_TOUCH_PANEL_ENABLE
__attribute__((weak)) const int touch_move_fliter_distance = 3;
#endif

#if TCFG_TP_COMMON_EN && TCFG_TOUCH_PANEL_ENABLE

#if defined(CONFIG_LVGL_UI_ENABLE) && CONFIG_LVGL_UI_ENABLE
#define TP_UI_BACKEND_LVGL 1
#if defined(CONFIG_LV84_ENABLE) && CONFIG_LV84_ENABLE
#error "TP common supports LVGL v9 only"
#elif !(defined(CONFIG_LV9_ENABLE) && CONFIG_LV9_ENABLE)
#error "TP common requires CONFIG_LV9_ENABLE=1"
#endif
#include "ui/lcd/lcd_drive.h"
#elif defined(CONFIG_JL_UI_ENABLE) && CONFIG_JL_UI_ENABLE
#define TP_UI_BACKEND_JLUI 1
#if TCFG_TP_LP_WAKE_EN && TCFG_UI_LOWPOWER_EN
#include "ui/lcd/ui_lowpower.h"
#endif
#else
#error "TP common requires JLUI or LVGL"
#endif

enum {
    TP_COMMON_STOP = 0,
    TP_COMMON_IDLE,
    TP_COMMON_RUN,
};

#define TP_TKE_NUM 3

struct tp_tke_point {
    u16 x;
    u16 y;
};

static OS_SEM s_tp_sem;
static volatile u8 s_tp_step = TP_COMMON_STOP;
static volatile u8 s_tp_stop_req;
static u8 s_tp_task_started;
static volatile u8 s_tp_wakeup_pending;
static u8 s_tp_err_cnt;
static volatile u8 s_tp_process_busy;
static volatile u32 s_tp_last_alive_ms;
static volatile u8 s_force_release_req;
static struct tp_config s_cfg;
static u16 s_move_filter;

#if TCFG_UI_LP_AUTOTEST
static u32 s_tp_recover_cnt;
static u8 s_tp_test_no_recover;
#endif

#if TCFG_TP_LP_WAKE_EN
static u8 s_tp_p33_inited;
static volatile u32 s_tp_p33_wake_cnt;

static void tp_common_p33_wakeup_callback(P33_IO_WKUP_EDGE edge)
{
    (void)edge;
    s_tp_wakeup_pending = 1;
    os_sem_set(&s_tp_sem, 0);
    os_sem_post(&s_tp_sem);
}

static struct _p33_io_wakeup_config s_tp_p33_cfg = {
    .pullup_down_mode = PORT_INPUT_PULLUP_10K,
    .edge = FALLING_EDGE,
    .filter = PORT_FLT_DISABLE,
    .callback = tp_common_p33_wakeup_callback,
};
#endif

static void tp_common_irq_callback(enum gpio_port port, u32 pin, enum gpio_irq_edge edge)
{
    (void)port;
    (void)pin;
    (void)edge;
    os_sem_set(&s_tp_sem, 0);
    os_sem_post(&s_tp_sem);
}

static struct gpio_irq_config_st s_tp_irq_cfg = {
    .pin = NO_CONFIG_PORT,
    .irq_edge = PORT_IRQ_EDGE_FALL,
    .callback = tp_common_irq_callback,
    .irq_priority = 3,
};

#if TP_UI_BACKEND_JLUI
static u8 s_j_state = ELM_EVENT_TOUCH_UP;
static u8 s_j_down_cnt;
static int s_j_first_x, s_j_first_y;
static int s_j_last_x, s_j_last_y;
static u8 s_j_move_flag;
static int s_tp_last_x, s_tp_last_y;
static struct tp_tke_point s_j_tke[TP_TKE_NUM];
static u32 s_j_energy_t_ms;
static u8 s_ui_locked;

void tp_ui_lock_begin(void)
{
    u8 ret;
    extern u8 ui_auto_shut_down_disable(void) __attribute__((weak));
    ret = ui_auto_shut_down_disable ? ui_auto_shut_down_disable() : 0;
    if (ret) {
        s_ui_locked = 1;
    }
}

void tp_ui_lock_end(void)
{
    extern void ui_auto_shut_down_enable(void) __attribute__((weak));
    if (s_ui_locked) {
        s_ui_locked = 0;
        if (ui_auto_shut_down_enable) {
            ui_auto_shut_down_enable();
        }
    }
}

static void tp_norm(int raw_x, int raw_y, int *x, int *y)
{
    int px = raw_x;
    int py = raw_y;

    if (s_cfg.sw_x_y) {
        int t = px;
        px = py;
        py = t;
    }
    if (px < 0) {
        px = 0;
    }
    if (px > s_cfg.vk_x - 1) {
        px = s_cfg.vk_x - 1;
    }
    if (py < 0) {
        py = 0;
    }
    if (py > s_cfg.vk_y - 1) {
        py = s_cfg.vk_y - 1;
    }
    if (s_cfg.x_mirror) {
        px = s_cfg.vk_x - px - 1;
    }
    if (s_cfg.y_mirror) {
        py = s_cfg.vk_y - py - 1;
    }
    *x = px;
    *y = py;
}

static void jlui_post(int event, int x, int y, int has_energy)
{
    struct touch_event ev = {0};
    ev.event = event;
    ev.x = x;
    ev.y = y;
    ev.has_energy = has_energy;
    TP_DBG("JLUI ev=%d x=%d y=%d he=%d", event, x, y, has_energy);
    ui_touch_msg_post(&ev);
}

static void jlui_tke_start(int x, int y)
{
    memcpy(&s_j_tke[0], &s_j_tke[1], sizeof(s_j_tke[0]) * (TP_TKE_NUM - 1));
    s_j_tke[TP_TKE_NUM - 1].x = x;
    s_j_tke[TP_TKE_NUM - 1].y = y;
}

static void jlui_tke_stop(int x, int y, struct touch_event *up)
{
    struct touch_event ev = {0};
    int tke_x = 0;
    int tke_y = 0;
    u8 xdir, ydir;
    int i;

    (void)x;
    (void)y;
    for (i = 0; i < TP_TKE_NUM - 1; i++) {
        if (s_j_tke[i].x == 0xffff || s_j_tke[i].y == 0xffff) {
            continue;
        }
        int dx = (int)s_j_tke[i + 1].x - (int)s_j_tke[i].x;
        int dy = (int)s_j_tke[i + 1].y - (int)s_j_tke[i].y;
        if (abs(tke_x) < abs(dx)) {
            tke_x = dx;
        }
        if (abs(tke_y) < abs(dy)) {
            tke_y = dy;
        }
    }
    if (abs(tke_x) >= s_cfg.energy_xdistance || abs(tke_y) >= s_cfg.energy_ydistance) {
        up->has_energy = 1;
        ui_touch_msg_post(up);
        if (abs(tke_x) < s_cfg.energy_xdistance) {
            tke_x = 0;
        }
        if (abs(tke_y) < s_cfg.energy_ydistance) {
            tke_y = 0;
        }
        xdir = (tke_x < 0) ? 1 : 2;
        ydir = (tke_y < 0) ? 1 : 2;
        ev.event = ELM_EVENT_TOUCH_ENERGY;
        ev.x = (tke_x << 16) | (s_j_energy_t_ms & 0xffff);
        ev.y = (tke_y << 16) | (ydir << 8) | (xdir & 0xff);
        TP_DBG("ENERGY dx=%d dy=%d t=%d xdir=%d ydir=%d",
               tke_x, tke_y, s_j_energy_t_ms, xdir, ydir);
        ui_touch_msg_post(&ev);
    } else {
        ui_touch_msg_post(up);
    }
    memset(s_j_tke, 0xff, sizeof(s_j_tke));
}

static void jlui_process(const struct tp_point *pt)
{
    if (pt->pressed) {
        int x, y;
        tp_norm(pt->x, pt->y, &x, &y);
        s_tp_last_x = x;
        s_tp_last_y = y;
        if (s_j_state == ELM_EVENT_TOUCH_DOWN &&
            x >= s_j_first_x - s_cfg.hold_move_tolerance &&
            x <= s_j_first_x + s_cfg.hold_move_tolerance &&
            y >= s_j_first_y - s_cfg.hold_move_tolerance &&
            y <= s_j_first_y + s_cfg.hold_move_tolerance) {
            if (++s_j_down_cnt < s_cfg.hold_count) {
                return;
            }
            s_j_down_cnt = 0;
            s_j_state = ELM_EVENT_TOUCH_HOLD;
            jlui_post(s_j_state, x, y, 0);
            return;
        }
        if (s_j_state != ELM_EVENT_TOUCH_UP) {
            int xm = abs(x - s_j_first_x);
            int ym = abs(y - s_j_first_y);
            if (s_move_filter > 0 &&
                (xm * xm + ym * ym) <= (s_move_filter * s_move_filter)) {
                return;
            }
            s_j_last_x = x;
            s_j_last_y = y;
            if (!s_j_move_flag &&
                (xm >= s_cfg.vk_x_move || ym >= s_cfg.vk_y_move) &&
                abs(xm - ym) >= s_cfg.vk_x_y_diff) {
                if (xm > ym) {
                    if (x > s_j_first_x) {
                        if (s_cfg.single_sliding == 0 || ym < s_cfg.single_sliding) {
                            s_j_state = ELM_EVENT_TOUCH_R_MOVE;
                        }
                    } else {
                        s_j_state = ELM_EVENT_TOUCH_L_MOVE;
                    }
                } else {
                    if (y > s_j_first_y) {
                        s_j_state = ELM_EVENT_TOUCH_D_MOVE;
                    } else {
                        s_j_state = ELM_EVENT_TOUCH_U_MOVE;
                    }
                }
                s_j_move_flag = 1;
            } else {
                if (x == s_j_first_x && y == s_j_first_y) {
                    return;
                }
                s_j_state = ELM_EVENT_TOUCH_MOVE;
            }
            jlui_tke_start(x, y);
        } else {
            s_j_state = ELM_EVENT_TOUCH_DOWN;
            s_j_first_x = x;
            s_j_first_y = y;
            s_j_last_x = x;
            s_j_last_y = y;
            s_j_move_flag = 0;
            jlui_tke_start(x, y);
        }
        jlui_post(s_j_state, x, y, 0);
    } else {
        struct touch_event up = {0};
        int x, y;
        if (s_j_state == ELM_EVENT_TOUCH_UP) {
            return;
        }
        tp_norm(pt->x, pt->y, &x, &y);
        s_j_state = ELM_EVENT_TOUCH_UP;
        s_j_down_cnt = 0;
        up.event = ELM_EVENT_TOUCH_UP;
        up.x = x;
        up.y = y;
        jlui_tke_stop(x, y, &up);
    }
}

static void tp_force_release_impl(void)
{
    struct touch_event t = {0};
    if (s_j_state == ELM_EVENT_TOUCH_UP) {
        return;
    }
    if (get_screen_saver_status()) {
        return;
    }
    s_j_state = ELM_EVENT_TOUCH_UP;
    s_j_down_cnt = 0;
    t.event = ELM_EVENT_TOUCH_UP;
    t.x = s_tp_last_x;
    t.y = s_tp_last_y;
    TP_DBG("JLUI force_release UP x=%d y=%d", t.x, t.y);
    ui_touch_msg_post(&t);
    memset(s_j_tke, 0xff, sizeof(s_j_tke));
}

#elif TP_UI_BACKEND_LVGL

static struct {
    int32_t x;
    int32_t y;
    u8 state;
} s_lvgl_data;
static int32_t s_lvgl_last_x;
static int32_t s_lvgl_last_y;
static u8 s_lvgl_have_last;
static u8 s_lvgl_retry_pending;

void tp_ui_lock_begin(void)
{
}

void tp_ui_lock_end(void)
{
}

void get_touch_x_y_status(int32_t *x, int32_t *y, uint8_t *status)
{
    if (x) {
        *x = s_lvgl_data.x;
    }
    if (y) {
        *y = s_lvgl_data.y;
    }
    if (status) {
        *status = s_lvgl_data.state;
    }
}

__attribute__((weak)) int lcd_touch_interrupt_event(const char *tp_task_name,
        int32_t x, int32_t y, uint8_t status)
{
    (void)tp_task_name;
    (void)x;
    (void)y;
    (void)status;
    return 0;
}

static void tp_lvgl_set_sample(const struct tp_point *pt)
{
    int x = pt->x;
    int y = pt->y;
    int32_t ox, oy;
    u8 state = pt->pressed ? 1 : 0;
    int notify = 0;
    struct lcd_info lcdinfo = {0};

    if (s_cfg.sw_x_y) {
        int t = x;
        x = y;
        y = t;
    }
    if (x < 0) {
        x = 0;
    }
    if (x > s_cfg.vk_x - 1) {
        x = s_cfg.vk_x - 1;
    }
    if (y < 0) {
        y = 0;
    }
    if (y > s_cfg.vk_y - 1) {
        y = s_cfg.vk_y - 1;
    }
    if (s_cfg.lvgl_rotate) {
        lcd_drv_get_info(&lcdinfo);
        if (lcdinfo.rotate == LCD_ROTATE_90) {
            ox = y;
            oy = (s_cfg.vk_x - 1) - x;
            x = ox;
            y = oy;
        } else if (lcdinfo.rotate == LCD_ROTATE_270) {
            ox = (s_cfg.vk_y - 1) - y;
            oy = x;
            x = ox;
            y = oy;
        }
    }
    if (state) {
        s_lvgl_last_x = x;
        s_lvgl_last_y = y;
        s_lvgl_have_last = 1;
        s_lvgl_data.x = x;
        s_lvgl_data.y = y;
        s_lvgl_data.state = 1;
    } else {
        s_lvgl_data.x = s_lvgl_have_last ? s_lvgl_last_x : 0;
        s_lvgl_data.y = s_lvgl_have_last ? s_lvgl_last_y : 0;
        s_lvgl_data.state = 0;
    }
    notify = lcd_touch_interrupt_event("touch_task", s_lvgl_data.x, s_lvgl_data.y,
                                       s_lvgl_data.state);
    TP_DBG("LVGL x=%d y=%d state=%d notify=%d",
           (int)s_lvgl_data.x, (int)s_lvgl_data.y, s_lvgl_data.state, notify);
    if (notify == 0) {
        s_lvgl_retry_pending = 0;
    } else if (s_lvgl_data.state) {
        s_lvgl_retry_pending = 1;
    }
}

static void tp_force_release_impl(void)
{
    s_lvgl_data.state = 0;
    s_lvgl_retry_pending = 0;
}

#endif

static void tp_common_handle_point(const struct tp_point *pt)
{
#if TP_UI_BACKEND_JLUI
    jlui_process(pt);
#else
    tp_lvgl_set_sample(pt);
#endif
}

void tp_force_release(void)
{
    if (!tp_common_task_started()) {
        tp_force_release_impl();
        return;
    }
    s_force_release_req = 1;
    os_sem_set(&s_tp_sem, 0);
    os_sem_post(&s_tp_sem);
}

u32 tp_common_last_alive_ms(void)
{
    return s_tp_last_alive_ms;
}

void tp_common_reset_input_state(u8 keep_last)
{
#if TP_UI_BACKEND_JLUI
    (void)keep_last;
    s_j_state = ELM_EVENT_TOUCH_UP;
    s_j_down_cnt = 0;
    s_j_first_x = 0;
    s_j_first_y = 0;
    s_j_last_x = 0;
    s_j_last_y = 0;
    s_j_move_flag = 0;
    s_tp_last_x = 0;
    s_tp_last_y = 0;
    memset(s_j_tke, 0xff, sizeof(s_j_tke));
#else
    s_lvgl_data.state = 0;
    s_lvgl_retry_pending = 0;
    if (!keep_last) {
        s_lvgl_data.x = 0;
        s_lvgl_data.y = 0;
        s_lvgl_last_x = 0;
        s_lvgl_last_y = 0;
        s_lvgl_have_last = 0;
    }
#endif
    s_tp_err_cnt = 0;
}

static void tp_common_process_result(int ret)
{
    const struct tp_drive *drv;

    if (ret >= 0) {
        s_tp_err_cnt = 0;
        return;
    }
    if (++s_tp_err_cnt < 3) {
        return;
    }
    s_tp_err_cnt = 0;
    drv = tp_get_drive();
    if (!drv) {
        return;
    }
#if TCFG_UI_LP_AUTOTEST
    s_tp_recover_cnt++;
    if (s_tp_test_no_recover) {
        return;
    }
#endif
    TP_DBG_RECOVER("[TP] i2c recover");
#if TCFG_UI_LP_AUTOTEST
    TP_DBG_RECOVER("[TP_LP] i2c recover");
#endif
    TP_DBG_RECOVER("[TP_DBG] recover step=release");
    tp_force_release_impl();
    TP_DBG_RECOVER("[TP_DBG] recover step=i2c_reset");
    tp_i2c_reset();
    TP_DBG_RECOVER("[TP_DBG] recover step=reset");
    if (drv->reset) {
        drv->reset();
    }
    TP_DBG_RECOVER("[TP_DBG] recover step=hw_recover");
    if (drv->hw_recover) {
        (void)drv->hw_recover();
    }
    tp_common_reset_input_state(1);
    s_tp_err_cnt = 0;
    TP_DBG_RECOVER("[TP_DBG] recover step=done");
}

static void tp_common_task(void *priv)
{
    const struct tp_drive *drv = tp_get_drive();
    (void)priv;

    while (1) {
        int timeout = 0;
        int sem_ret;
        u8 do_read;

        s_tp_step = TP_COMMON_IDLE;
#if TP_UI_BACKEND_LVGL
        if (s_lvgl_retry_pending) {
            timeout = 2;
        }
#endif
        sem_ret = os_sem_pend(&s_tp_sem, timeout);
        s_tp_process_busy = 1;
        if (s_tp_stop_req) {
            s_tp_process_busy = 0;
            while (1) {
                os_sem_pend(&s_tp_sem, 0);
            }
        }
        s_tp_step = TP_COMMON_RUN;
        if (s_tp_wakeup_pending) {
            s_tp_wakeup_pending = 0;
#if TCFG_TP_LP_WAKE_EN
            s_tp_p33_wake_cnt++;
            TP_DBG("p33 wake cnt=%u", (unsigned)s_tp_p33_wake_cnt);
#endif
        }
        if (s_force_release_req) {
            s_force_release_req = 0;
            tp_force_release_impl();
        }
        do_read = (sem_ret == 0) || (timeout == 2);
        if (do_read && drv) {
            struct tp_point pt = {0};
            int ret = drv->read_point ? drv->read_point(&pt) : TP_CHECK_IOERR;
            if (ret >= 0) {
                s_tp_last_alive_ms = jiffies_msec();
            }
            if (ret == 1) {
                tp_common_handle_point(&pt);
            } else if (ret == 0) {
#if TP_UI_BACKEND_LVGL
                s_lvgl_retry_pending = 0;
#endif
            }
            tp_common_process_result(ret);
        }
        s_tp_process_busy = 0;
    }
}

int tp_common_post_event(struct touch_event *e)
{
    if (!e) {
        return -1;
    }
#if TP_UI_BACKEND_JLUI
    return ui_touch_msg_post(e);
#else
    return -1;
#endif
}

u8 tp_common_task_started(void)
{
    return s_tp_task_started;
}

void tp_common_start(void)
{
    u8 port;
    u16 pin;

    if (s_tp_task_started || !tp_get_drive()) {
        return;
    }
    s_cfg = tp_get_drive()->config;
    if (s_cfg.tp_fps == 0) {
        s_cfg.tp_fps = 60;
    }
#if TP_UI_BACKEND_JLUI
    s_j_energy_t_ms = 1000000 / s_cfg.tp_fps / 1000;
#endif
    if (s_cfg.use_global_move_filter) {
        s_move_filter = (u16)(*(const volatile int *)&touch_move_fliter_distance);
    } else {
        s_move_filter = s_cfg.move_filter_distance;
    }
    TP_DBG("cfg move_filter=%d", s_move_filter);

    os_sem_create(&s_tp_sem, 0);
    if (TCFG_TP_INT_IO != NO_CONFIG_PORT) {
        port = TCFG_TP_INT_IO / IO_GROUP_NUM;
        pin = BIT(TCFG_TP_INT_IO % IO_GROUP_NUM);
        s_tp_irq_cfg.pin = pin;
        gpio_set_mode(IO_PORT_SPILT(TCFG_TP_INT_IO), PORT_INPUT_PULLUP_10K);
        gpio_irq_config(port, &s_tp_irq_cfg);
    }
#if TCFG_TP_LP_WAKE_EN
    if (TCFG_TP_INT_IO != NO_CONFIG_PORT) {
        if (!s_tp_p33_inited) {
            s_tp_p33_cfg.gpio = TCFG_TP_INT_IO;
            p33_io_wakeup_port_init(&s_tp_p33_cfg);
            s_tp_p33_inited = 1;
        }
        p33_io_wakeup_enable(TCFG_TP_INT_IO, 1);
    }
#endif
    s_tp_stop_req = 0;
    s_tp_wakeup_pending = 0;
    s_tp_process_busy = 0;
    s_force_release_req = 0;
    s_tp_step = TP_COMMON_IDLE;
    s_tp_task_started = 1;
    tp_common_reset_input_state(0);
    task_create(tp_common_task, NULL, "touch_task");
}

void tp_common_stop(void)
{
    u32 i;

    if (!s_tp_task_started) {
        return;
    }
    s_tp_stop_req = 1;
    for (i = 0; i < 1000 && s_tp_process_busy; i++) {
        os_time_dly(1);
    }
    if (s_tp_process_busy) {
        printf("[TP] stop busy timeout\n");
    }
    s_tp_wakeup_pending = 0;
#if TCFG_TP_LP_WAKE_EN
    if (s_tp_p33_inited && TCFG_TP_INT_IO != NO_CONFIG_PORT) {
        p33_io_wakeup_enable(TCFG_TP_INT_IO, 0);
    }
#endif
    if (TCFG_TP_INT_IO != NO_CONFIG_PORT) {
        gpio_irq_deinit(IO_PORT_SPILT(TCFG_TP_INT_IO));
    }
    task_kill("touch_task");
    os_sem_del(&s_tp_sem, OS_DEL_ALWAYS);
    s_tp_task_started = 0;
    s_tp_process_busy = 0;
    s_tp_step = TP_COMMON_IDLE;
    tp_common_reset_input_state(0);
}

u8 tp_common_is_idle(void)
{
    return !s_tp_process_busy;
}

static u8 tp_idle_query(void)
{
    if (tp_is_initializing()) {
        return 0;
    }
    if (!tp_get_drive() || !tp_is_active()) {
        return 1;
    }
#if TP_UI_BACKEND_JLUI && TCFG_TP_LP_WAKE_EN && TCFG_UI_LOWPOWER_EN
    if (s_cfg.lp_use_ui_idle) {
        return ui_lp_is_idle();
    }
#endif
    return 0;
}

REGISTER_LP_TARGET(tp_lp_target) = {
    .name = "tp",
    .is_idle = tp_idle_query,
};

#if TCFG_UI_LP_AUTOTEST
void tp_common_cycle_selftest(void)
{
    u8 pass = 1;
    int i;

    for (i = 0; i < 3; i++) {
        tp_deinit();
        if (s_tp_task_started) {
            pass = 0;
        }
        tp_init();
        if (!s_tp_task_started) {
            pass = 0;
        }
    }
    printf("[TP_LP_TEST] TC=TC-S09 RESULT=%s reason=deinit_init_x3\n", pass ? "PASS" : "FAIL");
}

void tp_common_i2c_recover_selftest(void)
{
    u32 before = s_tp_recover_cnt;
    u8 pass;

    s_tp_test_no_recover = 1;
    tp_common_process_result(-1);
    tp_common_process_result(-1);
    tp_common_process_result(-1);
    s_tp_test_no_recover = 0;
    pass = (s_tp_recover_cnt == before + 1) && (s_tp_err_cnt == 0);
    printf("[TP_LP_TEST] TC=TC-S13 RESULT=%s reason=i2c_recover_stair\n", pass ? "PASS" : "FAIL");
}
#endif

#endif /* TCFG_TP_COMMON_EN && TCFG_TOUCH_PANEL_ENABLE */
