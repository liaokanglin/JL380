#ifndef __HWI_H__
#define __HWI_H__


//=================================================
#define IRQ_EMUEXCPT_IDX        0
#define IRQ_EXCEPTION_IDX       1
#define IRQ_SYSCALL_IDX         2
#define IRQ_TICK_TMR_IDX        3
#define IRQ_TIME0_IDX           4
#define IRQ_TIME1_IDX           5
#define IRQ_TIME2_IDX           6
#define IRQ_TIME3_IDX           7
#define IRQ_TIME4_IDX           8
#define IRQ_TIME5_IDX           9

#define IRQ_ADV_TMR0_IDX        10

#define IRQ_UART0_IDX           11
#define IRQ_UART1_IDX           12
#define IRQ_UART2_IDX           13
#define IRQ_UART3_IDX           31

#define IRQ_IIC0_IDX            14
#define IRQ_IIC1_IDX            15
#define IRQ_IIC2_IDX            16
#define IRQ_IIC3_IDX            17
#define IRQ_IIC4_IDX            18
#define IRQ_IIC5_IDX            19

#define IRQ_SPI0_IDX            20
#define IRQ_SPI1_IDX            21
#define IRQ_CAN_IDX             22
#define IRQ_QDEC0_IDX           23
#define IRQ_QDEC1_IDX           24
#define IRQ_QDEC2_IDX           25

#define IRQ_WWDG_IDX            26
#define IRQ_GPCNT0_IDX          27
#define IRQ_GPCNT1_IDX          28
#define IRQ_GPCNT2_IDX          29

#define IRQ_LED_IDX             33
#define IRQ_PORT_IDX            34

#define IRQ_SPDIF_M_IDX         35
#define IRQ_SPDIF_S_IDX         36
#define IRQ_NFC_IDX             37


#define IRQ_P33_IDX             38   // P33_INT
#define IRQ_PINR_IDX            39   // PINR_INT
#define IRQ_PMU_TMR0_IDX        40   // P33_LPTMR0_INT
#define IRQ_LP_TMR1_IDX        41   // P33_LPTMR1_INT
#define IRQ_VLVD_INT_IDX        42
#define IRQ_WDT_INT_IDX         43
#define IRQ_DCV_OVP_INT_IDX     44
#define IRQ_LPCTMU_WKUP_IDX     45
#define IRQ_AVAD_INT_IDX        46
#define IRQ_PMC_PRP_INT0_IDX    47
#define IRQ_PMC_PRP_INT1_IDX    48
#define IRQ_SD0_BRK_IDX         49   // SDC0_BRK
#define IRQ_SD0_IDX             50   // SDC0
#define IRQ_EFU_AES_IDX         51
#define IRQ_UDMA0_IDX         	52
#define IRQ_UDMA1_IDX         	53
#define IRQ_UDMA2_IDX         	54
#define IRQ_UDMA3_IDX         	55
#define IRQ_UDMA4_IDX         	56
#define IRQ_UDMA5_IDX         	57
#define IRQ_UDMA6_IDX         	58
#define IRQ_UDMA7_IDX         	59

#define IRQ_SD1_BRK_IDX      	60   // XSDC0_BRK
#define IRQ_SD1_IDX         	61   // XSDC0

#define IRQ_USB_CTRL_IDX        62

#define IRQ_FIR_IDX             63
#define IRQ_SRC0_IDX            64   // SRC
#define IRQ_EQ0_IDX           	65   // EQ
#define IRQ_SRC1_IDX            66
#define IRQ_EQ1_IDX            	67

#define IRQ_XSPI_IDX            68
#define IRQ_FSPI1_IDX           69

#define IRQ_DCP_IDX             70
#define IRQ_XBUS_IDX            71
#define IRQ_IPU_VBUS_IDX        72
#define IRQ_ISC_IDX        		73
#define IRQ_REP_IDX        		74
#define IRQ_IMC_IDX        		75
#define IRQ_JPG_IDX             76
#define IRQ_JXENC_IDX      		77
#define IRQ_NCHENC_IDX     		78
#define IRQ_GPU_IDX             79
#define IRQ_GXDMA_IDX      		80
#define IRQ_DMM_IDX        		81
#define IRQ_DBI_IDX             82

