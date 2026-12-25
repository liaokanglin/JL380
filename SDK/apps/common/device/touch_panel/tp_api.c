#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".tp_api.data.bss")
#pragma data_seg(".tp_api.data")
#pragma const_seg(".tp_api.text.const")
#pragma code_seg(".tp_api.text")
#endif

#include "app_config.h"
#include "system/includes.h"
#include "gpio.h"
#include "tp_api.h"
#include "tp_drive.h"
#include "tp_i2c.h"
#include "tp_common.h"
#include <errno.h>

#if TCFG_TP_COMMON_EN && TCFG_TOUCH_PANEL_ENABLE

static const struct tp_drive *s_tp_drive;
static const struct tp_drive *s_tp_hint;
static volatile u8 s_tp_running;
static volatile u8 s_tp_sleeping;
static volatile u8 s_tp_initializing;
static OS_MUTEX s_api_mutex;
static u8 s_api_mutex_inited;

static void tp_api_lock(void)
{
    if (!s_api_mutex_inited) {
        os_mutex_create(&s_api_mutex);
        s_api_mutex_inited = 1;
    }
    os_mutex_pend(&s_api_mutex, 0);
}

static void tp_api_unlock(void)
{
    os_mutex_post(&s_api_mutex);
}

static void tp_pin_highz(int pin)
{
    if (pin != NO_CONFIG_PORT) {
        gpio_set_mode(IO_PORT_SPILT(pin), PORT_HIGHZ);
    }
}

static void tp_pin_pullup(int pin)
{
    if (pin != NO_CONFIG_PORT) {
        gpio_set_mode(IO_PORT_SPILT(pin), PORT_INPUT_PULLUP_10K);
    }
}

static void tp_pins_highz(void)
{
    tp_pin_highz(TCFG_TP_RESET_IO);
    tp_pin_highz(TCFG_TP_INT_IO);
}

static int tp_exit_sleep_locked(void);

static int tp_select_drive(void)
{
    const struct tp_drive *order[TP_MAX_DRIVES];
    int res[TP_MAX_DRIVES];
    u32 count = tp_drive_count();
    u32 i, j;

    if (count == 0 || count > TP_MAX_DRIVES) {
        tp_pins_highz();
        TP_DBG("no tp found");
        return -ENODEV;
    }
    if (tp_i2c_init() != 0) {
        tp_pins_highz();
        TP_DBG("no tp found (i2c init)");
        return -EIO;
    }
    for (i = 0; i < count; i++) {
        order[i] = &tp_device_begin[i];
    }
    for (i = 1; i < count; i++) {
        const struct tp_drive *cur = order[i];
        j = i;
        while (j > 0 && order[j - 1]->probe_priority > cur->probe_priority) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = cur;
    }
    if (s_tp_hint) {
        for (i = 0; i < count; i++) {
            if (order[i] == s_tp_hint) {
                for (j = i; j > 0; j--) {
                    order[j] = order[j - 1];
                }
                order[0] = s_tp_hint;
                break;
            }
        }
    }
    for (i = 0; i < count; i++) {
        const struct tp_drive *drv = order[i];
        TP_DBG("probe %s reset", drv->name);
        if (drv->reset) {
            drv->reset();
        }
        res[i] = drv->check_id ? drv->check_id() : TP_CHECK_IOERR;
        TP_DBG("probe %s check_id ret=%d", drv->name, res[i]);
        if (res[i] == TP_CHECK_OK) {
            s_tp_drive = drv;
            return 0;
        }
        if (res[i] == TP_CHECK_IOERR) {
            tp_i2c_reset();
        }
    }
    for (i = 0; i < count; i++) {
        const struct tp_drive *drv = order[i];
        u8 need = (res[i] == TP_CHECK_MISMATCH) ||
                  (res[i] == TP_CHECK_UNKNOWN_ID) ||
                  (res[i] == TP_CHECK_IOERR && drv->config.recover_on_ioerr);
        int ret;
        if (!need || !drv->probe_recover) {
            continue;
        }
        TP_DBG("probe %s recover", drv->name);
        if (drv->reset) {
            drv->reset();
        }
        ret = drv->probe_recover();
        TP_DBG("probe %s recover ret=%d", drv->name, ret);
        if (ret == TP_CHECK_OK) {
            s_tp_drive = drv;
            return 0;
        }
        tp_i2c_reset();
    }
    tp_i2c_deinit();
    tp_pins_highz();
    TP_DBG("no tp found");
    return -ENODEV;
}

