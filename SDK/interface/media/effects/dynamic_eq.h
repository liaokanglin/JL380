#ifndef __DYNAMIC_EQ_H__
#define __DYNAMIC_EQ_H__

#include "system/includes.h"
#include "effects/DynamicEQ_api.h"
#include "effects/DynamicEQ_Detection_api.h"
#include "effects/audio_eq.h"
#include "effects/drc_api.h"
#include "effects/convert_data.h"

#define RUN_NORMAL  0
#define RUN_BYPASS  1

#define DYNAMIC_EQ_MAX_SECTION  4

//动态EQ DynamicEQ:
typedef struct _DynamicEQParam_TOOL_SET {
    int is_bypass;          // 1-> byass 0 -> no bypass
    int follow;	    //运算精度
    int nSection;		    //段数
    DynamicEQEffectParam  effect_param[DYNAMIC_EQ_MAX_SECTION];
} dynamic_eq_param_tool_set; //实际发送这个结构体


struct dynamic_eq_detection {
    void *workbuf;                       //算法运行buf
    int *out_buf;                       //模块运行输出的buf 32bit位宽
    int out_len;                         //输出buf的长度
    int len;                         //输出buf的长度
    DynamicEQDetectionParam parm[DYNAMIC_EQ_MAX_SECTION];        //算法相关配置参数
    struct audio_eq *eq[4];
    u32 sample_rate;                     //采样率
    u8 nsection;                         //eq段数
    u8 channel;                          //通道数
    u8 status;                           //内部运行状态机
    u8 update;                           //设置参数更新标志
    u8 core;                             //eq 核

    u8 in_32bit;                         //
    s16 *in_buf;
    u16 in_len;
};
/*
*********************************************************************
*            dynamic_eq_detection_open
* Description: 动态eq检测模块打开
* Arguments  :*parm 检测模块相关参数(中心截止频率)、若有2段，则parm[0], parm[1],参数连续存方
*             nesection:动态eq检测模块支持的段数
*             channel:输入数据通道数
*             sample_rate:输入数据采样率
* Return	 : 模块句柄.
* Note(s)    : None.
*********************************************************************
*/
struct dynamic_eq_detection *dynamic_eq_detection_open(DynamicEQDetectionParam *parm, u8 nsection, u8 channel, u32 sample_rate);

/*
*********************************************************************
*            dynamic_eq_detection_run
* Description: 动态eq检测模块数据处理,不改变源数据
* Arguments  :*hdl:模块句柄
*             data:输入数据地址，16bit位宽
*             len:输入数据长度，byte
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
int dynamic_eq_detection_run(struct dynamic_eq_detection *hdl, short *data, int len);
/*
*********************************************************************
*            get_dynamic_eq_detection_parm
* Description: 获取动态eq检测模块的结果
* Arguments  :*hdl:模块句柄
*             **out:检测模块的结果输出地址,32bit位宽
*             *out_len:检测模块结果数据长度byte
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
int get_dynamic_eq_detection_parm(struct dynamic_eq_detection *hdl, int **out, int *out_len);

/*
*********************************************************************
*            dynamic_eq_detection_bypass
* Description: 动态eq检测模块设置直通、正常处理
* Arguments  :*hdl:模块句柄
*             bypass:设置直通(RUN_BYPASS)、正常处理(RUN_NORMAL)
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
void dynamic_eq_detection_bypass(struct dynamic_eq_detection *hdl, u8 bypass);

/*
*********************************************************************
*            dynamic_eq_detection_update_parm
* Description: 动态eq检测模块设置直通、正常处理
* Arguments  :*hdl:模块句柄
*             bypass:设置直通(RUN_BYPASS)、正常处理(RUN_NORMAL)
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
void dynamic_eq_detection_update_parm(struct dynamic_eq_detection *hdl, DynamicEQDetectionParam *param);

/*
*********************************************************************
*            dynamic_eq_detection_close
* Description: 动态eq检测模块关闭
* Arguments  :*hdl:模块句柄
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
void dynamic_eq_detection_close(struct dynamic_eq_detection *hdl);




struct dynamic_eq {
    void *workbuf;                      //算法运行buf
    DynamicEQEffectParam *effectParam;
    DynamicEQParam parm;                //算法相关配置参数
    u8 status;                          //内部运行状态机
    u8 update;                          //设置参数更新标志
    struct dynamic_eq_detection *priv;                         //私有指针
    int (*get_detect_parm)(struct dynamic_eq_detection *priv, int **out_data, int *out_len);//该回调，由dynamic_eq_detection 模块实现

    void *det_hdl;

};
/*
*********************************************************************
*            dynamic_eq_open
* Description: 动态eq打开
* Arguments  :*parm 检测模块相关参数、若有2段，则parm[0], parm[1],参数连续存方
*             nesection:动态eq检测模块支持的段数
*             channel:输入数据通道数
*             sample_rate:输入数据采样率
* Return	 : 模块句柄.
* Note(s)    : None.
*********************************************************************
*/
// struct dynamic_eq *dynamic_eq_open(DynamicEQParam *parm, u8 nsection, u8 channel,u32 sample_rate);
struct dynamic_eq *dynamic_eq_open(DynamicEQEffectParam *effectParam, DynamicEQParam *parm);//, u8 nsection, u8 channel, u32 sample_rate)

