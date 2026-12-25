#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".audio_cvp_au.data.bss")
#pragma data_seg(".audio_cvp_au.data")
#pragma const_seg(".audio_cvp_au.text.const")
#pragma code_seg(".audio_cvp_au.text")
#endif
/*
 ***************************************************************************
 *							Audio CVP Develop
 *
 * Brief : AU VPU algorithm integration 第三方算法集成
 * Notes :
 ***************************************************************************
 */
#include "audio_cvp.h"
#include "aec_uart_debug.h"
#include "system/includes.h"
#include "media/includes.h"
#include "effects/eq_config.h"
#include "circular_buf.h"
#include "overlay_code.h"
#include "audio_config.h"
#include "cvp_develop_node.h"
#include "sdk_config.h"
#include "multi_mic_file.h"
#include "audio_def.h"
#include "lib_h/AptFiltLib.h"
#include "lib_h/EchoSuppressLib.h"
#include "Resample_api.h"
#include "effects/audio_gain_process.h"

#if TCFG_AUDIO_DUT_ENABLE
#include "audio_dut_control.h"
#endif/*TCFG_AUDIO_DUT_ENABLE*/

#if defined(TCFG_CVP_DEVELOP_ENABLE) && (CVP_THIRD_ALGO_TYPE & CVP_AURA_ALGO_BITMAP)

#define LOG_TAG             "[AEC_USER]"
#define LOG_TAG_CONST      	AEC_USER
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"
#include "au_denoise.h"


#define AEC_CLK				(160 * 1000000L)	/*模块运行时钟(MaxFre:160MHz)*/
#define AEC_FRAME_POINTS	(256)				/*AEC处理帧长，跟mic采样长度关联*/
#define AEC_FRAME_SIZE		(AEC_FRAME_POINTS << 1)
#define AEC_VPU_CBUF_SIZE   (AEC_FRAME_POINTS * 3)
#define POST_NLP_CBUF_SIZE	(AEC_FRAME_POINTS * 3)

//*********************************************************************************//
//                                预处理配置(Pre-process Config)               	   //
//*********************************************************************************//
/*预增益配置*/
#define CVP_PRE_GAIN_ENABLE				0	  //算法处理前预加数字增益放大使能
#define CVP_PRE_GAIN                    6.f   //算法前处理数字增益（Gain = 10^(dB_diff/20))

/*AEC输入buf复用mic_adc采样buf*/
#define MIC_BULK_MAX		3

//*********************************************************************************//
//                                SRC配置						               	   //
//*********************************************************************************//
u8 const CONST_SRC_TYPE = 2; //1:软件SRC 2:硬件SRC

//*********************************************************************************//
//                                VACC VPU算法配置				               	   //
//*********************************************************************************//
#define AEC_STATE_INIT			BIT(0)	/*AEC aec task ready	*/
#define AEC_STATE_ADC			BIT(1)	/*AEC adc ready			*/
#define AEC_STATE_REF			BIT(2)	/*AEC dac ready			*/
#define AEC_STATE_CLOSE			BIT(3)	/*AEC aec task ready	*/
#define AEC_STATE_PEND			BIT(4)	/*AEC aec task delete	*/
#define AEC_STATE_SUSPEND		BIT(5)	/*AEC aec task suspend	*/
#define AEC_STATE_RESET			BIT(6)	/*AEC aec reseting		*/
#define AEC_STATE_NULL			0
#define AEC_STATE_OK			(AEC_STATE_INIT | AEC_STATE_ADC)

#define  TALK_MIC_ENABLEBIT			AEC_EN
#define  VPU_MIC_ENABLEBIT			0

#define AUDN_ALGO_ENABLE      1
#if AUDN_ALGO_ENABLE
#define AUDN_ASYNC_PROCESS    1
#if AUDN_ASYNC_PROCESS
static void audn_async_task(void *priv)
{
    while (1) {
        AuDenoise_Async_Mode();
    }
}
#endif
#endif

enum {
    COMM_CH_TALK = 0,
    COMM_CH_VPU,
    COMM_CH_TALK_POST_NLP,
    COMM_CH_MAX,
};

struct aec_file_config {
    int aec_length;
    int B;
    float ConverThr;
    float RefEngThr;
    float DT_AgressF;
};

struct nlp_file_config {
    float AggressF;
    float MinSuppress;
    float OverSuppressThr;
    float OverSuppress;
};

struct audio_aecnlp_param {
    int talk_enablebit;
    int vpu_enablebit;
    int *post_nlp_buf;
    int *post_echorunbuf;
    int *post_echotmpbuf;
    int *comm_runbuf[2];
    int *comm_tmpbuf[2];
    void *aptfiltrunbuf[2];
    void *echosprunbuf[2];
    cbuffer_t post_nlp_cbuf;
    int (*aecnlp_output_handle)(s16 *talk, s16 *vpu, s16 *ref, u16 len);		//输出回调函数
};


// 注意关系aec_length/B = 64
static struct aec_file_config aec_cfg_tbl[2] = {
    { .aec_length = 128, .B = 2, .ConverThr = 20.f, .RefEngThr = -70.f, .DT_AgressF = 5.f }, // talk
    { .aec_length = 128, .B = 2, .ConverThr = 20.f, .RefEngThr = -70.f, .DT_AgressF = 5.f }, // vpu
};

static struct nlp_file_config nlp_cfg_tbl[3] = {
    { .AggressF = -3.f, .MinSuppress = 4.f, .OverSuppress = 2.f, .OverSuppressThr = 0.02f }, // talk
    { .AggressF = -3.f, .MinSuppress = 4.f, .OverSuppress = 2.f, .OverSuppressThr = 0.02f }, // vpu
    { .AggressF = -3.f, .MinSuppress = 4.f, .OverSuppress = 2.f, .OverSuppressThr = 0.02f }, //	post nlp
};

// 后级 NLP 处理开关
const u16 CONST_POST_NLP	  = 1;
// 奥拉算法（Aura Algorithm）处理引入的延时点数
const u16 CONST_AURA_ALG_DELAY = 800;
// VPU延时
const u16 CONST_VPU_DELAY 	   = 24;

