/*
 * platform_tc.c -- project platform wrapper for avilib.
 *
 * The Debian/transcode version used libtc/xio.  In this project avilib is
 * wired to the platform file API exposed through system/includes.h and fs/fs.h.
 */

#include "platform.h"

#include "system/includes.h"
#include "app_config.h"

/* 其它产品未配置手表相册时默认关闭，沿用原有内存及摄像头分支。 */
#ifndef TCFG_WATCH_ALBUM_ENABLE
#define TCFG_WATCH_ALBUM_ENABLE 0
#endif
#include "fs/fs.h"
#include <fcntl.h>

/* BR33: flush the source buffer before the FS hands it to the XSDC0 write
 * DMA, which reads PSRAM directly. */
#if defined(CONFIG_CPU_BR33)
#include "asm/psram_api.h"
#define AVI_FLUSH_CACHE(p, n) psram_flush_cache((void *)(p), (u32)(n))
#else
#define AVI_FLUSH_CACHE(p, n) do { } while (0)
#endif

/*
 * AVI 索引/封装缓存使用 PSRAM，避免录像时把 SRAM 物理池吃爆。
 *
 * 原条件是 TCFG_WATCH_ALBUM_ENABLE && TCFG_PSRAM_DEV_ENABLE，但本 SDK
 * TCFG_WATCH_ALBUM_ENABLE 恒为 0，等于 PSRAM 分支从不生效：Dashboard 的
 * UVC 带音频录像开流 0.58s 内就从 SRAM 物理池一次性抓走约 130KB(索引池
 * 64KB + ODML superindex 每路 32KB + 头 2KB)，叠加音频缓冲后物理池归零，
 * WiFi sdio 的 8KB DMA bounce 拿不到 SRAM 触发 assert。
 *
 * 改用 TCFG_PSRAM_DEV_ENABLE 单独门控：仅有 PSRAM 的方案(当前只有
 * DASHBOARD)走 PSRAM 堆；其它产品(含 AI 眼镜)该宏为 0，仍走内部 RAM，
 * 行为完全不变。索引/头都是纯 CPU 访问的元数据，不参与 DMA，放 PSRAM
 * 无需额外 cache 维护；AVI_close 写头的 DMA 前已由 AVI_FLUSH_CACHE 处理。
 */
#if TCFG_PSRAM_DEV_ENABLE
extern void *malloc_psram(size_t size);
extern void *realloc_psram(void *pv, size_t size);
extern void free_psram(void *pv);
#define AVI_MEM_MALLOC(sz)       malloc_psram(sz)
#define AVI_MEM_REALLOC(p, sz)   realloc_psram(p, sz)
#define AVI_MEM_FREE(p)          free_psram(p)
#else
#define AVI_MEM_MALLOC(sz)       malloc(sz)
#define AVI_MEM_REALLOC(p, sz)   realloc(p, sz)
#define AVI_MEM_FREE(p)          free(p)
#endif

#define PLAT_IO_CACHE_NUM   4

typedef struct {
    int fd;
    u32 used;
    u32 cap;
    u8 *buf;
} plat_io_cache_t;

static plat_io_cache_t g_plat_io_cache[PLAT_IO_CACHE_NUM];

static u32 plat_io_cluster_size(void)
{
    struct vfs_partition *part;
    u32 size = 0;

    part = fget_partition(CONFIG_ROOT_PATH);
    if (part != NULL && part->clust_size != 0) {
        size = part->clust_size;
        if (size <= 32) {
            size = 1u << size;
        }
    }
    if (size < 4096) {
        size = 4096;
    }
    if (size > 32768) {
        size = 32768;
    }
    return size;
}

static plat_io_cache_t *plat_io_cache_get(int fd)
{
    int i;

    for (i = 0; i < PLAT_IO_CACHE_NUM; i++) {
        if (g_plat_io_cache[i].buf != NULL && g_plat_io_cache[i].fd == fd) {
            return &g_plat_io_cache[i];
        }
    }
    return NULL;
}

