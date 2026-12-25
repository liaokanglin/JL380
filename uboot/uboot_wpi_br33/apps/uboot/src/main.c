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
#include "uboot.h"
#include "jiffies.h"
#include "flash_wp.h"
#include "usb/usb_common_def.h"

#define LOG_TAG_CONST       MAIN
#define LOG_TAG             "[main]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"


#ifdef __DEBUG
__attribute__((weak))
void exception_analyze(u32 *sp)
{
    unsigned int reti = sp[16];
    /* unsigned int rete = sp[17]; */
    /* unsigned int retx = sp[18]; */
    unsigned int rets = sp[19];
    /* unsigned int psr  = sp[20]; */
    /* unsigned int icfg = sp[21]; */
    unsigned int usp  = sp[22];
    unsigned int ssp  = sp[23];
    log_error("reti %x\n", reti);
    log_error("rets %x\n", rets);
    log_error("ssp %x\n", ssp);
    log_error("usp %x\n", usp);
    //Dump R0 ~ R15
    for (int i = 0; i < 16; ++i) {
        printf("R%d: %x\n", i, sp[i]);
    }
    while (1);
}
#endif

__attribute__((weak))
void platform_init()
{
}

u32 __attribute__((weak)) get_lrc_nr(void)
{
    return 0;
}

//void io_toggle()
//{
//    u32 cnt = 2 * 1;
//    JL_PORTA->OUT &=  ~BIT(4);
//    JL_PORTA->DIR &=  ~BIT(4);
//    while (cnt--) {
//        JL_PORTA->OUT ^=  BIT(4);
//    }
//}
__attribute__((noreturn))
int main(void)
{
    /* u32 cnt =1000; */
    /* JL_PORTA->DIR &=~(BIT(5)); */
    /* while(cnt--){ */
    /* JL_PORTA->OUT ^= (BIT(5)); */
    /* } */
    u32 osc_freq = OSC_FREQ;
    u32 sys_clk = SYS_CLK;
#ifdef __DYNAMIC_CLOCK
    {
        u8 *ptr = get_isd_cfg_ptr();
        dec_isd_cfg_ini("OSC_FREQ", &osc_freq, ptr);
        dec_isd_cfg_ini("SYS_CLK", &sys_clk, ptr);
    }

#endif

    sys_clk_init(osc_freq, sys_clk);

#ifdef __DEBUG
    {
        mask_api_init(putchar, exception_analyze);

        u8 *ptr = get_isd_cfg_ptr();
        u32 ut_baud = 0;
        char uttx[8] = {0};
        memset(uttx, 0, sizeof(uttx));
        dec_isd_cfg_ini("UTTX", uttx, ptr);
        dec_isd_cfg_ini("UTBD", &ut_baud, ptr);

        debug_uart_init(uttx, ut_baud); //debug串口
        /* debug_uart_init("PA09",1000000); //debug串口 */
    }
#else
    mask_api_init(NULL, NULL);
#endif

    /* irq_init(); */

    log_info("****************** uboot *****************\n\n");

//    void efuse_dump_all(void);
//   efuse_dump_all();

    arch_init();

    u32 err = jlfs_mount();//非0表示fs初始化失败，可能是升级未完成
    if (err) {
        log_error("jlfs_mount err:%d\n", err);
    }

    platform_init();

#ifdef __PASSIVE_UPDATE_EN
    u8 user_check_upgrade_handle(u32 jlfs_err);
    user_check_upgrade_handle(err);
#endif

    u8 check_upgrade_result = 0;
#if 0
    void user_check_upgrade(u32 err);
    user_check_upgrade(err);
#elif __SUPPORT_OTA
    check_upgrade_result = jl_check_upgrade(err);
#endif

#if TCFG_USB_HOST_ENABLE /* 与 usb_host_test.c 同口径: 非vendor芯片且使能主机时测试 */
    void usb_test();
    usb_test();
#endif

    /* if (check_upgrade_result == 0) { //ok */
    if (!err) { //ok
        sfc_mode_boot();
    }

    void goto_mask_updata(void);
    goto_mask_updata();



    while (1) {
        asm("nop");
    }

}
