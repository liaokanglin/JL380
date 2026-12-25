#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".adc_file.data.bss")
#pragma data_seg(".adc_file.data")
#pragma const_seg(".adc_file.text.const")
#pragma code_seg(".adc_file.text")
#endif
#include "source_node.h"
#include "audio_adc.h"
#include "audio_config.h"
#include "adc_file.h"
#include "gpio_config.h"
#include "effects/effects_adj.h"
#include "audio_cvp.h"
#include "asm/audio_common.h"
#include "mic_effect.h"
#include "pc_mic_recoder.h"
#include "btstack/avctp_user.h"
#include "effects/audio_howling_ahs.h"
#if TCFG_AUDIO_ANC_ENABLE
#include "audio_anc.h"
#endif
#if TCFG_AUDIO_DUT_ENABLE
#include "audio_dut_control.h"
#endif

#if defined(TCFG_AUDIO_ANC_ACOUSTIC_DETECTOR_EN) && TCFG_AUDIO_ANC_ACOUSTIC_DETECTOR_EN
#include "icsd_adt_app.h"
#endif

#if TCFG_AUDIO_DUT_ENABLE
#include "audio_dut_control.h"
#endif

#if TCFG_AUDIO_ADC_ENABLE

#define TCFG_ADC_FADE_IN_ENABLE 1

/*
 * ADC 24bit -> 16bit 转换的增益档位（仅 ESCO 通话场景使用）
 * ADC 24bit 数据在 32bit 容器内右对齐，取 16bit 满幅固定右移 8 位(0dB)，
 * 每提升一档少移 1 位，即 +6dB；0 表示不做转换。
 */
#define AUD_ADC_24RS16_DISABLE          0       // 不做转换
#define AUD_ADC_24RS16_GAIN_0dB         8       // 右移 8 位
#define AUD_ADC_24RS16_GAIN_6dB         7       // 右移 7 位
#define AUD_ADC_24RS16_GAIN_12dB        6       // 右移 6 位
#define AUD_ADC_24RS16_GAIN_18dB        5       // 右移 5 位
#define TCFG_ADC_24RS16_GAIN            AUD_ADC_24RS16_DISABLE


#if 1
#define adc_file_log	printf
#else
#define adc_file_log(...)
#endif/*log_en*/

extern struct audio_adc_hdl adc_hdl;
extern const u8 const_adc_async_en;
extern struct adc_platform_cfg adc_platform_cfg_table[AUDIO_ADC_MAX_NUM];
extern void audio_DatacConvert_RS_32to16bit(int *in, short *out, int npoint, int Nbit);

#define ESCO_ADC_BUF_NUM        2	//mic_adc采样buf个数

struct adc_file_common ;
struct adc_file_hdl {
    char name[16];
    void *source_node;
    struct stream_node *node;
    enum stream_scene scene;
    struct adc_mic_ch mic_ch;
    struct audio_adc_output_hdl adc_output;
    s16 *adc_buf;
    struct adc_file_common *adc_f;
    int force_dump;
    int value[4];
    u32 sample_rate;
    u16 irq_points;
    u8 adc_seq;
    u8 channel_mode;
    u8 Qval;
    u8 start;
    u8 dump_cnt;
    u8 ch_num;
    u8 multi_ch_adc_en;
#if TCFG_ADC_24RS16_GAIN
    u8 isr_conv_shift;		//中断内 24bit->16bit 的右移位数，0 表示本次运行不转换
#endif
};

struct adc_file_common {
    u8 read_flag;				//读取配置的标志
    struct adc_file_hdl *hdl;	//当前ADC节点的句柄
    struct adc_file_cfg cfg;	//ADC的参数信息
    struct adc_platform_cfg platform_cfg[AUDIO_ADC_MAX_NUM];
};

struct adc_file_global {
    u8 fixed_ch_num;
    s16 *fixed_buf;				//固定的ADCbuffer
    struct adc_file_cfg cfg;	//ESCO ADC的参数信息
};

static struct adc_file_common esco_adc_f;
static struct adc_file_global esco_adc_file_g;
u8 adc_file_global_open_cnt = 0;
u32 g_adc_active_sample_rate = 0;
u8 g_adc_active_bit_width = 0;
/*
*********************************************************************
*                  Audio ADC Extract Channel
* Description: 从多通道交错的ADC buffer中提取单个通道到连续buffer
* Arguments  : dst		目标buffer（单通道连续排列）
*			   src		源buffer（多通道交错排列）
*			   len		单个通道的数据字节长度
*			   ch_idx	目标通道在交错排列中的位置索引（0-based）
*			   max_ch	交错排列的总通道数
*			   bit_width	位宽（ADC_BIT_WIDTH_16 / ADC_BIT_WIDTH_24）
* Return	 : None.
* Note(s)    : 源buffer排列: ch0_s0, ch1_s0, ..., chN_s0, ch0_s1, ch1_s1, ...
*              目标buffer排列: chX_s0, chX_s1, chX_s2, ...
*********************************************************************
*/
void audio_adc_extract_channel(void *dst, void *src, int len, u8 ch_idx, u8 max_ch, u8 bit_width)
{
    int sample_size = (bit_width == ADC_BIT_WIDTH_16) ? 2 : 4;
    int points = len / sample_size;

    if (bit_width == ADC_BIT_WIDTH_16) {
        s16 *s16_src = (s16 *)src;
        s16 *s16_dst = (s16 *)dst;
        for (int i = 0; i < points; i++) {
            s16_dst[i] = s16_src[max_ch * i + ch_idx];
        }
    } else {
        s32 *s32_src = (s32 *)src;
        s32 *s32_dst = (s32 *)dst;
        for (int i = 0; i < points; i++) {
            s32_dst[i] = s32_src[max_ch * i + ch_idx];
        }
    }
}

/*
*********************************************************************
*                  audio_mic_data_align
* Description: 将使用的mic数据按照序号顺序，相邻的排在一起
* Arguments  : in_data      输入数据起始地址
*              out_data     输出数据起始地址
*			   len      	1个mic通道的数据大小，byte
*			   mic_ch		使用的mic通道
*              max_mic_num  打开的mic通道数
* Return	 : null
* Note(s)    : 输入输出地址可以一样
*********************************************************************
*/
void audio_mic_data_align(s16 *in_data, s16 *out_data, int len, u32 mic_ch, u8 max_mic_num)
{
    u8 mic_num = audio_get_mic_num(mic_ch);//使用的mic个数
    u8 adc_seq_buf[AUDIO_ADC_MAX_NUM];
    u8 adc_seq = 0;
    int sample_size = (adc_hdl.bit_width == ADC_BIT_WIDTH_16) ? 2 : 4;
    int points = len / sample_size;
    int stride = max_mic_num * sample_size;

    /*获取使用的mic通道在交错buffer中的位置*/
    for (int j = 0; j < max_mic_num; j++) {
        if (mic_ch & BIT(j)) {
            adc_seq_buf[adc_seq++] = get_adc_seq(&adc_hdl, BIT(j)); //查询模拟mic对应的ADC通道
        }
    }

    /*将使用的mic数据按照序号顺序，相邻的排在一起*/
    u8 *src8 = (u8 *)in_data;
    u8 *dst8 = (u8 *)out_data;
    for (int i = 0; i < points; i++) {
        u8 *row = src8 + i * stride;
        for (int j = 0; j < mic_num; j++) {
            memcpy(dst8 + (mic_num * i + j) * sample_size,
                   row + adc_seq_buf[j] * sample_size, sample_size);
        }
    }
}