typedef struct {
    void *hw_src;
    RS_STUCT_API *api;
    u32 *sw_src_buf;
    s16 *out_data;
    u8 nch;
    u32 insr;
    u32 outsr;
    u32 outsize;
} SW_SRC_HANDLE;

struct mic_bulk {
    struct list_head entry;
    s16 *addr;
    u16 len;
    u16 used;
};

struct audio_cvp_dev {
    u8 state;
    u8 busy;
    u8 ref_busy;
    u8 indata_ok;
    u8 mic_num;					/*MIC的数量*/
    u8 output_sel;				/*数据输出通道选择*/
    u8 mic_type_map;			//multi_mic节点使能麦类型
    u8 output_way;
    u8 ref_channel;
    u8 adc_ref_en;
    u16 ref_size;
    u16 hw_delay_offset;        //硬件延时补偿
    s16 *mic;					/*主mic数据地址*/
    s16 *pFar;					/*远端参考数据地址*/
    s16 *spk_ref;				/*扬声器参考数据*/
    s16 *vpu_input_buf;			/*vpu输入缓冲区*/
    s16 *vpu_src_out_buf;		/*vpu数据做SRC后缓存buffer*/
    s16 *vpu_mic_data;			/*vpu麦数据地址*/
    s16 *vpu_src_temp_buf;		/*vpu数据tempbuffer*/
    cbuffer_t vpu_input_cbuf;   /*vpu输入环形缓冲区*/
    cbuffer_t vpu_src_out_cbuf;
    s16 out[AEC_FRAME_POINTS];	/*运算输出地址*/
    OS_SEM sem;
    struct mic_bulk in_bulk[MIC_BULK_MAX];
    struct mic_bulk ref0_bulk[MIC_BULK_MAX];
    struct list_head in_head;
    struct list_head ref0_head;
    struct audio_aecnlp_param aecnlp_param;
    u32 ref_sr;
};

struct audio_cvp_dev *cvp_dev = NULL;
static SW_SRC_HANDLE vpu_src_hdl = {0};
static spinlock_t cvp_lock;
extern void aec_code_movable_load(void);
extern void aec_code_movable_unload(void);
extern u32 usb_mic_is_running();

static int vpu_src_init(SW_SRC_HANDLE *hdl, u8 nch, u32 insample, u32 outsample)
{
    int sw_src_need_buf = 0;
    int multiple_cnt = 0;
    RS_PARA_STRUCT rs_para_obj;

    if (!hdl) {
        return -1;
    }

    memset(&rs_para_obj, 0, sizeof(RS_PARA_STRUCT));

    if (CONST_SRC_TYPE == 1) {
        if (hdl->sw_src_buf) {
            free(hdl->sw_src_buf);
            hdl->sw_src_buf = NULL;
        }
    } else if (CONST_SRC_TYPE == 2) {
        if (hdl->hw_src) {
            audio_src_base_close(hdl->hw_src);
            hdl->hw_src = NULL;
        }
        if (hdl->out_data) {
            free(hdl->out_data);
            hdl->out_data = NULL;
        }
    }

    rs_para_obj.nch = nch;
    rs_para_obj.dataTypeobj.IndataBit = 0;
    rs_para_obj.dataTypeobj.OutdataBit = 0;
    rs_para_obj.dataTypeobj.IndataInc = 1;
    rs_para_obj.dataTypeobj.OutdataInc = 1;
    rs_para_obj.dataTypeobj.Qval = 15;
    if ((insample % 8000) == 0) {
        multiple_cnt = insample / 8000;
        rs_para_obj.new_insample = 6250;
        if (outsample == 16000) {
            /* 48k / 32k / 16k -> 16k */
            rs_para_obj.new_outsample = 2080 * (6 / multiple_cnt);
        } else {
            /* 48k / 32k / 16k -> 8k */
            rs_para_obj.new_outsample = (2080 / 2) * (6 / multiple_cnt);
        }
    } else {
        multiple_cnt = insample / 11025;
        rs_para_obj.new_insample = 12000;
        if (outsample == 16000) {
            /* 44.1k / 22.05k -> 16k */
            rs_para_obj.new_outsample = (17 * 256) * (4 / multiple_cnt);
        } else {
            /* 44.1k / 22.05k -> 8k */
            rs_para_obj.new_outsample = (17 * 256 / 2) * (4 / multiple_cnt);
        }
    }
    printf("sw src, ch = %d, in = %d, out = %d\n",
           rs_para_obj.nch,
           rs_para_obj.new_insample,
           rs_para_obj.new_outsample);

    if (CONST_SRC_TYPE == 1) {
        hdl->api = get_rs16_context();
        printf("sw_src_api:0x%x\n", (int)(hdl->api));
        ASSERT(hdl->api);
        sw_src_need_buf = hdl->api->need_buf();
        printf("sw_src_buf:%d\n", sw_src_need_buf);
        hdl->sw_src_buf = (u32 *)zalloc(sw_src_need_buf);
        ASSERT(hdl->sw_src_buf, "sw_src_buf zalloc fail");
        hdl->api->open(hdl->sw_src_buf, &rs_para_obj);
    } else if (CONST_SRC_TYPE == 2) {
        u8 type = SET_RESAMPLE_TYPE(AUDIO_SAMPLE_FMT_16BIT, AUDIO_SYNC_RESAMPLE);
        hdl->hw_src = audio_src_base_open(nch, rs_para_obj.new_insample, rs_para_obj.new_outsample, type);
        hdl->outsize = (AEC_FRAME_SIZE * rs_para_obj.new_outsample / rs_para_obj.new_insample) * 11 / 10 + 16; /*设置输出比例1.1倍大小buffer,防止预设buffer不够*/
        hdl->out_data = zalloc(hdl->outsize);
        ASSERT(hdl->out_data);
        printf("hw_src success");
    }
    return 0;
}

