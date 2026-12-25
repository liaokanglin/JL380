#ifdef SUPPORT_MS_EXTENSIONS_APP
#pragma bss_seg(".loader_main.data.bss")
#pragma data_seg(".loader_main.data")
#pragma const_seg(".loader_main.text.const")
#pragma code_seg(".loader_main.text")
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
#include "mask_api.h"
#include "norflash.h"
#include "nandflash.h"
/* #include "uboot.h" */
#include "jiffies.h"
#include "flash_wp.h"
#include "tzflash.h"
#include "ioctl_cmds.h"
#include "sys_timer.h"
#include "update_main.h"
#include "device.h"
#if USB_HOST_MODULE_CONTROL
#include "usb/host/usb_host.h"
#include "usb/host/usb_storage.h"
#endif
#if SD_MODULE_CONTROL
#include "sd_card.h"
#endif

#define LOG_TAG_CONST       MAIN
#define LOG_TAG             "[main]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE

#include "debug.h"
const int IRQ_AES_IP          = 3;   //aes


__attribute__((weak))
void platform_init()
{
}

#include "power/p33.h"
#include "gpio.h"
extern u32 get_power_pin_multi(u32 *gpio, u8 *level, u32 cnt);
#define PP_N  3//最多记录power_pin脚数
typedef struct  {
    u32 gpio[PP_N];
    u8 level[PP_N];
} PowerPin;
static PowerPin pp_handle = {0};

/* struct flash_platform_data inside_flash_pdata; */

void  soft_irq_handler(void)
{
    printf("%s\n", __func__);
}

extern void flash_fs_v2_update_init(void);
extern void p33_pinr_tmr_restart(void);
extern u8 p33_get_reset_pin(void);
extern void exception_init(void);
__attribute__((weak))extern void long_press_reset_keep_io_state();
void exception_analyze(unsigned int *sp);
void exception_irq_handler(void);
void port_init();

int norflash_dev_open(struct dev_node *node, struct device **device, void *arg);
int norflash_no_sr_mode_write_protect(u8 sr_mode, u8 wr_en_mode, u32 sr1, u32 sr2);
int tzflash_write_protect(u8 sr_mode, u8 wr_en_mode, u32 sr1, u32 sr2);

/* OTA 当前不使用 NAND/FTL：升级实际走 norflash（见 ex_flash_update.c 的 dev_open("norflash")）。
 * 如以后需要外挂 NAND，打开下面的宏即可。 */
// #define OTA_SUPPORT_NAND_FLASH

#ifdef OTA_SUPPORT_NAND_FLASH
#if defined(__SUPPORT_NAND_FLASH_FTL)
extern const struct device_operations nandflash_ftl_ops;
#endif
#endif

REGISTER_DEVICES(device_table) = {
#ifdef OTA_SUPPORT_NAND_FLASH
    /* 默认不注册 NAND/FTL：
     * 用 nandflash 会把 FTL 的大块 .bss（约 65KB）一起拉进 OTA loader。
     * 以后需要外挂 NAND 时，打开文件上方的 OTA_SUPPORT_NAND_FLASH 宏即可。 */
#if defined(__SUPPORT_NAND_FLASH)
    {"nandflash", &nandflash_dev_ops, NULL},
#endif
#if defined(__SUPPORT_NAND_FLASH_FTL)
    {"nandflash_ftl", &nandflash_ftl_ops, NULL},
#endif
#endif
#if 1//def ROM_SECURE_BOOT
    {"norflash", &flash_dev_ops, NULL},
#else
    {"norflash", &norflash_dev_ops, NULL},
#endif
#if USB_HOST_MODULE_CONTROL
    { "udisk0",   &mass_storage_ops, NULL},
#endif
#if SD_MODULE_CONTROL
    //TODO
    { "sd0",   &sd_dev_ops, NULL},
#endif
};

static struct flash_platform_data inside_flash_pdata;
u8 norflash_dtr_en = 0;
static void read_isd_cfg_ini(void)
{
    u8 *ptr = get_isd_cfg_ptr();
    u8 tmp_str[32];
    memset(tmp_str, 0, sizeof(tmp_str));
    memset((u8 *)&inside_flash_pdata, 0, sizeof(struct flash_platform_data));
    if (dec_isd_cfg_ini("SPI", tmp_str, ptr)) {
        inside_flash_pdata.spi_pdata.width = tmp_str[0] - '0';
        inside_flash_pdata.spi_pdata.clk_div = tmp_str[2] - '0';
        inside_flash_pdata.read_mode = tmp_str[4] - '0';
        inside_flash_pdata.spi_pdata.port = tmp_str[6] - '0';
    } else {
        inside_flash_pdata.spi_pdata.width = 2;
        inside_flash_pdata.spi_pdata.clk_div = 3;
        inside_flash_pdata.read_mode = 0;
        inside_flash_pdata.spi_pdata.port = 0;
    }
}


