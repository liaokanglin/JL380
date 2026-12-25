/**
 * @file mp4_mem.h
 * @brief MP4 模块统一分配器：有 PSRAM 走 PSRAM 堆，否则走内部堆。
 *        本头不包含任何 SDK 头文件，供 minimp4 编译单元（不能引 fs.h/stdio 冲突面）使用。
 */
#ifndef __MP4_MEM_H__
#define __MP4_MEM_H__

#include <stddef.h>

void *mp4_mem_alloc(size_t size);
void *mp4_mem_realloc(void *ptr, size_t size);
void mp4_mem_free(void *ptr);
char *mp4_mem_strdup(const char *s);

/* 当前存活的分配块数，供 open/close 配对检查（正常回 0）。 */
unsigned int mp4_mem_live(void);

#endif /* __MP4_MEM_H__ */
