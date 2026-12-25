#ifndef _AUDIO_CVP_H_
#define _AUDIO_CVP_H_

#include "generic/typedef.h"
#include "app_config.h"
#include "audio_cvp_def.h"
#include "cvp_sms.h"
#include "cvp_dms.h"
#include "cvp_tms.h"
#include "cvp_v3.h"

#define AEC_DEBUG_ONLINE	0
#define AEC_READ_CONFIG		1

extern const u8 CONST_AEC_EXPORT;
extern const u8 CONST_REF_SRC;
extern const u8 CONST_SMS_DNS_VERSION;
/*
 *CVP(清晰语音模式定义)
 */
#define CVP_MODE_NONE		0x00	//清晰语音处理关闭
#define CVP_MODE_NORMAL		0x01	//通用模式
#define CVP_MODE_DMS		0x02	//双mic降噪(ENC)模式
#define CVP_MODE_SMS		0x03	//单mic系统(外加延时估计)
#define CVP_MODE_SMS_TDE	0x04	//单mic系统(内置延时估计)
#define CVP_MODE_SEL		CVP_MODE_NORMAL
//NS独立降噪(noise_level)ADC采集测试使能,调试DEBUG,正式使用需关闭使能
#define TCFG_AUDIO_CVP_NS_LEVEL_DEBUG				    0

#define AEC_EN				BIT(0)
#define NLP_EN				BIT(1)
#define	ANS_EN				BIT(2)
#define	ENC_EN				BIT(3)
#define	AGC_EN				BIT(4)
#define WNC_EN              BIT(5)
#define MFDT_EN             BIT(6)
#define THR_EQ_EN           BIT(7)
#define DOA_EN 				BIT(8)

#if (TCFG_AUDIO_SMS_SEL == SMS_TDE)
#define TDE_EN				BIT(5)	//延时估计模块使能
#define TDEYE_EN			BIT(6)	//延时估计模块结果使用(前提是模块使能)
#endif

/*aec module enable bit define*/
#define AEC_MODE_ADVANCE	(AEC_EN | NLP_EN | ANS_EN )
#define AEC_MODE_REDUCE		(NLP_EN | ANS_EN )

#define AEC_MODE_SIMPLEX	(ANS_EN)

extern const u8 CONST_AEC_SIMPLEX;

struct audio_aec_init_param_t {
    s32 sample_rate;
    u32 ref_sr;
    u32 algo_type;
    u8 ref_channel;
    u8 mic_num;
    u16 node_uuid;
};

//CVP预处理结构
struct audio_cvp_pre_param_t {
    u8 pre_gain_en;
    float talk_mic_gain;	//主MIC
    float talk_ref_mic_gain;	//副MIC
    float talk_fb_mic_gain;	//fb MIC
};

#if (TCFG_AUDIO_SMS_SEL == SMS_TDE)
#define aec_open		sms_tde_init
#define aec_close		sms_tde_exit
#define aec_talk_data_push	sms_tde_talk_data_push
#define aec_ff_data_push(...)
#define aec_spk_data_push	sms_tde_spk_data_push
#else
#define aec_open		aec_init
#define aec_close		aec_exit
#define aec_talk_data_push	sms_talk_data_push
#define aec_ff_data_push(...)
#define aec_spk_data_push	sms_spk_data_push
#endif

