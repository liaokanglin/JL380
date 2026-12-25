#ifndef ASM_PI32V2_CPU_COMMON_H
#define ASM_PI32V2_CPU_COMMON_H

/*
 * pi32v2 ISA 公共层: 由 14 颗芯片(br23~br67, bd19)的 asm/cpu.h 全量复制收敛而来。
 *
 * 薄壳(interface/driver/cpu/<chip>/asm/cpu.h)职责:
 *   - #include "<chip>.h" + "csfr.h" + "cache.h"
 *   - 平台参数宏(必须在 include 本文件之前定义, 契约见 doc/cpu_hwi_header_refactor.md):
 *       CPU_CORE_NUM / CPU_IRQ_IPMASK_LEVEL(仅 bd19=3) /
 *       CPU_IRQ_DISABLED_USE_IPMASK(br56/br63) / CPU_IRQ_DISABLED_EXTERN_ONLY(br23/br25) /
 *       CPU_SPINLOCK_BUSYWAIT(bd19/br23/br25) / CPU_SPINLOCK_WFE(br33) /
 *       CPU_SPINLOCK_WFE_COND(br66) / CPU_CRITICAL_CSYNC(bd19/br23/br25) /
 *       CPU_RESET_CUSTOM(br25/br50/bd19)
 *   - 平台差异块(放在 include 本文件之后): bool typedef 行 / OS_SW/SYNC_SOFT_IRQ_ID /
 *       CPU_TASK_CLR/CPU_TASK_SW / OS_CORE_AFFINITY_ENABLE / CORE_IDLE_TICK_TIMER_PERIOD /
 *       __asm_sine / cpu_reset 特殊形态 / 就地 ASSERT 等。
 *
 * 红线: 本文件不得 include "asm/gpio.h"/"periph/gpio.h"(typedef.h include 环,
 * 见 bd19 asm/cpu.h 头部注释); 不得给 br56/br63 引入 __cpu_irq_disabled extern
 * (链接镜像无此符号)。
 */

#ifndef __ASSEMBLY__

#if ((!defined __cplusplus) && (!defined BOOL_DEFINE_CONFLICT) && (!defined bool))
typedef unsigned char           bool;
#endif
typedef unsigned char   		u8, BOOL;
typedef char            		s8;
typedef unsigned short  		u16;
typedef signed short    		s16;
typedef unsigned int      		u32;
typedef signed int      		s32;
typedef unsigned long long 		u64;
typedef u32						FOURCC;
typedef long long               s64;
typedef unsigned long long      u64;

#endif


#define ___trig        __asm__ volatile ("trigger")


#ifndef BIG_ENDIAN
#define BIG_ENDIAN 			0x3021
#endif
#ifndef LITTLE_ENDIAN
#define LITTLE_ENDIAN 		0x4576
#endif
#define CPU_ENDIAN 			LITTLE_ENDIAN

#define CONFIG_SPINLOCK_ENABLE 0

extern const int CONFIG_CPU_UNMASK_IRQ_ENABLE;
///屏蔽的优先级, < N的优先级不可以响应
#ifndef CPU_IRQ_IPMASK_LEVEL
#define CPU_IRQ_IPMASK_LEVEL   				6
#endif

#define  CPU_INT_NESTING 	2

#ifndef __ASSEMBLY__

#if CPU_CORE_NUM > 1
__attribute__((always_inline))
static int current_cpu_id()
{
    unsigned id;
    asm volatile("%0 = cnum" : "=r"(id) ::);
    return id ;
}

__attribute__((always_inline))
static int core_num(void)
{
    u32 num;
    asm volatile("%0 = cnum" : "=r"(num) :);
    return num;
}
#else
__attribute__((always_inline))
static int current_cpu_id()
{
    return 0;
}

__attribute__((always_inline))
static int core_num(void)
{
    return 0;
}
#endif

__attribute__((always_inline))
static int cpu_in_irq()
{
    int flag;
    __asm__ volatile("%0 = icfg" : "=r"(flag));
    return flag & 0xff;
}

#if defined(CPU_IRQ_DISABLED_EXTERN_ONLY)
//改为外部声明(实现见 lib 侧: br23 power/old_api_shim.c / br25 预编译 system.a):
//预编译库按外部符号引用, static inline 无法跨库提供
int cpu_irq_disabled(void);
#elif defined(CPU_IRQ_DISABLED_USE_IPMASK)
//br56/br63: local_irq_disable = cli + 拉IPMASK + 条件sti(UNMASK 临界区内 GIE 开着),
//icfg-only 判定会漏判, 须直查 IPMASK; 且链接镜像无 __cpu_irq_disabled 符号
__attribute__((always_inline))
static int cpu_irq_disabled()
{
    int flag;
    __asm__ volatile("%0 = icfg" : "=r"(flag));
    return (flag & 0x300) != 0x300 || ((q32DSP(0)->IPMASK) == CPU_IRQ_IPMASK_LEVEL);
}
#else
extern int __cpu_irq_disabled();
__attribute__((always_inline))
static int cpu_irq_disabled()
{
    int flag;
    int ret;

    if (CONFIG_CPU_UNMASK_IRQ_ENABLE) {
        return __cpu_irq_disabled();
    } else {
        __asm__ volatile("%0 = icfg" : "=r"(flag));
        ret = ((flag & 0x300) != 0x300);
    }

    return ret;
}
#endif

