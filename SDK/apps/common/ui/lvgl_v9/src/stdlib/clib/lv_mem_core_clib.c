/**
 * @file lv_mem_core_clib.c
 */

/*********************
 *      INCLUDES
 *********************/
#include "lvgl_v9_lib_config.h"
#include "system/malloc.h"

#include "../lv_mem.h"
#if LV_USE_STDLIB_MALLOC == LV_STDLIB_CLIB
#include "../../stdlib/lv_mem.h"
#include <stdlib.h>

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/
/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_mem_init(void)
{
    return; /*Nothing to init*/
}

void lv_mem_deinit(void)
{
    return; /*Nothing to deinit*/

}

lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes)
{
    /*Not supported*/
    LV_UNUSED(mem);
    LV_UNUSED(bytes);
    return NULL;
}

void lv_mem_remove_pool(lv_mem_pool_t pool)
{
    /*Not supported*/
    LV_UNUSED(pool);
    return;
}

#if LV_USE_STDLIB_MALLOC_FROM_PSRAM
void *lv_malloc_core(size_t size)
{
    return LVGL_V9_PSRAM_ENABLE ? malloc_psram(size) : malloc(size);
}
void *lv_realloc_core(void *p, size_t new_size)
{
    return LVGL_V9_PSRAM_ENABLE ? realloc_psram(p, new_size) : realloc(p, new_size);
}
void lv_free_core(void *p)
{
    if (LVGL_V9_PSRAM_ENABLE) {
        free_psram(p);
    } else {
        free(p);
    }
}
#else
void *lv_malloc_core(size_t size)
{
    return malloc(size);
}

void *lv_realloc_core(void *p, size_t new_size)
{
    return realloc(p, new_size);
}

void lv_free_core(void *p)
{
    free(p);
}
#endif
void lv_mem_monitor_core(lv_mem_monitor_t *mon_p)
{
    /*Not supported*/
    LV_UNUSED(mon_p);
    return;
}

lv_result_t lv_mem_test_core(void)
{
    /*Not supported*/
    return LV_RESULT_OK;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

#endif /*LV_STDLIB_CLIB*/
