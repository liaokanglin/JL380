#include "asm/includes.h"
#include "system/includes.h"
#include "app_config.h"
#include "asm/power_interface.h"

#define LOG_TAG             "[SETUP]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

extern void sys_timer_init(void);
extern void tick_timer_init(void);
extern void exception_irq_handler(void);
extern int __crc16_mutex_init();
extern void debug_uart_init();
extern void boot_power_init();
extern void perf_counter_init(void);
extern void hwi_all_close(void);
/* --------------------------------------------------------------------------*/
/**
 * @brief 裸机程序入口
 */
/* ----------------------------------------------------------------------------*/
void system_main(void)
{
    //分支预测
    q32DSP(core_num())->PMU_CON1 &= ~BIT(8);

    wdt_disable();

#if (TCFG_MAX_LIMIT_SYS_CLOCK==MAX_LIMIT_SYS_CLOCK_160M)
    clk_early_init(PLL_REF_XOSC_DIFF, TCFG_CLOCK_OSC_HZ, 240 * MHz);//  240:max clock 160
#else
    clk_early_init(PLL_REF_XOSC_DIFF, TCFG_CLOCK_OSC_HZ, 192 * MHz);
#endif

    //heap内存管理，STDIO需要heap
    memory_init();

    //uart init
    debug_uart_init();

    //STDIO init
    log_early_init(1024 * 2);

    //debug info
    printf("%s : %s %s", __FUNCTION__, __DATE__, __TIME__);

    while (1) {
        asm("idle");
    }
}

/* --------------------------------------------------------------------------*/
/**
 * @brief 裸机环境启动，进入无操作系统环境
 */
/* ----------------------------------------------------------------------------*/
#define SYSTEM_SSP_SIZE 512
u32 system_ssp_stack[SYSTEM_SSP_SIZE];//2Kbyte
void system_start(void)
{
    asm("ssp = %0"::"i"(system_ssp_stack + SYSTEM_SSP_SIZE));
    asm("r0 = %0"::"i"(system_main));
    asm("reti = r0");
    asm("rti");
}


#if CONFIG_DEBUG_ENABLE || CONFIG_DEBUG_LITE_ENABLE
#endif





void cpu_assert_debug()
{
#if CONFIG_DEBUG_ENABLE
    log_flush();
    local_irq_disable();
    while (1);
#else
    P3_PCNT_SET0 = 0xac;
    cpu_reset();
#endif
}
_NOINLINE_
void cpu_assert(char *file, int line, bool condition, char *cond_str)
{
    if (config_asser) {
        if (!(condition)) {
            printf("cpu %d file:%s, line:%d\n", current_cpu_id(), file, line);
            printf("ASSERT-FAILD: %s\n", cond_str);
            cpu_assert_debug();
        }
    } else {
        if (!(condition)) {
            system_reset(ASSERT_FLAG);
        }
    }
}

extern void sputchar(char c);
extern void sput_buf(const u8 *buf, int len);
void sput_u32hex(u32 dat);



__attribute__((weak))
void maskrom_init(void)
{
    return;
}

extern u32 pmc_ram_bss_begin;
extern u32 pmc_ram_bss_size;
extern u32 pmc_ram_data_code_begin;
extern u32 pmc_ram_data_code_addr;
extern u32 pmc_ram_data_code_size;

void pmc_section_init(void)
{
#if (PMC_CPU_CORE_NUM == 0)
    // bss
    memset((u8 *)&pmc_ram_bss_begin, 0, (u32)&pmc_ram_bss_size);
    // data/data_code/code
    memcpy((u8 *)&pmc_ram_data_code_addr, (u8 *)&pmc_ram_data_code_begin, (u32)&pmc_ram_data_code_size);
#endif
}



extern u32 FREE_DACHE_WAY;
extern u32 FREE_IACHE_WAY;

extern u32 dcache_ram_bss_begin;
extern u32 dcache_ram_bss_size;
extern u32 dcache_ram_bss_end;

extern u32 dcache_ram_data_addr;
extern u32 dcache_ram_data_begin;
extern u32 dcache_ram_data_size;

extern u32 icache_ram_bss_begin;
extern u32 icache_ram_bss_size;
extern u32 icache_ram_bss_end;

extern u32 icache_ram_data_code_addr;
extern u32 icache_ram_data_code_begin;
extern u32 icache_ram_data_code_size;

