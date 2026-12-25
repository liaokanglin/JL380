#ifndef  __IRQ_H__
#define  __IRQ_H__

#include "hw_sfr.h"
#include "irq_vec.h"


extern int ISR_BASE;
#define ISR_ENTRY  (u32)&ISR_BASE



void interrupt_init();


//---------------------------------------------//
// interrupt cli/sti
//---------------------------------------------//
static inline int int_cli(void)
{
    int msg;
    asm volatile("cli %0" : "=r"(msg) :);
    return msg;
}

static inline void int_sti(int msg)
{
    asm volatile("sti %0" :: "r"(msg));
}

static inline int cpu_in_irq()
{
    int flag;
    __asm__ volatile("%0 = icfg" : "=r"(flag));
    return flag & 0xff;
}
extern u32 CONFIG_CPU_UNMASK_IRQ_ENABLE;
extern int __cpu_irq_disabled();
static inline int cpu_irq_disabled()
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
void irq_common_handler(u32 irq_idx);
void irq_set_pending(u32 irq_idx);
//---------------------------------------------//
// low power waiting
//---------------------------------------------//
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

// void irq_unmask_set(u8 index, u8 priority, u8 cpu_id);
// bool irq_read(u32 index);



void bit_clr_ie(unsigned char index);
void bit_set_ie(unsigned char index);
void request_irq(u8 index, u8 priority, void (*handler)(void), u8 cpu_id);
void unrequest_irq(u8 index);

void HWI_Install(unsigned int index, unsigned int isr, unsigned int priority);
void reg_set_ip(unsigned char index, unsigned char priority, u8 cpu_id);
void irq_init();
void irq_set_pending(u32 irq_idx);
void irq_common_handler(u32 irq_idx);


void ENABLE_INT(void);
#define enable_int ENABLE_INT

void DISABLE_INT(void);
#define disable_int DISABLE_INT

void local_irq_disable();

void local_irq_enable();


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

