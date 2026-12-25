#include "map_route.h"
#include "map_tiles.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* 把大数组直接放到 PSRAM 的 bss 段（链接脚本已定义 .psram_bss），
 * 编译期定址，避免占用内部 SRAM，也避免 malloc 动态分配的 cache 问题 */
#define AT_PSRAM_BSS __attribute__((section(".psram_bss")))

#define ROUTE_MAX_POINT 5000

/* 相邻两个图节点的坐标跳变上限(1e-7 度): 0.1° ≈ 11km。
 * 相邻节点一定有边相连, 不可能差这么远; 超过就认为这个坐标是坏的
 * (实测出现过 lat 变成 4.9°/30.9° 而 lon 正常的情况)。 */
#define ROUTE_NODE_MAX_JUMP_E7  1000000

/*
 * 路径规划超时 (ms), 默认 30s
 */
#define ROUTE_TIMEOUT_MS  30000

/*
 * A*最大搜索节点 (双向共用)
 */
#define ASTAR_MAX_NODE 40000

/*
 * 哈希表
 */
#define HASH_BITS  15
#define HASH_SIZE  (1 << HASH_BITS)
#define HASH_MASK  (HASH_SIZE - 1)
/* node_hash 里存的是 astar_buf 的下标, 最大 ASTAR_MAX_NODE-1 = 39999。
 * 原来是 int16_t, 超过 32767 会回绕成负数, hash_find 就会拿负下标去访问
 * astar_buf(越界读写 PSRAM)。改成 uint16_t, 0xFFFF 作空标记。 */
#define HASH_EMPTY 0xFFFF

static uint16_t node_hash[HASH_SIZE] AT_PSRAM_BSS;

extern bool map_tiles_gps_to_screen(double lat, double lon, int *x, int *y);

/*
 * 动态剪枝阈值 + 分级惩罚系数
 *
 * 起终点附近 (< PRUNE_RADIUS_CM): 所有道路 cost × 1
 * 中间地带 (> PRUNE_RADIUS_CM):
 *   HIGH  (class 2): × 1       主干，始终优先
 *   MID   (class 1): × MID_PENALTY   集散/自行车道，中等惩罚
 *   LOCAL (class 0): × LOCAL_PENALTY 小区内部，重惩罚
 *
 * 不跳过任何边: 保证可达。A* 通过 cost 自然选路。
 */
#define PRUNE_RADIUS_CM  200000  /* 2km */
#define MID_PENALTY      1       /* tertiary/unclassified/cycleway... */
#define LOCAL_PENALTY    8       /* residential/service/track */

/********************************************************
 * 当前路线
 ********************************************************/
static graph_node_id_t current_route[ROUTE_MAX_POINT] AT_PSRAM_BSS;
static int current_route_count = 0;
static lv_obj_t *route_line = NULL;
static lv_obj_t *route_line_done = NULL;   /* 已走过路段(灰色) */

static int32_t route_lat[ROUTE_MAX_POINT] AT_PSRAM_BSS;
static int32_t route_lon[ROUTE_MAX_POINT] AT_PSRAM_BSS;

static bool route_timeout = false;  /* 上一次路径规划是否超时 */

/* 当前导航进度位置(用于抹除已走路段) */
static bool route_has_pos = false;
static double route_cur_lat = 0.0;
static double route_cur_lon = 0.0;

/* 最近一次真正交给 lv_line 的分段点下标, -1 表示没分段(整条蓝线)。
 * 开画前重算(RENDER_START)时沿用它, 保证 done/todo 的点数和 lv_line
 * 手里的点数一致, 否则末尾的旧点会被多画出来(看起来就是飞线)。 */
static int route_applied_split = -1;

/* 三组直接交给 lv_line 的屏幕点(声明顺序不影响链接后的实际地址) */
static lv_point_precise_t route_points[ROUTE_MAX_POINT] AT_PSRAM_BSS;
static lv_point_precise_t route_points_done[ROUTE_MAX_POINT] AT_PSRAM_BSS;
static lv_point_precise_t route_points_todo[ROUTE_MAX_POINT] AT_PSRAM_BSS;

/* DCU 数据 cache 的"写回并失效"(interface/driver/cpu/br33/asm/dcache.h)。
 * 先写回再失效: 脏行(本模块刚算出来的点)先落到物理内存, 不会丢; 然后丢掉
 * 这行 cache, 下一次读一定重新从物理内存填充。 */
extern void DcuFlushinvRegion(unsigned int *beg, unsigned int len);

/********************************************************
 * 绘制前守卫 (飞线兜底)
 *
 * route_points_done/route_points_todo 就放在 PSRAM 里, lv_line 只是
 * 存了个指针, 真正画线时才去读。这块 PSRAM 运行期偶发过"整段数据
 * 平移 2 字节"型损坏: 经纬度被改坏时, 坐标
 * 转换会把这个点丢掉, 屏幕上看不出来; 但屏幕坐标数组被改坏时, 一个
 * 巨大的 float 会让某一段线飞出屏幕 —— 也就是看到的"飞线"。
 *
 * 所以在每帧真正开画之前(LV_EVENT_RENDER_START)把 lv_line 当前持有的
 * 点数组体检一遍: 有点不是有限数、或超出坐标转换允许的范围(正常坐标
 * 一定在 ±100000 之内), 就用最近的一个正常点顶掉它 ——
 * 这一段退化成 0 长度, 这一帧不会飞出去; 下一帧 map_route_update() 会
 * 用 route_lat/route_lon 重新生成正常坐标。
 *
 * 只处理"绝不可能是正常坐标"的点, 不过滤屏幕外的点 —— 正常路线本来
 * 就允许一部分点位于屏幕外。
 ********************************************************/
#define MAP_PT_COORD_LIMIT 1000000.0f  /* 正常坐标转换后不超过 ~1.4e5(旋转), 这里只拦明显坏值 */
/* "非 0 却小到 1e-30 以下"的数不可能是屏幕坐标: 屏幕坐标来自整数像素,
 * 即使插值也不会是 subnormal。实测坏值正是 0x80004396 / 0x000043fd 这类
 * subnormal(≈1e-38), 旧的范围检查(<=1e6)放它过去了, 于是被画成
 * 从 pts[0] 指向 (≈0,≈0) 的一条飞线。 */
#define MAP_PT_COORD_TINY  1e-30f

static bool map_pt_sane(const lv_point_precise_t *p)
{
    if (!isfinite(p->x) || !isfinite(p->y)) {
        return false;
    }
    if (fabsf(p->x) > MAP_PT_COORD_LIMIT || fabsf(p->y) > MAP_PT_COORD_LIMIT) {
        return false;
    }
    if ((p->x != 0.0f && fabsf(p->x) < MAP_PT_COORD_TINY) ||
        (p->y != 0.0f && fabsf(p->y) < MAP_PT_COORD_TINY)) {
        return false;
    }
    return true;
}

