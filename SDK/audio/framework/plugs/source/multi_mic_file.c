#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".multi_mic_file.data.bss")
#pragma data_seg(".multi_mic_file.data")
#pragma const_seg(".multi_mic_file.text.const")
#pragma code_seg(".multi_mic_file.text")
#endif
#include "source_node.h"
#include "audio_adc.h"
#include "audio_config.h"
#include "multi_mic_file.h"
#include "gpio_config.h"
#include "effects/effects_adj.h"
#include "audio_cvp.h"
#include "asm/audio_common.h"
#include "mic_effect.h"
#include "btstack/avctp_user.h"
#if TCFG_AUDIO_ANC_ENABLE
#include "audio_anc_includes.h"
#endif
#include "audio_multi_mic.h"
#include "adc_file.h"
#include "asm/adc.h"
#include "media/audio_iis.h"

#if defined(TCFG_CVP_DEVELOP_ENABLE) && (CVP_THIRD_ALGO_TYPE & CVP_AURA_ALGO_BITMAP)
#include "au1311_config.h"
#endif

#if TCFG_AAB22_VACC_ENABLE
#include "iic_api.h"
#include "aab22_vacc.h"
#endif

#if TCFG_MULTI_MIC_NODE_ENABLE

#if 1
#define MIC_LOG	printf
#else
#define MIC_LOG(...)
#endif/*log_en*/

extern struct audio_adc_hdl adc_hdl;
extern const u8 const_adc_async_en;
extern const struct adc_platform_cfg adc_platform_cfg_table[AUDIO_ADC_MAX_NUM];

#define MULTI_MIC_ADC_BUF_NUM        	 2	    //mic_adc采样buf个数
#define MULTI_MIC_FIXED_BUF_IRQ_POINTS   256	//固定ADC buffer的中断点数

static u8 multi_mic_pdm_ch_num(u8 plnk_ch_num)
{
#if ((defined PDM_VERSION) && (PDM_VERSION == AUDIO_PDM_V2))
    u8 n = 0;
    for (u8 i = 0; i < 4; i++) {
        if (plnk_ch_num & BIT(i)) {
            n++;
        }
    }
    return n;
#else
    return (plnk_ch_num > 1) ? 2 : plnk_ch_num;
#endif
}

static u8 multi_mic_pdm_enable(struct multi_mic_cfg *cfg)
{
#if MULTI_MIC_NODE_PDM_ENABLE
    return !!(cfg->mic_type_map & MULTI_MIC_PDM);
#else
    return 0;
#endif
}

/* 使能PDM未使能ADC */
static u8 multi_mic_pdm_alone(struct multi_mic_cfg *cfg)
{
    return multi_mic_pdm_enable(cfg) && (cfg->mic_en_map == 0);
}

struct multi_mic_hdl {
    char name[16];
    void *source_node;
    struct stream_node *node;
    enum stream_scene scene;
    struct adc_mic_ch mic_ch;
    struct audio_adc_output_hdl adc_output;
    s16 *adc_buf;
    struct multi_mic_common *adc_f;
    int force_dump;
    int fade_gain[4];
    u32 sample_rate;
    u16 irq_points;
    u8 adc_seq;
    u8 channel_mode;
    u8 start;
    u8 dump_cnt;
    u8 ch_num;
};

struct multi_mic_common {
    u8 read_flag;				//读取配置的标志
    struct multi_mic_hdl *hdl;	//当前ADC节点的句柄
    struct multi_mic_cfg cfg;	//节点的参数信息
    struct adc_platform_cfg platform_cfg[AUDIO_ADC_MAX_NUM];
};

struct multi_mic_global {
    u8 fixed_ch_num;
    s16 *fixed_buf;				//固定的ADCbuffer
    struct multi_mic_cfg cfg;	//MULTI_MIC的参数信息
};

static struct multi_mic_common multi_mic_esco_common;
static struct multi_mic_global multi_mic_global_info;