#define IRQ_DSI_IDX             84
#define IRQ_VPU_BUS_IDX         85
#define IRQ_DPU_BUS_IDX         86

#define IRQ_SFC0_A2S0_IDX       87
#define IRQ_SFC1_A2S0_IDX       88

#define IRQ_USB_SOF_IDX         89

#define IRQ_ALNK_IDX        	90
#define IRQ_PLNK_IDX         	91
#define IRQ_ADC_IDX             92
#define IRQ_AUDIO_IDX           93   // DAC

#define IRQ_ALNK1_IDX        	95

#define IRQ_P2M_SOFT_INT0_IDX   100
#define IRQ_P2M_SOFT_INT1_IDX   101
#define IRQ_P2M_SOFT_INT2_IDX   102
#define IRQ_P2M_SOFT_INT3_IDX   103
#define IRQ_P2M_SOFT_INT4_IDX   104
#define IRQ_P2M_SOFT_INT5_IDX   105
#define IRQ_P2M_SOFT_INT6_IDX   106
#define IRQ_P2M_SOFT_INT7_IDX   107
#define IRQ_P2M_SOFT_INT8_IDX   108
#define IRQ_P2M_SOFT_INT9_IDX   109
#define IRQ_P2M_SOFT_INT10_IDX  110
#define IRQ_P2M_SOFT_INT11_IDX  111
#define IRQ_P2M_SOFT_INT12_IDX  112
#define IRQ_P2M_SOFT_INT13_IDX  113
#define IRQ_P2M_SOFT_INT14_IDX  114
#define IRQ_P2M_SOFT_INT15_IDX  115

#define IRQ_FFT_IDX             116
#define IRQ_ANPU_IDX            117


#define IRQ_SYNC_IDX            IRQ_PMC_PRP_INT0_IDX
#define IRQ_SYNC_GETMSG_IDX     IRQ_PMC_PRP_INT1_IDX


#define IRQ_SOFT0_IDX           120
#define IRQ_SOFT1_IDX           121
#define IRQ_SOFT2_IDX           122
#define IRQ_SOFT3_IDX           123
#define IRQ_SOFT4_IDX           124
#define IRQ_SOFT5_IDX           125
#define IRQ_SOFT6_IDX           126
#define IRQ_SOFT7_IDX           127

#define     USB_SOFT_IRQ    IRQ_SOFT2_IDX

#define MAX_IRQ_ENTRY_NUM       128

/*
 * PMC PRP 外设中断二级分发号 (MAX_IRQ_ENTRY_NUM + N)
 * N 与 lp_ipc.h 中 P2M_PRP_INT_xxx 枚举值一一对应,
 * 由 p11.c 的 __hw_p2m_prp_irq1() 按 PMC_PRP_CON0 的 pend 位分发
 */
