#include "typedef.h"
#include "printf.h"
#include "mask_api.h"
#include "irq.h"
#ifdef CONFIG_CPU_BR33
#include "power/pmc/pmc_csfr.h"
#include "power/pmc/pmc_q32dsp_csfr.h"
#endif

//===========================

#define OS_CPU_ID 0

#if defined(__PI32__)
#define Q32MARO j32CPU
#elif defined(__Q32S__)
#define Q32MARO q32small
#else
#define Q32MARO q32DSP
#endif

#define     CPU_ETM_PC3     Q32MARO(OS_CPU_ID)->ETM_PC3
#define     CPU_ETM_PC2     Q32MARO(OS_CPU_ID)->ETM_PC2
#define     CPU_ETM_PC1     Q32MARO(OS_CPU_ID)->ETM_PC1
#define     CPU_ETM_PC0     Q32MARO(OS_CPU_ID)->ETM_PC0
#define     CPU_ETM_CON     Q32MARO(OS_CPU_ID)->ETM_CON

#define     _EMU_CON        Q32MARO(OS_CPU_ID)->EMU_CON
#define     _EMU_MSG        Q32MARO(OS_CPU_ID)->EMU_MSG
//PC越界检测
#define     _DSP_PC_LIML0   Q32MARO(OS_CPU_ID)->LIM_PC0_L
#define     _DSP_PC_LIMH0   Q32MARO(OS_CPU_ID)->LIM_PC0_H
#define     _DSP_PC_LIML1   Q32MARO(OS_CPU_ID)->LIM_PC1_L
#define     _DSP_PC_LIMH1   Q32MARO(OS_CPU_ID)->LIM_PC1_H
#define     _DSP_PC_LIML2   Q32MARO(OS_CPU_ID)->LIM_PC2_L
#define     _DSP_PC_LIMH2   Q32MARO(OS_CPU_ID)->LIM_PC2_H


//====================================================================//
//                   CPU内核异常检测部分                              //
//====================================================================//
//栈溢出检测
#define _EMU_SSP_H              Q32MARO(OS_CPU_ID)->EMU_SSP_H
#define _EMU_SSP_L              Q32MARO(OS_CPU_ID)->EMU_SSP_L
#define _EMU_USP_H              Q32MARO(OS_CPU_ID)->EMU_USP_H
#define _EMU_USP_L              Q32MARO(OS_CPU_ID)->EMU_USP_L

#define _ETM_CON                Q32MARO(OS_CPU_ID)->ETM_CON
#define _ESU_CON                Q32MARO(OS_CPU_ID)->ESU_CON

//EMU_CON 异常检测使能开关
#define EMU_MISALIGN_EN     (1u << 0)
#define EMU_ILLEGAL_EN      (1u << 1)
#define EMU_DIV0_EN         (1u << 2)
#define EMU_SP_OV_EN        (1u << 3)
#define EMU_PC_LIMIT_EN     (1u << 4)
#define EMU_WP0_ERR_EN      (1u << 8)
#define EMU_FPU_INE_EN      (1u << 16)
#define EMU_FPU_HUGE_EN     (1u << 17)
#define EMU_FPU_TINY_EN     (1u << 18)
#define EMU_FPU_INF_EN      (1u << 19)
#define EMU_FPU_INV_EN      (1u << 20)
#define EMU_DCU_ERR_EN      (1u << 29)
#define EMU_ICU_ERR_EN      (1u << 30)
#define EMU_SYS_ERR_EN      (1u << 31)

//ETM模块使能开关
#define ETM_PC_TRACE_EN     (1u << 0)
#define ETM_WP_ERR_MODE     (1u << 1)
#define ETM_WP_DREV         (1u << 8)

extern void exception_irq_handler(void);

#ifdef JL_MPU
#define _MPU_WR_SFR_EN 	        do{JL_MPU->WREN = 0xE7;}while(0)
#define _MPU_WR_EN			    JL_MPU->WREN
/*--------------------------------------------------
                 MPU权限越界检测设置
--------------------------------------------------*/
#define MPU_MAX_SIZE    		4 //MPU区域限制框个数

static void mpu_enter_critical()
{
    while (!(_MPU_WR_EN	& BIT(0))) {
        _MPU_WR_SFR_EN;
    }
}

static void mpu_exit_critical()
{
    while (_MPU_WR_EN & BIT(0)) {
        _MPU_WR_SFR_EN;
    }
}