static int plat_io_cache_flush(plat_io_cache_t *c)
{
    size_t done = 0;
    u32 count;

    if (c == NULL || c->used == 0) {
        return 0;
    }
    count = c->used;
    c->used = 0;
    while (done < count) {
        size_t n = fwrite(c->buf + done, 1, count - done, (FILE *)c->fd);

        if (n == 0) {
            return -1;
        }
        done += n;
    }
    return 0;
}

static void plat_io_cache_release(plat_io_cache_t *c)
{
    if (c == NULL) {
        return;
    }
    plat_io_cache_flush(c);
    free(c->buf);
    c->buf = NULL;
    c->fd = 0;
    c->used = 0;
    c->cap = 0;
}

static void plat_io_cache_open(int fd, const char *pathname)
{
    int i;
    u32 cap;
    plat_io_cache_t *c = NULL;

    for (i = 0; i < PLAT_IO_CACHE_NUM; i++) {
        if (g_plat_io_cache[i].buf == NULL) {
            c = &g_plat_io_cache[i];
            break;
        }
    }
    if (c == NULL) {
        return;
    }
    if (pathname != NULL && strstr(pathname, ".idx") != NULL) {
        cap = 1024;
    } else {
        cap = plat_io_cluster_size();
    }
    c->cap = cap;
    c->buf = malloc(c->cap);
    if (c->buf == NULL) {
        c->cap = 0;
        return;
    }
    c->fd = fd;
    c->used = 0;
}

static void plat_io_cache_close(int fd)
{
    plat_io_cache_t *c = plat_io_cache_get(fd);

    if (c != NULL) {
        plat_io_cache_release(c);
    }
}

/* #include <stdarg.h> */
/* #include <stdio.h> */
/* #include <stdlib.h> */
/* #include <string.h> */

static const char *plat_mode_from_flags(int flags)
{
    if (flags & O_APPEND) {
        return (flags & O_RDWR) ? "a+" : "a";
    }

    if (flags & O_TRUNC) {
        return (flags & O_RDWR) ? "w+" : "w";
    }

    if (flags & O_RDWR) {
        return "r+";
    }

    if (flags & O_WRONLY) {
        return "w";
    }

    return "r";
}

int plat_open(const char *pathname, int flags, int mode)
{
    FILE *fp;
    const char *f = plat_mode_from_flags(flags);

    (void)mode;

    fp = fopen(pathname, f);
    if (fp == NULL) {
        printf("plat_open fail path:%s  mode:%s \n", pathname, f);
        return -1;
    }

    if (flags & (O_RDWR | O_WRONLY)) {
        plat_io_cache_open((int)fp, pathname);
    }

    return (int)fp;
}

int plat_close(int fd)
{
    if (fd < 0) {
        return -1;
    }

    plat_io_cache_close(fd);
    return fclose((FILE *)fd);
}

int plat_delete_fd(int fd)
{
    if (fd < 0) {
        return -1;
    }

    /* fdelete(FILE *) 内部会关闭句柄, 调用方无需再 plat_close */
    plat_io_cache_close(fd);
    return fdelete((FILE *)fd);
}

ssize_t plat_read(int fd, void *buf, size_t count)
{
    size_t done = 0;

    if (fd < 0 || buf == NULL) {
        return -1;
    }

    while (done < count) {
        size_t n = fread((char *)buf + done, 1, count - done, (FILE *)fd);

        if (n == 0) {
            break;
        }

        done += n;
    }

    return (ssize_t)done;
}

