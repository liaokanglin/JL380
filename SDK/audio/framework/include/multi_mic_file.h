#ifndef _MULTI_MIC_FILE_H_
#define _MULTI_MIC_FILE_H_

#include "generic/typedef.h"
#include "media/includes.h"
#include "app_config.h"
#include "audio_config.h"

struct pdm_mic_cfg {
    u8 plnk_ch_num;
    u16 io_sclk_uuid;
    u16 io_ch0_uuid;
    u16 io_ch1_uuid;
} __attribute__((packed));

//stream.bin multi_mic参数文件解析
struct multi_mic_cfg {
    u32 mic_type_map;
    u32 mic_en_map; // BIT(ch) 1 为 ch 使能，0 为不使能
    struct adc_file_param param[AUDIO_ADC_MAX_NUM];
    u16	iis_ch_map;
    struct pdm_mic_cfg pdm_cfg;
} __attribute__((packed));

void audio_multi_mic_file_init(void);
u8 multi_mic_get_noanalog_num();
u8 multi_mic_get_mic_type_map();

#endif
