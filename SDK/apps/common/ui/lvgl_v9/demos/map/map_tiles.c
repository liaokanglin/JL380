#include "lv_conf.h"
#if LV_USE_DEMO_MAP
#include "map_tiles.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define BOOL_DEFINE_CONFLICT       // GPS驱动通过cpu.h定义bool，与LVGL的stdbool.h冲突
#include "gps_driver.h"
#include "map_route.h"
#include "map_vector.h"
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR && MAP_VECTOR_CPU_RASTER
#include "map_svg.h"
#endif
#include "nav_hud.h"
#include "nav_guide.h"
static const char *TAG = "map_tiles";
void lv_image_cache_print_usage(void);
extern void psram_heap_stats(void);
extern void sdmmc_dev_lowpower_disable(char *sdx, u32 disable);

/* LVGL 线程投递接口 (见 lvgl_v9_main.c), 用于跨线程安全地操作 LVGL */
extern int lvgl_rpc_post_func(void (*rpc_func)(void *, ...), int argc, ...);

/* GPS 定位超时时间 (ms) */
#define GPS_LOCATE_TIMEOUT_MS  15000
/* GPS 轮询间隔 (ms) */
#define GPS_POLL_INTERVAL_MS   200

static int map_tiles_clamp_zoom(int zoom_level);

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
/*
 * The SD card can be mounted after the UI is created, so opening the tile bin
 * in map_init() may fail. Retry for a while and repaint once it succeeds.
 */
#define MAP_VECTOR_RETRY_MS  500
#define MAP_VECTOR_RETRY_MAX 20

/* 每张瓦片最多缓存多少条文字标注（转换端按优先级排序，多出来的不要） */
#define MAP_LABEL_MAX_PER_TILE  6

/* 屏幕上层最多同时显示多少条标注 */
#define MAP_LABEL_POOL_SIZE     48

/* 中文标注字体：和 nav_hud 的道路名用同一个 SD 卡字体文件 */
#define MAP_LABEL_FONT_PATH     "storage/sd1/C/font.ttf"
#define MAP_LABEL_FONT_BIG      14   /* 地名 */
#define MAP_LABEL_FONT_SMALL    12   /* 路名/水名/绿地/POI */
#define MAP_LABEL_FONT_RETRY_MS 2000
#define MAP_LABEL_FONT_MAX_TRIES 15  /* SD 卡没插时别一直重试 */

/* 地图底色: 必须和 osm_to_bin.py 的 BASE_FILL 一致。
 * 瓦片 SVG 里不再画整块底色矩形, 改由地图容器一次填满, 省掉每帧每块
 * 瓦片一个 256x256 的矩形填充。 */
#define MAP_BASE_FILL_COLOR     0xf1eee6

static lv_timer_t *s_vector_retry_timer = NULL;
static uint32_t s_vector_retry_count = 0;
static double s_view_lat = 0.0;
static double s_view_lon = 0.0;

static void map_vector_retry_cb(lv_timer_t *timer);
#endif

// Internal structure for map tiles instance
struct map_tiles_t {
    // Configuration
    char *base_path;
    char *tile_folders[MAP_TILES_MAX_TYPES];
    int tile_type_count;
    int current_tile_type;
    int grid_cols;
    int grid_rows;
    int tile_count;
    int zoom;
    bool use_spiram;
    bool initialized;

    // Tile management
    int tile_x;
    int tile_y;
    int marker_offset_x;
    int marker_offset_y;
    bool tile_loading_error;
};

map_tiles_handle_t map_tiles_init(const map_tiles_config_t *config)
{
    if (!config || !config->base_path || config->tile_type_count <= 0 ||
        config->tile_type_count > MAP_TILES_MAX_TYPES ||
        config->default_tile_type < 0 || config->default_tile_type >= config->tile_type_count) {
        return NULL;
    }

    // Validate grid size - use defaults if not specified or invalid
    int grid_cols = config->grid_cols;
    int grid_rows = config->grid_rows;

    if (grid_cols <= 0 || grid_cols > MAP_TILES_MAX_GRID_COLS) {
        grid_cols = MAP_TILES_DEFAULT_GRID_COLS;
    }

    if (grid_rows <= 0 || grid_rows > MAP_TILES_MAX_GRID_ROWS) {
        grid_rows = MAP_TILES_DEFAULT_GRID_ROWS;
    }

    int tile_count = grid_cols * grid_rows;

    // Validate that all tile folders are provided
    for (int i = 0; i < config->tile_type_count; i++) {
        if (!config->tile_folders[i]) {
            return NULL;
        }
    }

    map_tiles_handle_t handle = (map_tiles_handle_t)lv_calloc(1, sizeof(struct map_tiles_t));
    if (!handle) {
        return NULL;
    }

    // Copy base path
    handle->base_path = lv_strdup(config->base_path);
    if (!handle->base_path) {
        lv_free(handle);
        return NULL;
    }

    // Copy tile folder names
    handle->tile_type_count = config->tile_type_count;
    for (int i = 0; i < config->tile_type_count; i++) {
        handle->tile_folders[i] = lv_strdup(config->tile_folders[i]);
        if (!handle->tile_folders[i]) {
            for (int j = 0; j < i; j++) {
                lv_free(handle->tile_folders[j]);
            }
            lv_free(handle->base_path);
            lv_free(handle);
            return NULL;
        }
    }

    handle->zoom = map_tiles_clamp_zoom(config->default_zoom);
    handle->use_spiram = config->use_spiram;
    handle->current_tile_type = config->default_tile_type;
    handle->grid_cols = grid_cols;
    handle->grid_rows = grid_rows;
    handle->tile_count = tile_count;
    handle->initialized = true;
    handle->tile_loading_error = false;

    return handle;
}

/*
 * The vector store only covers its own zoom range; keep the view inside it
 * instead of showing empty tiles at the min/max limits.
 */
static int map_tiles_clamp_zoom(int zoom_level)
{
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    if (map_vector_is_ready()) {
        int min_zoom = (int)map_vector_get_min_zoom();
        int max_zoom = (int)map_vector_get_max_zoom();

        if (zoom_level < min_zoom) {
            return min_zoom;
        }
        if (zoom_level > max_zoom) {
            return max_zoom;
        }
    }
#endif
    return zoom_level;
}

void map_tiles_set_zoom(map_tiles_handle_t handle, int zoom_level)
{
    if (!handle || !handle->initialized) {
        return;
    }

    handle->zoom = map_tiles_clamp_zoom(zoom_level);
}

int map_tiles_get_zoom(map_tiles_handle_t handle)
{
    if (!handle || !handle->initialized) {
        return 0;
    }

    return handle->zoom;
}

bool map_tiles_set_tile_type(map_tiles_handle_t handle, int tile_type)
{
    if (!handle || !handle->initialized) {
        return false;
    }

    if (tile_type < 0 || tile_type >= handle->tile_type_count) {
        return false;
    }

    handle->current_tile_type = tile_type;
    return true;
}

int map_tiles_get_tile_type(map_tiles_handle_t handle)
{
    if (!handle || !handle->initialized) {
        return -1;
    }

    return handle->current_tile_type;
}

int map_tiles_get_tile_type_count(map_tiles_handle_t handle)
{
    if (!handle || !handle->initialized) {
        return 0;
    }

    return handle->tile_type_count;
}

const char *map_tiles_get_tile_type_folder(map_tiles_handle_t handle, int tile_type)
{
    if (!handle || !handle->initialized) {
        return NULL;
    }

    if (tile_type < 0 || tile_type >= handle->tile_type_count) {
        return NULL;
    }

    return handle->tile_folders[tile_type];
}

bool map_tiles_get_tile_path(map_tiles_handle_t handle, int tile_x, int tile_y,
                             char *path_buf, size_t buf_size)
{
    if (!handle || !handle->initialized || !path_buf || buf_size == 0) {
        return false;
    }

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    if (tile_x < 0 || tile_y < 0) {
        return false;
    }
    if (!map_vector_has_tile((uint32_t)handle->zoom, (uint32_t)tile_x,
                             (uint32_t)tile_y)) {
        return false;
    }
    return map_vector_build_path((uint32_t)handle->zoom, (uint32_t)tile_x,
                                 (uint32_t)tile_y, path_buf, (uint32_t)buf_size);
#else
    const char *folder = handle->tile_folders[handle->current_tile_type];
    snprintf(path_buf, buf_size, "%s/%s/%d/%d/%d.zip",
             handle->base_path, folder, handle->zoom, tile_x, tile_y);
    return true;
#endif
}

void map_tiles_gps_to_tile_xy(map_tiles_handle_t handle, double lat, double lon, double *x, double *y)
{
    if (!handle || !handle->initialized) {
        return;
    }

    if (!x || !y) {
        return;
    }

    double lat_rad = lat * M_PI / 180.0;
    int n = 1 << handle->zoom;
    *x = (lon + 180.0) / 360.0 * n;
    *y = (1.0 - log(tan(lat_rad) + 1.0 / cos(lat_rad)) / M_PI) / 2.0 * n;
}

void map_tiles_tile_xy_to_gps(map_tiles_handle_t handle, double x, double y, double *lat, double *lon)
{
    if (!handle || !handle->initialized) {
        return;
    }

    if (!lat || !lon) {
        return;
    }

    int n = 1 << handle->zoom;
    *lon = x / n * 360.0 - 180.0;
    double lat_rad = atan(sinh(M_PI * (1 - 2 * y / n)));
    *lat = lat_rad * 180.0 / M_PI;
}

void map_tiles_get_center_gps(map_tiles_handle_t handle, double *lat, double *lon)
{
    if (!handle || !handle->initialized) {
        return;
    }

    if (!lat || !lon) {
        return;
    }

    double center_x = handle->tile_x + handle->grid_cols / 2.0;
    double center_y = handle->tile_y + handle->grid_rows / 2.0;

    map_tiles_tile_xy_to_gps(handle, center_x, center_y, lat, lon);
}

void map_tiles_set_center_from_gps(map_tiles_handle_t handle, double lat, double lon)
{
    if (!handle || !handle->initialized) {
        return;
    }

    double x, y;
    map_tiles_gps_to_tile_xy(handle, lat, lon, &x, &y);

    handle->tile_x = (int)x - handle->grid_cols / 2;
    handle->tile_y = (int)y - handle->grid_rows / 2;

    handle->marker_offset_x = (int)((x - (int)x) * MAP_TILES_TILE_SIZE);
    handle->marker_offset_y = (int)((y - (int)y) * MAP_TILES_TILE_SIZE);
}

bool map_tiles_is_gps_within_tiles(map_tiles_handle_t handle, double lat, double lon)
{
    if (!handle || !handle->initialized) {
        return false;
    }

    double x, y;
    map_tiles_gps_to_tile_xy(handle, lat, lon, &x, &y);

    int gps_tile_x = (int)x;
    int gps_tile_y = (int)y;

    bool within_x = (gps_tile_x >= handle->tile_x && gps_tile_x < handle->tile_x + handle->grid_cols);
    bool within_y = (gps_tile_y >= handle->tile_y && gps_tile_y < handle->tile_y + handle->grid_rows);

    return within_x && within_y;
}

void map_tiles_get_position(map_tiles_handle_t handle, int *tile_x, int *tile_y)
{
    if (!handle || !handle->initialized) {
        return;
    }

    if (tile_x) {
        *tile_x = handle->tile_x;
    }
    if (tile_y) {
        *tile_y = handle->tile_y;
    }
}

void map_tiles_set_position(map_tiles_handle_t handle, int tile_x, int tile_y)
{
    if (!handle || !handle->initialized) {
        return;
    }

    handle->tile_x = tile_x;
    handle->tile_y = tile_y;
}

void map_tiles_get_marker_offset(map_tiles_handle_t handle, int *offset_x, int *offset_y)
{
    if (!handle || !handle->initialized) {
        return;
    }

    if (offset_x) {
        *offset_x = handle->marker_offset_x;
    }
    if (offset_y) {
        *offset_y = handle->marker_offset_y;
    }
}

void map_tiles_set_marker_offset(map_tiles_handle_t handle, int offset_x, int offset_y)
{
    if (!handle || !handle->initialized) {
        return;
    }

    handle->marker_offset_x = offset_x;
    handle->marker_offset_y = offset_y;
}

void map_tiles_set_loading_error(map_tiles_handle_t handle, bool error)
{
    if (!handle || !handle->initialized) {
        return;
    }

    handle->tile_loading_error = error;
}

bool map_tiles_has_loading_error(map_tiles_handle_t handle)
{
    if (!handle || !handle->initialized) {
        return true;
    }

    return handle->tile_loading_error;
}

void map_tiles_cleanup(map_tiles_handle_t handle)
{
    if (!handle) {
        return;
    }

    if (handle->initialized) {
        handle->initialized = false;
    }

    if (handle->base_path) {
        lv_free(handle->base_path);
    }
    for (int i = 0; i < handle->tile_type_count; i++) {
        if (handle->tile_folders[i]) {
            lv_free(handle->tile_folders[i]);
        }
    }
    lv_free(handle);
}

