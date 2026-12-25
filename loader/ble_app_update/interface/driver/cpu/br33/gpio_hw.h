/**
 * @file gpio.h
 * @brief
 * @author @zh-jieli.com
 * @version 1.0.0
 * @date 2018-10-11
 */


#ifndef  __GPIO_HW_H__
#define  __GPIO_HW_H__

#include "typedef.h"
#include "cpu.h"
#include "power/p11_sfr.h"


#define     JL_PORTF    PMC_PORTF
#define     JL_PORTP    PMC_PORTP

#define GPIOA                       (IO_GROUP_NUM * GPIOA_INDEX)
#define GPIOB                       (IO_GROUP_NUM * GPIOB_INDEX)
#define GPIOC                       (IO_GROUP_NUM * GPIOC_INDEX)
#define GPIOD                       (IO_GROUP_NUM * GPIOD_INDEX)
#define GPIOE                       (IO_GROUP_NUM * GPIOE_INDEX)

#define GPIOF                       (IO_GROUP_NUM * GPIOF_INDEX)
#define GPIOG                       (IO_GROUP_NUM * GPIOG_INDEX)
#define GPIOH                       (IO_GROUP_NUM * GPIOH_INDEX)
#define GPIOP                       (IO_GROUP_NUM * GPIOP_INDEX)
#define GPIOUSB                     (IO_GROUP_NUM * GPIOUSB_INDEX)

#define IO_PORTA_00 				(GPIOA + 0)
#define IO_PORTA_01 				(GPIOA + 1)
#define IO_PORTA_02 				(GPIOA + 2)
#define IO_PORTA_03 				(GPIOA + 3)
#define IO_PORTA_04 				(GPIOA + 4)
#define IO_PORTA_05 				(GPIOA + 5)
#define IO_PORTA_06 				(GPIOA + 6)
#define IO_PORTA_07 				(GPIOA + 7)
#define IO_PORTA_08 				(GPIOA + 8)
#define IO_PORTA_09 				(GPIOA + 9)
#define IO_PORTA_10 				(GPIOA + 10)
#define IO_PORTA_11 				(GPIOA + 11)
#define IO_PORTA_12 				(GPIOA + 12)
#define IO_PORTA_13 				(GPIOA + 13)

#define IO_PORTA_MASK              0x3fff

#define IO_PORTB_00 				(GPIOB + 0)
#define IO_PORTB_01 				(GPIOB + 1)
#define IO_PORTB_02 				(GPIOB + 2)
#define IO_PORTB_03 				(GPIOB + 3)
#define IO_PORTB_04 				(GPIOB + 4)
#define IO_PORTB_05 				(GPIOB + 5)
#define IO_PORTB_06 				(GPIOB + 6)
#define IO_PORTB_07 				(GPIOB + 7)
#define IO_PORTB_08 				(GPIOB + 8)
#define IO_PORTB_09 				(GPIOB + 9)
#define IO_PORTB_10 				(GPIOB + 10)
#define IO_PORTB_11 				(GPIOB + 11)
#define IO_PORTB_12 				(GPIOB + 12)
#define IO_PORTB_MASK              0x1fff

#define IO_PORTC_00 				(GPIOC + 0)
#define IO_PORTC_01 				(GPIOC + 1)
#define IO_PORTC_02 				(GPIOC + 2)
#define IO_PORTC_03 				(GPIOC + 3)
#define IO_PORTC_04 				(GPIOC + 4)
#define IO_PORTC_05 				(GPIOC + 5)
#define IO_PORTC_06 				(GPIOC + 6)
#define IO_PORTC_07 				(GPIOC + 7)
#define IO_PORTC_08 				(GPIOC + 8)
#define IO_PORTC_09 				(GPIOC + 9)
#define IO_PORTC_10 				(GPIOC + 10)
#define IO_PORTC_11 				(GPIOC + 11)
#define IO_PORTC_12 				(GPIOC + 12)
#define IO_PORTC_13 				(GPIOC + 13)
#define IO_PORTC_14 				(GPIOC + 14)
#define IO_PORTC_15 				(GPIOC + 15)
#define IO_PORTC_MASK              0xffff