static void map_route_fix_line_pts(lv_obj_t *obj)
{
    if (obj == NULL) {
        return;
    }

    uint32_t n = lv_line_get_point_count(obj);
    if (n < 2) {
        return;
    }
    /* 数组是本模块自己的静态 PSRAM 数组, 只是借给 lv_line 读, 这里可以改 */
    lv_point_precise_t *pts = (lv_point_precise_t *)lv_line_get_points(obj);
    if (pts == NULL) {
        return;
    }
    if (n > ROUTE_MAX_POINT) {   /* 防御: 点数若被写坏, 不能越界扫 */
        n = ROUTE_MAX_POINT;
    }

    /* 关键: 先把这一段 cache 行"重灌"一遍(写回 + 失效), 让后面的体检和
     * lv_line 的绘制都从物理内存重新取数。
     *
     * 设备日志证明: 坏值只在 DCU 的 cache 行里, DcuInvalidRegion() 丢掉该行
     * 后重读就是正确值 —— 物理内存一直是好的, 是某次取数把行内一个 8 字节
     * beat 填错了(表现为一个 lv_point_precise_t 整体错位 2 字节), 行里其余
     * 24 字节完全正确。所以这里不该"读到坏值就把邻居顶上去"(那会把本来
     * 正确的数据永久改坏, 日志里 pts[165] 被写成 pts[164] 就是这么来的),
     * 而是让这条行重新填充一次。
     *
     * 先写回再失效: 本模块刚算出来的点可能还只在 cache 里(脏行), 写回保证
     * 物理内存拿到的是最新数据, 不会因为失效而丢掉自己的写入。 */
    {
        uintptr_t b = (uintptr_t)pts & ~(uintptr_t)31u;
        uintptr_t e = ((uintptr_t)pts
                       + (uintptr_t)n * sizeof(*pts) + 31u) & ~(uintptr_t)31u;
        if (e > b) {
            DcuFlushinvRegion((unsigned int *)b, (unsigned int)(e - b));
        }
    }

    for (uint32_t i = 0; i < n; i++) {
        if (map_pt_sane(&pts[i])) {
            continue;
        }

        /* 前、后各找一个正常点: 坏点被拉到邻居上, 不会连出一条长线 */
        int32_t j = -1;
        for (int32_t k = (int32_t)i - 1; k >= 0; k--) {
            if (map_pt_sane(&pts[k])) {
                j = k;
                break;
            }
        }
        if (j < 0) {
            for (uint32_t k = i + 1; k < n; k++) {
                if (map_pt_sane(&pts[k])) {
                    j = (int32_t)k;
                    break;
                }
            }
        }
        if (j >= 0) {
            /* 重灌 cache 后仍然是坏值才走到这里: 告诉开发者这条线做了修复,
             * 否则这个点会把路线拉出一条飞线 */
            union {
                float f;
                uint32_t u;
            } bx = { .f = pts[i].x };
            union {
                float f;
                uint32_t u;
            } by = { .f = pts[i].y };

            printf("[路线] 第 %u/%u 个路线点坐标异常 (0x%08x, 0x%08x), "
                   "已用第 %d 个点顶替, 避免画出飞线\n",
                   (unsigned)i, (unsigned)n, (unsigned)bx.u, (unsigned)by.u,
                   (int)j);
            pts[i] = pts[j];
        }
    }
}

static void map_route_line_deleted(lv_event_t *e)
{
    int which = (int)(lv_uintptr_t)lv_event_get_user_data(e);
    if (which == 1) {
        route_line = NULL;
    } else if (which == 2) {
        route_line_done = NULL;
    }
}

/* 定义在后面(map_route_update 之后), 这里先声明 */
static void map_route_rebuild_points(void);

/********************************************************
 * 单条线开画瞬间的守卫
 *
 * RENDER_START 到真正画这根线之间还有一段时间(同一帧里别的对象也要画),
 * 实测这块 PSRAM 在这段时间里同样会被改坏。所以在线自己的
 * DRAW_MAIN_BEGIN 再看一眼: 数据脏了就当场修掉, 这一帧画出去的仍然是
 * 正常的点。这里只读写本模块自己的数组, 不调任何会触发重绘的接口。
 ********************************************************/
static void map_route_line_draw_guard(lv_event_t *e)
{
    int which = (int)(lv_uintptr_t)lv_event_get_user_data(e);
    lv_obj_t *obj = (which == 1) ? route_line : route_line_done;

    map_route_fix_line_pts(obj);
}

static void map_route_render_guard(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_RENDER_START) {
        /* 真正开画前用 route_lat/route_lon 重算一遍点数组, 保证 lv_line
         * 读到的是刚算出来的数据(见 map_route_rebuild_points) */
        map_route_rebuild_points();
    }

    /* 兜底: 万一重算之后到真正取值之间又被改坏, 至少不会画出一条长线 */
    map_route_fix_line_pts(route_line_done);
    map_route_fix_line_pts(route_line);
}

/********************************************************
 * 双向 A* 节点
 ********************************************************/
#define SIDE_NONE 0
#define SIDE_FWD  1
#define SIDE_BWD  2

typedef struct {
    graph_node_id_t id;
    int parent;
    uint32_t g;
    uint32_t f;
    uint8_t close;
    uint8_t side;
} astar_node_t;

static astar_node_t astar_buf[ASTAR_MAX_NODE] AT_PSRAM_BSS;

/********************************************************
 * heap
 ********************************************************/
typedef struct {
    int index;
    uint32_t f;
} heap_node_t;

#define MAX_HEAP (ASTAR_MAX_NODE / 2)

static heap_node_t heap_fwd[MAX_HEAP] AT_PSRAM_BSS;
static int heap_fwd_sz = 0;
static heap_node_t heap_bwd[MAX_HEAP] AT_PSRAM_BSS;
static int heap_bwd_sz = 0;

static void heap_push(heap_node_t *h, int *sz, int index, uint32_t f)
{
    if (*sz >= MAX_HEAP) {
        return;
    }

    int i = (*sz)++;
    while (i > 0) {
        int p = (i - 1) / 2;
        if (h[p].f <= f) {
            break;
        }
        h[i] = h[p];
        i = p;
    }
    h[i].index = index;
    h[i].f = f;
}

static int heap_pop(heap_node_t *h, int *sz)
{
    if (*sz <= 0) {
        return -1;
    }

    int result = h[0].index;
    (*sz)--;

    if (*sz > 0) {
        heap_node_t last = h[*sz];
        int i = 0;
        while (1) {
            int left = i * 2 + 1;
            int right = left + 1;
            if (left >= *sz) {
                break;
            }
            int child = left;
            if (right < *sz && h[right].f < h[left].f) {
                child = right;
            }
            if (h[child].f >= last.f) {
                break;
            }
            h[i] = h[child];
            i = child;
        }
        h[i] = last;
    }
    return result;
}

/********************************************************
 * 前置声明
 ********************************************************/
static bool node_equal(graph_node_id_t *a, graph_node_id_t *b);

/********************************************************
 * node_id 哈希
 ********************************************************/
static uint32_t hash_id(graph_node_id_t *id)
{
    uint32_t h = (uint32_t)(id->tile_x);
    h = h * 31 + (uint32_t)(id->tile_y);
    h = h * 31 + id->node_id;
    return h;
}

