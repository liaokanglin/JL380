/* All lifecycle changes are serialized by usb_stack; app_core only queries online. */
#include "app_config.h"
#include "system/includes.h"
#include "usb/usb.h"
#include "uac_host.h"

#if TCFG_HOST_AUDIO_ENABLE
static struct {
    volatile u8 online;
    u8 app_active;
    u8 started;
} host_audio_control;

static void usb_host_audio_reconcile(void)
{
    u8 wanted = host_audio_control.online;
#if !USB_HOST_NO_APP_MODE
    wanted = wanted && host_audio_control.app_active;
#endif
    if (!wanted) {
        if (host_audio_control.started) {
            usb_host_audio_stop(0);
            host_audio_control.started = 0;
        }
        return;
    }
    if (!host_audio_control.started) {
        int err = usb_host_audio_start(0);
        host_audio_control.started = !err;
        if (err) {
            printf("[USB_HOST_AUDIO] start failed: %d\n", err);
        }
    }
}

void usb_host_audio_device_event(u8 usb_id, u8 online)
{
    if (usb_id != 0) {
        return;
    }
    host_audio_control.online = !!online;
    printf("[USB_HOST_AUDIO] online=%u no_app_mode=%u app_active=%u\n",
           host_audio_control.online, USB_HOST_NO_APP_MODE,
           host_audio_control.app_active);
    usb_host_audio_reconcile();
}

void usb_host_audio_set_app_mode(u8 active)
{
#if !USB_HOST_NO_APP_MODE
    host_audio_control.app_active = !!active;
    printf("[USB_HOST_AUDIO] app_active=%u online=%u\n",
           host_audio_control.app_active, host_audio_control.online);
    usb_host_audio_reconcile();
#else
    (void)active;
#endif
}

u8 usb_host_audio_online(u8 usb_id)
{
    return usb_id == 0 && host_audio_control.online;
}
#endif
