#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".usb_host_key_msg_table.data.bss")
#pragma data_seg(".usb_host_key_msg_table.data")
#pragma const_seg(".usb_host_key_msg_table.text.const")
#pragma code_seg(".usb_host_key_msg_table.text")
#endif
#include "app_config.h"
#include "key_driver.h"
#include "app_main.h"

#if TCFG_HOST_AUDIO_ENABLE && TCFG_APP_USB_HOST_EN && !USB_HOST_NO_APP_MODE
/* Basic power/mode/volume keys; application messages from UI use the same loop. */
static const int host_power_keys[KEY_ACTION_MAX] = {
    APP_MSG_CHANGE_MODE, APP_MSG_KEY_POWER_OFF, APP_MSG_KEY_POWER_OFF_HOLD,
    APP_MSG_KEY_POWER_OFF_RELEASE, APP_MSG_NULL, APP_MSG_NULL,
};
static const int host_volume_up_keys[KEY_ACTION_MAX] = {
    APP_MSG_VOL_UP, APP_MSG_VOL_UP, APP_MSG_VOL_UP,
    APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL,
};
static const int host_volume_down_keys[KEY_ACTION_MAX] = {
    APP_MSG_VOL_DOWN, APP_MSG_VOL_DOWN, APP_MSG_VOL_DOWN,
    APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL,
};
const struct key_remap_table usb_host_mode_key_table[] = {
#if TCFG_IOKEY_ENABLE
    { .key_value = KEY_IO_NUM0, .remap_table = host_power_keys },
    { .key_value = KEY_IO_NUM1, .remap_table = host_volume_up_keys },
    { .key_value = KEY_IO_NUM2, .remap_table = host_volume_down_keys },
#endif
#if TCFG_ADKEY_ENABLE
    { .key_value = KEY_AD_NUM0, .remap_table = host_power_keys },
    { .key_value = KEY_AD_NUM2, .remap_table = host_volume_up_keys },
    { .key_value = KEY_AD_NUM3, .remap_table = host_volume_down_keys },
#endif
#if TCFG_IRKEY_ENABLE
    { .key_value = KEY_IR_NUM0, .remap_table = host_power_keys },
    { .key_value = KEY_IR_NUM2, .remap_table = host_volume_up_keys },
    { .key_value = KEY_IR_NUM3, .remap_table = host_volume_down_keys },
#endif
    { .key_value = 0xff },
};

#endif
