#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H


#define NO_CONFIG_PORT                      (-1)

// 背光走 power_gate 开漏输出时的特殊引脚标识
#ifndef IO_LCD_PG
#define IO_LCD_PG                           (-1)
#endif

// 项目差异配置（子项目/PSRAM/时钟/触摸/LCD 引脚等）由主系统 btsdk 生成，loader_ui 直接引用
#include "sdk_config.h"



//*********************************************************************************//
//                                 配置开始                                        //
//*********************************************************************************//
#define ENABLE_THIS_MOUDLE                  1
#define DISABLE_THIS_MOUDLE                 0

#define ENABLE                              1
#define DISABLE                             0
//*********************************************************************************//
//                                 公共配置                                        //
//*********************************************************************************//
#define LOG_DEBUG_ENABLE                    1
//*********************************************************************************//
//                                 屏驱配置                                        //
//*********************************************************************************//

#define TCFG_SPI_LCD_ENABLE                 ENABLE_THIS_MOUDLE//总开关

// 屏驱选择跟随主系统板级配置：TCFG_SUB_CASE_TYPE / CONFIG_JL_UI_ENABLE / TCFG_DBI_TYPE
// 由主系统生成到 sdk_config.h；这里只定义选中的那一块屏，其余屏驱宏保持未定义。
#if (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_DASHBOARD)
// 仪表盘：MIPI JD9165T 1024x600
#define TCFG_LCD_MIPI_JD9165T_1024x600_ENABLE            ENABLE

#elif (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_CAMERA) || (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_INTERCOM)
// 儿童相机/对讲机：8bit MCU ST7789V 240x320
#define TCFG_LCD_MCU_ST7789V_240x320_ENABLE              ENABLE

#else
// WATCH / AI眼镜
#if CONFIG_JL_UI_ENABLE
#if (TCFG_DBI_TYPE == CONFIG_DBI_TYPE_MIPI)
#define TCFG_LCD_MIPI_CO5300_466x466_ENABLE              ENABLE
#else
#define TCFG_LCD_QSPI_ICNA3310B_466x466_ENABLE           ENABLE
#endif
#else // CONFIG_LVGL_UI_ENABLE
// 沿用 loader 侧屏驱的宏名（与主系统 TCFG_LCD_QSPI_ST77916_320x385_ENABLE 不同名）
#define TCFG_LCD_SPI_ST77916_ENABLE                      ENABLE
#endif
#endif

//横竖屏旋转（仅 ST7789V 屏使用）：儿童相机 320x240 横屏 / 儿童对讲机 240x320 竖屏
#if (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_INTERCOM)
#define TCFG_LCD_W_H_ROTATE_ENABLE          ENABLE
#else
#define TCFG_LCD_W_H_ROTATE_ENABLE          DISABLE
#endif
#define TCFG_TFT_LCD_DEV_SPI_HW_NUM         0 //选择spi  0 ：spi0 1：spi1 2：spi2 驱动使用
//多屏驱模式定义
#define LCD_MATCH_BY_LOGO                   0 //定义通过屏驱logo匹配
#define LCD_MATCH_BY_ID                     1 //定义通过屏幕id匹配
//多屏驱模式配置
#define TCFG_LCD_MATCH_MODE                 LCD_MATCH_BY_LOGO
#define LCD_LOGO                            "null"


#include "lcd_conf.h"

#define TCFG_LCD_BUF_IN_STATIC_RAM_ENABLE		DISABLE		//屏幕显存buf使用静态ram，可以优化帧率
#define TCFG_LCD_BUF_DYNAMIC_LINE_ENABLE		DISABLE		//屏幕显存高度动态计算，复杂场景下可以减少屏幕需要的ram
// MIPI 屏(JD9165T 1024x600)显存需整帧 1.2MB，内部 ram 放不下，走 PSRAM
#if (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_DASHBOARD)
#define JLUI_USED_PSRAM_DISPLAY_BUF             ENABLE
#else
#define JLUI_USED_PSRAM_DISPLAY_BUF             DISABLE
#endif

#if TCFG_LCD_BUF_IN_STATIC_RAM_ENABLE
#define CONFIG_LCD_BUF_STATIC_RAM_LEN 		(LCD_WIDTH * 2 * 16 * 2) // 屏幕宽度 * RGB565 * 显存行数 * 双BUF
#else
#define CONFIG_LCD_BUF_STATIC_RAM_LEN 		(0) // 屏幕宽度 * RGB565 * 显存行数 * 双BUF
#endif


//*********************************************************************************//
//                                 PSRAM 配置                                      //
//*********************************************************************************//
#if (defined TCFG_NANDFLASH_DEV_ENABLE && TCFG_NANDFLASH_DEV_ENABLE)
#define TCFG_PSRAM_POWER_PORT			 IO_PORTB_05//7074使用pb5供电
#else
#define TCFG_PSRAM_POWER_PORT			 IO_FS_PG2
#endif

#define TCFG_PSRAM_PORT_SEL				 PSRAM_PORT_SEL_PORTA
#define TCFG_PSRAM_MODE					 PSRAM_MODE_4_WIRE_CMD4_ADR4_DAT4
#define TCFG_PSRAM_INIT_CLK 			 (400* 1000000)	//400Mhz
// #define TCFG_PSRAM_INIT_CLK				 (96*1000000)	//96Mhz		//顶板外挂考虑降频

#if TCFG_NORFLASH_SFC_DEV_ENABLE && TCFG_PSRAM_DEV_ENABLE
#error "ext norflash and psram only support one dev !!!"
#endif

/* 代码跑PSRAM */
#if TCFG_PSRAM_DEV_ENABLE
// #define CONFIG_EXTRAM_CODE_ENABLE
#ifdef CONFIG_EXTRAM_CODE_ENABLE
#define CONFIG_EXTRAM_ENTRY_ADDRESS      0x14000100       // 程序入口地址
#define CONFIG_EXTRAM_TYPE               1                // 外部ram类型 [1:psram | 2:sdram | 3:ddr1]
#define CONFIG_EXTRAM_CLK                144000000        // 外部ram时钟

#if TCFG_PMC_CODE_SIZE
#error "if defined CONFIG_EXTRAM_CODE_ENABLE, must ensure TCFG_PMC_CODE_SIZE = 0 !!!"
#endif

#define __SDRAM_SIZE__                   TCFG_PSRAM_SIZE  // 外部ram大小
// NOTE:ram的其它专有配置需要到isd_config_rule.c中配置(如PSRAM_PORT/PSRAM_MODE)
#if (__SDRAM_SIZE__ == 0)
#error "if defined CONFIG_EXTRAM_CODE_ENABLE, must ensure __SDRAM_SIZE__ > 0 !!!"
#endif
#else
#define __SDRAM_SIZE__                   0
#endif
#endif // #if TCFG_PSRAM_DEV_ENABLE

#include "macro_default.h"

#endif
