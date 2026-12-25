#ifndef KID_MEM_DBG_H
#define KID_MEM_DBG_H

extern u32 multi_pmalloc_get_unused_pages(mem_type_e);

/**
 * @brief  OOM triage helper for the KWT video/audio/transfer pipeline.
 *
 *         KWT_MEM_STATS(label) prints a labeled marker through the caller's
 *         log_info (so it carries that file's LOG_TAG / LOG_TAG_CONST) and then
 *         dumps the runtime heap via the SDK's mem_stats().  The heap is a
 *         single SRAM arena of 283,744 B (MALLOC_SIZE = _HEAP_END - _HEAP_BEGIN
 *         = 0x45460, per cpu/br33/tools/sdk.map), so watching the "free" figure
 *         at each marker shows where the heap runs out during a
 *         connect/disconnect/reconnect cycle.  Note that the video lib's VPSS
 *         frame pools and soft264 internals are allocated STATICALLY and are NOT
 *         part of this heap, so they never appear in these figures.
 *
 *         mem_stats() is declared in system/malloc.h but is internalized by the
 *         SDK LTO build; the local extern matches the existing call site in
 *         kid_wt_video.c.  The macro expands to nothing when KWT_MEM_DEBUG=0
 *         (define it to 0 for a release build).
 */

extern void mem_stats(void);
extern void mem_unfree_dump(void);

#ifndef KWT_MEM_DEBUG
#define KWT_MEM_DEBUG   1
#endif

#if KWT_MEM_DEBUG
#define KWT_MEM_STATS(label) \
    do { \
		log_info("After %s: unused_pages=%u", (label), multi_pmalloc_get_unused_pages(MEM_REG_NORMAL_SRAM)); \
    } while (0)
#else
#define KWT_MEM_STATS(label)
#endif

void *kwt_malloc_dbg(u32 size, const char *tag, int line);
void kwt_free_dbg(void *ptr, const char *tag, int line);
void *kwt_zalloc_dbg(u32 size, const char *tag, int line);
void *kwt_calloc_dbg(u32 count, u32 size, const char *tag, int line);

#if KWT_MEM_DEBUG
#define KWT_MALLOC(sz)       kwt_malloc_dbg((u32)(sz), __func__, __LINE__)
#define KWT_FREE(ptr)        kwt_free_dbg((ptr), __func__, __LINE__)
#define KWT_ZALLOC(sz)       kwt_zalloc_dbg((u32)(sz), __func__, __LINE__)
#define KWT_CALLOC(n, sz)    kwt_calloc_dbg((u32)(n), (u32)(sz), __func__, __LINE__)
#else
#define KWT_MALLOC(sz)       malloc(sz)
#define KWT_FREE(ptr)        free(ptr)
#define KWT_ZALLOC(sz)       zalloc(sz)
#define KWT_CALLOC(n, sz)    calloc(n, sz)
#endif

#endif /* KID_MEM_DBG_H */