void map_tiles_get_grid_size(map_tiles_handle_t handle, int *cols, int *rows)
{
    if (!handle || !handle->initialized || !cols || !rows) {
        if (cols) {
            *cols = 0;
        }
        if (rows) {
            *rows = 0;
        }
        return;
    }

    *cols = handle->grid_cols;
    *rows = handle->grid_rows;
}

int map_tiles_get_tile_count(map_tiles_handle_t handle)
{
    if (!handle || !handle->initialized) {
        return 0;
    }

    return handle->tile_count;
}

/* 运行时布局: 画布取当前显示分辨率, 瓦片矩阵按屏幕大小自动计算。
 * 取整后瓦片左上角的偏移在 [-255, 0], 所以 n 列要满足 n*256 >= 屏宽+255,
 * 即 n = ceil((屏宽 + 255) / 256), 任意像素相位都不会露出没瓦片的底色带。 */
static int s_screen_w = 0;
static int s_screen_h = 0;
int lt = 0;     /* 行数 (纵向瓦片数) */
int wt = 0;     /* 列数 (横向瓦片数) */
lv_obj_t *canvas2590;
map_tiles_handle_t map = NULL;
double center_lat = 38.0626;
double center_lon = -122.2211;
lv_point_t last_point;
double start_lat;
double start_lon;
bool fr = 1;

/* GPS 定位按钮相关状态 */
static lv_obj_t *gps_marker = NULL;        /* 当前位置圆点(lv_obj, 叠在箭头上) */
static lv_obj_t *gps_marker_tri = NULL;    /* 方向箭头实心三角形(lv_canvas, 在圆点之下) */
static lv_obj_t *gps_status_label = NULL;  /* 定位状态提示 */
static lv_timer_t *gps_locate_timer = NULL;
static lv_timer_t *gps_status_hide_timer = NULL;  /* 成功后自动隐藏提示的定时器 */
static uint32_t gps_locate_start_tick = 0;
static bool gps_inited = false;
static bool gps_located = false;
static double gps_located_lat = 0.0;
static double gps_located_lon = 0.0;

/* 导航中 GPS 跟踪定时器 (持续轮询, 驱动转向引导) */
static lv_timer_t *nav_track_timer = NULL;
static double nav_last_lat = 0.0;
static double nav_last_lon = 0.0;
static uint32_t nav_last_tick = 0;

/* 离线导航 (蓝牙 stream_media 下发) 数据: BT 线程写入, LVGL 线程读取 */
static int32_t s_off_start_lon_e6 = 0;
static int32_t s_off_start_lat_e6 = 0;
static int32_t s_off_end_lon_e6 = 0;
static int32_t s_off_end_lat_e6 = 0;
static char s_off_start_name[64];
static char s_off_end_name[64];
static void map_offline_nav_rpc(void);

/* 模拟导航当前位置 (供地图拖动时刷新图标, 让图标钉在终点而非跟随手指) */
static bool sim_has_pos = false;
static double sim_cur_lat = 0.0;
static double sim_cur_lon = 0.0;
static int16_t sim_cur_heading = -1;

/* 地图中心锁定: 锁定后地图中心始终跟随 GPS/模拟位置 (默认开启) */
static bool center_lock = true;
static lv_obj_t *btn_center_lock = NULL;   /* 锁定按钮 */
static lv_obj_t *s_lock_body = NULL;       /* 锁体 (lv_obj) */
static lv_obj_t *s_lock_shackle = NULL;    /* 锁梁 (lv_line) */

/* 顶层按钮指针 (挂在 lv_scr_act 上, 销毁地图时一并删除) */
static lv_obj_t *btn0 = NULL;              /* 占位按钮 */
static lv_obj_t *btn_zoom_minus = NULL;    /* - */
static lv_obj_t *btn_zoom_plus = NULL;     /* + */
static lv_obj_t *btn_nav = NULL;           /* 导航面板 */
static lv_obj_t *btn_gps = NULL;           /* GPS 定位 */
static lv_obj_t *btn_simple = NULL;        /* 简化图层开关 (默认按下) */
static lv_obj_t *s_simple_label = NULL;    /* 简化按钮文字 (开关状态用颜色区分) */
static lv_obj_t *btn_labels = NULL;        /* 文字标注开关 */
static lv_obj_t *s_labels_btn_text = NULL; /* 标注按钮文字 */
static lv_obj_t *btn_destroy = NULL;       /* 销毁地图 */
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
static lv_obj_t *btn_heading_up = NULL;    /* 车头朝上开关 (矢量地图专用, 暂为占位) */
#endif

/* 地图视觉旋转角(度, 顺时针为正), 0=北朝上。
 * 栅格地图沿用原来的行为: 锁定时 -前进方向, 车头朝上;
 * 矢量地图锁定按钮只管中心跟随, 车头朝上由 - 旁边的单独按钮控制
 * (目前还没实现), 所以矢量地图里这个角度恒为 0。 */
static double map_rotation_deg = 0.0;

static void map_center_on(double lat, double lon);
static void center_lock_btn_cb(lv_event_t *e);
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
static void simple_toggle_cb(lv_event_t *e);
static void labels_toggle_cb(lv_event_t *e);
static void heading_up_btn_cb(lv_event_t *e);
#endif

void map_zoom_minus_show1(lv_event_t *e)
{
    map_zoom_minus_show();
}
void map_zoom_plus_show1(lv_event_t *e)
{
    map_zoom_plus_show();
}

static void gps_locate_btn_cb(lv_event_t *e);
static void gps_marker_refresh(void);
static void gps_show_status(const char *text);
static void gps_marker_set_pos(double lat, double lon, int16_t heading_deg);
static void nav_track_timer_cb(lv_timer_t *timer);
static bool nav_start_common(double slat, double slon, double elat, double elon);

typedef struct {
    lv_obj_t *obj;
    int tile_x;
    int tile_y;
    bool used;
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
#if MAP_VECTOR_CPU_RASTER
    /* CPU 光栅化结果: 256x256 RGB565 变量图源, 拖动时只搬这块内存 */
    lv_image_dsc_t img_dsc;
    uint16_t *pixels;
    int render_zoom;        /* 缓存对应的 zoom/瓦片, -1 = 未渲染 */
    int render_tile_x;
    int render_tile_y;
    bool render_simple;     /* 渲染时的简化图层开关 */
    bool rendered;
    bool has_svg;
#endif
    int label_zoom;     /* zoom the cached labels belong to; -1 = not loaded */
    int label_tile_x;   /* tile the cached labels belong to */
    int label_tile_y;
    uint8_t label_count;
    map_vector_label_t labels[MAP_LABEL_MAX_PER_TILE];
#endif
} tile_node_t;
/* 瓦片节点数组, map_init() 里按实际网格大小分配 (见 map_grid_count) */
tile_node_t *node = NULL;
int start_touch_x;
int start_touch_y;
int cam_x = 0;
int cam_y = 0;
int cam_x_start;
int cam_y_start;
int tx, ty;
int zoom0;          /* 当前缩放级别, map_show() 里更新, 标注定位也用它 */
int center_offsetx;
int center_offsety;

/* 导航输入面板 */
static lv_obj_t *nav_panel = NULL;
static lv_obj_t *ta_start_lat, *ta_start_lon;
static lv_obj_t *ta_end_lat, *ta_end_lon;
static lv_obj_t *kb = NULL;

/* n*256 必须 >= 屏长 + 255: 取整后瓦片偏移最坏是 -255, 这样任意
 * 拖动相位下屏幕边缘都不会露出没有瓦片的底色带。 */
static int map_grid_count(int screen_len, int max_count)
{
    int n = (screen_len + 2 * MAP_TILES_TILE_SIZE - 2) / MAP_TILES_TILE_SIZE;

    if (n < 2) {
        n = 2;
    }
    if (n > max_count) {
        n = max_count;
    }
    return n;
}

tile_node_t *find_node(int tx, int ty)
{
    for (int i = 0; i < lt * wt; i++) {
        if (node[i].tile_x == tx && node[i].tile_y == ty) {
            return &node[i];
        }
    }
    return NULL;
}
tile_node_t *find_unused()
{
    for (int i = 0; i < lt * wt; i++) {
        if (node[i].used == false) {
            return &node[i];
        }
    }
    return NULL;
}

/* 释放所有瓦片画布 (CPU 光栅化配置下每块节点占用一块 128KB PSRAM) */
static void map_tiles_node_buffers_free(void)
{
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR && MAP_VECTOR_CPU_RASTER
    if (node != NULL) {
        for (int i = 0; i < lt * wt; i++) {
            if (node[i].pixels != NULL) {
                lv_free(node[i].pixels);
                node[i].pixels = NULL;
                node[i].img_dsc.data = NULL;
                node[i].img_dsc.data_size = 0;
            }
        }
    }
#endif
}

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR && MAP_VECTOR_CPU_RASTER
/*
 * CPU 光栅化一张瓦片 (AC792 方案)。
 *
 * 同一块瓦片同一 zoom、同一简化开关只渲染一次: 拖动/刷新时瓦片对象只是
 * 被移动, 不再重新读 SD、解析 SVG 或提交 GPU 矢量任务。返回该瓦片在 bin
 * 里是否有实际数据 (用于统计)。
 */
static bool map_tile_render_cpu(tile_node_t *p, int zoom, int tile_x, int tile_y)
{
    map_svg_canvas_t canvas;
    bool simple = map_vector_get_simple_mode();
    bool has_svg = false;

    if (p == NULL || p->pixels == NULL) {
        return false;
    }

    if (p->rendered && p->render_zoom == zoom &&
        p->render_tile_x == tile_x && p->render_tile_y == tile_y &&
        p->render_simple == simple) {
        return p->has_svg;
    }

    canvas.pixels = p->pixels;
    canvas.width = MAP_TILES_TILE_SIZE;
    canvas.height = MAP_TILES_TILE_SIZE;

    /* 瓦片本身不带整块底色, 这里先铺底, 保证接缝处颜色一致 */
    map_svg_canvas_fill(&canvas, MAP_BASE_FILL_COLOR);

    if (zoom >= 0 && tile_x >= 0 && tile_y >= 0) {
        uint32_t len = 0;
        const char *svg = map_vector_read_tile((uint32_t)zoom, (uint32_t)tile_x,
                                               (uint32_t)tile_y, simple, &len);

        if (svg != NULL && len > 0) {
            map_svg_render(&canvas, svg, len);
            has_svg = true;
        }
    }

    p->render_zoom = zoom;
    p->render_tile_x = tile_x;
    p->render_tile_y = tile_y;
    p->render_simple = simple;
    p->rendered = true;
    p->has_svg = has_svg;

    if (p->obj != NULL) {
        lv_obj_invalidate(p->obj);
    }
    return has_svg;
}
#endif /* MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR && MAP_VECTOR_CPU_RASTER */

/* 绕屏幕中心做视觉顺时针旋转 (与 lv_image_set_rotation 的正方向一致) */
static void map_screen_rotate(int x, int y, int *rx, int *ry)
{
    if (map_rotation_deg == 0.0) {
        *rx = x;
        *ry = y;
        return;
    }
    double cx = s_screen_w / 2.0;
    double cy = s_screen_h / 2.0;
    double rad = map_rotation_deg * M_PI / 180.0;
    double dx = x - cx;
    double dy = y - cy;
    double c = cos(rad);
    double s = sin(rad);
    *rx = (int)(cx + dx * c - dy * s);
    *ry = (int)(cy + dx * s + dy * c);
}

/* 摆放一块瓦片: 瓦片中心绕屏幕中心旋转, 瓦片自身旋转同角度 */
static void map_tile_place(lv_obj_t *img, int top_x, int top_y)
{
    int cxp = top_x + 128;
    int cyp = top_y + 128;
    int rx, ry;
    map_screen_rotate(cxp, cyp, &rx, &ry);
    lv_image_set_rotation(img, (int32_t)(map_rotation_deg * 10.0));
    lv_obj_set_pos(img, rx - 128, ry - 128);
}

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
/*
 * 文字标注
 *
 * 名字不从瓦片 SVG 里画: 这个 lv_svg 的文字渲染要求工程注册 get_font_path
 * HAL, 本工程没有注册, 瓦片里的 <text> 会被静默跳过。所以 osm_to_bin.py 把
 * 标注单独打包, 这里用 LVGL label 画在地图上层: 文字始终水平, 不会被瓦片
 * 边界裁断, 平移/缩放/旋转时只要重新算屏幕坐标。
 */
static lv_obj_t *s_label_pool[MAP_LABEL_POOL_SIZE];
static uint8_t s_label_pool_kind[MAP_LABEL_POOL_SIZE];
static lv_area_t s_label_placed[MAP_LABEL_POOL_SIZE];
static bool s_labels_visible = true;                 /* 标注默认显示 */
static const lv_font_t *s_label_font_big = NULL;     /* 地名 */
static const lv_font_t *s_label_font_small = NULL;   /* 其他标注 */
static uint32_t s_label_font_next_try = 0;
static uint8_t s_label_font_tries = 0;

