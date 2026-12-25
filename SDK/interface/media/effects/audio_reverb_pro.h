#ifndef AUDIO_REVERB_PRO_H
#define AUDIO_REVERB_PRO_H

#include "system/includes.h"
#include "effects/AudioEffect_DataType.h"
#include "effects/lf_xjl_Eq_Er.h"

#define REVERB_PRO_EQ_NUM   4
#define REVERB_PRO_TAB_NUM  4

/*
 * XJL reverb pro SDK side fixed configuration, defined in audio_general.c.
 * Not exposed to the tuning tool.
 */
extern const int reverb_pro_allpass_hz;      /* early reflection coloring frequency, 0 = off */
extern const int reverb_pro_delay_lfo_depth; /* delay line modulation depth, 0 = off */
extern const int reverb_pro_amp_mode;        /* reflection path structure, 3 = NEST */

/*
 * The vendor library provides three APIs with the same parameters but
 * different internal precision/cost.
 */
enum reverb_pro_engine {
    REVERB_PRO_ENGINE_INT = 0,      /* integer, get_frv24r16_int_func_api() */
    REVERB_PRO_ENGINE_FLOAT,        /* floating point, get_frv24r16_func_api() */
    REVERB_PRO_ENGINE_FIXED,        /* fixed point, get_frv24r16_short_func_api() */
};

/*
 * Parameter table sets provided by lib_Rv_Xjl_tabs.a.
 * tab_index is stored in the tuning data, pointers are resolved at runtime.
 */
enum reverb_pro_tab_index {
    REVERB_PRO_TAB_FDN_SMALL_4D = 0,    /* small room, K1 x N4, 70 ms loop @48k */
    REVERB_PRO_TAB_SCAT_FXLARGE_6DN,    /* medium room 1, K4 x N6, 350 ms loop */
    REVERB_PRO_TAB_SCAT_HALL_6DN,       /* medium room 2, K4 x N6, 524 ms loop */
    REVERB_PRO_TAB_SCAT_FXLARGE_8DN,    /* large room, K4 x N8, 464 ms loop, default */
};

/*
 * Early reflection tuning parameters.
 * Same types and field names as xjl_er_parm, except allpass_hz: it is a fixed
 * SDK configuration (reverb_pro_allpass_hz) and is not configured by the tool.
 */
struct reverb_pro_er_parm_tool {
    float end_ms;
    float er_highpass_freq;
    float er_lowpass_freq;
    float er_width;
};

/*
 * Tuning parameters of the XJL reverb pro algorithm.
 * Types and field names are kept the same as frv_er_eq_parm, so the tuning
 * tool sends the algorithm values directly (all frequencies/times are float).
 * Keep the field order unchanged, the tuning tool uses the same layout.
 */
struct reverb_pro_update_parm {
    short engine;                     /* enum reverb_pro_engine */
    short tab_index;                  /* enum reverb_pro_tab_index, default 3 (large room) */
    float dry;                      /* 0.0 ~ 2.0, default 0.50 */
    float wet;                      /* 0.0 ~ 3.0, default 0.40 */
    float er;                       /* early reflection gain, 0.0 ~ 2.0, default 0.30 */
    float rt60;                     /* decay time, 0.2 ~ 4.0 s, default 1.20 */
    float late_predelay;            /* late reverb pre-delay, 0 ~ 50 ms, default 0 */
    float inputlpf;                 /* 0 ~ 20000 Hz, 0 or above fs/2 disables it, default 5000 */
    float outputlpf;                /* 0 ~ 20000 Hz, 0 or above fs/2 disables it, default 5000 */
    int ER_enable;                  /* 0 / 1, default 0 */
    float er2Late;                  /* early reflection to late reverb ratio, 0.0 ~ 1.0, default 0.20 */
    struct reverb_pro_er_parm_tool erparm;
    float apm_lfo_depth;            /* reflection path drift depth, 0 ~ 0.99, default 0.60 */
    float apm_lfo_hz;               /* reflection path drift speed, 0 ~ 10 Hz, default 0.70 */
    int LR_sameIn_output_mixDAC;    /* 1: single speaker playback, input L/R must be equal, default 0 */
    xjl_eq_parm eq_parms[REVERB_PRO_EQ_NUM];  /* same as algorithm */
    int reserved0;                  /* reserved, keep 0 */
    int reserved1;                  /* reserved, keep 0 */
    int reserved2;                  /* reserved, keep 0 */
};

/*
 * Parameter block read/written by the tuning tool.
 * is_bypass is handled by audio_effects, the other fields are algorithm parameters.
 */
struct reverb_pro_param_tool {
    int is_bypass;                  /* 1: bypass, 0: normal */
    struct reverb_pro_update_parm parm;
};

/*
 * Runtime information, filled by the node from the stream format.
 * reverb_pro does not convert channel or bit width, input and output must match.
 */
struct reverb_pro_info {
    u32 sample_rate;
    u8 ch_num;                      /* 1 or 2 */
    u8 bit_width;                   /* DATA_INT_16BIT / DATA_INT_32BIT */
    u8 qval;
};

/*
 * Runtime parameter passed to struct effects_func_api.
 * parm must stay the first member, the vendor update() uses frv_er_eq_parm directly.
 * fs / nch / dataType_obj are filled by reverb_pro_param_init(), no duplicate copy here.
 */
struct reverb_pro_param {
    frv_er_eq_parm parm;
    u8 close_flag;
    u8 engine;                      /* engine used when the instance was initialized */
    u8 tab_index;                   /* table used when the instance was initialized */
};


/*
 * Convert the tuning parameters to the runtime parameter.
 * Table pointers are resolved from parm.tab_index and info describes the stream format.
 */
void reverb_pro_param_init(struct reverb_pro_param *param,
                           const struct reverb_pro_param_tool *cfg,
                           const struct reverb_pro_info *info);

/*
 * Return 1 if the algorithm must be reinitialized:
 * engine, tab_index, late_predelay, ER_enable or ER end_ms changed.
 * ER end_ms affects the work buffer size, changing it without reinit
 * overflows the buffer. er_width / apm_lfo_depth do not change the buffer
 * size and are handled by the vendor update() internally.
 * sample_rate, channel count and bit width are fixed while the instance is
 * running, so they are not compared here.
 */
int reverb_pro_param_need_reinit(const struct reverb_pro_param *old_param,
                                 const struct reverb_pro_param *new_param);

/*
 * private_update callback for struct effects_param.
 * Returns EFFECTS_RUN_REINIT when engine/table/stream format changed, so the
 * three engines always switch through the reinit flow.
 * Node usage: param.private_update = reverb_pro_private_update;
 */
int reverb_pro_private_update(void *hdl, void *param);

/*
 * Real-time single parameter update, does not interrupt the reverb tail.
 * id is one of RV_UPD_DRY / RV_UPD_WET / ... from lf_xjl_Eq_Er.h.
 */
int reverb_pro_update_with_id(void *workbuf, int id, float val);

void reverb_pro_param_printf(const struct reverb_pro_param_tool *cfg);

extern struct effects_func_api reverb_pro_ops;

#endif /* AUDIO_REVERB_PRO_H */
