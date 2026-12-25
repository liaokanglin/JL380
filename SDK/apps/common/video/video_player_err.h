/**
 * @file video_player_err.h
 * @brief 视频播放模块统一错误码表（ANI / MP4 后端共用一张表）。
 *        0 成功；负值按层分段：通用 -1..-9 / 容器文件 -10..-19 /
 *        解码器 -20..-29 / 显示后端 -30..-39。
 *        本头不包含任何 SDK 头文件，可被"禁止包含 <stdio.h>/fs.h"的
 *        编译单元（如 minimp4 移植壳）安全包含。
 */
#ifndef __VIDEO_PLAYER_ERR_H__
#define __VIDEO_PLAYER_ERR_H__

/* 新增码只在所属段内追加，不复用已有数值。 */
enum video_player_err {
    VIDEO_PLAYER_OK = 0,

    /* 通用 */
    VIDEO_PLAYER_ERR_PARAM      = -1,   /* 入参为空 / 越界 */
    VIDEO_PLAYER_ERR_STATE      = -2,   /* 状态不允许（重复 open、未 open） */
    VIDEO_PLAYER_ERR_NO_MEM     = -3,   /* 缓冲区申请失败 */
    VIDEO_PLAYER_ERR_TASK       = -4,   /* 播放任务创建/删除失败 */

    /* 容器 / 文件（ani_demux / mp4_demux） */
    VIDEO_PLAYER_ERR_OPEN       = -10,  /* 文件打不开 */
    VIDEO_PLAYER_ERR_FILE_SIZE  = -11,  /* 文件尺寸不合适（过小或超出支持范围） */
    VIDEO_PLAYER_ERR_MAGIC      = -12,  /* 魔数不识别（非 ANI0/ANI1/ANI2） */
    VIDEO_PLAYER_ERR_HEADER     = -13,  /* 头字段非法（索引长度 / 数据区越界） */
    VIDEO_PLAYER_ERR_READ       = -14,  /* 读文件失败或长度不足 */
    VIDEO_PLAYER_ERR_UNIT       = -15,  /* 帧单元长度非法 */
    VIDEO_PLAYER_ERR_CODEC      = -16,  /* 轨道编码不支持（非 H.264 / 非 AAC、MP3） */

    /* MP4 码流层（mp4_annexb：AVCC → Annex-B） */
    VIDEO_PLAYER_ERR_ANNEXB_NAL      = -17,  /* NAL 长度字段非法 / NAL 数超限 */
    VIDEO_PLAYER_ERR_ANNEXB_OVERFLOW = -18,  /* 转换输出超出预分配缓冲 */

    /* 解码器 */
    VIDEO_PLAYER_ERR_DEC_ALLOC  = -20,  /* 解码句柄申请失败 */
    VIDEO_PLAYER_ERR_DEC_INIT   = -21,  /* 解码器初始化失败 */
    VIDEO_PLAYER_ERR_DEC_FRAME  = -22,  /* 首帧解不出来 */

    /* 显示后端（ani_sink / mp4） */
    VIDEO_PLAYER_ERR_SINK_MODE  = -30,  /* 不支持的 sink 模式 */
    VIDEO_PLAYER_ERR_SINK_OPEN  = -31,  /* fb / GPU 后端打开失败 */
    VIDEO_PLAYER_ERR_SINK_PUSH  = -32,  /* 单帧投递失败（取图或拷贝） */
};

/* 错误码转文本，供日志直接打印；未知码返回 "unknown"。 */
static inline const char *video_player_err_str(int err)
{
    switch (err) {
    case VIDEO_PLAYER_OK:
        return "ok";
    case VIDEO_PLAYER_ERR_PARAM:
        return "bad param";
    case VIDEO_PLAYER_ERR_STATE:
        return "bad state";
    case VIDEO_PLAYER_ERR_NO_MEM:
        return "no mem";
    case VIDEO_PLAYER_ERR_TASK:
        return "task";
    case VIDEO_PLAYER_ERR_OPEN:
        return "file open";
    case VIDEO_PLAYER_ERR_FILE_SIZE:
        return "file too small";
    case VIDEO_PLAYER_ERR_MAGIC:
        return "bad magic";
    case VIDEO_PLAYER_ERR_HEADER:
        return "bad header";
    case VIDEO_PLAYER_ERR_READ:
        return "read fail";
    case VIDEO_PLAYER_ERR_UNIT:
        return "bad unit";
    case VIDEO_PLAYER_ERR_CODEC:
        return "codec";
    case VIDEO_PLAYER_ERR_ANNEXB_NAL:
        return "annexb nal";
    case VIDEO_PLAYER_ERR_ANNEXB_OVERFLOW:
        return "annexb overflow";
    case VIDEO_PLAYER_ERR_DEC_ALLOC:
        return "dec alloc";
    case VIDEO_PLAYER_ERR_DEC_INIT:
        return "dec init";
    case VIDEO_PLAYER_ERR_DEC_FRAME:
        return "dec first frame";
    case VIDEO_PLAYER_ERR_SINK_MODE:
        return "sink mode";
    case VIDEO_PLAYER_ERR_SINK_OPEN:
        return "sink open";
    case VIDEO_PLAYER_ERR_SINK_PUSH:
        return "sink push";
    default:
        return "unknown";
    }
}

#endif /* __VIDEO_PLAYER_ERR_H__ */
