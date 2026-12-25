/**
 * @file lv_svg_render.h
 *
 */

#ifndef LV_SVG_RENDER_H
#define LV_SVG_RENDER_H

/*********************
 *      INCLUDES
 *********************/
#include "../../lv_conf_internal.h"

#if LV_USE_SVG
#if !LV_USE_VECTOR_GRAPHIC
#error "LV_USE_SVG requires LV_USE_VECTOR_GRAPHIC = 1"
#endif

#include "lv_svg.h"
#include "../../misc/lv_types.h"
#include "../../draw/lv_draw_vector_private.h"

/*********************
 *      DEFINES
 *********************/

#define LV_SVG_RENDER_OBJ(n) ((lv_svg_render_obj_t*)(n))

/**********************
 *      TYPEDEFS
 **********************/
struct _lv_svg_render_class;

typedef struct _lv_svg_render_obj {
    struct _lv_svg_render_obj *next;
    lv_svg_tag_t tag;
    uint32_t flags;
    char *id;
    lv_vector_path_ctx_t dsc;
    lv_matrix_t matrix;

    /* for url(XXX) reference */
    struct _lv_svg_render_obj *head;
    char *fill_ref;
    char *stroke_ref;
    struct _lv_svg_render_class *clz;
} lv_svg_render_obj_t;

typedef struct _lv_svg_render_class {
    void (*set_paint_ref)(struct _lv_svg_render_obj *obj, lv_vector_path_ctx_t *dsc,
                          const struct _lv_svg_render_obj *target_obj, bool fill);

    void (*init)(struct _lv_svg_render_obj *obj, const lv_svg_node_t *node);
    void (*render)(const struct _lv_svg_render_obj *obj, lv_draw_vector_dsc_t *dsc, const lv_matrix_t *matrix);
    void (*set_attr)(struct _lv_svg_render_obj *obj, lv_vector_path_ctx_t *dsc, const lv_svg_attr_t *attr);
    void (*get_bounds)(const struct _lv_svg_render_obj *obj, lv_area_t *area);
    void (*get_size)(const struct _lv_svg_render_obj *obj, uint32_t *size);
    void (*destroy)(struct _lv_svg_render_obj *obj);
} lv_svg_render_class;

typedef struct _lv_svg_render_hal {
    void (*load_image)(const char *image_url, lv_draw_image_dsc_t *img_dsc);
    const char *(*get_font_path)(const char *font_family);
} lv_svg_render_hal_t;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * @brief Initialize the SVG render
 * @param hal pointer to a structure with rendering functions
 */
void lv_svg_render_init(const lv_svg_render_hal_t *hal);

/**
 * @brief Create a new SVG render from an SVG document
 * @param svg_doc pointer to the SVG document
 * @return pointer to the new SVG render object
 */
lv_svg_render_obj_t *lv_svg_render_create(const lv_svg_node_t *svg_doc);

/**
 * @brief Delete an SVG render object
 * @param render pointer to the SVG render object to delete
 */
void lv_svg_render_delete(lv_svg_render_obj_t *render);

/**
 * @brief Get size of render objects
 * @param render pointer to the SVG render object
 * @return the bytes of SVG render objects
 */
uint32_t lv_svg_render_get_size(const lv_svg_render_obj_t *render);

/**
 * @brief Get viewport's width and height of the render object
 * @param render pointer to the SVG render object
 * @param width pointer to save the width of the viewport of the SVG render object
 * @param height pointer to save the height of the viewport of the SVG render object
 * @return lv_result_t, LV_RESULT_OK if success, LV_RESULT_INVALID if fail
 */
lv_result_t lv_svg_render_get_viewport_size(const lv_svg_render_obj_t *render, float *width, float *height);

/**
 * @brief Render an SVG object to a vector graphics
 * @param dsc pointer to the vector graphics descriptor
 * @param render pointer to the SVG render object to render
 */
void lv_draw_svg_render(lv_draw_vector_dsc_t *dsc, const lv_svg_render_obj_t *render);

/**
 * @brief Render an SVG object, skipping paths whose transformed bounds miss `clip`
 * @param dsc pointer to the vector graphics descriptor
 * @param render pointer to the SVG render object to render
 * @param clip visible area in draw-buffer coordinates; paths entirely outside are
 *             not submitted at all. Passing NULL behaves like lv_draw_svg_render().
 *
 * The render list is treated as read-only, so it may be reused across frames.
 * Only elements with a known bounding box (paths/polygons/rects/circles/...) are
 * culled; groups, viewports and text are always traversed.
 */
