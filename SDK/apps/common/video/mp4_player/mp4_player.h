/**
 * @file mp4_player.h
 * @brief MP4(H264 + AAC/MP3) 播放后端：对外 API + 视频播放源 video_src_mp4。
 *        视频链路与 ANI 一致（TinyH264 → ani_sink FB 直写），音频走 mp4_audio。
 */
#ifndef __MP4_PLAYER_H__
#define __MP4_PLAYER_H__

#include "system/includes.h"

#include "ani_player.h"     /* struct video_player_cfg / video_player_src / 错误码 */

struct mp4_player_cfg {
    const char *path;       /* .mp4 文件路径 */
    const char *fb_name;    /* 显示后端写哪块 fb；NULL 用默认 fb5 */
    u16 width;              /* 目标显示区域 */
    u16 height;
    int repeat;             /* VIDEO_PLAYER_REPEAT_INFINITE = 无限循环 */
    u8 audio;               /* 0 只播视频 */
    u8 defer_first_frame;   /* 1=首帧交给播放任务去解(调用方栈小, 如 app_core 3KB) */
    /* 1 = 请求零拷贝共享输出：fb5 双缓冲两块显存同时充当解码器当前帧+参考帧，
     * 解码器不再分配 DPB 帧。运行时若几何/显存块不满足会自动回退到拷贝路径。 */
    u8 ext_output;
    /* 追加在末尾。frame_cb 非 NULL 时走 ANI_SINK_MODE_CALLBACK，不打开 fb，
     * width/height/fb_name/ext_output 忽略。 */
    ani_sink_frame_cb_t frame_cb;
    void *frame_user;
    u8 frame_buf_num;       /* callback ring 深度，0 -> 默认 2 */
    /* 1 = 音频线程推迟到 mp4_player_start() 再起 */
    u8 audio_defer;
};

/** @brief 打开文件、建索引、拉解码器/sink，预解首帧；audio 非 0 时同时起音频线程。 */
int mp4_player_open(const struct mp4_player_cfg *cfg);

/** @brief 起视频播放任务（首帧已在 open 里解出并投递）。 */
int mp4_player_start(void);

/** @brief 停任务并释放全部资源（含音频线程）。 */
int mp4_player_close(void);

int mp4_player_pause(void);
int mp4_player_resume(void);
int mp4_player_is_running(void);

/** @brief 播放任务是否因解码/解复用错误退出(区分正常 EOF)；close 前有效。 */
int mp4_player_ended_with_error(void);

/** @brief 最近一个统计窗口（可从其他任务取，快照语义同 ANI）。 */
void mp4_player_get_stats(struct video_player_stats *st);

/* 当前播放位置/总时长(ms)。未打开返回 VIDEO_PLAYER_ERR_STATE；输出可为 NULL。 */
int mp4_player_get_progress(u32 *cur_ms, u32 *total_ms);

/* MP4 容器 + TinyH264 + fb 直写后端 */
extern const struct video_player_src video_src_mp4;

#endif /* __MP4_PLAYER_H__ */