/*判断adc 节点是否再跑*/
u8 adc_file_is_runing(void)
{
    return adc_file_global_open_cnt;
}

#if TCFG_MULTI_CH_ADC_NODE_ENABLE
#if TCFG_ADC_FADE_IN_ENABLE
__NODE_CACHE_CODE(adc)
static void audio_multi_ch_adc_fade_in(struct adc_file_hdl *hdl, void *buf, int len, u8 ch_idx)
{
    audio_adc_fade_in_run(&hdl->value[ch_idx], buf, len, AUDIO_CH_NUM(hdl->channel_mode), hdl->sample_rate, adc_hdl.bit_width);
}
#endif /* TCFG_ADC_FADE_IN_ENABLE */

/**
 * @brief       MIC 的中断回调函数
 *
 * @param _hdl  MIC 节点的操作句柄
 * @param data  MIC 中断采集到的数据地址
 * @param len   MIC 单个通道中断采集到的数据字节长度
 */
__NODE_CACHE_CODE(adc)
static void adc_mic_ch_output_handler(void *_hdl, s16 *data, int len, u8 ch_idx)
{
    struct adc_file_hdl *hdl = (struct adc_file_hdl *)_hdl;
    struct stream_frame *frame;
    frame = source_plug_get_output_frame_by_id(hdl->source_node, ch_idx, len);
    if (!frame) {
        return;
    }

    u8 data_ch_idx = get_adc_seq(&adc_hdl, BIT(ch_idx)); //查询模拟mic对应的ADC通道
    if (hdl->force_dump) {
        hdl->value[ch_idx] = 0;
        return;
    }
    audio_adc_extract_channel(frame->data, data, len, data_ch_idx, adc_hdl.max_adc_num, adc_hdl.bit_width);
    if (audio_common_mic_mute_en_get()) {	//mute ADC
        memset((u8 *)frame->data, 0x0, len);
    }
    frame->len          = len;
    frame->flags        = FRAME_FLAG_TIMESTAMP_ENABLE | FRAME_FLAG_PERIOD_SAMPLE | FRAME_FLAG_UPDATE_TIMESTAMP;
    frame->timestamp    = adc_hdl.timestamp * TIMESTAMP_US_DENOMINATOR;
#if TCFG_ADC_FADE_IN_ENABLE
    audio_multi_ch_adc_fade_in(hdl, frame->data, frame->len, ch_idx);
#endif /* TCFG_ADC_FADE_IN_ENABLE */
#if TCFG_ADC_24RS16_GAIN
    /* 通话场景 24bit -> 16bit 就地转换(转换与否在 START 时锁定到 isr_conv_shift)，
     * 必须放在淡入之后，淡入按 ADC 原始位宽处理 */
    if (hdl->isr_conv_shift) {
        audio_DatacConvert_RS_32to16bit((s32 *)frame->data, (s16 *)frame->data,
                                        len >> 2, hdl->isr_conv_shift);
        len >>= 1;
        frame->len      = len;
        frame->bit_wide = DATA_BIT_WIDE_16BIT;
    }
#endif /* TCFG_ADC_24RS16_GAIN */
    source_plug_put_output_frame_by_id(hdl->source_node, ch_idx, frame);
}

static void adc_ch0_handle(void *priv, void *addr, int len)	//中断回调
{
    adc_mic_ch_output_handler(priv, addr, len, 0);
}
static  void adc_ch1_handle(void *priv, void *addr, int len)	//中断回调
{
    adc_mic_ch_output_handler(priv, addr, len, 1);
}
static  void adc_ch2_handle(void *priv, void *addr, int len)	//中断回调
{
    adc_mic_ch_output_handler(priv, addr, len, 2);
}
static void adc_ch3_handle(void *priv, void *addr, int len)	//中断回调
{
    adc_mic_ch_output_handler(priv, addr, len, 3);
}
static int adc_chx_handle[4] = {(int)adc_ch0_handle, (int)adc_ch1_handle, (int)adc_ch2_handle, (int)adc_ch3_handle};


__NODE_CACHE_CODE(adc)
static void multi_ch_adc_mic_output_handler(void *_hdl, s16 *data, int len)
{
    void (*handler)(void *, void *, int);
    struct adc_file_hdl *hdl = (struct adc_file_hdl *)_hdl;
    if (!hdl) {
        return;
    }
    if (hdl->dump_cnt < 10) {
        hdl->dump_cnt++;
        return;
    }
    for (int i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
        if (hdl->adc_f->cfg.mic_en_map & BIT(i)) {
            handler = (void (*)(void *, void *, int))adc_chx_handle[i];
            handler(_hdl, data, len);
        }
    }
}
#endif



/*根据mic通道值获取使用的第几个mic*/
u8 audio_get_mic_index(u8 mic_ch)
{
    u8 i = 0;
    for (i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
        if (mic_ch & 0x1) {
            return i;
        }
        mic_ch >>= 1;
    }
    return 0;
}

/*根据mic通道值获取使用了多少个mic*/
u8 audio_get_mic_num(u32 mic_ch)
{
#if TCFG_AUDIO_ADC_ENABLE
    u8 mic_num = 0;
    for (int i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
        if (mic_ch & BIT(i)) {
            mic_num++;
        }
    }
    return mic_num;
#else
    return 0;
#endif
}

u8 audio_max_adc_ch_num_get()
{
#if TCFG_AUDIO_ANC_ACOUSTIC_DETECTOR_EN
    return adc_hdl.max_adc_num;
#else
    return 0;
#endif/*TCFG_AUDIO_ANC_ACOUSTIC_DETECTOR_EN*/
}

u32 audio_adc_calc_buf_size(u8 buf_num, u16 irq_points, u8 max_adc_num)
{
    u8 ps = (adc_hdl.bit_width == ADC_BIT_WIDTH_16) ? 2 : 4;
    return (u32)buf_num * irq_points * ps * max_adc_num;
}

