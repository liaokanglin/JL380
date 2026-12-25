#ifndef __USB_COMMON_DEFINE_H__
#define __USB_COMMON_DEFINE_H__

///<<<注意此文件不要放函数声明, 只允许宏定义, 并且差异化定义可以根据需求在对应板卡中重新定义, 除非新增，否则不要直接修改这里
///<<<注意此文件不要放函数声明, 只允许宏定义, 并且差异化定义可以根据需求在对应板卡中重新定义, 除非新增，否则不要直接修改这里
///<<<注意此文件不要放函数声明, 只允许宏定义, 并且差异化定义可以根据需求在对应板卡中重新定义, 除非新增，否则不要直接修改这里
//


/// board文件没有定义的宏,在这里定义,防止编译报warning
#ifndef TCFG_PC_ENABLE
#define TCFG_PC_ENABLE  0
#endif
/* 主机 U盘: OTA 的 usb_update2/usb_sec_ota(USB_HOST_MODULE_CONTROL=1)时自动开,
 * 其余场景默认 0; 显式 -D 覆盖优先 */
#if defined(USB_HOST_MODULE_CONTROL) && USB_HOST_MODULE_CONTROL
#define TCFG_USB_HOST_ENABLE  1
#else
#ifndef TCFG_USB_HOST_ENABLE
#define TCFG_USB_HOST_ENABLE  0
#endif
#endif
#ifndef TCFG_OTG_USB_DEV_EN
#define TCFG_OTG_USB_DEV_EN         0b01//USB0 = BIT(0)  USB1 = BIT(1)
#endif
#ifndef TCFG_USB_APPLE_DOCK_EN
#define TCFG_USB_APPLE_DOCK_EN 0
#endif
#ifndef TCFG_CHARGE_ENABLE
#define TCFG_CHARGE_ENABLE     0
#endif
#ifndef TCFG_USB_PORT_CHARGE
#define TCFG_USB_PORT_CHARGE   0
#endif
#ifndef TCFG_USB_MIC_ECHO_ENABLE
#define TCFG_USB_MIC_ECHO_ENABLE   0
#endif
#ifndef TCFG_USB_MIC_DATA_FROM_MICEFFECT
#define TCFG_USB_MIC_DATA_FROM_MICEFFECT   0
#endif
#ifndef TCFG_USB_DM_MULTIPLEX_WITH_SD_DAT0
#define TCFG_USB_DM_MULTIPLEX_WITH_SD_DAT0   0
#endif
#ifndef TCFG_ONLY_PC_ENABLE     //只有pc模式
#define TCFG_ONLY_PC_ENABLE 0
#endif
#ifndef TCFG_TYPE_C_ENABLE      //应用于type-c场景
#define TCFG_TYPE_C_ENABLE  0
#endif
#ifndef TCFG_USB_CDC_BACKGROUND_RUN
#define TCFG_USB_CDC_BACKGROUND_RUN 0
#endif
#ifndef TCFG_FUSB_PLL_TRIM
#define TCFG_FUSB_PLL_TRIM   0
#endif
#ifndef USB_MEM_USE_OVERLAY
#define USB_MEM_USE_OVERLAY  0
#endif
#ifndef USB_EPBUF_ALLOC_USE_LBUF
/* uboot 部分 app(如 bd47 uboot)链接脚本无 heap, 统一用 lbuf 静态池管理端点 DMA 缓冲 */
#define USB_EPBUF_ALLOC_USE_LBUF    1
#endif
#ifndef USB_ROOT2
#define USB_ROOT2   0
#endif
/* 事件常量(原 otg.c 本方定义, uboot 无 system/event.h; otg.c 已裁除后迁此) */
#ifndef DEVICE_EVENT_FROM_OTG
#define DEVICE_EVENT_FROM_OTG          (('O' << 24) | ('T' << 16) | ('G' << 8) | '\0')
#endif
#ifndef DEVICE_EVENT_FROM_USB_HOST
#define DEVICE_EVENT_FROM_USB_HOST     (('U' << 24) | ('H' << 16) | '\0' | '\0')
#endif
enum {
    DEVICE_EVENT_IN,
    DEVICE_EVENT_OUT,
    DEVICE_EVENT_ONLINE,
};
#ifndef DEVICE_EVENT_CHANGE
#define DEVICE_EVENT_CHANGE            (DEVICE_EVENT_IN | DEVICE_EVENT_OUT)
#endif