#define IO_PORTD_00 				(GPIOD + 0)
#define IO_PORTD_01 				(GPIOD + 1)
#define IO_PORTD_02 				(GPIOD + 2)
#define IO_PORTD_03 				(GPIOD + 3)
#define IO_PORTD_04 				(GPIOD + 4)
#define IO_PORTD_05 				(GPIOD + 5)
#define IO_PORTD_06 				(GPIOD + 6)
#define IO_PORTD_07 				(GPIOD + 7)
#define IO_PORTD_08 				(GPIOD + 8)
#define IO_PORTD_09 				(GPIOD + 9)
#define IO_PORTD_10 				(GPIOD + 10)
#define IO_PORTD_11 				(GPIOD + 11)
#define IO_PORTD_12 				(GPIOD + 12)
#define IO_PORTD_MASK              0x1fff

#define IO_PORTE_00 				(GPIOE + 0)
#define IO_PORTE_01 				(GPIOE + 1)
#define IO_PORTE_02 				(GPIOE + 2)
#define IO_PORTE_03 				(GPIOE + 3)
#define IO_PORTE_04 				(GPIOE + 4)
#define IO_PORTE_MASK              0x0001f

#define IO_PORTF_00 				(GPIOF + 0)
#define IO_PORTF_01 				(GPIOF + 1)
#define IO_PORTF_02 				(GPIOF + 2)
#define IO_PORTF_03 				(GPIOF + 3)
#define IO_PORTF_04 				(GPIOF + 4)
#define IO_PORTF_05 				(GPIOF + 5)
#define IO_PORTF_MASK              0x003f

#define IO_PORTP_00 				(GPIOP + 0)
#define IO_PORTP_01 				(GPIOP + 1)
#define IO_PORTP_02 				(GPIOP + 2)
#define IO_PORTP_MASK              0x0007

/* #define IO_PORT_LDOIN   IO_PORTP_00 */
#define     IO_PORT_FSPG    IO_PORTP_01
#define     IO_PORT_SDPG    IO_PORTP_02


#define IO_PORT_DP 				   (GPIOUSB + 0)
#define IO_PORT_DM 				   (GPIOUSB + 1)
#define IO_PORT_USB_MASK             0x03

#define IO_PORT_MAX					(IO_PORT_DM + 1)

#define P33_IO_OFFSET               0
#define IO_CHGFL_DET                (IO_PORT_MAX + P33_IO_OFFSET + 0)
#define IO_VBGOK_DET                (IO_PORT_MAX + P33_IO_OFFSET + 1)
#define IO_VBTCH_DET                (IO_PORT_MAX + P33_IO_OFFSET + 2)
#define IO_LDOIN_DET                (IO_PORT_MAX + P33_IO_OFFSET + 3)
#define IO_VBATDT_DET               (IO_PORT_MAX + P33_IO_OFFSET + 4)
#define IO_SPDIF_RX_DET             (IO_PORT_MAX + P33_IO_OFFSET + 5)

#define PG_IO_OFFSET                5
#define IO_FS_PG2                    (IO_PORT_MAX + PG_IO_OFFSET + 2)

#define SDC_IO_OFFSET               8
#define IO_PORT_SDC                 (IO_PORT_MAX + SDC_IO_OFFSET + 0)

#define LDO_IO_OFFSET               9
#define IO_PORT_LDO28               (IO_PORT_MAX + LDO_IO_OFFSET + 0)

#define DAC_IO_OFFSET               10
#define IO_PORT_DACFL               (IO_PORT_MAX + DAC_IO_OFFSET + 0)
#define IO_PORT_DACFR               (IO_PORT_MAX + DAC_IO_OFFSET + 1)
#define IO_PORT_DACRL               (IO_PORT_MAX + DAC_IO_OFFSET + 2)
#define IO_PORT_DCVDD18             (IO_PORT_MAX + DAC_IO_OFFSET + 3)


//===================================================//
// BR50 Crossbar API
//===================================================//