static void hash_clear(void)
{
    for (int i = 0; i < HASH_SIZE; i++) {
        node_hash[i] = HASH_EMPTY;
    }
}

static int hash_find(graph_node_id_t *id)
{
    uint32_t h = hash_id(id);
    for (uint32_t probe = 0; probe < HASH_SIZE; probe++) {
        uint32_t slot = (h + probe) & HASH_MASK;
        uint16_t idx = node_hash[slot];
        if (idx == HASH_EMPTY) {
            return -1;
        }
        if (node_equal(id, &astar_buf[idx].id)) {
            return (int)idx;
        }
    }
    return -1;
}

static void hash_insert(graph_node_id_t *id, int idx)
{
    uint32_t h = hash_id(id);
    for (uint32_t probe = 0; probe < HASH_SIZE; probe++) {
        uint32_t slot = (h + probe) & HASH_MASK;
        if (node_hash[slot] == HASH_EMPTY) {
            node_hash[slot] = (uint16_t)idx;
            return;
        }
    }
}

/********************************************************
 * graph节点比较
 ********************************************************/
static bool node_equal(graph_node_id_t *a, graph_node_id_t *b)
{
    return a->tile_x == b->tile_x &&
           a->tile_y == b->tile_y &&
           a->node_id == b->node_id;
}

/********************************************************
 * 获取节点数据
 ********************************************************/
static graph_node_t *get_node(graph_node_id_t *id)
{
    graph_tile_t *tile = graph_tile_load(id->tile_x, id->tile_y);
    if (tile == NULL) {
        return NULL;
    }
    if (id->node_id >= tile->node_count) {
        return NULL;
    }
    return &tile->nodes[id->node_id];
}

/********************************************************
 * 两个节点直线距离 (启发式, cm)
 ********************************************************/
static uint32_t node_distance(graph_node_id_t *a, graph_node_id_t *b)
{
    graph_node_t *na = get_node(a);
    graph_node_t *nb = get_node(b);
    if (na == NULL || nb == NULL) {
        return 0xffffffff;
    }

    double lat1 = na->lat / 10000000.0;
    double lon1 = na->lon / 10000000.0;
    double lat2 = nb->lat / 10000000.0;
    double lon2 = nb->lon / 10000000.0;

    double cos_lat = cos((lat1 + lat2) / 2.0 * M_PI / 180.0);
    double dx = (lat1 - lat2) * 111000.0;
    double dy = (lon1 - lon2) * 111000.0 * cos_lat;
    double d = sqrt(dx * dx + dy * dy);
    return (uint32_t)(d * 100);
}

/********************************************************
 * 分级惩罚: 起终点附近所有道路正常, 中间地带按等级惩罚
 *
 * 返回 cost 乘数:
 *   1  → 正常
 *   MID_PENALTY  → 中间地带的 class 1 边
 *   LOCAL_PENALTY → 中间地带的 class 0 边
 ********************************************************/
static int edge_penalty(uint32_t g_value,
                        graph_node_id_t *next,
                        graph_node_id_t *target,
                        uint16_t flags)
{
    /* 起终点附近: 不惩罚 */
    if (g_value <= PRUNE_RADIUS_CM) {
        return 1;
    }
    uint32_t to_target = node_distance(next, target);
    if (to_target <= PRUNE_RADIUS_CM) {
        return 1;
    }

    /* 中间地带: 按等级惩罚 */
    int cls = (flags & FLAG_ROAD_CLASS_MASK) >> FLAG_ROAD_CLASS_SHIFT;
    if (cls == ROAD_CLASS_HIGH) {
        return 1;
    }
    if (cls == ROAD_CLASS_MID) {
        return MID_PENALTY;
    }
    return LOCAL_PENALTY;
}

/********************************************************
 * 加权 A*
 ********************************************************/
#define ASTAR_WEIGHT 3

#if ASTAR_WEIGHT > 0
static uint32_t astar_f(uint32_t g, uint32_t h)
{
    return g + h + (h / 10) * ASTAR_WEIGHT;
}
#else
static uint32_t astar_f(uint32_t g, uint32_t h)
{
    return g + h;
}
#endif

/********************************************************
 * 初始化graph
 ********************************************************/
bool map_route_load(const char *path)
{
    if (!graph_tile_init(path)) {
        return false;
    }
    /* 路名字符串表, 加载失败不致命(导航仍可用, 只是无路名) */
    graph_names_load(path);
    return true;
}

/********************************************************
 * 释放
 ********************************************************/
void map_route_free(void)
{
    graph_tile_free_all();
}

/********************************************************
 * 上次导航是否超时
 ********************************************************/
bool map_route_is_timeout(void)
{
    return route_timeout;
}

/********************************************************
 * 查找最近节点
 ********************************************************/
bool map_route_find_nearest(double lat, double lon, graph_node_id_t *result)
{
    if (result == NULL) {
        return false;
    }

    int tx, ty;
    graph_coord_to_tile(lat, lon, &tx, &ty);

    double min = 999999999;
    bool found = false;

    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            graph_tile_t *tile = graph_tile_load(tx + x, ty + y);
            if (tile == NULL) {
                continue;
            }

            for (uint32_t i = 0; i < tile->node_count; i++) {
                graph_node_t *node = &tile->nodes[i];
                double nlat = node->lat / 10000000.0;
                double nlon = node->lon / 10000000.0;
                double dx = nlat - lat;
                double dy = nlon - lon;
                double dis = dx * dx + dy * dy;

                if (dis < min) {
                    min = dis;
                    result->tile_x = tile->tile_x;
                    result->tile_y = tile->tile_y;
                    result->node_id = i;
                    found = true;
                }
            }
        }
    }

    if (found) {
        printf("nearest tile=%d,%d node=%u\n",
               result->tile_x, result->tile_y, result->node_id);
    }
    return found;
}

/********************************************************
 * 双向 A* (动态剪枝)
 *
 * 不是分层搜索 → 只在一张全量图上跑一次 A*。
 * 展开邻居时:
 *   - 当前已走距离 < 2km 或 目标离终点 < 2km: 走所有边
 *   - 二者都 > 2km:                          跳过 LOCAL 边
 *
 * 效果: 起终点附近走"毛细血管"路网，中间长途走"主干+集散"路网。
 ********************************************************/
