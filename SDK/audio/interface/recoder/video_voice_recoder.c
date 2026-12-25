
#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".video_voice_recoder.data.bss")
#pragma data_seg(".video_voice_recoder.data")
#pragma const_seg(".video_voice_recoder.text.const")
#pragma code_seg(".video_voice_recoder.text")
#endif
#include "jlstream.h"
#include "video_voice_recoder.h"
#include "encoder_node.h"
#include "asm/dac.h"
#include "audio_cvp.h"
#include "cvp_node.h"

struct video_voice_recoder {
    struct jlstream *stream;
};

static struct video_voice_recoder *g_video_voice_recoder = NULL;

extern u16 get_cvp_node_uuid();
extern int audio_dac_get_sample_rate(struct audio_dac_hdl *dac);
extern struct audio_dac_hdl dac_hdl;

static void video_voice_recoder_callback(void *private_data, int event)
{
    struct video_voice_recoder *recoder = g_video_voice_recoder;
    struct jlstream *stream = (struct jlstream *)private_data;

    switch (event) {
    case STREAM_EVENT_START:
        break;
    }
}

void video_voice_recoder_set_video_tx_node_func(int (*func)(u8 *, u32))
{
    struct video_voice_recoder *recoder = g_video_voice_recoder;
    if (recoder && recoder->stream) {
        jlstream_node_ioctl(recoder->stream, NODE_UUID_VIDEO_TX, NODE_IOC_SET_PRIV_FMT, (int)func);
    }
}

