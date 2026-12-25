#include "usb/usb_common_def.h"
//vendor HID 升级芯片(bd47/bd49/br29/br35)的 uboot 代码空间紧张(11K 限制),
//与主机测试互斥; 在非 vendor 芯片上做主机测试
#if TCFG_USB_HOST_ENABLE && !defined(__USB_VENDOR_UPGRADE)
#include "device.h"
#include "usb/host/usb_storage.h"
#include "printf.h"
REGISTER_DEVICES(device_table) = {
#if 1//TCFG_UDISK_ENABLE
    { "udisk0",   &mass_storage_ops, NULL},
#endif

};

void usb_test()
{
    void OS_Tick_Timer_Init(void);
    OS_Tick_Timer_Init();
    while (1) {
        void wdt_clear();
        wdt_clear();
        int r = usb_host_mount(0, 0, 3, 20, 2000);
        if (r == 0) {
            break;
        }
    }
    void *fd = dev_open("udisk0", NULL);
    u8 buf[512];
    u32 addr = 32;
    while (1) {

        int r = dev_bulk_read(fd, buf, addr++, 1);
        os_time_dly(100);
        if (r != 1) {
            while (1);
        }
        printf_buf(buf, 512);

    }

}
#endif /* TCFG_USB_HOST_ENABLE && !__USB_VENDOR_UPGRADE */
