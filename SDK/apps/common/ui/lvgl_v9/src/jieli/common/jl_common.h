/**
 * @file jl_common.h
 *
 */

#ifndef JL_COMMON_H
#define JL_COMMON_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "gui/jl_gui.h"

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
void jl_common_init(void);

/**
 * Deinitialize the jieli common components (与 jl_common_init 成对)
 */
void jl_common_deinit(void);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*JL_COMMON_H*/
