
#ifndef __IO_OMAP_H__
#define __IO_OMAP_H__

//===============================================================================//
//
//      output function define
//
//===============================================================================//
#define FO_GP_OCH0         ((0 << 2)|BIT(1))
#define FO_GP_OCH1         ((1 << 2)|BIT(1))
#define FO_GP_OCH2         ((2 << 2)|BIT(1))
#define FO_GP_OCH3         ((3 << 2)|BIT(1))
#define FO_GP_OCH4         ((4 << 2)|BIT(1))
#define FO_GP_OCH5         ((5 << 2)|BIT(1))
#define FO_GP_OCH6         ((6 << 2)|BIT(1))
#define FO_GP_OCH7         ((7 << 2)|BIT(1))
#define FO_SPI0_CLK        ((8 << 2)|BIT(1)|BIT(0))
#define FO_SPI0_DA0        ((9 << 2)|BIT(1)|BIT(0))
#define FO_SPI0_DA1        ((10 << 2)|BIT(1)|BIT(0))
#define FO_SPI0_DA2        ((11 << 2)|BIT(1)|BIT(0))
#define FO_SPI0_DA3        ((12 << 2)|BIT(1)|BIT(0))
#define FO_SPI1_CLK        ((13 << 2)|BIT(1)|BIT(0))
#define FO_SPI1_DA0        ((14 << 2)|BIT(1)|BIT(0))
#define FO_SPI1_DA1        ((15 << 2)|BIT(1)|BIT(0))
#define FO_SPI1_DA2        ((16 << 2)|BIT(1)|BIT(0))
#define FO_SPI1_DA3        ((17 << 2)|BIT(1)|BIT(0))
#define FO_IIC0_SCL        ((18 << 2)|BIT(1)|BIT(0))
#define FO_IIC0_SDA        ((19 << 2)|BIT(1)|BIT(0))
#define FO_IIC1_SCL        ((20 << 2)|BIT(1)|BIT(0))
#define FO_IIC1_SDA        ((21 << 2)|BIT(1)|BIT(0))
#define FO_IIC2_SCL        ((22 << 2)|BIT(1)|BIT(0))
#define FO_IIC2_SDA        ((23 << 2)|BIT(1)|BIT(0))
#define FO_IIC3_SCL        ((24 << 2)|BIT(1)|BIT(0))
#define FO_IIC3_SDA        ((25 << 2)|BIT(1)|BIT(0))
#define FO_IIC4_SCL        ((26 << 2)|BIT(1)|BIT(0))
#define FO_IIC4_SDA        ((27 << 2)|BIT(1)|BIT(0))
#define FO_IIC5_SCL        ((28 << 2)|BIT(1)|BIT(0))
#define FO_IIC5_SDA        ((29 << 2)|BIT(1)|BIT(0))
#define FO_UART0_TX        ((30 << 2)|BIT(1)|BIT(0))
#define FO_UART1_TX        ((31 << 2)|BIT(1)|BIT(0))
#define FO_UART2_TX        ((32 << 2)|BIT(1)|BIT(0))
#define FO_UART3_TX        ((33 << 2)|BIT(1)|BIT(0))
#define FO_PLED_IO_1        ((34 << 2)|BIT(1)|BIT(0))
#define FO_PLED_IO_0        ((35 << 2)|BIT(1)|BIT(0))
#define FO_SD0_CLK        ((36 << 2)|BIT(1)|BIT(0))
#define FO_SD0_CMD        ((37 << 2)|BIT(1)|BIT(0))
#define FO_SD0_DA0        ((38 << 2)|BIT(1)|BIT(0))
#define FO_SD0_DA1        ((39 << 2)|BIT(1)|BIT(0))
#define FO_SD0_DA2        ((40 << 2)|BIT(1)|BIT(0))
#define FO_SD0_DA3        ((41 << 2)|BIT(1)|BIT(0))
#define FO_CAN_TX        ((42 << 2)|BIT(1)|BIT(0))
#define FO_NFC_TX        ((43 << 2)|BIT(1)|BIT(0))
#define FO_TMR0_OC1P        ((44 << 2)|BIT(1)|BIT(0))
#define FO_TMR0_OC2P        ((45 << 2)|BIT(1)|BIT(0))
#define FO_TMR0_OC3P        ((46 << 2)|BIT(1)|BIT(0))
#define FO_TMR0_OC4P        ((47 << 2)|BIT(1)|BIT(0))
#define FO_TMR0_OC1N        ((48 << 2)|BIT(1)|BIT(0))
#define FO_TMR0_OC2N        ((49 << 2)|BIT(1)|BIT(0))
#define FO_TMR0_OC3N        ((50 << 2)|BIT(1)|BIT(0))
#define FO_TMR0_OC4N        ((51 << 2)|BIT(1)|BIT(0))
#define FO_ALNK0_MCLK        ((52 << 2)|BIT(1)|BIT(0))
#define FO_ALNK0_LRCK        ((53 << 2)|BIT(1)|BIT(0))
#define FO_ALNK0_SCLK        ((54 << 2)|BIT(1)|BIT(0))
#define FO_ALNK0_DAT0        ((55 << 2)|BIT(1)|BIT(0))
#define FO_ALNK0_DAT1        ((56 << 2)|BIT(1)|BIT(0))
#define FO_ALNK0_DAT2        ((57 << 2)|BIT(1)|BIT(0))
#define FO_ALNK0_DAT3        ((58 << 2)|BIT(1)|BIT(0))
#define FO_ALNK1_MCLK        ((59 << 2)|BIT(1)|BIT(0))
#define FO_ALNK1_LRCK        ((60 << 2)|BIT(1)|BIT(0))
#define FO_ALNK1_SCLK        ((61 << 2)|BIT(1)|BIT(0))
#define FO_ALNK1_DAT0        ((62 << 2)|BIT(1)|BIT(0))
#define FO_ALNK1_DAT1        ((63 << 2)|BIT(1)|BIT(0))
#define FO_ALNK1_DAT2        ((64 << 2)|BIT(1)|BIT(0))
#define FO_ALNK1_DAT3        ((65 << 2)|BIT(1)|BIT(0))