#ifndef TCFG_USB_JLJPEG_ENABLE
#define TCFG_USB_JLJPEG_ENABLE     0
#endif
#ifndef USB_MALLOC_ENABLE
#define USB_MALLOC_ENABLE           1
#endif
#ifndef USB_HOST_ASYNC
#define USB_HOST_ASYNC              0
#endif
#ifndef USB_H_MALLOC_ENABLE
#define USB_H_MALLOC_ENABLE         1
#endif

#ifndef USB_REMOTE_WAKEUP_EN
#define USB_REMOTE_WAKEUP_EN  0 //一般音频设备不开,HID鼠键可开启(若要开启请在sdk_config.h添加宏开启)
#endif


/********************************/

#if TCFG_CHARGE_ENABLE && TCFG_USB_PORT_CHARGE
#define TCFG_OTG_MODE_CHARGE                (OTG_CHARGE_MODE)
#else
#define TCFG_OTG_MODE_CHARGE                0
#endif

#if (TCFG_PC_ENABLE)
#define TCFG_PC_UPDATE                      1
#define TCFG_OTG_MODE_SLAVE                 (OTG_SLAVE_MODE)
#define USB_SUSPEND_RESUME                  1
#else
#define TCFG_PC_UPDATE                      0
#define TCFG_OTG_MODE_SLAVE                 0
#define USB_SUSPEND_RESUME                  0
#endif

#if (TCFG_USB_HOST_ENABLE)
#define TCFG_OTG_MODE_HOST                  (OTG_HOST_MODE)
#else
#define TCFG_OTG_MODE_HOST                  0
#endif

#if TCFG_USB_HOST_ENABLE
#ifndef TCFG_USB_HOST_MOUNT_RETRY
#define TCFG_USB_HOST_MOUNT_RETRY           3
#endif
#ifndef TCFG_USB_HOST_MOUNT_RESET
#define TCFG_USB_HOST_MOUNT_RESET           40
#endif
#ifndef TCFG_USB_HOST_MOUNT_TIMEOUT
#define TCFG_USB_HOST_MOUNT_TIMEOUT         50
#endif
#ifndef TCFG_UDISK_ENABLE
#define TCFG_UDISK_ENABLE                   1
#endif
#ifndef TCFG_HOST_AUDIO_ENABLE
#define TCFG_HOST_AUDIO_ENABLE              0
#endif
#ifndef TCFG_HID_HOST_ENABLE
#define TCFG_HID_HOST_ENABLE                0
#endif
#ifndef TCFG_AOA_ENABLE
#define TCFG_AOA_ENABLE                     0
#endif
#ifndef TCFG_ADB_ENABLE
#define TCFG_ADB_ENABLE                     0
#endif
#ifndef TCFG_HUB_HOST_ENABLE
#define TCFG_HUB_HOST_ENABLE                0
#endif

#else
#undef  TCFG_UDISK_ENABLE
#define TCFG_UDISK_ENABLE                   0
#undef  TCFG_HOST_AUDIO_ENABLE
#define TCFG_HOST_AUDIO_ENABLE              0
#undef  TCFG_HID_HOST_ENABLE
#define TCFG_HID_HOST_ENABLE                0
#undef  TCFG_AOA_ENABLE
#define TCFG_AOA_ENABLE                     0
#undef  TCFG_ADB_ENABLE
#define TCFG_ADB_ENABLE                     0
#undef  TCFG_HUB_HOST_ENABLE
#define TCFG_HUB_HOST_ENABLE                0
#endif

#if TCFG_PC_ENABLE
#define TCFG_USB_SLAVE_ENABLE               1
#ifndef TCFG_USB_SLAVE_MSD_ENABLE
#define TCFG_USB_SLAVE_MSD_ENABLE           0
#endif
#ifndef TCFG_USB_SLAVE_AUDIO_SPK_ENABLE
#define TCFG_USB_SLAVE_AUDIO_SPK_ENABLE     0
#endif
#ifndef TCFG_USB_SLAVE_AUDIO_MIC_ENABLE
#define TCFG_USB_SLAVE_AUDIO_MIC_ENABLE     0
#endif
#ifndef TCFG_USB_SLAVE_HID_ENABLE
#define TCFG_USB_SLAVE_HID_ENABLE           0
#endif
#ifndef TCFG_USB_SLAVE_CDC_ENABLE
#define TCFG_USB_SLAVE_CDC_ENABLE           0
#endif
#ifndef TCFG_USB_CUSTOM_HID_ENABLE
#define TCFG_USB_CUSTOM_HID_ENABLE          0
#endif
#ifndef TCFG_USB_SLAVE_MTP_ENABLE
#define TCFG_USB_SLAVE_MTP_ENABLE           0
#endif
#ifndef TCFG_USB_SLAVE_MIDI_ENABLE
#define TCFG_USB_SLAVE_MIDI_ENABLE          0
#endif
#ifndef TCFG_USB_SLAVE_PRINTER_ENABLE
#define TCFG_USB_SLAVE_PRINTER_ENABLE       0
#endif

