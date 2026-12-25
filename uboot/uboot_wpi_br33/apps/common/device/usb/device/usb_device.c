#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".usb.data.bss")
#pragma data_seg(".usb.data")
#pragma code_seg(".usb.text")
#pragma const_seg(".usb.text.const")
#pragma str_literal_override(".usb.text.const")
#endif

#include "usb/device/usb_stack.h"
#include "usb/device/descriptor.h"
#include "usb/usb_config.h"
#include "irq.h"
#include "gpio.h"
#include "printf.h"
#include "delay.h"
#include "usb/usb_common_def.h"

#define LOG_TAG_CONST       USB
#define LOG_TAG             "[USB_DEV]"
#define LOG_ERROR_ENABLE
#define LOG_WARN_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DEBUG_ENABLE
#include "debug.h"

/* Linker-section-based USB class driver table */
extern const usb_class_item_t __usb_class_start[];
extern const usb_class_item_t __usb_class_end[];

/* Bubble-sort section items by interface_index */
static void usb_class_sort(const usb_class_item_t **items, u8 count)
{
    for (u8 i = 0; i + 1 < count; i++) {
        for (u8 j = 0; j + 1 + i < count; j++) {
            if (items[j]->interface_index > items[j + 1]->interface_index) {
                const usb_class_item_t *tmp = items[j];
                items[j] = items[j + 1];
                items[j + 1] = tmp;
            }
        }
    }
}

/* Build sorted pointer array, returns count */
static u8 usb_class_collect(const usb_class_item_t **out, u8 max)
{
    u8 count = 0;
    for (const usb_class_item_t *p = __usb_class_start;
         p < __usb_class_end && count < max; p++) {
        out[count++] = p;
    }
    usb_class_sort(out, count);
    return count;
}

static void usb_device_init(const usb_dev usb_id)
{
    u32 speed = USB_SPEED_FULL;
    usb_g_sie_init(usb_id);
    usb_slave_init(usb_id, speed);
    u8 *ep0_dma_buffer = usb_alloc_ep_dmabuffer(usb_id, 0, 64);

    usb_set_dma_raddr(usb_id, 0, ep0_dma_buffer);
    usb_set_dma_raddr(usb_id, 1, ep0_dma_buffer);
    usb_set_dma_raddr(usb_id, 2, ep0_dma_buffer);
    usb_set_dma_raddr(usb_id, 3, ep0_dma_buffer);
    usb_set_dma_raddr(usb_id, 4, ep0_dma_buffer);

    usb_write_intr_usbe(usb_id, INTRUSB_RESET_BABBLE | INTRUSB_SUSPEND);
    usb_clr_intr_txe(usb_id, -1);
    usb_clr_intr_rxe(usb_id, -1);
    usb_set_intr_txe(usb_id, 0);
    usb_set_intr_rxe(usb_id, 0);
    usb_g_isr_reg(usb_id, 3, 0);
    /* usb_sof_isr_reg(usb_id,3,0); */
    /* usb_sofie_enable(usb_id); */
    log_info("ep0 addr %p %p\n", usb_get_dma_taddr(0, 0), ep0_dma_buffer);
}

static void usb_device_hold(const usb_dev usb_id)
{
    usb_g_hold(usb_id);
    usb_release(usb_id);
}

int usb_device_mode(const usb_dev usb_id, const u32 class)
{
    /* Collect and sort all registered USB class drivers */
    const usb_class_item_t *items[MAX_INTERFACE_NUM + 1];
    u8 item_count = usb_class_collect(items, MAX_INTERFACE_NUM + 1);

    if (class == 0) {
        //uboot 不做 otg 识别: 无角色在线状态, 直接关设备
        //先关闭设备，避免后面release的时候usb还在dma改写内存
        usb_device_hold(usb_id);

        /* Release: traverse in reverse index order */
        for (int i = (int)item_count - 1; i >= 0; i--) {
            items[i]->release_fn((usb_dev)usb_id);
        }
        return 0;
    }

    extern int usb_memory_init(void);
    usb_memory_init(); /* lbuf 池懒初始化(uboot 无 early_initcall 机制), 须在 usb_config 分配 EP0 缓冲前 */
    usb_config(usb_id); /* 初始化 usb_setup/描述符缓冲, 须在 usb_device_set_class(断言 usb_setup!=NULL) 之前, 同 SDK 顺序 */

    usb_add_desc_config(usb_id, MAX_INTERFACE_NUM, NULL);
    struct usb_device_t *usb_device = usb_id2device(usb_id);

    /* Set wDeviceClass early so register_fn can read it (Audio dispatch needs this) */
    usb_device_set_class(usb_device, class);

    u8 class_index = 0;

    /* Register: traverse in index order, filter by class_mask */
    for (u8 i = 0; i < item_count; i++) {
        const usb_class_item_t *item = items[i];

        /* Match mode: 0 = exact mask match, 1 = any bit overlap match */
        if (item->match_mode == 0) {
            if ((class & item->class_mask) != item->class_mask) {
                continue;
            }
        } else {
            if ((class & item->class_mask) == 0) {
                continue;
            }
        }

        usb_add_desc_config(usb_id, class_index++, item->desc);
        item->register_fn((usb_dev)usb_id);
    }

    usb_device_init(usb_id);

    set_descriptor(usb_id,
                   class,
                   usb_device->setup_buffer,
                   USB_SETUP_SIZE);

    user_setup_filter_install(usb_device);
    return 0;
}
