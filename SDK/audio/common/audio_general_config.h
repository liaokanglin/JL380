#ifndef _AUDIO_GENERAL_CONFIG_H_
#define _AUDIO_GENERAL_CONFIG_H_

#include "sdk_config.h"

/*
 * EQ最大段数配置
 * 原定义在各方案(apps/{soundbox,earphone,watch}/include/app_config.h)中，
 * 现统一移到此处管理：32段EQ + 2个高阶高低通滤波器段。
 */
#if TCFG_CFG_TOOL_ENABLE
#undef EQ_SECTION_MAX
#define EQ_SECTION_MAX (32 + 2) //32段EQ + 2个高阶高低通滤波器段
#endif

#ifndef EQ_SECTION_MAX
#if TCFG_EQ_ENABLE
#define EQ_SECTION_MAX (32 + 2) //32段EQ + 2个高阶高低通滤波器段
#endif
#endif

#if TCFG_CFG_TOOL_ENABLE
#if (TCFG_COMM_TYPE == TCFG_RCSP_COMM)
#define TCFG_CFG_USER_EFF_ADJUST_ENABLE 1  //用户自定义调音
#endif
#endif

#if (TCFG_AUDIO_CVP_3MIC_MODE || \
     TCFG_AUDIO_CVP_DMS_HYBRID_DNS_MODE || \
     TCFG_AUDIO_CVP_DMS_FLEXIBLE_DNS_MODE || \
     TCFG_AUDIO_CVP_DMS_FLEXIBLE_ANS_MODE || \
     TCFG_AUDIO_CVP_DMS_AWN_DNS_MODE || \
     TCFG_AUDIO_CVP_DMS_DNS_MODE || \
     TCFG_AUDIO_CVP_DMS_ANS_MODE || \
     TCFG_AUDIO_CVP_SMS_DNS_MODE || \
     TCFG_AUDIO_CVP_SMS_ANS_MODE || \
     TCFG_AUDIO_CVP_SMS_VF_MODE || \
     TCFG_AUDIO_CVP_V3_MODE || \
     TCFG_AUDIO_CVP_DEVELOP_ENABLE)

#define AUDIO_CVP_ALGO_ENABLE 1

#endif

#if (TCFG_AUDIO_CVP_3MIC_MODE || \
     TCFG_AUDIO_CVP_DMS_HYBRID_DNS_MODE || \
     TCFG_AUDIO_CVP_DMS_FLEXIBLE_DNS_MODE || \
     TCFG_AUDIO_CVP_DMS_FLEXIBLE_ANS_MODE || \
     TCFG_AUDIO_CVP_DMS_AWN_DNS_MODE || \
     TCFG_AUDIO_CVP_DMS_DNS_MODE || \
     TCFG_AUDIO_CVP_DMS_ANS_MODE || \
     TCFG_AUDIO_CVP_SMS_DNS_MODE || \
     TCFG_AUDIO_CVP_SMS_ANS_MODE || \
	 TCFG_AUDIO_CVP_SMS_VF_MODE)

#define AUDIO_CVP_GEN1_ALGO_ENABLE 1
#endif





#define TCFG_ESCO_PLC			TCFG_ESCO_RX_NODE_ENABLE  //通话丢包修复支持配置

#define CH_SEL_AUTO BIT(0)
#define CH_SEL_MIX  BIT(1)
/*
 * TWS不连接时，输出:
 * CH_SEL_AUTO: 根据当前耳机角色输出对应单声道数据
 * CH_SEL_MIX: 单声道LR混合数据
 */
#define TCFG_TWS_SIBLING_DISCONNECTED_CH_SEL        CH_SEL_MIX

/*
 * 强行设置解码器输出声道，非AUTO时，该配置会覆盖 TCFG_TWS_SIBLING_DISCONNECTED_CH_SEL
 * CH_SEL_AUTO: 自适应配置，根据TWS角色设置
 * AUDIO_CH_L: 解码器固定输出左声道
 * AUDIO_CH_R: 解码器固定输出右声道
 * AUDIO_CH_MIX: 解码器固定输出左右混合数据
 * AUDIO_CH_LR: 解码器固定输出立体声
 */
#define TCFG_DECODER_OUTPUT_CH_SEL                  CH_SEL_AUTO
//空间音效需要解码器输出真立体声
#if ((defined(TCFG_SPATIAL_ADV_NODE_ENABLE) && TCFG_SPATIAL_ADV_NODE_ENABLE) || \
    (defined(TCFG_SPATIAL_AUDIO_ENABLE) && TCFG_SPATIAL_AUDIO_ENABLE) || \
    (defined(TCFG_VIRTUAL_SURROUND_HP_NODE_ENABLE) && TCFG_VIRTUAL_SURROUND_HP_NODE_ENABLE) || \
    (defined(TCFG_LHDC_X_NODE_ENABLE) && TCFG_LHDC_X_NODE_ENABLE))