void audio_adc_frame_fill_meta(struct stream_frame *frame, int len)
{
    frame->len       = len;
    frame->flags     = FRAME_FLAG_TIMESTAMP_ENABLE | FRAME_FLAG_PERIOD_SAMPLE | FRAME_FLAG_UPDATE_TIMESTAMP;
    frame->timestamp = adc_hdl.timestamp * TIMESTAMP_US_DENOMINATOR;
}

void audio_adc_register_channels(u32 en_map, u8 max_num)
{
    for (int i = 0; i < max_num; i++) {
        if (en_map & BIT(i)) {
            audio_adc_add_ch(&adc_hdl, i);
        }
    }
}

/*
 * 按板级配置注册ADC通道，封装 TCFG_AUDIO_ADC_ENABLE_ALL_DIGITAL_CH 条件编译。
 * 硬件层(lib/media)等非应用层代码通过本接口调用，避免直接依赖板级宏。
 */
void audio_adc_register_channels_by_config(u32 mic_en_map)
{
#ifdef TCFG_AUDIO_ADC_ENABLE_ALL_DIGITAL_CH
    audio_all_adc_file_init();
#else
    audio_adc_register_channels(mic_en_map, AUDIO_ADC_MAX_NUM);
#endif
}

__NODE_CACHE_CODE(adc)
int audio_adc_fade_in_run(int *gain_acc, void *data, int len, int ch_num, u32 sample_rate, u8 bit_width)
{
    if (*gain_acc >= FADE_GAIN_MAX) {
        return 1;
    }
    int fade_ms = 100;
    int fade_step = FADE_GAIN_MAX / (fade_ms * sample_rate / 1000);
    fade_step = (fade_step <= 0) ? 1 : fade_step;
    if (bit_width == ADC_BIT_WIDTH_16) {
        *gain_acc = jlstream_fade_in(*gain_acc, fade_step, (s16 *)data, len, ch_num);
    } else {
        *gain_acc = jlstream_fade_in_32bit(*gain_acc, fade_step, (s32 *)data, len, ch_num);
    }
    return (*gain_acc >= FADE_GAIN_MAX) ? 1 : 0;
}

struct adc_file_cfg *audio_adc_file_get_cfg(void)
{
    return &esco_adc_f.cfg;
}

struct adc_platform_cfg *audio_adc_platform_get_cfg(void)
{
    return &esco_adc_f.platform_cfg[0];
}

u8 audio_adc_file_get_esco_mic_num(void)
{
#if TCFG_AUDIO_ADC_ENABLE
    u8 mic_en = 0;
    for (int i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
        if (esco_adc_f.cfg.mic_en_map & BIT(i)) {
            mic_en++;
        }
    }
    return mic_en;
#else
    return 0;
#endif
}

u8 audio_adc_file_get_mic_en_map(void)
{
#if TCFG_AUDIO_ADC_ENABLE
    return esco_adc_f.cfg.mic_en_map;
#else
    return 0;
#endif
}

void audio_adc_file_set_mic_en_map(u8 mic_en_map)
{
    esco_adc_f.cfg.mic_en_map = mic_en_map;
}


__AUDIO_ADC_BANK_CODE
void audio_adc_file_global_cfg_init(void)
{
    memcpy(&esco_adc_file_g.cfg, &esco_adc_f.cfg, sizeof(struct adc_file_cfg));
#if TCFG_AUDIO_ANC_ENABLE &&  (defined CONFIG_CPU_BR28)
    if (!esco_adc_file_g.fixed_buf) {
        //JL701 ANC开启ADC必须固定buffer /中断点数
        if (esco_adc_file_g.cfg.mic_en_map & AUDIO_ADC_MIC_0) {
            esco_adc_file_g.fixed_ch_num++;
        }
        if (esco_adc_file_g.cfg.mic_en_map & AUDIO_ADC_MIC_1) {
            esco_adc_file_g.fixed_ch_num++;
        }
        if (esco_adc_file_g.cfg.mic_en_map & AUDIO_ADC_MIC_2) {
            esco_adc_file_g.fixed_ch_num++;
        }
        if (esco_adc_file_g.cfg.mic_en_map & AUDIO_ADC_MIC_3) {
            esco_adc_file_g.fixed_ch_num++;
        }
        if (!adc_hdl.hw_buf) {
            u8 adc_num = adc_hdl.max_adc_num;
#if defined(TCFG_AUDIO_ANC_ACOUSTIC_DETECTOR_EN) && TCFG_AUDIO_ANC_ACOUSTIC_DETECTOR_EN
            adc_num = AUDIO_ADC_MAX_NUM; //按照最大通道数申请
#endif /*TCFG_AUDIO_ANC_ACOUSTIC_DETECTOR_EN*/
            esco_adc_file_g.fixed_buf = malloc(audio_adc_calc_buf_size(ESCO_ADC_BUF_NUM, 256, adc_num));
        }
    }
#endif/*TCFG_AUDIO_ANC_ENABLE && CONFIG_CPU_BR28*/
}

void audio_adc_fixed_digital_set_buffs(void)
{
    audio_adc_mic_set_buffs(NULL, esco_adc_file_g.fixed_buf, 256 * 2, ESCO_ADC_BUF_NUM);
    audio_adc_set_buf_fix(1, &adc_hdl);
}

void audio_all_adc_file_init(void)
{
#if 0
    int subid = 0;
    char node_name[16];
    struct adc_file_cfg adc_cfg;
    for (subid = 0; subid < 0xff; subid++) { //遍历所有adc节点来获取累计开了多少路mic
        if (jlstream_read_node_data_new(NODE_UUID_ADC, subid, &adc_cfg, node_name)) {
            adc_file_log("read adc cfg :%d,%x,%s,%x\n", __LINE__, subid, node_name, adc_cfg.mic_en_map);
            for (int i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
                if (adc_cfg.mic_en_map & BIT(i)) {
                    audio_adc_add_ch(&adc_hdl, i);
                }
            }
        }
    }
#else
#ifndef AUDIO_ADC_LPADC_NUM
#define AUDIO_ADC_LPADC_NUM 0
#endif
    for (int i = 0; i < AUDIO_ADC_MAX_NUM - AUDIO_ADC_LPADC_NUM; i++) {
        //ADC复用全通道使能，默认不add LPADC，若有节点配置LPADC，在节点cfg_init内add
        audio_adc_add_ch(&adc_hdl, i);
    }
#endif
}