static void multi_mic_fixed_buf_init(void)
{
    struct multi_mic_cfg *cfg = &multi_mic_esco_common.cfg;
    u8 ch_num = 0;

    memcpy(&multi_mic_global_info.cfg, cfg, sizeof(struct multi_mic_cfg));
    if (cfg->mic_en_map == 0) {
        return;
    }

    for (u8 i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
        if (cfg->mic_en_map & BIT(i)) {
            ch_num++;
        }
    }
    if (multi_mic_pdm_enable(cfg)) {
        ch_num += multi_mic_pdm_ch_num(cfg->pdm_cfg.plnk_ch_num);
    }

    multi_mic_global_info.fixed_ch_num = ch_num;
    multi_mic_global_info.fixed_buf = zalloc(MULTI_MIC_ADC_BUF_NUM * MULTI_MIC_FIXED_BUF_IRQ_POINTS *
                                      (int)sizeof(s16) * ch_num);
}

static void multi_mic_file_fade_in(struct multi_mic_hdl *hdl, void *buf, int len)
{
    if (hdl->fade_gain[0] < FADE_GAIN_MAX) {
        int fade_ms = 100;
        int fade_step = FADE_GAIN_MAX / (fade_ms * hdl->sample_rate / 1000);
        if (adc_hdl.bit_width == ADC_BIT_WIDTH_16) {
            hdl->fade_gain[0]  = jlstream_fade_in(hdl->fade_gain[0], fade_step, buf, len, AUDIO_CH_NUM(hdl->channel_mode));
        } else {
            hdl->fade_gain[0]  = jlstream_fade_in_32bit(hdl->fade_gain[0], fade_step, buf, len, AUDIO_CH_NUM(hdl->channel_mode));
        }
    }
}

u8 multi_mic_get_noanalog_num()
{
    u8 cnt = 0;
    for (int i = 1; i < MULTI_MIC_TYPE_NUM; i++) {
        if (multi_mic_esco_common.cfg.mic_type_map & BIT(i)) {
            cnt++;
        }
    }
    return cnt;
}

u8 multi_mic_get_mic_type_map()
{
    return multi_mic_esco_common.cfg.mic_type_map;
}

void audio_multi_mic_all_adc_file_init(void)
{
    for (int i = 0; i < AUDIO_ADC_MAX_NUM - AUDIO_ADC_LPADC_NUM; i++) {
        //ADC复用全通道使能，默认不add LPADC，若有节点配置LPADC，在节点cfg_init内add
        audio_adc_add_ch(&adc_hdl, i);
    }
}

__AUDIO_INIT_BANK_CODE
void audio_multi_mic_file_init(void)
{
    if (!multi_mic_esco_common.read_flag) {
        multi_mic_esco_common.hdl = NULL;
        char mode_index = 0;
        char cfg_index = 0;
        struct cfg_info info = {0};
        jlstream_read_form_node_info_base(mode_index, "esco_multi_mic", cfg_index, &info);
        jlstream_read_form_cfg_data(&info, &multi_mic_esco_common.cfg);
        memcpy(&multi_mic_esco_common.platform_cfg, adc_platform_cfg_table, sizeof(struct adc_platform_cfg) * AUDIO_ADC_MAX_NUM);

        MIC_LOG("%s len %d, sizeof(cfg) %d\n", __func__, info.size, (int)sizeof(struct multi_mic_cfg));

#if 1//dump出ESCO通话MULTI_MIC节点参数配置
        MIC_LOG("multi_mic_esco_common.cfg.mic_type_map = 0x%x\n", multi_mic_esco_common.cfg.mic_type_map);
        for (u8 i = 0; i < MULTI_MIC_TYPE_NUM; i++) {
            MIC_LOG("multi_mic_esco_common.cfg.mic[%d] enable = %d\n", i, !!(multi_mic_esco_common.cfg.mic_type_map & BIT(i)));
        }

#endif
        if ((multi_mic_esco_common.cfg.mic_type_map & MULTI_MIC_IIS) && (multi_mic_esco_common.cfg.mic_type_map & MULTI_MIC_TDM)) {
            ASSERT(0, "MULTI_MIC does not support enabling TDM and I2S simultaneously");
        }

        multi_mic_esco_common.read_flag = 1;
        u32 mic_ch = multi_mic_esco_common.cfg.mic_en_map;
#ifdef TCFG_AUDIO_ADC_ENABLE_ALL_DIGITAL_CH
        audio_multi_mic_all_adc_file_init();
#else
        for (u8 i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
            if (mic_ch & BIT(i)) {
                audio_adc_add_ch(&adc_hdl, i);
            }
        }
#endif
        multi_mic_fixed_buf_init();
    }
}

