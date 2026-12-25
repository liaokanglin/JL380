#ifndef _CVP_SMS_H_
#define _CVP_SMS_H_

#include "generic/typedef.h"
#include "cvp_common.h"

/* sms_vf 可变帧长模式（fs_frame） */
#define SMS_VF_FS_8K_7P5MS      0
#define SMS_VF_FS_16K_7P5MS     1
#define SMS_VF_FS_32K_7P5MS     2
#define SMS_VF_FS_8K_10MS       3
#define SMS_VF_FS_16K_10MS      4
#define SMS_VF_FS_24K_10MS      5
#define SMS_VF_FS_48K_10MS      6

//aec_cfg:
typedef struct __AEC_CONFIG {
    u8 mic_again;			//DAC增益,default:3(0~14)
    u8 dac_again;			//MIC增益,default:22(0~31)
    u8 aec_mode;        	//AEC模式,default:advance(diable(0), reduce(1), advance(2))
    u8 ul_eq_en;        	//上行EQ使能,default:enable(disable(0), enable(1))
    /*AGC*/
    float ndt_fade_in;  	//单端讲话淡入步进default: 1.3f(0.1 ~ 5 dB)
    float ndt_fade_out;  	//单端讲话淡出步进default: 0.7f(0.1 ~ 5 dB)
    float dt_fade_in;  		//双端讲话淡入步进default: 1.3f(0.1 ~ 5 dB)
    float dt_fade_out;  	//双端讲话淡出步进default: 0.7f(0.1 ~ 5 dB)
    float ndt_max_gain;   	//单端讲话放大上限,default: 12.f(0 ~ 24 dB)
    float ndt_min_gain;   	//单端讲话放大下限,default: 0.f(-20 ~ 24 dB)
    float ndt_speech_thr;   //单端讲话放大阈值,default: -50.f(-70 ~ -40 dB)
    float dt_max_gain;   	//双端讲话放大上限,default: 12.f(0 ~ 24 dB)
    float dt_min_gain;   	//双端讲话放大下限,default: 0.f(-20 ~ 24 dB)
    float dt_speech_thr;    //双端讲话放大阈值,default: -40.f(-70 ~ -40 dB)
    float echo_present_thr; //单端双端讲话阈值,default:-70.f(-70 ~ -40 dB)
    /*AEC*/
    float aec_dt_aggress;   //原音回音追踪等级, default: 1.0f(1 ~ 5)
    float aec_refengthr;    //进入回音消除参考值, default: -70.0f(-90 ~ -60 dB)
    /*ES*/
    float es_aggress_factor;//回音前级动态压制,越小越强,default: -3.0f(-1 ~ -5)
    float es_min_suppress;	//回音后级静态压制,越大越强,default: 4.f(0 ~ 10)
    /*ANS*/
    float ans_aggress;    	//噪声前级动态压制,越大越强default: 1.25f(1 ~ 2)
    float ans_suppress;    	//噪声后级静态压制,越小越强default: 0.04f(0 ~ 1)
    /*回采*/
    u16 adc_ref_en;         //adc回采参考数据使能
    int aec_ref_delay_samples;	//外部DSP延时补偿，单位：samples（以输入采样率in_sr为基准），0表示不补偿
    float init_noise_lvl;	//初始噪声水平，default:-75dB,range[-100:-30]
    /* sms_vf */
    u8 fs_frame;
    int aec_process_maxfrequency;	//default:8000,range[3000:8000]
    int aec_process_minfrequency;	//default:0,range[0:1000]
    int af_length;					//default:128 range[128:256]
    int nlp_process_maxfrequency;	//default:8000,range[3000:8000]
    int nlp_process_minfrequency;	//default:0,range[0:1000]
    float overdrive;				//default:1,range[0:30]
    float global_minsuppress;		//default:0.0,range[0.0:0.09]
} AEC_CONFIG;

typedef struct __AEC_NLP_CONFIG {
    u8 aec_mode;        	//AEC模式,default:advance(diable(0), reduce(1), advance(2))
    /*AEC*/
    float aec_dt_aggress;   //原音回音追踪等级, default: 1.0f(1 ~ 5)
    float aec_refengthr;    //进入回音消除参考值, default: -70.0f(-90 ~ -60 dB)
    /*ES*/
    float es_aggress_factor;//回音前级动态压制,越小越强,default: -3.0f(-1 ~ -5)
    float es_min_suppress;	//回音后级静态压制,越大越强,default: 4.f(0 ~ 10)
} AEC_NLP_CONFIG;

struct vf_nlp {
    int NLP_Process_MaxFrequency;
    int NLP_Process_MinFrequency;
    float OverDrive;
    int Mode;
    int SP_Level;
    int SP_MaxFreq;
    int SP_MinFreq;
    int DynaODMode;
    float NLP_beta;
    float NLP_gamma;
    int OverSpMode;
    float NLPOSp_ResThreshold;
    float NLPODB_Threshold;
};

