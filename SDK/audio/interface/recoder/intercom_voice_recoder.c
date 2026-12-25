#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".intercom_voice_recoder.data.bss")
#pragma data_seg(".intercom_voice_recoder.data")
#pragma const_seg(".intercom_voice_recoder.text.const")
#pragma code_seg(".intercom_voice_recoder.text")
#endif
#include "app_config.h"
#include "jlstream.h"
#include "intercom_voice_recoder.h"
#include "encoder_node.h"
#include "cvp_node.h"
#include "media_config.h"
#include "effects/audio_voice_changer.h"
#include "effects/effects_adj.h"

/* 变声节点(NODE_UUID_VOICE_CHANGER, 0x7293)在音频流程图里的第一个参数名,
 * 必须与流程图工具里配置的名字一致, 否则 jlstream_set_node_param 返回 -EINVAL */
#define INTERCOM_VOICE_CHANGER_NAME     "VoiceChang72931"

struct intercom_voice_recoder {
    struct jlstream *stream;
};

extern u16 get_cvp_node_uuid();
extern struct audio_dac_hdl dac_hdl;
extern int audio_dac_get_sample_rate(struct audio_dac_hdl *dac);

static struct intercom_voice_recoder *g_intercom_voice_recoder = NULL;

/* 当前选中的工具配置项序号。未开流时也保留, 开流(STREAM_EVENT_START)时统一下发 */
static u8 intercom_voice_change_index;

/* 变声参数直接取自流程图工具导出的资源(stream.bin): 节点 VoiceChang72931 在
 * mode_index=0 下的配置项 0..N-1 就是循环顺序, 第 0 项固定为原声。
 * 资源 API 的配置项序号是有符号 char, 所以最多 128 项。 */
#define INTERCOM_VOICE_CHANGE_MAX_CONFIGS 128

#if TCFG_VOICE_CHANGER_NODE_ENABLE
static int intercom_voice_change_read_config(u8 index, voice_changer_param_tool_set *cfg)
{
    struct cfg_info info = {0};
    int err;

    if (index >= INTERCOM_VOICE_CHANGE_MAX_CONFIGS) {
        return -EINVAL;
    }
    err = jlstream_read_form_node_info_base(0, INTERCOM_VOICE_CHANGER_NAME, index, &info);
    if (err) {
        return err;
    }
    if (info.uuid != NODE_UUID_VOICE_CHANGER || info.size != sizeof(*cfg)) {
        return -EINVAL;
    }
    if (jlstream_read_form_cfg_data(&info, cfg) != sizeof(*cfg)) {
        return -EIO;
    }
    /* 工具导出的每一项 is_bypass 都是 1(连默认项也是), 直接下发节点会一直是原声,
     * 这就是"按键切了但听不出变化"的原因。本接口约定第 0 项为原声, 其余项一律
     * 打开变声, 所以这里不看工具里的 bypass 字段, 只按序号决定。 */
    cfg->is_bypass = (index == 0);
    /* 跳过没编进固件的算法(EFFECT_VOICECHANGE_TYPE_CFG 未勾选)。
     * 与 audio_voice_changer.c 的 voice_changer_api_sel() 保持一致: 该宏为 0 时
     * SDK 会退回通用变声库, 不按算法筛选, 这里也不能把所有档位都判成不支持。 */
    if (index != 0 && voicechanger_effect_v_config &&
        (cfg->parm.effect_v >= 32 ||
         !(voicechanger_effect_v_config & BIT(cfg->parm.effect_v)))) {
        return -EINVAL;
    }
    return 0;
}

static int intercom_voice_change_apply_index(u8 index)
{
    voice_changer_param_tool_set cfg = {0};
    int err = intercom_voice_change_read_config(index, &cfg);
    if (err) {
        return err;
    }
    err = jlstream_set_node_param(NODE_UUID_VOICE_CHANGER,
                                  INTERCOM_VOICE_CHANGER_NAME, &cfg, sizeof(cfg));
    /* voice_changer_ioc_update_parm() 成功时返回 true(1), 只有负值才是错误 */
    return (err < 0) ? err : 0;
}
#endif

