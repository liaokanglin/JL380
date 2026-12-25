#ifndef  __CPU_H__
#define  __CPU_H__
#include "hw_sfr.h"
#include "typedef.h"
#include "assert.h"
#include <string.h>

#if CPU_CORE_NUM > 1
__attribute__((always_inline))
static inline int current_cpu_id()
{
#if defined(__GCC_RISCV__)
    unsigned id;
    asm volatile("csrr %0, mhartid" : "=r"(id) ::);
    return id ;
#else
    unsigned id;
    asm volatile("%0 = cnum" : "=r"(id) ::);
    return id ;
#endif
}

__attribute__((always_inline))
static inline int core_num(void)
{
#if defined(__GCC_RISCV__)
    unsigned id;
    asm volatile("csrr %0, mhartid" : "=r"(id) ::);
    return id ;
#else
    u32 num;
    asm volatile("%0 = cnum" : "=r"(num) :);
    return num;
#endif
}

#else

#define     current_cpu_id()    0
#define     core_num()      0

#endif


void local_irq_disable();
void local_irq_enable();

#define	CPU_SR_ALLOC() 	\

#if defined(__GCC_RISCV__)
#define __asm_csync() \
    do { \
		asm volatile("fence"); \
    } while (0)
#define __asm_idle() \
    do { \
		asm volatile("wfi"); \
    } while (0)
#define __asm_nop() \
    do { \
		asm volatile("nop"); \
    } while (0)
/* pi32 的 trigger(调试断点) 在 RISC-V 无对应指令，退化为 nop */
#define __asm_trigger() \
    do { \
		asm volatile("nop"); \
    } while (0)
/* pi32 的 ssync 是系统级同步，RISC-V 用 fence 近似 */
#define __asm_ssync() \
    do { \
		asm volatile("fence"); \
    } while (0)
/* 关/开全局中断：pi32 cli/sti <-> RISC-V mstatus.MIE */
#define __asm_cli() \
    do { \
		asm volatile("csrci mstatus, 0x8"); \
    } while (0)
#define __asm_sti() \
    do { \
		asm volatile("csrsi mstatus, 0x8"); \
    } while (0)
/* 关全局中断并返回旧状态(供 int_sti 恢复)：pi32 cli 返回旧 GIE，RISC-V 读 mstatus */
static inline unsigned long __asm_int_cli(void)
{
    unsigned long old;
    asm volatile("csrr %0, mstatus" : "=r"(old));
    asm volatile("csrci mstatus, 0x8");
    return old;
}
/* 按 int_cli 返回的旧状态恢复中断 */
static inline void __asm_int_sti(unsigned long state)
{
    if (state & 0x8) {
        asm volatile("csrsi mstatus, 0x8");
    }
}
/* 读中断控制寄存器（pi32 icfg <-> RISC-V mstatus 高位保留为 0，仅作占位） */
static inline unsigned int __asm_icfg(void)
{
    unsigned int flag;
    asm volatile("csrr %0, mstatus" : "=r"(flag));
    return flag;
}
#else
#define __asm_csync() \
    do { \
		asm volatile("csync;"); \
    } while (0)
#define __asm_idle() \
    do { \
		asm volatile("idle"); \
    } while (0)
#define __asm_nop() \
    do { \
		asm volatile("nop"); \
    } while (0)
#define __asm_trigger() \
    do { \
		asm volatile("trigger"); \
    } while (0)
#define __asm_ssync() \
    do { \
		asm volatile("ssync;"); \
    } while (0)
#define __asm_cli() \
    do { \
		asm volatile("cli;"); \
    } while (0)
#define __asm_sti() \
    do { \
		asm volatile("sti;"); \
    } while (0)
static inline unsigned long __asm_int_cli(void)
{
    unsigned long msg;
    asm volatile("cli %0" : "=r"(msg) :);
    return msg;
}
static inline void __asm_int_sti(unsigned long state)
{
    asm volatile("sti %0" :: "r"(state));
}
static inline unsigned int __asm_icfg(void)
{
    unsigned int flag;
    asm volatile("%0 = icfg" : "=r"(flag));
    return flag;
}
#endif


#define CPU_CRITICAL_ENTER()  \
    do { \
        local_irq_disable(); \
    }while(0)


#define CPU_CRITICAL_EXIT() \
    do { \
        local_irq_enable(); \
    }while(0)

#define OS_ENTER_CRITICAL()     local_irq_disable()

#define OS_EXIT_CRITICAL()      local_irq_enable()

#define arch_atomic_read(v)  \
	({ \
	 __asm_csync(); \
	 (*(volatile int *)&(v)->counter); \
	 })

#endif