__attribute__((weak))
AT(.must_ram_code)
void cache_ram_init(void)
{
#if (TCFG_FREE_ICACHE_WAY || TCFG_FREE_DCACHE_WAY)
    if (current_cpu_id() == 0) {
        // 用 volatile 避免被优化而导致出错
        volatile u8 dcache_way = 4 - (u32)(&FREE_DACHE_WAY);
        volatile u8 icache_way = 4 - (u32)(&FREE_IACHE_WAY);

        DcuInitial();
        if (dcache_way != 4) {
            /* memset((void *)(0x7d70000 + 0xF800), 0, 0xFC00 - 0xF800);   // 清空 lru */
            // 空出way当ram用
            DcuSetWayNum(dcache_way);

            memset((u8 *)(&dcache_ram_bss_begin), 0, (u32)&dcache_ram_bss_size);
            memcpy((u8 *)&dcache_ram_data_addr, (u8 *)&dcache_ram_data_begin, (u32)&dcache_ram_data_size);
        }

        if (icache_way != 4) {
            IcuFlushinvAll();
            DcuFlushinvAll();

            IcuDisable();
            /* memset((void *)(0x7dc0000 + 0xF800), 0, 0xFC00 - 0xF800);  // 清空 lru */
            IcuInitial();
            // 空出way当ram用
            IcuSetWayNum(icache_way);

            memset((u8 *)(&icache_ram_bss_begin), 0, (u32)&icache_ram_bss_size);
            memcpy((u8 *)&icache_ram_data_code_addr, (u8 *)&icache_ram_data_code_begin, (u32)&icache_ram_data_code_size);
        }
    }
#endif
    if (current_cpu_id()) {
        IcuInitial();
        /* DcuInitial(); */
    }
}

AT(.must_ram_code)
void icache_way_switch(u8 num)
{
    local_irq_disable();

    IcuFlushinvAll();
    IcuDisable();
    IcuInitial();
    IcuSetWayNum(num);
    IcuEnable();

    local_irq_enable();
}

#if (CPU_CORE_NUM > 1)
void cpu1_setup_arch()
{
    q32DSP(core_num())->PMU_CON1 &= ~BIT(8); //open bpu

    request_irq(IRQ_EXCEPTION_IDX, 7, exception_irq_handler, 1);

    //用于控制其他核进入停止状态。
    extern void cpu_suspend_handle(void);
    request_irq(IRQ_SOFT0_IDX + OS_SYNC_SOFT_IRQ_ID, 7, cpu_suspend_handle, 0);
    request_irq(IRQ_SOFT0_IDX + OS_SYNC_SOFT_IRQ_ID, 7, cpu_suspend_handle, 1);
    irq_unmask_set(IRQ_SOFT0_IDX + OS_SYNC_SOFT_IRQ_ID, 0, 0); //设置CPU0软中断0为不可屏蔽中断
    irq_unmask_set(IRQ_SOFT0_IDX + OS_SYNC_SOFT_IRQ_ID, 0, 1); //设置CPU1软中断1为不可屏蔽中断

#if defined(CONFIG_PSRAM_ENABLE) || defined(CONFIG_CODE_MOVABLE_ENABLE) || defined(CONFIG_DLL_ENABLE)
    pc_limit_enable(0);
#endif
    debug_init();
}

void cpu1_main()
{
    extern void cpu1_run_notify(void);
    cpu1_run_notify();

    interrupt_init();

    q32DSP(core_num())->PMU_CON1 &= ~BIT(8); //分支预测
    cpu1_setup_arch();

    os_start();

    log_e("os err \r\n") ;
    while (1) {
        __asm__ volatile("idle");
    }
}

#else

void cpu1_main()
{

}
#endif /* #if (CPU_CORE_NUM > 1) */

//==================================================//

/* extern void gpio_longpress_pin0_reset_config(u32 pin, u32 level, u32 time); */
void memory_init(void);

__attribute__((weak))
void app_main()
{
    while (1) {
        asm("idle");
    }
}

/* 上电次数记录用的魔术标记，用于判断 .noinit_ram 中是否已有有效记录 */
#define NOINIT_RECORD_MAGIC     0x12344321

/*
 * 上电次数记录。放在 .noinit_ram 段，该段不会被开机 bss 清零，
 * 因此可跨复位保留，需配合链接脚本中的 .noinit_ram 输出段。
 */
static volatile u32 no_init_record_buf[2] ALIGNED(4) AT(.noinit_ram);