static int vpu_src_run(SW_SRC_HANDLE *hdl, s16 *indata, u16 in_len, s16 *outdata, u16 out_len)
{
    int outlen = out_len;

    if (!hdl || !indata || !outdata || in_len == 0) {
        return 0;
    }

    if (CONST_SRC_TYPE == 1) {
        if (hdl->api && hdl->sw_src_buf) {
            outlen = hdl->api->run(hdl->sw_src_buf, indata, in_len >> 1, outdata);
            outlen = outlen << 1;
        }
        return outlen;
    } else if (CONST_SRC_TYPE == 2) {
        if (hdl->hw_src) {
            struct resample_frame in_frame = {
                .data = indata,
                .len = in_len,
            };
            struct resample_frame out_frame = {
                .data = outdata,
                .size = out_len,
            };
            audio_src_base_frame_resample(hdl->hw_src, &in_frame, &out_frame);
            return out_frame.len;
        }
        return 0;
    }
    return 0;
}

static void vpu_src_deinit(SW_SRC_HANDLE *hdl)
{
    if (!hdl) {
        return;
    }

    if (CONST_SRC_TYPE == 1) {
        if (hdl->sw_src_buf) {
            free(hdl->sw_src_buf);
            hdl->sw_src_buf = NULL;
        }
        hdl->api = NULL;
    } else if (CONST_SRC_TYPE == 2) {
        printf("[HW]ref_src_exit\n");
        if (hdl->out_data) {
            free(hdl->out_data);
            hdl->out_data = NULL;
        }
        if (hdl->hw_src) {
            audio_src_base_close(hdl->hw_src);
            hdl->hw_src = NULL;
        }
    }
    hdl = NULL;
}

void audio_aecnlp_exit(struct audio_aecnlp_param *aecnlp_param)
{
    if (!aecnlp_param) {
        return;
    }
    if (aecnlp_param->post_nlp_buf) {
        free(aecnlp_param->post_nlp_buf);
        aecnlp_param->post_nlp_buf = NULL;
    }
    if (aecnlp_param->post_echorunbuf) {
        free(aecnlp_param->post_echorunbuf);
        aecnlp_param->post_echorunbuf = NULL;
    }
    if (aecnlp_param->post_echotmpbuf) {
        free(aecnlp_param->post_echotmpbuf);
        aecnlp_param->post_echotmpbuf = NULL;
    }
    if (aecnlp_param->comm_runbuf[COMM_CH_TALK]) {
        free(aecnlp_param->comm_runbuf[COMM_CH_TALK]);
        aecnlp_param->comm_runbuf[COMM_CH_TALK] = NULL;
    }
    if (aecnlp_param->comm_tmpbuf[COMM_CH_TALK]) {
        free(aecnlp_param->comm_tmpbuf[COMM_CH_TALK]);
        aecnlp_param->comm_tmpbuf[COMM_CH_TALK] = NULL;
    }
    if (aecnlp_param->comm_runbuf[COMM_CH_VPU]) {
        free(aecnlp_param->comm_runbuf[COMM_CH_VPU]);
        aecnlp_param->comm_runbuf[COMM_CH_VPU] = NULL;
    }
    if (aecnlp_param->comm_tmpbuf[COMM_CH_VPU]) {
        free(aecnlp_param->comm_tmpbuf[COMM_CH_VPU]);
        aecnlp_param->comm_tmpbuf[COMM_CH_VPU] = NULL;
    }
    return;
}

void audio_aec_nlp_run(short *ref, short *in, short *out, int npoint)
{
    /* printf("Run:%p Tmp:%p\n", aec->post_echorunbuf,aec->post_echotmpbuf); */
    cbuf_write(&cvp_dev->aecnlp_param.post_nlp_cbuf, (u8 *)ref, npoint * sizeof(short));
    cbuf_read(&cvp_dev->aecnlp_param.post_nlp_cbuf, (u8 *)ref, npoint * sizeof(short));
    if (CONST_AEC_EXPORT) {
        aec_uart_fill(3, in, 512);
        aec_uart_fill(4, ref, 512);
    }
    EchoSuppress_Process(cvp_dev->aecnlp_param.post_echorunbuf,
                         cvp_dev->aecnlp_param.post_echotmpbuf,
                         ref,
                         in,
                         out,
                         out,
                         NULL,
                         NULL,
                         npoint);
    if (CONST_AEC_EXPORT) {
        aec_uart_fill(5, out, 512);
        aec_uart_write();
    }

}

static void audio_aec_nlp_init(struct audio_aecnlp_param *aecnlp_param, struct nlp_file_config *nlp_cfg)
{
    int post_echorunbuf = EchoSuppress_QueryBufSize();
    aecnlp_param->post_echorunbuf = zalloc(post_echorunbuf);		// 后级nlp runbuf
    int post_echotmpbuf = EchoSuppress_QueryTempBufSize();
    aecnlp_param->post_echotmpbuf = zalloc(post_echotmpbuf);		// 后级nlp tmpbuf

    /* printf("run_buf:%p size:%d tmp_buf:%p size:%d\n", aecnlp_param->post_echorunbuf, post_echorunbuf, aecnlp_param->post_echotmpbuf, post_echotmpbuf);
    printf(
    		"AggressF/100=%d MinSuppress/100=%d OverSuppressThr/100=%d OverSuppress/100=%d post_echorunbuf=%d post_echotmpbuf=%d\n",
    		(int)(nlp_cfg->AggressF * 100),
    		(int)(nlp_cfg->MinSuppress * 100),
    		(int)(nlp_cfg->OverSuppressThr * 100),
    		(int)(nlp_cfg->OverSuppress * 100),
    		post_echorunbuf,
    		post_echotmpbuf
    		); */

    EchoSuppress_Init(aecnlp_param->post_echorunbuf,
                      nlp_cfg->AggressF,
                      nlp_cfg->MinSuppress,
                      nlp_cfg->OverSuppressThr,
                      nlp_cfg->OverSuppress
                     );
}