/*
   修改通话ADC节点 对应通道的硬件配置
	param: mic_num  MIC通道
           cfg      目标硬件配置
*/
void audio_adc_platform_cfg_change(u8 mic_num, const struct adc_platform_cfg *cfg)
{
    if (!cfg || mic_num >= AUDIO_ADC_MAX_NUM) {
        adc_file_log("%s: invalid cfg=%p or mic_num=%d (max=%d)\n", __func__, cfg, mic_num, AUDIO_ADC_MAX_NUM);
        return;
    }
    int cfg_len = sizeof(struct adc_platform_cfg);
    if (!esco_adc_f.read_flag) {
        audio_adc_file_init();
    }
    printf("%s, mic_num = %d, before\n", __func__, mic_num);
    put_buf(((u8 *)&esco_adc_f.platform_cfg) + (mic_num * cfg_len), cfg_len);
    memcpy(((u8 *)&esco_adc_f.platform_cfg) + (mic_num * cfg_len), cfg, cfg_len);
    printf("%s, after\n", __func__);
    put_buf((u8 *)(&esco_adc_f.platform_cfg) + (mic_num * cfg_len), cfg_len);
}

__AUDIO_INIT_BANK_CODE
void audio_adc_file_init(void)  //通话的ADC节点配置
{
    if (!esco_adc_f.read_flag) {
        esco_adc_f.hdl = NULL;
        /*
         *解析配置文件内效果配置
         * */
        int len = sizeof(esco_adc_f.cfg);
        char mode_index = 0;
        char cfg_index = 0;//目标配置项序号
        struct cfg_info info = {0};
        if (!jlstream_read_form_node_info_base(mode_index, "esco_adc", cfg_index, &info)) {
            jlstream_read_form_cfg_data(&info, &esco_adc_f.cfg);
        } else {
            len = 0;
        }

        if (len != sizeof(struct adc_file_cfg)) {
            printf("esco_adc_file read cfg data err !!!\n");
            /* while (1); */
        }
        memcpy(&esco_adc_f.platform_cfg, adc_platform_cfg_table, sizeof(struct adc_platform_cfg) * AUDIO_ADC_MAX_NUM);

        adc_file_log("%s len %d, sizeof(cfg) %d\n", __func__,  len, (int)sizeof(struct adc_file_cfg));

#if 0//dump出ESCO通话ADC节点参数配置
        adc_file_log("esco_adc_f.cfg.mic_en_map = 0x%x\n", esco_adc_f.cfg.mic_en_map);
        for (u8 i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
            adc_file_log("esco_adc_f.cfg.mic[%d] enable = %d\n", i, !!(esco_adc_f.cfg.mic_en_map & BIT(i)));
            adc_file_log("esco_adc_f.cfg.param[%d].mic_gain      = %d\n", i, esco_adc_f.cfg.param[i].mic_gain);
            adc_file_log("esco_adc_f.cfg.param[%d].mic_pre_gain  = %d\n", i, esco_adc_f.cfg.param[i].mic_pre_gain);
        }
#endif
        esco_adc_f.read_flag = 1;
        audio_adc_register_channels_by_config(esco_adc_f.cfg.mic_en_map);
    }

#if 0//TCFG_MC_BIAS_AUTO_ADJUST
    extern u8 mic_bias_rsel_use_save[AUDIO_ADC_MAX_NUM];
    extern u8 save_mic_bias_rsel[AUDIO_ADC_MAX_NUM];
    for (u8 i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
        if (mic_bias_rsel_use_save[i]) {
            esco_adc_f.platform_cfg[i].mic_bias_rsel = save_mic_bias_rsel[i];
        }
    }
#endif
    /* audio_all_adc_file_init(); */
    audio_adc_file_global_cfg_init();
}

__AUDIO_ADC_BANK_CODE
void audio_adc_cfg_init(struct adc_file_common *adc_f)  //通话外其他ADC节点读配置
{
    if (!adc_f->read_flag) {
        /* adc_f->hdl = NULL; */
        /*
         *解析配置文件内效果配置
         * */
        int len = sizeof(adc_f->cfg);
        char mode_index = 0;
        char cfg_index = 0;//目标配置项序号
        struct cfg_info info = {0};
        if (!jlstream_read_form_node_info_base(mode_index, adc_f->hdl->name, cfg_index, &info)) {
            jlstream_read_form_cfg_data(&info, &adc_f->cfg);
        } else {
            len = 0;
        }
        if (len != sizeof(struct adc_file_cfg)) {
            printf("adc_file read cfg data err !!!\n");
        }
        memcpy(&adc_f->platform_cfg, adc_platform_cfg_table, sizeof(struct adc_platform_cfg) * AUDIO_ADC_MAX_NUM);
        adc_file_log(" %s len %d, sizeof(cfg) %d\n", __func__,  len, (int)sizeof(struct adc_file_cfg));
#if 0
        adc_file_log(" adc_f->cfg.mic_en_map = %x\n", adc_f->cfg.mic_en_map);
        for (i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
            adc_file_log(" adc_f->cfg.param[%d].mic_gain      = %d\n", i, adc_f->cfg.param[i].mic_gain);
            adc_file_log(" adc_f->cfg.param[%d].mic_pre_gain  = %d\n", i, adc_f->cfg.param[i].mic_pre_gain);
        }
#endif

        adc_f->hdl->ch_num = audio_get_mic_num(adc_f->cfg.mic_en_map);
        adc_f->read_flag = 1;
        audio_adc_register_channels(adc_f->cfg.mic_en_map, AUDIO_ADC_MAX_NUM);
    }
#if 0//TCFG_MC_BIAS_AUTO_ADJUST
    extern u8 mic_bias_rsel_use_save[AUDIO_ADC_MAX_NUM];
    extern u8 save_mic_bias_rsel[AUDIO_ADC_MAX_NUM];
    int i = 0;
    for (i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
        if (mic_bias_rsel_use_save[i]) {
            adc_f->platform_cfg[i].mic_bias_rsel = save_mic_bias_rsel[i];
        }
    }
#endif
}

void audio_adc_file_set_gain(u8 mic_index, u8 mic_gain)
{
    if (mic_index > AUDIO_ADC_MAX_NUM) {
        adc_file_log("mic_index[%d] err !!!", mic_index);
    }
    esco_adc_f.cfg.param[mic_index].mic_gain = mic_gain;
    if (esco_adc_f.hdl) {
        audio_adc_mic_set_gain(&esco_adc_f.hdl->mic_ch, BIT(mic_index), mic_gain);
    }
}

u8 audio_adc_file_get_gain(u8 mic_index)
{
    audio_adc_file_init();	//如果获取的时候没有初始化，则跑初始化流程

    return esco_adc_f.cfg.param[mic_index].mic_gain;
}

u8 audio_adc_file_get_mic_mode(u8 mic_index)
{
    audio_adc_file_init();	//如果获取的时候没有初始化，则跑初始化流程
    return esco_adc_f.platform_cfg[mic_index].mic_mode;
}