static int map_route_astar(graph_node_id_t *start, graph_node_id_t *end,
                           graph_node_id_t *path, int max_path)
{
    memset(astar_buf, 0, sizeof(astar_buf));
    hash_clear();
    heap_fwd_sz = 0;
    heap_bwd_sz = 0;

    /* 正向: start → end */
    astar_buf[0].id     = *start;
    astar_buf[0].parent = -1;
    astar_buf[0].g      = 0;
    astar_buf[0].f      = astar_f(0, node_distance(start, end));
    astar_buf[0].side   = SIDE_FWD;
    hash_insert(start, 0);
    heap_push(heap_fwd, &heap_fwd_sz, 0, astar_buf[0].f);

    /* 反向: end → start */
    astar_buf[1].id     = *end;
    astar_buf[1].parent = -1;
    astar_buf[1].g      = 0;
    astar_buf[1].f      = astar_f(0, node_distance(end, start));
    astar_buf[1].side   = SIDE_BWD;
    hash_insert(end, 1);
    heap_push(heap_bwd, &heap_bwd_sz, 1, astar_buf[1].f);

    int node_count = 2;
    uint32_t best_cost = 0xffffffff;
    int best_fwd_idx = -1;
    int best_bwd_idx = -1;

    int penalty_mid = 0, penalty_local = 0;  /* 被惩罚的 MID/LOCAL 边数 */

    uint32_t start_tick = lv_tick_get();

    while (heap_fwd_sz > 0 && heap_bwd_sz > 0) {
        /* 超时检测 */
        if (lv_tick_elaps(start_tick) >= ROUTE_TIMEOUT_MS) {
            printf("astar timeout (%d s)\n", ROUTE_TIMEOUT_MS / 1000);
            route_timeout = true;
            return -2;
        }

        if (best_cost != 0xffffffff) {
            uint32_t min_sum = heap_fwd[0].f + heap_bwd[0].f;
            if (min_sum >= best_cost) {
                break;
            }
        }

        int side, current_index;
        if (heap_fwd_sz <= heap_bwd_sz) {
            side = SIDE_FWD;
            current_index = heap_pop(heap_fwd, &heap_fwd_sz);
        } else {
            side = SIDE_BWD;
            current_index = heap_pop(heap_bwd, &heap_bwd_sz);
        }
        if (current_index < 0) {
            break;
        }

        astar_node_t *current = &astar_buf[current_index];
        if (current->close) {
            continue;
        }
        current->close = 1;

        graph_tile_t *cur_tile = graph_tile_load(current->id.tile_x,
                                 current->id.tile_y);
        if (cur_tile == NULL) {
            continue;
        }

        if (current->id.node_id >= cur_tile->node_count) {
            continue;
        }
        graph_node_t *node = &cur_tile->nodes[current->id.node_id];

        graph_node_id_t *target = (side == SIDE_FWD) ? end : start;

        uint32_t  edge_cnt   = (side == SIDE_FWD) ? node->edge_count
                               : node->rev_edge_count;
        uint32_t  edge_start = (side == SIDE_FWD) ? node->edge_start
                               : node->rev_edge_start;
        uint32_t  tile_ec    = (side == SIDE_FWD) ? cur_tile->edge_count
                               : cur_tile->rev_edge_count;
        graph_edge_t *edge_pool = (side == SIDE_FWD) ? cur_tile->edges
                                  : cur_tile->rev_edges;

        for (uint32_t i = 0; i < edge_cnt; i++) {
            uint32_t ei = edge_start + i;
            if (ei >= tile_ec) {
                continue;
            }
            graph_edge_t *edge = &edge_pool[ei];

            graph_node_id_t next;
            next.tile_x = edge->target_tile_x;
            next.tile_y = edge->target_tile_y;
            if (next.tile_x == 0 && next.tile_y == 0) {
                next.tile_x = current->id.tile_x;
                next.tile_y = current->id.tile_y;
            }
            next.node_id = edge->target_node;

            /*
             * 分级惩罚: 中间地带按道路等级加权 cost
             * HIGH ×1, MID ×2, LOCAL ×5
             * A* 自然优先走高等级路，但低等级也始终可用
             */
            int penalty = edge_penalty(current->g, &next, target, edge->flags);
            if (penalty > 1) {
                if (penalty == MID_PENALTY) {
                    penalty_mid++;
                } else {
                    penalty_local++;
                }
            }

            uint32_t new_g = current->g + edge->distance * penalty;
            int exist = hash_find(&next);

            if (exist < 0) {
                if (node_count >= ASTAR_MAX_NODE) {
                    continue;
                }

                exist = node_count++;
                astar_buf[exist].id     = next;
                astar_buf[exist].parent = current_index;
                astar_buf[exist].g      = new_g;
                astar_buf[exist].f      = astar_f(new_g, node_distance(&next, target));
                astar_buf[exist].side   = side;
                hash_insert(&next, exist);

                if (side == SIDE_FWD) {
                    heap_push(heap_fwd, &heap_fwd_sz, exist, astar_buf[exist].f);
                } else {
                    heap_push(heap_bwd, &heap_bwd_sz, exist, astar_buf[exist].f);
                }

            } else if (astar_buf[exist].side == side) {
                if (new_g < astar_buf[exist].g) {
                    astar_buf[exist].g      = new_g;
                    astar_buf[exist].f      = astar_f(new_g, node_distance(&next, target));
                    astar_buf[exist].parent = current_index;

                    if (side == SIDE_FWD) {
                        heap_push(heap_fwd, &heap_fwd_sz, exist, astar_buf[exist].f);
                    } else {
                        heap_push(heap_bwd, &heap_bwd_sz, exist, astar_buf[exist].f);
                    }
                }

            } else {
                /* 另一侧节点：无论 open 还是 close 都算相遇 */
                uint32_t total = new_g + astar_buf[exist].g;
                if (total < best_cost) {
                    best_cost = total;
                    if (side == SIDE_FWD) {
                        best_fwd_idx = current_index;
                        best_bwd_idx = exist;
                    } else {
                        best_fwd_idx = exist;
                        best_bwd_idx = current_index;
                    }
                }
            }
        }
    }

    printf("astar nodes=%d penalty(mid=%d,local=%d) heap(fwd=%d,bwd=%d)\n",
           node_count, penalty_mid, penalty_local, heap_fwd_sz, heap_bwd_sz);

    if (best_cost == 0xffffffff) {
        printf("astar fail\n");
        return -1;
    }

    /* 重建路径 */
    int count = 0;
    static int tmp[ROUTE_MAX_POINT] AT_PSRAM_BSS;

    int fwd_cnt = 0;
    int p = best_fwd_idx;
    while (p >= 0 && fwd_cnt < ROUTE_MAX_POINT) {
        tmp[fwd_cnt++] = p;
        p = astar_buf[p].parent;
    }
    for (int i = fwd_cnt - 1; i >= 0; i--) {
        if (count >= max_path) {
            break;
        }
        path[count++] = astar_buf[tmp[i]].id;
    }

    int bwd_cnt = 0;
    p = best_bwd_idx;
    while (p >= 0 && bwd_cnt < ROUTE_MAX_POINT) {
        tmp[bwd_cnt++] = p;
        p = astar_buf[p].parent;
    }
    int bwd_start = (best_fwd_idx == best_bwd_idx) ? 1 : 0;
    for (int i = bwd_start; i < bwd_cnt; i++) {
        if (count >= max_path) {
            break;
        }
        path[count++] = astar_buf[tmp[i]].id;
    }

    printf("astar success path=%d nodes=%d\n", count, node_count);
    return count;
}

/********************************************************
 * 初始化路线显示
 ********************************************************/
