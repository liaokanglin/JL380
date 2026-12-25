#ifndef _AUDIOEFFECT_DATATYPE_
#define _AUDIOEFFECT_DATATYPE_

enum PCMDataType {
    DATA_INT_16BIT = 0,
    DATA_INT_32BIT,
    DATA_FLOAT_32BIT
};

typedef struct _af_DataType_ {
    unsigned char IndataBit;//输入数据bit类型
    unsigned char OutdataBit;//输出数据bit类型
    char IndataInc;//输入数据相同通道的下一个点间隔
    char OutdataInc;//输出数据相同通道的下一个点间隔
    char Qval;//位宽
} af_DataType;


enum {
    af_DATABIT_NOTSUPPORT = 0x404   //不支持的PCM数据类型返回错误
};

/* 分段输出描述：一次 run 的输出可以拆成若干段，段 i 覆盖算法输出交织布局里的
 * [ch_start, ch_start + ch_num) 路，数据写到 data(每点 ch_num 个样点)。
 * 用途是"算法直写各 oport frame"，省掉中间的交织 buf 与节点侧解交织。
 * 段表由节点按 oport_map 组出来(见 vs_node_run_frame)。
 * 本头文件是自包含的(不 include 任何东西)，类型只用 unsigned char。 */
struct effects_out_seg {
    void *data;
    unsigned char ch_start;     //在本段所属的交织布局里的起始声道
    unsigned char ch_num;       //本段包含的声道数
    unsigned char bit_wide;     //1 = 32bit 容器, 0 = 16bit
};

struct effects_func_api {
    unsigned int(*need_buf)(void *param);
    unsigned int(*tmp_buf_size)(void *param);
    int (*init)(void *ptr, void *param, void *tmpbuf);
    int (*set_tmpbuf)(void *ptr, void *tmpbuf);
    int (*run)(void *ptr, void *indata, void *outdata, int PointsPerChannel);
    int (*update)(void *ptr, void *param);
    /* 分段输出开关(可选)：segs 非空时模块把结果按段写平面(忽略 outdata)；
     * segs == NULL 时清空、退回交织写。未实现(NULL)则框架永不直写该模块。
     * 必须加在末尾：各模块用指定初始化器，新增字段自动为 NULL。 */
    int (*set_out_seg)(void *ptr, const struct effects_out_seg *segs, unsigned char seg_num);
};

struct hard_eq_func {
    void *(*open)(void *coeff, unsigned char nsection, unsigned int sample_rate, unsigned int ch_num, unsigned int in_mode, unsigned int out_mode);
    void(*run)(void *hdl, void *indata, void *outdata, unsigned int indata_len);
    void(*update)(void *hdl, void *coeff);
    void(*close)(void *hdl);
};

#endif
