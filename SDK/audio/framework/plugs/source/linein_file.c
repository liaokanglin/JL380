#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".linein_file.data.bss")
#pragma data_seg(".linein_file.data")
#pragma const_seg(".linein_file.text.const")
#pragma code_seg(".linein_file.text")
#endif
#include "source_node.h"
#include "audio_adc.h"
#include "media/audio_splicing.h"
#include "linein_file.h"
#include "adc_file.h"
#include "effects/effects_adj.h"
#include "sync/audio_clk_sync.h"

#if TCFG_AUDIO_ADC_ENABLE

#if 0
#define adc_file_log	printf
#else
#define adc_file_log(...)
#endif/*log_en*/

extern struct audio_adc_hdl adc_hdl;
extern const u8 const_adc_async_en;

struct adc_platform_cfg *linein_platform_cfg;

#define LINEIN_ADC_BUF_NUM        2	//linein_adc采样buf个数

static struct linein_file_cfg linein_cfg_g;

int adc_file_linein_open(struct adc_linein_ch *linein, int ch)
{
    int ch_index = 0;
    int linein_gain;
    int linein_pre_gain;
    const struct adc_platform_cfg *cfg_table = linein_platform_cfg;
    struct linein_open_param linein_param = {0};

    for (int i = 0; i < AUDIO_ADC_LINEIN_MAX_NUM; i++) {
        if (ch == BIT(i)) {
            ch_index = i;
            break;
        }
    }
    audio_linein_param_fill(&linein_param, &cfg_table[ch_index]);
    linein_gain                   = linein_cfg_g.param[ch_index].mic_gain;
    linein_pre_gain               = linein_cfg_g.param[ch_index].mic_pre_gain;
    linein_param.pga_gain         = linein_gain;
    printf(">> linein %d, linein_ain_sel %d, linein_mode %d, linein_dcc %d, linein_gain %d, linein_pre_gain %d", ch_index, linein_param.linein_ain_sel, linein_param.linein_mode, linein_param.linein_dcc, linein_gain, linein_pre_gain);
    audio_adc_linein_open(linein, ch, &adc_hdl, &linein_param);
    audio_adc_linein_set_gain(linein, ch, linein_gain);
    audio_adc_linein_gain_boost(ch, linein_pre_gain);
    return 0;
}

#if TCFG_AUDIO_LINEIN_ENABLE


__AUDIO_INIT_BANK_CODE
void audio_linein_file_init(struct adc_platform_cfg *platform_cfg)
{
    char mode_index = 0;
    char cfg_index = 0;//目标配置项序号
    linein_platform_cfg = platform_cfg;
    int len = jlstream_read_form_data(mode_index, "linein_adc", cfg_index, &linein_cfg_g);
    if (len != sizeof(struct linein_file_cfg)) {
        printf("linein_file read cfg data err !!!\n");
    }
    adc_file_log(" %s len %d, sizeof(cfg) %d\n", __func__,  len, (int)sizeof(struct linein_file_cfg));
#if 0
    adc_file_log(" linein_cfg_g.mic_en_map = %x\n", linein_cfg_g.mic_en_map);
    for (int i = 0; i < AUDIO_ADC_LINEIN_MAX_NUM; i++) {
        adc_file_log(" linein_cfg_g.param[%d].mic_gain      = %d\n", i, linein_cfg_g.param[i].mic_gain);
        adc_file_log(" linein_cfg_g.param[%d].mic_pre_gain  = %d\n", i, linein_cfg_g.param[i].mic_pre_gain);
    }
#endif
    audio_adc_register_channels(linein_cfg_g.mic_en_map, AUDIO_ADC_LINEIN_MAX_NUM);
}



/**
 * @brief       LINEIN 的中断回调函数
 *
 * @param _hdl  LINEIN 节点的操作句柄
 * @param data  LINEIN 中断采集到的数据地址
 * @param len   LINEIN 单个通道中断采集到的数据字节长度
 */
