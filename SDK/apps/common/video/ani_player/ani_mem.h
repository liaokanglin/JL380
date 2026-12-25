/**
 * @file ani_mem.h
 * @brief PSRAM-aware allocator used by every ANI player buffer.
 */
#ifndef __ANI_MEM_H__
#define __ANI_MEM_H__

#include "system/includes.h"
#include "app_config.h"

/* Gate on TCFG_PSRAM_DEV_ENABLE, never on TCFG_PSRAM_SIZE: the size macro is
 * non-zero even with PSRAM disabled and malloc_psram would touch unmapped memory. */
#if TCFG_PSRAM_DEV_ENABLE
#define ani_malloc(sz)      malloc_psram(sz)
#define ani_free(p)         free_psram(p)
#else
#define ani_malloc(sz)      malloc(sz)
#define ani_free(p)         free(p)
#endif

#endif /* __ANI_MEM_H__ */
