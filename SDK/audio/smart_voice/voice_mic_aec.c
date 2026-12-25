#include "voice_mic_aec.h"
#include "app_config.h"
#include "overlay_code.h"
#include "media/media_memory.h"

extern void aec_code_movable_load(void);
extern void aec_code_movable_unload(void);

struct voice_mic_aec {
    OS_MUTEX mutex;
    void *run_buf;
    void *tmp_buf;
    void *nlp_run_buf;
    void *nlp_tmp_buf;
#if VOICE_MIC_AEC_DELAY_EST_ENABLE
    void *tde_run_buf;
    void *tde_tmp_buf;
    int tde_delay; //最近一次延时估计结果(samples)，无效时为DelayEstimate_InvalidDelay
#endif
    int enablebit;
    int M; //AEC滤波器长度，open时缓存，update沿用
    int B; //AEC块大小，open时缓存，update沿用
};

#if VOICE_MIC_AEC_DELAY_EST_ENABLE
//延时估计参数（编译期常量）
#define VOICE_MIC_AEC_TDE_IS_WIDEBAND     1         //16k宽带
#define VOICE_MIC_AEC_TDE_ENG_THR         (-80.0f)  //能量门限(dB)
#define VOICE_MIC_AEC_TDE_VALID_THR       16        //有效判定阈值
#define VOICE_MIC_AEC_TDE_LEN_MODE        DERM1024  //最大延时长度档位(1024点)
#endif

//申请AEC运行/临时缓冲区，失败时释放已申请资源并置NULL，返回-1
static int voice_mic_aec_alloc(struct voice_mic_aec *hdl)
{
    int buf_size = AptFilt_QueryBufSize(hdl->M, hdl->B);
    int tmp_buf_size = AptFilt_QueryTempBufSize(hdl->M, hdl->B);

    printf("voice_mic_aec buf_size %d, tmp_buf_size %d\n", buf_size, tmp_buf_size);
    hdl->run_buf = media_malloc(AUD_MODULE_VOICE_MIC_AEC, buf_size);
    hdl->tmp_buf = media_malloc(AUD_MODULE_VOICE_MIC_AEC, tmp_buf_size);
    if (!hdl->run_buf || !hdl->tmp_buf) {
        if (hdl->run_buf) {
            media_free(hdl->run_buf);
            hdl->run_buf = NULL;
        }
        if (hdl->tmp_buf) {
            media_free(hdl->tmp_buf);
            hdl->tmp_buf = NULL;
        }
        return -1;
    }

    return 0;
}

//申请NLP运行/临时缓冲区，失败时释放已申请资源并置NULL，返回-1
static int voice_mic_nlp_alloc(struct voice_mic_aec *hdl)
{
    int buf_size = EchoSuppress_QueryBufSize();
    int tmp_buf_size = EchoSuppress_QueryTempBufSize();

    printf("voice_mic_nlp buf_size %d, tmp_buf_size %d\n", buf_size, tmp_buf_size);
    hdl->nlp_run_buf = media_malloc(AUD_MODULE_VOICE_MIC_AEC, buf_size);
    hdl->nlp_tmp_buf = media_malloc(AUD_MODULE_VOICE_MIC_AEC, tmp_buf_size);
    if (!hdl->nlp_run_buf || !hdl->nlp_tmp_buf) {
        if (hdl->nlp_run_buf) {
            media_free(hdl->nlp_run_buf);
            hdl->nlp_run_buf = NULL;
        }
        if (hdl->nlp_tmp_buf) {
            media_free(hdl->nlp_tmp_buf);
            hdl->nlp_tmp_buf = NULL;
        }
        return -1;
    }

    return 0;
}