static void mpu_privilege(int idx, u8 type, u8 did, u8 x, u8 r, u8 w)
{
    u8 i;

    switch (type) {
    case 'C':
        JL_MPU->CON[idx] |= ((x) ? MPU_XEN : 0) | ((r) ? MPU_REN : 0) | ((w) ? MPU_WEN : 0);
        break;
    case 'P':
        JL_MPU->CON[idx] |= ((r) ? MPU_PREN : 0) | ((w) ? MPU_PWEN : 0);
        break;
    case '0':
    case '1':
    case '2':
        i = type - '0';
        JL_MPU->CID[idx] |= MPU_IDx_cfg(i, did);
        JL_MPU->CON[idx] |= MPU_IDx_pen(i, ((r) ? 1 : 0), ((w) ? 1 : 0));
        break;
    default:
        break;
    }
}

// [MPU format]
// begin | end | privilege | inv | pid0_privilege |
static int __parser(int idx, const char *format, va_list argptr)
{
    u8 type = 0;
    u8 did = 0; //device id
    u8 privilege = 0;

    while (*format) {
        switch (*format) {
        case 'C':
            mpu_privilege(idx, type, did, privilege & BIT(2), privilege & BIT(1), privilege & BIT(0)); //set last device privilege
            did = 0;
            type = *format;
            privilege = 0; //dev init, clear privilege
            break;
        case 'P':
            mpu_privilege(idx, type, did, privilege & BIT(2), privilege & BIT(1), privilege & BIT(0)); //set last device privilege
            did = 0;
            type = *format;
            privilege = 0;
            break;
        case '0':
        case '1':
        case '2':
        case '3':
            mpu_privilege(idx, type, did, privilege & BIT(2), privilege & BIT(1), privilege & BIT(0)); //set last device privilege
            did = va_arg(argptr, int);
            type = *format;
            privilege = 0;
            break;

        case 'w':
            privilege |= BIT(0); //cpu/peripheral write en
            break;
        case 'r':
            privilege |= BIT(1); //cpu/peripheral read en
            break;
        case 'x':
            privilege |= BIT(2); //cpu/peripheral execute en
            break;

        default:
            break;
        }
        format++;
    }
    mpu_privilege(idx, type, did, privilege & BIT(2), privilege & BIT(1), privilege & BIT(0)); //set the last device privilege

    return 1;
}

//=================================================================================//
//@brief: 内存权限保护接口, 可用于对某区域地址配置访问权限, 超出权限则触发系统异常
//@input:
// 		idx: 内存保护框索引, 0 ~ 3, 其中系统保留使用限制框0和限制框3, 用户可以使用限制框1和限制框2, 用于调试;
// 		begin: 保护内存开始地址;
//      end:   保护内存结束地址;
//      inv:   0: 内存权限检测框内, 1: 内存权限检测框外;
//      format:  设置设备权限, 最多支持cpu + 3个外设读写权限;
// 			   note: 当允许所有外设可读写时Prw, 传入的id0/1/2变为不允许访问
//@return:  NULL;
//@note:
//@example: 设置限制框2, cpu可读写权限, USB可以读写, BT可读
//        mpu_set(2, begin, end, 0, "Crw0rw1r", get_dev_id("DBG_USB"), get_dev_id("DBG_BT"));
//=================================================================================//

__attribute__((weak))
void mpu_set(int idx, u32 begin, u32 end, u32 inv, const char *format, ...)
{
    printf("%s, %d\n", __FUNCTION__, __LINE__);
    if (idx > (MPU_MAX_SIZE - 1)) {
        return;
    }
    _EMU_CON |=  EMU_SYS_ERR_EN;

    mpu_enter_critical();

    // 由于mpu没有开关,所以在修改权限前(即JL_MPU->CON,JL_MPU->CID),应该先关闭mpu对某块内存的保护(即JL_MPU->BEG,JL_MPU->END设为0)
    // 否则当某个外设通过DMA访问内存的同时修改了权限(即JL_MPU->CON,JL_MPU->CID),则会触发mpu保护
    // 关闭MPU有两种方法:1,将JL_MPU->CON[x] = 0; 2,将JL_MPU->BEG[x] = 0 && JL_MPU->END = 0
    JL_MPU->CON[idx] = 0;
    JL_MPU->CID[idx] = 0;

    JL_MPU->BEG[idx] = 0;
    JL_MPU->END[idx] = 0;

    if (inv) {
        JL_MPU->CON[idx] = MPU_INV ;
    }

    va_list argptr;
    va_start(argptr, format);

    __parser(idx, format, argptr);

    va_end(argptr);

    JL_MPU->BEG[idx] = begin;
    JL_MPU->END[idx] = end;

    mpu_exit_critical();

    _EMU_CON |= EMU_SYS_ERR_EN;

    printf("JL_MPU->CON[%d] 0x%x\n", idx, JL_MPU->CON[idx]);
    printf("JL_MPU->CID[%d] 0x%x\n", idx, JL_MPU->CID[idx]);
    printf("JL_MPU->BEG[%d] 0x%x\n", idx, JL_MPU->BEG[idx]);
    printf("JL_MPU->END[%d] 0x%x\n", idx, JL_MPU->END[idx]);
}
#endif

