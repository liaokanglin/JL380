#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".audio_cvp.data.bss")
#pragma data_seg(".audio_cvp.data")
#pragma const_seg(".audio_cvp.text.const")
#pragma code_seg(".audio_cvp.text")
#endif
/*
 ****************************************************************
 *							AUDIO SMS(SingleMic System)
 * File  : audio_aec_sms.c
 * By    :
 * Notes : AEC回音消除 + 单mic降噪
 *
 ****************************************************************
 */
#include "audio_cvp.h"
#include "system/includes.h"
#include "media/includes.h"
#include "jlstream.h"
#include "effects/eq_config.h"
#include "effects/audio_pitch.h"
#include "circular_buf.h"
#include "overlay_code.h"
#include "audio_cvp_online.h"
#include "audio_config.h"
#include "cvp_node.h"
#include "cvp_develop_node.h"
#include "sdk_config.h"
#include "audio_dc_offset_remove.h"
#include "adc_file.h"
#include "audio_cvp_def.h"
#include "effects/audio_gain_process.h"
#include "audio_general_config.h"

#if TCFG_USER_TWS_ENABLE
#include "bt_tws.h"
#endif/* TCFG_USER_TWS_ENABLE */

#if TCFG_AUDIO_DUT_ENABLE
#include "audio_dut_control.h"
#endif/*TCFG_AUDIO_DUT_ENABLE*/

#if TCFG_AUDIO_CVP_NS_LEVEL_DEBUG
#include "lib_h/NoiseSuppressLib.h"
#include "asm/math_fast_function.h"
#endif

#define LOG_TAG_CONST       AEC_USER
#define LOG_TAG             "[AEC_USER]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
/* #define LOG_DUMP_ENABLE */
#define LOG_CLI_ENABLE
#include "debug.h"

#define AEC_USER_MALLOC_ENABLE	1

/*CVP_TOGGLE:CVP模块(包括AEC、NLP、NS等)总开关，Disable则数据完全不经过处理，释放资源*/
#define CVP_TOGGLE				TCFG_AEC_ENABLE	/*CVP模块总开关*/

/*使用输入立体声参考数据的TDE回音消除算法*/
#ifndef TCFG_AUDIO_SMS_TDE_STEREO_REF_ENABLE
#define TCFG_AUDIO_SMS_TDE_STEREO_REF_ENABLE	0
#endif
const u8 CONST_SMS_TDE_STEREO_REF_ENABLE = TCFG_AUDIO_SMS_TDE_STEREO_REF_ENABLE;

/*
 * 编译期SMS_TDE/AEC二选一分发宏
 * TCFG_AUDIO_SMS_SEL是编译期常量(#define), 编译器会自动优化掉死分支, 无运行时开销
 * 用法: CVP_SMS_DISPATCH(sms_tde_xxx(args), aec_xxx(args))
 */
#define CVP_SMS_DISPATCH(tde_expr, aec_expr) \
    ((TCFG_AUDIO_SMS_SEL) == SMS_TDE ? (tde_expr) : (aec_expr))

/*使能即可跟踪通话过程的内存情况*/
#define CVP_MEM_TRACE_ENABLE	0

/*
 *延时估计使能
 *点烟器需要做延时估计
 *其他的暂时不需要做
 */
#define DELAY_MODE_LENGTH		3 /*0:8192,1:4096,2:2048,3:1024*/
const u8 CONST_AEC_DLY_EST   = 0;
/*
 *ANS等级:0~2,
 *等级1比等级0多6k左右的ram
 *等级2比等级1多3k左右的ram:优化了连续说话变小声问题
 */
const u8 CONST_ANS_MODE = 2;

/*
 *ANS版本配置
 *ANS_V100:传统降噪
 *ANS_V200:AI降噪，需要更多的ram和mips
 **/
#if (TCFG_AUDIO_CVP_NS_MODE == CVP_ANS_MODE)
const u8 CONST_ANS_VERSION = ANS_V100;
#else
const u8 CONST_ANS_VERSION = ANS_V200;
#endif/*TCFG_AUDIO_CVP_NS_MODE*/

//*********************************************************************************//
//                                DNS配置                                          //
//*********************************************************************************//
/* SNR估计,可以实现场景适配 */
const u8 CONST_DNS_SNR_EST = 0;

/* DNS后处理 */
const u8 CONST_DNS_POST_ENHANCE = 0;

/*
 *SMS DNS版本配置
 *SMS_DNS_V100:第一版dns降噪算法，拆分aec nlp dns模块
 *SMS_DNS_V200:第二版dns回音消除算法，集成aec nlp dns模块
 */
#if (TCFG_AUDIO_CVP_NS_MODE == CVP_DNS_MODE) && (defined TCFG_AUDIO_SMS_DNS_VERSION) && (TCFG_AUDIO_SMS_DNS_VERSION == SMS_DNS_V200)
const u8 CONST_SMS_DNS_VERSION = SMS_DNS_V200;
#else
const u8 CONST_SMS_DNS_VERSION = SMS_DNS_V100;
#endif

/*
 * 非线性压制模式选择
 * JLSP_NLP_MODE1: 模式1为单独的NLP回声抑制，回声压制会偏过，该模式下NLP模块可以单独开启
 * JLSP_NLP_MODE2: 模式2下回声信号会先经过AEC线性压制，然后进行NLP非线性压制
 *                 此模式NLP不能单独打开需要同时打开AEC,使用AEC模块压制不够时，建议开启该模式
 */
const u8 CONST_JLSP_NLP_MODE = JLSP_NLP_MODE1;

//*******************************DNS配置 end**************************************//

/*Splittingfilter模式：0 or 1
 *mode = 0:运算量和ram小，高频会跌下来
 *mode = 1:运算量和ram大，频响正常（过认证，选择模式1）
 */
const u8 CONST_SPLIT_FILTER_MODE = 0;

/*
 *AEC复杂等级，等级越高，ram和mips越大，适应性越好
 *回音路径不定/回音失真等情况才需要比较高的等级
 *音箱建议使用等级:5
 *耳机建议使用等级:2
 */
#define AEC_TAIL_LENGTH			5 /*range:2~10,default:2*/

/*单工连续清0的帧数*/
#define AEC_SIMPLEX_TAIL 	15
/**远端数据大于CONST_AEC_SIMPLEX_THR,即清零近端数据
 *越小，回音限制得越好，同时也就越容易卡*/
#define AEC_SIMPLEX_THR		100000	/*default:260000*/

/*数据输出开头丢掉的数据包数*/
#define AEC_OUT_DUMP_PACKET		15
/*数据输出开头丢掉的数据包数*/
#define AEC_IN_DUMP_PACKET		1

#define AEC_NS_PRE_GAIN_ENABLE      0
#if AEC_NS_PRE_GAIN_ENABLE
#define TALK_MIC_NS_PRE_GAIN_DB     0.f
#define TALK_MIC_NS_PRE_GAIN        eq_db2mag(TALK_MIC_NS_PRE_GAIN_DB)
#endif

extern void aec_code_movable_load(void);
extern void aec_code_movable_unload(void);
extern int db2mag(int db, int dbQ, int magDQ);//10^db/20

/*复用lmp rx buf(一般通话的时候复用)
 *rx_buf概率产生碎片，导致alloc失败，因此默认配0
 */