#if TCFG_ADC_FADE_IN_ENABLE
__NODE_CACHE_CODE(adc)
static void adc_file_fade_in(struct adc_file_hdl *hdl, void *buf, int len)
{
    audio_adc_fade_in_run(&hdl->value[0], buf, len, AUDIO_CH_NUM(hdl->channel_mode), hdl->sample_rate, adc_hdl.bit_width);
}
#endif /* TCFG_ADC_FADE_IN_ENABLE */



/**
 * @brief       MIC 的中断回调函数
*
* @param _hdl  MIC 节点的操作句柄
* @param data  MIC 中断采集到的数据地址
* @param len   MIC 单个通道中断采集到的数据字节长度
*/

__NODE_CACHE_CODE(adc)
static void adc_mic_output_handler(void *_hdl, s16 *data, int len)
{
    struct adc_file_hdl *hdl = (struct adc_file_hdl *)_hdl;
    struct stream_frame *frame;
    /* printf(">> %d %d\n", data[0], data[1]); */

    if (hdl->dump_cnt < 10) {
        hdl->dump_cnt++;
        return;
    }
    if (hdl->force_dump) {
        hdl->value[0] = 0;
        return;
    }

    frame = source_plug_get_output_frame(hdl->source_node, (len * hdl->ch_num));

    //cvp读dac 参考数据
#if TCFG_AEC_NODE_ENABLE
    aec_node_read_ref_data();
#endif


#if TCFG_AUDIO_CVP_OUTPUT_WAY_IIS_ENABLE && (defined TCFG_IIS_NODE_ENABLE)
    /*对齐iis外部参考数据延时*/
    if (!get_audio_aec_rebooting()) {
        audio_cvp_ref_data_align();
    }
#endif

#if TCFG_AUDIO_DUT_ENABLE
    //打开产测功能，只有算法模式，才会读dac参考数据，避免 data full
    if (cvp_dut_mode_get() == CVP_DUT_MODE_ALGORITHM) {
        audio_cvp_phase_align();
    }
#else
    audio_cvp_phase_align();
#endif

#if (defined(TCFG_HOWLING_AHS_NODE_ENABLE) && TCFG_HOWLING_AHS_NODE_ENABLE)
    if (const_audio_howling_ahs_version == AHS_NN_V1) {
        if (hdl->scene == STREAM_SCENE_MIC_EFFECT || hdl->scene == STREAM_SCENE_LOUDSPEAKER_MIC) {
            if (audio_ahs_status()) {
                howling_ahs_read_ref_data();
            }
        }
    }
#endif

    if (frame) {
#ifdef TCFG_AUDIO_ADC_ENABLE_ALL_DIGITAL_CH
        //ADC DIGITAL 按最大通道数开启时使用
        if (hdl->ch_num != adc_hdl.max_adc_num && const_adc_async_en) {
#else
        if (0) {
#endif
            audio_mic_data_align(data, (s16 *)frame->data, len, hdl->adc_f->cfg.mic_en_map, adc_hdl.max_adc_num);
        } else {
            memcpy(frame->data, data, (len * hdl->ch_num));
        }
        len *= hdl->ch_num;
        if (audio_common_mic_mute_en_get()) {	//mute ADC
            memset((u8 *)frame->data, 0x0, len);
        }

        audio_adc_frame_fill_meta(frame, len);



#if TCFG_ADC_FADE_IN_ENABLE
        adc_file_fade_in(hdl, frame->data, frame->len);//淡入处理
#endif /* TCFG_ADC_FADE_IN_ENABLE */

#if TCFG_ADC_24RS16_GAIN
        /* 通话场景 24bit -> 16bit 就地转换(转换与否在 START 时锁定到 isr_conv_shift)，
         * 源指针每次 +4byte、目的指针 +2byte，写位置永远落后于待读数据，原地安全；
         * 必须放在淡入之后，淡入按 ADC 原始位宽处理 */
        if (hdl->isr_conv_shift) {
            audio_DatacConvert_RS_32to16bit((s32 *)frame->data, (s16 *)frame->data,
                                            len >> 2, hdl->isr_conv_shift);
            len >>= 1;
            frame->len      = len;
            frame->bit_wide = DATA_BIT_WIDE_16BIT;
        }
#endif /* TCFG_ADC_24RS16_GAIN */
        source_plug_put_output_frame(hdl->source_node, frame);
    }
}

static void *adc_init_base(void *source_node, struct stream_node *node, void *_hdl)
{
    struct adc_file_hdl *hdl = (struct adc_file_hdl *)_hdl;
    hdl->source_node = source_node;
    hdl->node = node;
    node->type |= NODE_TYPE_FLOW_CTRL;


#if ((defined TCFG_CALL_KWS_SWITCH_ENABLE) && TCFG_CALL_KWS_SWITCH_ENABLE)
    extern void smart_voice_mcu_mic_suspend();
    smart_voice_mcu_mic_suspend();
#endif

    return hdl;
}
static void *adc_init(void *source_node, struct stream_node *node)
{
    struct adc_file_hdl *hdl = zalloc(sizeof(*hdl));
    return adc_init_base(source_node, node, hdl);
}

#if TCFG_MULTI_CH_ADC_NODE_ENABLE
static void *multi_ch_adc_init(void *source_node, struct stream_node *node)
{
    struct adc_file_hdl *hdl = zalloc(sizeof(*hdl));
    hdl->multi_ch_adc_en = 1;
    return adc_init_base(source_node, node, hdl);
}
#endif


__AUDIO_ADC_BANK_CODE
static void adc_ioc_get_fmt(struct adc_file_hdl *hdl, struct stream_fmt *fmt)
{
    u16 uuid = 0;
    u32 mic_eff_sr;

    /*
     *获取配置文件内的参数,及名字
     * */
    if (hdl->scene == STREAM_SCENE_ESCO) {
        if (hdl->adc_f && (hdl->adc_f != &esco_adc_f)) {
            free(hdl->adc_f);
        }
        hdl->adc_f = &esco_adc_f;
    } else if (!hdl->adc_f) {
        hdl->adc_f = zalloc(sizeof(struct adc_file_common));
    }
    hdl->adc_f->hdl = hdl;
#if TCFG_MULTI_CH_ADC_NODE_ENABLE
    if (hdl->multi_ch_adc_en) { //多通道dac每个通道都是单声道
        uuid = NODE_UUID_MULTI_CH_ADC;
    } else
#endif
    {
        uuid = NODE_UUID_ADC;
    }
    if (!jlstream_read_node_data_new(uuid, hdl->node->subid, (void *) & (hdl->adc_f->cfg), hdl->name)) {
        printf("%s, read node data err\n", __FUNCTION__);
        ASSERT(0);
    }

#if TCFG_AUDIO_DUT_ENABLE
    //产测bypass 模式，MIC的使能位从产测命令读取
    if (cvp_dut_mode_get() == CVP_DUT_MODE_BYPASS) {
        hdl->adc_f->cfg.mic_en_map = cvp_dut_mic_ch_get();
    }
#endif
    if (hdl->scene != STREAM_SCENE_ESCO) {
        audio_adc_cfg_init(hdl->adc_f);
    } else { //初始化通话通道数
        hdl->ch_num = 0;
        for (int i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
            if (hdl->adc_f->cfg.mic_en_map & BIT(i)) {
                hdl->ch_num++;
            }
        }
    }

    if (config_audio_cfg_online_enable) {
        if (jlstream_read_effects_online_param(uuid, hdl->name, &hdl->adc_f->cfg, sizeof(hdl->adc_f->cfg))) {
            adc_file_log("get adc online param\n");
        }
    }

    switch (hdl->scene) {
    case STREAM_SCENE_ESCO:
    case STREAM_SCENE_LEA_CALL:
#if SUPPORT_CHAGE_AUDIO_CLK
        fmt->sample_rate    = audio_adc_sample_rate_mapping(16000);
#else
        fmt->sample_rate    = 16000;
#endif
        break;
    case STREAM_SCENE_HEARING_AID:
#ifdef TCFG_AUDIO_HEARING_AID_SAMPLE_RATE
        fmt->sample_rate = TCFG_AUDIO_HEARING_AID_SAMPLE_RATE;
#else
        fmt->sample_rate = 44100;
#endif
        break;
#ifdef CONFIG_WIRELESS_MIC_CASE_ENABLE
    case STREAM_SCENE_WIRELESS_MIC:
#if (defined(TCFG_AUDIO_ADC_SAMPLE_RATE) && TCFG_AUDIO_ADC_SAMPLE_RATE)
        fmt->sample_rate    = TCFG_AUDIO_ADC_SAMPLE_RATE;
#else
        fmt->sample_rate    = LE_AUDIO_CODEC_SAMPLERATE;
#endif
        break;
#endif/*WIRELESS_MIC_PRODUCT_MODE*/
    case STREAM_SCENE_LOUDSPEAKER_MIC:
    case STREAM_SCENE_MIC_EFFECT:
        mic_eff_sr = 44100;
#if (defined(TCFG_HOWLING_AHS_NODE_ENABLE) && TCFG_HOWLING_AHS_NODE_ENABLE)
        mic_eff_sr = 16000;
#endif
#if (defined(MIC_EFFECT_SAMPLE_RATE) && MIC_EFFECT_SAMPLE_RATE)
        mic_eff_sr = MIC_EFFECT_SAMPLE_RATE;
#endif
#if SUPPORT_CHAGE_AUDIO_CLK
        fmt->sample_rate    = audio_adc_sample_rate_mapping(mic_eff_sr);
#else
        fmt->sample_rate    = mic_eff_sr;
#endif
        break;
    case STREAM_SCENE_PC_MIC:
        u16 node_uuid = get_cvp_node_uuid();
        fmt->sample_rate = node_uuid ? 16000 : MIC_AUDIO_RATE;
        break;
#if (defined(TCFG_AUDIO_FLOW_PRESET_DSP_AI_VRM) && TCFG_AUDIO_FLOW_PRESET_DSP_AI_VRM)
    case STREAM_SCENE_MIC:
        fmt->sample_rate    = 44100;
        break;
#endif
    default:
#if (defined(TCFG_AUDIO_ADC_SAMPLE_RATE) && TCFG_AUDIO_ADC_SAMPLE_RATE)
        fmt->sample_rate    = TCFG_AUDIO_ADC_SAMPLE_RATE;
#elif SUPPORT_CHAGE_AUDIO_CLK
        fmt->sample_rate    = audio_adc_sample_rate_mapping(44100);
#else
        fmt->sample_rate    = 44100;
#endif
        break;
    }
    switch (hdl->ch_num) {
#if AUDIO_ADC_MAX_NUM > 1
    case 2:
        fmt->channel_mode = AUDIO_CH_LR;
        break;
#endif
#if AUDIO_ADC_MAX_NUM > 2
    case 3:
        fmt->channel_mode = AUDIO_CH_TRIPLE;
        break;
#endif
#if AUDIO_ADC_MAX_NUM > 3
    case 4:
        fmt->channel_mode = AUDIO_CH_QUAD;
        break;
#endif
    default:
        fmt->channel_mode = AUDIO_CH_MIX;
        break;
    }

#if TCFG_MULTI_CH_ADC_NODE_ENABLE
    if (hdl->multi_ch_adc_en) { //多通道dac每个通道都是单声道
        hdl->ch_num = 1;
        fmt->channel_mode   = AUDIO_CH_MIX;
    }
#endif
    adc_hdl.bit_width = adc_file_sync_bit_width(adc_hdl.bit_width, hdl->name);
    printf("adc num:%d, channel_mode:0x%x, bit_width:%dbit", hdl->ch_num, fmt->channel_mode, (adc_hdl.bit_width) ? 24 : 16);

#if TCFG_ADC_24RS16_GAIN
    if (hdl->scene == STREAM_SCENE_ESCO) {
        /* 通话场景：中断内会把 24bit 转成 16bit 再送下游，这里声明 16bit */
        fmt->bit_wide = DATA_BIT_WIDE_16BIT;
    } else
#endif
    {
        fmt->bit_wide = (adc_hdl.bit_width == ADC_BIT_WIDTH_24) ? DATA_BIT_WIDE_24BIT : DATA_BIT_WIDE_16BIT;
    }
    fmt->coding_type = AUDIO_CODING_PCM;

    hdl->channel_mode = fmt->channel_mode;
    hdl->sample_rate = fmt->sample_rate;

    /* 已有adc通道工作中，采样率跟第一个通道保持一致 */
    adc_file_sync_sample_rate(&fmt->sample_rate, hdl->name);
    hdl->sample_rate = fmt->sample_rate;

}

static int adc_ioc_set_fmt(struct adc_file_hdl *hdl, struct stream_fmt *fmt)
{
    /* 已有adc通道工作中，采样率跟第一个通道保持一致 */
    adc_file_sync_sample_rate(&fmt->sample_rate, hdl->name);
    hdl->sample_rate = fmt->sample_rate;
    printf("adc_ioc_set_fmt,Fs = %d", hdl->sample_rate);
    if (hdl->ch_num != AUDIO_CH_NUM(fmt->channel_mode)) {
        //节点配置的声道类型与协商输出的声道类型不一致。
        printf("adc channel number set error, %d, %d\n", hdl->ch_num, AUDIO_CH_NUM(fmt->channel_mode));
        return -1;
    }

    return 0;
}

static int adc_file_mic_open_common(struct adc_mic_ch *mic, int ch, struct adc_file_common *adc_f)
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
            mic_gain     = adc_f->cfg.param[ch_index].mic_gain;
            mic_pre_gain = adc_f->cfg.param[ch_index].mic_pre_gain;
            mic_param.pga_gain = mic_gain;
            if (mic_param.mic_bias_sel == 0) {
                u32 gpio = uuid2gpio(adc_f->platform_cfg[ch_index].power_io);
                gpio_set_mode(IO_PORT_SPILT(gpio), PORT_OUTPUT_HIGH);
            }

            audio_adc_mic_open(mic, AUDIO_ADC_MIC(ch_index), &adc_hdl, &mic_param);
            audio_adc_mic_set_gain(mic, AUDIO_ADC_MIC(ch_index), mic_gain);
            audio_adc_mic_gain_boost(AUDIO_ADC_MIC(ch_index), mic_pre_gain);
        }
    }
    return mic_en_num;
}