static void emu_enable(u8 en)
{

#ifdef CONFIG_CPU_BR33
    //BR33需要清除SYS_ERR异常状态，由maskrom因apphead被破坏后读取了非法地址引入，以下为规避动作
    u32 creg, preg;
    if (!(JL_CEMU->WREN & BIT(0))) {
        JL_CEMU->WREN = 0xe7;
    }
    if (!(JL_PMC_CEMU->WREN & BIT(0))) {
        JL_PMC_CEMU->WREN = 0xe7;
    }

    creg = JL_CEMU->CON2;
    preg = JL_PMC_CEMU->CON2;
    JL_CEMU->CON2 &= ~BIT(18);
    JL_PMC_CEMU->CON2 &= ~BIT(7);

    JL_CEMU->MSG0 = 0xFFFFFFFF;
    JL_CEMU->MSG1 = 0xFFFFFFFF;
    JL_CEMU->MSG2 = 0xFFFFFFFF;
    JL_CEMU->MSG3 = 0xFFFFFFFF;
    _EMU_MSG = 0;
    if (JL_CEMU->WREN & BIT(0)) {
        JL_CEMU->WREN = 0xe7;
    }
    printf("_EMU_MSG = 0x%x\n", _EMU_MSG);
    printf("JL_CEMU->MSG0 = 0x%x\n", JL_CEMU->MSG0);
    printf("JL_CEMU->MSG1 = 0x%x\n", JL_CEMU->MSG1);
    printf("JL_CEMU->MSG2 = 0x%x\n", JL_CEMU->MSG2);
    printf("JL_CEMU->MSG3 = 0x%x\n", JL_CEMU->MSG3);

    /////////////////////////////////////////////////////

    pmc_q32DSP(0)->EMU_MSG = 0xFFFFFFFF;
    pmc_q32s(0)->EMU_MSG = 0xFFFFFFFF;
    JL_PMC_CEMU->MSG0 = 0xFFFFFFFF;
    JL_PMC_CEMU->MSG1 = 0xFFFFFFFF;
    JL_PMC_CEMU->MSG2 = 0xFFFFFFFF;
    JL_PMC_CEMU->MSG3 = 0xFFFFFFFF;


    JL_CEMU->CON2 = creg;
    JL_PMC_CEMU->CON2 = preg;


    if (JL_PMC_CEMU->WREN & BIT(0)) {
        JL_PMC_CEMU->WREN = 0xe7;
    }
    printf("pmc_q32DSP(0)->EMU_MSG = 0x%x\n", pmc_q32DSP(0)->EMU_MSG);
    printf("pmc_q32s(0)->EMU_MSG = 0x%x\n", pmc_q32s(0)->EMU_MSG);
    printf("JL_PMC_CEMU->MSG0 = 0x%x\n", JL_PMC_CEMU->MSG0);
    printf("JL_PMC_CEMU->MSG1 = 0x%x\n", JL_PMC_CEMU->MSG1);
    printf("JL_PMC_CEMU->MSG2 = 0x%x\n", JL_PMC_CEMU->MSG2);
    printf("JL_PMC_CEMU->MSG3 = 0x%x\n", JL_PMC_CEMU->MSG3);
#endif

    if (en) {
        _EMU_CON |= EMU_MISALIGN_EN | EMU_ILLEGAL_EN | EMU_DIV0_EN | EMU_SP_OV_EN;
    } else {
        _EMU_CON = 0;
    }
    printf("_EMU_CON : 0x%x\n", _EMU_CON);
}

static void debug_emu_info(void)
{
    printf("_EMU_CON : 0x%x\n", _EMU_CON);
    printf("SSP_H : 0x%x\n", _EMU_SSP_H);
    printf("SSP_L : 0x%x\n", _EMU_SSP_L);
    printf("USP_H : 0x%x\n", _EMU_USP_H);
    printf("USP_L : 0x%x\n", _EMU_USP_L);
}

