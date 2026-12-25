/**
 * @file lv_spectrum_private.h
 *
 */

#ifndef LV_SPECTRUM_PRIVATE_H
#define LV_SPECTRUM_PRIVATE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "lv_spectrum.h"
#include "../../../../../src/core/lv_obj_private.h"

#if LV_USE_SPECTRUM

/**********************
 *      TYPEDEFS
 **********************/

/* 5 种 class 共用同一份实例结构（instance_size 相同），set_data 可统一处理。 */
struct _lv_spectrum_t {
    lv_obj_t obj;
    uint8_t level[LV_SPECTRUM_MAX_BANDS];   /* 当前电平 0~255 */
    uint8_t count;                          /* 有效频段数 */
    uint8_t glow;                           /* 光晕强度 0~255（对应规格 0~1，默认 0.9 → 230） */
    bool silent;                            /* 静音/暂停：只保留底部发光线 */
};

typedef struct _lv_spectrum_t lv_spectrum_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /* LV_USE_SPECTRUM */

#endif /* LV_SPECTRUM_PRIVATE_H */