void multi_mic_data_align(s16 *in_data, s16 *out_data, int len, u32 mic_ch, u8 max_mic_num)
{
    u8 mic_num = audio_get_mic_num(mic_ch);
    int i, j, tmp_len;
    u8 adc_seq = 0;
    u8 adc_seq_buf[AUDIO_ADC_MAX_NUM];
    for (j = 0; j < max_mic_num; j++) {
        if (mic_ch & BIT(j)) {
            adc_seq_buf[adc_seq] = get_adc_seq(&adc_hdl, BIT(j));
            adc_seq++;
        }
    }
    if (adc_hdl.bit_width != ADC_BIT_WIDTH_16) {
        tmp_len = mic_num * sizeof(int);
        s32 *s32_src = (s32 *)in_data;
        s32 *s32_dst = (s32 *)out_data;
        s32 s32_tmp_dst[AUDIO_ADC_MAX_NUM];
        for (i = 0; i < len / 4; i++) {
            for (j = 0; j < mic_num; j++) {
                s32_tmp_dst[j] = s32_src[max_mic_num * i + adc_seq_buf[j]];
            }
            memcpy(&s32_dst[mic_num * i], s32_tmp_dst, tmp_len);
        }

    } else {
        tmp_len = mic_num * sizeof(short);
        s16 *s16_src = (s16 *)in_data;
        s16 *s16_dst = (s16 *)out_data;
        s16 s16_tmp_dst[AUDIO_ADC_MAX_NUM];
        for (i = 0; i < len / 2; i++) {
            for (j = 0; j < mic_num; j++) {
                s16_tmp_dst[j] = s16_src[max_mic_num * i + adc_seq_buf[j]];
            }
            memcpy(&s16_dst[mic_num * i], s16_tmp_dst, tmp_len);
        }
    }
}

