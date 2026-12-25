#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".audio_cvp_sms_vf.data.bss")
#pragma data_seg(".audio_cvp_sms_vf.data")
#pragma const_seg(".audio_cvp_sms_vf.text.const")
#pragma code_seg(".audio_cvp_sms_vf.text")
#endif
/*
 ****************************************************************
 *							AUDIO SMS(SingleMic System)
 * File  : audio_aec_sms.c
 * By    :
 * Notes : AEC回音消除
 *
 ****************************************************************
 */
#include "audio_cvp.h"
#include "system/includes.h"
#include "media/includes.h"
#include "effects/eq_config.h"
#include "effects/audio_pitch.h"
#include "circular_buf.h"
#include "overlay_code.h"
#include "audio_cvp_online.h"
#include "audio_config.h"
#include "cvp_node.h"
#include "sdk_config.h"
#include "audio_dc_offset_remove.h"
#include "adc_file.h"
#include "audio_cvp_def.h"
#include "effects/audio_gain_process.h"

#if TCFG_USER_TWS_ENABLE
#include "bt_tws.h"
#endif/* TCFG_USER_TWS_ENABLE */

#if TCFG_AUDIO_DUT_ENABLE
#include "audio_dut_control.h"
#endif/*TCFG_AUDIO_DUT_ENABLE*/


#define LOG_TAG_CONST       AEC_USER
#define LOG_TAG             "[AEC_USER]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
/* #define LOG_DUMP_ENABLE */
#define LOG_CLI_ENABLE
#include "debug.h"

#define AEC_USER_MALLOC_ENABLE	1
#if TCFG_AUDIO_CVP_SMS_VF_MODE
/*CVP_TOGGLE:CVP模块(包括AEC、NLP、NS等)总开关，Disable则数据完全不经过处理，释放资源*/
#define CVP_TOGGLE				TCFG_AEC_ENABLE	/*CVP模块总开关*/

/*
 * 可变帧长模式对照表
 * ┌────┬───────────┬────────┬─────────────────┐
 * │ 值  │ 采样率(ADC) │ 帧长(ms) │ ADC IRQ Points │
 * ├────┼───────────┼────────┼─────────────────┤
 * │ 0  │ 8kHz      │ 7.5    │ 60              │
 * │ 1  │ 16kHz     │ 7.5    │ 120             │
 * │ 2  │ 32kHz     │ 7.5    │ 240             │
 * │ 3  │ 8kHz      │ 10     │ 80              │
 * │ 4  │ 16kHz     │ 10     │ 160             │
 * │ 5  │ 24kHz     │ 10     │ 240             │
 * │ 6  │ 48kHz     │ 10     │ 240             │
 * └────┴───────────┴────────┴─────────────────┘
 */
/*使能即可跟踪通话过程的内存情况*/
#define CVP_MEM_TRACE_ENABLE	0

/*数据输出开头丢掉的数据包数*/
#define AEC_OUT_DUMP_PACKET		15
/*数据输出开头丢掉的数据包数*/
#define AEC_IN_DUMP_PACKET		1

extern void aec_code_movable_load(void);
extern void aec_code_movable_unload(void);
extern int db2mag(int db, int dbQ, int magDQ);//10^db/20

#define MALLOC_MULTIPLEX_EN		0
extern void *lmp_malloc(int);
extern void lmp_free(void *);
void *zalloc_vf_mux(int size)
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

void free_vf_mux(void *p)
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

