/**
 * @file map_task.c
 * @brief This source file implements the map task functionality, including map drawing, track drawing, message handling, and related operations. It manages the map display, interaction with map resources, and handles different map modes and tasks.
 */

#include "system/includes.h"
#include "os/os_api.h"
#include <math.h>
#include "map_task.h"
#include "mlpfile.h"
#include "trk_api.h"
#include "map_view.h"
#include "gfx_pub.h"
#include "map_port.h"
#include "nav.h"
#include "yzl_file.h"
#include "map_v8_compat.h"


// map 线程及信号量（代替RT-Thread mq）
static volatile int map_cmd = 0;
/* OS_SEM 是 uC/OS 的原位对象，不能表示为 void *：
 * os_sem_create() 会初始化调用者提供的完整对象。 */
static OS_SEM map_sem;
static bool map_sem_ready = false;

#define LANDUSE_ENABLE 1
#define WATER_ENABLE 1
//#define PI 3.1415926
#define MAP_TASK_PI (double)3.1415926535897932384626433832795
#define MAP_RENDER_STITCH_GUARD_PX 10

#define ROAD_ENABLE 1

/* ---- 颜色层级覆盖（道路互相压盖） ----
 * 层级检查落在 draw_hline() 的热循环里（每像素拿旧色跟一块颜色表比对），
 * 只有道路之间才需要它（高速/主干/次干/普通互相不覆盖）。landuse/water/poi/
 * 等高线不开，省掉这几层的逐像素判断；进去前打开、回来立刻关。
 * 层级表本身（哪个颜色几级）由 set_map_line_size_color() 登记，与开关无关。
 *
 * **当前置 0（按现场要求先关掉道路层级绘制）**：整条机制不参与绘制，
 * draw_hline 走直写路径，少掉每像素那次回读+查表；代价是不同等级道路
 * 交叉处按绘制先后覆盖，可能出现"次干道切断主干道"。 */
/* 道路回调的前后处理：颜色层级开关 + 绘制统计。
 * 统计由 gfx_port.c 的 g_road_* 累加，这里每层清零/打印一行：
 *   seg  = 段数、area = 长x宽估算、aa = 抗锯齿步数。
 * 打印本身在道路回调的计时区间内，一行几百字节，可忽略。 */
static void map_road_layer_begin(void);
static void map_road_layer_end(void);
#define MAP_ROAD_LAYER_BEGIN()  map_road_layer_begin()
#define MAP_ROAD_LAYER_END()    map_road_layer_end()

extern unsigned int g_road_seg_count;
extern unsigned int g_road_area_est;
extern unsigned int g_road_aa_steps;
extern unsigned int g_gfx_span_calls;
extern unsigned int g_gfx_span_px;
extern unsigned int g_gfx_span_pairs;
extern unsigned int g_gfx_draw_ms;
extern unsigned int g_road_fill_ms;
extern unsigned int g_road_join_ms;
extern unsigned int g_road_aa_ms;

static void map_road_layer_begin(void)
{
#if MAP_COLOR_LAYER_ENABLE
    gfx_set_color_layer(true);
#endif
#if MAP_ROAD_STATS_LOG
    g_road_seg_count = 0;
    g_road_area_est = 0;
    g_road_aa_steps = 0;
    g_gfx_span_calls = 0;
    g_gfx_span_px = 0;
    g_gfx_span_pairs = 0;
    g_gfx_draw_ms = 0;
    g_road_fill_ms = 0;
    g_road_join_ms = 0;
    g_road_aa_ms = 0;
#endif
}

static void map_road_layer_end(void)
{
#if MAP_COLOR_LAYER_ENABLE
    gfx_set_color_layer(false);
#endif
#if MAP_ROAD_STATS_LOG
    printf("[MAP_ROAD] seg=%u area=%u aa=%u sp=%u px=%u wp=%u dm=%u fm=%u jm=%u am=%u\n",
           g_road_seg_count, g_road_area_est, g_road_aa_steps,
           g_gfx_span_calls, g_gfx_span_px, g_gfx_span_pairs,
           g_gfx_draw_ms, g_road_fill_ms, g_road_join_ms, g_road_aa_ms);
#endif
}

#define MAP_STITCH_SKIP_ROWS 2

#define MAP_STITCH_SKIP_COLS 2

/* 拼接帧的露出区最多拆成几块矩形。几何上只有两块：横带 + 竖带
 * （见 map_render_build_exposed_queries），留成常量是为了让数组大小和循环上界
 * 一眼对得上。 */
#define MAP_RENDER_EXPOSED_MAX 2

/*--------------------------------------------------------------------
 *                      MEMORY CONSTANTS
 *--------------------------------------------------------------------*/
#define CONFIG_TASK_MAP_STACK_SIZE (5120)

/*--------------------------------------------------------------------
 *                      MAP RELATED VARIABLES
 *--------------------------------------------------------------------*/
// 正在地图绘制的缓冲区
lv_color_t *map_buf = NULL;

// 地图全局信息
extern struct gps_map_t gps_map_info;

// 当前地图绘制的中心点
extern utl_geo_coord_t m_draw_coord;
extern utl_geo_coord_t m_cur_coord;

// 当前地图绘制的最小\最大边界
extern utl_geo_coord_t m_coord_min;
extern utl_geo_coord_t m_coord_max;

// 当前地图的屏幕大小
extern struct rect m_rect;

// 当前地图绘制状态(用于在paint刷新中判断各种模式)
uint8_t m_data_ready = 0;

// 当前地图后台是否正在绘制
static bool m_is_busy = false;

// 当前地图功能模式
extern page_mode_t m_mode;

// 当前展示的地图比例尺(m_scale是绘制比例尺)
extern int scale_count;

// 当前坐标超出了设定的范围(466*466屏幕用不上)
extern int out_of_range;

// 授权码的名字
extern char license_name[40];

// 刚进入界面需绘制地图
extern int redraw_flag;

// 关闭授权任务
extern void map_license_task_close(void);

// 地图授权状态
int no_license_flag = 0;

// 地图绘制中断
int interrupt_flag = 0;

// 地图当前状态
extern draw_status_t map_status;

// 切换起点终点
extern bool revert_pos;

/*--------------------------------------------------------------------
 *                      TRACK RELATED VARIABLES
 *--------------------------------------------------------------------*/
// 轨迹颜色
static gfx_color_t g_color;

// 轨迹宽度
static int16_t g_width;

// 记录|返航|导航模式用于读取轨迹的函数指针
static mlp_get_coord_fun_t g_fun;

// 轨迹起点
static gfx_point_t g_start;

// 轨迹终点
static gfx_point_t g_end;

// 轨迹返航的当前轨迹索引
extern uint16_t num_of_tra;

// 轨迹返航时的错误颜色：红色
gfx_color_t error_color = GFX_RGB(255, 0, 0);

// 多文件打开需要清除偏移量
int file_seek = 15; // 对于/NAND:/而言

/*--------------------------------------------------------------------
 *                      CONTOUR AND BUILDING DISPLAY VARIABLES
 *--------------------------------------------------------------------*/
// 当前等高线的最大最小经纬度范围(定义在库中，不要删除)
extern utl_geo_coord_t draw_polyline_max;
extern utl_geo_coord_t draw_polyline_min;

extern int gfx_wdth;
extern int gfx_hght;
extern void shp_clean_roads_data(void);
extern void gfx_line_join_reset(void);
extern bool trk_get_coordinate_new(double *lon, double *lat);

/*--------------------------------------------------------------------
 *                      MACROS
 *--------------------------------------------------------------------*/
// 是否打开路网与水域绘制
#define LANDUSE_ENABLE 1
#define WATER_ENABLE 1

/* 调色板照 AC8117 的 map_demo_map.c（浅色系，与那套 SDK 的地图观感一致）。
 * mlpfile.h 里还有两个同名的旧默认色（PEN_COLOR / HIGHWAY_COLOR），这里显式
 * #undef 掉再定义，免得编译器报宏重定义、也免得以后改一处以为改了两处。 */
#undef PEN_COLOR
#undef HIGHWAY_COLOR
/* 地图底色 MAP_BACKGROUND_COLOR 在 gfx_pub.h（ui_action_home.c 也要用）。 */
#define MAP_WATER_COLOR GFX_RGB(154, 221, 251)         // 水域底色
#define MAP_COMMERCIAL_COLOR GFX_RGB(232, 240, 247)    // 商业区底色
#define MAP_HEALTH_COLOR GFX_RGB(224, 232, 222)        // 荒地底色
#define MAP_PARK_COLOR GFX_RGB(187, 231, 161)          // 公园底色
#define MAP_OTHER_LANDUSE_COLOR GFX_RGB(218, 227, 235) // 其他土地利用底色
#define MAP_OTHER_ROAD_COLOR GFX_RGB(208, 220, 229)    // 其他道路底色
#define HIGHWAY_COLOR GFX_RGB(146, 167, 191)           // 高速公路底色
#define PEN_COLOR GFX_RGB(194, 208, 222)               // 主要道路底色
#define PEN_SCEND_COLOR GFX_RGB(205, 215, 224)         // 次要道路底色

void set_map_line_size_color(void)
{
    set_motorway_roads_color(13, HIGHWAY_COLOR);
    set_trunk_roads_color(12, PEN_COLOR);
    set_primary_roads_color(11, PEN_SCEND_COLOR);   // 次干道自己一色（原来跟主干道共用 PEN_COLOR）
    set_other_roads_color(8, MAP_OTHER_ROAD_COLOR);

    set_water_color(1, MAP_WATER_COLOR);

    set_commercial_landuse_color(1, MAP_COMMERCIAL_COLOR);
    set_heath_landuse_color(1, MAP_HEALTH_COLOR);
    set_park_landuse_color(1, MAP_PARK_COLOR);
    set_other_landuse_color(1, MAP_OTHER_LANDUSE_COLOR);

    /* 颜色层级就在这里 —— 谁盖得住谁由**类别（道路等级）**定，而不是由绘制先后
     * 定，也不是按颜色值排的。上面每一行 set_xxx_roads_color() 本身就是一句
     * "这是哪一类路"，所以在同一处把类别级别登记进 gfx_port.c 的层级表：
     * draw_hline() 逐像素只拿到颜色，用颜色当键查出这里登记的级别
     * （见 gfx_port.c / gfx_pub.h 的说明）。四个 setter 四级，一一对应：
     *     高速路 motorway = GFX_LAYER_ROAD_MOTOR
     *     主干道 trunk    = GFX_LAYER_ROAD_MAIN
     *     次干道 primary  = GFX_LAYER_ROAD_SUB      ← 与主干道**不同级**
     *     普通道路 other  = GFX_LAYER_ROAD_OTHER
     *     非道路区域（水域、landuse、背景、建筑物、等高线）= 没登记 = 0 级
     * 于是低等级道路不再切断高等级道路，非道路区域也盖不掉道路；反过来能盖。
     * 绘制顺序没变。登记用调色板宏，换缩放档、改色值都不用动这里。 */
    gfx_color_layer_set(GFX_LAYER_ROAD_MOTOR, HIGHWAY_COLOR);          /* 高速路 */
    gfx_color_layer_set(GFX_LAYER_ROAD_MAIN, PEN_COLOR);               /* 主干道 trunk */
    gfx_color_layer_set(GFX_LAYER_ROAD_SUB, PEN_SCEND_COLOR);          /* 次干道 primary */
    gfx_color_layer_set(GFX_LAYER_ROAD_OTHER, MAP_OTHER_ROAD_COLOR);   /* 普通道路 other */

    gfx_color_layer_dump();                           /* 启动打一次层级表，便于核对 */
}
/*********************************************************************
 *
 *  Function: set_map_line_size_color
 *
 *  Description: Set the color and thickness of road, water, and landuse map display.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *********************************************************************/
void set_map_line_size_color_new(void)
{
    extern int scale_count;

    /* 本函数当前无人调用（活的是上面那个 set_map_line_size_color）。它按缩放档
     * 给出四组灰：深→浅依次是 motorway/trunk/primary/other，也就是四级道路。若
     * 以后启用这一支：每档的这四个色值都要像上面那样按等级登记一遍
     * （GFX_LAYER_ROAD_MOTOR/MAIN/SUB/OTHER）—— 层级表按颜色值当键查，没登记的
     * 色值一律按 0 级算，道路又会互相盖住。 */
    printf("set_map_line_size_color scale_count = %d\n", scale_count);

    switch (scale_count) {
    case SCALE_1_50M:
        set_motorway_roads_color(16, GFX_RGB(0X6E, 0X73, 0X78));
        set_trunk_roads_color(16, GFX_RGB(0X85, 0X8B, 0X90));
        set_primary_roads_color(13, GFX_RGB(0XA5, 0XAB, 0XB0));
        set_other_roads_color(10, GFX_RGB(0XC5, 0XC9, 0XCC));

        set_water_color(1, GFX_RGB(0X00, 0X7A, 0XA8));

        set_commercial_landuse_color(1, GFX_RGB(0XEE, 0XEB, 0XE6));
        set_heath_landuse_color(1, GFX_RGB(0XB9, 0X9A, 0X75));
        set_park_landuse_color(1, GFX_RGB(0X7A, 0X9F, 0X35));
        set_other_landuse_color(1, GFX_RGB(0XDE, 0XDA, 0XD4));
        break;
    case SCALE_1_100M:
        set_motorway_roads_color(13, GFX_RGB(0X6E, 0X73, 0X78));
        set_trunk_roads_color(12, GFX_RGB(0X85, 0X8B, 0X90));
        set_primary_roads_color(11, GFX_RGB(0XA5, 0XAB, 0XB0));
        set_other_roads_color(8, GFX_RGB(0XC5, 0XC9, 0XCC));

        set_water_color(1, GFX_RGB(0X00, 0X7A, 0XA8));

        set_commercial_landuse_color(1, GFX_RGB(0XEE, 0XEB, 0XE6));
        set_heath_landuse_color(1, GFX_RGB(0XB9, 0X9A, 0X75));
        set_park_landuse_color(1, GFX_RGB(0X7A, 0X9F, 0X35));
        set_other_landuse_color(1, GFX_RGB(0XDE, 0XDA, 0XD4));
        break;
    case SCALE_1_200M:
        set_motorway_roads_color(10, GFX_RGB(0X6E, 0X73, 0X78));
        set_trunk_roads_color(9, GFX_RGB(0X85, 0X8B, 0X90));
        set_primary_roads_color(8, GFX_RGB(0XA5, 0XAB, 0XB0));
        set_other_roads_color(6, GFX_RGB(0XC5, 0XC9, 0XCC));

        set_water_color(1, GFX_RGB(0X00, 0X7A, 0XA8));

        set_commercial_landuse_color(1, GFX_RGB(0XEE, 0XEB, 0XE6));
        set_heath_landuse_color(1, GFX_RGB(0XB9, 0X9A, 0X75));
        set_park_landuse_color(1, GFX_RGB(0X7A, 0X9F, 0X35));
        set_other_landuse_color(1, GFX_RGB(0XDE, 0XDA, 0XD4));
        break;
    case SCALE_1_500M:
        set_motorway_roads_color(7, GFX_RGB(0X6E, 0X73, 0X78));
        set_trunk_roads_color(6, GFX_RGB(0X85, 0X8B, 0X90));
        set_primary_roads_color(5, GFX_RGB(0XA5, 0XAB, 0XB0));
        set_other_roads_color(4, GFX_RGB(0XC5, 0XC9, 0XCC));

        set_water_color(1, GFX_RGB(0X00, 0X7A, 0XA8));

        set_commercial_landuse_color(1, GFX_RGB(0XEE, 0XEB, 0XE6));
        set_heath_landuse_color(1, GFX_RGB(0XB9, 0X9A, 0X75));
        set_park_landuse_color(1, GFX_RGB(0X7A, 0X9F, 0X35));
        set_other_landuse_color(1, GFX_RGB(0XDE, 0XDA, 0XD4));
        break;
    case SCALE_1_1KM:
        set_motorway_roads_color(5, GFX_RGB(0X6E, 0X73, 0X78));
        set_trunk_roads_color(5, GFX_RGB(0X85, 0X8B, 0X90));
        set_primary_roads_color(4, GFX_RGB(0XA5, 0XAB, 0XB0));
        set_other_roads_color(2, GFX_RGB(0XC5, 0XC9, 0XCC));

        set_water_color(1, GFX_RGB(0X00, 0X7A, 0XA8));

        set_commercial_landuse_color(1, GFX_RGB(0XEE, 0XEB, 0XE6));
        set_heath_landuse_color(1, GFX_RGB(0XB9, 0X9A, 0X75));
        set_park_landuse_color(1, GFX_RGB(0X7A, 0X9F, 0X35));
        set_other_landuse_color(1, GFX_RGB(0XDE, 0XDA, 0XD4));
        break;

    default:
        set_motorway_roads_color(12, GFX_RGB(0X6E, 0X73, 0X78));
        set_trunk_roads_color(8, GFX_RGB(0X85, 0X8B, 0X90));
        set_primary_roads_color(6, GFX_RGB(0XA5, 0XAB, 0XB0));
        set_other_roads_color(4, GFX_RGB(0XC5, 0XC9, 0XCC));

        set_water_color(1, GFX_RGB(0X00, 0X7A, 0XA8));

        set_commercial_landuse_color(1, GFX_RGB(0XEE, 0XEB, 0XE6));
        set_heath_landuse_color(1, GFX_RGB(0XB9, 0X9A, 0X75));
        set_park_landuse_color(1, GFX_RGB(0X7A, 0X9F, 0X35));
        set_other_landuse_color(1, GFX_RGB(0XDE, 0XDA, 0XD4));
        break;
    }
}

/**************************************************************************
 *
 *                      MAP SHOW MODE API
 * **************************************************************************/
// 地图展示模式 0 - 地貌  1 - 等高线  2 - 混合
int map_show_mode = 0;

/*********************************************************************
 *
 *  Function: set_map_show_mode
 *
 *  Description: Set the map show mode.
 *
 *  Parameters:
 *      - mode: The map show mode to be set.
 *
 *  Return: None
 *
 *********************************************************************/
void set_map_show_mode(int mode)
{
    map_show_mode = mode;
}

/*********************************************************************
 *
 *  Function: get_map_show_mode
 *
 *  Description: Get the current map show mode.
 *
 *  Parameters: None
 *
 *  Return:
 *      - The current map show mode.
 *
 *********************************************************************/
int get_map_show_mode()
{
    return map_show_mode;
}

// 绘制的第几个buffer
static int buffer_index = 0;

/*********************************************************************
 *
 *  Function: get_draw_buffer_index
 *
 *  Description: Get the index of the current draw buffer.
 *
 *  Parameters: None
 *
 *  Return:
 *      - The index of the current draw buffer.
 *
 *********************************************************************/
int get_draw_buffer_index()
{
    return buffer_index;
}

/*********************************************************************
 *
 *  Function: set_draw_buffer_index
 *
 *  Description: Set the index of the draw buffer.
 *
 *  Parameters:
 *      - index: The index to be set for the draw buffer.
 *
 *  Return: None
 *
 *********************************************************************/
void set_draw_buffer_index(int index)
{
    buffer_index = index;
}

tree_rect_t m_coord = {0};

#define MAX_FILES 20          // 假设你想要最多读取20个文件夹
char map_path[MAX_FILES][50]; // MAP文件夹下面的地图文件夹

static bool map_task_run  = false;

/*********************************************************************
 *
 *  Function: map_task_enable
 *
 *  Description: Enable or disable the whole lv_task handling.
 *
 *  Parameters:
 *      - en: true: lv_task handling is running, false: lv_task handling is suspended
 *
 *  Return: None
 *
 *********************************************************************/
void map_task_enable(bool en)
{
    map_task_run = en;
}

/*********************************************************************
 *
 *  Function: map_task_get_status
 *
 *  Description: Get map_task_run stats.
 *
 *  Parameters: None
 *
 *  Return:
 *      - The status of map_task_run.
 *
 *********************************************************************/
bool map_task_get_status(void)
{
    return map_task_run;
}

/*********************************************************************
 *
 *  Function: app_send_msg_to_map_task
 *
 *  Description: Send a message to the map_thread unified interface.
 *
 *  Parameters:
 *      - msg: The message to be sent.
 *      - len: The length of the message.
 *
 *  Return:
 *      - true if the message is sent successfully, false otherwise.
 *
 *********************************************************************/
bool app_send_msg_to_map_task(void *msg, uint16_t len)
{
    if (map_task_get_status()) {
        const struct app_msg *m = (const struct app_msg *)msg;
        map_cmd = m->type;
        os_sem_post(&map_sem);
        return true;
    }
    return false;
}

/*********************************************************************
 *
 *  Function: map_get_m_data_ready
 *
 *  Description: Get the current map drawing status.
 *
 *  Parameters: None
 *
 *  Return:
 *      - The current map drawing status.
 *
 *********************************************************************/
uint8_t map_get_m_data_ready(void)
{
    return m_data_ready;
}

/*********************************************************************
 *
 *  Function: map_draw_is_busy
 *
 *  Description: Get whether the map is currently being drawn in the background.
 *
 *  Parameters: None
 *
 *  Return:
 *      - true if the map is being drawn, false otherwise.
 *
 *********************************************************************/
bool map_draw_is_busy(void)
{
    return m_is_busy;
}

/*********************************************************************
 *
 *  Function: map_draw_set_busy
 *
 *  Description: Set whether the map is currently being drawn in the background.
 *
 *  Parameters:
 *      - is_busy: true if the map is being drawn, false otherwise.
 *
 *  Return: None
 *
 *********************************************************************/
void map_draw_set_busy(bool is_busy)
{
    m_is_busy = is_busy;
}

/*********************************************************************
 *
 *  Function: map_set_m_coord_min
 *
 *  Description: Set the minimum boundary of the current map coordinates.
 *
 *  Parameters:
 *      - coord: The coordinate to be set as the minimum boundary.
 *
 *  Return: None
 *
 *********************************************************************/
void map_set_m_coord_min(utl_geo_coord_t coord)
{
    m_coord_min = coord;
}

/*********************************************************************
 *
 *  Function: map_set_m_coord_max
 *
 *  Description: Set the maximum boundary of the current map coordinates.
 *
 *  Parameters:
 *      - coord: The coordinate to be set as the maximum boundary.
 *
 *  Return: None
 *
 *********************************************************************/
