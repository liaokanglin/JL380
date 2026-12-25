#include "system/includes.h"
#include "app_config.h"

#define LOG_TAG             "[KWT_MEM]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

#include "kid_mem_dbg.h"

#if KWT_MEM_DEBUG

void *kwt_malloc_dbg(u32 size, const char *tag, int line)
{
    void *ptr;

    log_info("malloc %s:%d size=%u", tag, line, size);
    ptr = malloc(size);
    log_info("malloc %s:%d ptr=%08x unused_pages=%u", tag, line, (u32)ptr,
             multi_pmalloc_get_unused_pages(MEM_REG_NORMAL_SRAM));
    return ptr;
}

void kwt_free_dbg(void *ptr, const char *tag, int line)
{
    log_info("free %s:%d ptr=%08x", tag, line, (u32)ptr);
    free(ptr);
    log_info("free %s:%d unused_pages=%u", tag, line,
             multi_pmalloc_get_unused_pages(MEM_REG_NORMAL_SRAM));
}

void *kwt_zalloc_dbg(u32 size, const char *tag, int line)
{
    void *ptr;

    log_info("zalloc %s:%d size=%u", tag, line, size);
    ptr = zalloc(size);
    log_info("zalloc %s:%d ptr=%08x unused_pages=%u", tag, line, (u32)ptr,
             multi_pmalloc_get_unused_pages(MEM_REG_NORMAL_SRAM));
    return ptr;
}

void *kwt_calloc_dbg(u32 count, u32 size, const char *tag, int line)
{
    void *ptr;

    log_info("calloc %s:%d count=%u size=%u", tag, line, count, size);
    ptr = calloc(count, size);
    log_info("calloc %s:%d ptr=%08x unused_pages=%u", tag, line, (u32)ptr,
             multi_pmalloc_get_unused_pages(MEM_REG_NORMAL_SRAM));
    return ptr;
}

#endif /* KWT_MEM_DEBUG */