/* 拖动中的“先挪后补”快速路径: 只挪已缓存的瓦片, 停手 MAP_SETTLE_MS 后
 * 再补齐新瓦片 (读 SD + SVG 光栅化) 和重新排版标注。
 * 开关/延迟见 map_tiles.h 的 MAP_DRAG_SETTLE / MAP_SETTLE_MS。 */
static lv_timer_t *s_settle_timer = NULL;
static void map_labels_pan(int dx, int dy);

/* 字体懒加载: SD 卡可能在 UI 创建之后才挂载, 失败时隔 2 秒重试几次 */
static void map_labels_ensure_font(void)
{
    if (s_label_font_big != NULL && s_label_font_small != NULL) {
        return;
    }
    if (s_label_font_tries >= MAP_LABEL_FONT_MAX_TRIES) {
        return;
    }
    if (s_label_font_next_try != 0 && lv_tick_get() < s_label_font_next_try) {
        return;
    }
    s_label_font_next_try = lv_tick_get() + MAP_LABEL_FONT_RETRY_MS;
    s_label_font_tries++;

    if (s_label_font_big == NULL) {
        s_label_font_big = lv_freetype_font_create(
                               MAP_LABEL_FONT_PATH,
                               LV_FREETYPE_FONT_RENDER_MODE_BITMAP,
                               MAP_LABEL_FONT_BIG,
                               LV_FREETYPE_FONT_STYLE_NORMAL);
    }
    if (s_label_font_small == NULL) {
        s_label_font_small = lv_freetype_font_create(
                                 MAP_LABEL_FONT_PATH,
                                 LV_FREETYPE_FONT_RENDER_MODE_BITMAP,
                                 MAP_LABEL_FONT_SMALL,
                                 LV_FREETYPE_FONT_STYLE_NORMAL);
    }

    if (s_label_font_big != NULL && s_label_font_small != NULL) {
        printf("map: label font loaded: %s\n", MAP_LABEL_FONT_PATH);
    } else if (s_label_font_tries >= MAP_LABEL_FONT_MAX_TRIES) {
        printf("map: label font %s unavailable, only ASCII names show\n",
               MAP_LABEL_FONT_PATH);
    }
}

static const lv_font_t *map_label_font(uint8_t kind)
{
    if (kind == MAP_VECTOR_LABEL_PLACE) {
        return s_label_font_big != NULL ? s_label_font_big
               : &lv_font_montserrat_14;
    }
    return s_label_font_small != NULL ? s_label_font_small
           : &lv_font_montserrat_12;
}

static uint32_t map_label_color(uint8_t kind)
{
    switch (kind) {
    case MAP_VECTOR_LABEL_WATER:
        return 0x1a5c9e;
    case MAP_VECTOR_LABEL_GREEN:
        return 0x2c6b2c;
    case MAP_VECTOR_LABEL_ROAD_MINOR:
        return 0x555555;
    case MAP_VECTOR_LABEL_BUILDING:
        return 0x5c5c5c;
    case MAP_VECTOR_LABEL_PLACE:
        return 0x1b1b1b;
    default:
        return 0x333333;
    }
}

/* 估算文字宽度: 拉丁字符按 0.55 em, 中日韩全角按 1 em */
static int map_label_text_width(const char *text, uint8_t len, int font_size)
{
    const unsigned char *p = (const unsigned char *)text;
    const unsigned char *end = p + len;
    int width = 0;

    while (p < end && *p != '\0') {
        int step = 1;

        if (*p < 0x80) {
            width += (font_size * 55) / 100;
        } else {
            if ((*p & 0xE0) == 0xC0) {
                step = 2;
            } else if ((*p & 0xF0) == 0xE0) {
                step = 3;
            } else {
                step = 4;
            }
            width += font_size;
        }
        p += step;
    }
    return width;
}

static void map_labels_create(void)
{
    for (int i = 0; i < MAP_LABEL_POOL_SIZE; i++) {
        lv_obj_t *label = lv_label_create(canvas2590);

        lv_label_set_text(label, "");
        lv_obj_set_style_pad_all(label, 0, 0);
        lv_obj_set_style_border_width(label, 0, 0);
        lv_obj_set_style_bg_opa(label, LV_OPA_TRANSP, 0);
        /* 白描边 + 深色字: 在绿地/水面/道路上都能看清, 又不像色块那样挡地图 */
        lv_obj_set_style_text_outline_stroke_color(label,
                lv_color_hex(0xffffff), 0);
        lv_obj_set_style_text_outline_stroke_opa(label, LV_OPA_COVER, 0);
        lv_obj_set_style_text_outline_stroke_width(label, 2, 0);
        lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(label, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);

        s_label_pool[i] = label;
        s_label_pool_kind[i] = 0xFF;
    }
}

static void map_labels_free(void)
{
    for (int i = 0; i < MAP_LABEL_POOL_SIZE; i++) {
        s_label_pool[i] = NULL;
        s_label_pool_kind[i] = 0xFF;
    }
    if (s_label_font_big != NULL) {
        lv_freetype_font_delete((lv_font_t *)s_label_font_big);
        s_label_font_big = NULL;
    }
    if (s_label_font_small != NULL) {
        lv_freetype_font_delete((lv_font_t *)s_label_font_small);
        s_label_font_small = NULL;
    }
    s_label_font_next_try = 0;
    s_label_font_tries = 0;
}

static bool map_label_overlaps(const lv_area_t *box, int count)
{
    for (int i = 0; i < count; i++) {
        if (!(box->x2 < s_label_placed[i].x1 ||
              box->x1 > s_label_placed[i].x2 ||
              box->y2 < s_label_placed[i].y1 ||
              box->y1 > s_label_placed[i].y2)) {
            return true;
        }
    }
    return false;
}

/* 取一张瓦片的标注; 同一张瓦片同一缩放级别只读一次 SD 卡 */
static void map_tile_load_labels(tile_node_t *p, int zoom)
{
    if (p->label_zoom == zoom &&
        p->label_tile_x == p->tile_x &&
        p->label_tile_y == p->tile_y) {
        return;
    }
    p->label_zoom = zoom;
    p->label_tile_x = p->tile_x;
    p->label_tile_y = p->tile_y;
    p->label_count = 0;

    if (zoom < 0 || p->tile_x < 0 || p->tile_y < 0) {
        return;
    }

    p->label_count = (uint8_t)map_vector_get_tile_labels(
                         (uint32_t)zoom, (uint32_t)p->tile_x,
                         (uint32_t)p->tile_y, p->labels,
                         MAP_LABEL_MAX_PER_TILE);
}

