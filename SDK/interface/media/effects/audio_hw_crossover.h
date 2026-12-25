#ifndef _AUDIO_HW_CROSSOVER_H_
#define _AUDIO_HW_CROSSOVER_H_

#include "effects/eq_config.h"
#include "effects/audio_eq.h"

/*
 * 硬件分频器/EQ 扩展配置
 *
 * 支持:
 *   1. N 入 N 出 (N=1~8) -> NORMAL, 输入输出通道一一对应
 *   2. 单声道输入 -> 1~8 声道输出 (MONO)
 *   3. 立体声输入 -> 2/4/6/8 声道输出 (STEREO, 输出通道数必须为偶数)
 *      输出通道按 L/R 交替取输入: out[0]<-L, out[1]<-R, out[2]<-L ...
 *   4. 每个输出通道使用独立系数块 (coeff_per_out = 1)
 *
 * 运行模式由 in_ch_num / out_ch_num 自动选择:
 *   in_ch_num == out_ch_num : NORMAL
 *   in_ch_num == 1          : MONO
 *   in_ch_num == 2          : STEREO (out_ch_num 必须为偶数)
 *   其它多入多出组合        : 不支持
 *
 * coeff 布局:
 *   coeff_per_out = 1: out_ch_num 个连续系数块, 每块 nsection*5 个 float
 *   coeff_per_out = 0: 只读取第 0 个系数块, 所有输出通道复用
 *   每个二阶滤波器的 5 个 float 排列与 audio_eq_coeff_open 一致:
 *       coeff[0]:b0  coeff[1]:-a2  coeff[2]:b2/b0  coeff[3]:-a1  coeff[4]:b1/b0
 * gain_db: 可选, out_ch_num 个输出通道增益(dB), NULL 表示全部 0dB
 */
struct audio_hw_crossover_cfg {
    const void *coeff;      //系数首地址, 按输出通道顺序排列
    const float *gain_db;   //每输出通道增益(dB), 可为 NULL
    u32 sample_rate;        //采样率
    u8 nsection;            //每通道滤波器段数
    u8 in_ch_num;           //输入通道数: 1~8
    u8 out_ch_num;          //输出通道数: 1~8
    u8 in_mode;             //输入位宽: 0 short, 1 int, 2 float
    u8 out_mode;            //输出位宽: 0 short, 1 int, 2 float
    u8 data_in_mode;        //输入排放模式: BLOCK_DAT_IN / SEQUENCE_DAT_IN
    u8 data_out_mode;       //输出排放模式: BLOCK_DAT_OUT / SEQUENCE_DAT_OUT
    u8 coeff_per_out;       //1: 每输出通道独立系数  0: 所有输出复用第 0 块
    u8 core;                //EQ硬件核编号
};

/*
 * 扩展接口打开
 * 返回句柄, 失败返回 NULL
 */
void *audio_eq_coeff_open_ex(const struct audio_hw_crossover_cfg *cfg);

/*
 * 扩展接口处理(同步)
 * indata       : 输入数据
 * outdata      : 输出数据, 必须与输入数据分开, 且容量不小于 out_buf_size
 * indata_len   : 输入数据字节长度
 * out_buf_size : outdata 的字节容量
 * 返回实际输出字节数, 失败返回 0
 */
u32 audio_eq_coeff_run_ex(void *hdl, void *indata, void *outdata, u32 indata_len, u32 out_buf_size);

/*
 * 扩展接口更新系数(段数不可变)
 * out_ch_num 必须与打开时一致
 * coeff 布局与 audio_eq_coeff_open_ex 相同
 */
int audio_eq_coeff_update_ex(void *hdl, const void *coeff, u8 out_ch_num);