void map_route_init(lv_obj_t *parent)
{
    route_line = lv_line_create(parent);
    if (route_line == NULL) {
        printf("route line create fail\n");
        return;
    }

    lv_obj_set_style_line_width(route_line, 4, 0);
    lv_obj_set_style_line_rounded(route_line, true, 0);
    lv_obj_set_style_line_color(route_line, lv_color_hex(0x1a73e8), 0);

    /* 已走过路段: 灰色 */
    route_line_done = lv_line_create(parent);
    if (route_line_done != NULL) {
        lv_obj_set_style_line_width(route_line_done, 4, 0);
        lv_obj_set_style_line_rounded(route_line_done, true, 0);
        lv_obj_set_style_line_color(route_line_done, lv_color_hex(0x999999), 0);
    }

    /* 对象随 canvas 一起被删掉(map_destroy)时清指针, 免得 render 守卫
     * 在下一帧拿到野指针 */
    lv_obj_add_event_cb(route_line, map_route_line_deleted, LV_EVENT_DELETE, (void *)1);
    if (route_line_done != NULL) {
        lv_obj_add_event_cb(route_line_done, map_route_line_deleted, LV_EVENT_DELETE, (void *)2);
    }

    /* 线自己开画的那一瞬间再检查一次(见 map_route_line_draw_guard) */
    lv_obj_add_event_cb(route_line, map_route_line_draw_guard,
                        LV_EVENT_DRAW_MAIN_BEGIN, (void *)1);
    if (route_line_done != NULL) {
        lv_obj_add_event_cb(route_line_done, map_route_line_draw_guard,
                            LV_EVENT_DRAW_MAIN_BEGIN, (void *)2);
    }

    /* 每帧开画前守卫一次; display 只有一个, 每次 init 不能重复注册 */
    static bool guard_registered = false;
    if (!guard_registered) {
        lv_display_t *disp = lv_obj_get_display(parent);
        if (disp != NULL) {
            lv_display_add_event_cb(disp, map_route_render_guard, LV_EVENT_RENDER_START, NULL);
            lv_display_add_event_cb(disp, map_route_render_guard, LV_EVENT_RENDER_READY, NULL);
            guard_registered = true;
        }
    }
    printf("route init ok\n");
}

/********************************************************
 * 导航计算 — 单次 A* + 动态剪枝
 ********************************************************/
bool map_route_navigation(double start_lat, double start_lon,
                          double end_lat, double end_lon)
{
    printf("ENTER navigation\n");
    printf("route start %.6f %.6f\n", start_lat, start_lon);
    printf("route end   %.6f %.6f\n", end_lat, end_lon);

    route_timeout = false;

    graph_node_id_t start;
    graph_node_id_t end;

    if (!map_route_find_nearest(start_lat, start_lon, &start)) {
        printf("start node fail\n");
        return false;
    }

    if (!map_route_find_nearest(end_lat, end_lon, &end)) {
        printf("end node fail\n");
        return false;
    }

    static graph_node_id_t path[ROUTE_MAX_POINT] AT_PSRAM_BSS;

    int count = map_route_astar(&start, &end, path, ROUTE_MAX_POINT);
    if (count <= 0) {
        printf("route fail\n");
        return false;
    }

    memcpy(current_route, path, sizeof(graph_node_id_t) * count);
    current_route_count = count;
    route_applied_split = -1;

    /*
     * 缓存坐标。
     * get_node() 在瓦片加载失败时会返回 NULL。原来的写法只跳过失败点,
     * 于是 route_lat[i]/route_lon[i] 会保留**上一条路线**的坐标(第一次
     * 导航时还是 BSS 里的 0,0) —— 那个点离路线十万八千里, 转换成屏幕
     * 坐标后和相邻点连起来就是一条飞线。这里改成: 失败点沿用前一个
     * 有效点(开头的失败点回填成第一个有效点), 数量/下标不变。
     *
     * 另外, 读到的节点坐标本身也可能是坏的(文件数据错, 或瓦片缓冲区
     * 在 RAM 里被覆盖: 实测出现过两个相邻节点的 lat 变成 4.9°/30.9°,
     * 而 lon 正常)。相邻两个图节点一定由一条边相连, 不可能差出几公里,
     * 所以坐标跳变超过 0.1°(约 11km) 就认为这个节点坏了, 同样沿用前
     * 一个点。
     */
    int first = 0;
    int32_t fl = 0, fo = 0;
    bool have = false;

    for (; first < count; first++) {
        graph_node_t *n = get_node(&path[first]);
        if (n) {
            fl = n->lat;
            fo = n->lon;
            have = true;
            break;
        }
    }

    if (!have) {
        printf("route: all %d nodes unavailable\n", count);
        current_route_count = 0;
        return false;
    }

    int fail = first;
    for (int i = 0; i <= first; i++) {
        route_lat[i] = fl;
        route_lon[i] = fo;
    }

    int jumps = 0;
    int jump_run = 0;
    int run_start = first + 1;

    for (int i = first + 1; i < count; i++) {
        graph_node_t *n = get_node(&path[i]);
        if (n) {
            long long dlat = (long long)n->lat - fl;
            long long dlon = (long long)n->lon - fo;
            bool far = (dlat < -ROUTE_NODE_MAX_JUMP_E7 || dlat > ROUTE_NODE_MAX_JUMP_E7 ||
                        dlon < -ROUTE_NODE_MAX_JUMP_E7 || dlon > ROUTE_NODE_MAX_JUMP_E7);

            if (far) {
                if (jump_run == 0) {
                    run_start = i;
                }
                if (++jump_run < 8) {
                    jumps++;
                    printf("route: node %d lat=%d lon=%d jump too far, use prev\n",
                           i, n->lat, n->lon);
                    route_lat[i] = fl;
                    route_lon[i] = fo;
                    continue;
                }
                /* 连续这么多个点都"跳太远", 说明不是一堆孤立坏点, 而是
                 * 参考点本身错了(比如路线第一个节点就是坏节点)。
                 * 以当前点重新锚定, 并把这段已经按坏参考点填过的点改回来。 */
                for (int k = run_start; k < i; k++) {
                    route_lat[k] = n->lat;
                    route_lon[k] = n->lon;
                }
                printf("route: re-anchor at idx=%d, fixed %d pts\n", i, i - run_start);
                jump_run = 0;
            } else {
                jump_run = 0;
            }

            fl = n->lat;
            fo = n->lon;
        } else {
            fail++;
        }
        route_lat[i] = fl;
        route_lon[i] = fo;
    }

    if (fail > 0) {
        printf("route: %d/%d nodes unavailable, filled with previous point\n", fail, count);
    }
    if (jumps > 0) {
        printf("route: %d/%d nodes bad coord, filled with previous point\n", jumps, count);
    }

    printf("route done: path=%d\n", count);
    map_route_update();
    return true;
}

/********************************************************
 * 清除当前路线
 ********************************************************/
void map_route_clear(void)
{
    current_route_count = 0;
    route_has_pos = false;
    route_applied_split = -1;

    if (route_line != NULL) {
        lv_line_set_points(route_line, route_points, 0);
    }
    if (route_line_done != NULL) {
        lv_line_set_points(route_line_done, route_points, 0);
    }
    printf("route cleared\n");
}