#ifndef CPU_DATA_SAT_CUSTOM
__attribute__((always_inline))
static int data_sat_s16(int ind)
{
    __asm__ volatile(
        " %0 = sat16(%0)(s)  \t\n"
        : "=&r"(ind)
        : "0"(ind)
        :);
    return ind;
}
#endif

__attribute__((always_inline))
static u32 reverse_u32(u32 data32)
{
    __asm__ volatile("%0 = rev8(%0) \t\n" : "=&r"(data32) : "0"(data32) :);
    return data32;
}

__attribute__((always_inline))
static u32 reverse_u16(u16 data16)
{
    u32 retv;
    retv = ((u32)data16) << 16;
    __asm__ volatile("%0 = rev8(%0) \t\n" : "=&r"(retv) : "0"(retv) :);
    return retv;
}

__attribute__((always_inline))
static u32 rand32()
{
    return JL_RAND->R64L;
}

#ifndef CPU_RESET_CUSTOM
__attribute__((always_inline))
static void cpu_reset(void)
{
    extern void p33_soft_reset(void);
    p33_soft_reset();
}
#endif

#define __asm_rets()    ({ unsigned int _v; __asm__ volatile("%0 = rets" : "=r"(_v)); _v; })

#define __asm_csync() \
    do { \
	asm volatile("csync;"); \
    } while (0)

#include "asm/irq.h"
#include "generic/printf.h"
#include "generic/log.h"


#define arch_atomic_read(v)  \
	({ \
        __asm_csync(); \
		(*(volatile int *)&(v)->counter); \
	 })

#if defined(CPU_SPINLOCK_BUSYWAIT)

/* 忙等 rwlock 轮询版(arch_spin_trylock/lock/unlock 轮询 (lock)->rwlock)整块留薄壳 */

#elif defined(CPU_SPINLOCK_WFE)

static __attribute__((always_inline)) void q32DSP_testset(u8 volatile *ptr)
{
    asm volatile(
        " sevl          \n\t "
        " 1:            \n\t "
        " wfe           \n\t "
        " testset b[%0] \n\t "
        " ifeq goto 1b  \n\t "
        :
        : "p"(ptr)
        : "memory"
    );
}

static __attribute__((always_inline)) void q32DSP_testclr(u8 volatile *ptr)
{
    asm volatile(
        " b[%0] = %1    \n\t "
        " csync         \n\t "
        " sevg          \n\t "
        :
        : "p"(ptr), "r"(0)
        : "memory"
    );
}

#define arch_spin_lock(lock) \
	do { \
		q32DSP_testset(&lock->rwlock);\
	}while(0)

#define arch_spin_unlock(lock) \
	do{ \
		q32DSP_testclr(&lock->rwlock) ;\
	}while(0)

#elif defined(CPU_SPINLOCK_WFE_COND)

__attribute__((always_inline))
static void q32DSP_testset(u8 volatile *ptr)
{
#if (CPU_CORE_NUM > 1)
    asm volatile(
        " sevl          \n\t "
        " 1:            \n\t "
        " wfe           \n\t "
        " testset b[%0] \n\t "
        " ifeq goto 1b  \n\t "
        :
        : "p"(ptr)
        : "memory"
    );
#endif
}

__attribute__((always_inline))
static void q32DSP_testclr(u8 volatile *ptr)
{
#if (CPU_CORE_NUM > 1)
    asm volatile(
        " b[%0] = %1    \n\t "
        " csync         \n\t "
        " sevg          \n\t "
        :
        : "p"(ptr), "r"(0)
        : "memory"
    );
#endif
}

#define arch_spin_lock(lock) \
	do { \
		q32DSP_testset(&lock->rwlock);\
	}while(0)

#define arch_spin_unlock(lock) \
	do{ \
		q32DSP_testclr(&lock->rwlock) ;\
	}while(0)

#else

__attribute__((always_inline))
static void q32DSP_testset(u8 volatile *ptr)
{
    asm volatile(
        " 1:            \n\t "
        " testset b[%0] \n\t "
        " ifeq goto 1b  \n\t "
        :
        : "p"(ptr)
        : "memory"
    );
}

__attribute__((always_inline))
static void q32DSP_testclr(u8 volatile *ptr)
{
    asm volatile(
        " b[%0] = %1    \n\t "
        :
        : "p"(ptr), "r"(0)
        : "memory"
    );
}

#define arch_spin_lock(lock) \
	do { \
		q32DSP_testset(&lock->rwlock);\
	}while(0)

#define arch_spin_unlock(lock) \
	do{ \
		q32DSP_testclr(&lock->rwlock) ;\
	}while(0)

#endif


extern void local_irq_disable();
extern void local_irq_enable();

#define CPU_SR_ALLOC()  \
     // int flags

#ifdef CPU_CRITICAL_CSYNC
#define CPU_CRITICAL_ENTER()  \
     do { \
         local_irq_disable(); \
         __asm_csync(); \
     }while(0)
#else
#define CPU_CRITICAL_ENTER()  \
     do { \
         local_irq_disable(); \
     }while(0)
#endif

#define CPU_CRITICAL_EXIT() \
     do { \
         local_irq_enable(); \
     }while(0)


#endif //__ASSEMBLY__

#endif
