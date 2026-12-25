/**
 * @file lv_lottie.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_lottie_private.h"
#include "../../lv_conf_internal.h"
#if LV_USE_LOTTIE

#if LV_USE_THORVG_EXTERNAL
#include <thorvg_capi.h>
#else
#include "../../libs/thorvg/thorvg_capi.h"
#endif

#include "../../misc/lv_timer.h"
#include "../../core/lv_obj_class_private.h"
#include "../../misc/cache/lv_cache.h"

/*********************
 *      DEFINES
 *********************/
#define MY_CLASS (&lv_lottie_class)

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void lv_lottie_constructor(const lv_obj_class_t *class_p, lv_obj_t *obj);
static void lv_lottie_destructor(const lv_obj_class_t *class_p, lv_obj_t *obj);
static void anim_exec_cb(void *var, int32_t v);
static void lottie_update(lv_lottie_t *lottie, int32_t v);
static void lottie_set_target(lv_lottie_t *lottie, void *buf, int32_t w, int32_t h);
static void lottie_render(lv_lottie_t *lottie, int32_t v);

#if LV_LOTTIE_WAIT_CB
static lv_lottie_wait_cb_t s_wait_cb;
#endif

#if LV_LOTTIE_DOUBLE_BUFFER
static lv_lottie_cache_flush_cb_t s_cache_flush_cb;
#endif

/**********************
 *  STATIC VARIABLES
 **********************/
const lv_obj_class_t lv_lottie_class = {
    .constructor_cb = lv_lottie_constructor,
    .destructor_cb = lv_lottie_destructor,
    .width_def = LV_DPI_DEF,
    .height_def = LV_DPI_DEF,
    .instance_size = sizeof(lv_lottie_t),
    .base_class = &lv_canvas_class,
    .name = "lv_lottie",
};

/**********************
 *  GLOBAL VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_obj_t *lv_lottie_create(lv_obj_t *parent)
{
    LV_LOG_INFO("begin");
    lv_obj_t *obj = lv_obj_class_create_obj(MY_CLASS, parent);
    lv_obj_class_init_obj(obj);
    return obj;
}

void lv_lottie_set_buffer(lv_obj_t *obj, int32_t w, int32_t h, void *buf)
{
    lv_lottie_t *lottie = (lv_lottie_t *)obj;

#if LV_LOTTIE_DOUBLE_BUFFER
    /* 选择单缓冲: 关闭之前的双缓冲状态 */
    lottie->buf[0] = NULL;
    lottie->buf[1] = NULL;
#endif

    lottie_set_target(lottie, buf, w, h);
    if (!lottie->pushed) {
        tvg_canvas_push(lottie->tvg_canvas, lottie->tvg_paint);
        lottie->pushed = true;
    }

    /*Force updating when the buffer changes*/
    float f_current;
    tvg_animation_get_frame(lottie->tvg_anim, &f_current);
    lottie_render(lottie, (int32_t) f_current);
}

#if LV_LOTTIE_DOUBLE_BUFFER
void lv_lottie_set_buffer_double(lv_obj_t *obj, int32_t w, int32_t h,
                                 void *buf1, void *buf2)
{
    lv_lottie_t *lottie = (lv_lottie_t *)obj;

    lottie->buf[0] = buf1;
    lottie->buf[1] = buf2;
    lottie->buf_index = 0;
    lottie->buf_w = w;
    lottie->buf_h = h;

    lottie_set_target(lottie, buf1, w, h);
    if (!lottie->pushed) {
        tvg_canvas_push(lottie->tvg_canvas, lottie->tvg_paint);
        lottie->pushed = true;
    }

    /* 首帧先画到当前缓冲 */
    float f_current;
    tvg_animation_get_frame(lottie->tvg_anim, &f_current);
    lottie_render(lottie, (int32_t) f_current);
}
#endif