static int audio_aec_getbufsize(struct aec_file_config *aec_cfg, int enablebit)
{
    int bufsize = 0;
    if (enablebit & AEC_EN) {
        bufsize += AptFilt_QueryBufSize(aec_cfg->aec_length, aec_cfg->B);
        printf("AptFilt_runbuf[%d]:%d\n", aec_cfg->aec_length, bufsize);
    }
    if (enablebit & NLP_EN) {
        bufsize += EchoSuppress_QueryBufSize();
        printf("EchoSuppress:%d\n", EchoSuppress_QueryBufSize());
    }
    return bufsize;
}

static int audio_aec_gettempbufsize(const struct aec_file_config *aec_cfg, int enablebit)
{

    int tmpbufsize = 0;
    if (enablebit & AEC_EN) {
        printf("AEC_tmpbuf:%d\n", AptFilt_QueryTempBufSize(aec_cfg->aec_length, aec_cfg->B));
        if (tmpbufsize < AptFilt_QueryTempBufSize(aec_cfg->aec_length, aec_cfg->B)) {
            tmpbufsize = AptFilt_QueryTempBufSize(aec_cfg->aec_length, aec_cfg->B);
        }
    }
    if (enablebit & NLP_EN) {
        printf("NLP_tmpbuf:%d\n", EchoSuppress_QueryTempBufSize());
        if (tmpbufsize < EchoSuppress_QueryTempBufSize()) {
            tmpbufsize = EchoSuppress_QueryTempBufSize();
        }
    }
    return tmpbufsize;
}

static void audio_aecnlp_init(struct audio_aecnlp_param *aecnlp_param, struct aec_file_config *aec_cfg, struct nlp_file_config *nlp_cfg,  u8 ch, int enablebit)
{
    /* printf(
        "[%d] len=%d B=%d ConverThr/100=%d RefEngThr/100=%d DT/100=%d\n",
        ch,
        aec_cfg->aec_length,
        aec_cfg->B,
        (int)(aec_cfg->ConverThr * 100),
        (int)(aec_cfg->RefEngThr * 100),
        (int)(aec_cfg->DT_AgressF * 100)
    );
    printf(
        "[%d] AggressF/100=%d MinSuppress/100=%d OverSuppressThr/100=%d OverSuppress/100=%d\n",
        ch,
        (int)(nlp_cfg->AggressF * 100),
        (int)(nlp_cfg->MinSuppress * 100),
        (int)(nlp_cfg->OverSuppressThr * 100),
        (int)(nlp_cfg->OverSuppress * 100)
    ); */
    char *pbuf = (char *)aecnlp_param->comm_runbuf[ch];
    if (enablebit & AEC_EN) {
        AptFilt_Init(pbuf, aec_cfg->aec_length, aec_cfg->B, aec_cfg->ConverThr, aec_cfg->RefEngThr, aec_cfg->DT_AgressF);
        aecnlp_param->aptfiltrunbuf[ch] = pbuf;
        pbuf += AptFilt_QueryBufSize(aec_cfg->aec_length, aec_cfg->B);
    }
    if (enablebit & NLP_EN) {
        EchoSuppress_Init(pbuf,
                          nlp_cfg->AggressF,
                          nlp_cfg->MinSuppress,
                          nlp_cfg->OverSuppressThr,
                          nlp_cfg->OverSuppress);
        aecnlp_param->echosprunbuf[ch] = pbuf;
        pbuf += EchoSuppress_QueryBufSize();
    }
    /* printf("aptfiltrunbuf[%d]:%p echosprunbuf[%d]:%p\n", ch, aecnlp_param->aptfiltrunbuf[ch], ch, aecnlp_param->echosprunbuf[ch]); */
}

static int audio_aec_commproc_buf_init(struct audio_aecnlp_param *aecnlp_param, u8 ch, int enablebit, char *name)
{
    int runbuf_size;
    int tmpbuf_size;

    if (!aecnlp_param) {
        printf("cvp_commproc_buf_init: invalid param\n");
        return -1;
    }

    if (enablebit == 0) {
        printf("%s channel not enabled\n", name);
        aecnlp_param->comm_runbuf[ch] = NULL;
        aecnlp_param->comm_tmpbuf[ch] = NULL;
        return 0;
    }

    runbuf_size = audio_aec_getbufsize(&aec_cfg_tbl[ch], enablebit);
    aecnlp_param->comm_runbuf[ch] = zalloc(runbuf_size);
    if (!aecnlp_param->comm_runbuf[ch]) {
        printf("%s runbuf alloc fail, size:%d\n", name, runbuf_size);
        return -1;
    }

    printf("%s runbuf_size:%d addr:%p enablebit:0x%x\n",
           name,
           runbuf_size,
           aecnlp_param->comm_runbuf[ch],
           enablebit);

    tmpbuf_size = audio_aec_gettempbufsize(&aec_cfg_tbl[ch], enablebit);
    aecnlp_param->comm_tmpbuf[ch] = zalloc(tmpbuf_size);
    if (!aecnlp_param->comm_tmpbuf[ch]) {
        printf("%s tmpbuf alloc fail, size:%d\n", name, tmpbuf_size);
        free(aecnlp_param->comm_runbuf[ch]);
        aecnlp_param->comm_runbuf[ch] = NULL;
        return -1;
    }

    printf("%s tmpbuf_size:%d addr:%p enablebit:0x%x\n",
           name,
           tmpbuf_size,
           aecnlp_param->comm_tmpbuf[ch],
           enablebit);

    audio_aecnlp_init(&cvp_dev->aecnlp_param, &aec_cfg_tbl[ch], &nlp_cfg_tbl[ch], ch, enablebit);

    return 0;
}

