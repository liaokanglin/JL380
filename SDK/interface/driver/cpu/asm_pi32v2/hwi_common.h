#ifndef ASM_PI32V2_HWI_COMMON_H
#define ASM_PI32V2_HWI_COMMON_H

/*
 * pi32v2 中断层公共部分: 由各芯片 asm/hwi.h 的 API 尾部收敛而来。
 * 薄壳(interface/driver/cpu/<chip>/asm/hwi.h)职责: IRQ_XXX_IDX 号表(硬件真值)、
 * MAX_IRQ_ENTRY_NUM(64/128)、IRQ_MEM_ADDR 兼容宏(老芯片)、以及各芯片差分 API
 * (br23/br25 的 2 参 irq_unmask_set / br33 的 32 项 IRQ_PMC 二级表 + get_irq_handler /
 * br66 的 PMC 表 / bd19 的 j32CPU 版 lp_waiting 等)。
 *
 * 参数(薄壳 include 本文件前定义):
 *   HWI_NO_UNMASK_SET     无公共层 3 参 irq_unmask_set(br23/br25 的 2 参版留薄壳)
 *   HWI_NO_UNMASK_UNSET   无 irq_unmask_unset(br27/28/29/31/67)
 *   HWI_NO_REG_SET_IP     无 reg_set_ip(br23/br25/bd19)
 *   HWI_NO_UNMASK_CRITICAL 无 unmask_enter/exit_critical(br23/br25)
 *   HWI_NO_INT_CLI        无 lp_waiting/int_cli/int_sti(br23/br25;
 *                         bd19 的 j32CPU 版 lp_waiting 也留薄壳)
 *   HWI_LP_WAITING_SIMPLE lp_waiting 用简单版(br27/28/29/31/50/67)
 */

extern u32 _IRQ_MEM_ADDR[];

//=================================================

//=================================================

void interrupt_init();


/* --------------------------------------------------------------------------*/
/**
 * @brief 中断注册函数
 *
 * @param index 中断号
 * @param priority 优先级，范围0-6可用
 * @param handler 中断服务函数
 * @param cpu_id 相应中断服务函数的CPU
 */
/* ----------------------------------------------------------------------------*/
void request_irq(u8 index, u8 priority, void (*handler)(void), u8 cpu_id);

void unrequest_irq(u8 index);

#ifndef HWI_NO_REG_SET_IP
void reg_set_ip(unsigned char index, unsigned char priority, u8 cpu_id);
#endif


#ifndef HWI_NO_UNMASK_SET
/* --------------------------------------------------------------------------*/
/**
 * @brief 设置不可屏蔽中断（不可屏蔽中断不区分优先级）
 * cpu多核同步默认使用0，其他使用1。
 *
 * @param index 中断号
 * @param priority 不可屏蔽优先级，范围 0、1 （CPU_IRQ_IPMASK_LEVEL == 6）
 * @param cpu_id 相应中断服务函数的CPU
 */
/* ----------------------------------------------------------------------------*/
void irq_unmask_set(u8 index, u8 priority, u8 cpu_id);
#endif

#ifndef HWI_NO_UNMASK_UNSET
/* --------------------------------------------------------------------------*/
/**
 * @brief 取消不可屏蔽中断
 * cpu多核同步默认使用0，其他使用1。
 *
 * @param index 中断号
 * @param priority 不可屏蔽优先级，范围 0、1、2、3、4、5
 * @param cpu_id 相应中断服务函数的CPU
 */
/* ----------------------------------------------------------------------------*/
void irq_unmask_unset(u8 index, u8 priority, u8 cpu_id);
#endif

void bit_clr_ie(unsigned char index);
void bit_set_ie(unsigned char index);
void hwi_all_close(void);
bool irq_read(u32 index);

#define irq_disable(x)  bit_clr_ie(x)
#define irq_enable(x)   bit_set_ie(x)

#ifndef HWI_NO_UNMASK_CRITICAL
void unmask_enter_critical(void);
void unmask_exit_critical(void);
#endif

#ifndef HWI_NO_INT_CLI

//---------------------------------------------//
// low power waiting
//---------------------------------------------//
#ifdef HWI_LP_WAITING_SIMPLE
__attribute__((always_inline))
static void lp_waiting(int *ptr, int pnd, int cpd, char inum)
{
    q32DSP(core_num())->IWKUP_NUM = inum;
    while (!(*ptr & pnd)) {
        asm volatile("idle");
    }
    *ptr |= cpd;
}
#else
__attribute__((always_inline))
static inline void lp_waiting(int *ptr, int pnd, int cpd, char inum)
{
#if 0
    q32DSP(core_num())->IWKUP_NUM = inum;
    while (!(*ptr & pnd)) {
        asm volatile("idle");
    }
    *ptr |= cpd;
#else
    int con;
    q32DSP(core_num())->IWKUP_NUM = inum;
    asm volatile(
        " goto 2f                      \n\t"
        " 1:                           \n\t"
        " idle                         \n\t"
        " 2:                           \n\t"
        " %0 = [%1]                    \n\t"
        " rep 1 {                      \n\t"  // disable_bpu
        "     if((%0 & %2)==0) goto 1b \n\t"
        " }                            \n\t"
        :"=&r"(con)
        :"r"(ptr), "r"(pnd), "0"(con)
        :
    );
    *ptr = con | cpd;
#endif
}
#endif

//---------------------------------------------//
// interrupt cli/sti
//---------------------------------------------//

__attribute__((always_inline))
static inline int int_cli(void)
{
    int msg;
    asm volatile("cli %0" : "=r"(msg) :);
    return msg;
}

__attribute__((always_inline))
static inline void int_sti(int msg)
{
    asm volatile("sti %0" :: "r"(msg));
}

#endif // HWI_NO_INT_CLI

#ifdef IRQ_TIME_COUNT_EN
void irq_handler_enter(int irq);

void irq_handler_exit(int irq);

void irq_handler_times_dump();
#else

#define irq_handler_enter(irq)      do { }while(0)
#define irq_handler_exit(irq)       do { }while(0)
#define irq_handler_times_dump()    do { }while(0)

#endif


#endif