void map_set_m_coord_max(utl_geo_coord_t coord)
{
    m_coord_max = coord;
}


#include "dbase.h"

// 地图资源文件 1土地 1水域 1道路 4等高线 1poi
extern mlp_map_module_t m_modules[8];

#define cnt_of_array(a) (sizeof(a) / sizeof((a)[0]))

/*--------------------------------------------------------------------
 *                          .mhp 新格式
 *
 *  目录里有合法的 roads.mhp 就整目录按新格式打开（0=roads / 1=landuse /
 *  2=water / 3=pois）；没有或打开失败，调用方原样回退老的 .mlp + .idx。
 *
 *  ⚠ 新格式不需要 landuse.db / roads.db / pois.db，也不要再开它们：
 *     名字由库直接喂 gfx_poi_name / gfx_polygon_name_add，句柄池本来就紧。
 *  ⚠ 两种格式不共存：每条图层最多一个句柄，MHP 模式下句柄在 mlp_fh 上，
 *     idx_fh 恒为无效值；切换时先 mhp_layer_close() 再开老的。
 *--------------------------------------------------------------------*/
#define MAP_MHP_LAYER_NUM   4

/* 关掉所有按 .mhp 打开的图层（幂等）。老格式槽位不动。 */
void map_mhp_close_all(void)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (m_modules[i].scheme == MAP_SCHEME_MHP) {
            mhp_layer_close(&m_modules[i]);
        }
    }
}

/*
 * 尝试按 .mhp 打开一个目录。
 *   dir_in         数据目录（结尾带不带 '/' 都行）
 *   coord          当前坐标
 *   check_contains 1 = 坐标不在数据集外接框内就关层返回失败（多分辨率选目录用）
 *                  0 = 不看坐标，只要 roads 层可用就算成功
 * 返回：0 = 已用新格式打开；-1 = 该目录不可用（调用方走老方案）
 */
static int map_mhp_try_open(const char *dir_in, utl_geo_coord_t coord, int check_contains)
{
    char dir[128];
    int len;
    int i;
    int opened = 0;
    int inside = 0;

    if (dir_in == NULL || dir_in[0] == '\0') {
        return -1;
    }

    strncpy(dir, dir_in, sizeof(dir) - 1);
    dir[sizeof(dir) - 1] = '\0';
    len = strlen(dir);
    while (len > 1 && dir[len - 1] == '/') {
        dir[--len] = '\0';
    }

    if (mhp_probe_dir(dir) != 1) {
        return -1;              /* 目录里没有新格式数据：交给老方案 */
    }

    /* 上一次可能还开着这批图层：先清干净，保证本函数可重复调用 */
    map_mhp_close_all();

    for (i = 0; i < MAP_MHP_LAYER_NUM; i++) {
        if (mhp_layer_open(&m_modules[i], dir, i) == MHP_OPEN_OK) {
            opened++;
        } else {
            /* 单层缺失不致命（比如只有 roads），roads 缺失才等于没地图 */
            printf("mhp layer %d open failed: %s\n", i, dir);
        }
    }

    /* roads（层 0）成功才算这套数据可用 */
    if (!mhp_layer_ready(&m_modules[0])) {
        printf("mhp probe hit but roads open failed, fallback: %s\n", dir);
        map_mhp_close_all();
        return -1;
    }

    if (check_contains) {
        /* 与老方案同序：landuse → roads → water。
         * mhp_layer_contains() 是数据集外接框粗判：范围内没要素时也会判"在"，
         * 代价只是多开几个文件，不会画错。 */
        if (mhp_layer_ready(&m_modules[1]) &&
            mhp_layer_contains(&m_modules[1], coord.longitude, coord.latitude)) {
            inside = 1;
        } else if (mhp_layer_contains(&m_modules[0], coord.longitude, coord.latitude)) {
            inside = 1;
        } else if (mhp_layer_ready(&m_modules[2]) &&
                   mhp_layer_contains(&m_modules[2], coord.longitude, coord.latitude)) {
            inside = 1;
        }

        if (!inside) {
            map_mhp_close_all();
            return -1;
        }
    }

    /* 视口 = 整个画布。库的 mlp_ratio_cal 直接读 m_rect，
       不设会用上一次 / 0x0 算出一堆 inf。 */
    m_rect.left   = 0;
    m_rect.top    = 0;
    m_rect.width  = gfx_wdth;
    m_rect.height = gfx_hght;

    printf("mhp open ok %d/%d layers: %s\n", opened, MAP_MHP_LAYER_NUM, dir);
    return 0;
}

/*
 * 等高线文件路径接口：当前 iMLite_Map 库未导出该符号，本工程也没有启用
 * control_draw_contour()。旧的 .mlp 打开流程仍会调用，这里保留空实现维持编译，
 * 等高线功能恢复时需按新库接口补齐。
 */
static void set_contour_filepath(const char *path)
{
    (void)path;
}

#if 0

int gps_map_mult_res_check_open(int index, utl_geo_coord_t coord)
{
    char map_file[128];
    int ret = 0;


    sprintf(map_file, "%s/%s", map_path[index], "landuse.mlp");
    printf("have_open_the_map_file = %s \n", map_file);
//		fs_file_t_init(&(m_modules[1].mlp_fh));
//		ret = fs_open(&(m_modules[1].mlp_fh),map_file,FS_O_READ);

    printf("fs_open_ret0 = %d \n", m_modules[1].mlp_fh);

    if (m_modules[1].mlp_fh >= 0) {
        fclose(m_modules[1].mlp_fh);
        m_modules[1].mlp_fh = NULL;
    }
    if (m_modules[1].mlp_fh <= 0) {
        m_modules[1].mlp_fh = fopen(map_file, "r");
        printf("fs_open_ret = %p \n", m_modules[1].mlp_fh);
    }
    sprintf(map_file, "%s/%s", map_path[index], "landuse.idx");
    printf("have_open_the_map_file = %s \n", map_file);
//		fs_file_t_init(&(m_modules[1].idx_fh));
//		ret = fs_open(&(m_modules[1].idx_fh),map_file,FS_O_READ);

    if (m_modules[1].idx_fh >= 0) {
        fclose(m_modules[1].idx_fh);
        m_modules[1].idx_fh = NULL;
    }
    if (m_modules[1].idx_fh <= 0) {
        m_modules[1].idx_fh = fopen(map_file, "r");
        printf("fs_open_ret = %p \n", m_modules[1].idx_fh);
    }

    m_rect.height = gfx_hght;
    m_rect.width = gfx_wdth;

    if (1 == location_is_in_mapfile(m_rect, coord)) {
        sprintf(map_file, "%s/%s", map_path[index], "roads.mlp");
        printf("have_open_the_map_file = %s \n", map_file);

        if (m_modules[0].mlp_fh > 0) {
            fclose(m_modules[0].mlp_fh);
            m_modules[0].mlp_fh = NULL;
        }
        if (m_modules[0].mlp_fh <= 0) {
            m_modules[0].mlp_fh = fopen(map_file, "r");
            printf("fs_open_ret = %p \n", m_modules[0].mlp_fh);
        }
        sprintf(map_file, "%s/%s", map_path[index], "roads.idx");
        printf("have_open_the_map_file = %s \n", map_file);

        if (m_modules[0].idx_fh > 0) {
            fclose(m_modules[0].idx_fh);
            m_modules[0].idx_fh = NULL;
        }
        if (m_modules[0].idx_fh <= 0) {
            m_modules[0].idx_fh = fopen(map_file, "r");
            printf("fs_open_ret = %p \n", m_modules[0].idx_fh);
        }
        sprintf(map_file, "%s/%s", map_path[index], "water.mlp");
        printf("have_open_the_map_file = %s \n", map_file);

        if (m_modules[2].mlp_fh > 0) {
            fclose(m_modules[2].mlp_fh);
            m_modules[2].mlp_fh = NULL;
        }
        if (m_modules[2].mlp_fh <= 0) {
            m_modules[2].mlp_fh = fopen(map_file, "r");
            printf("fs_open_ret = %p \n", m_modules[2].mlp_fh);
        }
        sprintf(map_file, "%s/%s", map_path[index], "water.idx");
        printf("have_open_the_map_file = %s \n", map_file);

        if (m_modules[2].idx_fh > 0) {
            fclose(m_modules[2].idx_fh);
            m_modules[2].idx_fh = NULL;
        }
        if (m_modules[2].idx_fh <= 0) {
            m_modules[2].idx_fh = fopen(map_file, "r");
            printf("fs_open_ret = %p \n", m_modules[2].idx_fh);
        }

        sprintf(map_file, "%s/%s", map_path[index], "landuse.db");
        printf("m_modules[i].db_hndl=%p \n", m_modules[1].db_hndl);
        if (m_modules[1].db_hndl == NULL) {
            m_modules[1].db_hndl = db_init(map_file);
        }
        printf("m_modules[i].db_hndl=%p \n", m_modules[1].db_hndl);
        return 0;
    } else {
        printf("BHBHBHBHBH \n");
        fclose(m_modules[1].mlp_fh);
        m_modules[1].mlp_fh = NULL;
        fclose(m_modules[1].idx_fh);
        m_modules[1].idx_fh = NULL;
        return -1;
    }
}

#else


int gps_map_mult_res_check_open(int index, utl_geo_coord_t coord)
{
    char map_file[128];
    int ret = 0;

    /* ① 新格式优先：目录里有 .mhp 就用它，成功直接返回 */
    if (0 == map_mhp_try_open(map_path[index], coord, 1)) {
        return 0;
    }

    /* ② 老方案 .mlp + .idx（原样保留） */
    // 1. 打开土地相关文件（landuse.mlp/.idx）
    sprintf(map_file, "%s/%s", map_path[index], "landuse.mlp");
    printf("have_open_the_map_file = %s \n", map_file);
    m_modules[1].mlp_fh = fopen(map_file, "r");
    printf("fs_open_ret = %p \n", m_modules[1].mlp_fh);

    sprintf(map_file, "%s/%s", map_path[index], "landuse.idx");
    printf("have_open_the_map_file = %s \n", map_file);
    m_modules[1].idx_fh = fopen(map_file, "r");
    printf("fs_open_ret = %p \n", m_modules[1].idx_fh);

    // 首先判断经纬度是否在打开的mlp文件范围中，如果不在,则不用再继续往下找了
    bool judge_ret = judge_mlp_map_range(m_modules[1].mlp_fh, coord);
    printf("TEST0303:judge_ret = %d \n", judge_ret);
    if (false == judge_ret) {
        // 关闭建筑物文件
        fclose(m_modules[1].mlp_fh);
        fclose(m_modules[1].idx_fh);

        // 赋值-1
        m_modules[1].mlp_fh = NULL;
        m_modules[1].idx_fh = NULL;

        printf("BHBHBHBHBH [所有地图范围外] \n");
        return -1;
    }

    // 设置地图显示区域
    m_rect.height = gfx_hght;
    m_rect.width = gfx_wdth;

    // 2. 第一次判断：坐标是否在土地地图范围内
    if (1 == location_is_in_mapfile(m_rect, coord)) {
        // 2.1 土地范围内：打开所有地图文件
        // 打开道路文件（roads.mlp/.idx）
        sprintf(map_file, "%s/%s", map_path[index], "roads.mlp");
        printf("have_open_the_map_file = %s \n", map_file);
        m_modules[0].mlp_fh = fopen(map_file, "r");
        printf("fs_open_ret = %p \n", m_modules[0].mlp_fh);

        sprintf(map_file, "%s/%s", map_path[index], "roads.idx");
        printf("have_open_the_map_file = %s \n", map_file);
        m_modules[0].idx_fh = fopen(map_file, "r");
        printf("fs_open_ret = %p \n", m_modules[0].idx_fh);

        // 打开水域文件（water.mlp/.idx）
        sprintf(map_file, "%s/%s", map_path[index], "water.mlp");
        printf("have_open_the_map_file = %s \n", map_file);
        m_modules[2].mlp_fh = fopen(map_file, "r");
        printf("fs_open_ret = %p \n", m_modules[2].mlp_fh);

        sprintf(map_file, "%s/%s", map_path[index], "water.idx");
        printf("have_open_the_map_file = %s \n", map_file);
        m_modules[2].idx_fh = fopen(map_file, "r");
        printf("fs_open_ret = %p \n", m_modules[2].idx_fh);

        // 打开建筑物名称数据库（landuse.db）
        sprintf(map_file, "%s/%s", map_path[index], "landuse.db");
        m_modules[1].db_hndl = db_init(map_file);
        printf("ZAm_modules[i].db_hndl=%p \n", m_modules[1].db_hndl);


        // 设置等高线文件路径
        set_contour_filepath(map_path[index]);
        printf("map_open_contour_file = %s \n", map_path[index]);
        // 打开道路名称文件
        sprintf(map_file, "%s/%s", map_path[index], "roads.db");
        printf("m_modules[i].db_hndl=%p \n", m_modules[0].db_hndl);
        if (m_modules[0].db_hndl == NULL) {
            m_modules[0].db_hndl = db_init(map_file);
        }

        // 打开poi文件
        sprintf(map_file, "%s/%s", map_path[index], "pois.idx");


        if (m_modules[3].idx_fh > 0) {
            fclose(m_modules[3].idx_fh);
            m_modules[3].idx_fh = NULL;
        }
        if (m_modules[3].idx_fh <= 0) {
            m_modules[3].idx_fh = fopen(map_file, "r");
            printf("fs_open_ret = %p \n", m_modules[3].idx_fh);
        }

        // 打开建筑物名称文件
        sprintf(map_file, "%s/%s", map_path[index], "pois.db");
        printf("m_modules[i].db_hndl=%p \n", m_modules[3].db_hndl);
        if (m_modules[3].db_hndl == NULL) {
            m_modules[3].db_hndl = db_init(map_file);
        }

        memset(&(m_modules[3].mlp_fh), 0, sizeof(m_modules[3].mlp_fh));
        return 0;
    } else {
        printf("BHBHBHBHBH [土地范围外] \n");


        // 3. 第二次判断：坐标是否在道路地图范围内
        // 先打开道路文件
        sprintf(map_file, "%s/%s", map_path[index], "roads.mlp");
        printf("have_open_the_map_file = %s \n", map_file);
        m_modules[0].mlp_fh = fopen(map_file, "r");
        printf("fs_open_ret = %p \n", m_modules[0].mlp_fh);

        sprintf(map_file, "%s/%s", map_path[index], "roads.idx");
        printf("have_open_the_map_file = %s \n", map_file);
        m_modules[0].idx_fh = fopen(map_file, "r");
        printf("fs_open_ret = %p \n", m_modules[0].idx_fh);

        if (1 == location_is_in_mapfile_repeat(m_rect, coord)) {
            // 3.1 道路范围内：打开水域文件+建筑物数据库+等高线路径
            // 打开水域文件
            sprintf(map_file, "%s/%s", map_path[index], "water.mlp");
            printf("have_open_the_map_file = %s \n", map_file);
            m_modules[2].mlp_fh = fopen(map_file, "r");
            printf("fs_open_ret = %p \n", m_modules[2].mlp_fh);

            sprintf(map_file, "%s/%s", map_path[index], "water.idx");
            printf("have_open_the_map_file = %s \n", map_file);
            m_modules[2].idx_fh = fopen(map_file, "r");
            printf("fs_open_ret = %p \n", m_modules[2].idx_fh);

            // 打开建筑物名称数据库
            sprintf(map_file, "%s/%s", map_path[index], "landuse.db");
            m_modules[1].db_hndl = db_init(map_file);
            printf("ZAm_modules[i].db_hndl=%p \n", m_modules[1].db_hndl);

            // 设置等高线文件路径
            set_contour_filepath(map_path[index]);
            printf("map_open_contour_file = %s \n", map_path[index]);

            // 打开道路名称文件
            sprintf(map_file, "%s/%s", map_path[index], "roads.db");
            printf("m_modules[i].db_hndl=%p \n", m_modules[0].db_hndl);
            if (m_modules[0].db_hndl == NULL) {
                m_modules[0].db_hndl = db_init(map_file);
            }

            // 打开poi文件
            sprintf(map_file, "%s/%s", map_path[index], "pois.idx");


            if (m_modules[3].idx_fh > 0) {
                fclose(m_modules[3].idx_fh);
                m_modules[3].idx_fh = NULL;
            }
            if (m_modules[3].idx_fh <= 0) {
                m_modules[3].idx_fh = fopen(map_file, "r");
                printf("fs_open_ret = %p \n", m_modules[3].idx_fh);
            }

            // 打开建筑物名称文件
            sprintf(map_file, "%s/%s", map_path[index], "pois.db");
            printf("m_modules[i].db_hndl=%p \n", m_modules[3].db_hndl);
            if (m_modules[3].db_hndl == NULL) {
                m_modules[3].db_hndl = db_init(map_file);
            }

            memset(&(m_modules[3].mlp_fh), 0, sizeof(m_modules[3].mlp_fh));

            return 0;
        } else {

            // 打开水域文件
            sprintf(map_file, "%s/%s", map_path[index], "water.mlp");
            printf("have_open_the_map_file = %s \n", map_file);
            m_modules[2].mlp_fh = fopen(map_file, "r");
            printf("fs_open_ret = %p \n", m_modules[2].mlp_fh);

            sprintf(map_file, "%s/%s", map_path[index], "water.idx");
            printf("have_open_the_map_file = %s \n", map_file);
            m_modules[2].idx_fh = fopen(map_file, "r");
            printf("fs_open_ret = %p \n", m_modules[2].idx_fh);

            // 第三次判断：坐标是否在水域地图范围内
            if (1 == location_is_in_mapfile_repeat_by_water(m_rect, coord)) {
                // 3.2.1 水域范围内：打开建筑物数据库+等高线路径
                sprintf(map_file, "%s/%s", map_path[index], "landuse.db");
                m_modules[1].db_hndl = db_init(map_file);
                printf("ZAm_modules[i].db_hndl=%p \n", m_modules[1].db_hndl);

                set_contour_filepath(map_path[index]);
                printf("map_open_contour_file = %s \n", map_path[index]);

                // 打开道路名称文件
                sprintf(map_file, "%s/%s", map_path[index], "roads.db");
                printf("m_modules[i].db_hndl=%p \n", m_modules[0].db_hndl);
                if (m_modules[0].db_hndl == NULL) {
                    m_modules[0].db_hndl = db_init(map_file);
                }

                // 打开poi文件
                sprintf(map_file, "%s/%s", map_path[index], "pois.idx");


                if (m_modules[3].idx_fh > 0) {
                    fclose(m_modules[3].idx_fh);
                    m_modules[3].idx_fh = NULL;
                }
                if (m_modules[3].idx_fh <= 0) {
                    m_modules[3].idx_fh = fopen(map_file, "r");
                    printf("fs_open_ret = %p \n", m_modules[3].idx_fh);
                }

                // 打开建筑物名称文件
                sprintf(map_file, "%s/%s", map_path[index], "pois.db");
                printf("m_modules[i].db_hndl=%p \n", m_modules[3].db_hndl);
                if (m_modules[3].db_hndl == NULL) {
                    m_modules[3].db_hndl = db_init(map_file);
                }


                memset(&(m_modules[3].mlp_fh), 0, sizeof(m_modules[3].mlp_fh)); //

                return 0;
            } else {
                // 3.2.2 所有范围外：关闭水域文件，返回失败
                fclose(m_modules[0].mlp_fh);
                fclose(m_modules[0].idx_fh);
                fclose(m_modules[1].mlp_fh);
                fclose(m_modules[1].idx_fh);
                fclose(m_modules[2].mlp_fh);
                fclose(m_modules[2].idx_fh);
                m_modules[0].mlp_fh = NULL;
                m_modules[0].idx_fh = NULL;
                m_modules[1].mlp_fh = NULL;
                m_modules[1].idx_fh = NULL;
                m_modules[2].mlp_fh = NULL;
                m_modules[2].idx_fh = NULL;
                fclose(m_modules[3].idx_fh);
                m_modules[3].idx_fh = NULL;

                printf("BHBHBHBHBH [所有地图范围外] \n");
                return -1;
            }
        }
    }
}


#endif

int nav_system_init_new(const char* filename, bool reverse);

// ============================================================
// 地图文件完整路径宏定义
// ============================================================

// 基础路径
#define MAP_RES_BASE_PATH "storage/sd1/C/target/"

#if 0
#define MAP_FILE_PATH "storage/sd1/C/target/"
#else
#define MAP_FILE_PATH "storage/sd1/C/target_new/"
#endif

#define MAP_PATH_TRACK_GPX  "storage/sd1/C/test_simpel.gpx"