#define MALLOC_MULTIPLEX_EN		0
extern void *lmp_malloc(int);
extern void lmp_free(void *);
void *zalloc_mux(int size)
{
#if MALLOC_MULTIPLEX_EN
    void *p = NULL;
    do {
        p = lmp_malloc(size);
        if (p) {
            break;
        }
        log_info("aec_malloc wait...\n");
        os_time_dly(2);
    } while (1);
    if (p) {
        memset(p, 0, size);
    }
    log_info("[malloc_mux]p = 0x%x,size = %d\n", p, size);
    return p;
#else
    return zalloc(size);
#endif
}

void free_mux(void *p)
{
#if MALLOC_MULTIPLEX_EN
    log_info("[free_mux]p = 0x%x\n", p);
    lmp_free(p);
#else
    free(p);
#endif
}

__attribute__((weak))u32 usb_mic_is_running()
{
    return 0;
}

#define PLAYER_NODE_MAX_NUM		5

struct player_node {
    const char *name;
    struct jlstream *stream;
};

struct cvp_context_setup {
    u8 ref_idx;                 //参考数据抽取下标
    u16 active_node_uuid;       //当前激活的CVP节点uuid
    struct cvp_node_ops ops;    //节点算法回调
    struct player_node player[PLAYER_NODE_MAX_NUM];	//注册进来的player
};
static struct cvp_context_setup g_cvp_context = {0};

#if TCFG_AUDIO_SINGLE_MIC_ENABLE

struct audio_cvp_sms {
    u8 start;				//aec模块状态
    u8 inbuf_clear_cnt;		//aec输入数据丢掉
    u8 output_fade_in;		//aec输出淡入使能
    u8 output_fade_in_gain;	//aec输出淡入增益
    u8 EnableBit;			//aec使能模块
    u8 input_clear;			//清0输入数据标志
    u16 dump_packet;		//前面如果有杂音，丢掉几包

#if ((TCFG_SUPPORT_MIC_CAPLESS)&&(AUDIO_MIC_CAPLESS_VERSION < MIC_CAPLESS_VER3))
    void *dcc_hdl;
#endif
    struct aec_s_attr attr;
    struct audio_cvp_pre_param_t pre;	//预处理配置
};
#if AEC_USER_MALLOC_ENABLE
struct audio_cvp_sms *cvp_sms = NULL;
#else
struct audio_cvp_sms sms_handle;
struct audio_cvp_sms *cvp_sms = &sms_handle;
#endif/*AEC_USER_MALLOC_ENABLE*/
static u8 global_output_way = 0;

void audio_cvp_set_output_way(u8 en)
{
    global_output_way = en;
}

void audio_cvp_ref_start(u8 en)
{
    if (cvp_sms && (cvp_sms->attr.fm_tx_start == 0)) {
        cvp_sms->attr.fm_tx_start = en;
        log_info("CVP fm_tx_start=%d\n", en);
    }
}

int audio_cvp_probe_param_update(struct audio_cvp_pre_param_t *cfg)
{
    if (cvp_sms) {
        cvp_sms->pre = *cfg;
    }
    return 0;
}

/*
*********************************************************************
*                  Audio AEC Process_Probe
* Description: AEC模块数据前处理回调
* Arguments  : data 数据地址
*			   len	数据长度
* Return	 : 0 成功 其他 失败
* Note(s)    : 在源数据经过AEC模块前，可以增加自定义处理
*********************************************************************
*/
static int audio_aec_probe(short *talk_mic, short *talk_ref_mic, short *mic3, short *ref, u16 len)
{
    if (cvp_sms->attr.aec_ref_delay_samples) {
#if TCFG_AEC_REF_DELAY_SAMPLES
        audio_cvp_ref_delay_process(ref, ref, len);
#endif
    }
    if (cvp_sms->pre.pre_gain_en) {
        GainProcess_16Bit(talk_mic, talk_mic, cvp_sms->pre.talk_mic_gain, 1, 1, 1, len >> 1);
    }

#if ((TCFG_SUPPORT_MIC_CAPLESS)&&(AUDIO_MIC_CAPLESS_VERSION < MIC_CAPLESS_VER3))
    if (cvp_sms->dcc_hdl) {
        audio_dc_offset_remove_run(cvp_sms->dcc_hdl, (void *)talk_mic, len);
    }
#endif
    if (cvp_sms->inbuf_clear_cnt) {
        cvp_sms->inbuf_clear_cnt--;
        memset(talk_mic, 0, len);
    }

    return 0;
}

#if AEC_NS_PRE_GAIN_ENABLE
static int audio_aec_ns_run_probe(short *data, u16 len)
{
    /* log_debug("ns_probe_gain %d / 100\n", (int)(TALK_MIC_NS_PRE_GAIN * 100)); */
    GainProcess_16Bit(data, data, TALK_MIC_NS_PRE_GAIN, 1, 1, 1, len >> 1);
    return 0;
}
#endif

/*
*********************************************************************
*                  Audio AEC Process_Post
* Description: AEC模块数据后处理回调
* Arguments  : data 数据地址
*			   len	数据长度
* Return	 : 0 成功 其他 失败
* Note(s)    : 在数据处理完毕，可以增加自定义后处理
*********************************************************************
*/
static int audio_aec_post(s16 *data, u16 len)
{
#if TCFG_AUDIO_CVP_NS_LEVEL_DEBUG
    if (CONST_SMS_DNS_VERSION == SMS_DNS_V100) {
        static u32 cnt;
        if ((++cnt % 10) == 0) {
            audio_cvp_ioctl(CVP_ANS_NOISE_LEVEL, 0, NULL);
        }
    }
#endif
    return 0;
}

#if TCFG_AEC_TOOL_ONLINE_ENABLE || TCFG_CFG_TOOL_ENABLE
static int audio_aec_update(AEC_CONFIG *cfg)
{
    aec_attr_fill_from_cfg(&cvp_sms->attr, cfg);
    log_info("CVP cfg update, en=%x\n", cvp_sms->attr.EnableBit);
    return 0;
}
#endif

#if CVP_MEM_TRACE_ENABLE
/*跟踪系统内存使用情况:physics memory size xxxx bytes*/
static void sys_memory_trace(void)
{
    static int cnt = 0;
    if (cnt++ > 200) {
        cnt = 0;
        mem_stats();
    }
}
#endif/*CVP_MEM_TRACE_ENABLE*/

/*通话上行同步输出回调*/
int audio_aec_sync_buffer_set(s16 *data, int len)
{
    return cvp_sms_node_output_handle(data, len);
}
/*
*********************************************************************
*                  Audio AEC Output Handle
* Description: AEC模块数据输出回调
* Arguments  : data 输出数据地址
*			   len	输出数据长度
* Return	 : 数据输出消耗长度
* Note(s)    : None.
*********************************************************************
*/
static int audio_aec_output(s16 *data, u16 len)
{
#if CVP_MEM_TRACE_ENABLE
    sys_memory_trace();
#endif/*CVP_MEM_TRACE_ENABLE*/

    if (cvp_sms->dump_packet) {
        cvp_sms->dump_packet--;
        memset(data, 0, len);
    } else  {
        if (cvp_sms->output_fade_in) {
            s32 tmp_data;
            //printf("fade:%d\n",cvp_sms->output_fade_in_gain);
            for (int i = 0; i < len / 2; i++) {
                tmp_data = data[i];
                data[i] = tmp_data * cvp_sms->output_fade_in_gain >> 7;
            }
            cvp_sms->output_fade_in_gain += 12;
            if (cvp_sms->output_fade_in_gain >= 128) {
                cvp_sms->output_fade_in = 0;
            }
        }
    }

    return cvp_sms_node_output_handle(data, len);
}