/*
*********************************************************************
*            dynamic_eq_set_detection_callback
* Description: 动态eq 设置检测模块的结果回调
* Arguments  :*hdl:模块句柄
*             priv:私有指针
*             get_detect_parm:检测模块的输出回调
* Return	 : 模块句柄.
* Note(s)    : None.
*********************************************************************
*/
void dynamic_eq_set_detection_callback(struct dynamic_eq *hdl, void *priv,  int (*get_detect_parm)(struct dynamic_eq_detection *priv, int **out_data, int *out_len));
/*
*********************************************************************
*            dynamic_eq_run
* Description: 动态eq模块数据处理
* Arguments  :*hdl:模块句柄
*             data:输入数据地址，32bit位宽
*             len:输入数据长度，byte
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
int dynamic_eq_run(struct dynamic_eq *hdl, int *ext_det_data, int *data, int len);
/*
*********************************************************************
*            dynamic_eq_bypass
* Description: 动态eq模块设置直通、正常处理
* Arguments  :*hdl:模块句柄
*             bypass:设置直通(RUN_BYPASS)、正常处理(RUN_NORMAL)
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
void dynamic_eq_bypass(struct dynamic_eq *hdl, u8 bypass);

/*
*********************************************************************
*            dynamic_eq_bypass
* Description: 动态eq模块设置直通、正常处理
* Arguments  :*hdl:模块句柄
*             bypass:设置直通(RUN_BYPASS)、正常处理(RUN_NORMAL)
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
// void dynamic_eq_update(struct dynamic_eq *hdl, DynamicEQParam *param);
void dynamic_eq_update(struct dynamic_eq *hdl, DynamicEQEffectParam *effectParam, DynamicEQParam *param);


/*
*********************************************************************
*            dynamic_eq_close
* Description: 动态eq检块关闭
* Arguments  :*hdl:模块句柄
* Return	 : None.
* Note(s)    : None.
*********************************************************************
*/
void dynamic_eq_close(struct dynamic_eq *hdl);


/*******************************************************************
 * 固件层通用音效接口(配合 audio_effects.c 使用)
 *******************************************************************/
struct dyneq_info {
    u32 sample_rate;
    u8 in_bit_width;                             //算法输入位宽，框架统一转换后固定为32bit
    u8 out_bit_width;                            //算法输出位宽，框架统一转换后固定为32bit
    u8 qval;                                     //数据饱和值
    u8 in_ch_num;
    u8 out_ch_num;
    u8 close_flag;                               //关闭算法时释放内部资源
    u8 det_en;                                   //1: run的indata为{int datain; int det_datain;}结构(外部检测源)
    u16 param_len;                               //完整参数长度(info + cfg)
};

struct dyneq_param {
    struct dyneq_info info;
    u8 cfg[0];                                   //dynamic_eq_param_tool_set
};

struct dynamic_eq_effects {
    struct dynamic_eq *dy_eq;
    u8 in_ch_num;
    u8 det_en;
};

unsigned int dynamic_eq_effects_need_buf(struct dyneq_param *param);
int dynamic_eq_effects_open(struct dynamic_eq_effects *com,
                            struct dyneq_param *param, void *tmpbuf);
int dynamic_eq_effects_run(struct dynamic_eq_effects *com,
                           void *datain, void *dataout, int PointsPerChannel);
int dynamic_eq_effects_update(struct dynamic_eq_effects *com,
                              struct dyneq_param *param);

extern struct effects_func_api dynamic_eq_ops;



#endif/*__DYNAMIC_EQ_H__*/