int adc_file_mic_open(struct adc_mic_ch *mic, int ch)
{
    return adc_file_mic_open_common(mic, ch, &esco_adc_f);
}

static u8 adc_mic_start = 0;

static void adc_open_task(void *_hdl)
{
    struct adc_file_hdl *hdl = (struct adc_file_hdl *)_hdl;

    /*y_printf("adc_mic_start\n");*/

    audio_adc_mic_start(&hdl->mic_ch);
    adc_mic_start = 1;

    while (1) {
        os_time_dly(0xffff);
    }

}

__AUDIO_ADC_BANK_CODE
static int adc_file_ioc_start(struct adc_file_hdl *hdl)
{
    int ret = 0;
    if (hdl->start == 0) {
        hdl->start = 1;
        hdl->dump_cnt = 0;
        //不启动ANC动态MIC增益时，由用户自己保证ANC与通话复用的ADC增益一致
#if TCFG_AUDIO_ANC_ENABLE && TCFG_AUDIO_DYNAMIC_ADC_GAIN
#if (!TCFG_AUDIO_DUAL_MIC_ENABLE && (TCFG_AUDIO_ADC_MIC_CHA & AUDIO_ADC_MIC_1)) || \
		(TCFG_AUDIO_DUAL_MIC_ENABLE && (TCFG_AUDIO_DMS_MIC_MANAGE == DMS_MASTER_MIC0))
        anc_dynamic_micgain_start(hdl->adc_f->cfg.param[1].mic_gain);
#else
        anc_dynamic_micgain_start(hdl->adc_f->cfg.param[0].mic_gain);
#endif/*TCFG_AUDIO_DUAL_MIC_ENABLE*/
#endif/*TCFG_AUDIO_ANC_ENABLE && TCFG_AUDIO_DYNAMIC_ADC_GAIN*/

#if TCFG_ADC_24RS16_GAIN
        /*
         * 只有通话场景做 24bit->16bit 转换，启动ADC前锁定本次运行的转换方式：
         * 输出位宽是流协商结果，只在 START 时读一次 oport->fmt，中断里只判断 hdl->isr_conv_shift；
         * ADC 硬件 24bit 且下游要 16bit 才转换，否则原样透传。
         */
        if (hdl->scene == STREAM_SCENE_ESCO) {
            /* 档位值本身就是右移位数 */
            hdl->isr_conv_shift = (adc_hdl.bit_width == ADC_BIT_WIDTH_24 &&
                                   hdl->node->oport->fmt.bit_wide != DATA_BIT_WIDE_24BIT) ?
                                  TCFG_ADC_24RS16_GAIN : 0;
            adc_file_log("[ADC] %s: adc %dbit, out %dbit, gain %ddB, conv_shift %d\n", hdl->name,
                         (adc_hdl.bit_width == ADC_BIT_WIDTH_24) ? 24 : 16,
                         (hdl->node->oport->fmt.bit_wide == DATA_BIT_WIDE_24BIT) ? 24 : 16,
                         (8 - TCFG_ADC_24RS16_GAIN) * 6, hdl->isr_conv_shift);
        }
#endif

        //br50的LPADC需要根据采样率配置模拟部分的时钟分频,需要先设置采样率才能打开MIC
        audio_adc_mic_set_sample_rate(&hdl->mic_ch, hdl->sample_rate);
        u8 mic_en_num = adc_file_mic_open_common(&hdl->mic_ch, hdl->adc_f->cfg.mic_en_map, hdl->adc_f);
        if (!mic_en_num) {
            adc_file_log("adc_file_ioc_start: mic cfg failed, mic_en_map=0x%x\n", hdl->adc_f->cfg.mic_en_map);
            hdl->start = 0;
            return -1;
        }
        if (esco_adc_file_g.fixed_buf) {
            hdl->adc_buf = esco_adc_file_g.fixed_buf;
            audio_adc_set_buf_fix(1, &adc_hdl);
        }
        if (!hdl->adc_buf && !adc_hdl.hw_buf) {	//避免没有设置ADC的中断点数，以及数据流stop之后重新start申请buffer
            if (!hdl->irq_points) {
                hdl->irq_points = 256;
            }
            int adc_ch_num = const_adc_async_en ? adc_hdl.max_adc_num : mic_en_num;
            hdl->adc_buf = zalloc(audio_adc_calc_buf_size(ESCO_ADC_BUF_NUM, hdl->irq_points, adc_ch_num));
            if (!hdl->adc_buf) {
                ret = -1;
                return ret;
            }
        }
        ret = audio_adc_mic_set_buffs(&hdl->mic_ch, hdl->adc_buf, hdl->irq_points * 2, ESCO_ADC_BUF_NUM);
        if (ret && hdl->adc_buf && !esco_adc_file_g.fixed_buf) {
            free(hdl->adc_buf);
            hdl->adc_buf = NULL;
        }

        hdl->adc_output.priv    = hdl;
#if TCFG_MULTI_CH_ADC_NODE_ENABLE
        if (hdl->multi_ch_adc_en) {
            hdl->adc_output.handler = multi_ch_adc_mic_output_handler;
        } else
#endif
        {
            hdl->adc_output.handler = adc_mic_output_handler;
        }
        audio_adc_add_output_handler(&adc_hdl, &hdl->adc_output);
#ifdef CONFIG_CPU_BR36
        /*r_printf("-----create_adc_open_task\n");*/
        adc_mic_start = 0;
        int err = os_task_create(adc_open_task, hdl, 2, 512, 0, "adc_open");
        if (err) {
            adc_mic_start = 1;
            audio_adc_mic_start(&hdl->mic_ch);
        }
#else
        audio_adc_mic_start(&hdl->mic_ch);
#endif
        adc_file_notify_channel_start(hdl->sample_rate, adc_hdl.bit_width, hdl->name);
    }
    for (int i = 0; i < 4; i++) {
        hdl->value[i] = 0;
    }
    return ret;
}