#undef TCFG_DECODER_OUTPUT_CH_SEL
#define TCFG_DECODER_OUTPUT_CH_SEL                  AUDIO_CH_LR
#endif



#ifndef ALINK0_SAMPLE_RATE
#define ALINK0_SAMPLE_RATE                        0                // Sample Rate
#endif
#ifndef ALINK0_CH_NUM
#define ALINK0_CH_NUM                             2                // Channels
#endif
#ifndef ALINK0_WORK_MODE
#define ALINK0_WORK_MODE                          1                // Work Mode
#endif
#ifndef ALINK0_CLK_MODE
#define ALINK0_CLK_MODE                           0                // Clk Mode
#endif
#ifndef ALINK0_BIT_WIDTH
#define ALINK0_BIT_WIDTH                          -1               // Bit Width
#endif
#ifndef ALINK0_IO_DRIVE_STRENGTH_MODE
#define ALINK0_IO_DRIVE_STRENGTH_MODE            0xff
#endif
#ifndef ALINK1_SAMPLE_RATE
#define ALINK1_SAMPLE_RATE                        0                // Sample Rate
#endif
#ifndef ALINK1_CH_NUM
#define ALINK1_CH_NUM                             2                // Channels
#endif
#ifndef ALINK1_WORK_MODE
#define ALINK1_WORK_MODE                          1                // Work Mode
#endif
#ifndef ALINK1_CLK_MODE
#define ALINK1_CLK_MODE                           0                // Clk Mode
#endif
#ifndef ALINK1_BIT_WIDTH
#define ALINK1_BIT_WIDTH                          -1               // Bit Width
#endif
#ifndef ALINK1_IO_DRIVE_STRENGTH_MODE
#define ALINK1_IO_DRIVE_STRENGTH_MODE            0xff
#endif

#ifndef AUDIO_EQ_LITE_NODE_ENABLE
#define AUDIO_EQ_LITE_NODE_ENABLE   0
#endif

#if defined(TCFG_MIDI_CONTROLLER_NODE_ENABLE) && TCFG_MIDI_CONTROLLER_NODE_ENABLE
#define MIDI_CTRL_OPORT_NUM    4 // midi输出输出的通道数 1:(旧的用法) ,4:(新的用法配合MIDI 节点使用)
#else
#define MIDI_CTRL_OPORT_NUM    1 // midi输出输出的通道数 1:(旧的用法) ,4:(新的用法配合MIDI 节点使用)
#endif
//IIS/TDM(alink)输出DMA缓冲长度(ms)，模块0/1可单独配置，未配置时跟随DAC缓冲
#ifndef TCFG_AUDIO_ALINK0_BUFFER_TIME_MS
#define  TCFG_AUDIO_ALINK0_BUFFER_TIME_MS TCFG_AUDIO_DAC_BUFFER_TIME_MS
#endif
#ifndef TCFG_AUDIO_ALINK1_BUFFER_TIME_MS
#define  TCFG_AUDIO_ALINK1_BUFFER_TIME_MS TCFG_AUDIO_DAC_BUFFER_TIME_MS
#endif
#define TCFG_AUDIO_ALINK_BUFFER_TIME_MS(x)  ((x)?TCFG_AUDIO_ALINK1_BUFFER_TIME_MS:TCFG_AUDIO_ALINK0_BUFFER_TIME_MS)

//输出limiter配置, 选择需要使能的设备，并实现以下对应的接口，可在接口内修改目标参数，参数设置规则参考audio_limiter.h
// void audio_dac_out_limiter_set_param(struct limiter_param_tool_set  *param, int id);
// void audio_iis_out_limiter_set_param(struct limiter_param_tool_set  *param, u8 module_idx, u8 ch_idx);
#ifndef AUDIO_DAC_OUT_LIMITER_ENABLE
#define AUDIO_DAC_OUT_LIMITER_ENABLE 0     //dac输出limiter配置 1:en 0:dis
#endif
#ifndef AUDIO_IIS_OUT_LIMITER_ENABLE
#define AUDIO_IIS_OUT_LIMITER_ENABLE 0     //iis输出limiter配置 1:en 0:dis
#endif
//AUDIO_OUT_LIMITER_ENABLE 供 lib 内部按"是否开启任一路"使用
//config_out_dev_limiter_enable 按位区分设备：bit0- IIS输出  bit1- DAC输出
#define AUDIO_OUT_LIMITER_ENABLE (AUDIO_DAC_OUT_LIMITER_ENABLE | AUDIO_IIS_OUT_LIMITER_ENABLE)
#if AUDIO_IIS_OUT_LIMITER_ENABLE
#undef ALINK0_BIT_WIDTH
#define ALINK0_BIT_WIDTH  1
#undef ALINK1_BIT_WIDTH
#define ALINK1_BIT_WIDTH  1
#endif