ssize_t plat_write(int fd, const void *buf, size_t count)
{
    size_t done = 0;
    plat_io_cache_t *c;

    if (fd < 0 || buf == NULL) {
        return -1;
    }

    if (count == 0) {
        return 0;
    }

    c = plat_io_cache_get(fd);
    if (c == NULL) {
        AVI_FLUSH_CACHE(buf, count);
        while (done < count) {
            size_t n = fwrite((void *)((const char *)buf + done), 1, count - done, (FILE *)fd);

            if (n == 0) {
                return -1;
            }

            done += n;
        }

        return (ssize_t)done;
    }

    if (c->cap > 0 && count >= (size_t)c->cap) {
        size_t bulk = (count / c->cap) * c->cap;

        if (plat_io_cache_flush(c) != 0) {
            return -1;
        }
        AVI_FLUSH_CACHE(buf, bulk);
        while (done < bulk) {
            size_t n = fwrite((void *)((const char *)buf + done), 1, bulk - done, (FILE *)fd);

            if (n == 0) {
                return -1;
            }

            done += n;
        }
        count -= bulk;
    }

    while (count > 0) {
        u32 room = c->cap - c->used;
        u32 chunk = (count < (size_t)room) ? (u32)count : room;

        memcpy(c->buf + c->used, (const char *)buf + done, chunk);
        c->used += chunk;
        done += chunk;
        count -= chunk;
        if (c->used >= c->cap && plat_io_cache_flush(c) != 0) {
            return -1;
        }
    }

    return (ssize_t)done;
}

int32_t plat_seek(int fd, int32_t offset, int whence)
{
    plat_io_cache_t *c;

    if (fd < 0) {
        return -1;
    }

    c = plat_io_cache_get(fd);
    if (c != NULL) {
        plat_io_cache_flush(c);
    }

    if (fseek((FILE *)fd, offset, whence) != 0) {
        return -1;
    }

    return (int32_t)ftell((FILE *)fd);
}

int plat_ftruncate(int fd, int32_t length)
{
    plat_io_cache_t *c;

    if (fd < 0) {
        return -1;
    }

    c = plat_io_cache_get(fd);
    if (c != NULL) {
        plat_io_cache_flush(c);
    }

    /* printf("plat_ftruncate: fd=%d, length=%d\n", fd, length); */
    return ftruncate((FILE *)fd, length);
}

/*
 * 把文件所在卷的 FS 写缓存刷进 flash。avilib 关文件前要把临时 .idx 读回,
 * 不刷缓存时读回可能拿到未落盘/错位的块(同卷读写交错)。
 * 卷路径取到 "/C/" 为止, 与上层 f_flush_wbuf 的用法一致。
 */
int plat_flush_volume(const char *file_path)
{
    const char *vol_end;
    char vol_path[64];
    size_t vol_len;

    if (file_path == NULL) {
        return -1;
    }

    vol_end = strstr(file_path, "/C/");
    if (vol_end == NULL) {
        return -1;
    }

    vol_len = (size_t)(vol_end - file_path) + 3u;
    if (vol_len >= sizeof(vol_path)) {
        return -1;
    }

    memcpy(vol_path, file_path, vol_len);
    vol_path[vol_len] = '\0';

    return f_flush_wbuf(vol_path);
}

void *_plat_malloc(const char *file, int line, size_t size)
{
    (void)file;
    (void)line;

    return AVI_MEM_MALLOC(size);
}

void *_plat_zalloc(const char *file, int line, size_t size)
{
    void *ptr;

    (void)file;
    (void)line;

    ptr = AVI_MEM_MALLOC(size);
    if (ptr != NULL) {
        memset(ptr, 0, size);
    }

    return ptr;
}

void *_plat_realloc(const char *file, int line, void *ptr, size_t size)
{
    (void)file;
    (void)line;

    return ptr ? AVI_MEM_REALLOC(ptr, size) : AVI_MEM_MALLOC(size);
}

void plat_free(void *ptr)
{
    AVI_MEM_FREE(ptr);
}

int plat_log_open(void)
{
    return 0;
}

int plat_log_send(PlatLogLevel level, const char *tag, const char *fmt, ...)
{
    va_list ap;

    (void)level;

    if (tag != NULL) {
        printf("[%s] ", tag);
    }

    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);

    printf("\n");

    return 0;
}

int plat_log_close(void)
{
    return 0;
}

