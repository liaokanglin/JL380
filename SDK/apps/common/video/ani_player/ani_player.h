/**
 * @file ani_player.h
 * @brief 播放模块对外头文件：通用播放源接口 + ANI 原生 API + 统一错误码。
 *        单实例播放，跑在独立任务里，按 SPS VUI 时基控帧。
 */
#ifndef __ANI_PLAYER_H__
#define __ANI_PLAYER_H__

#include "system/includes.h"
#include "ani_sink.h"
/* 统一错误码（含 VIDEO_PLAYER_ERR_CODEC）放在公共头里，mp4 后端同样使用。 */
#include "video_player_err.h"

/* ------------------------- 通用播放源接口 -------------------------
 * UI 只依赖下面这组类型。接入其他解码器时：实现一组同名函数 + 一个
 * video_src_xxx 常量，把调用方的 VIDEO_PLAYER_SRC 指过去，UI 代码不动。
 * 当前固件编入 ANI（video_src_ani）与 MP4（video_src_mp4）两个后端。
 */

#define VIDEO_PLAYER_REPEAT_INFINITE    (-1)    /* 无限循环 */
/* repeat > 0：多循环该次数后停；0：播完停在最后一帧 */

struct video_player_cfg {
    const char *path;       /* 片源路径 */
    const char *fb_name;    /* 显示后端把 NV12 画面写进哪块 fb */
    u16 width;              /* 目标显示区域 */
    u16 height;
    int repeat;
    /* 追加在末尾：后端不支持音频时忽略（ANI 无音轨即忽略）。 */
    u8 audio;               /* 0 只播视频；非 0 尝试播放音频 */
};

/* 最近一个统计窗口的播放数据；后端填不出的项为 0。 */
struct video_player_stats {
    u32 seq;            /* 已完成窗口数，变化表示有新窗口 */
    u32 frames;         /* 自 open 起已推送的画面数 */
    u32 errors;
    u32 win_frames;     /* 本窗口画面数 */
    u32 dec_avg_us;     /* 每帧平均解码耗时 */
    u32 dec_max_us;
    u32 demux_avg_us;   /* 每帧平均容器 I/O 耗时 */
    u32 sink_avg_us;    /* 每帧平均投递耗时 */
    u32 sink_blit_avg_us; /* 投递内 blit 部分的平均耗时 */
    u32 fps10;          /* 本窗口播放帧率，0.1 fps 单位 */
    u32 coded_w;
    u32 coded_h;
    u32 disp_w;
    u32 disp_h;
    u32 frame_ms;       /* 当前帧周期 */
};

struct video_player_src {
    const char *name;       /* 日志用，例如 "ani" */
    int (*open)(const struct video_player_cfg *cfg);    /* 打开并预解码首帧 */
    int (*start)(void);                                 /* 起播放任务 */
    int (*stop)(void);                                  /* 停任务并释放资源 */
    void (*get_stats)(struct video_player_stats *st);
    const char *(*err_str)(int err);                    /* 后端错误码转文本 */
};

/* ANI 容器 + TinyH264 + fb 直写后端 */
extern const struct video_player_src video_src_ani;

/* ------------------------- ANI 原生 API ------------------------- */

/* 重复语义见 VIDEO_PLAYER_REPEAT_INFINITE */
#define ANI_REPEAT_INFINITE     VIDEO_PLAYER_REPEAT_INFINITE

struct ani_player_cfg {
    const char *path;       /* .ani 文件路径 */
    int repeat;
    struct ani_sink_cfg sink;
};

/**
 * @brief 打开文件、拉起解码器和 sink，并预解码首帧。
 * @return 0 成功，负值见 enum video_player_err。
 */
int ani_player_open(const struct ani_player_cfg *cfg);

/**
 * @brief 启动播放任务（从第二帧起按 VUI 时基控帧）。
 */
int ani_player_start(void);

/**
 * @brief 暂停 / 恢复控帧。任务已结束时调用无效。
 */
int ani_player_pause(void);
int ani_player_resume(void);

/**
 * @brief 停任务并释放解码器、sink、demux 缓冲。
 */
int ani_player_close(void);

/**
 * @brief 播放任务存活返回 1（暂停也算存活）。
 */
int ani_player_is_running(void);

/**
 * @brief 取最近一个统计窗口。可从其他任务调用；快照只用于显示，
 *        与播放任务并发时可能混两个窗口。
 */
void ani_player_get_stats(struct video_player_stats *st);

#endif /* __ANI_PLAYER_H__ */
