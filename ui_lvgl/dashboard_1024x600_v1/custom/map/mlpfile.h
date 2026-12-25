/**
 * @file mlpfile.h
 * @brief 该头文件定义了地图绘制相关的常量、类型、结构体和函数原型，
 *        用于实现地图的初始化、绘制、文件操作以及各种地图元素的处理。
 *
 * @author
 * @copyright
 */

#ifndef __MLPFILE_H__
#define __MLPFILE_H__

/*--------------------------------------------------------------------
 *                            INCLUDES
 *--------------------------------------------------------------------*/
#include <stdint.h>
#include "utl_geo.h"
//#include "rect.h"
#include "gfx_pub.h"
#include <stdlib.h>
#include <string.h>
#include "mlp_tree.h"
#include "dbase.h"

/*--------------------------------------------------------------------
 *                      日志出口与开关
 *
 *  原 map_log.h 的内容，2026-11-12 并入本文件。原因：本库只有这一个公共
 *  入口头，而 MHP_LOG / PRINT_MAP 等宏本身就依赖下面的 MAP_LOG_I_IF，
 *  单独成头只会让发布包多一个"必须跟着一起带"的文件。
 *  声明在主工程侧仍然有效：应用只需要 #include "mlpfile.h"。
 *
 *  一、为什么要这一层（而不是各处直接 printf）
 *     1. 输出通道只有一处可换：换平台只改 MAP_LOG_OUT 一行；
 *     2. 可按「级别 × 模块」整体开关，出货关掉、现场单开某一路，不必重编库；
 *     3. 逐帧打印很密，没有开关的话串口本身会成为绘制耗时的主要来源。
 *
 *  二、编译期总闸（MAP_LOG_ENABLE）
 *     默认 1：保留错误信息，调试打印靠下面的级别开关压掉。
 *     设 0 则所有打印宏展开成 ((void)0)，格式串也不进 .rodata。
 *
 *  三、运行期开/关：map_log_level / map_log_modules 两个变量（定义在 map_log.c），
 *     应用侧任何时候调 map_log_set(level, modules) 即可改，不用重编库。
 *     库编出来默认 ERROR + 全模块。
 *
 *  ⚠ 本工程（杰理 3806 / br33）**不能**在这里 include <stdio.h>：
 *     fs/fs.h 自己 typedef 了 FILE / fread / fseek，签名与标准头冲突。
 *     杰理 SDK 的 printf 由 printf.h 提供（宏形式，LOG_MAX_ARG_NUM = 14，
 *     参数过多的调用点会编不过）；lib_demo 独立编译时按隐式声明用，
 *     与合入前 mlpfile.c 里那些裸 printf 是同一个编译环境。
 *--------------------------------------------------------------------*/
#ifdef __cplusplus
extern "C" {
#endif

/* ---- 级别与模块位 ---- */
#define MAP_LOG_LVL_OFF     0
#define MAP_LOG_LVL_ERROR   1
#define MAP_LOG_LVL_WARN    2
#define MAP_LOG_LVL_INFO    3
#define MAP_LOG_LVL_DEBUG   4
#define MAP_LOG_LVL_TRACE   5

#define MAP_LOG_MOD_MHP     (1u << 0)   /* 数据读取（新格式）      */
#define MAP_LOG_MOD_MLP     (1u << 1)   /* 数据读取（老格式）/索引 */
#define MAP_LOG_MOD_NAV     (1u << 2)   /* 导航 / 轨迹             */
#define MAP_LOG_MOD_GFX     (1u << 3)   /* 绘图                    */
#define MAP_LOG_MOD_DBASE   (1u << 4)   /* 数据库                  */
#define MAP_LOG_MOD_UTL     (1u << 5)   /* 工具 / 文件             */
#define MAP_LOG_MOD_APP     (1u << 6)   /* 应用层                  */
#define MAP_LOG_MOD_ALL     0xFFFFu

/* ---- 编译期总闸 ---- */
#ifndef MAP_LOG_ENABLE
#define MAP_LOG_ENABLE      1
#endif

/* ---- 应用侧默认配置（客户改这里） ----
   MAP_LOG_LEVEL_CFG   : 0=OFF 1=ERROR 2=WARN 3=INFO 4=DEBUG 5=TRACE
   MAP_LOG_MODULES_CFG : 模块位掩码，可或起来
   也可以在编译选项里 -DMAP_LOG_LEVEL_CFG=... 覆盖。 */
#ifndef MAP_LOG_LEVEL_CFG
#define MAP_LOG_LEVEL_CFG   MAP_LOG_LVL_ERROR
#endif
#ifndef MAP_LOG_MODULES_CFG
#define MAP_LOG_MODULES_CFG MAP_LOG_MOD_ALL
#endif

/* 每个编译单元在**所有 #include 之前**绑定自己的模块位；没绑定的按全部模块处理 */
#ifndef MAP_LOG_MODULE
#define MAP_LOG_MODULE      MAP_LOG_MOD_ALL
#endif

/* ---- 运行期开关（实现见 map_log.c） ---- */
extern volatile int      map_log_level;
extern volatile unsigned map_log_modules;

void     map_log_set(int level, unsigned modules);
int      map_log_get_level(void);
unsigned map_log_get_modules(void);

/* ---- 输出通道：换平台只改这一行 ---- */
#ifndef MAP_LOG_OUT
#define MAP_LOG_OUT(...)    printf(__VA_ARGS__)
#endif

/* ---- 打印宏 ---- */
#if MAP_LOG_ENABLE

#define MAP_LOG_ON_(lvl) \
    ((map_log_level >= (lvl)) && ((map_log_modules & (MAP_LOG_MODULE)) != 0u))

#define MAP_LOGE(...) do { if (MAP_LOG_ON_(MAP_LOG_LVL_ERROR)) MAP_LOG_OUT(__VA_ARGS__); } while (0)
#define MAP_LOGW(...) do { if (MAP_LOG_ON_(MAP_LOG_LVL_WARN))  MAP_LOG_OUT(__VA_ARGS__); } while (0)
#define MAP_LOGI(...) do { if (MAP_LOG_ON_(MAP_LOG_LVL_INFO))  MAP_LOG_OUT(__VA_ARGS__); } while (0)
#define MAP_LOGD(...) do { if (MAP_LOG_ON_(MAP_LOG_LVL_DEBUG)) MAP_LOG_OUT(__VA_ARGS__); } while (0)
#define MAP_LOGV(...) do { if (MAP_LOG_ON_(MAP_LOG_LVL_TRACE)) MAP_LOG_OUT(__VA_ARGS__); } while (0)

/* 带运行期附加条件的版本（PRINT_MAP / MHP_LOG 这类）：
   cond 是调用方自己的开关，与等级/模块开关同时生效。 */
#define MAP_LOG_E_IF(cond, ...) do { if (MAP_LOG_ON_(MAP_LOG_LVL_ERROR) && (cond)) MAP_LOG_OUT(__VA_ARGS__); } while (0)
#define MAP_LOG_W_IF(cond, ...) do { if (MAP_LOG_ON_(MAP_LOG_LVL_WARN) && (cond))  MAP_LOG_OUT(__VA_ARGS__); } while (0)
#define MAP_LOG_I_IF(cond, ...) do { if (MAP_LOG_ON_(MAP_LOG_LVL_INFO) && (cond))  MAP_LOG_OUT(__VA_ARGS__); } while (0)
#define MAP_LOG_D_IF(cond, ...) do { if (MAP_LOG_ON_(MAP_LOG_LVL_DEBUG) && (cond)) MAP_LOG_OUT(__VA_ARGS__); } while (0)
#define MAP_LOG_V_IF(cond, ...) do { if (MAP_LOG_ON_(MAP_LOG_LVL_TRACE) && (cond)) MAP_LOG_OUT(__VA_ARGS__); } while (0)

#else  /* MAP_LOG_ENABLE == 0：整条语句（含格式串）一起消失 */

#define MAP_LOGE(...)              ((void)0)
#define MAP_LOGW(...)              ((void)0)
#define MAP_LOGI(...)              ((void)0)
#define MAP_LOGD(...)              ((void)0)
#define MAP_LOGV(...)              ((void)0)
#define MAP_LOG_E_IF(cond, ...)    ((void)0)
#define MAP_LOG_W_IF(cond, ...)    ((void)0)
#define MAP_LOG_I_IF(cond, ...)    ((void)0)
#define MAP_LOG_D_IF(cond, ...)    ((void)0)
#define MAP_LOG_V_IF(cond, ...)    ((void)0)

#endif /* MAP_LOG_ENABLE */

#ifdef __cplusplus
}
#endif

