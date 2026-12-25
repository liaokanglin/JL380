/*
 * 地图 UI 移植模块
 *
 * 移植入口：create_navigation_ui(parent)
 * parent 必须是已创建的 LVGL 容器或 screen，并且只能在 LVGL 线程中调用。
 */
#if !LV_USE_GUIBUILDER_SIMULATOR
#include "system/includes.h"
#include "asm/dcache.h"
#include "asm/psram_api.h"
#endif
#include "app_config.h"
#include "lvgl.h"
#include "map_task.h"
#include "map_port.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* 0：显示导航提示、速度和缩放等覆盖层；1：仅显示地图画布与 POI/地名。 */
#define YADI_MAP_HIDE_NAV_OVERLAY_TEST 0
/* 旧单缓冲拼接路径，默认关闭；生产配置使用下方双缓冲预加载。 */
#define YADI_MAP_SINGLE_BUF_STITCH_TEST 0
/* 1：后台线程预绘制下一帧，LVGL 线程仅切换已完成帧。 */
#define YADI_MAP_DOUBLE_BUFFER_PRELOAD 1

// 地图颜色层是否启用

/* 航向累计漂移达到 45 度时在后台重新绘制一张完整的车头朝上地图帧。
 * 注意这是**累计漂移**（当前航向 vs 前台帧的烘焙航向），不是采样与采样之间的
 * 变化 —— 慢速持续转弯时每拍只变几度，采样间阈值永远到不了。 */
#define YADI_MAP_STITCH_ANGLE_THRESHOLD_TENTH_DEG 450
#define MAP_PRELOAD_PI (double)3.1415926535897932384626433832795

/* ===== 转弯平滑旋转动画 =====
 * 整帧是 CPU 按航向烘焙出来的（map_render_heading_frame -> gfx_map_frame_transform_set），
 * 换帧时画面整块跳一下。这里把那一跳改成一段旋转，并且：
 *
 *   |漂移| <  45 度 ：只转画布和建筑物名称（外加路线层），不重绘整帧；
 *   |漂移| >= 45 度 ：**立刻**在后台烘一张整帧，动画照常继续转，
 *                     转完再把烘好的帧换上来（如果已经烘好的话）。
 *
 * 显示角 A 是算出来的，不是挑出来的：CPU 的坐标变换角是 (3600 - h)，所以
 *   旧帧的屏幕朝向 = (3600 - h_烘焙)，要显示成车头朝上就要
 *   (3600 - h_烘焙) + A = (3600 - h_当前)  =>  A = h_烘焙 - h_当前。
 * **也就是 A 恒等于漂移量，不能夹取** —— 夹到某个上限等于把地图显示成错误的朝向。
 * map_angle_delta_tenth_deg(h_当前, h_烘焙) 返回的正是这个值。
 *
 * 露角：画布 1024x816、屏幕 1024x600，以车辆为原点屏幕四角在 (±512,±300)，
 * 画布半宽只有 512。theta=0 时 512*cos+300*sin 恰好等于 512（相切），所以任何
 * 非零角度都会在屏幕对角露角，30 度附近最宽（512*cos+300*sin 在 30.36 度取极大
 * 593.4，超出 81px）；90 度时最严重，两侧各 104px 通高条（画布转过 90 度后只有
 * 816 宽，而屏幕要 1024）。这就是要有下面那层垫层的原因。露角只持续到整帧落地。
 *
 * 0 = 关闭动画，退回"直接换帧"的旧行为（1 行可回退）。 */
#define MAP_NAV_TURN_ANIM_ENABLE 1
/* 容忍的航向误差：漂移小于这个角度就**完全不动**（既不动画也不硬摆）。
 * 这个值是"宁可视角偏着一点，也不要被航向噪声带着抖"的取舍 ——
 * 航向取自**路线线段的方向**(map_preload_heading_get)，最近线段索引在拐角
 * 附近会来回跳，drift 会瞬变几十度。改动它之前先读下面 CONFIRM_TICKS 那段。
 * 5 = 5 度。调大 = 更稳但视角更偏；调小 = 跟得更紧但可能抖。 */
#define MAP_NAV_TURN_ANIM_START_TENTH_DEG 50
/* 落差连续多少拍都超过 START 才认这一拍的变化。"噪声是来回的、真转弯是持续的"，
 * 用连续拍数把两者分开。本定时器 10ms 一拍，3 拍 = 30ms，感知不到延迟。
 * 拖动/停车时的抖动会被第一拍就回落清零，不会累积成动画。 */
#define MAP_NAV_TURN_ANIM_CONFIRM_TICKS 3
/* 排后台整帧的阈值，同时也是动画时长的满量程。 */
#define MAP_NAV_TURN_ANIM_BAKE_TENTH_DEG 450
/* 转弯旋转动画固定时长（原来按角度差在 180~450ms 之间插值）。 */
#define MAP_NAV_TURN_ANIM_FIXED_MS 450U

#define MAP_NAV_TURN_ANIM_MIN_MS 180U
#define MAP_NAV_TURN_ANIM_MAX_MS 450U
/* 角度变化不足这个量(单位 0.1 度)就跳过这次 set_rotation，省掉一整屏重绘。
 * 5 = 0.5 度。若上机发现 DSI 欠载随动画变多，把这个数调大即可降帧率
 * (15 = 1.5 度，重绘次数约降三倍)，不影响观感结构。 */
#define MAP_NAV_TURN_ANIM_MIN_STEP_TENTH_DEG 5
/* 1：在画布正下方垫一层地图底色，盖住旋转露出的角。
 * 垫层只有这一层的意义：没有它，露出的就是导航页背景/黑块。 */
#define MAP_NAV_TURN_ANIM_PAD 1
/* 1：每秒打一行 [MAP_TURN] drift/applied/set/active/confirm。
 * 排查"没有动画"用：几个量分别对应各段链路，哪一段不动就是哪一段断了。
 * 定下来之后置 0 即可，不影响功能。 */
#define MAP_NAV_TURN_ANIM_DEBUG 0
/* 只为把"逻辑侧"和"渲染侧"一刀分开，平时必须是 0。
 * 置非 0(单位 0.1 度，例如 300 = 30 度)：进页面后每拍无条件把画布钉在这个
 * 角度上，跟动画、跟漂移都无关。
 *   画布斜着 -> lv_image_set_rotation() 对这个画布是有效的，问题在触发/推进；
 *   画布不斜 -> 问题在渲染侧(JLGPU 的 rotate 分支没吃这个对象)，本文件里的
 *              触发条件再怎么调都不会有动画。
 * 它钉的是"画布中心"为枢轴，所以看的是"有没有转"，不是"转得对不对"。 */
#define MAP_NAV_TURN_ANIM_TEST_ANGLE 0

/* 动画是否正在跑。关掉动画时退化成常量 0，让下面那些"动画期间不换帧"的
 * 闸门整体消失，也就不会引用不存在的静态变量。 */
#if MAP_NAV_TURN_ANIM_ENABLE
#define MAP_NAV_TURN_ANIM_ACTIVE() (map_turn_anim_active)
#else
#define MAP_NAV_TURN_ANIM_ACTIVE() (0)
#endif

/* ---- 拐弯期间箭头冻结 ----
 * 实现见"拐弯期间箭头冻结"一节（map_nav_arrow_near_turn_corner() 那里）。
 * 宏定义放这里，是因为 map_nav_arrow_sync() 的闸门在文件更靠前的位置要用它。 */
#ifndef MAP_NAV_ARROW_HOLD_ENABLE
#define MAP_NAV_ARROW_HOLD_ENABLE 1
#endif
#define MAP_NAV_ARROW_HOLD_PX 60             /* 距拐点多少像素内开始冻结 */
#define MAP_NAV_ARROW_HOLD_MIN_TENTH_DEG 150 /* 转角小于 15° 的路口不算拐弯 */
#define MAP_NAV_ARROW_HOLD_TAIL_MS 400U      /* 三条触发都不成立后再冻这么久 */

#define MAP_PRELOAD_STITCH_OFFSET_X 1
#define MAP_PRELOAD_STITCH_SNAP_CENTER 1

/* ---- 单/双缓冲与画布尺寸 ----
 * MAP_PRELOAD_FRAME_DOUBLE / MAP_CANVAS_WIDTH / MAP_CANVAS_HEIGHT 定义在
 * gfx_pub.h（名称池容量要按画布面积算，必须让所有 .c 看到同一份编译期常量）。
 * 这里只做本文件的别名。
 *
 * 单缓冲：帧就是屏幕上那张，不拼接，**只在快到达画布边界时整帧重烘**
 * （见 map_preload_update() 的 near_edge 分支）—— 所以画布做得更大，
 * 让"离边"来得更晚、重烘更少。代价是重烘期间画面不跟手，且排队前必须
 * lv_refr_now() 把当前画面刷出去，否则撕裂。
 * 这个宏只影响"引擎用几张帧"，与 YADI_MAP_DOUBLE_BUFFER_PRELOAD（用不用后台
 * 预渲染引擎）是两件事。 */
#define MAP_UI_SCREEN_WIDTH              MAP_SCREEN_WIDTH
#define MAP_UI_SCREEN_HEIGHT             MAP_SCREEN_HEIGHT
#define MAP_UI_CANVAS_WIDTH              MAP_CANVAS_WIDTH    // 画布宽度
#define MAP_UI_CANVAS_HEIGHT             MAP_CANVAS_HEIGHT   // 画布高度
#define MAP_UI_INITIAL_LONGITUDE         113.942926
#define MAP_UI_INITIAL_LATITUDE          22.534027
#define MAP_UI_INITIAL_SCALE             16
/* 导航覆盖层资源目录；目标 SDK 的资源路径不同时只需修改这里。 */
#define MAP_UI_RESOURCE_DIR              "storage/res_nor_mode/C/lvgl/"
#define MAP_PRINTF_LESS 0

/* add_to_show_label_arr() 的逐条打印开关。
 * 这个函数每帧都会跑，每个地名一条 ADD/SKIP/DUPLICATE/COORDINATE，串口会被刷满，
 * 所以默认关掉；排查"地名重复 / 坐标冲突"时改成 1 即可全开。
 * 关掉时整条语句连格式串一起消失，不占固件空间、不耗打印时间。 */
#define MAP_SHOW_LABEL_LOG_ENABLE 0
#if MAP_SHOW_LABEL_LOG_ENABLE
#define MAP_SHOW_LABEL_LOG(...)     printf(__VA_ARGS__)
#else
#define MAP_SHOW_LABEL_LOG(...)     ((void)0)
#endif
// 方案A：直接使用 lv_canvas_set_buffer() 即可显示
// ============================================================
// 文件头部添加必要的头文件和全局变量
// ============================================================
#include "mlpfile.h"
#include "utl_geo.h"
#include "nav.h"

/* LVGL v9 兼容宏：v8 的 LV_CANVAS_BUF_SIZE_TRUE_COLOR(w,h) == w*h*2 字节 (RGB565)。 */
#define LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h)  lv_canvas_buf_size((w), (h), 16, 1)

/* LVGL v9 移除了 lv_canvas_draw_line()，改用 layer 绘制接口；此处提供同签名兼容实现，
 * 使原 v8 调用点无需改动。points 为整型 lv_point_t，逐点拷贝到 lv_point_precise_t 以兼容
 * LV_USE_FLOAT 开启时 precise 坐标为 float 的情形。 */
static void lv_canvas_draw_line(lv_obj_t *canvas, const lv_point_t points[],
                                uint32_t point_cnt, lv_draw_line_dsc_t *dsc)
{
    lv_layer_t layer;
    lv_point_precise_t precise[LVGL_DRAW_LINE_NUM];
    lv_draw_line_dsc_t local = *dsc;
    uint32_t i;

    if (point_cnt > LVGL_DRAW_LINE_NUM) {
        point_cnt = LVGL_DRAW_LINE_NUM;
    }
    for (i = 0; i < point_cnt; i++) {
        precise[i].x = points[i].x;
        precise[i].y = points[i].y;
    }
    local.points = precise;
    local.point_cnt = (int32_t)point_cnt;
    lv_canvas_init_layer(canvas, &layer);
    lv_draw_line(&layer, &local);
    lv_canvas_finish_layer(canvas, &layer);
}

// 正在地图绘制的缓冲区
extern lv_color_t *map_buf;
extern int scale_count;
extern utl_geo_coord_t m_draw_coord;         //地图中心经纬度
extern utl_geo_coord_t m_cur_coord;          //当前导航点经纬度
extern utl_geo_coord_t m_coord_min;
extern utl_geo_coord_t m_coord_max;
extern double get_map_angle(void);

/* 箭头种类数 = NaviArrowType 的个数（0 直行 … 8 到达）：PromptType 里
 * PROMPT_ARRIVAL=9 → arrow_index=8，原来这里写 8 会把"到达"挤掉（索引 8 越界，
 * show_navigation_arrow 把 -1 吞了，到达那一刻图标是空的）。
 * 对应图片：top_page_navi_bg_imgs[1..9]，[9] 就是 dest。 */
#define NAV_STATUS_TYPE_MAX (9)
#define NAV_ADD_DRAG_CONFIG (0)

// 地图显示结构体
typedef struct {
    // lv_obj_t *main_window;				            //主界面
    lv_obj_t *canvas;                                   // 地图展示用画布
    lv_obj_t *cur_point;                                // 当前导航点图标
    lv_obj_t *building_name [MAP_BUILDING_COUNT_NEW * 2]; // 建筑物名称
    lv_obj_t *poi_name [MAP_BUILDING_COUNT_NEW];        // POI名称
    lv_obj_t *nav_type_label;                           // 导航提醒类型
    lv_obj_t *nav_distance_label;                       // 导航提醒距离下个拐点的距离
    lv_obj_t *nav_distance_label1;                       // 导航提醒距离下个拐点的距离
    lv_obj_t *nav_left_distance_label;                  // 导航提醒剩余距离(米后/千米后)
    lv_obj_t *nav_speed_label;                          // 导航当前的速度
    lv_obj_t *nav_arrows[NAV_STATUS_TYPE_MAX];                           // 导航箭头（直行/左右转/稍转/急转/掉头/到达）
    lv_obj_t *scale_label;                           // 右下角比例尺数值文本(1km/500m/...)
    lv_obj_t *scale_bar;                             // 右下角比例尺刻度条图片
    lv_obj_t *trk_line;                           // 轨迹线段
    lv_obj_t *move_btn;                           // 透明按钮
} app_map_t;

// 定义导航类型枚举（与您的PromptType对应）
typedef enum {
    NAV_TYPE_STRAIGHT = 0,
    NAV_TYPE_TURN_LEFT,
    NAV_TYPE_TURN_RIGHT,
    NAV_TYPE_SLIGHT_LEFT,
    NAV_TYPE_SLIGHT_RIGHT,
    NAV_TYPE_SHARP_LEFT,
    NAV_TYPE_SHARP_RIGHT,
    NAV_TYPE_U_TURN,
    NAV_TYPE_ARRIVAL
} NaviArrowType;

// 地图的结构体
app_map_t *p_app_map = NULL;

lv_color_t *cbuf1 = NULL;
static lv_color_t *map_preload_cbuf = NULL;

/* 比例尺枚举(SCALE_1_1KM..SCALE_1_20M)对应的显示文本，索引 = scale - SCALE_1_1KM。
 * 索引做了越界保护：即使 scale_count 被别处写坏也不会读到数组外。 */
static const char *map_scale_text(int scale)
{
    static const char *const scale_num[] = {"1km", "500m", "200m", "100m", "50m"};
    const int num_cnt = (int)(sizeof(scale_num) / sizeof(scale_num[0]));
    int idx = scale - SCALE_1_1KM;

    if (idx < 0) {
        idx = 0;
    } else if (idx >= num_cnt) {
        idx = num_cnt - 1;
    }
    return scale_num[idx];
}

/* 刷新右下角比例尺数值文本。缩放后必须调用，否则文本会一直停在创建时的初值。
 * 只在 LVGL 线程调用(lv_label_set_text 非线程安全)。 */
static void map_navi_scale_label_update(void)
{
    if (p_app_map == NULL || p_app_map->scale_label == NULL) {
        return;
    }
    lv_label_set_text(p_app_map->scale_label, map_scale_text(scale_count));
}

/* 两张帧缓冲跨页面保留：卸载时不释放，再次进入直接复用。
 * 若每次进入都重新 malloc_psram()，旧指针被覆盖后既不释放也不可用，
 * 每进一次页面就泄漏两帧(约 3.3MB)，几次之后 PSRAM 耗尽，
 * 后续分配失败或与其他模块的缓冲重叠，最终把堆块的 magic 校验字写坏。 */
static lv_color_t *map_frame_cache[2] = { NULL, NULL };
/* 实际用于渲染/显示的别名（cache 或 nocache），释放仍用 map_frame_cache[]。 */
static lv_color_t *map_frame_render[2] = { NULL, NULL };

#if NAV_ADD_DRAG_CONFIG
lv_color_t *cbuf12 = NULL;   // 绘制用的buffer
#endif

// 全局画布指针
lv_obj_t *g_home_canvas = NULL;

// 画布尺寸宏定义
// 历史调试尺寸示例已移除；画布尺寸统一由 MAP_UI_CANVAS_* 配置。
/* 两张 RGB565 帧共占约 3.188 MiB，4 MiB 预算保留给 malloc 块头和对齐。画布宽度
 * 等于屏幕宽度，不保留横向预取
 * 边缘：正常导航按正北方向移动；检测到拐弯时重绘完整新帧，而不旋转旧帧或
 * 对旧帧做横向拼接。 */
#define CANVAS_W MAP_UI_CANVAS_WIDTH
#define CANVAS_H MAP_UI_CANVAS_HEIGHT

// 屏幕尺寸宏定义
#define SCREEN_W MAP_UI_SCREEN_WIDTH
#define SCREEN_H MAP_UI_SCREEN_HEIGHT

/* 车辆箭头图标（top_page_navi_bg_imgs[19]）的边长。它现在是画布子对象，摆放与
 * 夹取都用这个尺寸，见 map_nav_arrow_place()。 */
#define MAP_NAV_ARROW_SIZE 84

/* 必须不小于 2 * LV_CANVAS_BUF_SIZE_TRUE_COLOR(画布宽, 画布高)。 */
#define MAP_PRELOAD_DOUBLE_BUFFER_BYTES (4U * 1024U * 1024U)
/* 单张帧的预算：双缓冲是总额的一半（两张），单缓冲整份都给它
 * （单缓冲画布更大，1400x1200 约 3.36MB）。 */
#if MAP_PRELOAD_FRAME_DOUBLE
#define MAP_PRELOAD_FRAME_BYTES_MAX (MAP_PRELOAD_DOUBLE_BUFFER_BYTES / 2U)
#else
#define MAP_PRELOAD_FRAME_BYTES_MAX (MAP_PRELOAD_DOUBLE_BUFFER_BYTES)
#endif
/* ---- 快到达画布边界时提前重烘的触发距离 ----
 * near_edge 的判据是在"画布比屏幕大出来的那一段行程"里取的：
 *   画布每边多出来的半程 = (CANVAS - SCREEN) / 2
 *   提前量 = 这个半程 × EDGE_EARLY_PCT%
 * 所以它会随画布/屏幕尺寸自动缩放，换画布尺寸不用再手调像素值：
 *   单缓冲 1400x1400 / 屏幕 1024x600，50%：
 *     x 半程 (1400-1024)/2 = 188 -> 提前 94px
 *     y 半程 (1400-600)/2  = 400 -> 提前 200px
 * 想更早/更晚只改百分比；要钉死像素值就直接定义 MAP_PRELOAD_MARGIN_X/Y。 */
#ifndef MAP_PRELOAD_EDGE_EARLY_PCT
#define MAP_PRELOAD_EDGE_EARLY_PCT 50
#endif
#ifndef MAP_PRELOAD_MARGIN_X
#define MAP_PRELOAD_MARGIN_X  ((((CANVAS_W) - (SCREEN_W)) / 2) * MAP_PRELOAD_EDGE_EARLY_PCT / 100)
#endif
#ifndef MAP_PRELOAD_MARGIN_Y
#define MAP_PRELOAD_MARGIN_Y  ((((CANVAS_H) - (SCREEN_H)) / 2) * MAP_PRELOAD_EDGE_EARLY_PCT / 100)
#endif


#define MAP_NAV_DRAG_ENABLE 1
/* 越过这个位移才算拖动，避免单击时地图抖一下。 */
#define MAP_NAV_DRAG_THRESHOLD_PX 6

/* 满帧渲染写入路径开关：置 1 时把帧缓冲换成 no-cache 别名写入(写直接落 PSRAM、
 * 无 RFO)，完成后 DcuInvalidRegion 失效 cache 别名；置 0 退回 cache 别名写入 +
 * DcuFlushRegion 回写。用于 A/B 对比 landuse fill 第 2 帧起 4× 回退是否真的来自
 * cache 写回的 read-for-ownership。 */
#ifndef MAP_RENDER_NOCACHE_WRITE
#define MAP_RENDER_NOCACHE_WRITE 0
#endif

// static int map_show_label_num = 5;

//建筑物名称
static gps_map_name_t map_show_building_new[MAP_BUILDING_COUNT_NEW];
//POI名称
static gps_map_name_t map_show_poi_new[MAP_BUILDING_COUNT_NEW];
//道路名称
static gps_map_road_name_t map_roads_new_new[MAP_BUILDING_COUNT_NEW];
static gps_map_road_name_t map_show_roads_new[MAP_BUILDING_COUNT_NEW];



//建筑物名称
static gps_map_name_t map_show_label[MAP_BUILDING_COUNT_NEW * 2];
static int map_show_label_num = 0;  // 注意：这里加上了 int 类型


#if 1
LV_FONT_DECLARE(lv_my_font)
/* 目标 SDK 需要链接这些字体；若关闭导航覆盖层，仅 SourceH_16 用于地名/POI。 */
LV_FONT_DECLARE(lv_font_SourceH_16)
LV_FONT_DECLARE(lv_font_SourceH_32)
LV_FONT_DECLARE(lv_font_SourceH_54)
LV_FONT_DECLARE(lv_font_OPPOS_H_54)
LV_FONT_DECLARE(lv_font_OPPOS_M_18)
#endif


gps_map_name_t map_show_label_arr[MAP_BUILDING_COUNT_NEW * 2];
extern void get_map_building_contour_new(gps_map_name_t* building, gps_map_road_name_t* roads, gps_map_name_t* poi, int index);

// 移动字符串 - 删除移出屏幕的元素并前移
int remove_visailbel_label(gps_map_name_t* show_label_arr, int offset_x, int offset_y)
{
    int write_idx = 0;
    int removed_count = 0;
    int kept_count = 0;

    double map_angle = get_map_angle();

    // printf("=== remove_visailbel_label START ===\n");
    // printf("  offset_x=%d, offset_y=%d, map_angle=%.2f\n", offset_x, offset_y, map_angle);
    // printf("  Before cleanup: map_show_label_num=%d\n", map_show_label_num);

    // 打印清理前的状态
    // for (int i = 0; i < map_show_label_num && i < 20; i++) {
    //     printf("  [%d] name='%s', coord=(%d,%d)\n",
    //                i,
    //                show_label_arr[i].building_name,
    //                show_label_arr[i].building_coord.x,
    //                show_label_arr[i].building_coord.y);
    // }
    // if (map_show_label_num > 20)
    // {
    //     printf("  ... and %d more labels\n", map_show_label_num - 20);
    // }

    for (int i = 0; i < map_show_label_num; i++) { // 只遍历有效数量
        // 计算偏移后的新坐标
        int new_x = show_label_arr[i].building_coord.x + offset_x;
        int new_y = show_label_arr[i].building_coord.y + offset_y;

        // 检查是否在屏幕范围内
        bool in_screen = (/*show_label_arr[i].is_there == true &&*/
                             new_x >= 0 && new_x <= gfx_wdth  &&
                             new_y >= 0 && new_y <= gfx_hght);

        // printf("  [%d] '%s': coord=(%d,%d) -> new_coord=(%d,%d), in_screen=%d\n",
        //            i,
        //            show_label_arr[i].building_name,
        //            show_label_arr[i].building_coord.x,
        //            show_label_arr[i].building_coord.y,
        //            new_x, new_y,
        //            in_screen);

        if (in_screen) {
            // 有效：更新坐标为偏移后的新坐标
            show_label_arr[i].building_coord.x = new_x;
            show_label_arr[i].building_coord.y = new_y;

            // 前移到 write_idx 位置
            if (write_idx != i) {
                memcpy(&show_label_arr[write_idx], &show_label_arr[i], sizeof(gps_map_name_t));
                memset(&show_label_arr[i], 0, sizeof(gps_map_name_t));
                printf("    -> moved to index %d\n", write_idx);
            }
            write_idx++;
            kept_count++;
        } else {
            // 无效：清空
            memset(&show_label_arr[i], 0, sizeof(gps_map_name_t));
            removed_count++;
            printf("    -> REMOVED\n");
        }
    }

    // 清空 write_idx 之后的残留数据
    for (int i = write_idx; i < map_show_label_num; i++) {
        memset(&show_label_arr[i], 0, sizeof(gps_map_name_t));
    }

    // 更新全局有效数量
    map_show_label_num = write_idx;

    // printf("  Summary: kept=%d, removed=%d, new_count=%d\n", kept_count, removed_count, map_show_label_num);

    // // 打印清理后的状态
    // printf("  After cleanup:\n");
    // for (int i = 0; i < map_show_label_num && i < 20; i++) {
    //     printf("    [%d] name='%s', coord=(%d,%d)\n",
    //                i,
    //                show_label_arr[i].building_name,
    //                show_label_arr[i].building_coord.x,
    //                show_label_arr[i].building_coord.y);
    // }
    // if (map_show_label_num > 20) {
    //     printf("    ... and %d more labels\n", map_show_label_num - 20);
    // }

    // printf("=== remove_visailbel_label END ===\n");

    return map_show_label_num;
}

void clear_show_label_arr(void)
{
    memset(map_show_label_arr, 0, sizeof(map_show_label_arr));
    map_show_label_num = 0;
}


int add_to_show_label_arr(gps_map_name_t* show_label_arr,
                          gps_map_name_t *show_label_building, int building_count,
                          gps_map_name_t *show_label_poi, int poi_count,
                          int max_capacity)
{
    int added_count = 0;
    int i, j;

    if (!show_label_arr || !show_label_building || !show_label_poi) {
        MAP_SHOW_LABEL_LOG("add_to_show_label_arr: invalid parameter (NULL pointer)\n");
        return -1;
    }

    // ============ 处理建筑物数组 ============
    for (i = 0; i < building_count; i++) {
        // 检查数组容量是否已满
        if (map_show_label_num >= max_capacity) {
            MAP_SHOW_LABEL_LOG("WARNING: show_label_arr is FULL! (capacity: %d)\n", max_capacity);
            return added_count;
        }

        char *name = show_label_building[i].building_name;
        if (!name || strlen(name) <= 0) {
            continue;  // 跳过空名称
        }

        // printf("  Checking BUILDING[%d]: '%s'...\n", i, name);

        // 1. 检查名称是否重复
        int jump_flag = 0;
        for (j = 0; j < map_show_label_num; j++) {
            char *name_compare = show_label_arr[j].building_name;
            if (name_compare && 0 == strcmp(name, name_compare)) {
                MAP_SHOW_LABEL_LOG("    DUPLICATE name found: '%s' (existing at index %d)\n", name, j);
                jump_flag = 1;
                break;
            }
        }

        // 2. 检查坐标是否冲突
        if (!jump_flag) {
            int ret_tmp = check_new_coordinate(show_label_arr, map_show_label_num,
                                               show_label_building[i].building_coord);
            if (!ret_tmp) {
                MAP_SHOW_LABEL_LOG("    COORDINATE conflict for '%s'\n", name);
                jump_flag = 1;
            }
        }

        // 3. 无冲突则添加
        if (!jump_flag) {
            show_label_arr[map_show_label_num] = show_label_building[i];
            map_show_label_num++;
            added_count++;
            MAP_SHOW_LABEL_LOG("  ADD BUILDING[%d]: '%s' at index %d\n", i, name, map_show_label_num - 1);
        } else {
            MAP_SHOW_LABEL_LOG("  SKIP BUILDING[%d]: duplicate or coordinate conflict\n", i);
        }
    }

    // ============ 处理 POI 数组 ============
    for (i = 0; i < poi_count; i++) {
        // 检查数组容量是否已满
        if (map_show_label_num >= max_capacity) {
            MAP_SHOW_LABEL_LOG("WARNING: show_label_arr is FULL! (capacity: %d)\n", max_capacity);
            return added_count;
        }

        char *name = show_label_poi[i].building_name;
        if (!name || strlen(name) <= 0) {
            continue;  // 跳过空名称
        }

        // printf("  Checking POI[%d]: '%s'...\n", i, name);

        // 1. 检查名称是否重复
        int jump_flag = 0;
        for (j = 0; j < map_show_label_num; j++) {
            char *name_compare = show_label_arr[j].building_name;
            if (name_compare && 0 == strcmp(name, name_compare)) {
                MAP_SHOW_LABEL_LOG("    DUPLICATE POI name found: '%s' (existing at index %d)\n", name, j);
                jump_flag = 1;
                break;
            }
        }

        // 2. 检查坐标是否冲突
        if (!jump_flag) {
            int ret_tmp = check_new_coordinate(show_label_arr, map_show_label_num,
                                               show_label_poi[i].building_coord);
            if (!ret_tmp) {
                MAP_SHOW_LABEL_LOG("    COORDINATE conflict for POI '%s'\n", name);
                jump_flag = 1;
            }
        }

        // 3. 无冲突则添加
        if (!jump_flag) {
            show_label_arr[map_show_label_num] = show_label_poi[i];
            map_show_label_num++;
            added_count++;
            MAP_SHOW_LABEL_LOG("  ADD POI[%d]: '%s' at index %d\n", i, name, map_show_label_num - 1);
        } else {
            MAP_SHOW_LABEL_LOG("  SKIP POI[%d]: duplicate or coordinate conflict\n", i);
        }
    }

    MAP_SHOW_LABEL_LOG("add_to_show_label_arr: total added = %d, current size = %d\n",
                       added_count, map_show_label_num);

    return added_count;  // 返回成功添加的数量
}

#if MAP_NAV_TURN_ANIM_ENABLE
/* 定义在下面的"转弯平滑旋转动画"块里。地名基准坐标由本函数就地记账(见文件里
 * 关于 lv_obj_get_x() 只读已布局坐标的说明)，所以这里要提前声明。 */
static void map_turn_anim_snap_invalidate(void);
static void map_turn_anim_snap_add(lv_obj_t *obj, int32_t x, int32_t y);
#endif

/* ---- 每帧地名表 ----
 * 地名在**工作线程画完这一帧之后**抓取，随帧保存（见 map_preload_frame_t）；
 * LVGL 线程只读本帧自己的表。不能在 present 时读引擎缓存（map_building_new[]
 * 等）：worker 可能已经在烘下一帧，缓存被平移/清空/重填到一半，读到的坐标属于
 * 另一帧的航向 —— 表现就是"旋转后名字和建筑对不上"。
 * 参考实现 map_demo.c 的 s_frames[].labels 是同一个做法。 */
#define MAP_FRAME_LABEL_MAX       (MAP_BUILDING_COUNT_NEW * 2)
#define MAP_FRAME_LABEL_NAME_LEN  (55)   /* UTF-8 字节：12 个汉字 × 3 + 结尾 NUL */

typedef struct {
    char    name[MAP_FRAME_LABEL_NAME_LEN];
    int16_t x;
    int16_t y;
    /* 1 = 本帧引擎新画到的（位图里还没有它的像素，整框画）；
     * 0 = 从上一帧随重叠区一起平移过来的（像素已拷好，只补露出带那一段）。 */
    uint8_t fresh;
} map_frame_label_t;

/* 把一行文字整行画进画布位图。clip 限在框内，免得长名字压到相邻的名字上；
 * 画完必须还原 clip —— 不还原会把后面所有绘制都裁掉。 */
/* 文字按 box 排，但只画 clip 那一块（clip 会被再和画布求交）。
 * box 决定换行宽度与位置，clip 只决定露出哪一段 —— 平移过来的名字靠这个
 * 只补露出带里的那截，其余像素用位图上已有的。 */
static void map_draw_box_text_clipped(lv_layer_t *layer, lv_draw_label_dsc_t *dsc,
                                      const lv_area_t *box, lv_area_t clip)
{
    lv_area_t old_clip = layer->_clip_area;

    if (!lv_area_intersect(&clip, &clip, &layer->buf_area)) {
        return;
    }
    layer->_clip_area = clip;
    lv_draw_label(layer, dsc, box);
    /* _clip_area 是 LVGL v9 lv_layer_t 的内部字段，**必须还原**，
     * 否则后面所有绘制都还被裁在这个框里。 */
    layer->_clip_area = old_clip;
}

static void map_draw_box_text(lv_layer_t *layer, lv_draw_label_dsc_t *dsc,
                              const lv_area_t *box)
{
    map_draw_box_text_clipped(layer, dsc, box, *box);
}

/* 拼接帧这次新露出来的两块（画布坐标）。几何必须与 map_task.c 的
 * map_render_clear_exposed() 逐像素一致：露出带 = |平移量| + 2px 的缝
 * （那 2px 是让开的拼缝，也由本次新画）。shift = 本帧相对上一帧的平移量，
 * 传 0,0 表示整块重画、返回 0 条带（调用方据此全部重画）。 */
#define MAP_LABEL_STRIP_SKIP   2   /* 与 map_task.c 的 MAP_STITCH_SKIP_ROWS/COLS 成对 */
static int map_label_exposed_strips(int shift_x, int shift_y, lv_area_t *strips)
{
    int n = 0;

    if (shift_x > 0) {
        strips[n].x1 = 0;
        strips[n].x2 = abs(shift_x) + MAP_LABEL_STRIP_SKIP - 1;
        strips[n].y1 = 0;
        strips[n].y2 = CANVAS_H - 1;
        n++;
    } else if (shift_x < 0) {
        strips[n].x1 = CANVAS_W + shift_x - MAP_LABEL_STRIP_SKIP;
        strips[n].x2 = CANVAS_W - 1;
        strips[n].y1 = 0;
        strips[n].y2 = CANVAS_H - 1;
        n++;
    }

    if (shift_y > 0) {
        strips[n].x1 = 0;
        strips[n].x2 = CANVAS_W - 1;
        strips[n].y1 = 0;
        strips[n].y2 = abs(shift_y) + MAP_LABEL_STRIP_SKIP - 1;
        n++;
    } else if (shift_y < 0) {
        strips[n].x1 = 0;
        strips[n].x2 = CANVAS_W - 1;
        strips[n].y1 = CANVAS_H + shift_y - MAP_LABEL_STRIP_SKIP;
        strips[n].y2 = CANVAS_H - 1;
        n++;
    }

    return n;
}

/* 显示建筑物/POI 名：把**本帧自己的地名表**画进画布位图。
 *
 * 文字直接画进画布位图，不再是 lv_label 子控件：拖动/拼接时整块位图一起搬，
 * 名字跟着走，帧时间不再随名字个数增长。代价是文字擦不掉，只能靠重画覆盖。
 *
 * labels/count 来自 map_preload_frame_t —— 工作线程画完这一帧时从引擎缓存抓好
 * 的，坐标已经是画布坐标（含本次航向），这里**不能再按航向转**。
 * shift_x/shift_y：本次拼接画布内容被平移的量；非 0 时只补画与新露出边条相交
 * 的名字，传 0,0 表示画布整块重画、全部重画。 */
/* 地名文字块尺寸，与 AC8117 map_demo_map.h 的 MAP_DEMO_LABEL_W/H 一致：
 * 100 宽放 6 个全角字、57 高放 3 行（SourceH_16 行高 19），框心对准锚点、居中排。 */
#define MAP_LABEL_BOX_W     100
#define MAP_LABEL_BOX_H     57

/* 本帧已经画过的文字块，给 show_building_contour() 防"同一名字画两遍"用。
 * int16 足够：画布 < 32767。 */
#define MAP_LABEL_DRAWN_MAX 96
typedef struct {
    int16_t x1;
    int16_t y1;
    int16_t x2;
    int16_t y2;
} map_label_box_t;
static map_label_box_t map_label_boxes[MAP_LABEL_DRAWN_MAX];