static int audio_aecnlp_output(s16 *talk, s16 *vpu, s16 *ref, u16 len)
{
    int ret_val = 0;
    int frame_points = len / sizeof(short);

#if AUDN_ALGO_ENABLE
#if AUDN_ASYNC_PROCESS
    /* printf("talk %d %d %d  ref %d %d %d frame_points %d", talk[0],talk[1], talk[2], ref[0], ref[1],ref[2], frame_points); */
    ret_val = AuDenoise_Async_Frame(talk, vpu, ref, (uint32_t)frame_points, (int16_t *)talk, (uint32_t *)&frame_points, 1);
#else
    ret_val = AuDenoise_Sync_Frame(talk, vpu, ref, (uint32_t)frame_points, (int16_t *)talk, (uint32_t *)&frame_points, 1);
#endif
    /* printf("denoise_time:%d %d\n", AuDenoise_Info()->mode_time, AuDenoise_Info()->denoise_time); */
    if (ret_val) {
        return -1;
    }
#endif
    audio_aec_nlp_run(ref, talk, talk, frame_points); //post nlp

    return cvp_dev_node_output_handle(talk, len);
}

static int audio_aecnlp_process(struct audio_aecnlp_param *aecnlp_param, short *near, short *far, short *out, int npoint, u8 ch, int enablebit)
{
    if ((enablebit & (AEC_EN | NLP_EN)) == 0) {
        memcpy(out, near, npoint * sizeof(short));
        return npoint;
    }
    int ret = 0;
    int nOut = 0;
    int is_aec_converge = 0;
    if (enablebit & AEC_EN) {
        AptFilt_Process(aecnlp_param->aptfiltrunbuf[ch],
                        aecnlp_param->comm_tmpbuf[ch],
                        far,
                        near,
                        out,
                        npoint);
    } else {
        memcpy(out, near, npoint * sizeof(short));
    }

    if (enablebit & NLP_EN) {
        EchoSuppress_Process(aecnlp_param->echosprunbuf[ch],
                             aecnlp_param->comm_tmpbuf[ch],
                             far,
                             near,
                             out,
                             out,
                             NULL,
                             NULL,
                             npoint);
    }

    //memcpy(out, aec_data_temp, npoint * sizeof(short));

    return npoint;
}

/*
 *跟踪系统内存使用情况:physics memory size xxxx bytes
 *正常的系统运行过程，应该至少有3k bytes的剩余空间给到系统调度开销
 */
static void sys_memory_trace(void)
{
    static int cnt = 0;
    if (cnt++ > 200) {
        cnt = 0;
        mem_stats();
    }
}

static int audio_cvp_develop_run(struct audio_aecnlp_param *aecnlp_param, s16 *near, s16 *ref, s16 *out, u16 points)
{
    int out_size = 0;

    audio_aecnlp_process(aecnlp_param, near, ref, out, points, COMM_CH_TALK, aecnlp_param->talk_enablebit); // 只对talk做回音消除

#if TCFG_AUDIO_DUT_ENABLE
    switch (cvp_dev->output_sel) {
    case CVP_OUTPUT_SEL_TALK_MIC:
        memcpy(out, near, (points << 1));  // TALK_MIC
        break;
    case CVP_OUTPUT_SEL_VPU:
        memcpy(out, out, (points << 1));  // VPU
        break;
    default:
        break;
    }
#endif
    out_size =  points << 1;
    sys_memory_trace();
    return out_size;
}

static void audio_cvp_develop_task(void *priv)
{
    printf("==Aura VPU ALGO Task==\n");
    struct mic_bulk *bulk = NULL;
    struct mic_bulk *ref0_bulk = NULL;
    struct mic_bulk *inref_bulk = NULL;
    u8 pend = 1;
    int slen = 0;
    while (1) {
        if (pend) {
            os_sem_pend(&cvp_dev->sem, 0);
        }
        pend = 1;
        if ((cvp_dev->state == AEC_STATE_OK) &&
            (!list_empty(&cvp_dev->in_head)) &&
            (!list_empty(&cvp_dev->ref0_head))) {
            if (cvp_dev->state != AEC_STATE_OK) {
                g_printf("aec_state err:%x\n", cvp_dev->state);
                continue;
            }

            cvp_dev->busy = 1;
            pend = 0;

            if (cbuf_get_data_len(&cvp_dev->vpu_input_cbuf) >= AEC_FRAME_SIZE) {
                cbuf_read(&cvp_dev->vpu_input_cbuf, cvp_dev->vpu_src_temp_buf, AEC_FRAME_SIZE);
            } else {
                continue;
            }

            if (CONST_SRC_TYPE == 1) {
                slen = vpu_src_run(&vpu_src_hdl, cvp_dev->vpu_src_temp_buf, AEC_FRAME_SIZE, cvp_dev->vpu_src_temp_buf, 0);
                if (0 == cbuf_write(&cvp_dev->vpu_src_out_cbuf, cvp_dev->vpu_src_temp_buf, slen)) {
                    printf("vpu run data_1 wfail:%d\n", slen);
                }
            } else if (CONST_SRC_TYPE == 2) {
                slen = vpu_src_run(&vpu_src_hdl, cvp_dev->vpu_src_temp_buf, AEC_FRAME_SIZE, vpu_src_hdl.out_data, vpu_src_hdl.outsize);
                if (0 == cbuf_write(&cvp_dev->vpu_src_out_cbuf, vpu_src_hdl.out_data, slen)) {
                    printf("vpu run data_2 wfail:%d\n", slen);
                }
            }

            /*获取vpu mic数据*/
            if (cbuf_get_data_len(&cvp_dev->vpu_src_out_cbuf) >= AEC_FRAME_SIZE) {
                cbuf_read(&cvp_dev->vpu_src_out_cbuf, cvp_dev->vpu_mic_data, AEC_FRAME_SIZE);
            } else {
                continue;
            }

            spin_lock(&cvp_lock);
            /*获取talk mic数据*/
            bulk = list_first_entry(&cvp_dev->in_head, struct mic_bulk, entry);
            list_del(&bulk->entry);
            cvp_dev->mic = (s16 *)bulk->addr;

            /* 获取远端参考数据 */
            ref0_bulk = list_first_entry(&cvp_dev->ref0_head, struct mic_bulk, entry);
            list_del(&ref0_bulk->entry);
            cvp_dev->pFar = (s16 *)ref0_bulk->addr;

            spin_unlock(&cvp_lock);

            int rlen = cvp_dev->ref_size;

            if (cvp_dev->ref_channel == 2) {
                for (int i = 0; i < rlen / 4; i++) {
                    cvp_dev->pFar[i] = (short)(((int)cvp_dev->pFar[i * 2] + (int)cvp_dev->pFar[i * 2 + 1]) >> 1);
                }
                rlen = rlen >> 1;
            }

            if (CONST_AEC_EXPORT) {
                aec_uart_fill(0, cvp_dev->mic, 512);
                aec_uart_fill(1, cvp_dev->pFar, 512);
                aec_uart_fill(2, cvp_dev->vpu_mic_data, 512);
            }

            int out_len = audio_cvp_develop_run(&cvp_dev->aecnlp_param, cvp_dev->mic, cvp_dev->pFar, cvp_dev->out, AEC_FRAME_POINTS);

            cvp_dev->aecnlp_param.aecnlp_output_handle(cvp_dev->out, cvp_dev->vpu_mic_data, cvp_dev->pFar, out_len);

            bulk->used = 0;
            ref0_bulk->used = 0;
            cvp_dev->busy = 0;
        }
    }
}

