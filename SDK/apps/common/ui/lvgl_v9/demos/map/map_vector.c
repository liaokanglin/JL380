/*
 * Offline vector tile store for the OSM map demo.
 *
 * Reads JLMAP001 bins written by osm_to_bin.py and exposes each SVG tile as
 * "V:/<zoom>/<x>/<y>.svg" through an LVGL file driver, so the image widgets
 * keep using lv_image_set_src() for both raster and vector tiles.
 *
 * "V:/s/<zoom>/<x>/<y>.svg" serves the simplified tile: only the sea, water
 * bodies (rivers/lakes), railways and roads. osm_to_bin.py records the byte
 * ranges of those layers in the SVG root element (mk<idx>-off / mk<idx>-len)
 * and the file driver reads only those ranges, so the decoder never builds
 * the dropped geometry (green areas, land use, buildings, piers, POIs...),
 * which is the cheapest way to raise the frame rate on the device. Simple
 * mode is the default.
 *
 * A label section at the end of the bin holds the place/road/water names.
 * map_vector_get_tile_labels() decodes one tile's labels on demand; drawing
 * them is up to the caller (map_tiles.c uses LVGL labels).
 *
 * Threading: the driver only runs in the LVGL thread (map demo does the same),
 * so a single shared FILE handle is enough.
 */

#define BOOL_DEFINE_CONFLICT

#include "lv_conf.h"
#if LV_USE_DEMO_MAP

#include "map_vector.h"
#include "lvgl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* On-disk layout, must match osm_to_bin.py */
#define MAP_VECTOR_HEADER_SIZE   48
#define MAP_VECTOR_INDEX_SIZE    24
#define MAP_VECTOR_VERSION       1
#define MAP_VECTOR_TILE_SIZE     256
#define MAP_VECTOR_MAX_ZOOM      24

/* Read chunk staged in SRAM: SD card DMA cannot write PSRAM directly */
#define MAP_VECTOR_STAGE_SIZE    512

/*
 * Byte ranges of the simplified tile (must match osm_to_bin.py's
 * SIMPLE_MODE_MAX_RANGES): up to one run per kept layer group (sea, water,
 * railway, roads), plus the document head (<svg> root and background rect)
 * and tail (</svg>).
 */
#define MAP_VECTOR_SIMPLE_RANGES 5

#pragma pack(push, 1)
typedef struct {
    char magic[8];
    uint32_t version;
    uint32_t tile_size;
    uint32_t min_zoom;
    uint32_t max_zoom;
    uint32_t tile_count;
    uint32_t label_offset;   /* 0 when the bin has no label section (older bins) */
    uint64_t index_offset;
    uint64_t data_offset;
} map_vector_header_t;

typedef struct {
    uint8_t zoom;
    uint8_t reserved[3];
    uint32_t x;
    uint32_t y;
    uint64_t offset;
    uint32_t size;
} map_vector_index_t;

/* Label section, must match osm_to_bin.py */
typedef struct {
    uint32_t entry_count;
    uint32_t data_rel;   /* label data offset relative to the section start */
} map_vector_label_header_t;

typedef struct {
    uint8_t zoom;
    uint8_t reserved[3];
    uint32_t x;
    uint32_t y;
    uint32_t offset;     /* relative to the label data area */
    uint32_t size;
} map_vector_label_index_t;

typedef struct {
    uint32_t world_x;
    uint32_t world_y;
    uint8_t kind;
    uint8_t len;
    uint8_t reserved[2];
} map_vector_label_record_t;
#pragma pack(pop)

/* Open file state handed back to LVGL */
typedef struct {
    uint64_t offset;    /* payload offset of the tile */
    uint32_t size;      /* logical payload size in bytes (sum of spans) */
    uint32_t pos;       /* current logical read position inside the payload */
    uint8_t span_count; /* visible byte ranges; 1 = whole payload */
    struct {
        uint32_t off;   /* range offset inside the tile payload */
        uint32_t len;
    } spans[MAP_VECTOR_SIMPLE_RANGES];
} map_vector_file_t;

/*
 * Read enough of a tile header to find the mk<idx>-off / mk<idx>-len
 * attributes. The simplified-mode root element is about 320 bytes.
 */
#define MAP_VECTOR_ATTR_PROBE_SIZE  512

/* One tile's label blob: osm_to_bin.py packs at most 10 records of
 * 12 + 40 bytes, so this leaves room for a couple more. */
#define MAP_VECTOR_LABEL_SCRATCH_SIZE  640

static FILE *s_bin_fp = NULL;
static uint32_t s_index_count = 0;
static uint64_t s_index_offset = 0;

/*
 * The index is never copied into PSRAM: a city-sized bin can carry megabytes
 * of index, and PSRAM already holds the display buffers, the LVGL image cache
 * and the decoded SVG tiles. Instead the startup scan keeps only every
 * stride-th key (a few KB), and a lookup binary-searches those samples to pick
 * the window of <= stride entries that can contain the key, which is then read
 * from the bin in 512-byte chunks. One cold lookup costs about one seek, i.e.
 * the same order as reading the tile itself.
 */
#define MAP_VECTOR_SAMPLE_MAX   256
#define MAP_VECTOR_INDEX_CHUNK  (MAP_VECTOR_STAGE_SIZE / MAP_VECTOR_INDEX_SIZE)