/* 按当前相机重新摆放标注: 优先级高的先放, 重叠的丢弃 */
static void map_labels_update(void)
{
    int placed = 0;
    double world_scale;
    double origin_x;
    double origin_y;

    for (int i = 0; i < MAP_LABEL_POOL_SIZE; i++) {
        if (s_label_pool[i] != NULL) {
            lv_obj_add_flag(s_label_pool[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (!s_labels_visible) {
        return;     /* 按钮关掉标注: 藏着就够了, 不用再算位置 */
    }

    if (zoom0 <= 0) {
        return;
    }

    map_labels_ensure_font();

    world_scale = 256.0 * (double)(1u << zoom0);
    origin_x = (double)tx * 256.0;
    origin_y = (double)ty * 256.0;

    /* kind 从小到大就是显示优先级, 分种类处理省掉一次排序 */
    for (uint8_t kind = MAP_VECTOR_LABEL_PLACE;
         kind <= MAP_VECTOR_LABEL_BUILDING && placed < MAP_LABEL_POOL_SIZE;
         kind++) {

        for (int n = 0; n < lt * wt && placed < MAP_LABEL_POOL_SIZE; n++) {
            tile_node_t *p = &node[n];

            for (uint8_t k = 0;
                 k < p->label_count && placed < MAP_LABEL_POOL_SIZE;
                 k++) {
                const map_vector_label_t *label = &p->labels[k];
                const lv_font_t *font;
                lv_area_t box;
                lv_obj_t *obj;
                int font_size;
                int width;
                int height;
                int sx;
                int sy;

                if (label->kind != kind) {
                    continue;
                }

                sx = (int)((double)label->world_x / 4294967296.0
                           * world_scale - origin_x + cam_x);
                sy = (int)((double)label->world_y / 4294967296.0
                           * world_scale - origin_y + cam_y);

                /* 文字方向保持水平, 只旋转锚点位置(和瓦片旋转一致) */
                map_screen_rotate(sx, sy, &sx, &sy);

                if (sx < 0 || sx >= s_screen_w ||
                    sy < 0 || sy >= s_screen_h) {
                    continue;
                }

                font = map_label_font(kind);
                font_size = (kind == MAP_VECTOR_LABEL_PLACE)
                            ? MAP_LABEL_FONT_BIG : MAP_LABEL_FONT_SMALL;
                width = map_label_text_width(label->text, label->text_len,
                                             font_size);
                height = lv_font_get_line_height(font);

                box.x1 = sx - width / 2;
                box.y1 = sy - height / 2;
                box.x2 = box.x1 + width;
                box.y2 = box.y1 + height;

                if (box.x2 < 0 || box.x1 >= s_screen_w ||
                    box.y2 < 0 || box.y1 >= s_screen_h) {
                    continue;
                }
                if (map_label_overlaps(&box, placed)) {
                    continue;
                }

                obj = s_label_pool[placed];
                if (strcmp(lv_label_get_text(obj), label->text) != 0) {
                    lv_label_set_text(obj, label->text);
                }
                if (s_label_pool_kind[placed] != kind) {
                    lv_obj_set_style_text_font(obj, font, 0);
                    lv_obj_set_style_text_color(
                        obj, lv_color_hex(map_label_color(kind)), 0);
                    s_label_pool_kind[placed] = kind;
                }
                lv_obj_set_pos(obj, box.x1, box.y1);
                lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);

                s_label_placed[placed] = box;
                placed++;
            }
        }
    }
}

/* 拖动中把已摆放的标注按地图位移同步平移: 文字跟着地图走, 滚出视口的
 * 对象由 LVGL 自动裁剪, 不需要重排; 新进入视口的标注等停手后的
 * map_labels_update() 补上。矢量地图 rotation 恒为 0, 直接平移即可。 */
static void map_labels_pan(int dx, int dy)
{
    if (dx == 0 && dy == 0) {
        return;
    }

    for (int i = 0; i < MAP_LABEL_POOL_SIZE; i++) {
        lv_obj_t *obj = s_label_pool[i];

        if (obj == NULL || lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) {
            continue;
        }
        lv_obj_set_pos(obj,
                       lv_obj_get_x(obj) + dx,
                       lv_obj_get_y(obj) + dy);
    }
}
#endif /* MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR */

void map_update_view()
{
    int tile_size = MAP_TILES_TILE_SIZE;
    tile_node_t *p;
    int start_tile_x = (int)floor((double) - cam_x / tile_size);
    int start_tile_y = (int)floor((double) - cam_y / tile_size);
    int offset_x = cam_x - (-start_tile_x) * tile_size;
    int offset_y = cam_y - (-start_tile_y) * tile_size;

    if (node == NULL) {
        return;
    }

    for (int i = 0; i < lt * wt; i++) {
        node[i].used = false;
    }
    for (int y = 0; y < lt; y++) {
        for (int x = 0; x < wt; x++) {
            int tile_x = tx + start_tile_x + x;
            int tile_y = ty + start_tile_y + y;
            p = find_node(tile_x, tile_y);
            if (p != NULL) {
                p->used = true;
                lv_obj_clear_flag(p->obj, LV_OBJ_FLAG_HIDDEN);
                map_tile_place(p->obj, x * tile_size + offset_x, y * tile_size + offset_y);
            }
        }
    }
    for (int y = 0; y < lt; y++) {
        for (int x = 0; x < wt; x++) {
            int tile_x = tx + start_tile_x + x;
            int tile_y = ty + start_tile_y + y;
            p = find_node(tile_x, tile_y);
            if (p == NULL) {
                p = find_unused();
                if (p == NULL) {
                    break;
                }
                p->tile_x = tile_x;
                p->tile_y = tile_y;
                p->used = true;
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR && MAP_VECTOR_CPU_RASTER
                map_tile_render_cpu(p, zoom0, tile_x, tile_y);
#else
                char path[256];
                bool has_tile = map_tiles_get_tile_path(map, tile_x, tile_y,
                                                        path, sizeof(path));
                lv_image_set_src(p->obj, has_tile ? path : NULL);
#endif
                lv_obj_clear_flag(p->obj, LV_OBJ_FLAG_HIDDEN);
                map_tile_place(p->obj, x * tile_size + offset_x, y * tile_size + offset_y);
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
                map_tile_load_labels(p, zoom0);
#endif
            }
        }
    }
    map_route_update();
    gps_marker_refresh();
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    map_labels_update();
#endif
    //lv_timer_handler();  // 跑一帧，触发渲染 → 解码 → 写入缓存
    //psram_heap_stats();
    //lv_image_cache_print_usage();
}

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
/* 拖动中的快速路径: 只把已在缓存里的瓦片挪到新位置, 并隐藏滚出视口的旧
 * 瓦片。新瓦片的加载 (读 SD + SVG 光栅化) 和标注重排开销大, 留到停手后的
 * settle 里做; 已有标注在 map_touch_update() 里跟着平移, 拖动中不会消失。 */
static void map_update_view_move(void)
{
    const int tile_size = MAP_TILES_TILE_SIZE;
    int start_tile_x = (int)floor((double) - cam_x / tile_size);
    int start_tile_y = (int)floor((double) - cam_y / tile_size);
    int offset_x = cam_x - (-start_tile_x) * tile_size;
    int offset_y = cam_y - (-start_tile_y) * tile_size;

    if (node == NULL) {
        return;
    }

    for (int i = 0; i < lt * wt; i++) {
        node[i].used = false;
    }

    for (int y = 0; y < lt; y++) {
        for (int x = 0; x < wt; x++) {
            int tile_x = tx + start_tile_x + x;
            int tile_y = ty + start_tile_y + y;
            tile_node_t *p = find_node(tile_x, tile_y);

            if (p != NULL && p->obj != NULL) {
                p->used = true;
                lv_obj_clear_flag(p->obj, LV_OBJ_FLAG_HIDDEN);
                map_tile_place(p->obj, x * tile_size + offset_x,
                               y * tile_size + offset_y);
            }
        }
    }

    /* 没有缓存内容的格子先露出画布底色, 旧对象隐藏以免残留旧内容 */
    for (int i = 0; i < lt * wt; i++) {
        if (!node[i].used && node[i].obj != NULL) {
            lv_obj_add_flag(node[i].obj, LV_OBJ_FLAG_HIDDEN);
        }
    }

    /* 路线/定位图标按新相机重算, 否则会落后于手指; 两者开销远小于瓦片加载 */
    map_route_update();
    gps_marker_refresh();
}

/* 停手后补齐新瓦片与标注 */
static void map_view_settle_cb(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    if (s_settle_timer != NULL) {
        lv_timer_pause(s_settle_timer);
    }
    map_update_view();
}

static void map_view_schedule_settle(void)
{
    if (s_settle_timer == NULL) {
        s_settle_timer = lv_timer_create(map_view_settle_cb, MAP_SETTLE_MS, NULL);
        if (s_settle_timer != NULL) {
            lv_timer_pause(s_settle_timer);
        }
    }
    if (s_settle_timer != NULL) {
        lv_timer_reset(s_settle_timer);
        lv_timer_resume(s_settle_timer);
    }
}
#endif /* MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR */

/* 地图中心锁定: 将指定经纬度平移到屏幕中心 (不重新加载瓦片) */
static void map_center_on(double lat, double lon)
{
    double twx, twy;
    map_tiles_gps_to_tile_xy(map, lat, lon, &twx, &twy);
    double world_x = twx * 256.0;
    double world_y = twy * 256.0;
    double origin_x = (double)tx * 256.0;
    double origin_y = (double)ty * 256.0;
    cam_x = (int)(s_screen_w / 2.0 - (world_x - origin_x));
    cam_y = (int)(s_screen_h / 2.0 - (world_y - origin_y));
    map_update_view();
}

/* 锁梁顶点 (lv_line_set_points 只存指针, 必须用持久数组) */
static lv_point_precise_t lock_shackle_pts[4];

/* 锁定按钮: 点一下解锁(地图中心不再跟随), 再点一下重新锁定。
 * 用锁梁形状区分状态: 锁上=完整倒U, 解锁=左端翘起。
 * 栅格地图保持原行为: 锁定 = 中心跟随 + 车头朝上;
 * 矢量地图这里只管中心跟随, 车头朝上拆到 - 旁边的单独按钮。 */
static void center_lock_btn_cb(lv_event_t *e)
{
    (void)e;
    center_lock = !center_lock;

#if MAP_TILE_SOURCE != MAP_TILE_SOURCE_VECTOR
    if (!center_lock) {
        /* 解锁: 恢复北朝上 */
        map_rotation_deg = 0.0;
        map_update_view();
    }
#endif

    if (s_lock_shackle) {
        if (center_lock) {
            /* 锁上: 完整倒 U (相对锁图标容器 24x24) */
            lock_shackle_pts[0].x = 4;
            lock_shackle_pts[0].y = 9;
            lock_shackle_pts[1].x = 4;
            lock_shackle_pts[1].y = 1;
            lock_shackle_pts[2].x = 20;
            lock_shackle_pts[2].y = 1;
            lock_shackle_pts[3].x = 20;
            lock_shackle_pts[3].y = 9;
        } else {
            /* 解锁: 左端翘起 */
            lock_shackle_pts[0].x = 4;
            lock_shackle_pts[0].y = 2;
            lock_shackle_pts[1].x = 4;
            lock_shackle_pts[1].y = 1;
            lock_shackle_pts[2].x = 20;
            lock_shackle_pts[2].y = 1;
            lock_shackle_pts[3].x = 20;
            lock_shackle_pts[3].y = 9;
        }
        lv_line_set_points(s_lock_shackle, lock_shackle_pts, 4);
    }
}

/*
 * 销毁地图: 释放路线/道路缓存/map handle 及所有 LVGL 对象, 并重置状态。
 * 用于彻底卸载地图, 腾出 PSRAM/内存。
 */
void map_destroy(void)
{
    /* 1) 停掉所有定时器 */
    if (nav_track_timer) {
        lv_timer_del(nav_track_timer);
        nav_track_timer = NULL;
    }
    if (gps_locate_timer) {
        lv_timer_del(gps_locate_timer);
        gps_locate_timer = NULL;
    }
    if (gps_status_hide_timer) {
        lv_timer_del(gps_status_hide_timer);
        gps_status_hide_timer = NULL;
    }
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    if (s_settle_timer) {
        lv_timer_del(s_settle_timer);
        s_settle_timer = NULL;
    }
#endif

    /* 2) 释放路线显示 + 道路缓存 (graph tile / names / graph.dat / index) */
    map_route_clear();
    nav_guide_clear();
    map_route_free();

    /* 3) 释放地图 handle (base_path / tile_folders / handle) */
    if (map) {
        map_tiles_cleanup(map);
        map = NULL;
    }

    /* 4) 删除所有 LVGL 对象 (canvas 会递归删掉 img / nav_hud / gps 图标) */
    if (canvas2590) {
        lv_obj_del(canvas2590);
        canvas2590 = NULL;
    }
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    /* 标注对象随 canvas 一起删掉了, 这里只清指针并释放字体 */
    map_labels_free();
#endif
    /* 瓦片节点数组按运行时网格分配, 和地图一起释放 */
    if (node) {
        map_tiles_node_buffers_free();
        lv_free(node);
        node = NULL;
    }
    lt = 0;
    wt = 0;
    s_screen_w = 0;
    s_screen_h = 0;
    if (btn0)           {
        lv_obj_del(btn0);
        btn0 = NULL;
    }
    if (btn_zoom_minus) {
        lv_obj_del(btn_zoom_minus);
        btn_zoom_minus = NULL;
    }
    if (btn_zoom_plus)  {
        lv_obj_del(btn_zoom_plus);
        btn_zoom_plus = NULL;
    }
    if (btn_nav)        {
        lv_obj_del(btn_nav);
        btn_nav = NULL;
    }
    if (btn_gps)        {
        lv_obj_del(btn_gps);
        btn_gps = NULL;
    }
    if (btn_center_lock) {
        lv_obj_del(btn_center_lock);
        btn_center_lock = NULL;
    }
    if (btn_destroy)    {
        lv_obj_del(btn_destroy);
        btn_destroy = NULL;
    }
    if (btn_simple)     {
        lv_obj_del(btn_simple);
        btn_simple = NULL;
        s_simple_label = NULL;
    }
    if (btn_labels)     {
        lv_obj_del(btn_labels);
        btn_labels = NULL;
        s_labels_btn_text = NULL;
    }
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    if (btn_heading_up) {
        lv_obj_del(btn_heading_up);
        btn_heading_up = NULL;
    }
#endif
    if (nav_panel)      {
        lv_obj_del(nav_panel);
        nav_panel = NULL;
    }
    if (kb)             {
        lv_obj_del(kb);
        kb = NULL;
    }
    if (gps_status_label) {
        lv_obj_del(gps_status_label);
        gps_status_label = NULL;
    }

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    /* All image objects are gone now; release the index and unregister "V:" */
    if (s_vector_retry_timer) {
        lv_timer_del(s_vector_retry_timer);
        s_vector_retry_timer = NULL;
    }
    map_vector_deinit();
#endif

    /* 5) 重置状态, 便于再次 map_init */
    s_lock_body = NULL;
    s_lock_shackle = NULL;
    gps_marker = NULL;
    gps_marker_tri = NULL;
    fr = 1;                 /* 下次 map_show 重新加载路线 */
    center_lock = true;
    map_rotation_deg = 0.0;
    gps_inited = false;
    gps_located = false;
    sim_has_pos = false;
    nav_last_tick = 0;
    psram_heap_stats();
    printf("map: destroyed, memory released\n");
    sdmmc_dev_lowpower_disable("sd1", 0);
    printf("sd1的低功耗模式enable\n");
}

static void destroy_map_btn_cb(lv_event_t *e)
{
    (void)e;
    map_destroy();
}

void map_touch_begin(int x, int y)
{
    start_touch_x = x;
    start_touch_y = y;

    cam_x_start = cam_x;
    cam_y_start = cam_y;
}
void map_touch_update(int x, int y)
{
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    /* 标注按“本次事件相对上次”的位移平移, 先记住旧的 cam 值 */
    int prev_x = cam_x;
    int prev_y = cam_y;
#endif

    cam_x = cam_x_start + (x - start_touch_x);
    cam_y = cam_y_start + (y - start_touch_y);

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    if (MAP_DRAG_SETTLE && map_rotation_deg == 0.0) {
        /* 先挪后补: 只挪已缓存的瓦片保证跟手, 新瓦片/标注停手后补齐 */
        map_update_view_move();
        map_labels_pan(cam_x - prev_x, cam_y - prev_y);
        map_view_schedule_settle();
    } else {
        /* 有视觉旋转时标注/瓦片不按屏幕位移线性平移, 走完整刷新 */
        map_update_view();
    }
#else
    /* 栅格瓦片解码很便宜, 拖动时直接整屏刷新 */
    map_update_view();
#endif
}
static void touch_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    lv_event_code_t code = lv_event_get_code(e);
    lv_point_t point;
    lv_indev_get_point(lv_indev_get_act(), &point);
    switch (code) {
    case LV_EVENT_PRESSED:
        map_touch_begin(point.x, point.y);
        /* 仅当定位已结束(成功/超时)时, 拖动地图隐藏结果提示; 定位中保持显示 */
        if (!gps_locate_timer) {
            gps_show_status("");
        }
        break;
    case LV_EVENT_PRESSING:
        map_touch_update(point.x, point.y);
        break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
        /* 松手立即补齐新瓦片/标注, 不等 settle 定时器 */
        if (s_settle_timer != NULL) {
            lv_timer_pause(s_settle_timer);
        }
        map_update_view();
#endif
        break;
    default:
        break;
    }
}

/********************************************************
 * 导航面板 — 按钮回调
 ********************************************************/
static void nav_panel_show_cb(lv_event_t *e)
{
    if (nav_panel) {
        lv_obj_clear_flag(nav_panel, LV_OBJ_FLAG_HIDDEN);
        /* 移到最顶层 */
        lv_obj_move_foreground(nav_panel);
    }
}

/* 导航输入面板消息标签 */
static lv_obj_t *nav_msg = NULL;

static void nav_panel_hide_cb(lv_event_t *e)
{
    if (nav_panel) {
        lv_obj_add_flag(nav_panel, LV_OBJ_FLAG_HIDDEN);
    }
    if (kb) {
        lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
    }
    if (nav_msg) {
        lv_label_set_text(nav_msg, "");
    }
}

/* 验证坐标字符串: 数字/负号/小数点, 不允许 . 开头 */
static bool is_valid_coord(const char *s)
{
    if (!s || !*s) {
        return false;
    }
    /* 首字符必须是数字或负号, 不能是小数点 */
    if (*s != '-' && (*s < '0' || *s > '9')) {
        return false;
    }
    int dots = 0;
    bool has_digit = (*s >= '0' && *s <= '9');
    for (const char *p = s + 1; *p; p++) {
        if (*p >= '0' && *p <= '9') {
            has_digit = true;
            continue;
        }
        if (*p == '.') {
            if (++dots > 1) {
                return false;
            }
            continue;
        }
        return false;
    }
    return has_digit;
}

static void nav_start_cb(lv_event_t *e)
{
    const char *s1 = lv_textarea_get_text(ta_start_lat);
    const char *s2 = lv_textarea_get_text(ta_start_lon);
    const char *s3 = lv_textarea_get_text(ta_end_lat);
    const char *s4 = lv_textarea_get_text(ta_end_lon);

    /* 输入校验 */
    if (!is_valid_coord(s1) || !is_valid_coord(s2) ||
        !is_valid_coord(s3) || !is_valid_coord(s4)) {
        if (nav_msg) {
            lv_label_set_text(nav_msg, "Invalid input! Only: 0-9 . -");
        }
        return;
    }

    double slat = atof(s1);
    double slon = atof(s2);
    double elat = atof(s3);
    double elon = atof(s4);

    /* 范围校验: lat[-90, 90], lon[-180, 180] */
    if (slat < -90.0 || slat > 90.0 || elat < -90.0 || elat > 90.0) {
        if (nav_msg) {
            lv_label_set_text(nav_msg, "Latitude must be -90 ~ 90!");
        }
        return;
    }
    if (slon < -180.0 || slon > 180.0 || elon < -180.0 || elon > 180.0) {
        if (nav_msg) {
            lv_label_set_text(nav_msg, "Longitude must be -180 ~ 180!");
        }
        return;
    }

    printf("nav input: %.6f,%.6f -> %.6f,%.6f\n", slat, slon, elat, elon);

    /* 隐藏键盘, 面板保持显示直到导航完成 */
    if (kb) {
        lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
    }
    if (nav_msg) {
        lv_label_set_text(nav_msg, "Calculating...");
    }

    /* 强制刷新 UI 让提示文字先显示 */
    lv_refr_now(NULL);

    if (!nav_start_common(slat, slon, elat, elon)) {
        if (nav_msg) {
            if (map_route_is_timeout()) {
                lv_label_set_text(nav_msg, "Timeout! Route too long.");
            } else {
                lv_label_set_text(nav_msg, "Route failed! No path found.");
            }
        }
        return;
    }

    /* 导航成功 → 隐藏面板 */
    if (nav_panel) {
        lv_obj_add_flag(nav_panel, LV_OBJ_FLAG_HIDDEN);
    }
    if (nav_msg) {
        lv_label_set_text(nav_msg, "");
    }
}

/*
 * 导航启动公共流程: 清旧路线 -> 计算新路线 -> 建转向引导 -> 显示HUD -> 启动跟踪
 * 返回 false 表示路线规划失败(超时/无路径)。
 */
static bool nav_start_common(double slat, double slon, double elat, double elon)
{
    /* 清除旧路线, 并隐藏上一次的 HUD */
    map_route_clear();
    nav_guide_clear();
    nav_hud_hide();

    /* 停止上一次导航的 GPS 跟踪定时器 */
    if (nav_track_timer) {
        lv_timer_del(nav_track_timer);
        nav_track_timer = NULL;
    }

    /* 开始新导航 */
    if (!map_route_navigation(slat, slon, elat, elon)) {
        return false;
    }

    /* 预计算转向/里程, 并用路线起点立即算一次, 显示第一个转弯
     * (无需等 GPS/模拟推进到第一个点) */
    nav_guide_build();
    double first_lat, first_lon;
    if (map_route_get_point(0, &first_lat, &first_lon)) {
        nav_guide_update((int32_t)(first_lat * 10000000.0),
                         (int32_t)(first_lon * 10000000.0));
    }

    nav_guide_set_speed(NAV_GUIDE_SIM ? NAV_GUIDE_SIM_SPEED_KMH : 25);
    nav_hud_set_speed(NAV_GUIDE_SIM ? NAV_GUIDE_SIM_SPEED_KMH : 25);
    nav_hud_show();

#if NAV_GUIDE_SIM
    nav_guide_sim_reset();
#endif

    /* 启动 GPS 跟踪/模拟定时器 (持续轮询驱动转向引导) */
    if (!nav_track_timer) {
        if (!gps_inited) {
            gps_init();
            gps_inited = true;
        }
        nav_last_tick = 0;
        nav_track_timer = lv_timer_create(nav_track_timer_cb, GPS_POLL_INTERVAL_MS, NULL);
    }
    return true;
}

/* 离线导航实际执行 (运行于 LVGL 线程) */
static void map_offline_nav_rpc(void)
{
    double slat = s_off_start_lat_e6 / 1e6;
    double slon = s_off_start_lon_e6 / 1e6;
    double elat = s_off_end_lat_e6 / 1e6;
    double elon = s_off_end_lon_e6 / 1e6;

    printf("map: offline nav %.6f,%.6f -> %.6f,%.6f  \"%s\" -> \"%s\"\n",
           slat, slon, elat, elon, s_off_start_name, s_off_end_name);

    /* 地图上标出起终点名 */
    nav_hud_set_route_names(s_off_start_name, s_off_end_name);

    /* 隐藏面板并开始导航 */
    if (nav_panel) {
        lv_obj_add_flag(nav_panel, LV_OBJ_FLAG_HIDDEN);
    }
    if (nav_msg) {
        lv_label_set_text(nav_msg, "");
    }

    nav_start_common(slat, slon, elat, elon);
}

void map_offline_nav_start(int32_t start_lon_e6, int32_t start_lat_e6,
                           int32_t end_lon_e6, int32_t end_lat_e6,
                           const char *start_name, const char *end_name)
{
    /* BT 线程写入, LVGL 线程读取 */
    s_off_start_lon_e6 = start_lon_e6;
    s_off_start_lat_e6 = start_lat_e6;
    s_off_end_lon_e6 = end_lon_e6;
    s_off_end_lat_e6 = end_lat_e6;
    strncpy(s_off_start_name, start_name ? start_name : "", sizeof(s_off_start_name) - 1);
    s_off_start_name[sizeof(s_off_start_name) - 1] = '\0';
    strncpy(s_off_end_name, end_name ? end_name : "", sizeof(s_off_end_name) - 1);
    s_off_end_name[sizeof(s_off_end_name) - 1] = '\0';

    lvgl_rpc_post_func((void *)map_offline_nav_rpc, 0);
}

/*
 * 导航中 GPS 跟踪: 轮询定位 -> 估算车速 -> 更新转向引导
 * 模拟模式: 位置沿路线前进, 无需真实 GPS
 */
static void nav_track_timer_cb(lv_timer_t *timer)
{
    (void)timer;

#if NAV_GUIDE_SIM
    /* 模拟: 让当前位置图标沿路线走, 并驱动转向引导 */
    int32_t sim_lat, sim_lon;
    bool active = nav_guide_sim_tick(&sim_lat, &sim_lon);
    nav_hud_set_speed(NAV_GUIDE_SIM_SPEED_KMH);

    /* 记录模拟位置, 供地图拖动时刷新图标(钉在路线上, 不跟随手指) */
    sim_cur_lat = sim_lat / 10000000.0;
    sim_cur_lon = sim_lon / 10000000.0;
    sim_cur_heading = nav_guide_sim_heading();
    sim_has_pos = true;
    gps_marker_set_pos(sim_cur_lat, sim_cur_lon, sim_cur_heading);

    /* 地图中心跟随; 栅格地图锁定同时车头朝上, 矢量地图只锁定不旋转 */
    if (center_lock) {
#if MAP_TILE_SOURCE != MAP_TILE_SOURCE_VECTOR
        map_rotation_deg = -(double)sim_cur_heading;
#endif
        map_center_on(sim_cur_lat, sim_cur_lon);
    }

    if (!active) {
        return;   /* 已到终点, 停止推进(图标已钉在终点) */
    }
#else
    gps_poll();
    gps_data_t gps;
    gps_get_info(&gps);

    if (!gps.valid || gps.fix_mode <= 0) {
        return;   /* 无定位, 等下一轮 */
    }

    double lat = gps.latitude_e7 / 10000000.0;
    double lon = gps.longitude_e7 / 10000000.0;

    /* 由相邻两次定位估算车速 (km/h) + 前进方向 */
    uint32_t now = lv_tick_get();
    int16_t heading = -1;
    if (nav_last_tick != 0) {
        double dt = (double)(now - nav_last_tick) / 1000.0;
        if (dt > 0.0) {
            double cos_lat = cos(lat * M_PI / 180.0);
            double dx = (lat - nav_last_lat) * 111000.0;
            double dy = (lon - nav_last_lon) * 111000.0 * cos_lat;
            double dist_m = sqrt(dx * dx + dy * dy);
            uint16_t kmh = (uint16_t)(dist_m / dt * 3.6);
            if (kmh < 150) {   /* 过滤 GPS 跳变 */
                nav_guide_set_speed(kmh);
                nav_hud_set_speed(kmh);
            }
            if (dist_m > 0.5) {   /* 移动足够远才更新方向, 避免漂移 */
                double a = atan2(dx, dy) * 180.0 / M_PI;
                int r = (int)(a + (a >= 0 ? 0.5 : -0.5));
                if (r < 0) {
                    r += 360;
                }
                heading = (int16_t)r;
            }
        }
    }
    nav_last_lat = lat;
    nav_last_lon = lon;
    nav_last_tick = now;

    nav_guide_update(gps.latitude_e7, gps.longitude_e7);
    gps_marker_set_pos(lat, lon, heading);

    /* 地图中心跟随; 栅格地图锁定同时车头朝上, 矢量地图只锁定不旋转 */
    if (center_lock) {
#if MAP_TILE_SOURCE != MAP_TILE_SOURCE_VECTOR
        if (heading >= 0) {
            map_rotation_deg = -(double)heading;
        }
#endif
        map_center_on(lat, lon);
    }
#endif
}

/* 点击 textarea 时弹出键盘 */
static void ta_kb_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *ta = lv_event_get_target(e);

    if (code == LV_EVENT_SHORT_CLICKED) {
        if (kb) {
            lv_keyboard_set_textarea(kb, ta);
            lv_obj_clear_flag(kb, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(kb);
        }
    }
}

/* 键盘 ✓ 或点击外部时隐藏键盘 */
static void kb_ready_cb(lv_event_t *e)
{
    if (kb) {
        lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
    }
}

/* 辅助: 创建无滚动条的单行 textarea */
#define ROW_H 42

static lv_obj_t *nav_ta_create(lv_obj_t *parent)
{
    lv_obj_t *ta = lv_textarea_create(parent);
    lv_textarea_set_one_line(ta, true);
    lv_obj_set_scrollbar_mode(ta, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_size(ta, 180, ROW_H);
    lv_obj_add_event_cb(ta, ta_kb_event_cb, LV_EVENT_SHORT_CLICKED, NULL);
    return ta;
}

/* 统一按钮风格: 深灰半透明背景 + 圆角, 与提示框一致 */
static lv_obj_t *map_btn_create(lv_obj_t *parent, const char *text, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x333333), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_70, 0);
    lv_obj_set_style_radius(btn, 6, 0);
    lv_obj_set_size(btn, 50, 50);
    lv_obj_set_pos(btn, x, y);

    if (text) {
        lv_obj_t *label = lv_label_create(btn);
        lv_label_set_text(label, text);
        lv_obj_set_style_text_color(label, lv_color_hex(0xffffff), 0);
        lv_obj_center(label);
    }
    return btn;
}

void map_init()
{
    psram_heap_stats();
    sdmmc_dev_lowpower_disable("sd1", 1);
    printf("sd1的低功耗模式disable\n");

    /* 画布分辨率: MAP_SCREEN_WIDTH/HEIGHT > 0 时用宏值, 为 0 跟随当前显示器;
     * 瓦片矩阵按实际画布大小自动计算 */
    lv_display_t *disp = lv_display_get_default();
    int disp_w = (disp != NULL) ? lv_display_get_horizontal_resolution(disp) : 0;
    int disp_h = (disp != NULL) ? lv_display_get_vertical_resolution(disp) : 0;
    s_screen_w = (MAP_SCREEN_WIDTH > 0) ? MAP_SCREEN_WIDTH : disp_w;
    s_screen_h = (MAP_SCREEN_HEIGHT > 0) ? MAP_SCREEN_HEIGHT : disp_h;
    if (s_screen_w <= 0 || s_screen_h <= 0) {
        printf("map: no display and no MAP_SCREEN_WIDTH/HEIGHT\n");
        return;
    }
    /* 超过 9x9 网格能覆盖的边长时截断, 否则边缘会露底色 */
    int max_w = MAP_TILES_MAX_GRID_COLS * MAP_TILES_TILE_SIZE;
    int max_h = MAP_TILES_MAX_GRID_ROWS * MAP_TILES_TILE_SIZE;
    if (s_screen_w > max_w || s_screen_h > max_h) {
        printf("map: canvas %dx%d exceeds max %dx%d, clipped\n",
               s_screen_w, s_screen_h, max_w, max_h);
        if (s_screen_w > max_w) {
            s_screen_w = max_w;
        }
        if (s_screen_h > max_h) {
            s_screen_h = max_h;
        }
    }
    wt = map_grid_count(s_screen_w, MAP_TILES_MAX_GRID_COLS);
    lt = map_grid_count(s_screen_h, MAP_TILES_MAX_GRID_ROWS);
    printf("map: canvas %dx%d, grid %dx%d\n", s_screen_w, s_screen_h, wt, lt);
    if (node != NULL) {
        map_tiles_node_buffers_free();
        lv_free(node);
        node = NULL;
    }
    node = lv_calloc((size_t)lt * wt, sizeof(tile_node_t));
    if (node == NULL) {
        printf("map: tile node alloc %dx%d failed\n", wt, lt);
        s_screen_w = 0;
        s_screen_h = 0;
        lt = 0;
        wt = 0;
        return;
    }

    canvas2590 = lv_obj_create(lv_scr_act());
    lv_obj_clear_flag(canvas2590, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(lv_scr_act(), LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(canvas2590, s_screen_w, s_screen_h);
    lv_obj_set_pos(canvas2590, 0, 0);
    btn0 = map_btn_create(lv_scr_act(), NULL, -810, -490);
    btn_zoom_minus = map_btn_create(lv_scr_act(), "-", s_screen_w - 60, s_screen_h - 60);
    lv_obj_add_event_cb(btn_zoom_minus, map_zoom_minus_show1, LV_EVENT_SHORT_CLICKED, NULL);
    btn_zoom_plus = map_btn_create(lv_scr_act(), "+", s_screen_w - 60, s_screen_h - 120);
    lv_obj_add_event_cb(btn_zoom_plus, map_zoom_plus_show1, LV_EVENT_SHORT_CLICKED, NULL);

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    /* 车头朝上开关 ("-" 按钮左边, 矢量地图专用): 先占位, 功能后续实现 */
    btn_heading_up = map_btn_create(lv_scr_act(), LV_SYMBOL_UP,
                                    s_screen_w - 120, s_screen_h - 60);
    lv_obj_add_event_cb(btn_heading_up, heading_up_btn_cb, LV_EVENT_SHORT_CLICKED, NULL);
#endif

    /* 导航按钮 (在 + - 上面) */
    btn_nav = map_btn_create(lv_scr_act(), "N", s_screen_w - 60, s_screen_h - 180);
    lv_obj_add_event_cb(btn_nav, nav_panel_show_cb, LV_EVENT_SHORT_CLICKED, NULL);

    /* 定位按钮 (获取当前GPS位置, 作为默认导航起点) */
    btn_gps = map_btn_create(lv_scr_act(), LV_SYMBOL_GPS, s_screen_w - 60, s_screen_h - 240);
    lv_obj_add_event_cb(btn_gps, gps_locate_btn_cb, LV_EVENT_SHORT_CLICKED, NULL);

    /* 地图中心锁定按钮 (定位按钮上面, 风格同其他按钮, 锁体+锁梁图标区分状态) */
    btn_center_lock = lv_btn_create(lv_scr_act());
    lv_obj_set_style_border_width(btn_center_lock, 0, 0);
    lv_obj_set_style_shadow_width(btn_center_lock, 0, 0);
    lv_obj_set_style_bg_color(btn_center_lock, lv_color_hex(0x333333), 0);
    lv_obj_set_style_bg_opa(btn_center_lock, LV_OPA_70, 0);
    lv_obj_set_style_radius(btn_center_lock, 6, 0);
    lv_obj_set_size(btn_center_lock, 50, 50);
    lv_obj_set_pos(btn_center_lock, s_screen_w - 60, s_screen_h - 300);

    /* 锁图标容器: 透明, 精确居中到按钮, 锁体+锁梁都相对它定位 */
    lv_obj_t *lock_cont = lv_obj_create(btn_center_lock);
    lv_obj_set_size(lock_cont, 24, 24);
    lv_obj_set_style_pad_all(lock_cont, 0, 0);
    lv_obj_set_style_bg_opa(lock_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(lock_cont, 0, 0);
    lv_obj_set_style_shadow_width(lock_cont, 0, 0);
    lv_obj_clear_flag(lock_cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(lock_cont, LV_OBJ_FLAG_CLICKABLE);   /* 不拦截触摸, 让按钮收到点击 */
    lv_obj_center(lock_cont);

    /* 锁体: 白色圆角矩形 (相对容器) */
    s_lock_body = lv_obj_create(lock_cont);
    lv_obj_set_size(s_lock_body, 20, 14);
    lv_obj_set_pos(s_lock_body, 2, 9);
    lv_obj_set_style_radius(s_lock_body, 3, 0);
    lv_obj_set_style_bg_color(s_lock_body, lv_color_hex(0xffffff), 0);
    lv_obj_set_style_bg_opa(s_lock_body, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_lock_body, 0, 0);
    lv_obj_set_style_pad_all(s_lock_body, 0, 0);
    lv_obj_set_style_shadow_width(s_lock_body, 0, 0);
    lv_obj_clear_flag(s_lock_body, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(s_lock_body, LV_OBJ_FLAG_CLICKABLE);  /* 不拦截触摸, 让按钮收到点击 */

    /* 锁梁: 白色倒 U (默认锁上, 相对容器) */
    s_lock_shackle = lv_line_create(lock_cont);
    lv_obj_set_style_line_width(s_lock_shackle, 3, 0);
    lv_obj_set_style_line_rounded(s_lock_shackle, true, 0);
    lv_obj_set_style_line_color(s_lock_shackle, lv_color_hex(0xffffff), 0);
    lv_obj_set_style_pad_all(s_lock_shackle, 0, 0);
    lv_obj_set_pos(s_lock_shackle, 0, 0);
    lock_shackle_pts[0].x = 4;
    lock_shackle_pts[0].y = 9;
    lock_shackle_pts[1].x = 4;
    lock_shackle_pts[1].y = 1;
    lock_shackle_pts[2].x = 20;
    lock_shackle_pts[2].y = 1;
    lock_shackle_pts[3].x = 20;
    lock_shackle_pts[3].y = 9;
    lv_line_set_points(s_lock_shackle, lock_shackle_pts, 4);

    lv_obj_add_event_cb(btn_center_lock, center_lock_btn_cb, LV_EVENT_SHORT_CLICKED, NULL);

    /* 销毁地图按钮 (锁定按钮上面): 卸载地图并释放所有相关内存 */
    btn_destroy = map_btn_create(lv_scr_act(), LV_SYMBOL_CLOSE, s_screen_w - 60, s_screen_h - 360);
    lv_obj_add_event_cb(btn_destroy, destroy_map_btn_cb, LV_EVENT_SHORT_CLICKED, NULL);

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    /* 简化图层开关 (销毁按钮上面, 默认按下): 只解析海/水体/铁路/道路,
     * 其余图层的字节在驱动里直接跳过, 帧率明显更高 */
    btn_simple = map_btn_create(lv_scr_act(), "B", s_screen_w - 60, s_screen_h - 420);
    s_simple_label = lv_obj_get_child(btn_simple, 0);
    /* 白色 = 完整图层显示中, 灰色 = 已按下简化 (和 T 按钮同一套颜色约定) */
    lv_obj_set_style_text_color(s_simple_label,
                                lv_color_hex(map_vector_get_simple_mode() ? 0x777777 : 0xffffff), 0);
    lv_obj_add_event_cb(btn_simple, simple_toggle_cb, LV_EVENT_SHORT_CLICKED, NULL);

    /* 文字标注开关 (简化按钮上面): 默认开启, 关掉后地图只剩线条 */
    btn_labels = map_btn_create(lv_scr_act(), "T", s_screen_w - 60, s_screen_h - 480);
    s_labels_btn_text = lv_obj_get_child(btn_labels, 0);
    lv_obj_set_style_text_color(s_labels_btn_text,
                                lv_color_hex(s_labels_visible ? 0xffffff : 0x777777), 0);
    lv_obj_add_event_cb(btn_labels, labels_toggle_cb, LV_EVENT_SHORT_CLICKED, NULL);
#endif

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    /* Open the OSM tile store before the first lv_image_set_src() call.
     * A failure here leaves every tile blank, so make it visible in the log. */
    if (!map_vector_init(MAP_VECTOR_BIN_PATH)) {
        printf("map: vector store unavailable: %s, retrying\n",
               MAP_VECTOR_BIN_PATH);
        s_vector_retry_count = 0;
        if (s_vector_retry_timer == NULL) {
            s_vector_retry_timer = lv_timer_create(map_vector_retry_cb,
                                                   MAP_VECTOR_RETRY_MS, NULL);
        }
    }
#endif

    map_tiles_config_t cfg = {
        .base_path = "storage/sd1/C",
        .tile_folders = { "jlzip" },
        .tile_type_count = 1,
        .grid_cols = wt,
        .grid_rows = lt,
        .default_zoom = MAP_DEFAULT_ZOOM,
        .use_spiram = false,
        .default_tile_type = 0,
    };
    map = map_tiles_init(&cfg);
    lv_obj_add_event_cb(canvas2590, touch_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(canvas2590, touch_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(canvas2590, touch_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(canvas2590, touch_cb, LV_EVENT_PRESS_LOST, NULL);

    lv_obj_set_style_pad_all(canvas2590, 0, 0);
    lv_obj_set_style_border_width(canvas2590, 0, 0);
    lv_obj_set_style_radius(canvas2590, 0, 0);
    lv_obj_set_style_shadow_width(canvas2590, 0, 0);
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    /* 瓦片 SVG 不再带整块底色矩形, 由容器铺一次底色补上 */
    lv_obj_set_style_bg_color(canvas2590, lv_color_hex(MAP_BASE_FILL_COLOR), 0);
    lv_obj_set_style_bg_opa(canvas2590, LV_OPA_COVER, 0);
#else
    lv_obj_set_style_bg_opa(canvas2590, LV_OPA_TRANSP, 0);
#endif
    for (int i = 0; i < lt * wt; i++) {
        node[i].obj = lv_image_create(canvas2590);
        node[i].tile_x = -1;    /* 还没绑瓦片, map_show() 里赋真实坐标 */
        node[i].tile_y = -1;
        node[i].used = true;
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
        node[i].label_zoom = -1;
        node[i].label_count = 0;
#if MAP_VECTOR_CPU_RASTER
        /* 每块瓦片一张常驻 RGB565 画布 (256x256x2 = 128KB, PSRAM):
         * lv_malloc 在 LV_USE_STDLIB_MALLOC_FROM_PSRAM 下走 PSRAM 堆 */
        node[i].pixels = lv_malloc((size_t)MAP_TILES_TILE_SIZE *
                                   MAP_TILES_TILE_SIZE *
                                   MAP_TILES_BYTES_PER_PIXEL);
        node[i].render_zoom = -1;
        node[i].rendered = false;
        node[i].has_svg = false;
        if (node[i].pixels != NULL) {
            node[i].img_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
            node[i].img_dsc.header.cf = MAP_TILES_COLOR_FORMAT;
            node[i].img_dsc.header.flags = 0;
            node[i].img_dsc.header.w = MAP_TILES_TILE_SIZE;
            node[i].img_dsc.header.h = MAP_TILES_TILE_SIZE;
            node[i].img_dsc.header.stride = MAP_TILES_TILE_SIZE *
                                            MAP_TILES_BYTES_PER_PIXEL;
            node[i].img_dsc.data_size = (uint32_t)MAP_TILES_TILE_SIZE *
                                        MAP_TILES_TILE_SIZE *
                                        MAP_TILES_BYTES_PER_PIXEL;
            node[i].img_dsc.data = (const uint8_t *)node[i].pixels;
            lv_image_set_src(node[i].obj, &node[i].img_dsc);
        } else {
            printf("map: tile buffer alloc failed (%d)\n", i);
        }
#endif
#endif
    }
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    /* 标注画在瓦片上面, 必须紧跟瓦片对象创建 (HUD/路线之后创建会盖住标注) */
    s_labels_visible = true;    /* 每次进地图默认显示文字 */
    map_labels_create();
#endif
    /* ===== 导航 HUD (初始隐藏, 导航成功后显示) ===== */
    nav_hud_init(canvas2590);
    /* ===== 导航输入面板 (初始隐藏) ===== */
    nav_panel = lv_obj_create(lv_scr_act());
    lv_obj_set_size(nav_panel, 420, 420);
    lv_obj_set_pos(nav_panel, 10, 30);  /* 面板水平中心线(30+420/2=240)对齐地图水平中心线(480/2=240) */
    lv_obj_add_flag(nav_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_pad_all(nav_panel, 15, 0);
    lv_obj_clear_flag(nav_panel, LV_OBJ_FLAG_SCROLLABLE);
    /* 统一深灰半透明 + 圆角风格 */
    lv_obj_set_style_border_width(nav_panel, 0, 0);
    lv_obj_set_style_shadow_width(nav_panel, 0, 0);
    lv_obj_set_style_bg_color(nav_panel, lv_color_hex(0x333333), 0);
    lv_obj_set_style_bg_opa(nav_panel, LV_OPA_70, 0);
    lv_obj_set_style_radius(nav_panel, 6, 0);

    /* 标题 */
    lv_obj_t *nav_title = lv_label_create(nav_panel);
    lv_label_set_text(nav_title, "Navigation");
    lv_obj_set_style_text_font(nav_title, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(nav_title, lv_color_hex(0xffffff), 0);
    lv_obj_align(nav_title, LV_ALIGN_TOP_MID, 0, 5);

#define LABEL_W   95
#define ROW_GAP   45    /* 行间距 */
#define FIRST_Y   50    /* 第一行 y 偏移 */

    /* 起点纬度 */
    lv_obj_t *lb_slat = lv_label_create(nav_panel);
    lv_label_set_text(lb_slat, "Start Lat:");
    lv_obj_set_width(lb_slat, LABEL_W);
    lv_obj_set_style_text_align(lb_slat, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_color(lb_slat, lv_color_hex(0xffffff), 0);
    lv_obj_align(lb_slat, LV_ALIGN_TOP_LEFT, 5, FIRST_Y);
    ta_start_lat = nav_ta_create(nav_panel);
    lv_obj_align_to(ta_start_lat, lb_slat, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    lv_textarea_set_text(ta_start_lat, "");

    /* 起点经度 */
    lv_obj_t *lb_slon = lv_label_create(nav_panel);
    lv_label_set_text(lb_slon, "Start Lon:");
    lv_obj_set_width(lb_slon, LABEL_W);
    lv_obj_set_style_text_align(lb_slon, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_color(lb_slon, lv_color_hex(0xffffff), 0);
    lv_obj_align_to(lb_slon, lb_slat, LV_ALIGN_OUT_BOTTOM_LEFT, 0, ROW_GAP);
    ta_start_lon = nav_ta_create(nav_panel);
    lv_obj_align_to(ta_start_lon, lb_slon, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    lv_textarea_set_text(ta_start_lon, "");

    /* 终点纬度 */
    lv_obj_t *lb_elat = lv_label_create(nav_panel);
    lv_label_set_text(lb_elat, "End Lat:");
    lv_obj_set_width(lb_elat, LABEL_W);
    lv_obj_set_style_text_align(lb_elat, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_color(lb_elat, lv_color_hex(0xffffff), 0);
    lv_obj_align_to(lb_elat, lb_slon, LV_ALIGN_OUT_BOTTOM_LEFT, 0, ROW_GAP);
    ta_end_lat = nav_ta_create(nav_panel);
    lv_obj_align_to(ta_end_lat, lb_elat, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    lv_textarea_set_text(ta_end_lat, "");

    /* 终点经度 */
    lv_obj_t *lb_elon = lv_label_create(nav_panel);
    lv_label_set_text(lb_elon, "End Lon:");
    lv_obj_set_width(lb_elon, LABEL_W);
    lv_obj_set_style_text_align(lb_elon, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_color(lb_elon, lv_color_hex(0xffffff), 0);
    lv_obj_align_to(lb_elon, lb_elat, LV_ALIGN_OUT_BOTTOM_LEFT, 0, ROW_GAP);
    ta_end_lon = nav_ta_create(nav_panel);
    lv_obj_align_to(ta_end_lon, lb_elon, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    lv_textarea_set_text(ta_end_lon, "");

#undef LABEL_W
#undef ROW_GAP
#undef FIRST_Y

    /* 开始导航按钮 */
    lv_obj_t *btn_start = lv_btn_create(nav_panel);
    lv_obj_set_style_border_width(btn_start, 0, 0);
    lv_obj_set_style_shadow_width(btn_start, 0, 0);
    lv_obj_set_style_bg_color(btn_start, lv_color_hex(0x555555), 0);
    lv_obj_set_style_bg_opa(btn_start, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn_start, 6, 0);
    lv_obj_set_size(btn_start, 140, 44);
    lv_obj_align(btn_start, LV_ALIGN_BOTTOM_LEFT, 15, -20);
    lv_obj_t *lb_start = lv_label_create(btn_start);
    lv_label_set_text(lb_start, "Start");
    lv_obj_set_style_text_color(lb_start, lv_color_hex(0xffffff), 0);
    lv_obj_center(lb_start);
    lv_obj_add_event_cb(btn_start, nav_start_cb, LV_EVENT_SHORT_CLICKED, NULL);

    /* 取消按钮 */
    lv_obj_t *btn_cancel = lv_btn_create(nav_panel);
    lv_obj_set_style_border_width(btn_cancel, 0, 0);
    lv_obj_set_style_shadow_width(btn_cancel, 0, 0);
    lv_obj_set_style_bg_color(btn_cancel, lv_color_hex(0x555555), 0);
    lv_obj_set_style_bg_opa(btn_cancel, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn_cancel, 6, 0);
    lv_obj_set_size(btn_cancel, 140, 44);
    lv_obj_align(btn_cancel, LV_ALIGN_BOTTOM_RIGHT, -15, -20);
    lv_obj_t *lb_cancel = lv_label_create(btn_cancel);
    lv_label_set_text(lb_cancel, "Cancel");
    lv_obj_set_style_text_color(lb_cancel, lv_color_hex(0xffffff), 0);
    lv_obj_center(lb_cancel);
    lv_obj_add_event_cb(btn_cancel, nav_panel_hide_cb, LV_EVENT_SHORT_CLICKED, NULL);

    /* 消息标签 (放在按钮上方, 水平居中于面板) */
    nav_msg = lv_label_create(nav_panel);
    lv_obj_set_style_text_color(nav_msg, lv_color_hex(0xff4444), 0);
    lv_label_set_text(nav_msg, "");
    lv_obj_align(nav_msg, LV_ALIGN_BOTTOM_MID, 0, -90);

    /* 数字键盘 (底部, 初始隐藏) */
    kb = lv_keyboard_create(lv_scr_act());
    lv_obj_set_size(kb, 440, 180);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_NUMBER);
    lv_obj_add_event_cb(kb, kb_ready_cb, LV_EVENT_READY, NULL);
    lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);

    /* GPS定位状态提示标签 (初始隐藏) */
    gps_status_label = lv_label_create(lv_scr_act());
    lv_label_set_text(gps_status_label, "");
    lv_obj_set_width(gps_status_label, 200);
    lv_obj_set_style_text_align(gps_status_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(gps_status_label, lv_color_hex(0xffffff), 0);
    lv_obj_set_style_bg_color(gps_status_label, lv_color_hex(0x333333), 0);
    lv_obj_set_style_bg_opa(gps_status_label, LV_OPA_70, 0);
    lv_obj_set_style_pad_all(gps_status_label, 6, 0);
    lv_obj_set_style_radius(gps_status_label, 6, 0);
    lv_obj_add_flag(gps_status_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_align_to(gps_status_label, canvas2590, LV_ALIGN_TOP_MID, 0, 10);
}
void map_show(double center_lat, double center_lon, int zoom)
{
    if (canvas2590 == NULL || node == NULL || map == NULL) {
        return;
    }

    psram_heap_stats();
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    /* 重设视图时取消拖动留下的 settle, 避免它稍后再刷一遍 */
    if (s_settle_timer != NULL) {
        lv_timer_pause(s_settle_timer);
    }
#endif
    zoom = map_tiles_clamp_zoom(zoom);
    zoom0 = zoom;
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    s_view_lat = center_lat;
    s_view_lon = center_lon;
#endif
    lv_obj_set_pos(canvas2590, 0, 0);
    map_tiles_set_zoom(map, zoom);
    map_tiles_set_center_from_gps(map, center_lat, center_lon);
    map_tiles_get_position(map, &tx, &ty);
    int offset_x, offset_y;
    map_tiles_get_marker_offset(map, &offset_x, &offset_y);

    /*
     * 和 map_update_view() 用同一套 floor/offset 约定: 先按“目标点居中”
     * 算出 cam, 再由 cam 反算起始瓦片和像素偏移。以前这里直接用
     * (MAP_TILE_GRID_N / 2) 摆瓦片, 偶数网格时和 update_view() 差一格,
     * 首次拖动后瓦片会整体跳一下, 屏幕边缘还可能出现空带。
     */
    int tile_size = MAP_TILES_TILE_SIZE;
    cam_x = (int)(s_screen_w / 2.0 - (wt / 2) * tile_size) - offset_x;
    cam_y = (int)(s_screen_h / 2.0 - (lt / 2) * tile_size) - offset_y;
    center_offsetx = cam_x;
    center_offsety = cam_y;

    int start_tile_x = (int)floor((double) - cam_x / tile_size);
    int start_tile_y = (int)floor((double) - cam_y / tile_size);
    int pos_offset_x = cam_x - (-start_tile_x) * tile_size;
    int pos_offset_y = cam_y - (-start_tile_y) * tile_size;

    int index = 0;
    int loaded = 0;
    for (int y = 0; y < lt; y++) {
        for (int x = 0; x < wt; x++) {
            node[index].tile_x = tx + start_tile_x + x;
            node[index].tile_y = ty + start_tile_y + y;
            node[index].used = true;
            lv_obj_clear_flag(node[index].obj, LV_OBJ_FLAG_HIDDEN);
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR && MAP_VECTOR_CPU_RASTER
            /* CPU 光栅化: 每块瓦片最多渲染一次, 同视图重复调用 map_show
             * (例如 bin 重试成功后) 命中缓存, 不会重复读 SD */
            if (map_tile_render_cpu(&node[index], zoom,
                                    node[index].tile_x,
                                    node[index].tile_y)) {
                loaded++;
            }
#else
            char path[256];
            bool has_tile = map_tiles_get_tile_path(map, node[index].tile_x,
                                                    node[index].tile_y,
                                                    path, sizeof(path));
            if (has_tile) {
                loaded++;
            }
            lv_image_set_src(node[index].obj, has_tile ? path : NULL);
#endif
            index++;
        }
    }
    index = 0;
    for (int y = 0; y < lt; y++) {
        for (int x = 0; x < wt; x++) {
            map_tile_place(node[index].obj,
                           x * tile_size + pos_offset_x,
                           y * tile_size + pos_offset_y);
            index++;
        }
    }
    printf("tile offset: %d,%d\n", pos_offset_x, pos_offset_y);
    printf("map: zoom %d, %d/%d tiles (x %d..%d, y %d..%d)\n",
           zoom, loaded, lt * wt,
           tx + start_tile_x, tx + start_tile_x + wt - 1,
           ty + start_tile_y, ty + start_tile_y + lt - 1);
    if (fr) {
        map_route_load("storage/sd1/C/graph_tiles");
        map_route_init(canvas2590);
        fr = 0;
    } else {
        map_route_update();
    }
    gps_marker_refresh();
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
    /* 所有瓦片都换了, 重新取一遍标注再摆到屏幕上 */
    for (int i = 0; i < lt * wt; i++) {
        map_tile_load_labels(&node[i], zoom);
    }
    map_labels_update();
#endif
    //lv_timer_handler();  // 跑一帧，触发渲染 → 解码 → 写入缓存
    lv_image_cache_print_usage();
}
#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
static void map_vector_retry_cb(lv_timer_t *timer)
{
    if (map_vector_init(MAP_VECTOR_BIN_PATH)) {
        printf("map: vector store ready, zoom %u-%u\n",
               map_vector_get_min_zoom(), map_vector_get_max_zoom());
        s_vector_retry_timer = NULL;
        lv_timer_del(timer);
        map_show(s_view_lat, s_view_lon, zoom0);
        return;
    }

    if (++s_vector_retry_count >= MAP_VECTOR_RETRY_MAX) {
        printf("map: vector store still unavailable after %d tries\n",
               MAP_VECTOR_RETRY_MAX);
        s_vector_retry_timer = NULL;
        lv_timer_del(timer);
    }
}
#endif

void map_zoom_plus_show()
{
    if (zoom0 + 1 > 18) {
        printf("[map]now zoom:%d\n", zoom0);
        return;
    }
    printf("[map]now zoom:%d\n", zoom0 + 1);
    map_get_screen_center(&center_lat, &center_lon);
    map_show(center_lat, center_lon, zoom0 + 1);
}
void map_zoom_minus_show()
{
    if (zoom0 - 1 < 14) {
        printf("[map]now zoom:%d\n", zoom0);
        return;
    }
    printf("[map]now zoom:%d\n", zoom0 - 1);
    map_get_screen_center(&center_lat, &center_lon);
    map_show(center_lat, center_lon, zoom0 - 1);
}

#if MAP_TILE_SOURCE == MAP_TILE_SOURCE_VECTOR
/* 简化图层开关 (B): 按下时瓦片路径带 "s/" 前缀, 只保留海/水体/铁路/道路,
 * 其余图层由驱动跳过; map_show() 重新解码才会生效 */
static void simple_toggle_cb(lv_event_t *e)
{
    bool simple = !map_vector_get_simple_mode();
    double lat;
    double lon;

    (void)e;

    map_vector_set_simple_mode(simple);

    if (s_simple_label != NULL) {
        /* 白色 = 完整图层显示中, 灰色 = 已按下简化 */
        lv_obj_set_style_text_color(s_simple_label,
                                    lv_color_hex(simple ? 0x777777 : 0xffffff), 0);
    }

    map_get_screen_center(&lat, &lon);
    map_show(lat, lon, zoom0);
    printf("map: simple layers %s\n", simple ? "on" : "off");
}

/* 文字标注开关: 只决定要不要把 label 摆到屏幕上, 不需要重新加载瓦片 */
static void labels_toggle_cb(lv_event_t *e)
{
    (void)e;

    s_labels_visible = !s_labels_visible;

    if (s_labels_btn_text != NULL) {
        lv_obj_set_style_text_color(s_labels_btn_text,
                                    lv_color_hex(s_labels_visible ? 0xffffff : 0x777777), 0);
    }

    map_labels_update();
    printf("map: labels %s\n", s_labels_visible ? "on" : "off");
}

/* 车头朝上开关 ("-" 左边, 矢量地图专用): 目前只占位, 先空实现。
 * 后续在这里按 GPS 航向设置 map_rotation_deg 并刷新视图。 */
static void heading_up_btn_cb(lv_event_t *e)
{
    (void)e;
}
#endif
void map_get_screen_center(double *lat, double *lon)
{
    int start_tile_x = (int)floor((double) - cam_x / 256);
    int start_tile_y = (int)floor((double) - cam_y / 256);
    int offset_x = cam_x - (-start_tile_x) * 256;
    int offset_y = cam_y - (-start_tile_y) * 256;
    double tile_x = tx + start_tile_x + (s_screen_w / 2.0 - offset_x) / 256.0;
    double tile_y = ty + start_tile_y + (s_screen_h / 2.0 - offset_y) / 256.0;
    map_tiles_tile_xy_to_gps(map, tile_x, tile_y, lat, lon);
}
/* 屏幕坐标合理范围(像素)。正常路线整条也就几千像素, 这里只拦"明显是坏值"的坐标:
 * 一旦超出, float->int 的转换结果是 UB, 转出来的 INT_MIN/INT_MAX 再进旋转运算会
 * 溢出成任意值, 画出来就是一条横穿屏幕的飞线。 */
#define MAP_SCREEN_COORD_LIMIT 100000.0

bool map_tiles_gps_to_screen(double lat, double lon, int *x, int *y)
{
    /* map 句柄没初始化时 map_tiles_gps_to_tile_xy() 会直接 return,
     * 不写 tile_x/tile_y —— 这里必须挡住, 否则用的是未初始化值 */
    if (!map || !map->initialized || !x || !y) {
        return false;
    }
    double tile_x = 0.0;
    double tile_y = 0.0;
    map_tiles_gps_to_tile_xy(map, lat, lon, &tile_x, &tile_y);
    // 当前地图左上角全球坐标
    double origin_x = tx * 256;
    double origin_y = ty * 256;
    double world_x = tile_x * 256;
    double world_y = tile_y * 256;
    double fx = world_x - origin_x + cam_x;
    double fy = world_y - origin_y + cam_y;

    /* 转换前就判范围, 避免 (int) 越界转换未定义:
     *   fx != fx 用来挡 NaN(和 NaN 比大小全是 false, 范围判断挡不住);
     *   ±Inf 会被下面的范围判断挡掉。 */
    if (fx != fx || fy != fy ||
        fx < -MAP_SCREEN_COORD_LIMIT || fx > MAP_SCREEN_COORD_LIMIT ||
        fy < -MAP_SCREEN_COORD_LIMIT || fy > MAP_SCREEN_COORD_LIMIT) {
        return false;
    }

    int screen_x = (int)fx;
    int screen_y = (int)fy;
    map_screen_rotate(screen_x, screen_y, &screen_x, &screen_y);
    *x = screen_x;
    *y = screen_y;
    return true;
}
void map_center_on_gps(int zoom)
{
    gps_data_t gps;
    gps_get_info(&gps);
    if (gps.valid && gps.fix_mode > 0) {
        double lat = gps.latitude_e7 / 10000000.0;
        double lon = gps.longitude_e7 / 10000000.0;
        printf("GPS定位: %.5f, %.5f  fix:%d sat:%d\r\n",
               lat, lon, gps.fix_mode, gps.satellites_used);
        map_show(lat, lon, zoom);
    } else {
        printf("GPS未定位, valid:%d fix_mode:%d\r\n",
               gps.valid, gps.fix_mode);
    }
}

/********************************************************
 * GPS 定位按钮 — 获取当前位置, 画标记, 作为默认导航起点
 ********************************************************/
static void gps_show_status(const char *text)
{
    if (!gps_status_label) {
        return;
    }
    if (text && text[0]) {
        lv_label_set_text(gps_status_label, text);
        lv_obj_clear_flag(gps_status_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(gps_status_label);
    } else {
        lv_label_set_text(gps_status_label, "");
        lv_obj_add_flag(gps_status_label, LV_OBJ_FLAG_HIDDEN);
    }
}

static void gps_status_hide_cb(lv_timer_t *timer)
{
    gps_show_status("");
    lv_timer_del(timer);
    gps_status_hide_timer = NULL;
}

/* 方向箭头 canvas 尺寸: 40x40, 中心即定位点, 三角形顶点朝前进方向 */
#define GPS_MARKER_TRI_SIZE 40
LV_DRAW_BUF_DEFINE_STATIC(gps_marker_tri_buf, GPS_MARKER_TRI_SIZE, GPS_MARKER_TRI_SIZE,
                          LV_COLOR_FORMAT_ARGB8888);

static void gps_marker_create(void)
{
    if (gps_marker) {
        return;
    }

    /* 先创建三角形 canvas(在下层) */
    LV_DRAW_BUF_INIT_STATIC(gps_marker_tri_buf);
    gps_marker_tri = lv_canvas_create(canvas2590);
    lv_canvas_set_draw_buf(gps_marker_tri, &gps_marker_tri_buf);

    /* 再创建蓝色圆点(在上层, 盖住三角形底边) */
    gps_marker = lv_obj_create(canvas2590);
    lv_obj_set_size(gps_marker, 18, 18);
    lv_obj_set_style_radius(gps_marker, 9, 0);
    lv_obj_set_style_bg_color(gps_marker, lv_color_hex(0x1a73e8), 0);
    lv_obj_set_style_bg_opa(gps_marker, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(gps_marker, 2, 0);
    lv_obj_set_style_border_color(gps_marker, lv_color_hex(0xffffff), 0);
    lv_obj_set_style_pad_all(gps_marker, 0, 0);
    lv_obj_set_style_shadow_width(gps_marker, 0, 0);
    lv_obj_clear_flag(gps_marker, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_move_foreground(gps_marker);
}

/* 叉积: 判断点 (px,py) 相对边 (a->b) 的符号 */
static int gps_tri_sign(int px, int py, int ax, int ay, int bx, int by)
{
    return (px - bx) * (ay - by) - (ax - bx) * (py - by);
}

/* 在三角形 canvas 内逐像素填充实心三角形 (重心坐标法) */
static void gps_fill_triangle(int ax, int ay, int bx, int by, int cx, int cy, lv_color_t c)
{
    for (int y = 0; y < GPS_MARKER_TRI_SIZE; y++) {
        for (int x = 0; x < GPS_MARKER_TRI_SIZE; x++) {
            int d1 = gps_tri_sign(x, y, ax, ay, bx, by);
            int d2 = gps_tri_sign(x, y, bx, by, cx, cy);
            int d3 = gps_tri_sign(x, y, cx, cy, ax, ay);
            bool neg = (d1 < 0) || (d2 < 0) || (d3 < 0);
            bool pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
            if (!(neg && pos)) {
                lv_canvas_set_px(gps_marker_tri, x, y, c, LV_OPA_COVER);
            }
        }
    }
}

/*
 * 设置当前位置图标
 * heading_deg: 前进方向 (0~359, 北=0 顺时针); -1 表示不改变方向
 */
static void gps_marker_set_pos(double lat, double lon, int16_t heading_deg)
{
    int x, y;

    if (!map_tiles_gps_to_screen(lat, lon, &x, &y)) {
        return;
    }

    gps_marker_create();

    /* 1) 先画实心三角形(在下层) */
    int c = GPS_MARKER_TRI_SIZE / 2;   /* 画布中心 = 定位点 */

    lv_obj_set_pos(gps_marker_tri, x - c, y - c);
    lv_canvas_fill_bg(gps_marker_tri, lv_color_hex(0x000000), LV_OPA_TRANSP);

    if (heading_deg >= 0) {
        /* 箭头相对屏幕的角度 = 前进方向(北=0) + 地图旋转角。
         * 地图旋转后所有地图元素在屏幕上都顺时针转了 map_rotation_deg,
         * 箭头也要跟着转, 这样车头朝上时箭头指向屏幕正上方。 */
        double h = (heading_deg + map_rotation_deg) * M_PI / 180.0;
        double dx = sin(h);
        double dy = -cos(h);
        double lx = dy;     /* 左法向 */
        double ly = -dx;

        double tip = 16.0;  /* 顶点到圆心距离 */
        double r   = 5.0;   /* 底边中心到圆心(前方)距离 */
        double side = 5.0;  /* 底边半宽 */

        int ax = c + (int)(dx * tip);
        int ay = c + (int)(dy * tip);
        int bx = c + (int)(dx * r) + (int)(lx * side);
        int by = c + (int)(dy * r) + (int)(ly * side);
        int cx2 = c + (int)(dx * r) - (int)(lx * side);
        int cy2 = c + (int)(dy * r) - (int)(ly * side);

        gps_fill_triangle(ax, ay, bx, by, cx2, cy2, lv_color_hex(0xff0000));
    }
    lv_obj_invalidate(gps_marker_tri);

    /* 2) 再定位圆点(在上层, 盖住三角形底边) */
    lv_obj_set_pos(gps_marker, x - 9, y - 9);
    lv_obj_move_foreground(gps_marker);
}

/* 地图平移/缩放后, 让标记跟随坐标点 */
static void gps_marker_refresh(void)
{
    if (gps_located) {
        gps_marker_set_pos(gps_located_lat, gps_located_lon, -1);
    }
    /* 模拟导航: 拖动地图时让图标重新钉到当前路线位置(而非跟随手指) */
    if (sim_has_pos) {
        gps_marker_set_pos(sim_cur_lat, sim_cur_lon, sim_cur_heading);
    }
}

/* 将 GPS 坐标填入导航起点作为默认起点 */
static void nav_set_default_start(double lat, double lon)
{
    char buf[32];

    if (ta_start_lat) {
        snprintf(buf, sizeof(buf), "%.6f", lat);
        lv_textarea_set_text(ta_start_lat, buf);
    }
    if (ta_start_lon) {
        snprintf(buf, sizeof(buf), "%.6f", lon);
        lv_textarea_set_text(ta_start_lon, buf);
    }
}

static void gps_locate_timer_cb(lv_timer_t *timer)
{
    gps_poll();
    gps_data_t gps;
    gps_get_info(&gps);

    if (gps.valid && gps.fix_mode > 0) {
        double lat = gps.latitude_e7 / 10000000.0;
        double lon = gps.longitude_e7 / 10000000.0;

        printf("GPS定位成功: %.6f, %.6f  fix:%d sat:%d\r\n",
               lat, lon, gps.fix_mode, gps.satellites_used);

        gps_located = true;
        gps_located_lat = lat;
        gps_located_lon = lon;
        start_lat = lat;
        start_lon = lon;

        /* 居中地图, 画标记, 并把坐标作为默认导航起点 */
        map_show(lat, lon, zoom0);
        gps_marker_set_pos(lat, lon, -1);
        nav_set_default_start(lat, lon);

        gps_show_status("GPS located!");
        gps_status_hide_timer = lv_timer_create(gps_status_hide_cb, 2000, NULL);

        lv_timer_del(timer);
        gps_locate_timer = NULL;
        return;
    }

    if (lv_tick_elaps(gps_locate_start_tick) >= GPS_LOCATE_TIMEOUT_MS) {
        printf("GPS定位超时\n");
        gps_show_status("GPS locate timeout!");
        lv_timer_del(timer);
        gps_locate_timer = NULL;
        return;
    }

    int poll_cnt, byte_cnt;
    gps_get_debug_counters(&poll_cnt, &byte_cnt);
    printf("GPS定位中... valid:%d fix:%d sat:%d poll:%d byte:%d\r\n",
           gps.valid, gps.fix_mode, gps.satellites_used, poll_cnt, byte_cnt);
}

static void gps_locate_btn_cb(lv_event_t *e)
{
    (void)e;

    if (gps_locate_timer) {
        return; /* 已在定位中 */
    }
    /* 清理上一次成功提示的自动隐藏定时器, 避免误隐藏本次 Locating 提示 */
    if (gps_status_hide_timer) {
        lv_timer_del(gps_status_hide_timer);
        gps_status_hide_timer = NULL;
    }
    if (!gps_inited) {
        gps_init();
        gps_inited = true;
    }

    gps_show_status("Locating...");
    gps_locate_start_tick = lv_tick_get();
    gps_locate_timer = lv_timer_create(gps_locate_timer_cb, GPS_POLL_INTERVAL_MS, NULL);
}
#endif
