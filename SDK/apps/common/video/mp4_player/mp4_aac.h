/**
 * @file mp4_aac.h
 * @brief MP4 裸 AAC 样本 → LATM AudioMuxElement 封装 + ASC 解析。
 *
 * br33 的 AAC 解码插件按 audio_config.c 的 AAC_DEC_MP4A_LATM_ANALYSIS=1 配置解码器
 * （SET_PARSE_CONTAINER 的 parse/cpresent 都为 1），只接受
 * 「StreamMuxConfig + PayloadLengthInfo + 裸 AU」的 AudioMuxElement；
 * 补 ADTS 头会被它当成 LATM 的 useSameStreamMux 去解析，必然报 aac error 0x61。
 *
 * LATM 单元布局（位连续，尾部 3bit 补 0，所以单元首尾字节对齐，可直接拼接）：
 *   bit0..44     StreamMuxConfig（45bit，含 16bit ASC + frameLengthType=0）
 *   bit45..      PayloadLengthInfo（8bit 累加，255 逃逸）
 *   其后         AU 载荷，起点 bit(45+8L) = 6+L 字节的第 5 位之后
 */
#ifndef __MP4_AAC_H__
#define __MP4_AAC_H__

#include <stdint.h>

#define MP4_AAC_LATM_HDR_MAX        13u     /* 7 + 载荷/255，载荷 1535 时 L=7 → 13 字节 */
#define MP4_AAC_LATM_MAX_FRAME      1535u   /* 解码器判据 (载荷-1) > 1534 即报错 */
/* 解码器每帧先读 20 B，再补 (载荷-20+头字节)；单元短于 20 B 会吞掉下一单元的字节。
 * 13（最小载荷）+ 7（头） = 20。 */
#define MP4_AAC_LATM_MIN_FRAME      13u

#define MP4_AAC_OK                  0
#define MP4_AAC_ERR_PARAM           (-1)
#define MP4_AAC_ERR_ASC             (-2)    /* ASC 字段非法/越界 */
#define MP4_AAC_ERR_RATE            (-3)    /* 采样率无法映射到索引 */
#define MP4_AAC_ERR_FRAME           (-4)    /* 帧长超出解码器上限 */

struct mp4_aac_cfg {
    uint8_t object_type;    /* 核心层 audioObjectType（SBR 已剥掉） */
    uint8_t sample_index;   /* sampling_frequency_index（核心采样率） */
    uint8_t channels;       /* channel_configuration，1..7 */
    uint8_t sbr;            /* ASC 显式声明 SBR/PS */
    uint32_t sample_rate;   /* 核心采样率 Hz */
};

/**
 * @brief 解析 ASC（esds 的 DecoderSpecificInfo）。
 * @param fallback_channels ASC 里 channelConfiguration=0 时的兜底声道数
 */
int mp4_aac_parse_asc(const uint8_t *asc, uint32_t len, uint8_t fallback_channels,
                      struct mp4_aac_cfg *cfg);

/** @brief 无 ASC 时的兜底：按采样率/声道直接构造（AAC-LC）。 */
int mp4_aac_default_cfg(uint32_t sample_rate, uint16_t channels, struct mp4_aac_cfg *cfg);

/** @brief LATM 头字节数 = 6 + ceil(payload_len/255)。 */
uint32_t mp4_aac_latm_hdr_len(uint32_t payload_len);

/**
 * @brief 写 45bit StreamMuxConfig + PayloadLengthInfo，端点字节低 3bit 清 0 留给载荷。
 * @param dst 容量至少 mp4_aac_latm_hdr_len(payload_len) 字节
 * @return 头字节数，<0 失败
 */
int mp4_aac_latm_header(const struct mp4_aac_cfg *cfg, uint32_t payload_len, uint8_t *dst);

/**
 * @brief 载荷就地左移 3bit 对齐到 bit(45+8L)，溢出的高 3bit 并进 unit[hlen-1] 低 3bit。
 * @param unit 头已由 mp4_aac_latm_header 写好、载荷已读在 unit+hlen 处
 */
void mp4_aac_latm_pack(uint8_t *unit, uint32_t hlen, uint32_t payload_len);

#endif /* __MP4_AAC_H__ */