int gps_map_file_open(void)
{

    char map_file[128];
    extern mlp_map_module_t m_modules[8];
    file_t fh;

    printf("open_map_file\n");

    /* 目录里有 .mhp 就整目录走新格式。新格式自带名字，不要再开 .db，
       也不要再开老的 .mlp/.idx（句柄池有限且不回收）。 */
    if (0 == map_mhp_try_open(MAP_FILE_PATH, m_draw_coord, 0)) {
        set_read_trk_filename(MAP_PATH_TRACK_GPX);

        int nav_ret = nav_system_init_new(MAP_PATH_TRACK_GPX, false);
        printf("TEST0712:nac_ret = %d \n", nav_ret);
        return 0;
    }

    // 1.打开土地文件（landuse.mlp + landuse.idx）
    sprintf(map_file, "%s%s", MAP_FILE_PATH, "landuse.mlp");
    fh = map_yzl_open(map_file, O_RDONLY);
    m_modules[1].mlp_fh = fh;
    printf("  landuse.mlp_fh = %p (ret=%d)\n", fh, (fh == NULL) ? -1 : 0);

    sprintf(map_file, "%s%s", MAP_FILE_PATH, "landuse.idx");
    fh = map_yzl_open(map_file, O_RDONLY);
    m_modules[1].idx_fh = fh;
    printf("  landuse.idx_fh = %p (ret=%d)\n", fh, (fh == NULL) ? -1 : 0);

    // 2.打开建筑物名称数据库（landuse.db）
    sprintf(map_file, "%s%s", MAP_FILE_PATH, "landuse.db");
    m_modules[1].db_hndl = db_init(map_file);
    printf("  landuse.db_hndl = %p\n", m_modules[1].db_hndl);

    // 3.打开道路文件（roads.mlp + roads.idx）
    sprintf(map_file, "%s%s", MAP_FILE_PATH, "roads.mlp");
    fh = map_yzl_open(map_file, O_RDONLY);
    m_modules[0].mlp_fh = fh;
    printf("  roads.mlp_fh = %p (ret=%d)\n", fh, (fh == NULL) ? -1 : 0);

    sprintf(map_file, "%s%s", MAP_FILE_PATH, "roads.idx");
    fh = map_yzl_open(map_file, O_RDONLY);
    m_modules[0].idx_fh = fh;
    printf("  roads.idx_fh = %p (ret=%d)\n", fh, (fh == NULL) ? -1 : 0);

    // 打开道路名称数据库（roads.db）
    sprintf(map_file, "%s%s", MAP_FILE_PATH, "roads.db");
    m_modules[0].db_hndl = db_init(map_file);
    printf("  roads.db_hndl = %p\n", m_modules[0].db_hndl);

    // 4.打开水域文件（water.mlp + water.idx）
    sprintf(map_file, "%s%s", MAP_FILE_PATH, "water.mlp");
    fh = map_yzl_open(map_file, O_RDONLY);
    m_modules[2].mlp_fh = fh;
    printf("  water.mlp_fh = %p (ret=%d)\n", fh, (fh == NULL) ? -1 : 0);

    sprintf(map_file, "%s%s", MAP_FILE_PATH, "water.idx");
    fh = map_yzl_open(map_file, O_RDONLY);
    m_modules[2].idx_fh = fh;
    printf("  water.idx_fh = %p (ret=%d)\n", fh, (fh == NULL) ? -1 : 0);

    // 5.打开POI索引文件（pois.idx）
    sprintf(map_file, "%s%s", MAP_FILE_PATH, "pois.idx");
    fh = map_yzl_open(map_file, O_RDONLY);
    m_modules[3].idx_fh = fh;
    printf("  pois.idx_fh = %p (ret=%d)\n", fh, (fh == NULL) ? -1 : 0);

    // 打开POI数据库（pois.db）
    sprintf(map_file, "%s%s", MAP_FILE_PATH, "pois.db");
    m_modules[3].db_hndl = db_init(map_file);
    printf("  pois.db_hndl = %p\n", m_modules[3].db_hndl);

    printf("map files opened\n");
    // 打开轨迹文件
    set_read_trk_filename(MAP_PATH_TRACK_GPX);

    // 初始化导航算法
    int nav_ret = nav_system_init_new(MAP_PATH_TRACK_GPX, false);
    printf("TEST0712:nac_ret = %d \n", nav_ret);

    return 0;
}


void map_close_files()
{
    printf("map_close_files_v2 \n");
    int i;
    int tmp = -1;
    for (i = 0; i < 8; i++) {
//    	printf("TEST=>i=%d \n",i);
        /* 新格式槽位：句柄、内存、scheme 一起由 mhp_layer_close() 收拾，
           不能只 fclose(mlp_fh)，否则 mhp_priv 那几块缓冲就漏了。 */
        if (MAP_SCHEME_MHP == m_modules[i].scheme) {
            mhp_layer_close(&m_modules[i]);
            continue;
        }
        if ((memcmp(&m_modules[i].mlp_fh, &tmp, sizeof(m_modules[i].mlp_fh))) != 0) {
            fclose(m_modules[i].mlp_fh);
            memset(&(m_modules[i].mlp_fh), -1, sizeof(m_modules[i].mlp_fh));

        }
        if ((memcmp(&m_modules[i].idx_fh, &tmp, sizeof(m_modules[i].idx_fh))) != 0) {
            fclose(m_modules[i].idx_fh);
            memset(&(m_modules[i].idx_fh), -1, sizeof(m_modules[i].idx_fh));

        }
//		printf("CYm_modules[i].db_hndl=%p \n",m_modules[i].db_hndl);
        if (NULL != m_modules[i].db_hndl) {
            db_uninit(&m_modules[i].db_hndl);
        } else {
            printf("m_modules[i].db_hndl = NULL \n");
        }

    }
    printf("map_close_files_over \n");

}

int map_reopen_files(char* file_name, utl_geo_coord_t coord)
{
    printf("map_reopen_files_name = %s \n", file_name);
    return mlp_map_open_multi_file(file_name, coord);
}




int mult_open_status(utl_geo_coord_t coord)
{
    printf("YYY_the_mult_res_total = %d \n", gps_map_info.mult_res_total);

    if (gps_map_info.mult_res_total == 0) {
        return -1;
    }


    if (gps_map_info.mult_res_total >= 1) {

        if (0 == gps_map_mult_res_check_open(gps_map_info.mult_res_active, coord)) {
            printf("EEEEEEEEEEE \n");
            return 0;
        }


        for (int i = 0; i < gps_map_info.mult_res_total ; i++) {
            if (0 == gps_map_mult_res_check_open(i, coord)) {
                printf("YYYYYYYYYYYYYYYY \n");
                gps_map_info.mult_res_active = i;
                return 0;
            }
        }
    }

    return -2;
}


/********************************************************
*
*	功能描述：	检查当前经纬度是否在
*
*		参数： 当前位置
*
********************************************************/
int check_cur_is_in_mapfile(utl_geo_coord_t coord)
{
//	int reselt = 1
    m_rect.height = gfx_wdth;
    m_rect.width = gfx_hght;

    int ret =  location_is_in_mapfile(m_rect, coord);
    printf("check_cur_is_in_mapfile:ret = %d \n", ret);
    if (ret == 1) {
        return 1;
    } else {
        gps_map_info.mult_res_active = 0;
        gps_map_info.mult_res_total = 0;
        return 0;
    }
}


/********************************************************
*
*	功能描述：	检查当前经纬度是否在,不在则进行文件搜索
*
*		参数： 当前位置
*	  返回值： 1 - 成功         0 - 失败
*
********************************************************/

int gps_check_cur_coord(utl_geo_coord_t coord, char* folder_name)
{
    int ret = check_cur_is_in_mapfile(coord);

    if (0 == ret) {
        map_close_files();

        int open_flag = map_reopen_files(folder_name, coord);
        if (open_flag == 0) {
            return 1;
        } else {
            return 0;
        }
    }
    return ret;
}

/*********************************************************************
 *
 *  Function: search_map_dir
 *
 *  Description: Find out how many country maps are under the MAP folder.
 *
 *  Parameters:
 *      - path: The path of the folder to be searched.
 *
 *  Return:
 *      - The number of country maps found.
 *
 *********************************************************************/
int search_map_dir(char *path)
{
#ifdef CONFIG_JL_FS_HAS_DIRENT
    // 要扫描的文件夹路径
    int err = 0;
    int map_num = 0;
    char map_trk_path[50] = {0};
    char map_name[MAX_FILES][20] = {0};

    // 打开文件夹
    DIR *dir_ptr = opendir(path);

    if (dir_ptr == NULL) {
        printf("Unable to open %s \n", path);
        return 0;
    }
    int path_length = strlen(path);
    // 使用 memcpy 复制路径到 map_trk_path
    memcpy(map_trk_path, path, path_length + 1); // 注意加上终止的 '\0'

    printf("HHH_the_map_trk_path = %s \n", map_trk_path);
    // 扫描文件夹
    while (1) {
        struct dirent *entry = readdir(dir_ptr);

        if (entry == NULL) {
            printf("Unable to read directory \n");
            break;
        }

        if (entry->d_name[0] == '\0') {
            break;
        }

        char tmp[50];
        memcpy(tmp, entry->d_name, 40);
        // 知道了国家名字
        printf("*Country_name = %s \n", tmp);

        strncat(map_trk_path, tmp, 30);

        strncpy(map_path[map_num], map_trk_path, sizeof(tmp) + 1);
        strncpy(map_name[map_num], entry->d_name, 40);
        printf("**the_trk_path = %s \n", map_trk_path);
        printf("**the_map_name = %s \n", entry->d_name);
        memset(map_trk_path + path_length, 0, 39); // 从数组的第11个字符开始，
        map_num++;
    }
    closedir(dir_ptr);

    // 打印动态字符串数组
    for (int i = 0; i < map_num; i++) {
        printf("map_path[%d] = %s \n", i, map_path[i]);
    }
    for (int i = 0; i < map_num; i++) {
        printf("map_name[%d] = %s \n", i, map_name[i]);
    }
    return map_num;
#else
    printf("search_map_dir: opendir not supported on JL platform\\n");
    return 0;
#endif
}

/*********************************************************************
 *
 *  Function: mlp_map_open_multi_file
 *
 *  Description: Open multiple map files under the specified path.
 *
 *  Parameters:
 *      - dir_name: The path of the directory containing map files.
 *      - coord: The coordinates to display on the map.
 *
 *  Return:
 *      - The result of opening the map files (success or failure).
 *
 *********************************************************************/
int mlp_map_open_multi_file(char *dir_name, utl_geo_coord_t coord)
{
    // 遍历MAP文件夹
    gps_map_info.mult_res_total = search_map_dir(dir_name);
    printf("QQQ_the_gps_map_info.mult_res_total = %d \n", gps_map_info.mult_res_total);

    // 获取地图文件打开状态
    int ret = mult_open_status(coord);
    return ret;
}

/*********************************************************************
 *
 *  Function: map_draw_track
 *
 *  Description: Send a message to draw a track.
 *
 *  Parameters:
 *      - coord_callback: The callback function to get coordinates.
 *      - color: The color of the track.
 *      - width: The width of the track.
 *
 *  Return: None
 *
 *********************************************************************/
void map_draw_track(mlp_get_coord_fun_t coord_callback, gfx_color_t color, uint16_t width)
{
    printf("***map_draw_track \n");
    if (m_is_busy == false) {
        g_fun = coord_callback;
        g_color = color;
        g_width = width;
        m_data_ready &= 0xFD;

        // 发送消息给任务
        struct app_msg msg = {0};
        msg.type = MSG_TACK_DATA;
        send_msg_to_map_task(&msg, sizeof(msg));
    }
}

extern void canvas_reflash();

/*********************************************************************
 *
 *  Function: crtl_check_map_draw
 *
 *  Description: Control the map to send a draw message.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *********************************************************************/
void crtl_check_map_draw(void)
{
    // 如果当前处于绘制状态
    if (m_is_busy == true) {
        // 如果当前绘制的不是正在显示的画布,并且也不是绘制过的画布
        if (gps_map_info.show_index != gps_map_info.draw_index && gps_map_info.scale_array_done[scale_count - SCALE_1_1KM] == 0) {
            // 则需要中断
            if (get_mlp_int_flag() == 0) {
                interrupt_flag = 1;
                set_mlp_int_flag(true); // 打断
                for (int i = 0; i < 50; i++) {
                    // 等待中断结束
                    os_time_dly(1);
                    // 只有等到绘画结束，且一轮绘制已完成了，才能解除中断
                    if (m_is_busy == false && gps_map_info.is_updata_done == 1) {
                        set_mlp_int_flag(false);
                        // 发送消息
                        os_time_dly(1);
                        struct app_msg msg = {0};
                        msg.type = MSG_MAP_DATA;
                        send_msg_to_map_task(&msg, sizeof(msg));
                        break;
                    }
                }
            }
        }
    } else {
        interrupt_flag = 0;
        // 发送消息给任务
        struct app_msg msg = {0};
        msg.type = MSG_MAP_DATA;
        send_msg_to_map_task(&msg, sizeof(msg));
    }
}

/*********************************************************************
 *
 *  Function: map_draw
 *
 *  Description: Map drawing API and used for recording.
 *
 *  Parameters:
 *      - scale: The scale for drawing the map.
 *
 *  Return: None
 *
 *********************************************************************/
void map_draw(int scale)
{
    int cur_map_index = judge_buf_index(scale_count);
    /****************** 要绘制的区域大小 ******************/
    m_rect.left = 0;
    m_rect.top = 0;
    m_rect.width = gfx_wdth;
    m_rect.height = gfx_hght;
    printf("QQQ_cur_map_index = %d ,FFF_the_map_mode = 0x%x ,m_draw_coord.lon = %f ,lat = %f \n", cur_map_index, m_mode, m_draw_coord.longitude, m_draw_coord.latitude);
    printf("QQQ_the_map_mode = 0x%x ,m_coord_min.lon = %f ,lat = %f \n", m_mode, m_coord_min.longitude, m_coord_min.latitude);
    printf("QQQ_the_map_mode = 0x%x ,m_coord_max.lon = %f ,lat = %f \n", m_mode, m_coord_max.longitude, m_coord_max.latitude);

    /****************** 整理地图的绘制信息 ******************/
    compute_map_center(cur_map_index, out_of_range);
    m_coord_min = m_coord_max = m_draw_coord;

    //根据比例尺，计算地图绘制的经纬度范围、绘制的比例尺等
    mlp_ratio_cal(m_draw_coord, scale);

    gps_map_info.map_ratio[cur_map_index].contour_draw_coord_min = m_coord_min;

    printf("sqw_the_cur_map_index = %d ,m_draw_coord.lon = %f ,lat = %f \n", cur_map_index, m_draw_coord.longitude, m_draw_coord.latitude);
    printf("sqw_the_cur_map_index = %d ,m_coord_min.lon = %f ,lat = %f \n", cur_map_index, m_coord_min.longitude, m_coord_min.latitude);
    printf("sqw_the_cur_map_index = %d ,m_coord_max.lon = %f ,lat = %f \n", cur_map_index, m_coord_max.longitude, m_coord_max.latitude);

    /****************** 发送地图绘制消息 ******************/
    m_data_ready &= 0xFE;
    crtl_check_map_draw();
}

/*********************************************************************
 *
 *  Function: map_parse_gpx
 *
 *  Description: Send a message to parse a GPX file.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *********************************************************************/
void map_parse_gpx(void)
{
    printf("***map_parse_gpx \n");
    if (m_is_busy == false) {
        m_data_ready &= 0xFB;

        // 发送消息给任务
        struct app_msg msg = {0};
        msg.type = MSG_GPX_PARSE;
        send_msg_to_map_task(&msg, sizeof(msg));
    }
}

/*********************************************************************
 *
 *  Function: map_draw_again
 *
 *  Description: Send a message to draw two other maps.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *********************************************************************/
void map_draw_again(void)
{
    if (m_is_busy == false) {
        //确定范围
        m_rect.left = 0;
        m_rect.top = 0;
        m_rect.width = gfx_wdth;
        m_rect.height = gfx_hght;

        // 发送消息给任务
        struct app_msg msg = {0};
        msg.type = MSG_MAP_DATA_2;
        send_msg_to_map_task(&msg, sizeof(msg));
    }
}

/*********************************************************************
 *
 *  Function: map_draw_nav
 *
 *  Description: In navigation mode, send a message to parse the track and redraw the map.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *********************************************************************/
void map_draw_nav()
{
    printf("***map_draw_nav \n");
    if (m_is_busy == false) {
        //发送轨迹解析消息
        map_parse_gpx();
    }
}

/*********************************************************************
 *
 *  Function: num_change
 *
 *  Description: Control the index of the next canvas to be drawn.
 *
 *  Parameters:
 *      - count: The current canvas index.
 *      - flag: 1 for zoom in, other values for zoom out.
 *
 *  Return:
 *      - The index of the next canvas to be drawn.
 *
 *********************************************************************/
int num_change(int count, int flag)
{
    int ret = 0;
    if (flag == 1) {
        count++;
        if (count == 3) {
            count = 0;
        }
    } else {
        count--;
        if (count == -1) {
            count = 2;
        }
    }
    ret = count;
    return ret;
}

extern int draw_flag_1031;

/* JL平台通过 sys_timer_get_ms() 获取毫秒时间戳 */

/*********************************************************************
 *
 *  Function: map_draw_line
 *
 *  Description: Map drawing function.
 *
 *  Parameters:
 *      - coord: The longitude and latitude range of the current canvas.
 *      - index: The index of the canvas to be drawn.
 *      - scale: The current display scale.
 *
 *  Return: None
 *
 *********************************************************************/
void map_draw_line(tree_rect_t coord, int index, int scale)
{
    // printf("map_draw_line:index = %d ,scale = %d ,out_of_range = %d \n", index, scale, out_of_range);
    // printf("TEST0804:the_cur_map_index = %d ,m_draw_coord.lon = %f ,lat = %f \n",
    //        index, m_draw_coord.longitude, m_draw_coord.latitude);
    // set_mlp_search_file_flag(0); //不能搜索文件
    // 1.如果绘制比例尺大于1km比例尺，或小于20m比例尺，则不绘画
    if (scale < SCALE_1_1KM || scale > SCALE_1_20M) {
        printf("GO_OUT \n");
        if (scale > SCALE_1_20M) {
            mlp_ratio_cal(m_draw_coord, scale_count - 1);
        }
        //比例尺太大了，也应该记录一下地图的相关信息
        gps_map_info.map_ratio[index].m_coord_draw = m_draw_coord;
        // set_mlp_search_file_flag(1); //能搜索文件
        return;
    }

#if (CONFIGE_ONE_BUF == 1)
    gps_map_info.scale_array_done[scale - 13] = 0;
#endif

#if 1
    //无需绘制的情况(只要当前比例尺绘制过，则无需再绘制)
    if (gps_map_info.scale_array_done[scale - SCALE_1_1KM] == 1) {
        draw_flag_1031 = 1;
        printf("map_draw_line:No_need_draw! \n");
        // set_mlp_search_file_flag(1); //能搜索文件
        return;
    }
#endif

    // 2.要绘制的画布缓冲区，并记录该index
    map_buf = gps_map_info.map_ratio[index].buff;
    gps_map_info.draw_index = index;
    set_draw_buffer_index(index);
    gps_map_info.draw_scale = scale;

    if (map_buf == NULL) {
        printf("map_draw_line:map_buf = NULL \n");
        // set_mlp_search_file_flag(1); //能搜索文件
        return;
    }

    // 3.如果不是通过放大或缩小，则需要全擦
    gfx_clear(MAP_BACKGROUND_COLOR); // 如果需要刷新，首先要全擦

    // 4.当前比例尺的画布绘制状态置0，只有画完了置1
    gps_map_info.scale_array_done[scale - SCALE_1_1KM] = 0;
    int another_index =  scale <= 15 ?  scale - SCALE_1_1KM + 3 : scale - SCALE_1_1KM - 3;
    gps_map_info.scale_array_done[another_index] = 0;

    // 5.画布准备开始绘制，先将画布的绘制状态等等置0
    gps_map_info.map_ratio[index].done = 0;
    clean_map_building_contour(index);

    coord.box[0] = m_coord_min.longitude;
    coord.box[1] = m_coord_min.latitude;
    coord.box[2] = m_coord_max.longitude;
    coord.box[3] = m_coord_max.latitude;

    // 清除道路名称数据
    extern void shp_clean_roads_data(void);
    shp_clean_roads_data();

    // printf("HHH_the_get_map_show_mode = %d \n", get_map_show_mode());

    // 6.开始绘制：如果是等高线模式，则不进行路网水域土地的回调
    if (get_map_show_mode() != CONTOUR_MODE) {
        void *cur_thread = NULL;

        unsigned int time1 = sys_timer_get_ms();

#if (LANDUSE_ENABLE == 1)
        landuse_callback(&coord);    //绘制土地
        draw_flag_1031 = 1;
#endif
#if (WATER_ENABLE == 1)
        water_callback(&coord);      //绘制水域
#endif

#if (ROAD_ENABLE == 1)
        MAP_ROAD_LAYER_BEGIN();
        loads_callback(&coord);      //绘制道路
        MAP_ROAD_LAYER_END();
#endif

        poi_callback(&coord);        //POI兴趣点

        unsigned int time2 = sys_timer_get_ms();

        // 计算时间差
        int time_diff = time2 - time1;

        // 打印时间差
        printf("Time difference: %d MS ,scale:%d \n", time_diff, scale);
    }

    // 7.开始绘制：如果不是常规模式，则进行等高线的回调
    if (get_map_show_mode() != ROUTINE_MODE) {
        contour_callback(&coord);
    }

    // 9.绘制完成，对应画布与比例尺的绘制状态置1，并刷新页面
    gps_map_info.map_ratio[index].done = 1;
    gps_map_info.scale_array_done[scale - SCALE_1_1KM] = 1;

    // printf("KKKK_map_draw_line_over \n");
    // set_mlp_search_file_flag(1); //能搜索文件
    m_data_ready |= 0x01;
    draw_flag_1031 = 1;
}

/*********************************************************************
 *
 *  Function: map_trk_get_pos
 *
 *  Description: Get the start and end points of the track.
 *
 *  Parameters:
 *      - start: Pointer to the start point.
 *      - end: Pointer to the end point.
 *
 *  Return: None
 *
 *********************************************************************/
void map_trk_get_pos(gfx_point_t *start, gfx_point_t *end)
{
    if (start != NULL && end != NULL) {
        if (revert_pos) {
            *start = g_end;
            *end = g_start;
        } else {
            *start = g_start;
            *end = g_end;
        }
    }
}

/*********************************************************************
 *
 *  Function: compute_map_center
 *
 *  Description: Calculate the center point of the map before drawing.
 *
 *  Parameters:
 *      - index: The index of the current canvas.
 *      - range_flag: Flag indicating if the current coordinates are out of range.
 *
 *  Return: None
 *
 *********************************************************************/
void compute_map_center(int index, int range_flag)
{
    if (gps_map_info.map_ratio[index].m_coord_draw.longitude != 0 && range_flag == 0) {
        m_draw_coord = gps_map_info.map_ratio[index].m_coord_draw;
    } else {
        gps_map_info.map_ratio[index].m_coord_draw = m_draw_coord;
    }
}

#define MAP_DIR_PATH "/MAP/map/"

extern lv_color_t *cbuf;

int name_show_flag;


void func(void *tx_buffer, uint16_t length)
{
    printf("func \n");
}






/*********************************************************************
 *
 *  Function: map_internal_process_in_map_thread
 *
 *  Description: Callback function for the map task. All map-related computations are notified to the map task via messages.
 *
 *  Parameters:
 *      - parameter: Pointer to the message to be processed.
 *
 *  Return: None
 *
 *********************************************************************/