__AUDIO_ADC_BANK_CODE
static int adc_file_ioc_stop(struct adc_file_hdl *hdl)
{
    if (hdl->start) {
        hdl->start = 0;
#if TCFG_AUDIO_ANC_ENABLE && TCFG_AUDIO_DYNAMIC_ADC_GAIN
        anc_dynamic_micgain_stop();
#endif

#ifdef CONFIG_CPU_BR36
        while (adc_mic_start == 0) {
            os_time_dly(1);
            /*puts("--wait\n");*/
        }
        /*r_printf("-----del_adc_open_task\n");*/
        os_task_del("adc_open");
#endif
        audio_adc_mic_close(&hdl->mic_ch);
        if (!esco_adc_file_g.fixed_buf) {
            hdl->adc_buf = NULL; //在adc 驱动中释放了这个buffer
        }
        audio_adc_del_output_handler(&adc_hdl, &hdl->adc_output);

        for (u32 i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
            if (hdl->adc_f->cfg.mic_en_map & BIT(i)) {
                if (hdl->adc_f->platform_cfg[i].mic_bias_sel == 0) {
                    if (!audio_adc_is_active()) {
                        u32 gpio = uuid2gpio(hdl->adc_f->platform_cfg[i].power_io);
                        gpio_set_mode(IO_PORT_SPILT(gpio), PORT_OUTPUT_LOW);
                    }
                }
            }
        }
        adc_file_notify_channel_stop();

    }
    return 0;
}

