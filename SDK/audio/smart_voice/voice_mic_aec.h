#ifndef __VOICE_MIC_AEC_H_
#define __VOICE_MIC_AEC_H_

/*
 * 延时估计(DelayEstimateVL)模块开关：置1打开，voice_mic_aec内部集成延时估计流程；
 * 置0关闭（默认），不编译该模块，不产生额外资源与库依赖。
 */
#define VOICE_MIC_AEC_DELAY_EST_ENABLE    0

#include "lib_h/AptFiltLib.h"
#include "lib_h/EchoSuppressLib.h"
#if VOICE_MIC_AEC_DELAY_EST_ENABLE
#include "lib_h/DelayEstimateLibVL.h"
#endif
#include "includes.h"
#include "audio_cvp.h"

struct voice_mic_aec_open_param {
    int enablebit;
    //AEC
    int M;                      //def 128
    int B;                      //def 2
    float ConverThr;            //def 20.0f
    float RefEngThr;            //传参
    float DT_AggressiveFactor;  //传参
    //NLP
    float AggressFactor;        //传参
    float minSuppress;          //传参
    float OverSuppressThr;      //def 0.02f
    float OverSuppress;         //def 2.0f
};

/*
 * 动态申请AEC/NLP算法资源，成功返回句柄，失败返回NULL。支持重入，可同时打开多个实例。
 */
void *voice_mic_aec_open(struct voice_mic_aec_open_param *param);

/*
 * 释放voice_mic_aec_open申请的句柄及其资源。
 */
void voice_mic_aec_close(void *hdl);

/*
 * AEC/NLP算法处理，in/out不可同地址。
 */
void voice_mic_aec_run(void *hdl, void *in, void *out, void *ref, int len);

/*
 * 运行期更新AEC/NLP参数，并支持通过enablebit开关AEC/NLP。
 * （1）ConverThr/RefEngThr/DT_AggressiveFactor及
 *     AggressFactor/minSuppress/OverSuppressThr/OverSuppress在线生效；
 * （2）enablebit置位AEC_EN/NLP_EN时，对应模块首次开启会自动申请资源并初始化，
 *     清除对应位时释放资源并关闭该模块。M/B沿用open时的值，运行期不可改。
 * 注意：内部通过重新调用底层*_Init实现，会复位滤波器的收敛状态。
 */
void voice_mic_aec_update(void *hdl, struct voice_mic_aec_open_param *param);

#if VOICE_MIC_AEC_DELAY_EST_ENABLE
/*
 * 获取最近一次延时估计结果（单位：采样点）。
 * 返回 DelayEstimate_InvalidDelay(-10000) 表示当前无有效估计。
 */
int voice_mic_aec_get_delay(void *hdl);
#endif

#endif