/********************************************************
 * 当前路线总距离 (米)
 * 沿缓存坐标逐段累加, 用于导航开始时的剩余里程估算
 ********************************************************/
double map_route_total_distance_m(void)
{
    double total = 0.0;

    for (int i = 1; i < current_route_count; i++) {
        double lat1 = route_lat[i - 1] / 10000000.0;
        double lon1 = route_lon[i - 1] / 10000000.0;
        double lat2 = route_lat[i] / 10000000.0;
        double lon2 = route_lon[i] / 10000000.0;

        double cos_lat = cos((lat1 + lat2) / 2.0 * M_PI / 180.0);
        double dx = (lat1 - lat2) * 111000.0;
        double dy = (lon1 - lon2) * 111000.0 * cos_lat;
        total += sqrt(dx * dx + dy * dy);
    }

    return total;
}

/********************************************************
 * 设置导航当前进度位置
 ********************************************************/
void map_route_set_current_pos(double lat, double lon)
{
    route_cur_lat = lat;
    route_cur_lon = lon;
    route_has_pos = true;
}
/********************************************************
 * 路线坐标自愈
 *
 * route_lat/route_lon 在导航时缓存, 之后只读。运行期出现过偶发的
 * PSRAM 读错位(一个 8 字节的点整体平移 2 字节), 一帧后自行恢复;
 * 坏值如果直接转成屏幕坐标进 route_points, 画面上就是一条飞线。
 *
 * 相邻两个路线节点之间一定有一条边, 缓存时已经按 ROUTE_NODE_MAX_JUMP_E7
 * (0.1°≈11km) 校验过跳变。所以这里只按"相邻点坐标是否突变"判断:
 * 和前后任一个邻居差得离谱, 就认为这个点坏了, 从图里重新取一次节点坐标。
 *   - 正常路线(包括正好在屏幕外的那一段)节点间坐标是连续的, 不会误判;
 *   - 从图里取回来的值和缓存一致时说明本来就这么远, 不算坏点、不改写。
 ********************************************************/
static void map_route_repair_coords(void)
{
    int n = current_route_count;
    int fixed = 0;

    for (int i = 0; i < n; i++) {
        bool suspect = false;

        for (int k = 0; k < 2 && !suspect; k++) {
            int j = (k == 0) ? i - 1 : i + 1;
            if (j < 0 || j >= n) {
                continue;
            }
            int32_t d = route_lat[i] - route_lat[j];
            if (d > ROUTE_NODE_MAX_JUMP_E7 || d < -ROUTE_NODE_MAX_JUMP_E7) {
                suspect = true;
                break;
            }
            d = route_lon[i] - route_lon[j];
            if (d > ROUTE_NODE_MAX_JUMP_E7 || d < -ROUTE_NODE_MAX_JUMP_E7) {
                suspect = true;
            }
        }
        if (!suspect) {
            continue;
        }

        graph_node_t *node = get_node(&current_route[i]);
        if (node == NULL) {
            continue;   /* 取不到就保持原样, 交给坐标转换丢弃这个点 */
        }
        if (node->lat == route_lat[i] && node->lon == route_lon[i]) {
            continue;   /* 图上两个节点本来就隔这么远: 不是坏点 */
        }
        printf("[ROUTE] REPAIR idx=%d lat %d->%d lon %d->%d\n",
               i, (int)route_lat[i], (int)node->lat,
               (int)route_lon[i], (int)node->lon);
        route_lat[i] = node->lat;
        route_lon[i] = node->lon;
        fixed++;
    }

    if (fixed > 0) {
        printf("[ROUTE] REPAIR total=%d t=%u\n", fixed, (unsigned)lv_tick_get());
    }
}

/********************************************************
 * 把屏幕点 (px,py) 投影到路线第 i 段上, 结果写到 fx / fy
 ********************************************************/
static void map_route_project_seg(int i, int px, int py, double *fx, double *fy)
{
    double ax = route_points[i].x, ay = route_points[i].y;
    double bx = route_points[i + 1].x, by = route_points[i + 1].y;
    double dx = bx - ax, dy = by - ay;
    double len2 = dx * dx + dy * dy;
    double t = 0.0;

    if (len2 > 0.0) {
        t = ((px - ax) * dx + (py - ay) * dy) / len2;
        if (t < 0.0) {
            t = 0.0;
        } else if (t > 1.0) {
            t = 1.0;
        }
    }
    *fx = ax + t * dx;
    *fy = ay + t * dy;
}

/********************************************************
 * 找屏幕点 (px,py) 到路线折线上最近的那一段
 * 返回段下标 (valid-1 段), 找不到返回 -1; fx / fy 为投影点
 ********************************************************/
static int map_route_find_split(int valid, int px, int py, double *fx, double *fy)
{
    int best_i = -1;
    double best_d2 = 1e18;

    for (int i = 0; i < valid - 1; i++) {
        double cx, cy;
        map_route_project_seg(i, px, py, &cx, &cy);
        double ddx = px - cx, ddy = py - cy;
        double d2 = ddx * ddx + ddy * ddy;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_i = i;
            *fx = cx;
            *fy = cy;
        }
    }
    return best_i;
}

/********************************************************
 * 折线裁剪 (JLGPU int16 限制)
 *
 * JLGPU 的 path 坐标是 int16 定点: x_fix = (int16)(x * 8)
 * (lv_draw_jlgpu_vec.c: jlgpu_vec_append_point), 所以端点必须落在 ±4095px
 * 以内, 超了会回绕成反方向的点。一段"起点在屏幕内、终点在 4095px 外"的
 * 线因此会被画到完全不同的方向 —— 日志里珠海隧道那段就是
 *   seg 192: (251,435)->(4402,-1721)
 * 本该向右上出屏, 4402 回绕成 -3790 后画成向左上, 屏幕上看就是路线断了
 * 一小截, 还多出一条短短的错线。
 *
 * 这里把交给 lv_line 的折线裁到 ±ROUTE_DRAW_LIMIT 的框内:
 *   - 每个点都在框内, 不可能回绕;
 *   - 框远大于屏幕(1024x600), 屏幕内的几何和裁剪前完全一样 —— 这**不是**
 *     把屏幕外的点过滤掉, 路线该出屏还是正常出屏, 只是把出框的顶点换成
 *     线段与框边的交点;
 *   - 路线出框又回来时, 连接段沿框边走(框边远在屏幕外, GPU 本来就会把
 *     它裁掉), 不会在屏幕上补出一条直线。
 ********************************************************/
#define ROUTE_DRAW_LIMIT 4090.0f

/* Liang-Barsky: 求 a->b 落在 ±L 框内的参数区间 [t0,t1]。
 * 返回 false 表示这一段不用画(整个在框外, 或只碰到一个点)。 */