//输出wdrc_advance配置, 选择需要使能的设备，并实现以下对应的接口，可在接口内修改目标参数，参数设置规则参考audio_wdrc_advance.h
// void audio_dac_out_wdrc_advance_set_param(wdrc_advance_param_tool_set *param, int id);
// void audio_iis_out_wdrc_advance_set_param(wdrc_advance_param_tool_set *param, u8 module_idx, u8 ch_idx);
#ifndef AUDIO_DAC_OUT_WDRC_ADVANCE_ENABLE
#define AUDIO_DAC_OUT_WDRC_ADVANCE_ENABLE 0     //dac输出wdrc_advance配置 1:en 0:dis
#endif
#ifndef AUDIO_IIS_OUT_WDRC_ADVANCE_ENABLE
#define AUDIO_IIS_OUT_WDRC_ADVANCE_ENABLE 0     //iis输出wdrc_advance配置 1:en 0:dis
#endif
//AUDIO_OUT_WDRC_ADVANCE_ENABLE 供 lib 内部按"是否开启任一路"使用
//config_out_dev_drc_advance_enable 按位区分设备：bit0- IIS输出  bit1- DAC输出
#define AUDIO_OUT_WDRC_ADVANCE_ENABLE (AUDIO_DAC_OUT_WDRC_ADVANCE_ENABLE | AUDIO_IIS_OUT_WDRC_ADVANCE_ENABLE)
//输出级wdrc_advance与limiter一样在24bit位宽下处理，此处同样强制位宽
#if AUDIO_IIS_OUT_WDRC_ADVANCE_ENABLE
#undef ALINK0_BIT_WIDTH
#define ALINK0_BIT_WIDTH  1
#undef ALINK1_BIT_WIDTH
#define ALINK1_BIT_WIDTH  1
#endif

//输出fade out(暂停/停止时对输出做淡出)配置, 独立开关, 可单独指定
//默认跟随输出级效果: 开了limiter或wdrc_advance时默认使能, 两者都关时默认关闭
#ifndef AUDIO_DAC_OUT_FADE_OUT_ENABLE
#define AUDIO_DAC_OUT_FADE_OUT_ENABLE (AUDIO_DAC_OUT_LIMITER_ENABLE || AUDIO_DAC_OUT_WDRC_ADVANCE_ENABLE)   //1:en 0:dis
#endif
#ifndef AUDIO_IIS_OUT_FADE_OUT_ENABLE
#define AUDIO_IIS_OUT_FADE_OUT_ENABLE (AUDIO_IIS_OUT_LIMITER_ENABLE || AUDIO_IIS_OUT_WDRC_ADVANCE_ENABLE)   //1:en 0:dis
#endif
//AUDIO_OUT_FADE_OUT_ENABLE 供 lib 内部按"是否开启任一路"使用
//config_out_dev_fade_out_enable 按位区分设备：bit0- IIS输出  bit1- DAC输出
#define AUDIO_OUT_FADE_OUT_ENABLE (AUDIO_DAC_OUT_FADE_OUT_ENABLE | AUDIO_IIS_OUT_FADE_OUT_ENABLE)