static void show_building_contour(app_map_t *p_app_map,
                                  const map_frame_label_t *labels, uint16_t count,
                                  int shift_x, int shift_y)
{
    lv_area_t strips[2];
    int strip_num = map_label_exposed_strips(shift_x, shift_y, strips);
    uint16_t i;

    /* 拼接地名的几何账：本次按哪个平移量切露出带、带子是哪几块（画布坐标）。
     * 名字"补了/没补/补到哪一条"都能从这里对出来。 */
    if (strip_num > 0) {
        int s;

        printf("[MAP_LABEL] shift=(%d,%d) strips=%d", shift_x, shift_y, strip_num);
        for (s = 0; s < strip_num; s++)
            printf(" [%d,%d..%d,%d]", strips[s].x1, strips[s].y1,
                   strips[s].x2, strips[s].y2);
        printf("\n");
    }

    if (labels == NULL || count == 0) {
        return;
    }

    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    label_dsc.font = &lv_font_SourceH_16;
    label_dsc.ofs_x = 0;
    label_dsc.ofs_y = 0;
    label_dsc.color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_bg_color = lv_color_make(0x00, 0x00, 0x00);
    /* 与 AC8117 map_demo_map.h 的 MAP_DEMO_LABEL_W/H 一致：定框 100x57、
     * 框心对准锚点、**居中排版**。SourceH_16 行高 19，100 宽放 6 个全角字、
     * 57 高放 3 行。
     * 定死尺寸还有一个关键好处：同一个名字不论几个字，画出来的框都一样大，
     * "两条近似记录"必然重合，按实际文字块判重才可靠。 */
    label_dsc.align = LV_TEXT_ALIGN_CENTER;

    /* 名字是位图上的像素，必须在地图绘制之后画（换帧时地图已由 worker 画好）。 */
    lv_layer_t layer;
    lv_canvas_init_layer(p_app_map->canvas, &layer);

#if MAP_NAV_TURN_ANIM_ENABLE
    /* 文字已经在位图里，画布旋转时随位图一起转，不需要逐对象重投影。 */
    map_turn_anim_snap_invalidate();
#endif

    /* 本帧已经画过的文字块（int16 足够：画布 < 32767）。 */
    uint16_t drawn_num = 0;

    for (i = 0; i < count; i++) {
        const char *name = labels[i].name;
        lv_area_t label_area;

        if (name[0] == '\0') {
            continue;
        }

        /* 采集侧给的点是**文字本身的中心**：定框居中摆，框心落在点上。
         * 文字块与画布完全不相交才跳过。 */
        label_area.x1 = labels[i].x - MAP_LABEL_BOX_W / 2;
        label_area.y1 = labels[i].y - MAP_LABEL_BOX_H / 2;
        label_area.x2 = label_area.x1 + MAP_LABEL_BOX_W - 1;
        label_area.y2 = label_area.y1 + MAP_LABEL_BOX_H - 1;

        if (label_area.x1 > gfx_wdth || label_area.x2 < 0 ||
            label_area.y1 > gfx_hght || label_area.y2 < 0) {
            continue;
        }

        /* 采集侧按"两个名字**中心点**距离 > 96 x 38"挡重复，但名字长短不同时
         * 文字块本身高度也不同（"科苑花园36" 是 96x19，"科苑花园36区" 是 96x38）：
         * 两条中心点不算冲突的名字，实际画出来的框仍可能压在一起，看起来就是
         * 同一个名字被画了两遍、上下错开半行糊成一片。
         * 这里按**实际文字块**再挡一道：和已画过的框相交就整条跳过（保留先到的
         * 那条）。只影响这一次绘制，不会从地名表里删名字。 */
        {
            uint16_t k;
            bool overlap = false;

            for (k = 0; k < drawn_num; k++) {
                if (label_area.x1 <= map_label_boxes[k].x2 &&
                    label_area.x2 >= map_label_boxes[k].x1 &&
                    label_area.y1 <= map_label_boxes[k].y2 &&
                    label_area.y2 >= map_label_boxes[k].y1) {
                    overlap = true;
                    break;
                }
            }
            if (overlap) {
                continue;
            }
            if (drawn_num < MAP_LABEL_DRAWN_MAX) {
                map_label_boxes[drawn_num].x1 = (int16_t)label_area.x1;
                map_label_boxes[drawn_num].y1 = (int16_t)label_area.y1;
                map_label_boxes[drawn_num].x2 = (int16_t)label_area.x2;
                map_label_boxes[drawn_num].y2 = (int16_t)label_area.y2;
                drawn_num++;
            }
        }

        if (labels[i].fresh || strip_num == 0) {
            /* 本帧新画到的 / 整帧重画：整框画一次，裁剪就限在框内（与 AC8117
             * map_preload_draw_labels 一致，不再上下放宽 —— 框高 57 已经够
             * 字形墨迹，再放宽只会把相邻名字的那一行也带进来）。 */
            lv_area_t clip = label_area;

            label_dsc.text = name;
            map_draw_box_text_clipped(&layer, &label_dsc, &label_area, clip);
        } else {
            /* 平移过来的：像素已经随重叠区拷好，只补画落在露出带内的那一段。
             * 整框重画会在旧字上再叠一次抗锯齿边（颜色变深）。 */
            int s;

            for (s = 0; s < strip_num; s++) {
                lv_area_t clip = label_area;

                if (clip.x1 < strips[s].x1) {
                    clip.x1 = strips[s].x1;
                }
                if (clip.y1 < strips[s].y1) {
                    clip.y1 = strips[s].y1;
                }
                if (clip.x2 > strips[s].x2) {
                    clip.x2 = strips[s].x2;
                }
                if (clip.y2 > strips[s].y2) {
                    clip.y2 = strips[s].y2;
                }
                if (clip.x1 > clip.x2 || clip.y1 > clip.y2) {
                    continue;
                }

                label_dsc.text = name;
                map_draw_box_text_clipped(&layer, &label_dsc, &label_area, clip);
            }
        }
    }

    lv_canvas_finish_layer(p_app_map->canvas, &layer);
}