void lv_lottie_set_draw_buf(lv_obj_t *obj, lv_draw_buf_t *draw_buf)
{
    if (draw_buf->header.cf != LV_COLOR_FORMAT_ARGB8888 && draw_buf->header.cf != LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED) {
        LV_LOG_WARN("The draw buf needs to have ARGB8888 or ARGB8888_PREMULTIPLIED color format");
        return;
    }

    lv_lottie_t *lottie = (lv_lottie_t *)obj;
#if LV_LOTTIE_DOUBLE_BUFFER
    lottie->buf[0] = NULL;
    lottie->buf[1] = NULL;
#endif
    tvg_swcanvas_set_target(lottie->tvg_canvas, (void *)draw_buf->data, draw_buf->header.stride / 4,
                            draw_buf->header.w, draw_buf->header.h, TVG_COLORSPACE_ARGB8888);
    if (!lottie->pushed) {
        tvg_canvas_push(lottie->tvg_canvas, lottie->tvg_paint);
        lottie->pushed = true;
    }
    lv_canvas_set_draw_buf(obj, draw_buf);
    tvg_picture_set_size(lottie->tvg_paint, draw_buf->header.w, draw_buf->header.h);

    /* Rendered output images are premultiplied */
    lv_draw_buf_set_flag(draw_buf, LV_IMAGE_FLAGS_PREMULTIPLIED);

    /*Force updating when the buffer changes*/
    float f_current;
    tvg_animation_get_frame(lottie->tvg_anim, &f_current);
    lottie_render(lottie, (int32_t) f_current);
}

void lv_lottie_set_src_data(lv_obj_t *obj, const void *src, size_t src_size)
{
    lv_lottie_t *lottie = (lv_lottie_t *)obj;
    tvg_picture_load_data(lottie->tvg_paint, src, src_size, "lottie", true);
    lv_draw_buf_t *canvas_draw_buf = lv_canvas_get_draw_buf(obj);
    if (canvas_draw_buf) {
        tvg_picture_set_size(lottie->tvg_paint, canvas_draw_buf->header.w, canvas_draw_buf->header.h);
    }

    float f_total;
    tvg_animation_get_total_frame(lottie->tvg_anim, &f_total);
    lv_anim_set_duration(lottie->anim, (int32_t)f_total * 1000 / 60); /*60 FPS*/
    lottie->anim->act_time = 0;
    lottie->anim->end_value = (int32_t)f_total;
    lottie->anim->reverse_play_in_progress = false;
    lottie_update(lottie, 0);   /*Render immediately*/
}

void lv_lottie_set_src_file(lv_obj_t *obj, const char *src)
{
    lv_lottie_t *lottie = (lv_lottie_t *)obj;
    tvg_picture_load(lottie->tvg_paint, src);
    lv_draw_buf_t *canvas_draw_buf = lv_canvas_get_draw_buf(obj);
    if (canvas_draw_buf) {
        tvg_picture_set_size(lottie->tvg_paint, canvas_draw_buf->header.w, canvas_draw_buf->header.h);
    }

    float f_total;
    tvg_animation_get_total_frame(lottie->tvg_anim, &f_total);
    lv_anim_set_duration(lottie->anim, (int32_t)f_total * 1000 / 60); /*60 FPS*/
    lottie->anim->act_time = 0;
    lottie->anim->end_value = (int32_t)f_total;
    lottie->anim->reverse_play_in_progress = false;
    lottie_update(lottie, 0);   /*Render immediately*/
}


lv_anim_t *lv_lottie_get_anim(lv_obj_t *obj)
{
    LV_ASSERT_OBJ(obj, MY_CLASS);
    lv_lottie_t *lottie = (lv_lottie_t *)obj;
    return lottie->anim;
}

bool lv_lottie_get_src_size(lv_obj_t *obj, int32_t *w, int32_t *h)
{
    LV_ASSERT_OBJ(obj, MY_CLASS);
    lv_lottie_t *lottie = (lv_lottie_t *)obj;

    float fw = 0.0f;
    float fh = 0.0f;
    if (tvg_picture_get_size(lottie->tvg_paint, &fw, &fh) != TVG_RESULT_SUCCESS) {
        return false;
    }
    if (fw <= 0.0f || fh <= 0.0f) {
        return false;
    }

    if (w) {
        *w = (int32_t)(fw + 0.5f);
    }
    if (h) {
        *h = (int32_t)(fh + 0.5f);
    }
    return true;
}

#if LV_LOTTIE_WAIT_CB
void lv_lottie_set_wait_cb(lv_lottie_wait_cb_t cb)
{
    s_wait_cb = cb;
}
#endif