/*
*********************************************************************
*                  Audio AEC Output Select
* Description: 输出选择
* Arguments  : sel  = Default	默认输出算法处理结果
*					= Master	输出主mic(通话mic)的原始数据
*					= Slave		输出副mic(降噪mic)的原始数据
*			   agc 输出数据要不要经过agc自动增益控制模块
* Return	 : None.
* Note(s)    : 可以通过选择不同的输出，来测试mic的频响和ENC指标
*********************************************************************
*/
void cvp_node_output_sel(CVP_OUTPUT_ENUM sel, u8 agc, u16 uuid);
void audio_aec_output_sel(CVP_OUTPUT_ENUM sel, u8 agc);
void audio_cvp_develop_output_sel(CVP_OUTPUT_ENUM sel, u8 agc);
s8 aec_debug_online(void *buf, u16 size);
void aec_input_clear_enable(u8 enable);
#if defined(CONFIG_APP_WATCH)
u8 aec_get_input_clear_status(void);
#endif/*CONFIG_APP_WATCH*/
int audio_aec_init(struct audio_aec_init_param_t *init_param);
int audio_cvp_develop_init(struct audio_aec_init_param_t *init_param);
void audio_aec_close(void);
void audio_cvp_develop_close(void);
int audio_cvp_develop_ioctl(int cmd, int value, void *priv);
void audio_aec_talk_data_push(s16 *buf, u16 len);
void audio_cvp_develop_talk_data_push(s16 *buf, u16 len);
void audio_aec_ff_data_push(s16 *buf, u16 len);
void audio_cvp_develop_ff_data_push(s16 *buf, u16 len);
void audio_aec_fb_data_push(s16 *buf, u16 len);
void audio_cvp_develop_fb_data_push(s16 *buf, u16 len);
void audio_aec_vpu_data_push(s16 *buf, u16 len);
void audio_cvp_develop_vpu_data_push(s16 *buf, u16 len);
void audio_cvp_develop_tdm_iis_data_push(s16 *data, u16 len);
void audio_aec_spk_data_push(s16 *data0, s16 *data1, u16 len);
void audio_cvp_develop_spk_data_push(s16 *data0, s16 *data1, u16 len);
u8 audio_aec_status(void);
u8 audio_cvp_develop_status(void);
void audio_aec_reboot(u8 reduce);
u8 get_audio_aec_rebooting();
int audio_cvp_probe_param_update(struct audio_cvp_pre_param_t *cfg);
int audio_sms_vf_probe_param_update(struct audio_cvp_pre_param_t *cfg);
/*
*********************************************************************
*                  Audio AEC Open
* Description: 初始化AEC模块
* Arguments  : init_param 	sr 			采样率(8000/16000)
*              				ref_sr      参考采样率
*			   enablebit	使能模块(AEC/NLP/AGC/ANS...)
*			   out_hdl		自定义回调函数，NULL则用默认的回调
*              link_type  0: ESCO  1: ACL
* Return	 : 0 成功 其他 失败
* Note(s)    : 该接口是对audio_aec_init的扩展，支持自定义使能模块以及
*			   数据输出回调函数
*********************************************************************
*/
int audio_aec_open(struct audio_aec_init_param_t *init_param, s16 enablebit, int (*out_hdl)(s16 *data, u16 len));

int audio_cvp_develop_open(struct audio_aec_init_param_t *init_param, s16 enablebit, int (*out_hdl)(s16 *data, u16 len));
/*外部参考数据变采样*/
int audio_cvp_ref_src_open(u8 scene, u32 insr, u32 outsr, u8 nch);
int audio_cvp_ref_src_data_fill(void *p, s16 *data, int len);
void audio_cvp_ref_src_close();
/*对齐iis的数据延时，在第一次mic数据来时调用对齐*/
void audio_cvp_ref_data_align();
int audio_cvp_ref_data_align_reset(void);
/*设置是用哪个iis 模块*/
void audio_cvp_ref_alink_module_idx_set(u8 idx);
/*设置是用iis的哪个ch*/
void audio_cvp_ref_alink_ch_idx_set(u8 idx);
/*获取iis_hdl*/
void *audio_cvp_ref_iis_hdl_get();
/*获取是用iis的哪个模块，哪个ch*/
int audio_cvp_ref_alink_cfg_get(u16 pipeline);

void audio_cvp_ref_start(u8 en);
void audio_cvp_set_output_way(u8 en);

/*可写长度*/
int get_audio_cvp_output_way_writable_len();
void audio_cvp_develop_lock();
void audio_cvp_develop_unlock();

