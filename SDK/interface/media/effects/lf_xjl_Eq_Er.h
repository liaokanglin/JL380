#ifndef  _LF_XJL_EQ_ER_H_
#define  _LF_XJL_EQ_ER_H_


#include "AudioEffect_DataType.h"

enum {
    E_LOWSLF = 0,
    E_HIGHSLF,
    E_PEAKING,
    E_LOWPASS,
    E_HIGHPASS,
    E_NONE_EQ
};

enum {
    ER_MONO = 1,
    ER_STEREO
};

typedef  struct _xjl_eq_parm_ {
    int FILTER_TYPE;
    float fc;
    float gain;
    float q;
    int order;
} xjl_eq_parm;



typedef  struct  _xjl_er_parm_ {
    float end_ms;
    float er_highpass_freq;
    float er_lowpass_freq;
    unsigned short allpass_hz;
    float           er_width;
} xjl_er_parm;

typedef  struct  _frv_er_eq_parm_ {
    int fs;
    int nch;
    float dry;
    float wet;
    float er;
    float late_predelay;
    float rt60;
    float er2Late;
    int ER_enable;
    const int *tab_ptr;
    const float *ftab_ptr;
    float apm_lfo_depth;
    float apm_lfo_hz;
    float inputlpf;
    float outputlpf;
    float delay_lfo_depth;
    int AMP_MODE;
    int LR_sameIn_output_mixDAC;
    xjl_er_parm erparm;
    xjl_eq_parm eq_parms[4];
    int reserved1n;
    int floatbufflag;
    int reseverd0x;
    int reserved1x;
    struct rv_hw_eq_ops *hw_ops;
    af_DataType dataType_obj;
} frv_er_eq_parm;


enum {
    RV_UPD_DRY = 0,
    RV_UPD_WET,
    RV_UPD_ER,
    RV_UPD_ROT60,
    RV_UPD_ER2LATE,
    RV_UPD_INPUTLPF,
    RV_UPD_OUTPUTLPF,
    RV_UPD_EQ0_FC, RV_UPD_EQ0_GAIN, RV_UPD_EQ0_Q, RV_UPD_EQ0_TYPE, RV_UPD_EQ0_ORDER,
    RV_UPD_EQ1_FC, RV_UPD_EQ1_GAIN, RV_UPD_EQ1_Q, RV_UPD_EQ1_TYPE, RV_UPD_EQ1_ORDER,
    RV_UPD_EQ2_FC, RV_UPD_EQ2_GAIN, RV_UPD_EQ2_Q, RV_UPD_EQ2_TYPE, RV_UPD_EQ2_ORDER,
    RV_UPD_EQ3_FC, RV_UPD_EQ3_GAIN, RV_UPD_EQ3_Q, RV_UPD_EQ3_TYPE, RV_UPD_EQ3_ORDER,
    RV_UPD_DELAY_LFO_DEPTH,
    RV_UPD_APM_NEST,
    RV_UPD_APM_LFO_HZ,
    RV_UPD_OUTPUT_MIXFLAG,

    RV_UPD_ER_HPF,
    RV_UPD_ER_LPF,
    RV_UPD_ID_NUM
};


typedef struct __RVF_FUNC_API_ {
    unsigned int (*need_buf)(void* vc_parm);
    unsigned int (*tmp_buf_size)(void* vc_parm);
    int (*init)(void* ptr, void* vc_parm, void* tmpbuf);
    int (*set_tmpbuf)(void* ptr, void* tmpbuf);
    int (*run)(void* ptr, void* indata, void* outdata, int PointsPerChannel);
    int (*update)(void* ptr, void* vc_parm);
    int (*update_with_id)(void* ptr, int idval, float val);
} RVF_FUNC_API;


#ifdef __cplusplus
extern "C"
{
#endif
extern RVF_FUNC_API *get_frv24r16_func_api();
extern RVF_FUNC_API *get_frv24r16_int_func_api();
extern RVF_FUNC_API *get_frv24r16_short_func_api();
#ifdef __cplusplus
}
#endif


#endif
