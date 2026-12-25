#ifndef __APP_CONFIG_H__
#define __APP_CONFIG_H__

//==========================================================//
//                      串口打印使能开关                    //
//==========================================================//
#ifdef CONFIG_RELEASE_ENABLE
#define CONFIG_UART_DEBUG_ENABLE  				0
#else
#define CONFIG_UART_DEBUG_ENABLE  				1
#endif
#define CONFIG_DEBUG_UART_TX_PIN                IO_PORTD_01
#define CONFIG_DEBUG_UART_BAUD    		        1000000L

#ifdef PMC_APP_CASE_WATCH
#include "msys_sdk_config.h"
#if !TCFG_BLE_AUDIO_EN
#define CONFIG_PMU_SHARE_RAM_SIZE				8192
#endif
#endif
#include "msys_pmc_app.h"

#define TCFG_EXCEPTION_CODE_AT_FLASH            1 // 异常代码放FLASH
//==========================================================//
// 1, 由当前核打印异常信息
// 0, 由主系统打印异常信息
//==========================================================//
#define TCFG_EXCEPTION_DUMP_ENABLE              CONFIG_UART_DEBUG_ENABLE

//==========================================================//
//                  AEC数据导出UART配置                     //
// 参照 uartPcmSender.h 中 PCM_UART1_TX_PORT/BAUDRATE 模式  //
// 可配置为 PMC_UART0 或 PMC_UART1，注意:                   //
// 1、TX 引脚不要和 CONFIG_DEBUG_UART_TX_PIN 冲突           //
// 2、关闭q32s的串口打印使能                                //
//==========================================================//
#define CONFIG_AEC_UART_EXPORT_ENABLE        0               /* AEC数据导出总开关 */
#define CONFIG_AEC_UART_EXPORT_UART          PMC_UART1       /* 数据导出使用的UART实例 */
#define CONFIG_AEC_UART_EXPORT_TX_PIN        IO_PORTD_00     /* 数据导出TX引脚 */
#define CONFIG_AEC_UART_EXPORT_BAUD          1000000L        /* 数据导出波特率 */

//==========================================================//
//                      PMU 调试版本使能                    //
//==========================================================//
#ifdef CONFIG_RELEASE_ENABLE
#define CONFIG_PMU_DEBUG_ENABLE					0
#else
#define CONFIG_PMU_DEBUG_ENABLE					1
#endif


//==========================================================//
//                 		VAD使能开关                   		//
//==========================================================//
#if defined(PMC_APP_CASE_WATCH) && (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_AI_GLASSES)
#define CONFIG_VAD_ENABLE          				1
#else
#define CONFIG_VAD_ENABLE          				0
#endif


//==========================================================//
//                 		定时器支持(usrtimer)              	//
//==========================================================//
#define TIMER_POOL_NUM_CONFIG   				10 //同时存在的最大定时器数量



//==========================================================//
//                 		SENSOR驱动                      	//
//==========================================================//
// 传感器/运动健康的缺省值、合法性检查、派生开关都在 default_config.h；
// 产品实际配置改 msys_sdk_config.h（大核可视化配置）即可，无需动本文件。
#include "default_config.h"


//==========================================================//
//                 		soft iic                        	//
//==========================================================//
#define TCFG_SW_I2C0_CLK_PORT      IO_PORTB_02  //spft IIC CLK
#define TCFG_SW_I2C0_DAT_PORT      IO_PORTB_01  //spft IIC DAT
#define TCFG_SW_I2C0_DELAY_CNT     1           //软件IIC延时参数，影响通讯时钟频率



//========================================================== //
//                 		hw  iic                   	        //
//==========================================================//
#define PMC_HW_IIC_EN \
    (TCFG_SPORT_HEALTH_ENABLE && (TCFG_GSENSOR_IIC_CH == 6 || TCFG_GSENSOR_IIC_CH == 7))