__AUDIO_ADC_BANK_CODE
static int adc_file_ioc_update_parm(struct adc_file_hdl *hdl, int parm)
{
    int i;
    int ret = false;
    struct adc_file_cfg *cfg = (struct adc_file_cfg *)parm;
    if (hdl) {
        for (i = 0; i < AUDIO_ADC_MAX_NUM; i++) {
            if (hdl->adc_f->cfg.mic_en_map & BIT(i)) {
                //目前仅支持更新增益
                audio_adc_mic_set_gain(&hdl->mic_ch, BIT(i), cfg->param[i].mic_gain);
                audio_adc_mic_gain_boost(BIT(i), cfg->param[i].mic_pre_gain);
            }
        }
        ret = true;
    }
    return ret;
}

static int adc_ioctl(void *_hdl, int cmd, int arg)
{
    int ret = 0;
    struct adc_file_hdl *hdl = (struct adc_file_hdl *)_hdl;

    switch (cmd) {
    case NODE_IOC_GET_FMT:
        adc_ioc_get_fmt(hdl, (struct stream_fmt *)arg);
        break;
    case NODE_IOC_SET_FMT:
        ret = adc_ioc_set_fmt(hdl, (struct stream_fmt *)arg);
        break;
    case NODE_IOC_SET_SCENE:
        hdl->scene = arg;
#if TCFG_ADC_24RS16_GAIN
        if (hdl->scene == STREAM_SCENE_ESCO) {
            /* 通话场景按 24bit 采集，由中断转成 16bit 输出 */
            adc_hdl.bit_width = adc_file_sync_bit_width(ADC_BIT_WIDTH_24, hdl->name);
        } else
#endif
        {
            //adc节点需要根据场景配置位宽
#if !CVP_NODE_SUPPORT_32BIT
            if ((hdl->scene == STREAM_SCENE_ESCO) || (hdl->scene == STREAM_SCENE_PC_MIC) || \
                (hdl->scene == STREAM_SCENE_LEA_CALL) || (hdl->scene == STREAM_SCENE_MIC_EFFECT)) {
                adc_hdl.bit_width = adc_file_sync_bit_width(0, hdl->name);
            } else
#endif
            {
                adc_hdl.bit_width = adc_file_sync_bit_width(audio_general_in_dev_bit_width(), hdl->name);
            }
        }
        break;
    case NODE_IOC_SET_PRIV_FMT:
        hdl->irq_points = arg;
        break;
    case NODE_IOC_START:
        ret = adc_file_ioc_start(hdl);
        hdl->adc_seq = get_adc_seq(&adc_hdl, hdl->adc_f->cfg.mic_en_map); //查询模拟mic对应的ADC通道
        break;
    case NODE_IOC_SUSPEND:
    case NODE_IOC_STOP:
        adc_file_ioc_stop(hdl);
        break;
    case NODE_IOC_SET_PARAM:
        ret = adc_file_ioc_update_parm(hdl, arg);
        break;
    case NODE_IOC_NODE_CONFIG:
        hdl->ch_num = (u8)arg;
        break;
    case NODE_IOC_FORCE_DUMP_PACKET:
        hdl->force_dump = arg;
        break;
    }

    return ret;
}

static void adc_release(void *_hdl)
{
    struct adc_file_hdl *hdl = (struct adc_file_hdl *)_hdl;
    if (hdl->adc_f && hdl->adc_f != &esco_adc_f) {
        free(hdl->adc_f);
        hdl->adc_f = NULL;
    }
    free(hdl);
    esco_adc_f.hdl = NULL;
}


#if TCFG_ADC_NODE_ENABLE
REGISTER_SOURCE_NODE_PLUG(adc_file_plug) = {
    .uuid       = NODE_UUID_ADC,
    .init       = adc_init,
    .ioctl      = adc_ioctl,
    .release    = adc_release,
};

REGISTER_ONLINE_ADJUST_TARGET(adc) = {
    .uuid = NODE_UUID_ADC,
};
#endif

#if TCFG_MULTI_CH_ADC_NODE_ENABLE
REGISTER_SOURCE_NODE_PLUG(multi_ch_adc_file_plug) = {
    .uuid       = NODE_UUID_MULTI_CH_ADC,
    .init       = multi_ch_adc_init,
    .ioctl      = adc_ioctl,
    .release    = adc_release,
};

REGISTER_ONLINE_ADJUST_TARGET(mulit_ch_adc) = {
    .uuid = NODE_UUID_MULTI_CH_ADC,
};
#endif

#else

u8 audio_get_mic_num(u32 mic_ch)
{
    return 0;
}
u8 audio_adc_file_get_mic_en_map(void)
{
    return 0;
}
u8 audio_adc_file_get_esco_mic_num(void)
{
    return 0;
}
void audio_adc_file_set_mic_en_map(u8 mic_en_map)
{
}

#endif