static void flash_remove_write_protection(void)
{
    //解除写保护
    /* norflash_no_sr_mode_write_protect(0, 0, 0, 0); */
    tzflash_write_protect(0, 0, 0, 0);
    //解wps保护,擦写flash
    struct tzflash_operation flash_set_wps_lock = {0};
    flash_set_wps_lock.write_en_sel = 1;
    flash_set_wps_lock.cmd = NORFLASH_CMD_GLOBAL_BS_UNLOCK;
    flash_set_wps_lock.cmd_width = 1;
    tzflash_ioctl(NULL, IOCTL_FLASH_OP, (u32)&flash_set_wps_lock);

}

void setup_init()
{
    //打开flash
    read_isd_cfg_ini();
#ifdef __UPDATE_RUN_RAM
    dev_open("norflash", (void *)&inside_flash_pdata);
#endif
#if !defined(CONFIG_CPU_BR33) && !defined(CONFIG_CPU_BR66)
    log_info(">>>[test]:tmp_buf =  sfc_con0 = 0x%x, sfc_con1 = 0x%x\n", JL_SFC->CON0, JL_SFC->CON1);
#endif
    //解除写保护
    flash_remove_write_protection();

    if (long_press_reset_keep_io_state != NULL) {
        log_info("long press keep\n");
        long_press_reset_keep_io_state();
    } else {
        //关闭长按复位,打印复位寄存器值方便查看  2023_10_07 by phewlee
        p33_get_reset_pin();
        reset_pin_close();
        p33_get_reset_pin();
    }

    extern void lrc_init(void);
    lrc_init();

    wdt_init(WDT_4s);

    /*初始化sys_timer*/
    sys_timer_init();
#if !defined(CONFIG_CPU_BD49) && !defined(CONFIG_CPU_BD47) && !defined(CONFIG_CPU_BD45)
    //TODO:
    /* sys_timer_add(NULL, (void *)p33_pinr_tmr_restart, 500); */
#endif

    //获取POWER_PIN参数, 防止部分触摸ic掉电一半再上电状态异常
#if (0 == UART_UPDATE_ONLY_TEST_MODE && UPDATE_GET_POWER_PIN)
    if (get_power_pin_multi(&pp_handle.gpio[0], &pp_handle.level[0], PP_N)) {
        for (int i = 0; i < PP_N; i++) {
            printf(">>>[test]:gpio[%d] = %d\n", i, pp_handle.gpio[i]);
            if (pp_handle.gpio[i] == 0) {
                break;
            }
            /* gpio_set_direction(pp_handle.gpio[i], 0); */
            /* gpio_set_die(pp_handle.gpio[i], 1); */
            //先输出低是为了释放该io的电容的电，达到快速拉低目的,防止部分触摸ic掉电一半再上电状态异常;
            /* gpio_set_output_value(pp_handle.gpio[i], 0); */
            gpio_set_mode(pp_handle.gpio[i], PORT_OUTPUT_LOW);
            udelay(100);
            if (pp_handle.level[i]) {
                gpio_set_mode(pp_handle.gpio[i], PORT_OUTPUT_HIGH);
            } else {
                gpio_set_mode(pp_handle.gpio[i], PORT_OUTPUT_LOW);
            }
            /* gpio_set_output_value(pp_handle.gpio[i], pp_handle.level[i]); */
        }
    }
#endif

#ifdef CONFIG_LOAD_PMC_ENABLE
    extern void lp_ipc_init();
    lp_ipc_init();
#endif
}

UPDATE_ARGS update_args = {0};

__attribute__((noreturn))
/* int main(void) */
int main(int argc, char *argv[])
{
    memcpy((void *)&update_args, (const void *)argc, sizeof(UPDATE_ARGS));
    /* u32 cnt =1000;                 */
    /* JL_PORTA->DIR &=~(BIT(5));     */
    /* while(cnt--){                  */
    /* JL_PORTA->OUT ^= (BIT(5)); */
    /* }                              */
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

#if (CONFIG_HIGH_PERFORMANCE)

    asm("btbclr");
    q32DSP(0)->PMU_CON1 &= ~BIT(8); //open bpu

#if (defined(CONFIG_CPU_BR63))
    //todo.. clk_set("sys", 96000000);
    SFR(JL_HSBCLK->HSB_SEL, 0, 3, 5);//sys 96MHz
#endif

#endif

#ifdef __DEBUG
    {
        u8 *ptr = get_isd_cfg_ptr();
        u32 ut_baud = 0;
        char uttx[8] = {0};
        memset(uttx, 0, sizeof(uttx));
        dec_isd_cfg_ini("UTTX", uttx, ptr);
        dec_isd_cfg_ini("UTBD", &ut_baud, ptr);

        debug_uart_init(uttx, ut_baud); //debug串口
    }
#endif

    exception_init();

    log_info("****************** ota_loader *****************\n\n");
    log_info(">>>[test]:update_args: flash_size, align_size, res0, res1, jlfs_err = 0x%x, 0x%x,0x%x,0x%x,0x%x\n", update_args.flash_size, update_args.align_size, update_args.res0, update_args.res1, update_args.jlfs_err);
    /* memset(((u8 *)get_sdk_swap_addr()) + 8, 0, 80#<{(| sizeof(UPDATA_PARM) |)}>#); */
    /* uboot_switch_test(); */


    setup_init();

    update_main();

    while (1) {
        putchar('p');
        asm("nop");
    }

}