//===============================================================================//
//
//      IO output select sfr
//
//===============================================================================//
typedef struct {
    __RW __u8 PA0_OUT;
    __RW __u8 PA1_OUT;
    __RW __u8 PA2_OUT;
    __RW __u8 PA3_OUT;
    __RW __u8 PA4_OUT;
    __RW __u8 PA5_OUT;
    __RW __u8 PA6_OUT;
    __RW __u8 PA7_OUT;
    __RW __u8 PA8_OUT;
    __RW __u8 PA9_OUT;
    __RW __u8 PA10_OUT;
    __RW __u8 PA11_OUT;
    __RW __u8 PA12_OUT;
    __RW __u8 PA13_OUT;
    __RW __u8 PB0_OUT;
    __RW __u8 PB1_OUT;
    __RW __u8 PB2_OUT;
    __RW __u8 PB3_OUT;
    __RW __u8 PB4_OUT;
    __RW __u8 PB5_OUT;
    __RW __u8 PB6_OUT;
    __RW __u8 PB7_OUT;
    __RW __u8 PB8_OUT;
    __RW __u8 PB9_OUT;
    __RW __u8 PB10_OUT;
    __RW __u8 PB11_OUT;
    __RW __u8 PB12_OUT;
    __RW __u8 PC0_OUT;
    __RW __u8 PC1_OUT;
    __RW __u8 PC2_OUT;
    __RW __u8 PC3_OUT;
    __RW __u8 PC4_OUT;
    __RW __u8 PC5_OUT;
    __RW __u8 PC6_OUT;
    __RW __u8 PC7_OUT;
    __RW __u8 PC8_OUT;
    __RW __u8 PC9_OUT;
    __RW __u8 PC10_OUT;
    __RW __u8 PC11_OUT;
    __RW __u8 PC12_OUT;
    __RW __u8 PC13_OUT;
    __RW __u8 PC14_OUT;
    __RW __u8 PC15_OUT;
    __RW __u8 PD0_OUT;
    __RW __u8 PD1_OUT;
    __RW __u8 PD2_OUT;
    __RW __u8 PD3_OUT;
    __RW __u8 PD4_OUT;
    __RW __u8 PD5_OUT;
    __RW __u8 PD6_OUT;
    __RW __u8 PD7_OUT;
    __RW __u8 PD8_OUT;
    __RW __u8 PD9_OUT;
    __RW __u8 PD10_OUT;
    __RW __u8 PD11_OUT;
    __RW __u8 PD12_OUT;
    __RW __u8 PE0_OUT;
    __RW __u8 PE1_OUT;
    __RW __u8 PE2_OUT;
    __RW __u8 PE3_OUT;
    __RW __u8 PE4_OUT;
    __RW __u8 PG0_OUT;
    __RW __u8 PG1_OUT;
    __RW __u8 PG2_OUT;
    __RW __u8 PG3_OUT;
    __RW __u8 PH0_OUT;
    __RW __u8 PH1_OUT;
    __RW __u8 PH2_OUT;
    __RW __u8 PH3_OUT;
    __RW __u8 PH4_OUT;
    __RW __u8 PH5_OUT;
    __RW __u8 PH6_OUT;
    __RW __u8 PH7_OUT;
    __RW __u8 PH8_OUT;
    __RW __u8 USBDP_OUT;
    __RW __u8 USBDM_OUT;
    __RW __u8 PT0_OUT;
    __RW __u8 PT1_OUT;
    __RW __u8 PT2_OUT;
    __RW __u8 PT3_OUT;
    __RW __u8 PT4_OUT;
} JL_OMAP_TypeDef;

#define JL_OMAP_BASE      (ls_base + map_adr(0x36, 0x00))
#define JL_OMAP           ((JL_OMAP_TypeDef   *)JL_OMAP_BASE)

#define     JL_CROSSBAR_NO_PF   1

#endif


