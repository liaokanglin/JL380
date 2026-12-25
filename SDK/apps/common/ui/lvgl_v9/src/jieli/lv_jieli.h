/**
 * @file lv_jieli.h
 *
 */

#ifndef LV_JIELI_H
#define LV_JIELI_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "extra/jl_extra.h"
#include "common/jl_common.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize the jieli components
 */
void lv_jieli_init(void);

/**
 * Deinitialize the jieli components (与 lv_jieli_init 成对)
 */
void lv_jieli_deinit(void);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_JIELI_H*/