/*--------------------------------------------------
                 堆栈溢出检测设置
--------------------------------------------------*/
static void emu_stack_limit_set(u8 mode, u32 limit_l, u32 limit_h)
{
    if (mode) {
        _EMU_SSP_H = limit_h;
        _EMU_SSP_L = limit_l;
        printf("SSP_H : 0x%x\n", _EMU_SSP_H);
        printf("SSP_L : 0x%x\n", _EMU_SSP_L);
    } else {
        _EMU_USP_H = limit_h;
        _EMU_USP_L = limit_l;
        printf("USP_H : 0x%x\n", _EMU_USP_H);
        printf("USP_L : 0x%x\n", _EMU_USP_L);
    }
}



static void trace_call_stack()
{
    printf("\r\nCPU trace: ");
    printf("0x%x", CPU_ETM_PC3);
    printf("-->");
    printf("0x%x", CPU_ETM_PC2);
    printf("-->");
    printf("0x%x", CPU_ETM_PC1);
    printf("-->");
    printf("0x%x", CPU_ETM_PC0);
    printf("\r\n");
}

static void pc_trace_enable()
{
    CPU_ETM_CON |= BIT(0);
}

static void pc_rang_limit0(void *low_addr, void *high_addr)
{
    _DSP_PC_LIML0 = (u32)low_addr;
    _DSP_PC_LIMH0 = (u32)high_addr;
}

void pc_rang_limit1(void *low_addr, void *high_addr)
{
    _DSP_PC_LIML1 = (u32)low_addr;
    _DSP_PC_LIMH1 = (u32)high_addr;
}

void pc_rang_limit2(void *low_addr, void *high_addr)
{
    _DSP_PC_LIML2 = (u32)low_addr;
    _DSP_PC_LIMH2 = (u32)high_addr;
}


static void pc_limit_enable(u8 enable)
{
    if (enable) {
        extern u32 text_begin;
        extern u32 text_end;
        __attribute__((weak))extern u32 data_addr;
        __attribute__((weak))extern u32 data_size;
        __attribute__((weak))extern u32 _MASK_ROM_ADDR;
        __attribute__((weak))extern u32 _MASK_ROM_END;
        if (&_MASK_ROM_ADDR == NULL || &_MASK_ROM_END == NULL) {
            printf("no maskrom addr\n");
            return;
        }

        ////maskrom code range
        pc_rang_limit2(&_MASK_ROM_ADDR, &_MASK_ROM_END);

        //ram code
        if ((((u32)&data_addr) != 0) && (((u32)&data_size) != 0)) {
            pc_rang_limit1(&data_addr, (void *)((u32)&data_addr + (u32)&data_size));
        }

        //flash code range
        pc_rang_limit0(&text_begin, &text_end);


        printf("pc_limit0: 0x%x ~ 0x%x\n",  _DSP_PC_LIML0 & 0x7FFFFFF, _DSP_PC_LIMH0 & 0x7FFFFFF);
        printf("pc_limit1: 0x%x ~ 0x%x\n",  _DSP_PC_LIML1 & 0x7FFFFFF, _DSP_PC_LIMH1 & 0x7FFFFFF);
        printf("pc_limit2: 0x%x ~ 0x%x\n",  _DSP_PC_LIML2 & 0x7FFFFFF, _DSP_PC_LIMH2 & 0x7FFFFFF);

        _EMU_CON |= EMU_PC_LIMIT_EN;
    } else {
        _EMU_CON &= ~EMU_PC_LIMIT_EN;
        pc_rang_limit2(0, 0);
        pc_rang_limit1(0, 0);
        pc_rang_limit0(0, 0);
    }
}

static void stack_limit_enable(void)
{
    extern u32 _cpu0_sstack_begin;
    extern u32 _cpu0_sstack_end;
    emu_stack_limit_set(1, (u32)&_cpu0_sstack_begin, (u32)&_cpu0_sstack_end); //bss_begin have tobe _stack start
    emu_stack_limit_set(0, (u32)&_cpu0_sstack_begin, (u32)&_cpu0_sstack_end);
    _EMU_CON |= EMU_SP_OV_EN;
}

static void check_stack_usage(u32 stack_low, u32 stack_high)
{
    uint8_t *low = (uint8_t *)stack_low;
    uint8_t *high = (uint8_t *)stack_high;

    // 参数检查
    if (low >= high) {
        return;
    }

    // 从低地址向高地址扫描，寻找第一个非0字节
    uint8_t *current = low;
    while (current < high && *current == 0) {
        current++;
    }

    // 计算已使用的栈空间
    u32 used_stack = high - current;
    u32 total_stack = high - low;

    printf("  high: 0x%x\n", high);
    printf("  low: 0x%x\n", low);
    printf("  total: 0x%x\n", total_stack);
    printf("  used: 0x%x\n", used_stack);
    printf("  last: 0x%x\n", total_stack - used_stack);
}

