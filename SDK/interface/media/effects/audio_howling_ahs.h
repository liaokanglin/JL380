#ifndef _AUDIO_HOWLING_AHS_H_
#define _AUDIO_HOWLING_AHS_H_
#include "generic/typedef.h"
#include "jlsp_ahs_api.h"

#define AHS_NN_V1    1 //流程图需要双节点 AHS_NN + AHS_NN_POST
#define AHS_NN_V2    2 //流程图仅需 AHS_NN

#define AHS_NN_V2_SPLIT_BEFORE_ALGO  1  //主分路在算法前分流
#define AHS_NN_V2_SPLIT_AFTER_ALGO   2  //主分路在算法后分流

struct audio_ahs_param_tool_set {
    int is_bypass;
    ahs_param_t param;
};
struct audio_ahs_post_param_tool_set {
    int is_bypass;
    ahs_param_t param;
};

//V1
struct audio_ahs_init_param_t {
    s32 sample_rate;
    u32 ref_sr;
    u16 frame_points;
    u8 iis_in_dac_out;
    u8 bit_width; //数据存储位宽，并非数据精度
};

int audio_ahs_init(struct audio_ahs_init_param_t *init_param);
void audio_ahs_close(void);
u8 audio_ahs_status(void);
int howling_ahs_read_ref_data(void);
void audio_ahs_inbuf(s16 *buf, u16 len);
void audio_ahs_refbuf(s16 *data0, u16 len);
void audio_ahs_far_refbuf(s16 *buf, u16 len);
void audio_jlsp_ahs_run_1(s16 *frame_out, u16 points);
u8 audio_ahs_status(void);
void audio_ahs_sem_post();
void audio_jlsp_ahs_run_single_core(s16 *in, u16 points);
void audio_ahs_param_update(ahs_param_t *param);
void howling_ahs_process_ref_add_ext(s16 *data, u16 len);

//V2
int audio_ahs_v2_init();
int audio_ahs_v2_close();
void audio_ahs_v2_ref_add(void *data, u16 len);
int audio_ahs_v2_process(void *data, u16 len);
void audio_ahs_v2_param_update(ahs_param_t *param);
void audio_ahs_v2_reset();
#endif