typedef struct {
    uint32_t zoom;
    uint32_t x;
    uint32_t y;
    uint32_t index;   /* entry number of this sample in the index */
} map_vector_sample_t;

static map_vector_sample_t s_samples[MAP_VECTOR_SAMPLE_MAX];
static uint32_t s_sample_count = 0;
static uint32_t s_sample_stride = 1;

/*
 * Lookup cache: one redraw asks for the same (zoom, x, y) several times
 * (has-tile, then the open that feeds the decoder), and recycled tile nodes
 * ask again while panning, so keeping the last screens' entries cuts most of
 * the index reads.
 */
#define MAP_VECTOR_LOOKUP_CACHE_SIZE    128
#define MAP_VECTOR_LOOKUP_CACHE_MASK    (MAP_VECTOR_LOOKUP_CACHE_SIZE - 1)

typedef struct {
    uint32_t zoom;
    uint32_t x;
    uint32_t y;
    map_vector_index_t entry;
    bool valid;
} map_vector_lookup_slot_t;

static map_vector_lookup_slot_t s_lookup_cache[MAP_VECTOR_LOOKUP_CACHE_SIZE];

/* Entries of every zoom are contiguous (the index is sorted by zoom first),
 * so this directory keeps each search inside one zoom level. */
static uint32_t s_zoom_first[MAP_VECTOR_MAX_ZOOM + 1];
static uint32_t s_zoom_count[MAP_VECTOR_MAX_ZOOM + 1];
static uint32_t s_min_zoom = 0;
static uint32_t s_max_zoom = 0;
static bool s_is_ready = false;
/* 默认只画海/水体/铁路/道路, 帧率更高; 由 map_tiles.c 的 B 按钮切换 */
static bool s_simple_mode = true;
/* 旧 bin 没有简化区间时只提示一次, 避免每张瓦片刷屏 */
static bool s_warned_no_simple_ranges = false;

/*
 * Text labels (see map_vector.h). The label index is never copied into RAM:
 * a city-sized bin can carry tens of thousands of entries (megabytes), which
 * does not fit next to the display buffers and decoded SVG tiles. Like the
 * tile index it is sampled on startup and searched on demand in the file.
 */
#define MAP_VECTOR_LABEL_SAMPLE_MAX     256
#define MAP_VECTOR_LABEL_INDEX_SIZE     ((uint32_t)sizeof(map_vector_label_index_t))
#define MAP_VECTOR_LABEL_INDEX_CHUNK    (MAP_VECTOR_STAGE_SIZE / MAP_VECTOR_LABEL_INDEX_SIZE)

static uint32_t s_label_count = 0;
static uint64_t s_label_index_offset = 0;
static uint64_t s_label_data_offset = 0;
static map_vector_sample_t s_label_samples[MAP_VECTOR_LABEL_SAMPLE_MAX];
static uint32_t s_label_sample_count = 0;
static uint32_t s_label_sample_stride = 1;

static lv_fs_drv_t s_fs_drv;
static bool s_is_drv_registered = false;

static uint8_t s_stage[MAP_VECTOR_STAGE_SIZE] __attribute__((aligned(32)));
static uint8_t s_label_scratch[MAP_VECTOR_LABEL_SCRATCH_SIZE] __attribute__((aligned(32)));

/* CPU 光栅化路径用的整张瓦片暂存: 按实际瓦片大小扩容, 常驻到 deinit */
static uint8_t *s_tile_scratch = NULL;
static uint32_t s_tile_scratch_size = 0;

/* Read into dst through the SRAM stage buffer (see MAP_VECTOR_STAGE_SIZE). */
static bool map_vector_fread_stage(void *dst, size_t len, FILE *fp)
{
    uint8_t *d = dst;
    size_t left = len;

    while (left > 0) {
        size_t n = left < MAP_VECTOR_STAGE_SIZE ? left : MAP_VECTOR_STAGE_SIZE;

        if (fread(s_stage, 1, n, fp) != n) {
            return false;
        }
        memcpy(d, s_stage, n);
        d += n;
        left -= n;
    }
    return true;
}

static const char *map_vector_parse_u32(const char *p, uint32_t *value)
{
    uint32_t v = 0;
    bool has_digit = false;

    while (*p >= '0' && *p <= '9') {
        has_digit = true;
        v = v * 10 + (uint32_t)(*p - '0');
        if (v > 0xFFFFFF) {
            return NULL;
        }
        p++;
    }

    if (!has_digit) {
        return NULL;
    }

    *value = v;
    return p;
}

/*
 * Parse "/[s/]<zoom>/<x>/<y>.svg" as delivered by lv_fs_resolve_path().
 * The optional "s/" prefix requests the simplified tile (sea/water/railway/
 * roads only, the rest of the layers is skipped by the reader).
 */
