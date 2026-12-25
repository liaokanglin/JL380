#ifndef  __USER_UP_H__
#define  __USER_UP_H__


#include "typedef.h"



u8 user_check_upgrade(u32 jlfs_err);


#define USER_UP_USB_MODE        0

#define USE_UPGRADE_MAGIC       0

#if USE_UPGRADE_MAGIC
u8 uboot_check_upgrade_magic(void);
void uboot_set_uart_upgrade_succ(void);
#endif

#endif