void lv_draw_svg_render_clipped(lv_draw_vector_dsc_t *dsc, const lv_svg_render_obj_t *render,
                                const lv_area_t *clip);

/**
 * @brief Draw an SVG document to a layer
 * @param layer pointer to the target layer
 * @param svg_doc pointer to the SVG document to draw
 */
void lv_draw_svg(lv_layer_t *layer, const lv_svg_node_t *svg_doc);

/**********************
 *  扁平链表构造（跳过 DOM）
 **********************/

/*
 * 给"已经解析好的数据"用：调用方自己解 FlatBuffer 之类的格式, 这里只负责把渲染对象
 * 按 lv_draw_svg_render 期望的形态拼成链表, 省掉 SVG DOM 那一层的建/走/删。
 *
 * 只覆盖地图瓦片用得到的那几个元素：<svg> / <rect> / <g> / <path>。语义与
 * lv_svg_render_create 走 DOM 得到的结果一致 —— 内部同样调各 class 的 set_attr,
 * 所以 fill:none、alpha<255 补 opacity 这些细节都跟原来一样。
 *
 * 用法：
 *   lv_svg_flat_builder_t *b = lv_svg_flat_create(&view);
 *   lv_svg_flat_add_rect(b, &rect);
 *   lv_svg_flat_begin_group(b, &paint, npaths);
 *   for (...) lv_svg_flat_add_path(b, path);
 *   lv_svg_render_obj_t *list = lv_svg_flat_finish(b);
 *   ... lv_draw_svg_render(dsc, list); lv_svg_render_delete(list);
 */

/** 视口：对应 <svg width height viewBox> */
typedef struct {
    float width;
    float height;
    const float *view_box;      /* {min_x, min_y, w, h}, NULL 表示不缩放 */
} lv_svg_flat_viewport_t;

/** 底色矩形：对应 <rect x y width height fill> */
typedef struct {
    float x;
    float y;
    float width;
    float height;
    uint32_t fill;              /* 0xAARRGGBB, alpha == 0 表示不画 */
} lv_svg_flat_rect_t;

/** 画笔：对应 <g fill stroke stroke-width stroke-dasharray> */
typedef struct {
    uint32_t fill;              /* 0xAARRGGBB, alpha == 0 表示 fill:none */
    uint32_t stroke;            /* 0xAARRGGBB, alpha == 0 表示不描边 */
    float stroke_width;         /* <= 0 表示不推 stroke-width */
    const float *dash;          /* 虚线数组, NULL 表示不推 */
    uint32_t dash_len;
} lv_svg_flat_paint_t;

typedef struct _lv_svg_flat_builder lv_svg_flat_builder_t;

/**
 * @brief 开始构造扁平渲染链表, 并建好视口节点
 * @param view 视口参数
 * @return builder 句柄, 失败返回 NULL
 */
lv_svg_flat_builder_t *lv_svg_flat_create(const lv_svg_flat_viewport_t *view);

/**
 * @brief 追加底色矩形（在视口之后、第一个组之前调用）
 */
void lv_svg_flat_add_rect(lv_svg_flat_builder_t *b, const lv_svg_flat_rect_t *rc);

/**
 * @brief 开一个组, 之后的 path 都归到这个组下
 * @param paint      组的画笔, NULL 表示继承上一层
 * @param child_hint 该组预计的 path 数, 用来一次性开够 items 数组（0 表示用默认值）
 */
void lv_svg_flat_begin_group(lv_svg_flat_builder_t *b, const lv_svg_flat_paint_t *paint,
                             uint32_t child_hint);

/**
 * @brief 往当前组里加一条路径
 * @param path 已建好的矢量路径, **所有权转移**给渲染对象（析构时 lv_vector_path_delete）
 *
 * 必须在 lv_svg_flat_begin_group 之后调用；没有当前组时 path 会被直接释放。
 */
void lv_svg_flat_add_path(lv_svg_flat_builder_t *b, lv_vector_path_t *path);

/**
 * @brief 结束构造
 * @return 链表头（用法同 lv_svg_render_create 的返回值）, 并释放 builder。失败返回 NULL
 */
lv_svg_render_obj_t *lv_svg_flat_finish(lv_svg_flat_builder_t *b);

/**
 * @brief 中途放弃：释放 builder 以及已经建好的全部渲染对象
 */
void lv_svg_flat_delete(lv_svg_flat_builder_t *b);

/**********************
 *      MACROS
 **********************/

#endif /*LV_USE_SVG*/

#endif /*LV_SVG_RENDER_H*/