static bool map_vector_parse_path(const char *path, uint32_t *zoom,
                                  uint32_t *x, uint32_t *y,
                                  bool *simple)
{
    const char *p = path;
    uint32_t z;
    uint32_t tx;
    uint32_t ty;

    if (p == NULL) {
        return false;
    }
    if (*p == '/') {
        p++;
    }
    *simple = false;
    if (p[0] == 's' && p[1] == '/') {
        *simple = true;
        p += 2;
    }

    p = map_vector_parse_u32(p, &z);
    if (p == NULL || *p != '/') {
        return false;
    }
    p = map_vector_parse_u32(p + 1, &tx);
    if (p == NULL || *p != '/') {
        return false;
    }
    p = map_vector_parse_u32(p + 1, &ty);
    if (p == NULL || *p != '.') {
        return false;
    }
    if (p[1] != 's' || p[2] != 'v' || p[3] != 'g' || p[4] != '\0') {
        return false;
    }
    if (z > MAP_VECTOR_MAX_ZOOM || tx >= (1u << z) || ty >= (1u << z)) {
        return false;
    }

    *zoom = z;
    *x = tx;
    *y = ty;
    return true;
}

/* Order two (zoom, x, y) keys: negative when the left one sorts first. */
static int map_vector_key_cmp(uint32_t az, uint32_t ax, uint32_t ay,
                              uint32_t bz, uint32_t bx, uint32_t by)
{
    if (az != bz) {
        return az < bz ? -1 : 1;
    }
    if (ax != bx) {
        return ax < bx ? -1 : 1;
    }
    if (ay != by) {
        return ay < by ? -1 : 1;
    }
    return 0;
}

/*
 * Find one index entry without ever holding the index in RAM: binary-search
 * the SRAM samples for the last one that sorts <= the key, then read and scan
 * that sample's window (one seek plus a few staged reads).
 */