static void adc_linein_output_handler(void *_hdl, s16 *data, int len)
{

    struct linein_file_hdl *hdl = (struct linein_file_hdl *)_hdl;
    struct stream_frame *frame;

    if (hdl->dump_cnt < 10) {
        hdl->dump_cnt++;
        return;
    }
    frame = source_plug_get_output_frame(hdl->source_node, (len * hdl->ch_num));
    if (frame) {
        if (hdl->ch_num != adc_hdl.max_adc_num && const_adc_async_en) {
            //printf("l:%d,%d,%d\n",hdl->adc_seq,hdl->ch_num,adc_hdl.max_adc_num);
            audio_mic_data_align(data, (s16 *)frame->data, len, linein_cfg_g.mic_en_map, adc_hdl.max_adc_num);
        } else {
            memcpy(frame->data, data, (len * hdl->ch_num));
        }
        len *= hdl->ch_num;
        if (hdl->mute_en) {	//mute ADC
            memset((u8 *)frame->data, 0x0, len);
            putchar('0');
        }
        if (hdl->output_fade_in) {
            int fade_gain = hdl->output_fade_in_gain;
            if (audio_adc_fade_in_run(&fade_gain, frame->data, len, hdl->ch_num, hdl->sample_rate, adc_hdl.bit_width)) {
                hdl->output_fade_in = 0;
            }
            hdl->output_fade_in_gain = (u16)fade_gain;
        }
        audio_adc_frame_fill_meta(frame, len);
        source_plug_put_output_frame(hdl->source_node, frame);
    }
}

static void *linein_init(void *source_node, struct stream_node *node)
{
    struct linein_file_hdl *hdl = zalloc(sizeof(*hdl));
    hdl->source_node = source_node;
    node->type |= NODE_TYPE_FLOW_CTRL;
    for (int i = 0; i < AUDIO_ADC_LINEIN_MAX_NUM; i++) {
        if (linein_cfg_g.mic_en_map & BIT(i)) {
            hdl->ch_num++;
        }
    }
    /* 先算出目标位宽，再一次写入 adc_hdl.bit_width，避免出现 16/32 的中间值 */
    adc_hdl.bit_width = adc_file_sync_bit_width(audio_general_in_dev_bit_width(), "linein");

    adc_file_log("adc ch_num %d\n", hdl->ch_num);
    return hdl;
}

static void adc_ioc_get_fmt(struct linein_file_hdl *hdl, struct stream_fmt *fmt)
{
    fmt->coding_type = AUDIO_CODING_PCM;
    switch (hdl->ch_num) {
    case 2:
        fmt->sample_rate    = 44100;
        fmt->channel_mode   = AUDIO_CH_LR;
        break;
    default:
        fmt->sample_rate    = 44100;
        fmt->channel_mode   = AUDIO_CH_L;
        break;
    }
    /* 已有adc通道工作中，采样率跟第一个通道保持一致 */
    adc_file_sync_sample_rate(&fmt->sample_rate, "linein");
    /* 已有adc通道工作中，位宽跟第一个通道保持一致（一次写入，无中间值） */
    adc_hdl.bit_width = adc_file_sync_bit_width(adc_hdl.bit_width, "linein");
    hdl->sample_rate = fmt->sample_rate;

    if (adc_hdl.bit_width == ADC_BIT_WIDTH_24) {
        fmt->bit_wide = DATA_BIT_WIDE_24BIT;
    } else {
        fmt->bit_wide = DATA_BIT_WIDE_16BIT;
    }
}

static int adc_ioc_set_fmt(struct linein_file_hdl *hdl, struct stream_fmt *fmt)
{
    /* 已有adc通道工作中，采样率跟第一个通道保持一致 */
    adc_file_sync_sample_rate(&fmt->sample_rate, "linein");
    hdl->sample_rate = fmt->sample_rate;
    return 0;
}

static int linein_file_ioc_update_parm(struct linein_file_hdl *hdl, int parm)
{
    int ret = false;
    struct linein_file_cfg *cfg = (struct linein_file_cfg *)parm;
    if (hdl) {
        for (int i = 0; i < AUDIO_ADC_LINEIN_MAX_NUM; i++) {
            if (cfg->mic_en_map & BIT(i)) {
                audio_adc_linein_set_gain(&hdl->linein_ch, BIT(i), cfg->param[i].mic_gain);
                audio_adc_linein_gain_boost(BIT(i), cfg->param[i].mic_pre_gain);
            }
        }
        ret = true;
    }
    return ret;
}