#define IRQ_PMC_UART0_IDX       (MAX_IRQ_ENTRY_NUM + 0)   /* P2M_PRP_INT_UART0 */
#define IRQ_PMC_UART1_IDX       (MAX_IRQ_ENTRY_NUM + 1)   /* P2M_PRP_INT_UART1 */
#define IRQ_PMC_IIC0_IDX        (MAX_IRQ_ENTRY_NUM + 2)  /* P2M_PRP_INT_IIC0 */
#define IRQ_PMC_IIC1_IDX        (MAX_IRQ_ENTRY_NUM + 3)  /* P2M_PRP_INT_IIC1 */
#define IRQ_PMC_LPTMR0_IDX      (MAX_IRQ_ENTRY_NUM + 4)  /* P2M_PRP_INT_LPTMR0 */
#define IRQ_PMC_LPTMR1_IDX      (MAX_IRQ_ENTRY_NUM + 5)  /* P2M_PRP_INT_LPTMR1 */
#define IRQ_PMC_GPTMR0_IDX      (MAX_IRQ_ENTRY_NUM + 6)  /* P2M_PRP_INT_GPTMR0 */
#define IRQ_PMC_GPTMR1_IDX      (MAX_IRQ_ENTRY_NUM + 7)  /* P2M_PRP_INT_GPTMR1 */
#define IRQ_PMC_GPCNT0_IDX      (MAX_IRQ_ENTRY_NUM + 8)  /* P2M_PRP_INT_GPCNT0 */
#define IRQ_PMC_GPCNT1_IDX      (MAX_IRQ_ENTRY_NUM + 9)  /* P2M_PRP_INT_GPCNT1 */
#define IRQ_PMC_UDMA0_IDX       (MAX_IRQ_ENTRY_NUM + 10) /* P2M_PRP_INT_UDMA0 */
#define IRQ_PMC_UDMA1_IDX       (MAX_IRQ_ENTRY_NUM + 11) /* P2M_PRP_INT_UDMA1 */
#define IRQ_PMC_UDMA2_IDX       (MAX_IRQ_ENTRY_NUM + 12) /* P2M_PRP_INT_UDMA2 */
#define IRQ_PMC_UDMA3_IDX       (MAX_IRQ_ENTRY_NUM + 13) /* P2M_PRP_INT_UDMA3 */
#define IRQ_PMC_FFT_IDX         (MAX_IRQ_ENTRY_NUM + 14) /* P2M_PRP_INT_FFT */
#define IRQ_PMC_WWDG_IDX        (MAX_IRQ_ENTRY_NUM + 15) /* P2M_PRP_INT_WWDG */
#define IRQ_PMC_LPVAD_IDX       (MAX_IRQ_ENTRY_NUM + 16) /* P2M_PRP_INT_LPVAD */
#define IRQ_PMC_AES_IDX         (MAX_IRQ_ENTRY_NUM + 17) /* P2M_PRP_INT_AES */
#define IRQ_PMC_GPADC_IDX       (MAX_IRQ_ENTRY_NUM + 18) /* P2M_PRP_INT_GPADC */
#define IRQ_GPADC_IDX           IRQ_PMC_GPADC_IDX
#define IRQ_PMC_LCTM0_IDX       (MAX_IRQ_ENTRY_NUM + 19) /* P2M_PRP_INT_LCTM0 */
#define IRQ_PMC_LPSPI0_IDX      (MAX_IRQ_ENTRY_NUM + 20) /* P2M_PRP_INT_LPSPI0 */
#define IRQ_PMC_FSPI0_IDX       (MAX_IRQ_ENTRY_NUM + 21) /* P2M_PRP_INT_FSPI0 */
#define IRQ_PMC_SFC0_A2S1_IDX   (MAX_IRQ_ENTRY_NUM + 22) /* P2M_PRP_INT_SFC0_A2S1 */
#define IRQ_PMC_TXHA_IDX        (MAX_IRQ_ENTRY_NUM + 23) /* P2M_PRP_INT_TXHA */
#define IRQ_PMC_BT_BLERX_IDX    (MAX_IRQ_ENTRY_NUM + 24) /* P2M_PRP_INT_BT_BLERX */
#define IRQ_PMC_BT_EVENT_IDX    (MAX_IRQ_ENTRY_NUM + 25) /* P2M_PRP_INT_BT_EVENT */
#define IRQ_PMC_BT_TIMEBASE_IDX (MAX_IRQ_ENTRY_NUM + 26) /* P2M_PRP_INT_BT_TIMEBASE */
#define IRQ_PMC_BT_CLKN_IDX     (MAX_IRQ_ENTRY_NUM + 27) /* P2M_PRP_INT_BT_CLKN */
#define IRQ_PMC_BT_BREDR_IDX    (MAX_IRQ_ENTRY_NUM + 28) /* P2M_PRP_INT_BT_BREDR */
#define IRQ_PMC_SRC_SYNC_IDX    (MAX_IRQ_ENTRY_NUM + 29) /* P2M_PRP_INT_SRC_SYNC */
#define IRQ_PMC_BT_BREDR_RXMCH_IDX  (MAX_IRQ_ENTRY_NUM + 30) /* P2M_PRP_INT_BREDR_RXMCH */
#define IRQ_PMC_SYNC_GETMSG_IDX (MAX_IRQ_ENTRY_NUM + 31) /* P2M_PRP_INT_SYNC_GETMSG */

#include "cpu/asm_pi32v2/hwi_common.h"

typedef void (*soft_irq_func)(void);

soft_irq_func get_irq_handler(u32 index);

#endif