static bool map_vector_index_find(uint32_t zoom, uint32_t x, uint32_t y,
                                  map_vector_index_t *out)
{
    map_vector_lookup_slot_t *c;
    uint32_t slot;
    uint32_t start;
    uint32_t left;
    int lo;
    int hi;
    int best = -1;

    if (zoom > MAP_VECTOR_MAX_ZOOM || s_zoom_count[zoom] == 0 ||
        s_sample_count == 0) {
        return false;
    }

    slot = (x * 73856093u ^ y * 19349663u ^ zoom * 83492791u)
           & MAP_VECTOR_LOOKUP_CACHE_MASK;
    c = &s_lookup_cache[slot];
    if (c->valid && c->zoom == zoom && c->x == x && c->y == y) {
        *out = c->entry;
        return true;
    }

    lo = 0;
    hi = (int)s_sample_count - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        const map_vector_sample_t *s = &s_samples[mid];

        if (map_vector_key_cmp(s->zoom, s->x, s->y, zoom, x, y) <= 0) {
            best = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    if (best < 0) {
        return false;   /* sorts before the first entry */
    }

    start = s_samples[best].index;
    left = (best + 1 < (int)s_sample_count)
           ? s_samples[best + 1].index - start
           : s_index_count - start;

    if (fseek(s_bin_fp, (long)(s_index_offset +
                               (uint64_t)start * MAP_VECTOR_INDEX_SIZE),
              SEEK_SET) != 0) {
        return false;
    }

    while (left > 0) {
        uint32_t n = left < MAP_VECTOR_INDEX_CHUNK ? left
                     : MAP_VECTOR_INDEX_CHUNK;
        size_t bytes = (size_t)n * MAP_VECTOR_INDEX_SIZE;
        uint32_t k;

        if (fread(s_stage, 1, bytes, s_bin_fp) != bytes) {
            return false;
        }
        for (k = 0; k < n; k++) {
            map_vector_index_t e;
            int cmp;

            memcpy(&e, s_stage + (size_t)k * MAP_VECTOR_INDEX_SIZE, sizeof(e));
            cmp = map_vector_key_cmp(e.zoom, e.x, e.y, zoom, x, y);
            if (cmp == 0) {
                *out = e;
                c->zoom = zoom;
                c->x = x;
                c->y = y;
                c->entry = e;
                c->valid = true;
                return true;
            }
            if (cmp > 0) {
                return false;   /* sorted: nothing later can match */
            }
        }
        left -= n;
    }
    return false;
}

/* The decoder materialises the whole SVG in PSRAM, so huge tiles are skipped. */
static bool map_vector_tile_usable(const map_vector_index_t *entry)
{
    return entry != NULL && entry->size <= MAP_VECTOR_MAX_TILE_BYTES;
}

/* Update the per-zoom directory and the largest-tile-per-zoom table. */
static void map_vector_note_zoom(const map_vector_index_t *e, uint32_t index,
                                 uint32_t *max_size)
{
    uint8_t zoom = e->zoom;

    if (zoom > MAP_VECTOR_MAX_ZOOM) {
        return;
    }
    if (s_zoom_count[zoom] == 0) {
        s_zoom_first[zoom] = index;
    }
    s_zoom_count[zoom]++;
    if (e->size > max_size[zoom]) {
        max_size[zoom] = e->size;
    }
}

/*
 * Sequential pass over the index, keeping only one entry per stride: it builds
 * the zoom directory, the largest-tile-per-zoom table and the sample keys the
 * lookups binary-search. Never allocates the index itself.
 */
static bool map_vector_scan_index(uint32_t *max_size)
{
    uint32_t left = s_index_count;
    uint32_t index = 0;

    s_sample_count = 0;
    s_sample_stride = (s_index_count + MAP_VECTOR_SAMPLE_MAX - 1) /
                      MAP_VECTOR_SAMPLE_MAX;
    if (s_sample_stride == 0) {
        s_sample_stride = 1;
    }

    if (fseek(s_bin_fp, (long)s_index_offset, SEEK_SET) != 0) {
        return false;
    }

    while (left > 0) {
        uint32_t n = left < MAP_VECTOR_INDEX_CHUNK ? left
                     : MAP_VECTOR_INDEX_CHUNK;
        size_t bytes = (size_t)n * MAP_VECTOR_INDEX_SIZE;
        uint32_t k;

        if (fread(s_stage, 1, bytes, s_bin_fp) != bytes) {
            return false;
        }
        for (k = 0; k < n; k++) {
            map_vector_index_t e;

            memcpy(&e, s_stage + (size_t)k * MAP_VECTOR_INDEX_SIZE, sizeof(e));
            if (index % s_sample_stride == 0 &&
                s_sample_count < MAP_VECTOR_SAMPLE_MAX) {
                map_vector_sample_t *s = &s_samples[s_sample_count++];

                s->zoom = e.zoom;
                s->x = e.x;
                s->y = e.y;
                s->index = index;
            }
            map_vector_note_zoom(&e, index, max_size);
            index++;
        }
        left -= n;
    }
    return left == 0 && s_sample_count > 0;
}

/* Drop zoom levels whose largest tile is too big for the decoder. */
static bool map_vector_update_zoom_range(uint32_t min_zoom, uint32_t max_zoom)
{
    uint32_t max_size[MAP_VECTOR_MAX_ZOOM + 1] = { 0 };

    memset(s_zoom_first, 0, sizeof(s_zoom_first));
    memset(s_zoom_count, 0, sizeof(s_zoom_count));

    if (!map_vector_scan_index(max_size)) {
        return false;
    }

    s_min_zoom = min_zoom;
    s_max_zoom = max_zoom;

    while (s_min_zoom < s_max_zoom &&
           max_size[s_min_zoom] > MAP_VECTOR_MAX_TILE_BYTES) {
        s_min_zoom++;
    }
    if (max_size[s_min_zoom] > MAP_VECTOR_MAX_TILE_BYTES) {
        s_min_zoom = s_max_zoom;
    }
    return true;
}

/* Value of attribute @name (including the trailing '="') in a NUL-terminated probe. */
static uint32_t map_vector_attr_u32(const char *probe, const char *name)
{
    const char *p = strstr(probe, name);
    uint32_t value;

    if (p == NULL) {
        return 0;
    }
    p += strlen(name);
    if (map_vector_parse_u32(p, &value) == NULL) {
        return 0;
    }
    return value;
}

/* Serve the whole payload (full mode, or a bin without simple-mode ranges). */
static void map_vector_file_set_full(map_vector_file_t *file, uint32_t size)
{
    file->span_count = 1;
    file->spans[0].off = 0;
    file->spans[0].len = size;
    file->size = size;
}

/*
 * Locate the simplified tile's keep ranges inside the SVG. osm_to_bin.py
 * writes up to MAP_VECTOR_SIMPLE_RANGES mk<idx>-off / mk<idx>-len pairs into
 * the root element, one per run of adjacent kept layers (sea, water, railway,
 * roads). Only these bytes are served, so the decoder never parses the
 * dropped layers. Without the attributes (bin from an older converter) the
 * whole tile is served and the map just looks like full mode.
 */
static void map_vector_load_spans(map_vector_file_t *file,
                                  const map_vector_index_t *entry)
{
    char probe[MAP_VECTOR_ATTR_PROBE_SIZE + 1];
    uint32_t total = 0;
    uint32_t n = entry->size;
    uint32_t i;

    file->span_count = 0;

    if (n > MAP_VECTOR_ATTR_PROBE_SIZE) {
        n = MAP_VECTOR_ATTR_PROBE_SIZE;
    }
    if (fseek(s_bin_fp, (long)entry->offset, SEEK_SET) != 0 ||
        !map_vector_fread_stage(probe, n, s_bin_fp)) {
        map_vector_file_set_full(file, entry->size);
        return;
    }
    probe[n] = '\0';

    for (i = 0; i < MAP_VECTOR_SIMPLE_RANGES; i++) {
        char key[16];
        uint32_t off;
        uint32_t len;
        uint32_t last;

        snprintf(key, sizeof(key), "mk%u-off=\"", (unsigned)i);
        off = map_vector_attr_u32(probe, key);
        snprintf(key, sizeof(key), "mk%u-len=\"", (unsigned)i);
        len = map_vector_attr_u32(probe, key);

        if (len == 0 || off >= entry->size || len > entry->size - off) {
            continue;
        }

        /* Ranges are written in document order; drop anything out of order */
        last = file->span_count > 0
               ? file->spans[file->span_count - 1].off +
               file->spans[file->span_count - 1].len
               : 0;
        if (off < last) {
            continue;
        }

        file->spans[file->span_count].off = off;
        file->spans[file->span_count].len = len;
        file->span_count++;
        total += len;
    }

    if (file->span_count == 0) {
        if (!s_warned_no_simple_ranges) {
            s_warned_no_simple_ranges = true;
            printf("map_vector: tile has no simple-mode ranges, "
                   "serving the full SVG (rebuild the bin)\n");
        }
        map_vector_file_set_full(file, entry->size);
        return;
    }

    file->size = total;
}

static void *map_vector_fs_open(lv_fs_drv_t *drv, const char *path,
                                lv_fs_mode_t mode)
{
    map_vector_index_t entry;
    map_vector_file_t *file;
    uint32_t zoom;
    uint32_t x;
    uint32_t y;
    bool simple;

    (void)drv;

    if (mode != LV_FS_MODE_RD || !s_is_ready || s_bin_fp == NULL) {
        return NULL;
    }
    if (!map_vector_parse_path(path, &zoom, &x, &y, &simple)) {
        return NULL;
    }

    if (!map_vector_index_find(zoom, x, y, &entry) ||
        !map_vector_tile_usable(&entry)) {
        return NULL;
    }

    file = lv_malloc(sizeof(*file));
    if (file == NULL) {
        return NULL;
    }

    file->offset = entry.offset;
    file->pos = 0;

    if (simple) {
        map_vector_load_spans(file, &entry);
    } else {
        map_vector_file_set_full(file, entry.size);
    }
    return file;
}

static lv_fs_res_t map_vector_fs_close(lv_fs_drv_t *drv, void *file_p)
{
    (void)drv;

    if (file_p == NULL) {
        return LV_FS_RES_INV_PARAM;
    }

    lv_free(file_p);
    return LV_FS_RES_OK;
}

/* Read @len bytes starting at physical offset @phys inside the tile payload. */
static lv_fs_res_t map_vector_read_span(map_vector_file_t *file, uint8_t *dst,
                                        uint32_t phys, uint32_t len)
{
    uint32_t done = 0;

    if (fseek(s_bin_fp, (long)(file->offset + phys), SEEK_SET) != 0) {
        return LV_FS_RES_FS_ERR;
    }

    while (done < len) {
        uint32_t chunk = len - done;

        if (chunk > MAP_VECTOR_STAGE_SIZE) {
            chunk = MAP_VECTOR_STAGE_SIZE;
        }
        if (fread(s_stage, 1, chunk, s_bin_fp) != chunk) {
            return LV_FS_RES_FS_ERR;
        }
        memcpy(dst + done, s_stage, chunk);
        done += chunk;
    }
    return LV_FS_RES_OK;
}

static lv_fs_res_t map_vector_fs_read(lv_fs_drv_t *drv, void *file_p,
                                      void *buf, uint32_t btr, uint32_t *br)
{
    map_vector_file_t *file = file_p;
    uint8_t *dst = buf;
    uint32_t logical;
    uint32_t remaining;
    lv_fs_res_t res;

    (void)drv;

    if (br != NULL) {
        *br = 0;
    }
    if (file == NULL || buf == NULL || !s_is_ready || s_bin_fp == NULL) {
        return LV_FS_RES_UNKNOWN;
    }

    if (file->pos >= file->size) {
        return LV_FS_RES_OK;
    }
    if (btr > file->size - file->pos) {
        btr = file->size - file->pos;
    }

    logical = file->pos;
    remaining = btr;

    /*
     * The logical stream is the concatenation of the visible spans, so a read
     * that crosses a hidden layer is split into one physical read per span.
     */
    while (remaining > 0) {
        uint32_t acc = 0;
        uint32_t i;

        for (i = 0; i < file->span_count; i++) {
            if (logical < acc + file->spans[i].len) {
                break;
            }
            acc += file->spans[i].len;
        }
        if (i >= file->span_count) {
            return LV_FS_RES_FS_ERR;   /* position past the last span */
        }

        uint32_t in_span = logical - acc;
        uint32_t chunk = file->spans[i].len - in_span;

        if (chunk > remaining) {
            chunk = remaining;
        }
        res = map_vector_read_span(file, dst,
                                   file->spans[i].off + in_span, chunk);
        if (res != LV_FS_RES_OK) {
            return res;
        }

        dst += chunk;
        logical += chunk;
        remaining -= chunk;
    }

    file->pos += btr;
    if (br != NULL) {
        *br = btr;
    }
    return LV_FS_RES_OK;
}

static lv_fs_res_t map_vector_fs_seek(lv_fs_drv_t *drv, void *file_p,
                                      uint32_t pos, lv_fs_whence_t whence)
{
    map_vector_file_t *file = file_p;
    uint32_t new_pos;

    (void)drv;

    if (file == NULL) {
        return LV_FS_RES_INV_PARAM;
    }

    switch (whence) {
    case LV_FS_SEEK_SET:
        new_pos = pos;
        break;
    case LV_FS_SEEK_CUR:
        new_pos = file->pos + pos;
        break;
    case LV_FS_SEEK_END:
        new_pos = file->size + pos;
        break;
    default:
        return LV_FS_RES_INV_PARAM;
    }

    if (new_pos > file->size) {
        return LV_FS_RES_INV_PARAM;
    }

    file->pos = new_pos;
    return LV_FS_RES_OK;
}

static lv_fs_res_t map_vector_fs_tell(lv_fs_drv_t *drv, void *file_p,
                                      uint32_t *pos_p)
{
    map_vector_file_t *file = file_p;

    (void)drv;

    if (file == NULL || pos_p == NULL) {
        return LV_FS_RES_INV_PARAM;
    }

    *pos_p = file->pos;
    return LV_FS_RES_OK;
}

static void map_vector_fs_register(void)
{
    lv_fs_drv_init(&s_fs_drv);
    s_fs_drv.letter = MAP_VECTOR_FS_LETTER;
    s_fs_drv.open_cb = map_vector_fs_open;
    s_fs_drv.close_cb = map_vector_fs_close;
    s_fs_drv.read_cb = map_vector_fs_read;
    s_fs_drv.seek_cb = map_vector_fs_seek;
    s_fs_drv.tell_cb = map_vector_fs_tell;
    lv_fs_drv_register(&s_fs_drv);
    s_is_drv_registered = true;
}

/* Sanity limit: a way larger count means a corrupt header, not a real map. */
#define MAP_VECTOR_MAX_TILES    0x400000

static bool map_vector_load_index(map_vector_header_t *header)
{
    uint32_t index_bytes;
    uint32_t file_size;

    if (header->tile_count == 0 || header->tile_count > MAP_VECTOR_MAX_TILES) {
        printf("map_vector: unsupported tile count %u\n", header->tile_count);
        return false;
    }

    index_bytes = header->tile_count * MAP_VECTOR_INDEX_SIZE;

    /*
     * Report the bin size: an interrupted SD copy leaves a valid header but a
     * shorter file, which is the usual reason a bin that previews on the PC
     * fails on the watch. The SDK's counting APIs return 0 on failure, so a
     * 0-length answer means "unknown"; the index read below still detects
     * truncation.
     */
    if (fseek(s_bin_fp, 0, SEEK_END) == 0 &&
        (file_size = ftell(s_bin_fp)) >= MAP_VECTOR_HEADER_SIZE) {
        printf("map_vector: bin %u bytes, %u tiles, index %u bytes\n",
               file_size, header->tile_count, index_bytes);
        if ((uint64_t)file_size <
            header->index_offset + (uint64_t)index_bytes) {
            printf("map_vector: bin truncated: index ends at %u bytes\n",
                   (uint32_t)(header->index_offset + index_bytes));
        }
    } else {
        printf("map_vector: bin size unknown, %u tiles, index %u bytes\n",
               header->tile_count, index_bytes);
    }

    s_index_offset = header->index_offset;
    s_index_count = header->tile_count;
    memset(s_lookup_cache, 0, sizeof(s_lookup_cache));

    /*
     * The index is not copied to PSRAM; the scan below streams it once to
     * build the sample table. A truncated bin (interrupted SD copy) makes that
     * read fail, which is still reported exactly here.
     */
    if (!map_vector_update_zoom_range(header->min_zoom, header->max_zoom)) {
        printf("map_vector: index scan failed\n");
        s_index_count = 0;
        return false;
    }
    return true;
}

static void map_vector_labels_reset(void)
{
    s_label_count = 0;
    s_label_index_offset = 0;
    s_label_data_offset = 0;
    s_label_sample_count = 0;
    s_label_sample_stride = 1;
    memset(s_label_samples, 0, sizeof(s_label_samples));
}

/*
 * Find one label index entry without holding the label index in RAM.
 * The label index is sorted by (zoom, x, y) just like the tile index.
 */
static bool map_vector_label_find(uint32_t zoom, uint32_t x, uint32_t y,
                                  map_vector_label_index_t *out)
{
    uint32_t start;
    uint32_t left;
    int lo;
    int hi;
    int best = -1;

    if (s_label_count == 0 || s_label_sample_count == 0) {
        return false;
    }

    lo = 0;
    hi = (int)s_label_sample_count - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        const map_vector_sample_t *s = &s_label_samples[mid];

        if (map_vector_key_cmp(s->zoom, s->x, s->y, zoom, x, y) <= 0) {
            best = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    if (best < 0) {
        return false;   /* sorts before the first entry */
    }

    start = s_label_samples[best].index;
    left = (best + 1 < (int)s_label_sample_count)
           ? s_label_samples[best + 1].index - start
           : s_label_count - start;

    if (fseek(s_bin_fp, (long)(s_label_index_offset +
                               (uint64_t)start * MAP_VECTOR_LABEL_INDEX_SIZE),
              SEEK_SET) != 0) {
        return false;
    }

    while (left > 0) {
        uint32_t n = left < MAP_VECTOR_LABEL_INDEX_CHUNK ? left
                     : MAP_VECTOR_LABEL_INDEX_CHUNK;
        size_t bytes = (size_t)n * MAP_VECTOR_LABEL_INDEX_SIZE;
        uint32_t k;

        if (fread(s_stage, 1, bytes, s_bin_fp) != bytes) {
            return false;
        }
        for (k = 0; k < n; k++) {
            map_vector_label_index_t e;
            int cmp;

            memcpy(&e, s_stage + (size_t)k * MAP_VECTOR_LABEL_INDEX_SIZE,
                   sizeof(e));
            cmp = map_vector_key_cmp(e.zoom, e.x, e.y, zoom, x, y);
            if (cmp == 0) {
                *out = e;
                return true;
            }
            if (cmp > 0) {
                return false;   /* sorted: nothing later can match */
            }
        }
        left -= n;
    }
    return false;
}

/*
 * Sequential pass over the label index, keeping only every stride-th key.
 */
static bool map_vector_scan_label_index(void)
{
    uint32_t left = s_label_count;
    uint32_t index = 0;

    s_label_sample_count = 0;
    s_label_sample_stride = (s_label_count + MAP_VECTOR_LABEL_SAMPLE_MAX - 1) /
                            MAP_VECTOR_LABEL_SAMPLE_MAX;
    if (s_label_sample_stride == 0) {
        s_label_sample_stride = 1;
    }

    if (fseek(s_bin_fp, (long)s_label_index_offset, SEEK_SET) != 0) {
        return false;
    }

    while (left > 0) {
        uint32_t n = left < MAP_VECTOR_LABEL_INDEX_CHUNK ? left
                     : MAP_VECTOR_LABEL_INDEX_CHUNK;
        size_t bytes = (size_t)n * MAP_VECTOR_LABEL_INDEX_SIZE;
        uint32_t k;

        if (fread(s_stage, 1, bytes, s_bin_fp) != bytes) {
            return false;
        }
        for (k = 0; k < n; k++) {
            map_vector_label_index_t e;

            memcpy(&e, s_stage + (size_t)k * MAP_VECTOR_LABEL_INDEX_SIZE,
                   sizeof(e));
            if (index % s_label_sample_stride == 0 &&
                s_label_sample_count < MAP_VECTOR_LABEL_SAMPLE_MAX) {
                map_vector_sample_t *s = &s_label_samples[s_label_sample_count++];

                s->zoom = e.zoom;
                s->x = e.x;
                s->y = e.y;
                s->index = index;
            }
            index++;
        }
        left -= n;
    }
    return left == 0 && s_label_sample_count > 0;
}

/*
 * Locate the label section and build the sample directory. Bins without
 * labels simply leave s_label_count at 0: the map then shows no text.
 */
static void map_vector_load_labels(uint32_t section_offset)
{
    map_vector_label_header_t head;

    map_vector_labels_reset();

    if (section_offset == 0) {
        return;
    }

    if (fseek(s_bin_fp, (long)section_offset, SEEK_SET) != 0 ||
        !map_vector_fread_stage(&head, sizeof(head), s_bin_fp)) {
        return;
    }
    if (head.entry_count == 0 || head.entry_count > 0x100000) {
        return;
    }

    s_label_count = head.entry_count;
    s_label_index_offset = (uint64_t)section_offset + sizeof(head);
    s_label_data_offset = (uint64_t)section_offset + head.data_rel;

    if (!map_vector_scan_label_index()) {
        printf("map_vector: label index scan failed, no text labels\n");
        map_vector_labels_reset();
    }
}

bool map_vector_init(const char *path)
{
    map_vector_header_t header;

    if (path == NULL) {
        return false;
    }
    if (s_is_ready) {
        return true;
    }

    s_bin_fp = fopen(path, "rb");
    if (s_bin_fp == NULL) {
        printf("map_vector: open %s failed\n", path);
        return false;
    }

    if (fread(&header, 1, sizeof(header), s_bin_fp) != sizeof(header) ||
        memcmp(header.magic, "JLMAP001", 8) != 0 ||
        header.version != MAP_VECTOR_VERSION ||
        header.tile_size != MAP_VECTOR_TILE_SIZE ||
        header.min_zoom > header.max_zoom ||
        header.max_zoom > MAP_VECTOR_MAX_ZOOM) {
        printf("map_vector: bad header in %s\n", path);
        fclose(s_bin_fp);
        s_bin_fp = NULL;
        return false;
    }

    if (!map_vector_load_index(&header)) {
        printf("map_vector: load index failed\n");
        fclose(s_bin_fp);
        s_bin_fp = NULL;
        return false;
    }

    map_vector_load_labels(header.label_offset);

    s_is_ready = true;
    map_vector_fs_register();
    printf("map_vector: %u tiles, zoom %u-%u, labels %u tiles, index on-demand"
           " (%u tile samples, %u label samples)\n",
           s_index_count, s_min_zoom, s_max_zoom, s_label_count,
           s_sample_count, s_label_sample_count);
    if (s_min_zoom != header.min_zoom) {
        printf("map_vector: zoom %u-%u exceeds %u KB/tile, clamped to %u-%u\n",
               header.min_zoom, s_min_zoom - 1,
               (uint32_t)(MAP_VECTOR_MAX_TILE_BYTES / 1024),
               s_min_zoom, s_max_zoom);
    }
    return true;
}

void map_vector_deinit(void)
{
    if (s_is_drv_registered) {
        lv_fs_remove_drive(MAP_VECTOR_FS_LETTER);
        s_is_drv_registered = false;
    }
    map_vector_labels_reset();
    if (s_tile_scratch != NULL) {
        lv_free(s_tile_scratch);
        s_tile_scratch = NULL;
        s_tile_scratch_size = 0;
    }
    if (s_bin_fp != NULL) {
        fclose(s_bin_fp);
        s_bin_fp = NULL;
    }

    s_index_count = 0;
    s_index_offset = 0;
    s_sample_count = 0;
    s_sample_stride = 1;
    memset(s_samples, 0, sizeof(s_samples));
    memset(s_lookup_cache, 0, sizeof(s_lookup_cache));
    memset(s_zoom_first, 0, sizeof(s_zoom_first));
    memset(s_zoom_count, 0, sizeof(s_zoom_count));
    s_min_zoom = 0;
    s_max_zoom = 0;
    s_is_ready = false;
    s_simple_mode = true;
    s_warned_no_simple_ranges = false;
}

bool map_vector_is_ready(void)
{
    return s_is_ready;
}

uint32_t map_vector_get_min_zoom(void)
{
    return s_min_zoom;
}

uint32_t map_vector_get_max_zoom(void)
{
    return s_max_zoom;
}

bool map_vector_has_tile(uint32_t zoom, uint32_t x, uint32_t y)
{
    map_vector_index_t entry;

    if (!s_is_ready) {
        return false;
    }

    return map_vector_index_find(zoom, x, y, &entry) &&
           map_vector_tile_usable(&entry);
}

void map_vector_set_simple_mode(bool simple)
{
    s_simple_mode = simple;
}

bool map_vector_get_simple_mode(void)
{
    return s_simple_mode;
}

bool map_vector_build_path(uint32_t zoom, uint32_t x, uint32_t y,
                           char *buf, uint32_t buf_size)
{
    int len;

    if (buf == NULL || buf_size == 0 || !s_is_ready) {
        return false;
    }

    len = snprintf(buf, buf_size, "%c:/%s%u/%u/%u.svg",
                   MAP_VECTOR_FS_LETTER, s_simple_mode ? "s/" : "",
                   zoom, x, y);
    return len > 0 && (uint32_t)len < buf_size;
}

const char *map_vector_read_tile(uint32_t zoom, uint32_t x, uint32_t y,
                                 bool simple, uint32_t *out_len)
{
    map_vector_index_t entry;
    map_vector_file_t file;
    uint32_t dst = 0;
    uint32_t i;

    if (out_len) {
        *out_len = 0;
    }
    if (!s_is_ready || s_bin_fp == NULL) {
        return NULL;
    }
    if (!map_vector_index_find(zoom, x, y, &entry) ||
        !map_vector_tile_usable(&entry)) {
        return NULL;
    }

    file.offset = entry.offset;
    file.pos = 0;
    if (simple) {
        map_vector_load_spans(&file, &entry);
    } else {
        map_vector_file_set_full(&file, entry.size);
    }

    if (file.size == 0 || file.size + 1 > MAP_VECTOR_MAX_TILE_BYTES ||
        file.span_count == 0) {
        return NULL;
    }

    if (s_tile_scratch_size < file.size + 1) {
        if (s_tile_scratch != NULL) {
            lv_free(s_tile_scratch);
            s_tile_scratch = NULL;
            s_tile_scratch_size = 0;
        }
        s_tile_scratch = lv_malloc(file.size + 1);
        if (s_tile_scratch == NULL) {
            printf("map_vector: tile scratch alloc %u bytes failed\n",
                   (unsigned)(file.size + 1));
            return NULL;
        }
        s_tile_scratch_size = file.size + 1;
    }

    /* 逻辑流 = 可见区间的顺序拼接, 和文件驱动的 read 一致 */
    for (i = 0; i < file.span_count; i++) {
        if (map_vector_read_span(&file, s_tile_scratch + dst,
                                 file.spans[i].off,
                                 file.spans[i].len) != LV_FS_RES_OK) {
            return NULL;
        }
        dst += file.spans[i].len;
    }
    s_tile_scratch[dst] = '\0';

    if (out_len) {
        *out_len = dst;
    }
    return (const char *)s_tile_scratch;
}

bool map_vector_has_labels(void)
{
    return s_label_count > 0;
}

uint32_t map_vector_get_tile_labels(uint32_t zoom, uint32_t x, uint32_t y,
                                    map_vector_label_t *out,
                                    uint32_t max_labels)
{
    map_vector_label_index_t entry;
    uint32_t pos = 0;
    uint32_t count = 0;

    if (out == NULL || max_labels == 0 || s_label_count == 0) {
        return 0;
    }

    if (!map_vector_label_find(zoom, x, y, &entry) || entry.size == 0 ||
        entry.size > MAP_VECTOR_LABEL_SCRATCH_SIZE) {
        return 0;
    }

    /* The whole tile's label blob is small, so one seek + one read is enough */
    if (fseek(s_bin_fp, (long)(s_label_data_offset + entry.offset),
              SEEK_SET) != 0 ||
        fread(s_label_scratch, 1, entry.size, s_bin_fp) != entry.size) {
        return 0;
    }

    while (count < max_labels &&
           pos + sizeof(map_vector_label_record_t) <= entry.size) {
        map_vector_label_record_t record;
        uint32_t len;

        memcpy(&record, s_label_scratch + pos, sizeof(record));
        pos += sizeof(record);

        len = record.len;
        if (len > MAP_VECTOR_LABEL_TEXT_MAX) {
            len = MAP_VECTOR_LABEL_TEXT_MAX;
        }
        if (pos + len > entry.size) {
            break;
        }

        out[count].world_x = record.world_x;
        out[count].world_y = record.world_y;
        out[count].kind = record.kind;
        out[count].text_len = (uint8_t)len;
        memcpy(out[count].text, s_label_scratch + pos, len);
        out[count].text[len] = '\0';

        pos += len;
        count++;
    }

    return count;
}

#endif /* LV_USE_DEMO_MAP */
