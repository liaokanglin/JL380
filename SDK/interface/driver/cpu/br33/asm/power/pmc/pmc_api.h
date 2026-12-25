#ifndef __PMC_API_H__
#define __PMC_API_H__

#define P11_P2M_INT_IE 			   	PMC_SYSTEM->P2M_INT_IE
#define P11_M2P_INT_IE 			   	PMC_SYSTEM->M2P_INT_IE
#define P11_M2P_INT_SET 			PMC_SYSTEM->M2P_INT_SET
#define P11_P2M_INT_SET 			PMC_SYSTEM->P2M_INT_SET
#define P11_P2M_INT_CLR 			PMC_SYSTEM->P2M_INT_CLR
#define P11_P2M_INT_PND 			PMC_SYSTEM->P2M_INT_PND

#define P11_P2M_PRP_INT0_IE		   	PMC_SYSTEM->PMC_PRP_CON1
#define P11_P2M_PRP_INT1_IE		   	PMC_SYSTEM->PMC_PRP_CON2
#define P11_P2M_PRP_INTx_PND		PMC_SYSTEM->PMC_PRP_CON0

enum PMC_SYS_CLK_TABLE {
    PMC_SYS_CLK_RC16M = 0,
    PMC_SYS_CLK_RC250K,
    PMC_SYS_CLK_LRC_OSC,
    PMC_SYS_CLK_BTOSC_24M,
    PMC_SYS_CLK_BTOSC_48M,
    PMC_SYS_CLK_LRC24M,
    PMC_SYS_CLK_CLK_X2,
    PMC_SYS_CLK_TEST,
};

void pmc_sys_clk_sel(u32 sel);

enum PMC_UART_CLK_TABLE {
    PMC_UART_CLK_DISABLE = 0,
    PMC_UART_CLK_STD_12M,
    PMC_UART_CLK_STD_24M,
    PMC_UART_CLK_STD_48M,
    PMC_UART_CLK_EXT_CLK,
    PMC_UART_CLK_RC16M,
    PMC_UART_CLK_SYS_CLK,
};
#define P11_UART_CLK_SEL(x) 		SFR(PMC_CLOCK->PRP_CON0, 0, 3, x)
#define P11_UART_CLK_GET() 		((PMC_CLOCK->PRP_CON0 >> 0) & 0x07)

#define PMC_DBG_UART_CORE_Q32F      0
#define PMC_DBG_UART_CORE_Q32S      1
/* BAUD 字段的编码值 */
#define PMC_DBG_UART_BAUD_DISABLE                       0
#define PMC_DBG_UART_BAUD_1M                            1
#define PMC_DBG_UART_BAUD_2M                            2

//tx_pin 选择 D/E/H/P 端口的引脚
// IO_PORTD_00 ~  IO_PORTD_12
// IO_PORTE_00 ~  IO_PORTE_04
// IO_PORTH_00 ~  IO_PORTH_08
// IO_PORTP_00 ~ IO_PORTP_02
void pmc_debug_uart_config(int core, u8 tx_pin, u32 baud);

#endif