static bool map_route_seg_clip(lv_point_precise_t a, lv_point_precise_t b,
                               float *t0, float *t1)
{
    const float L = ROUTE_DRAW_LIMIT;
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float p[4] = { -dx, dx, -dy, dy };
    float q[4] = { a.x + L, L - a.x, a.y + L, L - a.y };
    float u0 = 0.0f;
    float u1 = 1.0f;

    for (int i = 0; i < 4; i++) {
        float r;

        if (p[i] == 0.0f) {
            if (q[i] < 0.0f) {
                return false;   /* 平行于这条边且在外侧 */
            }
            continue;
        }
        r = q[i] / p[i];
        if (p[i] < 0.0f) {
            if (r > u1) {
                return false;
            }
            if (r > u0) {
                u0 = r;
            }
        } else {
            if (r < u0) {
                return false;
            }
            if (r < u1) {
                u1 = r;
            }
        }
    }
    if (u1 <= u0) {
        return false;
    }
    *t0 = u0;
    *t1 = u1;
    return true;
}

/* 框边上的点 -> 周长参数 s∈[0,4): 0 上边, 1 右边, 2 下边, 3 左边 */
static float map_route_perim(lv_point_precise_t p)
{
    const float L = ROUTE_DRAW_LIMIT;

    if (p.x <= -L + 0.5f) {
        return 3.0f + (L - p.y) / (2.0f * L);
    }
    if (p.y >= L - 0.5f) {
        return 2.0f + (L - p.x) / (2.0f * L);
    }
    if (p.x >= L - 0.5f) {
        return 1.0f + (p.y + L) / (2.0f * L);
    }
    return (p.x + L) / (2.0f * L);
}

/* 周长参数 -> 框边上的点 */
static lv_point_precise_t map_route_perim_pt(float s)
{
    const float L = ROUTE_DRAW_LIMIT;
    lv_point_precise_t p;

    s -= 4.0f * floorf(s / 4.0f);
    if (s < 1.0f) {
        p.x = -L + s * 2.0f * L;
        p.y = -L;
    } else if (s < 2.0f) {
        p.x = L;
        p.y = -L + (s - 1.0f) * 2.0f * L;
    } else if (s < 3.0f) {
        p.x = L - (s - 2.0f) * 2.0f * L;
        p.y = L;
    } else {
        p.x = -L;
        p.y = L - (s - 3.0f) * 2.0f * L;
    }
    return p;
}

/* 把折线 src[0..n-1] 裁到 ±ROUTE_DRAW_LIMIT, 结果写进 dst(cap 个)。
 * 返回点数(0 表示整条都在框外, 这一帧不画)。 */
static int map_route_clip_poly(lv_point_precise_t *dst, int cap,
                               const lv_point_precise_t *src, int n)
{
    int out = 0;
    bool have_last = false;
    bool did_clip = false;   /* 有顶点落在 ±4090 框外, 这一段是被裁出来的 */
    lv_point_precise_t last = { 0.0f, 0.0f };

    if (dst == NULL || src == NULL || n <= 0 || cap <= 1) {
        return 0;
    }

    for (int i = 0; i + 1 < n; i++) {
        lv_point_precise_t a = src[i];
        lv_point_precise_t b = src[i + 1];
        lv_point_precise_t in_pt;
        lv_point_precise_t ex_pt;
        float t0, t1;

        if (!map_route_seg_clip(a, b, &t0, &t1)) {
            continue;   /* 整段都在框外: 画不到屏幕上, 直接跳过 */
        }
        if (t0 > 0.0f || t1 < 1.0f) {
            did_clip = true;
        }
        in_pt.x = a.x + (b.x - a.x) * t0;
        in_pt.y = a.y + (b.y - a.y) * t0;
        ex_pt.x = a.x + (b.x - a.x) * t1;
        ex_pt.y = a.y + (b.y - a.y) * t1;

        if (!have_last ||
            fabsf(in_pt.x - last.x) > 0.5f || fabsf(in_pt.y - last.y) > 0.5f) {
            if (have_last) {
                /* 中间有出框的部分: 沿框边走过去, 别在屏幕上补一条直线 */
                float sa = map_route_perim(last);
                float sb = map_route_perim(in_pt);
                float k;

                while (sb < sa) {
                    sb += 4.0f;
                }
                for (k = floorf(sa) + 1.0f; k < sb && out < cap; k += 1.0f) {
                    dst[out++] = map_route_perim_pt(k);
                }
            }
            if (out < cap) {
                dst[out++] = in_pt;
            }
        }
        if (out < cap) {
            dst[out++] = ex_pt;
        }
        last = ex_pt;
        have_last = true;
        if (out >= cap) {
            break;   /* 容量不够: 实际路线远小于上限, 这里只是防御 */
        }
    }

    /* 交点算出来的浮点值可能差最后一个 bit, 再夹一次保证在框内 */
    for (int i = 0; i < out; i++) {
        if (dst[i].x > ROUTE_DRAW_LIMIT) {
            dst[i].x = ROUTE_DRAW_LIMIT;
        } else if (dst[i].x < -ROUTE_DRAW_LIMIT) {
            dst[i].x = -ROUTE_DRAW_LIMIT;
        }
        if (dst[i].y > ROUTE_DRAW_LIMIT) {
            dst[i].y = ROUTE_DRAW_LIMIT;
        } else if (dst[i].y < -ROUTE_DRAW_LIMIT) {
            dst[i].y = -ROUTE_DRAW_LIMIT;
        }
    }

    /* 真的裁到了才打印: 顶点超出 JLGPU 的 int16 定点范围(±4095px) 会回绕成
     * 反方向的点, 屏幕上就是那一截路线不见了/画错方向。说明这里做了裁剪。 */
    if (did_clip) {
        static uint32_t clip_log_t;
        uint32_t now = lv_tick_get();

        if ((uint32_t)(now - clip_log_t) >= 5000u) {
            clip_log_t = now;
            printf("[路线] 有路线点超出 JLGPU 定点范围(±4090px), "
                   "已裁剪到框内再绘制, 避免线段画反方向\n");
        }
    }

    return out < 2 ? 0 : out;
}

/* 整条路线当蓝线画(没有分段点): 裁到框内再交给 lv_line。
 * 源用的是 route_points, 写进 route_points_todo —— 两个数组不能是同一个,
 * 裁剪只是"可能变长"(出框再进来时补框边上的点)。 */
static void map_route_apply_full(int valid)
{
    int cn = map_route_clip_poly(route_points_todo, ROUTE_MAX_POINT,
                                 route_points, valid);

    route_applied_split = -1;
    lv_line_set_points(route_line, route_points_todo, cn > 1 ? cn : 0);
    if (route_line_done != NULL) {
        lv_line_set_points(route_line_done, route_points_todo, 0);
    }
}

/********************************************************
 * 路线显示数据生成
 *
 * 从 route_lat/route_lon 重新算一遍屏幕坐标 + 已走/未走分段, 写进
 * route_points / route_points_done / route_points_todo 三个数组。
 *
 * apply = true : 更新类调用, 同时把这些数组交给 lv_line(会触发重绘);
 * apply = false: 只重算数组内容, 不碰任何 LVGL 对象。开画前
 *                (LV_EVENT_RENDER_START)用它, 保证 lv_line 真正读到的
 *                一定是刚算出来的一份, 不会读到运行期被改坏的旧数据。
 ********************************************************/
