#ifndef  __IRQ_VEC_H__
#define  __IRQ_VEC_H__


#define IRQ_EMUEXCPT_IDX   0
#define IRQ_EXCEPTION_IDX  1
#define IRQ_SYSCALL_IDX    2
#define IRQ_TICK_TMR_IDX   3
#define IRQ_TIME0_IDX      4
#define IRQ_TIME1_IDX      5
#define IRQ_TIME2_IDX      6
#define IRQ_TIME3_IDX      7
#define IRQ_TIME4_IDX      8
#define IRQ_TIME5_IDX      9

#define IRQ_UART0_IDX      11
#define IRQ_UART1_IDX      12
#define IRQ_UART2_IDX      13

#define IRQ_SPI1_IDX       21

#define IRQ_GPCNT0_IDX     27
#define IRQ_GPCNT1_IDX     28
#define IRQ_GPCNT2_IDX     29
#define IRQ_GPCNT3_IDX     30

#define IRQ_PMC_PRP_INI0_IDX       47
#define IRQ_PMC_PRP_INI1_IDX       48

#define IRQ_USB_CTRL_IDX      62
#define IRQ_USB_SOF_IDX       63


#define IRQ_SOFT0_IDX     120
#define IRQ_SOFT1_IDX     121
#define IRQ_SOFT2_IDX     122
#define IRQ_SOFT3_IDX     123
#define IRQ_SOFT4_IDX     124
#define IRQ_SOFT5_IDX     125
#define IRQ_SOFT6_IDX     126
#define IRQ_SOFT7_IDX     127

#define MAX_IRQ_ENTRY_NUM 128






extern u32 _IRQ_MEM_ADDR[];
#define IRQ_MEM_ADDR        ((u32)(_IRQ_MEM_ADDR))




#endif

