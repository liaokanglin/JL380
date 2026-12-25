#ifdef SUPPORT_MS_EXTENSIONS_APP
#pragma bss_seg(".loader_lite_main.data.bss")
#pragma data_seg(".loader_lite_main.data")
#pragma const_seg(".loader_lite_main.text.const")
#pragma code_seg(".loader_lite_main.text")
#endif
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
#include "sys_timer.h"
/* #include "exception.h" */
#include "update_main.h"
#include "norflash.h"
#include "mask_api.h"
#include "tzflash.h"
#include "ioctl_cmds.h"
#include "lib_include.h"



void port_init();
extern void OS_Tick_Timer_Init(void);
extern void sys_clk_init(u32 osc_freq, u32 sys_clk);
/* extern void mutual_loop(int flash_size, int align_size); */
extern void mutual_loop();
extern void chip_reset();
extern void debug_uart_init(const char *tx_pin, u32 baud);
extern void exception_init(void);

/* #define IO_N 3 */
/* void test_io(int x) */
/* { */
/*      */
/*     JL_PORTB->DIR &= ~BIT(IO_N); */
/*     #<{(| mdelay(20); |)}># */
/*     for (int i = 0; i < x; i++) */
/*     { */
/*         JL_PORTB->OUT ^= BIT(IO_N); */
/*     } */
/*     JL_PORTB->OUT |= BIT(IO_N); */
/* } */


#include "device.h"
#if USB_HOST_MODULE_CONTROL
#include "usb/host/usb_storage.h"
#endif
#if SD_MODULE_CONTROL
#include "sd_card.h"
#endif
#include "printf.h"
REGISTER_DEVICES(device_table) = {
#if USB_HOST_MODULE_CONTROL
    { "udisk0",   &mass_storage_ops, NULL},
#endif
#if SD_MODULE_CONTROL
    { "sd0",   &sd_dev_ops, NULL},
#endif

};

__attribute__((weak))
void exception_analyze(u32 *sp)
{
    unsigned int reti = sp[16];
    // unsigned int rete = sp[17];
    // unsigned int retx = sp[18];
    unsigned int rets = sp[19];
    // unsigned int psr  = sp[20];
    // unsigned int icfg = sp[21];
    unsigned int usp  = sp[22];
    unsigned int ssp  = sp[23];
    printf("reti %x\n", reti);
    printf("rets %x\n", rets);
    printf("ssp %x\n", ssp);
    printf("usp %x\n", usp);
    //Dump R0 ~ R15
    for (int i = 0; i < 16; ++i) {
        printf("R%d: %x\n", i, sp[i]);
    }
    while (1);
}

UPDATE_ARGS update_args = {0};

__attribute__((noreturn))
int main(int argc, char *argv[])
{
    /* #if defined(CONFIG_CPU_BD49) || defined(CONFIG_CPU_CD09) */
    /*     save_sfr_before_soft_reset(); */
    /* #endif */

#if !defined(CONFIG_CPU_WL83)
    /* port_init(); //io脚初始化 */
#endif

    u32 osc_freq = OSC_FREQ;
    u32 sys_clk = SYS_CLK;
#ifdef __DYNAMIC_CLOCK
    {
        u8 *ptr = get_isd_cfg_ptr();
        if (ptr) {
            if (dec_isd_cfg_ini("OSC_FREQ", &osc_freq, ptr) != sizeof(osc_freq)) {
                osc_freq = OSC_FREQ;
            }
            if (dec_isd_cfg_ini("SYS_CLK", &sys_clk, ptr) != sizeof(sys_clk)) {
                sys_clk = SYS_CLK;
            }
        }
    }
#endif
    sys_clk_init(osc_freq, sys_clk);


#if (OTA_LOADER_SEC_DEAL == 1)


#if !defined(CONFIG_CPU_WL83)
#ifdef __DEBUG
    {

        u8 *ptr = get_isd_cfg_ptr();
        u32 ut_baud = 0;
        char uttx[8] = {0};
        memset(uttx, 0, sizeof(uttx));
        if (ptr && dec_isd_cfg_ini("UTTX", uttx, ptr)
            && (dec_isd_cfg_ini("UTBD", &ut_baud, ptr) == sizeof(ut_baud))) {
            debug_uart_init(uttx, ut_baud); //debug串口
        }
    }

#if defined(FIRST_OTA_DEBUG_EXCEPTION) && FIRST_OTA_DEBUG_EXCEPTION
    exception_init();
#else
    mask_api_init(putchar, exception_analyze);
#endif

#else
    mask_api_init(NULL, NULL);
#endif
#endif

    printf("******************run first ota_loader *****************\n\n");
#if (defined(FIRST_BLE_UPDATA_SUPPORT_CONNECT) && FIRST_BLE_UPDATA_SUPPORT_CONNECT) || (defined(FIRST_EDR_UPDATA_SUPPORT_CONNECT) && FIRST_EDR_UPDATA_SUPPORT_CONNECT)
    sys_timer_init();
#else
    OS_Tick_Timer_Init();
#endif

    /* request_irq(1, 2, exception_irq_handler, 0); */
    /* debug_init(); */

    u32 cap = 0;
    int ret = tzflash_ioctl(NULL, IOCTL_GET_CAPACITY, (u32)&cap);
    if ((ret != 0) || (cap == 0)) {
        printf(">>>[test]:get flash capacity error, ret = %d, cap = 0x%x\n", ret, cap);
    }
    memcpy((void *)&update_args, (const void *)argc, sizeof(UPDATE_ARGS));
    update_args.flash_size = cap;
    update_args.align_size = 4096;
    printf(">>>[test]:flash_size = 0x%x, align_size = 0x%x, update_args->jlfserr = 0x%x\n", update_args.flash_size, update_args.align_size, update_args.jlfs_err);

    /* mutual_loop(cap, 4096); */
    mutual_loop();
    chip_reset();
#endif
    while (1);
}