uint8_t MLPMAP_LICENSE_CODE_LEN = 64; //字符128
static void map_internal_process_in_map_thread(void* parameter)
{
    printf("map_internal_process_in_map_thread \n");
    struct app_msg msg = {0};

    /******************* 从工厂区获取已保存的授权码【自定义，每家公司不一样】 *************************/
    uint8_t lisence_code[64] = {0};

#if defined(CONFIG_YZL_LICENSE_BF0_ENABLE)
    uint8_t divice_id[40] = {0};
    unsigned char result = Map_reply_id_addr(divice_id, func);
    printf("TEST:result = %d \n", result);
    for (int i = 0; i < 40; i++) {
        printf("%02X ", divice_id[i]);
    }
#endif



    /******************* 初始化地图资源 *************************/
    set_map_line_size_color();
#if (LANDUSE_ENABLE == 1 && WATER_ENABLE == 1)
    mlp_map_init(road_color_callback, landuse_color_callback, water_color_callback, contour_color_callback, lisence_code);
#elif (LANDUSE_ENABLE == 1 && WATER_ENABLE == 0)
    mlp_map_init(road_color_callback, landuse_color_callback, NULL, NULL, lisence_code);
#elif (LANDUSE_ENABLE == 0 && WATER_ENABLE == 1)
    mlp_map_init(road_color_callback, NULL, water_color_callback, NULL, lisence_code);
#else
    mlp_map_init(road_color_callback, NULL, NULL, NULL, lisence_code);
#endif

    m_draw_coord.longitude = 0;
    m_draw_coord.latitude = 0;
    /******************* 根据当前坐标m_draw_coord打开对应地图文件 *************************/
    int open_status = mlp_map_open_multi_file(MAP_DIR_PATH, m_draw_coord);
    if (open_status == 0) {
        printf(" Open_map_resource_success! \n");
    } else if (open_status == -1) {
        // 没有地图文件
        printf(" Have_no_map_file! \n");
    } else {
        // 没有正确的地图文件
        printf(" No_correct_map_file! \n");
    }

    m_draw_coord.longitude = 113.93999942726748;
    m_draw_coord.latitude = 22.54749580489947;

    extern int gps_check_cur_coord(utl_geo_coord_t coord, char* folder_name);
    gps_check_cur_coord(m_draw_coord, MAP_DIR_PATH);

    //这里第一次进入地图，先绘制一遍
    map_draw(scale_count);



    for (;;) {
        /******************* 以阻塞的方式接收消息 *************************/
        printf("MAP_MSG: %d \n", msg.type);
        int ret = os_sem_pend(&map_sem, 0);
        msg.type = (map_msg_type)map_cmd;
        printf("MAP_MSG: %d \n", msg.type);

        switch (msg.type) {
        case MSG_MAP_DATA: {
            if (m_is_busy == false) {
                m_is_busy = true;
                int map_draw_index = judge_buf_index(scale_count);

                gps_map_info.is_updata_done = 0; // 开始新一轮刷新
                map_draw_line(m_coord, map_draw_index, scale_count);
                gps_map_info.is_updata_done = 1; // 本轮刷新结束

                m_data_ready |= 0x01;
                m_is_busy = false;
            }
            map_status = MAP_STATUS;

            draw_flag_1031 = 1;
            break;
        }
        case MSG_TACK_DATA: {
#if 0
            if (m_is_busy == false) {
                double lat, lon;
                uint32_t cnt;
                gfx_point_t last_point;
                gfx_point_t cur_point;
                utl_geo_coord_t coord;
                m_is_busy = true;
                cnt = 0;

                /*********************** 绘制前先计算轨迹相关信息 *******************************/
                int cur_map_index = gps_map_info.show_index;
                printf("AAA_the_cur_map_index = %d ,scale_count = %d \n", cur_map_index, scale_count);
                m_draw_coord = gps_map_info.map_ratio[cur_map_index].m_coord_draw;
                printf("AAA_the_map_ratio.[%d].m_coord_draw.lon=%f,lat=%f \n", cur_map_index, gps_map_info.map_ratio[cur_map_index].m_coord_draw.longitude, gps_map_info.map_ratio[cur_map_index].m_coord_draw.latitude);
                m_coord_min = m_draw_coord;
                mlp_ratio_cal(m_draw_coord, scale_count);
                /********************************  OVER  ************************************/

                gps_map_info.map_ratio[cur_map_index].cur_point_show = 0;
                map_buf = gps_map_info.map_ratio[cur_map_index].buff;

                switch (m_mode) {
                // 如果时记录|导航模式
                case NAV_MODE:
                case REC_MODE:
                    while (g_fun(&lon, &lat)) {
                        coord.longitude = lon;
                        coord.latitude = lat;
                        printf("#lon=%f,lat=%f\n", coord.longitude, coord.latitude);
                        // 通过当前经纬度，获取当前点在屏幕上的坐标
                        map_coord_get_pos(coord, &cur_point);
                        if (cnt > 0) {
                            printf("TrkREC_MODE_x1 = %d ,y1 = %d ,x2 = %d ,y2 = %d cnt=%d\n", last_point.x, (m_rect.top + m_rect.height) - last_point.y, cur_point.x, (m_rect.top + m_rect.height) - cur_point.y, cnt);
                            /* 轨迹线是导航叠加层，不是地图要素：它是画在地图之后盖上去的，
                             * 按层级判的话必须排在道路之上，否则穿过路口的地方会被路面
                             * 切成一段一段（红线被路面切断那个老问题）。这里就是"这一类
                             * 是什么"的地方，所以级别在这里登记。 */
                            gfx_color_layer_set(GFX_LAYER_ROUTE, g_color);
                            gfx_draw_line(last_point.x, (m_rect.top + m_rect.height) - last_point.y, cur_point.x, (m_rect.top + m_rect.height) - cur_point.y, g_color, g_width);
                        } else {
                            g_start = cur_point;
                        }
                        cnt++;
                        // 获取轨迹点的起点|终点
                        last_point = cur_point;
                    }
                    break;

                case RET_MODE:
                    while (g_fun(&lon, &lat)) {
                        coord.longitude = lon;
                        coord.latitude = lat;
                        printf("#lon=%f,lat=%f\n", coord.longitude, coord.latitude);
                        map_coord_get_pos(coord, &cur_point);
                        if (cnt > 0) {
                            printf("TrkRET_MODE__x1 = %d ,y1 = %d ,x2 = %d ,y2 = %d cnt=%d,num_of_tra=%d \n", last_point.x, (m_rect.top + m_rect.height) - last_point.y, cur_point.x, (m_rect.top + m_rect.height) - cur_point.y, cnt, num_of_tra);
                            if (num_of_tra <= cnt) { // 如果走错的话，则需要标记为红色
                                gfx_color_layer_set(GFX_LAYER_ROUTE, error_color);   /* 走错标红：同上，导航线层级 */
                                gfx_draw_line(last_point.x, (m_rect.top + m_rect.height) - last_point.y, cur_point.x, (m_rect.top + m_rect.height) - cur_point.y, error_color, g_width);
                                if (num_of_tra == cnt) {
                                    g_end = last_point;
                                    g_end.y = (m_rect.top + m_rect.height) - g_end.y;
                                }
                            } else {
                                gfx_color_layer_set(GFX_LAYER_ROUTE, g_color);        /* 正常轨迹：导航线层级 */
                                gfx_draw_line(last_point.x, (m_rect.top + m_rect.height) - last_point.y, cur_point.x, (m_rect.top + m_rect.height) - cur_point.y, g_color, g_width);
                            }
                        } else {
                            g_start = cur_point;
                        }
                        cnt++;
                        last_point = cur_point;
                    }
                    break;
                }
//                    if (cnt >= 2)
//                    {
//                        g_end = last_point;
//                        g_start.y = (m_rect.top + m_rect.height) - g_start.y;
//                        g_end.y = (m_rect.top + m_rect.height) - g_end.y;
//                    }
                if (cnt >= 2) {
                    g_start.y = (m_rect.top + m_rect.height) - g_start.y;
                    if (RET_MODE != get_map_mode()) {
                        g_end = last_point;
                        g_end.y = (m_rect.top + m_rect.height) - g_end.y;
                    }
                }

                double cur_lat, cur_lon;
                NavigationPrompt prompt;

                cur_lat = m_draw_coord.latitude;
                cur_lon = m_draw_coord.longitude;

                /* 从 GPS 速度快照获取真实速度 */
                uint32_t gps_speed_mmps = 0;
                map_get_gps_snapshot(NULL, NULL, &gps_speed_mmps, NULL);
                double real_speed_ms = (double)gps_speed_mmps / 1000.0;

                // 获取当前导航提醒
                int offset_status = get_track_offset_status();
                prompt = nav_system_update_new(cur_lat, cur_lon, 0.0, real_speed_ms, offset_status);


                // 总距离，接着获取剩余距离
                float distance_all = get_total_route_length();
                extern float get_navi_remaindistance(float trackdistance, float lonx, float laty, int liv_trackjudge);
                get_navi_remaindistance(distance_all, cur_lon, cur_lat, offset_status);

                //************************* 画虚线 **************************
                if ((m_mode == NAV_MODE) || (m_mode == RET_MODE)) {
                    gfx_point_t start, end, cur, cur_point;
                    gfx_color_t start_color, end_color, cur_color;

                    map_coord_get_pos(m_cur_coord, &cur);
                    printf("LL_the_cur.x = %d,y = %d \n", cur.x, cur.y);
                    cur_point.x = cur.x;
                    cur_point.y = (m_rect.top + m_rect.height) - cur.y;

                    map_trk_get_pos(&start, &end);

                    if (revert_pos) {
                        start_color = GFX_RGB(255, 0, 0);
                        end_color = GFX_RGB(0, 255, 0);
                    } else {
                        end_color = GFX_RGB(255, 0, 0);
                        start_color = GFX_RGB(0, 255, 0);
                    }

                    gfx_color_set(start_color);
                    gfx_fill_circle(start.x, start.y, 6);
                    gfx_color_set(end_color);
                    gfx_fill_circle(end.x, end.y, 6);
                    gfx_draw_dash_line(cur_point.x, cur_point.y, start.x, start.y, start_color, 4, 12);
                    gfx_draw_dash_line(cur_point.x, cur_point.y, end.x, end.y, end_color, 4, 12);
                    printf("start_point.x = %d,y = %d \n", start.x, start.y);
                    printf("end_point.x = %d,y = %d \n", end.x, end.y);
                    printf("cur_point.x = %d,y = %d \n", cur_point.x, cur_point.y);
                }

                //绘制当前点
                gfx_point_t cur1, cur_point1;
                gfx_color_t cur_color;
                map_coord_get_pos(m_cur_coord, &cur1);
                printf("XX_the_cur.x = %d,y = %d \n", cur1.x, cur1.y);
                cur_point1.x = cur1.x;
                cur_point1.y = (m_rect.top + m_rect.height) - cur1.y;
                printf("XX_the_cur_point.x = %d,y = %d \n", cur_point1.x, cur_point1.y);

                cur_color = GFX_RGB(255, 255, 255);
                gfx_color_set(cur_color);
                gfx_fill_circle(cur_point1.x, cur_point1.y, 10);
                map_status = FLUSH_STATUS;
                m_data_ready |= 0x02;
                m_is_busy = false;
            }

            draw_flag_1031 = 1;
            break;
#endif
        }
        case MSG_GPX_PARSE: {
            if (m_is_busy == false) {

                double min_lat, min_lon, max_lat, max_lon;
                if (trk_get_border_new(&min_lon, &min_lat, &max_lon, &max_lat)) {
                    m_draw_coord.latitude = (min_lat + max_lat) / 2;
                    m_draw_coord.longitude = (min_lon + max_lon) / 2;
                    scale_count = mlp_calc_scale(min_lon, min_lat, max_lon, max_lat, gfx_wdth);

                    // printf("OOO_the_scale_count = %d \n", scale_count);
                    int map_index = judge_buf_index(scale_count);
                    gps_map_info.show_index = map_index;
                    out_of_range = 1;
                    memset(gps_map_info.scale_array_done, 0, sizeof(gps_map_info.scale_array_done));
                    // printf("OOO_m_draw_coord.lon = %f ,lat = %f \n", m_draw_coord.longitude, m_draw_coord.latitude);
                }


                m_data_ready |= 0x04;
                m_is_busy = false;
            }

            map_draw(scale_count);
            draw_flag_1031 = 1;

            break;
        }
        case MSG_MAP_DATA_2: {
            if (m_is_busy == false) {
                os_time_dly(10);
                m_is_busy = true;

                int cur_map = gps_map_info.show_index;    // 当前展示的地图index
                int right_left = 0;                       // 即将绘制的地图位于当前展示地图的左or右
                int again_scale = 0;                      // 即将绘制的地图的比例尺

                //当前展示地图的左侧地图是否绘制了
                if (gps_map_info.scale_array_done[scale_count - 12] == 0) {
                    right_left = 2;
                    again_scale = scale_count + 1;
                } else if (gps_map_info.scale_array_done[scale_count - 14] == 0) {
                    right_left = 1;
                    again_scale = scale_count - 1;
                } else {
                    m_is_busy = false;
                    break;
                }

                //确定当前准备绘制的地图index
                int ready_draw_index = num_change(cur_map, right_left);

                //确定当前地图的中心点坐标与经纬度范围
                compute_map_center(ready_draw_index, out_of_range);
                m_coord_min = m_coord_max = m_draw_coord;
                mlp_ratio_cal(m_draw_coord, again_scale);

                gps_map_info.map_ratio[ready_draw_index].contour_draw_coord_min = m_coord_min;

                gps_map_info.is_updata_done = 0; // 开始新一轮刷新
                map_draw_line(m_coord, ready_draw_index, again_scale);
                gps_map_info.is_updata_done = 1; // 本轮刷新结束

                //将地图相关数据(当前点，比例尺等)回到当前地图状态
                if (gps_map_info.map_ratio[cur_map].m_coord_draw.latitude != 0) {
                    m_draw_coord = gps_map_info.map_ratio[cur_map].m_coord_draw;
                }
                m_coord_min = m_coord_max = m_draw_coord;
                mlp_ratio_cal(m_draw_coord, scale_count);

                m_is_busy = false;
            }

            draw_flag_1031 = 1;
            break;
        }
        default:
            break;
        }
    }
}

extern lv_obj_t *origin_canvas;

/*********************************************************************
 *
 *  Function: map_data_ready
 *
 *  Description: Get the map data ready status.
 *
 *  Parameters: None
 *
 *  Return:
 *      - The map data ready status.
 *
 *********************************************************************/
uint8_t map_data_ready(void)
{
    return m_data_ready;
}

/*********************************************************************
 *
 *  Function: map_draw_trk_and_dash
 *
 *  Description: Send a message to draw the track and dashed lines.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *********************************************************************/
void map_draw_trk_and_dash()
{
    printf("***map_draw_trk_and_dash \n");
    if (m_is_busy == false) {
        switch ((m_mode & (~VIW_MODE))) {
        case NAV_MODE:
            map_draw_track(trk_get_coordinate_new, GFX_RGB(0, 0, 255), 5);
            break;
        case REC_MODE:
            map_draw_track(record_get_coordinate_new, GFX_RGB(18, 192, 108), 8);
            break;
        case RET_MODE:
            map_draw_track(record_get_coordinate_new, GFX_RGB(18, 192, 108), 8);
            break;
        case POS_MODE:
        default:
            map_status = FLUSH_STATUS;
            break;
        }
    }
}



gfx_point_t lvgl_draw_line[LVGL_DRAW_LINE_NUM];
static uint16_t map_render_route_point_count;

/* 后台只收集路线顶点；圆角折线由前台 LVGL 线程绘制，避免后台线程触碰
 * lv_canvas，同时保留旧路径可靠的转角连接效果。 */
/* ---- 路线点的原始坐标缓存 ----
 * trk_get_coordinate_new() 每调一次都可能去开一次 .gpx 文件；原来每画一帧都
 * 从头读一遍（日志里每帧一条 upcase_name = test~61.gpx）。参考实现
 * map_demo_map.c 的做法是：**只读一次**，把经纬度缓存下来，之后每帧只做
 * 投影；路线换了（重开导航）才清缓存重读。这里照做。 */
#define MAP_ROUTE_CACHE_MAX 64
static utl_geo_coord_t map_route_raw[MAP_ROUTE_CACHE_MAX];
static uint16_t map_route_raw_num;
static bool map_route_raw_valid;
/* 导航是否已成功初始化。没起来就没有路线可读（trk 句柄没打开时每次调用都会
 * 去开一个空文件名，既失败又打日志）。由 nav_system_init_new() 维护。 */
static bool map_route_active;

static void map_render_route_cache_reset(void)
{
    map_route_raw_valid = false;
    map_route_raw_num = 0;
}

static void map_render_collect_route_points(void)
{
    utl_geo_coord_t route_coord;
    gfx_point_t point;
    uint16_t count = 0;
    uint16_t i;

    map_render_route_point_count = 0;
    if (!map_route_active) {
        return;
    }

    if (!map_route_raw_valid) {
        double lon;
        double lat;
        uint16_t n = 0;

        /* 读到底：trk 读到 EOF 才会关闭句柄并绕回开头。超出缓存上限的点丢掉
         * （叠加层只画前 LVGL_DRAW_LINE_NUM 个，不影响显示）。 */
        while (trk_get_coordinate_new(&lon, &lat)) {
            if (n < MAP_ROUTE_CACHE_MAX) {
                map_route_raw[n].longitude = lon;
                map_route_raw[n].latitude = lat;
                n++;
            }
        }
        map_route_raw_num = n;
        map_route_raw_valid = true;
    }

    for (i = 0; i < map_route_raw_num && count < LVGL_DRAW_LINE_NUM; i++) {
        route_coord = map_route_raw[i];
        map_coord_get_pos(route_coord, &point);
        point.y = m_rect.top + m_rect.height - point.y;
        /* 完整帧已在 CPU 端旋转，路线点也要使用同一变换，供前台 LVGL
         * 在零角度画布上直接绘制。 */
        gfx_map_frame_transform_point(&point);
        lvgl_draw_line[count++] = point;
    }
    map_render_route_point_count = count;
}

uint16_t map_render_copy_route_points(gfx_point_t *points,
                                      uint16_t max_points)
{
    uint16_t count = map_render_route_point_count;

    if (points == NULL || max_points == 0) {
        return 0;
    }
    if (count > max_points) {
        count = max_points;
    }
    if (count > 0) {
        memcpy(points, lvgl_draw_line, (size_t)count * sizeof(*points));
    }
    return count;
}

/*********************************************************************
 *
 *  Function: test_draw_map
 *
 *  Description: Test function for scale map drawing.
 *
 *  Parameters:
 *      - scale: The scale for drawing the map.
 *
 *  Return: None
 *
 *********************************************************************/
void test_draw_map(int scale)
{
    uint32_t total_start_time = lv_tick_get();

    m_rect.left = 0;
    m_rect.top = 0;
    m_rect.width = gfx_wdth;
    m_rect.height = gfx_hght;

    utl_geo_coord_t coord_cur = m_draw_coord;

    m_coord_min = coord_cur;
    m_coord_max = coord_cur;

    mlp_ratio_cal(coord_cur, scale);

    printf("sqw_m_draw_coord.lon = %f ,lat = %f \n", m_draw_coord.longitude, m_draw_coord.latitude);
    printf("sqw_m_coord_min.lon = %f ,lat = %f \n", m_coord_min.longitude, m_coord_min.latitude);
    printf("sqw_m_coord_max.lon = %f ,lat = %f \n", m_coord_max.longitude, m_coord_max.latitude);

    extern lv_color_t *cbuf1;
    map_buf = cbuf1;
    m_coord.box[0] = m_coord_min.longitude;
    m_coord.box[1] = m_coord_min.latitude;
    m_coord.box[2] = m_coord_max.longitude;
    m_coord.box[3] = m_coord_max.latitude;

    gfx_clear(MAP_BACKGROUND_COLOR);

    clean_map_building_contour(0);

    // 开始时间
    uint32_t start_time = lv_tick_get();

    landuse_callback(&m_coord);
    //water_callback(&m_coord);
#if (ROAD_ENABLE == 1)
    MAP_ROAD_LAYER_BEGIN();
    loads_callback(&m_coord);
    MAP_ROAD_LAYER_END();
#endif
    poi_callback(&m_coord);

    // 结束时间
    uint32_t end_time = lv_tick_get();

    printf("[MAP_PERF] test_draw_map features=%ums\n", end_time - start_time);

#if 1

    // 这里加上轨迹的绘制
    extern bool trk_get_coordinate_new(double* lon, double* lat);
    g_fun = trk_get_coordinate_new;
    g_color = GFX_RGB(0, 0, 255);
    g_width = 8;
    double lon, lat;
    gfx_point_t last_point;
    gfx_point_t cur_point;
    utl_geo_coord_t coord;




    memset(&lvgl_draw_line, 0, sizeof(lvgl_draw_line));
    int cnt = 0;
    // 清空用于存储轨迹的缓冲区
    // memset(&trk_buf_for_draw,0,sizeof(trk_buf_for_draw));
    while (g_fun(&lon, &lat)) {
        coord.longitude = lon;
        coord.latitude = lat;
        // printf("AAA_coord.lon = %f ,lat = %f ,lon = %f ,lat = %f  \n",coord.longitude,coord.latitude,lon,lat);

        map_coord_get_pos(coord, &cur_point);

        lvgl_draw_line[cnt].x = cur_point.x;
        lvgl_draw_line[cnt].y = (m_rect.top + m_rect.height) - cur_point.y;
        if (cnt > 0) {
            // printf("MSG_TACK_DATA:AAAA_x1 = %d ,y1 = %d ,x2 = %d ,y2 = %d ,m_rect.top + m_rect.height = %d ,cnt = %d \n", last_point.x, (m_rect.top + m_rect.height) - last_point.y, cur_point.x, (m_rect.top + m_rect.height) - cur_point.y, m_rect.top + m_rect.height, cnt);
            //gfx_draw_line(last_point.x, (m_rect.top + m_rect.height) - last_point.y, cur_point.x, (m_rect.top + m_rect.height) - cur_point.y, g_color, g_width);
        } else {
            g_start = cur_point;
            g_start.y = m_rect.top + m_rect.height - g_start.y;
        }
        cnt++;
        last_point = cur_point;
        g_end = last_point;
        g_end.y = m_rect.top + m_rect.height - g_end.y;
    }
    // 绘制结束






    gfx_color_t end_color = GFX_RGB(255, 0, 0);
    gfx_color_t start_color = GFX_RGB(0, 255, 0);

    gfx_color_set(start_color);
    gfx_fill_circle(g_start.x, g_start.y, 6);

    gfx_color_set(end_color);
    gfx_fill_circle(g_end.x, g_end.y, 6);
#endif

    printf("[MAP_PERF] test_draw_map total=%ums\n",
           lv_tick_get() - total_start_time);
}

