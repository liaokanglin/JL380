#include "system/includes.h"
#include "gfx_pub.h"
#include <math.h>
#include "mlpfile.h"
#include "dbase.h"
#include "asm/psram_api.h"   /* psram_cache_check：确认 map_buf 是否已转 no-cache */

// 外部变量声明
extern int32_t m_fp_cnt;
extern gfx_color_t m_border_color;
extern void __draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color);
extern bool __calc_points(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
extern lv_color_t *buf_pointer;
extern struct gps_map_t gps_map_info;
extern int get_cur_contour(void);
extern int gfx_wdth;
extern int gfx_hght;
extern int get_draw_buffer_index();
extern void gfx_color_set(gfx_color_t color);
extern void *db_get_item(db_hndl_t* phndl, uint32_t row, uint32_t col);

/* M_PI 由 <math.h> 提供，重复定义会在 -Werror 下报错 */

/* ---- 道路绘制统计（只做诊断，map_task.c 在道路回调前后清零/打印） ----
 * seg  : gfx_draw_line 被调用次数（≈道路段数）
 * area : 每段"长 x 宽"的估算面积（实际填充像素量同量级）
 * aa   : 抗锯齿 Wu 循环的总步数（每步 2 次混色）
 * 三个数配合 rd 毫秒就能判断瓶颈是"段太多"、"面积太大"还是"AA 太贵"。 */
unsigned int g_road_seg_count;
unsigned int g_road_area_est;
unsigned int g_road_aa_steps;
/* 道路耗时分段（1ms 采样累加，仅统计编译时有效）：
 *   fill = 变换+四边形填充；join = 拐角补角；aa = 两条长边的 Wu。 */
unsigned int g_road_fill_ms;
unsigned int g_road_join_ms;
unsigned int g_road_aa_ms;

#if MAP_GPU_ROADS_ENABLE
/* 道路 GPU 化：worker 只收几何，present 用 lv_draw_line 画（见 gfx_pub.h）。
 * 一帧的道路段数实测 ~500，表按 640 留余量；满了就退回 CPU 绘制。 */
map_gpu_road_cmd_t g_map_gpu_roads[MAP_GPU_ROAD_CMD_MAX];
uint16_t g_map_gpu_road_num;
uint8_t  g_map_gpu_road_overflow;
#endif

/* 诊断开关：1 = gfx_draw_line 只统计、不真正绘制。
 * 用来把"引擎查询 + 回调" 与 "我们的画线" 拆开量：
 *   置 1 烧一次，若 rd 仍在 100ms 量级 → 耗时在引擎侧（空间索引/数据读取）；
 *   若 rd 掉到几毫秒 → 耗时在画线（截面/填充/AA）。
 * 出货必须保持 0（置 1 时地图上不画道路/等高线）。 */
#ifndef MAP_ROAD_DIAG_SKIP_DRAW
#define MAP_ROAD_DIAG_SKIP_DRAW 0
#endif

/* 诊断开关：1 = 只算截面/斜率，不填四边形也不做 AA。
 * 与 SKIP_DRAW 配合可把 rd 拆成三段：查询 / 每段固定开销 / 填充。 */
#ifndef MAP_ROAD_DIAG_SKIP_FILL
#define MAP_ROAD_DIAG_SKIP_FILL 0
#endif

/* 车头朝上帧在此处完成坐标变换。地图 SDK 仍以正北坐标回调图元，只有写入
 * 最终 RGB565 缓冲前才绕源坐标中心旋转，因此不需要第三张旋转中间缓冲。 */
static bool g_map_frame_transform_enable = false;
static int32_t g_map_frame_source_w = 0;
static int32_t g_map_frame_source_h = 0;
static double g_map_frame_sin = 0.0;
static double g_map_frame_cos = 1.0;

void gfx_map_frame_transform_set(bool enable, int16_t angle_tenths,
                                 int32_t source_width, int32_t source_height)
{
    g_map_frame_transform_enable = enable;
    g_map_frame_source_w = source_width;
    g_map_frame_source_h = source_height;
    if (enable) {
        double angle = (double)angle_tenths * M_PI / 1800.0;

        /* 一张地图帧内所有图元共用航向。三角函数只在切帧时计算一次，
         * 顶点回调中只保留乘加，避免首帧被道路顶点数量拖慢。 */
        g_map_frame_sin = sin(angle);
        g_map_frame_cos = cos(angle);
    } else {
        g_map_frame_sin = 0.0;
        g_map_frame_cos = 1.0;
    }
}

void gfx_map_frame_transform_point(gfx_point_t *point)
{
    double source_x;
    double source_y;

    if (!g_map_frame_transform_enable || point == NULL ||
        g_map_frame_source_w <= 0 || g_map_frame_source_h <= 0) {
        return;
    }

    /* SDK 坐标 Y 轴向下；正角方向与导航画面需要的顺时针视觉旋转一致。 */
    source_x = (double)point->x - (double)g_map_frame_source_w / 2.0;
    source_y = (double)point->y - (double)g_map_frame_source_h / 2.0;
    point->x = (int32_t)lround(g_map_frame_cos * source_x -
                               g_map_frame_sin * source_y +
                               (double)gfx_wdth / 2.0);
    point->y = (int32_t)lround(g_map_frame_sin * source_x +
                               g_map_frame_cos * source_y +
                               (double)gfx_hght / 2.0);
}

void gfx_map_frame_transform_points(gfx_point_t *points, uint16_t num)
{
    uint16_t i;

    if (!g_map_frame_transform_enable || points == NULL) {
        return;
    }
    for (i = 0; i < num; i++) {
        gfx_map_frame_transform_point(&points[i]);
    }
}

/* 预旋转后，原本接近水平/垂直的宽道路会变成斜四边形。原有扫描线填充只写
 * 实色像素，斜边会出现台阶。下面仅给宽线外缘补一像素 coverage，不改变原有
 * 未旋转地图的栅格化路径，也不需要额外帧缓冲。 */
/* 把前景色按 coverage 混到背景色上，全程留在 RGB565 域里算。
 *
 * 不能用 lv_color_mix()：它操作的是 lv_color_t，而 LVGL v9 里 lv_color_t 是
 * 3 字节的 RGB888 结构体 {blue, green, red}，地图画布却是 2 字节/像素的
 * RGB565。用它既会算错颜色，也会写错地址。 */
static gfx_color_t gfx_map_frame_mix565(gfx_color_t fg, gfx_color_t bg,
                                        uint8_t coverage)
{
    uint32_t inv = 255u - (uint32_t)coverage;
    uint32_t r = (((fg >> 11) & 0x1Fu) * coverage +
                  ((bg >> 11) & 0x1Fu) * inv + 127u) / 255u;
    uint32_t g = (((fg >> 5) & 0x3Fu) * coverage +
                  ((bg >> 5) & 0x3Fu) * inv + 127u) / 255u;
    uint32_t b = ((fg & 0x1Fu) * coverage +
                  (bg & 0x1Fu) * inv + 127u) / 255u;

    return (gfx_color_t)((r << 11) | (g << 5) | b);
}

/* --- Q24 定点 Wu 抗锯齿（照 CCM4211/AC8117 的 gfx_aa_edge_fixed） ---
 * 与旧实现的区别：
 *   - 全整数（Q24 斜率），每像素只有加法和移位，没有 double；
 *   - 层级清单**每条边只查一次**，不是每像素查表；
 *   - 覆盖率 0~255 全量程（旧实现最大 160）。 */
static void gfx_aa_blend_pixel(int32_t x, int32_t y, gfx_color_t color,
                               uint32_t alpha, const gfx_color_t *blk, int nb)
{
    gfx_color_t bg;
    uint32_t a;
    uint32_t ia;
    uint32_t r;
    uint32_t g;
    uint32_t b;

    if (alpha == 0) {
        return;
    }
    if (g_gfx_clip_en && (x < g_gfx_clip_x1 || x > g_gfx_clip_x2)) {
        return;
    }
    if (x < 0 || x >= gfx_wdth || y < 0 || y >= gfx_hght) {
        return;
    }

    bg = GFX_PIXEL(x, y);
    /* 内侧那个像素实心填充已经写成目标色，混了也不变 —— 省一次写。 */
    if (bg == color) {
        return;
    }
    if (nb > 0) {
        int k;

        for (k = 0; k < nb; k++) {
            if (bg == blk[k]) {
                return;    /* 层级清单里的颜色挡得住 */
            }
        }
    }

    if (alpha >= 255) {
        GFX_PIXEL(x, y) = color;
        return;
    }

    a = alpha;
    ia = 256u - a;
    r = ((((bg >> 11) & 0x1Fu) * ia) + (((color >> 11) & 0x1Fu) * a)) >> 8;
    g = ((((bg >> 5) & 0x3Fu) * ia) + (((color >> 5) & 0x3Fu) * a)) >> 8;
    b = (((bg & 0x1Fu) * ia) + ((color & 0x1Fu) * a)) >> 8;
    GFX_PIXEL(x, y) = (gfx_color_t)((r << 11) | (g << 5) | b);
}

#ifndef GFX_LINE_AA_ENABLE
#define GFX_LINE_AA_ENABLE 1
#endif

#define GFX_AA_FP_SHIFT 24
#define GFX_AA_FP_ONE   (1L << GFX_AA_FP_SHIFT)

static void gfx_aa_edge_fixed(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                              gfx_color_t color)
{
    int64_t dx = (int64_t)x1 - x0;
    int64_t dy = (int64_t)y1 - y0;
    bool steep;
    int32_t major;
    int32_t major_start;
    int32_t major_end;
    int32_t major_clip_max;
    int32_t gradient_fp;
    int64_t inter_fp;
    const gfx_color_t *blk = NULL;
    int nb = 0;

    /* 水平/垂直边没有斜向台阶；实心填充已经覆盖到边。 */
    if (x0 == x1 || y0 == y1) {
        return;
    }

    if (dx < 0) {
        dx = -dx;
    }
    if (dy < 0) {
        dy = -dy;
    }
    steep = dy > dx;

    /* 按 |dy| > |dx| 转置，保证 major 轴单调；再保证 x0 <= x1。 */
    if (steep) {
        int32_t tmp;
        tmp = x0;
        x0 = y0;
        y0 = tmp;
        tmp = x1;
        x1 = y1;
        y1 = tmp;
    }
    if (x0 > x1) {
        int32_t tmp;
        tmp = x0;
        x0 = x1;
        x1 = tmp;
        tmp = y0;
        y0 = y1;
        y1 = tmp;
    }

    gradient_fp = (int32_t)(((int64_t)y1 - y0) * GFX_AA_FP_ONE / (x1 - x0));
    major_start = x0;
    major_end = x1;
    major_clip_max = steep ? gfx_hght - 1 : gfx_wdth - 1;
    if (major_end < 0 || major_start > major_clip_max) {
        return;
    }
    if (major_start < 0) {
        major_start = 0;
    }
    if (major_end > major_clip_max) {
        major_end = major_clip_max;
    }
    if (major_start > major_end) {
        return;
    }

    inter_fp = (int64_t)y0 * GFX_AA_FP_ONE +
               (int64_t)(major_start - x0) * gradient_fp;

    /* 这条边的拦截清单只查一次。层级关闭时清单为空。 */
    if (gfx_color_layer_get()) {
        nb = gfx_color_block_list(color, &blk);
    }

    for (major = major_start; major <= major_end; major++, inter_fp += gradient_fp) {
        int32_t minor = (int32_t)(inter_fp >> GFX_AA_FP_SHIFT);
        uint32_t fraction = (uint32_t)(inter_fp - (int64_t)minor * GFX_AA_FP_ONE);
        uint8_t cov1 = (uint8_t)(fraction >> (GFX_AA_FP_SHIFT - 8));
        uint8_t cov0 = (uint8_t)(255U - cov1);

#if MAP_ROAD_STATS_LOG
        g_road_aa_steps++;
#endif

        if (steep) {
            gfx_aa_blend_pixel(minor, major, color, cov0, blk, nb);
            gfx_aa_blend_pixel(minor + 1, major, color, cov1, blk, nb);
        } else {
            gfx_aa_blend_pixel(major, minor, color, cov0, blk, nb);
            gfx_aa_blend_pixel(major, minor + 1, color, cov1, blk, nb);
        }
    }
}

/* 抗锯齿线宽门限。
 *
 * 只有**道路宽线**会走 AA（gfx_draw_line 的 width>1 分支且车头朝上变换开启时）；
 * landuse/水域只走 gfx_fill_polygon，没有任何 AA。
 *
 * 本工程道路线宽：motorway 16 / trunk 12 / primary 9 / other 4。
 *   4  → 四档全做 AA（观感最好，最慢；other 段数最多，占 AA 像素的大头）
 *   5  → 跳过 other(4)，只给高速/主干/次干做 AA
 *   10 → 只给 motorway(16)/trunk(12) 做
 *   99 → 道路完全不做 AA（纯实心填充，最快，边缘会有台阶）
 * 改这一个数即可在观感与耗时之间取舍，不需要动其它代码。 */
#ifndef GFX_LINE_AA_MIN_WIDTH
#define GFX_LINE_AA_MIN_WIDTH 4u
#endif

static void gfx_map_frame_antialias_polygon(const gfx_point_t *points,
        uint16_t num,
        gfx_color_t color,
        uint16_t width)
{
    uint16_t i;

    if (!g_map_frame_transform_enable || points == NULL || num < 3 ||
        width < GFX_LINE_AA_MIN_WIDTH) {
        return;
    }
    for (i = 0; i < num; i++) {
        uint16_t next = (uint16_t)((i + 1U) % num);

        gfx_aa_edge_fixed(points[i].x, points[i].y,
                          points[next].x, points[next].y, color);
    }
}

// 内存分配和释放宏定义
#define map_malloc      malloc
#define map_free        free

// 建筑物名称结构体数组
gps_map_name_t map_building[3][5];
// 等高线结构体数组
gps_map_contour_t map_contour[3][10];
//道路名称-每个画布只有1个道路名称
gps_map_road_name_t map_roads[3][5];

// 地图建筑物名字累加计数（控制显示，暂定5）
int building_name_count = 0;
// 地图建筑物名字累加计数（控制显示，暂定5）
int poi_name_count = 0;
// 等高线尺寸累加计数（控制显示，暂定10）
int contour_size_count = 0;


// 上次获取到的等高线值
int last_contour_record = 0;
// 当前获取到的等高线值
int cur_contour_record = 0;
// 当前等高线不用再更新位置了
int cur_contour_pos = 0;

//*********** 地图建筑物名字累加计数（控制显示，暂定5） *********************
int roads_name_count;

/**********************************************************************
 *
 *              新增10个建筑物名称 10个道路名称 10个POI名称
 *
***********************************************************************/


// 10个建筑物名称
gps_map_name_t map_building_new[3][MAP_BUILDING_COUNT_NEW];
// 10个POI名称
gps_map_name_t map_poi_new[3][MAP_BUILDING_COUNT_NEW];
// 10个道路名称
gps_map_road_name_new_t map_roads_new_new[3][MAP_BUILDING_COUNT_NEW];

gps_map_road_name_t map_roads_new[3][MAP_BUILDING_COUNT_NEW];


/* ===================== 颜色层级（gfx_need_draw）=====================
 * 道路是按"类别"先后画的，后画的普通道路会盖掉先画的主干道，交叉口上的主干道
 * 就被切成一段一段。这里给颜色定层级，绘制时只有"新颜色层级 >= 旧颜色层级"才
 * 允许覆盖 —— 层次由**类别（道路等级）**决定，而不是由绘制顺序决定：
 *     导航线/轨迹线                     = GFX_LAYER_ROUTE
 *     高速路 motorway                   = GFX_LAYER_ROAD_MOTOR
 *     主干道 trunk                      = GFX_LAYER_ROAD_MAIN
 *     次干道 primary                    = GFX_LAYER_ROAD_SUB
 *     普通道路 other                    = GFX_LAYER_ROAD_OTHER
 *     非道路区域（背景/水域/landuse/建筑物/等高线）= 0，即"没登记过"
 * 所以层级跟色值无关：**不是**按颜色深浅、亮度或数值大小排的，也不是在这里写
 * 死一张色值表。级别是在 map_task.c 按类别设色的那一行登记的（"颜色层级在这
 * 里"），改调色板、换缩放档、改颜色值都跟着走，这里一个色值常量都不出现。
 * 色值在这里只是 draw_hline() 手里唯一有的东西（它只收到一个 m_color），不得
 * 不用它当查询键 —— 键是在类别那一侧登记的，所以查出来的级别仍然是类别。
 * 表里查不到的颜色按 0 级算：跟谁都 >= 0，也就是"照画"，没登记时行为不变。
 * 默认关闭（与参考实现一致），由 gfx_set_color_layer(true) 打开；关闭时
 * draw_hline() 走原来的整段直写，行为与加这个机制之前完全一样。 */
/* 表容量：四条道路色 + 轨迹色（g_color/error_color/蓝线…每变一个色值占一格）。
 * 满了会在登记处打一行警告 —— 别静默丢，丢了那一色就退化成 0 级（被道路盖住）。 */
#define GFX_LAYER_MAX 16

static bool m_color_layter = false;          /* 颜色层级机制开关（拼写沿用参考实现） */

typedef struct {
    gfx_color_t color;
    int level;
} gfx_layer_t;

/* 空表起步：凭据「登记」而不是凭据「写死的色值」。没人登记 = 全 0 级 = 照画，
 * 所以即便登记漏了也是"机制不生效"，不会画错。 */
static gfx_layer_t layers[GFX_LAYER_MAX];
static int layer_count = 0;

/* 上面这张表的"反向"预计算：按级别排在下面 gfx_layer_block_rebuild() 里算，
 * 供绘制热循环用。声明放在这里是因为 gfx_color_layer_set()（紧跟着）一改动
 * 这张表就得让反向表失效。 */
#define GFX_LAYER_LEVELS (GFX_LAYER_ROUTE + 1)

static gfx_color_t m_block_tab[GFX_LAYER_LEVELS][GFX_LAYER_MAX];
static int m_block_cnt[GFX_LAYER_LEVELS];
static bool m_block_valid = false;

/* 登记一个颜色的层级（同色覆盖，且只升不降）。级别由类别给，见 gfx_pub.h 的
 * GFX_LAYER_ROAD_MAIN/GFX_LAYER_ROAD_OTHER；由 map_task.c 在按类别设色的同一处
 * 调用 —— 那一行本身就是"这是主干道"，所以层级来自类别，不来自色值。 */
void gfx_color_layer_set(int level, gfx_color_t color)
{
    int i;

    for (i = 0; i < layer_count; i++) {
        if (layers[i].color == color) {
            if (layers[i].level < level) {
                layers[i].level = level;
                m_block_valid = false;   /* 反向表跟着失效，下次查询重建 */
            }
            return;
        }
    }
    if (layer_count < (int)(sizeof(layers) / sizeof(layers[0]))) {
        layers[layer_count].color = color;
        layers[layer_count].level = level;
        layer_count++;
        m_block_valid = false;
    } else {
        /* 表满：这一色不会被登记，等于 0 级（会被道路盖住）。宁可吵一句。 */
        printf("[MAP_DBG] color layer table full, drop %x=L%d\n",
               (unsigned)color, level);
    }
}

/* 查一个颜色的层级；没登记过 = 0 级（与 gfx_need_draw 的口径一致）。给抗锯齿用，
 * 它拿不到"新颜色 vs 旧颜色"的完整判断，只能自己比层级，见
 * gfx_map_frame_blend_pixel()。 */
int gfx_color_level_get(gfx_color_t color)
{
    int i;

    for (i = 0; i < layer_count; i++) {
        if (layers[i].color == color) {
            return layers[i].level;
        }
    }
    return GFX_LAYER_NONE;
}

/* ---- 热循环用的"这一色会被谁拦住"预计算表 ----
 *
 * gfx_need_draw() 一次调用要遍历 layers[] 两趟（新色一趟、旧色一趟），而
 * draw_hline() 是**逐像素**调它 —— 一帧几十万像素就是几十万次"函数调用 +
 * 两趟 16 项查表"。这里把同一张表换个方向预计算一次：
 *
 *     能挡住"级别 L 的颜色"的 = 所有已登记的、级别 > L 的颜色。
 *
 * 级别只有 0..GFX_LAYER_ROUTE 这么多档，登记表又只在启动、切换缩放档时变，
 * 所以整张表可以一次算好：绘制前查一次（每次 draw_hline 一次，不是每像素一次），
 * 拿到一张色值清单 —— 清单为空就是"谁都挡不住"，那时连回读都不用。
 *
 * 规则只有一个来源（gfx_need_draw()）：拦得住 <=> 旧色已登记且 level(旧色) > 新级。
 * 这里只是那条规则的预计算展开，没有第二套判据。
 * 三张静态表的声明在上面层级表旁边（gfx_color_layer_set() 要让它失效）。 */
static void gfx_layer_block_rebuild(void)
{
    int i, lv;

    for (lv = 0; lv < GFX_LAYER_LEVELS; lv++) {
        m_block_cnt[lv] = 0;
    }

    for (i = 0; i < layer_count; i++) {
        int cl = layers[i].level;

        /* 登记在 cl 级 ⇒ 它能挡住所有级别 < cl 的颜色。 */
        for (lv = 0; lv < cl && lv < GFX_LAYER_LEVELS; lv++) {
            if (m_block_cnt[lv] < GFX_LAYER_MAX) {
                m_block_tab[lv][m_block_cnt[lv]++] = layers[i].color;
            }
        }
    }
    m_block_valid = true;
}

/* 取"画这个颜色时，哪些颜色能挡住它"的清单。给绘制热循环用。
 *   返回 -1 ：机制关闭（调用方照旧全画）；
 *   返回  0 ：谁也挡不住，可以整段直写、连回读都不用；
 *   返回 >0 ：每像素拿旧色跟 *list 里的 n 项比一下，命中就别写。
 * *list 指向内部静态表，下次改层级表之前一直有效。 */
int gfx_color_block_list(gfx_color_t new_color, const gfx_color_t **list)
{
    int lv;

    if (!m_color_layter) {
        *list = NULL;
        return -1;
    }
    if (!m_block_valid) {
        gfx_layer_block_rebuild();
    }

    lv = gfx_color_level_get(new_color);
    if (lv >= GFX_LAYER_LEVELS) {
        /* 登记级别超出了表宽：那比它更高的级别根本不存在，谁也挡不住它。
         * 正常只有 0..GFX_LAYER_ROUTE，走不到这里，兜住而已。 */
        *list = m_block_tab[GFX_LAYER_LEVELS - 1];
        return 0;
    }

    *list = m_block_tab[lv];
    return m_block_cnt[lv];
}

bool gfx_need_draw(gfx_color_t new_color, gfx_color_t old_color)
{
    int i;
    int old_level = 0, new_level = 0;
    bool new_found = false, old_found = false;

    if (!m_color_layter) {
        return true;    /* 机制关闭：全部绘制 */
    }
    if (new_color == old_color) {
        return true;    /* 相同颜色：直接覆盖 */
    }

    for (i = 0; i < layer_count; i++) {
        if (!new_found && new_color == layers[i].color) {
            new_level = layers[i].level;
            new_found = true;
        }
        if (!old_found && old_color == layers[i].color) {
            old_level = layers[i].level;
            old_found = true;
        }
        if (new_found && old_found) {
            break;    /* 两个颜色都找到即提前结束 */
        }
    }
    return (new_level >= old_level);             /* 仅高级色可覆盖低级色 */
}

void gfx_set_color_layer(bool enable)
{
    m_color_layter = enable;
}

bool gfx_color_layer_get(void)
{
#if MAP_COLOR_LAYER_ENABLE
    return m_color_layter;
#else
    /* 总开关关掉时恒返回 0：即使别处误调了 gfx_set_color_layer(true)，
     * 库内 draw_hline / gfx_draw_line 的逐像素层级判定也不会生效。 */
    return false;
#endif
}

/* 启动时打一遍层级表：调色板改了而登记没跟上，从这一行就能看出来。
 * 只用 %x（不带宽度/标志），SDK 的 printf 不支持 %+3d 这类带标志的转换符。 */
void gfx_color_layer_dump(void)
{
    int i;

    printf("[MAP_DBG] color layer=%d table:", (int)m_color_layter);
    for (i = 0; i < layer_count; i++) {
        printf(" %x=L%d", (unsigned)layers[i].color, layers[i].level);
    }
    printf("\n");
}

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
void gfx_init(void)
{
    //memset(gfx_buffer, 0x00, sizeof(gfx_buffer));
}

/*****************************************************************
 *
 *  Function: get_info_from_draw
 *
 *  Description: 从绘制中获取信息。
 *
 *  Parameters:
 *      - points: 点数组。
 *      - y_max: 最大y坐标。
 *      - y_min: 最小y坐标。
 *      - num: 点的数量。
 *      - pmodule: 地图模块指针。
 *      - id: 标识。
 *
 *  Return: None
 *
 *****************************************************************/
void get_info_from_draw(gfx_point_t *points, int32_t y_max, int32_t y_min, uint16_t num, mlp_map_module_t *pmodule, uint32_t id);

/*****************************************************************
 *
 *  Function: find_center
 *
 *  Description: 获取中心点坐标。
 *
 *  Parameters:
 *      - points: 点数组。
 *      - num: 点的数量。
 *
 *  Return:
 *      - gfx_point_t: 中心点坐标。
 *
 *****************************************************************/
gfx_point_t find_center(gfx_point_t *points, int num)
{
    int32_t x_sum = 0, y_sum = 0;

    for (int i = 0; i < num; i++) {
        x_sum += points[i].x;
        y_sum += points[i].y;
    }
    gfx_point_t center;
    center.x = x_sum / num;
    center.y = y_sum / num;
    return center;
}

/*****************************************************************
 *
 *  Function: get_map_building_contour
 *
 *  Description: 获取正在画线的画布的所有建筑物名字与等高线尺寸。
 *
 *  Parameters:
 *      - building: 存储建筑物信息的结构体指针。
 *      - contour: 存储等高线信息的结构体指针。
 *      - index: 画布索引。
 *
 *  Return: None
 *
 *****************************************************************/
void get_map_building_contour(gps_map_name_t* building, gps_map_contour_t* contour, int index)
{
    if (index < 0 || index >= 3) {
        printf("Index out of bounds: %d\n", index);
        return;
    }

    printf("MM_the_sizeof(map_building[index]) = %zu \n", sizeof(map_building[index]));
    memcpy(building, map_building[index], sizeof(map_building[index]));
    memcpy(contour, map_contour[index], sizeof(map_contour[index]));
}

void get_map_building_contour_new(gps_map_name_t* building, gps_map_road_name_t* roads, gps_map_name_t* poi, int index)
{
    if (index < 0 || index >= 3) {
        printf("Index out of bounds: %d\n", index);
        return;
    }

    /* 原来这里每帧打一行 "MM_the_sizeof(...)"，115200 串口上是阻塞的，
     * 会把换帧耗时抬高；量性能/看观感都用不着，已去掉。 */
    memcpy(building, map_building_new[index], sizeof(map_building_new[index]));
    memcpy(roads, map_roads_new[index], sizeof(map_roads_new[index]));
    memcpy(poi, map_poi_new[index], sizeof(map_poi_new[index]));
}

/*****************************************************************
 *
 *  Function: clean_map_building_contour
 *
 *  Description: 清除正在画线的画布的所有建筑物名字与等高线尺寸。
 *
 *  Parameters:
 *      - index: 画布索引。
 *
 *  Return: None
 *
 *****************************************************************/
void clean_map_building_contour(int index)
{
    building_name_count = 0;
    contour_size_count = 0;
    poi_name_count = 0;
    set_poi_get_flag(true);  // 可以获取POI兴趣点
    memset(&map_building[index], 0, sizeof(map_building[index]));
    memset(&map_contour[index], 0, sizeof(map_contour[index]));
    memset(&map_roads[index], 0, sizeof(map_roads[index]));


    // 清除建筑物
    memset(&map_building_new[index], 0, sizeof(map_building_new[index]));
    // 清除道路
    memset(&map_roads_new[index], 0, sizeof(map_roads_new[index]));
    // 清除POI
    memset(&map_poi_new[index], 0, sizeof(map_poi_new[index]));
    // 清除有角度的道理名称点
    memset(&map_roads_new_new[index], 0, sizeof(map_roads_new_new[index]));

}

/*****************************************************************
 *
 *  Function: gfx_fill_polygon
 *
 *  Description: 绘制多边形。
 *
 *  Parameters:
 *      - points: 多边形的点数组。
 *      - num: 多边形点的数量。
 *      - border: 是否绘制边框。
 *
 *  Return: None
 *
 *****************************************************************/
/* ---- 活动边表（AET）快路径（landuse 等大顶点多边形） ----
 * 总开关：GFX_FILL_AET_ENABLE
 *   1 = 顶点数在 [3, MAX] 且高度 <= MAX_H 的多边形走 AET；
 *   0 = 完全不做 AET，全部走逐行全顶点循环（同时不占 AET 的静态表）。
 *
 * AET 与 baikal 一致：n>=3 都可走；道路四边形不经过这里（gfx_draw_line
 * 走 gfx_fill_quad_direct），所以不受 AET 开销影响。
 * 超出表范围的多边形退回逐行全顶点循环，结果一致。 */
/* 总开关定义在 gfx_pub.h（版本标记也要读它）。 */

#ifndef GFX_FILL_AET_MAX
#define GFX_FILL_AET_MAX        10240    /* 单多边形边数上限（int16 存索引） */
#endif
#ifndef GFX_FILL_AET_MAX_H
#define GFX_FILL_AET_MAX_H      2048    /* 扫描行数上限，必须 >= 画布高度 */
#endif
#ifndef GFX_FILL_AET_PROBE
#define GFX_FILL_AET_PROBE      0       /* 打印见过的最多顶点数，定表大小用 */
#endif

#if GFX_FILL_AET_ENABLE
static int16_t s_aet_next[GFX_FILL_AET_MAX];
static int16_t s_aet_act[GFX_FILL_AET_MAX];
static int16_t s_aet_head[GFX_FILL_AET_MAX_H];
#endif

#if GFX_FILL_AET_PROBE
static int32_t g_fill_max_num;
#endif

/* 扫描线填充主体（不含车头朝上变换与边框）。 */
static void gfx_fill_scanlines(gfx_point_t *points, uint16_t num)
{
    int32_t i;
    int32_t y;
    int32_t ymin;
    int32_t ymax;
    int32_t idx;
    int32_t y0;
    int32_t y1;
    int32_t n = (int32_t)num;

#if GFX_FILL_AET_PROBE
    if (n > g_fill_max_num) {
        g_fill_max_num = n;
        printf("[MAP_FILL] max vertex num=%d\n", (int)n);
    }
#endif

    ymin = gfx_hght;
    ymax = 0;
    for (i = 0; i < n; i++) {
        if (points[i].y < ymin) {
            ymin = points[i].y;
        }
        if (points[i].y > ymax) {
            ymax = points[i].y;
        }
    }
    if (ymin < 0) {
        ymin = 0;
    }
    if (ymax >= gfx_hght) {
        ymax = gfx_hght - 1;
    }
    if (ymin > ymax) {
        return;
    }

#if GFX_FILL_AET_ENABLE
    if (n >= 3 && n <= GFX_FILL_AET_MAX &&
        (ymax - ymin + 1) <= GFX_FILL_AET_MAX_H) {
        int32_t h = ymax - ymin + 1;
        int32_t act = 0;

        for (i = 0; i < h; i++) {
            s_aet_head[i] = -1;
        }

        for (i = n - 1; i >= 0; i--) {
            int32_t ylo;
            int32_t yhi;
            int32_t a;

            idx = (i + 1) % n;
            y0 = points[i].y;
            y1 = points[idx].y;
            ylo = (y0 < y1) ? y0 : y1;
            yhi = (y0 > y1) ? y0 : y1;
            a = (ylo < ymin) ? ymin : ylo;
            if (a > ymax || yhi < ymin) {
                continue;
            }
            s_aet_next[i] = s_aet_head[a - ymin];
            s_aet_head[a - ymin] = (int16_t)i;
        }

        for (y = ymin; y <= ymax; y++) {
            int32_t e;
            int32_t k;

            m_fp_cnt = 0;

            e = s_aet_head[y - ymin];
            while (e >= 0) {
                int32_t ne = (int32_t)s_aet_next[e];

                if (act >= GFX_FILL_AET_MAX) {
                    break;
                }

                k = act;
                while (k > 0 && (int32_t)s_aet_act[k - 1] > e) {
                    s_aet_act[k] = s_aet_act[k - 1];
                    k--;
                }
                s_aet_act[k] = (int16_t)e;
                act++;
                e = ne;
            }

            k = 0;
            for (i = 0; i < act; i++) {
                int32_t ei = (int32_t)s_aet_act[i];
                int32_t ej = (ei + 1) % n;

                if (points[ei].y < y && points[ej].y < y) {
                    continue;
                }
                s_aet_act[k] = (int16_t)ei;
                k++;
            }
            act = k;

            for (i = 0; i < act; i++) {
                int32_t ei = (int32_t)s_aet_act[i];

                idx = (ei + 1) % n;
                y0 = points[ei].y;
                y1 = points[idx].y;
                if (y0 == y) {
                    if (y1 == y) {
                        draw_hline(points[ei].x, points[ei].y, points[idx].x, points[idx].y);
                    } else {
                        int32_t y_prev = get_prev_diff_y(points, num, ei, y);
                        if (y_prev != y) {
                            add_point(points[ei].x, y, y_prev - y, y1 - y);
                        }
                    }
                } else if (y1 != y) {
                    if (((y1 >= y) && (y0 <= y)) || ((y0 >= y) && (y1 <= y))) {
                        int32_t intersect;
                        if (gfx_utl_calc_inter_y(y, &intersect, &points[ei], &points[idx])) {
#if GFX_FILL_VSUPP
                            addx(intersect, (points[ei].x == points[idx].x) ? 1 : 0);
#else
                            addx(intersect, 0);
#endif
                        }
                    }
                }
            }
            flushx(y);
        }
        return;
    }
#endif /* GFX_FILL_AET_ENABLE */

    /* 慢路径：AET 关闭、顶点太少/太多、或高度超表，逐行遍历全部顶点。 */
    for (y = ymin; y <= ymax; y++) {
        m_fp_cnt = 0;
        for (i = 0; i < n; i++) {
            idx = (i + 1) % n;
            y0 = points[i].y;
            y1 = points[idx].y;
            if (y0 == y) {
                if (y1 == y) {
                    draw_hline(points[i].x, points[i].y, points[idx].x, points[idx].y);
                } else {
                    int32_t y_prev = get_prev_diff_y(points, num, i, y);
                    if (y_prev != y) {
                        add_point(points[i].x, y, y_prev - y, y1 - y);
                    }
                }
            } else if (y1 != y) {
                if (((y1 >= y) && (y0 <= y)) || ((y0 >= y) && (y1 <= y))) {
                    int32_t intersect;
                    if (gfx_utl_calc_inter_y(y, &intersect, &points[i], &points[idx])) {
#if GFX_FILL_VSUPP
                        addx(intersect, (points[i].x == points[idx].x) ? 1 : 0);
#else
                        addx(intersect, 0);
#endif
                    }
                }
            }
        }
        flushx(y);
    }
}

void gfx_fill_polygon(gfx_point_t *points, uint16_t num, bool border)
{
    int32_t i;

    gfx_map_frame_transform_points(points, num);
    gfx_fill_scanlines(points, num);

    if (0) { //border)
        for (i = 0; i < num - 1; i++) {
            __draw_line(points[i].x, points[i].y, points[i + 1].x, points[i + 1].y, m_border_color);
        }
    }
}

/* .mhp 地块面填充入口。
 * 原来由 gfx_fill.o 里的**弱默认实现**提供（忽略 grow，直接转 gfx_fill_polygon）；
 * gfx 源码开放出来之后库里不再有这份默认，移植层必须自己给一个，否则链接缺符号。
 * 先保持与弱默认逐像素等价（忽略 grow）；要补相邻地块 1px 接缝时在这里按
 * grow 把扫描行左右各外扩，再转 gfx_fill_polygon。 */
void gfx_fill_polygon_landuse(gfx_point_t* points, uint16_t num, bool border, int32_t grow)
{
    (void)grow;
    gfx_fill_polygon(points, num, border);
}

// 计算两点形成的直线斜率
bool calculate_slope(int x0, int y0, int x1, int y1, double *slope)
{
    if (x0 == x1) {
        // printf("x0 == x1 \n");
        return false; // 垂直直线
    }

    // if(x0 < 0 && x1 < 0)
    // {
    //      *slope = 10;
    // }
    // if(y0 < 0 && y1 < 0)
    // {
    //      *slope = 10;
    // }

    // if(10 == *slope )
    // {
    //     printf("10 == *slope \n");
    //     return false;
    // }



    float y = (y1 - y0);
    float x = (x1 - x0);

    *slope = y / x;
    // printf("calculate_slope:x=%f,y=%f,point(%d,%d)-(%d,%d),*slope=%f \n",x,y,x0,y0,x1,y1,*slope);

    // if(fabs(*slope) < 1)
    // {
    //     printf("calculate_slope:x=%f,y=%f,point(%d,%d)-(%d,%d),*slope=%f \n",x,y,x0,y0,x1,y1,*slope);
    // }




    return true;
}

static double slope = 0;

double get_slope(void)
{
    return slope;
}

void set_slope_zero(void)
{
    slope = 0;
}


static int linestart_x = 0;
static int lineend_x = 0;
int get_linestart_x(void)
{
    return linestart_x;
}

int get_lineend_x(void)
{
    return lineend_x;
}


/*****************************************************************
 *
 *  Function: gfx_draw_line
 *
 *  Description: 绘制线。
 *
 *  Parameters:
 *      - x0: 起始点x坐标。
 *      - y0: 起始点y坐标。
 *      - x1: 结束点x坐标。
 *      - y1: 结束点y坐标。
 *      - color: 线的颜色。
 *      - width: 线宽。
 *
 *  Return: None
 *
 *****************************************************************/
/* 求宽线在 (x,y) 的垂直端面两角（pos 在 +法向 (dy,-dx) 侧；奇数线宽多出的
 * 像素落在 - 侧）。纯整数运算，只有一次 sqrt —— 替代原来每段一次的
 * atan2/sin/cos 三个软浮点超越函数。 */
static void gfx_line_cross_section(int32_t x, int32_t y, int32_t dx, int32_t dy,
                                   uint16_t width, gfx_point_t *pos, gfx_point_t *neg)
{
    int32_t plus_x;
    int32_t plus_y;
    int32_t minus_x;
    int32_t minus_y;

    if (width <= 1) {
        pos->x = x;
        pos->y = y;
        neg->x = x;
        neg->y = y;
        return;
    }

    if (dx == 0) {
        /* 垂直线段的法向就是 x 轴；行进方向决定哪一侧是 +。 */
        int32_t half_w = width / 2;
        int32_t side = (dy > 0) ? half_w : -half_w;

        pos->x = x + side;
        pos->y = y;
        neg->x = x - side;
        neg->y = y;
        return;
    }

    {
        double len = sqrt((double)dx * (double)dx + (double)dy * (double)dy);
        double vx = (double)dy * (double)width / len;
        double vy = (double)(-dx) * (double)width / len;
        int32_t delta_x = (int32_t)(vx >= 0.0 ? vx + 0.5 : vx - 0.5);
        int32_t delta_y = (int32_t)(vy >= 0.0 ? vy + 0.5 : vy - 0.5);

        if (delta_x >= 0) {
            plus_x = (delta_x + 1) / 2;
            minus_x = delta_x / 2;
        } else {
            plus_x = delta_x / 2;
            minus_x = (delta_x - 1) / 2;
        }

        if (delta_y >= 0) {
            plus_y = (delta_y + 1) / 2;
            minus_y = delta_y / 2;
        } else {
            plus_y = delta_y / 2;
            minus_y = (delta_y - 1) / 2;
        }

        pos->x = x + plus_x;
        pos->y = y + plus_y;
        neg->x = x - minus_x;
        neg->y = y - minus_y;
    }
}

#ifndef GFX_LINE_JOIN_ENABLE
#define GFX_LINE_JOIN_ENABLE 1
#endif

#if GFX_LINE_JOIN_ENABLE

typedef struct {
    bool valid;
    int32_t end_x;              /* 上一段末端中心 */
    int32_t end_y;
    uint16_t width;
    gfx_color_t color;
    int32_t dir_x;              /* 上一段方向（预留） */
    int32_t dir_y;
    gfx_point_t end_positive;   /* 上一段末端截面的两个角（+/- 法向） */
    gfx_point_t end_negative;

    /* 当前折线链的首段。join 只朝后补，闭合折线（首尾重合，例如环岛/
     * 环路/自测八边形）回到起点时没有"下一段"可用，要靠这里补最后一个角。 */
    bool chain_valid;
    uint16_t chain_segments;    /* 链上已有段数（含当前段） */
    gfx_point_t chain_start;
    gfx_point_t chain_start_positive;
    gfx_point_t chain_start_negative;
    int32_t chain_dir_x;        /* 链首段方向（预留） */
    int32_t chain_dir_y;
    uint16_t chain_width;
    gfx_color_t chain_color;
} gfx_line_join_state_t;

static gfx_line_join_state_t g_line_join;

/* 每帧开始（gfx_clear）时复位，避免上一帧最后一段与下一帧第一段
 * 恰好同点同色同宽时补出一条横跨两帧的假 join。 */
void gfx_line_join_reset(void)
{
    g_line_join.valid = false;
    g_line_join.chain_valid = false;
}

#else

void gfx_line_join_reset(void)
{
}

#endif /* GFX_LINE_JOIN_ENABLE */

/* 对一条边做 AA（线宽低于阈值时不处理）。补角的楔形外边缘也用它：
 * 密集折线（轨迹）每个拐点的可见轮廓主要就是这两条短边。 */
static void gfx_line_aa_edge(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                             gfx_color_t color, uint16_t width)
{
#if GFX_LINE_AA_ENABLE
    if (width >= GFX_LINE_AA_MIN_WIDTH) {
        gfx_aa_edge_fixed(x0, y0, x1, y1, color);
    }
#else
    (void)x0;
    (void)y0;
    (void)x1;
    (void)y1;
    (void)color;
    (void)width;
#endif
}

/* ---- 四边形专用填充（道路主体，照 baikal gfx_fill_quad_direct） ----
 * 与 gfx_fill_polygon() 的通用扫描线完全同构，只是固定 4 个顶点：
 *   - 边下标用 (i+1)&3，省掉取模；
 *   - 不走诊断/边框/包装层。
 * 语义（含顶点 add_point、水平边 draw_hline、addx/flushx）与原实现逐行一致，
 * 不会出现 DDA 版本的取整/端面差异。 */
#ifndef GFX_QUAD_DIRECT
#define GFX_QUAD_DIRECT     1
#endif

#if GFX_QUAD_DIRECT
/* points 必须是**已变换到画布坐标**的 4 个顶点（我们的移植层在车头朝上
 * 帧里由 gfx_map_frame_transform_points 完成，baikal 平台没有这一步）。 */
static void gfx_fill_quad_direct(gfx_point_t *points)
{
    int32_t i;
    int32_t y;
    int32_t ymin = gfx_hght;
    int32_t ymax = 0;
    int32_t idx;
    int32_t y0;
    int32_t y1;

    for (i = 0; i < 4; i++) {
        if (points[i].y < ymin) {
            ymin = points[i].y;
        }
        if (points[i].y > ymax) {
            ymax = points[i].y;
        }
    }
    if (ymin < 0) {
        ymin = 0;
    }
    if (ymax >= gfx_hght) {
        ymax = gfx_hght - 1;
    }
    if (ymin > ymax) {
        return;
    }

    for (y = ymin; y <= ymax; y++) {
        m_fp_cnt = 0;

        for (i = 0; i < 4; i++) {
            int32_t ylo;
            int32_t yhi;

            idx = (i + 1) & 3;

            y0 = points[i].y;
            y1 = points[idx].y;
            ylo = (y0 < y1) ? y0 : y1;
            yhi = (y0 > y1) ? y0 : y1;
            if (ylo > y || yhi < y) {
                continue;
            }

            if (y0 == y) {
                if (y1 == y) {
                    draw_hline(points[i].x, points[i].y, points[idx].x, points[idx].y);
                } else {
                    int32_t y_prev = get_prev_diff_y(points, 4, i, y);
                    if (y_prev != y) {
                        add_point(points[i].x, y, y_prev - y, y1 - y);
                    }
                }
            } else if (y1 != y) {
                if (((y1 >= y) && (y0 <= y)) || ((y0 >= y) && (y1 <= y))) {
                    int32_t intersect;
                    if (gfx_utl_calc_inter_y(y, &intersect, &points[i], &points[idx])) {
#if GFX_FILL_VSUPP
                        addx(intersect, (points[i].x == points[idx].x) ? 1 : 0);
#else
                        addx(intersect, 0);
#endif
                    }
                }
            }
        }
        flushx(y);
    }
}
#endif /* GFX_QUAD_DIRECT */


static void gfx_draw_line_impl(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color, uint16_t width)
{
#if MAP_ROAD_STATS_LOG
    /* 诊断统计：段数 + 面积估算（长 x 宽）。 */
    {
        int32_t adx = abs(x1 - x0);
        int32_t ady = abs(y1 - y0);
        int32_t len = (adx > ady) ? adx : ady;

        g_road_seg_count++;
        g_road_area_est += (unsigned int)((len + (int32_t)width) * (int32_t)width);
    }
#endif
#if MAP_ROAD_DIAG_SKIP_DRAW
    return;
#endif
    int32_t dx;
    int32_t dy;
    int32_t cx0 = x0;   /* 裁剪后的端点，只给 draw_hline 的边缘渐变用 */
    int32_t cy0 = y0;
    int32_t cx1 = x1;
    int32_t cy1 = y1;
    gfx_point_t points[4];
    gfx_point_t start_pos;
    gfx_point_t start_neg;
    gfx_point_t end_pos;
    gfx_point_t end_neg;
#if MAP_ROAD_STATS_LOG
    uint32_t rt0 = sys_timer_get_ms();
#endif

    if (width == 1) {
        gfx_point_t thin[2] = {{x0, y0}, {x1, y1}};

        /* 细线不走栅格化，旋转要在这里自己做（与原来一致）。 */
        gfx_map_frame_transform_points(thin, 2);
        __draw_line(thin[0].x, thin[0].y, thin[1].x, thin[1].y, color);
        gfx_line_join_reset();
        return;
    }

    /* __calc_points 会裁端点；join 需未裁剪共享端点，故只在副本判可见，几何用原坐标。
     * 车头朝上时输入属于更大的北向源矩形，不能按最终屏幕裁剪。 */
    if (!g_map_frame_transform_enable) {
        if (__calc_points(&cx0, &cy0, &cx1, &cy1) == false) { // 是否在屏幕范围内
            gfx_line_join_reset();
            return;
        }
    }

    dx = x1 - x0;
    dy = y1 - y0;

    if (dx == 0 && dy == 0) {
        /* 零长段：画一个 width x width 的方点，保持折线连续。 */
        int32_t half_w = width / 2;
        gfx_point_t dot[4];

        dot[0].x = x0 - half_w;
        dot[0].y = y0 - half_w;
        dot[1].x = x0 + half_w;
        dot[1].y = y0 - half_w;
        dot[2].x = x0 + half_w;
        dot[2].y = y0 + half_w;
        dot[3].x = x0 - half_w;
        dot[3].y = y0 + half_w;
        gfx_color_set(color);
        gfx_fill_polygon(dot, 4, false);
        return;
    }

    gfx_line_cross_section(x0, y0, dx, dy, width, &start_pos, &start_neg);
    gfx_line_cross_section(x1, y1, dx, dy, width, &end_pos, &end_neg);

    points[0] = start_pos;
    points[1] = start_neg;
    points[2] = end_neg;
    points[3] = end_pos;

    /* draw_hline 边缘渐变仍读 slope/linestart_x/lineend_x，不能省；
     * 未旋转用裁剪后端点，旋转时源坐标即整帧几何、不先裁。 */
    if (g_map_frame_transform_enable) {
        calculate_slope(x0, y0, x1, y1, &slope);
        linestart_x = x0;
        lineend_x = x1;
    } else {
        calculate_slope(cx0, cy0, cx1, cy1, &slope);
        linestart_x = cx0;
        lineend_x = cx1;
    }
    if (linestart_x < 0) {
        linestart_x = 0;
    }
    if (lineend_x < 0) {
        lineend_x = 0;
    }

    gfx_color_set(color);
#if MAP_ROAD_DIAG_SKIP_FILL
    return;
#endif
    /* 先把顶点旋到画布坐标（原来在 gfx_fill_polygon 里做），再按四边形
     * 增量填充；后面的 AA / 补角都用这份变换后的 points[]。 */
    gfx_map_frame_transform_points(points, 4);

#if MAP_GPU_ROADS_ENABLE && !MAP_PRELOAD_FRAME_DOUBLE
    /* 道路 GPU 化：只记中心线（两端截面的中点），这一段交给 present 用
     * lv_draw_line() 在画布图层上画，走 JLGPU。不再做 CPU 填充/AA/补角，
     * join 状态清零，避免后面退回 CPU 的段接着错链。
     * 表满之后落回下面的 CPU 路径（g_map_gpu_road_overflow 只用于日志）。 */
    if (g_map_gpu_road_num < MAP_GPU_ROAD_CMD_MAX) {
        map_gpu_road_cmd_t *cmd = &g_map_gpu_roads[g_map_gpu_road_num];

        cmd->x0 = (int16_t)((points[0].x + points[1].x) / 2);
        cmd->y0 = (int16_t)((points[0].y + points[1].y) / 2);
        cmd->x1 = (int16_t)((points[2].x + points[3].x) / 2);
        cmd->y1 = (int16_t)((points[2].y + points[3].y) / 2);
        cmd->width = width;
        cmd->color = (uint16_t)color;
        g_map_gpu_road_num++;
        gfx_line_join_reset();
        return;
    }
    g_map_gpu_road_overflow = 1;
#endif

#if GFX_QUAD_DIRECT
    gfx_fill_quad_direct(points);
#else
    gfx_fill_polygon(points, 4, false);
#endif
#if MAP_ROAD_STATS_LOG
    g_road_fill_ms += (unsigned int)(sys_timer_get_ms() - rt0);
    rt0 = sys_timer_get_ms();
#endif

#if GFX_LINE_JOIN_ENABLE
    {
        bool continued = false;
        bool chain_closed = false;
        gfx_point_t wedge[3];

        /* 上一段的末端和这一段的起点重合、同色同宽，才算同一条折线。 */
        if (g_line_join.valid &&
            g_line_join.end_x == x0 && g_line_join.end_y == y0 &&
            g_line_join.width == width && g_line_join.color == color) {
            int64_t turn = (int64_t)g_line_join.dir_x * dy -
                           (int64_t)g_line_join.dir_y * dx;

            /* turn > 0：拐角外侧在 + 法向一侧；turn < 0 在另一侧。
             * turn == 0 两段共线，端面重合，不需要补。 */
            if (turn > 0) {
                wedge[0] = g_line_join.end_positive;
                wedge[1] = start_pos;
                wedge[2].x = x0;
                wedge[2].y = y0;
                gfx_fill_polygon(wedge, 3, false);
                gfx_line_aa_edge(wedge[0].x, wedge[0].y, wedge[2].x, wedge[2].y, color, width);
                gfx_line_aa_edge(wedge[2].x, wedge[2].y, wedge[1].x, wedge[1].y, color, width);
            } else if (turn < 0) {
                wedge[0] = g_line_join.end_negative;
                wedge[1] = start_neg;
                wedge[2].x = x0;
                wedge[2].y = y0;
                gfx_fill_polygon(wedge, 3, false);
                gfx_line_aa_edge(wedge[0].x, wedge[0].y, wedge[2].x, wedge[2].y, color, width);
                gfx_line_aa_edge(wedge[2].x, wedge[2].y, wedge[1].x, wedge[1].y, color, width);
            }
            continued = true;
        }

        if (!continued) {
            /* 新折线：记住首段起始截面，闭合时回来补最后一个角。 */
            g_line_join.chain_valid = true;
            g_line_join.chain_segments = 1;
            g_line_join.chain_start.x = x0;
            g_line_join.chain_start.y = y0;
            g_line_join.chain_start_positive = start_pos;
            g_line_join.chain_start_negative = start_neg;
            g_line_join.chain_dir_x = dx;
            g_line_join.chain_dir_y = dy;
            g_line_join.chain_width = width;
            g_line_join.chain_color = color;
        } else {
            g_line_join.chain_segments++;

            /* 闭合折线（八边形/环路）最后一段回到起点：没有"下一段"可以做
             * 前向 join，用最后一段的末端截面和首段的起始截面补最后一个角。 */
            if (g_line_join.chain_valid &&
                g_line_join.chain_width == width &&
                g_line_join.chain_color == color &&
                g_line_join.chain_segments >= 3 &&
                g_line_join.chain_start.x == x1 &&
                g_line_join.chain_start.y == y1) {
                int64_t turn = (int64_t)dx * g_line_join.chain_dir_y -
                               (int64_t)dy * g_line_join.chain_dir_x;

                if (turn > 0) {
                    wedge[0] = end_pos;
                    wedge[1] = g_line_join.chain_start_positive;
                    wedge[2] = g_line_join.chain_start;
                    gfx_fill_polygon(wedge, 3, false);
                    gfx_line_aa_edge(wedge[0].x, wedge[0].y, wedge[2].x, wedge[2].y, color, width);
                    gfx_line_aa_edge(wedge[2].x, wedge[2].y, wedge[1].x, wedge[1].y, color, width);
                } else if (turn < 0) {
                    wedge[0] = end_neg;
                    wedge[1] = g_line_join.chain_start_negative;
                    wedge[2] = g_line_join.chain_start;
                    gfx_fill_polygon(wedge, 3, false);
                    gfx_line_aa_edge(wedge[0].x, wedge[0].y, wedge[2].x, wedge[2].y, color, width);
                    gfx_line_aa_edge(wedge[2].x, wedge[2].y, wedge[1].x, wedge[1].y, color, width);
                }
                chain_closed = true;
            }
        }

        if (chain_closed) {
            g_line_join.valid = false;
            g_line_join.chain_valid = false;
        } else {
            g_line_join.valid = true;
            g_line_join.end_x = x1;
            g_line_join.end_y = y1;
            g_line_join.width = width;
            g_line_join.color = color;
            g_line_join.dir_x = dx;
            g_line_join.dir_y = dy;
            g_line_join.end_positive = end_pos;
            g_line_join.end_negative = end_neg;
        }
    }
#endif

#if MAP_ROAD_STATS_LOG
    g_road_join_ms += (unsigned int)(sys_timer_get_ms() - rt0);
    rt0 = sys_timer_get_ms();
#endif

    /* 两条长边做 AA；补角楔形的外边缘在上面已经单独处理。
     * points[] 已被 gfx_fill_polygon 原地旋转成屏幕坐标，这里是最终坐标。 */
    gfx_line_aa_edge(points[0].x, points[0].y, points[3].x, points[3].y, color, width);
    gfx_line_aa_edge(points[1].x, points[1].y, points[2].x, points[2].y, color, width);
#if MAP_ROAD_STATS_LOG
    g_road_aa_ms += (unsigned int)(sys_timer_get_ms() - rt0);
#endif
}


/* 以 1ms 采样累加画线本体耗时：单次调用多在 0~1ms 之间，采样值求和
 * 在统计上无偏（相位均匀），一帧几千次调用足以把均值和引擎查询分开。
 * 只做诊断，不加锁（单渲染线程）。 */
unsigned int g_gfx_draw_ms;

void gfx_draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color, uint16_t width)
{
#if MAP_ROAD_STATS_LOG
    uint32_t t0 = sys_timer_get_ms();

    gfx_draw_line_impl(x0, y0, x1, y1, color, width);
    g_gfx_draw_ms += (unsigned int)(sys_timer_get_ms() - t0);
#else
    gfx_draw_line_impl(x0, y0, x1, y1, color, width);
#endif
}

