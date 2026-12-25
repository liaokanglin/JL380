#ifndef _AUDIO_EFFECTS_API_H_
#define _AUDIO_EFFECTS_API_H_
#include "system/includes.h"
#include "effects/AudioEffect_DataType.h"
#include "effects/audio_phaser.h"
#include "effects/audio_flanger.h"
#include "effects/audio_chorus_advance.h"
#include "effects/audio_pingpong_echo.h"
#include "effects/audio_stereo_spatial_wider.h"
#include "effects/audio_distortion_clipping.h"
#include "effects/audio_distortion.h"
#include "effects/audio_frequency_compressor.h"
#include "effects/convert_data.h"
#include "effects/audio_spatial_adv.h"
#include "effects/audio_virtual_bass_pro.h"
#include "effects/audio_vbass.h"
#include "effects/audio_virtual_surround_hp.h"
#include "effects/audio_vibrato.h"
#include "effects/audio_harmony.h"
#include "effects/audio_tremolo.h"
#include "effects/audio_plate_reverb_echo_combined.h"
#include "effects/audio_bass_boost_combined.h"
#include "effects/audio_eq_limiter_combined.h"
#include "effects/audio_3d_plus_combined.h"
#include "effects/audio_fade.h"
#include "effects/audio_fir.h"


struct effects_param {
    u32 sample_rate;
    u16 param_len;//算法参数结构 长度
    u8 in_ch_num;
    u8 out_ch_num;
    u8 in_bit_width;
    u8 out_bit_width;
    u8 qval;
    u8 bypass;
    u8 aud_module_type;
    u8 aud_module_tmpbuf_type;
    u8 set_tmpbuf_before_init;//EFFECTS_SET_TMPBUF_BEF_INIT:根据算法特性在init前,设置tmpbuf EFFECTS_SET_TMPBUF_BEF_RUN:run前设置tmpbuf
    u8 cross_fade_en;//CONFIG_CROSS_FADE_POSITION_IN_BYPASS:bypass时，做cross fade处理, CONFIG_CROSS_FADE_POSITION_IN_RUN: run时，做cross fade处理
    u8 hardware_ctrl;//算法调用到固件层的接口，通过update接口,做释放处理, BIT(0):EFFECTS_HARDWARE_NEED_CLOSE,BIT(1):EFFECTS_HARDWARE_TO_CLOSE,
    int (*private_update)(void *ptr, void *param); //参数改变需要重新初始化算法,需实现该接口
    int (*tmpbuf_size_update)(void *ptr, void *param, int len); //需要使用run的长度更新tmpbuf_size
    void *param;//算法参数结构
    void *node_hdl;//node_hdl
    struct effects_func_api *ops;//算法接口
};

struct audio_effects {
    void *workbuf;                 //effects 运行句柄及buf
    u32 workbuf_size;              //当前申请的算法buf大小
    void *tmp_buf;                 //部分算法可能需要堆的临时buf
    void *cross_fade_buf;
    void *cross_fade_param;
    fade_hdl *fade;
    void *fade_priv;
    int (*fade_callback)(void *fade_priv, int status);//结束时的回调函数
    fade_hdl *pre_fade;
    struct stream_frame *frame[2]; //带det输入算法
    struct effects_param parm;
    u16  tmpbuf_size;
    u16 cross_fade_param_len;
    u8 status;
    u8 output_frame;
    u8 multi_frame_xfade_en;
    void *xfade_ctx;               //多帧新旧参数交叉淡变上下文(audio_effects.c内部使用)
    void *bypass_ctx;              //多帧bypass切换淡变上下文(audio_effects.c内部使用)
    void *seg_tmp;                 //分段输出退回交织时用的中间 buf(懒申请，见 audio_effects_run_ex)
    u32 seg_tmp_len;               //seg_tmp 当前容量(字节)。run 的 len 每次都可能变，变大要重申请
};
struct effects_fade_parm {
    int fade_time;
    u8 multi_frame_xfade_en;
    void *priv;
    int (*callback)(void *fade_hdl, int status);//淡出结束时的回调函数
};


int audio_effect_update_need_buf_check(struct audio_effects *hdl, void *param);
struct audio_effects *audio_effects_open(struct effects_param *parm);
int audio_effects_close(struct audio_effects *hdl);
int audio_effects_run(struct audio_effects *hdl, void *datain, void *dataout, u32 len);

/* 分段输出 run：算法把结果直接写进 segs[] 描述的各个段(各 oport frame)，
 * 省掉中间的交织 buf 与调用方侧的解交织。契约：**返回后 segs[] 一定已填好**。
 * segs 必须非空(本接口没有交织输出参数)；算法没实现 set_out_seg 时直接返回错误，
 * 调用方需退回 audio_effects_run，否则这一帧没有输出。
 * 内部只在"稳态"走直写(见 .c 里 direct 判据)；淡变/bypass/重开算法/非 32bit 段
 * 会自动退回交织路径，行为与 audio_effects_run 一致。
 * 调用方保证 seg_num 与算法输出声道数自洽(段表按 oport_map 组)。 */