/*
 * 为 LVGL 双缓冲显示器绘制一张完整帧。
 *
 * 旧绘制路径从 gps_map_info.map_ratio[] 选择缓冲，之后 UI 再使用同一份状态。
 * 这对正在显示的 LVGL 画布不安全：地图线程可能在 LVGL 读取时开始清除它。
 * 此路径改为接收显式目标缓冲，仅由预加载工作线程调用，不包含 lv_obj/lv_canvas
 * 操作；缓冲完成后将投影边界副本返回给调用者。
 */
static void map_render_configure_frame_transform(uint16_t width, uint16_t height, int16_t heading_tenths,
        uint16_t *source_width, uint16_t *source_height)
{
    *source_width = width;
    *source_height = height;
    if (heading_tenths != 0) {
        int16_t transform_angle_tenths = (int16_t)((3600 - heading_tenths) % 3600);
        double angle = (double)transform_angle_tenths * MAP_TASK_PI / 1800.0;
        double abs_cos = fabs(cos(angle));
        double abs_sin = fabs(sin(angle));

        /* 只扩大 SDK 查询的北向源范围，实际帧缓冲仍严格为 width x height。 */
        *source_width = (uint16_t)ceil((double)width * abs_cos + (double)height * abs_sin);
        *source_height = (uint16_t)ceil((double)width * abs_sin + (double)height * abs_cos);
        gfx_map_frame_transform_set(true, transform_angle_tenths, *source_width, *source_height);
    } else {
        gfx_map_frame_transform_set(false, 0, width, height);
    }
}

bool map_render_heading_frame(void *buffer, uint16_t width, uint16_t height,
                              const utl_geo_coord_t *center, int scale,
                              int16_t heading_tenths,
                              map_render_frame_info_t *frame_info)
{
    tree_rect_t draw_rect;
    uint32_t start_ms;
    uint16_t source_width = width;
    uint16_t source_height = height;
    int ret = 0;
    if (buffer == NULL || center == NULL || width == 0 || height == 0 ||
        scale < SCALE_1_1KM || scale > SCALE_1_20M) {
        return false;
    }

    /* 预加载工作线程是唯一调用者。保留旧任务 API 的忙状态用于诊断，并阻止
     * 意外重入。 */
    /* app_jump_map() 使用旧地图任务和同一组地图 SDK 全局变量。拒绝不安全的
     * 混用模式，避免两个任务并发通过同一 SDK 上下文渲染。 */
    if (map_task_get_status() || m_is_busy) {
        return false;
    }
    m_is_busy = true;

    set_map_wdth_hght(width, height);
    m_rect.left = 0;
    m_rect.top = 0;
    /* heading_tenths 是由路线经纬度向量计算的标准方位角：正北为 0，
     * 顺时针增加。Y 轴向下的画布要把该方位角取反，才会把任意前进方向
     * 映射到屏幕正北；该公式对 45 度等斜向路线同样成立。 */
    map_render_configure_frame_transform(width, height, heading_tenths, &source_width, &source_height);
    m_rect.width = source_width;
    m_rect.height = source_height;

    m_draw_coord = *center;
    m_coord_min = *center;
    m_coord_max = *center;
    mlp_ratio_cal(m_draw_coord, scale);

    /* 帧头打一行几何。帧尾的 [MAP_PRELOAD] frame ... 只带 heading，缺 scale 和
     * 中心点 —— 而 landuse 的代价跟"哪一片地块"强相关，没有 center 就分不清
     * "朝向造成的"还是"换了个地方造成的"，没有 scale 则分不清是不是缩放了。
     * 放在帧头(而不是只放帧尾)是为了给本帧的逐层计时做个起始标记，
     * worker 与 ui 线程的打印交错误时也能对上号。 */
    printf("[MAP_DBUF] full heading=%d.%d scale=%d src=%ux%u center=%.6f,%.6f\n",
           heading_tenths / 10, abs(heading_tenths % 10), scale,
           (unsigned int)source_width, (unsigned int)source_height,
           center->longitude, center->latitude);

    draw_rect.box[0] = m_coord_min.longitude;
    draw_rect.box[1] = m_coord_min.latitude;
    draw_rect.box[2] = m_coord_max.longitude;
    draw_rect.box[3] = m_coord_max.latitude;

    map_buf = (lv_color_t *)buffer;
    int clear_ms = sys_timer_get_ms();
    gfx_clear_new(MAP_BACKGROUND_COLOR);
    printf("[MAP_PERF] clear_new %ums\n", sys_timer_get_ms() - clear_ms);

    clean_map_building_contour(0);
    shp_clean_roads_data();
    /* 逐段补角的 join 状态每帧都必须复位，否则上一帧最后一段会和本帧第一段
     * 恰好端点/颜色/线宽相同而补出一条横跨两帧的假楔形。 */
    gfx_line_join_reset();

    start_ms = sys_timer_get_ms();

    /* 逐层计时先攒着，帧尾合成**一行**打出来。原来是每个 callback 一条，
     * 一帧五条，日志里全是这些，别的信息被埋掉了。 */
    uint32_t cb_ms[4] = {0};    /* landuse / water / roads / poi */
    int cb_ret[4] = {0};

    if (get_map_show_mode() != CONTOUR_MODE) {
#if (LANDUSE_ENABLE == 1)
        uint32_t t_lu = sys_timer_get_ms();
        ret = landuse_callback(&draw_rect);
        cb_ms[0] = sys_timer_get_ms() - t_lu;
        cb_ret[0] = ret;
#endif
#if (WATER_ENABLE == 1)
        uint32_t t_wa = sys_timer_get_ms();
        ret = water_callback(&draw_rect);
        cb_ms[1] = sys_timer_get_ms() - t_wa;
        cb_ret[1] = ret;
#endif
#if (ROAD_ENABLE == 1)
        uint32_t t_rd = sys_timer_get_ms();
        MAP_ROAD_LAYER_BEGIN();
        ret = loads_callback(&draw_rect);
        MAP_ROAD_LAYER_END();
        cb_ms[2] = sys_timer_get_ms() - t_rd;
        cb_ret[2] = ret;
#endif
        uint32_t t_poi = sys_timer_get_ms();
        ret = poi_callback(&draw_rect);
        cb_ms[3] = sys_timer_get_ms() - t_poi;
        cb_ret[3] = ret;
    }

    if (get_map_show_mode() != ROUTINE_MODE) {
        contour_callback(&draw_rect);
    }

    printf("[MAP_PERF] callbacks lu=%ums/%d wa=%ums/%d rd=%ums/%d poi=%ums/%d all=%ums\n",
           cb_ms[0], cb_ret[0], cb_ms[1], cb_ret[1],
           cb_ms[2], cb_ret[2], cb_ms[3], cb_ret[3],
           sys_timer_get_ms() - start_ms);
    map_render_collect_route_points();

    if (frame_info != NULL) {
        frame_info->center = m_draw_coord;
        frame_info->coord_min = m_coord_min;
        frame_info->coord_max = m_coord_max;
        frame_info->source_width = source_width;
        frame_info->source_height = source_height;
        frame_info->heading_tenths = heading_tenths;
    }

    /* 变换状态属于本次完整帧；必须复位，避免旧地图任务的后续北向绘制带角度。 */
    gfx_map_frame_transform_set(false, 0, width, height);
    m_is_busy = false;
    printf("[MAP_PRELOAD] frame %ux%u heading=%d.%d finished in %ums\n",
           width, height, heading_tenths / 10, abs(heading_tenths % 10),
           sys_timer_get_ms() - start_ms);
    return true;
}

bool map_render_frame(void *buffer, uint16_t width, uint16_t height,
                      const utl_geo_coord_t *center, int scale,
                      map_render_frame_info_t *frame_info)
{
    return map_render_heading_frame(buffer, width, height, center, scale, 0,
                                    frame_info);
}

/* 下列辅助函数实现与参考 app_map.c 相同的双条带流程，但特意不调用任何 LVGL
 * 对象接口。函数运行期间，预加载工作线程独占地图 SDK 全局变量；LVGL 线程只
 * 发布完成后的目标缓冲。 */
static void map_render_fill_rect(lv_color_t *buffer, int width, int height,
                                 int x, int y, int rect_width,
                                 int rect_height, gfx_color_t color)
{
    int row;
    int col;
    gfx_color_t *line;

    if (buffer == NULL || width <= 0 || height <= 0 ||
        rect_width <= 0 || rect_height <= 0) {
        return;
    }
    if (x < 0) {
        rect_width += x;
        x = 0;
    }
    if (y < 0) {
        rect_height += y;
        y = 0;
    }
    if (x + rect_width > width) {
        rect_width = width - x;
    }
    if (y + rect_height > height) {
        rect_height = height - y;
    }
    if (rect_width <= 0 || rect_height <= 0) {
        return;
    }

    /* 画布是 RGB565(2 字节/像素)，按 gfx_color_t(uint16_t) 寻址写入，
     * 否则 lv_color_t(3 字节) 步长会 1.5 倍越界写坏 PSRAM 堆块头。 */
    for (row = 0; row < rect_height; row++) {
        line = (gfx_color_t *)buffer + (y + row) * width + x;

        for (col = 0; col < rect_width; col++) {
            line[col] = color;
        }
    }
}

static bool map_render_copy_overlap(lv_color_t *target,
                                    const lv_color_t *source,
                                    int width, int height,
                                    int offset_x, int offset_y)
{
    int source_x;
    int source_y;
    int target_x;
    int target_y;
    int copy_width;
    int copy_height;
    int skip_x;
    int skip_y;
    int row;

    if (target == NULL || source == NULL || width <= 0 || height <= 0 ||
        (offset_x == 0 && offset_y == 0) ||
        abs(offset_x) >= width || abs(offset_y) >= height) {
        return false;
    }

    skip_x = offset_x != 0 ? MAP_STITCH_SKIP_COLS : 0;
    source_x = offset_x < 0 ? -offset_x : skip_x;
    target_x = offset_x > 0 ? offset_x + skip_x : 0;
    skip_y = offset_y != 0 ? MAP_STITCH_SKIP_ROWS : 0;

    source_y = offset_y < 0 ? -offset_y : skip_y;
    target_y = offset_y > 0 ? offset_y + skip_y : 0;
    copy_width = width - abs(offset_x) - skip_x;
    copy_height = height - abs(offset_y) - skip_y;

    /* 拼接的几何账：外面看 dx/dy 只是"平移了多少"，这里打的是真正落到
     * 拷贝核上的（源起点 / 目标起点 / 尺寸 / 让开的缝），对缝、错位时以这行为准。 */
    printf("[MAP_STITCH] copy off=(%d,%d) src=(%d,%d) dst=(%d,%d) size=%dx%d skip=(%d,%d)\n",
           offset_x, offset_y, source_x, source_y, target_x, target_y,
           copy_width, copy_height, skip_x, skip_y);

    /* 画布是 RGB565(2 字节/像素)，按 gfx_color_t 计算步长和拷贝字节数；
     * 按 lv_color_t(3 字节) 会 1.5 倍步长越界读写。 */
    for (row = 0; row < copy_height; row++) {
        memcpy((gfx_color_t *)target + (target_y + row) * width + target_x,
               (const gfx_color_t *)source + (source_y + row) * width + source_x,
               (size_t)copy_width * sizeof(gfx_color_t));
    }
    return true;
}

static void map_render_clear_exposed(lv_color_t *target, int width, int height,
                                     int offset_x, int offset_y)
{
    /* offset_y > 0 时露出区是 [0, |offset_y| + MAP_STITCH_SKIP_ROWS)，
     * < 0 时是 [height - |offset_y| - MAP_STITCH_SKIP_ROWS, height)。
     * 多出来的那两行就是缝本身，必须一并清掉、交给本次新画。 */
    int band = offset_y != 0 ? abs(offset_y) + MAP_STITCH_SKIP_ROWS : 0;
    /* 横向同理：offset_x > 0 时露出区是 [0, |offset_x| + MAP_STITCH_SKIP_COLS)，
     * < 0 时是 [width - |offset_x| - MAP_STITCH_SKIP_COLS, width)。多出来的那两列
     * 就是缝本身，必须一并清掉、交给本次新画，否则拷贝会把 source 的脏列搬进来。 */
    int band_x = offset_x != 0 ? abs(offset_x) + MAP_STITCH_SKIP_COLS : 0;
    int overlap_y;
    int overlap_height;

    /* 露出带（这次要新画的两块）的几何：band_y/band_x 是带厚，overlap_y 是竖带
     * 从哪一行开始（只在重叠区里，避免和横带重复刷）。 */
    printf("[MAP_STITCH] clear off=(%d,%d) band_y=%d band_x=%d overlap_y=%d overlap_h=%d\n",
           offset_x, offset_y, band, band_x,
           offset_y > 0 ? band : 0, height - band);

    if (offset_y > 0)
        map_render_fill_rect(target, width, height, 0, 0, width, band,
                             MAP_BACKGROUND_COLOR);
    else if (offset_y < 0)
        map_render_fill_rect(target, width, height, 0, height - band,
                             width, band, MAP_BACKGROUND_COLOR);

    overlap_y = offset_y > 0 ? band : 0;
    overlap_height = height - band;
    if (offset_x > 0)
        map_render_fill_rect(target, width, height, 0, overlap_y, band_x,
                             overlap_height, MAP_BACKGROUND_COLOR);
    else if (offset_x < 0)
        map_render_fill_rect(target, width, height,
                             width + offset_x - MAP_STITCH_SKIP_COLS,
                             overlap_y, band_x, overlap_height,
                             MAP_BACKGROUND_COLOR);
}

static bool map_render_rect_valid(const tree_rect_t *rect)
{
    return rect != NULL && rect->box[2] > rect->box[0] &&
           rect->box[3] > rect->box[1];
}

static bool map_render_build_query_from_canvas_rect(int width, int height, int16_t heading_tenths,
        uint16_t source_width, uint16_t source_height,
        int rect_x, int rect_y, int rect_width,
        int rect_height, int index, tree_rect_t *query)
{
    double lon_span;
    double lat_span;
    double angle;
    double sin_a;
    double cos_a;
    double source_min_x;
    double source_min_y;
    double source_max_x;
    double source_max_y;
    int corner;

    if (query == NULL || width <= 0 || height <= 0 || rect_width <= 0 ||
        rect_height <= 0 || source_width == 0 || source_height == 0) {
        return false;
    }
    memset(query, 0, sizeof(*query));

    lon_span = m_coord_max.longitude - m_coord_min.longitude;
    lat_span = m_coord_max.latitude - m_coord_min.latitude;
    if (lon_span <= 0.0 || lat_span <= 0.0) {
        return false;
    }

    angle = (double)((3600 - heading_tenths) % 3600) * MAP_TASK_PI / 1800.0;
    sin_a = sin(angle);
    cos_a = cos(angle);
    source_min_x = source_width;
    source_min_y = source_height;
    source_max_x = 0.0;
    source_max_y = 0.0;
    for (corner = 0; corner < 4; corner++) {
        double output_x = (corner & 1) ? (double)(rect_x + rect_width + MAP_RENDER_STITCH_GUARD_PX) :
                          (double)(rect_x - MAP_RENDER_STITCH_GUARD_PX);
        double output_y = (corner & 2) ? (double)(rect_y + rect_height + MAP_RENDER_STITCH_GUARD_PX) :
                          (double)(rect_y - MAP_RENDER_STITCH_GUARD_PX);
        double x = output_x - (double)width / 2.0;
        double y = output_y - (double)height / 2.0;
        double source_x = cos_a * x + sin_a * y + (double)source_width / 2.0;
        double source_y = -sin_a * x + cos_a * y + (double)source_height / 2.0;

        if (source_x < 0.0) {
            source_x = 0.0;
        }
        if (source_x > source_width) {
            source_x = source_width;
        }
        if (source_y < 0.0) {
            source_y = 0.0;
        }
        if (source_y > source_height) {
            source_y = source_height;
        }
        if (source_x < source_min_x) {
            source_min_x = source_x;
        }
        if (source_x > source_max_x) {
            source_max_x = source_x;
        }
        if (source_y < source_min_y) {
            source_min_y = source_y;
        }
        if (source_y > source_max_y) {
            source_max_y = source_y;
        }
    }

    query->box[0] = m_coord_min.longitude + lon_span * source_min_x / source_width;
    query->box[1] = m_coord_max.latitude - lat_span * source_max_y / source_height;
    query->box[2] = m_coord_min.longitude + lon_span * source_max_x / source_width;
    query->box[3] = m_coord_max.latitude - lat_span * source_min_y / source_height;

    /* 条带是"细长条"，但旋转之后四角 AABB 会膨胀成一大片。landuse_callback 只收
     * 这个 AABB，库内按它做四叉树查询，于是为画几万像素去查几十万像素。
     * 打印出来，好和 [MAP_PERF][stitch] landuse 的毫秒数对照。 */
    printf("[MAP_PERF][stitch] query%d hdg=%d.%d rect=%d,%d %dx%d aabb=%.0fx%.0f area=%d\n",
           index, heading_tenths / 10, abs(heading_tenths % 10),
           rect_x, rect_y, rect_width, rect_height,
           source_max_x - source_min_x, source_max_y - source_min_y,
           rect_width * rect_height);
    /* 矩形本身：box[0]=最小经度, box[1]=最大纬度, box[2]=最大经度, box[3]=最小纬度。
     * 这里按西、东、南、北的顺序打，好和上面的 aabb 对照。 */
    printf("query%d: lon %f..%f lat %f..%f\n", index,
           query->box[0], query->box[2], query->box[3], query->box[1]);

    return map_render_rect_valid(query);
}

/* 露出区 = 画布上"没有可用拷贝源"的像素，是横带 + 竖带两块不重叠的矩形。
 * 两块各自反变换成查询矩形、各回调一次 —— 双轴都有位移时不再退化成整个画布。
 *
 * 这里的两块必须和 map_render_clear_exposed() 清的那两块**逐像素一致**（清哪、
 * 查哪、画哪三者对齐），所以下面这段几何与那个函数共用同一套算式：
 *   横带 = 整宽 x band；竖带 = 宽 band_x、行区间 [overlap_y, overlap_y + overlap_height)
 * 竖带让开横带占掉的那几行，两块拼起来正好是 L，既不重叠也不留缝。
 * 拷贝窗口（map_render_copy_overlap）与这个 L 严格互补：画布上每个像素要么本帧
 * 新画、要么来自拷贝，恰好一次。 */
static int map_render_build_exposed_queries(int width, int height, int offset_x, int offset_y,
        int16_t heading_tenths, uint16_t source_width,
        uint16_t source_height,
        tree_rect_t *queries, int max_queries)
{
    int band = offset_y != 0 ? abs(offset_y) + MAP_STITCH_SKIP_ROWS : 0;
    int band_x = offset_x != 0 ? abs(offset_x) + MAP_STITCH_SKIP_COLS : 0;
    int overlap_y = offset_y > 0 ? band : 0;
    int overlap_height = height - band;
    int count = 0;

    if (queries == NULL || max_queries <= 0) {
        return 0;
    }

    if (offset_y != 0 && count < max_queries) {
        if (map_render_build_query_from_canvas_rect(width, height, heading_tenths,
                source_width, source_height,
                0, offset_y > 0 ? 0 : height - band,
                width, band, count, &queries[count])) {
            count++;
        }
    }

    if (offset_x != 0 && count < max_queries) {
        int vertical_y = overlap_y;
        int vertical_height = overlap_height;

        if (offset_y != 0) {
            vertical_height -= 2 * MAP_RENDER_STITCH_GUARD_PX;
            if (offset_y > 0) {
                vertical_y += 2 * MAP_RENDER_STITCH_GUARD_PX;
            }
            if (vertical_height <= 0) {
                vertical_height = overlap_height;
            }
        }

        if (map_render_build_query_from_canvas_rect(width, height, heading_tenths,
                source_width, source_height,
                offset_x > 0 ? 0 :
                width + offset_x - MAP_STITCH_SKIP_COLS,
                vertical_y, band_x, vertical_height,
                count, &queries[count])) {
            count++;
        }
    }

    return count;
}

/* 图层序号 = z 序：低层先画。拼接帧必须**按层**（外层走层、内层走露出块）调用，
 * 不能按块（一块跑完所有层再跑下一块）：露出块是本帧刚清空、只能靠本次绘制补内容的
 * 地方，按块调用时第二块的低层填充会盖掉第一块已经画好的高层线状元素，那块像素上的
 * 道路/建筑轮廓/等高线就当场消失（整帧只有一块，所以没有这个问题）。
 *
 * 对照参考实现 F:\旋转\旋转\my_ui_demo\map_task.c:map_draw_drag_frame()：它是按块调的
 * （map_drag_draw_callbacks 连着两次），但它把两块的查询框做成**互不重叠**
 * —— 横带一直扩到 offset_y + MAP_DRAG_QUERY_PAD_PIXELS 就停，竖带从同一个边界开始
 * （见 map_drag_build_heading_rect() 里那句"避免对角拖动把同一道路查询并混色两次"）。
 * 我们的两块各带 10px 对称 guard，两块查询框横向/纵向各重叠 20px，边界上的图元会被
 * 两块各查一次、各画一次；按层调用则从根上消除这件事，且回调次数完全不变。 */
enum {
    MAP_RENDER_LAYER_LANDUSE = 0,
    MAP_RENDER_LAYER_WATER,
    MAP_RENDER_LAYER_ROADS,
    MAP_RENDER_LAYER_POI,
    MAP_RENDER_LAYER_CONTOUR,
    MAP_RENDER_LAYER_COUNT,
};