/*****************************************************************
 *
 *  Function: is_inside_circle
 *
 *  Description: 判断输入坐标是否在中心小正方形或圆形中。
 *
 *  Parameters:
 *      - x: 输入点的x坐标。
 *      - y: 输入点的y坐标。
 *
 *  Return:
 *      - int: 0 不在；1 在半径为233的圆中；2 在边长为100的正方形中。
 *
 *****************************************************************/
int is_inside_circle(int x, int y)
{
    int center_x = gfx_wdth / 2;
    int center_y = gfx_hght / 2;
    int radius = gfx_wdth / 2;
    int half_side = 100;

    if (x >= center_x - half_side && x <= center_x + half_side &&
        y >= center_y - half_side && y <= center_y + half_side) {
        return 2;
    }
    // 计算点到圆心的距离的平方
    int distance_squared = pow(x - center_x, 2) + pow(y - center_y, 2);
    // 判断点是否在圆内（包括边界）
    if (distance_squared <= pow(radius, 2)) {
        return 1;
    } else {
        return 0;
    }
}


/**
 * @brief  按「道路→建筑物→POI」循环顺序筛选无重叠要素，凑够 10 个即停止
 * @note   1. 循环顺序：道路 → 建筑物 → POI，依次筛选合法（无重叠）要素
 * @note   2. 累计凑够 10 个合法要素后，立即终止处理
 * @note   3. 标记数组提前分配，长度与对应原始数组一致
 * @param  buildings: 建筑物数组（arr1，对应类型 1）
 * @param  building_size: 建筑物数组有效长度
 * @param  building_keep: 建筑物数组保留标记（输出）
 * @param  pois: POI 数组（arr2，对应类型 2）
 * @param  poi_size: POI 数组有效长度
 * @param  poi_keep: POI 数组保留标记（输出）
 * @param  roads: 道路数组（对应类型 0）
 * @param  road_size: 道路数组有效长度
 * @param  road_keep: 道路数组保留标记（输出）
 * @retval 实际筛选到的合法要素数量（0~10）
 */
