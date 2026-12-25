
#ifndef ASM_CPU_H
#define ASM_CPU_H


#include "br33.h"
#include "csfr.h"
#include "cache.h"

//---- 平台参数(供公共层, 必须在 include 之前定义; 契约见 doc/cpu_hwi_header_refactor.md) ----
//CPU_CORE_NUM 由构建系统注入: tools/platform/Makefile.br33 -DCPU_CORE_NUM=2
//br33: local_irq_disable 依赖 q32DSP_testset/testclr 的 sevl/wfe/csync/sevg 大锁实现
#define CPU_SPINLOCK_WFE 1

#include "cpu/asm_pi32v2/cpu_common.h"

//---- 平台差异块 ----
//#define NO_CACHE_ADDR(addr) (u32)(addr)
#define NO_CACHE_ADDR(x)                                                      \
  ((u32)(((u32)(x) > 0x14000000) ? (((u32)(x)) + 0x20000000) : (u32)(x)))

#define OS_CORE_AFFINITY_ENABLE     CONFIG_OS_AFFINITY_ENABLE //app_cfg.mk中定义, Modify Me: 0: 自由分配, 1: 固定核

#define OS_SW_SOFT_IRQ_ID           0
#define OS_SYNC_SOFT_IRQ_ID         1

#define  CPU_TASK_CLR(a)
#define  CPU_TASK_SW(a) 		\
    do { \
        q32DSP(a)->ILAT_SET |= BIT(OS_SW_SOFT_IRQ_ID); \
    } while (0)

#define CORE_IDLE_TICK_TIMER_PERIOD         4000 //10 ~ 16000 ms

#define __asm_sine(s64, precision) \
    ({ \
        u64 ret; \
        u8 sel = 0; \
        __asm__ volatile ("%0 = copex(%1) (%2)" : "=r"(ret) : "r"(s64), "i"(sel)); \
        ret = ret>>32; \
        ret;\
    })

#endif
