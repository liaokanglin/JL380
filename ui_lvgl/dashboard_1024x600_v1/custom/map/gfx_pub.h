/**
 * @file gfx_pub.h
 * @brief gfx public functions
 *
 * @author
 * @copyright 2022
 */

#ifndef __GFX_PUB_H__
#define __GFX_PUB_H__

#ifdef __cplusplus
extern "C" {
#endif

/*--------------------------------------------------------------------
 *                            INCLUDES
 *--------------------------------------------------------------------*/
#include <stdint.h>
#include <stdbool.h>
#include "src/misc/lv_color.h"
#include "utl_geo.h"
#include <stdlib.h>
#include <string.h>
#include "mlp_tree.h"

//#include "mlpfile.h"

/*--------------------------------------------------------------------
 *  库内调试打印（编译期总闸，与 mlpfile.h 里的同名宏是同一个开关）
 *
 *  0（默认）= 整条语句连同格式串一起消失。格式串里不带文件名/函数名/
 *  行号：出货库里不该出现库源码的文件名。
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

/*--------------------------------------------------------------------
 *                      LITERAL CONSTANTS
 *--------------------------------------------------------------------*/
// 颜色模式定义
#define COLOR_RGB565 0
#define COLOR_RGB888 1
#define COLOR_RGB332 2

// 地图显示深度配置
#define CONFIG_MAP_SHOW_DEPTH COLOR_RGB565

/* 颜色层级（gfx_need_draw）的级别：按**道路等级（类别）**给，与颜色值无关
 * （不按颜色深浅/数值大小排）。级别由 map_task.c 按类别设色的那一行登记
 * （"颜色层级在这里"），gfx_port.c 里一个色值常量都没有。
 * 一个 setter 一级，四是四、五五是五，不再合并：
 *   4 GFX_LAYER_ROAD_MOTOR  高速路 motorway
 *   3 GFX_LAYER_ROAD_MAIN   主干道 trunk
 *   2 GFX_LAYER_ROAD_SUB    次干道 primary      ← 与主干道不同级
 *   1 GFX_LAYER_ROAD_OTHER  普通道路 other
 *   0 （没登记过）非道路区域：背景/水域/landuse/建筑物/等高线
 * 另有叠加层，排在所有道路之上：
 *   5 GFX_LAYER_ROUTE 导航线/轨迹线（gfx_draw_line 画的路线、走过/走错的轨迹）
 * 规则是"新颜色层级 >= 旧颜色层级才允许写"：于是次干道切不断主干道、主干道切不断
 * 高速路、非道路区域谁也盖不掉；反过来高等级能盖低等级。
 * 导航线在最上层是为了不改变它现在的可见性：它本来就是画在地图要素之后的叠加层，
 * 按层级判的话必须比道路高，否则穿过路口处会被道路切断（红线/轨迹被路面切段的
 * 那个老问题）。 */
#define GFX_LAYER_NONE       0
#define GFX_LAYER_ROAD_OTHER 1
#define GFX_LAYER_ROAD_SUB   2
#define GFX_LAYER_ROAD_MAIN  3
#define GFX_LAYER_ROAD_MOTOR 4
#define GFX_LAYER_ROUTE      5

// 外部声明的地图宽度和高度
extern int gfx_hght;
extern int gfx_wdth;

#define MAP_BUILDING_COUNT (10)

/* ---- 画布尺寸与名称池容量 ----
 * 画布尺寸随单/双缓冲变化（定义在这里而不是 ui_action_home.c，因为名称池容量
 * 要按画布面积算，而它是数组维度、必须对所有 .c 都是同一个编译期常量）。
 *
 * 名称池按画布面积线性放大，锚点是"画布 = 屏幕 1024x600 时容纳 50 个名字"，
 * 即每个名字预留 12288 px² 画布面积；不足 10 个的按 10 个算。
 *   双缓冲 1024x1000 -> 1024*1000/12288 = 83
 *   单缓冲 1400x1200 -> 1400*1200/12288 = 136
 * 不能用运行时的 gfx_wdth/gfx_hght：这些宏是数组维度（gfx_port.c 的三份画布
 * 缓存、ui_action_home.c 的显示池），必须编译期定死。 */
#ifndef MAP_PRELOAD_FRAME_DOUBLE
#define MAP_PRELOAD_FRAME_DOUBLE  1
#endif
#define MAP_SCREEN_WIDTH           (1024)
#define MAP_SCREEN_HEIGHT          (600)
#if MAP_PRELOAD_FRAME_DOUBLE
#define MAP_CANVAS_WIDTH        (1024)
#define MAP_CANVAS_HEIGHT       (1000)
#else
/* 单缓冲：1400×1200。旋转时画布要盖住屏幕，要求"枢轴到每条边的距离"
 * 大于等于"屏幕四角扫过的半径"：
 *   屏幕半对角 R = sqrt(512² + 300²) = 594（这个要求与转角无关，30° 附近最大）
 *   车辆漂移还要再加上余量：横向重烘阈值 MAP_PRELOAD_MARGIN_X=100、
 *   纵向 MAP_PRELOAD_MARGIN_Y=120
 *   => 半宽 700 >= 594+100 = 694  ✓
 *      半高 720 >= 594+120 = 714  ✓
 * 原来的 1400×1200 半高只有 600，纵向余量 6px —— 车辆稍微偏离画布中心、
 * 画布一转就会在上下各露一个三角形（顺着转向换边），这就是那个现象。
 * 高度改成 1440 后纵向余量 126px，覆盖有余量。别改小。 */
/* 单缓冲只有一张帧，双缓冲的总额（4MB）全给它：1448×1448 ≈ 4.19MB，
 * 与双缓冲（1024×1000×2）用掉的内存同级。
 * 正方形的好处：旋转时两个方向的余量一样（半边长 724，减去屏幕半对角 594
 * 还有 130px），车辆偏离画布中心 100 多像素也不会在旋转时露角。 */
#define MAP_CANVAS_WIDTH        (1400)
#define MAP_CANVAS_HEIGHT       (1448)
#endif

/* 锚点：画布等于屏幕(1024x600)时容纳 50 个名字，于是每个名字摊到
 * 1024*600/50 = 12288 px² 画布面积；画布多大就按面积折算多少。
 *   双缓冲 1024x1000 -> 1024000/12288 = 83
 *   单缓冲 1400x1200 -> 1680000/12288 = 136 */
#define MAP_BUILDING_NAMES_AT_SCREEN  (50)
#define MAP_BUILDING_AREA_PER_NAME \
    ((MAP_SCREEN_WIDTH * MAP_SCREEN_HEIGHT) / MAP_BUILDING_NAMES_AT_SCREEN)
#define MAP_BUILDING_COUNT_RAW \
    ((MAP_CANVAS_WIDTH * MAP_CANVAS_HEIGHT) / MAP_BUILDING_AREA_PER_NAME)
#define MAP_BUILDING_COUNT_NEW \
    ((MAP_BUILDING_COUNT_RAW) < 10 ? 10 : (MAP_BUILDING_COUNT_RAW))

/* ---- 建筑/POI 名称的文字块度量 ----
 * SourceH_16 实测：全角 adv_w = 256（LVGL 1/16 px）= 16px，line_height = 19px。
 * 绘制侧（每行字数、折行、截断）与筛选侧（防重叠阈值）共用这一组宏：
 * 改字库/字号只改这 4 个数，两边会一起变；只改一边会出现"筛选没拦住、画出来
 * 压上了"或"筛得太狠、名字少一半"。
 *   CHAR_W/LINE_H ：单个全角字的宽 / 行高
 *   CHARS/LINES   ：一行最多几个字 / 最多几行（超出部分被裁剪）
 *   BOX_W/BOX_H   ：最大文字块尺寸 = 防重叠的中心距阈值 */
#define NAME_FILTER_CHARS       (6)
#define NAME_FILTER_LINES       (2)
#define NAME_FILTER_CHAR_W      (16)
#define NAME_FILTER_LINE_H      (19)
#define NAME_FILTER_BOX_W       (NAME_FILTER_CHARS * NAME_FILTER_CHAR_W)   /* 96 */
#define NAME_FILTER_BOX_H       (NAME_FILTER_LINES * NAME_FILTER_LINE_H)   /* 38 */

#define NAME_SHOW_WDTH          (110) // 名称显示的宽度
#define NAME_SHOW_HGHT          (40)  // 名称显示的高度

#define STR_FONT_SIZE    (20)

// 每个像素占用的字节数
#define GFX_BYTES_PIXELS    sizeof(gfx_color_t)

/*--------------------------------------------------------------------
 *                             TYPES
 *--------------------------------------------------------------------*/
// 图形点结构体
typedef struct {
    int32_t x;
    int32_t y;
} gfx_point_t;

// 根据配置选择颜色类型和 RGB 宏定义
#if (CONFIG_MAP_SHOW_DEPTH == COLOR_RGB565)
typedef uint16_t gfx_color_t;
#define GFX_RGB(r,g,b)     (((((uint8_t)r)>>3)<<11)|((((uint8_t)g)>>2)<<5)|(((uint8_t)b)>>3))
#elif (CONFIG_MAP_SHOW_DEPTH == COLOR_RGB888)
#define CONFIG_LV_COLOR_DEPTH_32 1
typedef uint32_t gfx_color_t;
#define GFX_RGB(r,g,b)     (((uint32_t)(r)<<16)|((uint32_t)(g)<<8)|(uint32_t)(b))
#elif (CONFIG_MAP_SHOW_DEPTH == COLOR_RGB332)
typedef uint8_t gfx_color_t;
#define GFX_RGB(r, g, b)   (uint8_t)(((uint8_t)(r) << 5) | ((uint8_t)(g) << 2) | (uint8_t)(b))
#endif

/* 地图底色：整帧 clear、拼接露出带刷底、拖动补绘、转弯垫层都用它。
 * 其余地貌/道路配色在 map_task.c 的 set_map_line_size_color() 那一块（调色板的
 * 权威），这里只放这个跨文件要用的底色 —— 值照 AC8117 map_demo_map.c。 */
#define MAP_BACKGROUND_COLOR   GFX_RGB(240, 243, 246)

/* 道路颜色层级覆盖总开关（所有 .c 共用这一份，别在各文件里再定义）：
 *   0 = 完全关闭：gfx_color_layer_get() 恒返回 0，库内 draw_hline/gfx_draw_line
 *       不做逐像素层级判定，道路按绘制先后互相覆盖；
 *   1 = 打开：只有道路回调期间由 MAP_ROAD_LAYER_BEGIN/END 临时开启。
 * 当前按现场要求置 0。 */
/* 道路绘制统计打印（诊断用）：
 *   0 = 关闭（默认，出货）；1 = 每层道路回调打一行 [MAP_ROAD]。
 * 打开后同时启用计数器和 dm 采样计时（每段两次 sys_timer_get_ms），
 * 有少量开销，只在分析耗时的时候开。 */
/* 帧缓冲渲染别名：
 *   0 = malloc_psram() 返回的 cache 别名(0x14…)（默认）；
 *   1 = 同一块物理内存的 nocache 别名(0x34…)：大块顺序写（clear/填充）不再
 *       触发 write-allocate 的 RFO 回读，纯突发；代价是 AA/文字这类小随机
 *       读改写失去 cache。两者切换不拷贝，只换指针。 */
/* AET 总开关（gfx_port.c 的扫描线填充使用）：
 *   1 = 顶点数 [3, GFX_FILL_AET_MAX] 的多边形走活动边表（landuse 受益）；
 *   0 = 全部走逐行全顶点循环。
 * 放在公共头里，版本标记 [MAP_BUILD] 也会打印当前值。 */
#ifndef GFX_FILL_AET_ENABLE
#define GFX_FILL_AET_ENABLE 1
#endif

#ifndef MAP_FRAME_USE_NOCACHE_ALIAS
#define MAP_FRAME_USE_NOCACHE_ALIAS 0
#endif

#ifndef MAP_ROAD_STATS_LOG
#define MAP_ROAD_STATS_LOG 1
#endif

#ifndef MAP_COLOR_LAYER_ENABLE
#define MAP_COLOR_LAYER_ENABLE 0
#endif

/*--------------------------------------------------------------------
 *                      MEMORY CONSTANTS
 *--------------------------------------------------------------------*/
// 绘制缓冲区指针
extern lv_color_t *map_buf;

/*--------------------------------------------------------------------
 *                          MACROS
 *--------------------------------------------------------------------*/
/**
 * @brief 给缓冲区的(x,y)坐标画点（画线就是一次性画多个点）
 * @param buf 哪个缓冲区
 * @param x 要画点的x坐标
 * @param y 要画点的y坐标
 *
 * ⚠ map_buf 声明为 lv_color_t*，但 LVGL v9 的 lv_color_t 是 3 字节结构体
 *   ({blue,green,red})，所以 &map_buf[i] 的字节偏移是 3*i —— 而画布是 RGB565，
 *   每像素只有 2 字节。必须先转成 gfx_color_t* 再算下标，否则下标错 1.5 倍并
 *   越界 835KB，奇数下标还会因半字写奇数地址触发 misalign_err。
 */
#define GFX_PIXEL(x, y) (*((gfx_color_t*)map_buf + ((int32_t)(y) * gfx_wdth + (x))))

// 地图模块类型定义
typedef struct mlp_map_module mlp_map_module_t;

/*--------------------------------------------------------------------
 *                        PROCEDURES
 *--------------------------------------------------------------------*/
#include "gfx_utils.h"

/*****************************************************************
 *
 *  Function: gfx_init
 *
 *  Description: 初始化图形系统。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_init(void);

/* 配置完整地图帧的 CPU 坐标变换。source_width/source_height 表示地图 SDK
 * 的正北查询坐标空间，最终像素始终写入当前 gfx 绘图缓冲。 */
void gfx_map_frame_transform_set(bool enable, int16_t angle_tenths,
                                 int32_t source_width, int32_t source_height);
/* 将一个地图 SDK 坐标变换到最终画布坐标。 */
void gfx_map_frame_transform_point(gfx_point_t *point);
/* 批量版坐标变换，供面要素使用。 */
void gfx_map_frame_transform_points(gfx_point_t *points, uint16_t num);

/*****************************************************************
 *
 *  Function: gfx_color_set
 *
 *  Description: 设置画笔颜色。
 *
 *  Parameters:
 *      - color: 画笔颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_color_set(gfx_color_t color);

/*****************************************************************
 *
 *  Function: gfx_border_color_set
 *
 *  Description: 设置边框颜色。
 *
 *  Parameters:
 *      - color: 边框颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_border_color_set(gfx_color_t color);

/*****************************************************************
 *
 *  Function: gfx_color_get
 *
 *  Description: 获取画笔颜色。
 *
 *  Parameters: None
 *
 *  Return:
 *      - gfx_color_t: 画笔颜色。
 *
 *****************************************************************/
gfx_color_t gfx_color_get(void);

/*****************************************************************
 *
 *  Function: gfx_clear
 *
 *  Description: 清除缓冲区颜色(即给整个缓冲区填充color颜色)。
 *
 *  Parameters:
 *      - color: 填充颜色。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_clear(gfx_color_t color);

/*****************************************************************
 *
 *  Function: gfx_draw_rect
 *
 *  Description: 绘制矩形。
 *
 *  Parameters:
 *      - start_pos: 起始坐标。
 *      - end_pos: 结束坐标。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_draw_rect(gfx_point_t start_pos, gfx_point_t end_pos);

/*****************************************************************
 *
 *  Function: gfx_fill_rect
 *
 *  Description: 填充矩形。
 *
 *  Parameters:
 *      - x0: 起始点 x 坐标。
 *      - y0: 起始点 y 坐标。
 *      - x1: 结束点 x 坐标。
 *      - y1: 结束点 y 坐标。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_fill_rect(int32_t x0, int32_t y0, int32_t x1, int32_t y1);

/*****************************************************************
 *
 *  Function: gfx_draw_line
 *
 *  Description: 绘制线段。
 *
 *  Parameters:
 *      - x0: 起始点 x 坐标。
 *      - y0: 起始点 y 坐标。
 *      - x1: 结束点 x 坐标。
 *      - y1: 结束点 y 坐标。
 *      - color: 线段颜色。
 *      - width: 线段宽度。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color, uint16_t width);

/*****************************************************************
 *
 *  Function: gfx_draw_circle
 *
 *  Description: 画圆算法。
 *
 *  Parameters:
 *      - x: 圆心 x 坐标。
 *      - y: 圆心 y 坐标。
 *      - r: 半径。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_draw_circle(int32_t x, int32_t y, uint16_t r);

/*****************************************************************
 *
 *  Function: gfx_fill_circle
 *
 *  Description: 画圆算法并填充。
 *
 *  Parameters:
 *      - x: 圆心 x 坐标。
 *      - y: 圆心 y 坐标。
 *      - r: 半径。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_fill_circle(int32_t x, int32_t y, uint16_t r);

/*****************************************************************
 *
 *  Function: gfx_fill_polygon
 *
 *  Description: 多边形填充。
 *
 *  Parameters:
 *      - points: 点坐标数组。
 *      - num: 点数量。
 *      - border: 是否画边线。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_fill_polygon(gfx_point_t* points, uint16_t num, bool border);

/* 地块面（landuse/water）专用填充：同 gfx_fill_polygon，但扫描行左右各外扩
 * grow 像素，用来补平相邻地块之间的 1px 接缝。道路条不走这里。
 *
 * 库里给的是**弱符号**默认实现：忽略 grow，直接转调 gfx_fill_polygon ——
 * 不实现也能连、能画，画面与不开该特性时逐像素一致。想要"补 1px 接缝"的
 * 效果，在移植层定义同名**强**符号把它顶掉。
 *
 * 库内只给 landuse 层传 GFX_FILL_POLYGON_GROW(=1)，道路/水域/POI 传 0。
 * 用 -DGFX_FILL_POLYGON_GROW=0 可以让新格式这条路干脆不调它。 */
#ifndef GFX_FILL_POLYGON_GROW
#define GFX_FILL_POLYGON_GROW   (1)
#endif
void gfx_fill_polygon_landuse(gfx_point_t* points, uint16_t num, bool border, int32_t grow);

/* 面要素名称入池（.mhp 数据专用，无 db 依赖）。
 * 库内在 landuse 面填充后调用本函数，名字来自要素头：**UTF-8、非零结尾**，
 * 只能按 name_len 读，超过 49 字节的部分被截断。
 * 池 / 去重 / 文字区域计算全部在移植层完成，与 gfx_fill_polygon_name 的
 * 地名段同口径 —— 走的是原有的显示管线，显示端代码一行都不用改。
 *
 * 库里的默认实现是**弱空实现**：不实现也能连、能画，只是新格式下地块不出
 * 名字。要出名字，在移植层定义同名**强**符号。
 *
 * ⚠ 不要在库里 extern 应用侧的地名池数组 —— 各工程池大小不同，
 *   库按哪份编都会踩内存。只走这个函数接口。 */
void gfx_polygon_name_add(gfx_point_t* points, int num, const char* pname, int name_len);

/*****************************************************************
 *
 *  Function: gfx_draw_dash_line
 *
 *  Description: 画虚线函数。
 *
 *  Parameters:
 *      - x0: 起始 x 坐标。
 *      - y0: 起始 y 坐标。
 *      - x1: 结束 x 坐标。
 *      - y1: 结束 y 坐标。
 *      - color: 颜色。
 *      - width: 线宽。
 *      - dash_size: 虚线长度。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_draw_dash_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color, int16_t width, int16_t dash_size);

/*****************************************************************
 *
 *  Function: draw_hline
 *
 *  Description: 在画线函数中自动调用的接口，外部不用调用，绘制水平线。
 *
 *  Parameters:
 *      - x0: 起始点 x 坐标。
 *      - y0: 起始点 y 坐标。
 *      - x1: 结束点 x 坐标。
 *      - y1: 结束点 y 坐标。
 *
 *  Return: None
 *
 *****************************************************************/
void draw_hline(int32_t x0, int32_t y0, int32_t x1, int32_t y1);

/* 快速水平段写（移植层填充热循环用）：只做 x 裁剪 + y 越界，不含列窗口/
 * 填充生长/颜色层级。调用方须确认这三项都关闭。 */
void gfx_span_write_fast(int32_t x0, int32_t x1, int32_t y);

/* ---- 道路 GPU 化（实验） ----
 * 单缓冲专用。worker 画帧时不再用 CPU 逐像素填道路四边形，只把每段的中心线
 * 收进这张表；帧上屏时由 LVGL 线程用 lv_draw_line() 画进画布图层 —— 这条绘制
 * 任务走 JLGPU（VG-LITE），不占 CPU 的 PSRAM 写带宽。
 *
 * 坐标已经是**画布坐标**（车头朝上旋转后），中心线取两端截面的中点，几何与
 * 原来那个四边形等价（差异只在端头/拐角：GPU 线用圆端头）。
 * 表满之后剩下的段自动退回原来的 CPU 绘制，不会缺路。 */
#ifndef MAP_GPU_ROADS_ENABLE
#define MAP_GPU_ROADS_ENABLE 0
#endif
#define MAP_GPU_ROAD_CMD_MAX 640
typedef struct {
    int16_t  x0, y0;      /* 起点（画布坐标） */
    int16_t  x1, y1;      /* 终点 */
    uint16_t width;       /* 线宽（像素） */
    uint16_t color;       /* RGB565 */
} map_gpu_road_cmd_t;

extern map_gpu_road_cmd_t g_map_gpu_roads[MAP_GPU_ROAD_CMD_MAX];
extern uint16_t g_map_gpu_road_num;
extern uint8_t  g_map_gpu_road_overflow;   /* 1 = 本帧有段表满，已退 CPU */

/*****************************************************************
 *
 *  Function: get_prev_diff_y
 *
 *  Description: 在画线函数中自动调用的接口，外部不用调用，获取上一个点的 y 坐标差值。
 *
 *  Parameters:
 *      - points: 点坐标数组。
 *      - num: 点数量。
 *      - i: 当前点索引。
 *      - y0: 起始 y 坐标。
 *
 *  Return:
 *      - int16_t: 上一个点的 y 坐标差值。
 *
 *****************************************************************/
int16_t get_prev_diff_y(gfx_point_t* points, uint16_t num, int32_t i, int32_t y0);

/* 零宽段开关：1 = 同列两条竖边配对出的零宽段不画（默认）；0 = 照旧画。
 * 置 0 只用于 A/B 对比，出货保持 1。 */
#ifndef GFX_FILL_VSUPP
#define GFX_FILL_VSUPP   1

/* 扫描线填充的最小跨度：两侧交点差值小于它的一律不画（宽度 < 3px）。
 * 与 AC8117 gfx_port.c 的 MAP_FILL_MIN_SPAN 同值、同用途：
 * tile 裁剪后的舌片取整会配对成 (x,x)/(x,x+1)，画出来就是贯穿的 1~2px 假线
 * （照片里那条"绿色细竖线"）。 */
#ifndef GFX_FILL_MIN_SPAN
#define GFX_FILL_MIN_SPAN  2
#endif
#endif

/*****************************************************************
 *
 *  Function: addx
 *
 *  Description: 在画线函数中自动调用的接口，外部不用调用，添加 x 坐标。
 *
 *  Parameters:
 *      - x: 要添加的 x 坐标。
 *      - from_vert_edge: 该交点是否来自一条两端 x 相同的边（0/1）。
 *                        仅用于 GFX_FILL_VSUPP 的同列零宽段判定。
 *
 *  Return: None
 *
 *****************************************************************/
void addx(int32_t x, int32_t from_vert_edge);

/*--------------------------------------------------------------------
 *  补绘列窗口（拼接只重画一条窄竖带的场景）
 *
 *  默认全 0 = 不夹，行为与不开该特性时逐字节一致。补绘前由应用置
 *  g_gfx_clip_en=1、x1/x2=本次露出的列范围，补绘完立刻置回 0（全局量，
 *  库不保存上一份值；x1 > x2 会整屏不画）。
 *
 *  库内已有弱定义，不实现也能连；想自己管就定义同名强符号覆盖。
 *--------------------------------------------------------------------*/
extern unsigned char g_gfx_clip_en;
extern int           g_gfx_clip_x1;
extern int           g_gfx_clip_x2;

/* 地块接缝补偿宽度（px）。0 = 不补（默认）。由 gfx_fill_polygon_landuse()
   在调用期间置位，外部不要直接写。库里有弱定义，不实现也能连。 */
extern int32_t g_gfx_fill_grow;

/*****************************************************************
 *
 *  Function: add_point
 *
 *  Description: 在画线函数中自动调用的接口，外部不用调用，添加点坐标。
 *
 *  Parameters:
 *      - x: 点的 x 坐标。
 *      - y: 点的 y 坐标。
 *      - y0: 起始 y 坐标。
 *      - y1: 结束 y 坐标。
 *
 *  Return: None
 *
 *****************************************************************/
void add_point(int32_t x, int32_t y, int32_t y0, int32_t y1);

/*****************************************************************
 *
 *  Function: flushx
 *
 *  Description: 在画线函数中自动调用的接口，外部不用调用，刷新 x 坐标。
 *
 *  Parameters:
 *      - y: 当前 y 坐标。
 *
 *  Return: None
 *
 *****************************************************************/
void flushx(int32_t y);

/*****************************************************************
 *
 *  Function: clean_map_building_contour
 *
 *  Description: 清除建筑物名与等高线。
 *
 *  Parameters:
 *      - index: 索引。
 *
 *  Return: None
 *
 *****************************************************************/
void clean_map_building_contour(int index);

/*****************************************************************
 *
 *  Function: gfx_fill_polygon_name
 *
 *  Description: 绘制土地并获取建筑物名字。
 *
 *  Parameters:
 *      - points: 点坐标数组。
 *      - num: 点数量。
 *      - border: 是否画边线。
 *      - pmodule: 地图模块指针。
 *      - id: 标识。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_fill_polygon_name(gfx_point_t* points, uint16_t num, bool border, mlp_map_module_t* pmodule, uint32_t id);

/*****************************************************************
 *
 *  Function: gfx_draw_line_contour
 *
 *  Description: 绘制等高线并获取高度。
 *
 *  Parameters:
 *      - x0: 起始点 x 坐标。
 *      - y0: 起始点 y 坐标。
 *      - x1: 结束点 x 坐标。
 *      - y1: 结束点 y 坐标。
 *      - color: 颜色。
 *      - width: 线宽。
 *      - pmodule: 地图模块指针。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_draw_line_contour(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color, uint16_t width, mlp_map_module_t* pmodule);

// 地图绘制道路（旧版可以弃用）
void gfx_draw_line_road(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color, uint16_t width, mlp_map_module_t *pmodule, uint32_t id, uint32_t code);

/*--------------------------------------------------------------------
 *  应用侧扩展（gfx_port.c 实现；库内同名为弱符号的由这里顶掉）
 *--------------------------------------------------------------------*/
void gfx_clear_new(gfx_color_t color);

/* 颜色层级检查：判断新颜色能否覆盖画布上已有的颜色（规则见 GFX_LAYER_*）。 */
bool gfx_need_draw(gfx_color_t new_color, gfx_color_t old_color);

/* 取"要画的这个颜色会被哪些颜色拦住"的清单（绘制热循环用）。
 *   -1 = 机制关闭；0 = 谁也挡不住；>0 = 清单条数。 */
int gfx_color_block_list(gfx_color_t new_color, const gfx_color_t **list);

/* 登记一个颜色的层级（同色只升不降）。 */
void gfx_color_layer_set(int level, gfx_color_t color);

/* 查一个颜色登记的层级（没登记返回 GFX_LAYER_NONE）。 */
int gfx_color_level_get(gfx_color_t color);

/* 启动时打印当前层级表。 */
void gfx_color_layer_dump(void);

/* 启用/关闭颜色层级机制。 */
void gfx_set_color_layer(bool enable);

/* 查询颜色层级机制是否开启。 */
bool gfx_color_layer_get(void);

#ifdef __cplusplus
}
#endif

#endif /* __GFX_PUB_H__ */