// 先确保辅助定义已存在（延续之前的代码）
#define KEEP  1
#define FILTER 0
#define TARGET_COUNT 20

#if 0

typedef struct gfx_point_t {
    int32_t x;
    int32_t y;
} gfx_point_t;

typedef struct gps_map_name_t {
    char building_name[52];
    gfx_point_t     building_coord;
    gfx_point_t     building_area[4];
    gfx_point_t     building_text_region[2];
    uint8_t         name_num;
} gps_map_name_t;

typedef struct gps_map_road_name_new_t {
    char            road_name[52];
    gfx_point_t     road_coord;
    gfx_point_t     roads_text_region[2];
    uint8_t         name_num;
} gps_map_road_name_new_t;

#endif

typedef struct kept_element_t {
    int type;
    gfx_point_t text_region[2];
} kept_element_t;

int is_text_region_overlap(gfx_point_t region_a[2], gfx_point_t region_b[2])
{
    int32_t a_min_x = region_a[0].x;
    int32_t a_min_y = region_a[0].y;
    int32_t a_max_x = region_a[1].x;
    int32_t a_max_y = region_a[1].y;

    int32_t b_min_x = region_b[0].x;
    int32_t b_min_y = region_b[0].y;
    int32_t b_max_x = region_b[1].x;
    int32_t b_max_y = region_b[1].y;

    return !(a_max_x < b_min_x || a_min_x > b_max_x ||
             a_max_y < b_min_y || a_min_y > b_max_y);
}