__CVP_BANK_CODE
int audio_cvp_develop_open(struct audio_aec_init_param_t *init_param, s16 enablebit, int (*out_hdl)(s16 *data, u16 len))
{
    printf("audio_aec_init,sr = %d\n", init_param->sample_rate);
    s16 sample_rate = init_param->sample_rate;
    u32 ref_sr = init_param->ref_sr;
    mem_stats();
    if (cvp_dev) {
        printf("audio aec is already open!\n");
        return -1;
    }
    overlay_load_code(OVERLAY_AEC);
    aec_code_movable_load();

    cvp_dev = zalloc(sizeof(struct audio_cvp_dev));
    printf("cvp_dev size:%ld\n", sizeof(struct audio_cvp_dev));
    /* clk_set("sys", AEC_CLK); */

    spin_lock_init(&cvp_lock);

    cvp_dev->mic_num = init_param->mic_num;

#if TCFG_AUDIO_DUT_ENABLE
    cvp_dev->output_sel = CVP_OUTPUT_SEL_DEFAULT;
#endif/*TCFG_AUDIO_DUT_ENABLE*/

    /*初始化dac read的资源*/
    audio_dac_read_init();

    cvp_dev->ref_channel = 1;

    if (ref_sr) {
        cvp_dev->ref_sr  = ref_sr;
    } else {
        cvp_dev->ref_sr  = usb_mic_is_running();
    }
    if (cvp_dev->ref_sr == 0) {
        if (TCFG_ESCO_DL_CVSD_SR_USE_16K && (sample_rate == 8000)) {
            cvp_dev->ref_sr = 16000;	//CVSD 下行为16K
        } else {
            cvp_dev->ref_sr = sample_rate;
        }
    }
    /* 软回采的参考数据来自DAC回采,而DAC的采样率是下行流在jlstream任务里异步设置的:
     * 上层(le_audio_recorder/esco_recoder)在 open 时读到并传下来的,可能还是上一个
     * 音频流(提示音/音乐)的残留值(如全局44.1K)。
     * 此刻下行已经把DAC的采样率定下来了,所以在这里做二次检查:
     */
#if !TCFG_AUDIO_SIDETONE_ENABLE
    if (cvp_dev->adc_ref_en == 0) {
        cvp_dev->ref_sr = audio_cvp_ref_sr_by_out_node(cvp_dev->ref_sr, sample_rate);
    }
#endif

    cvp_dev->aecnlp_param.aecnlp_output_handle = audio_aecnlp_output;

    cvp_dev->aecnlp_param.talk_enablebit = TALK_MIC_ENABLEBIT;

    cvp_dev->aecnlp_param.vpu_enablebit  = VPU_MIC_ENABLEBIT;

    /*不支持参考数据和输入数据不成倍数关系的运算*/
    if (cvp_dev->ref_sr % sample_rate) {
        printf("AEC error: ref_sr:%d,in_sr:%d\n", cvp_dev->ref_sr, sample_rate);
        return -ENOEXEC;
    }

    /*根据清晰语音处理模块配置，配置相应的系统时钟*/
    if (sample_rate == 16000) {
        /*宽带wide-band*/
        cvp_dev->hw_delay_offset = audio_dac_hw_delay_query(16000);
    } else {
        /*窄带narrow-band*/
        cvp_dev->hw_delay_offset = audio_dac_hw_delay_query(8000);
    }

    if (cvp_dev->ref_channel != 2) {
        cvp_dev->ref_channel = 1;
    }

    INIT_LIST_HEAD(&cvp_dev->in_head);
    INIT_LIST_HEAD(&cvp_dev->ref0_head);

    /*adc回采参考数据时，复用adc的buf*/
    cvp_dev->ref_size = AEC_FRAME_POINTS * sizeof(short) * (cvp_dev->ref_sr / sample_rate) * cvp_dev->ref_channel;
    printf("aec ref_size:%d\n", cvp_dev->ref_size);

    cvp_dev->spk_ref = zalloc(cvp_dev->ref_size * MIC_BULK_MAX);

#if TCFG_MULTI_MIC_NODE_ENABLE
    cvp_dev->mic_type_map = multi_mic_get_mic_type_map();
    printf("multi_mic enable %d\n", cvp_dev->mic_type_map);
    if (cvp_dev->mic_type_map > 0) {
        /* 不支持 TDM 与 I2S 同时使能 */
        if ((cvp_dev->mic_type_map & MULTI_MIC_IIS) && (cvp_dev->mic_type_map & MULTI_MIC_TDM)) {
            ASSERT(0, "MULTI_MIC does not support enabling TDM and I2S simultaneously");
        }
        /* 非模拟麦场景下，存在 I2S或者TDM 输入，则申请cbuf */
        if ((cvp_dev->mic_type_map & MULTI_MIC_IIS) || (cvp_dev->mic_type_map & MULTI_MIC_TDM)) {
            int ref_len = AEC_FRAME_POINTS * sizeof(short) + 20;
            cvp_dev->vpu_src_temp_buf  = zalloc(ref_len);
            cvp_dev->vpu_mic_data  = zalloc(AEC_FRAME_POINTS * sizeof(short));
            u16 inref_len = AEC_VPU_CBUF_SIZE * sizeof(short);
            cvp_dev->vpu_input_buf = zalloc(inref_len);
            if (cvp_dev->vpu_input_buf) {
                cbuf_init(&cvp_dev->vpu_input_cbuf, cvp_dev->vpu_input_buf, inref_len);
            } else {
                printf("vpu_input_cbuf allocation failed\n");
            }
            cvp_dev->vpu_src_out_buf = zalloc(inref_len);
            if (cvp_dev->vpu_src_out_buf) {
                cbuf_init(&cvp_dev->vpu_src_out_cbuf, cvp_dev->vpu_src_out_buf, inref_len);
                cbuf_write_updata(&cvp_dev->vpu_src_out_cbuf, CONST_VPU_DELAY * sizeof(short));
            } else {
                printf("vpu_src_out_cbuf allocation failed\n");
            }
        }
    }
#endif

#if AUDN_ALGO_ENABLE
#if AUDN_ASYNC_PROCESS
    int ret = AuDenoise_Async_Init();
    if (ret) {
        printf("AuDenoise_Async_Init failed\n");
        return -1;
    }
    task_create(audn_async_task, NULL, "audn_async_task");
#else
    ret = AuDenoise_Sync_Init();
    if (ret) {
        printf("AuDenoise_Sync_Init failed\n");
        return -1;
    }
#endif
#endif

    if (audio_aec_commproc_buf_init(&cvp_dev->aecnlp_param, COMM_CH_TALK, cvp_dev->aecnlp_param.talk_enablebit, "TALK") != 0) {
        return -1;
    }

    if (audio_aec_commproc_buf_init(&cvp_dev->aecnlp_param, COMM_CH_VPU, cvp_dev->aecnlp_param.vpu_enablebit, "VPU") != 0) {
        return -1;
    }

    if (CONST_POST_NLP) {
        cvp_dev->aecnlp_param.post_nlp_buf = zalloc((POST_NLP_CBUF_SIZE + CONST_AURA_ALG_DELAY) * sizeof(short));
        cbuf_init(&cvp_dev->aecnlp_param.post_nlp_cbuf, cvp_dev->aecnlp_param.post_nlp_buf, (POST_NLP_CBUF_SIZE + CONST_AURA_ALG_DELAY) * sizeof(short));
        cbuf_write_updata(&cvp_dev->aecnlp_param.post_nlp_cbuf, CONST_AURA_ALG_DELAY * sizeof(short));
        audio_aec_nlp_init(&cvp_dev->aecnlp_param, &nlp_cfg_tbl[COMM_CH_TALK_POST_NLP]);
    }

    os_sem_create(&cvp_dev->sem, 0);
    task_create(audio_cvp_develop_task, NULL, "aec");

    audio_dac_read_reset();

    if (cvp_dev->state & AEC_STATE_SUSPEND) {
        cvp_dev->state = AEC_STATE_INIT | AEC_STATE_SUSPEND;
    } else {
        cvp_dev->state = AEC_STATE_INIT;
    }
    if (CONST_AEC_EXPORT) {
        aec_uart_open(6, 512);
    }

    vpu_src_init(&vpu_src_hdl, 1, sample_rate, sample_rate);

#if TCFG_AUDIO_DUT_ENABLE
    audio_dut_cvp_control_check();    //产测命令控制检查
#endif
    mem_stats();
    printf("aec init ok,state=%x\n", cvp_dev->state);
    return 0;
}

