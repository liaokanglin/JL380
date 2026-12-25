/*
 * Minimal SVG rasterizer for the OSM vector tiles (ported from the AC792 map).
 *
 * The tile documents written by osm_to_bin.py only use a tiny subset of SVG:
 *   <svg ...>
 *     <path d="M<x>,<y> L... Z ..." fill="#rrggbb|none" stroke="#rrggbb|none"
 *           stroke-width="N" fill-rule="nonzero" stroke-linejoin="miter"/>
 *     <circle cx=".." cy=".." r=".." fill=".." stroke=".." stroke-width=".."/>
 *   </svg>
 * No transforms, gradients, groups, text or sub-pixel path commands. This file
 * rasterizes exactly that subset into an RGB565 buffer so map_tiles.c can hand
 * the result to a normal lv_image object.
 *
 * Fill rule follows the converter: polygons are filled with the nonzero
 * winding rule (outer ring CCW, holes CW), strokes are drawn as thick quads
 * with the same winding so overlapping segments simply merge.
 *
 * 与 AC792 版本的区别: 只做了 include/guard 适配, 算法不变。整个光栅化是
 * 纯 CPU 的, 不经过 LVGL 的 SVG 解码器和 JLGPU 矢量管线。
 */

#ifndef MAP_SVG_H
#define MAP_SVG_H

#include "lv_conf.h"

#if LV_USE_DEMO_MAP

#include <stdint.h>
#include <stdbool.h>

/* 当前实现按单张地图瓦片设计，画布不能超过这个尺寸 */
#define MAP_SVG_MAX_SIZE 256

typedef struct {
    uint16_t *pixels;   /* RGB565, pixels[y * width + x] */
    int width;
    int height;
} map_svg_canvas_t;

/* #RRGGBB -> RGB565（与 lv_color_hex() 在 16 位色深下的结果一致） */
uint16_t map_svg_rgb_to_565(uint32_t rgb);

/* 用给定颜色铺满整张画布（地图底色） */
void map_svg_canvas_fill(map_svg_canvas_t *canvas, uint32_t rgb);

/*
 * 把一段 SVG 字节（不需要 NUL 结尾，长度由 len 给出）画到画布上。
 * 文档里的 <svg> 根元素会被忽略，只处理 path 与 circle。
 * 返回 false 表示画布参数非法；无法识别的元素会被静默跳过。
 */
bool map_svg_render(map_svg_canvas_t *canvas, const char *svg, uint32_t len);

#endif /* LV_USE_DEMO_MAP */

#endif /* MAP_SVG_H */