#if 1
static void show_name_and_contour_new(app_map_t* p_app_map, double map_angle)
{
    // return;
    int map_index = 0;
    // return ;
    // test_0511_flag++;
    // if(trk_count<=1)
    // {
    // 	return ;
    // }
    // printf("TEST0203:show_name_and_contour_new! \n");
#if CANVAS_TEST_CONFIG
    return ;
#endif

    // int map_index= gps_map_info.show_index;

    for (int i = 0; i < MAP_BUILDING_COUNT_NEW; i++) {
        lv_obj_add_flag(p_app_map->building_name[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(p_app_map->poi_name[i], LV_OBJ_FLAG_HIDDEN);
    }

    lv_draw_rect_dsc_t rect_dsc;
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.bg_opa = LV_OPA_50;
    rect_dsc.border_width = 1;
    rect_dsc.border_opa = LV_OPA_COVER;
    rect_dsc.border_color = lv_color_black();




    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    // 检查字体是否正确初始化
    label_dsc.font = &lv_font_SourceH_16;//lvsf_get_font_from_size(FONT_SMALL);//&lv_font_SourceH_16;  // 确保这个字体已正确加载

    label_dsc.ofs_x = 0;
    label_dsc.ofs_y = 0;
    label_dsc.color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_bg_color = lv_color_make(0x00, 0x00, 0x00);

    memset(map_show_building_new, 0, sizeof(map_show_building_new));
    memset(map_show_poi_new, 0, sizeof(map_show_poi_new));
    memset(map_show_roads_new, 0, sizeof(map_show_roads_new));
    get_map_building_contour_new(map_show_building_new, map_show_roads_new, map_show_poi_new, map_index);

    // 竖直展示道路名字
    // extern mlp_map_module_t m_modules[8];
    // extern void shp_draw_roads_name_utf8_full_debug(mlp_map_module_t* pmodule,int map_index);
    // shp_draw_roads_name_utf8_full_debug(&m_modules[0],map_index);

    //不直接展示，先获取道路名称的字符范围和面积，再进行绘制
    int road_size = MAP_BUILDING_COUNT_NEW;
    int building_size = MAP_BUILDING_COUNT_NEW;
    int poi_size = MAP_BUILDING_COUNT_NEW;

    // 2. 定义保留标记数组（与原始数组长度一致）
    int building_keep[MAP_BUILDING_COUNT_NEW] = {0};
    int poi_keep[MAP_BUILDING_COUNT_NEW] = {0};
    int road_keep[MAP_BUILDING_COUNT_NEW] = {0};



    // printf("TEST0203:All_name_arry! \n");
    // for(int i = 0; i < MAP_BUILDING_COUNT_NEW;i++)
    // {
    // printf("Building=%s-[%d]-[%d,%d],[%d,%d] \n",i,
    // map_show_building_new[i].building_name,
    // map_show_building_new[i].building_text_region[0].x,
    // map_show_building_new[i].building_text_region[0].y,
    // map_show_building_new[i].building_text_region[1].x,
    // map_show_building_new[i].building_text_region[1].y
    // );
    // }
    // for(int i = 0; i < MAP_BUILDING_COUNT_NEW;i++)
    // {
    // 	// printf("POI=%s-[%d]-[%d,%d],[%d,%d] \n",i,
    // 	map_show_poi_new[i].building_name,
    // 	map_show_poi_new[i].building_text_region[0].x,
    // 	map_show_poi_new[i].building_text_region[0].y,
    // 	map_show_poi_new[i].building_text_region[1].x,
    // 	map_show_poi_new[i].building_text_region[1].y
    // 	);
    // }
    // for(int i = 0; i < MAP_BUILDING_COUNT_NEW;i++)
    // {
    // 	// printf("ROADS=%s-[%d]-[%d,%d],[%d,%d] \n",i,
    // 	map_show_poi_new[i].building_name,
    // 	map_show_poi_new[i].building_text_region[0].x,
    // 	map_show_poi_new[i].building_text_region[0].y,
    // 	map_show_poi_new[i].building_text_region[1].x,
    // 	map_show_poi_new[i].building_text_region[1].y
    // 	);
    // }


    // 3. 调用优化后的筛选函数（按循环顺序凑够 10 个）
    //int kept_count = cycle_filter_to_10_elements(map_show_building_new, building_size, building_keep,
    //                                             map_show_poi_new, poi_size, poi_keep,
    //                                             map_roads_new_new[map_index], road_size, road_keep);

    // for(int i = 0; i < MAP_BUILDING_COUNT_NEW;i++)
    // {
    // 	// printf("building_keep[%d]-[%d] \n",i,building_keep[i]);
    // }
    // for(int i = 0; i < MAP_BUILDING_COUNT_NEW;i++)
    // {
    // 	// printf("poi_keep[%d]-[%d] \n",i,poi_keep[i]);
    // }
    // for(int i = 0; i < MAP_BUILDING_COUNT_NEW;i++)
    // {
    // 	// printf("road_keep[%d]-[%d] \n",i,road_keep[i]);
    // }


    lv_point_t label_0 = {0, 0};
    lv_point_t label_1 = {0, 0};
    lv_point_t label_2 = {0, 0};
    lv_point_t label_3 = {0, 0};
    int building_name_show_num = 0;
    int poi_name_show_num = 0;
#if 0
    printf("TEST0618:map_show_label_num = %d \n", map_show_label_num);

    // 先展示原来还在的字符，不在的就不展示了
    for (int i = 0; i < map_show_label_num; i++) {
        printf("TEST0618: [%d] name='%s', coord=(%d,%d), is_there=%d\n",
               i,
               map_show_label[i].building_name,
               map_show_label[i].building_coord.x,
               map_show_label[i].building_coord.y,
               map_show_label[i].is_there);

        if (i < MAP_BUILDING_COUNT_NEW) {
            // 获取建筑物名
            char *name = map_show_label[i].building_name;
            int len = strlen(name);

            if (len <= 0) {
                continue;
            }
            int building_x = map_show_label[i].building_coord.x; // 最小x坐标
            int building_y = map_show_label[i].building_coord.y; // 最小y坐标

            printf("TEST0618: POI[%d] name='%s', building_x=%d, building_y=%d\n",
                   i, name, building_x, building_y);

            // 用独立字符串的的绘制方式
            bool see_flag = lv_obj_is_visible(p_app_map->poi_name[i]);
            lv_obj_clear_flag(p_app_map->poi_name[i], LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(p_app_map->poi_name[i], name);
            bool see_flag_1 = lv_obj_is_visible(p_app_map->poi_name[i]);

            printf("TEST0618:poi_name:see_flag-[%d,%d] \n", see_flag, see_flag_1);

            label_0.x = building_x;
            label_0.y = building_y;
            get_real_points(label_0, label_1, &label_2, &label_3, -map_angle);
            int lable_wdth = lv_obj_get_width(p_app_map->poi_name[i]);
            int lable_hght = lv_obj_get_height(p_app_map->poi_name[i]);
            label_2.x = label_2.x - lable_wdth / 2;
            label_2.y = label_2.y - lable_hght / 2;

            printf("TEST0618: POI[%d] after rotate: label_2=(%d,%d)\n", i, label_2.x, label_2.y);

            lv_obj_set_pos(p_app_map->poi_name[i], label_2.x, label_2.y);
            poi_name_show_num++;
        }

        if (i >= MAP_BUILDING_COUNT_NEW) {
            int idx = i - MAP_BUILDING_COUNT_NEW;  // idx 范围 0~9
            // 获取建筑物名
            char *name = map_show_label[i].building_name;
            int len = strlen(name);
            if (len <= 0) {
                continue;
            }
            int building_x = map_show_label[i].building_coord.x; // 最小x坐标
            int building_y = map_show_label[i].building_coord.y; // 最小y坐标

            printf("TEST0618: BUILDING[%d] name='%s', building_x=%d, building_y=%d\n",
                   idx, name, building_x, building_y);

            // 用独立字符串的的绘制方式
            bool see_flag = lv_obj_is_visible(p_app_map->building_name[i]);
            lv_obj_clear_flag(p_app_map->building_name[idx], LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(p_app_map->building_name[idx], name);
            bool see_flag_1 = lv_obj_is_visible(p_app_map->building_name[i]);
            printf("TEST0618:building_name:see_flag-[%d,%d] \n", see_flag, see_flag_1);

            label_0.x = building_x;
            label_0.y = building_y;
            get_real_points(label_0, label_1, &label_2, &label_3, -map_angle);
            int lable_wdth = lv_obj_get_width(p_app_map->building_name[i]);
            int lable_hght = lv_obj_get_height(p_app_map->building_name[i]);
            label_2.x = label_2.x - lable_wdth / 2;
            label_2.y = label_2.y - lable_hght / 2;

            printf("TEST0618: BUILDING[%d] after rotate: label_2=(%d,%d)\n", idx, label_2.x, label_2.y);

            lv_obj_set_pos(p_app_map->building_name[idx], label_2.x, label_2.y);
            building_name_show_num++;
        }
    }

    printf("TEST0618: === End of displaying existing labels ===\n");
#endif

    // 4. 输出结果并显示合法要素
    // // printf("Actually left kept_count = %d \n", kept_count);
    //display_kept_elements(map_show_building_new, building_size, building_keep,
    //                      map_show_poi_new, poi_size, poi_keep,
    //                      map_roads_new_new[map_index], road_size, road_keep);


    extern int cycle_filter_buildings_and_pois(gps_map_name_t buildings[], int building_size, int building_keep[],
            gps_map_name_t pois[], int poi_size, int poi_keep[]);
    cycle_filter_buildings_and_pois(map_show_building_new, building_size, building_keep, map_show_poi_new, poi_size, poi_keep);


    // printf("=== Start adding new POI labels ===\n");
    for (int i = poi_name_show_num; i < MAP_BUILDING_COUNT_NEW; i++) {
        bool see_flag = poi_name_show_num;//lv_obj_is_visible(p_app_map->poi_name[i]);

        // 获取建筑物名
        char *name = map_show_poi_new[i].building_name;
        int len = strlen(name);
        int keep_flag = poi_keep[i];

        // printf("SHOW_POI: i=%d, name='%s', len=%d, keep_flag=%d, map_show_label_num=%d, building_name_show_num=%d\n",
        // 		i, name, len, keep_flag, map_show_label_num, building_name_show_num);

        // 如果没有建筑物名，或者建筑物名太偏，则不予显示
        if (len <= 0 || map_show_poi_new[i].building_coord.x > CANVAS_W || (0 == keep_flag)) {
            // printf("  SKIP POI[%d]: len<=0=%d, x>CANVAS_W=%d, keep_flag=0=%d, see_flag=%d\n",
            // 		i, (len<=0), (map_show_poi_new[i].building_coord.x > CANVAS_W),
            // 		(0 == keep_flag), see_flag);
            continue;
        }

        if (map_show_label_num >= 20) {
            // printf("  STOP: map_show_label_num >= 20\n");
            break;
        }
#if 0
        // 解决重叠重名问题
        int jump_flag = 0;
        printf("  Checking duplicates for '%s'...\n", name);

        for (int j = 0; j < map_show_label_num; j++) {
            char *name_compare = map_show_label[j].building_name;
            if (0 == strcmp(name, name_compare)) {
                printf("    DUPLICATE name found at map_show_label[%d]: '%s'\n", j, name_compare);
                jump_flag = 1;
                break;
            }
        }

        // 检查坐标是否冲突
        if (!jump_flag) {
            extern int check_new_coordinate(gps_map_name_t arr[], int arr_size, gfx_point_t new_coord);
            int ret_tmp = check_new_coordinate(map_show_label, map_show_label_num, map_show_poi_new[i].building_coord);
            if (!ret_tmp) {
                printf("    COORDINATE conflict for '%s'\n", name);
                jump_flag = 1;
            }
        }

        if (jump_flag) {
            printf("  SKIP POI[%d]: duplicate or coordinate conflict\n", i);
            continue;
        }

        printf("  Adding POI[%d] to map_show_label[%d]\n", i, map_show_label_num);
#endif

        // printf("SHOW_POI:TEST____TEST_Over ! \n");
        int building_x = map_show_poi_new[i].building_text_region[0].x;
        int building_y = map_show_poi_new[i].building_text_region[0].y;

        building_x = map_show_poi_new[i].building_coord.x;
        building_y = map_show_poi_new[i].building_coord.y;

        if (0) { //map_show_label_num < 20)
            memcpy(&map_show_label[map_show_label_num], &map_show_poi_new[i], sizeof(map_show_poi_new[i]));
            map_show_label[map_show_label_num].is_there = true;
            // printf("    map_show_label[%d]='%s', is_there=true, coord=(%d,%d)\n",
            // 		map_show_label_num,
            // 		map_show_label[map_show_label_num].building_name,
            // 		map_show_label[map_show_label_num].building_coord.x,
            // 		map_show_label[map_show_label_num].building_coord.y);
            //map_show_label_num++;
        }

        // 用独立字符串的绘制方式
        lv_obj_clear_flag(p_app_map->poi_name[i], LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(p_app_map->poi_name[i], name);

        label_0.x = building_x;
        label_0.y = building_y;

        get_real_points(label_0, label_1, &label_2, &label_3, -map_angle);

        int lable_wdth = lv_obj_get_width(p_app_map->poi_name[i]);
        int lable_hght = lv_obj_get_height(p_app_map->poi_name[i]);
        label_2.x = label_2.x - lable_wdth / 2;
        label_2.y = label_2.y - lable_hght / 2;

        // printf("    Display POI[%d] at label_2=(%d,%d)\n", i, label_2.x, label_2.y);
        lv_obj_set_pos(p_app_map->poi_name[i], label_2.x, label_2.y);
    }

    // printf("=== End adding POI labels, map_show_label_num=%d ===\n", map_show_label_num);

    // printf("=== Start adding new BUILDING labels ===\n");
    for (int i = building_name_show_num; i < MAP_BUILDING_COUNT_NEW; i++) {
        bool see_flag = building_name_show_num;//lv_obj_is_visible(p_app_map->building_name[i]);

        // 获取建筑物名
        char *name = map_show_building_new[i].building_name;
        int len = strlen(name);
        int keep_flag = building_keep[i];

        // printf("SHOW_BUILDING: i=%d, name='%s', len=%d, keep_flag=%d, map_show_label_num=%d, poi_name_show_num=%d\n",
        // 		i, name, len, keep_flag, map_show_label_num, poi_name_show_num);

        // 如果没有建筑物名，或者建筑物名太偏，则不予显示
        if (len <= 0 || map_show_building_new[i].building_coord.x > CANVAS_W || (0 == keep_flag)) {
            // printf("  SKIP BUILDING[%d]: len<=0=%d, x>CANVAS_W=%d, keep_flag=0=%d, see_flag=%d\n",
            // 		i, (len<=0), (map_show_building_new[i].building_coord.x > CANVAS_W),
            // 		(0 == keep_flag), see_flag);
            continue;
        }

        if (map_show_label_num >= 20) {
            // printf("  STOP: map_show_label_num >= 20\n");
            break;
        }
#if 0
        // 解决重叠重名问题
        int jump_flag = 0;
        printf("  Checking duplicates for '%s'...\n", name);

        for (int j = 0; j < map_show_label_num; j++) {
            char *name_compare = map_show_label[j].building_name;
            if (0 == strcmp(name, name_compare)) {
                printf("    DUPLICATE name found at map_show_label[%d]: '%s'\n", j, name_compare);
                jump_flag = 1;
                break;
            }
        }

        // 检查坐标是否冲突
        if (!jump_flag) {
            extern int check_new_coordinate(gps_map_name_t arr[], int arr_size, gfx_point_t new_coord);
            int ret_tmp = check_new_coordinate(map_show_label, map_show_label_num, map_show_building_new[i].building_coord);
            if (!ret_tmp) {
                printf("    COORDINATE conflict for '%s'\n", name);
                jump_flag = 1;
            }
        }

        if (jump_flag) {
            printf("  SKIP BUILDING[%d]: duplicate or coordinate conflict\n", i);
            continue;
        }
#endif
        // printf("  Adding BUILDING[%d] to map_show_label[%d]\n", i, map_show_label_num);

        int building_x = map_show_building_new[i].building_text_region[0].x;
        int building_y = map_show_building_new[i].building_text_region[0].y;

        building_x = map_show_building_new[i].building_coord.x;
        building_y = map_show_building_new[i].building_coord.y;


        if (0) { //map_show_label_num < 20)
            map_show_label[map_show_label_num].is_there = true;
            memcpy(&map_show_label[map_show_label_num], &map_show_building_new[i], sizeof(map_show_label[i]));
            // printf("    map_show_label[%d]='%s', is_there=true, coord=(%d,%d)\n",
            // 		map_show_label_num,
            // 		map_show_label[map_show_label_num].building_name,
            // 		map_show_label[map_show_label_num].building_coord.x,
            // 		map_show_label[map_show_label_num].building_coord.y);
            // map_show_label_num++;
        }

        // 用独立字符串的绘制方式
        lv_obj_clear_flag(p_app_map->building_name[i], LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(p_app_map->building_name[i], name);

        label_0.x = building_x;
        label_0.y = building_y;


        get_real_points(label_0, label_1, &label_2, &label_3, -map_angle);

        int lable_wdth = lv_obj_get_width(p_app_map->building_name[i]);
        int lable_hght = lv_obj_get_height(p_app_map->building_name[i]);
        label_2.x = label_2.x - lable_wdth / 2;
        label_2.y = label_2.y - lable_hght / 2;

        // printf("    Display BUILDING[%d] at label_2=(%d,%d)\n", i, label_2.x, label_2.y);
        lv_obj_set_pos(p_app_map->building_name[i], label_2.x, label_2.y);
    }

    // printf("=== End adding BUILDING labels, final map_show_label_num=%d ===\n", map_show_label_num);
    // ============== 结束 ==============

}
#endif








// 显示导航箭头 - LVGL方式
void show_navigation_arrow(app_map_t *p_app_map, int nav_type)
{
    // printf("Show navigation arrow: %d\n", nav_type);

    if (!p_app_map) {
        printf("ERROR: app_map is NULL\n");
        return;
    }

    // 先隐藏所有箭头
    for (int i = 0; i < NAV_STATUS_TYPE_MAX; i++) {
        if (p_app_map->nav_arrows[i]) {
            lv_obj_add_flag(p_app_map->nav_arrows[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    // 如果类型是 NONE，直接返回
    if (-1 == nav_type) {
        return;
    }

    // 显示对应的箭头
    if (nav_type >= 0 && nav_type < NAV_STATUS_TYPE_MAX) {
        if (p_app_map->nav_arrows[nav_type]) {
            // printf("TEST0713:nav_typesad = %d \n",nav_type);
            lv_obj_clear_flag(p_app_map->nav_arrows[nav_type], LV_OBJ_FLAG_HIDDEN);

        }
    }
}



/**
 * 将提示类型转换为字符串描述
 */
static char *prompt_type_to_string(PromptType type)
{
    switch (type) {
    case PROMPT_NONE:
        return "无提示";
    case PROMPT_STRAIGHT:
        return "直行";
    case PROMPT_TURN_LEFT:
        return "左转";
    case PROMPT_TURN_RIGHT:
        return "右转";
    case PROMPT_SLIGHT_LEFT:
        return "稍左转";
    case PROMPT_SLIGHT_RIGHT:
        return "稍右转";
    case PROMPT_SHARP_LEFT:
        return "左急转";
    case PROMPT_SHARP_RIGHT:
        return "右急转";
    case PROMPT_U_TURN:
        return "掉头";
    case PROMPT_ARRIVAL:
        return "到达";
    case PROMPT_OFF_ROUTE:
        return "偏离路线";
    default:
        return "未知提示";
    }
}

/* 最近一次渲染到 nav_type_label 的提示类型；-1 表示还没更新过，保留初始占位文本 */
static int s_last_prompt_type = -1;

/*
 * 语言切换后重刷地图导航提示（dashboard_i18n.c 调用）。
 * 地图侧提示串目前只有中文（prompt_type_to_string），本函数先按已记住的
 * 提示类型重取一遍；后续接入多语言资源时，在这里按当前语言取串即可。
 */
void navi_apply_language_now(void)
{
    if (s_last_prompt_type < 0) {
        return;
    }

    if (p_app_map == NULL || p_app_map->nav_type_label == NULL ||
        !lv_obj_is_valid(p_app_map->nav_type_label)) {
        return;
    }

    lv_label_set_text(p_app_map->nav_type_label,
                      prompt_type_to_string((PromptType)s_last_prompt_type));
}

// 定时器
static lv_timer_t *map_timer_run = NULL;

static int map_angle_normalize_tenth_deg(int angle)
{
    angle %= 3600;
    if (angle < 0) {
        angle += 3600;
    }
    return angle;
}

/* 返回 from 到 to 的最短角度差，单位为 0.1°。 */
static int map_angle_delta_tenth_deg(int from, int to)
{
    int delta = map_angle_normalize_tenth_deg(to) -
                map_angle_normalize_tenth_deg(from);

    if (delta > 1800) {
        delta -= 3600;
    } else if (delta < -1800) {
        delta += 3600;
    }
    return delta;
}

/* One-second map UI performance summary.  Do not print inside every frame. */
enum map_perf_phase {
    MAP_PERF_GPS_SNAPSHOT = 0,
    MAP_PERF_GEOMETRY,
    /* Incremental single-buffer redraw when the canvas reaches an edge. */
    MAP_PERF_MAP_STITCH,
    MAP_PERF_STITCH_MOVE,
    MAP_PERF_STITCH_PROJECTION,
    MAP_PERF_STITCH_CLEAR,
    /* Pixel count, not milliseconds; used to correlate strip size and cost. */
    MAP_PERF_STITCH_EXPOSED_PIXELS,
    MAP_PERF_STITCH_LANDUSE,
    MAP_PERF_STITCH_ROADS,
    MAP_PERF_STITCH_POI,
    MAP_PERF_STITCH_LABELS,
    MAP_PERF_STITCH_ROUTE,
    /* Full map redraw through test_draw_map(). */
    MAP_PERF_TEST_DRAW_MAP,
    MAP_PERF_OVERLAY,
    MAP_PERF_NAVIGATION,
    MAP_PERF_INVALIDATE,
    /* Actual LVGL raster time for g_home_canvas, excluding DCU cache flush. */
    MAP_PERF_CANVAS_DRAW,
    /* Canvas image plus all of its child objects (map labels, POI labels). */
    MAP_PERF_CANVAS_TREE_DRAW,
    /* Complete active-screen object tree; excludes LVGL timers and DCU flush. */
    MAP_PERF_SCREEN_TREE_DRAW,
    MAP_PERF_CALLBACK_TOTAL,
    MAP_PERF_PHASE_MAX,
};

struct map_perf_stat {
    u32 total_ms;
    u32 max_ms;
    u32 count;
};

static struct map_perf_stat map_perf_stats[MAP_PERF_PHASE_MAX];
static u32 map_perf_time_lapse_hdl;
static u32 map_canvas_draw_begin_ms;
static u32 map_canvas_tree_draw_begin_ms;
static u32 map_screen_tree_draw_begin_ms;
static int map_stitch_last_buffer_offset_x;
static int map_stitch_last_buffer_offset_y;
static u32 map_stitch_last_exposed_pixels;
static u32 map_stitch_last_exposed_percent;

static void map_perf_record(enum map_perf_phase phase, u32 elapsed_ms)
{
    struct map_perf_stat *stat = &map_perf_stats[phase];

    stat->total_ms += elapsed_ms;
    stat->count++;
    if (elapsed_ms > stat->max_ms) {
        stat->max_ms = elapsed_ms;
    }
}

static u32 map_perf_average(enum map_perf_phase phase)
{
    const struct map_perf_stat *stat = &map_perf_stats[phase];

    return stat->count ? stat->total_ms / stat->count : 0;
}

/*
 * LV_EVENT_DRAW_MAIN_BEGIN/END 将该图像对象的实际绘制
 * 封装到 LVGL 的绘制缓冲区中。这与地图定时器是刻意分开的：
 * 它用于测量合成已准备好的画布（cbuf1）所需的开销。
 */
static void map_canvas_draw_perf_cb(lv_event_t *e)
{
    u32 now = sys_timer_get_ms();

    if (lv_event_get_code(e) == LV_EVENT_DRAW_MAIN_BEGIN) {
        map_canvas_draw_begin_ms = now;
    } else if (lv_event_get_code(e) == LV_EVENT_DRAW_MAIN_END) {
        map_perf_record(MAP_PERF_CANVAS_DRAW,
                        now - map_canvas_draw_begin_ms);
    }
}

/*
 * 只有在 LVGL 绘制完画布的子对象后，才会发送 DRAW_POST_END 信号。
 * 这会测量完整的地图对象树：画布图像 + 地图文本标签。
 */
static void map_canvas_tree_draw_perf_cb(lv_event_t *e)
{
    u32 now = sys_timer_get_ms();

    if (lv_event_get_code(e) == LV_EVENT_DRAW_MAIN_BEGIN) {
        map_canvas_tree_draw_begin_ms = now;
    } else if (lv_event_get_code(e) == LV_EVENT_DRAW_POST_END) {
        map_perf_record(MAP_PERF_CANVAS_TREE_DRAW,
                        now - map_canvas_tree_draw_begin_ms);
    }
}

/*
 * 屏幕的 POST_END 事件紧随当前活动屏幕上的所有子对象之后。它
 * 将整页对象的渲染与 LVGL 定时器的执行/调度区分开来。
 */
static void map_screen_tree_draw_perf_cb(lv_event_t *e)
{
    u32 now = sys_timer_get_ms();

    if (lv_event_get_code(e) == LV_EVENT_DRAW_MAIN_BEGIN) {
        map_screen_tree_draw_begin_ms = now;
    } else if (lv_event_get_code(e) == LV_EVENT_DRAW_POST_END) {
        map_perf_record(MAP_PERF_SCREEN_TREE_DRAW,
                        now - map_screen_tree_draw_begin_ms);
    }
}

/* 简易周期节流：距上次触发不足 ms 毫秒返回 false，否则更新时刻并返回 true。 */
static bool time_lapse(u32 *hdl, u32 ms)
{
    u32 now = sys_timer_get_ms();

    if (now - *hdl < ms) {
        return false;
    }
    *hdl = now;
    return true;
}

static void map_perf_report(void)
{
    if (!time_lapse(&map_perf_time_lapse_hdl, 1000)) {
        return;
    }

    /* The SDK dlog printf wrapper has a limited number of varargs. */
#if MAP_PRINTF_LESS
    printf("[MAP_PERF] cb a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_CALLBACK_TOTAL),
           map_perf_stats[MAP_PERF_CALLBACK_TOTAL].max_ms,
           map_perf_stats[MAP_PERF_CALLBACK_TOTAL].count);

    printf("[MAP_PERF] gps a/m=%u/%u, geo a/m=%u/%u\n",
           map_perf_average(MAP_PERF_GPS_SNAPSHOT),
           map_perf_stats[MAP_PERF_GPS_SNAPSHOT].max_ms,
           map_perf_average(MAP_PERF_GEOMETRY),
           map_perf_stats[MAP_PERF_GEOMETRY].max_ms);
    printf("[MAP_PERF] stitch a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_MAP_STITCH),
           map_perf_stats[MAP_PERF_MAP_STITCH].max_ms,
           map_perf_stats[MAP_PERF_MAP_STITCH].count);
    printf("[MAP_PERF] st move a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_STITCH_MOVE),
           map_perf_stats[MAP_PERF_STITCH_MOVE].max_ms,
           map_perf_stats[MAP_PERF_STITCH_MOVE].count);
    printf("[MAP_PERF] st proj a/m=%u/%u, clear a/m=%u/%u\n",
           map_perf_average(MAP_PERF_STITCH_PROJECTION),
           map_perf_stats[MAP_PERF_STITCH_PROJECTION].max_ms,
           map_perf_average(MAP_PERF_STITCH_CLEAR),
           map_perf_stats[MAP_PERF_STITCH_CLEAR].max_ms);
    printf("[MAP_PERF] st exposed avg=%u max=%u px n=%u\n",
           map_perf_average(MAP_PERF_STITCH_EXPOSED_PIXELS),
           map_perf_stats[MAP_PERF_STITCH_EXPOSED_PIXELS].max_ms,
           map_perf_stats[MAP_PERF_STITCH_EXPOSED_PIXELS].count);
#endif
    if (map_perf_stats[MAP_PERF_STITCH_EXPOSED_PIXELS].count) {
        printf("[MAP_PERF] st last buf=(%d,%d) exposed=%u px %u%%\n",
               map_stitch_last_buffer_offset_x,
               map_stitch_last_buffer_offset_y,
               map_stitch_last_exposed_pixels,
               map_stitch_last_exposed_percent);
    }
#if MAP_PRINTF_LESS
    printf("[MAP_PERF] st land a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_STITCH_LANDUSE),
           map_perf_stats[MAP_PERF_STITCH_LANDUSE].max_ms,
           map_perf_stats[MAP_PERF_STITCH_LANDUSE].count);
    printf("[MAP_PERF] st road a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_STITCH_ROADS),
           map_perf_stats[MAP_PERF_STITCH_ROADS].max_ms,
           map_perf_stats[MAP_PERF_STITCH_ROADS].count);
    printf("[MAP_PERF] st poi a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_STITCH_POI),
           map_perf_stats[MAP_PERF_STITCH_POI].max_ms,
           map_perf_stats[MAP_PERF_STITCH_POI].count);
    printf("[MAP_PERF] st label a/m=%u/%u, route a/m=%u/%u\n",
           map_perf_average(MAP_PERF_STITCH_LABELS),
           map_perf_stats[MAP_PERF_STITCH_LABELS].max_ms,
           map_perf_average(MAP_PERF_STITCH_ROUTE),
           map_perf_stats[MAP_PERF_STITCH_ROUTE].max_ms);
    printf("[MAP_PERF] redraw a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_TEST_DRAW_MAP),
           map_perf_stats[MAP_PERF_TEST_DRAW_MAP].max_ms,
           map_perf_stats[MAP_PERF_TEST_DRAW_MAP].count);
    printf("[MAP_PERF] overlay a/m=%u/%u, nav a/m=%u/%u\n",
           map_perf_average(MAP_PERF_OVERLAY),
           map_perf_stats[MAP_PERF_OVERLAY].max_ms,
           map_perf_average(MAP_PERF_NAVIGATION),
           map_perf_stats[MAP_PERF_NAVIGATION].max_ms);
    printf("[MAP_PERF] invalidate a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_INVALIDATE),
           map_perf_stats[MAP_PERF_INVALIDATE].max_ms,
           map_perf_stats[MAP_PERF_INVALIDATE].count);
    printf("[MAP_PERF] canvas a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_CANVAS_DRAW),
           map_perf_stats[MAP_PERF_CANVAS_DRAW].max_ms,
           map_perf_stats[MAP_PERF_CANVAS_DRAW].count);
    printf("[MAP_PERF] canvas_tree a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_CANVAS_TREE_DRAW),
           map_perf_stats[MAP_PERF_CANVAS_TREE_DRAW].max_ms,
           map_perf_stats[MAP_PERF_CANVAS_TREE_DRAW].count);
    printf("[MAP_PERF] screen_tree a/m=%u/%u n=%u\n",
           map_perf_average(MAP_PERF_SCREEN_TREE_DRAW),
           map_perf_stats[MAP_PERF_SCREEN_TREE_DRAW].max_ms,
           map_perf_stats[MAP_PERF_SCREEN_TREE_DRAW].count);
#endif
    memset(map_perf_stats, 0, sizeof(map_perf_stats));
}

/*
 * GPS 采样绝不能在 LVGL 任务中运行。缓慢的画布渲染会延迟
 * lv_timer_handler() 的执行，从而也会延迟 LVGL 定时器。请将
 * 最新的 GPS 坐标保存在这个小型生产者/消费者缓冲区中。
 *
 * 仅允许 map_timer_run_cb() 调用 lv_* API。gps_sample_task()
 * 故意不包含任何 LVGL 调用，因为 LVGL 并非线程安全。
 */
#define GPS_SAMPLE_TASK_NAME       "gps_sample"
#define GPS_SAMPLE_TASK_PRIO       26
#define GPS_SAMPLE_TASK_STACK_SIZE 512
#define GPS_SAMPLE_PERIOD_TICKS    2    /* OS_TICKS_PER_SEC 为 100，2 个节拍即 20 ms */
#define GPS_SAMPLE_PERIOD_MS       20U
#define MAP_UI_UPDATE_PERIOD_MS    10

static OS_MUTEX gps_sample_lock;
static bool gps_sample_lock_inited = false;
static int gps_sample_pid = 0;
static utl_geo_coord_t gps_sample_latest;
static uint32_t gps_sample_sequence = 0;
static bool gps_sample_valid = false;

extern void set_rotate_flag(int flag);

static void gps_sample_task(void *priv)
{
    (void)priv;

    while (!thread_kill_req()) {
        if (!map_simulated_gps_is_paused()) {
            utl_geo_coord_t sample = get_cur_gps();

            /* 将当前 GPS 坐标送入速度计算管线，并写入 gps_snapshot */
            map_gps_process(sample);

            os_mutex_pend(&gps_sample_lock, 0);
            gps_sample_latest = sample;
            gps_sample_sequence++;
            gps_sample_valid = true;
            os_mutex_post(&gps_sample_lock);

            /* 先发布当前插值位置，再推进到下一个采样位置，避免首点丢失。 */
            map_simulated_gps_advance(GPS_SAMPLE_PERIOD_MS);
        }

        os_time_dly(GPS_SAMPLE_PERIOD_TICKS);
    }
}

static bool gps_sample_get_latest(utl_geo_coord_t *sample, uint32_t *sequence)
{
    bool valid;

    os_mutex_pend(&gps_sample_lock, 0);
    valid = gps_sample_valid;
    if (valid) {
        *sample = gps_sample_latest;
        *sequence = gps_sample_sequence;
    }
    os_mutex_post(&gps_sample_lock);

    return valid;
}

static void gps_sample_start(void)
{
    int ret;

    if (gps_sample_pid) {
        return;
    }

    if (!gps_sample_lock_inited) {
        ret = os_mutex_create(&gps_sample_lock);
        if (ret != OS_NO_ERR) {
            printf("gps_sample: mutex create failed: %d\n", ret);
            return;
        }
        gps_sample_lock_inited = true;
    }

    ret = thread_fork(GPS_SAMPLE_TASK_NAME,
                      GPS_SAMPLE_TASK_PRIO,
                      GPS_SAMPLE_TASK_STACK_SIZE,
                      0,
                      &gps_sample_pid,
                      gps_sample_task,
                      NULL);
    if (ret != OS_NO_ERR) {
        printf("gps_sample: thread create failed: %d\n", ret);
        gps_sample_pid = 0;
    }
}

#if YADI_MAP_DOUBLE_BUFFER_PRELOAD
/*
 * 一个预加载工作线程与 LVGL 定时器共享两张不可变帧缓冲。工作线程仅写
 * back_index，LVGL 仅读 front_index。工作线程标记帧完成后才允许显示，
 * 因而 LVGL 不会扫描正在被 gfx_* 回调清除或绘制的缓冲区。
 */
typedef struct {
    lv_color_t *pixels;
    map_render_frame_info_t projection;
    bool valid;
    bool ready;
    /* 这一帧是怎么烘出来的，以及拼接帧自己的画布位移。present 时地名要按它处理：
     * 拼接帧的画布只是上一帧**平移**了 (offset_x, offset_y) 像素，地名坐标跟着平移
     * 就行，不该清空重建。必须随帧存，不能去读 map_preload_request —— 呈现的可能是
     * 更早排队的另一帧（worker 只保证 back 缓冲里的是最新完成的那一帧）。 */
    bool is_stitch;
    int offset_x;
    int offset_y;
    /* 本帧该显示的地名（画布坐标，已是旋转后的），worker 画完立刻抓好。 */
    map_frame_label_t labels[MAP_FRAME_LABEL_MAX];
    uint16_t label_count;
    /* 烘焙序号。单缓冲拖动期间用它保证"同一张帧的地名只补画一次"（§5.3）。 */
    uint32_t sequence;
} map_preload_frame_t;

typedef enum {
    MAP_PRELOAD_RENDER_FULL = 0,
    MAP_PRELOAD_RENDER_STITCH,
} map_preload_render_kind_t;

typedef struct {
    int buffer_index;
    utl_geo_coord_t center;
    int scale;
    int16_t heading_tenths;
    map_preload_render_kind_t kind;
    const lv_color_t *source_pixels;
    int offset_x;
    int offset_y;
    uint32_t sequence;
} map_preload_request_t;

/* 引擎内部用几张帧（开关键定义已提前到文件顶部的配置区，
 * 因为画布尺寸也要跟着它变，见 MAP_UI_CANVAS_WIDTH）。 */
#define MAP_PRELOAD_FRAME_COUNT   (MAP_PRELOAD_FRAME_DOUBLE ? 2 : 1)
static map_preload_frame_t map_preload_frames[MAP_PRELOAD_FRAME_COUNT];
static map_preload_request_t map_preload_request;
/* 路线独立于地图帧缓冲，避免条带拼接把已绘制的路线像素再次复制。
 * 两条线：未走过（蓝紫）+ 已走过（灰），线型逐字相同、只有颜色不同，
 * 按车辆在折线上的投影点切开，交界处共用切点所以不会断线。 */
static lv_obj_t *map_preload_route_overlay;   /* 未走过 */
static lv_obj_t *map_preload_route_walked;    /* 已走过 */
/* LVGL v9 的 lv_line_set_points() 接受 lv_point_precise_t，不是 v8 的 lv_point_t。 */
static lv_point_precise_t map_preload_route_points[LVGL_DRAW_LINE_NUM];
static uint16_t map_preload_route_count;      /* 0 = 没有路线 */
/* 顶点上限 + 1：切分后任一段最多「全部顶点 + 切口」个点。数组必须是静态的，
 * lv_line_set_points() 只保存指针、不拷贝。 */
#define MAP_ROUTE_OVERLAY_MAX_POINTS (LVGL_DRAW_LINE_NUM + 1)
static lv_point_precise_t map_preload_route_walked_points[MAP_ROUTE_OVERLAY_MAX_POINTS];
static lv_point_precise_t map_preload_route_remain_points[MAP_ROUTE_OVERLAY_MAX_POINTS];
/* 上一拍切分用的车辆位置：只挡「车没动、角也没动」的重复切分。 */
static lv_point_precise_t map_preload_route_vehicle;
static bool map_preload_route_vehicle_valid;
static OS_MUTEX map_preload_lock;
/* OS_SEM 是 uC/OS 的原位对象，不是不透明句柄。必须在此处保存完整对象：
 * 将 void * 变量传给 os_sem_create() 会使 uC/OS 覆盖该指针，随后把很小的
 * 数值（例如 0x2）当作信号量地址解引用。 */
static OS_SEM map_preload_sem;
static int map_preload_pid;
static bool map_preload_lock_ready;
static bool map_preload_sem_ready;
static bool map_preload_request_pending;
static bool map_preload_busy;
static bool map_preload_front_valid;
static bool map_preload_back_reusable = true;
static int map_preload_front_index;
/* 屏幕上这张帧的烘焙航向。单缓冲时 worker 会把同一张帧的 projection 覆盖成新帧的，
 * 读 frames[front].projection 拿到的是"正在烘的"而不是"正在显示的"航向 ——
 * 换帧动画/漂移计算会因此用错基准。参考实现专门存一份（s_front_heading_tenths）。 */
static int16_t map_front_heading_tenths;
static int map_preload_heading_tenths;
static bool map_preload_heading_valid;
static bool map_preload_need_full_frame;
static bool map_preload_force_present;
static uint32_t map_preload_sequence;

/* 另一张帧的下标：双缓冲是前台的另一张；单缓冲没有另一张，只有 0 号，
 * 于是 front == back == 0，所有"后台帧"的逻辑自然退化成"操作屏幕上这张"。
 * 所有跨帧代码都走这两个函数，不要直接写 index ^ 1。 */
static int map_preload_peer_index(int index)
{
#if MAP_PRELOAD_FRAME_DOUBLE
    return index ^ 1;
#else
    (void)index;
    return 0;
#endif
}

/* 后台（可写）帧下标。 */
static int map_preload_back_index(void)
{
    return map_preload_peer_index(map_preload_front_index);
}

/* ===== 每帧地名表的抓取（只允许在工作线程里调） =====
 * 调用时机必须是"这一帧刚画完、还没烘下一帧"，此时引擎缓存（map_building_new[]
 * 等）就是本帧的结果：整帧路径画之前清空过，拼接路径由 map_render_shift_label_caches()
 * 平移过再补进新露出的名字。抓完随帧保存，present 时不再碰引擎缓存。 */
static gps_map_name_t      map_cap_buildings[MAP_BUILDING_COUNT_NEW];
static gps_map_name_t      map_cap_pois[MAP_BUILDING_COUNT_NEW];
static gps_map_road_name_t map_cap_roads[MAP_BUILDING_COUNT_NEW];

extern void get_map_building_contour_new(gps_map_name_t *building,
        gps_map_road_name_t *roads,
        gps_map_name_t *poi, int index);

static bool map_frame_label_name_exists(const map_frame_label_t *list,
                                        uint16_t count, const char *name)
{
    uint16_t i;

    for (i = 0; i < count; i++) {
        if (strcmp(list[i].name, name) == 0) {
            return true;
        }
    }
    return false;
}

/* 两个名字框靠得太近就不收后一个：阈值与 check_new_coordinate() 同一组宏。 */
static bool map_frame_label_coord_conflict(const map_frame_label_t *list,
        uint16_t count, int x, int y)
{
    uint16_t i;

    for (i = 0; i < count; i++) {
        if (abs((int)list[i].x - x) <= NAME_FILTER_BOX_W &&
            abs((int)list[i].y - y) <= NAME_FILTER_BOX_H) {
            return true;
        }
    }
    return false;
}

/* 按 UTF-8 码点边界截断到 len-1 字节以内，保证不切半个汉字。 */
static void map_frame_label_name_copy(const char *src, char *dst, size_t len)
{
    size_t n = strlen(src);
    size_t cut;

    if (len == 0) {
        return;
    }
    if (n > len - 1) {
        n = len - 1;
        while (n > 0 && ((unsigned char)src[n] & 0xC0) == 0x80) {
            n--;
        }
    }
    cut = n;
    memcpy(dst, src, cut);
    dst[cut] = '\0';
}

/* 一条候选地名：有名、在画布内、不和已有的重名/压盖就收下。 */
static uint16_t map_frame_label_append(map_frame_label_t *out, uint16_t count,
                                       uint16_t max, const char *name,
                                       gfx_point_t coord, uint8_t fresh)
{
    if (count >= max || name == NULL || name[0] == '\0') {
        return count;
    }
    if (coord.x < 0 || coord.x > CANVAS_W || coord.y < 0 || coord.y > CANVAS_H) {
        return count;
    }
    if (map_frame_label_name_exists(out, count, name) ||
        map_frame_label_coord_conflict(out, count, coord.x, coord.y)) {
        return count;
    }

    out[count].x = (int16_t)coord.x;
    out[count].y = (int16_t)coord.y;
    out[count].fresh = fresh;
    map_frame_label_name_copy(name, out[count].name, sizeof(out[count].name));
    return (uint16_t)(count + 1);
}

/* 抓这一帧的地名表（只允许在 worker 里、这一帧刚画完时调用）。
 *
 * base/base_count：上一帧（前台帧）的表。拼接帧的画布内容只是**平移**了
 * (offset_x, offset_y) 像素，所以它的名字也跟着平移、移出画布的丢掉，fresh=0
 * （像素已经随重叠区拷过来了，这次只补露出带里的那一段）。
 * 整帧传 base=NULL、offset=0。
 *
 * 然后并入本帧引擎新画到的名字（fresh=1）。引擎缓存每帧都清空过（整帧在
 * map_render_heading_frame、拼接在 map_render_stitch_frame），所以这里读到的
 * 只可能是本帧露出带里的新名字。 */
static uint16_t map_preload_capture_labels(int offset_x, int offset_y,
        const map_frame_label_t *base,
        uint16_t base_count,
        map_frame_label_t *out, uint16_t max)
{
    uint16_t count = 0;
    int i;

    if (out == NULL || max == 0) {
        return 0;
    }

    /* 1. 上一帧的名字跟着画布一起平移。 */
    if (base != NULL) {
        for (i = 0; i < (int)base_count && count < max; i++) {
            int x = (int)base[i].x + offset_x;
            int y = (int)base[i].y + offset_y;

            if (x < 0 || x > CANVAS_W || y < 0 || y > CANVAS_H) {
                continue;
            }
            out[count] = base[i];
            out[count].x = (int16_t)x;
            out[count].y = (int16_t)y;
            out[count].fresh = 0;
            count++;
        }
    }

    /* 2. 本帧新画到的名字。 */
    get_map_building_contour_new(map_cap_buildings, map_cap_roads, map_cap_pois, 0);

    for (i = 0; i < MAP_BUILDING_COUNT_NEW && count < max; i++)
        count = map_frame_label_append(out, count, max,
                                       map_cap_buildings[i].building_name,
                                       map_cap_buildings[i].building_coord, 1);
    for (i = 0; i < MAP_BUILDING_COUNT_NEW && count < max; i++)
        count = map_frame_label_append(out, count, max,
                                       map_cap_pois[i].building_name,
                                       map_cap_pois[i].building_coord, 1);
    return count;
}

/* 兼容老的单缓冲拖动补画路径（YADI_MAP_SINGLE_BUF_STITCH_TEST，当前不编入）：
 * 先抓一份当前引擎缓存再画。 */
static void show_building_contour_from_cache(app_map_t *p_app_map,
        int shift_x, int shift_y)
{
    static map_frame_label_t tmp[MAP_FRAME_LABEL_MAX];
    uint16_t n = map_preload_capture_labels(0, 0, NULL, 0, tmp, MAP_FRAME_LABEL_MAX);

    show_building_contour(p_app_map, tmp, n, shift_x, shift_y);
}

static bool map_preload_full_use_draw_coord;
static utl_geo_coord_t map_preload_full_center;

/* ===== 整帧烘制期间的 GPS 冻结（用户要求："绘制整帧的前后应该冻结 gps 定时器"）
 *
 * 冻的是**采样来源**（gps_sample_task 里的 map_simulated_gps_*），不是那个 10ms 的
 * LVGL 定时器 —— 那个不能冻：整帧烘好后要靠它调 map_preload_present_ready() 换帧，
 * 冻住它就没人解冻了。采样冻住后每拍拿到的坐标不变，画布不再漂移，整帧换上来那一
 * 刻车辆就在原地，不会跳。
 *
 * 拼接帧不冻：拼接只是把旧帧往外延伸，车辆在旧帧里本来就一直在动，没有"换帧跳一下"
 * 的问题（而且拼接一次的耗时更长，冻住反而让画面僵住）。
 *
 * 只冻"我们自己冻的那一次"：拖动的按下会由用户冻住 GPS，那种冻结归用户（只有定位
 * 按钮能解），不能在这里顺手解开。 */
/* 0 = 烘整帧期间**不冻 GPS**：GPS 一直更新，只有箭头坐标先不落地；新帧上屏
 *      (present → map_canvas_place → map_nav_arrow_sync) 时箭头再跟上最新采样。
 * 1 = 烘整帧期间冻住采样（旧行为：换帧时车辆停在原地，不跳）。 */
#define MAP_GPS_FREEZE_ON_RENDER 1

/* 本模块是否持有这次冻结。为真才允许解冻。 */
static bool map_gps_frozen_by_bake;
/* 安全阀：整帧始终没呈现上来（worker 出错、反复被丢弃等）也不能一直冻着，
 * 超过这个拍数就放开，宁可跳一下也不能让地图停死。 */
#define MAP_GPS_BAKE_FREEZE_MAX_TICKS 600   /* 10ms/拍 ≈ 6s */
static uint16_t map_gps_bake_freeze_ticks;

static void map_bake_gps_freeze(void)
{
#if MAP_GPS_FREEZE_ON_RENDER
    if (map_simulated_gps_is_paused()) {
        return;    /* 已经是冻的（用户冻的），本模块不接管 */
    }
    map_simulated_gps_set_paused(true);
    map_gps_frozen_by_bake = true;
    map_gps_bake_freeze_ticks = 0;
    printf("[MAP_BAKE] gps frozen for full frame\n");
#endif
}

static void map_bake_gps_thaw(void)
{
    if (!map_gps_frozen_by_bake) {
        return;
    }
    map_gps_frozen_by_bake = false;
    map_simulated_gps_set_paused(false);
    printf("[MAP_BAKE] gps resumed\n");
}

#if MAP_NAV_DRAG_ENABLE

static volatile bool map_nav_pan_hold;
/* 平移保持期间画布按平移中心摆，不按车辆摆。 */
#define MAP_NAV_POS_COORD(c) (map_nav_pan_hold ? &map_nav_pan_center : (c))

#define MAP_NAV_DRAG_PAN_HOLD_OK (!map_nav_pan_hold)

/* 手指按在拖动层上（PRESSED 起，还没越过阈值也算）。只在 LVGL 线程读写，
 * 语义与理由见拖动那一段。 */
static bool map_nav_drag_holding;

/* 换帧闸：手指还在屏上、或上一次拖动的平移还挂着待办时，不让后台那帧换上来。
 * 少了"或"的右半边，一串拖动里每张过期中心的帧都会抢在被丢掉之前换上来 ——
 * 屏幕上就是"先闪回上一个拖动位置、再到最终位置"。 */
#define MAP_NAV_PRESENT_HOLD (map_nav_drag_holding || map_nav_pan_pending)
#else
#define MAP_NAV_POS_COORD(c) (c)
#define MAP_NAV_DRAG_PAN_HOLD_OK 1
#define MAP_NAV_PRESENT_HOLD 0
#endif

static uint32_t map_present_end_ms;

#define MAP_PRELOAD_TASK_NAME       "map_preload"

#define MAP_PRELOAD_TASK_PRIO       22
#define MAP_PRELOAD_TASK_STACK_SIZE 5120

static void map_preload_lock_take(void)
{
    os_mutex_pend(&map_preload_lock, 0);
}

static void map_preload_lock_give(void)
{
    os_mutex_post(&map_preload_lock);
}

/* 单缓冲的"视觉冻结窗口"：worker 正把新帧写进屏幕上那块画布（或已写完未扶正）。
 * 这段时间不能做任何改画面的动作（叠路线、落旋转角），否则会和半成品像素叠在
 * 一起。双缓冲永远返回 false —— 后台帧随便写，前台照常动。 */
static bool map_preload_visual_frozen(void)
{
#if MAP_PRELOAD_FRAME_DOUBLE
    return false;
#else
    bool frozen;

    map_preload_lock_take();
    /* request_pending 不能漏：请求已经交给信号量、但 worker 还没把 busy 置起来
     * 的那几毫秒里，画布马上就会被改写，这期间同样不能刷新（与参考实现一致）。 */
    frozen = map_preload_request_pending || map_preload_busy ||
             map_preload_frames[0].ready;
    map_preload_lock_give();
    return frozen;
#endif
}

/* 只有 LVGL 在 lv_canvas_set_buffer() 后完成一次绘制，旧前台缓冲才交给
 * 工作线程。这与参考工程的 DRAW_POST_END 所有权交接一致，避免异步显示
 * 刷新时观察到正被 gfx_clear() 复用的缓冲区。 */
static void map_preload_canvas_draw_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_DRAW_POST_END ||
        !map_preload_lock_ready) {
        return;
    }


    map_preload_lock_take();
    if (map_preload_front_valid) {
        map_preload_back_reusable = true;
#if MAP_PRINTF_LESS
        printf("[MAP_DBUF] draw-post-end: front=%d back=%d reusable\n",
               map_preload_front_index, map_preload_peer_index(map_preload_front_index));
#endif
    }
    map_preload_lock_give();
}

/* 航向用于为后台帧选择车头朝上的 CPU 坐标变换。不能使用 get_map_angle()：
 * 它是旧 LVGL 旋转用的私有角度，线段、首尾点和不同象限的零点并不一致。
 * 这里直接由当前路线段的经纬度向量计算标准方位角：正北为 0，顺时针增加。 */
static int map_preload_heading_get(const utl_geo_coord_t *coord)
{
    extern int32_t *nav_trk_buffer;
    extern int nav_trk_buffer_num;
    extern int findNearestSegmentIndex(int32_t *, int, float, float);
    int point_index;
    double lon1;
    double lat1;
    double lon2;
    double lat2;
    double east;
    double north;
    double bearing;

    if (coord == NULL || nav_trk_buffer == NULL || nav_trk_buffer_num < 4) {
        return map_preload_heading_valid ? map_preload_heading_tenths : 0;
    }

    point_index = findNearestSegmentIndex(nav_trk_buffer, nav_trk_buffer_num,
                                          (float)coord->longitude,
                                          (float)coord->latitude);
    if (point_index < 0) {
        return map_preload_heading_valid ? map_preload_heading_tenths : 0;
    }
    if (point_index > nav_trk_buffer_num - 4) {
        point_index = nav_trk_buffer_num - 4;
    }
    point_index &= ~1;

    lon1 = (double)nav_trk_buffer[point_index] / 1000000.0;
    lat1 = (double)nav_trk_buffer[point_index + 1] / 1000000.0;
    lon2 = (double)nav_trk_buffer[point_index + 2] / 1000000.0;
    lat2 = (double)nav_trk_buffer[point_index + 3] / 1000000.0;
    /* 经度在高纬度的实际长度要乘纬度余弦；否则斜向路线会随纬度发生角度误差。 */
    east = (lon2 - lon1) *
           cos((lat1 + lat2) * MAP_PRELOAD_PI / 360.0);
    north = lat2 - lat1;
    if (fabs(east) < 0.0000000001 && fabs(north) < 0.0000000001) {
        return map_preload_heading_valid ? map_preload_heading_tenths : 0;
    }

    bearing = atan2(east, north) * 180.0 / MAP_PRELOAD_PI;
    if (bearing < 0.0) {
        bearing += 360.0;
    }
    return map_angle_normalize_tenth_deg((int)lround(bearing * 10.0));
}

/* 更新最新航向。返回值只用于打印 —— **烘不烘整帧不在这里决定**：这里比的是
 * "本拍采样 vs 上一拍采样"，慢速持续转弯每拍只变几度，永远到不了阈值。真正的
 * 判据是"当前航向 vs 前台帧烘焙航向"的累计漂移，在 map_preload_update() 里
 * 按 MAP_NAV_TURN_ANIM_BAKE_TENTH_DEG 判。 */
static bool map_preload_heading_update(const utl_geo_coord_t *coord)
{
    int heading = map_preload_heading_get(coord);
    bool first_sample = !map_preload_heading_valid;
    bool changed = !first_sample &&
                   abs(map_angle_delta_tenth_deg(map_preload_heading_tenths,
                       heading)) >=
                   YADI_MAP_STITCH_ANGLE_THRESHOLD_TENTH_DEG;

    map_preload_heading_tenths = heading;
    map_preload_heading_valid = true;
    if (first_sample) {
        set_rotate_flag(0);
        printf("[MAP_DBUF] initial route-bearing=%d.%d deg\n",
               heading / 10, abs(heading % 10));
    } else if (changed) {
        printf("[MAP_DBUF] route-bearing=%d.%d deg (%.1f deg in one sample)\n",
               heading / 10, abs(heading % 10),
               (double)YADI_MAP_STITCH_ANGLE_THRESHOLD_TENTH_DEG / 10.0);
    }
    return changed;
}

/* 车辆箭头（p_app_map->cur_point）要踩在车辆脚下，而"脚下那个像素"是**算出来的**：
 * map_preload_coord_to_canvas() 用经纬度和**当前前台帧**的投影框(coord_min/max、
 * 烘帧航向、source 尺寸)算出车辆落在画布的哪个像素上。必须用前台帧、不能用全局的
 * m_coord_min/max 或实时变换开关读：后台正在烘的帧会改写后者，照着算会让箭头瞬间
 * 按新帧的坐标系落点，表现为"偶发钉在屏幕中心"（参考实现 app_map.c 的
 * map_navigation_marker_update() 也是这么做的，注释里写的就是这个现象）。
 * 所以这里存两样东西：
 *   - map_vehicle_canvas_x/y：车辆像素（画布坐标系，来自经纬度）；
 *   - map_nav_arrow_coord：车辆最后一拍 GPS 采样 —— 箭头每次重算都用它，
 *     拖动/平移期间 GPS 冻着，它就是"上一次 gps 定时器"的位置。
 * 屏幕位置 = 画布记账位置 + 车辆像素，由 map_nav_arrow_sync() 在**每次画布移动**
 * 时重算（map_canvas_place() 是画布位置的唯一出口：拖动跟手、换帧归位、每拍定位
 * 都走它）。于是拖动时箭头跟着画布一起走 —— 它钉在地图上的那个点不动，屏幕位置
 * 随之改变。要的就是这个：箭头是地图上车辆的那个点，不是屏幕中心的一个装饰。
 * 初值 = 画布中心：中性位 (0,-108) 下画布中心就是屏幕中心，也是箭头创建时的位置，
 * 这样首拍到来之前箭头也在正确的地方。 */
static int map_vehicle_canvas_x = CANVAS_W / 2;
static int map_vehicle_canvas_y = CANVAS_H / 2;
static utl_geo_coord_t map_nav_arrow_coord;   /* 车辆最后一次 GPS 采样 */
static bool map_nav_arrow_coord_valid;

static bool map_preload_coord_to_canvas(const map_render_frame_info_t *frame,
                                        const utl_geo_coord_t *coord,
                                        gfx_point_t *point)
{
    double lon_span;
    double lat_span;

    if (frame == NULL || coord == NULL || point == NULL) {
        return false;
    }

    lon_span = frame->coord_max.longitude - frame->coord_min.longitude;
    lat_span = frame->coord_max.latitude - frame->coord_min.latitude;
    if (lon_span <= 0.0 || lat_span <= 0.0) {
        return false;
    }

    int source_width = frame->source_width ? frame->source_width : CANVAS_W;
    int source_height = frame->source_height ? frame->source_height : CANVAS_H;
    double source_x = ((coord->longitude - frame->coord_min.longitude) *
                       source_width) / lon_span;
    double source_y = source_height -
                      ((coord->latitude - frame->coord_min.latitude) *
                       source_height) / lat_span;

    if (frame->heading_tenths == 0) {
        point->x = (int)(source_x + 0.5);
        point->y = (int)(source_y + 0.5);
    } else {
        /* 与 map_render_heading_frame() 使用同一标准方位角变换。这里也必须
         * 取反；否则图元已对准正北，而前台平移会在任意斜角重新产生偏差。 */
        int transform_angle_tenths =
            (3600 - frame->heading_tenths) % 3600;
        double angle = (double)transform_angle_tenths * MAP_PRELOAD_PI / 1800.0;
        double sin_a = sin(angle);
        double cos_a = cos(angle);
        double x = source_x - (double)source_width / 2.0;
        double y = source_y - (double)source_height / 2.0;

        point->x = (int)lround(cos_a * x - sin_a * y + CANVAS_W / 2.0);
        point->y = (int)lround(sin_a * x + cos_a * y + CANVAS_H / 2.0);
    }
    return true;
}

/* map_preload_coord_to_canvas() 的逆：画布坐标 -> 经纬度。
 * 只给拼接中心吸附用，见 map_preload_queue_stitch()。 */
static bool map_preload_canvas_to_coord(const map_render_frame_info_t *frame,
                                        const gfx_point_t *point,
                                        utl_geo_coord_t *coord)
{
    double lon_span;
    double lat_span;
    int source_width;
    int source_height;
    double source_x;
    double source_y;

    if (frame == NULL || point == NULL || coord == NULL) {
        return false;
    }

    lon_span = frame->coord_max.longitude - frame->coord_min.longitude;
    lat_span = frame->coord_max.latitude - frame->coord_min.latitude;
    if (lon_span <= 0.0 || lat_span <= 0.0) {
        return false;
    }

    source_width = frame->source_width ? frame->source_width : CANVAS_W;
    source_height = frame->source_height ? frame->source_height : CANVAS_H;

    if (frame->heading_tenths == 0) {
        source_x = (double)point->x;
        source_y = (double)point->y;
    } else {
        /* 正变换是绕画布中心转 angle，逆变换就是同一个角的转置矩阵。 */
        int transform_angle_tenths =
            (3600 - frame->heading_tenths) % 3600;
        double angle = (double)transform_angle_tenths * MAP_PRELOAD_PI / 1800.0;
        double sin_a = sin(angle);
        double cos_a = cos(angle);
        double x = (double)point->x - (double)CANVAS_W / 2.0;
        double y = (double)point->y - (double)CANVAS_H / 2.0;

        source_x = cos_a * x + sin_a * y + (double)source_width / 2.0;
        source_y = -sin_a * x + cos_a * y + (double)source_height / 2.0;
    }

    coord->longitude = frame->coord_min.longitude +
                       source_x * lon_span / (double)source_width;
    /* 正变换里 source_y 是自上而下、纬度是自下而上，这里要反过来。 */
    coord->latitude = frame->coord_min.latitude +
                      ((double)source_height - source_y) * lat_span /
                      (double)source_height;
    return true;
}

/* allow_out_of_screen：平移保持期间传 true，跳过下面的钳位。
 * 理由：这时 coord 传进来的是平移中心，desired 算出来**正好等于手指松开时画布
 * 所在的位置**，钳位只会把它按回去 —— 而横向钳位是 [0,0]（min_x = SCREEN_W -
 * CANVAS_W = 0），等于把整段横向平移当场抹平，看起来就是"松手回弹到屏幕中心、
 * 没拖动"。免钳位之后画布就停在手指离开的地方，等平移帧渲好再无缝换过去，
 * 不需要另外记住拖动位置。 */
static void map_preload_canvas_position(const map_render_frame_info_t *frame,
                                        const utl_geo_coord_t *coord,
                                        int heading_tenths,
                                        int *x, int *y, bool *near_edge,
                                        bool *at_hard_edge,
                                        bool allow_out_of_screen)
{
    gfx_point_t point;
    int min_x = SCREEN_W - CANVAS_W;
    int min_y = SCREEN_H - CANVAS_H;
    int desired_x;
    int desired_y;
    bool has_horizontal_margin = CANVAS_W > SCREEN_W;

    (void)heading_tenths;

    *near_edge = false;
    *at_hard_edge = false;
    if (!map_preload_coord_to_canvas(frame, coord, &point)) {
        *x = min_x / 2;
        *y = min_y / 2;
        return;
    }

    /* 车辆像素（箭头要踩的那个点）不在这里记：本函数收到的 coord 不一定是车辆 ——
     * 平移保持期间调用点传的是 MAP_NAV_POS_COORD()，也就是**平移中心**。箭头自己的
     * 坐标由 map_nav_arrow_sync() 用车辆采样算，见那里的说明。 */

    /* 注意画布位置与车辆像素是两件事：画布位置会被钳位(行程尽头、露出带)，钳住时
     * 车辆在屏幕上就偏离视口中心了，而箭头仍要踩在车辆脚下，所以箭头那边必须用
     * 未钳位的 point，不能用 SCREEN/2 - x 反推。 */
    desired_x = SCREEN_W / 2 - point.x;
    desired_y = SCREEN_H / 2 - point.y;
    *at_hard_edge = (has_horizontal_margin &&
                     (desired_x >= 0 || desired_x <= min_x)) ||
                    desired_y >= 0 || desired_y <= min_y;
    *near_edge = (has_horizontal_margin &&
                  (desired_x >= -MAP_PRELOAD_MARGIN_X ||
                   desired_x <= min_x + MAP_PRELOAD_MARGIN_X)) ||
                 desired_y >= -MAP_PRELOAD_MARGIN_Y ||
                 desired_y <= min_y + MAP_PRELOAD_MARGIN_Y;

    if (allow_out_of_screen) {
        /* 平移保持：不钳位，画布就停在手指松开的地方。见函数头的说明。
         * 下面那段"内缩 1 像素"的理由只跟车辆居中的正常路径有关，这里也用不上：
         * 平移期间画布外围露的是父对象背景，用户已明确接受。 */
        *x = desired_x;
        *y = desired_y;
        return;
    }

    if (desired_x > 0) {
        desired_x = 0;
    } else if (desired_x < min_x) {
        desired_x = min_x;
    }
    /* 画布第 0 行和第 CANVAS_H-1 行永远画不到：gfx_map_frame_transform_point()
     * 把每个顶点夹在 [1, gfx_wdth-2] x [1, gfx_hght-2](gfx_port.c)，因为预编译的
     * draw_hline 会往扫描线上下各补 1 像素抗锯齿，越界会踩坏 PSRAM 堆块头。
     * 结果就是画布最外一圈永远是清屏色。
     *
     * 第 0 行只在 desired_y == 0 时露进屏幕、第 CANVAS_H-1 行只在 desired_y 触底时
     * 露进来，两者都出现在画布推到行程尽头的时刻 —— 看起来就跟"拼接几次之后屏幕
     * 上多出一条横贯全屏的细线"一样。整帧绘制时画布居中(desired_y = -108)，
     * 这两行都在屏幕外，所以不出现。
     *
     * 把纵向行程内缩 1 像素，让这一圈始终留在屏幕外。代价是地图在最边上的行程
     * 少 1 像素，肉眼不可见。横向不缩：CANVAS_W == SCREEN_W，第 0/1023 列就是
     * 屏幕最左/最右列，缩不掉。 */
    if (desired_y > -1) {
        desired_y = -1;
    } else if (desired_y < min_y + 1) {
        desired_y = min_y + 1;
    }

    *x = desired_x;
    *x = desired_x;
    *y = desired_y;
}

static void map_preload_worker(void *priv)
{
    (void)priv;

    while (!thread_kill_req()) {
        map_preload_request_t request;
        map_render_frame_info_t projection;
        bool render_ok;

        os_sem_pend(&map_preload_sem, 0);
        if (thread_kill_req()) {
            break;
        }

        map_preload_lock_take();
        if (!map_preload_request_pending) {
            map_preload_lock_give();
            continue;
        }
        request = map_preload_request;
        map_preload_request_pending = false;
        /* 版本标记也在这里打一次：log 若从页面创建之后才开始抓，
         * 初始化那行 [MAP_BUILD] 会丢，靠这行确认固件版本。 */
        {
            static bool build_tag_done;

            if (!build_tag_done) {
                build_tag_done = true;
                printf("[MAP_BUILD] gfx-fill v26 canvas=%dx%d double=%d aet=%d\n",
                       (int)MAP_CANVAS_WIDTH, (int)MAP_CANVAS_HEIGHT,
                       (int)MAP_PRELOAD_FRAME_DOUBLE, (int)GFX_FILL_AET_ENABLE);
            }
        }
        map_preload_busy = true;
        map_preload_lock_give();

        printf("[MAP_DBUF] worker begin seq=%u kind=%s heading=%d.%d front=%d back=%d dx=%d dy=%d\n",
               (unsigned int)request.sequence,
               request.kind == MAP_PRELOAD_RENDER_STITCH ? "stitch" : "full",
               request.heading_tenths / 10, abs(request.heading_tenths % 10),
               map_preload_peer_index(request.buffer_index), request.buffer_index,
               request.offset_x, request.offset_y);
        lv_color_t *render_target = map_preload_frames[request.buffer_index].pixels;


        if (request.kind == MAP_PRELOAD_RENDER_STITCH) {
            printf("map_render_stitch_frame\n");
            render_ok = map_render_stitch_frame(render_target, request.source_pixels,
                                                CANVAS_W, CANVAS_H, &request.center, request.scale, request.heading_tenths,
                                                request.offset_x, request.offset_y, &projection);
        } else {
            render_ok = map_render_heading_frame(
                            render_target, CANVAS_W, CANVAS_H, &request.center, request.scale,
                            request.heading_tenths, &projection);
        }

        /* CPU 把这一帧写进了 **cache 别名**（malloc_psram 拿到的是 0x14 窗口），
         * 而合成/显示那条链路（GPU/DSI）读的是 PSRAM 里的物理内容、不经过
         * CPU 的 32KB D-cache。不把脏行回写下去，GPU 就只能看到"这部分还是上一帧"
         * 的像素 —— 屏幕上表现为某些区域内容陈旧/错位/像重影（地名尤其明显，
         * 因为字的笔画密），而刷几步之后 cache 被挤出去又"自己好了"。
         * 整帧写完后统一回写一次，保证这一帧是完整的。 */
#if !MAP_FRAME_USE_NOCACHE_ALIAS
        psram_flush_cache((void *)render_target,
                          (u32)CANVAS_W * (u32)CANVAS_H * 2U);
#endif

        map_preload_lock_take();
        map_preload_busy = false;
        if (render_ok) {
            /* 地名表必须在这里抓：本帧刚画完，引擎缓存就是这一帧的结果。
             * 抓到帧里之后，GUI 线程换帧时只读这份表，不会再和下一帧的
             * 缓存平移/清空抢数据。
             * 拼接帧还要把上一帧（前台帧）的表按平移量并进来 —— 那部分像素
             * 是随重叠区拷过来的，标记 fresh=0，绘制时只补露出带里的那一段。 */
            {
                const map_frame_label_t *base = NULL;
                uint16_t base_count = 0;
                int shift_x = 0;
                int shift_y = 0;

                if (request.kind == MAP_PRELOAD_RENDER_STITCH) {
                    int peer = map_preload_peer_index(request.buffer_index);

                    base = map_preload_frames[peer].labels;
                    base_count = map_preload_frames[peer].label_count;
                    shift_x = request.offset_x;
                    shift_y = request.offset_y;
                }

                map_preload_frames[request.buffer_index].label_count =
                    map_preload_capture_labels(shift_x, shift_y, base, base_count,
                                               map_preload_frames[request.buffer_index].labels,
                                               MAP_FRAME_LABEL_MAX);
            }
            map_preload_frames[request.buffer_index].projection = projection;
            map_preload_frames[request.buffer_index].valid = true;
            /* 序号必须在 ready 之前写：LVGL 线程看到 ready 就会拿它判断补画。 */
            map_preload_frames[request.buffer_index].sequence = request.sequence;
            map_preload_frames[request.buffer_index].ready = true;
            /* 每次成功烘焙都整组覆盖：整帧会把上一轮的拼接标记清掉。 */
            map_preload_frames[request.buffer_index].is_stitch =
                (request.kind == MAP_PRELOAD_RENDER_STITCH);
            map_preload_frames[request.buffer_index].offset_x = request.offset_x;
            map_preload_frames[request.buffer_index].offset_y = request.offset_y;
        }
        map_preload_lock_give();

        if (render_ok) {
            printf("[MAP_DBUF] worker ready seq=%u back=%d\n\n",
                   (unsigned int)request.sequence, request.buffer_index);
        } else {
            printf("[MAP_PRELOAD] render request failed\n");
        }
    }
}

static bool map_preload_start(void)
{
    int ret;

    if (map_preload_pid) {
        return true;
    }
    if (!map_preload_lock_ready) {
        ret = os_mutex_create(&map_preload_lock);
        if (ret != OS_NO_ERR)

        {
            printf("[MAP_PRELOAD] mutex create failed: %d\n", ret);
            return false;
        }
        map_preload_lock_ready = true;
    }
    if (!map_preload_sem_ready) {
        ret = os_sem_create(&map_preload_sem, 0);
        if (ret != OS_NO_ERR) {
            printf("[MAP_PRELOAD] semaphore create failed: %d\n", ret);
            return false;
        }
        map_preload_sem_ready = true;
    }

    ret = thread_fork(MAP_PRELOAD_TASK_NAME, MAP_PRELOAD_TASK_PRIO,
                      MAP_PRELOAD_TASK_STACK_SIZE, 0, &map_preload_pid,
                      map_preload_worker, NULL);
    if (ret != OS_NO_ERR) {
        printf("[MAP_PRELOAD] task create failed: %d\n", ret);
        map_preload_pid = 0;
        return false;
    }
    return true;
}

/* 画布摆位定义在文件后面（烘帧队列要用，这里先声明）。 */
static int map_canvas_pos_x;
static int map_canvas_pos_y;
static void map_canvas_place(int x, int y);

static bool map_preload_queue(const utl_geo_coord_t *center,
                              map_preload_render_kind_t kind,
                              const lv_color_t *source_pixels,
                              int offset_x, int offset_y,
                              int16_t heading_tenths)
{
    int back_index;

    if (center == NULL || !map_preload_start()) {
        return false;
    }
    if (kind == MAP_PRELOAD_RENDER_STITCH &&
        (source_pixels == NULL || (offset_x == 0 && offset_y == 0) ||
         abs(offset_x) >= CANVAS_W || abs(offset_y) >= CANVAS_H)) {
        return false;
    }

    map_preload_lock_take();
    back_index = map_preload_back_index();
    if (map_preload_request_pending || map_preload_busy ||
        map_preload_frames[back_index].ready) {
        map_preload_lock_give();
        return false;
    }
    if (map_preload_front_valid && !map_preload_back_reusable) {
        map_preload_lock_give();
        return false;
    }
    map_preload_request.buffer_index = back_index;
    map_preload_request.center = *center;
    map_preload_request.scale = scale_count;
    map_preload_request.heading_tenths = heading_tenths;
    map_preload_request.kind = kind;
    map_preload_request.source_pixels = source_pixels;
    map_preload_request.offset_x = offset_x;
    map_preload_request.offset_y = offset_y;
    map_preload_request.sequence = ++map_preload_sequence;
    map_preload_request_pending = true;
    map_preload_lock_give();

#if !MAP_PRELOAD_FRAME_DOUBLE
    /* worker 接下来写的就是屏幕上这块画布，post 之后可能立刻开写。
     * 本拍结尾的刷新会拿"新像素 + 旧位置/旧旋转角"合成，出现撕裂或半成品。
     * 先把当前画面刷出去，屏幕停在旧画面上。必须在 post **之前**。 */
    lv_refr_now(NULL);
    extern void lv_jlgpu_run_disp_drain(void);
    lv_jlgpu_run_disp_drain();
#endif

    os_sem_post(&map_preload_sem);
    printf("[MAP_DBUF] queue seq=%u kind=%s front=%d back=%d dx=%d dy=%d\n",
           (unsigned int)map_preload_sequence,
           kind == MAP_PRELOAD_RENDER_STITCH ? "stitch" : "full",
           map_preload_front_index, back_index, offset_x, offset_y);
    return true;
}

static bool map_preload_queue_full(const utl_geo_coord_t *center,
                                   int16_t heading_tenths)
{
    bool ok = map_preload_queue(center, MAP_PRELOAD_RENDER_FULL, NULL, 0, 0,
                                heading_tenths);
#if !MAP_PRELOAD_FRAME_DOUBLE
    /* 单缓冲：整帧烘制期间**停下**，烘完、换上屏再继续走。
     * 不只走 need_full 那条路（贴边重烘、松手平移也调这里），所以冻结放在
     * 这里统一做；解冻在 present_ready()。双缓冲后台烘，不冻。 */
    if (ok) {
        map_bake_gps_freeze();
    }
#endif
    return ok;
}

/* 烘好但还没上屏的后帧已经过期（拐弯改了航向，或用户又拖了一次、中心变了）。
 * 该帧尚未显示，可以丢弃，并立即复用其后台缓冲区烘新内容。
 * 不丢的话有两重代价：map_preload_queue() 的 ready 闸会把新请求一直拒到重试
 * 超时；而只要 force_present 还挂着，它就会被先换上来（闪一下旧内容）。
 * 只在 worker 空闲时能丢 —— 正在烘的那张碰不到，那种情况由调用点重试。 */
static void map_preload_discard_ready_back(const char *reason)
{
#if !MAP_PRELOAD_FRAME_DOUBLE
    /* 单缓冲没有"后台那张"可丢：像素已经写进屏幕那块，丢掉 ready 会让这一帧
     * 永远等不到扶正。过期帧由紧接着的排队覆盖即可。 */
    (void)reason;
#else
    int back_index;

    map_preload_lock_take();
    back_index = map_preload_back_index();
    if (!map_preload_busy && !map_preload_request_pending &&
        map_preload_frames[back_index].ready) {
        map_preload_frames[back_index].ready = false;
        map_preload_frames[back_index].valid = false;
        printf("[MAP_DBUF] discard stale back=%d before %s\n",
               back_index, reason);
    }
    map_preload_lock_give();
#endif
}

static bool map_preload_queue_stitch(const utl_geo_coord_t *center,
                                     const map_render_frame_info_t *frame)
{
#if !MAP_PRELOAD_FRAME_DOUBLE
    /* 单缓冲 target == source，重叠区自己拷自己没有任何意义（引擎也会拒）。
     * 直接拒掉，调用点"先试拼接、失败退整帧"的写法自然退回整帧。 */
    (void)center;
    (void)frame;
    return false;
#endif
    gfx_point_t point;
    int offset_x;
    int offset_y;
    const lv_color_t *source;
    const utl_geo_coord_t *render_center = center;
#if MAP_PRELOAD_STITCH_SNAP_CENTER
    utl_geo_coord_t snapped;
#endif

    if (center == NULL || frame == NULL || map_preload_route_overlay == NULL ||
        !map_preload_coord_to_canvas(frame, center, &point)) {
        return false;
    }

#if MAP_PRELOAD_STITCH_OFFSET_X
    offset_x = CANVAS_W / 2 - point.x;
#else
    offset_x = CANVAS_W > SCREEN_W ? CANVAS_W / 2 - point.x : 0;
#endif
    offset_y = CANVAS_H / 2 - point.y;

    map_preload_lock_take();
    source = map_preload_frames[map_preload_front_index].pixels;
    map_preload_lock_give();
    return map_preload_queue(render_center, MAP_PRELOAD_RENDER_STITCH, source,
                             offset_x, offset_y, frame->heading_tenths);
}

static int map_canvas_pos_x;
static int map_canvas_pos_y;

/* 转弯动画的记账量(定义在下面"转弯平滑旋转动画"一段)。 */
static int32_t map_turn_anim_applied_tenth;
static int32_t map_turn_anim_pivot_x = CANVAS_W / 2;
static int32_t map_turn_anim_pivot_y = CANVAS_H / 2;

static void map_nav_arrow_place(void)
{
    lv_obj_t *arrow = (p_app_map != NULL) ? p_app_map->cur_point : NULL;
    int32_t x;
    int32_t y;

    if (arrow == NULL) {
        return;
    }

    x = map_vehicle_canvas_x - MAP_NAV_ARROW_SIZE / 2;
    y = map_vehicle_canvas_y - MAP_NAV_ARROW_SIZE / 2;

    if (x < 0) {
        x = 0;
    } else if (x > CANVAS_W - MAP_NAV_ARROW_SIZE) {
        x = CANVAS_W - MAP_NAV_ARROW_SIZE;
    }

    if (y < 0) {
        y = 0;
    } else if (y > CANVAS_H - MAP_NAV_ARROW_SIZE) {
        y = CANVAS_H - MAP_NAV_ARROW_SIZE;
    }

    lv_obj_set_pos(arrow, map_canvas_pos_x + x, map_canvas_pos_y + y);
}

#if MAP_NAV_TURN_ANIM_ENABLE
/* 转弯旋转动画是否正在推进（定义在下面的"转弯平滑旋转动画"一节）。声明放这里，
 * 因为 map_nav_arrow_sync() 要问它（动画期间箭头钉住不动，见那里的说明）。 */
static bool map_turn_anim_is_active(void);
#endif

/* 车辆采样 → 前台帧画布坐标。投影框取前台帧（lock 之下拷一份），理由见
 * map_vehicle_canvas_x 那里的说明。 */
static bool map_nav_arrow_project_canvas(gfx_point_t *out)
{
    map_render_frame_info_t frame;

    if (!map_nav_arrow_coord_valid) {
        return false;
    }

    map_preload_lock_take();
    frame = map_preload_frames[map_preload_front_index].projection;
    map_preload_lock_give();

    return map_preload_coord_to_canvas(&frame, &map_nav_arrow_coord, out);
}

#if MAP_NAV_ARROW_HOLD_ENABLE
/* 拐弯期间箭头冻结的开关与时间戳，见"拐弯期间箭头冻结"一节。 */
static bool     map_nav_arrow_hold;
static uint32_t map_nav_arrow_hold_ms;
#endif

/* 手指正在拖画布。拖动本身已经把整块画布 invalidate 了，箭头再跟着摆不会多损；
 * 而**非拖动**的每拍摆箭头会在单缓冲烘帧窗口里反复 invalidate 箭头那一小块，
 * 屏幕就会拿半成品像素去合成 —— 显示上就是箭头上方/旁边的地名被抹掉半截、
 * 糊成一片。所以冻帧窗口里箭头照旧冻住（画完一帧再跟上），只有拖动时放行。 */
static bool map_nav_arrow_follow_drag;

/* 重算车辆像素并摆放箭头。画布一动就调一次，见 map_nav_arrow_place() 的说明。
 *
 * 用的是**车辆自己的**采样坐标 map_nav_arrow_coord，不能用外面传进
 * map_preload_canvas_position() 的那个 coord —— 平移保持期间那边传的是
 * MAP_NAV_POS_COORD() 也就是平移中心，照着摆会把箭头放到屏幕中间的平移中心上。 */
static void map_nav_arrow_sync(void)
{
    gfx_point_t point;

    /* 车辆画布坐标**每拍都更新，不受下面的冻结闸门影响**。
     * 它不只喂箭头：路线灰/蓝分界点(map_preload_route_overlay_sync() ->
     * map_route_vehicle_rotated())也读它，冻结掉的话灰段会卡在拐点上不动。
     * 冻结只该冻"箭头这个控件摆在哪"，不该冻"车在地图上的哪儿"。 */
    if (map_nav_arrow_project_canvas(&point)) {
        map_vehicle_canvas_x = point.x;
        map_vehicle_canvas_y = point.y;
    }

#if !MAP_PRELOAD_FRAME_DOUBLE
    /* 单缓冲烘帧窗口：GPS 照常更新（上面的车辆坐标每拍都在算），但**箭头控件先
     * 不落地**。理由不只是"看起来一致"：摆箭头会 invalidate 它那块区域，屏幕
     * 就会从正在被重写的画布位图里重新合成 —— 箭头附近的地名被抹掉半截、
     * 糊成一片（照片里"联洲大厦""软件大厦"那种）。这一帧上屏后 present 会再
     * sync 一次，箭头那时跟上最新采样。
     * 拖动例外：手指在挪画布，箭头必须跟着走，否则会和车脱开。 */
    if (map_preload_visual_frozen() && !map_nav_arrow_follow_drag) {
        return;
    }
#endif

#if MAP_NAV_TURN_ANIM_ENABLE
    /* 转弯旋转动画期间：箭头**原地不动**（屏幕坐标冻结）。
     *
     * 画布此刻正绕视口中心转，而画布位置本身每拍都跟着车辆重摆
     * (map_canvas_place)，所以车辆在地图上的那个点始终压在同一个屏幕位置上；
     * 这时再按每拍的新采样去重算，采样噪声和纵向漂移会被放大成"箭头在拐点上
     * 来回漂"。拐点上本来就该是静止的一个点，冻结才是对的。
     *
     * GPS 并没有停：map_nav_arrow_coord 仍由调用点每拍更新，只是先不落地。
     * 动画跑完的那一拍由 map_turn_anim_step() 再调一次本函数，换帧时由
     * map_turn_anim_on_frame_swap() 补一次 —— 两处都会用上这段时间里累积的
     * 最新采样。 */
    if (map_turn_anim_is_active()) {
        return;
    }
#endif
#if MAP_NAV_ARROW_HOLD_ENABLE
    /* 拐弯窗口内（见"拐弯期间箭头冻结"一节）：箭头控件不动，连动画跑完那一次的
     * 落地也先压住，等窗口关掉时再由 hold_tick() 补。 */
    if (map_nav_arrow_hold) {
        return;
    }
#endif

    map_nav_arrow_place();
}

#if MAP_NAV_TURN_ANIM_ENABLE
/* 定义在下面的"转弯平滑旋转动画"一节。map_canvas_place() 每拍都要回头调它：
 * 旋转枢轴是"视口中心在画布坐标里的位置"，画布一移动它就过期。 */
static void map_turn_anim_follow_canvas(int x, int y);
#endif

#if !MAP_PRELOAD_FRAME_DOUBLE
/* 单缓冲的"该重烘了"待办（定义在下面的转弯动画一节，这里先声明）。 */
static bool map_turn_bake_pending;
#endif

static void map_canvas_place(int x, int y)
{
    if (g_home_canvas == NULL) {
        return;
    }
    /* 烘帧窗口里画布**不摆位**：位置一动就 invalidate，屏幕会把 worker 正在写的
     * 半成品合成上屏。冻到 present 为止。 */
    if (map_preload_visual_frozen()) {
        return;
    }

#if !MAP_PRELOAD_FRAME_DOUBLE
    /* 画布正摆着角度、又已经排了整帧（转弯后立刻要换帧）时，**不要挪画布**。
     * 挪动会 invalidate 整块旋转图像，屏幕按"整块"重新合成时合成器会在某个角
     * 少画一块（就是那块三角白边）；而动画期间每次只失效很小一块，所以看着正常。
     * 保持当前显示的那次合成不动，等 present 换上新帧（角度归 0）即可。
     * 双缓冲没有这个问题（后台帧随便写），所以只在单缓冲下生效。 */
    if (lv_image_get_rotation(g_home_canvas) != 0 &&
        (map_preload_need_full_frame || map_turn_bake_pending ||
         map_preload_request_pending)) {
        return;
    }
#endif




    map_canvas_pos_x = x;
    map_canvas_pos_y = y;
    lv_obj_set_pos(g_home_canvas, x, y);
#if MAP_NAV_TURN_ANIM_ENABLE
    /* 枢轴/路线跟着画布走（见 map_turn_anim_follow_canvas 的说明）。必须在
     * lv_obj_set_pos() 之后：枢轴是按画布的新位置算的。 */
    map_turn_anim_follow_canvas(x, y);
#endif
    /* 箭头跟着画布走：它是地图上车辆的那个点（车辆像素固定、屏幕位置随画布移动），
     * 所以画布一动就要重算一次。位置没变时 lv_obj_set_pos() 是空操作。 */
    map_nav_arrow_sync();
#if MAP_NAV_TURN_ANIM_TEST_ANGLE
    /* 排查用：每拍无条件钉一个角度，见上面的说明。本函数是唯一每拍都会跑到的
     * 落点(动画的 apply() 只在动画推进时跑)，所以测试角挂这里才不依赖触发条件。 */
    lv_image_set_pivot(g_home_canvas, CANVAS_W / 2, CANVAS_H / 2);
    lv_image_set_rotation(g_home_canvas, MAP_NAV_TURN_ANIM_TEST_ANGLE);
#endif
}

#if !LV_USE_DRAW_JLGPU
/* 诊断期间 GPU 绘制单元被关掉，但相机模块还引用这两个互斥函数，给个空实现。 */
void lv_jlgpu_mutex_pend(void) {}
void lv_jlgpu_mutex_post(void) {}
#endif

/* ===== 已走过路段置灰 =====
 * 不在地图数据里改道路颜色，而是在画布之上叠两个 lv_line：蓝紫 = 未走过，
 * 灰 = 已走过。折线顶点是「画布当前显示坐标系」里的像素（CPU 旋转后的），
 * 车辆位置也要转到同一个坐标系再投影，否则灰蓝分界会和底图错开。 */

/* 点到各线段的投影，取最近的一条。返回 false = 没有可用线段（点数 < 2 或全是
 * 退化段）。seg 回传线段起点下标，cut 回传该段上的投影点。 */
static bool map_route_project(const lv_point_precise_t *points, uint16_t count,
                              lv_point_precise_t vehicle, uint16_t *seg,
                              lv_point_precise_t *cut)
{
    double best = -1.0;
    uint16_t i;

    for (i = 0; i + 1 < count; i++) {
        double ax = (double)points[i].x;
        double ay = (double)points[i].y;
        double dx = (double)points[i + 1].x - ax;
        double dy = (double)points[i + 1].y - ay;
        double len2 = dx * dx + dy * dy;
        double t;
        double px;
        double py;
        double ex;
        double ey;
        double dist;

        /* 两点重合的退化段跳过：|d|² 当分母会除零。 */
        if (len2 <= 0.5) {
            continue;
        }

        t = (((double)vehicle.x - ax) * dx + ((double)vehicle.y - ay) * dy) / len2;
        if (t < 0.0) {
            t = 0.0;    /* 投影落在线段外就夹到端点上 */
        } else if (t > 1.0) {
            t = 1.0;
        }

        px = ax + dx * t;
        py = ay + dy * t;
        ex = (double)vehicle.x - px;
        ey = (double)vehicle.y - py;
        dist = ex * ex + ey * ey;

        if (best < 0.0 || dist < best) {
            best = dist;
            *seg = i;
            cut->x = (lv_value_precise_t)lround(px);
            cut->y = (lv_value_precise_t)lround(py);
        }
    }

    return best >= 0.0;
}

/* 把车辆位置换到「画布已经转了 angle（0.1°）」的坐标系。
 * map_vehicle_canvas_x/y 是未旋转帧里的坐标，而折线点已经被旋转过了，
 * 投影必须在同一个坐标系里做。公式与 LVGL 的 lv_point_transform() 一致。 */
static lv_point_precise_t map_route_vehicle_rotated(int32_t angle,
        int32_t pivot_x,
        int32_t pivot_y)
{
    lv_point_precise_t vehicle;
    double a = (double)angle * MAP_PRELOAD_PI / 1800.0;
    double s = sin(a);
    double c = cos(a);
    double dx = (double)map_vehicle_canvas_x - (double)pivot_x;
    double dy = (double)map_vehicle_canvas_y - (double)pivot_y;

    vehicle.x = (lv_value_precise_t)lround(c * dx - s * dy + (double)pivot_x);
    vehicle.y = (lv_value_precise_t)lround(s * dx + c * dy + (double)pivot_y);
    return vehicle;
}

/* 点数不足两个就藏起来：lv_line 画不出一个点，留着只会显示上一拍的内容。 */
static void map_route_line_show(lv_obj_t *line, const lv_point_precise_t *points,
                                uint16_t count)
{
    if (line == NULL) {
        return;
    }
    if (count < 2) {
        lv_obj_add_flag(line, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_line_set_points(line, points, count);
    lv_obj_clear_flag(line, LV_OBJ_FLAG_HIDDEN);
}

/* 灰段 = 顶点 0..seg + 切分点；蓝段 = 切分点 + 顶点 seg+1..末尾。
 * 两段共用切分点，所以交界处不会断线。 */
static void map_preload_route_split(const lv_point_precise_t *points, uint16_t count,
                                    lv_point_precise_t vehicle)
{
    uint16_t seg = 0;
    lv_point_precise_t cut;
    uint16_t walked = 0;
    uint16_t remain = 0;
    uint16_t i;

    if (map_route_project(points, count, vehicle, &seg, &cut)) {
        for (i = 0; i <= seg; i++) {
            map_preload_route_walked_points[walked++] = points[i];
        }
        /* 切分点正好压在顶点上就不补，免得圆头接头那里多出一小坨。 */
        if (cut.x != points[seg].x || cut.y != points[seg].y) {
            map_preload_route_walked_points[walked++] = cut;
        }

        map_preload_route_remain_points[remain++] = cut;
        for (i = seg + 1; i < count; i++) {
            if (remain == 1 && points[i].x == cut.x && points[i].y == cut.y) {
                continue;    /* 切分点已落在 seg+1 上了 */
            }
            map_preload_route_remain_points[remain++] = points[i];
        }
    } else {
        /* 投影失败 → 整条按未走过画，退化成开启本功能之前的样子。 */
        for (i = 0; i < count; i++) {
            map_preload_route_remain_points[remain++] = points[i];
        }
    }

    map_route_line_show(map_preload_route_overlay, map_preload_route_remain_points,
                        remain);
    map_route_line_show(map_preload_route_walked, map_preload_route_walked_points,
                        walked);
}

#if MAP_NAV_TURN_ANIM_ENABLE
typedef struct {
    lv_obj_t *obj;
    int32_t   x;
    int32_t   y;
} map_turn_anim_snap_t;

/* 画布子对象的位置快照。lv_image_set_rotation() 只改自己的 draw_dsc.rotation
 * (lv_image.c:945)，**不会旋转子对象**，所以路线层和地名标签必须自己按同一个角
 * 绕枢轴重投影，否则地图转了、路线和地名留在原地。快照记的是"未旋转帧"里的
 * 画布坐标；每拍按绝对角重算，不做增量累加 —— 增量会把每步的取整误差累起来
 * (45 步各 0.5px 就是 20px 的漂移)。 */
#define MAP_NAV_TURN_ANIM_SNAP_MAX 64
static map_turn_anim_snap_t map_turn_anim_snap[MAP_NAV_TURN_ANIM_SNAP_MAX];
static uint16_t map_turn_anim_snap_num;
/* 路线层基准点。它的多个点在一个对象里，不能走上面的逐对象快照，
 * 由 map_preload_draw_route_overlay() 单独采集。 */
static lv_point_precise_t map_turn_anim_route_base[LVGL_DRAW_LINE_NUM];
static uint16_t map_turn_anim_route_num;

static bool     map_turn_anim_active;
static uint32_t map_turn_anim_start_ms;
static uint32_t map_turn_anim_duration_ms;
static int32_t  map_turn_anim_from_tenth;      /* 本段起点角 */
static int32_t  map_turn_anim_to_tenth;        /* 本段目标角 = 漂移量 */
/* map_turn_anim_applied_tenth 已在上方箭头一段前置声明（箭头摆放要用）。 */
/* 落差连续超阈值的拍数，见 MAP_NAV_TURN_ANIM_CONFIRM_TICKS。 */
static uint8_t  map_turn_anim_confirm;
/* 本"显示纪元"是否已经排过后台整帧。排成功就置真，换帧时清零：一轮转弯只烘
 * 一张，否则每拍都会因为 |漂移|>=45 去丢弃刚烘好的后台帧重排，永远换不上。 */
static bool     map_turn_anim_bake_done;
#if !MAP_PRELOAD_FRAME_DOUBLE
/* 单缓冲：烘整帧从 gfx_clear 开始，会把正在转的画面整块盖掉。所以整帧推迟到
 * 动画跑完一段之后再排：bake_pending = 该重烘；seg_done = 本拍刚跑完一段(一次性)。 */
static bool     map_turn_bake_pending;
static bool     map_turn_seg_done;
/* 待办已经挂了多少拍，超时兜底用（10ms/拍 ≈ 2s）。挂上待办之后如果动画压根
 * 没跑起来，seg_done 永远不会来，"待办期间不排帧"会把重烘永久堵死。 */
static uint16_t map_turn_bake_wait_ticks;
#define MAP_TURN_BAKE_WAIT_MAX_TICKS 200
#endif

/* 供 map_nav_arrow_sync() 判"这一拍箭头要不要动"，见那里的说明。 */
static bool map_turn_anim_is_active(void)
{
    return map_turn_anim_active;
}
/* 枢轴 = 车辆在画布坐标系里的位置 = 视口中心在画布坐标系里的位置。画布位置每拍
 * 都变，所以 map_turn_anim_apply() 每次按 map_canvas_pos_x/y 现算，这里只是初值
 * (已在上方箭头一段前置声明并初始化)。 */
#if MAP_NAV_TURN_ANIM_PAD
/* 画布下面的地图底色垫层，建在 _create_canvas_method1()。 */
static lv_obj_t *map_turn_anim_pad;
#endif

/* 地名基准表。由 show_building_contour() 就地填：那个函数先隐藏所有地名、再对
 * 每个该显示的地名摆到"未旋转帧"的位置，我们就在它 lv_obj_set_pos() 的同一处
 * 记账。**不能在这里回读控件** —— lv_obj_get_x() 读的是 obj->coords.x1(已经过
 * 布局的坐标)，而 lv_obj_set_pos() 写的是样式属性(lv_obj_pos.c:53-72 与 :643)，
 * 刚摆完就回读只会拿到上一趟布局的旧值，新建出来的标签恒为 0。 */
static void map_turn_anim_snap_invalidate(void)
{
    map_turn_anim_snap_num = 0;
}

static void map_turn_anim_snap_add(lv_obj_t *obj, int32_t x, int32_t y)
{
    if (obj == NULL) {
        return;
    }
    if (map_turn_anim_snap_num >= MAP_NAV_TURN_ANIM_SNAP_MAX) {
        // printf("[MAP_TURN] label snapshot overflow, %u\n",
        //        (unsigned)map_turn_anim_snap_num);
        return;
    }
    map_turn_anim_snap[map_turn_anim_snap_num].obj = obj;
    map_turn_anim_snap[map_turn_anim_snap_num].x = x;
    map_turn_anim_snap[map_turn_anim_snap_num].y = y;
    map_turn_anim_snap_num++;
}

/* 按绝对角重投影所有画布子对象。矩阵与 LVGL 自己用的一致：
 * misc/lv_area.c:470 lv_point_transform() 就是 x'=cos*x-sin*y, y'=sin*x+cos*y
 * (相对枢轴，角度顺时针为正)，与 CPU 烘焙用的 [c -s; s c] 同向。 */
static void map_turn_anim_reproject(int32_t angle)
{
    double a = (double)angle * MAP_PRELOAD_PI / 1800.0;
    double s = sin(a);
    double c = cos(a);
    double px = (double)map_turn_anim_pivot_x;
    double py = (double)map_turn_anim_pivot_y;
    uint16_t i;

    /* 路线层：就地改 map_preload_route_points 的内容再 set 一次。
     * (LVGL 存的是这个数组的指针，第二个实参没变，只是告诉它要重画。) */
    for (i = 0; i < map_turn_anim_route_num; i++) {
        double dx = (double)map_turn_anim_route_base[i].x - px;
        double dy = (double)map_turn_anim_route_base[i].y - py;

        map_preload_route_points[i].x =
            (lv_value_precise_t)lround(c * dx - s * dy + px);
        map_preload_route_points[i].y =
            (lv_value_precise_t)lround(s * dx + c * dy + py);
    }
    if (map_turn_anim_route_num >= 2 && map_preload_route_overlay != NULL) {
        /* 画布转了 angle，灰蓝分界也要跟着转。这里必须直接切，不能调
         * map_preload_route_overlay_sync()：那个带「车没动就不重切」的闸，
         * 而本函数是在点的内容变了之后才跑的，那一闸在这里恰恰会拦掉重切。 */
        map_preload_route_split(map_preload_route_points, map_turn_anim_route_num,
                                map_route_vehicle_rotated(angle,
                                        map_turn_anim_pivot_x,
                                        map_turn_anim_pivot_y));
    }

    for (i = 0; i < map_turn_anim_snap_num; i++) {
        double dx = (double)map_turn_anim_snap[i].x - px;
        double dy = (double)map_turn_anim_snap[i].y - py;

        lv_obj_set_pos(map_turn_anim_snap[i].obj,
                       (int32_t)lround(c * dx - s * dy + px),
                       (int32_t)lround(s * dx + c * dy + py));
    }
}

/* 画布位置一变，"视口中心在画布坐标里的位置"(旋转枢轴)就跟着变。
 *
 * 原来枢轴只在 map_turn_anim_apply() 里算，而 apply() 只在**角度变化**时才跑；
 * 画布却是每拍都被 map_canvas_place() 挪动的（跟车、position_front 贴合）。于是
 * 只要画布摆着非 0 角在直行，枢轴就在离视口中心越来越远的地方：转到 45 度附近
 * 时画布本来就只有很小的余量，枢轴偏几十像素就盖不满视口，边角漏出底色垫层
 * (map_turn_anim_pad 的浅灰) —— 视觉上就是屏幕边上"露出一块空白边"，地图整体
 * 在漂。换帧那一拍 position_front() 把画布从中性位挪到贴合位，位移最大，最明显。
 *
 * 角度 0 时枢轴取哪都一样（不旋转就不存在绕谁转），所以只在有角时重投影路线；
 * 路线点是画布子对象的坐标，必须绕同一个枢轴转，否则地图转了、路线还绕旧点，
 * 两者会错开几十像素（"轨迹线自己乱跑"）。 */
static void map_turn_anim_follow_canvas(int x, int y)
{
    int32_t pivot_x = SCREEN_W / 2 - x;
    int32_t pivot_y = SCREEN_H / 2 - y;
    int32_t angle;

    if (pivot_x == map_turn_anim_pivot_x && pivot_y == map_turn_anim_pivot_y) {
        return;
    }

    map_turn_anim_pivot_x = pivot_x;
    map_turn_anim_pivot_y = pivot_y;

    if (g_home_canvas == NULL) {
        return;
    }

    lv_image_set_pivot(g_home_canvas, pivot_x, pivot_y);

    angle = lv_image_get_rotation(g_home_canvas);
    if (angle != 0) {
        map_turn_anim_reproject(angle);
    }
}

/* force=true 时无条件落一次，用于"角度没变但地图内容换了、必须重投影"的场合
 * (换帧、地名重摆)，以及归零。 */
static void map_turn_anim_apply(int32_t angle, bool force)
{
    if (g_home_canvas == NULL) {
        return;
    }
    /* 单缓冲视觉冻结：worker 正写屏上那张，这时 set 旋转角会和半成品像素叠在
     * 一起。返回时**不记账**，窗口过后下一拍会按真实角再落一次。 */
    if (map_preload_visual_frozen()) {
        return;
    }
    /* 90°/270° 的整数倍角度会让 LVGL/GPU 走"直角旋转"的特化分支（矩阵里
     * cos≈0、sin=±1），实测在那条分支上画布会露一块白。偏 0.1° 就回到通用
     * 仿射路径，肉眼完全看不出来。 */
    if (angle != 0 && (angle % 900) == 0) {
        angle += (angle > 0) ? 1 : -1;
    }


    /* 角度几乎没变就别 set：每次都要整屏重绘(画布 1.2MB 只对着 32KB D-cache，
     * 旋转后新露出的区域全是 cache miss)。 */
    if (!force &&
        abs((int)(angle - map_turn_anim_applied_tenth)) <
        MAP_NAV_TURN_ANIM_MIN_STEP_TENTH_DEG) {
        return;
    }

    /* 枢轴 = 视口中心在画布坐标系里的位置。画布每拍都在动(还带钳位)，所以按记账
     * 现算，不能用常数。行车时画布相对中性位能偏出上百像素(中性位是 (0,-108)，
     * 那时枢轴恰好等于画布中心，所以常数只在换帧后的瞬间是对的)：用错枢轴就是
     * 绕画布中心转，车辆会绕着屏幕中心画弧，转完再弹回去。 */
    map_turn_anim_pivot_x = SCREEN_W / 2 - map_canvas_pos_x;
    map_turn_anim_pivot_y = SCREEN_H / 2 - map_canvas_pos_y;
    lv_image_set_pivot(g_home_canvas, map_turn_anim_pivot_x,
                       map_turn_anim_pivot_y);
    lv_image_set_rotation(g_home_canvas, angle);
    map_turn_anim_applied_tenth = angle;
    map_turn_anim_reproject(angle);
}

#if MAP_NAV_TURN_ANIM_DEBUG
/* 每秒一行，把各段链路的分界量都摆出来(单位都是 0.1 度，原样打印不换算，免得
 * 被整数除法的小数位误导)：
 *   drift   = 当前航向相对前台帧烘焙航向的漂移 = 画布该摆的角。
 *             **恒为 0** 说明航向没在变，或前台帧每拍都在重烘 —— 动画无从谈起；
 *   applied = 我们自己记账的"已经 set 上去的角"(sync/step/换帧的结果)；
 *   set     = lv_image_get_rotation() 回读的实际值。applied 与它**不一致**
 *             就说明有人在我们之后把角度改掉了(换帧路径、或别的写入者)，
 *             那种情况下画面自然不转；
 *   active/confirm = 动画在跑 / 落差连续超阈值的拍数。
 * 判读：drift 在变而 applied 不跟 -> 定时器这条链路(sync/step)没跑到；
 *      applied==set 且都在变而画面不动 -> 问题在渲染侧(JLGPU 的 rotate 分支)，
 *      不在本文件；此时置 MAP_NAV_TURN_ANIM_TEST_ANGLE 钉一个固定角复核。 */
static void map_turn_anim_debug_log(int32_t drift)
{
    static uint32_t last_ms;
    uint32_t now = sys_timer_get_ms();
    /* 平时(drift=0、没动画)1 秒一行，够看大盘；一旦有动静就**每拍都打** ——
     * 关键问题"drift 那一下持续了几拍、confirm 有没有涨到 3"只有拍级日志能回答，
     * 1Hz 会把一次转弯压成一个采样点。 */
    bool interesting = (drift != 0) || map_turn_anim_active ||
                       (map_turn_anim_confirm != 0);

    if (!interesting && last_ms != 0 && (uint32_t)(now - last_ms) < 1000) {
        return;
    }
    last_ms = now;
    printf("[MAP_TURN] drift=%d applied=%d set=%d active=%d confirm=%d\n",
           (int)drift, (int)map_turn_anim_applied_tenth,
           (int)lv_image_get_rotation(g_home_canvas),
           (int)map_turn_anim_active, (int)map_turn_anim_confirm);
}
#endif

static int32_t map_turn_anim_current(void)
{
    uint32_t elapsed;
    int32_t  span;

    if (!map_turn_anim_active) {
        return map_turn_anim_applied_tenth;
    }

    elapsed = sys_timer_get_ms() - map_turn_anim_start_ms;
    if (elapsed >= map_turn_anim_duration_ms) {
        return map_turn_anim_to_tenth;
    }

    span = map_turn_anim_to_tenth - map_turn_anim_from_tenth;
    return map_turn_anim_from_tenth +
           (int32_t)(((int64_t)span * (int64_t)elapsed) /
                     (int64_t)map_turn_anim_duration_ms);
}

/* 由 map_timer_run_cb() 每 10ms 调一次。 */
static void map_turn_anim_step(void)
{
    uint32_t elapsed;

    if (!map_turn_anim_active || g_home_canvas == NULL) {
        return;
    }

    elapsed = sys_timer_get_ms() - map_turn_anim_start_ms;
    if (elapsed >= map_turn_anim_duration_ms) {
        /* 跑完就**停在目标角上，不归零**：目标角就是"视角正"的角度。
         * 漂移 >= 45 度时，另一张整帧正在后台烘，烘好换上来那一刻才由
         * map_turn_anim_on_frame_swap() 把残留角补成新帧对应的值(通常≈0)；
         * 没烘好就一直停在这个角度等着 —— 这正是"旋转完再替换"的语义。 */
        map_turn_anim_apply(map_turn_anim_to_tenth, true);
        map_turn_anim_active = false;
        /* 箭头继续冻着：要求是"等地图转完、并且下一帧加载完"才让它跑，
         * 现在只转完了，下一帧还在烘。由 present（map_canvas_place -> sync）落位。 */
#if !MAP_PRELOAD_FRAME_DOUBLE
        /* 单缓冲：这一段转完了，update() 看到这个一次性标志才排整帧。 */
        map_turn_seg_done = true;
#endif
        // printf("[MAP_TURN] anim done at %d.%d deg after %ums\n",
        //        (int)(map_turn_anim_to_tenth / 10),
        //        abs((int)(map_turn_anim_to_tenth % 10)), (unsigned)elapsed);
        return;
    }
    map_turn_anim_apply(map_turn_anim_current(), false);
}

/* 每拍由 map_preload_update() 调一次。drift 是当前航向相对前台帧烘焙航向的漂移
 * 量，也就是画布该摆的角度(推导见文件上方 "转弯平滑旋转动画" 那段)。 */
static void map_turn_anim_sync(int32_t drift)
{
    int32_t  from;
    int32_t  delta;
    int32_t  retarget;
    uint32_t duration;

    if (g_home_canvas == NULL) {
        return;
    }

#if MAP_NAV_TURN_ANIM_DEBUG
    map_turn_anim_debug_log(drift);
#endif

    /* 目标相对"当前正显示的角"的落差。动画在跑时基准是本段目标角，否则是已落定
     * 的角 —— 两者都是画布的当前显示角。 */
    delta = drift - (map_turn_anim_active ? map_turn_anim_to_tenth
                     : map_turn_anim_applied_tenth);
    if (delta < 0) {
        delta = -delta;
    }

    if (delta < MAP_NAV_TURN_ANIM_START_TENTH_DEG) {
        /* 落差回落：噪声是来回的，真转弯是持续的。这里同时是"小落差就完全不动"
         * 的分支 —— 宁可视角偏着这点角，也不每拍跟着噪声整屏重绘。 */
        map_turn_anim_confirm = 0;
        return;
    }
    if (map_turn_anim_confirm < MAP_NAV_TURN_ANIM_CONFIRM_TICKS) {
        map_turn_anim_confirm++;
        return;
    }

    retarget = map_turn_anim_active ? 1 : 0;
    from = map_turn_anim_active ? map_turn_anim_current()
           : map_turn_anim_applied_tenth;

    delta = drift - from;
    if (delta < 0) {
        delta = -delta;
    }

    /* 固定时长：不再按角度差在上/下限之间插值，所有转弯段都是 450ms。
     * 角度大时转得快、角度小时转得慢，但节奏一致、可预期。 */
    (void)delta;
    duration = MAP_NAV_TURN_ANIM_FIXED_MS;

    map_turn_anim_from_tenth = from;
    map_turn_anim_to_tenth = drift;
    map_turn_anim_start_ms = sys_timer_get_ms();
    map_turn_anim_duration_ms = duration;
    map_turn_anim_active = true;
#if !MAP_PRELOAD_FRAME_DOUBLE
    map_turn_seg_done = false;
#endif
    map_turn_anim_apply(from, true);

    // printf("[MAP_TURN] anim %d.%d -> %d.%d deg in %ums%s\n",
    //        (int)(from / 10), abs((int)(from % 10)),
    //        (int)(drift / 10), abs((int)(drift % 10)), (unsigned)duration,
    //        retarget ? " (retarget)" : "");
}

/* 换上未旋转的新帧之后调用。present_ready() 上面刚把画布角置 0、地名和路线也按
 * 未旋转摆好了，但"视角正"的角度是 (h_新帧 - h_当前)，不一定为 0(烘焙那 1~3 秒
 * 里车可能又转了)，所以这里立刻补上 —— 否则会先以错误朝向显示一帧，下一拍才
 * 转过去。正常情况下这个残留角≈0，也就是换帧那一瞬画面不动。 */
static void map_turn_anim_on_frame_swap(int new_heading_tenths,
                                        int current_heading_tenths)
{
    int32_t drift;

    /* 地名基准表不用在这里重建：present_ready() 上面刚调过 show_building_contour()，
     * 那个函数已经把表清空并按其未旋转位置重填好了。 */

    map_turn_anim_bake_done = false;   /* 新一轮显示纪元，允许再排整帧 */
#if !MAP_PRELOAD_FRAME_DOUBLE
    map_turn_bake_pending = false;
    map_turn_seg_done = false;
    map_turn_bake_wait_ticks = 0;
#endif
    map_turn_anim_active = false;
    map_turn_anim_confirm = 0;

    drift = map_angle_delta_tenth_deg(current_heading_tenths, new_heading_tenths);
    map_turn_anim_from_tenth = drift;
    map_turn_anim_to_tenth = drift;
    map_turn_anim_apply(drift, true);

    /* 换帧前那一拍 map_canvas_place() 里的箭头同步被动画闸掉了（那一刻
     * map_turn_anim_active 还是真），这里补一次：画布已经换了缓冲、位置也扶正了，
     * 箭头必须按**新帧**的投影重算，否则会停在上一帧的车辆像素上。 */
    map_nav_arrow_sync();
}
#endif /* MAP_NAV_TURN_ANIM_ENABLE */

/* 画布坐标系里 a→b 的方向角，单位 0.1°，0 = 画布正上方，顺时针为正。
 * 画布 x 向东、y 向下(map_coord_get_pos 做过 y 翻转)，所以"上"是 -y；
 * 这里只用来算**两条线段的夹角**，画布整体朝哪个方向摆不影响结果。
 * 拐弯冻结(看"下一个拐点要不要转")用它，所以放在 #if 外面。 */
static int32_t map_turn_anim_seg_angle(const lv_point_precise_t *a,
                                       const lv_point_precise_t *b)
{
    double dx = (double)b->x - (double)a->x;
    double dy = (double)b->y - (double)a->y;
    double deg;

    if (dx == 0.0 && dy == 0.0) {
        return 0;
    }

    deg = atan2(dx, -dy) * 57.29577951308232;
    return (int32_t)(deg >= 0.0 ? deg * 10.0 + 0.5 : deg * 10.0 - 0.5);
}

/* ===== 拐弯期间箭头冻结 =====================================================
 * 拐弯时箭头钉在**拐点及拐点以前**，不许跑到拐点后面去，也不许在旋转期间跟着
 * GPS 采样一点点挪。
 *
 * 做法：只闸掉 map_nav_arrow_sync() 里"按最新采样重摆箭头"这一步，箭头停在原屏幕
 * 位置上。冻结窗口从下面任一条成立时开始，要等三条全部不成立、再维持 TAIL_MS 才放开：
 *   1) 车已经到下一个拐点 PX 以内，且那个拐点确实要转（夹角 >= MIN）；
 *   2) 航向已经开始变（|drift| >= 动画启动阈值）；
 *   3) 旋转动画正在跑。
 * 1) 是"拐点以前"那半边：GPS 航向过了拐点才会变，只靠 2) 冻结就晚了 —— 箭头那时
 * 已经跑到拐点后面去了。
 *
 * 冻结期间 map_vehicle_canvas_x/y 仍然每拍更新（见 map_nav_arrow_sync()），所以
 * 路线灰/蓝分界点不受影响；只冻箭头控件摆在哪。
 * ========================================================================= */
#if MAP_NAV_ARROW_HOLD_ENABLE

/* 车是不是已经贴到"需要转弯的下一个拐点"了。
 * 用最新 GPS 采样自己的投影，不能用 map_vehicle_canvas_x/y —— 冻结期间那个是停住的，
 * 拿它判断就永远出不了窗口。 */
static bool map_nav_arrow_near_turn_corner(void)
{
    uint16_t count = map_preload_route_count;
    gfx_point_t vehicle_gfx;
    lv_point_precise_t vehicle;
    uint16_t seg;
    lv_point_precise_t cut;
    uint16_t corner;
    double dx;
    double dy;
    int32_t turn;

    if (count < 3 || !map_nav_arrow_project_canvas(&vehicle_gfx)) {
        return false;
    }

    vehicle.x = (lv_value_precise_t)vehicle_gfx.x;
    vehicle.y = (lv_value_precise_t)vehicle_gfx.y;
    if (!map_route_project(map_preload_route_points, count, vehicle, &seg, &cut)) {
        return false;
    }

    /* 车在 seg 段上，下一个拐点是 seg+1；没有 seg+2 就没有"下一段路"可转。 */
    corner = (uint16_t)(seg + 1U);
    if ((uint16_t)(corner + 1U) >= count) {
        return false;
    }

    dx = (double)map_preload_route_points[corner].x - (double)vehicle.x;
    dy = (double)map_preload_route_points[corner].y - (double)vehicle.y;
    if (dx * dx + dy * dy >
        (double)MAP_NAV_ARROW_HOLD_PX * (double)MAP_NAV_ARROW_HOLD_PX) {
        return false;
    }

    turn = map_angle_delta_tenth_deg(
               map_turn_anim_seg_angle(&map_preload_route_points[corner - 1],
                                       &map_preload_route_points[corner]),
               map_turn_anim_seg_angle(&map_preload_route_points[corner],
                                       &map_preload_route_points[corner + 1]));
    return abs((int)turn) >= MAP_NAV_ARROW_HOLD_MIN_TENTH_DEG;
}

/* 每拍由 map_preload_update() 调一次，drift 就是画布该摆的角度。 */
static void map_nav_arrow_hold_tick(int32_t drift)
{
    uint32_t now = sys_timer_get_ms();

    if (abs((int)drift) >= MAP_NAV_TURN_ANIM_START_TENTH_DEG ||
        MAP_NAV_TURN_ANIM_ACTIVE() || map_nav_arrow_near_turn_corner()) {
        map_nav_arrow_hold = true;
        map_nav_arrow_hold_ms = now;
        return;
    }

    if (map_nav_arrow_hold &&
        (uint32_t)(now - map_nav_arrow_hold_ms) >= MAP_NAV_ARROW_HOLD_TAIL_MS) {
        map_nav_arrow_hold = false;
        /* 解冻：落到这段时间里累积下来的最新采样（GPS 一直在更新，只是没落地）。 */
        map_nav_arrow_sync();
    }
}

#endif /* MAP_NAV_ARROW_HOLD_ENABLE */

/* 路线使用独立的 LVGL line 对象，不写入地图帧缓冲。该函数只从
 * map_preload_present_ready() 调用，因而始终处于 LVGL 定时器线程。 */
static void map_preload_draw_route_overlay(void)
{
    gfx_point_t route_points[LVGL_DRAW_LINE_NUM];
    uint16_t point_count;
    uint16_t i;

    if (map_preload_route_overlay == NULL) {
        return;
    }

    point_count = map_render_copy_route_points(route_points, LVGL_DRAW_LINE_NUM);
    if (point_count < 2) {
#if MAP_NAV_TURN_ANIM_ENABLE
        map_turn_anim_route_num = 0;
#endif
        map_preload_route_count = 0;
        map_preload_route_vehicle_valid = false;
        map_route_line_show(map_preload_route_overlay, NULL, 0);
        map_route_line_show(map_preload_route_walked, NULL, 0);
        return;
    }

    for (i = 0; i < point_count; i++) {
        map_preload_route_points[i].x = route_points[i].x;
        map_preload_route_points[i].y = route_points[i].y;
    }
    map_preload_route_count = point_count;
    map_preload_route_vehicle_valid = false;
    /* 本函数总在「画布角刚归零」的换帧路径里跑，所以按 0° 切；
     * 换帧后紧接着的转弯动画会用真实残留角再切一次。 */
    map_preload_route_split(map_preload_route_points, point_count,
                            map_route_vehicle_rotated(0, CANVAS_W / 2, CANVAS_H / 2));
#if MAP_NAV_TURN_ANIM_ENABLE
    /* 动画要按未旋转的基准点做绝对重投影，见 map_turn_anim_reproject()。
     * 采集点就在画完的同时，正好是"未旋转帧"里的坐标。 */
    map_turn_anim_route_num = point_count;
    for (i = 0; i < point_count; i++) {
        map_turn_anim_route_base[i] = map_preload_route_points[i];
    }
#endif
}

/* 每个 GPS 采样按最新车辆位置重切一次灰/蓝分界。只在 LVGL 定时器线程调用，
 * 且必须在 map_preload_update() 之后 —— map_vehicle_canvas_x/y 是 update 里
 * 经 map_nav_arrow_sync() 才更新到本拍值的。 */
static void map_preload_route_overlay_sync(void)
{
    lv_point_precise_t vehicle;
    int32_t angle = 0;
    int32_t pivot_x = CANVAS_W / 2;
    int32_t pivot_y = CANVAS_H / 2;

    if (map_preload_route_overlay == NULL || map_preload_route_count < 2) {
        return;
    }
    /* 单缓冲：worker 正在写屏上那张，这时叠路线会和半成品像素打架。 */
    if (map_preload_visual_frozen()) {
        return;
    }

#if MAP_NAV_TURN_ANIM_ENABLE
    /* 画布当前摆角与枢轴必须成对取用（枢轴每拍按画布位置现算）。 */
    angle = map_turn_anim_applied_tenth;
    pivot_x = map_turn_anim_pivot_x;
    pivot_y = map_turn_anim_pivot_y;
#endif

    vehicle = map_route_vehicle_rotated(angle, pivot_x, pivot_y);

    /* 车没动、角也没动就不重切：lv_line_set_points() 会把整条线（对象尺寸
     * 是整块画布）标脏，停车时每拍都白重画一遍。这里只是省一次重画的闸，
     * 不承担正确性 —— 换帧、旋转动画等改了点或摆角的路径都会自己切一次。 */
    if (map_preload_route_vehicle_valid &&
        vehicle.x == map_preload_route_vehicle.x &&
        vehicle.y == map_preload_route_vehicle.y) {
        return;
    }

    map_preload_route_vehicle = vehicle;
    map_preload_route_vehicle_valid = true;

    map_preload_route_split(map_preload_route_points, map_preload_route_count,
                            vehicle);
}

/* present 用的地名表快照：在 lock 内拷一份，出锁后再画。单缓冲下 worker 随后
 * 可能往同一张帧里写，不能直接读帧内数组。 */
static map_frame_label_t map_present_labels[MAP_FRAME_LABEL_MAX];
static uint16_t map_present_label_count;

#if MAP_GPU_ROADS_ENABLE && !MAP_PRELOAD_FRAME_DOUBLE
/* 把 worker 收下来的道路中心线画进画布图层。lv_draw_line() 在这里是一条绘制
 * 任务，由 JLGPU(VG-LITE) 在 PSRAM 画布上执行 —— 不再占 CPU 的逐像素写带宽，
 * 也不用做四边形填充/AA/补角。端头用圆头，拐角处的接缝由圆头自然补上。 */
static void map_gpu_draw_roads(lv_obj_t *canvas)
{
    lv_layer_t layer;
    lv_draw_line_dsc_t dsc;
    uint16_t i;

    if (canvas == NULL || g_map_gpu_road_num == 0) {
        return;
    }

    lv_canvas_init_layer(canvas, &layer);
    lv_draw_line_dsc_init(&dsc);
    dsc.round_start = 1;
    dsc.round_end = 1;
    dsc.opa = LV_OPA_COVER;

    for (i = 0; i < g_map_gpu_road_num; i++) {
        const map_gpu_road_cmd_t *c = &g_map_gpu_roads[i];
        uint16_t rgb = c->color;

        dsc.p1.x = c->x0;
        dsc.p1.y = c->y0;
        dsc.p2.x = c->x1;
        dsc.p2.y = c->y1;
        dsc.width = c->width;
        dsc.color = lv_color_make((uint8_t)(((rgb >> 11) & 0x1F) * 255 / 31),
                                  (uint8_t)(((rgb >> 5) & 0x3F) * 255 / 63),
                                  (uint8_t)((rgb & 0x1F) * 255 / 31));
        lv_draw_line(&layer, &dsc);
    }

    lv_canvas_finish_layer(canvas, &layer);
}
#endif /* MAP_GPU_ROADS_ENABLE && !MAP_PRELOAD_FRAME_DOUBLE */

static bool map_preload_present_ready(void)
{
    int ready_index;
    map_render_frame_info_t projection;
    bool presented_is_stitch;
    int presented_offset_x;
    int presented_offset_y;
    uint32_t enter_ms;
    uint32_t mark;
#if MAP_NAV_TURN_ANIM_ENABLE
    int current_heading_tenths;
#endif

    enter_ms = sys_timer_get_ms();
    map_preload_lock_take();
    ready_index = map_preload_back_index();
    if (!map_preload_frames[ready_index].ready) {
        map_preload_lock_give();
        return false;
    }
#if MAP_NAV_TURN_ANIM_ENABLE
    /* 换帧后要补的角度 = 新帧烘焙航向 - 当前航向，所以得把"最新采样航向"也取到。
     * 它可能比新帧新(整帧烘了 1~3 秒)，这个差值就是换帧后残留在画布上的角。 */
    current_heading_tenths = map_preload_heading_tenths;
#endif
    map_preload_frames[ready_index].ready = false;
    map_preload_front_index = ready_index;
    map_preload_front_valid = true;
    map_preload_back_reusable = false;
    projection = map_preload_frames[ready_index].projection;
    presented_is_stitch = map_preload_frames[ready_index].is_stitch;
    presented_offset_x = map_preload_frames[ready_index].offset_x;
    presented_offset_y = map_preload_frames[ready_index].offset_y;
    /* 地名表在 lock 内拷快照：这一帧的表是 worker 画完它时抓的，和像素同源。 */
    map_front_heading_tenths = projection.heading_tenths;
    map_present_label_count = map_preload_frames[ready_index].label_count;
    if (map_present_label_count > MAP_FRAME_LABEL_MAX) {
        map_present_label_count = MAP_FRAME_LABEL_MAX;
    }
    if (map_present_label_count > 0) {
        memcpy(map_present_labels, map_preload_frames[ready_index].labels,
               (size_t)map_present_label_count * sizeof(map_frame_label_t));
    }
    map_preload_lock_give();

    /* 整帧（或拼接帧）已经换到前台，为它冻的采样到此为止。为整帧冻的那次在这里
     * 解掉；帧是拼接帧时不持有冻结（map_bake_gps_freeze 只在排整帧时调），
     * 所以这里对是否是整帧不做判断 —— 没持有就是空操作。 */
    map_bake_gps_thaw();

    /* 所有 LVGL 操作仍限定在 map_timer_run_cb() 所在线程。 */
    mark = sys_timer_get_ms();
    cbuf1 = map_preload_frames[ready_index].pixels;
    /* 诊断/防御：先把 src 摘掉再重绑。单缓冲下 buffer 指针每次都是同一个，
     * lv_image_set_src() 见 src 没变会直接返回 —— 如果它连带跳过了失效/缓存
     * 刷新，屏幕就会继续显示"上一帧合成好的画布"（地名还是旧角度、底图对不上）。
     * 置 NULL 再绑，强制走一次完整的 set + invalidate。 */
    lv_image_set_src(g_home_canvas, NULL);
    lv_canvas_set_buffer(g_home_canvas, cbuf1, CANVAS_W, CANVAS_H,
                         LV_COLOR_FORMAT_NATIVE);
    /* 与 AC8117 present 一致的顺序：
     *   1) 先清掉"已摆角"的记账（否则摆位里的箭头同步会带着上一帧的旋转角）
     *   2) 摆到中性位置（此时 LVGL 上的旋转角还没清，follow_canvas 会顺手更新枢轴）
     *   3) 再设 pivot / antialias / rotation(0)
     * 顺序不同会让"摆位时的枢轴"和"最后的旋转角"不配套。 */
#if MAP_NAV_TURN_ANIM_ENABLE
    map_turn_anim_applied_tenth = 0;
#endif
    map_canvas_place((SCREEN_W - CANVAS_W) / 2, (SCREEN_H - CANVAS_H) / 2);
    lv_image_set_pivot(g_home_canvas, CANVAS_W / 2, CANVAS_H / 2);
    lv_image_set_antialias(g_home_canvas, false);
    lv_image_set_rotation(g_home_canvas, 0);

#if MAP_GPU_ROADS_ENABLE && !MAP_PRELOAD_FRAME_DOUBLE
    /* 道路 GPU 化：worker 只收了中心线，这里用 lv_draw_line() 画进画布图层，
     * 绘制任务走 JLGPU。必须在地名/路线之前画（道路在它们下面）。 */
    {
        uint32_t gpu_ms = sys_timer_get_ms();

        map_gpu_draw_roads(g_home_canvas);
        printf("[MAP_GPU] roads=%u%s took=%ums\n",
               (unsigned)g_map_gpu_road_num,
               g_map_gpu_road_overflow ? " (overflow)" : "",
               (unsigned)(sys_timer_get_ms() - gpu_ms));
    }
#endif

    mark = sys_timer_get_ms();
    map_preload_draw_route_overlay();

    /* 用本帧自己的地名表（lock 内拷的快照）：拼接帧只补画与新露出边条相交的
     * 名字，整帧全部重画。表与像素同源，转过的航向不会再被下一帧的缓存冲掉。 */
    show_building_contour(p_app_map, map_present_labels, map_present_label_count,
                          presented_is_stitch ? presented_offset_x : 0,
                          presented_is_stitch ? presented_offset_y : 0);


#if !MAP_FRAME_USE_NOCACHE_ALIAS
    /* 地名是最后一个写画布位图的步骤（可能走 CPU 软件绘制）。合成之前再回写一次，
     * 否则刚画的这几个字可能还在 D-cache 里，GPU 合成出来还是旧内容 ——
     * 表现正是"只有部分字/部分地区显示异常"。 */
    psram_flush_cache((void *)cbuf1, (u32)CANVAS_W * (u32)CANVAS_H * 2U);
#endif

#if MAP_NAV_TURN_ANIM_ENABLE
    map_turn_anim_on_frame_swap(projection.heading_tenths,
                                current_heading_tenths);
#endif

    printf("[MAP_DBUF] present front=%d back=%d heading=%d.%d deg CPU-rotated\n",
           ready_index, map_preload_peer_index(ready_index),
           projection.heading_tenths / 10,
           abs(projection.heading_tenths % 10));
    lv_obj_invalidate(g_home_canvas);
    printf("[MAP_PERF][present] total %ums (invalidate-triggered repaint is outside this fn)\n",
           sys_timer_get_ms() - enter_ms);
    map_present_end_ms = sys_timer_get_ms();
    return true;
}

/* 使用最新 GPS 采样定位刚显示的帧。预加载完成时的中心可能仍是较早采样点，
 * 若直接静止显示，耗时较长的绘制结束后车辆会出现明显跳动。 */
static void map_preload_position_front(const utl_geo_coord_t *coord,
                                       bool *near_edge,
                                       bool *at_hard_edge)
{
    map_render_frame_info_t frame;
    int x;
    int y;

    map_preload_lock_take();
    frame = map_preload_frames[map_preload_front_index].projection;
    map_preload_lock_give();
    /* 这里不放开钳位：调用点紧跟 map_preload_present_ready()，那个函数刚把画布
     * 摆到中性位置、缓冲也换成了新帧。若传的是平移中心，此时新帧的中心正好落在
     * 中性位置上，钳位是空操作；万一传的是车辆坐标，钳位才是我们要的。 */
    map_preload_canvas_position(&frame, coord, frame.heading_tenths, &x, &y,
                                near_edge, at_hard_edge, false);
    map_canvas_place(x, y);
}

#if MAP_NAV_DRAG_ENABLE
/* ===== 地图拖动（平移查看） =================================================
 * 全部状态只在 LVGL 线程读写：map_nav_drag_event_cb() 由 indev 派发，
 * map_preload_update() 由 map_timer_run_cb() 的定时器派发，两者同线程，无竞态。
 * 别的线程只读两个闸：map_nav_drag_owning（本函数自己不读，只被 worker 之外
 * 的 map_preload_update() 读）和 map_nav_pan_hold（worker 读，见 map_preload_worker
 * 里的解冻）。两者都只由本线程写，且都是"读到旧值最坏晚一拍"的量。 */
static bool       map_nav_drag_owning;    /* 已越过阈值，正在拖动 */
static lv_point_t map_nav_drag_origin;    /* PRESSED 时的触摸点 */
static int        map_nav_drag_base_x;    /* 开始拖动时画布所在的屏幕位置 */
static int        map_nav_drag_base_y;
static int        map_nav_drag_dx;        /* 本次累计位移 */
static int        map_nav_drag_dy;
static lv_point_t map_nav_drag_applied;   /* 已经 set_pos 过的位移，用于去重 */
/* 拖动用的透明接收层。事件挂它身上，不挂画布上 —— 画布是 lv_image 派生
 * (lv_image.c:763 摘掉 CLICKABLE)，而且拖动中它自己一直在动。创建点在
 * _create_canvas_method1()，随页面一起销毁。 */
static lv_obj_t  *map_nav_drag_layer;

/* 松手时若 worker 正忙，拼接请求会被 map_preload_queue() 拒掉(拼接和整帧两条路
 * 都被拒)，整次拖动就白做了。挂成待办，由 map_preload_update() 等它空下来补发。
 * map_preload_update() 每 10ms 一拍，所以 MAP_NAV_PAN_RETRY_TICKS=500 约 5 秒；
 * 一帧渲染 1~3 秒，够用；超时说明状态不对，丢掉以免永久挡住正常回中。 */
#define MAP_NAV_PAN_RETRY_TICKS 500

/* 松手后的静默窗口：连着拖几次只烘**最后一次**的中心、只换一次帧。
 * 松手就排队的话，每松一次手都是一次"排队->烘焙->换帧"：拖动 #1 烘好的帧卡在
 * 后台等上屏(map_preload_queue() 的 ready 闸)，拖动 #2 排不进去只能挂待办，
 * 而那张过期中心的帧还会先被换上来 —— 一串拖动就闪一串。
 * 窗口内每松一次手只是把中心覆盖成最新的、把倒计时重置。
 * 代价为零：拖动期间画布本来就停在手指位置、GPS 冻着，这段时间屏幕上什么都不缺，
 * 只是露出的黑边晚 300ms 才补上(烘焙本身还要 1~3 秒)。
 * 10ms 一拍(map_timer_run_cb)，30 拍 = 300ms。 */
#define MAP_NAV_PAN_SETTLE_TICKS 30
static bool     map_nav_pan_pending;
static utl_geo_coord_t map_nav_pan_center;
static int16_t  map_nav_pan_heading_tenths;
static int      map_nav_pan_retry;
static int      map_nav_pan_settle;


static bool map_nav_drag_point(lv_point_t *point)
{
    lv_indev_t *indev = lv_indev_get_act();

    if (indev == NULL) {
        return false;
    }
    lv_indev_get_point(indev, point);
    /* 兜底：驱动层理论上已经把"抬起"那一拍的无效哨兵(4095/4095)换成上一次的
     * 有效坐标，但一个 4095 落到这里会让 dx 瞬间变成 3500+，代价太大，值得再挡一道。 */
    if (point->x < 0 || point->y < 0 ||
        point->x >= SCREEN_W || point->y >= SCREEN_H) {
        return false;
    }
    return true;
}

/* 松手：按累计位移算出新的地图中心，沿用一次条带拼接重画，并把画布从这一刻起
 * 交给平移中心(map_nav_pan_hold)。**没有超时** —— 画布就停在用户拖出来的地方，
 * 直到按定位按钮才交还车辆并回到车上(见 map_navi_locate_btn_cb)。
 * GPS 已在 PRESSED 时冻住，所以车辆坐标不会再动，不会出现"画布没人管"的空档。 */
static void map_nav_drag_finish(void)
{
    map_render_frame_info_t frame;
    utl_geo_coord_t new_center;
    gfx_point_t point;
    int dx = map_nav_drag_dx;
    int dy = map_nav_drag_dy;
    int base_x = map_nav_drag_base_x;
    int base_y = map_nav_drag_base_y;

    map_nav_drag_owning = false;
    map_nav_drag_dx = 0;
    map_nav_drag_dy = 0;
    map_nav_drag_applied.x = 0;
    map_nav_drag_applied.y = 0;

    /* 这里**不要**把画布摆回中性位置 —— 那正是"松手回弹一下"的来源。
     * 画布留在手指松开的地方，等平移帧渲好、map_preload_present_ready() 用中性
     * 位置 + 新内容一次性换掉，视觉上就是连续的。若这次平移最终没排上队，下一拍
     * map_preload_update() 会把画布摆回车辆处，也不会留在原地。
     *
     * (这也是拖动期间必须早退的第二个理由：那个函数每拍都在摆画布，不早退就留不住
     * 手指的位置。) */

    if (dx == 0 && dy == 0) {
        return;
    }
    if (!map_preload_front_valid) {
        return;
    }

    map_preload_lock_take();
    frame = map_preload_frames[map_preload_front_index].projection;
    map_preload_lock_give();

    point.x = SCREEN_W / 2 - base_x - dx;
    point.y = SCREEN_H / 2 - base_y - dy;
    /* 画布带着转弯动画的残留角时，屏幕中心对应的是"旋转显示之后"的画布像素，
     * 得先按枢轴反旋回去再投影，否则拖出来的中心会偏一个角度。 */
    if (map_turn_anim_applied_tenth != 0) {
        double a = -(double)map_turn_anim_applied_tenth * MAP_PRELOAD_PI / 1800.0;
        double s = sin(a);
        double c = cos(a);
        double px = (double)map_turn_anim_pivot_x;
        double py = (double)map_turn_anim_pivot_y;
        double dxp = (double)point.x - px;
        double dyp = (double)point.y - py;

        point.x = (int32_t)lround(c * dxp - s * dyp + px);
        point.y = (int32_t)lround(s * dxp + c * dyp + py);
    }
    if (!map_preload_canvas_to_coord(&frame, &point, &new_center)) {
        return;
    }


    map_nav_pan_center = new_center;
    map_nav_pan_heading_tenths = frame.heading_tenths;
    map_nav_pan_hold = true;

    /* 松手这一拍**不排队**，只把中心挂成待办，由 map_preload_update() 的静默窗口
     * 在最后一次松手满 300ms 后才排一次：连着拖几次只烘最后一次的中心、只换一次
     * 帧，而不是每松一次手就烘一次换一次。见 MAP_NAV_PAN_SETTLE_TICKS。
     * 中心记的是绝对经纬度，等哪一帧当上 front，map_preload_queue_stitch() 会重新
     * 按那一帧算 offset，所以延后排队几何上依然正确。 */
    map_nav_pan_pending = true;
    map_nav_pan_settle = MAP_NAV_PAN_SETTLE_TICKS;
    map_nav_pan_retry = 0;
    printf("[MAP_DRAG] pan armed dx=%d dy=%d\n", dx, dy);
}

static void map_nav_drag_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_point_t point;

    if (code == LV_EVENT_PRESSED) {
        map_nav_drag_owning = false;
        map_nav_drag_dx = 0;
        map_nav_drag_dy = 0;
        map_nav_drag_applied.x = 0;
        map_nav_drag_applied.y = 0;
        /* 从这一刻起压住换帧(MAP_NAV_PRESENT_HOLD)，不等越过拖动阈值：
         * 上一次拖动排好、已经烘好但还没上屏的那张是**上一个中心**，手指一沾屏幕
         * 就该作废重排，而不是趁用户正在看的时候换上来。 */
        map_nav_drag_holding = true;

#if MAP_NAV_ARROW_HOLD_ENABLE
        /* 拐弯冻结只管旋转动画那几拍；用户一碰屏幕就放开 —— 拖动时画布在动，
         * 箭头必须跟着画布走(map_canvas_place -> map_nav_arrow_sync)。 */
        map_nav_arrow_hold = false;
#endif

        /* 手指一沾屏幕就冻住 GPS —— 不等越过拖动阈值，也不等别的什么条件。
         * 这一冻没有对应的解冻点：只有定位按钮会解冻(见 map_navi_locate_btn_cb)。
         * 所以轻点一下地图也是"停下来看看"，要回到车上得按定位键。 */
        if (!map_simulated_gps_is_paused()) {
            map_simulated_gps_set_paused(true);
            printf("[MAP_DRAG] press: gps paused\n");
        }
        /* 冻结权交给用户：这一冻归定位按钮解，不能再被"整帧烘完"顺手解开
         * （烘整帧冻的那次是我们自己的，见 map_bake_gps_thaw）。 */
        map_gps_frozen_by_bake = false;

        if (map_nav_drag_point(&map_nav_drag_origin)) {
            /* 阈值未越过前先按当前值记一份，越过时再刷新。 */
            /* 用记账值，不用 lv_obj_get_x()：那个读的是已布局坐标
             * (lv_obj_pos.c:643)，刚摆完会拿到上一趟布局的旧值。 */
            map_nav_drag_base_x = map_canvas_pos_x;
            map_nav_drag_base_y = map_canvas_pos_y;
        }
        return;
    }

    if (code == LV_EVENT_PRESSING) {
        if (!map_nav_drag_point(&point)) {
            return;
        }

        map_nav_drag_dx = point.x - map_nav_drag_origin.x;
        map_nav_drag_dy = point.y - map_nav_drag_origin.y;

        if (!map_nav_drag_owning) {
            if (abs(map_nav_drag_dx) < MAP_NAV_DRAG_THRESHOLD_PX &&
                abs(map_nav_drag_dy) < MAP_NAV_DRAG_THRESHOLD_PX) {
                return;
            }
            /* 越过阈值这一刻画布可能已被上一拍摆过，以此刻的位置为基准。 */
            /* 用记账值，不用 lv_obj_get_x()：那个读的是已布局坐标
             * (lv_obj_pos.c:643)，刚摆完会拿到上一趟布局的旧值。 */
            map_nav_drag_base_x = map_canvas_pos_x;
            map_nav_drag_base_y = map_canvas_pos_y;
            map_nav_drag_owning = true;
            /* GPS 在 PRESSED 那一刻已经冻住了，这里不用再冻。 */
            printf("[MAP_DRAG] begin at (%d,%d)\n",
                   map_nav_drag_base_x, map_nav_drag_base_y);
        }

        /* 不钳位：横向本来就没有预留区(min_x = SCREEN_W - CANVAS_W = 0)，
         * 四周露黑边是用户明确接受的。 */
        if (map_nav_drag_dx != map_nav_drag_applied.x ||
            map_nav_drag_dy != map_nav_drag_applied.y) {
            /* lv_obj_set_pos() 会 invalidate 整块画布，屏上重画一次 1.2MB 级的
             * PSRAM 读取 —— 这是拖动唯一的重活，位置没变就别重复触发。 */
            /* 拖动放行箭头：画布已经在跟手，箭头不跟着走会和车脱开。 */
            map_nav_arrow_follow_drag = true;
            map_canvas_place(map_nav_drag_base_x + map_nav_drag_dx,
                             map_nav_drag_base_y + map_nav_drag_dy);
            map_nav_arrow_follow_drag = false;
            map_nav_drag_applied.x = map_nav_drag_dx;
            map_nav_drag_applied.y = map_nav_drag_dy;
        }
        return;
    }

    /* RELEASED / PRESS_LOST。没越过阈值就不算拖动，什么都不做。 */
    map_nav_drag_holding = false;
    if (map_nav_drag_owning) {
        printf("[MAP_DRAG] end dx=%d dy=%d\n",
               map_nav_drag_dx, map_nav_drag_dy);
        map_nav_drag_finish();
    }
}
#endif /* MAP_NAV_DRAG_ENABLE */

static void map_preload_update(const utl_geo_coord_t *coord)
{
    map_render_frame_info_t frame;
    int x;
    int y;
    int16_t heading_tenths;
    bool near_edge;
    bool at_hard_edge;
    bool heading_changed;
#if MAP_NAV_TURN_ANIM_ENABLE
    int32_t drift;   /* 当前航向相对前台帧烘焙航向的漂移量，也就是画布该摆的角 */
#endif

    if (coord == NULL || g_home_canvas == NULL) {
        return;
    }

#if MAP_NAV_DRAG_ENABLE
    /* 拖动期间不摆画布、不排队、不呈现 —— 用户要求"拖动时不进行其它任务"。
     * 画布位置由 map_nav_drag_event_cb() 直接跟手，本函数若继续跑会在 10ms 内
     * 把它摆回去。
     *
     * GPS 的冻/解冻与本函数无关：冻在按下屏幕那一刻，解冻归定位按钮，中间
     * 没有人碰。所以拖动期间早退不需要额外做什么补偿。 */
    if (map_nav_drag_owning) {
        return;
    }

    /* 平移保持**没有超时**：map_nav_pan_hold 只由定位按钮清(见 map_navi_locate_btn_cb)。
     * 早先这里有一条"保持 2 秒到点自动恢复 GPS + 交还画布"，它会把用户拖出来的
     * 位置自己抹掉，与"只有按定位键才回到车上"冲突，已删。 */
#endif

    heading_changed = map_preload_heading_update(coord);
    heading_tenths = map_preload_heading_tenths;

    /* 航向跳变：相邻两次采样之间就转了 >= 45 度(急转，或最近线段索引在拐角处
     * 跳到另一条路上)，立刻烘一张整帧 —— HEAD 原有的语义，保留。
     *
     * 下面还有一条按"当前航向 vs 前台帧烘焙航向"的**累计**漂移判的，覆盖慢速
     * 持续转弯(每拍只变几度，采样间永远到不了阈值)。两条都不能少：只留漂移那条
     * 的话，一旦漂移因为任何原因不增(例如航向卡住)，地图就既不转也不重烘，
     * 而 HEAD 里地图正是靠这一条在转的。 */
    if (heading_changed) {
        /* 拐弯的整帧按车辆画，不能被上一拍挂着的缩放中心顶掉。 */
        map_preload_full_use_draw_coord = false;
#if MAP_PRELOAD_FRAME_DOUBLE || !MAP_NAV_TURN_ANIM_ENABLE
        map_preload_need_full_frame = true;
        map_preload_force_present = true;
#else
        /* 单缓冲：**先让这段转弯动画自己转完，再按新航向排整帧**。
         * 立刻排帧的话，换帧时画布还在动画的半路，新帧一上来角度就跳到新航向，
         * 屏幕边上会漏出底色垫层 —— 视觉上就是"闪一下、露一块空白边"。
         * 等动画转完再换，换帧时画布角已经在新航向上，residual 角 ≈ 0，
         * 换帧那一拍几何上是连续的。 */
        map_turn_bake_pending = true;
#endif
#if MAP_NAV_TURN_ANIM_ENABLE
        /* 标成"本显示纪元已排过"，否则下面按累计漂移那条会在同一轮里再排一次，
         * 走到 map_preload_need_full_frame 那支把刚烘好的后台帧丢掉重排
         * (永远换不上来)。bake_done 在每次换帧时清零。 */
        map_turn_anim_bake_done = true;
#endif
    }

#if !MAP_PRELOAD_FRAME_DOUBLE
    /* 单缓冲：帧就是屏幕上那块内存，烘完这一拍**必须**立刻扶正（摆回中性位、
     * 重投箭头、叠路线和地名）。像素已经是新的、位置还是旧的，再多等一拍画面
     * 就是错位的；force_present/贴边/动画结束那些闸都是双缓冲才有的奢侈。 */
    if (map_preload_present_ready()) {
        map_preload_force_present = false;
        map_preload_position_front(MAP_NAV_POS_COORD(coord), &near_edge, &at_hard_edge);
        return;
    }
#endif

#if !MAP_PRELOAD_FRAME_DOUBLE
    /* 单缓冲：worker 正在写屏幕上那块画布（或写完还没扶正）—— 这一拍**定时器**
     * 不动画面，否则 GPS 会把画布挪到半成品像素上去。
     *
     * 这道闸只拦定时器这条线：拖动是由 map_nav_drag_event_cb() 直接调
     * map_canvas_place() 的，那个入口必须一直敞开 —— "能连续拖动、能打断正在
     * 加载的画布"就靠这一点（与移植初版一致）。 */
    if (map_preload_visual_frozen()) {
        return;
    }
#endif

    if (!map_preload_front_valid) {
        /* 首帧一旦开始绘制便不能因后续 GPS 采样被丢弃。先显示一张可用帧，
         * 再按最新航向补画，避免启动阶段不断废弃帧导致长时间黑图。 */
        if (map_preload_present_ready()) {
            map_preload_position_front(MAP_NAV_POS_COORD(coord), &near_edge, &at_hard_edge);
        } else if (!map_preload_busy && !map_preload_request_pending) {
            if (map_preload_queue_full(coord, heading_tenths)) {
                map_bake_gps_freeze();
            }
        }
        return;
    }

    map_preload_lock_take();
    frame = map_preload_frames[map_preload_front_index].projection;
    map_preload_lock_give();
    /* 前台帧可能仍是拐弯前航向。冻结期间使用触发拐弯的最后坐标，不能使用
     * 新航向覆盖旧帧；待目标航向帧显示后才恢复 GPS 的位置推进。 */
    map_preload_canvas_position(&frame, MAP_NAV_POS_COORD(coord),
                                frame.heading_tenths, &x, &y, &near_edge,
                                &at_hard_edge, map_nav_pan_hold);
    /* 摆位挪到转弯动画同步之后再做（见下面的 map_canvas_place 调用）——原来
     * 摆位时画布还是上一次的角度，随后 apply() 才落新角度，两者不配套。 */

#if MAP_NAV_TURN_ANIM_ENABLE && !MAP_PRELOAD_FRAME_DOUBLE
    /* 单缓冲：这一段动画刚跑完，把攒着的"该重烘"落地。必须在下面算漂移之前 ——
     * 同一拍里 need_full_frame 要能走到排队那一支。
     *
     * 超时兜底(MAP_TURN_BAKE_WAIT_MAX_TICKS)：待办挂上之后如果动画压根没跑起来
     * (例如航向跳变那一支挂的待办，但相对前台帧的漂移已经很小、动画不会启动)，
     * seg_done 永远不会来，下面"待办期间不排帧"会把所有重烘永久堵死。 */
    if (map_turn_bake_pending) {
        if (map_turn_seg_done ||
            ++map_turn_bake_wait_ticks > MAP_TURN_BAKE_WAIT_MAX_TICKS) {
            map_turn_bake_pending = false;
            map_turn_seg_done = false;
            map_turn_bake_wait_ticks = 0;
            map_preload_need_full_frame = true;
            map_preload_force_present = true;
        }
    } else {
        /* 没有待办，但动画刚跑完、画布上还留着角度：**旋转之后必须换帧**。
         * 不换的话地图一直停在旋转过的旧位图上(发虚、外圈缺像素)，要等航向
         * 累计漂到 45 度才换。转回 0 度的情况不用烘，直接丢掉这个一次性标志。 */
        if (map_turn_seg_done && map_turn_anim_applied_tenth != 0) {
            map_preload_need_full_frame = true;
            map_preload_force_present = true;
        }
        map_turn_seg_done = false;
        map_turn_bake_wait_ticks = 0;
    }
#endif

#if MAP_NAV_TURN_ANIM_ENABLE
    /* 画布该摆的角度 = 当前航向相对前台帧烘焙航向的漂移量(推导见文件上方)。
     * 先跟一次动画，再按同一个漂移量决定要不要排整帧 —— 两者必须用同一个数，
     * 否则会出现"转过去了却没烘帧"或反之。 */
    /* 基准必须用"屏幕上这张帧"的烘焙航向：单缓冲下 frame 里的 projection
     * 可能已经被 worker 改成正在烘的新帧了。 */
    drift = map_angle_delta_tenth_deg(heading_tenths,
                                      map_preload_front_valid
                                      ? map_front_heading_tenths
                                      : frame.heading_tenths);
    map_turn_anim_sync(drift);

#if MAP_NAV_ARROW_HOLD_ENABLE
    /* 拐弯窗口判定要用**实际**航向漂移：它问的是"车真的在转弯了吗"，跟画布
     * 摆多少度无关。放在动画同步之后，这样这一拍刚被动画置上的
     * map_turn_anim_active 也能算进去。 */
    map_nav_arrow_hold_tick(drift);
#endif

    /* 画布位置在"角度已经落好"之后再摆：map_canvas_place() 会顺带更新枢轴和
     * 箭头，按最新角度/位置做一次，避免本拍里角度和位置不配套。 */
    map_canvas_place(x, y);

#if MAP_PRELOAD_FRAME_DOUBLE
    /* 漂移 >= 45 度：后台烘一张整帧，动画照常继续转(不停、不回退)，烘好之后
     * 由下面 force_present 那一处换上来。一轮转弯只排一张：bake_done 防止每拍
     * 都因为阈值仍满足而去 discard_ready_back() 把刚烘好的帧丢掉重排。 */
    if (!map_turn_anim_bake_done &&
        abs((int)drift) >= MAP_NAV_TURN_ANIM_BAKE_TENTH_DEG) {
        map_preload_need_full_frame = true;
        map_preload_force_present = true;
    }
#else
    /* 单缓冲：慢速持续转弯只记"该重烘了"，真排帧推迟到这段动画跑完(seg_done)。
     * 待办一旦挂上就**保持**到真排出去为止 —— 上面 heading_changed 那一支也挂这个
     * 标志；每拍按当前 drift 重算会把刚挂上的待办当场抹掉，那次重烘就永远不发生。 */
    if (!map_turn_anim_bake_done &&
        abs((int)drift) >= MAP_NAV_TURN_ANIM_BAKE_TENTH_DEG &&
        !map_turn_bake_pending) {
        map_turn_bake_pending = true;
    }
#endif
#endif

    if (map_preload_need_full_frame) {
        /* 中心：缩放引起的整帧必须按 m_draw_coord 画(见 map_preload_full_use_draw_coord
         * 的注释)，其余(拐弯)按车辆坐标。用完即清标志，免得后面某一拍的拐弯整帧
         * 也被带到地图中心上去。 */
        const utl_geo_coord_t *full_center = coord;

        if (map_preload_full_use_draw_coord) {
            full_center = &map_preload_full_center;
        }

        /* 已完成但尚未显示的旧航向帧不能抢占转弯帧；工作中的渲染不能中断，
         * 但前台帧仍照常移动。 */
        map_preload_discard_ready_back("turn redraw");
        if (map_preload_queue_full(full_center, heading_tenths)) {
            map_preload_need_full_frame = false;
            map_preload_full_use_draw_coord = false;
            /* 整帧要烘几百毫秒，这期间冻住采样，换帧时车辆还在原地。 */
            map_bake_gps_freeze();
#if MAP_NAV_TURN_ANIM_ENABLE
            map_turn_anim_bake_done = true;
#endif
#if !MAP_PRELOAD_FRAME_DOUBLE && MAP_NAV_TURN_ANIM_ENABLE
            /* 已经按当前航向排了整帧，挂着的转弯待办不再需要。 */
            map_turn_bake_pending = false;
            map_turn_bake_wait_ticks = 0;
#endif
        }
        return;
    }

#if !MAP_PRELOAD_FRAME_DOUBLE && MAP_NAV_TURN_ANIM_ENABLE
    /* 转弯待办期间这一拍不排任何别的帧（贴边、回中、平移都往后让）。
     * 必须放在上面 need_full_frame 那一支**之后**：待办正是靠那一支真正排出去的，
     * 放在它前面就会把待办自己堵死。 */
    if (map_turn_bake_pending) {
        return;
    }
#endif

#if MAP_NAV_DRAG_ENABLE
    /* 松手时挂下的那次平移在这里落地。放在 force_present 之前：平移是用户刚做的
     * 动作，优先于常规的回中拼接。
     *
     * 分两段：静默窗口内只倒计时不排队（连着拖几次只烘最后一次，见
     * MAP_NAV_PAN_SETTLE_TICKS）；到点后先丢掉后台那些**过期中心**的帧再排 ——
     * 不丢的话 map_preload_queue() 的 ready 闸会把这次排队一直拒到重试超时，
     * 而它一旦被换上来就是"闪回上一个拖动位置"。
     *
     * 中心记的是绝对经纬度，等哪一帧当上 front，map_preload_queue_stitch() 会按
     * 那一帧重新算 offset，所以延后排队几何上依然正确。 */
    if (map_nav_pan_pending) {
        /* 手势进行中（手指还按着，可能还没越过拖动阈值）不仅不排、连倒计时也停：
         * 用户还在摆位置，窗口该从**最后一次**松手起算。 */
        if (map_nav_drag_holding) {
            /* 什么都不做，等松手 */
        } else if (map_nav_pan_settle > 0) {
            map_nav_pan_settle--;
        } else {
            map_preload_discard_ready_back("pan rebake");
            if (map_preload_queue_stitch(&map_nav_pan_center, &frame) ||
                map_preload_queue_full(&map_nav_pan_center, map_nav_pan_heading_tenths)) {
                map_nav_pan_pending = false;
                map_preload_force_present = true;
                printf("[MAP_DRAG] pan queued after settle\n");
            } else if (++map_nav_pan_retry > MAP_NAV_PAN_RETRY_TICKS) {
                /* 补不上就放弃，免得一直挡着正常回中。保持窗口到点仍会解冻 GPS。 */
                map_nav_pan_pending = false;
                printf("[MAP_DRAG] pan dropped after %d retries\n",
                       MAP_NAV_PAN_RETRY_TICKS);
            }
        }
    }
#endif

    /* 拐弯帧完成后立即切换。旧帧在整个后台绘制期间仍按自身坐标持续跟随。
     *
     * **动画期间不换帧**：用户要的是"旋转完再将后台绘制的帧替换上来"。整帧通常
     * 比动画(180~450ms)先烘好，force_present 会一直挂到动画跑完那一拍才生效；
     * 反过来若整帧没烘好，动画停在目标角上等着，烘好就换 —— 两条路都走这里。
     *
     * **手势/平移待办期间也不换帧**（MAP_NAV_PRESENT_HOLD）：后台那张是上一个
     * 中心，换上来就是"闪回上一个拖动位置"。 */
    if (map_preload_force_present && !MAP_NAV_PRESENT_HOLD &&
        !MAP_NAV_TURN_ANIM_ACTIVE() && map_preload_present_ready()) {
        map_preload_force_present = false;
        map_preload_position_front(MAP_NAV_POS_COORD(coord), &near_edge, &at_hard_edge);
        return;
    }

    /* 航向变化已在上方优先排队完整帧；稳定航向可复用旋转后的重叠区。
     * 平移保持期间不排：这里的 coord 是车辆坐标，按它拼就是回中，会把用户刚做的
     * 平移当场抹掉。回中由上面的保持到点负责。 */
    if (near_edge && MAP_NAV_DRAG_PAN_HOLD_OK) {
        if (!map_preload_queue_stitch(coord, &frame)) {
            (void)map_preload_queue_full(coord, frame.heading_tenths);
        }
    }
    /* 这里也要压住手势/平移待办：画布推到行程尽头时它不看 force_present 就换帧，
     * 平移期间纵向正好经常落在尽头(y 被拖出屏幕外)。 */
    if (at_hard_edge && !MAP_NAV_PRESENT_HOLD &&
        !MAP_NAV_TURN_ANIM_ACTIVE() && map_preload_present_ready()) {
        map_preload_position_front(MAP_NAV_POS_COORD(coord), &near_edge, &at_hard_edge);
    }
}
#endif /* YADI_MAP_DOUBLE_BUFFER_PRELOAD */

/* 填充 Buffer 中的一个像素矩形。 */
static void map_fill_canvas_rect(lv_color_t *buf, int32_t canvas_width,
                                 int32_t canvas_height, int32_t x,
                                 int32_t y, int32_t width, int32_t height,
                                 gfx_color_t color)
{
    gfx_color_t *line;
    int32_t row;
    int32_t col;

    if (buf == NULL || canvas_width <= 0 || canvas_height <= 0 ||
        width <= 0 || height <= 0) {
        return;
    }

    if (x < 0) {
        width += x;
        x = 0;
    }
    if (y < 0) {
        height += y;
        y = 0;
    }
    if (x + width > canvas_width) {
        width = canvas_width - x;
    }
    if (y + height > canvas_height) {
        height = canvas_height - y;
    }
    if (width <= 0 || height <= 0) {
        return;
    }

    /* 画布是 RGB565(2 字节/像素)，必须按 gfx_color_t(uint16_t) 寻址写入。
     * 原来按 lv_color_t(3 字节 {blue,green,red}) 写，步长是实际的 1.5 倍且
     * 每像素写 3 字节，填满整块时越界约 835KB，打坏后面的 PSRAM 堆块头。 */
    for (row = 0; row < height; row++) {
        line = (gfx_color_t *)buf + (y + row) * canvas_width + x;

        for (col = 0; col < width; col++) {
            line[col] = color;
        }
    }
}

/* 清空平移后露出的像素区域。 */
static void map_drag_clear_exposed(lv_color_t *target,
                                   int offset_x, int offset_y)
{
    int overlap_y;
    int overlap_h;

    if (target == NULL) {
        return;
    }

    /* 上下移动露出的横带占满画布宽度。 */
    if (offset_y > 0)
        map_fill_canvas_rect(target, gfx_wdth, gfx_hght, 0, 0,
                             gfx_wdth, offset_y, MAP_BACKGROUND_COLOR);
    else if (offset_y < 0)
        map_fill_canvas_rect(target, gfx_wdth, gfx_hght, 0,
                             gfx_hght + offset_y, gfx_wdth, -offset_y,
                             MAP_BACKGROUND_COLOR);

    /* 左右移动露出的竖带只清空与旧帧仍重叠的高度，避免重复处理角落。 */
    overlap_y = offset_y > 0 ? offset_y : 0;
    overlap_h = gfx_hght - abs(offset_y);
    if (offset_x > 0)
        map_fill_canvas_rect(target, gfx_wdth, gfx_hght, 0, overlap_y,
                             offset_x, overlap_h, MAP_BACKGROUND_COLOR);
    else if (offset_x < 0)
        map_fill_canvas_rect(target, gfx_wdth, gfx_hght,
                             gfx_wdth + offset_x, overlap_y,
                             -offset_x, overlap_h, MAP_BACKGROUND_COLOR);
}

/* 在单个地图 Buffer 中移动重叠像素。 */
static bool map_shift_overlap_inplace(lv_color_t *buf,
                                      int offset_x, int offset_y)
{
    int src_x;
    int src_y;
    int dst_x;
    int dst_y;
    int copy_w;
    int copy_h;
    int row;

    if (buf == NULL || (offset_x == 0 && offset_y == 0) ||
        abs(offset_x) >= gfx_wdth || abs(offset_y) >= gfx_hght) {
        return false;
    }

    src_x = offset_x > 0 ? 0 : -offset_x;
    dst_x = offset_x > 0 ? offset_x : 0;
    src_y = offset_y > 0 ? 0 : -offset_y;
    dst_y = offset_y > 0 ? offset_y : 0;
    copy_w = gfx_wdth - abs(offset_x);
    copy_h = gfx_hght - abs(offset_y);

    /* 纯纵向平移时，重叠区域连续，可一次搬移。 */
    /* buf 实为 RGB565(2 字节/像素)，按 gfx_color_t 计算步长和搬移字节数；
     * 按 lv_color_t(3 字节) 会 1.5 倍步长越界读写。 */
    if (offset_x == 0) {
        memmove((gfx_color_t *)buf + dst_y * gfx_wdth,
                (gfx_color_t *)buf + src_y * gfx_wdth,
                (size_t)copy_w * copy_h * sizeof(gfx_color_t));
        return true;
    }

    if (offset_y > 0) {
        for (row = copy_h - 1; row >= 0; row--) {
            memmove((gfx_color_t *)buf + (dst_y + row) * gfx_wdth + dst_x,
                    (gfx_color_t *)buf + (src_y + row) * gfx_wdth + src_x,
                    (size_t)copy_w * sizeof(gfx_color_t));
        }
    } else {
        for (row = 0; row < copy_h; row++) {
            memmove((gfx_color_t *)buf + (dst_y + row) * gfx_wdth + dst_x,
                    (gfx_color_t *)buf + (src_y + row) * gfx_wdth + src_x,
                    (size_t)copy_w * sizeof(gfx_color_t));
        }
    }

    return true;
}

/* 构造露出区域的地理查询矩形；横、竖区域不重叠。 */
static void map_drag_build_rects(int offset_x, int offset_y,
                                 tree_rect_t *horizontal,
                                 tree_rect_t *vertical)
{
    double lon_span;
    double lat_span;
    double x_query_fraction;
    double y_query_fraction;
    double horizontal_lat;

    if (horizontal == NULL || vertical == NULL ||
        gfx_wdth <= 0 || gfx_hght <= 0) {
        return;
    }

    memset(horizontal, 0, sizeof(*horizontal));
    memset(vertical, 0, sizeof(*vertical));
    lon_span = m_coord_max.longitude - m_coord_min.longitude;
    lat_span = m_coord_max.latitude - m_coord_min.latitude;
    if (lon_span <= 0.0 || lat_span <= 0.0) {
        return;
    }

    /* 查询区域额外扩展 10 px，避免宽道路在拼接边界被裁断。 */
    x_query_fraction = (double)abs(offset_x) / (double)gfx_wdth +
                       10.0 / (double)gfx_wdth;
    y_query_fraction = (double)abs(offset_y) / (double)gfx_hght +
                       10.0 / (double)gfx_hght;
    if (x_query_fraction > 1.0) {
        x_query_fraction = 1.0;
    }
    if (y_query_fraction > 1.0) {
        y_query_fraction = 1.0;
    }

    if (offset_y > 0) {
        horizontal->box[0] = m_coord_min.longitude;
        horizontal->box[1] = m_coord_max.latitude - lat_span * y_query_fraction;
        horizontal->box[2] = m_coord_max.longitude;
        horizontal->box[3] = m_coord_max.latitude;
    } else if (offset_y < 0) {
        horizontal->box[0] = m_coord_min.longitude;
        horizontal->box[1] = m_coord_min.latitude;
        horizontal->box[2] = m_coord_max.longitude;
        horizontal->box[3] = m_coord_min.latitude + lat_span * y_query_fraction;
    }

    if (offset_x > 0) {
        vertical->box[0] = m_coord_min.longitude;
        vertical->box[2] = m_coord_min.longitude + lon_span * x_query_fraction;
    } else if (offset_x < 0) {
        vertical->box[0] = m_coord_max.longitude - lon_span * x_query_fraction;
        vertical->box[2] = m_coord_max.longitude;
    } else {
        return;
    }

    if (offset_y > 0) {
        horizontal_lat = m_coord_max.latitude - lat_span * y_query_fraction;
        vertical->box[1] = m_coord_min.latitude;
        vertical->box[3] = horizontal_lat;
    } else if (offset_y < 0) {
        horizontal_lat = m_coord_min.latitude + lat_span * y_query_fraction;
        vertical->box[1] = horizontal_lat;
        vertical->box[3] = m_coord_max.latitude;
    } else {
        vertical->box[1] = m_coord_min.latitude;
        vertical->box[3] = m_coord_max.latitude;
    }

}

static bool map_drag_rect_valid(const tree_rect_t *rect)
{

    return rect != NULL && rect->box[2] > rect->box[0] &&
           rect->box[3] > rect->box[1];
}

/* 补绘一个有效矩形中的底图和名称候选。 */
static void map_drag_draw_callbacks(const tree_rect_t *rect)
{
    u32 phase_begin;

    if (!map_drag_rect_valid(rect)) {
        return;
    }

    phase_begin = sys_timer_get_ms();
    landuse_callback((tree_rect_t *)rect);
    map_perf_record(MAP_PERF_STITCH_LANDUSE,
                    sys_timer_get_ms() - phase_begin);

    phase_begin = sys_timer_get_ms();
#if (ROAD_ENABLE == 1)
    /* 颜色层级覆盖只在道路回调期间打开，其它层关着，见 map_task.c 的同名宏。 */
#if MAP_COLOR_LAYER_ENABLE
    gfx_set_color_layer(true);
#endif
    loads_callback((tree_rect_t *)rect);
#if MAP_COLOR_LAYER_ENABLE
    gfx_set_color_layer(false);
#endif
    map_perf_record(MAP_PERF_STITCH_ROADS,
                    sys_timer_get_ms() - phase_begin);
#endif

    phase_begin = sys_timer_get_ms();
    poi_callback((tree_rect_t *)rect);
    map_perf_record(MAP_PERF_STITCH_POI,
                    sys_timer_get_ms() - phase_begin);
}

/* 平移并压缩仍在 cbuf1 内的名称候选，为新露出区域腾出候选槽。 */
static int map_shift_cached_name_list(gps_map_name_t *names,
                                      int offset_x, int offset_y)
{
    int i;
    int kept = 0;

    for (i = 0; i < MAP_BUILDING_COUNT_NEW; i++) {
        gps_map_name_t *name = &names[i];
        int j;

        if (name->building_name[0] == '\0') {
            continue;
        }

        name->building_coord.x += offset_x;
        name->building_coord.y += offset_y;
        for (j = 0; j < 4; j++) {
            name->building_area[j].x += offset_x;
            name->building_area[j].y += offset_y;
        }
        for (j = 0; j < 2; j++) {
            name->building_text_region[j].x += offset_x;
            name->building_text_region[j].y += offset_y;
        }

        if (name->building_coord.x < 0 || name->building_coord.x >= gfx_wdth ||
            name->building_coord.y < 0 || name->building_coord.y >= gfx_hght) {
            continue;
        }

        if (kept != i) {
            memcpy(&names[kept], name, sizeof(*name));
        }
        kept++;
    }

    if (kept < MAP_BUILDING_COUNT_NEW)
        memset(&names[kept], 0, sizeof(*names) *
               (MAP_BUILDING_COUNT_NEW - kept));
    return kept;
}

/* 名称候选与 cbuf1 共用 Buffer 坐标，拼接后必须同步更新。 */
static void map_shift_cached_label_candidates(int offset_x, int offset_y)
{
    extern gps_map_name_t map_building_new[3][MAP_BUILDING_COUNT_NEW];
    extern gps_map_name_t map_poi_new[3][MAP_BUILDING_COUNT_NEW];
    extern int building_name_count;
    extern int poi_name_count;

    building_name_count = map_shift_cached_name_list(map_building_new[0],
                          offset_x, offset_y);
    poi_name_count = map_shift_cached_name_list(map_poi_new[0],
                     offset_x, offset_y);
    if (building_name_count >= MAP_BUILDING_COUNT_NEW) {
        building_name_count = MAP_BUILDING_COUNT_NEW - 1;
    }
    if (poi_name_count >= MAP_BUILDING_COUNT_NEW) {
        poi_name_count = MAP_BUILDING_COUNT_NEW - 1;
    }

    /* POI 采集在满槽时会被关闭；压缩后允许补绘区域继续采集。 */
    set_poi_get_flag(true);
}

/* 平移路线缓存并重新绘制路线。 */
static void map_shift_and_redraw_route(int offset_x, int offset_y)
{
    lv_draw_line_dsc_t line_dsc;
    lv_point_t line_temp[LVGL_DRAW_LINE_NUM];
    extern gfx_point_t lvgl_draw_line[LVGL_DRAW_LINE_NUM];
    extern uint16_t lvgl_draw_line_count;
    uint16_t line_cnt = lvgl_draw_line_count;
    int i;

    if (g_home_canvas == NULL) {
        return;
    }

    if (line_cnt > LVGL_DRAW_LINE_NUM) {
        line_cnt = LVGL_DRAW_LINE_NUM;
    }
    if (line_cnt < 2) {
        return;
    }

    lv_draw_line_dsc_init(&line_dsc);
    line_dsc.color = lv_palette_main(LV_PALETTE_DEEP_PURPLE);
    line_dsc.width = 10;
    line_dsc.round_start = 1;
    line_dsc.round_end = 1;

    for (i = 0; i < (int)line_cnt; i++) {
        lvgl_draw_line[i].x += offset_x;
        lvgl_draw_line[i].y += offset_y;
        line_temp[i].x = lvgl_draw_line[i].x;
        line_temp[i].y = lvgl_draw_line[i].y;
    }

    lv_canvas_draw_line(g_home_canvas, line_temp, line_cnt, &line_dsc);
}

/* 在 cbuf1 内平移并补绘地图；offset 为未旋转的 Buffer 坐标。 */
static bool map_nav_stitch_single_buf(int offset_x, int offset_y,
                                      double map_angle)
{
    tree_rect_t horizontal;
    tree_rect_t vertical;
    double lon_span;
    double lat_span;
    int route_offset_x = offset_x;
    int route_offset_y = offset_y;
    u32 phase_begin;
    u32 exposed_pixels;

    if (cbuf1 == NULL) {
        return false;
    }

    lon_span = m_coord_max.longitude - m_coord_min.longitude;
    lat_span = m_coord_max.latitude - m_coord_min.latitude;
    if (lon_span <= 0.0 || lat_span <= 0.0) {
        return false;
    }

    phase_begin = sys_timer_get_ms();
    if (!map_shift_overlap_inplace(cbuf1, offset_x, offset_y)) {
        return false;
    }
    map_perf_record(MAP_PERF_STITCH_MOVE, sys_timer_get_ms() - phase_begin);
    exposed_pixels = (u32)abs(offset_y) * (u32)gfx_wdth +
                     (u32)abs(offset_x) *
                     (u32)(gfx_hght - abs(offset_y));
    map_perf_record(MAP_PERF_STITCH_EXPOSED_PIXELS, exposed_pixels);
    map_stitch_last_buffer_offset_x = offset_x;
    map_stitch_last_buffer_offset_y = offset_y;
    map_stitch_last_exposed_pixels = exposed_pixels;
    map_stitch_last_exposed_percent =
        exposed_pixels * 100U / ((u32)gfx_wdth * (u32)gfx_hght);

    phase_begin = sys_timer_get_ms();
    /* 用实际像素位移更新地图中心。 */
    m_draw_coord.longitude -= lon_span * (double)offset_x / (double)gfx_wdth;
    m_draw_coord.latitude += lat_span * (double)offset_y / (double)gfx_hght;
    m_coord_min = m_coord_max = m_draw_coord;
    mlp_ratio_cal(m_draw_coord, scale_count);
    map_drag_build_rects(offset_x, offset_y, &horizontal, &vertical);
    map_shift_cached_label_candidates(offset_x, offset_y);
    map_perf_record(MAP_PERF_STITCH_PROJECTION,
                    sys_timer_get_ms() - phase_begin);

    map_buf = cbuf1;
    phase_begin = sys_timer_get_ms();
    map_drag_clear_exposed(cbuf1, offset_x, offset_y);
    map_perf_record(MAP_PERF_STITCH_CLEAR, sys_timer_get_ms() - phase_begin);
    map_drag_draw_callbacks(&horizontal);
    map_drag_draw_callbacks(&vertical);
    phase_begin = sys_timer_get_ms();
#if 0
    // 展示正北朝上的地名与 POI。
    show_name_and_contour_new(p_app_map, map_angle);
#else
    /* 单缓冲拖动拼接路径（YADI_MAP_SINGLE_BUF_STITCH_TEST，当前为 0 不编入）：
     * 引擎缓存已被 map_shift_cached_label_candidates() 平移过，直接抓一份再画；
     * 只补与新露出边条相交的名字。 */
    show_building_contour_from_cache(p_app_map, offset_x, offset_y);
#endif
    map_perf_record(MAP_PERF_STITCH_LABELS,
                    sys_timer_get_ms() - phase_begin);
    phase_begin = sys_timer_get_ms();
    map_shift_and_redraw_route(route_offset_x, route_offset_y);
    map_perf_record(MAP_PERF_STITCH_ROUTE,
                    sys_timer_get_ms() - phase_begin);
    return true;
}

/* 将旋转后的显示位移转换为真北 Buffer 位移。 */
static void map_stitch_screen_offset_to_buffer(int screen_x, int screen_y,
        double angle_degrees,
        int *buffer_x, int *buffer_y)
{
    lv_point_t center_point = {CANVAS_W / 2, CANVAS_H / 2};
    lv_point_t screen_end = {center_point.x + screen_x,
                             center_point.y + screen_y
                            };
    lv_point_t buffer_center;
    lv_point_t buffer_end;

    /* 使用显示角度的反变换，回到未旋转的 Buffer 坐标。 */
    get_real_points(center_point, screen_end, &buffer_center, &buffer_end,
                    angle_degrees);
    *buffer_x = buffer_end.x - buffer_center.x;
    *buffer_y = buffer_end.y - buffer_center.y;
}


#include <time.h>


static unsigned int rand_seed = 12345;

static unsigned int my_rand(void)
{
    rand_seed = rand_seed * 1103515245 + 12345;
    return rand_seed;
}

int get_random_in_range(int min, int max)
{
    return my_rand() % (max - min + 1) + min;
}

void map_set_canvas_pos(void)//int x,int y)
{
    lv_obj_set_pos(p_app_map->canvas, CANVAS_W / 2,
                   (SCREEN_H - CANVAS_H) / 2);
}

// ========== 3. 位移计算与画布移动 ==========
static gfx_point_t cur_point = {0, 0};
static gfx_point_t last_point = {CANVAS_W / 2, CANVAS_H / 2};
static gfx_point_t offset_pos = {0, 0};
static gfx_point_t all_offset_pos = {(SCREEN_W - CANVAS_W) / 2, (SCREEN_H - CANVAS_H) / 2};
static int nav_count = 0;
/* 导航算法每多少个 GPS 采样周期跑一次。
 *
 * GPS 每 GPS_SAMPLE_PERIOD_MS(20ms) 发布一次，所以这里填 25 => 0.5 秒一次
 * （填 50 就是 1 秒一次）。
 *
 * 原来填的是 5，也就是每 100ms 一次、10Hz，比 nav.h 给
 * nav_system_update_new() 写的"建议调用周期 1~5 秒"快了一个数量级，
 * 也比参考实现慢 10 倍 —— 参考树 F:\旋转\旋转\my_ui_demo\map_port.c:535
 * 的 MAP_NAVIGATION_PERIOD_MS 就是 1000U，靠 rt_timer + 独立 worker 线程
 * 严格 1Hz 调用，并且它的 map_task.c 特意注明"地图绘制线程不再重复调用
 * nav_system_update_new()，否则会使导航状态前进两次"。
 *
 * 导航状态机是调用驱动的（每个拐点的推进、g_nav_state 里两个计数器的推进
 * 都发生在调用里），调用频率快 10 倍，等于把库内部的推理跑在和它设计意图
 * 完全不同的时间尺度上，这也是第二圈接缝瞬移把搜索窗口下标算成负数的主要
 * 嫌疑。改成 1 秒既对上了 nav.h 的契约，也对上了参考实现。
 *
 * 现场要求"提醒再快一点"：50 → 25，即 0.5 秒一次。
 * 注意状态机推进速度也随之翻倍；若圈末重启导航又出现搜索下标异常，
 * 先把这个值改回 50 验证。 */
#define TIMER_CONFIG_NAV (25)

static void map_timer_run_cb(lv_timer_t * timer)
{
    static uint32_t last_gps_sequence = 0;
    /* "走完一圈、下一拍重开导航"的待办，见下面循环导航提醒那段。 */
    static bool map_nav_restart_pending = false;
    uint32_t gps_sequence;
    utl_geo_coord_t gps_sample;
    bool gps_changed;
    u32 callback_begin = sys_timer_get_ms();
    u32 phase_begin;

    /* 上一次呈现结束到本拍开始之间的间隔 = LVGL 重绘被 invalidate 的整块画布并刷屏
     * 的时间 + 本定时器的 20ms 周期。这一笔不在 map_preload_present_ready() 里，
     * 只能在这里量。 */
    if (map_present_end_ms != 0) {
        printf("[MAP_PERF][present] refresh+period %ums\n",
               (unsigned int)(callback_begin - map_present_end_ms));
        map_present_end_ms = 0;
    }

    /* 相邻两拍的间隔。本定时器周期 20ms，间隔明显超过 20ms 就说明 LVGL 线程这段
     * 时间根本没在跑——这是"卡顿"的直接证据，也是区分下面两种情况唯一依据：
     *   gap 大   -> LVGL 线程被 worker 抢了 CPU(调度问题)
     *   gap ≈20  -> LVGL 线程在正常跑，屏却不动，那是显示带宽/刷屏被饿死(存储问题)
     * 只打超过阈值的，避免刷屏。 */
    {
        static uint32_t last_tick_begin_ms;
        if (last_tick_begin_ms != 0) {
            // uint32_t gap = callback_begin - last_tick_begin_ms;
            // if (gap > 50)
            // printf("[MAP_PERF][tick] gap %ums busy=%d pending=%d\n",
            //        (unsigned int)gap, (int)map_preload_busy,
            //        (int)map_preload_request_pending);
        }
        last_tick_begin_ms = callback_begin;
    }

#if MAP_NAV_TURN_ANIM_ENABLE && YADI_MAP_DOUBLE_BUFFER_PRELOAD
    /* 转弯动画跟着这条 10ms 心跳走。必须放在下面 gps_sample_get_latest() 的提前
     * return 之前：GPS 采样是 20ms 一拍，本定时器 10ms 一拍，隔拍就拿不到新采样，
     * 那样动画会一走一停。
     * 拖动期间不推 —— 用户要求拖动时不进行其它任务，而每拍转一次都是一整屏重绘。 */
#if MAP_NAV_DRAG_ENABLE
    if (!map_nav_drag_owning)
#endif
        map_turn_anim_step();
#endif

    phase_begin = sys_timer_get_ms();
    if (!gps_sample_get_latest(&gps_sample, &gps_sequence)) {
        map_perf_record(MAP_PERF_GPS_SNAPSHOT, sys_timer_get_ms() - phase_begin);
        map_perf_record(MAP_PERF_CALLBACK_TOTAL, sys_timer_get_ms() - callback_begin);
        map_perf_report();
        return;
    }
    map_perf_record(MAP_PERF_GPS_SNAPSHOT, sys_timer_get_ms() - phase_begin);

    /* 为整帧冻的采样不能无限期冻着：整帧始终没上来（worker 出错、被反复丢弃等）
     * 就放开，宁可跳一下也不能让地图停死。 */
    if (map_gps_frozen_by_bake &&
        ++map_gps_bake_freeze_ticks > MAP_GPS_BAKE_FREEZE_MAX_TICKS) {
        printf("[MAP_BAKE] freeze timeout, resume gps\n");
        map_bake_gps_thaw();
    }

    gps_changed = (gps_sequence != last_gps_sequence);
#if !YADI_MAP_DOUBLE_BUFFER_PRELOAD
    if (!gps_changed) {
        map_perf_record(MAP_PERF_CALLBACK_TOTAL, sys_timer_get_ms() - callback_begin);
        map_perf_report();
        return;
    }
#endif
    if (gps_changed) {
        last_gps_sequence = gps_sequence;
        m_cur_coord = gps_sample;
        nav_count++;
    }

    /* ---- 循环导航提醒 ----
     * 走完一圈：模拟位置刚瞬移回起点，旧导航状态还停在上圈末尾。
     *
     * **延后一拍再重开导航**（不是这一拍）：
     *   - 本拍先让地图/画布按瞬移后的新位置摆过去；
     *   - 重开导航要读一遍路线文件，放在同一拍里做会把本拍的地图更新拖掉，
     *     表现就是"到了终点画面停住"。
     * 待办期间 lap1_done 仍为真，导航判断自动跳过，瞬移点不会喂给旧状态
     * （否则负段号会让 get_navi_remaindistance() 越界读打死芯片，
     *  机理见 map_port.c 的 trk_simulated_lap1_done）。 */
    if (map_nav_restart_pending) {
        extern void map_nav_loop_restart(void);

        map_nav_restart_pending = false;
        map_simulated_gps_clear_lap1_done();
        map_nav_loop_restart();
#if YADI_MAP_DOUBLE_BUFFER_PRELOAD
        /* 导航状态换了，立刻重排一张整帧，提示与地图同步。 */
        map_preload_need_full_frame = true;
        map_preload_force_present = true;
#endif
    } else if (map_simulated_gps_lap1_done()) {
        map_nav_restart_pending = true;
    }

#if YADI_MAP_DOUBLE_BUFFER_PRELOAD
    /* 箭头用的车辆采样坐标先记下来，再进 update：update 里会摆画布，而摆画布
     * (map_canvas_place) 会顺手同步箭头，那一趟就该用这一拍的坐标。
     * 这里记的永远是**车辆采样本身**，不随画布摆到哪儿变 —— 拖动/平移期间 GPS
     * 冻着，它就是"上一次 gps 定时器"的位置，箭头因此钉在地图上的同一点、随画布
     * 一起被拖走（见 map_nav_arrow_sync）。 */
    map_nav_arrow_coord = gps_sample;
    map_nav_arrow_coord_valid = true;

    /* 预加载工作线程独占耗时的地图帧渲染。此 LVGL 定时器仅移动前台帧，
     * 临近边界时排队下一帧，并在当前帧到达边界后切换已完成的后台帧。 */
    map_preload_update(&gps_sample);
    /* 即使 GPS 生产者还没有发布新采样，也要及时处理已完成的后台帧。 */
    if (!gps_changed) {
        map_perf_record(MAP_PERF_CALLBACK_TOTAL,
                        sys_timer_get_ms() - callback_begin);
        map_perf_report();
        return;
    }

    /* 已走过/未走过的分界跟着车辆位置走。必须在 update 之后：
     * map_vehicle_canvas_x/y 是 update 里经 map_nav_arrow_sync() 更新的。 */
    map_preload_route_overlay_sync();
#else
    phase_begin = sys_timer_get_ms();

    // 计算当前点在画布上的像素坐标（未旋转）
    map_coord_get_pos(m_cur_coord, &cur_point);
    cur_point.y = CANVAS_H - cur_point.y;   // Y轴翻转

    // ========== 2. 航向变化检测（车头保持屏幕正北） ==========
    extern double map_trk_offset_new(int32_t*, double*, double*, utl_geo_coord_t*);
    extern double get_map_angle(void);
    extern int32_t *nav_trk_buffer;
    extern double map_angle_close;
    double angle_far;
    utl_geo_coord_t cur_coord = m_cur_coord;
    u32  test_time_map_trk_offset_new = sys_timer_get_ms();
    map_trk_offset_new(nav_trk_buffer, &map_angle_close, &angle_far, &cur_coord);
    printf("test_time_map_trk_offset_new : %u\n", sys_timer_get_ms() - test_time_map_trk_offset_new);

    double raw_map_angle = get_map_angle();
    int raw_angle_tmp = map_angle_normalize_tenth_deg((int)(raw_map_angle * 10));
    static int applied_angle_tmp;
    static bool canvas_angle_initialized;
    bool canvas_rotation_changed = false;
    int angle_delta;

    /* 航向变化时，以当前位置重新绘制一张正北朝上的底图。
     * 微小航向抖动不触发重绘；航向未变化的越界移动仍可使用拼接。 */
    if (!canvas_angle_initialized) {
        canvas_rotation_changed = (raw_angle_tmp != 0);
        applied_angle_tmp = raw_angle_tmp;
        canvas_angle_initialized = true;
    } else {
        angle_delta = map_angle_delta_tenth_deg(applied_angle_tmp,
                                                raw_angle_tmp);
        if (abs(angle_delta) >=
            YADI_MAP_STITCH_ANGLE_THRESHOLD_TENTH_DEG) {
            applied_angle_tmp = raw_angle_tmp;
            canvas_rotation_changed = true;
        }
    }
    /* cbuf1 始终按真北绘制。航向变化时先解除旧画布角度，重绘
     * 当前点的北向底图，再在本回调末尾应用新的显示角度。 */
    double map_angle = (double)applied_angle_tmp / 10.0;
    int angle_tmp = applied_angle_tmp;              // LVGL 角度单位：0.1°

    lv_image_set_pivot(g_home_canvas, CANVAS_W / 2, CANVAS_H / 2);
    if (canvas_rotation_changed) {
        printf("[MAP_PERF] heading redraw raw=%d applied=%d\n",
               raw_angle_tmp, applied_angle_tmp);
        lv_image_set_rotation(g_home_canvas, 0);
    }

    /* map_coord_get_pos() 返回北向 Buffer 坐标；画布按 map_angle
     * 显示后，平移量必须在显示坐标系中计算。 */
    {
        gfx_point_t display_point = cur_point;
        gfx_point_t dummy = {0, 0};

        get_real_points(cur_point, dummy, &display_point, &dummy,
                        -map_angle);
        cur_point = display_point;
    }

    /* **这段是老路径**（YADI_MAP_DOUBLE_BUFFER_PRELOAD == 0 才编进来）。正式路径
     * 里箭头由 map_canvas_place() -> map_nav_arrow_sync() 用前台帧和车辆采样摆；哪天
     * 把预加载关掉走这条，要在这里补一句 map_nav_arrow_coord = m_cur_coord 置 valid、
     * 再补 map_vehicle_canvas_x/y = cur_point.x/y（车辆画布坐标）和一次
     * map_nav_arrow_sync()，否则箭头停在上一拍的画布坐标上。 */


    int change_x = abs(cur_point.x - last_point.x);
    int change_y = abs(cur_point.y - last_point.y);

    if (change_x >= 2 || change_y >= 2) {
        offset_pos.x = last_point.x - cur_point.x;
        offset_pos.y = last_point.y - cur_point.y;
        last_point = cur_point;
    } else {
        offset_pos.x = 0;
        offset_pos.y = 0;
    }

    all_offset_pos.x += offset_pos.x;
    all_offset_pos.y += offset_pos.y;
    lv_obj_set_pos(g_home_canvas, all_offset_pos.x, all_offset_pos.y);

    // ========== 4. 边界检测 ==========
    int border_x = 0, border_y = 0;
    if (all_offset_pos.x < (SCREEN_W - CANVAS_W) || all_offset_pos.x > 0) {
        border_x = 1;
    }
    if (all_offset_pos.y < (SCREEN_H - CANVAS_H) || all_offset_pos.y > 0) {
        border_y = 1;
    }

    bool canvas_out_of_bounds = (border_x || border_y);
    map_perf_record(MAP_PERF_GEOMETRY, sys_timer_get_ms() - phase_begin);

    // ========== 5. 地图重绘（越界或航向变化） ==========
    if (canvas_out_of_bounds || canvas_rotation_changed) {
        bool stitched = false;
        int screen_offset_x;
        int screen_offset_y;
        int buffer_offset_x = 0;
        int buffer_offset_y = 0;

        /* 航向变化时必须从当前位置全量重绘；只有显示角度未变化且
         * 纯平移越界时，旧 Buffer 才能安全地用于拼接。 */
        if (YADI_MAP_SINGLE_BUF_STITCH_TEST && canvas_out_of_bounds &&
            !canvas_rotation_changed) {
            screen_offset_x = all_offset_pos.x -
                              (SCREEN_W - CANVAS_W) / 2;
            screen_offset_y = all_offset_pos.y -
                              (SCREEN_H - CANVAS_H) / 2;
            map_stitch_screen_offset_to_buffer(screen_offset_x,
                                               screen_offset_y,
                                               map_angle,
                                               &buffer_offset_x,
                                               &buffer_offset_y);
            phase_begin = sys_timer_get_ms();
            stitched = map_nav_stitch_single_buf(buffer_offset_x,
                                                 buffer_offset_y,
                                                 map_angle);
            map_perf_record(MAP_PERF_MAP_STITCH, sys_timer_get_ms() - phase_begin);
        }

        if (!stitched) {
            // 计算经纬度偏移量（用于调整地图中心）
            m_draw_coord = m_cur_coord;

            // 绘制前检查
            phase_begin = sys_timer_get_ms();
            test_draw_map(scale_count);
            map_perf_record(MAP_PERF_TEST_DRAW_MAP, sys_timer_get_ms() - phase_begin);

            phase_begin = sys_timer_get_ms();
            // 绘制线段（导航路线）
            lv_draw_line_dsc_t line_dsc;
            lv_draw_line_dsc_init(&line_dsc);
            line_dsc.color = lv_palette_main(LV_PALETTE_DEEP_PURPLE);
            line_dsc.width = 10;
            line_dsc.round_start = 1;
            line_dsc.round_end = 1;
            lv_point_t line_temp[LVGL_DRAW_LINE_NUM];
            extern gfx_point_t lvgl_draw_line[LVGL_DRAW_LINE_NUM];
            extern uint16_t lvgl_draw_line_count;
            /* 真实顶点数由 test_draw_map() 写入 lvgl_draw_line_count。原来固定传
             * LVGL_DRAW_LINE_NUM，数组尾部(被 memset 成 0)会被当成顶点，画出一条
             * 从路线末端连到画布左上角的直线；少于 2 个点时压根不该画。 */
            uint16_t line_cnt = lvgl_draw_line_count;

            if (line_cnt > LVGL_DRAW_LINE_NUM) {
                line_cnt = LVGL_DRAW_LINE_NUM;
            }

            for (int i = 0; i < (int)line_cnt; i++) {
                line_temp[i].x = lvgl_draw_line[i].x;
                line_temp[i].y = lvgl_draw_line[i].y;
            }

            if (line_cnt >= 2) {
                u32  test_time_lv_canvas_draw_line = sys_timer_get_ms();
                lv_canvas_draw_line(g_home_canvas, line_temp, line_cnt, &line_dsc);
                printf("test_time_map_trk_offset_new : %u\n", sys_timer_get_ms() - test_time_lv_canvas_draw_line);
            }

            // 显示地名/POI
            u32  test_time_show_name_and_contour_new = sys_timer_get_ms();
            show_name_and_contour_new(p_app_map, map_angle);
            printf("test_time_map_trk_offset_new : %u\n", sys_timer_get_ms() - test_time_show_name_and_contour_new);

            // 重置累积偏移到屏幕中心
            all_offset_pos.x = (SCREEN_W - CANVAS_W) / 2;
            all_offset_pos.y = (SCREEN_H - CANVAS_H) / 2;

            // 重置历史点位为画布中心
            last_point.x = CANVAS_W / 2;
            last_point.y = CANVAS_H / 2;

            // 更新画布位置
            lv_obj_set_pos(g_home_canvas, all_offset_pos.x, all_offset_pos.y);

            /* test_draw_map() 已按当前点重建北向 cbuf1，现在才把它
             * 显示为新航向。避免把上一帧旧图直接旋转到新航向。 */
            if (canvas_rotation_changed) {
                u32 test_time_lv_image_set_rotation = sys_timer_get_ms();

                lv_image_set_rotation(g_home_canvas, angle_tmp);
                printf("test_time_lv_image_set_rotation : %u\n",
                       sys_timer_get_ms() - test_time_lv_image_set_rotation);
            }
            map_perf_record(MAP_PERF_OVERLAY, sys_timer_get_ms() - phase_begin);
        } else {
            all_offset_pos.x = (SCREEN_W - CANVAS_W) / 2;
            all_offset_pos.y = (SCREEN_H - CANVAS_H) / 2;
            {
                gfx_point_t new_last_point;
                gfx_point_t ignored_point = {0, 0};

                map_coord_get_pos(m_cur_coord, &new_last_point);
                new_last_point.y = CANVAS_H - new_last_point.y;
                get_real_points(new_last_point, ignored_point,
                                &new_last_point, &ignored_point, -map_angle);
                last_point = new_last_point;
            }
            offset_pos.x = 0;
            offset_pos.y = 0;
            lv_obj_set_pos(g_home_canvas, all_offset_pos.x, all_offset_pos.y);
        }
    }
#endif /* YADI_MAP_DOUBLE_BUFFER_PRELOAD */

#if !YADI_MAP_HIDE_NAV_OVERLAY_TEST
    /* 第一圈跑完就不再更新导航。
     *
     * 这一段里的 nav_system_update_new()（下面那行）和紧跟它的
     * get_navi_remaindistance() 就是打死芯片的那一对：第二圈的接缝瞬移会让
     * nav 库把负的段号不夹取地写进搜索窗口 start_search_index，随后被
     * get_navi_remaindistance() 内部的 for 循环当成下界（有符号比较），第一次
     * 迭代就按 base + 负数*8 读出去，报 axi read reserved memory。
     * 机理和实测时间点见 map_port.c 里 trk_simulated_lap1_done 的注释。
     * 地图、轨迹、速度显示都不受影响，照常一圈一圈走。 */
    if (!map_simulated_gps_lap1_done() && (0 == nav_count % TIMER_CONFIG_NAV)
#if !MAP_PRELOAD_FRAME_DOUBLE
        /* 单缓冲烘帧窗口里不更新导航条：速度/剩余距离/转弯图标压在画布上，
         * 改它们的文字会连带把下面那块画布一起重绘 —— 半成品像素就露出来了。
         * 烘完后下一拍照常更新。 */
        && !map_preload_visual_frozen()
#endif
       ) {
        phase_begin = sys_timer_get_ms();

        // ========== 6. 更新导航信息 ==========
        double cur_lat, cur_lon;
        cur_lat = m_cur_coord.latitude;
        cur_lon = m_cur_coord.longitude;
        NavigationPrompt prompt;
        float nav_distance;

        /* 从 GPS 速度快照获取真实速度 */
        uint32_t gps_speed_mmps = 0;
        map_get_gps_snapshot(NULL, NULL, &gps_speed_mmps, NULL);
        double real_speed_ms = (double)gps_speed_mmps / 1000.0;

        // 获取当前导航提醒
        int offset_status = 0;
        prompt = nav_system_update_new(cur_lat, cur_lon, 0.0, real_speed_ms, offset_status);


        // 总距离，接着获取剩余距离
        float distance_all = get_total_route_length();
        extern float get_navi_remaindistance(float trackdistance, float lonx, float laty, int liv_trackjudge);
        nav_distance = get_navi_remaindistance(distance_all, cur_lon, cur_lat, offset_status);

        // 转弯提醒
        char *text_0 = prompt_type_to_string(prompt.type);
        int distance = (int)prompt.distance;
        int distance1 = (int)nav_distance;
        s_last_prompt_type = (int)prompt.type;
        lv_label_set_text(p_app_map->nav_type_label, text_0);

        // 下一个拐点的距离
        int next_distance = (int)prompt.distance;
        char next_text[12] = {0};
        if (next_distance >= 1000) {
            snprintf(next_text, sizeof(next_text), "%d.%02d", next_distance / 1000, (next_distance % 1000) / 10);
        } else {
            snprintf(next_text, sizeof(next_text), "%d", next_distance);
        }
        lv_label_set_text(p_app_map->nav_distance_label, next_text);

        // 下一个拐点的距离提醒
        char next_text1[12] = {0};
        if (next_distance >= 1000) {
            snprintf(next_text1, sizeof(next_text1), "千米后");
        } else {
            snprintf(next_text1, sizeof(next_text1), "米后");
        }
        lv_label_set_text(p_app_map->nav_distance_label1, next_text1);

        // 剩余距离
        int left_distance = (int)nav_distance;
        char left_text[12] = {0};
        snprintf(left_text, sizeof(left_text), "剩余%dm", left_distance);
        lv_label_set_text(p_app_map->nav_left_distance_label, left_text);

        // 速度值（从 GPS 获取真实速度，mm/s → km/h）
        int speed_num = (int)((gps_speed_mmps * 36U + 5000U) / 10000U);
        if (PROMPT_ARRIVAL == prompt.type) {
            speed_num = 0;
        }
        char speed[12] = {0};
        snprintf(speed, sizeof(speed), "%d", speed_num);
        lv_label_set_text(p_app_map->nav_speed_label, speed);

        // 展示导航图片
        int arrow_index = prompt.type - 1;
        if (arrow_index >= NAV_STATUS_TYPE_MAX) {
            arrow_index = -1;
        }
        show_navigation_arrow(p_app_map, arrow_index);

        map_perf_record(MAP_PERF_NAVIGATION, sys_timer_get_ms() - phase_begin);
    }
#endif

    /* 强制刷新画布。
     *
     * 单缓冲烘帧窗口里**不能刷**：这块位图正被 worker 重写，一 invalidate
     * LVGL 就会把"清了几行、画了一半"的中间状态合成到屏上 —— 照片里那种
     * 地名被抹掉半截、糊成一片就是这么来的。烘完 present_ready() 自己会
     * invalidate 一次，那时才是完整画面（"加载完才刷新"）。 */
    phase_begin = sys_timer_get_ms();
    if (g_home_canvas
#if !MAP_PRELOAD_FRAME_DOUBLE
        && !map_preload_visual_frozen()
#endif
       ) {
        lv_obj_invalidate(g_home_canvas);
    }
    map_perf_record(MAP_PERF_INVALIDATE, sys_timer_get_ms() - phase_begin);

    map_perf_record(MAP_PERF_CALLBACK_TOTAL, sys_timer_get_ms() - callback_begin);
    map_perf_report();
}

// ============================================================
// 方案1：使用 TRUE_COLOR 格式（24位色，无透明度）
// ============================================================
void _create_canvas_method1(lv_obj_t *parent)
{
    printf("=== Method 1: TRUE_COLOR ===\n");

    p_app_map = (app_map_t *) lv_malloc(sizeof(app_map_t));
    memset(p_app_map, 0, sizeof(app_map_t));

#if MAP_NAV_TURN_ANIM_ENABLE && MAP_NAV_TURN_ANIM_PAD && YADI_MAP_DOUBLE_BUFFER_PRELOAD
    /* 转弯旋转动画的垫层。建在画布**之前**，z 序正好压在画布底下、导航页自己的
     * 背景之上。画布 1024x816 对 1024x600 的屏幕，转过任何角度都会在屏幕两个对角
     * 露出三角形，露出的那块显示的就是这一层的颜色 —— 用地图像素自己的底色
     * MAP_BACKGROUND_COLOR，看起来就是画布边缘而不是破图。静止时画布整屏盖满，这层看不见。
     * 露出面积的推导见文件上方 "转弯平滑旋转动画" 那段：30 度附近最宽(81px)，
     * 90 度最严重(两侧各 104px 通高条) —— 现在动画不夹角度了，两种都会出现。 */
    map_turn_anim_pad = lv_obj_create(parent);
    if (map_turn_anim_pad != NULL) {
        lv_obj_remove_style_all(map_turn_anim_pad);
        lv_obj_set_pos(map_turn_anim_pad, 0, 0);
        lv_obj_set_size(map_turn_anim_pad, SCREEN_W, SCREEN_H);
        lv_obj_set_style_bg_opa(map_turn_anim_pad, LV_OPA_COVER, LV_PART_MAIN);
        /* 与 gfx_pub.h 的 MAP_BACKGROUND_COLOR 同一个色（照 AC8117 调色板），
         * 改了要一起改，否则转弯露角时垫层和地图底色会差一条。 */
        lv_obj_set_style_bg_color(map_turn_anim_pad,
                                  lv_color_make(240, 243, 246), LV_PART_MAIN);
        /* 纯底色，不接触摸：拖动接收层建在画布之上，本层只是别把触摸也吞掉。 */
        lv_obj_remove_flag(map_turn_anim_pad, LV_OBJ_FLAG_CLICKABLE);
    }
#endif

    // 创建画布
    lv_obj_t *canvas = lv_canvas_create(parent);
    if (!canvas) {
        printf("Method1: canvas create failed!\n");
        return;
    }
    p_app_map->canvas = canvas;
    lv_obj_set_pos(p_app_map->canvas, (SCREEN_W - CANVAS_W) / 2, (SCREEN_H - CANVAS_H) / 2);

    uint8_t lisence_code[64] = {0};

    mlp_map_init(road_color_callback, landuse_color_callback, water_color_callback, contour_color_callback, lisence_code);
    set_map_wdth_hght(CANVAS_W, CANVAS_H);
    /* 颜色层级机制默认关：只有道路回调期间才打开（见 map_task.c
     * MAP_ROAD_LAYER_BEGIN/END），landuse/water/poi/等高线不付逐像素判断的代价。
     * 层级表本身（哪个颜色几级）由 map_task.c 的 set_map_line_size_color() 登记
     * 并打印 —— 那里才是调色板的权威。 */
    gfx_set_color_layer(false);
    printf("[MAP_DBG] color layer enable=%d\n", (int)gfx_color_layer_get());
    /* 固件版本标记：看这份 log 到底是哪一版（fill 快路径 / 整数截面等）。 */
    printf("[MAP_BUILD] gfx-fill v22 baikal-quad aet-switch\n");

    /* 导航页走的是这里，不是 map_task.c 的 map_internal_process_in_map_thread()，
     * 所以 [MAP_DBG] 探针必须放在这一条初始化路径上。引擎的画笔色和边框色都在
     * 预编译库里，源码看不到默认值，先把它们打出来。 */
    {
        extern gfx_color_t m_border_color;
        printf("[MAP_DBG] init done: border_color=%04x(red=%d green=%d blue=%d) pen=%04x\n",
               (unsigned)m_border_color,
               (int)((m_border_color >> 11) & 0x1F),
               (int)((m_border_color >> 5) & 0x3F),
               (int)(m_border_color & 0x1F),
               (unsigned)gfx_color_get());
    }

    // 设置大小和位置
    lv_obj_set_size(canvas, CANVAS_W, CANVAS_H);
    lv_obj_set_pos(canvas, all_offset_pos.x, all_offset_pos.y);

    /* 画布不要边框/圆角：画布比屏幕大，边框只会出现在画布边被推到屏幕里的那
     * 一侧，看着就是"画布边界上多出一条线"。底色也透明（像素由帧缓冲提供）。 */
    lv_obj_set_style_border_width(canvas, 0, LV_STATE_DEFAULT);
    lv_obj_set_style_radius(canvas, 0, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(canvas, LV_OPA_TRANSP, LV_STATE_DEFAULT);

    /* 在任一帧绑定到 LVGL 前分配两张完整帧。cbuf1 始终为显示帧；在
     * map_preload_present_ready() 于 LVGL 线程中切换前，map_preload_cbuf
     * 只允许 map_preload_worker 写入。 */
    size_t map_frame_bytes = LV_CANVAS_BUF_SIZE_TRUE_COLOR(CANVAS_W, CANVAS_H);
    if (map_frame_bytes > MAP_PRELOAD_FRAME_BYTES_MAX) {
        printf("map frame exceeds %u-byte budget: %u bytes/frame (double=%d)\n",
               (unsigned int)MAP_PRELOAD_FRAME_BYTES_MAX,
               (unsigned int)map_frame_bytes, (int)MAP_PRELOAD_FRAME_DOUBLE);
        return;
    }
#if !MAP_PRELOAD_FRAME_DOUBLE
    /* 单缓冲：只分配屏幕上那唯一一张帧。 */
    if (map_frame_cache[0] == NULL) {
        map_frame_cache[0] = malloc_psram(map_frame_bytes);
        if (map_frame_cache[0] == NULL) {
            printf("map single-buffer malloc failed: %u bytes\n",
                   (unsigned int)map_frame_bytes);
            return ;
        }
        memset(map_frame_cache[0], 0, map_frame_bytes);
        printf("map single-buffer: %u bytes\n", (unsigned int)map_frame_bytes);
    }
#else
    if (map_frame_cache[0] == NULL || map_frame_cache[1] == NULL) {
        map_frame_cache[0] = malloc_psram(map_frame_bytes);
        map_frame_cache[1] = malloc_psram(map_frame_bytes);
        if (map_frame_cache[0] == NULL || map_frame_cache[1] == NULL) {
            printf("map double-buffer malloc failed: %u bytes/frame\n",
                   (unsigned int)map_frame_bytes);
            free_psram(map_frame_cache[0]);
            free_psram(map_frame_cache[1]);
            map_frame_cache[0] = NULL;
            map_frame_cache[1] = NULL;
            return ;
        }

        memset(map_frame_cache[0], 0, map_frame_bytes);
        memset(map_frame_cache[1], 0, map_frame_bytes);
        printf("map double-buffer: %u bytes/frame, total %u bytes\n",
               (unsigned int)map_frame_bytes,
               (unsigned int)(map_frame_bytes * 2U));

        /* 诊断一行：这两张帧缓冲落在 PSRAM 的哪个别名窗口。
         * psram_cache_check() == 1 表示是 **cache 窗口**(0x14000000~0x17FFFFFF)，
         * 0 表示不是（即 0x34000000 的 nocache 别名）。同一块物理内存三个别名：
         *   0x14 cache / 0x24 EVA / 0x34 nocache，切换别名不需要拷贝。
         * 我们 malloc_psram() 拿到的是 0x14 的 cache 别名 —— 所以帧缓冲**本来
         * 就在 cache 区**。整屏 clear 仍要 40~70ms 的原因是 2MB 缓冲 vs 32KB
         * D-cache：顺序写会触发 write-allocate 的 RFO 回读 + 行写回，带宽只有
         * 50MB/s 量级；小范围随机写（AA、文字）反而受益于 cache。 */
        printf("map frame cache: cbuf1=%d cbuf2=%d\n",
               psram_cache_check((void *)map_frame_cache[0]),
               psram_cache_check((void *)map_frame_cache[1]));
    }
#endif
#if MAP_FRAME_USE_NOCACHE_ALIAS
    /* 同一块物理内存切到 nocache 别名：大块顺序写变成纯突发，免掉 RFO。 */
    map_frame_render[0] = (lv_color_t *)psram_cache_2_no_cache((void *)map_frame_cache[0]);
    if (map_frame_render[0] == NULL) {
        map_frame_render[0] = map_frame_cache[0];
    }
#if MAP_PRELOAD_FRAME_DOUBLE
    map_frame_render[1] = (lv_color_t *)psram_cache_2_no_cache((void *)map_frame_cache[1]);
    if (map_frame_render[1] == NULL) {
        map_frame_render[1] = map_frame_cache[1];
    }
#endif

    /* 之前 memset 走的是 cache 别名，cache 里可能留了这些行的旧副本；
     * 用 nocache 别名重新清零，并把 cache 行 invalidate 掉，避免后面读到旧值。 */
    memset(map_frame_render[0], 0, map_frame_bytes);
    psram_flush_invaild_cache((void *)map_frame_cache[0], map_frame_bytes);
#if MAP_PRELOAD_FRAME_DOUBLE
    memset(map_frame_render[1], 0, map_frame_bytes);
    psram_flush_invaild_cache((void *)map_frame_cache[1], map_frame_bytes);
#endif
    printf("map frame alias: nocache(0x34) render
           ");
#else
    map_frame_render[0] = map_frame_cache[0];
#if MAP_PRELOAD_FRAME_DOUBLE
    map_frame_render[1] = map_frame_cache[1];
#endif
#endif

    cbuf1 = map_frame_render[0];
#if MAP_PRELOAD_FRAME_DOUBLE
    map_preload_cbuf = map_frame_render[1];
#else
    map_preload_cbuf = NULL;
#endif

#if YADI_MAP_DOUBLE_BUFFER_PRELOAD
    map_preload_frames[0].pixels = cbuf1;
#if MAP_PRELOAD_FRAME_DOUBLE
    map_preload_frames[1].pixels = map_preload_cbuf;
#endif
    map_preload_front_index = 0;
    map_preload_front_valid = false;
    map_preload_heading_valid = false;
    /* 箭头一起复位：车辆像素回到画布中心、采样坐标作废。不复位的话，新的一轮进来
     * 会先拿上一轮退出前的那次 GPS 算一次箭头（地图是从零开始画的，坐标对不上）。 */
    map_nav_arrow_coord_valid = false;
    map_vehicle_canvas_x = CANVAS_W / 2;
    map_vehicle_canvas_y = CANVAS_H / 2;
#if MAP_NAV_ARROW_HOLD_ENABLE
    /* 拐弯冻结窗口也要清：上一轮停在"快到拐点"的状态里，新页面会一直冻着箭头。 */
    map_nav_arrow_hold = false;
    map_nav_arrow_hold_ms = 0;
#endif
    /* 路线灰/蓝切分状态归零：新对象上不能先画出上一轮的旧路线。 */
    map_preload_route_count = 0;
    map_preload_route_vehicle_valid = false;
    map_preload_need_full_frame = false;
    map_preload_force_present = false;
    map_preload_sequence = 0;
    /* 进页面时 GPS 必须是跑着的，否则首帧都排不出来：gps_sample_task 不发布
     * 采样 -> map_timer_run_cb 拿不到坐标直接返回 -> 没人排队画第一张图。
     * 这是"启动"的唯一一处；进来之后冻/解冻只由手指和定位按钮决定。 */
    map_simulated_gps_set_paused(false);
#endif

    // 设置缓冲区
    lv_canvas_set_buffer(canvas, cbuf1, CANVAS_W, CANVAS_H, LV_COLOR_FORMAT_NATIVE);
    /* 在 GPS 定时器或预加载工作线程处理首个请求之前发布画布对象。 */
    g_home_canvas = canvas;
    /* 顺手把画布摆到中性位并记账(和换帧时同一个位置，见 map_preload_present_ready)。
     * 首帧要烘 1~3 秒，这期间画面是全黑的、画布位置却已经要用来算箭头了：它是页面
     * 的子对象，创建时就会摆一次，而箭头的位置是"画布记账位置 + 车辆像素"。不先摆
     * 不记账的话，创建时那次会按 (0,0) 算，箭头停在低 108px 的地方，直到第一帧换上
     * 来才跳回视口中心。 */
    map_canvas_place((SCREEN_W - CANVAS_W) / 2, (SCREEN_H - CANVAS_H) / 2);

#if MAP_NAV_DRAG_ENABLE && YADI_MAP_DOUBLE_BUFFER_PRELOAD
    /* 拖动的事件不挂在画布上，改挂在这一层"透明按钮"上，它盖在画布上方、只负责
     * 接触摸：
     * - 画布是 lv_image 派生，lv_image.c:763 会把 CLICKABLE 摘掉，想收事件就得
     *   自己补回来；而拖动中画布自己一直在动，按压点相对它的坐标每拍都在变。
     * - 换成一块**不动**的 lv_obj，命中测试和目标坐标都稳定，也不跟画布的图片
     *   属性(ADV_HITTEST/旋转/缩放)互相牵扯。
     *
     * z 序：它创建在画布之后、导航按钮之前(navi_btn_* 都在 _create_canvas_method1()
     * 返回之后才创建)，所以压在画布之上、按钮之下 —— 两个缩放按钮照旧收自己的
     * 触摸，剩下的区域才落到这一层。以后往画布和按钮之间插东西，注意别插到这一
     * 层后面去。
     *
     * 全透明但仍然可点：命中测试只看 coords 和 CLICKABLE，不看有没有画像素
     * (透明度只有带 LV_OBJ_FLAG_ADV_HITTEST 的对象才参与，比如画布)。 */
    map_nav_drag_layer = lv_obj_create(parent);
    if (map_nav_drag_layer != NULL) {
        /* 全透明：背景/边框/圆角/阴影/内边距全不要。 */
        lv_obj_remove_style_all(map_nav_drag_layer);
        lv_obj_set_pos(map_nav_drag_layer, 0, 0);
        lv_obj_set_size(map_nav_drag_layer, SCREEN_W, SCREEN_H);
        /* CLICKABLE 是 lv_obj 的构造函数给的(lv_obj.c:617)，不用补；
         * SCROLLABLE / SCROLL_CHAIN / SCROLL_MOMENTUM 也是(lv_obj.c:626-629)，
         * 必须摘掉，否则 lv_indev 会把按下拖动当成滚动吞掉，PRESSING 直接不来。
         * SCROLL_CHAIN 一并摘掉，免得滚动沿父链继续往上找。 */
        lv_obj_remove_flag(map_nav_drag_layer, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(map_nav_drag_layer, LV_OBJ_FLAG_SCROLL_CHAIN);
        /* 锁住按压对象：没有它时 indev 每次读点都重做命中测试，算出的对象一变
         * 就发 PRESS_LOST(lv_indev.c:1465)——手指划到缩放按钮或任何顶层/系统层
         * 对象上(pointer_search_obj 先查 sys 层和 top 层，lv_indev.c:1866-1886)
         * 按压就被抢走。lv_obj.c:620 对有父对象的 obj 默认就带这个 flag，写出
         * 来是为了意图明确，不依赖默认值。 */
        lv_obj_add_flag(map_nav_drag_layer, LV_OBJ_FLAG_PRESS_LOCK);
        /* 必须用 PRESSED/PRESSING/RELEASED/PRESS_LOST，不能用 CLICKED：本工程
         * CLICKED 有 <150ms & <5px 的门且 scroll_obj != NULL 时被抑制
         * (lv_indev.c:1716-1736)，拖动场景必然拿不到。 */
        lv_obj_add_event_cb(map_nav_drag_layer, map_nav_drag_event_cb,
                            LV_EVENT_PRESSED, NULL);
        lv_obj_add_event_cb(map_nav_drag_layer, map_nav_drag_event_cb,
                            LV_EVENT_PRESSING, NULL);
        lv_obj_add_event_cb(map_nav_drag_layer, map_nav_drag_event_cb,
                            LV_EVENT_RELEASED, NULL);
        lv_obj_add_event_cb(map_nav_drag_layer, map_nav_drag_event_cb,
                            LV_EVENT_PRESS_LOST, NULL);
    }
    /* 屏幕同样默认带 SCROLLABLE + SCROLL_MOMENTUM(lv_obj.c:626-628)。本层摘掉
     * 之后 lv_indev 会沿父链找到屏幕当滚动对象，照样把按压吞成滚动，所以屏幕的
     * 也要摘。 */
    lv_obj_remove_flag(lv_obj_get_screen(canvas), LV_OBJ_FLAG_SCROLLABLE);
#endif

#if YADI_MAP_DOUBLE_BUFFER_PRELOAD
    /* 路线不能写入 cbuf1/map_preload_cbuf；拼接时会复制底图重叠区。 */
    map_preload_route_overlay = lv_line_create(canvas);
    if (map_preload_route_overlay != NULL) {
        lv_obj_set_size(map_preload_route_overlay, CANVAS_W, CANVAS_H);
        lv_obj_set_style_bg_opa(map_preload_route_overlay, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_opa(map_preload_route_overlay, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_line_color(map_preload_route_overlay, lv_palette_main(LV_PALETTE_DEEP_PURPLE), LV_PART_MAIN);
        lv_obj_set_style_line_width(map_preload_route_overlay, 10, LV_PART_MAIN);
        lv_obj_set_style_line_rounded(map_preload_route_overlay, true, LV_PART_MAIN);
        lv_obj_add_flag(map_preload_route_overlay, LV_OBJ_FLAG_HIDDEN);
    }

    /* 已走过的那条（后建，z 序在上）。线型参数必须与上面逐字相同，只有颜色不同，
     * 否则置灰那一刻线条会变粗变细、接头会变。建在后面所以压在上面：交界处的
     * 圆头由它盖住，两段拼起来和一条连续折线一致。 */
    map_preload_route_walked = lv_line_create(canvas);
    if (map_preload_route_walked != NULL) {
        lv_obj_set_size(map_preload_route_walked, CANVAS_W, CANVAS_H);
        lv_obj_set_style_bg_opa(map_preload_route_walked, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_opa(map_preload_route_walked, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_line_color(map_preload_route_walked, lv_palette_main(LV_PALETTE_GREY), LV_PART_MAIN);
        lv_obj_set_style_line_width(map_preload_route_walked, 10, LV_PART_MAIN);
        lv_obj_set_style_line_rounded(map_preload_route_walked, true, LV_PART_MAIN);
        lv_obj_add_flag(map_preload_route_walked, LV_OBJ_FLAG_HIDDEN);
    }
#endif

    // 统计耗时
    lv_obj_add_event_cb(canvas, map_canvas_draw_perf_cb,
                        LV_EVENT_DRAW_MAIN_BEGIN, NULL);
    lv_obj_add_event_cb(canvas, map_canvas_draw_perf_cb,
                        LV_EVENT_DRAW_MAIN_END, NULL);
    lv_obj_add_event_cb(canvas, map_canvas_tree_draw_perf_cb,
                        LV_EVENT_DRAW_MAIN_BEGIN, NULL);
    lv_obj_add_event_cb(canvas, map_canvas_tree_draw_perf_cb,
                        LV_EVENT_DRAW_POST_END, NULL);
#if YADI_MAP_DOUBLE_BUFFER_PRELOAD
    lv_obj_add_event_cb(canvas, map_preload_canvas_draw_event,
                        LV_EVENT_DRAW_POST_END, NULL);
#endif

    lv_obj_t *screen = lv_obj_get_screen(canvas);
    lv_obj_add_event_cb(screen, map_screen_tree_draw_perf_cb,
                        LV_EVENT_DRAW_MAIN_BEGIN, NULL);
    lv_obj_add_event_cb(screen, map_screen_tree_draw_perf_cb,
                        LV_EVENT_DRAW_POST_END, NULL);

    /* 预加载工作线程完成首张地图前先显示中性首帧。保持黑色可避免导航启动时
     * 出现红色闪帧。 */
    lv_canvas_fill_bg(canvas, lv_color_black(), LV_OPA_COVER);

    map_buf = cbuf1;

    // 定义样式表
    static lv_style_t style_building_poi_name;

    // 初始化样式
    lv_style_init(&style_building_poi_name);

    // 建筑物名称样式
    lv_style_set_text_color(&style_building_poi_name, lv_color_hex(0x000000));
    lv_style_set_text_font(&style_building_poi_name, &lv_font_SourceH_16);//lvsf_get_font_from_size(FONT_SMALL));//&lv_font_SourceH_16);
    //lv_style_set_text_font(&style_building_poi_name, LV_FONT_DEFAULT);
    lv_style_set_text_align(&style_building_poi_name, LV_TEXT_ALIGN_CENTER);//lvsf_get_font_from_size(FONT_SMALL));//&lv_my_font);

#if 0
    /* 两个数组的槽数不一样(见结构体定义)：building_name[] 是 MAP_BUILDING_COUNT_NEW*2 个，
     * poi_name[] 只有 MAP_BUILDING_COUNT_NEW 个。show_building_contour() 把建筑物和 POI
     * 合并成最多 2*N 条后统一用 building_name[] 显示，所以它必须建满 2*N 个；
     * 而把 poi_name[] 也一并建到 2*N 会往后溢出 N 个 lv_obj_t*，正好砸进
     * nav_type_label / nav_distance_label，所以两者不能共用一个上界。
     *
     * 之前共用一个 N 的上界，building_name[N..2N-1] 从未赋值，而 memset 让它们
     * 恒为 NULL(:3187)，于是 show_building_contour() 的隐藏循环走到下标 N 时
     * lv_obj_add_flag(NULL) 触发 LV_ASSERT_NULL；LV_ASSERT_HANDLER 是 while(1)，
     * 直接卡死在进导航页的瞬间。 */
    for (int i = 0; i < MAP_BUILDING_COUNT_NEW * 2; i++) {
        p_app_map->building_name[i] = lv_label_create(p_app_map->canvas);

        // lv_ext_set_local_font(parent->building_name[i], FONT_SMALL, LV_COLOR_BLACK);

        lv_obj_add_style(p_app_map->building_name[i], &style_building_poi_name, 0);
        lv_obj_set_size(p_app_map->building_name[i], 100, 33);

        if (i < MAP_BUILDING_COUNT_NEW) {
            p_app_map->poi_name[i] = lv_label_create(p_app_map->canvas);

            // lv_ext_set_local_font(parent->poi_name[i], FONT_SMALL, LV_COLOR_BLACK);

            lv_obj_add_style(p_app_map->poi_name[i], &style_building_poi_name, 0);
            lv_obj_set_size(p_app_map->poi_name[i], 100, 33);
        }
    }
#else
#if !YADI_MAP_DOUBLE_BUFFER_PRELOAD
    /* 只有老的同步绘制路径（YADI_MAP_DOUBLE_BUFFER_PRELOAD == 0）才用 lv_label
     * 控件显示地名。双缓冲路径的名字是直接画进画布位图的，这里再建
     * MAP_BUILDING_COUNT_NEW*2 + MAP_BUILDING_COUNT_NEW 个控件纯属浪费 ——
     * 名称池按画布面积算，双缓冲下就是 100+ 个，控件对象本身就要几十 KB RAM。
     * 不建对象时这些指针保持 NULL（app_map 是静态量，已清零），
     * show_building_contour() 的隐藏循环对 NULL 会跳过。 */
    for (int i = 0; i < MAP_BUILDING_COUNT_NEW * 2; i++) {
        p_app_map->building_name[i] = lv_label_create(p_app_map->canvas);

        // 确保标签不可拖动（重要！）
        lv_obj_remove_flag(p_app_map->building_name[i], LV_OBJ_FLAG_CLICKABLE);

        lv_obj_add_style(p_app_map->building_name[i], &style_building_poi_name, 0);
        lv_obj_set_size(p_app_map->building_name[i], 100, 38);
    }
#endif
#endif
    // 公司附近经纬度坐标[起点经纬度坐标]
    utl_geo_coord_t m_test_coord = {
        MAP_UI_INITIAL_LONGITUDE,
        MAP_UI_INITIAL_LATITUDE,
    };
    m_draw_coord = m_test_coord;
    scale_count = MAP_UI_INITIAL_SCALE;

    extern int gps_map_file_open(void);
    gps_map_file_open();
    extern void set_map_line_size_color(void);
    set_map_line_size_color();

    /* 首张完整帧由 GPS 驱动的 LVGL 定时器入队，再由 map_preload_worker 绘制。
     * 同步旧绘制路径仅保留给 A/B 回退构建。 */
#if !YADI_MAP_DOUBLE_BUFFER_PRELOAD
    test_draw_map(scale_count);
#endif

#if !YADI_MAP_HIDE_NAV_OVERLAY_TEST
    p_app_map->scale_label = lv_label_create(parent);
    if (NULL != p_app_map->scale_label) {
        /* 文本按当前 scale_count 生成，不要写死：初始比例是 MAP_UI_INITIAL_SCALE(16)，
         * 对应"100m"，写死"200m"会与实际显示的地图比例尺不符。 */
        lv_label_set_text(p_app_map->scale_label, map_scale_text(scale_count));
        lv_obj_set_size(p_app_map->scale_label, 71, 20);
        lv_obj_set_pos(p_app_map->scale_label, 1024 - 144 - 40 + 10,
                       SCREEN_H - 40);
    }
#endif


#if 0
    // 展示正北朝上的地名与 POI。
    show_name_and_contour_new(p_app_map, 0.0);
#else
    /* 首帧还没烘出来，这里只清名称池，**不画名字**。
     * 地名必须等地图帧画完、换上画布之后再画（见 map_preload_present_ready()）：
     * 现在画在这块马上会被 gfx_clear 清掉的缓冲上，既看不见，也白花时间。 */
    clear_show_label_arr();
#endif

    // 强制刷新
    lv_obj_invalidate(canvas);

    printf("TEST0710:map_timer_run = %p \n", map_timer_run);
    gps_sample_start();


#if YADI_MAP_DOUBLE_BUFFER_PRELOAD
    if (!map_preload_start())
        printf("[MAP_PRELOAD] startup failed; map frames will not be rendered\n");
#endif

    if (map_timer_run == 0)
        map_timer_run = lv_timer_create(map_timer_run_cb, MAP_UI_UPDATE_PERIOD_MS, 0);

    printf("Method1: canvas created successfully\n");
}

/*****************************************************************
 *
 *  Function: destroy_navigation_ui
 *
 *  Description: 离开导航页面时的清理。停掉地图 LVGL 定时器并断开画布指针，
 *               复位预加载状态；帧缓冲保留在 map_frame_cache 中复用。
 *
 *  Parameters: 无
 *
 *  Return: None
 *
 *  说明：地图定时器由 lv_timer_create() 创建且未绑定到任何对象，LVGL 删除
 *  页面对象时不会一并删除它。若不解绑，离开页面后 map_timer_run_cb 仍会以
 *  已删除的画布对象为目标访问 LVGL 内存，而那块内存随后被回收复用，
 *  后台预加载线程又继续往帧缓冲里写；两者叠加会把 PSRAM 堆块的 magic 校验字
 *  写成地图像素值，之后任何一次 malloc/free 都会触发 heap_psram 断言并复位。
 *
 *****************************************************************/
void destroy_navigation_ui(void)
{
    if (map_timer_run) {
        lv_timer_del(map_timer_run);
        map_timer_run = NULL;
    }

    g_home_canvas = NULL;

    /* 这两个符号只在 YADI_MAP_DOUBLE_BUFFER_PRELOAD 区域内定义，本函数在该区域之外，
     * 所以两个开关都要判。 */
#if MAP_NAV_DRAG_ENABLE && YADI_MAP_DOUBLE_BUFFER_PRELOAD
    /* 必须复位：拖动状态卡住 = map_preload_update() 永久返回，地图冻死。
     * 拖动中退页面、或页面被销毁而 PRESS_LOST 没来，都会走到这里。 */
    map_nav_drag_owning = false;
    map_nav_drag_dx = 0;
    map_nav_drag_dy = 0;
    map_nav_drag_applied.x = 0;
    map_nav_drag_applied.y = 0;
    /* 接收层是页面(parent)的子对象，随页面一起销毁，这里只断开指针。 */
    map_nav_drag_layer = NULL;
    /* 平移保持同样要清，否则下一轮进来画布会一直按上一轮的平移中心摆。
     * GPS 的冻/解冻**不在这里碰** —— 进页面时由 _create_canvas_method1() 统一
     * 放开(那一处是幂等的)，所以"按过屏幕就退出页面"再进来也不会是冻着的。 */
    map_nav_pan_pending = false;
    map_nav_pan_hold = false;
    /* 换帧闸的两个成员一起复位。holding 卡住比 owning 卡住更隐蔽：它不挡拖动，
     * 只挡换帧 —— 表现是"地图从此不再更新"，而且没有别的路径能解开。 */
    map_nav_drag_holding = false;
    map_nav_pan_settle = 0;
    /* 早就该做的：不置 NULL 的话下次进来 lv_line_set_points() 会往上一轮已销毁
     * 的对象上写。 */
    map_preload_route_overlay = NULL;
    map_preload_route_walked = NULL;
    map_preload_route_count = 0;
    map_preload_route_vehicle_valid = false;
#endif

    /* 转弯动画的状态、垫层指针同理：都只在 YADI_MAP_DOUBLE_BUFFER_PRELOAD 区域内定义。 */
#if MAP_NAV_TURN_ANIM_ENABLE && YADI_MAP_DOUBLE_BUFFER_PRELOAD
    /* 画布对象马上就没了，再推进动画只会往已释放的内存上写。定时器上面已经删掉，
     * 这里把状态摆平，免得下一轮进来接着转上一轮的角。 */
    map_turn_anim_active = false;
    map_turn_anim_from_tenth = 0;
    map_turn_anim_to_tenth = 0;
    map_turn_anim_applied_tenth = 0;
    map_turn_anim_bake_done = false;
    map_turn_anim_confirm = 0;
    map_turn_anim_snap_invalidate();
#if MAP_NAV_TURN_ANIM_PAD
    /* 垫层也是页面(parent)的子对象，随页面一起销毁，这里只断开指针。 */
    map_turn_anim_pad = NULL;
#endif
#endif

    /* 复位预加载状态：下次进入必须重绘整帧，不能复用上一轮的残帧。 */
    if (map_preload_lock_ready) {
        map_preload_lock_take();
        map_preload_request_pending = false;
        map_preload_front_valid = false;
        map_preload_back_reusable = true;
        map_preload_heading_valid = false;
        map_preload_need_full_frame = true;
        map_preload_force_present = false;
        map_preload_frames[0].ready = false;
        map_preload_frames[0].valid = false;
#if MAP_PRELOAD_FRAME_DOUBLE
        map_preload_frames[1].ready = false;
        map_preload_frames[1].valid = false;
#endif
        map_preload_lock_give();
    }

    /* 帧缓冲仍然分配着，让可能仍在跑的地图渲染路径有合法目标可写。 */
    map_buf = map_frame_cache[0];

    printf("navigation ui destroyed\n");
}

static const char *top_page_navi_bg_imgs[21] = {
// MAP_UI_RESOURCE_DIR "bg_tip.zip", //[0]
// MAP_UI_RESOURCE_DIR "straight.zip", //[1]
// MAP_UI_RESOURCE_DIR "turn_l.zip", //[2]
// MAP_UI_RESOURCE_DIR "turn_r.zip", //[3]
// MAP_UI_RESOURCE_DIR "slight_l.zip", //[4]
// MAP_UI_RESOURCE_DIR "slight_r.zip", //[5]
// MAP_UI_RESOURCE_DIR "sharp_l.zip", //[6]
// MAP_UI_RESOURCE_DIR "sharp_r.zip", //[7]
// MAP_UI_RESOURCE_DIR "u_turn.zip", //[8]
// MAP_UI_RESOURCE_DIR "dest.zip",   //[9]
// MAP_UI_RESOURCE_DIR "bg_speed.zip", //[10]
// MAP_UI_RESOURCE_DIR "toolbox.zip", //[11]
// MAP_UI_RESOURCE_DIR "loc_de.zip", //[12]
// MAP_UI_RESOURCE_DIR "loc_u.zip", //[13]
// MAP_UI_RESOURCE_DIR "bg_zoom.zip", //[14]
// MAP_UI_RESOURCE_DIR "zoom_in_u.zip", //[15]
// MAP_UI_RESOURCE_DIR "zoom_in_de.zip", //[16]
// MAP_UI_RESOURCE_DIR "zoom_out_u.zip", //[17]
// MAP_UI_RESOURCE_DIR "zoom_out_de.zip", //[18]
// MAP_UI_RESOURCE_DIR "navi.zip", //[19]
// MAP_UI_RESOURCE_DIR "scale.zip", //[20]
#if LV_USE_GUIBUILDER_SIMULATOR
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\loc_u.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\loc_de.png"
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\turn_l.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\slight_l.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\slight_r.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\straight.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\turn_r.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\u_turn.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\dest.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\sharp_l.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\sharp_r.png"
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\zoom_out_u.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\zoom_out_de.png"
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\zoom_in_u.png",
    "A:\\JL3806C\\JL380\\ui_lvgl\\dashboard_1024x600_v1\\import\\image\\map_new\\zoom_in_de.png"
#else
// MAP_UI_RESOURCE_DIR "bg_tip.zip", //[0]
    "storage/res_nor_mode/C/lvgl/4b0001be.zip", // bg_tip.png

// MAP_UI_RESOURCE_DIR "straight.zip", //[1]
    "storage/res_nor_mode/C/lvgl/4b0001c2.zip", // straight.png

// MAP_UI_RESOURCE_DIR "turn_l.zip", //[2]
    "storage/res_nor_mode/C/lvgl/4b0001bf.zip", // turn_l.png

// MAP_UI_RESOURCE_DIR "turn_r.zip", //[3]
    "storage/res_nor_mode/C/lvgl/4b0001c3.zip", // turn_r.png

// MAP_UI_RESOURCE_DIR "slight_l.zip", //[4]
    "storage/res_nor_mode/C/lvgl/4b0001c0.zip", // slight_l.png

// MAP_UI_RESOURCE_DIR "slight_r.zip", //[5]
    "storage/res_nor_mode/C/lvgl/4b0001c1.zip", // slight_r.png

// MAP_UI_RESOURCE_DIR "sharp_l.zip", //[6]
    "storage/res_nor_mode/C/lvgl/4b0001c6.zip", // sharp_l.png

// MAP_UI_RESOURCE_DIR "sharp_r.zip", //[7]
    "storage/res_nor_mode/C/lvgl/4b0001c7.zip", // sharp_r.png

// MAP_UI_RESOURCE_DIR "u_turn.zip", //[8]
    "storage/res_nor_mode/C/lvgl/4b0001c4.zip", // u_turn.png

// MAP_UI_RESOURCE_DIR "dest.zip",   //[9]
    "storage/res_nor_mode/C/lvgl/4b0001c5.zip", // dest.png

// MAP_UI_RESOURCE_DIR "bg_speed.zip", //[10]
    "storage/res_nor_mode/C/lvgl/4b0001cd.zip", // bg_speed.png

// MAP_UI_RESOURCE_DIR "toolbox.zip", //[11]
    "storage/res_nor_mode/C/lvgl/4b0001b9.zip", // toolbox.png

// MAP_UI_RESOURCE_DIR "loc_de.zip", //[12]
    "storage/res_nor_mode/C/lvgl/4b0001bb.zip", // loc_de.png

// MAP_UI_RESOURCE_DIR "loc_u.zip", //[13]
    "storage/res_nor_mode/C/lvgl/4b0001ba.zip", // loc_u.png

// MAP_UI_RESOURCE_DIR "bg_zoom.zip", //[14]
    "storage/res_nor_mode/C/lvgl/4b0001c8.zip", // bg_zoom.png

// MAP_UI_RESOURCE_DIR "zoom_in_u.zip", //[15]
    "storage/res_nor_mode/C/lvgl/4b0001cb.zip", // zoom_in_u.png

// MAP_UI_RESOURCE_DIR "zoom_in_de.zip", //[16]
    "storage/res_nor_mode/C/lvgl/4b0001cc.zip", // zoom_in_de.png

// MAP_UI_RESOURCE_DIR "zoom_out_u.zip", //[17]
    "storage/res_nor_mode/C/lvgl/4b0001c9.zip", // zoom_out_u.png

// MAP_UI_RESOURCE_DIR "zoom_out_de.zip", //[18]
    "storage/res_nor_mode/C/lvgl/4b0001ca.zip", // zoom_out_de.png

// MAP_UI_RESOURCE_DIR "navi.zip", //[19]
    "storage/res_nor_mode/C/lvgl/4b0001bd.zip", // navi.png

// MAP_UI_RESOURCE_DIR "scale.zip", //[20]
    "storage/res_nor_mode/C/lvgl/4b0001bc.zip", // scale.png
#endif
};

#if 0

#define DEST 1
#define SHARP_L 2
#define SHARP_R 3
#define SLIGHT_R 4
#define SLIGHT_L 5
#define STRAIGHT 6
#define TURN_L 7
#define TURN_R 8
#define U_TURN 9
#endif

/* 缩放按钮点击：scale_count 增减后重绘整帧。放大/缩小比例尺会使当前所有增量帧
 * 失效，必须用新比例重画一张完整帧。复用航向变化的整帧路径：置位
 * map_preload_need_full_frame 后，下一个 GPS 节拍会丢弃旧后台帧并以新比例排队
 * 完整帧；map_preload_force_present 使新帧一渲染完就立即切换显示。工作线程在
 * 渲染期间冻结 GPS(地图中心不漂移)，渲染结束立即恢复移动。
 *
 * 注意用 LV_EVENT_RELEASED 而不是 LV_EVENT_CLICKED：本 SDK 的 LVGL 里
 * LV_EVENT_CLICKED 要在 indev_proc_release 中同时满足"按压时长<150ms"且
 * "按下到抬起位移<5像素"才发出(lv_indev.c)，正常人手点按通常 200~400ms，
 * 根本触发不了。RELEASED 在手指抬起时无条件发出，且用户在按钮上拖走后
 * act_obj 会切换成其它对象，本回调不会被误触发。 */
static void map_navi_zoom_btn_cb(lv_event_t *e)
{
    int delta;
    int new_scale;

    if (lv_event_get_code(e) != LV_EVENT_RELEASED) {
        return;
    }

    delta = (int)(intptr_t)lv_event_get_user_data(e);
    new_scale = scale_count + delta;
    /* 比例尺范围限制在 50m~1km：SCALE_1_1KM(13) 最小，SCALE_1_50M(17) 最大。
     * 到界后 new_scale == scale_count，直接返回，不触发无意义的重绘。 */
    if (new_scale > SCALE_1_50M) {
        new_scale = SCALE_1_50M;
    } else if (new_scale < SCALE_1_1KM) {
        new_scale = SCALE_1_1KM;
    }
    if (new_scale == scale_count) {
        return;
    }
    scale_count = new_scale;

    // // 更新地图配色
    // set_map_line_size_color();

    /* 右下角比例尺数值跟着变。在改完 scale_count 后立刻刷新，
     * 不等地图帧重绘完成，这样按钮反馈是即时的。 */
    map_navi_scale_label_update();
    printf("[MAP_ZOOM] scale=%d (delta=%d)\n", new_scale, delta);

#if YADI_MAP_DOUBLE_BUFFER_PRELOAD
    /* 缩放是"同一个中心换个比例"，不是"回到车上"：中心必须锁**当前地图中心**
     * m_draw_coord，而不是 map_preload_update() 默认传的车辆坐标 coord。否则拖动
     * 挪开过、或平移保持中，一缩放就跳回车辆位置。m_draw_coord 由每帧渲染自己
     * 维护(整帧和拼接都会把它置成那一帧真正用的中心，含平移中心)，所以它就是
     * 用户此刻正在看的地方。 */
    map_preload_full_center = m_draw_coord;
    map_preload_full_use_draw_coord = true;
    map_preload_need_full_frame = true;
    map_preload_force_present = true;
#endif
}

/* 定位按钮：回到车上并恢复跟随。
 *
 * 这是**唯一**的 GPS 解冻点，也是唯一的"回中"入口 —— 手指一沾屏幕就把 GPS 冻住
 * (见 map_nav_drag_event_cb)，拖动松手后画布也一直停在用户拖出来的地方
 * (map_nav_pan_hold 没有超时)，全都要靠这一下结束。
 *
 * 三件事的顺序：
 *   1. m_draw_coord = m_cur_coord —— 按用户要求把地图中心对齐到导航点。m_cur_coord
 *      此刻是冻结点那个样值(GPS 冻着，它不再变)，也就是用户按下屏幕前的位置。
 *   2. 清 map_nav_pan_hold / map_nav_pan_pending —— 画布交还车辆。必须在解冻
 *      **之前**清：map_preload_update() 用 MAP_NAV_POS_COORD() 决定按谁摆画布，
 *      留着标志的话下一拍还是按平移中心摆，白清。
 *   3. 解冻 GPS + 排整帧。整帧不是在这里排队，而是置 need_full_frame/
 *      force_present 交给下一个 10ms 节拍 —— 和缩放按钮同一条路(见
 *      map_navi_zoom_btn_cb 的注释)：那一拍会拿到解冻后的新采样和重算的航向，
 *      排队 + 烘好后立即切换显示，本函数里手动排队反而会用到冻结期的旧航向。
 *
 * 用 LV_EVENT_RELEASED 而不是 CLICKED，理由同缩放按钮：本 SDK 的 CLICKED 要求
 * 按压 <150ms 且位移 <5px，正常手点触发不了。 */
static void map_navi_locate_btn_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_RELEASED) {
        return;
    }

    m_draw_coord = m_cur_coord;

#if MAP_NAV_DRAG_ENABLE
    map_nav_pan_hold = false;
    map_nav_pan_pending = false;
    /* 待办作废了，那个静默窗口的倒计时也一并作废（只是不留垃圾状态：pending
     * 为假时它本来就不会被读）。holding 不在这里清：定位按钮在拖动接收层**之上**，
     * 手在屏上时按不到它，清它反而会在极端情况下把正在手势中的换帧闸打开。 */
    map_nav_pan_settle = 0;
#endif

    /* 无条件的：GPS 没冻着的时候按一下也是"回到车上 + 重画一张"，正好当手动刷新用。 */
    map_simulated_gps_set_paused(false);

#if YADI_MAP_DOUBLE_BUFFER_PRELOAD
    /* 用默认中心(车辆)即可：m_draw_coord 上面刚被置成 m_cur_coord。
     * 顺手清掉可能挂着的缩放中心，免得它把这一帧顶到别处。 */
    map_preload_full_use_draw_coord = false;
    map_preload_need_full_frame = true;
    map_preload_force_present = true;
#endif

    printf("[MAP_LOCATE] recenter to %.6f,%.6f\n",
           m_cur_coord.longitude, m_cur_coord.latitude);
}

void create_navigation_ui(lv_obj_t *parent)
{

#if !YADI_MAP_HIDE_NAV_OVERLAY_TEST
    char buf[50];
#endif

    mylib_set_log_enabled(0);

    // 获取并打印 FLASH UUID
    {
        u8 *uuid = tzflash_get_uuid();
        MAP_SHOW_LABEL_LOG("FLASH UUID: ");
        for (int i = 0; i < 16; i++) {
            printf("%02x ", uuid[i]);
        }
        MAP_SHOW_LABEL_LOG("\n");
    }

    // 获取并打印随机数
    MAP_SHOW_LABEL_LOG("Random32: 0x%08x\n", rand32());
    // 创建地图画布
    _create_canvas_method1(parent);

#if !YADI_MAP_HIDE_NAV_OVERLAY_TEST

    // 右上角图片显示
    lv_obj_t *navi_bg1 = lv_image_create(parent);
    lv_image_set_src(navi_bg1, top_page_navi_bg_imgs[0]);
    lv_image_set_pivot(navi_bg1, 0, 0);
    lv_image_set_rotation(navi_bg1, 0);
    lv_image_set_scale(navi_bg1, 256);
    // lv_obj_set_style_opa(navi_bg1, LV_OPA_50, 0);
    lv_obj_set_pos(navi_bg1, 1024 - 320 - 20, 10);
    lv_obj_set_size(navi_bg1, 320, 200);

    //箭头显示
    lv_obj_t *navi_arrow = lv_image_create(navi_bg1);


    // 创建所有导航箭头
    for (int i = 1; i < NAV_STATUS_TYPE_MAX + 1; i++) {
        // 确定图片源
        const char *res = top_page_navi_bg_imgs[i];

        // 创建图片控件
        lv_obj_t *img = lv_image_create(navi_bg1);
        if (!img) {
            printf("ERROR: Failed to create nav arrow %d\n", i);
        }

        // 设置图片源
        lv_image_set_src(img, res);

        // 设置位置和大小
        lv_obj_set_pos(img, 10, 20);
        lv_obj_set_size(img, 110, 110);
        lv_obj_set_style_img_recolor(img, lv_color_hex(0xffffff), 0);
        lv_obj_set_style_img_recolor_opa(img, LV_OPA_COVER, 0);
        // 默认全部隐藏
        lv_obj_add_flag(img, LV_OBJ_FLAG_HIDDEN);

        // 保存到结构体（索引-1）
        p_app_map->nav_arrows[i - 1] = img;
        printf("Created nav arrow %d: %s\n", i, res);
    }

    /* 默认先显示"到达"箭头（dest）：进页面后第一拍导航结果出来之前（nav 每
     * TIMER_CONFIG_NAV 拍才更新一次），HUD 不能空着。收到第一帧导航提示后
     * 会按 prompt.type 换成对应图标。 */
    show_navigation_arrow(p_app_map, NAV_TYPE_ARRIVAL);

    //图片背景里添加文字
    lv_obj_t *navi_text = lv_label_create(navi_bg1);
    memset(buf, 0, sizeof(buf));
    snprintf(buf, sizeof(buf), "%d", 16);
    lv_label_set_text(navi_text, buf);
    lv_obj_set_pos(navi_text, 110, 20);
    lv_obj_set_size(navi_text, 110, 80);
    lv_label_set_long_mode(navi_text, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_scroll_dir(navi_text, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(navi_text, LV_SCROLLBAR_MODE_ON);

    lv_obj_set_style_bg_opa(navi_text, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(navi_text, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(navi_text, lv_color_make(0xff, 0xff, 0xff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(navi_text, &lv_font_SourceH_54, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(navi_text, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    p_app_map->nav_distance_label = navi_text;

    lv_obj_t *navi_text1 = lv_label_create(navi_bg1);
    lv_label_set_text(navi_text1, "米后");
    lv_label_set_long_mode(navi_text1, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(navi_text1, 160 + 65, 40);
    lv_obj_set_scrollbar_mode(navi_text1, LV_SCROLLBAR_MODE_OFF);
    p_app_map->nav_distance_label1 = navi_text1;

    lv_obj_set_style_bg_opa(navi_text1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(navi_text1, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(navi_text1, lv_color_make(0xb3, 0xb3, 0xb3), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(navi_text1, &lv_font_SourceH_32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(navi_text1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *navi_text2 = lv_label_create(navi_bg1);
    memset(buf, 0, sizeof(buf));
    snprintf(buf, sizeof(buf), "%s", "左转");
    lv_label_set_text(navi_text2, buf);
    lv_obj_set_pos(navi_text2, 115, 85);
    lv_obj_set_size(navi_text2, 80, 35);
    lv_obj_set_scrollbar_mode(navi_text2, LV_SCROLLBAR_MODE_OFF);
    p_app_map->nav_type_label = navi_text2;

    lv_obj_set_style_text_font(navi_text2, &lv_font_SourceH_32, 0);
    lv_obj_set_style_bg_opa(navi_text2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(navi_text2, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(navi_text2, lv_color_make(0xff, 0xff, 0xff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(navi_text2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *navi_text3 = lv_label_create(navi_bg1);
    memset(buf, 0, sizeof(buf));
    snprintf(buf, sizeof(buf), "剩余%dm", 500);
    lv_label_set_text(navi_text3, buf);
    lv_obj_set_pos(navi_text3, 80, 150);
    lv_obj_set_scrollbar_mode(navi_text3, LV_SCROLLBAR_MODE_OFF);

    lv_obj_set_style_text_font(navi_text3,  &lv_font_SourceH_32, 0);
    lv_obj_set_style_bg_opa(navi_text3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(navi_text3, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(navi_text3, lv_color_make(0xff, 0xff, 0xff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(navi_text3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    p_app_map->nav_left_distance_label = navi_text3;

    // ========== 左侧区域：速度 ==========
    // 速度背景
    lv_obj_t *navi_bg2 = lv_image_create(parent);
    lv_image_set_src(navi_bg2, top_page_navi_bg_imgs[10]);
    lv_image_set_pivot(navi_bg2, 0, 0);
    lv_image_set_rotation(navi_bg2, 0);
    lv_image_set_scale(navi_bg2, 256);
    // lv_obj_set_style_opa(navi_bg2, LV_OPA_50, 0);
    lv_obj_set_pos(navi_bg2, 1024 - 360 - 150, 10);
    lv_obj_set_size(navi_bg2, 119, 119);

    // ========== 左侧区域：速度 ==========
    // 速度数值
    lv_obj_t *speed_label = lv_label_create(navi_bg2);
    memset(buf, 0, sizeof(buf));
    snprintf(buf, sizeof(buf), "%d", 86);
    // lv_obj_set_size(speed_label, 60,70);
    lv_obj_set_pos(speed_label, 23, 30);
    lv_label_set_text(speed_label, buf);
    lv_obj_set_scrollbar_mode(speed_label, LV_SCROLLBAR_MODE_OFF);

    lv_obj_set_style_text_font(speed_label, &lv_font_OPPOS_H_54, 0);
    lv_obj_set_style_border_side(speed_label, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(speed_label, lv_color_make(0xff, 0xff, 0xff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(speed_label, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    p_app_map->nav_speed_label = speed_label;

    // 速度单位 "km/h"
    lv_obj_t *unit_label = lv_label_create(navi_bg2);
    memset(buf, 0, sizeof(buf));
    snprintf(buf, sizeof(buf), "%s", "km/h");
    lv_obj_set_pos(unit_label, 40, 80);
    lv_obj_set_size(unit_label, 80, 30);
    lv_label_set_text(unit_label, buf);
    lv_obj_set_scrollbar_mode(unit_label, LV_SCROLLBAR_MODE_OFF);

    lv_obj_set_style_text_font(unit_label, &lv_font_OPPOS_M_18, 0);
    lv_obj_set_style_bg_opa(unit_label, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(unit_label, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(unit_label, lv_color_make(0xff, 0xff, 0xff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(unit_label, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 按钮显示
    //工具箱
    lv_obj_t *navi_btn_tool = lv_image_create(parent);
    lv_image_set_src(navi_btn_tool, top_page_navi_bg_imgs[11]);
    lv_image_set_pivot(navi_btn_tool, 0, 0);
    lv_image_set_rotation(navi_btn_tool, 0);
    lv_image_set_scale(navi_btn_tool, 256);
    lv_obj_set_pos(navi_btn_tool, 1024 - 72 - 20, 200 + 60 + 10);
    lv_obj_set_size(navi_btn_tool, 72, 72);
    /* 原本是可点但没有回调 —— 白占一块命中区。它压在画布之上，会把这块 72x72
     * 的触摸整个吞掉，拖动到右列就断。摘掉 CLICKABLE 后触摸穿透到画布。
     * 本来就是纯装饰图，去掉不改变任何功能。 */
    lv_obj_remove_flag(navi_btn_tool, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *navi_btn_locat = lv_image_create(parent);
    lv_image_set_src(navi_btn_locat, top_page_navi_bg_imgs[12]);
    lv_image_set_pivot(navi_btn_locat, 0, 0);
    lv_image_set_rotation(navi_btn_locat, 0);
    lv_image_set_scale(navi_btn_locat, 256);
    lv_obj_set_pos(navi_btn_locat, 1024 - 72 - 20, 200 + 80 + 72);
    lv_obj_set_size(navi_btn_locat, 72, 72);
    /* 定位按钮：回到车辆位置 + 恢复 GPS 跟随。这是唯一的解冻点，
     * 所以这里**不能**摘 CLICKABLE(上面两个装饰图摘掉是为了让触摸穿透到画布)。
     *
     * 它在 create_navigation_ui() 里创建，晚于 _create_canvas_method1() 建的拖动
     * 接收层，同一 parent 下后建的在上 —— 所以按它时 PRESSED 不会落到拖动层，
     * 也就不会顺手把 GPS 冻上再自己解冻(那会白白丢掉一次位置推进)。 */
    lv_obj_add_flag(navi_btn_locat, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(navi_btn_locat, map_navi_locate_btn_cb,
                        LV_EVENT_RELEASED, NULL);

    //放大缩小按钮背景图
    lv_obj_t *navi_bg3 = lv_image_create(parent);
    lv_image_set_src(navi_bg3, top_page_navi_bg_imgs[14]);
    lv_image_set_pivot(navi_bg3, 0, 0);
    lv_image_set_rotation(navi_bg3, 0);
    lv_image_set_scale(navi_bg3, 256);
    lv_obj_set_pos(navi_bg3, 1024 - 72 - 20, SCREEN_H - 144 - 5);
    lv_obj_set_size(navi_bg3, 72, 144);

    lv_obj_t *navi_btn_zoom_in = lv_image_create(parent);
    lv_image_set_src(navi_btn_zoom_in, top_page_navi_bg_imgs[15]);
    lv_image_set_pivot(navi_btn_zoom_in, 0, 0);
    lv_image_set_rotation(navi_btn_zoom_in, 0);
    lv_image_set_scale(navi_btn_zoom_in, 256);
    lv_obj_set_pos(navi_btn_zoom_in, 1024 - 72 - 20,
                   SCREEN_H - 144 - 5);
    lv_obj_set_size(navi_btn_zoom_in, 72, 72);
    lv_obj_add_flag(navi_btn_zoom_in, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(navi_btn_zoom_in, map_navi_zoom_btn_cb,
                        LV_EVENT_RELEASED, (void *)(intptr_t) +1);

    lv_obj_t *navi_btn_zoom_out = lv_image_create(parent);
    lv_image_set_src(navi_btn_zoom_out, top_page_navi_bg_imgs[17]);
    lv_image_set_pivot(navi_btn_zoom_out, 0, 0);
    lv_image_set_rotation(navi_btn_zoom_out, 0);
    lv_obj_set_pos(navi_btn_zoom_out, 1024 - 72 - 20,
                   SCREEN_H - 72 - 5);
    lv_obj_set_size(navi_btn_zoom_out, 72, 72);
    lv_obj_add_flag(navi_btn_zoom_out, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(navi_btn_zoom_out, map_navi_zoom_btn_cb,
                        LV_EVENT_RELEASED, (void *)(intptr_t) -1);


    // 导航箭头
    /* 父对象是**页面**（parent），不是画布：画布的子对象会连位置带旋转都跟着画布走，
     * 而箭头要的是"钉在地图上车辆那个点"：屏幕位置 = 画布位置 + 车辆画布坐标，由
     * map_nav_arrow_sync() 在每次画布移动时重算（拖动时因此跟着画布走，见那里的说明）。
     * 初始位置就是那个函数算的：画布此刻在中性位 (0,-108)、车辆画布坐标初值取画布
     * 中心，合起来正是原来钉在屏幕中心 (1024/2, SCREEN_H/2) 的画面位置。 */
    lv_obj_t *navi_arrow2 = lv_image_create(parent);
    lv_image_set_src(navi_arrow2, top_page_navi_bg_imgs[19]);
    lv_image_set_pivot(navi_arrow2, 0, 0);
    lv_image_set_rotation(navi_arrow2, 0);
    lv_image_set_scale(navi_arrow2, 256);
    lv_obj_set_size(navi_arrow2, MAP_NAV_ARROW_SIZE, MAP_NAV_ARROW_SIZE);
    /* 纯装饰图，不接触摸：它在拖动接收层之上（后建的在上），留着 CLICKABLE 的话
     * 屏幕正中 84x84 收不到拖动。同上面两张装饰图的处理。 */
    lv_obj_remove_flag(navi_arrow2, LV_OBJ_FLAG_CLICKABLE);
    p_app_map->cur_point = navi_arrow2;
    map_nav_arrow_sync();

    //比例尺
    lv_obj_t *navi_scale = lv_image_create(parent);
    lv_image_set_src(navi_scale, top_page_navi_bg_imgs[20]);
    lv_image_set_pivot(navi_scale, 0, 0);
    lv_image_set_rotation(navi_scale, 0);
    lv_image_set_scale(navi_scale, 256);
    lv_obj_set_size(navi_scale, 71, 6);
    lv_obj_set_pos(navi_scale, 1024 - 144 - 40, SCREEN_H - 15);
    /* 用独立字段存刻度条图片：以前这里复用了 scale_count，把 _create_canvas_method1
     * 里存的文本标签指针覆盖掉了，导致右下角数值再也拿不到句柄、永远不更新。 */
    p_app_map->scale_bar = navi_scale;
#endif /* !YADI_MAP_HIDE_NAV_OVERLAY_TEST */
}