//ADC/linein 模块未使能时这些配置宏不存在，此处集中归一化，避免每个通道重复判断
#ifndef TCFG_APP_LINEIN_EN
#define TCFG_APP_LINEIN_EN 0
#endif
#ifndef ANC_MIC_REUSE_ENABLE
#define ANC_MIC_REUSE_ENABLE 0
#endif
#ifndef TCFG_ADC0_MODE
#define TCFG_ADC0_MODE 0
#endif
#ifndef TCFG_ADC1_MODE
#define TCFG_ADC1_MODE 0
#endif
#ifndef TCFG_ADC2_MODE
#define TCFG_ADC2_MODE 0
#endif
#ifndef TCFG_ADC3_MODE
#define TCFG_ADC3_MODE 0
#endif
#ifndef TCFG_ADC4_MODE
#define TCFG_ADC4_MODE 0
#endif
#ifndef TCFG_ADC5_MODE
#define TCFG_ADC5_MODE 0
#endif
#ifndef TCFG_ADC6_MODE
#define TCFG_ADC6_MODE 0
#endif
#ifndef TCFG_ADC7_MODE
#define TCFG_ADC7_MODE 0
#endif
#ifndef TCFG_LINEIN0_ENABLE
#define TCFG_LINEIN0_ENABLE 0
#endif
#ifndef TCFG_LINEIN0_MODE
#define TCFG_LINEIN0_MODE 0
#endif
#ifndef TCFG_LINEIN1_ENABLE
#define TCFG_LINEIN1_ENABLE 0
#endif
#ifndef TCFG_LINEIN1_MODE
#define TCFG_LINEIN1_MODE 0
#endif
#ifndef TCFG_LINEIN2_ENABLE
#define TCFG_LINEIN2_ENABLE 0
#endif
#ifndef TCFG_LINEIN2_MODE
#define TCFG_LINEIN2_MODE 0
#endif
#ifndef TCFG_LINEIN3_ENABLE
#define TCFG_LINEIN3_ENABLE 0
#endif
#ifndef TCFG_LINEIN3_MODE
#define TCFG_LINEIN3_MODE 0
#endif
#ifndef TCFG_LINEIN4_ENABLE
#define TCFG_LINEIN4_ENABLE 0
#endif
#ifndef TCFG_LINEIN4_MODE
#define TCFG_LINEIN4_MODE 0
#endif
#ifndef TCFG_LINEIN5_ENABLE
#define TCFG_LINEIN5_ENABLE 0
#endif
#ifndef TCFG_LINEIN5_MODE
#define TCFG_LINEIN5_MODE 0
#endif
#ifndef TCFG_LINEIN6_ENABLE
#define TCFG_LINEIN6_ENABLE 0
#endif
#ifndef TCFG_LINEIN6_MODE
#define TCFG_LINEIN6_MODE 0
#endif
#ifndef TCFG_LINEIN7_ENABLE
#define TCFG_LINEIN7_ENABLE 0
#endif
#ifndef TCFG_LINEIN7_MODE
#define TCFG_LINEIN7_MODE 0
#endif

#define AUDIO_ADC_DEMO_EN     1

/*multiband limiter / multiband drc 各自的3带实现选择，见 enum mb_crossover_3band_mode */
#ifndef MBLIMITER_MULTI_BAND_PHASE_COMPENSATION_EN
#define MBLIMITER_MULTI_BAND_PHASE_COMPENSATION_EN 1
#endif
#ifndef MULTI_BAND_PHASE_COMPENSATION_EN
#define MULTI_BAND_PHASE_COMPENSATION_EN 1
#endif
/* 虚拟环绕声节点宏由 audio 目录统一管理。
 * 本文件经 audio_config_def.h 链式包含，audio/ 与 apps/ 下的使用方
 * (a2dp_player.c、audio_volume_mixer.c、linein_api.c 等)都能看到下面的宏 */
#ifndef TCFG_VIRTUAL_SURROUND_PRO_COMBO_NODE_ENABLE
#define TCFG_VIRTUAL_SURROUND_PRO_COMBO_NODE_ENABLE 0
#endif
#ifndef TCFG_VIRTUAL_SURROUND_2T4_COMBO_NODE_ENABLE
#define TCFG_VIRTUAL_SURROUND_2T4_COMBO_NODE_ENABLE 0
#endif
#ifndef TCFG_VIRTUAL_SURROUND_2T5_COMBO_NODE_ENABLE
#define TCFG_VIRTUAL_SURROUND_2T5_COMBO_NODE_ENABLE 0
#endif
#ifndef TCFG_VIRTUAL_SURROUND_PRO_MODULE_NODE_ENABLE
#define TCFG_VIRTUAL_SURROUND_PRO_MODULE_NODE_ENABLE 0
#endif
#ifndef TCFG_VIRTUAL_SURROUND_2T4_MODULE_NODE_ENABLE
#define TCFG_VIRTUAL_SURROUND_2T4_MODULE_NODE_ENABLE 0
#endif
#ifndef TCFG_VIRTUAL_SURROUND_2T5_MODULE_NODE_ENABLE
#define TCFG_VIRTUAL_SURROUND_2T5_MODULE_NODE_ENABLE 0
#endif
/* 三路 combo(封装)节点与三路 module(模块)节点任一使能，即视为虚拟环绕声功能开启 */
#define TCFG_VIRTUAL_SURROUND_EFF_MODULE_NODE_ENABLE \
    (TCFG_VIRTUAL_SURROUND_PRO_COMBO_NODE_ENABLE || \
     TCFG_VIRTUAL_SURROUND_2T4_COMBO_NODE_ENABLE || \
     TCFG_VIRTUAL_SURROUND_2T5_COMBO_NODE_ENABLE || \
     TCFG_VIRTUAL_SURROUND_PRO_MODULE_NODE_ENABLE || \
     TCFG_VIRTUAL_SURROUND_2T4_MODULE_NODE_ENABLE || \
     TCFG_VIRTUAL_SURROUND_2T5_MODULE_NODE_ENABLE)

#ifndef REVERB_PRO_ENGINE_TYPE
#define REVERB_PRO_ENGINE_TYPE 0xf
#endif


#endif
