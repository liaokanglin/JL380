#ifndef _NORFLASH_DRV_H_
#define _NORFLASH_DRV_H_

#include "typedef.h"

/*
 * norflash 引脚驱动强度配置
 *
 * 具体引脚由各 CPU 在 norflash_pin_drv_set() 里解释:
 *   NORFLASH_PIN_CLK  : 只配置 CLK
 *   NORFLASH_PIN_ALL  : 配置 CS/CLK/DO/DI/D2/D3 全部信号脚
 */
enum norflash_pin_sel {
    NORFLASH_PIN_CLK = 0,
    NORFLASH_PIN_ALL,
};

/*
 * hd_level: 0b00~0b11,对应芯片的驱动电流档位
 *
 * 由各 CPU 的 sfc_spi.c 实现;没有实现的 CPU 走 norflash_sfc.c 里的
 * weak 空实现,即不配置驱动强度。
 */
void norflash_pin_drv_set(enum norflash_pin_sel pin_sel, u8 hd_level);

#endif /* _NORFLASH_DRV_H_ */