void print_stack_usage(void)
{
    extern u32 _cpu0_sstack_begin;
    extern u32 _cpu0_sstack_end;

    printf("stack:\n");
    check_stack_usage((u32)&_cpu0_sstack_begin, (u32)&_cpu0_sstack_end);
}

void print_stack(void)
{
    extern u32 _cpu0_sstack_begin;
    extern u32 _cpu0_sstack_end;

    printf_buf((u8 *)((u32)&_cpu0_sstack_begin), (u32)&_cpu0_sstack_end - (u32)&_cpu0_sstack_begin);
}



static void exception_analyze(u32 *sp)
{
    u32 cur_ssp;
    __asm__ volatile("%0 = sp ;" : "=r"(cur_ssp));
    cur_ssp -= (24 * 4); // 24 registers;
    unsigned int reti = sp[16];
    // unsigned int rete = sp[17];
    // unsigned int retx = sp[18];
    unsigned int rets = sp[19];
    // unsigned int psr  = sp[20];
    // unsigned int icfg = sp[21];
    unsigned int usp  = sp[22];
    unsigned int ssp  = sp[23];
    trace_call_stack();
    printf("reti %x\n", reti);
    printf("rets %x\n", rets);
    printf("ssp %x\n", ssp);
    printf("cur_ssp %x\n", cur_ssp);
    printf("usp %x\n", usp);
    //Dump R0 ~ R15
    for (int i = 0; i < 16; ++i) {
        printf("R%d: %x\n", i, sp[i]);
    }
    printf("emu_msg:0x%x\n", _EMU_MSG);
    printf("JL_CEMU->MSG0:0x%x\n", JL_CEMU->MSG0);
    printf("JL_CEMU->MSG1:0x%x\n", JL_CEMU->MSG1);
    printf("JL_CEMU->MSG2:0x%x\n", JL_CEMU->MSG2);
    printf("JL_HEMU->MSG0:0x%x\n", JL_HEMU->MSG0);
    printf("JL_LEMU->MSG0:0x%x\n", JL_LEMU->MSG0);
    print_stack_usage();
    while (1);
}

static void exception_clear(void)
{
    // 清除异常标记位
#ifdef CONFIG_CPU_BR31
    if (!(JL_LEMU->WREN & BIT(0))) {
        JL_LEMU->WREN = 0xe7;
    }
    JL_LEMU->MSG0 = 0xffffffff;
    JL_LEMU->MSG1 = 0xffffffff;
    JL_LEMU->MSG2 = 0xffffffff;
    JL_LEMU->MSG3 = 0xffffffff;
    if (JL_LEMU->WREN & BIT(0)) {
        JL_LEMU->WREN = 0xe7;
    }

    if (!(JL_HEMU->WREN & BIT(0))) {
        JL_HEMU->WREN = 0xe7;
    }
    JL_HEMU->MSG0 = 0xffffffff;
    JL_HEMU->MSG1 = 0xffffffff;
    JL_HEMU->MSG2 = 0xffffffff;
    JL_HEMU->MSG3 = 0xffffffff;
    if (JL_HEMU->WREN & BIT(0)) {
        JL_HEMU->WREN = 0xe7;
    }

    // _ICU_EMU_MSG = 0xffffffff;
    // _DCU_EMU_MSG = 0xffffffff;

    if (!(JL_CEMU->WREN & BIT(0))) {
        JL_CEMU->WREN = 0xe7;
    }
    JL_CEMU->MSG0 = 0xffffffff;
    JL_CEMU->MSG1 = 0xffffffff;
    JL_CEMU->MSG2 = 0xffffffff;
    JL_CEMU->MSG3 = 0xffffffff;
    if (JL_CEMU->WREN & BIT(0)) {
        JL_CEMU->WREN = 0xe7;
    }

    _EMU_MSG = 0xffffffff;
#endif

}

__attribute__((noinline))
u32 fault_test(u32 addr)
{
    u32 a = 0;
    u32 b = (u32)exception_analyze;

    a = addr + 0x2;
    *(u32 *)(a % b) = 0x100;
    return a + b;
}


__attribute__((weak))
void exception_init(void)
{
    exception_clear();
#ifdef __DEBUG
    mask_api_init(putchar, exception_analyze);
#else
    mask_api_init(putchar, NULL);
#endif

    pc_trace_enable();
    pc_limit_enable(true);
    stack_limit_enable();
    emu_enable(true);
}

__attribute__((weak))
void exception_deinit(void)
{
    emu_enable(false);
}
