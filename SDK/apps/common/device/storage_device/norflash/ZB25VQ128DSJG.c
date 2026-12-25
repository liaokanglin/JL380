#include "includes.h"
#include "asm/sfc_spi.h"
#include "norflash_drv.h"


//CS,CLK,DO,DI,D2,D3均开强驱3挡,drv0 drv1 = 11;
void ZB25VQ128DSJG_norflash_init()
{
    norflash_pin_drv_set(NORFLASH_PIN_ALL, 0b11);

    u32 norflash_drv_config = 0x60;
//读SR3当前值
    u8 sr_3 = 0;
    spi_cs_l();
    spi_write_byte(0x15);
    sr_3 = spi_read_byte();
    spi_cs_h();
    printf("source_sr3=%x\n", sr_3);

    if (sr_3 == norflash_drv_config) {
        printf("flash drv config done!\n");
        return;
    }

//写寄存器SR3
    norflash_drv_config |= (sr_3 & 0x9f);
    _norflash_send_write_enable();
    spi_cs_l();
    spi_write_byte(0x11);//SR3
    spi_write_byte(norflash_drv_config);//norflash_drv_config
    spi_cs_h();

//等待写好
    _norflash_wait_ok();

//读取SR_3
    spi_cs_l();
    spi_write_byte(0x15);
    sr_3 = spi_read_byte();
    spi_cs_h();

    if (sr_3 == norflash_drv_config) {
        printf("write sr_3 successs!\n");
    } else {
        printf("write sr_3 fail! %x \n", sr_3);
    }
}