/*eq 打开(支持配置数据输入输出的排放方式块模式和序列模式)
*coeff:nsection个二阶IIR滤波器。每5个系数对应一个二阶的IIR滤波器.
       每个系数都是float类型,左右声道使用同一分系数.
       b0 b1 b2 a1 a2对应coeff排列如下：
                                        coeff[0]:b0
                                        coeff[1]:-a2
                                        coeff[2]:b2 / b0
                                        coeff[3]:-a1
                                        coeff[4]:b1 / b0
 *nsection    :系数表的段数(二阶滤波器个数)
 *sample_rate :采样率
 *ch_num      :输入/输出通道数（1~8, 相等时使用NORMAL模式)
 *in_mode     :eq输入数据位宽，2:float, 1：输入32bit数据， 0：输入16bit是数据
 *out_mode    :eq输出数据位宽，2:float, 1：输出32bit数据， 0：输出16bit是数据
 *data_in_mode :输入数据的排放方式，块模式：BLOCK_DAT_IN, 序列模式:SEQUENCE_DAT_IN
 *data_out_mode:输出数据的排放方式,块模式：BLOCK_DAT_OUT, 序列模式:SEQUENCE_DAT_OUT
 *return      :返回句柄
 *注意        :使用out_mode的高16bit传递eq core num (JL703N是双eq核 0:指定使用核0， 1：指定使用核1)
 * */
void *audio_eq_coeff_open_adv(void *coeff, u8 nsection, u32 sample_rate, u32 ch_num, u32 in_mode, u32 out_mode, u32 data_in_mode, u32 data_out_mode);


/*eq 打开(数据输入输出的排放方式仅支持序列模式)
 *coeff:nsection个二阶IIR滤波器。每5个系数对应一个二阶的IIR滤波器。
        每个系数都是float类型,左右声道使用同一分系数.
        b0 b1 b2 a1 a2对应coeff排列如下：
                                        coeff[0]:b0
                                        coeff[1]:-a2
                                        coeff[2]:b2 / b0
                                        coeff[3]:-a1
                                        coeff[4]:b1 / b0
 *nsection    :系数表的段数(二阶滤波器个数)
 *sample_rate :采样率
 *ch_num      :输入/输出通道数（1~8, 相等时使用NORMAL模式)
 *in_mode     :eq输入数据位宽，2:float, 1：输入32bit数据， 0：输入16bit是数据
 *out_mode    :eq输出数据位宽，2:float, 1：输出32bit数据， 0：输出16bit是数据
 *return      :返回句柄
 * */
void *audio_eq_coeff_open(void *coeff, u8 nsection, u32 sample_rate, u32 ch_num, u32 in_mode, u32 out_mode);

/*eq 处理
 *hdl        :audio_eq_coeff_open返回的句柄
 *indata     :输入buf
 *outdata    :eq处理后输出数据存放的buf
 *indata_len :输入数据的字节长度,单位byte
 * */
void audio_eq_coeff_run(void *hdl, void *indata, void *outdata, u32 indata_len);

/*eq 更新滤波器系数
 *hdl   :audio_eq_coeff_open返回的句柄
 *coeff :需要更新的滤波器系数（段数不可变）
 * */
void audio_eq_coeff_update(void *hdl, void *coeff);

/*eq 关闭
 *hdl  :audio_eq_coeff_open返回的句柄
 * */
void audio_eq_coeff_close(void *hdl);

#if 0
void *user_eq_hdl;
float user_coeff[5] = {1, 0, 0, 0, 0}; //直通的系数
void audio_hw_eq_process_demo()
{
    u32 ch_num = 2;	//通道数
    u32 sample_rate = 44100;//采样率
    u32 in_bit_width = 1;//32bit
    u32 out_bit_width = 1;//32bit
    u8 nsection = 1;//滤波器个数
    //open
    user_eq_hdl = audio_eq_coeff_open(user_coeff, nsection, sample_rate, ch_num, in_bit_width, out_bit_width);

    //run
    s16 *in_data_addr = ?;
    s16 *out_data_addr = ?;
    u32 in_data_len = ?;
    audio_eq_coeff_run(user_eq_hdl, in_data_addr, out_data_addr, in_data_len);

    //update ceoff tab
    //set coeff to eq
    audio_eq_coeff_update(user_eq_hdl, user_coeff);

    //close
    audio_eq_coeff_close(user_eq_hdl);
    user_eq_hdl = NULL;
}
#endif

#endif

