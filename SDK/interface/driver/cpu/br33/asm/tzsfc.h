#ifndef  __TZSFC_H__
#define  __TZSFC_H__

#include "asm/power/pmc/pmc_sfr.h"



#define    TZFLASH_SFC       PMC_SFC0
#define    TZFLASH_SFCDEC    PMC_SFCDEC0
#define    TZFLASH_BOOTMMU   PMC_BOOTMMU0
#define    TZFLASH_SPI       PMC_FSPI0



void tzspi_clock_critical_exit();

#define SPI0_DODI_DISABLE()   TZFLASH_SPI->CON1 &=~ BIT(2)

#define FLASH_CPU_ADDR_END 		(0xFFFFFFFUL)
#define SFC_SUPPORT_DTR_MODE          1
#define SFC_SUPPORT_DATA_WIDTH_API    1

void sfc_resume_nopmc(u32 disable_spi);
void sfc_suspend_nopmc(u32 enable_spi);
// pmc init sync:
void sfc_clk_trim_bk_sync2pmc();
/* 平台差异宏定义完毕, 载入公共部分 */
#include "tzsfc_common.h"
#endif