static int is_element_no_overlap_with_kept(kept_element_t kept_list[], int kept_count, gfx_point_t new_region[2])
{
    for (int i = 0; i < kept_count; i++) {
        if (is_text_region_overlap(kept_list[i].text_region, new_region)) {
            return 0;
        }
    }
    return 1;
}



// 判断新坐标是否满足条件的函数
/* 两个名字框是否重叠。框都是"中心锚定的等大框"，所以"中心距 <= 一个框的宽/高"
 * 就等价于"框相交"。阈值来自 gfx_pub.h 的 NAME_FILTER_*（6 字 x 2 行 = 96x38），
 * 与绘制侧的折行/截断共用同一组宏；`<=` 表示边缘相接也算重叠，宁可少显示一个，
 * 也不让两个字贴在一起。 */
int check_new_coordinate(gps_map_name_t arr[], int arr_size, gfx_point_t new_coord)
{
    for (int i = 0; i < arr_size; i++) {
        // 计算新坐标与当前数组元素中坐标的 x 轴差值
        int32_t x_diff = abs(arr[i].building_coord.x - new_coord.x);
        // 计算新坐标与当前数组元素中坐标的 y 轴差值
        int32_t y_diff = abs(arr[i].building_coord.y - new_coord.y);
        if (x_diff <= NAME_FILTER_BOX_W && y_diff <= NAME_FILTER_BOX_H) {
            return 0; // 不满足条件，返回 0
        }
    }
    return 1; // 满足条件，返回 1
}

