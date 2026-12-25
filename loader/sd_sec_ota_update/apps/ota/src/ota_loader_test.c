
#include "typedef.h"
#include "clock.h"
#include "irq.h"
#include "wdt.h"
#include "uart.h"
#include "printf.h"
#include "dec.h"
#include "jlfs.h"
#include "delay.h"
#include "upgrade.h"
#include "mask_api.h"
#include "norflash.h"
/* #include "uboot.h" */
#include "jiffies.h"
#include "flash_wp.h"
#include "tzflash.h"
#include "ioctl_cmds.h"

#define LOG_TAG_CONST       MAIN
#define LOG_TAG             "[main]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

#define IO_N 3
void test_io(int x)
{
    JL_PORTB->DIR &= ~BIT(IO_N);
    /* mdelay(20); */
    for (int i = 0; i < x; i++) {
        JL_PORTB->OUT ^= BIT(IO_N);
    }
    JL_PORTB->OUT |= BIT(IO_N);
}


void uboot_switch_test()
{
#if 1
    memset(((u8 *)get_sdk_swap_addr()) + 8, 0, 80/* sizeof(UPDATA_PARM) */);
    tzflash_ioctl(NULL, IOCTL_ERASE_SECTOR, 8 * 1024);

    u8 tbuf[32];
    u32 a = jlfs_image_head.base_addr;
    u8 *boot_info = get_global_buffer(4096);
    switch (a) {
    case 0:
        printf(">>>[test]:boot 0->16k\n");
        for (int i = 0; i < 8 * 1024; i += 4096) {
            tzflash_read(NULL, boot_info, 4096, 0 + i);
            put_buf(boot_info, 64);
            tzflash_ioctl(NULL, IOCTL_ERASE_SECTOR, 16 * 1024 + i);
            ////
            /* tzflash_read(NULL, boot_info, 4096, 4 * 1024); */
            /* put_buf(boot_info, 64); */
            ////
            tzflash_write(NULL, boot_info, 4096, 16 * 1024 + i);
            ////
            tzflash_read(NULL, boot_info, 4096, 16 * 1024 + i);
            put_buf(boot_info, 64);
            ////
            tzflash_ioctl(NULL, IOCTL_ERASE_SECTOR, 0 + i);
            ////
            tzflash_read(NULL, boot_info, 4096, 0 + i);
            put_buf(boot_info, 64);
            ////
        }
        break;
    case 16 * 1024:
        printf(">>>[test]:boot 16k->64K\n");
        for (int i = 0; i < 8 * 1024; i += 4096) {
            tzflash_read(NULL, boot_info, 4096, 16 * 1024 + i);
            tzflash_ioctl(NULL, IOCTL_ERASE_SECTOR, 64 * 1024 + i);
            tzflash_write(NULL, boot_info, 4096, 64 * 1024 + i);
            tzflash_ioctl(NULL, IOCTL_ERASE_SECTOR, 16 * 1024 + i);
        }
        break;
    case 64 * 1024:
        printf(">>>[test]:boot 64K->0\n");
        for (int i = 0; i < 8 * 1024; i += 4096) {
            tzflash_read(NULL, boot_info, 4096, 64 * 1024 + i);
            tzflash_ioctl(NULL, IOCTL_ERASE_SECTOR, 0 + i);
            tzflash_write(NULL, boot_info, 4096, 0 + i);
            tzflash_ioctl(NULL, IOCTL_ERASE_SECTOR, 64 * 1024 + i);
        }
        break;
    default:
        printf(">>>[test]:err a = 0\n");
        break;
    }
#endif
}

