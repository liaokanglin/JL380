#ifndef _AUDIO_MULTI_MIC_H_
#define _AUDIO_MULTI_MIC_H_

#include "app_config.h"
#include "audio_config.h"
#include "audio_def.h"

#define MULTI_MIC_NODE_MIC_ENABLE		(TCFG_MULTI_MIC_NODE_TYPE & MULTI_MIC_ADC)
#define MULTI_MIC_NODE_PDM_ENABLE		(TCFG_MULTI_MIC_NODE_TYPE & MULTI_MIC_PDM)
#define MULTI_MIC_NODE_IIS_ENABLE		(TCFG_MULTI_MIC_NODE_TYPE & MULTI_MIC_IIS)
#define MULTI_MIC_NODE_TDM_ENABLE		(TCFG_MULTI_MIC_NODE_TYPE & MULTI_MIC_TDM)

#define MULTI_MIC_TYPE_NUM				(4)

#if (defined(CONFIG_CPU_BR27) || defined(CONFIG_CPU_BR28) || defined(CONFIG_CPU_BR29) || \
     defined(CONFIG_CPU_BR31) || defined(CONFIG_CPU_BR33) || defined(CONFIG_CPU_BR67))
#define MULTI_MIC_PDM_STANDALONE_IRQ	1
#else
#define MULTI_MIC_PDM_STANDALONE_IRQ	0
#endif

#if (defined(CONFIG_CPU_BR31) || defined(CONFIG_CPU_BR67))
#define MULTI_MIC_PDM_MAX_CH			1
#elif defined(CONFIG_CPU_BR33)
#define MULTI_MIC_PDM_MAX_CH			2
#else
#define MULTI_MIC_PDM_MAX_CH			4
#endif

#define MULTI_MIC_PDM_SCLK				(2400000)/*1M-4M,SCLK/SR需为整数且在1-4096范围*/
#define MULTI_MIC_PDM_IRQ_POINTS		(256)	 /*采样中断点数*/
#define MULTI_MIC_DIG_IRQ_POINTS        (256)    /* IIS/TDM 中断点数, 与 ADC 中断点数一致 */
struct tdm_iis_param {
    u8  nch;
    u8  mic_type;
    u32 in_sample_rate;
    u32 out_sample_rate;
    u16 iis_ch_map;
};

typedef void (*multi_mic_pdm_isr_t)(void *priv, void *buf, u32 len);
int pcm_four_slot_to_dual(void *out, void *in, u16 len);
int pcm_qual_to_sigle_pcm(u8 index, void *out, void *in, u16 len);
void pcm_data_get_index(u8 ch_idx, void *out, void *in, u16 len);
int audio_tdm_iis_start(void *param);
void audio_tdm_iis_close(u8 enable);

typedef void (*multi_mic_dig_isr_t)(u8 slot_idx, const s16 *data, u16 points);
void multi_mic_dig_set_slot(u8 slot_idx);              /* 默认取 SLOT0 */
void multi_mic_dig_set_isr_cb(multi_mic_dig_isr_t cb);
int multi_mic_pdm_init(void *param, u32 sample_rate, u8 bit_width, u16 irq_points,
                       multi_mic_pdm_isr_t isr_cb, void *priv);
void multi_mic_pdm_start(void);
void multi_mic_pdm_close(void);

#endif/*_AUDIO_MULTI_MIC_H_*/