#if 0
// 修改后的函数：先道路，后建筑物和POI交替选取
int cycle_filter_to_10_elements(gps_map_name_t buildings[], int building_size, int building_keep[],
                                gps_map_name_t pois[], int poi_size, int poi_keep[],
                                gps_map_road_name_new_t roads[], int road_size, int road_keep[])
{
    // 1. 入参合法性检查
    if (building_keep == NULL || poi_keep == NULL || road_keep == NULL ||
        building_size < 0 || poi_size < 0 || road_size < 0) {
        printf("[Error] Invalid input parameters: NULL keep array or negative size.\n");
        return 0;
    }

    // 2. 初始化所有标记为 FILTER
    for (int i = 0; i < building_size; i++) {
        building_keep[i] = FILTER;
    }
    for (int i = 0; i < poi_size; i++) {
        poi_keep[i] = FILTER;
    }
    for (int i = 0; i < road_size; i++) {
        road_keep[i] = FILTER;
    }

    // 3. 初始化变量
    kept_element_t kept_list[TARGET_COUNT] = {0};
    int kept_count = 0;

    // 统计各个类型保留的数量
    int road_kept_count = 0;
    int building_kept_count = 0;
    int poi_kept_count = 0;

    printf("[Info] Cycle filter started. Target valid elements: %d\n", TARGET_COUNT);
    printf("[Info] Initial data size - Buildings: %d, POIs: %d, Roads: %d\n",
           building_size, poi_size, road_size);

    // ========== 阶段1：先筛选所有不重叠的道路 ==========
    printf("[Info] Phase 1: filtering roads.\n");
    for (int i = 0; i < road_size && kept_count < TARGET_COUNT; i++) {
        // 提取当前道路的文字区域
        gfx_point_t cur_region[2];
        cur_region[0] = roads[i].roads_text_region[0];
        cur_region[1] = roads[i].roads_text_region[1];

        // 判断是否与已保留要素无重叠
        if (is_element_no_overlap_with_kept(kept_list, kept_count, cur_region)) {
            // 标记道路为保留
            road_keep[i] = KEEP;
            kept_list[kept_count].type = 0; // 0=道路
            kept_list[kept_count].text_region[0] = cur_region[0];
            kept_list[kept_count].text_region[1] = cur_region[1];
            kept_count++;
            road_kept_count++;

            printf("[Success] Road kept (index: %d, name: %s, kept roads: %d, total kept: %d/%d)\n",
                   i, roads[i].road_name, road_kept_count, kept_count, TARGET_COUNT);
        } else {
            printf("[Debug] Road (index: %d) overlaps, filtered.\n", i);
        }
    }

    printf("[Info] Phase 1 completed: %d roads kept, %d total kept.\n", road_kept_count, kept_count);

    // ========== 阶段2：建筑物和POI交替选取 ==========
    if (kept_count < TARGET_COUNT) {
        printf("[Info] Starting Phase 2: alternately adding buildings and POIs.\n");

        int building_idx = 0;
        int poi_idx = 0;
        bool select_building_next = true; // true=下次选建筑物, false=下次选POI

        while (kept_count < TARGET_COUNT &&
               (building_idx < building_size || poi_idx < poi_size)) {

            bool found_element = false; // 标记本轮是否找到了有效要素

            if (select_building_next && building_idx < building_size) {
                // 尝试选取建筑物
                for (; building_idx < building_size; building_idx++) {
                    gfx_point_t cur_region[2];
                    cur_region[0] = buildings[building_idx].building_text_region[0];
                    cur_region[1] = buildings[building_idx].building_text_region[1];

                    if (is_element_no_overlap_with_kept(kept_list, kept_count, cur_region)) {
                        // 找到不重叠的建筑物
                        building_keep[building_idx] = KEEP;
                        kept_list[kept_count].type = 1; // 1=建筑物
                        kept_list[kept_count].text_region[0] = cur_region[0];
                        kept_list[kept_count].text_region[1] = cur_region[1];
                        kept_count++;
                        building_kept_count++;

                        printf("[Success] Building kept (index: %d, name: %s, kept buildings: %d, total kept: %d/%d)\n",
                               building_idx, buildings[building_idx].building_name,
                               building_kept_count, kept_count, TARGET_COUNT);

                        building_idx++; // 移动到下一个建筑物
                        found_element = true;
                        break; // 找到一个就跳出
                    } else {
                        printf("[Debug] Building (index: %d) overlaps, filtered.\n", building_idx);
                    }
                }

                // 如果找到了建筑物，下一轮选POI
                if (found_element) {
                    select_building_next = false;
                } else {
                    // 建筑物遍历完了，切换到POI
                    printf("[Debug] No more valid buildings, switching to POIs.\n");
                    select_building_next = false;
                }
            } else if (!select_building_next && poi_idx < poi_size) {
                // 尝试选取POI
                for (; poi_idx < poi_size; poi_idx++) {
                    gfx_point_t cur_region[2];
                    cur_region[0] = pois[poi_idx].building_text_region[0];
                    cur_region[1] = pois[poi_idx].building_text_region[1];

                    if (is_element_no_overlap_with_kept(kept_list, kept_count, cur_region)) {
                        // 找到不重叠的POI
                        poi_keep[poi_idx] = KEEP;
                        kept_list[kept_count].type = 2; // 2=POI
                        kept_list[kept_count].text_region[0] = cur_region[0];
                        kept_list[kept_count].text_region[1] = cur_region[1];
                        kept_count++;
                        poi_kept_count++;

                        printf("[Success] POI kept (index: %d, name: %s, kept POIs: %d, total kept: %d/%d)\n",
                               poi_idx, pois[poi_idx].building_name,
                               poi_kept_count, kept_count, TARGET_COUNT);

                        poi_idx++; // 移动到下一个POI
                        found_element = true;
                        break; // 找到一个就跳出
                    } else {
                        printf("[Debug] POI (index: %d) overlaps, filtered.\n", poi_idx);
                    }
                }

                // 如果找到了POI，下一轮选建筑物
                if (found_element) {
                    select_building_next = true;
                } else {
                    // POI遍历完了，切换到建筑物
                    printf("[Debug] No more valid POIs, switching to buildings.\n");
                    select_building_next = true;
                }
            }

            // 如果当前类型没有可选的了，检查是否需要切换到另一个类型
            if (!found_element) {
                if (select_building_next && building_idx >= building_size) {
                    select_building_next = false;
                    printf("[Debug] All buildings processed, switching to POIs.\n");
                } else if (!select_building_next && poi_idx >= poi_size) {
                    select_building_next = true;
                    printf("[Debug] All POIs processed, switching to buildings.\n");
                }

                // 如果两个类型都遍历完了，退出循环
                if ((select_building_next && building_idx >= building_size) ||
                    (!select_building_next && poi_idx >= poi_size)) {
                    // 检查另一个类型是否还有剩余
                    if (select_building_next && poi_idx < poi_size) {
                        select_building_next = false; // 切换到POI
                    } else if (!select_building_next && building_idx < building_size) {
                        select_building_next = true; // 切换到建筑物
                    } else {
                        // 两个都遍历完了
                        printf("[Info] All buildings and POIs have been processed.\n");
                        break;
                    }
                }
            }
        }

        printf("[Info] Phase 2 completed: %d buildings kept, %d POIs kept, total kept: %d/%d\n",
               building_kept_count, poi_kept_count, kept_count, TARGET_COUNT);
    }

    // 6. 打印最终筛选结果
    printf("[Info] Cycle filter finished. Total kept: %d (Roads: %d, Buildings: %d, POIs: %d)\n",
           kept_count, road_kept_count, building_kept_count, poi_kept_count);

    return kept_count;
}
#endif