enum OUTPUT_CH_SIGNAL {
    OUTPUT_CH_SIGNAL_TIMER0_PWM,//8
    OUTPUT_CH_SIGNAL_TIMER1_PWM,
    OUTPUT_CH_SIGNAL_TIMER2_PWM,
    OUTPUT_CH_SIGNAL_TIMER3_PWM,
    OUTPUT_CH_SIGNAL_TIMER4_PWM,
    OUTPUT_CH_SIGNAL_TIMER5_PWM,
    OUTPUT_CH_SIGNAL_MCPWM0_H,
    OUTPUT_CH_SIGNAL_MCPWM0_L,
    OUTPUT_CH_SIGNAL_MCPWM1_H,
    OUTPUT_CH_SIGNAL_MCPWM1_L,
    OUTPUT_CH_SIGNAL_UART1_RTS,
    OUTPUT_CH_SIGNAL_CLOCK_OUT0,
    OUTPUT_CH_SIGNAL_CLOCK_OUT1,//br50无clk out1
    OUTPUT_CH_SIGNAL_CLOCK_OUT2,
    OUTPUT_CH_SIGNAL_GP_ICH0,
    OUTPUT_CH_SIGNAL_GP_ICH1,

    OUTPUT_CH_SIGNAL_LEDC0_OUT = 32,
    OUTPUT_CH_SIGNAL_LEDC1_OUT = 33,
};

enum INPUT_CH_TYPE {
    INPUT_CH_TYPE_GP_ICH = 0,
    INPUT_CH_TYPE_TIME2_PWM = 6,
    INPUT_CH_TYPE_TIME3_PWM,
    INPUT_CH_TYPE_MAX = 8,
};

enum INPUT_CH_SIGNAL {
    //ICH_CON0
    INPUT_CH_SIGNAL_TIMER0_CIN = 0,//5
    INPUT_CH_SIGNAL_TIMER1_CIN,
    INPUT_CH_SIGNAL_TIMER2_CIN,
    INPUT_CH_SIGNAL_TIMER3_CIN,
    INPUT_CH_SIGNAL_TIMER4_CIN,
    INPUT_CH_SIGNAL_TIMER5_CIN,
    //ICH_CON1
    INPUT_CH_SIGNAL_TIMER0_CAPTURE,
    INPUT_CH_SIGNAL_TIMER1_CAPTURE,
    INPUT_CH_SIGNAL_TIMER2_CAPTURE,
    INPUT_CH_SIGNAL_TIMER3_CAPTURE,
    INPUT_CH_SIGNAL_TIMER4_CAPTURE,
    INPUT_CH_SIGNAL_TIMER5_CAPTURE,
    //ICH_CON2
    INPUT_CH_SIGNAL_MCPWM0_CK,
    INPUT_CH_SIGNAL_MCPWM1_CK,
    INPUT_CH_SIGNAL_MCPWM0_FP,
    INPUT_CH_SIGNAL_MCPWM1_FP,
    INPUT_CH_SIGNAL_IRFLT,
    INPUT_CH_SIGNAL_UART1_CTS,
    //ICH_CON3
    INPUT_CH_SIGNAL_QDEC_SIN0,
    INPUT_CH_SIGNAL_QDEC_SIN1,
    INPUT_CH_SIGNAL_WLC_EXT_ACT,
    INPUT_CH_SIGNAL_CAP,
    INPUT_CH_SIGNAL_CLK_PIN,
    INPUT_CH_SIGNAL_EXT_CLK,
    //ICH_CON4
    INPUT_CH_SIGNAL_AUD_DBG_DATI,
    INPUT_CH_SIGNAL_RESERVE0,
    INPUT_CH_SIGNAL_RESERVE1,
    INPUT_CH_SIGNAL_RESERVE2,
    INPUT_CH_SIGNAL_RESERVE3,
    INPUT_CH_SIGNAL_RESERVE4,
};


int gpio_set_sd0_cmd_func(u32 cmd_io);
int gpio_clr_sd0_cmd_func(u32 cmd_io);
int gpio_set_sd0_clk_func(u32 clk_io);
int gpio_clr_sd0_clk_func(u32 clk_io);
int gpio_set_sd0_dat0_func(u32 dat_io);
int gpio_clr_sd0_dat0_func(u32 dat_io);

/* 本平台支持把 io 切到 1.8v 电压域(CON1)，共享代码用该宏做条件编译 */
#define FLASH_IO_DDR_SUPPORT

/**
 * @brief  设置 io 的电压域
 * @param  port io 端口号(0~15)
 * @param  pin  端口内引脚掩码，如 BIT(3)
 * @param  v    1: 1.8v 电压域；0: iovdd3.3v 电压域
 * @retval 0 成功，-1 端口号非法
 */
int gpio_hw_set_ddr(u32 port, u32 pin, u32 v);
int gpio_set_ddr(u32 pin_io, u32 v);


#endif  /*GPIO_H*/