/* 逐层计时汇总：拼接帧按"层→块"调用，同一层可能跑多次（露出块最多两块），
 * 这里跨块累加毫秒数，最后由 map_render_stitch_frame() 打**一行**。
 * ret 保留最后一次调用的返回值（该层在最后一块里有没有查到东西）。 */
typedef struct {
    uint32_t ms[MAP_RENDER_LAYER_COUNT];
    int      ret[MAP_RENDER_LAYER_COUNT];
} map_render_layer_stat_t;

static void map_render_draw_layer(const tree_rect_t *rect, int layer,
                                  map_render_layer_stat_t *stat)
{
    uint32_t mark;
    int ret = 0;

    if (!map_render_rect_valid(rect)) {
        return;
    }

    switch (layer) {
    case MAP_RENDER_LAYER_LANDUSE:
        if (get_map_show_mode() == CONTOUR_MODE) {
            return;
        }
#if (LANDUSE_ENABLE == 1)
        mark = sys_timer_get_ms();
        ret = landuse_callback((tree_rect_t *)rect);
        stat->ms[layer] += sys_timer_get_ms() - mark;
        stat->ret[layer] = ret;
#endif
        return;
    case MAP_RENDER_LAYER_WATER:
        if (get_map_show_mode() == CONTOUR_MODE) {
            return;
        }
#if (WATER_ENABLE == 1)
        mark = sys_timer_get_ms();
        ret = water_callback((tree_rect_t *)rect);
        stat->ms[layer] += sys_timer_get_ms() - mark;
        stat->ret[layer] = ret;
#endif
        return;
    case MAP_RENDER_LAYER_ROADS:
        if (get_map_show_mode() == CONTOUR_MODE) {
            return;
        }
#if (ROAD_ENABLE == 1)
        mark = sys_timer_get_ms();
        MAP_ROAD_LAYER_BEGIN();
        ret = loads_callback((tree_rect_t *)rect);
        MAP_ROAD_LAYER_END();
        stat->ms[layer] += sys_timer_get_ms() - mark;
        stat->ret[layer] = ret;
#endif
        return;
    case MAP_RENDER_LAYER_POI:
        if (get_map_show_mode() == CONTOUR_MODE) {
            return;
        }
        mark = sys_timer_get_ms();
        ret = poi_callback((tree_rect_t *)rect);
        stat->ms[layer] += sys_timer_get_ms() - mark;
        stat->ret[layer] = ret;
        return;
    case MAP_RENDER_LAYER_CONTOUR:
        /* 与整帧路径 map_render_heading_frame(2371) 保持一致：两边都在非 ROUTINE 模式下
         * 画等高线，图元集合相同，所以拼接帧的带外内容与整帧烘焙的图像是可比的。
         * （早期这里写过"整帧那句被注释掉了"，已不成立 —— 整帧那句是活的。） */
        if (get_map_show_mode() == ROUTINE_MODE) {
            return;
        }
        mark = sys_timer_get_ms();
        contour_callback((tree_rect_t *)rect);
        return;
    default:
        return;
    }
}

bool map_render_stitch_frame(void *target, const void *source,
                             uint16_t width, uint16_t height,
                             const utl_geo_coord_t *center, int scale,
                             int16_t heading_tenths, int offset_x, int offset_y,
                             map_render_frame_info_t *frame_info)
{
    printf("map_render_stitch_frame\n");
    /* 露出区最多两块：横带 + 竖带。双轴都有位移时两块都要画，不再退化成整画布。 */
    tree_rect_t exposed_queries[MAP_RENDER_EXPOSED_MAX];
    map_render_layer_stat_t layer_stat = {0};
    int exposed_count;
    int block;
    int layer;
    uint32_t start_ms;
    uint32_t mark;
    uint32_t exposed_pixels;
    uint16_t source_width;
    uint16_t source_height;
    bool copy_ok;

    if (target == NULL || source == NULL || target == source || center == NULL ||
        width == 0 || height == 0 || scale < SCALE_1_1KM ||
        scale > SCALE_1_50M || (offset_x == 0 && offset_y == 0) ||
        abs(offset_x) >= width || abs(offset_y) >= height) {
        return false;
    }
    if (map_task_get_status() || m_is_busy) {
        return false;
    }

    m_is_busy = true;

    start_ms = sys_timer_get_ms();
    set_map_wdth_hght(width, height);
    m_rect.left = 0;
    m_rect.top = 0;
    map_render_configure_frame_transform(width, height, heading_tenths, &source_width, &source_height);
    printf("[MAP_PERF] configure_frame_transform %ums\n", sys_timer_get_ms() - start_ms);

    m_rect.width = source_width;
    m_rect.height = source_height;
    m_draw_coord = *center;
    m_coord_min = *center;
    m_coord_max = *center;
    mlp_ratio_cal(m_draw_coord, scale);

    map_buf = (lv_color_t *)target;
    /* 地名缓存必须每帧清零：拼接帧只画露出带，不清的话带外的老地名会被当成
     * "本帧新画到的"名字。上一帧的名字由调用侧（map_preload_capture_labels）
     * 按平移量合并进来 —— 与参考实现 map_demo_map.c 同做法。 */
    clean_map_building_contour(0);
    shp_clean_roads_data();
    /* 逐段补角的 join 状态每帧都必须复位，否则上一帧最后一段会和本帧第一段
     * 恰好端点/颜色/线宽相同而补出一条横跨两帧的假楔形。 */
    gfx_line_join_reset();

    mark = sys_timer_get_ms();
    map_render_clear_exposed((lv_color_t *)target, width, height,
                             offset_x, offset_y);

    printf("[MAP_PERF] clear %ums\n", sys_timer_get_ms() - mark);

    mark = sys_timer_get_ms();
    exposed_count = map_render_build_exposed_queries(width, height, offset_x, offset_y,
                    heading_tenths, source_width, source_height,
                    exposed_queries, MAP_RENDER_EXPOSED_MAX);
    printf("[MAP_PERF] build_exposed_query n=%d %ums\n", exposed_count,
           sys_timer_get_ms() - mark);

    mark = sys_timer_get_ms();

    for (layer = 0; layer < MAP_RENDER_LAYER_COUNT; layer++)
        for (block = 0; block < exposed_count; block++) {
            map_render_draw_layer(&exposed_queries[block], layer, &layer_stat);
        }

    /* 逐层耗时原来是一层一条（两块时十行），现在合成一行；blk 是露出块数，
     * 判断某层毫秒数为什么翻倍时看它。 */
    printf("[MAP_PERF] draw_layers %ums | lu=%ums/%d wa=%ums/%d rd=%ums/%d poi=%ums/%d ct=%ums blk=%d\n",
           sys_timer_get_ms() - mark,
           layer_stat.ms[MAP_RENDER_LAYER_LANDUSE], layer_stat.ret[MAP_RENDER_LAYER_LANDUSE],
           layer_stat.ms[MAP_RENDER_LAYER_WATER],   layer_stat.ret[MAP_RENDER_LAYER_WATER],
           layer_stat.ms[MAP_RENDER_LAYER_ROADS],   layer_stat.ret[MAP_RENDER_LAYER_ROADS],
           layer_stat.ms[MAP_RENDER_LAYER_POI],     layer_stat.ret[MAP_RENDER_LAYER_POI],
           layer_stat.ms[MAP_RENDER_LAYER_CONTOUR],
           exposed_count);

    mark = sys_timer_get_ms();
    copy_ok = map_render_copy_overlap((lv_color_t *)target,
                                      (const lv_color_t *)source,
                                      width, height, offset_x, offset_y);
    printf("[MAP_PERF] copy_overlap %ums\n", sys_timer_get_ms() - mark);
    if (!copy_ok) {
        gfx_map_frame_transform_set(false, 0, width, height);
        m_is_busy = false;
        return false;
    }

    mark = sys_timer_get_ms();
    map_render_collect_route_points();
    printf("[MAP_PERF] collect_route_points %ums\n", sys_timer_get_ms() - mark);

    if (frame_info != NULL) {
        frame_info->center = m_draw_coord;
        frame_info->coord_min = m_coord_min;
        frame_info->coord_max = m_coord_max;
        frame_info->source_width = source_width;
        frame_info->source_height = source_height;
        frame_info->heading_tenths = heading_tenths;
    }
    exposed_pixels = (uint32_t)abs(offset_y) * width +
                     (uint32_t)abs(offset_x) * (height - abs(offset_y));
    gfx_map_frame_transform_set(false, 0, width, height);
    m_is_busy = false;
    /* center/scale 是判"两拍是不是同一片地"的唯一依据：dx/dy/exposed 相同的帧
     * 位置可以差一整步(~107px)，landuse 的代价又跟具体地块强相关，没有它就只能
     * 猜。注意 exposed 是理想 L 形面积(|dy|·W + |dx|·(H-|dy|))，与双轴非零时
     * 实际画的整块画布无关，别拿它当工作量。 */
    printf("[MAP_DBUF] stitch dx=%d dy=%d exposed=%u/%u scale=%d center=%.6f,%.6f in %ums\n",
           offset_x, offset_y, (unsigned int)exposed_pixels,
           (unsigned int)((uint32_t)width * height), scale,
           center->longitude, center->latitude,
           sys_timer_get_ms() - start_ms);
    return true;
}

#define MAP_THREAD_STACK_SIZE (5120)
static uint8_t map_thread_open_times = 0;

/*********************************************************************
 *
 *  Function: map_task_start
 *
 *  Description: Start the map thread.
 *
 *  Parameters: None
 *
 *  Return:
 *      - 0 on success, -1 if the thread is already open.
 *
 *********************************************************************/
int map_task_start(void)
{
    struct app_msg msg = {0};
    if (0 != map_thread_open_times) {
        return -1;
    }
    map_thread_open_times++;

    // 创建信号量
    if (os_sem_create(&map_sem, 0) != OS_NO_ERR) {
        map_thread_open_times--;
        printf("map_thread semaphore create failed!\r\n");
        return -1;
    }
    map_sem_ready = true;

    // 创建线程，入口函数为map_internal_process_in_map_thread
    int thread = thread_fork("map_thread", 20, MAP_THREAD_STACK_SIZE, 0, NULL, map_internal_process_in_map_thread, NULL);
    ASSERT(thread == OS_NO_ERR);

    map_task_enable(true);

    printf("map_thread init success!\r\n");
    map_draw(scale_count);
    return 0;
}

/*********************************************************************
 *
 *  Function: map_task_close
 *
 *  Description: Close the map thread.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *********************************************************************/
void map_task_close(void)
{
    printf("map_task_close m_is_busy=%d \n", m_is_busy);
    // 正常关闭
    if (m_is_busy == false) {
//        int ret = rt_thread_delete(&map_thread);
//        ASSERT(0 == ret);
//        rt_mq_delete(map_thread_queue);
        printf("ZAZAZAZA \n");
        mlp_map_uninit();
    } else {
        // 中断
        set_mlp_int_flag(true);
        for (int i = 0; i < 9; i++) {
            // 等待中断结束[自己加延时函数]
            os_time_dly(1);
            if (m_is_busy == false) {
                // 恢复
                set_mlp_int_flag(false);
                break;
            }
        }

        // JL: 线程通过 thread_kill 终止
        if (map_sem_ready) {
            os_sem_del(&map_sem, OS_DEL_ALWAYS);
            map_sem_ready = false;
        }
        printf("CYCYCY \n");
        mlp_map_uninit();
    }
    printf("map_thread close success!\r\n");
}

/*********************************************************************
 *
 *  Function: map_task_close_v2
 *
 *  Description: Interrupt the current map drawing operation.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *********************************************************************/
void map_task_close_v2(void)
{
    // 正常关闭
    if (m_is_busy == false) {
        // 无操作
    } else {
        // 中断
        set_mlp_int_flag(true);
        for (int i = 0; i < 9; i++) {
            // 等待中断结束
            os_time_dly(1);
            if (m_is_busy == false) {
                // 恢复
                set_mlp_int_flag(false);
                break;
            }
        }
    }
}


//授权代码相关【炬芯平台参考】
#if 0


/******************************************************************************************************************
 *
 *						地图授权任务相关
 *
 ******************************************************************************************************************/

#define CONFIG_TASK_MAP_LICENSE_STACK_SIZE (5120)

static struct k_thread task_map_license_data;
static K_KERNEL_STACK_DEFINE(task_map_license_stack, CONFIG_TASK_MAP_LICENSE_STACK_SIZE);

k_tid_t task_map_license_tid = NULL;

int license_check_flag = 0;	   // 是否已经成功授权过
int is_uart_ipen = 1;		   // 是否进入了串口授权界面
u8_t pc_init_buf[72] = {0};	   // 用于保存接收到的串口数据
u8_t rx_buf_len = 0;		   // 用于保存接收到的串口数据长度
u8_t lisence_codexx[64] = {0}; // 这个保存从PC授权工具返回的授权码，授权码64字节，要保存到flash里面，每次开机时调用mlp_map_init，将授权码传入进行校验
u8_t lisence_codexx1[64] = {0};

extern uart_test_dma_t uart_test_ctl;

// 初始化信号量
struct k_sem my_sem_license;
K_SEM_DEFINE(my_sem_license, 0, 1);

// 授权成功标志位
extern int license_succ_flag;

/*********************************************************************
 *
 *  功能描述：地图串口授权任务
 *
 **********************************************************************/

static void task_map_license_thread(void)
{
    printf("task_map_license_thread \n");

    uint8_t lisence_power[64] = {0}; // 开机后存放读到的lisence校验码

    extern int nvram_config_get(const char *name, void *data, int max_len);
    int ret2 = nvram_config_get(license_name, lisence_power, 64);

    printf("ggggggg_ret2 = %d \n", ret2);
    for (int i = 0; i < 64; i++) {
        printf("xxx_lisence_power[%d] = 0x%02x \n", i, lisence_power[i]);
    }

    if (ret2 >= 0) {
        license_check_flag = 1; // 只要能读到lisence验证码，则之后每次进去都会判断跳转到验证成功界面
        extern void ppp_fun(void *tx_buffer, uint16_t length);
        if (Map_check_lisenceId_status(lisence_power, ppp_fun) == 1) {
            license_succ_flag = 1;
            printf("----Lisence_check_SUCCESS!!!--\n");
        } else {
            printf("----Lisence_check_FAIL!!!--\n");
        }
    } else {
        printf("----read_syscfg_fail!!!--\n");
    }

    // 进行授权测试
    while (1) {
        // 如果进入了授权测试界面
        if (is_uart_ipen) {
            memset(pc_init_buf, 0, sizeof(pc_init_buf));
            for (int i = 0; i < rx_buf_len; i++) {
                printk("SSSSthe_[%d] = 0x%02x \n", i, pc_init_buf[i]);
            }
            printf("ssssssss \n");
            int valid_ms = 0;
            int wait_ms = 0;
            do {
                k_sleep(K_MSEC(10)); // 延时10ms
                // int len_tmp = ring_buffer_data_left(&pc_rb);
                int len_tmp = ring_buf_is_empty(&uart_test_ctl.rx_context.rx_rbuf); // 判断是否已经有数据了
                printk("HHH_the_len_tmp = %d \n", len_tmp);
                if (len_tmp == 1) {
                    valid_ms = 0;
                    wait_ms++;
                } else {
                    valid_ms++;
                    if (valid_ms > 20) {
                        // ring_buffer_read(&pc_rb,pc_init_buf,sizeof(pc_init_buf));
                        printf("HUHUHU \n");
                        ring_buf_get(&uart_test_ctl.rx_context.rx_rbuf, pc_init_buf, sizeof(pc_init_buf)); // 把数据拿出来

                        for (int i = 0; i < rx_buf_len; i++) {
                            printk("AAAAthe_[%d] = 0x%02x \n", i, pc_init_buf[i]);
                        }

                        if (pc_init_buf[0] == 0x5a && pc_init_buf[1] == 0xa5 && pc_init_buf[6] == 0x01) {
                            // 判断CRC校验，确认是否一致，保证信息未丢失
                            unsigned char crc_result = MAP_CRC(pc_init_buf);
                            if (crc_result == pc_init_buf[8]) {
#if defined(CONFIG_YZL_LICENSE_BF0_ENABLE)
                                extern void ppp_fun(void *tx_buffer, uint16_t length);
                                Map_reply_id_addr(pc_init_buf, ppp_fun);
#endif
                            }
                        } else if (pc_init_buf[0] == 0x5a && pc_init_buf[1] == 0xa5 && pc_init_buf[6] == 0x02) {
                            // 判断CRC校验，确认是否一致，保证信息未丢失
                            unsigned char crc_result = MAP_CRC(pc_init_buf);

                            printk(" the_crc_result = 0x%02x \n", crc_result);
                            if (crc_result == pc_init_buf[71]) {
                                memcpy(lisence_codexx, &pc_init_buf[7], 64);
                                extern void ppp_fun(void *tx_buffer, uint16_t length);
                                unsigned char i = Map_check_lisenceId_status(lisence_codexx, ppp_fun);
                                if (i) {
                                    // ui_send_event(KEY_CHANGE_PAGE, BIT(31) | PAGE_206);  //跳转到授权成功界面
                                    extern int nvram_config_set(const char *name, const void *data, int len);
                                    int ret_1 = nvram_config_set(license_name, lisence_codexx, 64); // 保存授权码
                                    printk("YYY_the_ret_1 = %d \n", ret_1);
                                    license_succ_flag = 1;
                                    int yyy = ui_view_layout(LICENSE_MAP_VIEW);
                                    printk("YYY = %d \n", yyy);
                                }
                            }
                        }
                        valid_ms = 0;
                        break;
                    }
                }
            } while (wait_ms < 20);
        }
        // 获取信号量
        k_sem_take(&my_sem_license, K_MSEC(500));
    }
}

/*********************************************************************
 *
 *	功能描述：创建地图串口授权任务
 *
 **********************************************************************/
void map_license_task_create(void)
{
    if (task_map_license_tid == NULL) {
        task_map_license_tid = k_thread_create(&task_map_license_data, task_map_license_stack, K_KERNEL_STACK_SIZEOF(task_map_license_stack),
                                               (k_thread_entry_t)task_map_license_thread, NULL, NULL, NULL, K_PRIO_COOP(CONFIG_BT_RX_PRIO), 0, K_NO_WAIT);
        k_thread_name_set(&task_map_license_data, TASK_LICENSE_NAME);
    }
}

/*********************************************************************
 *
 *	功能描述：注销地图串口授权任务
 *
 **********************************************************************/
void map_license_task_close(void)
{
    if (task_map_license_tid != NULL) {
        k_thread_abort(task_map_license_tid);
    }
    task_map_license_tid = NULL;
}

#endif



#include "nav.h"
// 导航算法初始化部分提取出来 - 1224
// ====================== 接口函数实现 ======================

// 方便查看步骤
#define STEP_1 (1)
#define STEP_2 (1)
#define STEP_3 (1)
#define STEP_4 (1)


#if 1  // 注意！！！下面这部分其实没用到，防止编译报错

// 新增：分段处理的缓冲区结构
typedef struct {
    Coordinate *buffer;      // 缓冲区数据
    int buffer_size;         // 缓冲区大小
    int valid_count;         // 有效数据数量
} SegmentBuffer;

// 全局缓冲区，用于保存上一段的尾部数据（重叠部分）
static SegmentBuffer g_segment_buffer = {NULL, 0, 0};

// 初始化分段缓冲区
static void init_segment_buffer(int max_size)
{
    if (g_segment_buffer.buffer) {
        map_free(g_segment_buffer.buffer);
        g_segment_buffer.buffer = NULL;
    }
    g_segment_buffer.buffer_size = max_size;
    g_segment_buffer.buffer = map_malloc(max_size * sizeof(Coordinate));
    g_segment_buffer.valid_count = 0;
}

#endif

// 需自己关闭轨迹文件
static uint8_t nav_trk_close_flag = 0;

/**
 * @brief  从指定文件偏移位置读取分段坐标数据，支持正向/反向模式和数据重叠缓存【现在重叠没用到】
 *
 * 该函数核心功能是从文件指定偏移量读取坐标数据，结合缓冲区中缓存的重叠数据，组装成指定长度的坐标段。
 * 支持正向（缓冲区数据在前，新数据在后）和反向（新数据在前，缓冲区数据在后）两种数据组合模式，
 * 并会将当前段的指定重叠部分缓存到全局缓冲区，供下一次读取时复用。
 *
 * @param[in]      file            目标文件句柄（file_t类型），不能为空
 * @param[out]     segment         输出参数，指向存储读取结果的Coordinate数组指针的指针，
 *                                 函数内部会通过map_malloc分配内存，调用者需负责释放
 * @param[in]      segment_size    期望读取的坐标段总长度（点数），必须大于0
 * @param[in]      overlap         相邻分段间的重叠点数，用于缓存当前段的末尾/开头部分供下一次使用，
 *                                 取值范围[0, min(segment_size, 全局缓冲区大小)]，超出范围会自动截断
 * @param[in]      start_offset    文件读取的起始偏移量（字节），必须大于等于0
 * @param[in]      max_read_count  本次最多允许从文件读取的新坐标点数，必须大于0
 * @param[in]      reverse_flag    数据组合模式标识：
 *                                 true - 反向模式（新读取数据在前，缓冲区数据在后）；
 *                                 false - 正向模式（缓冲区数据在前，新读取数据在后）
 *
 * @return 成功返回实际读取并组装的坐标点数（范围：0 ~ segment_size）；失败返回0
 *
 */