// 示例：显示筛选后的合法要素（只显示标记为 KEEP 的）
void display_kept_elements(gps_map_name_t buildings[], int building_size, int building_keep[],
                           gps_map_name_t pois[], int poi_size, int poi_keep[],
                           gps_map_road_name_new_t roads[], int road_size, int road_keep[])
{
    // 纯英文标题
    printf("===== Filter Result: Valid Element List =====\n\n");

    // 显示道路（纯英文标签 [Road]）
    for (int i = 0; i < road_size; i++) {
        if (road_keep[i] == KEEP) {
            printf("[Road] %s, Text Region (%d,%d) - (%d,%d)\n",
                   roads[i].road_name,
                   roads[i].roads_text_region[0].x, roads[i].roads_text_region[0].y,
                   roads[i].roads_text_region[1].x, roads[i].roads_text_region[1].y);
        }
    }

    // 显示建筑物（纯英文标签 [Building]）
    for (int i = 0; i < building_size; i++) {
        if (building_keep[i] == KEEP) {
            printf("[Building] %s, Text Region (%d,%d) - (%d,%d)\n",
                   buildings[i].building_name,
                   buildings[i].building_text_region[0].x, buildings[i].building_text_region[0].y,
                   buildings[i].building_text_region[1].x, buildings[i].building_text_region[1].y);
        }
    }

    // 显示 POI（纯英文标签 [POI]，保持缩写即可，行业内通用）
    for (int i = 0; i < poi_size; i++) {
        if (poi_keep[i] == KEEP) {
            printf("[POI] %s, Text Region (%d,%d) - (%d,%d)\n",
                   pois[i].building_name,
                   pois[i].building_text_region[0].x, pois[i].building_text_region[0].y,
                   pois[i].building_text_region[1].x, pois[i].building_text_region[1].y);
        }
    }
}

/*****************************************************************
 *
 *  Function: gfx_fill_polygon_name
 *
 *  Description: 绘制多边形并获取建筑物名字。
 *
 *  Parameters:
 *      - points: 多边形的点数组。
 *      - num: 多边形点的数量。
 *      - border: 是否绘制边框。
 *      - pmodule: 地图模块指针。
 *      - id: 标识。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_fill_polygon_name(gfx_point_t* points, uint16_t num, bool border, mlp_map_module_t* pmodule, uint32_t id)
{
    int32_t i;
    int32_t y;
    int32_t ymin;
    int32_t ymax;
    int32_t idx;    // 下一节点标志位
    int32_t y0;
    int32_t y1;

    gfx_map_frame_transform_points(points, num);

    ymin = gfx_hght;
    ymax = 0;

    // 高度限制
    int high_diff = 0;

    // 1. 计算出y坐标的范围
    for (i = 0; i < num; i++) {
        if (points[i].y < ymin) {
            ymin = points[i].y;
        }
        if (points[i].y > ymax) {
            ymax = points[i].y;
        }
    }

    int count = get_draw_buffer_index();

    if (id != 1) {
        //-----------------------------------------地名处理部分-start----------------------------------------------------
        int32_t xmin = gfx_hght;
        int32_t xmax = 0;

        // 只有y轴坐标在屏幕中，且需要有一定的差值，才有必要显示
        // 获取到中心点的坐标，再读取对应的建筑物name
        high_diff = ymax - ymin;
        //printf("high_diff = %d ,ymax = %d ,ymin = %d ，num = %d \n",high_diff,ymax,ymin,num);
        if (ymin > 0 && ymax < gfx_hght && (high_diff > 20)) {
            gfx_point_t center = find_center(points, num);
            //printf("center(%d, %d),high_diff=%d \n", center.x, center.y,high_diff);
            // 只有等到中心坐标x,y都在屏幕中，才需要显示
            if (center.x >= 0 && center.x <= gfx_hght && center.y >= 0 && center.y <= gfx_hght) {
                // 才会显示建筑物名??
                if (pmodule->db_hndl == NULL) {
                    //printf("TTTTTTT \n");
                } else {
                    char *get_char = db_get_item(pmodule->db_hndl, id - 1, 3); // 读取name这一列
                    // printf("OOO_the_id-1 = %d \n",id-1);
                    // printf("OOO_the_get_char = %s \n",get_char);
                    int name_len = strlen(get_char);
                    // 如果读取到非空字符串，则保存其point与name
                    if (name_len > 0) {
                        //printf("JJJ_the_building_name_count = %d \n",building_name_count);

                        // 计算出x坐标的范围,如果x最小|最大值超过了屏幕，则会造成屏幕异常
                        for (i = 0; i < num; i++) {
                            if (points[i].x < xmin) {
                                xmin = points[i].x;
                            }
                            if (points[i].x > xmax) {
                                xmax = points[i].x;
                            }
                        }
                        //printf("JJJ_xmin = %d ,xmax = %d \n",xmin,xmax);
                        //if(xmin >= 0 && xmax <= gfx_hght)
                        {
                            int copy_len = 0;
                            if (name_len < 49) {
                                copy_len = name_len;
                            } else {
                                copy_len = 49;
                            }
                            if (1 == check_new_coordinate(map_building_new[count], MAP_BUILDING_COUNT_NEW, center) && is_inside_circle(center.x, center.y)) {
                                strncpy(map_building_new[count][building_name_count].building_name, get_char, copy_len);
                                // printf("map_building_new[%d][%d].building_name = %s \n",count,building_name_count,map_building_new[count][building_name_count].building_name);
                                map_building_new[count][building_name_count].building_coord = center;

                                // 建筑物名称相关数据整理
                                map_building_new[count][building_name_count].name_num = name_len / 3;
                                int building_name_len = map_building_new[count][building_name_count].name_num * STR_FONT_SIZE;
                                int text_min_x = center.x - (building_name_len / 2);
                                int text_min_y = center.y - STR_FONT_SIZE;
                                int text_max_x = center.x + (building_name_len / 2);
                                int text_max_y = center.y + STR_FONT_SIZE;
                                map_building_new[count][building_name_count].building_text_region[0].x = text_min_x;
                                map_building_new[count][building_name_count].building_text_region[0].y = text_min_y;
                                map_building_new[count][building_name_count].building_text_region[1].x = text_max_x;
                                map_building_new[count][building_name_count].building_text_region[1].y = text_max_y;


                                building_name_count++;
                                if (building_name_count == MAP_BUILDING_COUNT_NEW) {
                                    building_name_count = MAP_BUILDING_COUNT_NEW - 1;
                                }

                            }
                        }
                    }
                    map_free(get_char);
                    get_char = NULL;
                }
            }
        }
    }
    //-----------------------------------------地名处理部分-end-----------------------------------------------------

    // 2. 判断是否超出屏幕范围
    if (ymin < 0) {
        ymin = 0;
    }
    if (ymax >= gfx_hght) {
        ymax = gfx_hght - 1;
    }

    // 3.
    for (y = ymin; y <= ymax; y++) {
        m_fp_cnt = 0;
        for (i = 0; i < num; i++) {
            idx = (i + 1) % num;
            y0 = points[i].y;
            y1 = points[idx].y;
            if (y0 == y) {
                if (y1 == y) {
                    draw_hline(points[i].x, points[i].y, points[idx].x, points[idx].y);
                } else {
                    int32_t y_prev = get_prev_diff_y(points, num, i, y);
                    if (y_prev != y) {
                        // todo
                        add_point(points[i].x, y, y_prev - y, y1 - y);
                    }
                }
            } else if (y1 != y) {
                if (((y1 >= y) && (y0 <= y)) || ((y0 >= y) && (y1 <= y))) {
                    int32_t intersect;
                    if (gfx_utl_calc_inter_y(y, &intersect, &points[i], &points[idx])) {
                        addx(intersect, (points[i].x == points[idx].x) ? 1 : 0);
                    }
                }
            }
        }
        flushx(y);
    }
    if (0) { //border)
        for (i = 0; i < num - 1; i++) {
            __draw_line(points[i].x, points[i].y, points[i + 1].x, points[i + 1].y, m_border_color);
        }
    }
}

/*****************************************************************
 *
 *  Function: get_contour_from_draw
 *
 *  Description: 获取等高线相关信息。
 *
 *  Parameters:
 *      - points: 点数组。
 *      - num: 点的数量。
 *      - pmodule: 地图模块指针。
 *
 *  Return: None
 *
 *****************************************************************/