/*
*********************************************************************
*                  			Audio CVP IOCTL
* Description: CVP功能配置
* Arguments  : cmd 		操作命令
*		       value 	操作数
*		       priv 	操作内存地址
* Return	 : 0 成功 其他 失败
* Note(s)    : (1)比如动态开关降噪NS模块:
*				audio_cvp_ioctl(CVP_NS_SWITCH,1,NULL);	//降噪关
*				audio_cvp_ioctl(CVP_NS_SWITCH,0,NULL);  //降噪开
*********************************************************************
*/
int audio_cvp_ioctl(int cmd, int value, void *priv);

int cvp_develop_read_ref_data(void);

int audio_cvp_phase_align(void);

int aec_node_read_ref_data(void);

int audio_cvp_toggle_set(u8 toggle);
int audio_cvp_develop_toggle_set(u8 toggle);

/*获取风噪的检测结果，1：有风噪，0：无风噪*/
int audio_cvp_dms_wnc_state(void);

/*获取单双麦切换状态
 * 0: 正常双麦 ;
 * 1: 副麦坏了，触发故障
 * -1: 主麦坏了，触发故障
 */
int audio_cvp_dms_malfunc_state();
int audio_cvp_tms_malfunc_state();

/*
 * 获取mic的能量值，开了MFDT_EN才能用
 * mic: 0 获取主麦能量
 * mic：1 获取副麦能量
 * return：返回能量值，[0~90.3],返回-1表示错误
 */
float audio_cvp_dms_mic_energy(u8 mic);
float audio_cvp_tms_mic_energy(u8 mic);

/*
 * 获取风噪检测信息
 * wd_flag: 0 没有风噪，1 有风噪
 * 风噪强度r: 0~BIT(16)
 * wd_lev: 风噪等级，0：弱风，1：中风，2：强风
 * */
int audio_cvp_get_wind_detect_info(int *wd_flag, int *wd_val, int *wd_lev);

#if TCFG_AUDIO_TRIPLE_MIC_ENABLE
/* 设置跑2mic/3mic降噪
 * TMS_MODE_2MIC  跑双麦降噪，不使用FB MIC数据
 * TMS_MODE_3MIC  跑3MIC降噪
 * Notes : CONST_JLSP_3MIC_MODE != JLSP_3MIC_MODE0时设置才有效*/
int audio_tms_mode_choose(enum cvp_tms_mode mode);
#endif

struct cvp_node_ops {
    u8(*aec_status)(void);                          //获取节点算法运行状态
    int (*read_ref_data)(void);                     //读取参考数据，用于相位对齐
    void (*aec_reboot)(u8 reduce);                  //节点算法复位
    int (*ioctl)(int cmd, int value, void *priv);   //节点算法功能配置
    int (*toggle_set)(u8 toggle);                   //节点算法开关
    u8(*get_rebooting)(void);                       //节点是否在重启
    int (*get_output_way_writable_len)(void);       //节点输出可写长度
};

extern const struct cvp_node_ops cvp_sms_node_ops;              //单MIC(SMS_ANS/SMS_DNS)
extern const struct cvp_node_ops cvp_dms_beamforming_node_ops;  //双MIC(ANS/DNS)
extern const struct cvp_node_ops cvp_dms_flexible_node_ops;     //双MIC(FLEXIBLE_ANS/FLEXIBLE_DNS)
extern const struct cvp_node_ops cvp_dms_hybrid_node_ops;       //双MIC(HYBRID_DNS)
extern const struct cvp_node_ops cvp_dms_awn_node_ops;          //双MIC(AWN_DNS)
extern const struct cvp_node_ops cvp_tms_node_ops;              //3MIC
extern const struct cvp_node_ops cvp_v3_node_ops;               //CVP_V3
extern const struct cvp_node_ops cvp_sms_vf_node_ops;           //单MIC全带宽(VF)
extern const struct cvp_node_ops cvp_develop_node_ops;          //第三方算法(develop/ais_3mic/elevoc/au)