int tp_init(void)
{
    int ret;

    tp_api_lock();
    if (s_tp_running) {
        if (s_tp_sleeping) {
            ret = tp_exit_sleep_locked();
            tp_api_unlock();
            return ret;
        }
        tp_api_unlock();
        return 0;
    }
    s_tp_sleeping = 0;
    s_tp_initializing = 1;
    if (!s_tp_drive) {
        ret = tp_select_drive();
        if (ret) {
            s_tp_initializing = 0;
            tp_api_unlock();
            return ret;
        }
    }
    if (s_tp_drive->hw_init) {
        ret = s_tp_drive->hw_init();
        if (ret < 0) {
            if (s_tp_drive->hw_deinit) {
                s_tp_drive->hw_deinit();
            }
            tp_i2c_deinit();
            tp_pins_highz();
            if (s_tp_hint == s_tp_drive) {
                s_tp_hint = NULL;
            }
            s_tp_drive = NULL;
            s_tp_initializing = 0;
            tp_api_unlock();
            return -EIO;
        }
    }
    s_tp_hint = s_tp_drive;
    s_tp_running = 1;
    s_tp_initializing = 0;
    TP_DBG("selected %s", s_tp_drive->name);
    tp_common_start();
    tp_api_unlock();
    return 0;
}

void tp_deinit(void)
{
    u8 was_sleeping;

    tp_api_lock();
    was_sleeping = s_tp_sleeping;
    s_tp_sleeping = 0;
    if (s_tp_running) {
        if (s_tp_drive) {
            tp_common_stop();
        }
        if (s_tp_drive && !was_sleeping && s_tp_drive->hw_deinit) {
            s_tp_drive->hw_deinit();
        }
        s_tp_running = 0;
    }
    tp_i2c_deinit();
    tp_pins_highz();
    s_tp_drive = NULL;
    tp_api_unlock();
}

static int tp_exit_sleep_locked(void)
{
    if (!s_tp_drive || !s_tp_sleeping) {
        return 0;
    }
    if (s_tp_drive->exit_sleep) {
        s_tp_drive->exit_sleep();
    }
    if (s_tp_drive->config.sleep_highz_int) {
        tp_pin_pullup(TCFG_TP_INT_IO);
    }
    if (s_tp_drive->config.sleep_release_bus) {
        if (tp_i2c_init() != 0) {
            printf("[TP] exit sleep i2c init fail\n");
            return -EIO;
        }
    }
    tp_common_reset_input_state(0);
    s_tp_sleeping = 0;
    if (s_tp_running && !tp_common_task_started()) {
        tp_common_start();
    }
    TP_DBG("sleep exit");
    return 0;
}

void tp_enter_sleep(void)
{
    tp_api_lock();
    if (!s_tp_drive || s_tp_sleeping) {
        tp_api_unlock();
        return;
    }
    if (s_tp_running && tp_common_task_started()) {
        tp_common_stop();
    }
    if (s_tp_drive->enter_sleep) {
        s_tp_drive->enter_sleep();
    }
    if (s_tp_drive->config.sleep_release_bus) {
        tp_i2c_deinit();
    }
    if (s_tp_drive->config.sleep_highz_int) {
        tp_pin_highz(TCFG_TP_INT_IO);
    }
    if (s_tp_drive->config.sleep_highz_reset) {
        tp_pin_highz(TCFG_TP_RESET_IO);
    }
    tp_common_reset_input_state(0);
    s_tp_sleeping = 1;
    TP_DBG("sleep enter");
    tp_api_unlock();
}

void tp_exit_sleep(void)
{
    tp_api_lock();
    (void)tp_exit_sleep_locked();
    tp_api_unlock();
}

void tp_wait_init(void)
{
}

const struct tp_drive *tp_get_drive(void)
{
    return s_tp_drive;
}

u8 tp_is_active(void)
{
    return s_tp_initializing || (s_tp_running && !s_tp_sleeping);
}

u8 tp_is_initializing(void)
{
    return s_tp_initializing;
}

#endif /* TCFG_TP_COMMON_EN && TCFG_TOUCH_PANEL_ENABLE */