/*
*********************************************************************
*                  Audio AEC Parameters
* Description: AEC模块配置参数
* Arguments  : p	参数指针
* Return	 : None.
* Note(s)    : 读取配置文件成功，则使用配置文件的参数配置，否则使用默
*			   认参数配置
*********************************************************************
*/
__CVP_BANK_CODE
static void audio_aec_param_init(struct aec_s_attr *p, u16 node_uuid)
{
    int ret = 0;
    ret = cvp_sms_node_param_fill_attr(p, 0, node_uuid);
#if TCFG_AEC_TOOL_ONLINE_ENABLE
    //APP在线调试，APP参数覆盖工具配置参数(不覆盖预处理参数)
    AEC_CONFIG cfg;
    int online_ret = aec_cfg_online_update_fill(&cfg, sizeof(AEC_CONFIG));
    if (online_ret == sizeof(AEC_CONFIG)) {
        aec_attr_fill_from_cfg(p, &cfg);
    }
#endif/*TCFG_AEC_TOOL_ONLINE_ENABLE*/
    log_info("CVP_NS_MODE = %d\n", TCFG_AUDIO_CVP_NS_MODE);
    if (ret == sizeof(struct aec_s_attr)) {
        p->DNS_highGain = 2.5f;
        p->DNS_rbRate = 0.3f;

    } else {
        log_error("CVP param read fail, ret %d, expect %d", ret, (int)sizeof(struct aec_s_attr));
        p->toggle = 1;
        p->EnableBit = AEC_MODE_REDUCE;
        p->wideband = 0;

        p->agc_en = 1;
        p->AGC_NDT_fade_in_step = 1.3f;
        p->AGC_NDT_fade_out_step = 0.9f;
        p->AGC_DT_fade_in_step = 1.3f;
        p->AGC_DT_fade_out_step = 0.9f;
        p->AGC_NDT_max_gain = 12.f;
        p->AGC_NDT_min_gain = 0.f;
        p->AGC_NDT_speech_thr = -50.f;
        p->AGC_DT_max_gain = 12.f;
        p->AGC_DT_min_gain = 0.f;
        p->AGC_DT_speech_thr = -40.f;
        p->AGC_echo_present_thr = -70.f;

        /*AEC*/
        p->AEC_DT_AggressiveFactor = 1.f;	/*范围：1~5，越大追踪越好，但会不稳定,如破音*/
        p->AEC_RefEngThr = -70.f;

        /*ES*/
        p->ES_AggressFactor = -3.0f;
        p->ES_MinSuppress = 4.f;
        p->ES_Unconverge_OverDrive = p->ES_MinSuppress;

        /*ANS*/
        p->ANS_AggressFactor = 1.25f;	/*范围：1~2,动态调整,越大越强(1.25f)*/
        p->ANS_MinSuppress = 0.04f;	/*范围：0~1,静态定死最小调整,越小越强(0.09f)*/

        /*DNS*/
        p->DNS_GainFloor = 0.1f; /*增益最小值控制，范围：0~1.0，越小降噪越强，默认0.1，建议值:0~0.2*/
        p->DNS_OverDrive = 1.0f;   /*控制降噪强度，范围：0~3.0，越大降噪越强，正常降噪时为1.0，建议调节范围:0.3~3*/
        p->DNS_highGain = 2.5f; /*EQ强度, 范围：1.0f~3.5f,越大越强*/
        p->DNS_rbRate = 0.3f;   /*混响强度，范围：0~0.9f,越大越强*/

        p->ANS_NoiseLevel = eq_db2mag(-75.0f) * (p->wideband ? ANS_NOISE_LEVEL_WB_SINGLE : ANS_NOISE_LEVEL_NB_SINGLE);//初始噪声水平
    }
    p->ANS_mode = 1;
    p->wn_gain = 331;
    p->SimplexTail = AEC_SIMPLEX_TAIL;
    p->SimplexThr = AEC_SIMPLEX_THR;
    p->dly_est = 0;
    p->dst_delay = 50;
    p->AGC_echo_look_ahead = 0;
    p->AGC_echo_hold = 0;
    p->packet_dump = 50;/*0~255(u8)*/
    p->aec_tail_length = AEC_TAIL_LENGTH;
    p->ES_OverSuppressThr = 0.02f;
    p->ES_OverSuppress = 2.f;
    p->TDE_EngThr = -80.f;
    p->DelayEstimate_Length = DELAY_MODE_LENGTH;
    p->noiseSuppressionPriority = AUDIO_PRIORITY_VOICE;
    if (CONST_SMS_DNS_VERSION == SMS_DNS_V200) {
        p->AEC_Process_MaxFrequency = 8000;
        p->AEC_Process_MinFrequency = 0;
        p->NLP_Process_MaxFrequency = 8000;
        p->NLP_Process_MinFrequency = 0;
    }
    /* aec_param_dump(p); */
}

