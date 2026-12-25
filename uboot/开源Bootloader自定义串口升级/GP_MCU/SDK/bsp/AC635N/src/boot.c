#include "asm/includes.h"
#include "resfile.h"
#include "bsp_malloc.h"
#include "msg.h"
#include "asm/power_interface.h"
#include "vm.h"
#include "asm/power/power_port.h"

extern void check_upgrade();
extern int user_main();
extern void board_init();
extern void debug_uart_early_init();
extern void exception_irq_handler();

sec(.version)
u8 const lib_update_version[] = "177491836UPDATE-@20210816-$9c89ae0" ;

BOOT_INFO boot_info sec(.boot_info);

void boot_info_init(void *_info)
{
    BOOT_DEVICE_INFO *info = (BOOT_DEVICE_INFO *)_info;

    boot_info.flash_size = info->fs_info->FlashSize;
    boot_info.vm.align = info->fs_info->align;
    boot_info.chip_id = info->chip_id;
    boot_info.trim_value = info->trim_value;

    memcpy(&boot_info.sfc, &info->sfc, sizeof(struct sfc_info));
}

void vm_init_app()
{
    u32 saddr = 0;
    u32 size = 0;
    u8 mode = 0;
    struct vm_info vm;
    memcpy(&vm, &boot_info.vm, sizeof(struct vm_info));
    saddr = vm.vm_saddr;
    size = vm.vm_size;

    if (vm.align == 1) {
        mode = 1;       //page operated
        size = size > (8 * 1024) ? (8 * 1024) : size;
    } else {
        mode = 0;       //sector operated
        size = size > (16 * 1024) ? (16 * 1024) : size;
    }

    log_info("vm_info:addr:0x%x, len:0x%x, mode:0x%x", saddr, size, mode);

    if (vm_init(NULL, saddr, size, mode) != VM_ERR_NONE) {
        ASSERT(0, "vm init err");
    }
    log_info("vm init ok");
}

void maskrom_init()
{

}

extern void io_debug(u8 en);

int main()
{
    //for test
    /* JL_PORTB->DIR &= ~BIT(8); */
    /* SFR(JL_CLOCK->CLK_CON0, 13, 3, 0b001); */
    /*  */
    /* JL_PORTA->DIR &= ~BIT(0); */
    /* SFR(JL_CLOCK->CLK_CON0, 10, 3, 0b100); */

    /* io_debug(1); */

    check_upgrade();
    efuse_init();

#define TCFG_CLOCK_MODE     CLOCK_MODE_ADAPTIVE
#define TCFG_LOWPOWER_POWER_SEL				PWR_LDO15//电源模式设置，可选DCDC和LDO

    clk_voltage_init(TCFG_CLOCK_MODE, SYSVDD_VOL_SEL_126V, TCFG_LOWPOWER_POWER_SEL, VDC13_VOL_SEL_140V);
    clk_early_init(SYS_CLOCK_INPUT_PLL_RCL, 32768, 24000000);
    /* clk_early_init(SYS_CLOCK_INPUT_PLL_BT_OSC, 24000000, 24000000); */

//    mdelay(100);
//    mdelay(100);
//    mdelay(100);
//    mdelay(100);

    port_init();

    debug_uart_early_init();
    log_info("\n~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~");
    log_info("        GP_MCU %s %s", __DATE__, __TIME__);
    /* clk_dump(); */
    log_info("~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~");

#define TCFG_CLOCK_SYS_HZ       (240 * 1000000)
    clk_set_sys_lock(24 * 1000000, 0);
    clk_set("sys", TCFG_CLOCK_SYS_HZ);
    /* clk_dump(); */

    power_reset_source_dump();

    memory_init();

    wdt_init(WDT_4S);
    /* wdt_close(); */

    //删除其余库
    //  ../../bsp/include/liba/AC635N/chargestore.a

    extern u32 vm_start_addr;
    vm_start_addr = resfile_init();
    log_info("%s[vm_start_addr:0x%x]", __func__, vm_start_addr);

    //删除库 ../../bsp/include/liba/AC635N/vm.a
    /* vm_init_app(); */

    board_init();

    request_irq(1, 2, exception_irq_handler, 0);

    debug_init();

    /* timer1_init(); */

    msg_init();

    /* io_debug(0); */

    log_info("%s uart update -> origin", __func__);
    extern void user_flash_test(void);
    /* user_flash_test(); */
    log_info("%s uart update -> ok", __func__);

    user_main();

    return 0;
}

void io_debug(u8 en)
{
    u32 gpio = IO_PORTC_02;
	gpio_set_direction(gpio, 0);
	gpio_set_die(gpio, 1);
    if(en){
        gpio_write(gpio, 1);
    }else{
        gpio_write(gpio, 0);
    }
}
