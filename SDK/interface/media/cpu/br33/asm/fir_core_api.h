
#ifndef FIR_CORE_API_H
#define FIR_CORE_API_H

#include "generic/typedef.h"
#include "system/spinlock.h"
#include "generic/list.h"
#include "os/os_api.h"
#include "effects/AudioEffect_DataType.h"

/*
 * FIR 硬件加速模块对外接口
 *
 * 使用流程：
 *   1. fir_hardware_init()       : 全局初始化一次，设置每声道最大帧长；
 *   2. fir_getbuf()              : 按参数算出工作 buf 需要多大；
 *   3. fir_init()                : 传入工作 buf 和参数，初始化一路 FIR；
 *   4. fir_run()                 : 处理数据，可以重复调用；
 *   5. fir_uninit()              : 关闭该路 FIR。
 *
 * 工作 buf 由调用者自己申请和释放，大小由 fir_getbuf() 给出。
 * 不支持运行时更新系数，需要更换系数时必须先 fir_uninit() 再重新 fir_init()。
 */

/*
 * PCM 数据类型，取值与 struct fir_DataType::OutdataBit 一一对应。
 * 注意：IndataBit 只有 0/1 两种取值(0:16bit 1:32bit)，与本枚举不一致，不要混用。
 */
enum FIR_PCMDataType {
    FIR_DATA_INT_16BIT = 0,
    FIR_DATA_INT_24BIT,     //仅输出支持 24bit，输入没有 24bit
    FIR_DATA_INT_32BIT
};

/* af_DATABIT_NOTSUPPORT = 0x404 如果是错误的类型，或者sdk不支持的数据类型，返回该值，由初始化调用，int型返回 */

/*
 * FIR 模块全局管理结构体，整个系统只有一个(定义在 fir_core.c)，不需要用户定义
 */
struct fir_core {
    struct list_head head;            //已初始化的 FIR 实例链表
    OS_MUTEX mutex;                   //保护 init/run/uninit 的互斥锁
    u32 cur_ch;                       //当前正在运算的实例地址，同一实例连续运算时不用重复配置硬件
    spinlock_t lock;                  //保护链表和 active 标志，会被 FIR 中断调用
    u32 max_frame_length;             //每个声道的最大点数，由 fir_hardware_init() 设置
};


/*
 * PCM 数据格式，描述输入输出数据的位宽和存放方式
 */
struct fir_DataType {
    unsigned char IndataBit;          //输入位宽 0:16bit 1:32bit
    unsigned char OutdataBit;         //输出位宽 0:16bit 1:24bit 2:32bit
    char IndataInc;                   //输入各通道间隔点数 1:块模式(AABB) n:交织模式(ABAB)，n 为通道数
    char OutdataInc;                  //输出各通道间隔点数 1:块模式(AABB) n:交织模式(ABAB)，n 为通道数
    char Qval;                        //PCM 数据的 Q 值 16bit:15 32bit:23，仅作描述，驱动内部不使用
};


/*
 * FIR 初始化参数
 */
struct fir_param {
    char fir_ch;                      //通道数 1~16，硬件是 4bit 字段，存放的是 fir_ch - 1
    char shift;                       //系数 Q 值 0~31；小于 8 时驱动会把系数左移补齐到 Q8，
    //补不下的部分转为信号放大(见 fir_driv_num::Q_signal)，硬件始终按 Q8 运算
    char dsf;                         //下采样系数 0~15，每 (dsf + 1) 个点抽取 1 个点，0 表示不抽取
    char close_flag;                  //非 0 时 fir_update() 会关闭该路 FIR
    short fir_tap;                    //tap 数(系数个数)
    char  reserve[2];                 //保留
    struct fir_DataType ft;           //PCM 数据格式
    short **fir_cbuf;                 //各通道系数表指针数组，元素个数为 fir_ch；
    //系数按自然顺序排列(第 1 个系数对应最早的数据)，Q 值为 shift，
    //由 fir_init() 内部拷贝并翻转，初始化完成后调用者可以释放
};

/*
 * 计算一路 FIR 需要的工作 buf 大小，单位 byte。
 * 依赖 fir_hardware_init() 设置的帧长，必须先调用 fir_hardware_init()。
 * 返回 0 表示该位宽组合不支持。
 */
int fir_getbuf(struct fir_param *fp);

/*
 * 初始化一路 FIR。
 * ptr : 工作 buf，大小由 fir_getbuf() 给出
 * fp  : FIR 参数
 * tmp : 配通用固件用，接口内没有使用，填 NULL 即可
 * 返回 0 成功，-1 表示 ptr 为空。
 * 注意：参数超出硬件限制时不会返回错误，而是置位内部的 error 标志，
 *       此后 fir_run() 会直接返回、没有任何输出，需要调用者自行检查。
 */
int fir_init(void *ptr, struct fir_param *fp, void *tmp);

/*
 * 非首次初始化调用，可通过 fp->close_flag 关闭该路 FIR。
 * 注意：不支持用它更新系数，需要更换系数请先 fir_uninit() 再重新 fir_init()。
 */
int fir_update(void *ptr, struct fir_param *fp);

/*
 * 处理数据。
 * ptr              : fir_init() 传入的工作 buf
 * indata / outdata : 输入/输出 buf，支持两者同地址
 * PointsPerChannel : 每声道的点数(不是总点数)
 * 超过最大帧长时会自动分帧，调用者不用关心。
 */
void fir_run(void *ptr, void *indata, void *outdata, int PointsPerChannel);

/*
 * 关闭一路 FIR，释放内部申请的系数 buf，但不释放调用者的工作 buf。
 */
void fir_uninit(void *ptr);

/*
 * 返回适配通用音效固件的接口表，供通用固件内部使用，一般不需要直接调用
 */
struct effects_func_api *fir_core_ops();

/*
 * FIR 硬件全局初始化，整个系统只需调用一次，重复调用直接返回。
 * max_framelength : 每个声道的最大点数，填 0 时使用默认值 FIR_MAX_FRAME_LEN(128)。
 * 必须在 fir_getbuf() 之前调用。
 */
void fir_hardware_init(int max_framelength);

/* 注意事项： */
// 1.buflen 单通道fir缓存点数，应为帧长N+tap数L（fir缓存是循环buf，固定帧长，帧长10，tap数10，buflen=20）,
// 在交织的存储中，该值换算为字节不能超过8192字节，比如ABAB类型FIR缓存N点，32bit，需满足N*4*通道数<8192；
// 在块状的存储中，该值换算为字节不能超过8192字节，比如AABB类型FIR缓存N点，32bit，需满足N*4<8192；(这里不乘通道数)
// 2.硬件流程要求shift移位不能小于8，输入的系数和信号的总移位要不小于8
// 3.dsf表示下采样，从第一个点开始抽取，dsf+1倍抽，比如ABAB类型原输出为01 23 45 67 89 ，dsf=1输出为23 67
// AABB类型原输出为01234 56789 ，dsf=1输出为1368
// 3.sdf=0，输入len个，输出len个数据；
/* 4.支持输入输出同地址 */
#endif // !FIR_CORE_API_H