#ifndef TCFG_HW_PMC_I2C0_CLK_PORT
#define TCFG_HW_PMC_I2C0_CLK_PORT		IO_PORTD_10
#endif
#ifndef TCFG_HW_PMC_I2C0_DAT_PORT
#define TCFG_HW_PMC_I2C0_DAT_PORT		IO_PORTD_09
#endif
#ifndef TCFG_HW_PMC_I2C0_CLK
#define TCFG_HW_PMC_I2C0_CLK			(400*1000)
#endif
#ifndef TCFG_HW_PMC_I2C1_CLK_PORT
#define TCFG_HW_PMC_I2C1_CLK_PORT		(-1)
#endif
#ifndef TCFG_HW_PMC_I2C1_DAT_PORT
#define TCFG_HW_PMC_I2C1_DAT_PORT		(-1)
#endif
#ifndef TCFG_HW_PMC_I2C1_CLK
#define TCFG_HW_PMC_I2C1_CLK			(400*1000)
#endif
#if (TCFG_GSENSOR_IIC_CH == 6)
#define PMC_HW_IIC_SCL				TCFG_HW_PMC_I2C0_CLK_PORT
#define PMC_HW_IIC_SDA				TCFG_HW_PMC_I2C0_DAT_PORT
#define PMC_HW_IIC_FREQ				TCFG_HW_PMC_I2C0_CLK
#elif (TCFG_GSENSOR_IIC_CH == 7)
#define PMC_HW_IIC_SCL				TCFG_HW_PMC_I2C1_CLK_PORT
#define PMC_HW_IIC_SDA				TCFG_HW_PMC_I2C1_DAT_PORT
#define PMC_HW_IIC_FREQ				TCFG_HW_PMC_I2C1_CLK
#else
#define PMC_HW_IIC_SCL				IO_PORTD_10
#define PMC_HW_IIC_SDA				IO_PORTD_09
#define PMC_HW_IIC_FREQ				(400*1000)
#endif
/* HR(VC30FX) 侧无外部上拉，总线靠 GS 侧 4.7K 拉至 1.8V；q32f 内部上拉挂 M/W 域(2.1/3.3V)，
 * 并联后空闲电平超出 HR 的 IO 轨致 ACK 丢失，故 HR + VC30FX 使能时关闭内部上拉 */
#if (TCFG_HRSENSOR_CONFIG_ENABLE && TCFG_VC30fx_ENABLE)
#define PMC_HW_IIC_PU_EN			0	// 1=内部上拉10K（gpio_set_pull_up 档位1）0=浮空
#else
#define PMC_HW_IIC_PU_EN			1
#endif
#define PMC_SENSOR_IIC_DEV \
    (TCFG_GSENSOR_IIC_CH - TCFG_IIC_OFFSET_PMC)

//===========================================================//
//                     lptocuh 配置                          //
//===========================================================//
// 触摸总开关跟随主系统板级配置：主系统编译后由 download_befor 同步到
// msys_sdk_config.h。未同步(单独编译 PMC)时保持按子项目推导的旧行为。
#ifndef TCFG_LPTOUCH_ENABLE
#if defined(PMC_APP_CASE_WATCH) && (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_AI_GLASSES)
#define TCFG_LPTOUCH_ENABLE         1   //触摸总开关
#else
#define TCFG_LPTOUCH_ENABLE         0   //触摸总开关
#endif
#endif
#define LPTOUCH_CH0_ENABLE          0   //LPTOUCH_CH0使能，固定引脚: PD01
#define LPTOUCH_CH1_ENABLE          0   //LPTOUCH_CH1使能，固定引脚: PD03
#define LPTOUCH_CH2_ENABLE          0   //LPTOUCH_CH2使能，固定引脚: PD05
#define LPTOUCH_CH3_ENABLE          1   //LPTOUCH_CH3使能，固定引脚: PD06
#define LPTOUCH_CH4_ENABLE          1   //LPTOUCH_CH4使能，固定引脚: PD08
#define LPTOUCH_CH5_ENABLE          1   //LPTOUCH_CH5使能，固定引脚: PD09
#define LPTOUCH_CH6_ENABLE          0   //LPTOUCH_CH6使能，固定引脚: PD11
#define LPTOUCH_CH7_ENABLE          0   //LPTOUCH_CH7使能，固定引脚: PE03


#endif