static void map_route_build_points(bool apply)
{
    if (route_line == NULL) {
        return;
    }
    if (current_route_count <= 0) {
        return;
    }

    int valid = 0;

    for (int i = 0; i < current_route_count; i++) {
        double lat = route_lat[i] / 10000000.0;
        double lon = route_lon[i] / 10000000.0;
        int x, y;

        bool ret = map_tiles_gps_to_screen(lat, lon, &x, &y);
        if (ret) {
            if (valid < ROUTE_MAX_POINT) {
                route_points[valid].x = x;
                route_points[valid].y = y;
                valid++;
            }
        }
    }

    if (valid <= 1) {
        return;
    }

    /* 无进度位置: 整条高德蓝 */
    if (!route_has_pos) {
        if (apply) {
            map_route_apply_full(valid);
        }
        return;
    }

    /* 有进度位置: 找当前屏幕位置到路线折线上的最近投影点 */
    int px, py;
    if (!map_tiles_gps_to_screen(route_cur_lat, route_cur_lon, &px, &py)) {
        /* 车标位置暂时转换不出来(地图正在切换): 整条蓝线, 灰线必须清掉,
         * 否则会留着上一次的已走段 */
        if (apply) {
            map_route_apply_full(valid);
        }
        return;
    }

    int split_idx = -1;
    double split_x = px, split_y = py;

    if (!apply) {
        /* 开画前重算: 不能改分段点。改动会让 done/todo 的点数和 lv_line
         * 手里的点数对不上, 多出来的尾巴会露出上一帧的旧点 —— 那才是飞线。
         * 所以只在上一帧选中的那一段上重新投影一次(地图在转, 投影点会跟着
         * 动几个像素), 分段点的推移等下一次 map_route_update 正常处理。 */
        split_idx = route_applied_split;
        if (split_idx >= 0 && split_idx < valid - 1) {
            map_route_project_seg(split_idx, px, py, &split_x, &split_y);
        } else {
            split_idx = -1;
        }
    } else {
        split_idx = map_route_find_split(valid, px, py, &split_x, &split_y);
    }

    if (split_idx < 0) {
        if (apply) {
            map_route_apply_full(valid);
        }
        return;
    }

    /* 已走过段: route_points[0..split_idx] + 投影点
     * 未走过段: 投影点 + route_points[split_idx+1 .. valid-1]
     * 两段都先裁到 ±ROUTE_DRAW_LIMIT 再交给 lv_line(见 map_route_clip_poly),
     * 否则超出 int16 定点的顶点会在 JLGPU 里回绕, 那一截路线画错方向。
     * 投影点是临时代进 route_points 里的, 用完立刻恢复: 这个数组下一帧
     * 还要当输入用, 不能被改动。 */
    lv_point_precise_t split_pt;
    split_pt.x = split_x;
    split_pt.y = split_y;

    int dn;
    int tn;

    if (split_idx + 1 < valid) {
        lv_point_precise_t saved = route_points[split_idx + 1];

        route_points[split_idx + 1] = split_pt;
        dn = map_route_clip_poly(route_points_done, ROUTE_MAX_POINT,
                                 route_points, split_idx + 2);
        route_points[split_idx + 1] = saved;
    } else {
        dn = map_route_clip_poly(route_points_done, ROUTE_MAX_POINT,
                                 route_points, split_idx + 1);
    }
    {
        lv_point_precise_t saved = route_points[split_idx];

        route_points[split_idx] = split_pt;
        tn = map_route_clip_poly(route_points_todo, ROUTE_MAX_POINT,
                                 route_points + split_idx, valid - split_idx);
        route_points[split_idx] = saved;
    }

    if (apply) {
        route_applied_split = split_idx;
        if (route_line_done != NULL) {
            lv_line_set_points(route_line_done, route_points_done, dn > 1 ? dn : 0);
        }
        lv_line_set_points(route_line, route_points_todo, tn > 1 ? tn : 0);
    }
}

/********************************************************
 * 路线更新显示
 * 有当前进度位置时: 已走过段灰显, 未走过段高德蓝
 ********************************************************/
void map_route_update(void)
{
    if (route_line == NULL || current_route_count <= 0) {
        return;
    }

    /* 先修掉被读坏的坐标, 后面的屏幕坐标转换/分段都用修好的值 */
    map_route_repair_coords();

    map_route_build_points(true);
}

/********************************************************
 * 开画前重算一遍点数组(由 map_route_render_guard 调用)
 *
 * lv_line 只在绘制时才去读这三个数组, 而 PSRAM 里的数组运行期会被偶发
 * 读坏(见 map_route_repair_coords / map_route_fix_line_pts)。这里在真正开画
 * 前用 route_lat/route_lon 把数组重算一遍, 让 lv_line 读到的永远是刚
 * 算出来的数据; 不调 lv_line_set_points, 也不生任何 LVGL 事件, 所以
 * 不会触发重绘, 不影响帧率。
 ********************************************************/
static void map_route_rebuild_points(void)
{
    if (route_line == NULL || current_route_count <= 0) {
        return;
    }
    map_route_repair_coords();
    map_route_build_points(false);
}

/********************************************************
 * 当前路线节点数
 ********************************************************/
int map_route_get_count(void)
{
    return current_route_count;
}

/********************************************************
 * 获取路线第 idx 个节点经纬度
 ********************************************************/
bool map_route_get_point(int idx, double *lat, double *lon)
{
    if (idx < 0 || idx >= current_route_count) {
        return false;
    }
    if (lat) {
        *lat = route_lat[idx] / 10000000.0;
    }
    if (lon) {
        *lon = route_lon[idx] / 10000000.0;
    }
    return true;
}

/********************************************************
 * 获取路线段 idx→idx+1 的路名 id 与长度(cm)
 * 在图中正向查找从 current_route[idx] 连到 current_route[idx+1] 的边
 ********************************************************/
bool map_route_get_segment(int idx, uint16_t *name_id, uint32_t *dist_cm)
{
    if (idx < 0 || idx + 1 >= current_route_count) {
        return false;
    }

    graph_node_id_t *a = &current_route[idx];
    graph_node_id_t *b = &current_route[idx + 1];

    graph_tile_t *tile = graph_tile_load(a->tile_x, a->tile_y);
    if (tile == NULL || a->node_id >= tile->node_count) {
        return false;
    }

    graph_node_t *node = &tile->nodes[a->node_id];
    for (uint32_t i = 0; i < node->edge_count; i++) {
        uint32_t ei = node->edge_start + i;
        if (ei >= tile->edge_count) {
            continue;
        }
        graph_edge_t *e = &tile->edges[ei];

        int16_t tx = e->target_tile_x;
        int16_t ty = e->target_tile_y;
        if (tx == 0 && ty == 0) {
            tx = a->tile_x;
            ty = a->tile_y;
        }
        if (tx == b->tile_x && ty == b->tile_y &&
            e->target_node == b->node_id) {
            if (name_id) {
                *name_id = e->name_id;
            }
            if (dist_cm) {
                *dist_cm = e->distance;
            }
            return true;
        }
    }
    return false;
}