/*
*********************************************************************
*                  Audio AEC Open
* Description: 初始化AEC模块
* Arguments  : init_param 	sr 			采样率(8000/16000)
*              				ref_sr  	参考采样率
*			   enablebit	使能模块(AEC/NLP/AGC/ANS...)
*			   out_hdl		自定义回调函数，NULL则用默认的回调
* Return	 : 0 成功 其他 失败
* Note(s)    : 该接口是对audio_aec_init的扩展，支持自定义使能模块以及
*			   数据输出回调函数
*********************************************************************
*/
__CVP_BANK_CODE
int audio_aec_open(struct audio_aec_init_param_t *init_param, s16 enablebit, int (*out_hdl)(s16 *data, u16 len))
{
    s16 sample_rate = init_param->sample_rate;
    u32 ref_sr = init_param->ref_sr;
    u8 ref_channel = init_param->ref_channel;
    struct aec_s_attr *aec_param;
    log_info("audio_aec_open\n");
#if AEC_USER_MALLOC_ENABLE
    cvp_sms = zalloc(sizeof(struct audio_cvp_sms));
    if (cvp_sms == NULL) {
        log_error("CVP handle alloc fail, size %d", (int)sizeof(struct audio_cvp_sms));
        return -ENOMEM;
    }
#endif/*AEC_USER_MALLOC_ENABLE*/

    overlay_load_code(OVERLAY_AEC);
    aec_code_movable_load();

    /*初始化dac read的资源*/
    audio_dac_read_init();

    cvp_sms->dump_packet = AEC_OUT_DUMP_PACKET;
    cvp_sms->inbuf_clear_cnt = AEC_IN_DUMP_PACKET;
    cvp_sms->output_fade_in = 1;
    cvp_sms->output_fade_in_gain = 0;
    aec_param = &cvp_sms->attr;
    aec_param->aec_probe = audio_aec_probe;
    aec_param->aec_post = audio_aec_post;
#if AEC_NS_PRE_GAIN_ENABLE
    aec_param->ns_probe = audio_aec_ns_run_probe;
#endif
#if TCFG_AEC_TOOL_ONLINE_ENABLE || TCFG_CFG_TOOL_ENABLE
    aec_param->aec_update = audio_aec_update;
#endif/*TCFG_AEC_TOOL_ONLINE_ENABLE*/
    aec_param->output_handle = audio_aec_output;
    aec_param->far_noise_gate = 10;
    audio_aec_param_init(aec_param, init_param->node_uuid);
    if (ref_sr) {
        if (aec_param->adc_ref_en == AEC_REF_HW) {
            aec_param->ref_sr  = sample_rate; // 硬回采参考数据采样率ref_sr和ADC采样率sample_rate保持一致
        } else {
            aec_param->ref_sr  = ref_sr;	  // 软回采
        }
    } else {
        aec_param->ref_sr  = usb_mic_is_running();
    }
    if (aec_param->ref_sr == 0) {
#if TCFG_ESCO_DL_CVSD_SR_USE_16K
        if (sample_rate == 8000) {
            aec_param->ref_sr = 16000;	//CVSD 下行为16K
        } else {
            aec_param->ref_sr = sample_rate;
        }
#else
        aec_param->ref_sr = sample_rate;
#endif
    }
    /* 软回采的参考数据来自DAC回采,而DAC的采样率是下行流在jlstream任务里异步设置的:
     * 上层(le_audio_recorder/esco_recoder)在 open 时读到并传下来的,可能还是上一个
     * 音频流(提示音/音乐)的残留值(如全局44.1K)。
     * 此刻下行已经把DAC的采样率定下来了,所以在这里做二次检查:
     */
#if !TCFG_AUDIO_SIDETONE_ENABLE
    if (aec_param->adc_ref_en == 0) {
        aec_param->ref_sr = audio_cvp_ref_sr_by_out_node(aec_param->ref_sr, sample_rate);
    }
#endif

    if (ref_channel != 2) {
        ref_channel = 1;
    }
    aec_param->ref_channel = ref_channel;

#if !TCFG_AEC_SIMPLEX
    if (enablebit >= 0) {
        aec_param->EnableBit = enablebit;
    }
#endif
    if (out_hdl) {
        aec_param->output_handle = out_hdl;
    }

    aec_param->output_way = global_output_way;

    if (aec_param->output_way == 0 && aec_param->adc_ref_en == 0) {
        /*内部读取DAC数据做参考数据才需要做24bit转16bit*/
        extern struct dac_platform_data dac_data;
        aec_param->ref_bit_width = dac_data.bit_width;
    } else {
        aec_param->ref_bit_width = DATA_BIT_WIDE_16BIT;
    }

#if TCFG_AEC_SIMPLEX
    aec_param->wn_en = 1;
    aec_param->EnableBit = AEC_MODE_SIMPLEX;
    if (sample_rate == 8000) {
        aec_param->SimplexTail = aec_param->SimplexTail / 2;
    }
#else
    aec_param->wn_en = 0;
#endif/*TCFG_AEC_SIMPLEX*/

    /*根据清晰语音处理模块配置，配置相应的系统时钟*/
    if (sample_rate == 16000) {
        /*宽带wide-band*/
        aec_param->wideband = 1;
        aec_param->hw_delay_offset = audio_dac_hw_delay_query(16000);
    } else {
        /*窄带narrow-band*/
        aec_param->wideband = 0;
        aec_param->hw_delay_offset = audio_dac_hw_delay_query(8000);
    }

    /* clk_set("sys", 0); */

#if ((TCFG_SUPPORT_MIC_CAPLESS)&&(AUDIO_MIC_CAPLESS_VERSION < MIC_CAPLESS_VER3))
    if (audio_adc_file_get_mic_mode(0) == AUDIO_MIC_CAPLESS_MODE) {
        cvp_sms->dcc_hdl = audio_dc_offset_remove_open(sample_rate, 1);
    }
#endif

    cvp_sms->EnableBit = aec_param->EnableBit;

#if CVP_TOGGLE
    if (aec_param->output_way && (aec_param->adc_ref_en || aec_param->ref_bit_width)) {
        ASSERT(0, "output_way and adc_ref_en can not open at same time, or output_way nonsupport 24bit Width");
    }
#if (TCFG_AUDIO_SMS_SEL == SMS_TDE)
    if (CONST_SMS_TDE_STEREO_REF_ENABLE && aec_param->ref_channel != 2) {
        ASSERT(0, "ref_channel need set 2 ch when CONST_SMS_TDE_STEREO_REF_ENABLE is 1");
    }
#endif
    int ret = aec_open(aec_param);
    ASSERT(ret == 0, "aec_open err %d!!", ret);
#endif/*CVP_TOGGLE*/
    cvp_sms->start = 1;
#if TCFG_AUDIO_DUT_ENABLE
    audio_dut_cvp_control_check();    //产测命令控制检查
#endif
    log_info("audio_aec_open succ\n");
    return 0;
}

/*
*********************************************************************
*                  Audio AEC Init
* Description: 初始化AEC模块
* Arguments  : sample_rate 采样率(8000/16000)
*              ref_sr 参考采样率
* Return	 : 0 成功 其他 失败
* Note(s)    : None.
*********************************************************************
*/
__CVP_BANK_CODE
int audio_aec_init(struct audio_aec_init_param_t *init_param)
{
    return audio_aec_open(init_param, -1, NULL);
}

/*
*********************************************************************
*                  Audio AEC Reboot
* Description: AEC模块复位接口
* Arguments  : reduce 复位/恢复标志:
*             0 - 恢复界面使能配置
*             1 - 仅保留线性AEC并关闭AGC
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
void audio_aec_reboot(u8 reduce)
{
    if (cvp_sms) {
        log_info("CVP reboot, en=%x attr_en=%x start=%d\n", cvp_sms->EnableBit, cvp_sms->attr.EnableBit, cvp_sms->start);
        if (cvp_sms->start) {
            if (reduce) {
                cvp_sms->attr.EnableBit = AEC_EN;
                cvp_sms->attr.agc_en = 0;
            } else {
                if (cvp_sms->EnableBit != cvp_sms->attr.EnableBit) {
                    cvp_sms->attr.EnableBit = cvp_sms->EnableBit;
                }
                cvp_sms->attr.agc_en = 1;
            }
            CVP_SMS_DISPATCH(sms_tde_reboot(cvp_sms->attr.EnableBit), aec_reboot(cvp_sms->attr.EnableBit));
        }
    } else {
        log_info("audio_aec close now\n");
    }
}

/*
*********************************************************************
*                  Audio AEC Close
* Description: 关闭AEC模块
* Arguments  : None.
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
__CVP_BANK_CODE
void audio_aec_close(void)
{
    if (cvp_sms) {
        cvp_sms->start = 0;

#if CVP_TOGGLE
        aec_close();
#endif

        /*释放dac read的资源*/
        audio_dac_read_exit();

#if ((TCFG_SUPPORT_MIC_CAPLESS)&&(AUDIO_MIC_CAPLESS_VERSION < MIC_CAPLESS_VER3))
        if (cvp_sms->dcc_hdl) {
            audio_dc_offset_remove_close(cvp_sms->dcc_hdl);
            cvp_sms->dcc_hdl = NULL;
        }
#endif

        local_irq_disable();
#if AEC_USER_MALLOC_ENABLE
        free(cvp_sms);
