
#ifndef  AUDIO_FIR_CORE_H
#define  AUDIO_FIR_CORE_H

/*
 * 打开 EXPORT_PLATFORM_AUDIO_FIR_ENABLE 时，把 FIR 模块的对外接口
 * (asm/fir_core_api.h、asm/fir_core.h) 一起导出，供外部模块使用。
 */
#if defined(EXPORT_PLATFORM_AUDIO_FIR_ENABLE) && EXPORT_PLATFORM_AUDIO_FIR_ENABLE
#include "asm/fir_core.h"
#include "asm/fir_core_api.h"
#endif

/*
 * FIR 参数结构体，供在线调试工具下发参数使用。
 * 结构体尾部带柔性数组，实际长度 = sizeof(struct fir_param_tool_set) + filter_len，
 * filter_len 的单位是字节。
 */
struct fir_param_tool_set {
    int is_bypass;      //非 0 表示直通，不做滤波
    u8 shift;           //系数 Q 值，含义同 struct fir_param::shift
    u8 dsf;             //下采样系数，含义同 struct fir_param::dsf
    u16 filter_len;     //系数表字节数(tap 数 * sizeof(short))
    short filter[0];    //系数表，按自然顺序排列，共 filter_len / sizeof(short) 个系数
} __attribute__((packed));  //打包，保证结构体大小与工具下发的数据严格一致

#endif
