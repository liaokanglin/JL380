#ifndef  __UPGRADE_H__
#define  __UPGRADE_H__


#include "typedef.h"


void *get_sdk_swap_addr();
void goto_uart_upgrade(void);
void goto_mask_usb_updata(void);
u8 update_loop_run(u32 flash_ota_addr, u8 jlfs_err);
u8 jl_check_upgrade(u8 jlfs_err);

int upgrade_get_fifo_size();
void *upgrade_alloc_buff();
void upgrade_update_buff(u32 len);

u32 upgrade_feed_data(const u8 *buf, u32 len);
u32 upgrade_process(u32 blk_size);
void *upgrade_init();
int upgrade_verify_all();
void upgrade_state_reset();
u32 upgrade_get_status();
u32 check_nvram_boot_state();


#define      UPGRADE_STATUS_IDLE               -1   //  无状态
#define      UPGRADE_STATUS_NONE                0   // 无状态
#define      UPGRADE_STATUS_VERIFIED_SUCCESS    1   // 校验成功
#define      UPGRADE_STATUS_VERIFIED_FAILED     2   // 校验错误
#define      UPGRADE_STATUS_VERSION_MISMATCH    3   // 版本错误
#define      UPGRADE_STATUS_ALIGNMENT_ERROR     4   // 对齐大小错误
#define      UPGRADE_STATUS_XFER_ERROR          5   // 传输错误
#define      UPGRADE_STATUS_FIFO_OVERFLOW       6   // 传输太快，缓冲区溢出
#define      UPGRADE_STATUS_BAD_IAMGE_HEAD      7   // 升级文件头校验不过
#define      UPGRADE_STATUS_VOTP_MISMATCH       8   // votp 不匹配

#endif