#else  /* TCFG_PC_ENABLE == 0*/
#define TCFG_USB_SLAVE_ENABLE               0
#undef  TCFG_USB_SLAVE_MSD_ENABLE
#define TCFG_USB_SLAVE_MSD_ENABLE           0
#undef  TCFG_USB_SLAVE_AUDIO_SPK_ENABLE
#define TCFG_USB_SLAVE_AUDIO_SPK_ENABLE     0
#undef  TCFG_USB_SLAVE_AUDIO_MIC_ENABLE
#define TCFG_USB_SLAVE_AUDIO_MIC_ENABLE     0
#undef  TCFG_USB_SLAVE_HID_ENABLE
#define TCFG_USB_SLAVE_HID_ENABLE           0
#undef  TCFG_USB_SLAVE_CDC_ENABLE
#define TCFG_USB_SLAVE_CDC_ENABLE           0
#undef  TCFG_USB_CUSTOM_HID_ENABLE
#define TCFG_USB_CUSTOM_HID_ENABLE          0
#undef  TCFG_USB_SLAVE_MTP_ENABLE
#define TCFG_USB_SLAVE_MTP_ENABLE           0
#undef  TCFG_USB_SLAVE_MIDI_ENABLE
#define TCFG_USB_SLAVE_MIDI_ENABLE          0
#undef  TCFG_USB_SLAVE_PRINTER_ENABLE
#define TCFG_USB_SLAVE_PRINTER_ENABLE       0

/* ---------- 类功能按 app 场景自动推导 ----------
 * 上面按 TCFG_PC_ENABLE 关闭了所有从机类, 这里按升级场景重新点亮:
 * uboot: __USB_VENDOR_UPGRADE(芯片级宏) -> custom_hid(vendor HID 升级)
 * ota:   USB_HID_MODULE_CONTROL(usb_hid_ota) -> custom_hid(RCSP-HID 升级承载)
 *        USB_HOST_MODULE_CONTROL(usb_update2 等) -> 主机 U盘(在文件前部推导)
 * 需要额外打开某类时在 app 编译选项显式 -D 即可, 如 CDC: -DTCFG_USB_SLAVE_CDC_ENABLE=1
 */
/* USB_HID_MODULE_CONTROL 以无值开关方式定义(-DUSB_HID_MODULE_CONTROL), 用 defined() 判定 */
#if defined(__USB_VENDOR_UPGRADE) || defined(USB_HID_MODULE_CONTROL)
#undef  TCFG_USB_CUSTOM_HID_ENABLE
#define TCFG_USB_CUSTOM_HID_ENABLE      1
/* 上面按 TCFG_PC_ENABLE 关闭了从机总开关, 但升级场景本身就从机工作,
 * 需重新点亮(否则 SDK descriptor.c 全文件被 #if TCFG_USB_SLAVE_ENABLE 裁空,
 * descriptor_string_cb 未定义) */
#undef  TCFG_USB_SLAVE_ENABLE
#define TCFG_USB_SLAVE_ENABLE           1
#endif
#endif

#define TCFG_OTG_SLAVE_ONLINE_CNT           3
#define TCFG_OTG_SLAVE_OFFLINE_CNT          2

#define TCFG_OTG_HOST_ONLINE_CNT            2
#define TCFG_OTG_HOST_OFFLINE_CNT           3

#ifndef TCFG_OTG_MODE
#define TCFG_OTG_MODE                       (TCFG_OTG_MODE_HOST|TCFG_OTG_MODE_SLAVE|TCFG_OTG_MODE_CHARGE)
#endif

#define TCFG_OTG_DET_INTERVAL               250

#if (TCFG_USB_CDC_BACKGROUND_RUN)

#undef  TCFG_USB_SLAVE_CDC_ENABLE
#define TCFG_USB_SLAVE_CDC_ENABLE           1
#undef  TCFG_USB_SLAVE_ENABLE
#define TCFG_USB_SLAVE_ENABLE               1

#if ((TCFG_OTG_MODE & OTG_SLAVE_MODE) == 0)
#undef TCFG_OTG_MODE
#define TCFG_OTG_MODE                       (TCFG_OTG_MODE_HOST|OTG_SLAVE_MODE|TCFG_OTG_MODE_CHARGE)
#endif

#endif

#endif
