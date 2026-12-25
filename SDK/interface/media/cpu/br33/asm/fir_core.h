

#ifndef  FIR_CORE_H
#define  FIR_CORE_H
#include "includes.h"
#include "fir_core_api.h"

#define FIR_MAX_FRAME_LEN  (128)//每个声道的最大点数，fir_hardware_init() 入参为 0 时使用该默认值
/* #define max_framelength  FIR_MAX_FRAME_LEN */

/*
 * 单个通道的运算中间数据
 */
typedef struct fir_driv_num_ {
    int count_save;             //输入循环 buf 当前的写位置(按点计)，块模式(AABB)下每个通道各有一个
    short Q_signal;             //需要信号放大的位数；系数补齐到 Q8 时超出 15bit 的部分改为放大信号
    JL_FIRBUF_TypeDef fir_buf;  //硬件运算 buf，含循环 buf 的读写指针和内部状态
} fir_driv_num;

/*
 * 一路 FIR 的实例结构体，工作 buf 的首部就是它，后面紧跟柔性数组 pool。
 * pool 的布局依次为：fd[fir_ch] -> fir_para[fir_ch] -> 输入循环 buf -> 输出 buf，
 * 总大小由 fir_getbuf() 算出，调用者按该大小申请即可，不需要自己计算各段偏移。
 */
typedef struct fir_config_ { //
    struct fir_param fp;        //用户参数的内部副本，驱动会修改其中的 shift 等字段
    fir_driv_num *fd;           //各通道的运算中间数据，指向 pool 起始处
    JL_FIRPARA_TypeDef *fir_para;//各通道给硬件用的参数表，紧跟在 fd 后面
    int count_dsf;              //下采样累计点数，块模式(AABB)输出时用来算本次输出多少个点
    int res;                    //count_dsf 对 (dsf + 1) 取余的结果，用于跨帧保持抽取相位
    int remain;                 //用于判断当前剩余的数据(分帧用)
    short fir_buflen;           //单通道tap数缓存+最大帧长；init后对于AABB类型意思不变，ABAB类型表示各通道相加的总长度用于，标定硬件通道的计算长度
    void *fir_ibuf_;            //循环buf，紧跟在 fir_para 后面
    void *fir_obuf_;            //输出 buf，紧跟在输入循环 buf 后面
    int PerChannel_point;       //本次 fir_run() 每声道的点数，块模式输出时作为通道间偏移
    volatile OS_SEM sem;        //等待硬件运算完成的中断信号量
    struct list_head entry;     //挂到 fir_core::head 链表
    void *fp_update;            //预留给更新接口使用
    u8 active;                  //硬件正在运算该实例
    u8 update;                  //有待更新的参数
    u8 init;                    //已初始化
    u8 error;                   //参数超限标志，置位后 fir_run() 直接返回，没有任何输出
    short pool[0];              //柔性数组，各段 buf 从这里开始
} fir_config;






#endif // ! FIR_CORE_H
