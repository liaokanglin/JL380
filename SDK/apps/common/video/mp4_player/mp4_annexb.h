/**
 * @file mp4_annexb.h
 * @brief MP4(AVCC/长度前缀) → Annex-B(起始码) 转换器。
 *        输出缓冲预分配一次（PSRAM），逐帧复用，不在热路径 malloc。
 */
#ifndef __MP4_ANNEXB_H__
#define __MP4_ANNEXB_H__

#include <stdint.h>

#include "video_player_err.h"   /* 统一错误码：VIDEO_PLAYER_OK / VIDEO_PLAYER_ERR_* / VIDEO_PLAYER_ERR_ANNEXB_* */

/* 单帧 NAL 数上限：正常码流每帧 1~8 个；超限按非法样本处理，避免缓冲无界增长。 */
#define MP4_ANNEXB_MAX_NAL          128u
#define MP4_ANNEXB_NAL_IDR          5u
#define MP4_ANNEXB_NAL_SPS          7u
#define MP4_ANNEXB_NAL_PPS          8u

struct mp4_annexb {
    uint8_t *buf;           /* buf[0, param_len) 参数集前缀区；每帧输出固定从 param_len 起写 */
    uint8_t *params;        /* 参数集原始副本（buf 尾部）。解码器会原地改写输入（去防竞争
                             * 字节），前缀每次补发前都必须从这里重新拷回 buf。 */
    uint32_t cap;
    uint32_t len;           /* 本次可喂解码器的字节数（从 out_off 起算） */
    uint32_t out_off;       /* 本次输出起点：含参数集前缀为 0，否则 param_len */
    uint32_t param_len;
    uint8_t length_size;
};

/**
 * @brief 初始化：预分配 param_len + max_sample + 4*MAX_NAL 字节，并把参数集拷到头部。
 * @param max_sample 最大单帧样本字节数（mp4_demux_info.video_max_sample）
 * @param param_sets Annex-B 参数集 blob（mp4_demux_param_sets）
 */
int mp4_annexb_init(struct mp4_annexb *ab, uint32_t max_sample, uint8_t length_size,
                    const uint8_t *param_sets, uint32_t param_len);

/** @brief 释放缓冲；NULL / 未初始化安全。 */
void mp4_annexb_exit(struct mp4_annexb *ab);

/**
 * @brief 把一个 AVCC 样本转成 Annex-B。
 * @param force_params 非 0 时无条件在帧首补发参数集
 * @param has_idr      输出：本帧是否含 IDR（含则自动补发参数集），可为 NULL
 * @return VIDEO_PLAYER_OK / 负值（统一错误码：VIDEO_PLAYER_ERR_PARAM、VIDEO_PLAYER_ERR_NO_MEM、
 *         VIDEO_PLAYER_ERR_ANNEXB_NAL、VIDEO_PLAYER_ERR_ANNEXB_OVERFLOW）
 */
int mp4_annexb_convert(struct mp4_annexb *ab, const uint8_t *raw, uint32_t raw_len,
                       int force_params, int *has_idr);

/** @brief 转换结果（含参数集前缀时从参数集起）。 */
const uint8_t *mp4_annexb_data(const struct mp4_annexb *ab);
uint32_t mp4_annexb_len(const struct mp4_annexb *ab);

/**
 * @brief 判断 avcC 参数集里的 PPS 是否 CABAC（entropy_coding_mode_flag=1）。
 *        TinyH264 只支持 CAVLC（Baseline），Main/High 档必解不出。
 * @return 1 CABAC；0 CAVLC / 无 PPS / 解析失败（不误拦）
 */
int mp4_annexb_params_cabac(const uint8_t *param_sets, uint32_t param_len);

/**
 * @brief 解析 avcC 参数集里第一条 SPS 的编码尺寸。
 *        零拷贝共享输出必须知道解码器的真实 coded 尺寸（容器 stsd 的尺寸可能
 *        与 SPS 不一致，例如 240x320 竖屏与 320x240 的宏块数相同）。
 * @param param_sets Annex-B 参数集 blob（mp4_demux_param_sets）
 * @param w/h        输出：coded 宽高（宏块对齐后）
 * @param has_crop   输出：SPS 是否带 frame_cropping（带裁剪时显示尺寸 != coded，
 *                   原地重排无法裁剪，调用方应回退拷贝路径）；可为 NULL
 * @return 0 成功；非 0 解析失败（调用方按不支持处理，不误开零拷贝）
 */
int mp4_annexb_params_sps_size(const uint8_t *param_sets, uint32_t param_len,
                               uint32_t *w, uint32_t *h, int *has_crop);

/**
 * @brief 在已转换的 Annex-B 单元里找 SPS 并解析尺寸。
 *        用来在喂解码器之前发现 in-band SPS 与 avcC 不一致（零拷贝共享输出
 *        要求整个会话 coded 恒定 320x240）。
 * @return 1 找到并解析成功（w/h/crop 有效）；0 本单元无 SPS；-1 解析/一致性失败
 */
int mp4_annexb_sps_in_buffer(const uint8_t *buf, uint32_t len,
                             uint32_t *w, uint32_t *h, int *has_crop);

#endif /* __MP4_ANNEXB_H__ */
