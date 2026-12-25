/*
 * Offline vector tile store for the OSM map demo.
 *
 * The store is a single JLMAP001 binary produced by osm_to_bin.py: a 48-byte
 * header, a (zoom, x, y) sorted index and a payload area of SVG documents.
 * The module exposes every tile as an LVGL file so that the existing image
 * widgets can load "V:/<zoom>/<x>/<y>.svg" exactly like a raster tile.
 * "V:/s/<zoom>/<x>/<y>.svg" serves the simplified tile (see simple mode below).
 *
 * Text labels (place/road/water names) live in a section appended after the
 * tile payloads and are read with map_vector_get_tile_labels().
 */

#ifndef MAP_VECTOR_H
#define MAP_VECTOR_H

#include "lv_conf.h"

#if LV_USE_DEMO_MAP

#include <stdint.h>
#include <stdbool.h>

/* LVGL drive letter that maps "/<zoom>/<x>/<y>.svg" onto the bin */
#define MAP_VECTOR_FS_LETTER 'V'

/*
 * Largest SVG tile the decoder is allowed to load.
 *
 * The decoder reads the whole document into the LVGL heap and then expands it
 * into a render list, so oversized tiles are dropped instead of exhausting
 * PSRAM. Rebuild the bin with osm_to_bin.py's per-zoom simplification to make
 * every zoom level fit.
 */
#ifndef MAP_VECTOR_MAX_TILE_BYTES
#define MAP_VECTOR_MAX_TILE_BYTES (512 * 1024)
#endif

/*
 * Open the bin, scan its index (streamed from the file, never kept in PSRAM)
 * and register the LVGL file driver. Returns false when the file is missing
 * or its header/index is invalid.
 */
bool map_vector_init(const char *path);

/* Unregister the driver, drop the label index and reset the lookup tables. */
void map_vector_deinit(void);

bool map_vector_is_ready(void);

uint32_t map_vector_get_min_zoom(void);
uint32_t map_vector_get_max_zoom(void);

/* Check whether the store contains the tile. */
bool map_vector_has_tile(uint32_t zoom, uint32_t x, uint32_t y);

/*
 * Simple mode (default: on).
 *
 * When enabled, a tile is served with only the layers that matter for
 * orientation: the sea, water bodies (rivers/lakes), railways and roads.
 * Everything else (green areas, land use, piers, buildings, POIs) is the
 * heaviest part of a tile and is also the least useful while driving, so it
 * is dropped to keep the frame rate up.
 *
 * osm_to_bin.py records the byte ranges of the kept layers in the SVG root
 * element (mk<idx>-off / mk<idx>-len). The file driver reads only those
 * ranges, so the decoder never even parses the dropped geometry. The path
 * becomes "V:/s/<zoom>/<x>/<y>.svg" -- a different cache key from the full
 * tile, so the caller only has to re-assign lv_image_set_src() to reload.
 */
void map_vector_set_simple_mode(bool simple);
bool map_vector_get_simple_mode(void);

/*
 * Write the LVGL path "V:/<zoom>/<x>/<y>.svg" into buf (or
 * "V:/s/<zoom>/<x>/<y>.svg" in simple mode).
 * Returns false when the store is not ready or the path does not fit.
 */
bool map_vector_build_path(uint32_t zoom, uint32_t x, uint32_t y,
                           char *buf, uint32_t buf_size);

/*
 * 读取一张瓦片的 SVG 字节流（CPU 光栅化路径用，见 map_svg.c）。
 *
 * simple 为 true 时只拼接简化图层区间，否则返回整图；两种模式和文件驱动
 * 提供给 LVGL 解码器的内容完全一致（同一个 spans 逻辑）。
 *
 * 成功时返回模块内部暂存缓冲的首地址（NUL 结尾，便于调试打印），长度写入
 * *out_len；失败返回 NULL。缓冲按瓦片大小动态扩容并常驻，下一次调用会覆盖
 * 其内容，调用方必须在本线程内用完再发起下一次读取。
 */
const char *map_vector_read_tile(uint32_t zoom, uint32_t x, uint32_t y,
                                 bool simple, uint32_t *out_len);

/*
 * Text labels.
 *
 * SVG <text> is not usable here: lv_svg only renders text when the app
 * registers a get_font_path() HAL, and this firmware registers none, so every
 * <text> would be dropped. osm_to_bin.py therefore packs the names into a
 * separate section at the end of the bin, and map_tiles.c draws them with
 * LVGL labels on top of the map. Every label is anchored at a normalized world
 * position, so it can be placed on screen from any pan/zoom/rotation without
 * being clipped by a tile edge.
 *
 * Kinds double as the display priority (lower first) and must match the
 * LABEL_KIND_* values in osm_to_bin.py.
 */
#define MAP_VECTOR_LABEL_PLACE       0   /* place=* node (town, village) */
#define MAP_VECTOR_LABEL_ROAD_MAJOR  1
#define MAP_VECTOR_LABEL_WATER       2
#define MAP_VECTOR_LABEL_GREEN       3
#define MAP_VECTOR_LABEL_POI         4   /* legacy: bins built before POIs were dropped */
#define MAP_VECTOR_LABEL_ROAD_MINOR  5
#define MAP_VECTOR_LABEL_BUILDING    6   /* named buildings (school, hospital, mall) */

/* Longest UTF-8 text osm_to_bin.py writes (byte count, NUL not included) */
#define MAP_VECTOR_LABEL_TEXT_MAX    40

typedef struct {
    uint32_t world_x;   /* normalized world x, 0..1 scaled to 32 bits */
    uint32_t world_y;   /* normalized world y, 0..1 scaled to 32 bits */
    uint8_t kind;       /* MAP_VECTOR_LABEL_* */
    uint8_t text_len;   /* number of valid bytes in text */
    char text[MAP_VECTOR_LABEL_TEXT_MAX + 1];   /* NUL terminated */
} map_vector_label_t;

/*
 * Copy up to max_labels labels of one tile into out, in converter priority
 * order, and return how many were copied.
 *
 * Returns 0 for tiles without labels and for bins built before the label
 * section existed, so callers can treat "no labels" and "no label support"
 * the same way.
 */
uint32_t map_vector_get_tile_labels(uint32_t zoom, uint32_t x, uint32_t y,
                                    map_vector_label_t *out,
                                    uint32_t max_labels);

/* True when the bin carries a label section. */
bool map_vector_has_labels(void);

#endif /* LV_USE_DEMO_MAP */

#endif /* MAP_VECTOR_H */