int video_voice_recoder_open(u32 code_type, u8 ai_type, u32 sample_rate, u32 bit_rate)
{
    int err;
    struct stream_fmt fmt;
    struct encoder_fmt enc_fmt;
    struct video_voice_recoder *recoder;
    struct stream_enc_fmt set_fmt;
    struct stream_fmt s_fmt;
    struct cvp_param_fmt cvp_fmt;
    u16 source_uuid = 0;

    if (g_video_voice_recoder) {
        return -EBUSY;
    }
    u16 uuid = jlstream_event_notify(STREAM_EVENT_GET_PIPELINE_UUID, (int)"video_voice");
    if (uuid == 0) {
        return -EFAULT;
    }

    recoder = malloc(sizeof(*recoder));
    if (!recoder) {
        return -ENOMEM;
    }

    recoder->stream = jlstream_pipeline_parse(uuid, NODE_UUID_ADC);
    if (!recoder->stream) {
        err = -ENOMEM;
        goto __exit0;
    }
    jlstream_ioctl(recoder->stream, NODE_IOC_GET_ENC_FMT, (int)&set_fmt);
    /* encoder_fmt 的 priv 通道是输入参数，节点会按它做深拷贝，必须先清零，
     * 否则 ctx 残留值会被当成指针和长度传给编码器节点 */
    memset(&enc_fmt, 0, sizeof(enc_fmt));
    switch (code_type) {
    case AUDIO_CODING_OPUS:
        //  bitrate
        //     16000,32000,64000 这三个码率分别对应非ogg解码库
        //     的 OPUS_SRINDEX 值为0,1,2
        //  format
        //     0:百度_无头.
        //     1:酷狗_eng+range.
        //     2:ogg封装,pc软件可播放.
        //     3:size+rangeFinal. 源码可兼容版本.
        //  complexity
        //     0|1|2|3     3质量最好.速度要求最高.
        //  frame_ms (由frame_dms / 10得出)
        //     20|40|60|80|100 ms.
        //  sample_rate
        //     sample_rate=16k         ignore
        //
        //   注意
        //   1. struct encoder_fmt是配置编码器私有参数
        //   有效的参数：
        //   complexity, format, frame_dms ops_type
        //   不起效的参数：
        //   bit_rate, sample_rate, ch_num, bit_width
        //   不起效参数只用作阅读，需要修改请到音频流程图的"编码器"节点修改
        enc_fmt.bit_rate = 16000;
        enc_fmt.complexity = 0;
        enc_fmt.sample_rate = 16000;
        enc_fmt.format = (ai_type >> 6);   //传入的ai_type实参是bit7:6，用于选择封装格式，兼容以前调用的接口
        /* enc_fmt.frame_dms = 20 * 10;//与工具保持一致，要乘以10,表示20ms */
        //enc_fmt.ops_type = OPUS_TYPE_CELT;  //如果编码器类型silk/celt同时使能; 需要配置使用哪种编码器
        fmt.coding_type = AUDIO_CODING_OPUS;
        break;
    case AUDIO_CODING_SPEEX:
        enc_fmt.quality = 5;
        enc_fmt.complexity = 2;
        enc_fmt.sample_rate = 16000;
        fmt.sample_rate = 16000;
        fmt.coding_type = AUDIO_CODING_SPEEX;
        break;
    case AUDIO_CODING_MP3:
        enc_fmt.bit_rate = bit_rate ? bit_rate : 128000;
        enc_fmt.sample_rate = sample_rate;
        enc_fmt.ch_num = 1;
        fmt.sample_rate = sample_rate;
        fmt.coding_type = AUDIO_CODING_MP3;
        set_fmt.sample_rate = sample_rate;
        set_fmt.bit_rate = bit_rate ? bit_rate : 128000;
        set_fmt.coding_type = AUDIO_CODING_MP3;
        break;
    case AUDIO_CODING_AAC:
        /* AAC-LC: 编码器插件(aac_enc.c)直接读取 encoder_fmt 的
         * sample_rate/bit_rate/ch_num, 并通过 format 选择封装:
         * 0=ADTS, 1=LATM。MP4 需要 ADTS(便于取 ASC)后剥头写裸 AAC 帧。 */
        enc_fmt.bit_rate = bit_rate ? bit_rate : 32000;
        enc_fmt.sample_rate = sample_rate;
        enc_fmt.ch_num = 1;
        enc_fmt.format = 0;
        fmt.sample_rate = sample_rate;
        fmt.coding_type = AUDIO_CODING_AAC;
        set_fmt.sample_rate = sample_rate;
        set_fmt.bit_rate = bit_rate ? bit_rate : 32000;
        set_fmt.channel = 1;
        set_fmt.coding_type = AUDIO_CODING_AAC;
        break;
    case AUDIO_CODING_PCM:
        set_fmt.sample_rate = sample_rate;
        set_fmt.coding_type = AUDIO_CODING_PCM;
        fmt.coding_type = AUDIO_CODING_PCM;
        break;
    default:
        printf("do not support this type !!!\n");
        err = -ENOMEM;
        goto __exit1;
        break;
    }
    err = jlstream_node_ioctl(recoder->stream, NODE_UUID_ENCODER, NODE_IOC_SET_ENC_FMT, (int)(&set_fmt));
    err += jlstream_node_ioctl(recoder->stream, NODE_UUID_ENCODER, NODE_IOC_SET_PRIV_FMT, (int)(&enc_fmt));
    err += jlstream_node_ioctl(recoder->stream, NODE_UUID_VIDEO_TX, NODE_IOC_SET_FMT, (int)(&fmt));
    if (code_type == AUDIO_CODING_PCM) {
        err += jlstream_node_ioctl(recoder->stream, NODE_UUID_SOURCE, NODE_IOC_SET_PRIV_FMT, 80);
    } else {
        err += jlstream_node_ioctl(recoder->stream, NODE_UUID_SOURCE, NODE_IOC_SET_PRIV_FMT, 320);
    }
    if (err) {
        goto __exit1;
    }

    jlstream_node_ioctl(recoder->stream, NODE_UUID_SOURCE, NODE_IOC_GET_FMT, (int)&s_fmt);
    cvp_fmt.mic_num = s_fmt.channel_mode >> 4;
    u16 node_uuid = get_cvp_node_uuid();
    u32 ref_sr = audio_dac_get_sample_rate(&dac_hdl);
    if (node_uuid) {
#if !(TCFG_AUDIO_CVP_OUTPUT_WAY_IIS_ENABLE && (defined TCFG_IIS_NODE_ENABLE))
#if (TCFG_ESCO_DL_CVSD_SR_USE_16K > 1)
        jlstream_node_ioctl(recoder->stream, node_uuid, NODE_IOC_SET_FMT, (int)ref_sr);
#endif
#endif

        cvp_fmt.source_uuid = source_uuid;
        err = jlstream_node_ioctl(recoder->stream, node_uuid, NODE_IOC_SET_PRIV_FMT, (int)&cvp_fmt);
        if (err && (err != -ENOENT)) {	//兼容没有cvp节点的情况
            goto __exit1;
        }
        jlstream_node_ioctl(recoder->stream, NODE_UUID_SOURCE, NODE_IOC_SET_PRIV_FMT, 256);


    }
    //设置ADC的中断点数

    jlstream_set_callback(recoder->stream, recoder->stream, video_voice_recoder_callback);
    jlstream_set_scene(recoder->stream, STREAM_SCENE_VIDEO_VOICE);
    err = jlstream_start(recoder->stream);
    if (err) {
        goto __exit1;
    }

    g_video_voice_recoder = recoder;

    return 0;

__exit1:
    jlstream_release(recoder->stream);
__exit0:
    free(recoder);
    return err;
}

void video_voice_recoder_close()
{
    struct video_voice_recoder *recoder = g_video_voice_recoder;

    if (!recoder) {
        return;
    }
    jlstream_stop(recoder->stream, 0);
    jlstream_release(recoder->stream);

    free(recoder);
    g_video_voice_recoder = NULL;

    jlstream_event_notify(STREAM_EVENT_CLOSE_RECODER, (int)"video_voice");
}