struct audio_cvp_sms_vf {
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
struct audio_cvp_sms_vf *cvp_sms_vf = NULL;
#else
struct audio_cvp_sms_vf sms_vf_handle;
struct audio_cvp_sms_vf *cvp_sms_vf = &sms_vf_handle;
#endif/*AEC_USER_MALLOC_ENABLE*/
static u8 global_output_way = 0;

int audio_sms_vf_probe_param_update(struct audio_cvp_pre_param_t *cfg)
{
    if (cvp_sms_vf) {
        cvp_sms_vf->pre = *cfg;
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
static int audio_sms_vf_probe(short *talk_mic, short *talk_ref_mic, short *mic3, short *ref, u16 len)
{
#if TCFG_AEC_REF_DELAY_SAMPLES
    if (cvp_sms_vf->attr.aec_ref_delay_samples) {
        audio_cvp_ref_delay_process(ref, ref, len);
    }
#endif
    if (cvp_sms_vf->pre.pre_gain_en) {
        GainProcess_16Bit(talk_mic, talk_mic, cvp_sms_vf->pre.talk_mic_gain, 1, 1, 1, len >> 1);
    }

#if ((TCFG_SUPPORT_MIC_CAPLESS)&&(AUDIO_MIC_CAPLESS_VERSION < MIC_CAPLESS_VER3))
    if (cvp_sms_vf->dcc_hdl) {
        audio_dc_offset_remove_run(cvp_sms_vf->dcc_hdl, (void *)talk_mic, len);
    }
#endif
    if (cvp_sms_vf->inbuf_clear_cnt) {
        cvp_sms_vf->inbuf_clear_cnt--;
        memset(talk_mic, 0, len);
    }

    return 0;
}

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
static int audio_sms_vf_post(s16 *data, u16 len)
{
    return 0;
}

#if TCFG_AEC_TOOL_ONLINE_ENABLE || TCFG_CFG_TOOL_ENABLE
static int audio_sms_vf_update(AEC_CONFIG *cfg)
{
    cvp_sms_vf_attr_fill_from_cfg(&cvp_sms_vf->attr, cfg);
    log_info("aec_update,EnableBit:%x", cvp_sms_vf->attr.EnableBit);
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
static int audio_sms_vf_output(s16 *data, u16 len)
{
#if CVP_MEM_TRACE_ENABLE
    sys_memory_trace();
#endif/*CVP_MEM_TRACE_ENABLE*/

    if (cvp_sms_vf->dump_packet) {
        cvp_sms_vf->dump_packet--;
        memset(data, 0, len);
    } else  {
        if (cvp_sms_vf->output_fade_in) {
            s32 tmp_data;
            //printf("fade:%d\n",cvp_sms_vf->output_fade_in_gain);
            for (int i = 0; i < len / 2; i++) {
                tmp_data = data[i];
                data[i] = tmp_data * cvp_sms_vf->output_fade_in_gain >> 7;
            }
            cvp_sms_vf->output_fade_in_gain += 12;
            if (cvp_sms_vf->output_fade_in_gain >= 128) {
                cvp_sms_vf->output_fade_in = 0;
            }
        }
    }
    return cvp_sms_vf_node_output_handle(data, len);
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
static void audio_sms_vf_param_init(struct aec_s_attr *p, u16 node_uuid)
{
    int ret = 0;
    ret = cvp_sms_vf_node_param_fill_attr(p, 0, node_uuid);
#if TCFG_AEC_TOOL_ONLINE_ENABLE
    //APP在线调试，APP参数覆盖工具配置参数(不覆盖预处理参数)
    AEC_CONFIG cfg;
    int online_ret = aec_cfg_online_update_fill(&cfg, sizeof(AEC_CONFIG));
    if (online_ret == sizeof(AEC_CONFIG)) {
        cvp_sms_vf_attr_fill_from_cfg(p, &cfg);
    }
#endif/*TCFG_AEC_TOOL_ONLINE_ENABLE*/
    log_info("CVP_NS_MODE = %d\n", TCFG_AUDIO_CVP_NS_MODE);
    if (ret == sizeof(struct aec_s_attr)) {
        log_info("audio_aec read config ok\n");
    } else {
        log_error("read audio_aec param err:%x", ret);
        p->toggle = 1;
        p->EnableBit = NLP_EN;

        p->fs_frame = SMS_VF_FS_16K_10MS;

        /*ES*/
        p->vf_nlp_cfg.NLP_Process_MaxFrequency = 8000;
        p->vf_nlp_cfg.NLP_Process_MinFrequency = 100;
        p->vf_nlp_cfg.OverDrive = 4.f;

    }
    //nlp common
    p->vf_nlp_cfg.Mode = 0;      // 0 for Yd_code else 1 for Xd_coden
    p->vf_nlp_cfg.SP_Level = 2;  // 0 for NO bark_trans or 1~5 for diff SP level
    p->vf_nlp_cfg.SP_MaxFreq = 8000;
    p->vf_nlp_cfg.SP_MinFreq = 100;
    p->vf_nlp_cfg.DynaODMode = 0;    // 0 for No DynaODMode, 1 for Use Dynaodmode
    p->vf_nlp_cfg.NLP_beta = 0.5f;
    p->vf_nlp_cfg.NLP_gamma = -55;
    p->vf_nlp_cfg.OverSpMode = 0;    //0 for NO Overspmode, 1 for Use Overspmode
    p->vf_nlp_cfg.NLPOSp_ResThreshold = 0.045f;
    p->vf_nlp_cfg.NLPODB_Threshold = 0.01f;
    //tde
    p->vf_tde_cfg.TDE_Process_MaxFrequency = 2000;
    p->vf_tde_cfg.TDE_Process_MinFrequency = 0;
    p->vf_tde_cfg.TDE_SM_MaxFrequency = 2000;
    p->vf_tde_cfg.TDE_SM_MinFrequency = 0;
    p->vf_tde_cfg.TDE_AF_Length = 1024;
    p->vf_tde_cfg.TDE_AdaptiveRate = 0.01f;
    p->vf_tde_cfg.TDE_Disconverge_ERLE_Thr = -6.f;
    p->vf_tde_cfg.XEngThr = -250.134f;  // -250.134f
    p->vf_tde_cfg.ErleThr = 3.f;         //3.f
    p->vf_tde_cfg.gain = 3.5f;
    p->vf_tde_cfg.n = 2;
    p->vf_tde_cfg.ValidThr = 10;
    p->vf_tde_cfg.TDE_SimplexProc_Mode = 0;
    p->vf_tde_cfg.TDE_SimplexProcess_Thr = -50;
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
int audio_sms_vf_open(struct audio_aec_init_param_t *init_param, s16 enablebit, int (*out_hdl)(s16 *data, u16 len))
{
    s16 sample_rate = init_param->sample_rate;
    u32 ref_sr = init_param->ref_sr;
    u8 ref_channel = init_param->ref_channel;
    struct aec_s_attr *aec_param;
    log_info("audio_aec_open\n");
#if AEC_USER_MALLOC_ENABLE
    cvp_sms_vf = zalloc(sizeof(struct audio_cvp_sms_vf));
    if (cvp_sms_vf == NULL) {
        log_error("cvp_sms_vf malloc failed");
        return -ENOMEM;
    }
#endif/*AEC_USER_MALLOC_ENABLE*/

    overlay_load_code(OVERLAY_AEC);
    aec_code_movable_load();

    /*初始化dac read的资源*/
    audio_dac_read_init();

    cvp_sms_vf->dump_packet = AEC_OUT_DUMP_PACKET;
    cvp_sms_vf->inbuf_clear_cnt = AEC_IN_DUMP_PACKET;
    cvp_sms_vf->output_fade_in = 1;
    cvp_sms_vf->output_fade_in_gain = 0;
    aec_param = &cvp_sms_vf->attr;
    aec_param->aec_probe = audio_sms_vf_probe;
    aec_param->aec_post = audio_sms_vf_post;
#if TCFG_AEC_TOOL_ONLINE_ENABLE || TCFG_CFG_TOOL_ENABLE
    aec_param->aec_update = audio_sms_vf_update;
#endif/*TCFG_AEC_TOOL_ONLINE_ENABLE*/
    aec_param->output_handle = audio_sms_vf_output;
    aec_param->far_noise_gate = 10;
    if (ref_sr) {
        if (aec_param->adc_ref_en) {
            aec_param->ref_sr  = sample_rate; // 硬回采参考数据采样率ref_sr和ADC采样率sample_rate保持一致
        } else {
            aec_param->ref_sr  = ref_sr;	  // 软回采
        }
    } else {
        aec_param->ref_sr  = usb_mic_is_running();
    }
    if (aec_param->ref_sr == 0) {
        if (TCFG_ESCO_DL_CVSD_SR_USE_16K && (sample_rate == 8000)) {
            aec_param->ref_sr = 16000;	//CVSD 下行为16K
        } else {
            aec_param->ref_sr = sample_rate;
        }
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

    audio_sms_vf_param_init(aec_param, init_param->node_uuid);
    if (enablebit >= 0) {
        aec_param->EnableBit = enablebit;
    }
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

    aec_param->wn_en = 0;

    /*根据清晰语音处理模块配置，配置相应的系统时钟*/
    if (sample_rate == 16000) {
        aec_param->hw_delay_offset = audio_dac_hw_delay_query(16000);
    } else {
        aec_param->hw_delay_offset = audio_dac_hw_delay_query(8000);
    }

    /* clk_set("sys", 0); */

#if ((TCFG_SUPPORT_MIC_CAPLESS)&&(AUDIO_MIC_CAPLESS_VERSION < MIC_CAPLESS_VER3))
    if (audio_adc_file_get_mic_mode(0) == AUDIO_MIC_CAPLESS_MODE) {
        cvp_sms_vf->dcc_hdl = audio_dc_offset_remove_open(sample_rate, 1);
    }
#endif

    cvp_sms_vf->EnableBit = aec_param->EnableBit;

#if CVP_TOGGLE
    if (aec_param->output_way && (aec_param->adc_ref_en || aec_param->ref_bit_width)) {
        ASSERT(0, "output_way and adc_ref_en can not open at same time, or output_way nonsupport 24bit Width");
    }
    int ret = sms_vf_tde_init(aec_param);
    ASSERT(ret == 0, "aec_open err %d!!", ret);
#endif/*CVP_TOGGLE*/
    cvp_sms_vf->start = 1;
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
int audio_sms_vf_init(struct audio_aec_init_param_t *init_param)
{
    return audio_sms_vf_open(init_param, -1, NULL);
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
void audio_sms_vf_reboot(u8 reduce)
{
    if (cvp_sms_vf) {
        log_info("CVP reboot, en=%x attr_en=%x start=%d\n", cvp_sms_vf->EnableBit, cvp_sms_vf->attr.EnableBit, cvp_sms_vf->start);
        if (cvp_sms_vf->start) {
            if (reduce) {
                cvp_sms_vf->attr.EnableBit = AEC_EN;
            } else {
                if (cvp_sms_vf->EnableBit != cvp_sms_vf->attr.EnableBit) {
                    cvp_sms_vf->attr.EnableBit = cvp_sms_vf->EnableBit;
                }
            }
            sms_vf_tde_reboot(cvp_sms_vf->attr.EnableBit);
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
void audio_sms_vf_close(void)
{
    log_info("audio_aec_close:%x", (u32)cvp_sms_vf);
    if (cvp_sms_vf) {
        cvp_sms_vf->start = 0;
#if CVP_TOGGLE
        sms_vf_tde_exit();
#endif
        /*释放dac read的资源*/
        audio_dac_read_exit();
#if ((TCFG_SUPPORT_MIC_CAPLESS)&&(AUDIO_MIC_CAPLESS_VERSION < MIC_CAPLESS_VER3))
        if (cvp_sms_vf->dcc_hdl) {
            audio_dc_offset_remove_close(cvp_sms_vf->dcc_hdl);
            cvp_sms_vf->dcc_hdl = NULL;
        }
#endif
        local_irq_disable();
#if AEC_USER_MALLOC_ENABLE
        free(cvp_sms_vf);
#endif/*AEC_USER_MALLOC_ENABLE*/
        cvp_sms_vf = NULL;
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
u8 audio_sms_vf_status(void)
{
    if (cvp_sms_vf) {
        return cvp_sms_vf->start;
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
void audio_sms_vf_talk_data_push(s16 *buf, u16 len)
{

    if (cvp_sms_vf && cvp_sms_vf->start) {
        if (cvp_sms_vf->input_clear) {
            memset(buf, 0, len);
        }
#if CVP_TOGGLE
        sms_vf_tde_talk_data_push(buf, len);
#else	/*不经算法，直通到输出*/
        cvp_sms_vf->attr.output_handle(buf, len);
#endif/*CVP_TOGGLE*/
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
void audio_sms_vf_spk_data_push(s16 *data0, s16 *data1, u16 len)
{
    if (cvp_sms_vf && cvp_sms_vf->start) {
#if CVP_TOGGLE
        sms_vf_tde_spk_data_push(data0, data1, len);
#endif/*CVP_TOGGLE*/
    }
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
*********************************************************************
*/
int audio_sms_vf_ioctl(int cmd, int value, void *priv)
{
    if (!cvp_sms_vf) {
        return -1;
    }
    return sms_vf_tde_ioctl(cmd, value, priv);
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
int audio_sms_vf_toggle_set(u8 toggle)
{
    if (cvp_sms_vf) {
        sms_vf_tde_toggle(toggle);
        return 0;
    }
    return 1;
}

/*是否在重启*/
u8 get_audio_sms_vf_rebooting()
{
    if (cvp_sms_vf && cvp_sms_vf->start) {
        return get_sms_vf_tde_rebooting();
    }
    return 0;
}

const struct cvp_node_ops cvp_sms_vf_node_ops = {
    .aec_status = audio_sms_vf_status,
    .read_ref_data = cvp_sms_vf_tde_read_ref_data,
    .aec_reboot = audio_sms_vf_reboot,
    .ioctl = audio_sms_vf_ioctl,
    .toggle_set = audio_sms_vf_toggle_set,
    .get_rebooting = get_audio_sms_vf_rebooting,
};

/* void aec_estimate_dump(int DlyEst) */
/* { */
/*     printf("DlyEst:%d\n", DlyEst); */
/* } */
#endif /*TCFG_AUDIO_CVP_SMS_AEC_MODE*/
