#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".usb_host_mode.data.bss")
#pragma data_seg(".usb_host_mode.data")
#pragma const_seg(".usb_host_mode.text.const")
#pragma code_seg(".usb_host_mode.text")
#endif
#include "system/includes.h"
#include "app_config.h"
#include "app_main.h"
#include "app_usb_host.h"
#include "audio_config.h"
#include "tone_player.h"
#include "usb/usb_task.h"
#include "uac_host.h"

#if TCFG_HOST_AUDIO_ENABLE && TCFG_APP_USB_HOST_EN && !USB_HOST_NO_APP_MODE
static u8 saved_volume;

static void app_usb_host_init(void)
{
    saved_volume = app_audio_get_volume(APP_AUDIO_STATE_MUSIC);
    tone_player_stop();
    usb_message_to_stack(USBSTACK_HOST_AUDIO_MODE, (void *)1, 1);
    app_send_message(APP_MSG_ENTER_MODE, APP_MODE_USB_HOST);
}

static void app_usb_host_exit(void)
{
    /* Close on usb_stack before the next mode starts its audio. */
    usb_message_to_stack(USBSTACK_HOST_AUDIO_MODE, NULL, 1);
    app_audio_set_volume(APP_AUDIO_STATE_MUSIC, saved_volume, 1);
    app_send_message(APP_MSG_EXIT_MODE, APP_MODE_USB_HOST);
}

struct app_mode *app_enter_usb_host_mode(int arg)
{
    int msg[16];
    struct app_mode *next_mode;

    app_usb_host_init();
    while (1) {
        if (!app_get_message(msg, ARRAY_SIZE(msg), usb_host_mode_key_table)) {
            continue;
        }
        next_mode = app_mode_switch_handler(msg);
        if (next_mode) {
            break;
        }
        app_default_msg_handler(msg);
    }
    app_usb_host_exit();
    return next_mode;
}

static int usb_host_mode_try_enter(int arg)
{
    return usb_host_audio_online(0) ? 0 : 1;
}

static int usb_host_mode_try_exit(void)
{
    return 0;
}

static const struct app_mode_ops usb_host_mode_ops = {
    .try_enter = usb_host_mode_try_enter,
    .try_exit = usb_host_mode_try_exit,
};

REGISTER_APP_MODE(usb_host_mode) = {
    .name = APP_MODE_USB_HOST,
    .index = APP_MODE_USB_HOST_INDEX,
    .ops = &usb_host_mode_ops,
};
#endif