void get_contour_from_draw(gfx_point_t* points, uint16_t num, mlp_map_module_t* pmodule)
{
    if (pmodule->db_hndl == NULL) { // 如果不是对应句柄，无需进行下列操作
        return;
    } else {
        int32_t xmin = gfx_hght;
        int32_t xmax = 0;
        // 计算出x坐标的范围,如果x最小|最大值超过了屏幕，则会造成屏幕异常
        for (int i = 0; i < num; i++) {
            if (points[i].x < xmin) {
                xmin = points[i].x;
            }
            if (points[i].x > xmax) {
                xmax = points[i].x;
            }
        }
        int32_t ymin = gfx_hght;
        int32_t ymax = 0;
        // 计算出y坐标的范围,如果y最小|最大值超过了屏幕，则会造成屏幕异常
        for (int i = 0; i < num; i++) {
            if (points[i].y < ymin) {
                ymin = points[i].y;
            }
            if (points[i].y > ymax) {
                ymax = points[i].y;
            }
        }
        // 只有有一定的差值，才有必要显示
        if (ymax - ymin > 20 || xmax - xmin > 20) {
            // 获取点的中心坐标
            gfx_point_t center = find_center(points, num);
            //printf("11the_map_center(%d, %d)\n", center.x, center.y);
            // 只有等到中心坐标x,y都在屏幕中，才需要显示
            if ((center.x >= 0 && center.x <= gfx_hght) || (center.y >= 0 && center.y <= gfx_hght)) {
                // contour_size_count为0，代表正在绘制另一个buffer了
                if (contour_size_count == 0) {
                    //printf("contour_size_count=0 \n");
                    cur_contour_record = 0;
                    cur_contour_pos = 0;
                }
                last_contour_record = cur_contour_record; // 记录前一次的等高线高度
                cur_contour_record = get_cur_contour();  // 获取当前等高线高度
                //printf("GGGGG_the_last_contour_record = %d ,cur_contour_record = %d \n", last_contour_record, cur_contour_record);

                /************************************ 位置获取处理 ******************************************************/
                if (last_contour_record == cur_contour_record) { // 如果两个等高线高度相等，则无需进行记录新的等高线，只需更新位置
                    if (cur_contour_pos) {
                        return;
                    }
                    //printf("22the_map_center(%d, %d)\n", center.x, center.y);
                    if (contour_size_count != 0) {
                        // 如果在中间的小正方形中，则不用再次获取位置
                        if (is_inside_circle(center.x, center.y) == 2) {
                            cur_contour_pos = 1;
                            //gps_map_info.map_ratio[count].map_contour[contour_size_count - 1].contour_coord = center;
                        }
                        // 如果在中心圆中，则需要记录当前位置
                        else if (is_inside_circle(center.x, center.y) == 1) {
                            //gps_map_info.map_ratio[count].map_contour[contour_size_count - 1].contour_coord = center;
                        }
                    }
                    return;
                }
                int count = get_draw_buffer_index();

                char contour[20] = { 0 };
                sprintf(contour, "%d", cur_contour_record);
                int copy_len = strlen(contour);
                //printf("222_contour = %s \n", contour);
                strncpy(map_contour[count][contour_size_count].contour_size, contour, copy_len);
                map_contour[count][contour_size_count].contour_coord = center;
                //printf("2222_count[%d]map_contour[%d] = %s \n", count, contour_size_count, gps_map_info.map_ratio[count].map_contour[contour_size_count].contour_size);
                //printf("2222_count[%d]map_contour[%d]_x=%d,y=%d \n", count, contour_size_count, gps_map_info.map_ratio[count].map_contour[contour_size_count].contour_coord.x, gps_map_info.map_ratio[count].map_contour[contour_size_count].contour_coord.y);
                contour_size_count++;
                if (contour_size_count == 10) {
                    contour_size_count = 9;
                }
            }
        }
    }
}

/*****************************************************************
 *
 *  Function: gfx_polygon_name_add
 *
 *  Description: .mhp 数据专用：面要素填充后把名字放进建筑物名池。
 *               库内是弱空实现，这里给强符号顶掉，新格式的地块名才会显示。
 *
 *  Parameters:
 *      - points: 多边形顶点（**已经过坐标变换**，见下方警告）。
 *      - num: 顶点数。
 *      - pname: 名字（UTF-8，非零结尾，只能按 name_len 读）。
 *      - name_len: 名字字节数。
 *
 *  Return: None
 *
 *  ⚠ 本函数由库在 gfx_fill_polygon_landuse() **之后**调用；弱默认实现会
 *    转调 gfx_fill_polygon()，而它已经把 points 就地变换过了。这里再变换
 *    一次会让旋转模式下的名字位置转两遍，所以**不要**调
 *    gfx_map_frame_transform_points()。
 *
 *****************************************************************/
void gfx_polygon_name_add(gfx_point_t* points, int num, const char* pname, int name_len)
{
    int32_t i;
    int32_t ymin = gfx_hght;
    int32_t ymax = 0;
    gfx_point_t center;
    int count;
    int copy_len;

    if (points == NULL || pname == NULL || num <= 0 || name_len <= 0) {
        return;
    }

    for (i = 0; i < num; i++) {
        if (points[i].y < ymin) {
            ymin = points[i].y;
        }
        if (points[i].y > ymax) {
            ymax = points[i].y;
        }
    }

    /* 口径与 gfx_fill_polygon_name 的老地名段一致：
       面完整落在屏幕内、且高度足够，才值得显示名字。 */
    if (!(ymin > 0 && ymax < gfx_hght && (ymax - ymin) > 20)) {
        return;
    }

    center = find_center(points, num);
    if (!(center.x >= 0 && center.x <= gfx_hght && center.y >= 0 && center.y <= gfx_hght)) {
        return;
    }

    count = get_draw_buffer_index();

    if (!(1 == check_new_coordinate(map_building_new[count], MAP_BUILDING_COUNT_NEW, center) &&
          is_inside_circle(center.x, center.y))) {
        return;
    }

    copy_len = (name_len < 49) ? name_len : 49;
    strncpy(map_building_new[count][building_name_count].building_name, pname, copy_len);
    map_building_new[count][building_name_count].building_name[copy_len] = '\0';
    map_building_new[count][building_name_count].building_coord = center;

    map_building_new[count][building_name_count].name_num = name_len / 3;
    {
        int building_name_len = map_building_new[count][building_name_count].name_num * STR_FONT_SIZE;
        map_building_new[count][building_name_count].building_text_region[0].x = center.x - (building_name_len / 2);
        map_building_new[count][building_name_count].building_text_region[0].y = center.y - STR_FONT_SIZE;
        map_building_new[count][building_name_count].building_text_region[1].x = center.x + (building_name_len / 2);
        map_building_new[count][building_name_count].building_text_region[1].y = center.y + STR_FONT_SIZE;
    }

    building_name_count++;
    if (building_name_count == MAP_BUILDING_COUNT_NEW) {
        building_name_count = MAP_BUILDING_COUNT_NEW - 1;
    }
}

/*****************************************************************
 *
 *  Function: gfx_draw_line_contour
 *
 *  Description: 绘制等高线并获取高度。
 *
 *  Parameters:
 *      - x0: 起始点x坐标。
 *      - y0: 起始点y坐标。
 *      - x1: 结束点x坐标。
 *      - y1: 结束点y坐标。
 *      - color: 线的颜色。
 *      - width: 线宽。
 *      - pmodule: 地图模块指针。
 *
 *  Return: None
 *
 *****************************************************************/
void gfx_draw_line_contour(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color, uint16_t width, mlp_map_module_t* pmodule)
{
    int half_w;

    if (width == 1) {
        gfx_point_t points[2] = {{x0, y0}, {x1, y1}};

        gfx_map_frame_transform_points(points, 2);
        x0 = points[0].x;
        y0 = points[0].y;
        x1 = points[1].x;
        y1 = points[1].y;
        __draw_line(x0, y0, x1, y1, color);
    } else {
        int16_t xp, xm;
        int16_t yp, ym;
        int16_t delta_x, delta_y;

        if (!g_map_frame_transform_enable &&
            __calc_points(&x0, &y0, &x1, &y1) == false) {
            return;
        }
        gfx_point_t points[4];
        half_w = width / 2;
        gfx_color_set(color);
        if (x1 == x0) {
            points[0].x = x0 - half_w;
            points[0].y = y0;
            points[1].x = x0 + half_w;
            points[1].y = y0;
            points[2].x = x1 + half_w;
            points[2].y = y1;
            points[3].x = x1 - half_w;
            points[3].y = y1;
        } else {
            double angle = atan2((x1 - x0), (y1 - y0));
            angle += M_PI / 2;
            double temp;
            temp = (width * sin(angle));
            delta_x = (temp < 0) ? (temp - 0.5) : (temp + 0.5);
            temp = (width * cos(angle));
            delta_y = (temp < 0) ? (temp - 0.5) : (temp + 0.5);

            if (delta_x > 0) {
                xp = (delta_x + 1) / 2;
                xm = delta_x / 2;
            } else {
                xp = delta_x / 2;
                xm = (delta_x - 1) / 2;
            }

            if (delta_y > 0) {
                yp = (delta_y + 1) / 2;
                ym = delta_y / 2;
            } else {
                yp = delta_y / 2;
                ym = (delta_y - 1) / 2;
            }
            points[0].x = x0 + xp;
            points[0].y = y0 + yp;
            points[1].x = x0 - xm;
            points[1].y = y0 - ym;
            points[2].x = x1 - xm;
            points[2].y = y1 - ym;
            points[3].x = x1 + xp;
            points[3].y = y1 + yp;
        }
        //printf("BBBB_hduqhwiudghiuh,countor=%d,m_scale=%d \n",get_cur_contour(),m_scale);
        get_contour_from_draw(points, 4, pmodule);

        /****************************************************
        *
        *                    Start
        *
        ****************************************************/

        //add_contour_data(&contours, &contour_num, get_cur_contour(), x1, y1);

        /****************************************************
        *
        *                      Over
        *
        ****************************************************/

        gfx_fill_polygon(points, 4, false);
        gfx_map_frame_antialias_polygon(points, 4, color, width);
    }
}


void  gfx_poi_name(gfx_point_t cur, char* pname, int name_len)
{
    int count = get_draw_buffer_index();
    int copy_len;

    /* 车头朝上：cur 是**正北坐标**，先旋到画布坐标再入库，与
     * gfx_fill_polygon_name() 同口径（那边是 gfx_map_frame_transform_points）。
     * 漏了这一句，POI 名字的落点就会比它标注的图元偏一个航向角 ——
     * 正北帧看不出来，一转弯就全错，正是"旋转前后名字对不上"的那个现象。 */
    gfx_map_frame_transform_point(&cur);

    if (name_len < 49) {
        copy_len = name_len;
    } else {
        copy_len = 49;
    }

    if ((1 == check_new_coordinate(map_poi_new[count], MAP_BUILDING_COUNT_NEW, cur)) && (is_inside_circle(cur.x, cur.y))) {
        strncpy(map_poi_new[count][poi_name_count].building_name, pname, copy_len);
        map_poi_new[count][poi_name_count].building_coord = cur;

        // POS兴趣点名称相关数据整理
        map_poi_new[count][poi_name_count].name_num = name_len / 3;
        int building_name_len = map_poi_new[count][poi_name_count].name_num * STR_FONT_SIZE;
        int text_min_x = cur.x - (building_name_len / 2);
        int text_min_y = cur.y - STR_FONT_SIZE;
        int text_max_x = cur.x + (building_name_len / 2);
        int text_max_y = cur.y + STR_FONT_SIZE;
        map_poi_new[count][poi_name_count].building_text_region[0].x = text_min_x;
        map_poi_new[count][poi_name_count].building_text_region[0].y = text_min_y;
        map_poi_new[count][poi_name_count].building_text_region[1].x = text_max_x;
        map_poi_new[count][poi_name_count].building_text_region[1].y = text_max_y;

        // printf("TEST0225:map_poi_new[%d][%d].building_name=%s \n",count,poi_name_count,map_poi_new[count][poi_name_count].building_name);
        // printf("TEST0225:map_poi_new[%d][%d].building_text_region[%d,%d]-[%d,%d] \n",count,poi_name_count,
        // map_poi_new[count][poi_name_count].building_text_region[0].x,
        // map_poi_new[count][poi_name_count].building_text_region[0].y,
        // map_poi_new[count][poi_name_count].building_text_region[1].x,
        // map_poi_new[count][poi_name_count].building_text_region[1].y);

        poi_name_count++;
        if (poi_name_count == MAP_BUILDING_COUNT_NEW) {
            poi_name_count = MAP_BUILDING_COUNT_NEW - 1;

            // 停止获取POI兴趣点
            set_poi_get_flag(false);
        }

    }

}

