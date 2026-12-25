
#if __USB_VENDOR_UPGRADE
#include "norflash.h"
#include "gpio.h"
#include "wdt.h"
#include "jiffies.h"
#include "power/p33.h"
#include "delay.h"
#include "gmssl/md5.h"
#include "upgrade.h"
#include "usb/usb_config.h"
#include "usb/device/usb_stack.h"
#include "usb/usb_common_def.h"
#include "usb/device/custom_hid.h"

#define LOG_TAG_CONST       UPGRADE
#define LOG_TAG             "[upgrade]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"




static u8 data_recv;
void rx_data_fun(void *priv, u8 *buf, u32 len)
{
    data_recv = 1;
    upgrade_feed_data(buf, len);
}

__attribute__((noinline))
void user_check_upgrade(u32 err)
{
    /* gpio_set_mode(IO_PORTB_01, PORT_INPUT_PULLUP_10K); */
    /* u32 v = gpio_read(IO_PORTB_01);                    */
    /* if ((err == 0) && (v == 1)) {                      */
    /*     return;                                        */
    /* }                                                  */
    void sdk_entry_uboot_upgrade();
    u32 r = check_nvram_boot_state();
    if ((err == 0) && (r == 0)) {
        /* sdk_entry_uboot_upgrade(); //test */
        return;
    }

    OS_Tick_Timer_Init();

    void *buffer = upgrade_init();

    usb_device_mode(0, CUSTOM_HID_CLASS);
    custom_hid_set_rx_hook(NULL, rx_data_fun);
    u32 prev_stamp = jiffies_msec();
    while (1) {
        __asm_idle();

        if (lib_cfg_usb_isr_in_main_loop) {
            usb_event_isr(0);
        }

        u32 cur_stamp = jiffies_msec();
        if ((cur_stamp > prev_stamp) && (cur_stamp - prev_stamp > 30 * 1000)) {
            log_error("usb_upgrade time_ot, cur_stamp:%dms, prev_stamp:%d\n", cur_stamp, prev_stamp);
            chip_reset();
        }

        wdt_clear();

        //收到数据重置计时
        if (data_recv == 1) {
            prev_stamp = jiffies_msec();
        }
        data_recv = 0;
        u32 state_code = upgrade_process(4096);

        if (state_code == UPGRADE_STATUS_IDLE) {
            continue;
        }


        memset(buffer, state_code, 4);
        custom_hid_tx_data(0, buffer, 64);

        if (state_code > UPGRADE_STATUS_VERIFIED_SUCCESS) {
            //error handler
            upgrade_state_reset();
        }
    }
}

#endif
