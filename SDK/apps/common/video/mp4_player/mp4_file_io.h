/**
 * @file mp4_file_io.h
 * @brief MP4 模块的 SDK 文件系统读取封装：opaque 句柄 + 按偏移读取 + 内部读缓存。
 *        本头不包含 <stdio.h> / fs/fs.h，供 minimp4 编译单元使用（避免 FILE 撞名）。
 *        错误码统一用 video_player_err.h 的 enum video_player_err（与 ANI 同一张表）。
 */
#ifndef __MP4_FILE_IO_H__
#define __MP4_FILE_IO_H__

#include "video_player_err.h"

/* 默认缓存：minimp4 解析期按 1/2/4/8 字节逐字段调用读回调，缓存命中率很高。
 * 缓存放内部 RAM（热路径），不占 PSRAM。 */
#define MP4_FILE_CACHE_SIZE     1024u

struct mp4_file;

/**
 * @brief 打开文件并取文件长度。
 * @param path        文件路径
 * @param cache_size  读缓存字节数；0 表示不建缓存（全部直读）
 * @param err         输出统一错误码（VIDEO_PLAYER_OK / VIDEO_PLAYER_ERR_PARAM / VIDEO_PLAYER_ERR_NO_MEM /
 *                    VIDEO_PLAYER_ERR_OPEN / VIDEO_PLAYER_ERR_FILE_SIZE），可为 NULL
 * @return 句柄；失败返回 NULL
 */
struct mp4_file *mp4_file_open(const char *path, unsigned int cache_size, int *err);

/** @brief 关闭文件并释放缓存；NULL 安全。 */
void mp4_file_close(struct mp4_file *f);

/** @brief 文件长度（打开时取得）。 */
unsigned int mp4_file_size(const struct mp4_file *f);

/**
 * @brief 从指定偏移读取 len 字节（内部做缓存/直读切换）。
 * @return 实际读取字节数（== len）；负值为统一错误码（VIDEO_PLAYER_ERR_PARAM / VIDEO_PLAYER_ERR_READ）
 */
int mp4_file_read_at(struct mp4_file *f, unsigned int offset, void *buf, unsigned int len);

#endif /* __MP4_FILE_IO_H__ */