/*--------------------------------------------------------------------
 *                      LITERAL CONSTANTS
 *--------------------------------------------------------------------*/
// 单缓冲区配置
#define CONFIGE_ONE_BUF  0
#define CANVAS_TEST_CONFIG (0)

// 新增道路名称与POI名称宏控制
#define CONFIGE_NAME_ADD  (1)

#define ROADS_NAME_CONFIG (0)

#define JUST_FOR_SHOW_CONFIG (1)

#define LVGL_DRAW_LINE_NUM (8)


// 最小和最大比例尺值
#define SCALE_MIN_VAL   SCALE_1_20M
#define SCALE_MAX_VAL   SCALE_1_100KM

// 地图颜色定义
#define BKGD_COLOR          GFX_RGB(200, 200, 210) // 背景色
#define BKGD_COLOR_RED          GFX_RGB(0, 0, 255) // 背景色

#define PEN_COLOR           GFX_RGB(255, 216, 107)
#define HIGHWAY_COLOR       GFX_RGB(255, 182, 118)
#define OTHER_ROAD_COLOR    GFX_RGB(255, 255, 255)

// 数据库路径定义
#ifdef CONFIG_MASS_STORAGE_DISK_NAME
#define DATABASE_PATH "/" CONFIG_MASS_STORAGE_DISK_NAME ":/"
#else
#define DATABASE_PATH "/SD:/"
#endif

// 输入记录默认文件路径
#ifdef CONFIG_MASS_STORAGE_DISK_NAME
#define INPUTREC_DEFAULT_FILE_PATH_1 "/" CONFIG_MASS_STORAGE_DISK_NAME ":/.input.rec"
#else
#define INPUTREC_DEFAULT_FILE_PATH_1 "/SD:/.input.rec"
#endif

// 日志类型定义
#define LOG_TYPE_ERROR      "[ERROR]"
#define LOG_TYPE_WARNING    "[WARNING]"
#define LOG_TYPE_INFO       "[INFO]"
#define LOG_TYPE_DEBUG      "[DEBUG]"

/*--------------------------------------------------------------------
 *  库内调试打印（编译期总闸）
 *
 *  0（默认）= 整条语句连同格式串一起消失，不进 .rodata，也不打印。
 *  1        = 保留原有打印，用于现场定位。
 *
 *  故意不在格式串里带文件名/函数名/行号：出货库里不该出现库源码的文件名。
 *  需要定位时用 map_log 的等级/模块开关，或临时打开本开关重编。
 *
 *  ⚠ 杰理 3806 上置 1 要留意：SDK 的 printf 是宏，带参数个数上限
 *    （LOG_MAX_ARG_NUM = 14），参数过多的调用点会编不过。
 *--------------------------------------------------------------------*/
#ifndef MAP_LIB_PRINTF
#ifndef MAP_LIB_DEBUG_PRINT
#define MAP_LIB_DEBUG_PRINT   0
#endif

#if MAP_LIB_DEBUG_PRINT
#define MAP_LIB_PRINTF(...)   printf(__VA_ARGS__)
#else
#define MAP_LIB_PRINTF(...)   ((void)0)
#endif
#endif

// 打印日志宏
#define PRINT_TRACE(type, fmt, ...) do { \
    MAP_LIB_PRINTF("%s: " fmt "\n", type, ##__VA_ARGS__); \
} while (0)