int intercom_voice_recoder_voice_change_get_count(void)
{
#if TCFG_VOICE_CHANGER_NODE_ENABLE
    int index;

    for (index = 0; index < INTERCOM_VOICE_CHANGE_MAX_CONFIGS; index++) {
        struct cfg_info info = {0};
        int err = jlstream_read_form_node_info_base(0, INTERCOM_VOICE_CHANGER_NAME, index, &info);
        /* 资源解析器在配置项不存在时返回 -EINVAL */
        if (err == -EINVAL) {
            return index;
        }
        if (err) {
            return err;
        }
        if (info.uuid != NODE_UUID_VOICE_CHANGER ||
            info.size != sizeof(voice_changer_param_tool_set)) {
            printf("voice change: cfg[%d] uuid 0x%x size %u, expect 0x%x/%u\n",
                   index, info.uuid, info.size, NODE_UUID_VOICE_CHANGER,
                   (unsigned)sizeof(voice_changer_param_tool_set));
            return -EINVAL;
        }
    }
    return INTERCOM_VOICE_CHANGE_MAX_CONFIGS;
#else
    return 0;
#endif
}

u8 intercom_voice_recoder_voice_change_get_index(void)
{
    return intercom_voice_change_index;
}

int intercom_voice_recoder_voice_change_set_index(u8 index)
{
#if TCFG_VOICE_CHANGER_NODE_ENABLE
    voice_changer_param_tool_set cfg = {0};
    int err = intercom_voice_change_read_config(index, &cfg);

    if (err) {
        return err;
    }
    if (g_intercom_voice_recoder && g_intercom_voice_recoder->stream) {
        err = jlstream_set_node_param(NODE_UUID_VOICE_CHANGER,
                                      INTERCOM_VOICE_CHANGER_NAME, &cfg, sizeof(cfg));
        /* 成功时节点返回 true(1), 只有负值才是错误 */
        if (err < 0) {
            return err;
        }
    }
    intercom_voice_change_index = index;
    return 0;
#else
    return -ENOENT;
#endif
}

int intercom_voice_recoder_voice_change_next(void)
{
#if TCFG_VOICE_CHANGER_NODE_ENABLE
    int count = intercom_voice_recoder_voice_change_get_count();
    int step;

    if (count <= 0) {
        printf("voice change: no preset in stream.bin (count %d)\n", count);
        return count ? count : -ENOENT;
    }
    for (step = 1; step <= count; step++) {
        u8 index = (intercom_voice_change_index + step) % count;
        voice_changer_param_tool_set cfg = {0};
        int err = intercom_voice_change_read_config(index, &cfg);

        if (err == -EINVAL) {
            continue; /* 跳过没编译支持的算法配置项 */
        }
        if (err) {
            return err;
        }
        return intercom_voice_recoder_voice_change_set_index(index);
    }
    return -EINVAL;
#else
    return -ENOENT;
#endif
}

#if TCFG_VOICE_CHANGER_NODE_ENABLE
/* 回调运行在 jlstream_set_callback() 的调用者任务(app_core), 不在 jlstream
 * 任务里, 可以安全地同步下发节点参数。全局记录器要等 jlstream_start 返回后
 * 才赋值, 所以这里直接下发。 */
static void intercom_voice_change_apply_on_start(void)
{
    int err = intercom_voice_change_apply_index(intercom_voice_change_index);

    if (err) {
        printf("intercom voice change apply failed: %d\n", err);
    }
}
#endif

static void intercom_voice_recoder_callback(void *private_data, int event)
{
    switch (event) {
    case STREAM_EVENT_START:
#if TCFG_VOICE_CHANGER_NODE_ENABLE
        intercom_voice_change_apply_on_start();
#endif
        break;
    }
}

void intercom_voice_recoder_set_intercom_tx_node_func(int (*func)(u8 *, u32))
{
    struct intercom_voice_recoder *recoder = g_intercom_voice_recoder;
    if (recoder && recoder->stream) {
        jlstream_node_ioctl(recoder->stream, NODE_UUID_INTERCOM_TX, NODE_IOC_SET_PRIV_FMT, (int)func);
    }
}