#if VOICE_MIC_AEC_DELAY_EST_ENABLE
//申请延时估计运行/临时缓冲区，失败时释放已申请资源并置NULL，返回-1
static int voice_mic_tde_alloc(struct voice_mic_aec *hdl)
{
    int buf_size = DelayEstimateVL_QueryBufSize(VOICE_MIC_AEC_TDE_IS_WIDEBAND, VOICE_MIC_AEC_TDE_LEN_MODE);
    int tmp_buf_size = DelayEstimateVL_QueryTempBufSize(VOICE_MIC_AEC_TDE_LEN_MODE);

    printf("voice_mic_tde buf_size %d, tmp_buf_size %d\n", buf_size, tmp_buf_size);
    hdl->tde_run_buf = media_malloc(AUD_MODULE_VOICE_MIC_AEC, buf_size);
    hdl->tde_tmp_buf = media_malloc(AUD_MODULE_VOICE_MIC_AEC, tmp_buf_size);
    if (!hdl->tde_run_buf || !hdl->tde_tmp_buf) {
        if (hdl->tde_run_buf) {
            media_free(hdl->tde_run_buf);
            hdl->tde_run_buf = NULL;
        }
        if (hdl->tde_tmp_buf) {
            media_free(hdl->tde_tmp_buf);
            hdl->tde_tmp_buf = NULL;
        }
        return -1;
    }

    return 0;
}
#endif

void *voice_mic_aec_open(struct voice_mic_aec_open_param *param)
{
    if (!param) {
        return NULL;
    }
    if (!((param->enablebit & AEC_EN) || (param->enablebit & NLP_EN))) {
        return NULL;
    }

    struct voice_mic_aec *hdl = media_malloc(AUD_MODULE_VOICE_MIC_AEC, sizeof(struct voice_mic_aec));
    if (!hdl) {
        return NULL;
    }
    hdl->enablebit = param->enablebit;
    hdl->M = param->M;
    hdl->B = param->B;

    os_mutex_create(&hdl->mutex);

    overlay_load_code(OVERLAY_AEC);
    aec_code_movable_load();

    //AEC
    if (hdl->enablebit & AEC_EN) {
        if (voice_mic_aec_alloc(hdl) != 0) {
            voice_mic_aec_close(hdl);
            return NULL;
        }
        AptFilt_Init(hdl->run_buf, hdl->M, hdl->B, param->ConverThr, param->RefEngThr, param->DT_AggressiveFactor);
    }

    //NLP
    if (hdl->enablebit & NLP_EN) {
        if (voice_mic_nlp_alloc(hdl) != 0) {
            voice_mic_aec_close(hdl);
            return NULL;
        }
        EchoSuppress_Init(hdl->nlp_run_buf, param->AggressFactor, param->minSuppress, param->OverSuppressThr, param->OverSuppress);
    }

#if VOICE_MIC_AEC_DELAY_EST_ENABLE
    //延时估计
    if (voice_mic_tde_alloc(hdl) != 0) {
        voice_mic_aec_close(hdl);
        return NULL;
    }
    DelayEstimateVL_Init(hdl->tde_run_buf, VOICE_MIC_AEC_TDE_IS_WIDEBAND,
                         VOICE_MIC_AEC_TDE_ENG_THR, VOICE_MIC_AEC_TDE_VALID_THR,
                         VOICE_MIC_AEC_TDE_LEN_MODE);
    hdl->tde_delay = DelayEstimate_InvalidDelay;
#endif

    return hdl;
}

void voice_mic_aec_close(void *_hdl)
{
    struct voice_mic_aec *hdl = (struct voice_mic_aec *)_hdl;

    if (!hdl) {
        return;
    }

    os_mutex_pend(&hdl->mutex, 0);

    if (hdl->run_buf) {
        media_free(hdl->run_buf);
        hdl->run_buf = NULL;
    }
    if (hdl->tmp_buf) {
        media_free(hdl->tmp_buf);
        hdl->tmp_buf = NULL;
    }
    if (hdl->nlp_run_buf) {
        media_free(hdl->nlp_run_buf);
        hdl->nlp_run_buf = NULL;
    }
    if (hdl->nlp_tmp_buf) {
        media_free(hdl->nlp_tmp_buf);
        hdl->nlp_tmp_buf = NULL;
    }
#if VOICE_MIC_AEC_DELAY_EST_ENABLE
    if (hdl->tde_run_buf) {
        media_free(hdl->tde_run_buf);
        hdl->tde_run_buf = NULL;
    }
    if (hdl->tde_tmp_buf) {
        media_free(hdl->tde_tmp_buf);
        hdl->tde_tmp_buf = NULL;
    }
#endif

    aec_code_movable_unload();

    os_mutex_post(&hdl->mutex);
    os_mutex_del(&hdl->mutex, 0);
    media_free(hdl);
}