struct vf_tde {
    int TDE_Process_MaxFrequency;
    int TDE_Process_MinFrequency;
    int TDE_SM_MaxFrequency;
    int TDE_SM_MinFrequency;
    int TDE_AF_Length;
    float TDE_AdaptiveRate;
    float TDE_Disconverge_ERLE_Thr;
    float XEngThr;
    float ErleThr;
    float gain;
    int n;
    int ValidThr;
    int TDE_SimplexProc_Mode;
    int TDE_SimplexProcess_Thr;
};

struct aec_s_attr {
    u8 agc_en: 1;				//AGC使能配置
    u8 ul_eq_en: 1;				//上行EQ使能配置
    u8 wideband: 1;				//宽带/窄带配置
    u8 toggle: 1;				//bypass配置
    u8 wn_en: 1;				//舒适噪声使能配置
    u8 dly_est : 1;				//延时估计使能
    u8 reserved: 2;				//保留位

    u8 output_way;				//输出方式配置,0:dac  1:fm_tx
    u8 ANS_mode;				//降噪等级配置
    u8 fm_tx_start;				//fm发射同步标志
    u8 far_noise_gate;			//参考数据噪声门限
    u8 dst_delay;				//延时估计目标延时
    u8 EnableBit;				//使能模块
    u8 packet_dump;				//数据丢掉配置
    u8 SimplexTail;				//单工模式连续清0帧数
    u8 aec_tail_length;			//AEC复杂等级:2~10,default：5
    u8 noiseSuppressionPriority;//0:人声优先, 1:降噪优先
    u16 hw_delay_offset;		//硬件延时补偿
    int aec_ref_delay_samples;	//外部DSP延时补偿，单位：samples（以输入采样率in_sr为基准），0表示不补偿
    u16 wn_gain;				//舒适噪声增益
    int SimplexThr;				//单工模式单工阈值
    /*AGC Parameters*/
    int AGC_echo_look_ahead;    	//in ms
    int AGC_echo_hold;          	//in ms
    float AGC_NDT_fade_in_step; 	//in dB
    float AGC_NDT_fade_out_step; 	//in dB
    float AGC_NDT_max_gain;     	//in dB
    float AGC_NDT_min_gain;     	//in dB
    float AGC_NDT_speech_thr;   	//in dB
    float AGC_DT_fade_in_step;  	//in dB
    float AGC_DT_fade_out_step; 	//in dB
    float AGC_DT_max_gain;      	//in dB
    float AGC_DT_min_gain;      	//in dB
    float AGC_DT_speech_thr;    	//in dB
    float AGC_echo_present_thr; 	//In dB
    /*AEC Parameters*/
    float AEC_RefEngThr;
    float AEC_DT_AggressiveFactor;
    /*NLP Parameters*/
    float ES_AggressFactor;
    float ES_MinSuppress;
    float ES_Unconverge_OverDrive;
    float ES_OverSuppressThr;
    float ES_OverSuppress;
    /*ANS Parameters*/
    float ANS_AggressFactor;
    float ANS_MinSuppress;
    float ANS_NoiseLevel;
    /*Callback Functions*/
    int (*cvp_advanced_options)(void *aec,
                                void *nlp,
                                void *ns,
                                void *tde,
                                void *agc);
    int (*aec_probe)(short *mic0, short *mic2, short *mic3, short *ref, u16 len);
    int (*aec_post)(s16 *dat, u16 len);		//算法后处理回调函数
    int (*aec_update)(AEC_CONFIG *cfg);			//动态参数调节回调函数
    int (*output_handle)(s16 *dat, u16 len);//输出回调函数
    int (*ns_probe)(s16 *dat, u16 len);    //ns算法前处理回调函数

    /*Extended-Parameters*/
    u32 ref_sr;
    u16 ref_channel;    /*参考数据声道数*/
    u16 adc_ref_en;    /*adc回采参考数据使能*/
    u8 mic_bit_width; /*麦克风数据位宽*/
    u8 ref_bit_width; /*参考数据位宽*/
    /* sms_vf-Parameters */
    u8 fs_frame;
    u8 DelayEstimate_Length;
    float global_minsuppress;		//default:0.0,range[0.0:0.09]
    struct vf_nlp vf_nlp_cfg;
    struct vf_tde vf_tde_cfg;

    /*DNS Parameters*/
    float DNS_GainFloor;    //最小压制 range[0:1.00]
    float DNS_OverDrive;    //降噪强度 range[0:6.0]
    float DNS_highGain;     //EQ强度   range[1.0:3.5]
    float DNS_rbRate;       //混响强度 range[0:0.9]

