
#include "mic_power_manager.h"
#include "gpio_config.h"
#include "audio_adc.h"
#include "adc_file.h"
#include "audio_config_def.h"

#if ANC_MIC_REUSE_ENABLE
extern const struct adc_platform_cfg adc_user_cfg;
#endif
/*
 *MIC电源管理
 *设置mic vdd对应port的状态
 */
void audio_mic_pwr_ctl(audio_mic_pwr_t state)
{
    int i;
    struct adc_platform_cfg *platform_cfg = audio_adc_platform_get_cfg();
    switch (state) {
    case MIC_PWR_OFF:
        if (audio_adc_is_active()) {
            printf("MIC_IO_PWR AUDIO_ADC is useing !\n");
            return;
        }
        printf("MIC_IO_PWR close\n");
    case MIC_PWR_INIT:
#if ANC_MIC_REUSE_ENABLE
        if (adc_user_cfg.mic_bias_sel == 0) {
            gpio_set_mode(IO_PORT_SPILT(adc_user_cfg.power_io), PORT_OUTPUT_LOW);
        }
#endif
        /*mic供电IO配置：输出0*/
        u8 mic_enable_map = 0
#ifdef TCFG_ADC0_ENABLE
                            + (BIT(0) * TCFG_ADC0_ENABLE)
#endif
#ifdef TCFG_ADC1_ENABLE
                            + (BIT(1) * TCFG_ADC1_ENABLE)
#endif
#ifdef TCFG_ADC2_ENABLE
                            + (BIT(2) * TCFG_ADC2_ENABLE)
#endif
#ifdef TCFG_ADC3_ENABLE
                            + (BIT(3) * TCFG_ADC3_ENABLE)
#endif
#ifdef TCFG_ADC4_ENABLE
                            + (BIT(4) * TCFG_ADC4_ENABLE)
#endif
#ifdef TCFG_ADC5_ENABLE
                            + (BIT(5) * TCFG_ADC5_ENABLE)
#endif
#ifdef TCFG_ADC6_ENABLE
                            + (BIT(6) * TCFG_ADC6_ENABLE)
#endif
#ifdef TCFG_ADC7_ENABLE
                            + (BIT(7) * TCFG_ADC7_ENABLE)
#endif
#ifdef TCFG_LPADC_ENABLE
                            + (BIT(AUDIO_ADC_MAX_NUM - 1) * TCFG_LPADC_ENABLE)
#endif
                            ;
        for (i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
            if ((platform_cfg[i].mic_bias_sel == 0) && (mic_enable_map & BIT(i))) {
                /* u32 gpio = uuid2gpio(platform_cfg[i].power_io); */
                u32 gpio = platform_cfg[i].power_io;
                gpio_set_mode(IO_PORT_SPILT(gpio), PORT_OUTPUT_LOW);
            }
        }

        /*
        //测试发现 少数MIC在开机的时候，需要将MIC_IN拉低，否则工作异常
        gpio_set_mode(IO_PORT_SPILT(gpio), PORT_OUTPUT_LOW);	//MIC0
        gpio_set_mode(IO_PORT_SPILT(gpio), PORT_OUTPUT_LOW);	//MIC1
        gpio_set_mode(IO_PORT_SPILT(gpio), PORT_OUTPUT_LOW);	//MIC2
        gpio_set_mode(IO_PORT_SPILT(gpio), PORT_OUTPUT_LOW);	//MIC3
         */
        break;

    case MIC_PWR_ON:
#if ANC_MIC_REUSE_ENABLE
        if (adc_user_cfg.mic_bias_sel == 0) {
            gpio_set_mode(IO_PORT_SPILT(adc_user_cfg.power_io), PORT_OUTPUT_HIGH);
        }
#endif
        /*mic供电IO配置：输出1*/
        mic_enable_map = 0
#ifdef TCFG_ADC0_ENABLE
                         + (BIT(0) * TCFG_ADC0_ENABLE)
#endif
#ifdef TCFG_ADC1_ENABLE
                         + (BIT(1) * TCFG_ADC1_ENABLE)
#endif
#ifdef TCFG_ADC2_ENABLE
                         + (BIT(2) * TCFG_ADC2_ENABLE)
#endif
#ifdef TCFG_ADC3_ENABLE
                         + (BIT(3) * TCFG_ADC3_ENABLE)
#endif
#ifdef TCFG_ADC4_ENABLE
                         + (BIT(4) * TCFG_ADC4_ENABLE)
#endif
#ifdef TCFG_ADC5_ENABLE
                         + (BIT(5) * TCFG_ADC5_ENABLE)
#endif
#ifdef TCFG_ADC6_ENABLE
                         + (BIT(6) * TCFG_ADC6_ENABLE)
#endif
#ifdef TCFG_ADC7_ENABLE
                         + (BIT(7) * TCFG_ADC7_ENABLE)
#endif
#ifdef TCFG_LPADC_ENABLE
                         + (BIT(AUDIO_ADC_MAX_NUM - 1) * TCFG_LPADC_ENABLE)
#endif
                         ;
        for (i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
            if ((platform_cfg[i].mic_bias_sel == 0) && (mic_enable_map & BIT(i))) {
                /* u32 gpio = uuid2gpio(platform_cfg[i].power_io); */
                u32 gpio = platform_cfg[i].power_io;
                gpio_set_mode(IO_PORT_SPILT(gpio), PORT_OUTPUT_HIGH);
            }
        }
        break;

    case MIC_PWR_DOWN:
        break;
    }
}