int intercom_voice_recoder_open(u32 code_type, u8 ai_type)
{
    int err;
    struct stream_fmt fmt;
    struct encoder_fmt enc_fmt;
    struct stream_enc_fmt set_fmt;
    struct stream_fmt s_fmt;
    struct cvp_param_fmt cvp_fmt;
    u16 source_uuid = 0;


    struct intercom_voice_recoder *recoder;

    if (g_intercom_voice_recoder) {
        return -EBUSY;
    }
    u16 uuid = jlstream_event_notify(STREAM_EVENT_GET_PIPELINE_UUID, (int)"intercom");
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
    memset(&fmt, 0, sizeof(fmt));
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
        enc_fmt.format = (ai_type);    //传入的ai_type实参是bit7:6，用于选择封装格式，兼容以前调用的接口
        enc_fmt.ops_type = OPUS_TYPE_SILK;
        enc_fmt.frame_dms = 20 * 10;//与工具保持一致，要乘以10,表示20ms
        fmt.coding_type = code_type;
        fmt.sample_rate = 16000;
        fmt.bit_rate = 16000;
        fmt.channel_mode = AUDIO_CH_MIX;

        break;
    case AUDIO_CODING_SPEEX:
        enc_fmt.quality = 5;
        enc_fmt.complexity = 2;
        enc_fmt.sample_rate = 16000;
        fmt.sample_rate = 16000;
        fmt.coding_type = AUDIO_CODING_SPEEX;
        break;
    case AUDIO_CODING_PCM:
        /* G.711 对讲: 8 kHz 端到端, jlstream 内部 16-bit PCM;
         * SPP 线上由 audio_app 做 8-bit A-law 压缩/展开. */
        set_fmt.channel = 1;
        /* bit_width 使用 DATA_BIT_WIDE_* 编码 (0=16bit), 不是字面位数 16;
         * 写成 16 会让编码器协商成 32-bit 并触发 bit_width UnMatch/abort. */
        set_fmt.bit_width = DATA_BIT_WIDE_16BIT;
        set_fmt.frame_dms = 200;            /* 20ms */
        set_fmt.sample_rate = 8000;
        set_fmt.bit_rate = 64000;
        set_fmt.coding_type = AUDIO_CODING_PCM;

        fmt.coding_type = AUDIO_CODING_PCM;
        fmt.sample_rate = 8000;
        fmt.channel_mode = AUDIO_CH_MIX;
        fmt.frame_dms = 200;
        fmt.bit_rate = 64000;
        fmt.bit_wide = DATA_BIT_WIDE_16BIT;
        break;
    default:
        printf("do not support this type !!!\n");
        err = -ENOMEM;
        goto __exit1;
        break;
    }
    err = jlstream_node_ioctl(recoder->stream, NODE_UUID_ENCODER, NODE_IOC_SET_ENC_FMT, (int)(&set_fmt));
    err += jlstream_node_ioctl(recoder->stream, NODE_UUID_ENCODER, NODE_IOC_SET_PRIV_FMT, (int)(&enc_fmt));
    err += jlstream_node_ioctl(recoder->stream, NODE_UUID_INTERCOM_TX, NODE_IOC_SET_FMT, (int)(&fmt));

    //设置ADC的中断点数
    if (code_type == AUDIO_CODING_PCM) {
        /* G.711 对讲: 160 点 @8kHz = 20ms, 编码回调一次 320B PCM,
         * 压缩后 160B A-law, 对应上行 50 包/秒. 仅 PCM 路径, Opus 不变. */
        err += jlstream_node_ioctl(recoder->stream, NODE_UUID_SOURCE, NODE_IOC_SET_PRIV_FMT, 160);
    } else {
        err += jlstream_node_ioctl(recoder->stream, NODE_UUID_SOURCE, NODE_IOC_SET_PRIV_FMT, 320);
    }
    if (err) {
        goto __exit1;
    }
    //设置源节点是哪个
    u16 node_uuid = get_cvp_node_uuid();
    u32 ref_sr = audio_dac_get_sample_rate(&dac_hdl);
    jlstream_node_ioctl(recoder->stream, NODE_UUID_SOURCE, NODE_IOC_GET_FMT, (int)&s_fmt);
    cvp_fmt.mic_num = s_fmt.channel_mode >> 4;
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
        //使能CVP需要将ADC中断点数设成256
        jlstream_node_ioctl(recoder->stream, NODE_UUID_SOURCE, NODE_IOC_SET_PRIV_FMT, 256);
    }
    jlstream_set_callback(recoder->stream, recoder->stream, intercom_voice_recoder_callback);
    jlstream_set_scene(recoder->stream, STREAM_SCENE_INTERCOM);
    err = jlstream_start(recoder->stream);
    if (err) {
        goto __exit1;
    }

    g_intercom_voice_recoder = recoder;

    return 0;

__exit1:
    jlstream_release(recoder->stream);
__exit0:
    free(recoder);
    return err;
}

void intercom_voice_recoder_close()
{
    struct intercom_voice_recoder *recoder = g_intercom_voice_recoder;

    if (!recoder) {
        return;
    }
    jlstream_stop(recoder->stream, 0);
    jlstream_release(recoder->stream);

    free(recoder);
    g_intercom_voice_recoder = NULL;

    jlstream_event_notify(STREAM_EVENT_CLOSE_RECODER, (int)"intercom");
}
