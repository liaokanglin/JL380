#ifndef _ADC_FILE_H_
#define _ADC_FILE_H_

#include "generic/typedef.h"
#include "media/includes.h"
#include "app_config.h"
#include "audio_config.h"


//stream.bin ADC参数文件解析
struct adc_file_cfg {
    u32 mic_en_map; // BIT(ch) 1 为 ch 使能，0 为不使能
    struct adc_file_param param[AUDIO_ADC_MAX_NUM];
} __attribute__((packed));

void audio_adc_file_init(void);
void audio_all_adc_file_init(void);
void audio_adc_file_set_gain(u8 mic_index, u8 mic_gain);
u8 audio_adc_file_get_gain(u8 mic_index);
u8 audio_adc_file_get_mic_mode(u8 mic_index);
int adc_file_mic_open(struct adc_mic_ch *mic, int ch);
struct adc_file_cfg *audio_adc_file_get_cfg(void);
struct adc_platform_cfg *audio_adc_platform_get_cfg(void);
u8 audio_adc_file_get_esco_mic_num(void);
void audio_adc_fixed_digital_set_buffs(void);

u8 audio_adc_file_get_mic_en_map(void);

void audio_adc_file_set_mic_en_map(u8 mic_en_map);
extern u32 pc_mic_get_fmt_sample_rate(void);
/*根据mic通道值获取使用的第几个mic*/
u8 audio_get_mic_index(u8 mic_ch);
/*根据mic通道值获取使用了多少个mic*/
u8 audio_get_mic_num(u32 mic_ch);

u8 audio_max_adc_ch_num_get();

/*判断adc 节点是否再跑*/
u8 adc_file_is_runing(void);

void audio_mic_data_align(s16 *in_data, s16 *out_data, int len, u32 mic_ch, u8 max_mic_num);

/*
   修改通话ADC节点 对应通道的硬件配置
	param: mic_num  MIC通道
           cfg      目标硬件配置
*/
void audio_adc_platform_cfg_change(u8 mic_num, const struct adc_platform_cfg *cfg);
u32 audio_adc_calc_buf_size(u8 buf_num, u16 irq_points, u8 max_adc_num);
struct stream_frame;
void audio_adc_frame_fill_meta(struct stream_frame *frame, int len);
void audio_adc_register_channels(u32 en_map, u8 max_num);
int  audio_adc_fade_in_run(int *gain_acc, void *data, int len, int ch_num, u32 sample_rate, u8 bit_width);

/*当前生效的ADC采样率，非0时后续通道必须沿用此值*/
extern u32 g_adc_active_sample_rate;

/*当前生效的ADC位宽，非0时后续通道必须沿用此值*/
extern u8 g_adc_active_bit_width;

/*ADC节点全局打开计数*/
extern u8 adc_file_global_open_cnt;

/**
 * @brief   同步采样率：有通道工作中时，强制使用首个通道的采样率
 * @param   sample_rate  待同步的采样率指针
 * @param   caller_name  调用者名称（用于告警打印）
 * @note    在get_fmt/set_fmt中调用，确保多通道采样率一致。
 *          如果本通道期望的采样率与当前运行的采样率不同，会打印告警。
 */
static inline void adc_file_sync_sample_rate(u32 *sample_rate, const char *caller_name)
{
    if (adc_file_global_open_cnt && *sample_rate != g_adc_active_sample_rate) {
        printf("[ADC_SYNC] %s: sample_rate forced %d -> %d (another channel is active)\n",
               caller_name, *sample_rate, g_adc_active_sample_rate);
        *sample_rate = g_adc_active_sample_rate;
    }
}

/**
 * @brief   同步位宽：有通道工作中时，强制返回首个通道的位宽
 * @param   bit_width   本通道期望的位宽
 * @param   caller_name 调用者名称（用于告警打印）
 * @return  最终应使用的位宽
 * @note    返回值式：调用方把返回值一次性写入 adc_hdl.bit_width，
 *          避免"先写本地值再改回"产生错误中间值（中断会读 adc_hdl.bit_width 判断输出字节数）。
 */
static inline u8 adc_file_sync_bit_width(u8 bit_width, const char *caller_name)
{
    if (adc_file_global_open_cnt && bit_width != g_adc_active_bit_width) {
        printf("[ADC_SYNC] %s: bit_width forced %d -> %d (another channel is active)\n",
               caller_name, bit_width, g_adc_active_bit_width);
        return g_adc_active_bit_width;
    }
    return bit_width;
}

/**
 * @brief   ADC通道启动时，记录/同步全局采样率与位宽
 * @param   sample_rate  当前通道的采样率(fmt或hdl中的值)
 * @param   bit_width    当前通道的位宽(adc_hdl.bit_width)
 * @param   caller_name  调用者名称
 * @note    首个通道启动时记录其采样率与位宽到g_adc_active_*；
 *          后续通道启动时校验采样率/位宽是否与首个通道一致。
 * @retval  0 正常；-1 冲突(建议上层排查)
 */
static inline int adc_file_notify_channel_start(u32 sample_rate, u8 bit_width, const char *caller_name)
{
    if (adc_file_global_open_cnt > 0) {
        if (sample_rate != g_adc_active_sample_rate) {
            printf("[ADC_SYNC] %s: CONFLICT! sample_rate=%d, active=%d, forcing to %d\n",
                   caller_name, sample_rate, g_adc_active_sample_rate, g_adc_active_sample_rate);
        }
        if (bit_width != g_adc_active_bit_width) {
            printf("[ADC_SYNC] %s: CONFLICT! bit_width=%d, active=%d, forcing to %d\n",
                   caller_name, bit_width, g_adc_active_bit_width, g_adc_active_bit_width);
        }
    } else {
        g_adc_active_sample_rate = sample_rate;
        g_adc_active_bit_width = bit_width;
    }
    adc_file_global_open_cnt++;
    return 0;
}

/**
 * @brief   ADC通道停止时，更新全局计数
 * @note    所有通道都停止后，重置g_adc_active_sample_rate/g_adc_active_bit_width为0
 */
static inline void adc_file_notify_channel_stop(void)
{
    if (adc_file_global_open_cnt) {
        adc_file_global_open_cnt--;
    }
    if (adc_file_global_open_cnt == 0) {
        g_adc_active_sample_rate = 0;
        g_adc_active_bit_width = 0;
    }
}

#endif // #ifndef _ADC_FILE_H_