/*
 * 开机时打印各核的 ETM 追踪寄存器，用于还原上一次复位前各核的执行位置；
 * 同时统计累计上电次数。注意本函数在 CPU1 启动前调用，读到的 CPU1 寄存器
 * 反映的是复位前的状态，而非当前调用栈。
 */
static void trace_call_stack(void)
{
    if (no_init_record_buf[0] != NOINIT_RECORD_MAGIC) {
        no_init_record_buf[0] = NOINIT_RECORD_MAGIC;
        no_init_record_buf[1] = 0;
        printf("\nCPU FIRST POWER ON! \n");
    } else {
        /* 打印的是本次上电之前已发生的上电次数 */
        printf("\nCPU POWER ON COUNT [%u] \n", no_init_record_buf[1]);
    }

    no_init_record_buf[1]++;

    for (int c = 0; c < CPU_CORE_NUM; c++) {
        puts("\r\nCPU");
        putchar('0' + c);
        puts(" Trace: ");
        put_u32hex(q32DSP(c)->ETM_PC3);
        puts("-->");
        put_u32hex(q32DSP(c)->ETM_PC2);
        puts("-->");
        put_u32hex(q32DSP(c)->ETM_PC1);
        puts("-->");
        put_u32hex(q32DSP(c)->ETM_PC0);
        puts("\r\n");
    }
}

#define TCFG_PMC_DEBUG_UART_BAUDRATE    1000000
static int pmc_debug_uart_config_init(void)
{
    /* pmc_debug_uart_config(PMC_DBG_UART_CORE_Q32F, IO_PORTD_00, TCFG_PMC_DEBUG_UART_BAUDRATE); */
    /* pmc_debug_uart_config(PMC_DBG_UART_CORE_Q32S, IO_PORTD_01, TCFG_PMC_DEBUG_UART_BAUDRATE); */
    return 0;
}

void setup_arch(void)
{
    /* asm("trigger"); */

    //system_start();

    hwi_all_close();

    /* gpio_longpress_pin0_reset_config(IO_PORTB_01, 0, 0); */

    memory_init();

    boot_power_init();
    pmc_debug_uart_config_init();

#if CONFIG_DEBUG_ENABLE || CONFIG_DEBUG_LITE_ENABLE
    debug_uart_init();
#if CONFIG_DEBUG_ENABLE
    log_early_init(1024 * 2);
#endif
#endif

    wdt_init(WDT_APP_INIT_TIME);

    /* wdt_disable(); */
    q32DSP(core_num())->PMU_CON1 &= ~BIT(8); //分支预测

    efuse_init();
    /* clk_voltage_init(TCFG_CLOCK_MODE, SYSVDD_VOL_SEL_126V); */
    /* xosc_hcs_trim(); */

    //Register debugger interrupt
    request_irq(0, 2, exception_irq_handler, 0);
    request_irq(1, 2, exception_irq_handler, 0);

    trace_call_stack();

#if defined(CONFIG_PSRAM_ENABLE) || defined(CONFIG_CODE_MOVABLE_ENABLE) || defined(CONFIG_DLL_ENABLE)
    pc_limit_enable(0);
#endif
    debug_init();

    sdfile_init();
    syscfg_tools_init();
    votp_cfg_addr_patch();


#if TCFG_CLOCK_OSC_ADJUST_ENABLE
    xosc_set_cap(TCFG_CLOCK_OSC_CAP, TCFG_CLOCK_OSC_CAP);
    xosc_set_cap_fine(TCFG_CLOCK_OSC_CAP_FINE, TCFG_CLOCK_OSC_CAP_FINE);
#endif
    /* clk_early_init(PLL_REF_XOSC_DIFF, TCFG_CLOCK_OSC_HZ, 480 * MHz); */
    clk_early_init(PLL_REF_XOSC_DIFF, TCFG_CLOCK_OSC_HZ, 768 * MHz);

#if TCFG_FIX_CLOCK_FREQ
    clk_set_api("sys", TCFG_FIX_CLOCK_FREQ);
#endif


    perf_counter_init();


    os_init();
    tick_timer_init();
    sys_timer_init();

    log_i("\n~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~");
    log_i("         setup_arch %s %s", __DATE__, __TIME__);
    log_i("~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n");

    power_early_flowing();

    clock_dump();

#ifdef CONFIG_CODE_MOVABLE_ENABLE
    code_movable_init();
#endif

    __crc16_mutex_init();


    app_main();
}

