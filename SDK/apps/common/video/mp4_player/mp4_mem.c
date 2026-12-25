/**
 * @file mp4_mem.c
 * @brief MP4 模块统一分配器实现（与 ani_mem.h 同策略：按 TCFG_PSRAM_DEV_ENABLE 选堆）。
 *        minimp4 的索引表和样本/转换缓冲都从这里出，内部 RAM 不随样本数增长。
 */
#include "system/includes.h"
#include "app_config.h"
#include "mp4_mem.h"

#include <string.h>

#define MP4_MEM_STRDUP_MAX      (64 * 1024)

static unsigned int g_mp4_mem_live;

/* 计数只在打开/关闭、单任务上下文里变化，不做原子保护。 */
static void mp4_mem_account(int delta)
{
    if (delta > 0) {
        g_mp4_mem_live++;
    } else if (g_mp4_mem_live > 0) {
        g_mp4_mem_live--;
    }
}

void *mp4_mem_alloc(size_t size)
{
    void *p;

    /* minimp4 会为空轨道表申请 0 字节：按 1 字节分配，避免整次解析被判 OOM。 */
    if (size == 0) {
        size = 1;
    }
#if TCFG_PSRAM_DEV_ENABLE
    p = malloc_psram(size);
#else
    p = malloc(size);
#endif
    if (p) {
        mp4_mem_account(1);
    }
    return p;
}

void *mp4_mem_realloc(void *ptr, size_t size)
{
    void *p;

    if (ptr == NULL) {
        return mp4_mem_alloc(size);
    }
    if (size == 0) {
        mp4_mem_free(ptr);
        return NULL;
    }
#if TCFG_PSRAM_DEV_ENABLE
    p = realloc_psram(ptr, size);
#else
    p = realloc(ptr, size);
#endif
    /* 失败时原块仍有效，调用方按原指针处理（minimp4 会 ERROR 并退出解析）。 */
    return p;
}

void mp4_mem_free(void *ptr)
{
    if (ptr == NULL) {
        return;
    }
#if TCFG_PSRAM_DEV_ENABLE
    free_psram(ptr);
#else
    free(ptr);
#endif
    mp4_mem_account(-1);
}

char *mp4_mem_strdup(const char *s)
{
    size_t len;
    char *p;

    if (s == NULL) {
        return NULL;
    }
    len = strlen(s) + 1;
    if (len > MP4_MEM_STRDUP_MAX) {
        return NULL;
    }
    p = mp4_mem_alloc(len);
    if (p) {
        memcpy(p, s, len);
    }
    return p;
}

unsigned int mp4_mem_live(void)
{
    return g_mp4_mem_live;
}