#endif/*AEC_USER_MALLOC_ENABLE*/
        cvp_sms = NULL;
        local_irq_enable();

        aec_code_movable_unload();
    }
}

/*
*********************************************************************
*                  Audio AEC Status
* Description: AEC模块当前状态
* Arguments  : None.
* Return	 : 0 关闭 其他 打开
* Note(s)    : None.
*********************************************************************
*/
u8 audio_aec_status(void)
{
    if (cvp_sms) {
        return cvp_sms->start;
    }
    return 0;
}

/*
*********************************************************************
*                  Audio AEC Input
* Description: AEC源数据输入
* Arguments  : buf	输入源数据地址
*			   len	输入源数据长度(Byte)
* Return	 : None.
* Note(s)    : 输入一帧数据，唤醒一次运行任务处理数据，默认帧长256点
*********************************************************************
*/
void audio_aec_talk_data_push(s16 *buf, u16 len)
{
    if (len != 512) {
        //aec一帧长度需要256 points,需修改文件(esco_recorder.c/pc_mic_recorder.c)的ADC中断点数
        ASSERT(0, "CVP frame size unsupport %d samples,only support 256 samples\n", len >> 1);
    }

    if (cvp_sms && cvp_sms->start) {
        if (cvp_sms->input_clear) {
            memset(buf, 0, len);
        }
#if CVP_TOGGLE
        int ret = aec_talk_data_push(buf, len);
        if (ret == -2) {
            /*库内已打印 >>>aec_in_full,try increase sys_clock,这里不再重复*/
        }
#else	/*不经算法，直通到输出*/
        cvp_sms->attr.output_handle(buf, len);
#endif/*CVP_TOGGLE*/
    }
}

/*
*********************************************************************
*                  Audio AEC Input Reference
* Description: AEC源参考数据输入
* Arguments  : buf	输入源数据地址
*			   len	输入源数据长度
* Return	 : None.
* Note(s)    : 双mic ENC的参考mic数据输入,单mic的无须调用该接口
*********************************************************************
*/
void audio_aec_ff_data_push(s16 *buf, u16 len)
{
    if (cvp_sms && cvp_sms->start) {
        aec_ff_data_push(buf, len);
    }
}

/*
*********************************************************************
*                  Audio AEC Reference
* Description: AEC模块参考数据输入
* Arguments  : buf	输入参考数据地址
*			   len	输入参考数据长度
* Return	 : None.
* Note(s)    : 声卡设备是DAC，默认不用外部提供参考数据
*********************************************************************
*/
void audio_aec_spk_data_push(s16 *data0, s16 *data1, u16 len)
{
    if (cvp_sms && cvp_sms->start) {
#if CVP_TOGGLE
        aec_spk_data_push(data0, data1, len);
#endif/*CVP_TOGGLE*/
    }
}

/*
*********************************************************************
*                  Audio CVP Toggle Set
* Description: CVP模块算法开关使能
* Arguments  : toggle 0 关闭算法 1 打开算法
* Return	 : 0 成功 1 失败
* Note(s)    : None.
*********************************************************************
*/
int audio_cvp_toggle_set(u8 toggle)
{
    if (g_cvp_context.ops.toggle_set == NULL) {
        return 1;
    }
    return g_cvp_context.ops.toggle_set(toggle);
}

void audio_aec_output_sel(CVP_OUTPUT_ENUM sel, u8 agc)
{
    audio_cvp_toggle_set(sel == CVP_OUTPUT_SEL_DEFAULT ? 1 : 0);
}

/*是否在重启*/
u8 get_audio_aec_rebooting()
{
    if (g_cvp_context.ops.get_rebooting == NULL) {
        return 0;
    }
    return g_cvp_context.ops.get_rebooting();
}

/*可写长度*/
int get_audio_cvp_output_way_writable_len()
{
    if (g_cvp_context.ops.get_output_way_writable_len == NULL) {
        return 0;
    }
    return g_cvp_context.ops.get_output_way_writable_len();
}

/**
 * 以下为用户层扩展接口
 */
//pbg profile use it,don't delete
void aec_input_clear_enable(u8 enable)
{
    if (cvp_sms) {
        cvp_sms->input_clear = enable;
        log_info("CVP input_clear=%d\n", enable);
    }
}

#if defined(CONFIG_APP_WATCH)
u8 aec_get_input_clear_status(void)
{
    if (cvp_sms) {
        return cvp_sms->input_clear;
    }
    return 0;
}
#endif/*CONFIG_APP_WATCH*/

static int cvp_sms_ioctl(int cmd, int value, void *priv)
{
    if (!cvp_sms) {
        return -1;
    }
    return CVP_SMS_DISPATCH(sms_tde_ioctl(cmd, value, priv), aec_ioctl(cmd, value, priv));
}


static int cvp_sms_toggle_set(u8 toggle)
{
    if (!cvp_sms) {
        return 1;
    }
    CVP_SMS_DISPATCH(sms_tde_toggle(toggle), aec_toggle(toggle));
    return 0;
}

const struct cvp_node_ops cvp_sms_node_ops = {
    .aec_status = audio_aec_status,
    .read_ref_data = CVP_SMS_DISPATCH(cvp_sms_tde_read_ref_data, cvp_sms_read_ref_data),
    .aec_reboot = audio_aec_reboot,
    .ioctl = cvp_sms_ioctl,
    .toggle_set = cvp_sms_toggle_set,
    .get_rebooting = CVP_SMS_DISPATCH(get_sms_tde_rebooting, get_aec_rebooting),
    .get_output_way_writable_len = CVP_SMS_DISPATCH(get_cvp_sms_tde_output_way_writable_len,
                                   get_cvp_sms_output_way_writable_len),
};

/* void aec_estimate_dump(int DlyEst) */
/* { */
/*     printf("DlyEst:%d\n", DlyEst); */
/* } */

#endif/*TCFG_AUDIO_DUAL_MIC_ENABLE == 0) && TCFG_AUDIO_TRIPLE_MIC_ENABLE == 0*/

const u16 audio_cvp_uuid_table[12] = {
    NODE_UUID_CVP_SMS_ANS,
    NODE_UUID_CVP_SMS_DNS,
    NODE_UUID_CVP_DMS_ANS,
    NODE_UUID_CVP_DMS_DNS,
    NODE_UUID_CVP_DMS_FLEXIBLE_DNS,

    NODE_UUID_CVP_DMS_FLEXIBLE_ANS,
    NODE_UUID_CVP_DMS_HYBRID_DNS,
    NODE_UUID_CVP_DMS_AWN_DNS,
    NODE_UUID_CVP_3MIC,
    NODE_UUID_CVP_DEVELOP,

    NODE_UUID_CVP_V3,
    NODE_UUID_CVP_SMS_VF,
};

int audio_cvp_phase_align(void)
{
    if ((g_cvp_context.ops.aec_status == NULL) || (g_cvp_context.ops.aec_status() == 0)  || (g_cvp_context.ops.read_ref_data == NULL)) {
        return 0;
    }
#if TCFG_AUDIO_DHA_AND_CALL_COEXIST_LOW_LATENCY_ENABLE
    g_cvp_context.ref_idx++;
    if (g_cvp_context.ref_idx >= (CVP_ALGO_FRAME_SIZE / TCFG_ADC_LOW_LATENCY_FRAME_SIZE)) {
        g_cvp_context.ref_idx = 0;
        return g_cvp_context.ops.read_ref_data();
    }
#else
    return g_cvp_context.ops.read_ref_data();
#endif
    return 0;
}