__CVP_BANK_CODE
int audio_cvp_develop_init(struct audio_aec_init_param_t *init_param)
{
    return audio_cvp_develop_open(init_param, -1, NULL);
}

__CVP_BANK_CODE
void audio_cvp_develop_close(void)
{
    printf("audio_aec_close:%x", (u32)cvp_dev);
#if AUDN_ALGO_ENABLE
#if AUDN_ASYNC_PROCESS
    task_kill("audn_async_task");
    AuDenoise_Async_Deinit();
#else
    AuDenoise_Sync_Deinit();
#endif
#endif
    printf("aec_exit,state = %x\n", cvp_dev->state);
    if (cvp_dev->state & AEC_STATE_INIT) {
        /* 先设置state为0，防止其他函数继续访问资源 */
        cvp_dev->state = 0;//AEC_STATE_CLOSE;
        printf("aec_task wait idle:%d,%d\n", cvp_dev->busy, cvp_dev->ref_busy);
        while (cvp_dev->busy || (cvp_dev->ref_busy)) {
            putchar('w');
            os_time_dly(2);
        }
    }
    task_kill("aec");

    /* 等待一段时间，确保所有中断和回调函数完成执行 */
    os_time_dly(20);

    /*spin_lock里面不能调用引起系统调度的函数，例如os_time_dly*/
    spin_lock(&cvp_lock);
    if (cvp_dev) {
        if (cvp_dev->spk_ref) {
            free(cvp_dev->spk_ref);
            cvp_dev->spk_ref = NULL;
        }
        if (cvp_dev->vpu_input_buf) {
            free(cvp_dev->vpu_input_buf);
            cvp_dev->vpu_input_buf = NULL;
        }
        if (cvp_dev->vpu_src_out_buf) {
            free(cvp_dev->vpu_src_out_buf);
            cvp_dev->vpu_src_out_buf = NULL;
        }
        if (cvp_dev->vpu_mic_data) {
            free(cvp_dev->vpu_mic_data);
            cvp_dev->vpu_mic_data = NULL;
        }
        if (cvp_dev->vpu_src_temp_buf) {
            free(cvp_dev->vpu_src_temp_buf);
            cvp_dev->vpu_src_temp_buf = NULL;
        }
        audio_aecnlp_exit(&cvp_dev->aecnlp_param);
        free(cvp_dev);
        cvp_dev = NULL;
    }
    vpu_src_deinit(&vpu_src_hdl);
    spin_unlock(&cvp_lock);

    audio_dac_read_exit();
    if (CONST_AEC_EXPORT) {
        aec_uart_close();
    }


    aec_code_movable_unload();
    printf("audio_aec_close succ\n");
}

