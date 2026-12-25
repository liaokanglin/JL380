#if !LV_USE_GUIBUILDER_SIMULATOR
#ifndef MAP_V8_COMPAT_H
#define MAP_V8_COMPAT_H

/**
 * @file map_v8_compat.h
 * @brief LVGL v8 画布绘制接口兼容桩的声明（实现见 map_v8_compat.c）
 *
 * v9 已移除 lv_canvas_draw_img/text/rect、lv_canvas_get_img、
 * lv_canvas_transform。这些桩仅用于让历史遗留代码（app_map.c、map_task.c）
 * 编译链接通过，不做实际绘制。
 */
#include "lvgl.h"

void lv_canvas_draw_img(lv_obj_t *canvas, lv_coord_t x, lv_coord_t y,
                        const void *src, lv_draw_image_dsc_t *draw_dsc);
void lv_canvas_draw_text(lv_obj_t *canvas, lv_coord_t x, lv_coord_t y,
                         lv_coord_t max_width, lv_draw_label_dsc_t *dsc,
                         const char *txt);
void lv_canvas_draw_rect(lv_obj_t *canvas, lv_coord_t x, lv_coord_t y,
                         lv_coord_t w, lv_coord_t h, lv_draw_rect_dsc_t *dsc);
lv_image_dsc_t *lv_canvas_get_img(lv_obj_t *canvas);
void lv_canvas_transform(lv_obj_t *canvas, lv_image_dsc_t *img, int16_t angle,
                         uint16_t zoom, lv_coord_t offset_x, lv_coord_t offset_y,
                         int32_t pivot_x, int32_t pivot_y, bool antialias);
void draw_rotated_char(lv_obj_t *canvas, const char *str, lv_coord_t x,
                       lv_coord_t y, double angle);

#endif // MAP_V8_COMPAT_H
#endif // !LV_USE_GUIBUILDER_SIMULATOR