static void cvp_context_ops_mount(const struct cvp_node_ops *ops)
{
    if (ops != NULL) {
        g_cvp_context.ops = *ops;
    }
}

void cvp_node_context_setup(u16 uuid)
{
    log_info("cvp node context setup,node uuid:%x\n", uuid);
    g_cvp_context.active_node_uuid = uuid;
    if (g_cvp_context.active_node_uuid == 0) {
        memset(&g_cvp_context, 0, sizeof(g_cvp_context));
        log_info("cvp_node_uuid clear\n");
        return;
    }

#if defined(TCFG_CVP_DEVELOP_ENABLE) && (TCFG_CVP_DEVELOP_ENABLE)
    cvp_context_ops_mount(&cvp_develop_node_ops);
#endif

    switch (g_cvp_context.active_node_uuid) {
    case NODE_UUID_CVP_SMS_VF:
#if TCFG_AUDIO_CVP_SMS_VF_MODE
        cvp_context_ops_mount(&cvp_sms_vf_node_ops);
#endif
        break;
    case NODE_UUID_CVP_SMS_ANS:
    case NODE_UUID_CVP_SMS_DNS:
#if (TCFG_AUDIO_CVP_SMS_ANS_MODE || TCFG_AUDIO_CVP_SMS_DNS_MODE)
        cvp_context_ops_mount(&cvp_sms_node_ops);
#endif
        break;
#if (TCFG_AUDIO_CVP_DMS_ANS_MODE || TCFG_AUDIO_CVP_DMS_DNS_MODE)
    case NODE_UUID_CVP_DMS_ANS:
    case NODE_UUID_CVP_DMS_DNS:
        cvp_context_ops_mount(&cvp_dms_beamforming_node_ops);
        break;
#endif
#if (TCFG_AUDIO_CVP_DMS_FLEXIBLE_ANS_MODE || TCFG_AUDIO_CVP_DMS_FLEXIBLE_DNS_MODE)
    case NODE_UUID_CVP_DMS_FLEXIBLE_DNS:
    case NODE_UUID_CVP_DMS_FLEXIBLE_ANS:
        cvp_context_ops_mount(&cvp_dms_flexible_node_ops);
        break;
#endif
#if TCFG_AUDIO_CVP_DMS_HYBRID_DNS_MODE
    case NODE_UUID_CVP_DMS_HYBRID_DNS:
        cvp_context_ops_mount(&cvp_dms_hybrid_node_ops);
        break;
#endif
#if TCFG_AUDIO_CVP_DMS_AWN_DNS_MODE
    case NODE_UUID_CVP_DMS_AWN_DNS:
        cvp_context_ops_mount(&cvp_dms_awn_node_ops);
        break;
#endif
#if TCFG_AUDIO_CVP_3MIC_MODE
    case NODE_UUID_CVP_3MIC:
        cvp_context_ops_mount(&cvp_tms_node_ops);
        break;
#endif
#if (TCFG_AUDIO_CVP_V3_MODE)
    case NODE_UUID_CVP_V3:
        cvp_context_ops_mount(&cvp_v3_node_ops);
        break;
#endif

    default:
        log_info("CVP node uuid invalid: 0x%x", g_cvp_context.active_node_uuid);
        break;
    }
}

int cvp_param_cfg_read(void)
{
#if defined(TCFG_AUDIO_CVP_V3_MODE) && TCFG_AUDIO_CVP_V3_MODE
    return cvp_v3_param_cfg_read();
#elif defined(TCFG_AUDIO_TRIPLE_MIC_ENABLE) && TCFG_AUDIO_TRIPLE_MIC_ENABLE
    return cvp_tms_param_cfg_read();
#elif defined(TCFG_AUDIO_DUAL_MIC_ENABLE) && TCFG_AUDIO_DUAL_MIC_ENABLE
    return cvp_dms_param_cfg_read();
#elif defined(TCFG_AUDIO_SINGLE_MIC_ENABLE) && TCFG_AUDIO_SINGLE_MIC_ENABLE
    return cvp_sms_param_cfg_read();
#elif defined(TCFG_AUDIO_CVP_SMS_VF_MODE) && TCFG_AUDIO_CVP_SMS_VF_MODE
    return cvp_sms_vf_param_cfg_read();
#elif defined(TCFG_AUDIO_CVP_DEVELOP_ENABLE) && TCFG_AUDIO_CVP_DEVELOP_ENABLE
    return cvp_dev_param_cfg_read();
#endif
    return 0;
}

int cvp_node_param_cfg_read(void *priv, u8 ignore_subid, u16 node_uuid)
{
#if defined(TCFG_AUDIO_CVP_V3_MODE) && TCFG_AUDIO_CVP_V3_MODE
    return cvp_v3_node_param_cfg_read(priv, ignore_subid, node_uuid);
#elif defined(TCFG_AUDIO_TRIPLE_MIC_ENABLE) && TCFG_AUDIO_TRIPLE_MIC_ENABLE
    return cvp_tms_node_param_cfg_read(priv, ignore_subid, node_uuid);
#elif defined(TCFG_AUDIO_DUAL_MIC_ENABLE) && TCFG_AUDIO_DUAL_MIC_ENABLE
    return cvp_dms_node_param_cfg_read(priv, ignore_subid, node_uuid);
#elif defined(TCFG_AUDIO_SINGLE_MIC_ENABLE) && TCFG_AUDIO_SINGLE_MIC_ENABLE
    return cvp_sms_node_param_cfg_read(priv, ignore_subid, node_uuid);
#elif defined(TCFG_AUDIO_CVP_SMS_VF_MODE) && TCFG_AUDIO_CVP_SMS_VF_MODE
    return cvp_sms_vf_node_param_cfg_read(priv, ignore_subid, node_uuid);
#elif defined(TCFG_AUDIO_CVP_DEVELOP_ENABLE) && TCFG_AUDIO_CVP_DEVELOP_ENABLE
    return cvp_dev_node_param_cfg_read(priv, ignore_subid, node_uuid);
#else
    return 0;
#endif
}

u8 cvp_node_get_talk_mic_ch(void)
{
#if defined(TCFG_AUDIO_CVP_V3_MODE) && TCFG_AUDIO_CVP_V3_MODE
    return cvp_v3_get_talk_mic_ch();
#elif defined(TCFG_AUDIO_TRIPLE_MIC_ENABLE) && TCFG_AUDIO_TRIPLE_MIC_ENABLE || \
      defined(TCFG_AUDIO_DUAL_MIC_ENABLE) && TCFG_AUDIO_DUAL_MIC_ENABLE   || \
      defined(TCFG_AUDIO_SINGLE_MIC_ENABLE) && TCFG_AUDIO_SINGLE_MIC_ENABLE
    return cvp_get_talk_mic_ch();
#elif defined(TCFG_AUDIO_CVP_SMS_VF_MODE) && TCFG_AUDIO_CVP_SMS_VF_MODE
    return cvp_sms_vf_get_talk_mic_ch();
#elif defined(TCFG_AUDIO_CVP_DEVELOP_ENABLE) && TCFG_AUDIO_CVP_DEVELOP_ENABLE
    return cvp_dev_get_talk_mic_ch();
#else
    return 0;
#endif
}