int audio_effects_run_ex(struct audio_effects *hdl, void *datain,
                         const struct effects_out_seg *segs, u8 seg_num, u32 len);

int audio_effects_det_run(struct audio_effects *hdl, void *datain, void *det_datain, void *dataout, u32 len);
int audio_effects_update_parm(struct audio_effects *hdl, void *param, int param_len);
void audio_effects_update_param_ptr(struct audio_effects *hdl, void *param_ptr, int new_param_len);

/*
 * 参数更新多帧交叉淡变
 * 用新参数另开一个算法实例，与旧参数实例并行运行fade_ms后完成参数切换，
 * 避免fade_out->update->fade_in过程中出现电平/音色突变。
 * 受config_audio_effects_param_xfade_enable总开关控制(该开关同时控制bypass切换长淡变
 * 和audio_effects_fade_update()的干声桥接多帧淡变)。
 * fade_ms<=0、bypass状态或新实例申请失败时，
 * 回退为audio_effects_update_parm()的单帧新旧参数xfade。
 * return 0:成功  <0:失败
 */
int audio_effects_update_parm_xfade(struct audio_effects *hdl, void *param, int param_len, int fade_ms);
int audio_effects_out_len(struct audio_effects *hdl, int inlen);
int audio_effects_handle_frame(struct audio_effects *hdl, struct stream_iport *iport, struct stream_note *note);
int audio_effects_update_bypass(struct audio_effects *hdl, int bypass);

/*
 * bypass切换多帧淡变
 * run -> bypass: 算法输出淡出，直通数据淡入，淡变结束后才进入bypass并释放算法
 * bypass -> run: 直通数据淡出，算法输出淡入(首帧自动初始化算法)
 * 与参数双实例淡变共用config_audio_effects_param_xfade_enable总开关。
 * 参数双实例淡变进行中调用时，bypass切换会排队到参数淡变结束后再执行，
 * 参数与bypass同时变化时先调audio_effects_update_parm_xfade()再调本接口即可。
 * fade_ms<=0、总开关关闭或状态未变化时，走audio_effects_update_bypass()
 * return 0:成功  <0:失败
 */
int audio_effects_update_bypass_xfade(struct audio_effects *hdl, int bypass, int fade_ms);

//带det的算法
int audio_effects_iport_handle_frame(struct audio_effects *hdl, struct stream_iport *iport, struct stream_note *note);

//fade_out->update_param->fade_in
void audio_effects_fade_update(struct audio_effects *hdl, struct effects_fade_parm *par);

extern int audio_dyneq_xfade_time_ms(void);      //dynamic eq过渡:<0直接生效, 0单帧xfade, >0双实例淡变(ms)
extern int audio_dyneq_pro_xfade_time_ms(void);  //dynamic eq pro过渡:<0直接生效, 0单帧xfade, >0双实例淡变(ms)

#define EFFECTS_RUN_NORMAL 0
#define EFFECTS_RUN_BYPASS           BIT(0)
#define EFFECTS_RUN_REINIT           BIT(1)
#define EFFECTS_RUN_UPDATE           BIT(2)
#define EFFECTS_RUN_CROSS_FADE_EN    BIT(3)
#define EFFECTS_RUN_CROSS_FADE_IN_EN BIT(4)  //由bypass ->run
#define EFFECTS_RUN_WORKBUF_REINIT_ERR BIT(5)//由于内存不足无法重新申请buf

//tembuf使用的位置
#define EFFECTS_SET_TMPBUF_BEF_INIT           BIT(0)
#define EFFECTS_SET_TMPBUF_BEF_RUN            BIT(1)
#define EFFECTS_SET_TMPBUF_BEF_INIT_AND_RUN   (BIT(0)|BIT(1))


//corssfade处理的位置
#define CONFIG_CROSS_FADE_POSITION_IN_BYPASS             BIT(0)
#define CONFIG_CROSS_FADE_POSITION_IN_RUN                BIT(1)
#define CONFIG_CROSS_FADE_POSITION_IN_BYPASS_AND_RUN     (BIT(1) | BIT(0))

//hardware ctrl
#define EFFECTS_HARDWARE_NEED_CLOSE   BIT(0)
#define EFFECTS_HARDWARE_TO_CLOSE     BIT(1)
#define EFFECTS_HARDWARE_32BIT_ALGO_EN BIT(2) //算法固定跑32bit(32in32out)，节点端口16/32bit任意组合时框架自动做位宽转换
#define EFFECTS_HARDWARE_IN_CONVERT_EN EFFECTS_HARDWARE_32BIT_ALGO_EN //兼容旧宏


//双实例新旧参数交叉淡变
#define EFFECTS_MBLIMITER_XFADE_EN   BIT(0)
#define EFFECTS_MDRC_XFADE_EN        BIT(1)
#define EFFECTS_SURROUND_XFADE_EN    BIT(2)
#define EFFECTS_DYNEQ_XFADE_EN       BIT(3)
#define EFFECTS_DYNEQ_PRO_XFADE_EN   BIT(4)


#endif

