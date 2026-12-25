/**
 * @file mp4_file_io.c
 * @brief SDK 文件系统读取封装实现。
 *        只有本文件和 mp4_mem.c / mp4_player.c 等"业务侧"单元可以包含 SDK 头；
 *        mp4_minimp4.c / mp4_demux.c 不得包含本文件之外的 SDK 类型。
 */
#include "system/includes.h"
#include "app_config.h"
#include "asm/wdt.h"
#include "mp4_file_io.h"

#define LOG_TAG_CONST       VIDEO_MP4
#define LOG_TAG             "[MP4]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

struct mp4_file {
    FILE *fp;
    u32 size;
    u8 *cache;              /* 内部 RAM 读缓存，可为 NULL */
    u32 cache_size;
    u32 cache_pos;
    u32 cache_len;
    u32 stat_hit;           /* 命中缓存次数（log_debug 用） */
    u32 stat_fill;          /* 缓存填充次数 */
    u32 stat_direct;        /* 直读次数 */
};

/* 读缓存填充：从 pos 起读满一窗。返回 0 成功。 */
static int mp4_file_fill(struct mp4_file *f, u32 pos)
{
    u32 want = f->size - pos;
    int rlen;

    if (want > f->cache_size) {
        want = f->cache_size;
    }
    if (fseek(f->fp, pos, SEEK_SET) != 0) {
        f->cache_len = 0;
        return -1;
    }
    /* 真正访问存储的操作前喂狗：打开大文件时 moov 解析可能有连续多窗读取。 */
    wdt_clear();
    rlen = fread(f->cache, 1, want, f->fp);
    if (rlen <= 0) {
        f->cache_len = 0;
        return -1;
    }
    f->cache_pos = pos;
    f->cache_len = (u32)rlen;
    f->stat_fill++;
    log_debug("fill pos=%u len=%u", pos, (unsigned)f->cache_len);
    return 0;
}

/* 直读：大块数据或未建缓存时使用；成功后缓存失效。 */
static int mp4_file_read_direct(struct mp4_file *f, u32 pos, void *buf, u32 len)
{
    int rlen;

    f->cache_len = 0;
    if (fseek(f->fp, pos, SEEK_SET) != 0) {
        return -1;
    }
    wdt_clear();
    rlen = fread(buf, 1, len, f->fp);
    f->stat_direct++;
    log_debug("direct pos=%u len=%u", pos, len);
    /* 杰理 fs 的 fread 返回字节数，不是元素个数。 */
    return (rlen == (int)len) ? 0 : -1;
}

struct mp4_file *mp4_file_open(const char *path, unsigned int cache_size, int *err)
{
    struct mp4_file *f;
    u32 size;

    if (err) {
        *err = VIDEO_PLAYER_OK;
    }
    if (path == NULL) {
        if (err) {
            *err = VIDEO_PLAYER_ERR_PARAM;
        }
        return NULL;
    }

    f = zalloc(sizeof(*f));
    if (f == NULL) {
        if (err) {
            *err = VIDEO_PLAYER_ERR_NO_MEM;
        }
        return NULL;
    }

    f->fp = fopen(path, "r");
    if (f->fp == NULL) {
        log_error("open %s fail", path);
        free(f);
        if (err) {
            *err = VIDEO_PLAYER_ERR_OPEN;
        }
        return NULL;
    }

    /* flen() 对空文件和失败都返回 0，两者都按尺寸不合适处理。 */
    size = flen(f->fp);
    if (size == 0) {
        log_error("file size 0: %s", path);
        fclose(f->fp);
        free(f);
        if (err) {
            *err = VIDEO_PLAYER_ERR_FILE_SIZE;
        }
        return NULL;
    }
    f->size = size;

    if (cache_size) {
        f->cache = malloc(cache_size);
        if (f->cache) {
            f->cache_size = cache_size;
        } else {
            /* 缓存只是加速手段，申请失败退化为直读。 */
            log_warn("no ram for read cache, use direct io");
        }
    }

    return f;
}

void mp4_file_close(struct mp4_file *f)
{
    if (f == NULL) {
        return;
    }
    log_debug("close: size=%u hit=%u fill=%u direct=%u", (unsigned)f->size,
              (unsigned)f->stat_hit, (unsigned)f->stat_fill, (unsigned)f->stat_direct);
    if (f->fp) {
        fclose(f->fp);
        f->fp = NULL;
    }
    if (f->cache) {
        free(f->cache);
        f->cache = NULL;
    }
    free(f);
}

unsigned int mp4_file_size(const struct mp4_file *f)
{
    return f ? (unsigned int)f->size : 0;
}

int mp4_file_read_at(struct mp4_file *f, unsigned int offset, void *buf, unsigned int len)
{
    u8 *dst = buf;
    u32 left = len;

    if (f == NULL || f->fp == NULL || buf == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    if (len == 0) {
        return 0;
    }
    if (offset >= f->size || len > f->size - offset) {
        return VIDEO_PLAYER_ERR_READ;
    }

    while (left) {
        u32 pos = offset + (len - left);

        if (f->cache && pos >= f->cache_pos && pos - f->cache_pos < f->cache_len) {
            u32 n = f->cache_pos + f->cache_len - pos;
            if (n > left) {
                n = left;
            }
            memcpy(dst, f->cache + (pos - f->cache_pos), n);
            f->stat_hit++;
            dst += n;
            left -= n;
        } else if (f->cache && left < f->cache_size) {
            if (mp4_file_fill(f, pos) != 0) {
                return VIDEO_PLAYER_ERR_READ;
            }
        } else {
            if (mp4_file_read_direct(f, pos, dst, left) != 0) {
                return VIDEO_PLAYER_ERR_READ;
            }
            dst += left;
            left = 0;
        }
    }
    return (int)len;
}