u8 cvp_node_get_talk_ref_mic_ch(void)
{
#if defined(TCFG_AUDIO_CVP_V3_MODE) && TCFG_AUDIO_CVP_V3_MODE
    return cvp_v3_get_talk_ref_mic_ch();
#elif defined(TCFG_AUDIO_TRIPLE_MIC_ENABLE) && TCFG_AUDIO_TRIPLE_MIC_ENABLE || \
      defined(TCFG_AUDIO_DUAL_MIC_ENABLE) && TCFG_AUDIO_DUAL_MIC_ENABLE
    return cvp_get_talk_ref_mic_ch();
#elif defined(TCFG_AUDIO_CVP_DEVELOP_ENABLE) && TCFG_AUDIO_CVP_DEVELOP_ENABLE
    return cvp_dev_get_talk_ref_mic_ch();
#else
    return 0;
#endif
}

u8 cvp_node_get_talk_fb_mic_ch(void)
{
#if defined(TCFG_AUDIO_CVP_V3_MODE) && TCFG_AUDIO_CVP_V3_MODE
    return cvp_v3_get_talk_fb_mic_ch();
#elif defined(TCFG_AUDIO_TRIPLE_MIC_ENABLE) && TCFG_AUDIO_TRIPLE_MIC_ENABLE
    return cvp_get_talk_fb_mic_ch();
#elif defined(TCFG_AUDIO_CVP_DEVELOP_ENABLE) && TCFG_AUDIO_CVP_DEVELOP_ENABLE
    return cvp_dev_get_talk_fb_mic_ch();
#else
    return 0;
#endif
}

u16 get_cvp_node_uuid()
{
    log_info("get cvp node uuid:%x\n", g_cvp_context.active_node_uuid);
    return g_cvp_context.active_node_uuid;
}

u8 get_cvp_context_status(void)
{
    if (g_cvp_context.ops.aec_status != NULL) {
        return g_cvp_context.ops.aec_status();
    }
    return 0;
}

/*
*********************************************************************
*                  			Audio CVP IOCTL
* Description: CVP功能配置
* Arguments  : cmd 		操作命令
*		       value 	操作数
*		       priv 	操作内存地址
* Return	 : 0 成功 其他 失败
* Note(s)    : (1)比如动态开关降噪NS模块:
*				audio_cvp_ioctl(CVP_NS_SWITCH,1,NULL);	//降噪开
*				audio_cvp_ioctl(CVP_NS_SWITCH,0,NULL);  //降噪关
*			   (2)按当前节点上下文注册的ioctl回调分发到对应的算法，
*********************************************************************
*/
int audio_cvp_ioctl(int cmd, int value, void *priv)
{
    if (g_cvp_context.ops.ioctl != NULL) {
        return g_cvp_context.ops.ioctl(cmd, value, priv);
    }
    return -1;
}

void cvp_node_context_reboot(u8 reduce)
{
    if (g_cvp_context.ops.aec_reboot != NULL) {
        g_cvp_context.ops.aec_reboot(reduce);
    }
}

void cvp_node_output_sel(CVP_OUTPUT_ENUM sel, u8 agc, u16 uuid)
{
    switch (uuid) {
    case NODE_UUID_CVP_DEVELOP:
#if defined(TCFG_AUDIO_CVP_DEVELOP_ENABLE) && TCFG_AUDIO_CVP_DEVELOP_ENABLE
        audio_cvp_develop_output_sel(sel, agc);
#endif
        break;
    case NODE_UUID_CVP_V3:
#if defined(TCFG_AUDIO_CVP_V3_MODE) && TCFG_AUDIO_CVP_V3_MODE
        audio_cvp_v3_output_sel(sel, agc);
#endif
        break;
    default:
#if defined(AUDIO_CVP_GEN1_ALGO_ENABLE) && AUDIO_CVP_GEN1_ALGO_ENABLE
        audio_aec_output_sel(sel, agc);
#else
        log_info("cvp: default disabled\n");
#endif
        break;
    }
}

#if TCFG_AEC_REF_DELAY_SAMPLES
/* 音频延时补偿 */
struct cvp_ref_delay {
    cbuffer_t *cbuf;
    u8 *buf;
};
static struct cvp_ref_delay ref_delay = {0};
/**
 * @brief 初始化音频参考延时buffer
 *
 * @param delay_bytes 延时字节数（传 0 则释放）
 * @param frame_bytes 单帧最大字节数，buffer容量 = delay_bytes + frame_bytes × 2
 */
void audio_cvp_ref_delay_init(u32 delay_bytes, u32 frame_bytes)
{
    if (ref_delay.buf) {
        free(ref_delay.buf);
        ref_delay.buf = NULL;
        ref_delay.cbuf = NULL;
    }

    if (delay_bytes == 0) {
        return;
    }

    u32 buf_size = delay_bytes + frame_bytes * 2;
    ref_delay.buf = (u8 *)zalloc(buf_size + sizeof(cbuffer_t));
    if (ref_delay.buf == NULL) {
        log_error("CVP ref delay buf alloc fail, size %u\n", buf_size);
        return;
    }

    ref_delay.cbuf = (cbuffer_t *)ref_delay.buf;
    cbuf_init(ref_delay.cbuf, ref_delay.buf + sizeof(cbuffer_t), buf_size);
    cbuf_write_updata(ref_delay.cbuf, delay_bytes);
    log_info("ref_delay init: delay=%d bytes, frame=%d bytes, buf=%d\n", delay_bytes, frame_bytes, buf_size);
}

/**
 * @brief 释放音频参考延时buffer
 */
void audio_cvp_ref_delay_release(void)
{
    if (ref_delay.buf) {
        free(ref_delay.buf);
        ref_delay.buf = NULL;
        ref_delay.cbuf = NULL;
    }
}

/**
 * @brief 音频参考延时处理：写入新数据，读出延时后的数据
 *
 * @param src 输入数据（当前参考数据）
 * @param dst 输出数据（延时后的数据），可与 src 相同实现原地延时
 * @param len 数据字节数
 */
void audio_cvp_ref_delay_process(void *src, void *dst, u32 len)
{
    if (ref_delay.cbuf == NULL) {
        return;
    }
    cbuf_write(ref_delay.cbuf, src, len);
    cbuf_read(ref_delay.cbuf, dst, len);
}
#endif /* TCFG_AEC_REF_DELAY_SAMPLES */

#if TCFG_AUDIO_CVP_NS_LEVEL_DEBUG

extern void put_float(double fv);

#define NOISE_LEVEL_ANS_AGGRESS     1.25f
#define NOISE_LEVEL_ANS_MINSUPPRESS 0.04f
#define NOISE_LEVEL_INIT_NOISE_DB   (-75.0f)
#define NOISE_LEVEL_IS_WIDEBAND     1

static float eq_mag2db(float x)
{
    return 20.0f * log10_float(x);
}

typedef struct {
    int is_wideband;
    /* ANS (NoiseSuppress_*) */
    void *ans_runbuf;
    void *ans_tmpbuf;
} noise_level_t;
static noise_level_t noise_level = {0};