    int AEC_Process_MaxFrequency;    //设定回声消除处理的最大频率，设定范围（3000~8000），默认值为8000
    int AEC_Process_MinFrequency;    //设定回声消除处理的最小频率，设定范围（0~1000），默认值为0

    int NLP_Process_MaxFrequency;    //设定回声抑制的最大频率，设定范围（3000~8000），默认值为8000
    int NLP_Process_MinFrequency;    //设定回声抑制的最小频率，设定范围（0~1000），默认值为0
    float TDE_EngThr;
};

/*
*********************************************************************
*                  			AEC Init
* Description: AEC模块初始化
* Arguments  : attr	AEC模块参数
* Return	 : 0 成功 其他 失败
* Note(s)    : None.
*********************************************************************
*/
s32 aec_init(struct aec_s_attr *attr);

/*
*********************************************************************
*                  				AEC Exit
* Description: AEC退出
* Arguments  : None.
* Return	 : 0 成功 其他 失败
* Note(s)    : None.
*********************************************************************
*/
s32 aec_exit(void);

/*
*********************************************************************
*                  			AEC Input
* Description: AEC源数据输入
* Arguments  : dat	参考数据
*			   len	参考数据长度
* Return	 : 0 成功 其他 失败
* Note(s)    : None.
*********************************************************************
*/
s32 sms_talk_data_push(void *dat, u16 len);

/*
*********************************************************************
*                  			AEC Reference
* Description: AEC参考数据输入
* Arguments  : dat	参考数据
*			   len	参考数据长度
* Return	 : 0 成功 其他 失败
* Note(s)    : None.
*********************************************************************
*/
s32 sms_spk_data_push(void *data0, void *data1, u16 len);

/*
*********************************************************************
*                  			AEC Toggle
* Description: AEC bypass设置
* Arguments  : toggle	bypass开关
* Return	 : None.
* Note(s)    : 该接口用于切换算法开关，1为正常流程，0为bypass，数据
* 			   不经算法处理
*********************************************************************
*/
void aec_toggle(u8 toggle);

/*
*********************************************************************
*                  			AEC CFG Updata
* Description: AEC模块配置动态更新
* Arguments  : cfg AEC模块参数
* Return	 : 0 成功 其他 失败
* Note(s)    : 该接口用于使用过程，动态修改模块参数
*********************************************************************
*/
int aec_cfg_update(AEC_CONFIG *cfg);
int sms_tde_cfg_update(AEC_CONFIG *cfg);
int aec_nlp_cfg_update(AEC_NLP_CONFIG *cfg);//仅更新aec、nlp参数
/*
*********************************************************************
*                  			AEC Reboot
* Description: AEC模块重新启动
* Arguments  : enablebit 重新启动使能的模块
* Return	 : 0 成功 其他 失败
* Note(s)    : 该接口用于重新启动AEC模块
*********************************************************************
*/
int aec_reboot(u8 enablebit);
/*是否在重启*/
u8 get_aec_rebooting();

int sms_tde_init(struct aec_s_attr *attr);
int sms_vf_tde_init(struct aec_s_attr *attr);
int sms_tde_exit();
int sms_vf_tde_exit();
int sms_tde_talk_data_push(void *dat, u16 len);
int sms_vf_tde_talk_data_push(void *dat, u16 len);
int sms_tde_spk_data_push(void *data0, void *data1, u16 len);
int sms_vf_tde_spk_data_push(void *data0, void *data1, u16 len);
int sms_tde_reboot(u8 enablebit);
int sms_vf_tde_reboot(u8 enablebit);
void sms_tde_toggle(u8 toggle);
void sms_vf_tde_toggle(u8 toggle);
int sms_vf_tde_cfg_update(AEC_CONFIG *cfg);

/*获取是否在重启中*/
u8 get_sms_tde_rebooting();
u8 get_sms_vf_tde_rebooting();
int cvp_sms_read_ref_data(void);
int cvp_sms_tde_read_ref_data(void);
int cvp_sms_vf_tde_read_ref_data(void);
/*可写长度*/
int get_cvp_sms_output_way_writable_len();
int get_cvp_sms_tde_output_way_writable_len();
int get_cvp_vf_sms_tde_output_way_writable_len();

/*spinlock*/
void audio_cvp_sms_lock();
void audio_cvp_sms_unlock();

void audio_cvp_sms_tde_lock();
void audio_cvp_sms_tde_unlock();

void audio_cvp_sms_vf_tde_lock();
void audio_cvp_sms_vf_tde_unlock();

void aec_attr_fill_from_cfg(struct aec_s_attr *attr, AEC_CONFIG *cfg);
void cvp_sms_vf_attr_fill_from_cfg(struct aec_s_attr *attr, AEC_CONFIG *cfg);
#endif/*_CVP_SMS_H_*/
