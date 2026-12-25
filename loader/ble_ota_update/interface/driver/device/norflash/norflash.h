#ifndef  __NORFLASH_H__
#define  __NORFLASH_H__

#include "generic/typedef.h"
#include "includes.h"

//spi_width:
#define    SPI_MODE_UNIDIR_1BIT   0//半双工，do分时发送/接收
#define    SPI_MODE_BIDIR_1BIT    1//全双工，di接收，do发送
#define    SPI_MODE_UNIDIR_2BIT   2//半双工，di & do共2bit分时发送/接收
#define    SPI_MODE_UNIDIR_4BIT   4//半双工，di & do & wp & hold 共4bit分时发送/接收


////////////////////////////////////////////////////////////////////////////////
#define NORFLASH_WRITE_ENABLE		                        0x06
#define NORFLASH_WRITE_SR_ENABLE		                    0x50
#define NORFLASH_READ_SR1			                        0x05
#define NORFLASH_READ_SR2			                        0x35
#define NORFLASH_READ_SR3			                        0x15
#define NORFLASH_WRITE_SR1			                        0x01
#define NORFLASH_WRITE_SR2			                        0x31
#define NORFLASH_WRITE_SR3			                        0x11
#define NORFLASH_READ_DATA		                            0x03
#define NORFLASH_READ_FAST		                            0x0B
#define NORFLASH_PAGE_PROGRAM	                            0x02
#define NORFLASH_PAGE_ERASE                                 0x81
#define NORFLASH_SECTOR_ERASE		                        0x20
#define NORFLASH_BLOCK_ERASE		                        0xD8
#define NORFLASH_CHIP_ERASE		                            0xC7
#define NORFLASH_RELEASE_POWRDOWN           			    0xAB
#define NORFLASH_JEDEC_ID                                   0x9F
#define NORFLASH_JEDEC_UID                                  0x4b
#define NORFLASH_ERASE_OTP                                  0x44
#define NORFLASH_WRITE_OTP                                  0x42
#define NORFLASH_READ_OTP                                   0x48
//lock
#define NORFLASH_CMD_INDI_BS_LOCK       0x36//WEL+adr
#define NORFLASH_CMD_INDI_BS_UNLOCK     0x39//WEL+adr
#define NORFLASH_CMD_READ_BS_LOCK       0x3d//adr
#define NORFLASH_CMD_GLOBAL_BS_LOCK     0x7e//WEL
#define NORFLASH_CMD_GLOBAL_BS_UNLOCK   0x98//WEL
#define NORFLASH_LOCK_SECTOR_SIZE       0x00001000//写保护锁命令扇区大小(顶底扇区锁)
#define NORFLASH_LOCK_BLOCK_SIZE        0x00010000//写保护锁命令块大小

#define     NORFLASH_BLOCK_SIZEE        (64*1024)
#define     NORFLASH_SECTOR_SIZEE       (4*1024)
#define     NORFLASH_PAGE_SIZEE         (256)
////////////////////////////////////////////////////////////////////////////////


struct spi_platform_data {
    u8 spi_idx;
    u8 width;
    u8 clk_div;
    u16 port;
    u16 cs_port;
    u16 clk_port;
    u16 do_port;
    u16 di_port;
    u16 d2_port;
    u16 d3_port;
};

enum DEV_FLASH_TYPE {
    DEV_FLASH_INTERNAL_NORFLASH,
    DEV_FLASH_EXTERNAL_NORFLASH,
    DEV_FLASH_NANDFLASH,
    DEV_FLASH_NANDFLASH_FTL,
};

#define FLASH_POWER_IO_NUM  4

struct flash_platform_data {
    enum DEV_FLASH_TYPE flash_type;
    u8 read_mode;
    u8 power_io[FLASH_POWER_IO_NUM];        //0xff表示该路未配置
    u16 power_io_level[FLASH_POWER_IO_NUM];  // io状态，或电压：单位mv，组合情况要先写电压再写io
    struct spi_platform_data spi_pdata;
};

void flash_poweron_base(u32 port, u32 out0_time, u32 poweron_time, void (*custom_udelay)(u32), void (*custom_mdelay)(u32));
void flash_poweroff_base(u32 port, u32 out0_time, u32 discharge_time, void (*custom_udelay)(u32), void (*custom_mdelay)(u32));

//old api 尽量不要使用，使用新的api，或者使用device 抽象接口
u8 get_flash_is4byte_mode(void);
u32 get_flash_capacity(void);
u16 tzflash_custom_read_cmd(void);
int norflash_read(u8 *buf, u32 addr, u32 len);
int norflash_write(const u8 *buf, u32 addr, u32 len);
u8 norflash_eraser(u32 eraser_cmd, u32 addr);
void norflash_read_bt_mac(u8 *mac);

extern const struct device_operations flash_dev_ops;

#endif