static int linein_ioctl(void *_hdl, int cmd, int arg)
{
    int ret = 0;
    struct linein_file_hdl *hdl = (struct linein_file_hdl *)_hdl;

    switch (cmd) {
    case NODE_IOC_GET_FMT:
        adc_ioc_get_fmt(hdl, (struct stream_fmt *)arg);
        break;
    case NODE_IOC_SET_FMT:
        ret = adc_ioc_set_fmt(hdl, (struct stream_fmt *)arg);
        break;
    case NODE_IOC_SET_PRIV_FMT:
        hdl->irq_points = arg;
        adc_file_log("adc_buf points %d\n", hdl->irq_points);
        break;
    case NODE_IOC_START:
        if (hdl->start == 0) {
            hdl->output_fade_in = 1;
            hdl->output_fade_in_gain = 0;
            hdl->start = 1;
            hdl->dump_cnt = 0;
            hdl->mute_en = 0;
            int linein_en_map = 0;
            for (int i = 0; i < AUDIO_ADC_LINEIN_MAX_NUM; i++) {
                if (linein_cfg_g.mic_en_map & BIT(i)) {
                    adc_file_linein_open(&hdl->linein_ch, BIT(i));
                    linein_en_map |= BIT(i);
                }
            }

            //计算每个使能通道对应的实际ADC数字序号，支持非连续通道映射
            u8 seq_idx = 0;
            for (int i = 0; i < AUDIO_ADC_LINEIN_MAX_NUM; i++) {
                if (linein_en_map & BIT(i)) {
                    hdl->ch_seq[seq_idx] = get_adc_seq(&adc_hdl, BIT(i));
                    seq_idx++;
                }
            }

            if (!adc_hdl.hw_buf) {
                hdl->adc_buf = NULL; //在adc_file流程内调用驱动关闭动作，adc驱动中释放了这个buffer
            }

            if (!hdl->adc_buf && !adc_hdl.hw_buf) {	//避免没有设置ADC的中断点数，以及数据流stop之后重新start申请buffer
                if (!hdl->irq_points) {
                    hdl->irq_points = 256;
                }
                hdl->adc_buf = zalloc(audio_adc_calc_buf_size(LINEIN_ADC_BUF_NUM, hdl->irq_points, adc_hdl.max_adc_num));
                if (!hdl->adc_buf) {
                    ret = -1;
                    break;
                }
            }
            ret = audio_adc_linein_set_buffs(&hdl->linein_ch, hdl->adc_buf, hdl->irq_points * 2, LINEIN_ADC_BUF_NUM);
            if (ret && hdl->adc_buf) {
                free(hdl->adc_buf);
                hdl->adc_buf = NULL;
            }
            audio_adc_linein_set_sample_rate(&hdl->linein_ch, hdl->sample_rate);

            hdl->adc_output.priv    = hdl;
            hdl->adc_output.handler = adc_linein_output_handler;
            audio_adc_add_output_handler(&adc_hdl, &hdl->adc_output);

            audio_adc_linein_start(&hdl->linein_ch);
            adc_file_notify_channel_start(hdl->sample_rate, adc_hdl.bit_width, "linein");
        }
        break;
    case NODE_IOC_SUSPEND:
    case NODE_IOC_STOP:
        if (hdl->start) {
            hdl->start = 0;
            audio_adc_linein_close(&hdl->linein_ch);
            if (!adc_hdl.hw_buf) {
                hdl->adc_buf = NULL; //在adc 驱动中释放了这个buffer
            }
            audio_adc_del_output_handler(&adc_hdl, &hdl->adc_output);
            adc_file_notify_channel_stop();
        }
        break;
    case NODE_IOC_SOURCE_MUTE_EN:
        if (hdl->start) {
            hdl->mute_en = arg;
        }
        break;
    case NODE_IOC_GET_SOURCE_MUTE_EN:
        ret = hdl->mute_en;
        break;

    case NODE_IOC_SET_PARAM:
        ret = linein_file_ioc_update_parm(hdl, arg);
        break;
    }

    return ret;
}


static void linein_release(void *_hdl)
{
    struct linein_file_hdl *hdl = (struct linein_file_hdl *)_hdl;
    if (hdl->adc_buf) {
        /* free(hdl->adc_buf);  */ //由adc 驱动释放buffer
    }
    free(hdl);
}


REGISTER_SOURCE_NODE_PLUG(linein_file_plug) = {
    .uuid       = NODE_UUID_LINEIN,
    .init       = linein_init,
    .ioctl      = linein_ioctl,
    .release    = linein_release,
};

REGISTER_ONLINE_ADJUST_TARGET(linein) = {
    .uuid = NODE_UUID_LINEIN,
};
#endif/*TCFG_AUDIO_LINEIN_ENABLE*/

#endif