static int read_segment_data_new_out(file_t file, Coordinate** segment, int segment_size, int overlap,
                                     long start_offset, int max_read_count, bool reverse_flag)
{
    // 1. 参数校验
    if (!file || !segment || segment_size <= 0 || overlap < 0 || start_offset < 0) {
        printf("read_segment_data: invalid parameters\n");
        return 0;
    }
    if (max_read_count <= 0) {
        printf("read_segment_data_new_out: invalid max_read_count=%d\n", max_read_count);
        return 0;
    }

    // 限制overlap范围【注意！！现在没有重叠区域，所以overlap是0
    overlap = fmin(overlap, g_segment_buffer.buffer_size);
    overlap = fmin(overlap, segment_size);

    // 2. 计算需要的新点数
    int new_points_needed = segment_size - g_segment_buffer.valid_count;
    new_points_needed = fmin(new_points_needed, max_read_count);

    printf("TEST0930: buffer_has=%d, segment_size=%d, new_points_needed=%d, max_read_count=%d\n",
           g_segment_buffer.valid_count, segment_size, new_points_needed, max_read_count);

    // 3. 如果缓冲区已有足够数据
    if (new_points_needed <= 0) {
        *segment = map_malloc(segment_size * sizeof(Coordinate));
        if (!*segment) {
            printf("Malloc failed for segment\n");
            return 0;
        }
        memcpy(*segment, g_segment_buffer.buffer, segment_size * sizeof(Coordinate));
        printf("TEST0930: Using buffer data only, returning %d points\n", segment_size);
        return segment_size;
    }

    // 4. 分配读取缓冲区
    size_t read_uint_count_needed = new_points_needed * 2;
    uint32_t *read_buf = map_malloc(read_uint_count_needed * sizeof(uint32_t));
    if (!read_buf) {
        printf("Malloc failed for read_buf\n");
        return 0;
    }

    // 5. 从指定偏移读取数据
    if (map_yzl_lseek(file, start_offset, SEEK_SET) != start_offset) {
        printf("read_segment_data: map_yzl_lseek to %ld failed\n", start_offset);
        map_free(read_buf);
        read_buf = NULL;
        return 0;
    }

    // 读取数据
    size_t request_bytes = read_uint_count_needed * sizeof(uint32_t);
    int actual_bytes = map_yzl_read(file, read_buf, request_bytes);
    if (actual_bytes < 0) {
        printf("TEST1015:map_yzl_read failed, ret=%d\n", actual_bytes);
        map_free(read_buf);
        return 0;
    }
    printf("TEST1015:map_yzl_read %d bytes (requested %u) from offset %ld\n", actual_bytes, (unsigned int)request_bytes, start_offset);

    // 6. 解析坐标
    size_t actual_uint_count = actual_bytes / sizeof(uint32_t);
    size_t actual_coord_count = actual_uint_count / 2;
    printf("TEST1015:actual_uint_count=%zu, actual_coord_count=%zu\n", actual_uint_count, actual_coord_count);

    // 计算实际总点数
    int total_points = g_segment_buffer.valid_count + (int)actual_coord_count;

    // 确保不超过segment_size
    if (total_points > segment_size) {
        printf("WARNING: total_points %d > segment_size %d, truncating\n", total_points, segment_size);
        total_points = segment_size;
    }

    printf("TEST0930: total_points=%d (buffer=%d + new=%zu)\n",
           total_points, g_segment_buffer.valid_count, actual_coord_count);

    *segment = map_malloc(total_points * sizeof(Coordinate));
    if (!*segment) {
        printf("Malloc failed for segment\n");
        map_free(read_buf);
        return 0;
    }


    // 根据模式决定数据组合顺序
    if (reverse_flag && g_segment_buffer.valid_count > 0) {
        // 反向模式：新读取的数据放在开头，缓冲区数据放在末尾
        printf("TEST0930: Reverse mode - placing new data at segment start, buffer data at end\n");

        // 第一步：先把缓冲区数据放在末尾（确保位置正确）
        int buffer_start_idx = total_points - g_segment_buffer.valid_count;
        memcpy(*segment + buffer_start_idx, g_segment_buffer.buffer, g_segment_buffer.valid_count * sizeof(Coordinate));
        printf("TEST0930: Placed %d buffer points at segment end (indices %d-%d)\n",
               g_segment_buffer.valid_count, buffer_start_idx, total_points - 1);

        // 第二步：新读取的数据放在开头
        int new_points_added = 0;
        for (size_t i = 0; i < actual_uint_count && new_points_added < buffer_start_idx; i += 2) {
            if (i + 1 >= actual_uint_count) {
                break;
            }
            printf("new_points_added = %d \n", new_points_added);
            int coord_idx = new_points_added;  // 从0开始
            (*segment)[coord_idx].lon = (double)read_buf[i] / 1000000.0;
            (*segment)[coord_idx].lat = (double)read_buf[i + 1] / 1000000.0;
            new_points_added++;

            printf("TEST1015:parsed coord[%d] = (%.6f, %.6f)\n",
                   coord_idx, (*segment)[coord_idx].lon, (*segment)[coord_idx].lat);
        }

        printf("TEST0930: Placed %d new points at segment start (indices 0-%d)\n",
               new_points_added, new_points_added - 1);
    } else {
        // 正向模式或没有缓冲区：缓冲区数据放在开头，新读取数据放在后面
        // 拷贝缓冲区已有数据（如果有）
        if (g_segment_buffer.valid_count > 0) {
            memcpy(*segment, g_segment_buffer.buffer, g_segment_buffer.valid_count * sizeof(Coordinate));
            printf("TEST0930: Copied %d points from buffer\n", g_segment_buffer.valid_count);
        }

        // 解析新读取的数据
        int new_points_added = 0;
        for (size_t i = 0; i < actual_uint_count && (g_segment_buffer.valid_count + new_points_added) < total_points; i += 2) {
            if (i + 1 >= actual_uint_count) {
                break;
            }

            int coord_idx = g_segment_buffer.valid_count + new_points_added;
            (*segment)[coord_idx].lon = (double)read_buf[i] / 1000000.0;
            (*segment)[coord_idx].lat = (double)read_buf[i + 1] / 1000000.0;
            new_points_added++;

            printf("TEST1015:parsed coord[%d] = (%.6f, %.6f)\n",
                   coord_idx, (*segment)[coord_idx].lon, (*segment)[coord_idx].lat);
        }
    }
    if (read_buf) {
        map_free(read_buf);
        read_buf = NULL;
    }

    // 7. 更新重叠缓冲区
    int keep_count = fmin(total_points, overlap);
    keep_count = fmin(keep_count, g_segment_buffer.buffer_size);

    if (keep_count > 0) {
        g_segment_buffer.valid_count = keep_count;

        if (reverse_flag) {
            // 反向模式：保存segment的开头部分（新读取的数据）
            memcpy(g_segment_buffer.buffer, *segment, keep_count * sizeof(Coordinate));
            printf("TEST0930: Reverse mode - saved first %d NEW points to buffer\n", keep_count);

            // 调试：打印缓冲区保存的数据范围
            if (keep_count > 0) {
                printf("TEST0930: Buffer contains NEW data: first=(%.6f,%.6f), last=(%.6f,%.6f)\n",
                       g_segment_buffer.buffer[0].lon, g_segment_buffer.buffer[0].lat,
                       g_segment_buffer.buffer[keep_count - 1].lon, g_segment_buffer.buffer[keep_count - 1].lat);
            }
        } else {
            // 正向模式：保存segment的末尾部分（下一段的开头）
            int copy_start = total_points - keep_count;
            memcpy(g_segment_buffer.buffer, *segment + copy_start, keep_count * sizeof(Coordinate));
            printf("TEST0930: Forward mode - saved last %d points to buffer (from index %d)\n",
                   keep_count, copy_start);
        }
    } else {
        g_segment_buffer.valid_count = 0;
        printf("TEST0930: Cleared buffer\n");
    }

    printf("TEST0930: Returning %d total points\n", total_points);

    // 调试：打印segment的数据顺序
    if (total_points > 0) {
        printf("TEST0930: Segment data order - first[0]=(%.6f,%.6f), last[%d]=(%.6f,%.6f)\n",
               (*segment)[0].lon, (*segment)[0].lat,
               total_points - 1, (*segment)[total_points - 1].lon, (*segment)[total_points - 1].lat);
    }

    return total_points;
}


file_t track_file_handle_out = NULL;

void set_track_file_handle_out(file_t file_hadle)
{
    track_file_handle_out = file_hadle;
}

file_t get_track_file_handle_out(void)
{
    return track_file_handle_out;
}

/**
 * 已打开文件时直接获取 size（需访问 dfs_fd 结构体）
 * @param fd  已打开的文件描述符
 * @return  成功返回文件大小，失败返回 -1
 */
int64_t get_opened_file_size_direct_out(file_t fd)
{
#if 0
    struct dfs_fd *d;
    int64_t file_size;

    // 1. 通过 fd 获取 dfs_fd 结构体（需调用 DFS 内部接口 fd_get()）
    d = fd_get(fd);
    if (d == NULL) {
        printf("Error: fd_get() failed (fd: %d), errno: %d\n",
               fd, rt_get_errno());
        return -1;
    }

    // 2. 直接读取 d->size 字段（文件大小）
    // file_size = d->size; // JL: dfs_fd not available

    // 3. 释放 fd 的引用计数（必须调用 fd_put()，否则内存泄漏）
    fd_put(d);

    printf("File size (direct): %lld bytes\n", file_size);
    return file_size;
#else

    int64_t file_size = 0;
    file_size = map_yzl_get_size(fd);
    printf("TEST0712:get_opened_file_size_direct_out=%lld ,line=%d \n", (long long)file_size, __LINE__);
    return file_size;

#endif

}

#define MAP_PATH_GPX_TURN   "storage/sd1/C/test_simpel.dat"

/**
 * 计算轨迹文件的总坐标数（每个坐标占2个uint32_t）
 * @param file  已打开的轨迹文件句柄
 * @return      总坐标数（<=0 表示失败）
 */
static int get_total_coords_out(file_t file)
{
    if (!file) {
        printf("get_total_coords_out: invalid file handle\n");
        return -1;
    }

    // 获取文件大小
    long file_size = get_opened_file_size_direct_out(file);
    if (file_size <= 0) {
        printf("get_total_coords_out: invalid file size %ld\n", file_size);
        return -2;
    }

    // 每个坐标占 2*uint32_t 字节，计算总坐标数
    const size_t coord_byte_size = 2 * sizeof(uint32_t);
    if (file_size % coord_byte_size != 0) {
        printf("get_total_coords_out: file size not aligned (size: %ld)\n", file_size);
        return -3;
    }

    int total_coords = file_size / coord_byte_size;
    printf("get_total_coords_out: total coords = %d\n", total_coords);
    return total_coords;
}






int nav_system_init_step2(const char* filename, bool reverse)
{

#if STEP_1

    /**************** 1. 初始化关键参数与资源***************************/
    int temp_turn_count = 0;               // 暂存拐点数量
    const int TEMP_TURN_MAX = 50;          // 暂存拐点最大数量（超过则写入文件）
    TurnPoint* temp_turn_buf = map_malloc(TEMP_TURN_MAX * sizeof(TurnPoint)); // 暂存数组
    if (!temp_turn_buf) {
        printf("Malloc failed for temp_turn_buf\n");
        return -1;
    }
    /************************ Over ***************************************/
#endif

#if STEP_2
    /**************** 2. 初始化/打开原轨迹文件与拐点文件 ***************************/
// 是否需要自己关闭原轨迹文件
    nav_trk_close_flag = 0;

// 生成转向点文件路径
    char turn_file_path[256] = {0};
    char dir_buf[128] = {0};
    char name_buf[128] = {0};

// 1. 兼容 / 和 \ 路径分隔符
    const char *last_slash = strrchr(filename, '/');
    const char *last_backslash = strrchr(filename, '\\');
    if (last_backslash != NULL) {
        if (last_slash == NULL || last_backslash > last_slash) {
            last_slash = last_backslash;
        }
    }

// 分隔符调试打印
    if (last_slash != NULL) {
        PRINT_MAP(mylib_log_enabled, "[DBG_PATH] 分隔符:%c 偏移:%ld file:%s\n",
                  *last_slash, (long)(last_slash - filename), filename);
    } else {
        PRINT_MAP(mylib_log_enabled, "[DBG_PATH] 无分隔符 file:%s\n", filename);
    }

// 2. 拆分目录
    if (last_slash != NULL) {
        long dir_len = (long)(last_slash - filename + 1);
        // 限制长度，防止超长越界
        if (dir_len > (long)sizeof(dir_buf) - 1) {
            dir_len = (long)sizeof(dir_buf) - 1;
        }
        strncpy(dir_buf, filename, (size_t)dir_len);
        dir_buf[sizeof(dir_buf) - 1] = '\0';
        PRINT_MAP(mylib_log_enabled, "[DBG_PATH] 目录段=[%s]\n", dir_buf);
    } else {
        dir_buf[0] = '\0';
        PRINT_MAP(mylib_log_enabled, "[DBG_PATH] 无目录\n");
    }

// 3. 提取纯文件名（不带目录）
    const char *file_name_only = (last_slash != NULL) ? (last_slash + 1) : filename;
    PRINT_MAP(mylib_log_enabled, "[DBG_PATH] 原始文件名:%s\n", file_name_only);

// 4. 截断后缀（如 .gpx, .txt 等）
    long pure_name_len = (long)strlen(file_name_only);
    const char *dot_pos = strrchr(file_name_only, '.');
    if (dot_pos != NULL) {
        pure_name_len = (long)(dot_pos - file_name_only);
        PRINT_MAP(mylib_log_enabled, "[DBG_PATH] 截取后缀后长度:%ld\n", pure_name_len);
    }

// 长度安全截断
    if (pure_name_len > (long)sizeof(name_buf) - 1) {
        pure_name_len = (long)sizeof(name_buf) - 1;
    }
    strncpy(name_buf, file_name_only, (size_t)pure_name_len);
    name_buf[sizeof(name_buf) - 1] = '\0';
    PRINT_MAP(mylib_log_enabled, "[DBG_PATH] 纯文件名=[%s]\n", name_buf);

// 5. 分段拼接最终路径
    int snp_ret = snprintf(turn_file_path, sizeof(turn_file_path),
                           "%s%s_turns.dat", dir_buf, name_buf);

// 溢出判断
    if (snp_ret < 0 || snp_ret >= (int)sizeof(turn_file_path)) {
        PRINT_MAP(mylib_log_enabled, "[ERROR] 路径缓冲区溢出 ret=%d buf_len=%d\n",
                  snp_ret, (int)sizeof(turn_file_path));
        return -1;
    }

    PRINT_MAP(mylib_log_enabled, "Turn points file path: %s\n", MAP_PATH_GPX_TURN);



// 6. 打开转向点文件
// 根据您的系统选择打开方式
#if 1  // 使用您的 map_yzl_open 接口
    file_t turn_file = map_yzl_open(MAP_PATH_GPX_TURN, O_RDWR | O_CREAT);
    if (MAP_YZL_FH_INVALID(turn_file)) {
        PRINT_MAP(mylib_log_enabled, "Failed to create turn points file: %s (ret=%d)\n",
                  turn_file_path, turn_file);
        map_free(temp_turn_buf);
        temp_turn_buf = NULL;
        return -1;
    }
#else
    // 如果使用其他平台的接口
    lfs_file_t *turn_file;
    int ret = map_yzl_open(turn_file_path, (void**)&turn_file, FS_O_RDONLY | FS_O_WRONLY | FS_O_CREAT);
    if (0 != ret) {
        PRINT_MAP(mylib_log_enabled, "Failed to create turn points file: %s (ret=%d)\n",
                  turn_file_path, ret);
        map_free(temp_turn_buf);
        temp_turn_buf = NULL;
        return -1;
    }
#endif
#if 0
    // 打开转向点文件（先创建，暂不写入）
    file_t turn_file = map_yzl_open(turn_file_path, O_RDWR);
    if (!turn_file) {
        printf("Failed to create turn points file: %s\n", turn_file_path);
        map_free(temp_turn_buf);
        temp_turn_buf = NULL;
        return -1;
    }
#endif
    printf("Turn file created successfully (handle: %p)\n", turn_file);

    file_t route_file;
    if (!MAP_YZL_FH_INVALID(track_file_handle_out)) {
        route_file = track_file_handle_out;
        printf("TEST1016:track_file_handle_out=%p-(%p) \n", track_file_handle_out, track_file_handle_out);
    } else {
        // 打开路线文件
        route_file = map_yzl_open(filename, O_RDONLY);
        printf("TEST1015:route_file=%p,(%p) \n", route_file, route_file);

        // 需要自己关闭
        nav_trk_close_flag = 1;
    }

    if (MAP_YZL_FH_INVALID(route_file)) {
        printf("Failed to map_yzl_open route file: %s\n", filename);
        map_yzl_close(turn_file);
        map_free(temp_turn_buf);
        temp_turn_buf = NULL;
        return -1;
    }
    printf("Route file opened successfully (handle: %p)\n", route_file);

    /************************ Over ***************************************/
#endif


#if STEP_3

    /****************3. 从原轨迹文件中读取轨迹点 *******************************/
    // 分段处理参数
    const int SEGMENT_SIZE = 200;          // 每段处理点数
    const int OVERLAP_SIZE = 0;//BUFFER_OVERLAP; // 段间重叠点数
    if (OVERLAP_SIZE >= SEGMENT_SIZE) {    // 避免重叠区大于分段
        printf("Invalid OVERLAP_SIZE (must be < SEGMENT_SIZE): OVERLAP=%d, SEGMENT=%d\n", OVERLAP_SIZE, SEGMENT_SIZE);
        map_yzl_close(route_file);
        map_yzl_close(turn_file);
        map_yzl_rm(turn_file_path);
        map_free(temp_turn_buf);
        temp_turn_buf = NULL;
        return -1;
    }

    int read_file_count = 0;

    // -------------------------- 新增：反向处理初始化 --------------------------
    int total_coords = 0;
    int current_coord_idx = 0;              // 正向：从0开始；反向：从最后一个坐标开始
    const size_t coord_byte_size = 2 * sizeof(uint32_t); // 单个坐标字节数
    int last_start_idx = -1;                // 反向读取：记录上一次起始索引（判断停滞）
    bool is_last_segment = false;           // 核心标记：是否为整条轨迹的最后一段
    bool is_forward_last_segment = false;   // 正向模式专用：标记最后一段

    // -------------------------- 新增：正向处理初始化 --------------------------

    long forward_read_bytes_total = 0;  //正向模式新增：记录已读取的总字节数（用于动态计算下一段偏移）
    long last_file_pos = 0;             // 提前声明，确保初始化时可见
    int empty_segment_count = 0;
    const int MAX_EMPTY_SEGMENTS = 3;
    int processed_total_points = 0;
    Coordinate* prev_segment_last = NULL;
    int prev_last_count = 0;
    // ------------------------------------------------------------------------

    // time_test_d = sys_timer_get_ms();


    if (reverse) {
        // 反向模式：初始化总点数+起始索引
        total_coords = get_total_coords_out(route_file);
        if (total_coords <= 0) {
            printf("reverse mode: get total coords failed (code: %d)\n", total_coords);
            map_yzl_close(route_file);
            map_yzl_close(turn_file);
            map_yzl_rm(turn_file_path);
            map_free(temp_turn_buf);
            temp_turn_buf = NULL;
            return -10;
        }
        current_coord_idx = total_coords - 1; // 起始索引：最后一个坐标
        printf("reverse mode: start from coord index %d, total coords: %d\n", current_coord_idx, total_coords);
    } else {
        // 正向模式：预判断总点数（用于标记最后一段）
        total_coords = get_total_coords_out(route_file);
        if (total_coords > 0) {
            printf("forward mode: total coords: %d\n", total_coords);
        } else {
            printf("forward mode: get total coords failed (code: %d)\n", total_coords);
            map_yzl_close(route_file);
            map_yzl_close(turn_file);
            map_yzl_rm(turn_file_path);
            map_free(temp_turn_buf);
            temp_turn_buf = NULL;
            return -10;
        }
        // 正向模式初始化：从文件开头开始读取
        forward_read_bytes_total = 0;
        map_yzl_lseek(route_file, 0, SEEK_SET);
        last_file_pos = get_opened_file_size_direct_out(route_file);
        printf("forward mode: init - last_file_pos=%ld (file start)\n", last_file_pos);
    }
    // ------------------------------------------------------------------------

    // 初始化缓冲区
    init_segment_buffer(OVERLAP_SIZE);
    printf("Segment buffer initialized (overlap: %d)\n", OVERLAP_SIZE);


    // time_test_m = sys_timer_get_ms();
    // int time_diff1 = time_test_m - time_test_d;
    // printf("init_segment_buffer 0121Time: %d \n", time_diff1);

    // 2. 分段读取和处理路线
    printf("Starting segment processing loop...\n");
    while (1) {
        // 循环退出条件：连续空段 或 已处理完最后一段
        if (empty_segment_count >= MAX_EMPTY_SEGMENTS || is_last_segment || is_forward_last_segment) {
            printf("Stopped: %s\n", is_last_segment || is_forward_last_segment ? "all segments processed" : "continuous empty segments");
            printf("Test1210:Stopped: %s\n", is_last_segment || is_forward_last_segment ? "all segments processed" : "continuous empty segments");
            break;
        }

        // 读取当前段
        Coordinate* segment = NULL;
        int segment_count = 0;
        long read_offset = 0;
        int current_start_idx = -1; // 新增：记录当前段的起始索引（反向模式用）
        bool is_first_read = false;

        if (reverse) {
            // 反向模式读取逻辑
            if (current_coord_idx < 0) {
                segment_count = 0;
            } else {
                int end_idx = current_coord_idx;

                // 考虑缓冲区重叠调整起始索引
                int start_idx;
                if (current_coord_idx == total_coords - 1) {
                    // 第一次读取：正常计算
                    start_idx = end_idx - SEGMENT_SIZE + 1;
                } else {
                    // 后续读取：考虑缓冲区重叠，减少读取范围
                    start_idx = end_idx - (SEGMENT_SIZE - OVERLAP_SIZE) + 1;
                }

                // 数据读取前偏移量确认
                if (start_idx < 0) {
                    start_idx = 0;
                }
                current_start_idx = start_idx;
                int read_count = end_idx - start_idx + 1;
                printf("reverse mode: reading segment [%d, %d] (count: %d)\n", start_idx, end_idx, read_count);
                read_offset = (long)start_idx * coord_byte_size;
                int current_segment_actual_count = end_idx - start_idx + 1;
                int actual_read_count = fmin(current_segment_actual_count, SEGMENT_SIZE);
                printf("reverse mode: current segment [%d, %d] has %d points, adjusted map_yzl_read count=%d\n",
                       start_idx, end_idx, current_segment_actual_count, actual_read_count);

                // time_test_e = sys_timer_get_ms();

                // 读取原轨迹文件
                segment_count = read_segment_data_new_out(route_file, &segment, SEGMENT_SIZE, OVERLAP_SIZE, read_offset, actual_read_count, reverse);
                printf("TEST1210:read_segment_data_new_out-segment_count = %d \n", segment_count);


                // 反转段内坐标顺序（恢复轨迹连续性）
                if (segment && segment_count > 0) {
                    reverse_coords(segment, segment_count);
                    printf("reverse mode: reversed %d coordinates in segment\n", segment_count);
                }

                // 是否第一次读取
                is_first_read = (current_coord_idx == total_coords - 1);
                printf("TEST1113:current_coord_idx=%d,total_coords - 1=%d,is_first_read=%d \n", current_coord_idx, total_coords - 1, is_first_read);

                // 更新下一次读取索引+标记最后一段
                current_coord_idx = start_idx - 1;
                printf("reverse mode: next end index = %d\n", current_coord_idx);

                // 标记最后一段：当前start_idx=0时，下一次current_coord_idx=-1，为最后一段
                if (start_idx == 0) {
                    is_last_segment = true;
                    printf("reverse mode: marked as last segment\n");
                }


                // time_test_f = sys_timer_get_ms();
                // int time_diff2 = time_test_f - time_test_e;
                // printf("read_segment_data_new_out 0121Time: %d \n", time_diff2);

            }
        } else {

            // time_test_n = sys_timer_get_ms();

            // 正向模式读取逻辑
            read_offset = forward_read_bytes_total;
            // 计算剩余未读取的点数
            int remaining_points = total_coords - processed_total_points;
            segment_count = 0;

            if (remaining_points > 0) { // 还有剩余点
                // 数据读取前偏移量确认
                int actual_read_size = (remaining_points < SEGMENT_SIZE) ? remaining_points : SEGMENT_SIZE;
                long pos_before = get_opened_file_size_direct_out(route_file);
                printf("forward mode: map_yzl_read before - pos=%ld, offset=%ld, remaining=%d, actual_read=%d\n",
                       pos_before, read_offset, remaining_points, actual_read_size);

                // 读取原轨迹文件
                segment_count = read_segment_data_new_out(route_file, &segment, SEGMENT_SIZE, OVERLAP_SIZE, read_offset, actual_read_size, reverse);

                long pos_after = get_opened_file_size_direct_out(route_file);
                printf("forward mode: map_yzl_read after - pos=%ld, segment_count=%d (bytes map_yzl_read: %ld)\n",
                       pos_after, segment_count, pos_after - pos_before);

                // 异常处理：读取失败但仍有剩余点，避免死循环
                if (segment_count <= 0 && remaining_points > 0) {
                    printf("forward mode: map_yzl_read failed but remaining points=%d, break loop\n", remaining_points);
                    break;
                }

                // 是否第一次读取
                is_first_read = (read_offset == 0);
                printf("TEST1113:read_offset=%ld,is_first_read=%d \n", read_offset, is_first_read);

                processed_total_points += segment_count;
                forward_read_bytes_total += segment_count * coord_byte_size;
                printf("forward mode: processed total points=%d, total bytes map_yzl_read=%ld\n",
                       processed_total_points, forward_read_bytes_total);
                // 仅当已处理点数 ≥ 总点数时，标记最后一段
                if (total_coords > 0 && processed_total_points >= total_coords) {
                    is_forward_last_segment = true;
                    printf("forward mode: marked as last segment (total_coords=%d, processed=%d)\n",
                           total_coords, processed_total_points);
                }
            } else {
                // 无剩余点，标记为最后一段
                is_forward_last_segment = true;
                printf("forward mode: no remaining points, marked as last segment\n");
            }

            // time_test_o = sys_timer_get_ms();
            // int time_diff9 = time_test_o - time_test_n;
            // printf("read_segment_data_new_out 0121Time: %d \n", time_diff9);

        }

        // time_test_g = sys_timer_get_ms();

        // 处理当前读到的轨迹段，进行拐点提取算法1
        // nav_system_init_step3(segment,segment_count,is_first_read);
        nav_system_init_step3_new(segment, segment_count, is_first_read, read_file_count);

        // time_test_h = sys_timer_get_ms();
        // int time_diff3 = time_test_h - time_test_g;
        // printf("nav_system_init_step3_new 0121Time: %d \n", time_diff3);

        printf("Read segment: count=%d, pointer=%p\n", segment_count, segment);

        // -------------------------- 区分正向/反向的停滞判断 --------------------------
        if (reverse) {
            // 反向模式：通过起始索引判断是否停滞（正常应递减）
            if (current_start_idx != -1 && segment_count > 0) {
                if (last_start_idx == current_start_idx) {
                    printf("Detected reverse map_yzl_read stuck (start_idx: %d), breaking loop\n", current_start_idx);
                    map_free(segment);
                    segment = NULL;
                    break;
                }
                last_start_idx = current_start_idx; // 更新上一次起始索引
            }
        } else {
            // 正向模式：通过当前文件指针位置判断（替换原文件大小判断）
            long current_pos = map_yzl_lseek(route_file, 0, SEEK_CUR);
            printf("TEST1012:current_pos=%ld \n", current_pos);

            last_file_pos = current_pos;
            printf("Current file position: %ld\n", current_pos);
        }

        // 处理读取结果（空段/文件结束）
        if (segment_count <= 0) {
            empty_segment_count++;
            printf("Empty segment (count: %d)\n", empty_segment_count);
            map_free(segment); // 释放空段内存
            segment = NULL;
            continue; // 空段时跳过后续处理，进入下一次循环
        }
        empty_segment_count = 0;
        printf("Processing segment with %d points\n", segment_count);

        // time_test_i = sys_timer_get_ms();

        // 处理当前读到的轨迹段，进行拐点提取算法2，注意这步操作之后会
        //int step4_ret = nav_system_init_step4(segment,segment_count,prev_segment_last,prev_last_count,temp_turn_buf,&temp_turn_count,TEMP_TURN_MAX,reverse,is_last_segment,is_forward_last_segment,turn_file);
        int step4_ret = nav_system_init_step4_new(segment, segment_count, prev_segment_last, prev_last_count, temp_turn_buf, &temp_turn_count, TEMP_TURN_MAX, reverse, is_last_segment, is_forward_last_segment, turn_file, read_file_count);


        // time_test_j = sys_timer_get_ms();
        // int time_diff4 = time_test_j - time_test_i;
        // printf("nav_system_init_step4_new 0121Time: %d,segment=%p \n", time_diff4,segment);

        if (NULL != segment) {
            printf("TEST0120:map_free(segment) \n");
            map_free(segment);
            segment = NULL;
        }

        if (step4_ret < 0) {
            break;
        }

        read_file_count++;
    }
    /*************************************** Over **********************************************/

    // 经过上面的3步后，有用的数据是temp_turn_buf，这个是用于存储拐点数据的

#endif

    // 关闭原轨迹文件
    if (nav_trk_close_flag && (0 < route_file)) {
        map_yzl_close(route_file);
        printf("Closed route file\n");
    }

#if STEP_4

    // 轨迹读取完成后的整理

    // time_test_k = sys_timer_get_ms();

    // int step5_ret = nav_system_init_step5(temp_turn_count,temp_turn_buf,turn_file,turn_file_path);
    int step5_ret = nav_system_init_step5_new(temp_turn_count, temp_turn_buf, turn_file, turn_file_path);


    // time_test_l = sys_timer_get_ms();
    // int time_diff5 = time_test_l - time_test_k;
    // printf("nav_system_init_step5_new 0121Time: %d \n", time_diff5);

    printf("step5_ret=%d \n", step5_ret);
#endif




    return step5_ret;
}


