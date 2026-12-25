/**
 * @file mp4_audio.h
 * @brief MP4 音轨播放（AAC/MP3）：独立线程 + video_rx_player 流水线。
 */
#ifndef __MP4_AUDIO_H__
#define __MP4_AUDIO_H__

#include <stdint.h>

#include "mp4_demux.h"

struct mp4_audio_cfg {
    struct mp4_demux *demux;    /* 只读共享；生命周期必须覆盖 mp4_audio_stop() */
    const char *path;           /* 与视频各自独立打开，避免共享 seek 位置 */
    int repeat;                 /* 与视频同语义；-1 = 无限循环 */
};

/**
 * @brief 起音频线程并打开 jlstream 播放。无音轨时返回 VIDEO_PLAYER_ERR_STATE（非致命）。
 * @return VIDEO_PLAYER_OK / VIDEO_PLAYER_ERR_*
 */
int mp4_audio_start(const struct mp4_audio_cfg *cfg);

/** @brief 停线程、关流水线；可重复调用。 */
void mp4_audio_stop(void);

/** @brief 暂停/恢复喂帧(视频暂停时调用, 防音轨继续跑导致 A/V 永久不同步)。 */
void mp4_audio_set_paused(int on);

/** @brief 清上一轮错误/进度计数（新一次打开前调用）。 */
void mp4_audio_reset(void);

int mp4_audio_is_running(void);

/**
 * @brief 音频播放时钟（ms）：已经播出去的音频媒体位置 = 已送入流水线的位置减去
 *        管道内尚未播完的缓存（真实 DAC 相位，不依赖墙钟外推）。
 *        视频端以音频为主时钟做 A/V 节拍；无音频/未起播/已停时返回 -1，调用方退回墙钟。
 * @param out_ms 输出当前位置，可为 NULL（仅查询是否可用）
 * @return 0 成功；-1 音频时钟不可用
 */
int mp4_audio_get_clock_ms(uint32_t *out_ms);

/** @brief 累计坏样本/读失败次数（统计用）。 */
uint32_t mp4_audio_errors(void);

#endif /* __MP4_AUDIO_H__ */