//in out不可同地址
void voice_mic_aec_run(void *_hdl, void *in, void *out, void *ref, int len)
{
    struct voice_mic_aec *hdl = (struct voice_mic_aec *)_hdl;

    if (!hdl) {
        return;
    }

    os_mutex_pend(&hdl->mutex, 0);

    if (!((hdl->enablebit & AEC_EN) || (hdl->enablebit & NLP_EN))) {
        memcpy(out, in, len);
        os_mutex_post(&hdl->mutex);
        return;
    }

    ASSERT(len == 512); //传入数据长度检查

#if VOICE_MIC_AEC_DELAY_EST_ENABLE
    //延时估计：far=ref，near=in，结果存入tde_delay供外部查询
    if (hdl->tde_run_buf && hdl->tde_tmp_buf) {

        hdl->tde_delay = DelayEstimateVL_Process(hdl->tde_run_buf, hdl->tde_tmp_buf,
                         (short *)ref, (short *)in, len / 2);
    }
#endif

    if (hdl->enablebit & AEC_EN) {
        if (!hdl->run_buf || !hdl->tmp_buf) {
            os_mutex_post(&hdl->mutex);
            return;
        }
        AptFilt_Process(hdl->run_buf, hdl->tmp_buf, ref, in, out, len / 2);
    } else {
        memcpy(out, in, len); //输出拷贝输入数据，NLP的ERROR需要用到
    }

    if (hdl->enablebit & NLP_EN) {
        if (!hdl->nlp_run_buf || !hdl->nlp_tmp_buf) {
            os_mutex_post(&hdl->mutex);
            return;
        }
        EchoSuppress_Process(hdl->nlp_run_buf, hdl->nlp_tmp_buf, ref, in, out, out, NULL, NULL, len / 2);
    }

    os_mutex_post(&hdl->mutex);
}

void voice_mic_aec_update(void *_hdl, struct voice_mic_aec_open_param *param)
{
    struct voice_mic_aec *hdl = (struct voice_mic_aec *)_hdl;
    int enablebit;

    if (!hdl || !param) {
        return;
    }

    os_mutex_pend(&hdl->mutex, 0);

    enablebit = param->enablebit & (AEC_EN | NLP_EN);

    //AEC
    if (enablebit & AEC_EN) {
        if (!hdl->run_buf && voice_mic_aec_alloc(hdl) != 0) {
            enablebit &= ~AEC_EN; //申请失败，保持AEC关闭
        }
        if (hdl->run_buf) {
            AptFilt_Init(hdl->run_buf, hdl->M, hdl->B,
                         param->ConverThr, param->RefEngThr, param->DT_AggressiveFactor);
        }
    } else if (hdl->run_buf) {
        media_free(hdl->run_buf);
        media_free(hdl->tmp_buf);
        hdl->run_buf = NULL;
        hdl->tmp_buf = NULL;
    }

    //NLP
    if (enablebit & NLP_EN) {
        if (!hdl->nlp_run_buf && voice_mic_nlp_alloc(hdl) != 0) {
            enablebit &= ~NLP_EN; //申请失败，保持NLP关闭
        }
        if (hdl->nlp_run_buf) {
            EchoSuppress_Init(hdl->nlp_run_buf,
                              param->AggressFactor, param->minSuppress,
                              param->OverSuppressThr, param->OverSuppress);
        }
    } else if (hdl->nlp_run_buf) {
        media_free(hdl->nlp_run_buf);
        media_free(hdl->nlp_tmp_buf);
        hdl->nlp_run_buf = NULL;
        hdl->nlp_tmp_buf = NULL;
    }

    hdl->enablebit = enablebit;

    os_mutex_post(&hdl->mutex);
}

#if VOICE_MIC_AEC_DELAY_EST_ENABLE
int voice_mic_aec_get_delay(void *_hdl)
{
    struct voice_mic_aec *hdl = (struct voice_mic_aec *)_hdl;
    int delay = DelayEstimate_InvalidDelay;

    if (!hdl) {
        return delay;
    }

    os_mutex_pend(&hdl->mutex, 0);
    delay = hdl->tde_delay;
    os_mutex_post(&hdl->mutex);

    return delay;
}
#endif