static void multi_mic_output_handler(void *_hdl, s16 *data, int len)
{
    struct multi_mic_hdl *hdl = (struct multi_mic_hdl *)_hdl;
    struct stream_frame *frame;
    /* printf("adc %d %d %d %d\n", data[0], data[1], data[2], len); */

    if (hdl->dump_cnt < 10) {
        hdl->dump_cnt++;
        memset(data, 0, len * hdl->ch_num);
    }
    if (hdl->force_dump) {
        hdl->fade_gain[0] = 0;
        return;
    }

    frame = source_plug_get_output_frame(hdl->source_node, (len * hdl->ch_num));

#if TCFG_AUDIO_CVP_OUTPUT_WAY_IIS_ENABLE && (defined TCFG_IIS_NODE_ENABLE)
    if (!get_audio_aec_rebooting()) {
        audio_cvp_ref_data_align();
    }
#else
    audio_cvp_phase_align();
#endif

    if (frame) {
#ifdef TCFG_AUDIO_ADC_ENABLE_ALL_DIGITAL_CH
        if ((hdl->ch_num != adc_hdl.max_adc_num) && const_adc_async_en) {
#else
        if (0) {
#endif
            multi_mic_data_align(data, (s16 *)frame->data, len, hdl->adc_f->cfg.mic_en_map, adc_hdl.max_adc_num);
        } else {
            memcpy(frame->data, data, (len * hdl->ch_num));
        }
        len *= hdl->ch_num;
        if (audio_common_mic_mute_en_get()) {
            memset((u8 *)frame->data, 0x0, len);
        }

        frame->len          = len;
#if 1
        frame->flags        = FRAME_FLAG_TIMESTAMP_ENABLE | FRAME_FLAG_PERIOD_SAMPLE | FRAME_FLAG_UPDATE_TIMESTAMP;
        frame->timestamp    = adc_hdl.timestamp * TIMESTAMP_US_DENOMINATOR;
#else
        frame->flags        = FRAME_FLAG_SYS_TIMESTAMP_ENABLE;
        frame->timestamp    = adc_hdl.timestamp;
#endif

        multi_mic_file_fade_in(hdl, frame->data, frame->len);
        source_plug_put_output_frame(hdl->source_node, frame);
    }
}

#if MULTI_MIC_PDM_STANDALONE_IRQ
static void multi_mic_pdm_output_handler(void *priv, void *data, u32 len)
{
}
#endif

static void *multi_mic_init_base(void *source_node, struct stream_node *node, void *_hdl)
{
    struct multi_mic_hdl *hdl = (struct multi_mic_hdl *)_hdl;
    hdl->source_node = source_node;
    hdl->node = node;
    node->type |= NODE_TYPE_IRQ;

    return hdl;
}

static void *multi_mic_init(void *source_node, struct stream_node *node)
{
    struct multi_mic_hdl *hdl = zalloc(sizeof(*hdl));
    return multi_mic_init_base(source_node, node, hdl);
}

static void multi_mic_ioc_get_fmt(struct multi_mic_hdl *hdl, struct stream_fmt *fmt)
{
    if (hdl->scene == STREAM_SCENE_ESCO) {
        if (hdl->adc_f != &multi_mic_esco_common) {
            free(hdl->adc_f);
        }
        hdl->adc_f = &multi_mic_esco_common;
    } else if (!hdl->adc_f) {
        hdl->adc_f = zalloc(sizeof(struct multi_mic_common));
    }
    hdl->adc_f->hdl = hdl;

    jlstream_read_node_config(NODE_UUID_MULTI_MIC, hdl->node->subid,
                              (void *)&hdl->adc_f->cfg, sizeof(hdl->adc_f->cfg), hdl->name);

    hdl->ch_num = 0;
    for (int i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
        if (hdl->adc_f->cfg.mic_en_map & BIT(i)) {
            hdl->ch_num++;
        }
    }
    if (multi_mic_pdm_enable(&hdl->adc_f->cfg) &&
        (!MULTI_MIC_PDM_STANDALONE_IRQ || (hdl->adc_f->cfg.mic_en_map == 0))) {
        hdl->ch_num += multi_mic_pdm_ch_num(hdl->adc_f->cfg.pdm_cfg.plnk_ch_num);
    }

    switch (hdl->scene) {
    case STREAM_SCENE_ESCO:
    case STREAM_SCENE_LEA_CALL:
    case STREAM_SCENE_PC_MIC:
        fmt->sample_rate = 16000;
        break;
    default:
        fmt->sample_rate = 44100;
        break;
    }

    if (hdl->ch_num == 4) {
        fmt->channel_mode   = AUDIO_CH_QUAD;
    } else if (hdl->ch_num == 3) {
        fmt->channel_mode   = AUDIO_CH_TRIPLE;
    } else if (hdl->ch_num == 2) {
        fmt->channel_mode   = AUDIO_CH_LR;
    } else {
        fmt->channel_mode   = AUDIO_CH_MIX;
    }

    printf("adc num:%d, channel_mode:0x%x, bit_width:%dbit", hdl->ch_num, fmt->channel_mode, (adc_hdl.bit_width) ? 24 : 16);
    if (adc_hdl.bit_width == ADC_BIT_WIDTH_24) {
        fmt->bit_wide = DATA_BIT_WIDE_24BIT;
    } else {
        fmt->bit_wide = DATA_BIT_WIDE_16BIT;
    }
    fmt->coding_type = AUDIO_CODING_PCM;

    hdl->channel_mode = fmt->channel_mode;
    hdl->sample_rate = fmt->sample_rate;
}

static int multi_mic_ioc_set_fmt(struct multi_mic_hdl *hdl, struct stream_fmt *fmt)
{
    hdl->sample_rate = fmt->sample_rate;
    printf("adc_ioc_set_fmt,Fs = %d fmt->channel_mode 0x%X", hdl->sample_rate, fmt->channel_mode);
    if (hdl->ch_num != AUDIO_CH_NUM(fmt->channel_mode)) {
        printf("adc channel number set error, %d, %d\n", hdl->ch_num, AUDIO_CH_NUM(fmt->channel_mode));
        return -1;
    }
    return 0;
}

int multi_mic_file_cfg_mic_open(struct adc_mic_ch *mic, int ch, struct multi_mic_common *adc_f)
{
    struct mic_open_param mic_param = {0};
    int mic_gain;
    int mic_pre_gain;
    int ch_index;
    u8 mic_en_num = 0;

    u32 i = 0;
    for (i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
        if (ch & BIT(i)) {
            mic_en_num++;
            ch_index = i;
            audio_adc_param_fill(&mic_param, &adc_f->platform_cfg[ch_index]);
            mic_gain                = adc_f->cfg.param[ch_index].mic_gain;
            mic_pre_gain            = adc_f->cfg.param[ch_index].mic_pre_gain;
            printf("ch_index %d mic_gain %d mic_pre_gain %d\n", ch_index, mic_gain, mic_pre_gain);
            if (mic_param.mic_bias_sel == 0) {
                u32 gpio = adc_f->platform_cfg[ch_index].power_io;
                gpio_set_mode(IO_PORT_SPILT(gpio), PORT_OUTPUT_HIGH);
            }

            audio_adc_mic_open(mic, AUDIO_ADC_MIC(ch_index), &adc_hdl, &mic_param);
            audio_adc_mic_set_gain(mic, AUDIO_ADC_MIC(ch_index), mic_gain);
            audio_adc_mic_gain_boost(AUDIO_ADC_MIC(ch_index), mic_pre_gain);
        }
    }
    return mic_en_num;
}

#if TCFG_AAB22_VACC_ENABLE
#define AAB22_IIC_HANDLE        (1)

static const struct iic_master_config aab22_iic_cfg = {
    .role             = IIC_MASTER,
    .scl_io           = IO_PORTC_04,	//IIC SCL引脚根据硬件选择
    .sda_io           = IO_PORTC_05,	//IIC SDA引脚根据硬件选择
    .io_mode          = PORT_INPUT_PULLUP_10K,
    .hdrive           = PORT_DRIVE_STRENGT_2p4mA,
    .master_frequency = 100000,     //软件iic频率不准(hz)
    .io_filter        = 0,
};

static void multi_mic_aab22_start(void)
{
    struct aab22_vacc_config cfg;

    /* SFR(JL_PORTC->CON1, 6, 1, 1); */
    /* gpio_set_mode(IO_PORT_SPILT(IO_PORTC_06), PORT_INPUT_PULLUP_5K); */

    aab22_vacc_default_config(&cfg);
    cfg.iic_hdl         = AAB22_IIC_HANDLE;
    cfg.iic_config      = &aab22_iic_cfg;
    cfg.sa0             = AAB22_SA0_GND;
    cfg.mode            = AAB22_MODE_LOW_NOISE;
    cfg.range           = AAB22_RANGE_4G;
    cfg.tdm_mapping     = AAB22_TDM_MAP_SLOT0_SLOT2;
    cfg.tdm_delayd      = ((ALINK0_WORK_MODE == DSP0_SHORT) ||
                           (ALINK0_WORK_MODE == DSP0_LONG)) ? 1 : 0;
    cfg.tdm_data_valid  = AAB22_TDM_RISING_EDGE;
    cfg.axis_en         = AAB22_AXIS_XZ;
    cfg.self_test_en    = 1;

    if (aab22_vacc_init(&cfg) != AAB22_OK) {
        MIC_LOG("aab22 vacc init fail\n");
    }
}
#endif/*TCFG_AAB22_VACC_ENABLE*/

static int multi_mic_ioc_start(struct multi_mic_hdl *hdl)
{
#if defined(TCFG_CVP_DEVELOP_ENABLE) && (CVP_THIRD_ALGO_TYPE & CVP_AURA_ALGO_BITMAP)
    au1311_init();	// 奥拉vacc寄存器配置
#endif

    struct multi_mic_cfg *cfg = &hdl->adc_f->cfg;
    u8 pdm_en    = multi_mic_pdm_enable(cfg);
    u8 pdm_ch    = pdm_en ? multi_mic_pdm_ch_num(cfg->pdm_cfg.plnk_ch_num) : 0;
    u8 pdm_alone = multi_mic_pdm_alone(cfg);
    u32 adc_sr   = hdl->sample_rate;

    if (!hdl->irq_points) {
        hdl->irq_points = MULTI_MIC_PDM_IRQ_POINTS;
    }

    MIC_LOG("mic_type_map:%d iis_ch_map:%d pdm_ch:%d adc_sr:%d\n", cfg->mic_type_map,
            cfg->iis_ch_map, pdm_ch, adc_sr);

    if (!pdm_en && (cfg->mic_type_map & (MULTI_MIC_IIS | MULTI_MIC_TDM))) {
        struct tdm_iis_param param = {
            .mic_type = cfg->mic_type_map & (MULTI_MIC_IIS | MULTI_MIC_TDM),
            .in_sample_rate = hdl->sample_rate,
            .out_sample_rate = hdl->sample_rate,
            .iis_ch_map = cfg->iis_ch_map,
        };
        param.nch = (param.mic_type == MULTI_MIC_IIS) ? 2 : 1;
        audio_tdm_iis_start(&param);

#if TCFG_AAB22_VACC_ENABLE
        multi_mic_aab22_start();
#endif
    }

    if (hdl->start == 0) {
        hdl->start = 1;
        hdl->dump_cnt = 0;

        /* br50的LPADC需要根据采样率配置模拟部分的时钟分频,需要先设置采样率才能打开MIC */
        audio_adc_mic_set_sample_rate(&hdl->mic_ch, adc_sr);

        u8 mic_en_num = 0;
        if (!pdm_alone) {
            mic_en_num = multi_mic_file_cfg_mic_open(&hdl->mic_ch, cfg->mic_en_map, (void *)hdl->adc_f);
        }
        u8 total_ch_num = mic_en_num + pdm_ch;

        if (!pdm_alone) {
            if (multi_mic_global_info.fixed_buf && (hdl->scene == STREAM_SCENE_ESCO)) {
                hdl->adc_buf = multi_mic_global_info.fixed_buf;
                hdl->irq_points = MULTI_MIC_FIXED_BUF_IRQ_POINTS;
                audio_adc_set_buf_fix(1, &adc_hdl);
            }
            if (!hdl->adc_buf && !adc_hdl.hw_buf) {	//避免没有设置ADC的中断点数，以及数据流stop之后重新start申请buffer
                u8 ps = (adc_hdl.bit_width == ADC_BIT_WIDTH_16) ? 2 : 4;
                u32 adc_dma_buf_size = MULTI_MIC_ADC_BUF_NUM * hdl->irq_points * ps * total_ch_num;
                printf("adc_dma_buf_size:%d,ch_num:%d(analog:%d,pdm:%d),bit_width:%d",
                       adc_dma_buf_size, total_ch_num, mic_en_num, pdm_ch, (ps == 2) ? 16 : 24);
                hdl->adc_buf = zalloc(adc_dma_buf_size);
            }
            audio_adc_mic_set_buffs(&hdl->mic_ch, hdl->adc_buf, hdl->irq_points * 2, MULTI_MIC_ADC_BUF_NUM);
        }

        if (pdm_en) {
#if MULTI_MIC_NODE_PDM_ENABLE
            multi_mic_pdm_isr_t pdm_isr = NULL;
            void *pdm_priv = NULL;
#if MULTI_MIC_PDM_STANDALONE_IRQ
            pdm_isr  = multi_mic_pdm_output_handler;
            pdm_priv = hdl;
#endif
            audio_mic_pwr_ctl(MIC_PWR_ON);
            multi_mic_pdm_init(&cfg->pdm_cfg, adc_sr, adc_hdl.bit_width, hdl->irq_points,
                               pdm_isr, pdm_priv);
#endif
        }

        hdl->adc_output.priv    = hdl;
        hdl->adc_output.handler = multi_mic_output_handler;
#if MULTI_MIC_PDM_STANDALONE_IRQ
        if (!pdm_alone) {
            audio_adc_add_output_handler(&adc_hdl, &hdl->adc_output);
        }
#else
        audio_adc_add_output_handler(&adc_hdl, &hdl->adc_output);
#endif

        if (!pdm_alone) {
            audio_adc_mic_start(&hdl->mic_ch);
        }

#if MULTI_MIC_NODE_PDM_ENABLE
        if (pdm_en) {
            multi_mic_pdm_start();
        }
#endif
    }
    for (int i = 0; i < 4; i++) {
        hdl->fade_gain[i] = 0;
    }
    return 0;
}

static int multi_mic_ioc_stop(struct multi_mic_hdl *hdl)
{
    struct multi_mic_cfg *cfg = &hdl->adc_f->cfg;
    u8 pdm_en   = multi_mic_pdm_enable(cfg);
    u8 pdm_alone = multi_mic_pdm_alone(cfg);

    if (hdl->start) {
        hdl->start = 0;

        audio_adc_del_output_handler(&adc_hdl, &hdl->adc_output);

        if (!pdm_alone) {
            audio_adc_mic_close(&hdl->mic_ch);
            if (hdl->adc_buf != multi_mic_global_info.fixed_buf) {
                hdl->adc_buf = NULL; //在adc 驱动中释放了这个buffer
            }
        }

        for (u32 i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
            if (cfg->mic_en_map & BIT(i)) {
                if (hdl->adc_f->platform_cfg[i].mic_bias_sel == 0) {
                    if (!audio_adc_is_active()) {
                        u32 gpio = hdl->adc_f->platform_cfg[i].power_io;
                        gpio_set_mode(IO_PORT_SPILT(gpio), PORT_OUTPUT_LOW);
                    }
                }
            }
        }
        if (pdm_en) {
#if MULTI_MIC_NODE_PDM_ENABLE
            multi_mic_pdm_close();
#endif
        } else if (cfg->mic_type_map & (MULTI_MIC_IIS | MULTI_MIC_TDM)) {
            audio_tdm_iis_close(cfg->mic_type_map & (MULTI_MIC_IIS | MULTI_MIC_TDM));
        }
    }

#if defined(TCFG_CVP_DEVELOP_ENABLE) && (CVP_THIRD_ALGO_TYPE & CVP_AURA_ALGO_BITMAP)
    au1311_deinit();
#endif

#if TCFG_AAB22_VACC_ENABLE
    aab22_vacc_deinit();
#endif

    return 0;
}

static int multi_mic_ioctl(void *_hdl, int cmd, int arg)
{
    int ret = 0;
    struct multi_mic_hdl *hdl = (struct multi_mic_hdl *)_hdl;

    switch (cmd) {
    case NODE_IOC_GET_FMT:
        multi_mic_ioc_get_fmt(hdl, (struct stream_fmt *)arg);
        break;
    case NODE_IOC_SET_FMT:
        ret = multi_mic_ioc_set_fmt(hdl, (struct stream_fmt *)arg);
        break;
    case NODE_IOC_SET_SCENE:
        hdl->scene = arg;
        if ((hdl->scene == STREAM_SCENE_ESCO) || (hdl->scene == STREAM_SCENE_PC_MIC) || (hdl->scene == STREAM_SCENE_LEA_CALL)) {
            adc_hdl.bit_width = 0;
        } else {
            adc_hdl.bit_width = audio_general_in_dev_bit_width();
        }
        break;
    case NODE_IOC_SET_PRIV_FMT:
        hdl->irq_points = arg;
        break;
    case NODE_IOC_START:
        ret = multi_mic_ioc_start(hdl);
        hdl->adc_seq = get_adc_seq(&adc_hdl, hdl->adc_f->cfg.mic_en_map);
        break;
    case NODE_IOC_SUSPEND:
    case NODE_IOC_STOP:
        multi_mic_ioc_stop(hdl);
        break;
    case NODE_IOC_SET_PARAM:
        break;
    case NODE_IOC_NODE_CONFIG:
        break;
    case NODE_IOC_FORCE_DUMP_PACKET:
        hdl->force_dump = arg;
        break;
    }

    return ret;
}

static void multi_mic_release(void *_hdl)
{
    struct multi_mic_hdl *hdl = (struct multi_mic_hdl *)_hdl;
    if (hdl->adc_f != &multi_mic_esco_common) {
        free(hdl->adc_f);
        hdl->adc_f = NULL;
    }
    free(hdl);
    multi_mic_esco_common.hdl = NULL;
}


REGISTER_SOURCE_NODE_PLUG(multi_mic_file_plug) = {
    .uuid       = NODE_UUID_MULTI_MIC,
    .init       = multi_mic_init,
    .ioctl      = multi_mic_ioctl,
    .release    = multi_mic_release,
};

REGISTER_ONLINE_ADJUST_TARGET(multi_mic) = {
    .uuid = NODE_UUID_MULTI_MIC,
};
#endif