int noise_level_open(void)
{
    if (noise_level.ans_runbuf) {
        return 0;
    }

    noise_level.is_wideband = NOISE_LEVEL_IS_WIDEBAND;

    int runbuf_size = NoiseSuppress_QueryBufSize(CONST_ANS_MODE, noise_level.is_wideband);
    int tmpbuf_size = NoiseSuppress_QueryTempBufSize(CONST_ANS_MODE, noise_level.is_wideband);
    log_info("ANS runbuf=%d tmpbuf=%d mode=%d wb=%d\n",
             runbuf_size, tmpbuf_size, CONST_ANS_MODE, noise_level.is_wideband);

    noise_level.ans_runbuf = zalloc(runbuf_size);
    noise_level.ans_tmpbuf = zalloc(tmpbuf_size);
    if (noise_level.ans_runbuf == NULL || noise_level.ans_tmpbuf == NULL) {
        log_error("CVP ANS buf alloc fail, run %d tmp %d\n", runbuf_size, tmpbuf_size);
        free(noise_level.ans_runbuf);
        free(noise_level.ans_tmpbuf);
        memset(&noise_level, 0, sizeof(noise_level));
        return 1;
    }

    float init_noise_lin = eq_db2mag(NOISE_LEVEL_INIT_NOISE_DB)
                           * (noise_level.is_wideband ? ANS_NOISE_LEVEL_WB_SINGLE : ANS_NOISE_LEVEL_NB_SINGLE);
    NoiseSuppress_Init(noise_level.ans_runbuf,
                       NOISE_LEVEL_ANS_AGGRESS,
                       NOISE_LEVEL_ANS_MINSUPPRESS,
                       CONST_ANS_MODE,
                       noise_level.is_wideband,
                       init_noise_lin);
    log_info("ANS open ok, mode=%d wb=%d aggress=%d/100 minsuppress=%d/100 init_noise=%d dB\n",
             CONST_ANS_MODE, noise_level.is_wideband,
             (int)(NOISE_LEVEL_ANS_AGGRESS * 100), (int)(NOISE_LEVEL_ANS_MINSUPPRESS * 100),
             (int)NOISE_LEVEL_INIT_NOISE_DB);

    return 0;
}

int noise_level_run(short *data, int len)
{
    if (noise_level.ans_runbuf == NULL || data == NULL) {
        return 0;
    }

    NoiseSuppress_Process(noise_level.ans_runbuf,
                          noise_level.ans_tmpbuf,
                          data,
                          data,
                          NULL,
                          NULL,
                          len >> 1);

    float est_noise = 0.f;
    NoiseSuppress_Config(noise_level.ans_runbuf, NOISESP_CONFIG_ESTNOISE, (void *)&est_noise);

    float single_scale = noise_level.is_wideband ? ANS_NOISE_LEVEL_WB_SINGLE  : ANS_NOISE_LEVEL_NB_SINGLE;
    float dms_scale    = noise_level.is_wideband ? ANS_NOISE_LEVEL_WB_DMS     : ANS_NOISE_LEVEL_NB_DMS;
    float flex_scale   = noise_level.is_wideband ? ANS_NOISE_LEVEL_WB_FLEXIBLE : ANS_NOISE_LEVEL_NB_FLEXIBLE;

    log_info("ANS run: est_noise=");
    put_float(est_noise);
    if (est_noise <= 0.0f) {
        log_error(" est_db=-inf(0) dms_db=-inf(0) flex_db=-inf(0)\n");
    } else {
        float est_db      = eq_mag2db(est_noise / single_scale);
        float est_dms_db  = eq_mag2db(est_noise / dms_scale);
        float est_flex_db = eq_mag2db(est_noise / flex_scale);
        log_info(" est_db=");
        put_float(est_db);
        log_info(" dms_db=");
        put_float(est_dms_db);
        log_info(" flex_db=");
        put_float(est_flex_db);
        putchar('\n');
    }

    return len;
}

void noise_level_close(void)
{
    if (noise_level.ans_runbuf == NULL) {
        return;
    }
    free(noise_level.ans_runbuf);
    free(noise_level.ans_tmpbuf);
    memset(&noise_level, 0, sizeof(noise_level));
    log_info("noise_level_close ok\n");
}

#endif/*TCFG_AUDIO_CVP_NS_LEVEL_DEBUG*/

void player_node_register(const char *name, void *stream)
{
    int empty = -1;

    if (!name) {
        return;
    }

    for (int i = 0; i < PLAYER_NODE_MAX_NUM; i++) {
        struct player_node *node = &g_cvp_context.player[i];

        if (!node->name) {
            if (empty < 0) {
                empty = i;
            }
            continue;
        }
        if (strcmp(node->name, name) == 0) {
            node->stream = stream;	//注销时stream为NULL
            return;
        }
    }

    if (stream && (empty >= 0)) {
        g_cvp_context.player[empty].name = name;
        g_cvp_context.player[empty].stream = stream;
    } else if (stream) {
        log_error("CVP player table full, %s", name);
    }
}

static struct stream_node *player_node_find_last(struct stream_node *node)
{
    struct stream_oport *oport = node->oport;
    if (!oport || !oport->next || !oport->next->node) {
        return node;
    }

    return player_node_find_last(oport->next->node);
}

u16 audio_cvp_get_running_player_node(const char **player)
{
    struct player_node *node = NULL;
    struct stream_node *last_node;

    for (int i = 0; i < PLAYER_NODE_MAX_NUM; i++) {
        if (g_cvp_context.player[i].stream) {
            node = &g_cvp_context.player[i];
            break;
        }
    }

    if (player) {
        *player = node ? node->name : NULL;
    }
    if (!node || !node->stream->snode) {
        return 0;
    }

    last_node = player_node_find_last((struct stream_node *)node->stream->snode);

    return last_node ? last_node->uuid : 0;
}

static enum player_out_node_type player_node_uuid_to_out_type(u16 node_uuid)
{
    switch (node_uuid) {
    case 0:
        return PLAYER_OUT_NODE_NONE;
    case NODE_UUID_DAC:
        return PLAYER_OUT_NODE_DAC;
    case NODE_UUID_IIS0_TX:
    case NODE_UUID_IIS1_TX:
    case NODE_UUID_MULTI_CH_IIS0_TX:
    case NODE_UUID_MULTI_CH_IIS1_TX:
        return PLAYER_OUT_NODE_IIS_TX;
    default:
        return PLAYER_OUT_NODE_OTHER;
    }
}

enum player_out_node_type audio_cvp_get_running_player_node_type(const char **player)
{
    return player_node_uuid_to_out_type(audio_cvp_get_running_player_node(player));
}

u32 audio_cvp_ref_sr_by_out_node(u32 ref_sr, u32 sample_rate)
{
#if (!TCFG_IIS_NODE_ENABLE && !TCFG_MULTI_CH_IIS_NODE_ENABLE)
    return audio_dac_get_sample_rate(&dac_hdl);
#else
    enum player_out_node_type type = audio_cvp_get_running_player_node_type(NULL);

    log_info("CVP output type=%d\n", type);

    switch (type) {
#if TCFG_DAC_NODE_ENABLE
    case PLAYER_OUT_NODE_DAC: {
        u32 dac_sr = audio_dac_get_sample_rate(&dac_hdl);
        if (dac_sr) {
            return dac_sr;
        }
        break;
    }
#endif
    case PLAYER_OUT_NODE_IIS_TX:
        return sample_rate;
    default:
        /*其他输出节点: 预留*/
        break;
    }

    return ref_sr;
#endif
}