/**
 * @brief 最简单的文件读写测试
 */
void test_simple_write_read(void)
{
    const char *test_file = "mnt/sdfile/res/yd_c047_ui_res/test_write.bin";

    printf("=== Simple File Test ===\n");

    // 1. 写入数据
    printf("1. Opening file for write...\n");
    file_t fh = map_yzl_open(test_file, O_RDWR | O_CREAT);
    if (MAP_YZL_FH_INVALID(fh)) {
        printf("   ERROR: Open failed! fh=%p\n", fh);
        return;
    }
    printf("HUIWHDGUX \n");
    printf("   Open success: fh=%p\n", fh);



    const char *test_data = "Hello123";
    printf("2. Writing data: '%s' (len=%zu)\n", test_data, strlen(test_data));

    ssize_t write_ret = map_yzl_write(fh, test_data, strlen(test_data));
    printf("   Write result: %zd\n", write_ret);

    if (write_ret < 0) {
        printf("   ERROR: Write failed!\n");
        map_yzl_close(fh);
        return;
    }

    // 3. 关闭文件
    printf("3. Closing file...\n");
    map_yzl_close(fh);

    // 4. 读取数据
    printf("4. Reopening file for read...\n");
    fh = map_yzl_open(test_file, O_RDONLY);
    if (MAP_YZL_FH_INVALID(fh)) {
        printf("   ERROR: Reopen failed! fh=%p\n", fh);
        return;
    }

    char read_buf[100] = {0};
    printf("5. Reading data...\n");
    ssize_t read_ret = map_yzl_read(fh, read_buf, sizeof(read_buf) - 1);
    printf("   Read result: %zd bytes\n", read_ret);

    if (read_ret > 0) {
        read_buf[read_ret] = '\0';
        printf("   Read data: '%s'\n", read_buf);

        if (strcmp(read_buf, test_data) == 0) {
            printf("   ✓ SUCCESS: Write and read match!\n");
        } else {
            printf("   ✗ FAIL: Data mismatch! Expected '%s', got '%s'\n",
                   test_data, read_buf);
        }
    }

    // 6. 关闭并删除测试文件
    map_yzl_close(fh);
    map_yzl_rm(test_file);
    printf("6. Test file deleted\n");
    printf("=== Test Complete ===\n");
}



int nav_system_init_new(const char* filename, bool reverse)
{
    //return 0;
    // 测试文件读取
    // test_simple_write_read();

    // time_test_a = sys_timer_get_ms();

    printf("nav_system_init_new \n");
    int step1_ret = nav_system_init_step1();
    if (0 == step1_ret) {
        printf("nav_system_init_new Fail (step1) \n");
        /* 算法没初始化成功就**不要再往下走**：step2 会往半初始化的状态里灌
         * 轨迹段，走完接着崩（实测日志：step1 Fail 后 step2 读到最后一个 segment
         * 就 Chip Exception）。这里直接返回，让调用方保持"导航没起来"的状态。 */
        map_route_active = false;
        return 0;
    }

    // time_test_b = sys_timer_get_ms();
    // int time_diff6 = time_test_b - time_test_a;
    // printf("nav_system_init_step1 0121Time: %d \n", time_diff6);

    int step2_ret = nav_system_init_step2(filename, reverse);
    if (0 >= step2_ret) {
        printf("nav_system_init_step2 Fail \n");
        map_route_active = false;
        return step2_ret;
    }

    /* 导航起来了：路线点缓存作废，下一帧重读一次 .gpx（之后每帧只用缓存）。 */
    map_route_active = true;
    map_render_route_cache_reset();

    // time_test_c = sys_timer_get_ms();
    // int time_diff7 = time_test_c - time_test_a;
    // printf("nav_system_init_new all 0121Time: %d \n", time_diff7);

    return step2_ret;

}

/* 走完一圈后把导航状态整个重来（循环提醒）。
 *
 * nav 库的搜索窗口还停在上圈末尾，而模拟位置在这时瞬移回起点：把这种不连续
 * 输入喂给旧状态，库会把负的段号写进 start_search_index，下一帧
 * get_navi_remaindistance() 拿它当 for 循环下界越界读，打死芯片
 * （机理见 map_port.c 的 trk_simulated_lap1_done）。重开一次导航，状态从起点
 * 重新建，第二圈照常出提醒。与参考实现 map_demo.c 的
 * "lap done, restart navigation"（nav_stop + nav_start）是同一做法。
 *
 * 不重调 set_read_trk_filename：路径没变，它会 close/reopen 读轨迹用的 tmp 文件，
 * 而读点一侧可能正拿着同一个句柄；需要时 trk_get_coordinate_new() 会自己开。 */
void map_nav_loop_restart(void)
{
    /* 先停再起。日志实测：不先停的时候 nav_system_init_step1() 直接返回 0
     * （"nav_system_init_new Fail"），随后 step2 往半初始化的状态里灌轨迹段，
     * 读到最后一个 segment 就 Chip Exception。
     * 注意只在**导航确实在跑**时才 deinit —— 空状态下 deinit 会去关没打开的
     * 文件/释放没分配的内存，以前就是在那种情况下打死过。 */
    extern bool nav_get_system_run_status(void);

    printf("[MAP_NAV] lap done, restart navigation\n");

    /* 停读路线：重开期间 trk 句柄会被库重新初始化，别让渲染线程这时去读。 */
    map_route_active = false;
    map_render_route_cache_reset();

    if (nav_get_system_run_status()) {
        nav_system_deinit();
    }

    int ret = nav_system_init_new(MAP_PATH_TRACK_GPX, false);
    printf("[MAP_NAV] restart done ret=%d\n", ret);
}


/**
 * @brief 计算指定比例尺与10km比例尺之间的倍数
 * @param scale 比例尺枚举值
 * @return 相对于10km比例尺的倍数（返回值 < 1 表示比10km比例尺更大，> 1 表示更小）
 * @note 例如：SCALE_1_1KM 返回 10（表示是10km比例尺的1/10倍）
 *        SCALE_1_100KM 返回 0.1（表示是10km比例尺的10倍）
 */
double get_scale_multiple_relative_to_10km(int scale)
{
    // 10km比例尺对应的枚举值
    const int SCALE_10KM = SCALE_1_10KM;

    // 每个比例尺对应的实际距离（单位：米）
    static const double scale_distances[] = {
        [SCALE_1_10000KM] = 10000000.0,  // 10000km = 10,000,000m
        [SCALE_1_5000KM] = 5000000.0,   // 5000km  = 5,000,000m
        [SCALE_1_2000KM] = 2000000.0,   // 2000km  = 2,000,000m
        [SCALE_1_1000KM] = 1000000.0,   // 1000km  = 1,000,000m
        [SCALE_1_500KM] = 500000.0,    // 500km   = 500,000m
        [SCALE_1_200KM] = 200000.0,    // 200km   = 200,000m
        [SCALE_1_100KM] = 100000.0,    // 100km   = 100,000m
        [SCALE_1_50KM] = 50000.0,     // 50km    = 50,000m
        [SCALE_1_25KM] = 25000.0,     // 25km    = 25,000m
        [SCALE_1_20KM] = 20000.0,     // 20km    = 20,000m
        [SCALE_1_10KM] = 10000.0,     // 10km    = 10,000m
        [SCALE_1_5KM] = 5000.0,      // 5km     = 5,000m
        [SCALE_1_2KM] = 2000.0,      // 2km     = 2,000m
        [SCALE_1_1KM] = 1000.0,      // 1km     = 1,000m
        [SCALE_1_500M] = 500.0,       // 500m    = 500m
        [SCALE_1_200M] = 200.0,       // 200m    = 200m
        [SCALE_1_100M] = 100.0,       // 100m    = 100m
        [SCALE_1_50M] = 50.0,        // 50m     = 50m
        [SCALE_1_20M] = 20.0,        // 20m     = 20m
    };

    // 检查scale是否有效
    if (scale < 0 || scale >= sizeof(scale_distances) / sizeof(scale_distances[0])) {
        return -1.0;  // 返回-1表示无效输入
    }

    // 计算倍数：指定比例尺的距离 / 10km比例尺的距离
    return  scale_distances[SCALE_10KM] / scale_distances[scale];
}



//【最大开放到10公里，然后zoom，要轨迹和图完全显示在屏幕上】

// 1.解析出轨迹合适展示的比例尺

// 2.计算的比例尺是10km的多少倍，则会Zoom多少倍

// 3.先以10km比例尺绘制地图底图

// 4.将地图底图先Zoom后放到展示用的buffer中

// 5.再绘制轨迹

// 6.展示


/**
 * @brief  地图绘制运动结束后轨迹的核心接口
 *
 * 该函数完成运动轨迹绘制的全流程：先计算轨迹的经纬度范围与中心点、比例尺，再绘制地图底图（土地/水域/道路），
 * 若轨迹范围超过10KM则对底图进行缩放适配，最后遍历轨迹点并绘制完整运动轨迹，同时记录轨迹的起始和结束坐标。
 *
 * @param[in]  buf                外部传入的画布缓冲区，作为轨迹绘制的内存载体（非NULL时才执行绘制逻辑）
 * @param[in]  map_show_canvas    LVGL画布对象，用于显示最终缩放后的地图+轨迹
 * @param[in]  map_pic_buf        地图底图的缓冲区，存储底图绘制后的像素数据
 * @param[in]  map_pic_canvas     LVGL画布对象，用于绘制地图底图（土地/水域/道路）
 * @param[in]  coord_callback     获取轨迹点经纬度的回调函数，调用该函数可遍历所有轨迹点（返回true表示有下一个点，false结束）
 * @param[out] start              输出参数，存储轨迹的起始点坐标（画布像素坐标系）
 * @param[out] end                输出参数，存储轨迹的结束点坐标（画布像素坐标系）
 * @param[in]  map_width          地图画布的宽度（像素）
 * @param[in]  map_height         地图画布的高度（像素）
 * @param[in]  img_max_size       路线起始/终止点图标占用的最大尺寸，用于计算比例尺时预留空间
 *
 * @retval 无返回值
 */
void movement_locus_draw_track(lv_color_t* buf, lv_obj_t* map_show_canvas, lv_color_t* map_pic_buf, lv_obj_t* map_pic_canvas, mlp_get_coord_fun_t coord_callback, gfx_point_t* start, gfx_point_t* end, uint16_t map_width, uint16_t map_height, uint32_t img_max_size)
{
    if (NULL != buf) {

        // 运动记录轨迹绘制画布缓冲使用传进来的大小
        gfx_wdth = map_width;
        gfx_hght = map_height;
        //1.绘制指针指向传入的buf地址
        map_buf = map_pic_buf;

        //2.确定轨迹的中心点与比例尺
        double min_lat = 90;
        double max_lat = -90;
        double min_lon = 180;
        double max_lon = -180;
        int trk_scale = 0;
        double lon, lat;			// 存储每个读出的轨迹点信息

        // 设置宽高
        m_rect.left = 0;
        m_rect.top = 0;
        m_rect.width = map_width;
        m_rect.height = map_height;

        //遍历得到轨迹的经纬度范围【最大最小经纬度范围】
        trk_get_border_new(&min_lon, &min_lat, &max_lon, &max_lat);

        //根据得到的经纬度范围，计算得到轨迹的中心点以及比例尺
        m_draw_coord.latitude = (min_lat + max_lat) / 2;
        m_draw_coord.longitude = (min_lon + max_lon) / 2;
        // 计算比例尺时减去路线起始点终止点图片大小
        uint32_t resolution = MIN(map_width - img_max_size, map_height - img_max_size);
        trk_scale = mlp_calc_scale(min_lon, min_lat, max_lon, max_lat, resolution);
#if 0
        //设置预览轨迹的比例尺
        set_preview_trk_scale(trk_scale);
        SYS_LOG_INF("movement_locus_draw_track=> %f, %f, %f, %f, %u, %u\n", min_lon, min_lat, max_lon, max_lat, resolution, trk_scale);

        trk_scale = get_preview_trk_scale();
        SYS_LOG_INF("TEST0825:get_preview_trk_scale=%d \n", get_preview_trk_scale());
#endif
        //3.确定绘制轨迹的底图的相关信息，如最大最小经纬度等【实际不用绘制底图】
        m_coord_min = m_coord_max = m_draw_coord;
        mlp_ratio_cal(m_draw_coord, trk_scale);


        //4. 如果需要刷新，首先要全擦 运动记录的轨迹背景为黑色
        gfx_clear(GFX_RGB(0, 0, 0));
        //整理经纬度范围
        tree_rect_t m_coord = { 0 };
        m_coord.box[0] = m_coord_min.longitude;
        m_coord.box[1] = m_coord_min.latitude;
        m_coord.box[2] = m_coord_max.longitude;
        m_coord.box[3] = m_coord_max.latitude;

        //5.绘制地图底图
        landuse_callback(&m_coord);    //绘制土地
        water_callback(&m_coord);      //绘制水域
#if (ROAD_ENABLE == 1)
        MAP_ROAD_LAYER_BEGIN();
        loads_callback(&m_coord);      //绘制道路
        MAP_ROAD_LAYER_END();
#endif

        //6.假如解析后的轨迹比例尺大于10KM范围，则需要进行缩放
        double zoom_count = 0;
        int zoom_map_width = 0, zoom_map_height = 0;
        uint16_t zoom_flag = 256;

        // 如果比例尺大于10km比例尺
        if (trk_scale < SCALE_1_10KM) {
            zoom_count = get_scale_multiple_relative_to_10km(trk_scale);
            zoom_map_width = zoom_count * map_width;
            zoom_map_height = zoom_count * map_height;
            zoom_flag = 256 * zoom_count;
        }


        lv_image_dsc_t *img_my_image = lv_canvas_get_img(map_pic_canvas);
        lv_canvas_transform(map_show_canvas, img_my_image, 0, zoom_flag, (map_width - zoom_map_width) / 2, (map_height - zoom_map_height) / 2, map_width / 2, map_height / 2, false);


        //6.绘制指针指向整屏的buf缓冲区
        map_buf = map_buf;

        //7.获取轨迹并绘制
        utl_geo_coord_t coord;						//存储轨迹点，用于转为当前点
        uint32_t cnt = 0;							//轨迹条数
        gfx_point_t last_point, cur_point;			//轨迹点的xy坐标
        while (coord_callback(&lon, &lat)) {
            coord.longitude = lon;
            coord.latitude = lat;
            map_coord_get_pos(coord, &cur_point);
            if (cnt > 0) {
                gfx_color_layer_set(GFX_LAYER_ROUTE, GFX_RGB(0, 0, 255)); /* 轨迹蓝线：导航线层级 */
                gfx_draw_line(last_point.x, (m_rect.top + m_rect.height) - last_point.y, cur_point.x, (m_rect.top + m_rect.height) - cur_point.y, GFX_RGB(0, 0, 255), 6);
            } else {
                *start = cur_point;
            }
            cnt++;
            last_point = cur_point;
        }
        *end = last_point;

    }
}
