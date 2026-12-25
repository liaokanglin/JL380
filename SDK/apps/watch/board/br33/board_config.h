#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

// 方案
#define SUB_CASE_TYPE_WATCH                 0                // 手表
#define SUB_CASE_TYPE_AI_GLASSES            1                // AI眼镜
#define SUB_CASE_TYPE_DASHBOARD             2                // 仪表盘
#define SUB_CASE_TYPE_KID_CAMERA            3                // 儿童相机
#define SUB_CASE_TYPE_KID_INTERCOM 			4                // 儿童对讲机

// 配置信息基本规则:
// 1、sdk_config.h   是由杰理可视化工具在线配置生成，原则上不建议客户直接修改sdk_config.h的文件，如果客户希望可视化工具不覆盖sdk_config.h，可以配置可视化工具脱机模式
// 2、board_config.h 是唯一包含有sdk_config.h和板卡配置的文件的，用户可以在自己的板卡对配置信息进行完善
// 3、app_config.h   包含有board_config.h
//
#include "sdk_config.h"
#include "audio_type.h"
#include "msys_pmc_app.h"

/* flash DTR 要求读模式为 RD_I/O(CONFIG_SPI_MODE=1)，RD_OUTPUT 模式(0)不支持 */
#if (CONFIG_FLASH_DTR_EN && (CONFIG_SPI_MODE == 0))
#error "flash模式:0(RD_OUTPUT) 不支持 dtr，开dtr模式请将 flash模式(CONFIG_SPI_MODE)设为 1(RD_I/O)"
#endif

#ifndef __LD__
/* gpio_hw.h -> pmc_sfr.h 无条件把 __u8/__u16 重定义成 unsigned int（PMC 寄存器 32bit 间距），
 * 与 USB UVC 等头文件已定义的 unsigned char/short 冲突（-Wmacro-redefined），先撤销 */
#if !defined(__PMC__)
#undef __u8
#undef __u16
#undef __u32
#endif
#include "gpio.h"
#else
/* -E 生成 isd_config.ini/sdk.ld 时 gpio.h 不可用，未定义端口宏在 #if 中按 0 处理，
 * 会使 PC08 等普通 IO 与 LDO28 无法区分；这里给 LDO28 一个非 0 值 */
#define IO_PORT_LDO28  1
#endif

/*
 * 拍照内存受限方案开关:
 * 无 PSRAM 的方案内存受限, 大尺寸拍照走 "2K 阈值 + 整帧/分段 + 缩略" 三分支方案
 * (见 apps/common/.../app_camera_photo.c); 有 PSRAM 的方案内存充足, 保持原有拍照逻辑。
 * 按 TCFG_PSRAM_DEV_ENABLE 动态判定, 配置变更无需改代码。
 */
#define CONFIG_CAMERA_PHOTO_MEM_LIMIT  (!TCFG_PSRAM_DEV_ENABLE)

/*
 *  板级配置选择 (根据 sdk_config.h 的子项目宏 TCFG_SUB_CASE_TYPE 区分)
 */

#include "media/audio_def.h"

#if (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_DASHBOARD)
// 仪表盘 -> jl380n
#define CONFIG_BOARD_JL380N_DEMO
#include "board_jl380n_demo/board_jl380n_demo_cfg.h"

#elif (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_CAMERA) || (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_INTERCOM)
// 儿童相机/对讲机 -> board_ac561n_demo (原理图 "AC5613A_Kids Camera demo V1.1", 有蓝牙)
// AC5617A 样机板配置已并入该板级文件: 板级选择宏 BOARD_AC5617A 见 board_ac561n_demo_cfg.h 开头
#include "board_ac561n_demo/board_ac561n_demo_cfg.h"

#else // WATCH / AI_GLASSES -> jl681n
#define CONFIG_BOARD_JL681N_DEMO
#include "board_jl681n_demo/board_jl681n_demo_cfg.h"

#endif

/* 旧宏兼容：nandflash/espi 驱动仍按改名前的外挂 flash 电源 IO 宏判断，映射到新宏；
 * 未配置时给 (-1)，避免未定义标识符在 #if 中按 0 使判断恒真 */
#ifndef TCFG_EX_FLASH_POWER_IO
#ifdef TCFG_EX_FLASH_POWER_IO_SEL
#define TCFG_EX_FLASH_POWER_IO          TCFG_EX_FLASH_POWER_IO_SEL
#else
#define TCFG_EX_FLASH_POWER_IO          (-1)
#endif
#endif

/* 外挂 flash 1.8V 供电 profile：仅在外挂 NOR 使能时生效，3.3V 时保持 sdk_config 原值；
 * 1.8V 默认电源 IO 拓扑(扩展 PC07/PC06)见 macro_default.h */
#define CONFIG_EX_FLASH_1V8_EN              0
#if (TCFG_NORFLASH_SFC_DEV_ENABLE && TCFG_EX_FLASH_POWER_1V8_EN)
#undef  CONFIG_EX_FLASH_1V8_EN
#define CONFIG_EX_FLASH_1V8_EN              1

#if (TCFG_EX_FLASH_PORT_GROUP == 1)
#error "外挂flash 1.8V模式仅支持A组(PC)；B组(PB)不支持1.8V"
#endif
#if TCFG_NANDFLASH_DEV_ENABLE
#error "NAND未适配1.8V；请置TCFG_EX_FLASH_POWER_1V8_EN=0或先适配NAND"
#endif

#define CONFIG_EX_FLASH_DCVDD18_MV          1800   // ini 中 DCVDD18 电源档(mV)
#endif

/* 外挂 flash 电源电平：LDO28 用 3100/0 表示 3.1V/0V（1mV 档位），其余直接用 sdk_config 的电平 */
#if (TCFG_NORFLASH_SFC_DEV_ENABLE || TCFG_NANDFLASH_DEV_ENABLE)
#if (TCFG_EX_FLASH_POWER_IO_SEL == IO_PORT_LDO28)
#if TCFG_EX_FLASH_POWER_LEVEL
#define CONFIG_EX_FLASH_POWER_IO_CTRL   3100//3.1v
#else
#define CONFIG_EX_FLASH_POWER_IO_CTRL   0//0v
#endif
#else
#define CONFIG_EX_FLASH_POWER_IO_CTRL   TCFG_EX_FLASH_POWER_LEVEL
#endif
#endif

#if (TCFG_NORFLASH_SFC_DEV_ENABLE && TCFG_NORFLASH_SFC_DEV1_ENABLE)
#if (TCFG_EX_FLASH_1_POWER_IO_SEL == IO_PORT_LDO28)
#if TCFG_EX_FLASH_1_POWER_LEVEL
#define CONFIG_EX_FLASH_1_POWER_IO_CTRL 3100//3.1v
#else
#define CONFIG_EX_FLASH_1_POWER_IO_CTRL 0//0v
#endif
#else
#define CONFIG_EX_FLASH_1_POWER_IO_CTRL TCFG_EX_FLASH_1_POWER_LEVEL
#endif
#endif

#define  DUT_AUDIO_DAC_LDO_VOLT                 DACVDD_LDO_1_35V

#endif