// 修改宏定义，将 type 作为可选参数或移除
#define PRINT_MAP(condition, fmt, ...) do { \
    if (condition) { \
        MAP_LIB_PRINTF("[MAP] " fmt "\n", ##__VA_ARGS__); \
    } \
} while(0)



extern int mylib_log_enabled;

// 可选：提供设置函数
void mylib_set_log_enabled(int enabled);

/*--------------------------------------------------------------------
 *        数据方案联调日志（MHP_LOG / mhp_log_enabled）
 *--------------------------------------------------------------------
 *   编译期 MHP_LOG         1 = 编译进日志；0 = 连同格式串一起从 .rodata 消失。
 *   运行期 mhp_log_enabled 默认 1；出货前一键静默 mhp_set_log_enabled(0)，
 *                          不必重编。两者是"与"的关系。
 *
 * 两条铁律：
 *   1) 格式串只用 %d/%u/%s/%p/%x，不用 %f。
 *   2) 每帧重绘都会调到的分流点一律经 mhp_log_gate() 节流。
 *
 * 排查口诀：整个串口一行 [[MHP]] 都没有 = 没进固件（或日志被关了），
 * 而不是"没走到"。 */
#ifndef MHP_LOG
#define MHP_LOG            1
#endif

extern int mhp_log_enabled;      /* 运行期开关 */