#if LV_LOTTIE_DOUBLE_BUFFER
void lv_lottie_set_cache_flush_cb(lv_lottie_cache_flush_cb_t cb)
{
    s_cache_flush_cb = cb;
}
#endif

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void lv_lottie_constructor(const lv_obj_class_t *class_p, lv_obj_t *obj)
{
    LV_UNUSED(class_p);
    LV_TRACE_OBJ_CREATE("begin");

    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);

    lv_lottie_t *lottie = (lv_lottie_t *)obj;
    lottie->tvg_anim = tvg_animation_new();

    lottie->tvg_paint = tvg_animation_get_picture(lottie->tvg_anim);

    lottie->tvg_canvas = tvg_swcanvas_create();

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_exec_cb(&a, anim_exec_cb);
    lv_anim_set_var(&a, obj);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lottie->anim = lv_anim_start(&a);

    LV_TRACE_OBJ_CREATE("finished");
}

static void lv_lottie_destructor(const lv_obj_class_t *class_p, lv_obj_t *obj)
{
    LV_UNUSED(class_p);
    lv_lottie_t *lottie = (lv_lottie_t *)obj;

    tvg_animation_del(lottie->tvg_anim);
    tvg_canvas_destroy(lottie->tvg_canvas);
}

static void anim_exec_cb(void *var, int32_t v)
{
    lv_lottie_t *lottie = var;

    /*Do not render not visible animations.*/
    if (lv_obj_is_visible(var)) {
        lottie_update(lottie, v);
        if (lottie->anim) {
            lottie->last_rendered_time = lottie->anim->act_time;
        }
    } else {
        /*Artificially keep the animation on the last rendered frame's time
         *To avoid a jump when the widget becomes visible*/
        if (lottie->anim) {
            lottie->anim->act_time = lottie->last_rendered_time;
        }
    }
}

static void lottie_set_target(lv_lottie_t *lottie, void *buf, int32_t w, int32_t h)
{
    lv_obj_t *obj = (lv_obj_t *) lottie;
    int32_t stride = lv_draw_buf_width_to_stride(w, LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED);
    buf = lv_draw_buf_align(buf, LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED);

    tvg_swcanvas_set_target(lottie->tvg_canvas, buf, stride / 4, w, h, TVG_COLORSPACE_ARGB8888);
    lv_canvas_set_buffer(obj, buf, w, h, LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED);
    tvg_picture_set_size(lottie->tvg_paint, w, h);

    /* Rendered output images are premultiplied */
    lv_draw_buf_t *draw_buf = lv_canvas_get_draw_buf(obj);
    lv_draw_buf_set_flag(draw_buf, LV_IMAGE_FLAGS_PREMULTIPLIED);
}

static void lottie_render(lv_lottie_t *lottie, int32_t v)
{
    lv_obj_t *obj = (lv_obj_t *) lottie;

    lv_draw_buf_t *draw_buf = lv_canvas_get_draw_buf(obj);
    if (draw_buf) {
        lv_draw_buf_clear(draw_buf, NULL);

        /*Drop old cached image*/
        lv_image_cache_drop(lv_image_get_src(obj));
    }

    tvg_animation_set_frame(lottie->tvg_anim, v);
    tvg_canvas_update(lottie->tvg_canvas);
    tvg_canvas_draw(lottie->tvg_canvas);
    tvg_canvas_sync(lottie->tvg_canvas);

#if LV_LOTTIE_DOUBLE_BUFFER
    /* PSRAM 画布: 渲染后写回 cache */
    if (s_cache_flush_cb && draw_buf) {
        s_cache_flush_cb(draw_buf->data, draw_buf->header.stride * draw_buf->header.h);
    }
#endif

    lv_obj_invalidate(obj);
}

static void lottie_update(lv_lottie_t *lottie, int32_t v)
{
#if LV_LOTTIE_DOUBLE_BUFFER
    if (lottie->buf[1] != NULL) {
        /* 渲染到后台缓冲后切换 */
        uint8_t next = lottie->buf_index ^ 1;
        lottie_set_target(lottie, lottie->buf[next], lottie->buf_w, lottie->buf_h);
        lottie->buf_index = next;
        lottie_render(lottie, v);
        return;
    }
#endif

#if LV_LOTTIE_WAIT_CB
    /* 单缓冲: 等上一帧 GPU 消费完再清画布 */
    if (s_wait_cb) {
        s_wait_cb();
    }
#endif

    lottie_render(lottie, v);
}

#endif /*LV_USE_LOTTIE*/
