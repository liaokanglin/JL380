/**
 * @file lv_jieli.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_jieli.h"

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

void lv_jieli_init(void)
{
    jl_extra_init();
    jl_common_init();
}

void lv_jieli_deinit(void)
{
    jl_common_deinit();
}

/**********************
 *   STATIC FUNCTIONS
 **********************/
