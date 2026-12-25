#ifndef	_SPI_HW_H_
#define _SPI_HW_H_

#include "typedef.h"
#include "generic/ioctl.h"

/** SPI从机时钟共用使能（SPI1CLK←SPI0CLK） */
#define SPI_SLAVE_CLK_SHARE_CFG(en)  do {SFR(JL_IOMC->SPI_IOMC0, 31, 1, en); } while(0)


#define HW_SPI_MAX_NUM    3

#define HW_SPI0           0
#define HW_SPI1           1
#define HW_FSPI1          2 // 固定io

#define SPI_HW_CLK_SRC_HSB_IDX              BIT(HW_FSPI1) // fspi1时钟源是hsb

#define     SPIX_REG_TAB_LIST       JL_SPI0, \
                                    JL_SPI1, \
                                    JL_FSPI1, \

#define     SPIX_IRQ_IDX_TAB_LIST   IRQ_SPI0_IDX, \
                                    IRQ_SPI1_IDX, \
                                    IRQ_FSPI1_IDX, \

#define     SPIX_ISR_FUNC_TAB_LIST  hw_spi0_isr, \
                                    hw_spi1_isr, \
                                    hw_spi2_isr, \

//没有填0
#define     SPIX_FUNC_TAB_LIST      PORT_FUNC_SPI0_CLK, \
                                    PORT_FUNC_SPI0_DA0, \
                                    PORT_FUNC_SPI0_DA1, \
                                    PORT_FUNC_SPI0_DA2, \
                                    PORT_FUNC_SPI0_DA3, \
                                    PORT_FUNC_SPI1_CLK, \
                                    PORT_FUNC_SPI1_DA0, \
                                    PORT_FUNC_SPI1_DA1, \
                                    PORT_FUNC_SPI1_DA2, \
                                    PORT_FUNC_SPI1_DA3, \
                                    0, \
                                    0, \
                                    0, \
                                    0, \
                                    0, \

//没有填0
// #define     SPIX_FO_TAB_LIST      FO_SPI0_CLK, \
//没有填0
// #define     SPIX_FI_TAB_LIST      PFI_SPI0_CLK, \

// #define     SPIX_IPC_SPIN_LOCK_EVENT_TAB_LIST  IPC_SPIN_LOCK_EVENT_P11_SPI, \
IPC_SPIN_LOCK_EVENT_P11_SPI, \

#define     SPIX_CLK_GATE_NAME_TAB_LIST  {"spi0","spi1","fspi1"}


#define  SPI_HW_FIXED_IO_IDX              BIT(HW_FSPI1) // fspi1是固定io
#define  SPI_HW_FIXED_IO_NUM              1
#define  SPI_HW_FIXED_IO_GROUP_SEL(spi, x)     do { \
                                                    if (spi == HW_FSPI1) { \
                                                        FSPI1_FIX_IO_PORT_SEL(x); \
                                                    } \
                                                } while(0)
// FSPI1:
#define  SPI1_HW_FIXED_IO_A /*clk*/ IO_PORTC_10, \
                             /* do*/ IO_PORTC_09, \
                             /* di*/ IO_PORTC_13, \
                             /* d2*/ IO_PORTC_14, \
                             /* d3*/ IO_PORTC_11,
#define  SPI1_HW_FIXED_IO_B /*clk*/ IO_PORTB_06, \
                             /* do*/ IO_PORTB_05, \
                             /* di*/ IO_PORTB_09, \
                             /* d2*/ IO_PORTB_10, \
                             /* d3*/ IO_PORTB_07,
#define  SPI1_HW_FIXED_IO_C /*clk*/ -1, \
                             /* do*/ -1, \
                             /* di*/ -1, \
                             /* d2*/ -1, \
                             /* d3*/ -1,
#define  SPI1_HW_FIXED_IO_D /*clk*/ -1, \
                             /* do*/ -1, \
                             /* di*/ -1, \
                             /* d2*/ -1, \
                             /* d3*/ -1,


enum spi_bit_mode {
    SPI_FIRST_BIT_MSB,  //7,6,5,4,3,2,1,0
    SPI_FIRST_BIT_LSB,  //0,1,2,3,4,5,6,7
    SPI_FIRST_BIT_BIT3, //3,2,1,0,7,6,5,4
    SPI_FIRST_BIT_BIT4, //4,5,6,7,0,1,2,3
};

#endif