void cvp_node_context_setup(u16 uuid);
u16 get_cvp_node_uuid();
u8 get_cvp_context_status(void);
void cvp_node_context_reboot(u8 reduce);

int audio_cvp_v3_open(struct audio_aec_init_param_t *init_param, s16 enablebit, int (*out_hdl)(s16 *data, u16 len));
int audio_cvp_v3_init(struct audio_aec_init_param_t *init_param);
void audio_cvp_v3_close(void);
void audio_cvp_v3_talk_data_push(s16 *buf, u16 len);
void audio_cvp_v3_ff_data_push(s16 *buf, u16 len);
void audio_cvp_v3_fb_data_push(s16 *buf, u16 len);
void audio_cvp_v3_spk_data_push(s16 *data0, s16 *data1, u16 len);
void audio_cvp_v3_input_clear_enable(u8 enable);
void audio_cvp_v3_output_sel(CVP_OUTPUT_ENUM sel, u8 agc);
u8 audio_cvp_v3_status(void);
void audio_cvp_v3_reboot(u8 reduce);
int audio_cvp_v3_probe_param_update(struct audio_cvp_pre_param_t *cfg);
int audio_cvp_v3_toggle_set(u8 toggle);
int audio_cvp_v3_ioctl(int cmd, int value, void *priv);
void audio_cvp_v3_set_output_way(u8 en);
int audio_cvp_v3_get_wind_detect_info(int *wd_flag, float *wd_val);
int audio_cvp_v3_get_bandwidth_info(void);
int audio_cvp_v3_get_mic_state_info(void);
int audio_cvp_v3_get_noise_level(void);
void audio_cvp_v3_set_anc_mode(u8 anc_mode);

void audio_sms_vf_spk_data_push(s16 *data0, s16 *data1, u16 len);
void audio_sms_vf_talk_data_push(s16 *buf, u16 len);
void audio_sms_vf_close(void);
int audio_sms_vf_open(struct audio_aec_init_param_t *init_param, s16 enablebit, int (*out_hdl)(s16 *data, u16 len));
u8 audio_sms_vf_status(void);
void audio_sms_vf_reboot(u8 reduce);
int audio_sms_vf_ioctl(int cmd, int value, void *priv);
int audio_sms_vf_toggle_set(u8 toggle);
u8 get_audio_sms_vf_rebooting();
int audio_sms_vf_init(struct audio_aec_init_param_t *init_param);

#if TCFG_AEC_REF_DELAY_SAMPLES
void audio_cvp_ref_delay_init(u32 delay_bytes, u32 frame_bytes);
void audio_cvp_ref_delay_release(void);
void audio_cvp_ref_delay_process(void *src, void *dst, u32 len);
#endif

#if TCFG_AUDIO_CVP_NS_DEBUG
/*
 * ANS 独立降噪噪声水平调试接口（参数写死，句柄内部管理）
 */
int noise_level_open(void);                /* 0 成功 */
int noise_level_run(short *data, int len); /* 原地处理，返回输出点数 */
void noise_level_close(void);
#endif

//注册当前player的数据流句柄, 给audio_cvp_get_running_player_node()查末级节点用
void player_node_register(const char *name, void *stream);

enum player_out_node_type {
    PLAYER_OUT_NODE_NONE = 0,   //没有player在跑, 或者没找到最后一级节点
    PLAYER_OUT_NODE_DAC,        //最后一级节点是DAC
    PLAYER_OUT_NODE_IIS_TX,     //最后一级节点是IIS_TX(包含多通道IIS)
    PLAYER_OUT_NODE_OTHER,      //最后一级节点是其他节点
};
u16 audio_cvp_get_running_player_node(const char **player);
enum player_out_node_type audio_cvp_get_running_player_node_type(const char **player);

//按当前在跑的player的末级(输出)节点, 修正软回采的参考采样率ref_sr
u32 audio_cvp_ref_sr_by_out_node(u32 ref_sr, u32 sample_rate);

#endif