u8 audio_cvp_develop_status(void)
{
    if (cvp_dev) {
        return cvp_dev->state;
    }
    return 0;
}


/* dump数据量debug */
void dump_list(char *name)
{
    int count_head = 0;
    int count_ref0 = 0;
    struct mic_bulk *bulk, *n;
    list_for_each_entry_safe(bulk, n, &cvp_dev->in_head, entry) {
        count_head++;
    }
    list_for_each_entry_safe(bulk, n, &cvp_dev->ref0_head, entry) {
        count_ref0++;
    }
    printf("[%s] [talk: %d  spk: %d \n", name, count_head, count_ref0);

}


int cvp_develop_read_ref_data_base(void)
{
    u16 rlen = -1;
    u8 i;
    int err = 0;
    if (cvp_dev == NULL) {
        return 0;
    }
    if (cvp_dev->state == 0) {
        return 0;
    }
    for (i = 0; i < MIC_BULK_MAX; i++) {
        if (cvp_dev->ref0_bulk[i].used == 0) {
            rlen = audio_dac_read(cvp_dev->hw_delay_offset,
                                  cvp_dev->spk_ref + ((cvp_dev->ref_size >> 1) * i),
                                  cvp_dev->ref_size / cvp_dev->ref_channel,
                                  cvp_dev->ref_channel);
            break;
        }
    }
    if (i < MIC_BULK_MAX) {
        //AEC_D("bulk:%d-%d\n",i,len);
        cvp_dev->ref0_bulk[i].addr = (cvp_dev->spk_ref + ((cvp_dev->ref_size >> 1) * i));
        cvp_dev->ref0_bulk[i].used = 0x55;
        cvp_dev->ref0_bulk[i].len = rlen;
        list_add_tail(&cvp_dev->ref0_bulk[i].entry, &cvp_dev->ref0_head);
        /* dump_list("dac"); */
    } else {
        /* dump_list("DAC"); */
        printf(">>>far_in_full\n");
        /*align reset*/
        struct mic_bulk *bulk;
        list_for_each_entry(bulk, &cvp_dev->ref0_head, entry) {
            bulk->used = 0;
            __list_del_entry(&bulk->entry);
        }
        return -1;
    }
    return rlen;
}

int cvp_develop_read_ref_data(void)
{
    spin_lock(&cvp_lock);
    int ret = cvp_develop_read_ref_data_base();
    spin_unlock(&cvp_lock);
    return ret;
}

void audio_cvp_develop_lock()
{
    spin_lock(&cvp_lock);
}

void audio_cvp_develop_unlock()
{
    spin_unlock(&cvp_lock);
}

void audio_cvp_develop_talk_data_push(s16 *buf, u16 len)
{
    int i = 0;
    if (cvp_dev == NULL) {
        return;
    }

    cvp_dev->state |= AEC_STATE_ADC;
    if (cvp_dev->state != AEC_STATE_OK) {
        return;
    }
    cvp_dev->indata_ok = 1;

    for (i = 0; i < MIC_BULK_MAX; i++) {
        if (cvp_dev->in_bulk[i].used == 0) {
            break;
        }
    }

    if (i < MIC_BULK_MAX) {
        cvp_dev->in_bulk[i].addr = buf;
        cvp_dev->in_bulk[i].used = 0x55;
        cvp_dev->in_bulk[i].len = len;
        list_add_tail(&cvp_dev->in_bulk[i].entry, &cvp_dev->in_head);
        /* dump_list("talk"); */
    } else {
        /* dump_list("TALK"); */
        printf(">>>aec_in_full\n");
        /*align reset*/
        if (cvp_dev->output_way == 0) {
            audio_dac_read_reset();
        }
        struct mic_bulk *bulk;
        list_for_each_entry(bulk, &cvp_dev->in_head, entry) {
            bulk->used = 0;
            __list_del_entry(&bulk->entry);
        }
        return;
    }
    os_sem_set(&cvp_dev->sem, 0);
    os_sem_post(&cvp_dev->sem);
}

void audio_cvp_develop_ff_data_push(s16 *buf, u16 len)
{

}


void audio_cvp_develop_fb_data_push(s16 *buf, u16 len)
{

}


void audio_cvp_develop_vpu_data_push(s16 *buf, u16 len)
{

}

/* 多麦的数字VPU(TDM/I2S)参考mic数据输入 */
void audio_cvp_develop_tdm_iis_data_push(s16 *data, u16 len)
{
    /* printf("%d %d %d\n", data[0], data[1], len); */
    if (cvp_dev == NULL) {
        return;
    }

    /* 再次检查aec状态，避免在退出过程中访问 */
    /* if(cvp_dev->state == 0 || !cvp_dev->indata_ok){ */
    if (cvp_dev->state == 0) {
        return;
    }

    if (0 == cbuf_write(&cvp_dev->vpu_input_cbuf, data, len)) {
        printf("vpu data wfail:%d\n", len);
    }

    /* printf("vpu data: %d %d\n", cbuf_get_data_len(&cvp_dev->vpu_input_cbuf), cvp_dev->state); */

}

void audio_cvp_develop_output_sel(CVP_OUTPUT_ENUM sel, u8 agc)
{
    if (cvp_dev) {
        cvp_dev->output_sel = sel;
    }
}

const struct cvp_node_ops cvp_develop_node_ops = {
    .aec_status = audio_cvp_develop_status,
    .read_ref_data = cvp_develop_read_ref_data,
};

#endif /*TCFG_CVP_DEVELOP_ENABLE*/