static int cur_id = 0;
static int last_id = 0;

static int cur_code = 0;
static int last_code = 0;

extern float GpsDistance5Bit(int32_t  LonA, int32_t  LatA, int32_t  LonB, int32_t  LatB);

int judge_roads_name_close_to_cur(utl_geo_coord_t cur_coord, gfx_point_t pos, int distance)
{
    utl_geo_coord_t road_coord;
    map_pos_get_coord(pos, &road_coord);
    // printf("cur_coord.lon=%f,lat=%f,road_coord.lon=%f,lat=%f \n",cur_coord.longitude,cur_coord.latitude,road_coord.longitude,road_coord.latitude);
    int distance_tmp = GpsDistance5Bit(cur_coord.longitude * 100000, cur_coord.latitude * 100000, road_coord.longitude * 100000, road_coord.latitude * 100000);
    // printf("distance_tmp = %d \n",distance_tmp);
    if (distance_tmp <= distance) {
        return distance_tmp;
    } else {
        return 0;
    }

}


#include "algo_trackjudge.h"
//总共有3个画布，每个画布会记录一个道路数组，参数是表示当前展示的画布是第几个
gps_map_road_name_t get_closest_road_name(int index)
{
    gps_map_road_name_t result = {0};
    int min_distance = R_EARTH;
    int min_index = -1;

    // 检查索引是否有效
    if (index < 0 || index >= 3) {
        printf("ERROR: Invalid map index %d\n", index);
        return result; // 返回空结构
    }

    // 查找最小距离的道路
    for (int i = 0; i < 5; i++) {
        if (map_roads[index][i].distance < min_distance) {
            min_distance = map_roads[index][i].distance;
            min_index = i;
        }
    }

    // 如果找到有效道路，复制信息
    if (min_index != -1) {
        strncpy(result.road_name, map_roads[index][min_index].road_name, sizeof(result.road_name) - 1);
        result.road_coord = map_roads[index][min_index].road_coord;
        result.distance = min_distance;
    }

    return result;
}




//当前点
extern utl_geo_coord_t m_cur_coord;
extern struct gps_map_t gps_map_info;

void gfx_draw_line_road(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color, uint16_t width, mlp_map_module_t *pmodule, uint32_t id, uint32_t code)
{

    // printf("TEST0129:gfx_draw_line_road! \n");
    int half_w;
    if (width == 1) {
        gfx_point_t points[2] = {{x0, y0}, {x1, y1}};

        gfx_map_frame_transform_points(points, 2);
        x0 = points[0].x;
        y0 = points[0].y;
        x1 = points[1].x;
        y1 = points[1].y;
        __draw_line(x0, y0, x1, y1, color);
    } else {
        int16_t xp, xm;
        int16_t yp, ym;
        int16_t delta_x, delta_y;

        if (!g_map_frame_transform_enable &&
            __calc_points(&x0, &y0, &x1, &y1) == false) { // 是否在屏幕范围内
            return;
        }


        //-----------------------------------------路名处理部分-start----------------------------------------------------
//		int32_t xmin = gfx_hght;
//		int32_t xmax = 0;


        //才会显示建筑物名??
        if (pmodule->db_hndl == NULL) {
            // printf("PPPPPPP \n");
        } else {

            cur_id = id - 1;

            cur_code = code;

            // printf("BB_the_curid=%d,lastid=%d,cur_code=%d,last_code=%d \n",cur_id,last_id,cur_code,last_code);

            if (last_id != cur_id) {
                last_id = cur_id;
            } else {
                goto www_creation;
            }


            if (last_code != cur_code) {
                last_code = cur_code;
            } else {
                goto www_creation;
            }

            if (roads_name_count >= 5) {
                goto www_creation;
            }

            extern void *db_get_item(db_hndl_t* phndl, uint32_t row, uint32_t col);
            char *get_char = db_get_item(pmodule->db_hndl, id - 1, 3); //读取name这一??


            // printf("PPP_the_id-1 = %d \n",id-1);
            // printf("PPP_the_get_char = %s \n",get_char);


            gfx_point_t center = {0};
            center.x = (x0 + x1) / 2;
            center.y = (y0 + y1) / 2;
            // printf("PPP_x0=%d,y0=%d,x1=%d,y1=%d,center.x=%d,y=%d,cur_coord[%f,%f] \n",x0,y0,x1,y1,center.x,center.y,m_cur_coord.longitude,m_cur_coord.latitude);

            int distance_tmp = judge_roads_name_close_to_cur(m_cur_coord, center, 1000);
            if (0 == distance_tmp) {
                if (NULL != get_char) {
                    map_free(get_char);
                    get_char = NULL;
                }
                goto www_creation;
            }


            int name_len = strlen(get_char);
            // printf("BVV_the_name_len = %d \n",name_len);
            //如果读取到非空字符串，则保存其point与name
            if (name_len > 0) {
                // printf("PPP_the_roads_name_count = %d \n",roads_name_count);

                int copy_len = 0;
                if (name_len < 49) {
                    copy_len = name_len;
                } else {
                    copy_len = 49;
                }
                // printf("BVV_the_copy_len = %d,abs(y0 - y1)=%d \n",copy_len,abs(y0 - y1));
                int count = gps_map_info.draw_index;
                //用于展示的建筑物名，需要一定的差值【自定义】
                if (abs(y0 - y1) > 40) {
                    strncpy(map_roads_new[count][roads_name_count].road_name, get_char, copy_len);	//获取道路名称

                    int name_lenxxx = strlen(map_roads_new[count][roads_name_count].road_name);
                    // printf("BVV_the_name_lenxxx = %d \n",name_lenxxx);
                    /* 道路名称沿用北向坐标做距离筛选，入缓存前再转到最终画布。 */
                    gfx_map_frame_transform_point(&center);
                    map_roads_new[count][roads_name_count].road_coord = center;						//获取道路中心坐标
                    map_roads_new[count][roads_name_count].distance = distance_tmp;					//获取道路到中心点距离
                    roads_name_count++;
                    // printf(">map_roads_new[%d][%d]=%s ,x=%d,y=%d \n",count,roads_name_count,map_roads_new[count][roads_name_count].road_name,center.x,center.y);
                }

            }
            if (NULL != get_char) {
                map_free(get_char);
                get_char = NULL;
            }
        }


//-----------------------------------------路名处理部分-end-----------------------------------------------------


www_creation: {
            gfx_point_t points[4];
            half_w = width / 2;
            gfx_color_set(color);
            if (x1 == x0) {
                points[0].x = x0 - half_w;
                points[0].y = y0;
                points[1].x = x0 + half_w;
                points[1].y = y0;
                points[2].x = x1 + half_w;
                points[2].y = y1;
                points[3].x = x1 - half_w;
                points[3].y = y1;
            } else {

                double angle = atan2((x1 - x0), (y1 - y0));
                angle += M_PI / 2;
                double temp;
                temp = (width * sin(angle));
                delta_x = (temp < 0) ? (temp - 0.5) : (temp + 0.5);
                temp = (width * cos(angle));
                delta_y = (temp < 0) ? (temp - 0.5) : (temp + 0.5);

                if (delta_x > 0) {
                    xp = (delta_x + 1) / 2;
                    xm = delta_x / 2;
                } else {
                    xp = delta_x / 2;
                    xm = (delta_x - 1) / 2;
                }

                if (delta_y > 0) {
                    yp = (delta_y + 1) / 2;
                    ym = delta_y / 2;
                } else {
                    yp = delta_y / 2;
                    ym = (delta_y - 1) / 2;
                }
                points[0].x = x0 + xp;
                points[0].y = y0 + yp;
                points[1].x = x0 - xm;
                points[1].y = y0 - ym;
                points[2].x = x1 - xm;
                points[2].y = y1 - ym;
                points[3].x = x1 + xp;
                points[3].y = y1 + yp;
            }
            gfx_fill_polygon(points, 4, false);
            gfx_map_frame_antialias_polygon(points, 4, color, width);
        }
    }
}


// 建筑物和POI交替选取函数
// 建筑物和POI交替选取函数（使用中心点 + 固定宽高）
int cycle_filter_buildings_and_pois(gps_map_name_t buildings[], int building_size, int building_keep[],
                                    gps_map_name_t pois[], int poi_size, int poi_keep[])
{
    // 1. 入参合法性检查
    if (building_keep == NULL || poi_keep == NULL ||
        building_size < 0 || poi_size < 0) {
        return 0;
    }

    // 2. 初始化所有标记为 FILTER (0)
    for (int i = 0; i < building_size; i++) {
        building_keep[i] = 0;
    }
    for (int i = 0; i < poi_size; i++) {
        poi_keep[i] = 0;
    }

    // 3. 初始化变量
    kept_element_t kept_list[TARGET_COUNT] = {0};
    int kept_count = 0;

    // 统计各个类型保留的数量
    int building_kept_count = 0;
    int poi_kept_count = 0;

    // ========== 建筑物和POI交替选取 ==========
    if (kept_count < TARGET_COUNT) {
        int building_idx = 0;
        int poi_idx = 0;
        bool select_building_next = true; // true=下次选建筑物, false=下次选POI

        while (kept_count < TARGET_COUNT &&
               (building_idx < building_size || poi_idx < poi_size)) {

            bool found_element = false;

            if (select_building_next && building_idx < building_size) {
                // 尝试选取建筑物
                for (; building_idx < building_size; building_idx++) {
                    // 根据中心点 + 固定宽高计算区域
                    gfx_point_t cur_region[2];
                    cur_region[0].x = buildings[building_idx].building_coord.x - NAME_SHOW_WDTH / 2;
                    cur_region[0].y = buildings[building_idx].building_coord.y - NAME_SHOW_HGHT / 2;
                    cur_region[1].x = buildings[building_idx].building_coord.x + NAME_SHOW_WDTH / 2;
                    cur_region[1].y = buildings[building_idx].building_coord.y + NAME_SHOW_HGHT / 2;

                    if (is_element_no_overlap_with_kept(kept_list, kept_count, cur_region)) {
                        // 找到不重叠的建筑物
                        building_keep[building_idx] = KEEP;
                        kept_list[kept_count].type = 1; // 1=建筑物
                        kept_list[kept_count].text_region[0] = cur_region[0];
                        kept_list[kept_count].text_region[1] = cur_region[1];
                        kept_count++;
                        building_kept_count++;

                        building_idx++;
                        found_element = true;
                        break;
                    }
                }

                if (found_element) {
                    select_building_next = false;
                } else {
                    select_building_next = false;
                }
            } else if (!select_building_next && poi_idx < poi_size) {
                // 尝试选取POI
                for (; poi_idx < poi_size; poi_idx++) {
                    // 根据中心点 + 固定宽高计算区域
                    gfx_point_t cur_region[2];
                    cur_region[0].x = pois[poi_idx].building_coord.x - NAME_SHOW_WDTH / 2;
                    cur_region[0].y = pois[poi_idx].building_coord.y - NAME_SHOW_HGHT / 2;
                    cur_region[1].x = pois[poi_idx].building_coord.x + NAME_SHOW_WDTH / 2;
                    cur_region[1].y = pois[poi_idx].building_coord.y + NAME_SHOW_HGHT / 2;

                    if (is_element_no_overlap_with_kept(kept_list, kept_count, cur_region)) {
                        // 找到不重叠的POI
                        poi_keep[poi_idx] = KEEP;
                        kept_list[kept_count].type = 2; // 2=POI
                        kept_list[kept_count].text_region[0] = cur_region[0];
                        kept_list[kept_count].text_region[1] = cur_region[1];
                        kept_count++;
                        poi_kept_count++;

                        poi_idx++;
                        found_element = true;
                        break;
                    }
                }

                if (found_element) {
                    select_building_next = true;
                } else {
                    select_building_next = true;
                }
            }

            // 如果当前类型没有可选的了，检查是否需要切换到另一个类型
            if (!found_element) {
                if (select_building_next && building_idx >= building_size) {
                    select_building_next = false;
                    if (poi_idx >= poi_size) {
                        break;
                    }
                } else if (!select_building_next && poi_idx >= poi_size) {
                    select_building_next = true;
                    if (building_idx >= building_size) {
                        break;
                    }
                }
            }
        }
    }

    return kept_count;
}
