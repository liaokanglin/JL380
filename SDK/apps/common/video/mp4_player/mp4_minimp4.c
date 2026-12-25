/**
 * @file mp4_minimp4.c
 * @brief minimp4 实现编译单元（只编 demux 部分）。
 *
 * 隔离约定（重要，改动前先读）：
 *   - 本文件只允许包含 C 标准库头 + mp4_mem.h / mp4_file_io.h 这类 freestanding 头；
 *   - 禁止包含 system/includes.h / fs/fs.h / debug.h —— minimp4.h 自带 <stdio.h>，
 *     其 FILE 与 SDK fs.h 的 FILE typedef 冲突（ani_demux.h 注释里已记录过该坑）。
 *   - 需要 SDK 能力时只能经 freestanding 接口间接使用。
 *
 * minimp4 的索引表全部经 malloc/realloc/free 分配，这里统一重定向到
 * mp4_mem_*（有 PSRAM 走 PSRAM 堆），避免内部 RAM 随样本数线性膨胀。
 */
#define NDEBUG

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <limits.h>
#include <assert.h>

#include "mp4_mem.h"

#define malloc(sz)          mp4_mem_alloc(sz)
#define realloc(p, sz)      mp4_mem_realloc((p), (sz))
#define free(p)             mp4_mem_free(p)
#define strdup(s)           mp4_mem_strdup(s)

#define MINIMP4_IMPLEMENTATION
#include "minimp4.h"
