/**
 * @file lv_lottie.h
 *
 */

#ifndef LV_LOTTIE_H
#define LV_LOTTIE_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../../misc/lv_types.h"
#if LV_USE_LOTTIE

/*Testing of dependencies*/
#if LV_USE_CANVAS == 0
#error "lv_lottie: lv_canvas is required. Enable it in lv_conf.h (LV_USE_CANVAS 1)"
#endif

#if LV_USE_THORVG == 0
#error "lv_lottie: ThorVG is required. Enable it in lv_conf.h (LV_USE_THORVG_INTERNAL/EXTERNAL 1)"
#endif

#include "../../draw/lv_draw_buf.h"

/*********************
 *      DEFINES
 *********************/
/* 支持双画布缓冲 */
#ifndef LV_LOTTIE_DOUBLE_BUFFER
#define LV_LOTTIE_DOUBLE_BUFFER 1
#endif

/**********************
 *      TYPEDEFS
 **********************/

/* JLGPU LIST==2 异步推屏时需要等待回调 */
#if defined(LV_USE_DRAW_JLGPU_LIST) && (LV_USE_DRAW_JLGPU_LIST == 2)
#define LV_LOTTIE_WAIT_CB 1
#else
#define LV_LOTTIE_WAIT_CB 0
#endif

/** 等待上一帧异步显示/GPU 任务结束 */
#if LV_LOTTIE_WAIT_CB
typedef void (*lv_lottie_wait_cb_t)(void);
#endif

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Create a lottie animation
 * @param parent    pointer to the parent widget
 * @return          pointer to the created Lottie animation widget
 */
lv_obj_t   *lv_lottie_create(lv_obj_t *parent);

/**
 * Set a buffer for the animation. It also defines the size of the animation
 * @param obj       pointer to a lottie widget
 * @param w         width of the animation and buffer
 * @param h         height of the animation and buffer
 * @param buf       a static buffer with `width x height x 4` byte size
 */
void lv_lottie_set_buffer(lv_obj_t *obj, int32_t w, int32_t h, void *buf);

#if LV_LOTTIE_DOUBLE_BUFFER
typedef void (*lv_lottie_cache_flush_cb_t)(void *addr, uint32_t size);

/**
 * Set a cache write-back callback called after each frame is rendered.
 * @param cb        the callback, NULL to disable
 */
void lv_lottie_set_cache_flush_cb(lv_lottie_cache_flush_cb_t cb);

/**
 * Set two alternating buffers for the animation.
 * Both buffers must be `w * h * 4` byte.
 * @param obj       pointer to a lottie widget
 * @param w         width of the animation and buffers
 * @param h         height of the animation and buffers
 * @param buf1      first buffer
 * @param buf2      second buffer
 */
void lv_lottie_set_buffer_double(lv_obj_t *obj, int32_t w, int32_t h,
                                 void *buf1, void *buf2);
#endif

/**
 * Set a draw buffer for the animation. It also defines the size of the animation
 * @param obj       pointer to a lottie widget
 * @param draw_buf  an initialized draw buffer with ARGB8888 color format
 */
void lv_lottie_set_draw_buf(lv_obj_t *obj, lv_draw_buf_t *draw_buf);

/**
 * Set the source for the animation as an array
 * @param obj       pointer to a lottie widget
 * @param src       the lottie animation converted to an nul terminated array
 * @param src_size  size of the source array in bytes
 */
void lv_lottie_set_src_data(lv_obj_t *obj, const void *src, size_t src_size);

/**
 * Set the source for the animation as a path.
 * Lottie doesn't use LVGL's File System API.
 * @param obj       pointer to a lottie widget
 * @param src       path to a json file, e.g. "path/to/file.json"
 */
void lv_lottie_set_src_file(lv_obj_t *obj, const char *src);

#if LV_LOTTIE_WAIT_CB
/**
 * Set a callback called before a frame is rendered.
 * @param cb        the callback, NULL to disable
 */
void lv_lottie_set_wait_cb(lv_lottie_wait_cb_t cb);
#endif

/**
 * Get the LVGL animation which controls the lottie animation
 * @param obj       pointer to a lottie widget
 * @return          the LVGL animation
 */
lv_anim_t *lv_lottie_get_anim(lv_obj_t *obj);

/**
 * Get the native (composition) size of the loaded animation.
 * @param obj       pointer to a lottie widget
 * @param w         store the width here
 * @param h         store the height here
 * @return          true: the size is available
 */
bool lv_lottie_get_src_size(lv_obj_t *obj, int32_t *w, int32_t *h);

/**********************
 * GLOBAL VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_LOTTIE*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_LOTTIE_H*/
