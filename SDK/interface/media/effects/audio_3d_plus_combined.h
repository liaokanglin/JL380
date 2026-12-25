#ifndef _AUDIO_3D_PLUS_COMBINED_H_
#define _AUDIO_3D_PLUS_COMBINED_H_

#include "system/includes.h"
#include "media/includes.h"
#include "effects/audio_gain_process.h"
#include "effects/audio_eq.h"
#include "effects/gain_mix_api.h"

/*
 * 3D Plus[C] 组合效果参数结构
 * 处理流程(仅支持32bit, 2声道, 立体声必须)：
  *
 * 参数尾部为可变长区，存放两段eq_tool数据，每段都是下面的结构：
 *   struct audio_3d_plus_eq_tool {
 *       u16 len;        //本段eq_tool数据长度
 *       u16 total_len;  //从本段起到可变长区末尾的总长度(含头部及后续段)
 *       u8  tool[0];    //eq_tool数据
 *   };
 * 第一段的len/total_len与param_tool的len/total_len字段共用同一地址：
 *   param_tool->len       = 第一段eq_tool的len
 *   param_tool->total_len = 两段eq_tool的总长度(含两段头部)
 * 为保证地址对齐，每段eq_tool的数据长度需为4的倍数(内部为float系数)。
 */

/*一段可变长eq_tool的结构*/
struct audio_3d_plus_eq_tool {
    u16 len;        //本段eq_tool数据长度
    u16 total_len;  //从本段起到可变长区末尾的总长度(含头部及后续段)
    u8 tool[0];     //eq_tool数据
};


struct mix_gain {
    float gain[3];  //份1/份2/份3 的叠加增益(dB)
};
struct _3d_mix_gain {
    int is_bypass;//打开时，只输出 gain0通道的数据
    struct mix_gain gain;
} ;

struct audio_3d_plus_param_tool {
    int is_bypass;                                   //整模块直通开关(节点层bypass)
    struct _3d_mix_gain mixgain;                     //三份Mix32to32叠加增益
    gain_param_tool_set dry_gain;                    //份1: dry增益(dB/相位)
    u16 len;                                         //第一段(份2)eq_tool的数据长度
    u16 total_len;                                   //两段eq_tool的总长度(含两段头部)
    u8 tool[0];                                      //可变长区起始地址(与len地址相同)
};

struct audio_3d_plus_info {
    u32 sample_rate;
    u8 in_bit_width;
    u8 out_bit_width;
    u8 qval;
    u8 in_ch_num;
    u8 out_ch_num;
    u8 close_flag;
    u16 param_len;
};

struct audio_3d_plus_param {
    struct audio_3d_plus_info info;
    struct audio_3d_plus_param_tool cfg;
};

struct audio_3d_plus_combined {
    struct aud_gain_process *dry_gain; //份1 gain
    struct aud_gain_process *mix2;     //份2 stereo mix
    struct aud_gain_process *mix3;     //份3 stereo mix
    struct audio_eq           *eq2;    //份2 eq
    struct audio_eq           *eq3;    //份3 eq
    float                     mix_gain[3];//份1/份2/份3的叠加增益(线性,由cfg->mixgain换算,open/update时算好)
    struct audio_3d_plus_param *param;
};

/*可变长区总长度(含两段eq_tool头部)*/
#define AUDIO_3D_PLUS_EQ_TOTAL_LEN(cfg)    ((cfg)->total_len)

/*工具参数(不含info)的总字节数，即 sizeof(param_tool) + 可变长区去掉第一段头部*/
#define AUDIO_3D_PLUS_TOOL_SIZE(cfg) \
    (sizeof(struct audio_3d_plus_param_tool) + (cfg)->total_len - sizeof(struct audio_3d_plus_eq_tool))

/*算法参数总字节数(含info)*/
#define AUDIO_3D_PLUS_PARAM_LEN(cfg) \
    (sizeof(struct audio_3d_plus_info) + AUDIO_3D_PLUS_TOOL_SIZE(cfg))

/*第一段可变长eq_tool结构地址(与param_tool的len字段同地址)*/
#define AUDIO_3D_PLUS_EQ_FIRST_HEAD(cfg)   ((struct audio_3d_plus_eq_tool *)&(cfg)->len)
/*由前一段的len定位下一段可变长eq_tool结构地址*/
#define AUDIO_3D_PLUS_EQ_NEXT_HEAD(head) \
    ((struct audio_3d_plus_eq_tool *)((u32)(head) + sizeof(struct audio_3d_plus_eq_tool) + (head)->len))
/*第二段可变长eq_tool结构地址*/
#define AUDIO_3D_PLUS_EQ_SECOND_HEAD(cfg)  AUDIO_3D_PLUS_EQ_NEXT_HEAD(AUDIO_3D_PLUS_EQ_FIRST_HEAD(cfg))
/*某一段的eq_tool数据地址*/
#define AUDIO_3D_PLUS_EQ_TOOL(head)        ((struct eq_tool *)(head)->tool)
/*可变长区是否含第二段头部*/
#define AUDIO_3D_PLUS_EQ_HAS_SECOND(cfg) \
    ((cfg)->total_len > (sizeof(struct audio_3d_plus_eq_tool) + (cfg)->len))

unsigned int audio_3d_plus_combined_need_buf(struct audio_3d_plus_param *param);
int audio_3d_plus_combined_open(struct audio_3d_plus_combined *com, struct audio_3d_plus_param *param, void *tmpbuf);
int audio_3d_plus_combined_run(struct audio_3d_plus_combined *com, void *datain, void *dataout, int PointsPerChannel);
int audio_3d_plus_combined_update(struct audio_3d_plus_combined *com, struct audio_3d_plus_param *param);

void audio_3d_plus_combined_printf(struct audio_3d_plus_param *params);
extern struct effects_func_api audio_3d_plus_ops;

#endif