#define MHP_LOG_LN(fmt, ...)  \
    MAP_LOG_I_IF((MHP_LOG) && mhp_log_enabled, "[[MHP]] " fmt "\n", ##__VA_ARGS__)

#define MHP_LOG_G(cnt, head, step, fmt, ...)  \
    MAP_LOG_I_IF((MHP_LOG) && mhp_log_enabled &&                \
                 mhp_log_gate(&(cnt), (head), (step)),          \
                 "[[MHP]] " fmt "\n", ##__VA_ARGS__)

void mhp_set_log_enabled(int enabled);
int  mhp_log_get_enabled(void);

/* 节流闸：前 head 次全放行，之后每 step 次放行 1 次；step==0 表示只放前 head 次。
   返回 1 = 这次该打。调用方各传自己的计数器（同一条路径共用一个即可）。 */
int  mhp_log_gate(uint32_t *cnt, uint32_t head, uint32_t step);

// 建筑物颜色定义
#define RESIDENTIAL_COLOR   GFX_RGB(225, 235, 242)

/*--------------------------------------------------------------------
 *                             TYPES
 *--------------------------------------------------------------------*/
// 比例尺枚举
enum {
    SCALE_1_10000KM = 0,    // 1:10000KM
    SCALE_1_5000KM  = 1,    // 1:5000KM
    SCALE_1_2000KM  = 2,    // 1:2000KM
    SCALE_1_1000KM  = 3,    // 1:1000KM
    SCALE_1_500KM   = 4,    // 1:500KM
    SCALE_1_200KM   = 5,    // 1:200KM
    SCALE_1_100KM   = 6,    // 1:100KM
    SCALE_1_50KM    = 7,    // 1:50KM
    SCALE_1_25KM    = 8,    // 1:25KM
    SCALE_1_20KM    = 9,    // 1:20KM
    SCALE_1_10KM    = 10,   // 1:10KM
    SCALE_1_5KM     = 11,   // 1:5KM
    SCALE_1_2KM     = 12,   // 1:2KM
    SCALE_1_1KM     = 13,   // 1:1KM
    SCALE_1_500M    = 14,   // 1:500M
    SCALE_1_200M    = 15,   // 1:200M
    SCALE_1_100M    = 16,   // 1:100M
    SCALE_1_50M     = 17,   // 1:50M
    SCALE_1_20M     = 18,   // 1:20M
};

// 矩形结构体：本库可能被独立编译时不带 SDK 头，
// 但接入 SDK 后 generic/rect.h 会先定义同布局的 struct rect，这里避免重复定义
#ifndef RECT_H
struct rect {
    int left;
    int top;
    int width;
    int height;
};
#endif

// 地图模块结构体
struct mlp_map_module {
    file_t mlp_fh;           // mlp文件句柄
    file_t idx_fh;           // 索引文件句柄
    int mlp_type;         // mlp类型
    struct db_hndl_t *db_hndl;

    // 根据code和缩放等级进行过滤的回调函数
    int (* filter_callback)(struct mlp_map_module *pmodule, int code);
    // 根据code进行颜色设置的回调函数
    int (* color_callback)(struct mlp_map_module *pmodule, int code);

    /*------------------------------------------------------------------
     *  数据格式选择（新旧格式都编译进固件，靠下面这个字段分流；
     *  绘制回调内部自己看，调用方无感。老格式时 scheme == MAP_SCHEME_IDX、
     *  mhp_priv == NULL。）
     *----------------------------------------------------------------*/
    // 数据方案选择：MAP_SCHEME_IDX(0) = 老的 .mlp + .idx；
    //               MAP_SCHEME_MHP(1) = 新的 .mhp。
    int scheme;
    // 该格式的私有运行态（引擎内部类型，外部不要读写），仅 scheme==MHP 时非空
    void *mhp_priv;
};

#define MAP_SCHEME_IDX      0   /**< 老方案：.mlp + .idx R树 */
#define MAP_SCHEME_MHP      1   /**< 新方案：.mhp        */

/*--------------------------------------------------------------------
 *               数据方案接口（新旧格式兼容）
 *
 *  运行时按数据目录内容选择：目录里放了 .mhp 就用新格式，否则回退老的
 *  .mlp/.idx。两套都编译进固件，靠 mlp_map_module_t::scheme 在绘制
 *  回调里分流。
 *
 *  句柄预算：两种格式不共存 —— 每条图层最多开一个句柄。
 *  （MHP 模式下句柄在 mlp_fh 上，idx_fh 恒为无效值。）
 *--------------------------------------------------------------------*/

/** .mhp 打开结果码 */
enum {
    MHP_OPEN_OK      = 0,   /**< 打开成功（scheme 已置为 MAP_SCHEME_MHP） */
    MHP_OPEN_NOFILE  = 1,   /**< 文件不存在/打不开 → 应回退旧方案 */
    MHP_OPEN_BADFILE = 2,   /**< 头部非法或 layer/shape 不符 → 应回退旧方案 */
    MHP_OPEN_NOMEM   = 3    /**< 内存不足 */
};

/**
 * @brief 探测目录里是否有可用的 .mhp 数据
 * @param dir 数据目录（如 "/SD:/MAP/Shenzhen"）
 * @return 1 = 有（走新格式）；0 = 没有（回退旧方案）
 */
int  mhp_probe_dir(const char *dir);

/**
 * @brief 打开某个图层的 .mhp
 * @param m           地图模块（mlp_fh / mhp_priv / scheme 为输出）
 * @param dir         数据目录
 * @param layer_index 图层下标：0=roads 1=landuse 2=water 3=pois
 * @return MHP_OPEN_* 结果码
 */
int  mhp_layer_open(mlp_map_module_t *m, const char *dir, int layer_index);

/**
 * @brief 关闭图层的 .mhp 并释放其占用内存（幂等）
 * @param m 地图模块
 */
void mhp_layer_close(mlp_map_module_t *m);

/**
 * @brief 图层是否已按新格式打开且可用
 * @param m 地图模块
 * @return 1 = 可用；0 = 否（含 scheme 不是 MHP 的情况）
 */
int  mhp_layer_ready(const mlp_map_module_t *m);

/**
 * @brief 取该图层数据集的外接框（单位微度）
 * @param m   地图模块
 * @param box [out] xmin(lon), ymin(lat), xmax(lon), ymax(lat)
 * @return 1 = 有数据；0 = 不可用或数据集为空
 */
int  mhp_layer_extent_ud(const mlp_map_module_t *m, int32_t box[4]);

/**
 * @brief 判断经纬度是否落在该图层的数据集范围内
 *
 * 用来替代旧方案的 location_is_in_mapfile（那个靠 R树 按 1:2KM 窗口探测要素）。
 * .mhp 头部不带 bbox，这里用数据集外接框做粗判：粒度较粗，范围内实际没有
 * 要素时也会判为"在范围内"，代价只是多开几个文件，不会画错。
 *
 * @param m   地图模块
 * @param lon 经度（度）
 * @param lat 纬度（度）
 * @return 1 = 在范围内；0 = 不在
 */
int  mhp_layer_contains(const mlp_map_module_t *m, double lon, double lat);

/**
 * 调试/测试开关：强制只走新格式（跳过旧方案回退）。
 * @param on 1 = 强制只走新格式；0 = 恢复自动
 */
void mhp_set_force_only(int on);

/** 读取当前 force_only 开关值（0 自动 / 1 强制）。 */
int  mhp_get_force_only(void);

/**
 * @brief 绘制回调的分流入口：按视口矩形把该图层落在视口内的要素画出来
 *
 * 由库内四个绘制回调在**句柄判据之前**调用（MHP 模式下 idx_fh 恒为无效值，
 * 老判据永远不成立）。
 *
 * @param m    地图模块（scheme 必须是 MAP_SCHEME_MHP）
 * @param view 视口矩形
 * @return 1 = 本趟有绘制/可继续；0 = 未就绪，调用方按原样返回
 */
int  mhp_draw_module(mlp_map_module_t *m, const tree_rect_t *view);

// 填充多边形函数指针类型
typedef void (*mlp_fill_polygon)(gfx_point_t* points, uint16_t num, bool border);
// 绘制直线函数指针类型
typedef void (*mlp_draw_line)(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color, uint16_t width);

// 地图绘制结构体
typedef struct mlp_map_draw {
    // 填充多边形函数指针
    void (*fill_polygon)(gfx_point_t* points, uint16_t num, bool border);
    // 绘制直线函数指针
    void (*draw_line)(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color, uint16_t width);
} mlp_map_draw_t;

// 获取坐标函数指针类型
typedef bool (*mlp_get_coord_fun_t)(double* lon, double* lat);

// 地图展示模式枚举
typedef uint8_t show_mode_t;
enum {
    ROUTINE_MODE = 0x00,    // 地貌模式
    CONTOUR_MODE = 0x01,    // 等高线模式
    MIX_MODE = 0x02,        // 混合模式
};

// 地图功能模式枚举
typedef uint8_t page_mode_t;
enum {
    POS_MODE = 0x01, // 地图模式
    NAV_MODE = 0x02, // 导航模式
    REC_MODE = 0x04, // 记录模式
    RET_MODE = 0x08, // 返航模式
    VIW_MODE = 0x80, // 预览模式
};

// 地图绘制状态枚举
typedef uint8_t draw_status_t;
enum {
    IDLE_STATUS,
    MAP_STATUS,
    PARSE_STATUS,
    TRK_STATUS,
    FLUSH_STATUS,
    FINISH_STATUS,
};

// 地图等高线信息结构体
typedef struct gps_map_contour_t {
    char contour_size[10];
    int contour_show;
    gfx_point_t contour_coord;
} gps_map_contour_t;

// 地图名称信息结构体
typedef struct gps_map_name_t {
    char building_name[52];
    gfx_point_t     building_coord;
    gfx_point_t     building_area[4];           // 建筑物的范围
    gfx_point_t     building_text_region[2];    // 新增-名称范围
    uint8_t        name_num;                    // 字符的个数
    uint8_t         is_there;


} gps_map_name_t;

/**
 * @struct gps_map_road_name_t
 * @brief 存储地图上道路的相关信息，包括道路名称和坐标
 */
typedef struct gps_map_road_name_t {
    char            road_name[52];  //道路名称
    gfx_point_t     road_coord;     //道路中心坐标
    int distance;                   //距当前点的距离
} gps_map_road_name_t;

/**
 * @struct gps_map_road_name_new_t
 * @brief 存储地图上道路的相关信息，包括道路名称和坐标
 */
typedef struct gps_map_road_name_new_t {
    char            road_name[52];  //道路名称
    gfx_point_t     road_coord;     //道路中心坐标
    gfx_point_t     roads_text_region[2];   // 新增-名称范围
    uint8_t        name_num;        // 字符的个数
} gps_map_road_name_new_t;

// 地图比例尺信息结构体
typedef struct gps_map_ratio_t {
    double ratio;                               // 半径
    lv_color_t *buff;                           // 缓冲区
    uint8_t scale;                              // 比例尺
    uint8_t done;                               // 绘画完成标志
    uint8_t show;                               // 展示标志
    uint8_t index;
    uint8_t cur_point_show;                     // 是否展示过当前点
    uint8_t track_show_nav;                     // 是否展示过导航轨迹
    utl_geo_coord_t m_coord_min_draw;
    utl_geo_coord_t m_coord_draw;
    utl_geo_coord_t m_coord_min_track_arry;     // 画布的最小经纬度
    utl_geo_coord_t m_coord_max_track_arry;     // 画布的最大经纬度
    gps_map_name_t map_building[5];             // 暂时限制显示5个名字
    gps_map_contour_t map_contour[20];          // 暂时限制显示20个等高线
    utl_geo_coord_t contour_draw_coord_min;
    utl_geo_coord_t contour_draw_coord_max;
} gps_map_ratio_t;

// 地图缓冲区最大数量
#define MPS_MAP_BUFF_MAX_NUM 3

// 地图全局信息结构体
typedef struct gps_map_t {
    uint8_t is_updata_done;                     // 一轮绘画是否结束
    lv_color_t *buffer;
    uint8_t draw_index;                         // 当前绘画的哪个画布
    uint8_t draw_scale;                         // 当前绘画的比例尺
    uint8_t is_need_calculate;
    uint8_t show_index;                         // 当前展示的画布
    uint8_t show_scale;                         // 当前展示的比例尺
    uint8_t scale_array_done[6];
    uint8_t mult_res_total;                     // 地图数量
    uint8_t mult_res_active;                    // 打开的哪个地图
    volatile uint8_t zoom;
    volatile uint8_t last_show_index;
    uint8_t map_show_mode;                      // 地图展示模式：地貌模式、等高线模式、混合模式
    int show_contour;
    int contour_file_index;                     // 第几个等高线文件
    int contour_show_flag;                      // 等高线文件打开状态
    struct gps_map_ratio_t map_ratio[MPS_MAP_BUFF_MAX_NUM];
} gps_map_t;

/*--------------------------------------------------------------------
 *                      MEMORY CONSTANTS
 *--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
 *                          MACROS
 *--------------------------------------------------------------------*/
// 每厘米像素数
#define PIXELSPERCM     100

// 大端转小端
#define be32tole32(x)     ((((x) >> 24) & 0xff) | (((x) << 8) & 0xff0000) | \
                           (((x) >> 8) & 0xff00) | (((x) << 24) & 0xff000000))

// 距离转比例
#define DIST2RATIO(x)   ((double)(x) / PIXELSPERCM)

// 颜色回调函数指针类型
typedef int (*color_callback_t)(struct mlp_map_module *pmodule, int code);

/*--------------------------------------------------------------------
 *                        PROCEDURES
 *--------------------------------------------------------------------*/
/*****************************************************************
 *
 *  Function: mlp_draw_map
 *
 *  Description: 绘制地图。
 *
 *  Parameters:
 *      - _dc: 绘图上下文指针。
 *      - rect: 地图绘制区域矩形。
 *      - pos: 地理点位置。
 *      - coord: 地理坐标。
 *      - scale: 地图比例尺。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_draw_map(void *_dc, struct rect rect, utl_geo_point_t pos, utl_geo_coord_t coord, int scale);

/*****************************************************************
 *
 *  Function: mlp_map_init
 *
 *  Description: 初始化地图，设置各种元素的颜色回调函数和授权码。
 *
 *  Parameters:
 *      - road_callback: 道路颜色回调函数。
 *      - landuse_callback: 土地使用颜色回调函数。
 *      - water_callback: 水域颜色回调函数。
 *      - contour_callback: 等高线颜色回调函数。
 *      - code: 授权码。
 *
 *  Return:
 *      - int: 初始化结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int mlp_map_init(color_callback_t road_callback, color_callback_t landuse_callback, color_callback_t water_callback, color_callback_t contour_callback, uint8_t * code);

/*****************************************************************
 *
 *  Function: mlp_map_uninit
 *
 *  Description: 释放地图资源。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_map_uninit(void);

/*****************************************************************
 *
 *  Function: mlp_read_shx
 *
 *  Description: 读取SHX文件。
 *
 *  Parameters:
 *      - pmodule: 地图模块指针。
 *      - precord: 记录指针。
 *      - code: 代码。
 *      - record_len: 记录长度。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_read_shx(struct mlp_map_module* pmodule, uint32_t* precord, uint32_t code, uint32_t record_len);

/*****************************************************************
 *
 *  Function: mlp_move_rect
 *
 *  Description: 根据X轴和Y轴的位移，计算偏移后的地理坐标。
 *  Parameters:
 *      - delta_x: x轴向的位移，如按下屏幕时的x，离开屏幕时的x，两者差值。
 *      - delta_y: y轴向的位移，如按下屏幕时的y，离开屏幕时的y，两者差值。
 *      - coord: 地图中心点坐标。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_move_rect(int delta_x, int delta_y, utl_geo_coord_t* coord);

/*****************************************************************
 *
 *  Function: mlp_draw_track
 *
 *  Description: 绘制轨迹。
 *
 *  Parameters:
 *      - coord_callback: 获取坐标的回调函数。
 *      - color: 轨迹颜色。
 *      - width: 轨迹线宽。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_draw_track(mlp_get_coord_fun_t coord_callback, int color, uint16_t width);

/*****************************************************************
 *
 *  Function: set_mlp_int_flag
 *
 *  Description: 设置地图引擎加载中断标志。
 *
 *  Parameters:
 *      - flag: 标志值，1表示中断，0表示不中断。
 *
 *  Return: None
 *
 *****************************************************************/
void set_mlp_int_flag(uint8_t flag);

/*****************************************************************
 *
 *  Function: get_mlp_int_flag
 *
 *  Description: 获取地图引擎加载中断标志。
 *
 *  Parameters: None
 *
 *  Return:
 *      - uint8_t: 中断标志值。
 *
 *****************************************************************/
uint8_t get_mlp_int_flag(void);

/*****************************************************************
 *
 *  Function: set_landuse_filter_flag
 *
 *  Description: 设置土地使用过滤标志。
 *
 *  Parameters:
 *      - flag: 标志值，1表示过滤，0表示不过滤。
 *
 *  Return: None
 *
 *****************************************************************/
void set_landuse_filter_flag(uint8_t flag);

/*****************************************************************
 *
 *  Function: get_landuse_filter_flag
 *
 *  Description: 获取土地使用过滤标志。
 *
 *  Parameters: None
 *
 *  Return:
 *      - uint8_t: 过滤标志值。
 *
 *****************************************************************/
uint8_t get_landuse_filter_flag(void);

/*****************************************************************
 *
 *  Function: mlp_map_open_file
 *
 *  Description: 打开地图文件。
 *
 *  Parameters:
 *      - roads_mlp_path: roads.mlp文件路径。
 *      - roads_idx_path: roads.idx文件路径。
 *      - landuse_mlp_path: landuse.mlp文件路径。
 *      - landuse_idx_path: landuse.idx文件路径。
 *      - water_mlp_path: water.mlp文件路径。
 *      - water_idx_path: water.idx文件路径。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_map_open_file(char *roads_mlp_path, const char *roads_idx_path, const char *landuse_mlp_path, const char *landuse_idx_path, const char *water_mlp_path, const char *water_idx_path);

/*****************************************************************
 *
 *  Function: road_color_callback
 *
 *  Description: 道路颜色回调函数。
 *
 *  Parameters:
 *      - pmodule: 地图模块指针。
 *      - code: 代码。
 *
 *  Return:
 *      - int: 颜色值。
 *
 *****************************************************************/
int road_color_callback(struct mlp_map_module* pmodule, int code);

/*****************************************************************
 *
 *  Function: water_color_callback
 *
 *  Description: 水域颜色回调函数。
 *
 *  Parameters:
 *      - pmodule: 地图模块指针。
 *      - code: 代码。
 *
 *  Return:
 *      - int: 颜色值。
 *
 *****************************************************************/
int water_color_callback(struct mlp_map_module* pmodule, int code);

/*****************************************************************
 *
 *  Function: landuse_color_callback
 *
 *  Description: 土地使用颜色回调函数。
 *
 *  Parameters:
 *      - pmodule: 地图模块指针。
 *      - code: 代码。
 *
 *  Return:
 *      - int: 颜色值。
 *
 *****************************************************************/
int landuse_color_callback(struct mlp_map_module* pmodule, int code);

/*****************************************************************
 *
 *  Function: map_coord_get_pos
 *
 *  Description: 根据经纬度，获取该点在屏幕上的坐标。
 *
 *  Parameters:
 *      - coord: 经纬度。
 *      - pos: 坐标位置。
 *
 *  Return: None
 *
 *****************************************************************/
void map_coord_get_pos(utl_geo_coord_t coord, gfx_point_t *pos);

/*****************************************************************
 *
 *  Function: mlp_calc_scale
 *
 *  Description: 根据经纬度计算出比例尺及中心。
 *
 *  Parameters:
 *      - min_lon: 最小的经度。
 *      - min_lat: 最小的纬度。
 *      - max_lon: 最大的经度。
 *      - max_lat: 最大的纬度。
 *      - resolution: 屏幕分辨率，如果长宽不一致，输入较小的值；如果长宽一致，输入长或宽。
 *
 *  Return:
 *      - int: 计算得到的比例尺。
 *
 *****************************************************************/
int mlp_calc_scale(double min_lon, double min_lat, double max_lon, double max_lat, uint16_t resolution);

/*****************************************************************
 *
 *  Function: control_draw_contour
 *
 *  Description: 根据当前等高线文件的打开状态，控制剩下的等高线打开与回调。
 *
 *  Parameters:
 *      - open_status: 文件打开状态。
 *      - index: 当前绘制的画布。
 *      - coord: 当前绘制的范围。
 *
 *  Return: None
 *
 *****************************************************************/
void control_draw_contour(int open_status, int index, tree_rect_t coord);

/*****************************************************************
 *
 *  Function: contour_contain_func
 *
 *  Description: 判断当前画布的等高线绘画状态。
 *
 *  Parameters:
 *      - coord1_max: 画布的最大经纬度。
 *      - coord1_min: 画布的最小经纬度。
 *      - coord2_max: 等高线的最大经纬度。
 *      - coord2_min: 等高线的最小经纬度。
 *
 *  Return:
 *      - int: 绘画状态码，0-绘制正常；1-画布在右上角；2-画布在左上角；3-画布在右下角；4-画布在左下角；
 *             5-画布压右边；6-画布压左边；7-画布压上边；8-画布压下边；9-画布不属于这个经纬度。
 *
 *****************************************************************/
int contour_contain_func(utl_geo_coord_t coord1_max, utl_geo_coord_t coord1_min, utl_geo_coord_t coord2_max, utl_geo_coord_t coord2_min);

/*****************************************************************
 *
 *  Function: loads_callback
 *
 *  Description: 路网回调函数。
 *
 *  Parameters:
 *      - R: 矩形区域指针。
 *
 *  Return:
 *      - int: 回调结果。
 *
 *****************************************************************/
int loads_callback(tree_rect_t* R);

/*****************************************************************
 *
 *  Function: landuse_callback
 *
 *  Description: 土地使用回调函数。
 *
 *  Parameters:
 *      - R: 矩形区域指针。
 *
 *  Return:
 *      - int: 回调结果。
 *
 *****************************************************************/
int landuse_callback(tree_rect_t* R);

/*****************************************************************
 *
 *  Function: water_callback
 *
 *  Description: 水域回调函数。
 *
 *  Parameters:
 *      - R: 矩形区域指针。
 *
 *  Return:
 *      - int: 回调结果。
 *
 *****************************************************************/
int water_callback(tree_rect_t* R);

/*****************************************************************
 *
 *  Function: contour_callback
 *
 *  Description: 等高线回调函数。
 *
 *  Parameters:
 *      - R: 矩形区域指针。
 *
 *  Return:
 *      - int: 回调结果。
 *
 *****************************************************************/
int contour_callback(tree_rect_t* R);

/*****************************************************************
 *
 *  Function: poi_callback
 *
 *  Description: POI兴趣带你回调函数。
 *
 *  Parameters:
 *      - R: 矩形区域指针。
 *
 *  Return:
 *      - int: 回调结果。
 *
 *****************************************************************/
int poi_callback(tree_rect_t* R);

/*****************************************************************
 *
 *  Function: contour_color_callback
 *
 *  Description: 等高线颜色回调函数。
 *
 *  Parameters:
 *      - pmodule: 地图模块指针。
 *      - code: 代码。
 *
 *  Return:
 *      - int: 颜色值。
 *
 *****************************************************************/
int contour_color_callback(struct mlp_map_module* pmodule, int code);

/*****************************************************************
 *
 *  Function: mlp_ratio_cal
 *
 *  Description: 计算比例尺。
 *
 *  Parameters:
 *      - coord_cur: 当前地理坐标。
 *      - scale: 比例尺。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_ratio_cal(utl_geo_coord_t coord_cur, int scale);

/*****************************************************************
 *
 *  Function: set_water_color
 *
 *  Description: 设置水域的线宽和颜色。
 *
 *  Parameters:
 *      - line_size: 线宽。
 *      - color: 颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void set_water_color(int line_size, int color);

/*****************************************************************
 *
 *  Function: set_motorway_roads_color
 *
 *  Description: 设置高速路的线宽和颜色。
 *
 *  Parameters:
 *      - line_size: 线宽。
 *      - color: 颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void set_motorway_roads_color(int line_size, int color);

/*****************************************************************
 *
 *  Function: set_trunk_roads_color
 *
 *  Description: 设置主干道的线宽和颜色。
 *
 *  Parameters:
 *      - line_size: 线宽。
 *      - color: 颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void set_trunk_roads_color(int line_size, int color);

/*****************************************************************
 *
 *  Function: set_primary_roads_color
 *
 *  Description: 设置干道的线宽和颜色。
 *
 *  Parameters:
 *      - line_size: 线宽。
 *      - color: 颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void set_primary_roads_color(int line_size, int color);

/*****************************************************************
 *
 *  Function: set_other_roads_color
 *
 *  Description: 设置其他道路的线宽和颜色。
 *
 *  Parameters:
 *      - line_size: 线宽。
 *      - color: 颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void set_other_roads_color(int line_size, int color);

/*****************************************************************
 *
 *  Function: set_commercial_landuse_color
 *
 *  Description: 设置商业土地的线宽和颜色。
 *
 *  Parameters:
 *      - line_size: 线宽。
 *      - color: 颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void set_commercial_landuse_color(int line_size, int color);

/*****************************************************************
 *
 *  Function: set_heath_landuse_color
 *
 *  Description: 设置荒地的线宽和颜色。
 *
 *  Parameters:
 *      - line_size: 线宽。
 *      - color: 颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void set_heath_landuse_color(int line_size, int color);

/*****************************************************************
 *
 *  Function: set_park_landuse_color
 *
 *  Description: 设置公园/林地的线宽和颜色。
 *
 *  Parameters:
 *      - line_size: 线宽。
 *      - color: 颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void set_park_landuse_color(int line_size, int color);

/*****************************************************************
 *
 *  Function: set_other_landuse_color
 *
 *  Description: 设置其他区域的线宽和颜色。
 *
 *  Parameters:
 *      - line_size: 线宽。
 *      - color: 颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void set_other_landuse_color(int line_size, int color);

/*****************************************************************
 *
 *  Function: location_is_in_mapfile
 *
 *  Description: 判断坐标点是否在文件中。
 *
 *  Parameters:
 *      - rect: 打开的多文件路径对应的矩形区域。
 *      - coord_cur: 坐标点。
 *
 *  Return:
 *      - int: 0表示成功，-1表示失败。
 *
 *****************************************************************/
int location_is_in_mapfile(struct rect rect, utl_geo_coord_t coord_cur);

/*****************************************************************
 *
 *  Function: search_map_dir
 *
 *  Description: 遍历 MAP 文件夹。
 *
 *  Parameters:
 *      - path: 要打开的多文件路径。
 *
 *  Return:
 *      - int: 0 表示成功， -1 表示失败。
 *
 *****************************************************************/
int search_map_dir(char* path);

/*****************************************************************
 *
 *  Function: gps_map_mult_res_check_open
 *
 *  Description: 按序打开地图文件。
 *
 *  Parameters:
 *      - index: 文件索引。
 *      - coord: 坐标点。
 *
 *  Return:
 *      - int: 0 表示成功， -1 表示失败。
 *
 *****************************************************************/
int gps_map_mult_res_check_open(int index, utl_geo_coord_t coord);

/*****************************************************************
 *
 *  Function: mult_open_status
 *
 *  Description: 打开地图资源。
 *
 *  Parameters:
 *      - coord: 坐标点。
 *
 *  Return:
 *      - int: 0 表示成功， -1 表示没有地图文件， -2 表示没有正确的地图文件。
 *
 *****************************************************************/
int mult_open_status(utl_geo_coord_t coord);

/*****************************************************************
 *
 *  Function: mlp_map_open_multi_file
 *
 *  Description: 打开多文件地图资源（在地图初始化的时候，调用这个接口就行，
 *               上面的 4 个接口都在这个接口被调用）。
 *
 *  Parameters:
 *      - file_name: 要打开的文件路径。
 *      - coord: 坐标点。
 *
 *  Return:
 *      - int: 0 表示成功， -1 表示没有地图文件， -2 表示没有正确的地图文件。
 *
 *****************************************************************/
int mlp_map_open_multi_file(char* file_name, utl_geo_coord_t coord);

#if defined(CONFIG_YZL_LICENSE_BF0_ENABLE)
/*****************************************************************
 *
 *  Function: Map_reply_id_addr
 *
 *  Description: PC 授权工具点击【授权】后，腕表端返回其 MAC 地址。
 *
 *  Parameters:
 *      - recv: 从 PC 串口发来的数据。
 *      - p: 回调串口发送函数，按字节发送。
 *
 *  Return:
 *      - unsigned char: 返回校验状态，true（1）表示成功，false（0）表示失败。
 *
 *****************************************************************/
unsigned char Map_reply_id_addr(unsigned char* recv, void(*p)(void *, uint16_t));

/*****************************************************************
 *
 *  Function: Map_check_lisenceId_status
 *
 *  Description: 查看当前 LisenceId 是否有效。
 *
 *  Parameters:
 *      - code: 64 个字节的 code，如果验证正确才可使用该算法。
 *      - p: 回调串口发送函数，按字节发送。
 *
 *  Return:
 *      - unsigned char: 返回校验状态，true（1）表示成功，false（0）表示失败。
 *
 *****************************************************************/
unsigned char Map_check_lisenceId_status(uint8_t * code, void(*p)(void *, uint16_t));
#endif /* CONFIG_YZL_LICENSE_BF0_ENABLE */

/*****************************************************************
 *
 *  Function: MAP_CRC
 *
 *  Description: 进行 CRC 校验。
 *
 *  Parameters:
 *      - data: 要进行校验的数据。
 *
 *  Return:
 *      - unsigned char: 校验结果。
 *
 *****************************************************************/
unsigned char MAP_CRC(unsigned char* data);

/*****************************************************************
 *
 *  Function: map_close_files
 *
 *  Description: 关闭地图资源文件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void map_close_files();

/*****************************************************************
 *
 *  Function: map_reopen_files
 *
 *  Description: 重新打开地图资源文件。
 *
 *  Parameters:
 *      - file_name: 地图文件路径。
 *      - coord: 当前经纬度。
 *
 *  Return:
 *      - int: 返回校验状态，true（1）表示成功，false（0）表示失败。
 *
 *****************************************************************/
int map_reopen_files(char* file_name, utl_geo_coord_t coord);

/*****************************************************************
 *
 *  Function: set_map_wdth_hght
 *
 *  Description: 设置地图分辨率。
 *
 *  Parameters:
 *      - wdth: 宽。
 *      - hght: 高。
 *
 *  Return: None
 *
 *****************************************************************/
void set_map_wdth_hght(int wdth, int hght);

/*****************************************************************
 *
 *  Function: get_map_run_status
 *
 *  Description: 获取地图运行状态。
 *
 *  Parameters: None
 *
 *  Return:
 *      - uint8_t: 地图运行状态。
 *
 *****************************************************************/
uint8_t get_map_run_status(void);

/*****************************************************************
 *
 *  Function: // set_map_run_status
 *
 *  Description: 设置地图运行状态。
 *
 *  Parameters:
 *      - status: 要设置的地图运行状态。
 *
 *  Return: None
 *
 *****************************************************************/
// void set_map_run_status(uint8_t status);

/*****************************************************************
 *
 *  Function: // set_mlp_search_file_flag
 *
 *  Description: 设置地图是否要搜索地图文件。
 *
 *  Parameters:
 *      - flag: 0 - 不搜索 1 - 搜索
 *
 *  Return: None
 *
 *****************************************************************/
//void set_mlp_search_file_flag(uint8_t flag);


/*****************************************************************
 *
 *  Function: location_is_in_mapfile_repeat
 *
 *  Description: 再次判断坐标点是否在文件中。
 *
 *  Parameters:
 *      - rect: 打开的多文件路径对应的矩形区域。
 *      - coord_cur: 坐标点。
 *
 *  Return:
 *      - int: 1表示在，0表示不在。
 *
 *****************************************************************/
int location_is_in_mapfile_repeat(struct rect rect, utl_geo_coord_t coord_cur);


/*****************************************************************
 *
 *  Function: location_is_in_mapfile_repeat_by_water
 *
 *  Description: 再次判断坐标点是否在文件中。
 *
 *  Parameters:
 *      - rect: 打开的多文件路径对应的矩形区域。
 *      - coord_cur: 坐标点。
 *
 *  Return:
 *      - int: 1表示在，0表示不在。
 *
 *****************************************************************/
int location_is_in_mapfile_repeat_by_water(struct rect rect, utl_geo_coord_t coord_cur);

/*
 * 判断新坐标与已有名称框是否冲突（实现见 gfx_port.c）。
 * 返回 1 表示可放置，0 表示与已有名称框重叠。
 */
int check_new_coordinate(gps_map_name_t arr[], int arr_size, gfx_point_t new_coord);


// POI兴趣点停止获取
void set_poi_get_flag(bool flag);

/**
 * @brief 获取版本号字符串
 */
char *get_version_str(void);

/**
 * @brief  判断当前点是否在打开的landuse.mlp文件的范围中 返回true - 在 返回false - 不在
 * @parm   参数：landuse.mlp句柄 , 要判断的经纬度
 */
bool judge_mlp_map_range(file_t file_handle, utl_geo_coord_t cur_coord);


void map_pos_get_coord(gfx_point_t pos, utl_geo_coord_t *coord);


#endif /* __MLPFILE_H__ */