/**
 * @file mp4_demux.h
 * @brief MP4 解复用对上层（mp4_player / mp4_audio）的接口。opaque 句柄，
 *        不暴露 minimp4 类型，也不依赖 SDK 头（可被 freestanding 单元包含）。
 */
#ifndef __MP4_DEMUX_H__
#define __MP4_DEMUX_H__

#include <stdint.h>

#include "video_player_err.h"

/* 轨道音频编码。 */
enum mp4_audio_codec {
    MP4_AUDIO_NONE = 0,
    MP4_AUDIO_AAC,
    MP4_AUDIO_MP3,
};

/* info.unsupported 位：用于把"为什么打不开/没声音"打清楚。 */
#define MP4_DEMUX_UNSUP_VIDEO       (1u << 0)   /* 有视频轨但非 H.264(avc1) */
#define MP4_DEMUX_UNSUP_AUDIO       (1u << 1)   /* 有音频轨但既非 AAC 也非 MP3 */
#define MP4_DEMUX_NO_VIDEO          (1u << 2)   /* 完全没有视频轨 */
#define MP4_DEMUX_MP3_FALLBACK      (1u << 3)   /* AAC 不可用，已退到 MP3 轨 */

#define MP4_DEMUX_TRACK_NONE        0xFFFFFFFFu

struct mp4_sample {
    uint32_t offset;        /* 样本在文件中的偏移 */
    uint32_t size;          /* 字节数 */
    uint32_t dts;           /* 轨道 timescale 单位 */
    uint32_t pts;           /* 同上；无 ctts 时 == dts */
    uint32_t duration;      /* 同上 */
};

struct mp4_demux_info {
    uint32_t file_size;
    uint32_t duration_ms;
    uint32_t unsupported;

    uint32_t video_track;       /* 轨道号；无视频轨时无意义 */
    uint32_t video_samples;
    uint32_t video_timescale;
    uint32_t video_max_sample;  /* stsz 中最大样本字节数 */
    uint16_t width;
    uint16_t height;
    uint8_t length_size;        /* AVCC NAL 长度字段字节数，1..4 */

    uint32_t audio_track;
    uint32_t audio_samples;
    uint32_t audio_timescale;
    uint32_t audio_max_sample;
    uint32_t audio_skip_samples;/* edts/elst 声明的起始跳过样本数（编码器延迟），0 = 不跳 */
    uint32_t audio_sample_rate; /* 采样率（AAC 为 ASC 核心层采样率） */
    uint16_t audio_channels;
    uint8_t audio_codec;        /* enum mp4_audio_codec */
};

struct mp4_demux;

/**
 * @brief 打开并解析 MP4，选定 H.264 视频轨与音频轨（AAC 优先，其次 MP3）。
 * @param err 输出 enum video_player_err；可为 NULL
 * @return 句柄；失败返回 NULL
 */
struct mp4_demux *mp4_demux_open(const char *path, int *err);

/** @brief 释放句柄（内部先 MP4D_close 再释放自身）。NULL 安全。 */
void mp4_demux_close(struct mp4_demux *d);

/** @brief 取解析结果快照（结构体拷贝，调用方无需持有指针）。 */
void mp4_demux_get_info(const struct mp4_demux *d, struct mp4_demux_info *info);

/**
 * @brief 查询第 idx 个视频/音频样本的位置与时间戳。
 *        同步样本（IDR）判定不在这里做：minimp4 的 is_sync 是 O(stss) 线性扫描，
 *        改由 mp4_annexb 转换时按 NAL 类型（5 = IDR）给出，便于决定是否补发参数集。
 * @return 0 成功；VIDEO_PLAYER_ERR_PARAM 越界/空参；VIDEO_PLAYER_ERR_UNIT 索引字段非法
 */
int mp4_demux_video_sample(struct mp4_demux *d, uint32_t idx, struct mp4_sample *s);
int mp4_demux_audio_sample(struct mp4_demux *d, uint32_t idx, struct mp4_sample *s);

/**
 * @brief H.264 参数集（SPS/PPS 逐 NAL 加 00 00 00 01 起始码）blob。
 *        只对 avc1 视频轨有效；无参数集时返回 NULL。
 */
const uint8_t *mp4_demux_param_sets(const struct mp4_demux *d, uint32_t *len);

/**
 * @brief AAC AudioSpecificConfig 原始字节（无 ADTS 头）。MP3 轨或无 esds 时返回 NULL。
 */
const uint8_t *mp4_demux_asc(const struct mp4_demux *d, uint32_t *len);

#endif /* __MP4_DEMUX_H__ */
