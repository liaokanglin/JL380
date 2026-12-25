/**
 * @file map_v8_compat.c
 * @brief LVGL v8 画布绘制接口的兼容桩（v9 已移除这些接口）
 *
 * 移植说明：
 *  - 新平台 (JL3806) 使用 LVGL v9.5，v8 的 `lv_canvas_draw_img/text/rect`、
 *    `lv_canvas_get_img`、`lv_canvas_transform` 已全部移除。
 *  - 本项目的新地图渲染走 `map_render_frame()` / `gfx_port.c`，不再使用画布直接绘制。
 *    下列符号仅被历史遗留死代码 (app_map.c、map_task.c 的 movement_locus_draw_track) 引用，
 *    为避免链接失败，这里提供同签名空实现。
 *  - 这些桩不会被运行时执行；如需真正复用旧画布绘制逻辑，请改用 LVGL v9 的
 *    `lv_draw_rect/label/image()` 配合 `lv_canvas_get_layer()` 重写。
 */
#include "lvgl.h"

void lv_canvas_draw_img(lv_obj_t *canvas, lv_coord_t x, lv_coord_t y,
                        const void *src, lv_draw_image_dsc_t *draw_dsc)
{
    (void)canvas;
    (void)x;
    (void)y;
    (void)src;
    (void)draw_dsc;
}

void lv_canvas_draw_text(lv_obj_t *canvas, lv_coord_t x, lv_coord_t y,
                         lv_coord_t max_width, lv_draw_label_dsc_t *dsc,
                         const char *txt)
{
    (void)canvas;
    (void)x;
    (void)y;
    (void)max_width;
    (void)dsc;
    (void)txt;
}

void lv_canvas_draw_rect(lv_obj_t *canvas, lv_coord_t x, lv_coord_t y,
                         lv_coord_t w, lv_coord_t h, lv_draw_rect_dsc_t *dsc)
{
    (void)canvas;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)dsc;
}

lv_image_dsc_t *lv_canvas_get_img(lv_obj_t *canvas)
{
    (void)canvas;
    return NULL;
}

void lv_canvas_transform(lv_obj_t *canvas, lv_image_dsc_t *img, int16_t angle,
                         uint16_t zoom, lv_coord_t offset_x, lv_coord_t offset_y,
                         int32_t pivot_x, int32_t pivot_y, bool antialias)
{
    (void)canvas;
    (void)img;
    (void)angle;
    (void)zoom;
    (void)offset_x;
    (void)offset_y;
    (void)pivot_x;
    (void)pivot_y;
    (void)antialias;
}

/* 历史遗留：绘制单个旋转字符（旧平台自定义函数，无 v9 等价物） */
void draw_rotated_char(lv_obj_t *canvas, const char *str, lv_coord_t x,
                       lv_coord_t y, double angle)
{
    (void)canvas;
    (void)str;
    (void)x;
    (void)y;
    (void)angle;
}
