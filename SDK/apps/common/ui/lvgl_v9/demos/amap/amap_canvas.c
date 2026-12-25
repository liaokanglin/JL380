#define BOOL_DEFINE_CONFLICT       // GPS驱动通过cpu.h定义bool，与LVGL的stdbool.h冲突
#include "lvgl_v9_lib_config.h"
//*********MY INCLUDE*********//
#include "amap_canvas.h"
#if LV_USE_DEMO_AMAP
#if AMAP_USE_CANVAS
#include "list.h"
#include "awk.h"
#include "fs/fs.h"
#include "generic/printf.h"
#include "awk_map.h"
#include "awk_defines.h"
#include "awk_map_defines.h"
#include "awk_navi_defines.h"
#include "awk_navi.h"
#include "string.h"
#include "os/os_api.h"
#include "asm/psram_api.h"
/* 真实 GPS 接收机驱动（NMEA / UART DMA），和 demos/map 下定位按钮用的是同一份。
 * 依赖 cpu.h 里的 bool，已在文件第一行用 BOOL_DEFINE_CONFLICT 屏蔽。 */
#include "gps_driver.h"
// ==================== 可调配置（集中在此，方便开关） ====================

// ---- 屏幕尺寸 ----
#define LCD_W 1024//840  // 可选 1024
#define LCD_H 600//480   // 可选 600
// 以下两个缓存在挪动地图时会持续占用，目前加起来是3M，满了不再增加
// 除此以外freetype 字形位图缓存（在 PSRAM，LV_FREETYPE_BITMAP_FROM_PSRAM=1）	每字体 512 字形 × 最多 8 个字号	每出现一个新汉字就涨	每字体 512 条
#define AMAP_TILE_MEM_CACHE_KB      2048    // 瓦片内存缓存（KB），0 = 关闭
#define AMAP_POI_TILE_MEM_CACHE_KB  1024    // POI 瓦片内存缓存（KB），0 = 关闭
// ---- 网络适配器：导航的在线申请 / 在线激活都要用它发 HTTP 请求 ----
// 固定编进来，别跟着下面的开关一起关：关掉后 send/cancel 会退化成空实现，
// 导航发起的在线请求会直接失败（返回 0，回调永不触发）。
#define AMAP_NET_EN 1
// ---- 在线激活 license：1=联网激活 / 0=离线本地校验 ----
#define GET_LICENSE 0
// ---- 开机连通性自测：1=跑一次 test_baidu_http 后返回（不建图）/ 0=关闭 ----
#define AMAP_NET_TEST_EN 0
// ---- 开机是否等 WiFi 拿到 IP：1=等 / 0=不等 ----
// 导航要联网，默认开机等一下；若热点慢或常年离线，置 0 可让 UI 立刻起来。
#define AMAP_WIFI_WAIT_EN 1
// 等 WiFi 拿到 IP 的最长时间（ms）。超时就不等了，避免热点连不上时死等卡住 UI。
#define AMAP_WIFI_WAIT_TIMEOUT_MS 30000
#if AMAP_NET_EN
/* 注意本 SDK 的头文件路径：http_cli.h 在 interface/net/http/ 下，
 * wifi_connect.h 在 interface/net/wireless/ 下（没有 interface/net/wifi/ 这个目录）。
 * 包含根是 interface/net/ 与 interface/net/wireless/，见 apps/watch/include_dir.mk。 */
#include "http/http_cli.h"
#include "wireless/wifi_connect.h"
/* 本板 STA 由外挂 AIC8800D40 模组驱动，DHCP 是否拿到 IP 要查这个接口，
 * 而不是 JL 内置状态机的 get_wifi_sta_connect_state()（见 AMAP_USE_TILE_DEMO 里的说明）。
 * 头文件在 interface/net/wireless/aic8800/include/inc/，该目录已在 include 路径里。 */
#include "netif_port.h"
#endif

// ---- 路名/POI 文字字体 ----
// 1 = 用 SD 卡 ttf（freetype，完整字库）；0 = 内置 CJK 字体（仅 1338 常用字）
#define AMAP_USE_FREETYPE_FONT   1
#define AMAP_FREETYPE_FONT_PATH  "storage/res_nor_mode/C/lvgl/font.ttf"//"storage/sd1/C/font.ttf"
#define AMAP_FREETYPE_FONT_SIZE  16
#define AMAP_FT_FONT_CACHE_MAX   8   // freetype 字体缓存条目数（仅 AMAP_USE_FREETYPE_FONT=1 生效）

// ---- 调试打印：1=打印 / 0=关闭（由 AMAP_OPEN_INFO 控制） ----
#if AMAP_OPEN_INFO
#define OPEN_INFO 1
#define INFO_PRINTF(...)    printf(__VA_ARGS__)
#else
#define OPEN_INFO 0
#define INFO_PRINTF(...)
#endif

// 请按剩余 PSRAM 调节（建议 4~16，至少 ≥1）

// ---- 挪对象位置的快路径 ----
// 1 = 不走 lv_obj_set_pos 的样式机制（见 amap_obj_move_fast 的说明），0 = 原路径。
// 覆盖文字 label / 瓦片画布 / POI 图标三者。出问题就翻成 0 重编一次对照，
// 也可以从命令行 -DAMAP_POS_FASTPATH=0 覆盖。
#ifndef AMAP_POS_FASTPATH
#define AMAP_POS_FASTPATH 1
#endif

// ---- 对象池大小（每帧最大瓦片/POI/文字数量） ----
#define AMAP_MAX_TEXT_LABEL 128
#define AMAP_POI_MAX 128
#define AMAP_POLY_MAX 4     // 每帧最大折线数（导航只有底图线 + 主线）

// ---- 导航路线线宽（单位：像素，就是屏幕上实际画出来的宽度） ----
// 这几个宏在 nav_cb() 里填进 awk_navi_view_config_t，SDK 的规则是：
//   border_width > 0：先画一条 line_width + 2*border_width 的描边线，再压一条 line_width 的填充线
//   border_width <= 0：描边那趟整个跳过（SDK 内部打日志返回），屏幕上只剩 line_width 宽
// 想要高德那种"蓝线 + 白边"，把 BORDER_W 设成 1~2、BORDER_C 设成白色；
// 注意描边会让实际总宽变成 LINE_W + 2*BORDER_W。
#define AMAP_ROUTE_LINE_W        4              // 主线填充线宽
#define AMAP_ROUTE_LINE_BORDER_W 0              // 主线描边线宽（0 = 不要描边）
#define AMAP_ROUTE_LINE_BORDER_C 0xffffffff     // 主线描边颜色（仅 BORDER_W > 0 时生效）
#define AMAP_ROUTE_BACK_LINE_W   5              // 备选路线线宽

// ---- 导航 GPS 模拟 ----
// 本 demo 没有真实定位。开 1 之后，规划出的路线点序列会被定时喂给
// awk_navi_update_location()，车沿路线按固定车速往前走：走过的路段按 focus_marker
// 置灰、地图视角跟着挪。0 = 关闭，退回原来的"拿路线起点当当前位置，只喂一次"。
//
// 推进按**距离**而不是按点索引：高德路线点的疏密很不均匀（直道几十米一个点，
// 拐角为了贴合路形几米一个点），按点推进会让车在拐角处"扎堆转角度"。
//
// 车速按**真实流逝时间**算：每次回调用 get_system_ms() 量出距上次的真实间隔 dt，
// 走 SPEED*dt 米。因为每次回调都要跑一遍 awk_map_do_render()（矢量化渲染，
// 几百 ms），回调周期由渲染耗时决定，和 INTERVAL 没关系 —— 早先按
// INTERVAL*SPEED 算，渲染拖慢多少倍，实际车速就慢多少倍。
// 现在 INTERVAL 只决定"多久刷一次画面"，SPEED 就是真实车速（米/秒）。
#define AMAP_NAVI_GPS_SIM_EN        1
#define AMAP_NAVI_GPS_SIM_INTERVAL  50    // 刷新间隔（ms）；渲染本身就要几百 ms，再小没意义
#define AMAP_NAVI_GPS_SIM_SPEED     8.0   // 模拟车速（米/秒），嫌慢就调大
#define AMAP_NAVI_GPS_SIM_MAX_DIST  80.0   // 单帧最多推进距离（米）：卡顿久了别一口气快进过整段路
#define AMAP_NAVI_GPS_SIM_LOOKAHEAD 10.0    // 朝向前瞻距离（米）；越大拐弯越平顺、入弯越早
#define AMAP_NAVI_GPS_SIM_HEAD_ALPHA 0.35   // 朝向低通系数（0~1）；越小越平滑、跟随越慢
#define AMAP_NAVI_GPS_SIM_MIN_DIST  0.5     // 相邻点去重阈值（米），去掉 step 首尾的重复点

// ---- 真实 GPS 定位按钮 ----
// 点按钮后打开 GPS 接收机，按要求轮询 NMEA；拿到有效定位就居中并在地图上打点。
#define AMAP_GPS_LOCATE_TIMEOUT_MS  15000   // 定位超时（ms），超时给提示并停掉轮询
#define AMAP_GPS_POLL_INTERVAL_MS   200     // 轮询间隔（ms）
// GPS 收到的是 WGS-84，高德底图/路线是 GCJ-02（火星坐标/mgs）。1 = 用 SDK 的
// awk_map_wgs84_to_mgs() 换算后再交给 SDK；国内不换算会整体偏几百米。
// 如果手上的 GPS 模组本身已经输出 GCJ-02（部分车规模组可配置），这里要改成 0，
// 否则会被再换算一次，同样会偏。
#define AMAP_GPS_WGS84_TO_GCJ02     1

// ---- 右上角导航信息卡 ----
// 1 = 导航时在右上角显示：剩余距离/时间、当前道路、下一步动作、车速。
// 数据来自 SDK 的 info 回调（awk_navi_guide_info_t），不依赖 show_ui_elements
// 那套自带 UI（那套要图标素材，本 demo 没有）。
#define AMAP_NAVI_INFO_PANEL_EN      1
#define AMAP_NAVI_INFO_TIME_FROM_SIM 1     // 1 = 剩余时间按 剩余距离/模拟车速 算；0 = 用高德给的 route_remain_time
#define AMAP_NAVI_INFO_PANEL_W       300    // 卡片宽度（像素）
#define AMAP_NAVI_INFO_PANEL_X       -16    // 距屏幕右边缘（负值 = 往左偏）
#define AMAP_NAVI_INFO_PANEL_Y       16     // 距屏幕顶边缘
#define AMAP_NAVI_INFO_REFRESH_MS    500    // 卡片刷新周期（ms）


// ---- 锁车态：把车标钉在视图中心 ----
// 屏幕上的 "C" 按钮（在导航按钮 "N" 正上方）可以在锁车态 / 普通态之间随时切；
// 下面的宏只决定**导航刚开始时的初始状态**。
// 锁车态 = AWK_NAVI_SHOW_MODE_CAR_POSITION_LOCKED，具体做了三件事：
//   1) 地图中心点压在车标经纬度上（每次定位都重新居中）
//   2) 地图 view 的锚点设成 (0.5, 0.5) —— 锚点决定"中心点经纬度落在屏幕哪个位置"，
//      0.5/0.5 就是正中心，车标因此钉在屏幕正中
//   3) 缩放级别用 view_config.locked_zoom_level
// 普通态就退回原来的行为：地图不跟着车走，得自己拖。
//
// ⚠️ 锁车态下用户拖地图会被下一次定位拽回来，这是预期行为（真实导航也这样）；
//    想自由拖动先点 "C" 解锁。
#define AMAP_NAVI_LOCK_CAR_CENTER  1

// 兜底：SDK 的锁车态在某些数据路径下可能不会自动重新居中（比如喂的定位没走
// 导航内部的数据生成器）。开 1 就在 GPS 模拟的每一步里自己调一次
// awk_map_set_center()，把地图中心硬拽到当前车标位置。
// 只有在 1) 已经开了锁车态、2) 车标却还是不跟随时，才需要打开。
#define AMAP_NAVI_CENTER_MANUAL_EN 0

// ---- 地图缩放等级 ----
// 离线包最高 16 级；17/18 复用 16 级数据放大渲染（所有瓦片统一画进整屏画布）。
// AMAP_MAP_ZOOM_LEVEL     : 建图时的初始级别（普通态，不锁车）
// AMAP_LOCKED_ZOOM_LEVEL  : 锁车态的级别（每次定位重新设一遍，导航常用 16~18）
#define AMAP_MAP_ZOOM_LEVEL        19
#define AMAP_LOCKED_ZOOM_LEVEL     19

// 缩放按钮（+ / -）每次点击的步长和范围。SDK 支持 3~20 级；离线包缺某一级时
// SDK 会向下找最近的可用级别放大，所以级数不连续也能画。若离线包最低只到 14 级，
// 把 MIN 改成 14，免得缩到没数据的级别后整屏只剩底色。
#define AMAP_ZOOM_LEVEL_STEP       1.0f
#define AMAP_ZOOM_LEVEL_MIN        15
#define AMAP_ZOOM_LEVEL_MAX        20

// ---- SVG 瓦片渲染后端 ----
// FlatBuffer 瓦片 -> 直接构造 LVGL SVG DOM -> jlgpu 矢量渲染（awk_render_svg_bitmap_adapter2）

// ---- 文件读取中转 buffer 大小（SD DMA 先读到内部 SRAM 中转，再 memcpy 到 PSRAM） ----
#define AMAP_READ_STAGE_SIZE 512

// ---- SVG 瓦片尺寸（svg_op 模式） ----
#define SVG_TILE_W 256
#define SVG_TILE_H 256

// ==================== 拖动时延迟渲染（松手才渲染） ====================
// 1 = 按下和拖动期间都不调 awk_map_do_render()，只把已经渲染好的内容跟着手指
//     整体平移；松手后才真正渲染一帧。省掉每次触摸的 SDK 排版 + 瓦片光栅化，
//     手指按下时不用先等一整帧渲染，拖动时每次 PRESSING 只剩一次整屏 blit。
//     新露出的屏幕边缘暂时是地图底色，松手渲染后补齐。
// 0 = 原来的行为：PRESSED / PRESSING / RELEASED 每个事件都渲一帧。
//
// 实现：activate_on_success 里建一个铺满屏幕的透明容器 s_map_root，所有地图对象
// （瓦片画布 / POI 图标 / 文字 label / 折线画布）都挂到它下面（amap_map_parent()）。
// 拖动时只改这个容器自己的位置，子对象整体跟着走；松手时先把容器归零再渲染，
// 避免新画的坐标再叠上拖动偏移。
//   ~/.syncheck.sh -DAMAP_DRAG_DEFER_RENDER=0 amap_canvas.c
#ifndef AMAP_DRAG_DEFER_RENDER
#define AMAP_DRAG_DEFER_RENDER 1
#endif

// ==================== 整屏地图画布（所有瓦片共用一个绘制目标） ====================
// 所有缩放级别都画进同一块 1024x600 的 RGB565 画布（≈1.2MB PSRAM，首次有瓦片
// 回调时才分配），不存在第二块大缓冲。
//
// 高德 SDK 的回调形态：
//   - 16 级及以下、正北朝上：area 是整张 256x256 瓦片，view_box 为 0；
//   - 分数级缩放（如 16.5 级）：area 是整张瓦片按比例放大/缩小后的屏幕矩形；
//   - >16 级：SDK 复用最高级别瓦片，一张源瓦片被切成 2^diff × 2^diff 个 256x256
//     的屏幕格子，每个格子回调一次，bitmap.view_box 是该格子对应源瓦片里的子矩形；
//   - 车头朝上：SDK 只转了瓦片位置，内容要渲染侧转。
//
// 这些情况统一按 view_box 反算缩放比和落点，每个源瓦片一帧只真正渲染一次
// （其余格子按落点去重）。
//
// 画布不是每帧整屏重画：回调里只记录每张源瓦片的落点和一份载荷拷贝，落笔推迟到
// commit。commit 时如果发现本帧所有瓦片相对上一帧只是整体平移（集合不变、位移一致），
// 就把画布像素整体 memmove，只重画新露出来的两条边；画面完全没变时一个像素都不动。
// 缩放、瓦片进出、底色变化时回退整屏重画。见 amap_map_commit。

//****************************//
#if CONFIG_LV9_ENABLE

#include "lvgl.h"
#include "misc/lv_async.h"

// 标准头必须在下面定义 AMAP_MALLOC 等宏之前包含，避免宏污染库函数的声明。
#include <string.h> // 字符串操作函数
#include <math.h> // 数学函数
#include <stdlib.h> // malloc/realloc/free/qsort/strtod
extern void *malloc_psram(size_t size);
extern void *realloc_psram(void *pv, size_t size);
extern void free_psram(void *ptr);

static void *amap_malloc(size_t size)
{
    return LVGL_V9_PSRAM_ENABLE ? malloc_psram(size) : malloc(size);
}

static void *amap_realloc(void *p, size_t size)
{
    return LVGL_V9_PSRAM_ENABLE ? realloc_psram(p, size) : realloc(p, size);
}

static void amap_free(void *p)
{
    if (LVGL_V9_PSRAM_ENABLE) {
        free_psram(p);
    } else {
        free(p);
    }
}

extern void psram_heap_stats(void);
/**
 * @brief 文件扫描信息
 */
// 全局变量保存 mapId
static uint32_t mapId = 0;
static awk_context_t context;
static int i2590 = 1;
static int disp_hor = 1024;//840;
static int disp_ver = 600;//480;
static int map_hor = 1024;//840;
static int map_ver = 600;//480;

/* ==================== 拖动时延迟渲染：父容器与状态 ====================
 * 所有地图对象都挂在 s_map_root 下，拖动时只挪这一个对象，子对象整体跟手。
 * 容器在 activate_on_success 里创建；没建好之前 amap_map_parent() 退回屏幕，
 * 保证创建顺序不受影响。 */
#if AMAP_DRAG_DEFER_RENDER
static lv_obj_t *s_map_root = NULL;     /* 地图对象父容器（铺满屏幕，透明） */
static bool s_drag_deferring = false;   /* true = 手指按住拖动中，暂停真实渲染 */
static lv_point_t s_drag_last;          /* 上一次 PRESSING 的触点，算增量用 */
/* 容器相对 (0,0) 的累计偏移。不能拿 lv_obj_get_x/y() 累加：那两个读的是
 * obj->coords，要等下一次布局更新才生效；一帧渲染比输入周期长时，两次 PRESSING
 * 之间可能没跑过布局，读到的还是旧值，增量会丢。松手时同理，靠它判断要不要归零。 */
static lv_point_t s_drag_off;
#endif

/* 地图对象的父对象。宏关掉时就是屏幕，行为和原来完全一致。 */
static lv_obj_t *amap_map_parent(void)
{
#if AMAP_DRAG_DEFER_RENDER
    if (s_map_root != NULL) {
        return s_map_root;
    }
#endif
    return lv_scr_act();
}

/* 拖动中是否在延迟渲染。周期性的渲染（GPS 模拟）靠它避让，
 * 否则会在拖动过程中把整屏重画，拖动平移的画面就被冲掉了。 */
static bool amap_drag_is_deferring(void)
{
#if AMAP_DRAG_DEFER_RENDER
    return s_drag_deferring;
#else
    return false;
#endif
}

#if AMAP_DRAG_DEFER_RENDER
/* 建地图对象父容器。必须在第一次渲染（第一次创建瓦片画布）之前调用。
 * 容器和屏幕一样大、放在 (0,0)，且去掉全部样式（无底色/边框/padding），
 * 子对象坐标因此和原来直接用屏幕坐标时完全一致。
 * 去掉 CLICKABLE 让触摸事件照旧冒到屏幕（touch_cb 挂在屏幕上）。 */
static void amap_map_root_create(void)
{
    if (s_map_root != NULL) {
        return;
    }
    s_map_root = lv_obj_create(lv_scr_act());
    if (s_map_root == NULL) {
        return;
    }
    lv_obj_remove_style_all(s_map_root);
    lv_obj_set_size(s_map_root, map_hor, map_ver);
    lv_obj_set_pos(s_map_root, 0, 0);
    lv_obj_remove_flag(s_map_root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(s_map_root, LV_OBJ_FLAG_SCROLLABLE);
    INFO_PRINTF("map root created: %dx%d\n", map_hor, map_ver);
}
#endif

// 网络请求追踪结构（网络适配器 send/cancel 用：导航在线申请、在线激活、连通性测试共用）
#if AMAP_NET_EN
typedef struct _network_request_t {
    uint64_t id;                                    // 请求唯一ID
    httpcli_ctx *http_ctx;                          // HTTP客户端上下文
    awk_http_response_callback_t *callback;         // 高德SDK回调接口
    awk_http_response_t response;                   // 响应数据结构
    awk_http_buffer_t resp_body_buf;                // 响应body缓冲区
    uint8_t *resp_body_data;                        // 响应body数据
    int thread_pid;                                 // 工作线程PID
    volatile bool cancelled;                        // 取消标记
    struct list_head list;                          // 链表节点
} network_request_t;
static LIST_HEAD(g_network_list);     // 活跃请求链表
static uint64_t g_next_request_id = 1; // 请求ID自增计数器
#endif // AMAP_NET_EN

// ==================== PSRAM 内存适配 ====================
// 本平台 SRAM 紧张，地图相关大块内存放 PSRAM（参考 map/graph_tile.c）。
// malloc_psram/realloc_psram/free_psram 由系统提供（interface/system/malloc.h），
// 无 calloc_psram，calloc 用 malloc_psram + memset 实现。
// 具体走 PSRAM 还是标准堆由应用层 LVGL_V9_PSRAM_ENABLE 在运行期决定。
#define AMAP_MALLOC(sz)     amap_malloc(sz)
#define AMAP_REALLOC(p, sz) amap_realloc(p, sz)
#define AMAP_FREE(p)        amap_free(p)

extern uint32_t get_system_ms(void);  // 系统毫秒计时（perf_counter）

/* ==================== 分阶段耗时统计 ==================== */
/* AMAP_PERF_STAT_EN: 1 = 打开, 0 = 全部编译掉（调用点退化成空语句, 零开销）。
 * 每帧在 awk_map_do_render() 返回后打印一次, 格式：
 *   passes=1 tiles=20 layers=20 paths=812(243KB d) text=96 poi=19
 *   build=218ms(pl=63ms)  vec=412ms  flush=180ms  refr=142ms   -> sum=952ms
 *   text=237ms  measure=1ms(422 calls, 422 hit/0 miss)  poi=21ms  -> cb=258ms
 *   pool: hit=12 miss=3
 *   tile hit path: hash=..ms  hitmove=..ms
 *   sdk=692ms
 *   total=2596ms
 *
 * ！！注意：上面这组数字是早期版本留下的, 已不代表当前性能, 只当作格式示例看。
 *          实测当前纯平移帧（瓦片全部复用上一帧像素）是 total≈139ms, 其中
 *          sdk=84ms / refr=41ms / cb=14ms, build 和 vec 都是 0。
 *
 * 各项口径：
 *   total   整个 awk_map_do_render() 的耗时（含 begin/commit 两个回调）
 *   build   amap_fbs_build_render_list：FlatBuffer -> 渲染对象链表
 *           （含解析 d 字节流、建 lv_vector_path_t、建渲染对象）
 *   pl      build 里 amap_fbs_append_path 那一段（解析 d 字节流进矢量路径）。
 *           嵌在 build 内, 所以是 build 的子项, 不参与 sum。
 *   vec     lv_draw_svg_render + lv_draw_vector。注意 lv_draw_vector 只是把绘制
 *           任务挂进 layer, 它不阻塞；真正的 GPU 派发和等待在 flush 里。
 *   flush   lv_canvas_finish_layer：派发绘制任务 + 阻塞等 GPU 光栅化画完。
 *           这是实际吃 GPU 时间的地方, 之前被算进 sdk 残差里。
 *   render_del  lv_svg_render_delete：拆本帧建的渲染对象链表
 *   refr    commit_drawing 里的 lv_refr_now
 *   text    awk_render_draw_text_adapter。命中文字池的槽位时这里几乎只剩挪位置,
 *           真正贵的是未命中的那些 —— 见下面 text pool 一行。
 *   measure awk_render_measure_text_adapter；括号里是文字尺寸缓存的 调用/命中/未命中
 *   poi     awk_render_bitmap_adapter
 *   sdk     total 减去以上全部回调, 即高德 SDK 自身的瓦片查找/命中测试/文字避让排版
 *   tiles   dedup / render / rcache_hit（一并打印它们的 hash 耗时）：
 *           dedup = 同一张源瓦片一帧里被拆成多个格子回调、按落点并掉的次数；
 *           render = 真正提交给 GPU 光栅化的瓦片数 —— 这才是"拖动一帧实际画了
 *           几张瓦片"的直接读数；rcache_hit = 渲染链表缓存的跨帧命中次数
 *           （命中就不用再建一遍渲染对象链表, 也不用拷 payload）。
 *           hash = 每帧对整块瓦片 buffer 做内容 hash 的累计耗时。这几项以前没计时,
 *           全算进 sdk 了。
 *   text pool  文字标签池命中/未命中数, live = 本帧画了几个 label。
 *           命中 = 这个地名用的还是上一帧那个 label 对象, 内容没变, 只挪位置;
 *           未命中 = 真调了 lv_label_set_text, 这个 label 本帧要重排一次文字。
 *           miss 才是 text / refr 两项的来源 —— 想让这两项降下来, 看的是 miss 的绝对值,
 *           而不是 live。
 *
 * 历史口径：这条链原本是 build(建 DOM) + rend(lv_svg_render_create 走一遍 DOM) +
 *           domdel(lv_svg_node_delete 整棵删) 三段, 实测 206+265+172 = 643ms, 占整帧
 *           24%。改成直连之后三段合成一个 build。要跟旧数据对比时记住这一点。
 *
 * 计数口径：tiles = draw_svg_bitmap 调用次数, layers = 处理过的 SVGLayer 数,
 *           paths = 本帧建的 path 数, (243KB d) = 这些路径的 d 字节总数,
 *           text/poi = 本帧 label / POI 图标数, passes = 本次报告累计的帧数。
 *
 * 注意：get_system_ms 的粒度是 1ms, 单项耗时低于 1ms 时读数会在 0/1 之间跳。
 *       sdk 是 total 减出来的残差, 单帧噪声可以到几百 ms —— 比较两次改动时
 *       必须用 AMAP_PERF_AVG_N > 1 看多帧平均, 单帧数字不可比。 */
#ifndef AMAP_PERF_STAT_EN
#define AMAP_PERF_STAT_EN 1
#endif

/* 打印前累计多少帧取平均。1 = 每帧打一条(原始格式)。
 *
 * 单帧样本不可比：同一份瓦片内容（tiles=20 layers=20）实测 vec 在 333 / 412 / 998ms
 * 之间飘，sdk 残差在 692~2530ms 之间飘，离散度比要测的改动本身还大。判断"某次改动
 * 到底有没有用"时把它调大（32 帧能把标准误差压到单帧的 1/sqrt(32) ≈ 1/5.7，total
 * 那行还会附带 min/max）。代价是要等够帧数才出第一条：稳态下每帧约 2.4s。
 *
 * 注意：第一条报告里可能混进开机后的第一帧（实测 total 6509ms，是冷帧，measure
 * 会显示大量 miss），看 min/max 就能认出来 —— 从第二条开始才是纯稳态。 */
#ifndef AMAP_PERF_AVG_N
#define AMAP_PERF_AVG_N 1
#endif

/* 这三个按帧复位的计数器定义在文件后面（对象池那一节），这里先声明。
 * 它们同时也是各 adapter 自己的计数，报告里直接复用，不再单独维护一份。 */
extern int text_label_count;    /* 本帧 label 数 */
extern int poi_mapi;            /* 本帧 POI 图标数 */
static uint32_t s_map_cb_cnt;   /* 本帧 draw_svg_bitmap 回调次数（= 瓦片格子数） */

#if AMAP_PERF_STAT_EN
typedef struct {
    uint32_t build, vec, refr;              /* 三个大阶段 */
    uint32_t flush, render_del;             /* vec 之后的 GPU 派发等待 / 拆渲染对象链表 */
    uint32_t text, measure, poi;            /* 回调桶 */
    uint32_t measure_calls, measure_hit, measure_miss;
    uint32_t total, sdk;
    uint32_t passes, layers;
    uint32_t tiles, text_cnt, poi_cnt;      /* 从各 adapter 的计数器抄过来, 便于统一累加 */
    uint32_t build_pl;                      /* build 里 amap_fbs_append_path 那一段 */
    uint32_t paths, pbytes;                 /* 本帧建的 path 数 / 其 d 字节总数 */
    uint32_t tile_dedup, tile_render;       /* 同瓦片重复回调被并掉的格子数 / 真正重画的瓦片数 */
    uint32_t text_hit, text_miss;           /* 文字标签池命中/未命中 */
    uint32_t text_fast, poi_fast;           /* 走位置快路径的对象数（AMAP_POS_FASTPATH 时） */
    /* 瓦片绘制路径的拆解。这两项以前没计时，全落进 sdk 残差里，
     * 所以"84ms 里多少是高德 SDK、多少是我们自己"一直分不出来。 */
    uint32_t thash;                         /* 每帧对整块瓦片 buffer 做内容 hash */
    uint32_t rcache_hit;                    /* 渲染链表缓存命中次数 */
} amap_perf_t;

static amap_perf_t g_perf;                  /* 当前帧 */
static amap_perf_t g_perf_acc;              /* 多帧累加, 满 AMAP_PERF_AVG_N 帧打印并清零 */
static uint32_t g_perf_frames;
static uint32_t g_perf_total_min = 0xFFFFFFFFu;
static uint32_t g_perf_total_max;
static uint32_t g_perf_t0;          /* 计时起点, 各计时点顺序执行不嵌套 */
static uint32_t g_perf_t0_sub;      /* build_pl 专用, 它嵌在 build 里面, 不能共用 g_perf_t0 */
static uint32_t g_perf_frame_t0;    /* 整帧起点, 在 awk_map_do_render() 之前打 */

/* 注意：这几个宏共用同一个 g_perf_t0, 因此 T0/ADD 之间不能嵌套。
 * 当前所有计时点都是顺序的（draw_text 里只 INC 计数, 不再 T0）, 满足这个前提。 */
#define AMAP_PERF_T0()      do { g_perf_t0 = get_system_ms(); } while (0)
#define AMAP_PERF_ADD(f)    do { g_perf.f += get_system_ms() - g_perf_t0; } while (0)
#define AMAP_PERF_INC(f)    do { g_perf.f++; } while (0)
#define AMAP_PERF_ADDV(f, v) do { g_perf.f += (uint32_t)(v); } while (0)

/* 嵌在别的计时窗口里用的独立计时器（如 build_pl 嵌在 build 内）。
 * 用它就不会踩掉外层的 g_perf_t0。 */
#define AMAP_PERF_T0_SUB()   do { g_perf_t0_sub = get_system_ms(); } while (0)
#define AMAP_PERF_ADD_SUB(f) do { g_perf.f += get_system_ms() - g_perf_t0_sub; } while (0)

/* 每帧开始清空计数器。由 begin_drawing 调用, 早于本帧所有回调。 */
static void amap_perf_frame_reset(void)
{
    memset(&g_perf, 0, sizeof(g_perf));
    g_perf.passes = 1;
}

/* awk_map_do_render() 之前调用 */
static void amap_perf_frame_start(void)
{
    g_perf_frame_t0 = get_system_ms();
}

#define AMAP_PERF_FIELD(f)  (g_perf_acc.f += g_perf.f)

/* awk_map_do_render() 之后调用：算 total/sdk, 累加, 满 N 帧打印 */
static void amap_perf_frame_end(void)
{
    if (g_perf.passes == 0) {
        return;     /* 本帧没走 begin_drawing, 没有可报的数据 */
    }

    /* 各 adapter 的计数器只在 begin_drawing 里清零, 这里读到的就是本帧的值 */
    g_perf.tiles    = s_map_cb_cnt;
    g_perf.text_cnt = (uint32_t)text_label_count;
    g_perf.poi_cnt  = (uint32_t)poi_mapi;

    g_perf.total = get_system_ms() - g_perf_frame_t0;
    {
        /* 这里列的都是本文件自己的开销, 剩下的才是高德 SDK 的账。
         * thash 必须算进来 —— 它是瓦片绘制路径的耗时, 漏掉的话
         * 会既单独打一行、又留在 sdk 残差里, 同一笔账报两遍。 */
        uint32_t accounted = g_perf.build + g_perf.vec + g_perf.refr
                             + g_perf.flush + g_perf.render_del
                             + g_perf.thash
                             + g_perf.text + g_perf.measure + g_perf.poi;
        g_perf.sdk = (g_perf.total > accounted) ? (g_perf.total - accounted) : 0;
    }

    if (g_perf.total < g_perf_total_min) {
        g_perf_total_min = g_perf.total;
    }
    if (g_perf.total > g_perf_total_max) {
        g_perf_total_max = g_perf.total;
    }

    AMAP_PERF_FIELD(build);
    AMAP_PERF_FIELD(vec);
    AMAP_PERF_FIELD(flush);
    AMAP_PERF_FIELD(render_del);
    AMAP_PERF_FIELD(refr);
    AMAP_PERF_FIELD(text);
    AMAP_PERF_FIELD(measure);
    AMAP_PERF_FIELD(poi);
    AMAP_PERF_FIELD(measure_calls);
    AMAP_PERF_FIELD(measure_hit);
    AMAP_PERF_FIELD(measure_miss);
    AMAP_PERF_FIELD(total);
    AMAP_PERF_FIELD(sdk);
    AMAP_PERF_FIELD(passes);
    AMAP_PERF_FIELD(layers);
    AMAP_PERF_FIELD(tiles);
    AMAP_PERF_FIELD(text_cnt);
    AMAP_PERF_FIELD(poi_cnt);
    AMAP_PERF_FIELD(build_pl);
    AMAP_PERF_FIELD(paths);
    AMAP_PERF_FIELD(pbytes);
    AMAP_PERF_FIELD(tile_dedup);
    AMAP_PERF_FIELD(tile_render);
    AMAP_PERF_FIELD(text_hit);
    AMAP_PERF_FIELD(text_miss);
    AMAP_PERF_FIELD(text_fast);
    AMAP_PERF_FIELD(poi_fast);
    AMAP_PERF_FIELD(thash);
    AMAP_PERF_FIELD(rcache_hit);
    g_perf_frames++;

    if (g_perf_frames < AMAP_PERF_AVG_N) {
        g_perf.passes = 0;      /* 还没凑够帧数, 等下一次 */
        return;
    }

    {
        uint32_t n   = g_perf_frames;
        uint32_t sum = g_perf_acc.build + g_perf_acc.vec + g_perf_acc.flush
                       + g_perf_acc.refr + g_perf_acc.render_del;
        uint32_t cb  = g_perf_acc.text + g_perf_acc.measure + g_perf_acc.poi;

        printf("passes=%u tiles=%u layers=%u paths=%u(%uKB d) text=%u poi=%u\n",
               g_perf_acc.passes, g_perf_acc.tiles / n, g_perf_acc.layers / n,
               g_perf_acc.paths / n, g_perf_acc.pbytes / n / 1024,
               g_perf_acc.text_cnt / n, g_perf_acc.poi_cnt / n);
        printf("build=%ums(pl=%ums)  vec=%ums  flush=%ums  refr=%ums  rdel=%ums  -> sum=%ums\n",
               g_perf_acc.build / n, g_perf_acc.build_pl / n,
               g_perf_acc.vec / n, g_perf_acc.flush / n,
               g_perf_acc.refr / n, g_perf_acc.render_del / n, sum / n);
        printf("text=%ums  measure=%ums(%u calls, %u hit/%u miss)  poi=%ums  -> cb=%ums\n",
               g_perf_acc.text / n, g_perf_acc.measure / n,
               g_perf_acc.measure_calls / n, g_perf_acc.measure_hit / n,
               g_perf_acc.measure_miss / n, g_perf_acc.poi / n, cb / n);
        /* 拖动一帧实际重画了几张瓦片, 看这两个数。
         * dedup = 同一张源瓦片一帧里回调十几个格子、按落点并掉的次数；
         * render = 真正提交给 GPU 光栅化的瓦片数。hash = 算内容 hash 的累计耗时。 */
        printf("tiles: dedup=%u render=%u rcache_hit=%u (hash=%ums)\n",
               g_perf_acc.tile_dedup / n, g_perf_acc.tile_render / n,
               g_perf_acc.rcache_hit / n, g_perf_acc.thash / n);
        /* 文字标签池：hit = 这帧这个地名用的还是上一帧那个 label（只挪位置，一个字没重排），
         * miss = 真调了 lv_label_set_text（新建或内容变了）。miss 才是 text/refr 的来源。
         * fast = 其中有多少个走了位置快路径（不走 lv_obj_set_pos 的样式机制）。 */
        printf("text pool: hit=%u miss=%u (live=%u) fast=%u\n",
               g_perf_acc.text_hit / n, g_perf_acc.text_miss / n, g_perf_acc.text_cnt / n,
               g_perf_acc.text_fast / n);
        printf("sdk=%ums\n", g_perf_acc.sdk / n);
        printf("total=%ums", g_perf_acc.total / n);
#if AMAP_PERF_AVG_N > 1
        /* 只看平均值会被单帧尖峰骗到, 把 total 的极值也打出来 */
        printf("  (n=%u, min=%u, max=%u)", n, g_perf_total_min, g_perf_total_max);
#endif
        printf("\n");
    }

    memset(&g_perf_acc, 0, sizeof(g_perf_acc));
    g_perf_frames = 0;
    g_perf_total_min = 0xFFFFFFFFu;
    g_perf_total_max = 0;
    g_perf.passes = 0;
}
#else
#define AMAP_PERF_T0()      ((void)0)
#define AMAP_PERF_ADD(f)    ((void)0)
#define AMAP_PERF_INC(f)    ((void)0)
#define AMAP_PERF_ADDV(f, v) ((void)0)
#define AMAP_PERF_T0_SUB()   ((void)0)
#define AMAP_PERF_ADD_SUB(f) ((void)0)
static void amap_perf_frame_reset(void) {}
static void amap_perf_frame_start(void) {}
static void amap_perf_frame_end(void) {}
#endif /* AMAP_PERF_STAT_EN */

static void awk_mem_free_adapter(void *ptr)
{
    AMAP_FREE(ptr);
    ptr = NULL;
}
static void *awk_mem_malloc_adapter(size_t size)
{
    return AMAP_MALLOC(size);
}
static void *awk_mem_calloc_adapter(size_t count, size_t size)
{
    // 系统无 calloc_psram，用 malloc_psram + memset 实现
    void *ptr = AMAP_MALLOC(count * size);
    if (ptr) {
        memset(ptr, 0, count * size);
    }
    return ptr;
}
static void *awk_mem_realloc_adapter(void *ptr, size_t size)
{
    // 系统提供 realloc_psram，直接透传
    return AMAP_REALLOC(ptr, size);
}
static void *awk_file_open_adapter(const char *filename, const char *mode)
{
    INFO_PRINTF("openfile filename=[%s], mode=[%s]\n", filename, mode);
    char mode1[3];
    mode1[0] = mode[0];
    if (mode[0] == 'w') {
        mode1[1] = '+';
        mode1[2] = '\0';
    }
    if (mode[0] == 'r') {
        mode1[1] = '\0';
    }
    INFO_PRINTF("turn mode=[%s]\n", mode1);
    FILE *file = fopen(filename, mode1);

    if (file == NULL) {
        INFO_PRINTF("openfile fail!\n");
    } else {
        INFO_PRINTF("openfile suss!\n");
    }

    return (void *)file;
}
static int awk_file_close_adapter(void *handler)
{
    FILE *file = (FILE *)handler;
    INFO_PRINTF("closefile start\n");
    return fclose(file);
}
static int awk_file_seek_adapter(void *handler, long offset, int where)
{
    INFO_PRINTF("seek start\n");
    FILE *file = (FILE *)handler;
    return fseek(file, offset, where);//有改动
}
static int awk_file_flush_adapter(void *handler)
{
    INFO_PRINTF("flush start\n");
    FILE *file = (FILE *)handler;
    return 0;  // 本平台 VFS 无 fflush，写入即时落盘，无需 flush
}
static size_t awk_file_read_adapter(void *ptr, size_t size, void *handler)
{
    // SD DMA 直接写 PSRAM 会绕过 CPU cache 导致数据错乱，因此先 fread 到内部 SRAM
    // 的中转 buffer（static，默认落在内部 SRAM 的 .bss），再 memcpy 到目标 PSRAM。
    static uint32_t stage[AMAP_READ_STAGE_SIZE / 4] __attribute__((aligned(32)));
    uint8_t *s = (uint8_t *)stage;
    uint8_t *d = (uint8_t *)ptr;
    size_t left = size;
    size_t total = 0;
    while (left > 0) {
        size_t n = left < AMAP_READ_STAGE_SIZE ? left : AMAP_READ_STAGE_SIZE;
        size_t r = fread(s, 1, n, (FILE *)handler);
        if (r == 0) {
            break;
        }
        memcpy(d, s, r);
        d += r;
        left -= r;
        total += r;
    }
    return total;
}
static size_t awk_file_write_adapter(void *ptr, size_t size, void *handler)
{
#if OPEN_INFO
    char *name = (char *)AMAP_MALLOC(256);
    fget_name((FILE *)handler, (u8 *)name, 256);
    INFO_PRINTF("write file %s start\n", name);
    AMAP_FREE(name);
    name = NULL;
#endif
    return fwrite(ptr, sizeof(char), size, (FILE *)handler);
}
static bool awk_file_exists_adapter(const char *path)
{
    INFO_PRINTF("ask file is exists start\n");
    INFO_PRINTF("path = [%s]\n", path);

    FILE *file = fopen(path, "r");

    if (file) {
        INFO_PRINTF("fopen success: [%s]\n", path);
        fclose(file);
        return true;
    }

    INFO_PRINTF("fopen FAILED: [%s]\n", path);
    return false;
}
static bool awk_file_dir_exists_adapter(const char *path)
{
    if (!path || !path[0]) {
        return false;
    }
    // 判断是否目录：唯一可靠依据是 FAT 属性位 F_ATTR_DIR(0x10)。
    // fdir_exist / fopen_dir_info 对普通文件也会返回「存在/句柄」，无法区分文件和目录，
    // 会把 14.pbf 这类文件误判成目录，导致 SDK 反复往下扫（无限递归）。
    // 所以这里不管用什么方式拿到句柄，都必须再用 fget_attr 读属性、测 F_ATTR_DIR 位。
    FILE *fp = fopen(path, "r");
    if (!fp) {
        // fopen 打不开目录(目录不能按普通文件打开)：退回 fopen_dir_info 拿句柄再查属性。
        fp = NULL;
        fopen_dir_info(path, &fp, 0);
        if (!fp) {
            INFO_PRINTF("%s -> not openable, not a dir\n", path);
            return false;
        }
    }

    int attr = 0;
    int ret = fget_attr(fp, &attr);
    fclose(fp);

    bool is_dir = (ret == 0) && ((attr & F_ATTR_DIR) != 0);
    INFO_PRINTF("%s -> attr=0x%02x %s\n", path, attr, is_dir ? "is dir" : "not a dir");
    return is_dir;
}
static int awk_file_remove_adapter(const char *path)
{
    INFO_PRINTF("rmfile start\n");
    return fdelete_by_name(path);
}
static int awk_file_mkdir_adapter(const char *path, uint16_t model)
{
    char *pathtemp = (char *)AMAP_MALLOC(strlen(path) + 5);
    strcpy(pathtemp, path);
    if (pathtemp[strlen(pathtemp) - 1] != '/') {
        strcat(pathtemp, "/");
    }
    FILE *ret = fopen(pathtemp, "w+");
#if OPEN_INFO
    if (ret != NULL) {
        INFO_PRINTF("mkdir %s suss!\n", pathtemp);
    } else {
        INFO_PRINTF("mkdir %s fail!", pathtemp);
    }
#endif
    AMAP_FREE(pathtemp);
    pathtemp = NULL;
    if (ret) {
        fclose(ret);
    }
    return ret ? 0 : -1;
}
static int awk_file_rmdir_adapter(const char *path)
{
    char *pathtemp = (char *)AMAP_MALLOC(strlen(path) + 5);
    strcpy(pathtemp, path);
    if (pathtemp[strlen(pathtemp) - 1] != '/') {
        strcat(pathtemp, "/");
    }
    int ret = -1; // 本平台 fs 无 fdelete_dir，删除目录未实现（离线地图不调用 rmdir）
#if OPEN_INFO
    if (ret == 0) {
        INFO_PRINTF("rmdir %s suss!\n", pathtemp);
    } else {
        INFO_PRINTF("rmdir %s fail!\n", pathtemp);
    }
#endif
    AMAP_FREE(pathtemp);
    pathtemp = NULL;
    return ret;
}
static void *awk_file_opendir_adapter(const char *path)
{
    if (!path) {
        return NULL;  // 路径为空
    }
    INFO_PRINTF("opendir start\n");
    char *pathtemp = (char *)AMAP_MALLOC(strlen(path) + 5);
    strcpy(pathtemp, path);
    // 使用 vfscan 打开目录
    if (pathtemp[strlen(pathtemp) - 1] != '/') {
        strcat(pathtemp, "/");
    }
    struct vfscan *scan = fscan(pathtemp, "-d -tALL -sn", 100); // 100 是最大目录+文件项数，可根据需要调整
    if (!scan) {
        INFO_PRINTF("fscan failed for path: %s\n", pathtemp);
        AMAP_FREE(pathtemp);
        return NULL;
    }
#if OPEN_INFO
    INFO_PRINTF("fscan suss for path: %s\n", pathtemp);
#endif
    AMAP_FREE(pathtemp);
    pathtemp = NULL;
    return (void *)scan;  // 返回结构体句柄，供 closedir 和 readdir 使用
}
static int awk_file_closedir_adapter(void *dir)
{
    if (!dir) {
        return -1;  // 参数错误或目录已经关闭
    }

    fscan_release((struct vfscan *)dir);  // 释放目录扫描结构体资源
    INFO_PRINTF("closedir start\n");
    return 0;  // 成功关闭目录
}
static bool awk_file_readdir_adapter(void *dir, awk_readdir_result *result)
{
    if (!dir || !result) {//如果dir和result为空直接返回
#if OPEN_INFO
        INFO_PRINTF("Invalid input to readdir_adapter\n");
#endif
        return 0;
    }
    struct vfscan *scan = (struct vfscan *)dir;
    int count = scan->file_number;//文件总数

    result->nodes = (awk_file_node *)AMAP_MALLOC(count * sizeof(awk_file_node));
    if (result->nodes) {
        memset(result->nodes, 0, count * sizeof(awk_file_node));
    }
    if (!result->nodes) {
        INFO_PRINTF("Failed to allocate memory for readdir result\n");
        result->size = 0;
        return 0;
    }
    result->size = count;
    INFO_PRINTF("有%d个文件\n", count);
    FILE *file = fselect(scan, 0, 0);
    for (int i = 0; i < count && file; i++) {
        // 获取文件名
        fget_name(file, (u8 *)result->nodes[i].file_name, sizeof(result->nodes[i].file_name));
        INFO_PRINTF("文件%d：%s\n", i + 1, result->nodes[i].file_name);
        INFO_PRINTF("文件大小：%d\n", flen(file));
        // 获取文件大小（可选，如果你不需要可以不写）
        result->nodes[i].file_size = flen(file);
        // 关闭当前项
        fclose(file);
        // 选择下一个
        file = fselect(scan, 2, 0);
    }
    return 1;
}
static size_t awk_file_get_size_adapter(const char *path)
{
    INFO_PRINTF("getsize start\n");

    // BR33 VFS：以 "rb" 打开时 flen() 会返回错误值（参考 simple_avi_unpkg.c 注释
    // "文件系统BUG，读取方式是rb时候flen = 32768"），导致 SDK 把几 MB 的瓦片文件
    // 读成 0/32768 字节、解码失败。统一用 "r" 打开 + flen 取大小。
    FILE *fp = fopen(path, "r");
    if (!fp) {
        INFO_PRINTF("getsize fopen failed\n");
        return 0;
    }

    size_t size = flen(fp);

    INFO_PRINTF("flen size = %u\n", (unsigned int)size);

    fclose(fp);

    return size;
}
static long awk_file_get_last_access_adapter(const char *path)
{
    INFO_PRINTF("last_access start\n");//待实现
    return 0;
}
static int awk_file_rename_adapter(const char *old_name, const char *new_name)
{
    INFO_PRINTF("rename start\n");
    FILE *temp = fopen(old_name, "w+");
    int ret = frename(temp, new_name);
    fclose(temp);
    return ret;
}
static bool awk_file_unzip_adapter(const char *zip_file, const char *out_dir)
{
    INFO_PRINTF("unzip start\n");//待实现
    return false;
}
static long awk_file_tell_adapter(void *handler)
{
    if (handler == NULL) {
        return -1;
    }

    // file_tell 语义 = 返回当前文件指针位置（对应 ftell）。取文件大小 SDK 走的是
    // awk_file_get_size_adapter（flen），不是 seek(SEEK_END)+tell。这里必须保持 ftell。
    return (long)ftell((FILE *)handler);
}
/* 文字标签（POI/路名）对象池。槽位按**内容**复用，不按本帧的发射顺序。
 *
 * 之前是按发射顺序发槽位（第 N 个回调用第 N 个 label）。但 SDK 每帧的发射顺序
 * 随拖动在变（瓦片遍历顺序、避让结果都在变），于是同一个槽位这帧是"人民路"、
 * 下帧是"解放路"，槽位等于每帧被重新洗一遍牌，每个 label 每帧都要真重排一次：
 *
 *   lv_label_set_text -> 无条件 lv_label_mark_need_refr_text
 *                        （invalidate + refresh_self_size 里跑一次完整的
 *                         lv_text_get_size，再往显示对象挂一个 UPDATE_LAYOUT_COMPLETED
 *                         回调，内部 malloc）
 *   lv_obj_set_size   -> LV_EVENT_SIZE_CHANGED -> 又是 mark_need_refr_text
 *
 * 两个事件在 lv_label_event 里是同一个分支（lv_label.c:867），所以一次 set_text
 * 加一次 set_size 就把这个 label 的文字布局整个作废两遍。实测 95 个 label 时
 * text=261ms、refr=188ms，摊到单个 label 约 2.8ms + 2.0ms，主要就是这块。
 *
 * 改成拿 (文字, 字体, 字号) 当 key 找槽位：内容没变就只挪位置，set_text / set_size
 * 一次都不发，label 的字形布局跨帧原样留着。和整屏画布的渲染链表缓存是同一个套路。
 *
 * 注意"发射顺序在变"是推断，不是实测：上一版已经在比"这个槽位上次的文字"，时间却
 * 几乎没动，说明 set_text 仍然在为绝大多数 label 触发。是不是这个原因，看报告里的
 * text pool 一行 —— miss 大就坐实了；要是 miss 本来就很小而 text/refr 还是那么高，
 * 那说明钱花在别处，得换方向查。
 *
 * key 里带字体和字号，是因为同一段文字换字体/字号必须重排；不带的话会在两种字体
 * 之间反复洗牌，白重排。颜色/透明度**不进** key：它不影响排版（LV_STYLE_TEXT_COLOR /
 * TEXT_OPA 只有 INHERITABLE，没有 LAYOUT_UPDATE，不会给 label 发 STYLE_CHANGED），
 * 而且 style 缓存已经拦住了重复设置。 */
typedef struct {
    lv_obj_t   *label;      /* 常驻对象；NULL = 这个槽位还没建过 */
    uint32_t    hash;       /* 文字内容 FNV-1a，用来跳过绝大多数 strcmp */
    const lv_font_t *font;  /* key 的一部分：换字体要重排 */
    uint32_t    font_size;  /* key 的一部分：换字号要重排 */
    uint32_t    seq;        /* 全局递增的使用序号 = LRU 时间戳 */
    bool        used;       /* 本帧是否已经占了 */
} amap_text_slot_t;
static amap_text_slot_t text_slot[AMAP_MAX_TEXT_LABEL];
static int text_slot_top = 0;           /* 已经建过 label 对象的槽位数，只增不减 */
static uint32_t text_slot_seq = 0;      /* 不按帧清零，跨帧单调递增才是真的 LRU */
int text_label_count = 0;               /* 本帧画了几个 label（= 命中 + 未命中） */

/* 每个 label 槽位上次设进去的样式值，用来跳过重复设置。
 *
 * lv_obj_set_style_text_font / text_color / text_opa 这三个生成的 setter 没有
 * "值没变就跳过"的快速路径（lv_obj_set_x / set_width 那些是有的，它们先
 * lv_obj_get_local_style_prop 比一次）。每帧无条件设一遍要走
 * lv_obj_set_local_style_prop -> lv_obj_refresh_style，里面有两次 lv_obj_invalidate
 * 和一堆标志位判断；text_font 还带 LAYOUT_UPDATE|INHERITABLE 标志，会额外发
 * STYLE_CHANGED 事件、把自己和父对象（整屏）标脏、再 refresh_children_style。
 * 拖动时这三个值几乎不变，缓存下来就全省了。
 *
 * 槽位上的 label 对象是常驻复用的，所以缓存的语义是"这个对象当前被设成了什么"，
 * 只要对象是新建的就把 valid 清掉、全设一遍。 */
typedef struct {
    const lv_font_t *font;
    uint32_t argb;      // 颜色+透明度，和 style->color 同口径，一次比完
    int32_t  x, y;
    int32_t  w, h;
    bool     valid;     // false = 这个槽位还没填过缓存（label 是新建的）
} amap_text_style_t;
static amap_text_style_t text_label_style[AMAP_MAX_TEXT_LABEL];

// POI 图标对象池（矢量模式下 draw_bitmap 专用于画 POI 图标，独立于文字标签池）
lv_obj_t *poi_img_obj[AMAP_POI_MAX] = {0};
lv_img_dsc_t *poi_img_dsc[AMAP_POI_MAX] = {0};
uint8_t *poi_temp_buffer[AMAP_POI_MAX] = {0};
int poi_buf_size[AMAP_POI_MAX] = {0};  // 每个槽位已分配 buffer 大小，用于复用
int poi_mapi = 0;

/* ==================== POI/文字对象的帧内 z 序 ====================
 * 单画布时代"谁后画谁在上"是回调顺序天然决定的。拆成一个个独立对象之后必须自己
 * 维护这个顺序，否则 POI 图标和路名会互相盖住。
 *
 * 老做法是每个对象每帧各调一次 lv_obj_move_foreground，那是把对象挪到**绝对末尾**。
 * 这个模式永远不会退化成 no-op：A→尾、B→尾、C→尾，下一帧 A 已经在倒数第三，再挪
 * 一次又真的动了。而 lv_obj_move_to_index 每真正移动一次，末尾就是一次
 * lv_obj_invalidate(parent)——parent 是屏幕，等于一次全屏重绘。86 个文字 + 23 个 POI
 * 就是每帧 ~109 次全屏 invalidate，纯白干。
 *
 * 改成：所有绘制回调共用一个帧内计数器（s_z_count），谁被画到就把自己登记进
 * s_z_obj[]，下标就是绘制顺序，所以数组天然有序、不用排序。commit 时顺着扫一遍，
 * 只把"位置比前一个还靠前"的对象往上挪，顺序没变的帧一次都不挪。
 *
 * 瓦片不进这个数组：整屏画布在创建时就压到索引 0，POI/文字按 z_top 排在它上面
 * （见 amap_map_commit 之后的排序）。数组下标上界 = POI/文字/折线三个池的上限之和。 */
#define AMAP_Z_MAX (AMAP_POI_MAX + AMAP_MAX_TEXT_LABEL + AMAP_POLY_MAX)
static lv_obj_t *s_z_obj[AMAP_Z_MAX];
static int s_z_count = 0;

/* ==================== 路线 polyline 对象池 ====================
 * SDK 画路线走 draw_polyline 回调，一次回调一条折线（导航时是底图线 + 主线）。
 * 原来这个回调是空实现（直接 return），所以路径规划成功后线挂进了地图、但一个像素都不画。
 *
 * draw_polyline 不止导航路线会用，所以不能无条件画：只有按过导航按钮、
 * 导航真正起来之后（s_navi_draw_route）才走画线分支，其余情况保持原来的"直接返回"。
 *
 * 路线不进地图画布，所以每槽一个常驻 lv_line 对象 + 一块常驻点缓冲：
 * lv_line 只保存点数组**指针**，而 SDK 传进来的 points 在回调返回后就被释放，
 * 因此必须拷进自己的缓冲。槽位按回调顺序复用，本帧没被用到的在 commit 里隐藏
 * （和 POI/文字一个套路，见上面 s_z_obj 处的说明）。 */
typedef struct {
    lv_obj_t           *obj;    // lv_line 对象，常驻（首帧用到时创建）
    lv_point_precise_t *pts;    // 常驻点缓冲，按需扩容，稳态下不再 malloc
    uint32_t            cap;    // 点缓冲容量（点数）
} amap_poly_slot_t;
static amap_poly_slot_t s_poly_pool[AMAP_POLY_MAX];
static int s_poly_mapi = 0;     // 本帧已用掉的 polyline 槽数

/* 路线绘制开关：按下导航按钮、awk_navi_start_navigation() 成功后才置 1。
 * 0 = draw_polyline 一律不画（保持改动前的老行为）。 */
static bool s_navi_draw_route = false;

/* ==================== 整屏地图画布状态 ====================
 * 说明见文件头。这里只准备画布、每帧的瓦片表和上一帧落点；记录/绘制分别在
 * adapter2 旁边的 amap_map_record_tile（只记录）和 amap_map_commit
 * （commit 时统一落笔）里，因为要用到 amap_fb_* 和 g_map_bg_*，那些定义在
 * 文件更靠后的位置。
 *
 * 画布懒分配：第一次有瓦片回调要落笔时才占这 1.2MB PSRAM。
 * 整屏 RGB565 = 1024x600x2 ≈ 1.2MB。 */
#define AMAP_MAP_DRAWN_MAX 32   /* 一帧最多记录多少个源瓦片（整屏可见源瓦片最多 ~6 个，留足余量） */

/* 一张源瓦片在本帧的绘制参数。
 * 绘制推迟到 commit：只有到那时才知道这一帧相对上一帧是"纯平移"还是"整屏重画"，
 * 以及每张瓦片只需要重画哪块边条。
 * 数据用自己的一份拷贝（PSRAM）：SDK 的 payload 存在它自己的 LRU 里，18 级同一张
 * 瓦片要存 16 份，2MB 的缓存很容易在这一帧后续请求里把前面的淘汰掉，回调返回后
 * 指针不保证还活着。拷一份几 KB~几十 KB，比渲染链表占的内部堆小得多。 */
typedef struct {
    uint32_t key;               /* 瓦片内容 hash */
    uint32_t size;              /* bitmap.buffer_size，配合 key 防 hash 碰撞 */
    float    sx, sy;            /* 放大比例 */
    int32_t  ox, oy;            /* 放大后整张瓦片左上角在屏幕上的位置（未旋转；仅正北朝上用） */
    float    pcx, pcy;          /* 本帧这个格子的中心在源瓦片里的坐标（tile-local，源像素） */
    float    acx, acy;          /* 同一个格子中心在屏幕上的位置（SDK 已经按 roll 转过） */
    lv_area_t rect;             /* 整张瓦片在屏幕上的轴对齐包围盒（旋转时是斜瓦片的 AABB，未裁屏） */
    uint8_t *payload;           /* 本帧的 FlatBuffer 拷贝，commit 后释放 */
} amap_map_entry_t;

/* 上一帧真正画出来的落点，用来判断本帧是不是纯平移 */
typedef struct {
    uint32_t key, size;
    float    sx, sy;
    int32_t  ox, oy;
} amap_map_prev_t;

static lv_obj_t *s_map_canvas = NULL;
static uint16_t *s_map_buf = NULL;
static bool s_map_init_done = false;     /* 已经尝试过分配（失败就不再重试） */
static amap_map_entry_t s_map_entries[AMAP_MAP_DRAWN_MAX];
static int s_map_entry_cnt = 0;
static amap_map_prev_t s_map_prev[AMAP_MAP_DRAWN_MAX];
static int s_map_prev_cnt = 0;
static bool s_map_prev_valid = false;
static uint8_t s_map_prev_bg_r, s_map_prev_bg_g, s_map_prev_bg_b;

/* ---- 解析结果跨帧缓存 ----
 * 拖动时同一批源瓦片会连续几十帧出现在回调里，但每帧都从 FlatBuffer 重新建
 * 一遍渲染对象链表（几百条路径、每条好几次 PSRAM 分配）是白工：链表一旦建好
 * 在渲染过程中就是只读的，可以直接跨帧复用。
 * 键和上面的去重键一致：内容 hash + buffer 长度。命中时连 payload 都不用拷。
 * 槽位在帧末回收：本帧没被引用的才释放，正在用的绝不释放。 */
#define AMAP_MAP_RCACHE_MAX 8    /* 一屏源瓦片最多 ~6 张；8 个槽位足够覆盖平移时的两张屏 */

typedef struct {
    uint32_t key;
    uint32_t size;
    lv_svg_render_obj_t **lists;    /* 每个 SVGLayer 一条链表，NULL 表示该层没内容 */
    uint32_t nlists;
    bool used;                      /* 本帧是否被引用 */
} amap_map_rcache_t;

static amap_map_rcache_t s_map_rcache[AMAP_MAP_RCACHE_MAX];

static amap_map_rcache_t *amap_map_rcache_find(uint32_t key, uint32_t size);
static void amap_map_rcache_touch(uint32_t key, uint32_t size);
static void amap_map_rcache_frame_begin(void);

static bool amap_map_canvas_init(void)
{
    if (s_map_init_done) {
        return s_map_canvas != NULL;
    }
    s_map_init_done = true;

    uint32_t buf_size = LV_CANVAS_BUF_SIZE(map_hor, map_ver, 16, 1);
    s_map_buf = (uint16_t *)AMAP_MALLOC(buf_size);
    if (s_map_buf == NULL) {
        INFO_PRINTF("map canvas malloc fail (%dx%d, %uKB)\n",
                    map_hor, map_ver, (unsigned)(buf_size / 1024));
        return false;
    }
    s_map_canvas = lv_canvas_create(amap_map_parent());
    if (s_map_canvas == NULL) {
        AMAP_FREE(s_map_buf);
        s_map_buf = NULL;
        return false;
    }
    lv_obj_remove_flag(s_map_canvas, LV_OBJ_FLAG_SCROLLABLE);
    lv_canvas_set_buffer(s_map_canvas, s_map_buf, map_hor, map_ver, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(s_map_canvas, 0, 0);
    lv_obj_add_flag(s_map_canvas, LV_OBJ_FLAG_HIDDEN);
    /* 压到最底层：POI/文字/折线都是更早或随后建的，必须排在它上面。
     * （它是懒创建的，不压底就会盖住所有 POI 和文字。） */
    lv_obj_move_to_index(s_map_canvas, 0);
    INFO_PRINTF("map canvas init: %dx%d, %uKB\n",
                map_hor, map_ver, (unsigned)(buf_size / 1024));
    return true;
}

/* 释放本帧挂着的瓦片载荷（正常路径在 commit 末尾调用，异常路径在下一帧开头兜底） */
static void amap_map_free_entries(void)
{
    for (int i = 0; i < s_map_entry_cnt; i++) {
        if (s_map_entries[i].payload != NULL) {
            AMAP_FREE(s_map_entries[i].payload);
            s_map_entries[i].payload = NULL;
        }
    }
    s_map_entry_cnt = 0;
}

/* 每帧开始：上一帧若没走到 commit（异常/提前返回），先把挂着的载荷还掉；
 * 再看一遍解析结果缓存，上一帧没用到的槽位在这里回收。
 * 画布故意不在这里隐藏：画面没变时要靠它保持上一帧内容；
 * 本帧确实没有瓦片时由 amap_map_commit 隐藏。 */
static void amap_map_frame_begin(void)
{
    amap_map_rcache_frame_begin();
    amap_map_free_entries();
}

/* 定义在文件后半（要用 amap_fb_* 和 g_map_bg_*），commit 适配函数在前面调用。 */
static void amap_map_commit(void);

/* ==================== 整帧关闭细粒度标脏 ====================
 *
 * 起因还是 lv_obj_invalidate 那 5 遍整屏树遍历（见 amap_obj_move_fast 里的说明）：
 * obj_invalidate_area_internal（core/lv_obj_pos.c:1442）标完脏还要为带模糊/阴影的控件
 * 跑 5 遍 lv_obj_tree_walk + blur_walk_cb，本 demo 一个模糊/阴影都没有，纯白跑。
 *
 * 上一轮只砍掉了 amap_obj_move_fast 自己那两次，剩下的还在，一帧的量：
 *   - 布局阶段 lv_obj_refr_pos -> lv_obj_move_to：每个真正挪过的对象 2 次
 *     （core/lv_obj_pos.c:994 标旧位置、:1027 标新位置）。一帧 80 来个对象 → 160 多次。
 *     这一批在 lv_refr_now 里面，所以是算在 refr 桶上的。
 *   - POI 路径每次 lv_obj_set_size 就是 4 次：lv_obj_set_local_style_prop
 *     （core/lv_obj_style.c:366）没有"值没变就返回"的快速路径，宽、高各走一遍
 *     lv_obj_refresh_style，而 refresh_style 自己就标两次（:257 和 :288）。
 *   - 文字 set_text / set_size、瓦片隐藏、z 序挪动 各若干次。
 *
 * 而这些标脏在拖动时全是多余的：整屏本来就要重画，标了也白标。
 *
 * 做法：一帧里从 begin_drawing 到 commit_drawing 之间，把显示的标脏整个关掉
 * （lv_display_enable_invalidation(disp, false) 之后，lv_obj_invalidate 和 lv_inv_area
 * 第一行就返回，见 core/lv_obj_pos.c:1202、core/lv_refr.c:286），commit 里在 lv_refr_now
 * 之前补一次整屏标脏代替。
 *
 * 补的那一次几乎是免费的：lv_obj_invalidate(屏幕) 里那 5 遍遍历，每遍第一步就命中
 * obj == requester_obj -> SKIP_CHILDREN（core/lv_obj_pos.c:1113），各只走 1 个节点。
 *
 * 关掉的窗口严格在 awk_map_do_render() 里面（begin/commit 都是 SDK 回调，中间是它自己
 * 的渲染过程），lv_refr_now 之后立刻恢复，帧外的其它 UI 活动不受影响。
 *
 * 兜底：begin_drawing 开头先无条件恢复一次。万一哪一帧 SDK 没走到 commit（渲染失败
 * 提前返回等），标脏不会一直关着，下一帧开头就修回来。
 *
 * 出问题（残影、该重画的地方没重画）就翻成 0 重编对照，也可以命令行 -D 覆盖。 */
#ifndef AMAP_FULL_DIRTY_EN
#define AMAP_FULL_DIRTY_EN 1
#endif

#if AMAP_FULL_DIRTY_EN
static bool s_dirty_off = false;

static void amap_dirty_off(void)
{
    lv_display_t *disp = lv_display_get_default();
    if (disp == NULL) {
        return;
    }
    lv_display_enable_invalidation(disp, false);
    s_dirty_off = true;
}

/* 恢复标脏，并且把这一帧被关掉的那些细粒度标脏用一次整屏标脏代替掉。
 * 必须在 lv_refr_now 之前调用。 */
static void amap_dirty_restore_full(void)
{
    if (!s_dirty_off) {
        return;
    }
    lv_display_t *disp = lv_display_get_default();
    if (disp == NULL) {
        s_dirty_off = false;
        return;
    }
    lv_display_enable_invalidation(disp, true);
    lv_obj_invalidate(lv_screen_active());
    lv_display_enable_invalidation(disp, false);
}

/* 彻底恢复标脏（帧结束）。 */
static void amap_dirty_restore(void)
{
    if (!s_dirty_off) {
        return;
    }
    lv_display_t *disp = lv_display_get_default();
    if (disp != NULL) {
        lv_display_enable_invalidation(disp, true);
    }
    s_dirty_off = false;
}
#else
static void amap_dirty_off(void) {}
static void amap_dirty_restore_full(void) {}
static void amap_dirty_restore(void) {}
#endif

/* 本帧的地图旋转角（度，正北为 0、顺时针为正），每帧从 SDK 的 map posture 取一次。
 *
 * 车头朝上：SDK（awk_navi_set_tracking_mode(CAR_NORTH) 或 awk_map_set_roll_angle）
 * 只把每个瓦片/覆盖物的**中心点**按 roll 转过来了，瓦片宽高和 SVG 内容都没转
 * （反汇编 awk_map_svg_tile_layer_draw 确认：roll 只改 area.x/y），所以内容得由
 * 渲染侧转：绕 SDK 给出的那个矩形的中心，转同样的角度。
 *
 * 符号：SDK 内部的 3x3 矩阵是 [[cos, sin, 1], [-sin, cos, 0], [0, 0, 1]]（角度取
 * -roll 弧度，行向量右乘），展开出来屏幕点 p 相对中心 C 的变换是
 *     x' =  dx*cos(roll) + dy*sin(roll)
 *     y' = -dx*sin(roll) + dy*cos(roll)
 * 也就是"屏幕上一度一度**逆时针**转 roll"，车头朝东(roll=90)时东边被转到正上方。
 * LVGL 的 lv_matrix_rotate(deg) 矩阵是 [[cos, -sin], [sin, cos]]（顺时针为正），
 * 所以这里要传 -roll。 */
static float s_map_roll_deg = 0.0f;

/* 取本帧旋转角。读失败/出范围一律按 0（正北朝上），保证常规路径不受影响。 */
static void amap_roll_update(uint32_t map_id)
{
    float prev = s_map_roll_deg;
    s_map_roll_deg = 0.0f;

    awk_map_posture_t posture;
    if (awk_map_get_posture(map_id, &posture) == 0) {
        /* 范围判断同时挡掉 NaN（比较都为 false） */
        if (posture.roll_angle > 0.0001f && posture.roll_angle < 360.0f) {
            s_map_roll_deg = posture.roll_angle;
        }
    }

    /* 旋转角一变，上一帧记的落点就不能再拿来判断"纯平移"了：
     * 斜瓦片的 ox/oy 是反推出来的，和正北朝上那套不是同一个基准，
     * 照着平移会把画面搬歪且不会自己恢复。 */
    if (prev != s_map_roll_deg) {
        s_map_prev_valid = false;
    }
}

static void awk_render_begin_drawing_adapter(uint32_t map_id, awk_render_context_t status)
{
    amap_dirty_restore();   /* 上一帧要是没走到 commit，先修回来 */
    amap_roll_update(map_id);   /* 本帧瓦片内容要不要跟着转，见 s_map_roll_deg */
    amap_dirty_off();       /* 本帧的细粒度标脏全部关掉，commit 时补一次整屏 */
    amap_perf_frame_reset();    // 每帧开始清空耗时统计（AMAP_PERF_STAT_EN=0 时是空函数）
    text_label_count = 0;  // 每帧开始重置文字标签计数
    /* 文字标签池：本帧的占用标记清掉。label 对象和它里面已经排好的文字布局都留着，
     * 本帧内容没变的槽位会被直接认回来（见 draw_text），一个字都不重排。 */
    for (int i = 0; i < text_slot_top; i++) {
        text_slot[i].used = false;
    }
    poi_mapi = 0;          // 每帧开始重置 POI 图标计数
    s_map_cb_cnt = 0;      // 每帧开始重置瓦片格子回调计数
    s_poly_mapi = 0;       // 每帧开始重置路线折线计数
    s_z_count = 0;         // 每帧开始重置 POI/文字对象的绘制顺序
    /* 整屏画布恢复到"本帧未使用"：上一帧没走到 commit 的载荷先还掉。
     * 画布本身不在这里建，第一次有瓦片要落笔时才分配（见 amap_map_canvas_init）。 */
    amap_map_frame_begin();
    INFO_PRINTF("render begin drawing start\n");
    return;//2590
}
static void awk_render_commit_drawing_adapter(uint32_t map_id)
{
    INFO_PRINTF("render commit drawing start\n");

    // 隐藏本帧没占到（上一帧残留）的文字标签（不删除，避免渲染回调里 lv_obj_del 引发 OS 锁异常/崩溃）
    // 注意：池是按内容复用的，槽位不再等于本帧的发射序号，所以必须整个池扫一遍，
    // 不能像以前那样从 text_label_count 往后扫。
    for (int i = 0; i < text_slot_top; i++) {
        if (text_slot[i].label != NULL && !text_slot[i].used) {
            lv_obj_add_flag(text_slot[i].label, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // 隐藏本帧没用到（上一帧残留）的 POI 图标
    for (int i = poi_mapi; i < AMAP_POI_MAX; i++) {
        if (poi_img_obj[i] != NULL) {
            lv_obj_add_flag(poi_img_obj[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    // 隐藏本帧没用到（上一帧残留）的路线折线。
    // 槽位按回调顺序复用，路线没了（退出导航）就整条隐藏；对象和点缓冲都留着复用。
    for (int i = s_poly_mapi; i < AMAP_POLY_MAX; i++) {
        if (s_poly_pool[i].obj != NULL) {
            lv_obj_add_flag(s_poly_pool[i].obj, LV_OBJ_FLAG_HIDDEN);
        }
    }

    /* 所有瓦片都画进这一块整屏画布：渲染推迟到这里统一做 —— 只有此刻才知道本帧
     * 相对上一帧是纯平移（滚动复用 + 只重画露出的边条）还是必须整屏重画。 */
    amap_map_commit();

    /* POI/文字带要整体排在地图画布之上：画布是懒创建的（创建时已经压到索引 0），
     * 这里取它当前的索引当排序下界；没有画布就不设下界。 */
    int32_t z_top = (s_map_canvas != NULL) ? lv_obj_get_index(s_map_canvas) : -1;

    /* POI/文字对象按本帧绘制顺序排 z 序，整体排在瓦片带之上。
     * s_z_obj[] 的下标就是绘制顺序，已经有序，所以这里不用排序 —— 顺着扫一遍，
     * 只把"位置比前一个还靠前"的对象往上挪。挪的目标取前一个对象当前的索引：
     * lv_obj_move_to_index 会把它插到那个位置，前一个被挤下去一位，两者正好相邻。
     * 顺序没变的帧一次都不挪，也就一次 lv_obj_invalidate(parent) 都不发。
     * （老做法每个对象每帧无条件 move_foreground，见 s_z_obj 处的说明。） */
    {
        int32_t last = z_top;
        for (int k = 0; k < s_z_count; k++) {
            lv_obj_t *o = s_z_obj[k];
            if (o == NULL) {
                continue;
            }
            int32_t idx = lv_obj_get_index(o);
            if (idx < 0) {
                continue;   /* 已经不在屏幕的子对象里了 */
            }
            if (idx < last) {
                lv_obj_move_to_index(o, last);
                idx = last;
            }
            last = idx;
        }
    }

    lv_disp_t *disp = lv_disp_get_default();
    if (disp == NULL) {
        INFO_PRINTF("no default display\n");
        amap_dirty_restore();
        return;
    }
    /* 本帧被关掉的那些细粒度标脏，在这里用一次整屏标脏代替。必须在 lv_refr_now 之前。 */
    amap_dirty_restore_full();
    AMAP_PERF_T0();
    lv_refr_now(disp);
    AMAP_PERF_ADD(refr);
    amap_dirty_restore();   /* 帧外恢复标脏，其它 UI 不受影响 */
}

// 根据 amap 给的字号选择字体：AMAP_USE_FREETYPE_FONT=1 时用 SD 卡 ttf（完整字库，按字号缓存），否则用内置 CJK 字体
#if AMAP_USE_FREETYPE_FONT
static struct {
    uint32_t size;
    lv_font_t *font;
} g_amap_ft_font_cache[AMAP_FT_FONT_CACHE_MAX] = {{0}};
#endif

static const lv_font_t *amap_get_text_font(const awk_paint_style_t *style)
{
#if AMAP_USE_FREETYPE_FONT
    uint32_t size = (style && style->text_style.font_size > 0) ? style->text_style.font_size : AMAP_FREETYPE_FONT_SIZE;

    // 单循环：命中已缓存字号就返回，同时记住第一个空位
    int free_slot = -1;
    for (int i = 0; i < AMAP_FT_FONT_CACHE_MAX; i++) {
        if (g_amap_ft_font_cache[i].font == NULL) {
            if (free_slot < 0) {
                free_slot = i;
            }
        } else if (g_amap_ft_font_cache[i].size == size) {
            return g_amap_ft_font_cache[i].font;
        }
    }

    // 未命中：有空位就按字号创建并缓存
    if (free_slot >= 0) {
        lv_font_t *font = lv_freetype_font_create(AMAP_FREETYPE_FONT_PATH,
                          LV_FREETYPE_FONT_RENDER_MODE_BITMAP,
                          size,
                          LV_FREETYPE_FONT_STYLE_NORMAL);
        if (font) {
            g_amap_ft_font_cache[free_slot].font = font;
            g_amap_ft_font_cache[free_slot].size = size;
            return font;
        }
    }

    // 缓存满或 ttf 加载失败时回退内置字体，避免传 NULL 导致崩溃
    return &lv_font_montserrat_16;
#else
    if (style && style->text_style.font_size <= 14) {
        return &lv_font_montserrat_14;
    }
    return &lv_font_montserrat_16;
#endif
}

/* ===== 文字尺寸缓存 =====
 * lv_text_get_size() 对 freetype 字体是逐字调 lv_font_get_glyph_dsc：每个字都要
 * FT_Set_Pixel_Sizes + FT_Get_Char_Index + FT_Get_Kerning（带互斥锁），字形缓存
 * 未命中时还要 FT_Load_Glyph 把位图真光栅化一遍。实测一帧里高德要问 327 次，
 * 而真正不同的字符串不到 100 个，同一段文字在一次拖动中被反复问，单这一项就吃掉
 * 2.1s（一帧 7.8s 的 27%）。
 * 这里按 (文字, 字号) 记住量过的结果，命中就一次 lv_text_get_size 都不做。
 * 键用 hash 先比、再比字符串，避免 256 条线性扫描每次都跑 strcmp。 */
#define AMAP_TEXT_SIZE_CACHE_MAX 256

typedef struct {
    char    *text;          /* 字符串副本，NULL = 空槽 */
    uint32_t hash;          /* 字符串 FNV-1a，先比它省掉绝大多数 strcmp */
    uint32_t font_size;     /* 字号，和 text 一起构成键 */
    int32_t  w;
    int32_t  h;
    int32_t  line_height;
} amap_text_size_cache_t;

static amap_text_size_cache_t g_amap_text_size_cache[AMAP_TEXT_SIZE_CACHE_MAX];
static uint32_t g_amap_text_size_cache_next;   /* 环形替换位置 */

static uint32_t amap_text_hash(const char *text)
{
    uint32_t h = 2166136261u;

    while (*text != '\0') {
        h = (h ^ (uint8_t) * text) * 16777619u;
        text++;
    }
    return h;
}

static amap_text_size_cache_t *amap_text_size_cache_find(const char *text, uint32_t hash, uint32_t font_size)
{
    for (uint32_t i = 0; i < AMAP_TEXT_SIZE_CACHE_MAX; i++) {
        amap_text_size_cache_t *e = &g_amap_text_size_cache[i];

        if (e->text != NULL && e->hash == hash && e->font_size == font_size &&
            strcmp(e->text, text) == 0) {
            return e;
        }
    }
    return NULL;
}

static void amap_text_size_cache_put(const char *text, uint32_t hash, uint32_t font_size,
                                     const lv_point_t *size, int32_t line_height)
{
    /* 拖动时字符串集合基本稳定，环形替换最老的一条即可，不必做真 LRU */
    uint32_t slot = g_amap_text_size_cache_next;
    g_amap_text_size_cache_next = (slot + 1) % AMAP_TEXT_SIZE_CACHE_MAX;

    size_t len = strlen(text) + 1;
    char *copy = (char *)AMAP_MALLOC(len);
    if (copy == NULL) {
        return;     /* 分配失败就不缓存，下次照常走真测量 */
    }
    memcpy(copy, text, len);

    amap_text_size_cache_t *e = &g_amap_text_size_cache[slot];
    if (e->text != NULL) {
        AMAP_FREE(e->text);
    }
    e->text = copy;
    e->hash = hash;
    e->font_size = font_size;
    e->w = size->x;
    e->h = size->y;
    e->line_height = line_height;
}

/* 量一段文字的尺寸，命中缓存就直接返回。draw_text 里那次量尺寸也走这里。 */
static void amap_measure_text_cached(const char *text, const lv_font_t *font, uint32_t font_size,
                                     lv_point_t *size, int32_t *line_height)
{
    uint32_t hash = amap_text_hash(text);
    amap_text_size_cache_t *hit = amap_text_size_cache_find(text, hash, font_size);

    AMAP_PERF_INC(measure_calls);   // 统计口径：缓存查询次数 = hit + miss

    if (hit != NULL) {
        AMAP_PERF_INC(measure_hit);
        size->x = hit->w;
        size->y = hit->h;
        *line_height = hit->line_height;
        return;
    }

    AMAP_PERF_INC(measure_miss);
    lv_text_get_size(size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    *line_height = font->line_height;
    amap_text_size_cache_put(text, hash, font_size, size, *line_height);
}

/* 统计外壳：把整个 adapter 的耗时记到 measure 桶。内部有多处 return，
 * 用 impl + wrapper 的写法可以不必在每个出口都打点。 */
static bool awk_render_measure_text_adapter_impl(uint32_t map_id, const char *text, const awk_paint_style_t *style, int32_t *width, int32_t *ascender, int32_t *descender)
{
    (void)map_id;
    if (!text || !style) {
        return false;
    }
    const lv_font_t *font = amap_get_text_font(style);
    uint32_t font_size = (style->text_style.font_size > 0) ? style->text_style.font_size : AMAP_FREETYPE_FONT_SIZE;
    lv_point_t size;
    int32_t line_height = 0;

    amap_measure_text_cached(text, font, font_size, &size, &line_height);

    if (width) {
        *width = size.x;
    }
    if (ascender) {
        *ascender = line_height;
    }
    if (descender) {
        *descender = 0;
    }
    return true;
}

static bool awk_render_measure_text_adapter(uint32_t map_id, const char *text, const awk_paint_style_t *style, int32_t *width, int32_t *ascender, int32_t *descender)
{
    AMAP_PERF_T0();
    bool ret = awk_render_measure_text_adapter_impl(map_id, text, style, width, ascender, descender);
    AMAP_PERF_ADD(measure);
    return ret;
}

#if AMAP_POS_FASTPATH
/* 挪一个对象的位置，绕开 lv_obj_set_pos 的样式机制。文字 label、瓦片画布、POI 图标
 * 都走这里（三者都是屏幕的直属子对象，没有布局，只挪位置）。
 *
 * lv_obj_set_pos -> lv_obj_set_x/y -> lv_obj_set_style_x/y
 *                -> lv_obj_set_local_style_prop -> lv_obj_refresh_style(obj, 0, LV_STYLE_X/Y)
 *
 * 而 LV_STYLE_X / LV_STYLE_Y 在 misc/lv_style.c:45-46 的标志位是**只有 LAYOUT_UPDATE**
 * （没有 EXT_DRAW_UPDATE，没有 LAYER_UPDATE，不可继承）。代进 lv_obj_refresh_style
 * （core/lv_obj_style.c:247）逐行展开就是：
 *
 *     lv_obj_invalidate(obj);                                  // ①
 *     if (is_layout_refr) {                                    // X/Y 恒真
 *         if (part == LV_PART_ANY || part == LV_PART_MAIN || ...) {
 *             lv_obj_send_event(obj, LV_EVENT_STYLE_CHANGED, NULL);   // ②
 *             lv_obj_mark_layout_as_dirty(obj);
 *         }
 *     }
 *     if (part == LV_PART_MAIN && is_layout_refr) {
 *         lv_obj_mark_layout_as_dirty(parent);                 // ③
 *     }
 *     if (is_layer_refr) lv_obj_update_layer_type(obj);         // X/Y 不置位，跳过
 *     if (is_ext_draw)   lv_obj_refresh_ext_draw_size(obj);     // X/Y 不置位，跳过
 *     lv_obj_invalidate(obj);                                  // ④
 *     if (is_inheritable && ...) refresh_children_style(obj);   // X/Y 不可继承，跳过
 *
 * 这里做的事：用 lv_obj_enable_style_refresh(false) 把 refresh_style 整个停掉，然后手工
 * 把 ②③ 补回来，② 只补后半（mark_layout_as_dirty），不补事件。
 * 值不会丢：lv_obj_set_local_style_prop 是**先把值写进 local style 再调 refresh_style**
 * 的（core/lv_obj_style.c:374-390），停掉的只是后面那段刷新。
 *
 * ①④ 整个不要了。它们不只是重复，还是这条路上最贵的一段：
 *
 *   - 重复：调用时 obj->coords 还是**旧值**（lv_obj_set_pos 只写样式，coords 要等布局
 *     阶段才更新），所以 ① 和 ④ 标的是同一个旧矩形，两次一模一样。
 *   - 真正把旧位置和新位置都标脏的是布局阶段：lv_obj_refr_pos -> lv_obj_move_to 先
 *     invalidate 旧区域（core/lv_obj_pos.c:994）、改 coords、再 invalidate 新区域（:1027）。
 *     旧位置的重绘由它兜底，不用我们操心。
 *   - lv_obj_invalidate 本身不便宜：obj_invalidate_area_internal（core/lv_obj_pos.c:1442）
 *     标完脏还要跑 5 遍整屏子树遍历（act_scr / prev_scr / sys_layer / top_layer /
 *     bottom_layer 各一次 lv_obj_tree_walk + blur_walk_cb）。那 5 遍是为带模糊/阴影的
 *     控件准备的，只有 BLUR_RADIUS / DROP_SHADOW_OPA 两种样式才会命中（blur_walk_cb，
 *     :1110），本 demo 一个都没有，纯白跑。屏上这会儿是 20 块瓦片 + 50 个 label +
 *     19 个 POI，一遍就是 90 来个节点。
 *   - 每帧 84 个对象各来两次 = 168 次 × 5 遍 × 90 节点，全砍掉。
 *
 * ② 对不同控件代价差很多，这是这条路值不值的关键：
 *
 *   - **label 最贵**：lv_label_event（widgets/label/lv_label.c:867）把 STYLE_CHANGED
 *     当作"文字要重排" -> lv_label_mark_need_refr_text -> 作废字号缓存 +
 *     lv_obj_refresh_self_size（内部跑一次完整的 freetype lv_text_get_size_attributes）
 *     + 往显示对象挂一个 UPDATE_LAYOUT_COMPLETED 回调（malloc）。这是当初 text/refr
 *     两个桶加起来 300 多毫秒的主要来源，也是加这个快路径的动机。
 *   - **canvas / image 几乎免费**：lv_canvas_class 继承 lv_image_class，STYLE_CHANGED
 *     走 lv_image_event（widgets/image/lv_image.c:797）。src 不是 SYMBOL 时只调
 *     lv_obj_refresh_ext_draw_size，而瓦片/POI 没有 rotation/scale，REFR_EXT_DRAW_SIZE
 *     算出来还是 0，和旧值相等 -> 连 invalidate 都不发（core/lv_obj_draw.c:420）。
 *
 * ③ 其实可以省：lv_obj_mark_layout_as_dirty 除了置自己的 layout_inv，还会置
 * lv_obj_get_screen(obj) 的 scr_layout_inv 并给显示发 REFR_REQUEST（lv_obj_pos.c:371），
 * 屏幕那一级本来就已经脏了。这里照抄一份是为了和 refresh_style 逐行对应，好对照排查。
 *
 * 风险：这是在替 LVGL 做它内部的事。如果哪天 LV_STYLE_X/Y 的标志位变了（比如加上
 * LAYER_UPDATE / EXT_DRAW_UPDATE），这里就得跟着补对应的调用。 */
static void amap_obj_move_fast(lv_obj_t *obj, int32_t x, int32_t y)
{
    lv_obj_enable_style_refresh(false);
    lv_obj_set_pos(obj, x, y);      /* 值照写进 local style，只是不触发刷新 */
    lv_obj_enable_style_refresh(true);

    lv_obj_mark_layout_as_dirty(obj);                     /* ② 的后半，事件不发 */
    lv_obj_mark_layout_as_dirty(lv_obj_get_parent(obj));  /* ③ */
}
#endif

static void awk_render_draw_text_adapter_impl(uint32_t map_id, awk_point_t center, const char *text, const awk_paint_style_t *style)
{
    (void)map_id;
    if (!text || !style) {
        return;
    }
    if (text_label_count >= AMAP_MAX_TEXT_LABEL) {
        printf("⚠️ 文字标签数量超过上限 %d，丢弃\n", AMAP_MAX_TEXT_LABEL);
        return;
    }

    // 文字样式
    const lv_font_t *font = amap_get_text_font(style);
    uint32_t argb = style->color;
    uint8_t a = (argb >> 24) & 0xFF;
    uint8_t r = (argb >> 16) & 0xFF;
    uint8_t g = (argb >> 8) & 0xFF;
    uint8_t b = argb & 0xFF;
    uint32_t font_size = (style->text_style.font_size > 0) ? style->text_style.font_size : AMAP_FREETYPE_FONT_SIZE;

    /* 按 (文字, 字体, 字号) 找槽位。先比 hash 再 strcmp 确认，碰撞的概率极低但确认
     * 这一步不能省。
     * 必须要求 !used：同一帧里两处出现同名文字（两个同名 POI）时，第二个得另开一个
     * 槽位，否则两个会叠成同一个 label、少画一个。
     * strcmp 直接拿 label 自己那份字符串比 —— lv_label_set_text 内部会拷贝一份到
     * label 自己的缓冲，所以 lv_label_get_text 拿到的就是上次设进去的值。 */
    uint32_t hash = amap_text_hash(text);
    int slot = -1;
    for (int i = 0; i < text_slot_top; i++) {
        amap_text_slot_t *s = &text_slot[i];
        if (!s->used && s->hash == hash && s->font == font && s->font_size == font_size &&
            s->label != NULL && strcmp(lv_label_get_text(s->label), text) == 0) {
            slot = i;
            break;
        }
    }

    if (slot >= 0) {
        AMAP_PERF_INC(text_hit);    /* 内容没变，只挪位置，不碰文字布局 */
    } else {
        AMAP_PERF_INC(text_miss);   /* 真要 set_text，这个 label 本帧会重排一次 */
        /* 挑槽位：本帧还没占到（上一帧残留或从来没建过）的槽位里，最久没用的那个。
         * 本帧已经占了的槽位不动 —— 淘汰一个还在屏上的 label，等于下一帧又要为它重排一次。 */
        for (int i = 0; i < text_slot_top; i++) {
            if (!text_slot[i].used && (slot < 0 || text_slot[i].seq < text_slot[slot].seq)) {
                slot = i;
            }
        }
        if (slot < 0) {
            if (text_slot_top >= AMAP_MAX_TEXT_LABEL) {
                return;     /* 池满且全在用（调用方本来就有 128 条上限），放弃这一条 */
            }
            slot = text_slot_top++;
            text_slot[slot].label = lv_label_create(amap_map_parent());
            lv_obj_remove_flag(text_slot[slot].label, LV_OBJ_FLAG_SCROLLABLE);
            text_label_style[slot].valid = false;   // 新对象，样式缓存作废

            /* long_mode 是常量，只在建对象时设一次，不要每帧设。
             * lv_label_set_long_mode 没有"值没变就跳过"的快速路径，它无条件调
             * lv_label_mark_need_refr_text：作废该 label 的字号缓存、invalidate、
             * 再往显示对象上挂一个 UPDATE_LAYOUT_COMPLETED 回调（内部 malloc 一个
             * 事件描述符），等这轮布局跑完再对它做一次完整的 lv_label_refr_text。
             * 每帧对上百个 label 各来一遍是纯白干——long_mode 一直是 CLIP。 */
            lv_label_set_long_mode(text_slot[slot].label, LV_LABEL_LONG_MODE_CLIP);
        }
        lv_label_set_text(text_slot[slot].label, text);
        text_slot[slot].hash = hash;
        text_slot[slot].font = font;
        text_slot[slot].font_size = font_size;
    }

    amap_text_slot_t *s = &text_slot[slot];
    lv_obj_t *label = s->label;
    s->used = true;
    s->seq = ++text_slot_seq;
    text_label_count++;

    lv_obj_remove_flag(label, LV_OBJ_FLAG_HIDDEN);
    /* z 序登记（代替老的 lv_obj_move_foreground，见 s_z_obj 处的说明）。
     * 和 POI 共用同一个计数器，所以两者的相对层级 = SDK 回调顺序。 */
    if (s_z_count < AMAP_Z_MAX) {
        s_z_obj[s_z_count++] = label;
    }

    amap_text_style_t *st = &text_label_style[slot];
    if (!st->valid || st->font != font) {
        lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
        st->font = font;
    }
    if (!st->valid || st->argb != argb) {
        lv_obj_set_style_text_color(label, lv_color_make(r, g, b), LV_PART_MAIN);
        lv_obj_set_style_text_opa(label, a, LV_PART_MAIN);
        st->argb = argb;
    }

    // 量文字尺寸，按 align 把中心点换算成左上角（走缓存，省掉 freetype 逐字量尺寸）
    lv_point_t size;
    int32_t line_height = 0;

    amap_measure_text_cached(text, font, font_size, &size, &line_height);

    int32_t x = center.x;
    int32_t y = center.y - size.y / 2;
    switch (style->text_style.align) {
    case AWK_ALIGN_STYLE_LEFT:
        x = center.x;
        break;
    case AWK_ALIGN_STYLE_RIGHT:
        x = center.x - size.x;
        break;
    case AWK_ALIGN_STYLE_CENTER:
    default:
        x = center.x - size.x / 2;
        break;
    }

    if (!st->valid || st->x != x || st->y != y) {
#if AMAP_POS_FASTPATH
        amap_obj_move_fast(label, x, y);
        AMAP_PERF_INC(text_fast);
#else
        lv_obj_set_pos(label, x, y);
#endif
        st->x = x;
        st->y = y;
    }
    if (!st->valid || st->w != size.x || st->h != size.y) {
        lv_obj_set_size(label, size.x, size.y);
        st->w = size.x;
        st->h = size.y;
    }
    st->valid = true;
}

static void awk_render_draw_text_adapter(uint32_t map_id, awk_point_t center, const char *text, const awk_paint_style_t *style)
{
    AMAP_PERF_T0();
    awk_render_draw_text_adapter_impl(map_id, center, text, style);
    AMAP_PERF_ADD(text);
}
static void awk_render_point_adapter(uint32_t map_id, awk_point_t *point, uint32_t point_size, const awk_paint_style_t *style)
{
    // 因为还未用到，所以还未实现该功能（v9 中 lv_draw_rect 需要 layer 上下文，见 polyline 实现）
    (void)map_id;
    (void)point;
    (void)point_size;
    (void)style;
    INFO_PRINTF("render point start (not implemented)\n");
}
bool first_polyline = 1;
int linenum = 0;

static void awk_render_polyline_adapter(uint32_t map_id, awk_point_t *points, uint32_t point_size, const awk_paint_style_t *style)
{
    (void)map_id;
    if (!s_navi_draw_route) {
        return;     // 没按导航按钮 / 导航没起来，保持老行为：不画
    }
    if (points == NULL || point_size < 2) {
        return;
    }
    if (s_poly_mapi >= AMAP_POLY_MAX) {
        return;     // 本帧折线数超上限，多余的不画（正常导航只有 1~2 条）
    }

    amap_poly_slot_t *slot = &s_poly_pool[s_poly_mapi];

    /* 首次用到该槽：建对象。满屏、透明背景、不吃触摸
     * （clickable 必须去掉，否则这层会抢走拖地图的手势）。 */
    if (slot->obj == NULL) {
        slot->obj = lv_line_create(amap_map_parent());
        if (slot->obj == NULL) {
            return;
        }
        lv_obj_remove_flag(slot->obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_pos(slot->obj, 0, 0);
        lv_obj_set_size(slot->obj, map_hor, map_ver);
        lv_obj_set_style_bg_opa(slot->obj, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(slot->obj, 0, 0);
        lv_obj_set_style_pad_all(slot->obj, 0, 0);
    }

    /* 点缓冲按需扩容（只增不减） */
    if (slot->cap < point_size) {
        if (slot->pts != NULL) {
            AMAP_FREE(slot->pts);
            slot->pts = NULL;
            slot->cap = 0;
        }
        slot->pts = (lv_point_precise_t *)AMAP_MALLOC(sizeof(lv_point_precise_t) * point_size);
        if (slot->pts == NULL) {
            INFO_PRINTF("polyline: pts malloc fail (%d)\n", (int)point_size);
            return;
        }
        slot->cap = point_size;
    }
    for (uint32_t i = 0; i < point_size; i++) {
        slot->pts[i].x = (lv_value_precise_t)points[i].x;
        slot->pts[i].y = (lv_value_precise_t)points[i].y;
    }
    lv_line_set_points(slot->obj, slot->pts, point_size);

    /* 样式：SDK 给的是 ARGB */
    uint32_t argb = (style != NULL) ? style->color : 0xFF1E90FF;
    uint8_t a = (uint8_t)((argb >> 24) & 0xFF);
    uint8_t r = (uint8_t)((argb >> 16) & 0xFF);
    uint8_t g = (uint8_t)((argb >> 8) & 0xFF);
    uint8_t b = (uint8_t)(argb & 0xFF);
    int32_t w = (style != NULL && style->width > 0) ? (int32_t)style->width : 6;

    lv_obj_set_style_line_color(slot->obj, lv_color_make(r, g, b), 0);
    lv_obj_set_style_line_opa(slot->obj, (lv_opa_t)a, 0);   // a=0 就是全透明，别兜底成不透明
    lv_obj_set_style_line_width(slot->obj, w, 0);
    lv_obj_set_style_line_rounded(slot->obj, true, 0);

    lv_obj_remove_flag(slot->obj, LV_OBJ_FLAG_HIDDEN);
    /* z 序登记：和 POI/文字共用一个数组，下标即本帧绘制顺序。
     * 路线在 SDK 的回调顺序里排在 POI/文字之前，所以天然压在它们下面。 */
    if (s_z_count < AMAP_Z_MAX) {
        s_z_obj[s_z_count++] = slot->obj;
    }
    s_poly_mapi++;

    INFO_PRINTF("polyline drawn: %d pts, color=0x%08X, width=%d\n",
                (int)point_size, argb, (int)w);
}
static void awk_render_polygon_adapter(uint32_t map_id, awk_point_t *points, uint32_t point_size, const awk_paint_style_t *style)
{
    // 目前没用到，所以此处还未写功能，要完善详情请见 polyline
    (void)map_id;
    (void)points;
    (void)point_size;
    (void)style;
    INFO_PRINTF("render polygon start (not implemented)\n");
}

static void awk_render_bitmap_adapter_impl(uint32_t map_id, awk_rect_area_t area, awk_bitmap_t bitmap, const awk_paint_style_t *style)
{
    (void)map_id;
    if (poi_mapi >= AMAP_POI_MAX) {
        printf("⚠️ POI 图标数量超过上限 %d，丢弃\n", AMAP_POI_MAX);
        return;
    }

    // 根据 bitmap.pixel_mode 确定 LVGL 颜色格式和每像素字节数（POI 图标通常是 RGBA8888 带 alpha）
    lv_color_format_t cf;
    int bpp;
    switch (bitmap.pixel_mode) {
    case AWK_PIXEL_MODE_RGB_565:
        cf = LV_COLOR_FORMAT_RGB565;
        bpp = 2;
        break;
    case AWK_PIXEL_MODE_RGB_888:
        cf = LV_COLOR_FORMAT_RGB888;
        bpp = 3;
        break;
    case AWK_PIXEL_MODE_ARGB_8888:   // [A,R,G,B]
    case AWK_PIXEL_MODE_RGBA_8888:   // [R,G,B,A]
    case AWK_PIXEL_MODE_BGRA_8888:   // [B,G,R,A] 与 LVGL ARGB8888 字节序一致
        cf = LV_COLOR_FORMAT_ARGB8888;   // LVGL 内存字节序 [B,G,R,A]
        bpp = 4;
        break;
    default:
        INFO_PRINTF("❌ 不支持的 bitmap pixel_mode=%d\n", bitmap.pixel_mode);
        return;
    }

    int slot = poi_mapi;
    poi_mapi++;

    // 复用像素 buffer（只有当前槽位容量不够时才重新分配）
    int buf_size = bitmap.width * bitmap.height * bpp;
    if (poi_buf_size[slot] < buf_size) {
        AMAP_FREE(poi_temp_buffer[slot]);
        poi_temp_buffer[slot] = AMAP_MALLOC(buf_size);
        poi_buf_size[slot] = buf_size;
    }
    uint8_t *dst = poi_temp_buffer[slot];
    if (!dst) {
        INFO_PRINTF("❌ POI buffer malloc fail\n");
        poi_buf_size[slot] = 0;
        return;
    }

    // RGBA8888([R,G,B,A]) / ARGB8888([A,R,G,B]) → LVGL ARGB8888([B,G,R,A])，交换 R/B 字节
    if (bitmap.pixel_mode == AWK_PIXEL_MODE_RGBA_8888 ||
        bitmap.pixel_mode == AWK_PIXEL_MODE_ARGB_8888) {
        for (uint32_t i = 0; i < bitmap.width * bitmap.height; i++) {
            const uint8_t *s = bitmap.buffer + i * 4;
            uint8_t *d = dst + i * 4;
            if (bitmap.pixel_mode == AWK_PIXEL_MODE_RGBA_8888) {
                d[0] = s[2];  // B
                d[1] = s[1];  // G
                d[2] = s[0];  // R
                d[3] = s[3];  // A
            } else {  // ARGB_8888
                d[0] = s[3];  // B
                d[1] = s[2];  // G
                d[2] = s[1];  // R
                d[3] = s[0];  // A
            }
        }
    } else {
        memcpy(dst, bitmap.buffer, buf_size);
    }

    // 复用 img_dsc 和 img 对象（HIDDEN 复用，不在渲染回调里 lv_obj_del 引发 OS 锁异常）
    if (poi_img_dsc[slot] == NULL) {
        poi_img_dsc[slot] = AMAP_MALLOC(sizeof(lv_img_dsc_t));
    }
    lv_img_dsc_t *dsc = poi_img_dsc[slot];
    if (!dsc) {
        return;
    }
    memset(dsc, 0, sizeof(lv_img_dsc_t));
    dsc->header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc->header.cf = cf;
    dsc->header.w = bitmap.width;
    dsc->header.h = bitmap.height;
    dsc->header.stride = bitmap.width * bpp;
    dsc->data_size = buf_size;
    dsc->data = dst;

    if (poi_img_obj[slot] == NULL) {
        poi_img_obj[slot] = lv_img_create(amap_map_parent());
        lv_obj_remove_flag(poi_img_obj[slot], LV_OBJ_FLAG_SCROLLABLE);
    }
    lv_obj_t *img = poi_img_obj[slot];
    lv_obj_remove_flag(img, LV_OBJ_FLAG_HIDDEN);
    /* z 序登记（代替老的 lv_obj_move_foreground，见 s_z_obj 处的说明）。
     * 登记在 set_pos/set_size/set_angle 之前，顺序只跟 SDK 回调顺序有关。 */
    if (s_z_count < AMAP_Z_MAX) {
        s_z_obj[s_z_count++] = img;
    }
    lv_img_set_src(img, dsc);
#if AMAP_POS_FASTPATH
    amap_obj_move_fast(img, area.x, area.y);
    AMAP_PERF_INC(poi_fast);
#else
    lv_obj_set_pos(img, area.x, area.y);
#endif
    lv_obj_set_size(img, area.width, area.height);
    /* 负号不能省。SDK 侧的约定是"正北为0、**逆时针**为正"：
     *   awk_map_point_overlay_t.angle / awk_paint_style_t.angle 两处注释都这么写，
     *   且 awk_navi_map_set_car_direction 算出来的是 (地图roll - heading)，
     *   正北朝上时就是 360-heading —— 反的。
     *   而 LVGL 的 lv_img_set_angle 是**顺时针**为正（lv_draw_sw_transform.c 里
     *   把 rotation 取负再算变换矩阵就是补偿这个）。不取负车标就是镜像的。 */
    lv_img_set_angle(img, -style->angle * 10);
}

static void awk_render_bitmap_adapter(uint32_t map_id, awk_rect_area_t area, awk_bitmap_t bitmap, const awk_paint_style_t *style)
{
    AMAP_PERF_T0();
    awk_render_bitmap_adapter_impl(map_id, area, bitmap, style);
    AMAP_PERF_ADD(poi);
}

// 地图背景色（由 awk_render_color_adapter 填充）。瓦片/canvas 的透明区域最终混合到
// 这个底色上（画布每帧先用它填底），所以必须记下来，否则透明边会变黑。
static uint8_t g_map_bg_r = 255, g_map_bg_g = 255, g_map_bg_b = 255;

// FNV-1a：轻量内容 hash，用来标识“同一张瓦片”。同一地理瓦片在拖动时 SVG 内容不变。
// 瓦片去重和渲染链表缓存都用它，所以放在 guard 外面。
//
// 上一版拆了 4 条独立链，但每条链仍是 `h ^= b; h *= prime`，**每字节还是要乘一次**，
// 乘法总量一点没少 —— 只是把延迟藏起来了。而这个核(-mcpu=r3v2)上卡住的是乘法
// 的"吞吐"不是"延迟"，所以实测只从 16ms 降到 10ms(1.6x)，不是 4x。
//
// 这一版一次吃 16 字节：4 条链各处理一个完整的 32 位字，每字节的乘法次数降到 1/4，
// 同时 4 条链互不依赖、延迟照样藏得住。
//
// 哈希值相对旧版会变，但缓存都在 RAM 里、开机重建，只影响开机后第一帧
// 全 miss 一次，没有持久化依赖。调用点只有 amap_map_record_tile 一处，
// 都是「key + buffer_size」一起比较。
static uint32_t amap_svg_content_hash(const char *buf, uint32_t len)
{
    const uint32_t P = 16777619u;

    /* 四条链用不同的初值，避免内容靠前且高度相似的 buffer 之间产生结构性碰撞 */
    uint32_t h0 = 2166136261u;
    uint32_t h1 = 2166136261u ^ 0x9e3779b9u;
    uint32_t h2 = 2166136261u ^ 0x85ebca6bu;
    uint32_t h3 = 2166136261u ^ 0xc2b2ae35u;
    uint32_t i  = 0;

    for (; i + 16 <= len; i += 16) {
        /* 用 memcpy 取 32 位：flatbuffer 的 buffer 不保证 4 字节对齐，
         * 直接强转 uint32_t* 取指在部分配置下会踩非对齐访问。 */
        uint32_t w0, w1, w2, w3;
        memcpy(&w0, buf + i,      4);
        memcpy(&w1, buf + i + 4,  4);
        memcpy(&w2, buf + i + 8,  4);
        memcpy(&w3, buf + i + 12, 4);
        h0 = (h0 ^ w0) * P;
        h1 = (h1 ^ w1) * P;
        h2 = (h2 ^ w2) * P;
        h3 = (h3 ^ w3) * P;
    }
    /* 尾巴（len 不是 16 的倍数）按字节补，保证任意长度都进哈希 */
    for (; i < len; i++) {
        h0 = (h0 ^ (uint8_t)buf[i]) * P;
    }

    /* 合并四条链后做一次雪崩。按字混合比按字节混合的扩散弱，
     * 这一步补上，避免"只差几个字节的两张瓦片"撞到一起。 */
    h0 ^= h1 * P;
    h2 ^= h3 * P;
    h0 ^= h2 * P;
    h0 ^= h0 >> 16;
    h0 *= 0x7feb352du;
    h0 ^= h0 >> 15;
    return h0;
}

/* ====================================================================================
 * FlatBuffer 瓦片（tile.fbs）的纯 C 只读访问器
 *
 * 为什么不用 flatc：flatc 只生成 C++（要 flatbuffers/flatbuffers.h），C 工程用不了；
 * flatcc 虽然生成 C，但它是另一个独立工具。其实这里根本不需要代码生成器——
 * FlatBuffers 的二进制布局由规范固定，与用哪个编译器生成代码无关，手写一百来行就够：
 *   buffer[0..3]      : u32 根表偏移（相对 buffer 起点）
 *   table[0..3]       : i32 soffset，vtable = table - soffset
 *   vtable[0..1] u16  : vtable 字节数
 *   vtable[2..3] u16  : table 字节数
 *   vtable[4+2*fid]   : 字段相对 table 的偏移，0 表示该字段缺省
 * 表/向量字段的槽位里放的是 u32 偏移，相对「槽位本身」。
 *
 * 正确性由 842_387_10.fb 对 842_387_10_from_fbs.svg 逐字节比对验证过（282 条 path、
 * 9 个 group、几何与配色完全一致）。
 * ==================================================================================== */

/* tile.fbs 的字段编号，取自 flatc 生成的 tile_generated.h（VT_x = 4 + 2 * 字段序号）。
 * 换 schema 时这几个常量要跟着改。 */
#define AMAP_FB_TILE_LAYERS        0   /* Tile.layers      : [Layer]  */
#define AMAP_FB_LAYER_DATA_TYPE    0   /* Layer.data_type  : uint8    */
#define AMAP_FB_LAYER_DATA         1   /* Layer.data       : LayerData(union) */
#define AMAP_FB_SVG_WIDTH          0   /* SVGLayer.width   : uint16   */
#define AMAP_FB_SVG_HEIGHT         1   /* SVGLayer.height  : uint16   */
#define AMAP_FB_SVG_VIEW_BOX       2   /* SVGLayer.view_box: ViewBox  */
#define AMAP_FB_SVG_RECT           3   /* SVGLayer.rect    : Rect     */
#define AMAP_FB_SVG_GROUPS         4   /* SVGLayer.groups  : [Group]  */
#define AMAP_FB_RECT_FILL          0   /* Rect.fill        : Color    */
#define AMAP_FB_GROUP_PATHS        0   /* Group.paths      : [Path]   */
#define AMAP_FB_GROUP_FILL         1   /* Group.fill       : Color    */
#define AMAP_FB_GROUP_STROKE       2   /* Group.stroke     : Color    */
#define AMAP_FB_GROUP_STROKE_W     3   /* Group.stroke_width : uint8  */
#define AMAP_FB_GROUP_DASHARRAY    4   /* Group.stroke_dasharray : [uint8] */
#define AMAP_FB_PATH_D             0   /* Path.d           : [uint8]  */

/* union LayerData 的成员编号（NONE=0, SVGLayer=1） */
#define AMAP_FB_LAYERDATA_SVGLayer 1

/* Color 结构体：red/green/blue/alpha 各 1 字节，共 4 字节 */
#define AMAP_FB_COLOR_SIZE         4

typedef struct {
    const uint8_t *base;    /* buffer 起点 */
    uint32_t size;          /* buffer 长度 */
} amap_fb_t;

typedef struct {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t alpha;
} amap_fb_color_t;

/* 一律走 memcpy：pi32v2 不支持非对齐访问，直接把字节指针强转成 u32 或 u16 指针解引用会出异常 */
static uint16_t amap_fb_u16(const uint8_t *p)
{
    uint16_t v;
    memcpy(&v, p, 2);
    return v;
}

static uint32_t amap_fb_u32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}

static int32_t amap_fb_i32(const uint8_t *p)
{
    int32_t v;
    memcpy(&v, p, 4);
    return v;
}

/* 校验 [p, p + n) 是否完全落在 buffer 内。所有解引用前都必须过这一关，
 * 否则拿 XML 字符串或路径串当 FlatBuffer 会直接野指针。 */
static bool amap_fb_ok(const amap_fb_t *fb, const uint8_t *p, uint32_t n)
{
    if (p == NULL || p < fb->base) {
        return false;
    }
    return (uint32_t)(p - fb->base) + n <= fb->size;
}

/**
 * @brief 取根表指针
 * @return 成功返回表地址，buffer 不是合法 FlatBuffer 时返回 NULL
 */
static const uint8_t *amap_fb_root(const amap_fb_t *fb)
{
    if (fb->size < 4) {
        return NULL;
    }
    uint32_t off = amap_fb_u32(fb->base);
    if (off < 4 || off + 4 > fb->size) {
        return NULL;
    }
    return fb->base + off;
}

/**
 * @brief 取表 tbl 里第 fid 个字段的地址
 * @return 字段地址；字段缺省（vtable 槽位为 0）或结构非法时返回 NULL
 *
 * soffset 可正可负，vtable 落在表之前或之后都合法（根表的 vtable 常被放到 buffer
 * 末尾即 soffset 为负，子表的 vtable 常在表前），所以只做范围校验、不对符号做假设。
 */
static const uint8_t *amap_fb_slot(const amap_fb_t *fb, const uint8_t *tbl, uint32_t fid)
{
    if (!amap_fb_ok(fb, tbl, 4)) {
        return NULL;
    }
    int32_t so = amap_fb_i32(tbl);
    uint32_t need = 4 + 2 * fid + 2;
    const uint8_t *vt = (const uint8_t *)((intptr_t)tbl - (intptr_t)so);
    if (!amap_fb_ok(fb, vt, need)) {
        return NULL;
    }
    if (amap_fb_u16(vt) < need) {
        return NULL;
    }
    uint16_t off = amap_fb_u16(vt + 4 + 2 * fid);
    if (off == 0) {
        return NULL;
    }
    const uint8_t *p = tbl + off;
    if (!amap_fb_ok(fb, p, 1)) {
        return NULL;
    }
    return p;
}

/* 槽位里存的是相对槽位本身的 u32 偏移，解出目标地址 */
static const uint8_t *amap_fb_indirect(const amap_fb_t *fb, const uint8_t *slot, uint32_t n)
{
    if (!amap_fb_ok(fb, slot, 4)) {
        return NULL;
    }
    uint32_t off = amap_fb_u32(slot);
    if (off < 4) {
        return NULL;
    }
    const uint8_t *p = slot + off;
    if (!amap_fb_ok(fb, p, n)) {
        return NULL;
    }
    return p;
}

/* 子表字段 */
static const uint8_t *amap_fb_sub(const amap_fb_t *fb, const uint8_t *tbl, uint32_t fid)
{
    return amap_fb_indirect(fb, amap_fb_slot(fb, tbl, fid), 4);
}

/**
 * @brief 取向量字段的首元素地址
 * @param elem_size 单个元素的字节数（uoffset 向量传 4，uint8 向量传 1）
 * @param len       输出：元素个数
 * @return 首元素地址；字段缺省或声明长度超出 buffer 时返回 NULL 且 *len = 0
 *
 * 这里必须按 elem_size 把声明长度核一遍：向量头里的长度是数据里写死的，
 * 不核对就按下标读会直接越界。
 */
static const uint8_t *amap_fb_vec(const amap_fb_t *fb, const uint8_t *tbl, uint32_t fid,
                                  uint32_t elem_size, uint32_t *len)
{
    const uint8_t *vec = amap_fb_indirect(fb, amap_fb_slot(fb, tbl, fid), 4);
    if (vec == NULL || elem_size == 0) {
        *len = 0;
        return NULL;
    }
    uint32_t n = amap_fb_u32(vec);
    const uint8_t *elems = vec + 4;
    uint32_t room = fb->size - (uint32_t)(elems - fb->base);   /* elems 已确认在 buffer 内 */
    if (n > room / elem_size) {
        *len = 0;
        return NULL;
    }
    *len = n;
    return elems;
}

/* 向量里第 idx 个元素（元素是子表偏移） */
static const uint8_t *amap_fb_vec_tbl(const amap_fb_t *fb, const uint8_t *vec, uint32_t len, uint32_t idx)
{
    if (vec == NULL || idx >= len) {
        return NULL;
    }
    return amap_fb_indirect(fb, vec + 4 * idx, 4);
}

/* 内联结构体字段（Color / ViewBox 这类没有 vtable 的） */
static const uint8_t *amap_fb_st(const amap_fb_t *fb, const uint8_t *tbl, uint32_t fid, uint32_t n)
{
    const uint8_t *p = amap_fb_slot(fb, tbl, fid);
    if (!amap_fb_ok(fb, p, n)) {
        return NULL;
    }
    return p;
}

static uint16_t amap_fb_u16_field(const amap_fb_t *fb, const uint8_t *tbl, uint32_t fid, uint16_t def)
{
    const uint8_t *p = amap_fb_slot(fb, tbl, fid);
    if (!amap_fb_ok(fb, p, 2)) {
        return def;
    }
    return amap_fb_u16(p);
}

static uint8_t amap_fb_u8_field(const amap_fb_t *fb, const uint8_t *tbl, uint32_t fid, uint8_t def)
{
    const uint8_t *p = amap_fb_slot(fb, tbl, fid);
    if (!amap_fb_ok(fb, p, 1)) {
        return def;
    }
    return *p;
}

/**
 * @brief 读一个内联 Color 结构体字段
 * @return 0 = 字段存在（*out 已填充），-1 = 字段缺省（SVG 里等价于 "none"）
 */
static int amap_fb_color(const amap_fb_t *fb, const uint8_t *tbl, uint32_t fid, amap_fb_color_t *out)
{
    const uint8_t *p = amap_fb_st(fb, tbl, fid, AMAP_FB_COLOR_SIZE);
    if (p == NULL) {
        return -1;
    }
    out->red = p[0];
    out->green = p[1];
    out->blue = p[2];
    out->alpha = p[3];
    return 0;
}

/**
 * @brief FlatBuffer 颜色 -> 0xAARRGGBB
 *
 * 渲染层对纯色属性是写死 opa = LV_OPA_COVER 的（颜色里的 alpha 会被丢掉），
 * 透明度只能通过独立的 *-opacity 传，这个打包只负责 RGB 那 24 位 + 保留 alpha 供
 * 调用方判断 "是否等于 none"。
 */
static uint32_t amap_fb_color_argb(const amap_fb_color_t *c)
{
    return ((uint32_t)c->alpha << 24) |
           ((uint32_t)c->red   << 16) |
           ((uint32_t)c->green <<  8) |
           ((uint32_t)c->blue);
}

/**
 * @brief 查一条 FBS 路径指令的参数个数和转换到 LVGL 后的点数
 *
 * FBS 的 Path.d 是 [cmd, arg0, arg1, ...] 的扁平字节数组，每个参数 1 字节（0..255）。
 * 参数个数与点数不是同一个东西：HLINE_TO 只有 1 个参数但产出 1 个点，
 * SQUARD_TO 有 2 个参数却要产出 2 个点（补出来的反射控制点）。
 *
 * @param cmd  FBS 的 SVGCommandType
 * @param args 输出：参数个数
 * @param pts  输出：写进 LVGL 路径的点数（CLOSE 也占 1 个点，渲染层是按点步进的）
 * @return 0 = 已知指令，-1 = 未知指令
 */
static int amap_fbs_path_cmd_info(uint8_t cmd, uint8_t *args, uint8_t *pts)
{
    switch (cmd) {
    case 0:
        *args = 0;
        *pts = 1;
        return 0;   /* CMD_CLOSE     */
    case 2:
        *args = 2;
        *pts = 1;
        return 0;   /* CMD_MOVE_TO   x,y               */
    case 4:
        *args = 2;
        *pts = 1;
        return 0;   /* CMD_LINE_TO   x,y               */
    case 6:
        *args = 1;
        *pts = 1;
        return 0;   /* CMD_HLINE_TO  x                 */
    case 8:
        *args = 1;
        *pts = 1;
        return 0;   /* CMD_VLINE_TO  y                 */
    case 10:
        *args = 4;
        *pts = 2;
        return 0;   /* CMD_QUARD_TO  cx,cy,x,y         */
    case 12:
        *args = 6;
        *pts = 3;
        return 0;   /* CMD_CUBIC_TO  c1x,c1y,c2x,c2y,x,y */
    case 14:
        *args = 2;
        *pts = 2;
        return 0;   /* CMD_SQUARD_TO x,y（控制点反射） */
    case 16:
        *args = 4;
        *pts = 3;
        return 0;   /* CMD_SCUBIC_TO c2x,c2y,x,y（首控制点反射） */
    default:
        return -1;
    }
}


/**
 * @brief 把 FlatBuffer 的 Path.d 字节流直接解成一条 lv_vector_path_t
 *
 * 旧路线是 d -> lv_svg_attr_values_list_t（float 中间表示，一个坐标 8 字节）-> DOM
 * -> lv_vector_path_t。样本瓦片里 3180 条路径总共才 37KB 的 d，平均一条 11.6 字节
 * （约 3~4 个点），中间表示的体量比数据本身还大，实测解析那段只占 40ms，真正的开销
 * 是那几次 PSRAM 分配。这里一趟到位，中间表示和 DOM 全省。
 *
 * 坐标全是绝对的 0..255 整数，所以 HLINE/VLINE 缺的那一维直接用当前点补全，
 * SQUARD/SCUBIC 缺的控制点按 SVG 规范用上一个同类控制点关于当前点做反射。
 *
 * @param path 目标路径，调用方负责创建/释放
 * @return 0 = 解析成功，-1 = 指令流非法（调用方应丢掉这条路径，不要渲染半截）
 */
static int amap_fbs_append_path(lv_vector_path_t *path, const uint8_t *d, uint32_t len)
{
    if (path == NULL || d == NULL || len == 0) {
        return -1;
    }

    /* 第一遍：校验指令流合法并数出 ops/points 条数，好把数组一次撑到位。
     * 任何一条对不上就整条放弃，不猜、不截断——宁可不画这条，也不能按错误的步长读越界。 */
    uint32_t i = 0;
    uint32_t nops = 0;
    uint32_t npts = 0;
    while (i < len) {
        uint8_t args, pts;
        if (amap_fbs_path_cmd_info(d[i], &args, &pts) != 0) {
            printf("fbs path: unknown cmd %u at %u/%u\n", d[i], (unsigned)i, (unsigned)len);
            return -1;
        }
        i++;
        if (i + (uint32_t)args > len) {
            printf("fbs path: truncated at %u/%u\n", (unsigned)i, (unsigned)len);
            return -1;
        }
        i += args;
        nops++;
        npts += pts;    /* CLOSE 会多算 1，多预留无害 */
    }
    if (nops == 0) {
        return -1;
    }
    lv_vector_path_reserve(path, nops, npts);

    float cx = 0.0f, cy = 0.0f;     /* 当前点 */
    float mx = 0.0f, my = 0.0f;     /* 当前子路径起点（MOVE_TO 记录，CLOSE 回退到它） */
    float qx = 0.0f, qy = 0.0f;     /* 上一个二次贝塞尔控制点 */
    float sx = 0.0f, sy = 0.0f;     /* 上一个三次贝塞尔第二控制点 */
    uint8_t prev = 0xFF;            /* 上一条 FBS 指令，用于判断能否反射 */

    i = 0;
    while (i < len) {
        uint8_t cmd = d[i++];
        uint8_t args, pts;
        if (amap_fbs_path_cmd_info(cmd, &args, &pts) != 0) {
            return -1;      /* 第一遍已校验，正常到不了这里 */
        }
        uint8_t a0 = (args > 0) ? d[i + 0] : 0;
        uint8_t a1 = (args > 1) ? d[i + 1] : 0;
        uint8_t a2 = (args > 2) ? d[i + 2] : 0;
        uint8_t a3 = (args > 3) ? d[i + 3] : 0;
        uint8_t a4 = (args > 4) ? d[i + 4] : 0;
        uint8_t a5 = (args > 5) ? d[i + 5] : 0;
        i += args;

        switch (cmd) {
        case 0: {   /* CMD_CLOSE */
            lv_vector_path_close(path);
            cx = mx;
            cy = my;
            break;
        }

        case 2: {   /* CMD_MOVE_TO */
            lv_fpoint_t pt = {(float)a0, (float)a1};
            lv_vector_path_move_to(path, &pt);
            mx = cx = pt.x;
            my = cy = pt.y;
            break;
        }

        case 4: {   /* CMD_LINE_TO */
            lv_fpoint_t pt = {(float)a0, (float)a1};
            lv_vector_path_line_to(path, &pt);
            cx = pt.x;
            cy = pt.y;
            break;
        }

        case 6: {   /* CMD_HLINE_TO：只有 x，y 沿用当前点 */
            lv_fpoint_t pt = {(float)a0, cy};
            lv_vector_path_line_to(path, &pt);
            cx = pt.x;
            break;
        }

        case 8: {   /* CMD_VLINE_TO：只有 y，x 沿用当前点 */
            lv_fpoint_t pt = {cx, (float)a0};
            lv_vector_path_line_to(path, &pt);
            cy = pt.y;
            break;
        }

        case 10: {  /* CMD_QUARD_TO  cx,cy,x,y */
            lv_fpoint_t c = {(float)a0, (float)a1};
            lv_fpoint_t e = {(float)a2, (float)a3};
            lv_vector_path_quad_to(path, &c, &e);
            qx = c.x;
            qy = c.y;
            cx = e.x;
            cy = e.y;
            break;
        }

        case 14: {  /* CMD_SQUARD_TO x,y，控制点是上一个二次控制点关于当前点的反射 */
            lv_fpoint_t c = {cx, cy};
            lv_fpoint_t e = {(float)a0, (float)a1};
            if (prev == 10 || prev == 14) {
                c.x = 2.0f * cx - qx;
                c.y = 2.0f * cy - qy;
            }
            lv_vector_path_quad_to(path, &c, &e);
            qx = c.x;
            qy = c.y;
            cx = e.x;
            cy = e.y;
            break;
        }

        case 12: {  /* CMD_CUBIC_TO  c1x,c1y,c2x,c2y,x,y */
            lv_fpoint_t c1 = {(float)a0, (float)a1};
            lv_fpoint_t c2 = {(float)a2, (float)a3};
            lv_fpoint_t e  = {(float)a4, (float)a5};
            lv_vector_path_cubic_to(path, &c1, &c2, &e);
            sx = c2.x;
            sy = c2.y;
            cx = e.x;
            cy = e.y;
            break;
        }

        case 16: {  /* CMD_SCUBIC_TO c2x,c2y,x,y，第一控制点是上一个第二控制点的反射 */
            lv_fpoint_t c1 = {cx, cy};
            lv_fpoint_t c2 = {(float)a0, (float)a1};
            lv_fpoint_t e  = {(float)a2, (float)a3};
            if (prev == 12 || prev == 16) {
                c1.x = 2.0f * cx - sx;
                c1.y = 2.0f * cy - sy;
            }
            lv_vector_path_cubic_to(path, &c1, &c2, &e);
            sx = c2.x;
            sy = c2.y;
            cx = e.x;
            cy = e.y;
            break;
        }

        default:
            return -1;
        }

        prev = cmd;
    }
    return 0;
}

/* ---- 同组子路径合并 ----
 * 同一组里的路径共用一套画笔，包围盒（含描边外扩）互不相交的路径并成一条，
 * 光栅化结果不变（每条子路径本来就是各自独立起笔/闭合的），但能省掉每条路径
 * 一次渲染对象分配、一次 dsc 挂任务和一次 GPU 提交。
 * 合并后的包围盒取并集，为了防止并集越并越大、把带裁剪渲染（路径级剔除）废掉，
 * 只合并包围盒彼此相邻的路径。 */
#define AMAP_FBS_MERGE_GAP        24     /* 两条路径包围盒的允许间距（瓦片局部像素） */
#define AMAP_FBS_MERGE_MAX_PATHS  24     /* 一条合并路径最多含多少条子路径 */
#define AMAP_FBS_MERGE_MAX_DBYTES 2048   /* 一条合并路径的 d 字节上限 */

static void amap_fbs_expand_bounds(const lv_area_t *b, float pad, float out[4])
{
    out[0] = (float)b->x1 - pad;
    out[1] = (float)b->y1 - pad;
    out[2] = (float)b->x2 + pad;
    out[3] = (float)b->y2 + pad;
}

/* gap > 0 时用于"相邻"判断，gap == 0 时用于"相交"判断 */
static bool amap_fbs_bounds_isect(const float a[4], const float b[4], float gap)
{
    return !(a[2] + gap < b[0] || b[2] + gap < a[0] ||
             a[3] + gap < b[1] || b[3] + gap < a[1]);
}

/**
 * @brief FlatBuffer 的 SVGLayer 直接构造渲染对象链表（跳过 SVG DOM）
 *
 * 对应关系：SVGLayer -> 视口（width height viewBox）+ 可选底色矩形
 *           Group    -> 组（fill stroke stroke-width stroke-dasharray）
 *           Path     -> 组里的一条路径
 *
 * 为什么不建 DOM：DOM 建出来只被 lv_svg_render_create 走一遍，紧接着整棵删掉。
 * 实测这条链（build 206ms + rend 265ms + domdel 172ms）占整帧 2694ms 的 24%，
 * 而其中"解析 d 字节流"只占 40ms——开销全在每条路径那几次 PSRAM 分配上
 * （3180 条路径平均 11.6 字节，约 9 次分配/条，其中 5 次是 DOM 这一层带来的）。
 *
 * @return 成功返回链表头（调用方用 lv_svg_render_delete 释放），失败返回 NULL
 */
static lv_svg_render_obj_t *amap_fbs_build_render_list(const amap_fb_t *fb, const uint8_t *sv)
{
    uint16_t w = amap_fb_u16_field(fb, sv, AMAP_FB_SVG_WIDTH, 0);
    uint16_t h = amap_fb_u16_field(fb, sv, AMAP_FB_SVG_HEIGHT, 0);
    if (w == 0 || h == 0) {
        printf("fbs: bad svg layer size %ux%u\n", w, h);
        return NULL;
    }

    /* viewBox 用 (0, 0, max_x, max_y)。schema 里 ViewBox 只存 max，min 恒为 0。
     * max 为 0 时退化成 (0,0,w,h)，否则 scale = w/0 会算出 inf 把整幅图放大到看不见。 */
    const uint8_t *vb = amap_fb_st(fb, sv, AMAP_FB_SVG_VIEW_BOX, 4);
    float view_box[4] = {0.0f, 0.0f, (float)w, (float)h};
    const float *view_box_ptr = NULL;
    if (vb != NULL && amap_fb_u16(vb) != 0 && amap_fb_u16(vb + 2) != 0) {
        view_box[2] = (float)amap_fb_u16(vb);
        view_box[3] = (float)amap_fb_u16(vb + 2);
        view_box_ptr = view_box;    /* 只有需要缩放时才把 viewBox 交给渲染层 */
    }

    lv_svg_flat_viewport_t view = {
        .width = (float)w,
        .height = (float)h,
        .view_box = view_box_ptr,
    };
    lv_svg_flat_builder_t *b = lv_svg_flat_create(&view);
    if (b == NULL) {
        return NULL;
    }

    /* 底色矩形（整块瓦片的背景色）。没有该字段就不画。 */
    const uint8_t *rc = amap_fb_sub(fb, sv, AMAP_FB_SVG_RECT);
    if (rc != NULL) {
        amap_fb_color_t rc_fill;
        if (amap_fb_color(fb, rc, AMAP_FB_RECT_FILL, &rc_fill) == 0) {
            lv_svg_flat_rect_t r = {
                .x = 0.0f,
                .y = 0.0f,
                .width = (float)w,
                .height = (float)h,
                .fill = amap_fb_color_argb(&rc_fill),
            };
            lv_svg_flat_add_rect(b, &r);
        }
    }

    uint32_t ngroups = 0;
    const uint8_t *groups = amap_fb_vec(fb, sv, AMAP_FB_SVG_GROUPS, 4, &ngroups);
    for (uint32_t g = 0; g < ngroups; g++) {
        const uint8_t *gr = amap_fb_vec_tbl(fb, groups, ngroups, g);
        if (gr == NULL) {
            continue;
        }

        amap_fb_color_t g_fill, g_stroke;
        bool has_fill = (amap_fb_color(fb, gr, AMAP_FB_GROUP_FILL, &g_fill) == 0);
        bool has_stroke = (amap_fb_color(fb, gr, AMAP_FB_GROUP_STROKE, &g_stroke) == 0);

        uint32_t np = 0;
        const uint8_t *paths = amap_fb_vec(fb, gr, AMAP_FB_GROUP_PATHS, 4, &np);

        /* 虚线数组是 uint8，渲染层要的是 float。条数一般就 2~4 个，栈上放得下；
         * 超了才去堆上要一块，begin_group 会立刻拷走，随后就还。 */
        uint32_t dl = 0;
        const uint8_t *da = amap_fb_vec(fb, gr, AMAP_FB_GROUP_DASHARRAY, 1, &dl);
        float dash_buf[8];
        float *dash = NULL;
        uint32_t dash_len = 0;
        if (dl > 0 && da != NULL) {
            dash = (dl <= (sizeof(dash_buf) / sizeof(dash_buf[0]))) ? dash_buf
                   : lv_malloc(sizeof(float) * dl);
            if (dash != NULL) {
                for (uint32_t k = 0; k < dl; k++) {
                    dash[k] = (float)da[k];
                }
                dash_len = dl;
            }
        }

        lv_svg_flat_paint_t paint = {
            .fill = has_fill ? amap_fb_color_argb(&g_fill) : 0,
            .stroke = has_stroke ? amap_fb_color_argb(&g_stroke) : 0,
            /* stroke_width = 0 在 SVG 里等价于不描边，不推该属性即可 */
            .stroke_width = (float)amap_fb_u8_field(fb, gr, AMAP_FB_GROUP_STROKE_W, 0),
            .dash = dash_len ? dash : NULL,
            .dash_len = dash_len,
        };
        lv_svg_flat_begin_group(b, &paint, np);

        if (dash != NULL && dash != dash_buf) {
            lv_free(dash);
        }

        /* 描边以路径为中心向两侧各扩 width/2，斜接拐角还会再外扩一点，合并判断里
         * 按 2*width 保守外扩：宁可少并一条，也不能让两条实际相交的路径并在一起
         * （半透明描边叠加一次和两次颜色不一样）。 */
        float merge_pad = 1.0f;
        if (has_stroke && ((paint.stroke >> 24) & 0xFF) != 0) {
            float sw = (paint.stroke_width > 0.0f) ? paint.stroke_width : 1.0f;
            merge_pad = sw * 2.0f + 1.0f;
        }

        lv_vector_path_t *acc = NULL;   /* 本组正在累积的合并路径 */
        lv_area_t acc_bounds;           /* 已并入子路径的并集包围盒 */
        uint32_t acc_paths = 0;
        uint32_t acc_dbytes = 0;

        for (uint32_t p = 0; p < np; p++) {
            const uint8_t *pa = amap_fb_vec_tbl(fb, paths, np, p);
            if (pa == NULL) {
                continue;
            }
            uint32_t dlen = 0;
            const uint8_t *d = amap_fb_vec(fb, pa, AMAP_FB_PATH_D, 1, &dlen);
            if (d == NULL || dlen == 0) {
                continue;
            }

            lv_vector_path_t *path = lv_vector_path_create(LV_VECTOR_PATH_QUALITY_MEDIUM);
            if (path == NULL) {
                continue;
            }
            AMAP_PERF_T0_SUB();
            int rc_parse = amap_fbs_append_path(path, d, dlen);
            AMAP_PERF_ADD_SUB(build_pl);
            if (rc_parse != 0) {
                /* 单条路径坏掉就跳过这条，不连累整块瓦片 */
                lv_vector_path_delete(path);
                continue;
            }
            AMAP_PERF_INC(paths);
            AMAP_PERF_ADDV(pbytes, dlen);

            lv_area_t bnd;
            lv_vector_path_get_bounding(path, &bnd);
            bool merged = false;
            if (acc != NULL && acc_paths < AMAP_FBS_MERGE_MAX_PATHS &&
                acc_dbytes + dlen <= AMAP_FBS_MERGE_MAX_DBYTES) {
                float acc_e[4];
                float p_e[4];
                amap_fbs_expand_bounds(&acc_bounds, merge_pad, acc_e);
                amap_fbs_expand_bounds(&bnd, merge_pad, p_e);
                if (!amap_fbs_bounds_isect(acc_e, p_e, 0.0f) &&
                    amap_fbs_bounds_isect(acc_e, p_e, AMAP_FBS_MERGE_GAP)) {
                    lv_vector_path_append_path(acc, path);
                    lv_vector_path_delete(path);
                    acc_bounds.x1 = (bnd.x1 < acc_bounds.x1) ? bnd.x1 : acc_bounds.x1;
                    acc_bounds.y1 = (bnd.y1 < acc_bounds.y1) ? bnd.y1 : acc_bounds.y1;
                    acc_bounds.x2 = (bnd.x2 > acc_bounds.x2) ? bnd.x2 : acc_bounds.x2;
                    acc_bounds.y2 = (bnd.y2 > acc_bounds.y2) ? bnd.y2 : acc_bounds.y2;
                    acc_paths++;
                    acc_dbytes += dlen;
                    merged = true;
                }
            }
            if (merged) {
                continue;
            }

            if (acc != NULL) {
                lv_svg_flat_add_path(b, acc);   /* 所有权转移给渲染对象 */
            }
            acc = path;
            acc_bounds = bnd;
            acc_paths = 1;
            acc_dbytes = dlen;
        }

        if (acc != NULL) {
            lv_svg_flat_add_path(b, acc);
        }
    }

    return lv_svg_flat_finish(b);
}

/**
 * @brief FlatBuffer 瓦片渲染（jlgpu 矢量路径）
 *
 * bitmap.buffer 是 FlatBuffer 二进制（不是 XML 字符串），直接解。
 *
 * 渲染方式：把解析出来的绘制任务挂到整屏画布对应的 layer 上，走
 * lv_draw_vector -> LV_DRAW_TASK_TYPE_VECTOR -> lv_draw_jlgpu_vector。
 * 这里不复用 lv_image + SVG 解码器，是因为那会强制走一遍 lv_svg_load_data 的 XML
 * 解析，正好把 FlatBuffer 省下来的开销又加回去。
 *
 * 回调里不直接画：先把每张源瓦片的落点记到 s_map_entries，commit 时统一落笔，
 * 这样平移帧才能复用上一帧像素（见 amap_map_commit）。
 */

/* ---- 解析结果缓存实现 ----
 * 下面的函数都放在这里：建链表要用 amap_fb_* 和 amap_fbs_build_render_list，
 * 它们的定义在文件前半部分之后。 */

static void amap_map_rcache_clear_one(amap_map_rcache_t *c)
{
    if (c->lists != NULL) {
        for (uint32_t i = 0; i < c->nlists; i++) {
            if (c->lists[i] != NULL) {
                lv_svg_render_delete(c->lists[i]);
            }
        }
        lv_free(c->lists);
    }
    lv_memzero(c, sizeof(*c));
}

static amap_map_rcache_t *amap_map_rcache_find(uint32_t key, uint32_t size)
{
    for (int i = 0; i < AMAP_MAP_RCACHE_MAX; i++) {
        amap_map_rcache_t *c = &s_map_rcache[i];
        if (c->lists != NULL && c->key == key && c->size == size) {
            return c;
        }
    }
    return NULL;
}

/* 标记"本帧要用"，防止它在本帧被回收 */
static void amap_map_rcache_touch(uint32_t key, uint32_t size)
{
    amap_map_rcache_t *c = amap_map_rcache_find(key, size);
    if (c != NULL) {
        c->used = true;
    }
}

/* 找一个可写的槽位：空闲槽优先，其次是本帧还没用过的（上一帧留下的）槽位。 */
static amap_map_rcache_t *amap_map_rcache_slot(void)
{
    amap_map_rcache_t *victim = NULL;
    for (int i = 0; i < AMAP_MAP_RCACHE_MAX; i++) {
        amap_map_rcache_t *c = &s_map_rcache[i];
        if (c->lists == NULL) {
            return c;
        }
        if (!c->used && victim == NULL) {
            victim = c;
        }
    }
    if (victim != NULL) {
        amap_map_rcache_clear_one(victim);
    }
    return victim;
}

static void amap_map_rcache_frame_begin(void)
{
    AMAP_PERF_T0();
    for (int i = 0; i < AMAP_MAP_RCACHE_MAX; i++) {
        amap_map_rcache_t *c = &s_map_rcache[i];
        if (c->lists != NULL && !c->used) {
            amap_map_rcache_clear_one(c);
        }
        c->used = false;
    }
    AMAP_PERF_ADD(render_del);
}

/* 解析一整张瓦片，给每个 SVGLayer 建一条渲染对象链表。只在中标时调用。 */
static bool amap_map_rcache_build(amap_map_rcache_t *c, uint32_t key, uint32_t size,
                                  const uint8_t *payload)
{
    amap_fb_t fb = { payload, size };
    const uint8_t *tile = amap_fb_root(&fb);
    if (tile == NULL) {
        return false;
    }

    /* 设备离线包（.SVT）根表字段布局与 tile.fbs 不同，两个编号都试，顺序不能反，
     * 理由见 amap_map_record_tile 与 amap_map_render_entry 里的详细注释。 */
    uint32_t nlayers = 0;
    const uint8_t *layers = amap_fb_vec(&fb, tile, 3, 4, &nlayers);
    if (nlayers == 0) {
        uint32_t n2 = 0;
        const uint8_t *l2 = amap_fb_vec(&fb, tile, AMAP_FB_TILE_LAYERS, 4, &n2);
        if (l2 != NULL && n2 > 0) {
            layers = l2;
            nlayers = n2;
        }
    }
    if (layers == NULL || nlayers == 0) {
        return false;
    }

    lv_svg_render_obj_t **lists = lv_zalloc(sizeof(*lists) * nlayers);
    if (lists == NULL) {
        return false;
    }

    bool any = false;
    for (uint32_t i = 0; i < nlayers; i++) {
        const uint8_t *ly = amap_fb_vec_tbl(&fb, layers, nlayers, i);
        if (ly == NULL) {
            continue;
        }
        if (amap_fb_u8_field(&fb, ly, AMAP_FB_LAYER_DATA_TYPE, 0) != AMAP_FB_LAYERDATA_SVGLayer) {
            continue;
        }
        const uint8_t *sv = amap_fb_sub(&fb, ly, AMAP_FB_LAYER_DATA);
        if (sv == NULL) {
            continue;
        }

        AMAP_PERF_T0();
        lv_svg_render_obj_t *list = amap_fbs_build_render_list(&fb, sv);
        AMAP_PERF_ADD(build);
        if (list == NULL) {
            continue;
        }
        lists[i] = list;
        any = true;
    }

    if (!any) {
        lv_free(lists);
        return false;
    }

    c->key    = key;
    c->size   = size;
    c->lists  = lists;
    c->nlists = nlayers;
    c->used   = true;
    return true;
}

/* 取本瓦片的渲染链表：命中直接返回；未命中就解析进一个槽位。
 * payload 为 NULL 表示记录时缓存已经在（绘制时不会再读 payload），
 * 这时未命中就只能放弃这一帧。 */
static amap_map_rcache_t *amap_map_rcache_get(uint32_t key, uint32_t size,
        const uint8_t *payload)
{
    amap_map_rcache_t *c = amap_map_rcache_find(key, size);
    if (c != NULL) {
        AMAP_PERF_INC(rcache_hit);
        c->used = true;
        return c;
    }
    if (payload == NULL) {
        return NULL;
    }

    c = amap_map_rcache_slot();
    if (c == NULL) {
        return NULL;    /* 本帧槽位全在用，调用方走临时的路 */
    }
    if (!amap_map_rcache_build(c, key, size, payload)) {
        return NULL;
    }
    return c;
}

/* 把一张源瓦片的渲染链表按缩放矩阵画进整屏画布的 clip 区域。
 * layer 由 amap_map_commit 整帧 init/finish 一次，这里只换裁剪区、挂任务。 */
static void amap_map_render_entry(const amap_map_entry_t *e, const lv_area_t *clip,
                                  lv_layer_t *layer)
{
    if (clip->x1 > clip->x2 || clip->y1 > clip->y2) {
        return;
    }

    amap_map_rcache_t tmp;
    amap_map_rcache_t *rc = amap_map_rcache_get(e->key, e->size, e->payload);
    bool is_tmp = false;
    if (rc == NULL) {
        if (e->payload == NULL) {
            return;
        }
        /* 槽位不够时退回旧做法：建一份临时的，画完就删 */
        lv_memzero(&tmp, sizeof(tmp));
        if (!amap_map_rcache_build(&tmp, e->key, e->size, e->payload)) {
            return;
        }
        rc = &tmp;
        is_tmp = true;
    }

    /* 整张瓦片的变换：把格子中心对到它在屏幕上的位置，再缩放，需要时绕这个
     * 中心转 roll（车头朝上）。
     * LVGL 的矩阵是列向量左乘，而 lv_matrix_xxx 是右乘，所以按调用顺序写下来
     *   translate(ac) * rotate(-roll) * scale(s) * translate(-pc)
     * 作用到瓦片内的点 p 上是 ac + R(roll) * ((p - pc) * s)。
     * 不旋转时仍走原来的整数落点，避免改变现有画面（浮点反推会有亚像素偏差）。 */
    lv_matrix_t matrix;
    lv_matrix_identity(&matrix);
    if (s_map_roll_deg == 0.0f) {
        lv_matrix_translate(&matrix, (float)e->ox, (float)e->oy);
        lv_matrix_scale(&matrix, e->sx, e->sy);
    } else {
        lv_matrix_translate(&matrix, e->acx, e->acy);
        lv_matrix_rotate(&matrix, -s_map_roll_deg);
        lv_matrix_scale(&matrix, e->sx, e->sy);
        lv_matrix_translate(&matrix, -e->pcx, -e->pcy);
    }

    /* lv_draw_vector 取的是调用时刻 layer->_clip_area；dsc 的 scissor 也要同步。 */
    layer->_clip_area = *clip;
    layer->phy_clip_area = *clip;

    for (uint32_t i = 0; i < rc->nlists; i++) {
        lv_svg_render_obj_t *list = rc->lists[i];
        if (list == NULL) {
            continue;
        }
        AMAP_PERF_INC(layers);

        lv_draw_vector_dsc_t *dsc = lv_draw_vector_dsc_create(layer);
        if (dsc == NULL) {
            continue;
        }
        dsc->ctx->scissor_area = *clip;
        lv_draw_vector_dsc_set_transform(dsc, &matrix);

        AMAP_PERF_T0();
        /* 带裁剪的渲染：整条路径都在重画区域外就不提交，边条重画时省得多 */
        lv_draw_svg_render_clipped(dsc, list, clip);
        lv_draw_vector(dsc);
        AMAP_PERF_ADD(vec);
        lv_draw_vector_dsc_delete(dsc);
    }

    if (is_tmp) {
        amap_map_rcache_clear_one(&tmp);
    }
}

static bool amap_map_area_isect(lv_area_t *r, const lv_area_t *a, const lv_area_t *b)
{
    r->x1 = (a->x1 > b->x1) ? a->x1 : b->x1;
    r->y1 = (a->y1 > b->y1) ? a->y1 : b->y1;
    r->x2 = (a->x2 < b->x2) ? a->x2 : b->x2;
    r->y2 = (a->y2 < b->y2) ? a->y2 : b->y2;
    return r->x1 <= r->x2 && r->y1 <= r->y2;
}

/* 整屏画布按 (dx, dy) 平移像素：new(x,y) = old(x-dx, y-dy)。
 * 行方向必须按移动方向选遍历顺序，否则 dy≠0 时后写的行会盖掉还没读的源行。
 * 行内的水平重叠交给 memmove。 */
static void amap_map_scroll_canvas(int32_t dx, int32_t dy)
{
    const int32_t W = map_hor;
    const int32_t H = map_ver;

    /* 纯垂直平移（拖动时最常见的主方向）没有列偏移，源/目标是一整块连续内存，
     * 一次 memmove 比逐行 memmove 少 H 次调用和 H 次边界判断。 */
    if (dx == 0) {
        if (dy == 0) {
            return;
        }
        int32_t rows = (dy > 0) ? (H - dy) : (H + dy);
        if (rows <= 0) {
            return;
        }
        uint16_t *dst = (dy > 0) ? (s_map_buf + (uint32_t)dy * W) : s_map_buf;
        const uint16_t *src = (dy > 0) ? s_map_buf : (s_map_buf + (uint32_t)(-dy) * W);
        memmove(dst, src, (size_t)rows * W * sizeof(uint16_t));
        return;
    }

    int32_t len   = (dx > 0) ? (W - dx) : (W + dx);   /* dx = 0 时就是 W */
    int32_t dst_x = (dx > 0) ? dx : 0;
    int32_t src_x = (dx > 0) ? 0 : -dx;
    if (len <= 0) {
        return;
    }
    if (dy >= 0) {
        /* 源行在目标行上方：从下往上搬 */
        for (int32_t y = H - 1; y >= 0; y--) {
            int32_t sy = y - dy;
            if (sy < 0) {
                continue;   /* 新露出的横条，留给重画 */
            }
            memmove(s_map_buf + (uint32_t)y * W + dst_x,
                    s_map_buf + (uint32_t)sy * W + src_x,
                    (size_t)len * sizeof(uint16_t));
        }
    } else {
        /* 源行在目标行下方：从上往下搬 */
        for (int32_t y = 0; y < H; y++) {
            int32_t sy = y - dy;
            if (sy >= H) {
                continue;
            }
            memmove(s_map_buf + (uint32_t)y * W + dst_x,
                    s_map_buf + (uint32_t)sy * W + src_x,
                    (size_t)len * sizeof(uint16_t));
        }
    }
}

static uint16_t amap_map_bg_u16(void)
{
    return lv_color_to_u16(lv_color_make(g_map_bg_r, g_map_bg_g, g_map_bg_b));
}

/* 把一块矩形填成地图底色（只用于滚动时露出的边条；整屏清底仍走 lv_canvas_fill_bg） */
static void amap_map_fill_rect(const lv_area_t *r)
{
    int32_t x1 = (r->x1 < 0) ? 0 : r->x1;
    int32_t y1 = (r->y1 < 0) ? 0 : r->y1;
    int32_t x2 = (r->x2 > map_hor - 1) ? map_hor - 1 : r->x2;
    int32_t y2 = (r->y2 > map_ver - 1) ? map_ver - 1 : r->y2;
    uint16_t c = amap_map_bg_u16();
    for (int32_t y = y1; y <= y2; y++) {
        uint16_t *row = s_map_buf + (uint32_t)y * map_hor;
        for (int32_t x = x1; x <= x2; x++) {
            row[x] = c;
        }
    }
}

/* 滚动后新露出来的区域：横向一条（按 dx）+ 纵向一条（按 dy）。
 * 这两条正好覆盖所有"没有像素搬过来"的地方，其余像素平移后仍然有效。
 * 纵条从横条旁边开始，避免两者重叠的一角被重画两次。 */
static int amap_map_exposed_bands(int32_t dx, int32_t dy, lv_area_t *bands)
{
    int n = 0;
    int32_t bx1 = 0;
    int32_t bx2 = map_hor - 1;
    if (dx > 0) {
        bands[n].x1 = 0;
        bands[n].x2 = dx - 1;
        bands[n].y1 = 0;
        bands[n].y2 = map_ver - 1;
        n++;
        bx1 = dx;
    } else if (dx < 0) {
        bands[n].x1 = map_hor + dx;
        bands[n].x2 = map_hor - 1;
        bands[n].y1 = 0;
        bands[n].y2 = map_ver - 1;
        n++;
        bx2 = map_hor + dx - 1;
    }
    if (dy != 0) {
        bands[n].x1 = bx1;
        bands[n].x2 = bx2;
        bands[n].y1 = (dy > 0) ? 0 : (map_ver + dy);
        bands[n].y2 = (dy > 0) ? (dy - 1) : (map_ver - 1);
        if (bands[n].x1 <= bands[n].x2 && bands[n].y1 <= bands[n].y2) {
            n++;
        }
    }
    return n;
}

/* 复用低级别数据放大：同一张源瓦片一帧里会被拆成多个格子回调（area 256x256、
 * view_box 各不相同），这里按 view_box 反算整张瓦片放大后的屏幕矩形，每个源瓦片
 * 只记录一次（其余格子按「内容 hash + 落点」去重），真正的绘制推迟到 commit。 */
static void amap_map_record_tile(awk_rect_area_t area, awk_bitmap_t bitmap)
{
    s_map_cb_cnt++;

    if (bitmap.buffer == NULL || bitmap.buffer_size == 0) {
        return;
    }

    /* view_box 是这块格子对应源瓦片里的子矩形；全 0 表示整张瓦片（分数级缩放）。
     * 缩放比 = 屏幕格子尺寸 / 子矩形尺寸。 */
    uint32_t vw = bitmap.view_box.width;
    uint32_t vh = bitmap.view_box.height;
    float sx = (vw > 0) ? (float)area.width  / (float)vw : (float)area.width  / (float)SVG_TILE_W;
    float sy = (vh > 0) ? (float)area.height / (float)vh : (float)area.height / (float)SVG_TILE_H;
    if (sx <= 0.0f || sy <= 0.0f) {
        return;
    }

    /* 格子中心：源瓦片内的坐标 (pc)，以及 SDK 给出的屏幕坐标 (ac)。
     * 正北朝上时 ac - pc*s 对所有格子都等于瓦片原点；车头朝上时 SDK 只把中心
     * 按 roll 转过去（宽高不变），所以整张瓦片的屏幕变换是
     *     T(p) = ac + R(roll) * ((p - pc) * s)
     * 同一张瓦片的每个格子算出来都等价（格子间的相对位置同样被那个刚体旋转
     * 带过去了），所以记录任何一个格子都能把整张瓦片画出来。 */
    float fvw = (vw > 0) ? (float)vw : (float)SVG_TILE_W;
    float fvh = (vh > 0) ? (float)vh : (float)SVG_TILE_H;
    float pcx = (float)bitmap.view_box.x + fvw * 0.5f;
    float pcy = (float)bitmap.view_box.y + fvh * 0.5f;
    float acx = (float)area.x + (float)area.width  * 0.5f;
    float acy = (float)area.y + (float)area.height * 0.5f;

    /* 放大后的整张瓦片左上角在屏幕上的位置（未旋转）。正北朝上时同一张瓦片的
     * 所有格子算出来相同，直接当去重键。 */
    int32_t ox = (int32_t)lroundf((float)area.x - (float)bitmap.view_box.x * sx);
    int32_t oy = (int32_t)lroundf((float)area.y - (float)bitmap.view_box.y * sy);

    bool rot = (s_map_roll_deg != 0.0f);
    float cs = 1.0f, sn = 0.0f;
    if (rot) {
        float rad = s_map_roll_deg * (3.14159265358979f / 180.0f);
        cs = cosf(rad);
        sn = sinf(rad);
    }

    /* 整张瓦片在屏幕上的 AABB。旋转后瓦片是斜的，宽高不能再按 area.width/height
     * 算，得把四个角真正变换过去取包围盒，否则斜出去的部分会被裁剪区切掉。 */
    lv_area_t rect;
    if (!rot) {
        int32_t tw = (int32_t)lroundf((float)SVG_TILE_W * sx);
        int32_t th = (int32_t)lroundf((float)SVG_TILE_H * sy);
        rect.x1 = ox;
        rect.y1 = oy;
        rect.x2 = ox + tw - 1;
        rect.y2 = oy + th - 1;
    } else {
        float minx = 1e30f, miny = 1e30f, maxx = -1e30f, maxy = -1e30f;
        for (int k = 0; k < 4; k++) {
            float qx = (k & 1) ? (float)SVG_TILE_W : 0.0f;
            float qy = (k & 2) ? (float)SVG_TILE_H : 0.0f;
            float dx = (qx - pcx) * sx;
            float dy = (qy - pcy) * sy;
            float x = acx + dx * cs + dy * sn;
            float y = acy - dx * sn + dy * cs;
            if (x < minx) {
                minx = x;
            }
            if (x > maxx) {
                maxx = x;
            }
            if (y < miny) {
                miny = y;
            }
            if (y > maxy) {
                maxy = y;
            }
        }
        rect.x1 = (int32_t)floorf(minx);
        rect.y1 = (int32_t)floorf(miny);
        rect.x2 = (int32_t)ceilf(maxx);
        rect.y2 = (int32_t)ceilf(maxy);
    }

    /* 整张都在屏外：不记录（不然平移判断会被屏外瓦片干扰） */
    if (rect.x2 < 0 || rect.y2 < 0 || rect.x1 > map_hor - 1 || rect.y1 > map_ver - 1) {
        return;
    }

    /* 先按落点去重，再算内容 hash：同一张源瓦片一帧里会回调十几个格子（19 级是
     * 8x8），每个格子的 payload 都是同一份，先算 hash 等于每个格子都白算一遍。
     * 落点判断不依赖内容：正北朝上时 (ox,oy)+缩放比就是整张瓦片的落点；旋转时
     * 用已记录那张瓦片的变换把本格子中心投回去，落在同一处就是同一张瓦片。
     * 纯色水面这类内容相同的不同瓦片落点不同，不会被并掉。 */
    for (int i = 0; i < s_map_entry_cnt; i++) {
        const amap_map_entry_t *e = &s_map_entries[i];
        if (e->sx != sx || e->sy != sy) {
            continue;
        }
        if (!rot) {
            if (e->ox == ox && e->oy == oy) {
                AMAP_PERF_INC(tile_dedup);
                return;
            }
            continue;
        }
        float dx = (pcx - e->pcx) * e->sx;
        float dy = (pcy - e->pcy) * e->sy;
        float px = e->acx + dx * cs + dy * sn;
        float py = e->acy - dx * sn + dy * cs;
        if (fabsf(px - acx) <= 1.5f && fabsf(py - acy) <= 1.5f) {
            AMAP_PERF_INC(tile_dedup);
            return;
        }
    }
    if (s_map_entry_cnt >= AMAP_MAP_DRAWN_MAX) {
        return;     /* 记录满了就丢，正常一屏只有 1~6 张源瓦片 */
    }

    /* 去重之后再算内容 hash，作为跨帧的身份（渲染链表缓存和上一帧落点都用它） */
    AMAP_PERF_T0_SUB();
    uint32_t key  = amap_svg_content_hash((const char *)bitmap.buffer, bitmap.buffer_size);
    AMAP_PERF_ADD_SUB(thash);

    /* 渲染链表已经在缓存里（拖动时绝大多数帧都是这样）就不必再拷一份 payload：
     * 绘制时命中缓存根本不会读它。只有真正的新瓦片才拷。 */
    uint8_t *copy = NULL;
    if (amap_map_rcache_find(key, bitmap.buffer_size) == NULL) {
        /* 拷一份载荷：SDK 的 payload 存在它自己的 LRU 里，18 级同一张瓦片要存 16 份，
         * 2MB 缓存很容易在本帧后续请求里把前面的淘汰掉，回调返回后指针不保证还活着。
         * 拷一份几 KB~几十 KB，commit 建完渲染链表就还。 */
        copy = (uint8_t *)AMAP_MALLOC(bitmap.buffer_size);
        if (copy == NULL) {
            return;     /* PSRAM 不够：这张瓦片本帧不画，下帧再试 */
        }
        memcpy(copy, bitmap.buffer, bitmap.buffer_size);
    }

    amap_map_entry_t *e = &s_map_entries[s_map_entry_cnt];
    memset(e, 0, sizeof(*e));
    e->key  = key;
    e->size = bitmap.buffer_size;
    e->sx   = sx;
    e->sy   = sy;
    e->ox   = ox;
    e->oy   = oy;
    e->pcx  = pcx;
    e->pcy  = pcy;
    e->acx  = acx;
    e->acy  = acy;
    e->rect = rect;
    e->payload = copy;
    s_map_entry_cnt++;
}

/* commit 时统一落笔。两种模式：
 *   1) 纯平移（瓦片集合不变、所有瓦片位移一致）：把画布像素整体搬 (dx,dy)，
 *      只重画新露出来的两条边 —— 矢量光栅化量从整屏降到边条。
 *   2) 其它（缩放、瓦片进出、底色变化）：整屏重画。
 * 画面和上一帧完全相同时什么都不做（锁车静止/重复帧）。 */
static void amap_map_commit(void)
{
    if (s_map_entry_cnt == 0) {
        if (s_map_canvas != NULL) {
            lv_obj_add_flag(s_map_canvas, LV_OBJ_FLAG_HIDDEN);
        }
        s_map_prev_valid = false;    /* 本帧没瓦片：下次有内容时必须整屏重画 */
        return;
    }
    if (!amap_map_canvas_init()) {
        amap_map_free_entries();
        return;
    }

    /* ---- 判断本帧相对上一帧是不是纯平移 ---- */
    bool pan = false;
    int32_t dx = 0, dy = 0;
    /* 车头朝上时不做滚动复用：瓦片是斜的，ox/oy 这类"未旋转落点"不再能代表
     * 平面位移（旋转中相邻帧的位移本来也不是平移），整屏重画最省心。 */
    if (s_map_roll_deg == 0.0f && s_map_prev_valid && s_map_prev_cnt == s_map_entry_cnt &&
        s_map_prev_bg_r == g_map_bg_r && s_map_prev_bg_g == g_map_bg_g &&
        s_map_prev_bg_b == g_map_bg_b) {
        bool ok = true;
        bool first = true;
        bool used[AMAP_MAP_DRAWN_MAX] = {false};
        for (int i = 0; i < s_map_entry_cnt; i++) {
            const amap_map_entry_t *e = &s_map_entries[i];
            int m = -1;
            for (int k = 0; k < s_map_prev_cnt; k++) {
                if (used[k]) {
                    continue;
                }
                /* 同一张瓦片 + 同样的缩放比 = 同一块内容，只是落点可能变了 */
                if (s_map_prev[k].key == e->key && s_map_prev[k].size == e->size &&
                    s_map_prev[k].sx == e->sx && s_map_prev[k].sy == e->sy) {
                    m = k;
                    break;
                }
            }
            if (m < 0) {
                ok = false;
                break;
            }
            used[m] = true;
            int32_t ddx = e->ox - s_map_prev[m].ox;
            int32_t ddy = e->oy - s_map_prev[m].oy;
            if (first) {
                dx = ddx;
                dy = ddy;
                first = false;
            } else if (ddx != dx || ddy != dy) {
                ok = false;     /* 各瓦片位移不一致（缩放/换瓦片），不能滚动复用 */
                break;
            }
        }
        /* 位移超过一屏就没有可复用的像素了 */
        pan = ok && (dx > -map_hor && dx < map_hor) && (dy > -map_ver && dy < map_ver);
    }

    if (pan && (dx != 0 || dy != 0)) {
        /* 露出的边条太大时，memmove + 边条重画不一定比整屏重画便宜，直接整屏 */
        int32_t adx = (dx < 0) ? -dx : dx;
        int32_t ady = (dy < 0) ? -dy : dy;
        int32_t band_area = adx * map_ver + ady * map_hor - adx * ady;
        if ((int64_t)band_area * 2 > (int64_t)map_hor * map_ver) {
            pan = false;
        }
    }

    /* 本帧要用的缓存槽先全部标记为在用：后面建新槽/回收槽时不能动它们。
     * （记录时跳过了 payload 拷贝的条目，绘制完全依赖缓存活着。） */
    for (int i = 0; i < s_map_entry_cnt; i++) {
        amap_map_rcache_touch(s_map_entries[i].key, s_map_entries[i].size);
    }

    lv_obj_remove_flag(s_map_canvas, LV_OBJ_FLAG_HIDDEN);

    if (pan && dx == 0 && dy == 0) {
        /* 画面和上一帧完全一样：一个像素都不用动 */
    } else {
        /* 先算出本帧要重画的区域：平移时是两条边条，整屏重画时是整屏 */
        lv_area_t areas[2];
        int narea = 0;
        if (pan) {
            amap_map_scroll_canvas(dx, dy);
            narea = amap_map_exposed_bands(dx, dy, areas);
            for (int a = 0; a < narea; a++) {
                amap_map_fill_rect(&areas[a]);
            }
        } else {
            lv_canvas_fill_bg(s_map_canvas,
                              lv_color_make(g_map_bg_r, g_map_bg_g, g_map_bg_b),
                              LV_OPA_COVER);
            areas[0].x1 = 0;
            areas[0].y1 = 0;
            areas[0].x2 = map_hor - 1;
            areas[0].y2 = map_ver - 1;
            narea = 1;
        }

        /* 画布 layer 每帧只 init 一次、finish 一次。finish 会派发任务、等 GPU
         * 画完、再给整块画布标一次脏；按格子/层来调的话这些开销要乘上格子数。 */
        lv_layer_t layer;
        lv_canvas_init_layer(s_map_canvas, &layer);

        for (int i = 0; i < s_map_entry_cnt; i++) {
            bool drew = false;
            for (int a = 0; a < narea; a++) {
                lv_area_t clip;
                if (amap_map_area_isect(&clip, &s_map_entries[i].rect, &areas[a])) {
                    amap_map_render_entry(&s_map_entries[i], &clip, &layer);
                    drew = true;
                }
            }
            if (drew) {
                AMAP_PERF_INC(tile_render);
            }
        }

        AMAP_PERF_T0();
        bool had_tasks = (layer.draw_task_head != NULL);
        lv_canvas_finish_layer(s_map_canvas, &layer);
        AMAP_PERF_ADD(flush);
        /* finish 在没有任务时会提前返回、不标脏。平移路径里像素是直接 memmove 的，
         * 一条路径都没提交时（比如边条落在没有瓦片的地图边界）也得让画布重刷一次。 */
        if (!had_tasks) {
            lv_obj_invalidate(s_map_canvas);
        }
    }

    /* 记住本帧落点，供下一帧判断纯平移 */
    s_map_prev_cnt = s_map_entry_cnt;
    for (int i = 0; i < s_map_entry_cnt; i++) {
        s_map_prev[i].key  = s_map_entries[i].key;
        s_map_prev[i].size = s_map_entries[i].size;
        s_map_prev[i].sx   = s_map_entries[i].sx;
        s_map_prev[i].sy   = s_map_entries[i].sy;
        s_map_prev[i].ox   = s_map_entries[i].ox;
        s_map_prev[i].oy   = s_map_entries[i].oy;
    }
    s_map_prev_valid = true;
    s_map_prev_bg_r = g_map_bg_r;
    s_map_prev_bg_g = g_map_bg_g;
    s_map_prev_bg_b = g_map_bg_b;

    amap_map_free_entries();
}

static void awk_render_svg_bitmap_adapter2(uint32_t map_id, awk_rect_area_t area, awk_bitmap_t bitmap, const awk_paint_style_t *style)
{
    (void)map_id;
    (void)style;

    if (bitmap.buffer == NULL || bitmap.buffer_size == 0) {
        return;
    }

    /* 所有瓦片都画进同一块整屏画布：按 view_box 反算缩放比和落点，
     * 同一张源瓦片一帧里被拆成多个格子回调时只记录一次。 */
    amap_map_record_tile(area, bitmap);
}

static void awk_render_color_adapter(uint32_t map_id, awk_rect_area_t area, const awk_paint_style_t *style)
{
    if (!style) {
        return;
    }
    INFO_PRINTF("🖌️ render color start\n");

    // 提取颜色（ARGB）
    uint32_t argb = style->color;
    uint8_t a = (argb >> 24) & 0xFF;
    uint8_t r = (argb >> 16) & 0xFF;
    uint8_t g = (argb >> 8) & 0xFF;
    uint8_t b = argb & 0xFF;

    // 生成 lv_color_t（假设使用 RGB565 显存）
    lv_color_t lv_color = lv_color_make(r, g, b);
    /* 屏幕背景自己铺满整屏、永远排在地图画布下面：没有瓦片的帧（画布被隐藏）
     * 露出来的就是它。这里每次 draw_color 都设一遍（而不是只设一次）：值没变时
     * lv_obj_set_style_* 不会触发重绘，代价只是几次属性比较，但底色真变了能立刻跟上。
     * 地图画布本身的底色由 amap_map_commit 用下面记下的 g_map_bg_* 填。 */
    lv_obj_t *scr = lv_scr_act();
    if (scr != NULL) {
        lv_obj_set_style_bg_color(scr, lv_color, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);
    }
    // 记录地图背景色，供 SVG 瓦片透明像素混合使用（否则透明边变黑）
    g_map_bg_r = r;
    g_map_bg_g = g;
    g_map_bg_b = b;
    INFO_PRINTF("✅ blend_fill done: color R=%d G=%d B=%d\n", r, g, b);
}
static uint64_t awk_get_system_time_adapter(void)
{
    INFO_PRINTF("get system time start\n");
    uint32_t tick = get_system_ms();
    // 如果1 tick = 1ms，直接返回tick即可
    // 如果1 tick = x ms，需要乘以x

    return (uint64_t)tick; // 单位：毫秒
}
static int awk_printf_adapter(const char *__fmt, ...)
{
#if OPEN_INFO
    va_list args;
    va_start(args, __fmt);
    int ret = vprintf(__fmt, args);
    va_end(args);
    return ret;
#endif
    return 0;
}
#if AMAP_NET_EN
static int http_bridge_cb(void *ctx, void *buf, unsigned int size, void *priv, httpin_status status)
{
    network_request_t *req = (network_request_t *)priv;
    httpcli_ctx *http_ctx = (httpcli_ctx *)ctx;

    if (!req || !req->callback) {
        return 0;
    }

    switch (status) {
    case HTTPIN_HEADER: {
        req->response.status_code = 200;
        if (http_ctx && http_ctx->content_length > 0) {
            req->resp_body_data = (uint8_t *)malloc(http_ctx->content_length + 1);
            if (req->resp_body_data) {
                memset(req->resp_body_data, 0, http_ctx->content_length + 1);
                req->resp_body_buf.buffer = req->resp_body_data;
                req->resp_body_buf.length = 0;
                req->response.body = &req->resp_body_buf;
            }
        } else {
            req->response.body = NULL;
        }
        req->response.url = http_ctx ? (char *)http_ctx->url : NULL;
        if (req->callback->on_receive_header) {
            req->callback->on_receive_header(req->callback, &req->response);
        }
        break;
    }

    case HTTPIN_PROGRESS: {
        if (!buf || size == 0) {
            break;
        }

        // 动态分配 / 扩容缓冲区
        if (!req->resp_body_data) {
            req->resp_body_data = (uint8_t *)malloc(size + 1);
            if (!req->resp_body_data) {
                break;
            }
            memset(req->resp_body_data, 0, size + 1);
            req->resp_body_buf.buffer = req->resp_body_data;
            req->resp_body_buf.length = 0;
        }

        size_t new_len = req->resp_body_buf.length + size;
        if (http_ctx && http_ctx->content_length > 0) {
            if (new_len > http_ctx->content_length) {
                size = http_ctx->content_length - req->resp_body_buf.length;
                new_len = http_ctx->content_length;
            }
        } else {
            uint8_t *new_buf = (uint8_t *)realloc(req->resp_body_data, new_len + 1);
            if (!new_buf) {
                break;
            }
            req->resp_body_data = new_buf;
            req->resp_body_buf.buffer = req->resp_body_data;
        }

        memcpy(req->resp_body_data + req->resp_body_buf.length, buf, size);
        req->resp_body_buf.length += size;
        req->resp_body_data[req->resp_body_buf.length] = '\0';
        req->response.body = &req->resp_body_buf;

        // ⚠️ 不在这里调用 on_receive_body，等 FINISHED 时 dechunk 后再回调
        break;
    }

    case HTTPIN_FINISHED: {
        req->response.body = &req->resp_body_buf;

        // ---------- chunked 解包 ----------
        if (req->resp_body_data && req->resp_body_buf.length > 0) {
            char *src = (char *)req->resp_body_data;
            size_t src_len = req->resp_body_buf.length;

            // 检测是否是 chunked 编码（以 hex 开头）
            if (src_len > 0) {
                char c0 = src[0];
                int is_hex = (c0 >= '0' && c0 <= '9')
                             || (c0 >= 'a' && c0 <= 'f')
                             || (c0 >= 'A' && c0 <= 'F');
                if (is_hex) {
                    size_t si = 0, di = 0;
                    while (si < src_len) {
                        // 跳过 \r\n
                        while (si < src_len && (src[si] == '\r' || src[si] == '\n')) {
                            si++;
                        }
                        if (si >= src_len) {
                            break;
                        }
                        // 读 chunk size (hex)
                        size_t csize = 0;
                        while (si < src_len) {
                            char c = src[si];
                            if (c >= '0' && c <= '9') {
                                csize = (csize << 4) | (c - '0');
                            } else if (c >= 'a' && c <= 'f') {
                                csize = (csize << 4) | (c - 'a' + 10);
                            } else if (c >= 'A' && c <= 'F') {
                                csize = (csize << 4) | (c - 'A' + 10);
                            } else {
                                break;
                            }
                            si++;
                        }
                        if (csize == 0) {
                            break;
                        }
                        // 跳过 \r\n
                        while (si < src_len && (src[si] == '\r' || src[si] == '\n')) {
                            si++;
                        }
                        // 拷贝 chunk data
                        if (si + csize <= src_len) {
                            memmove(&src[di], &src[si], csize);
                            di += csize;
                            si += csize;
                        } else {
                            break;
                        }
                    }
                    req->resp_body_buf.length = di;
                    if (di < src_len) {
                        src[di] = '\0';
                    }
                }
            }
        }
        // ---------------------------------

        INFO_PRINTF("\n========== HTTP FINISHED ==========\n");

        if (req->response.body) {
            /* body->length 是 size_t，本平台 printf 按本文件惯例统一转 unsigned int 打 %u，
             * 精度域 %.*s 要求 int，也要显式转，否则 -Wformat 会报错。 */
            INFO_PRINTF("body length = %u\n", (unsigned int)req->response.body->length);
            INFO_PRINTF("body content = %.*s\n", (int)req->response.body->length, req->response.body->buffer);
        } else {
            INFO_PRINTF("response.body NULL\n");
        }

        INFO_PRINTF("===================================\n");

        // 先通知 SDK 收到 body（已 dechunk）
        if (req->callback->on_receive_body) {
            req->callback->on_receive_body(req->callback, &req->response);
        }
        // 再通知成功
        if (req->callback->on_success) {
            req->callback->on_success(req->callback, &req->response);
        }
        break;
    }

    case HTTPIN_ERROR:
        if (req->cancelled) {
            if (req->callback->on_canceled) {
                req->callback->on_canceled(req->callback, &req->response);
            }
        } else {
            if (req->callback->on_fail) {
                req->callback->on_fail(req->callback, &req->response, -1);
            }
        }
        break;

    case HTTPIN_ABORT:
        if (req->cancelled) {
            if (req->callback->on_canceled) {
                req->callback->on_canceled(req->callback, &req->response);
            }
        }
        break;

    default:
        break;
    }

    if (req->cancelled) {
        return -1;
    }
    return 0;
}

static void network_worker_thread(void *arg)
{
    network_request_t *req = (network_request_t *)arg;
    if (!req || !req->http_ctx) {
        return;
    }

    httpcli_ctx *ctx = req->http_ctx;
    httpin_error ret;

    INFO_PRINTF("[network] start request id=%llu url=%s\n", req->id, ctx->url ? ctx->url : "NULL");

    if (ctx->post_data && ctx->data_len > 0) {
        ret = httpcli_post(ctx);
    } else {
        ret = httpcli_get(ctx);
    }

    INFO_PRINTF("[network] request id=%llu finished, ret=%d\n", req->id, ret);

    // 如果 callbacks 还未被 bridge callback 调用（部分场景），补充处理
    if (ret != HERROR_OK && !req->cancelled) {
        if (req->callback && req->callback->on_fail) {
            req->callback->on_fail(req->callback, &req->response, ret);
        }
    }

    // 清理资源
    httpcli_close(ctx);
    if (ctx) {
        free(ctx);
        req->http_ctx = NULL;
    }
    if (req->resp_body_data) {
        free(req->resp_body_data);
        req->resp_body_data = NULL;
    }

    // 从链表中移除
    list_del(&req->list);
    free(req);
}
// 同步执行一次 HTTP 请求（在当前线程上），用于激活等必须在 init 线程执行的场景
static void network_do_request_sync(network_request_t *req)
{
    if (!req || !req->http_ctx) {
        return;
    }

    httpcli_ctx *ctx = req->http_ctx;
    httpin_error ret;

    INFO_PRINTF("[network] sync start id=%llu url=%s\n", req->id, ctx->url ? ctx->url : "NULL");

    if (ctx->post_data && ctx->data_len > 0) {
        ret = httpcli_post(ctx);
    } else {
        ret = httpcli_get(ctx);
    }

    INFO_PRINTF("[network] sync request id=%llu finished, ret=%d\n", req->id, ret);

    if (ret != HERROR_OK && !req->cancelled) {
        if (req->callback && req->callback->on_fail) {
            req->callback->on_fail(req->callback, &req->response, ret);
        }
    }

    // 清理
    httpcli_close(ctx);
    if (ctx) {
        free(ctx);
        req->http_ctx = NULL;
    }
    if (req->resp_body_data) {
        free(req->resp_body_data);
        req->resp_body_data = NULL;
    }
    list_del(&req->list);
    free(req);
}
#endif // AMAP_NET_EN
static uint64_t awk_aos_network_adapter_send_adapter(awk_http_request_t *request, awk_http_response_callback_t *callback)
{
#if AMAP_NET_EN
    if (!request || !request->url || !callback) {
        INFO_PRINTF("network send: invalid param\n");
        return 0;
    }
    INFO_PRINTF("network send start, url=%s\n", request->url);

    // 分配请求追踪结构
    network_request_t *req = (network_request_t *)calloc(1, sizeof(network_request_t));
    if (!req) {
        INFO_PRINTF("network send: alloc req failed\n");
        return 0;
    }

    // 分配 httpcli_ctx
    httpcli_ctx *ctx = (httpcli_ctx *)calloc(1, sizeof(httpcli_ctx));
    if (!ctx) {
        free(req);
        INFO_PRINTF("network send: alloc ctx failed\n");
        return 0;
    }

    // 初始化
    req->id = g_next_request_id++;
    req->http_ctx = ctx;
    req->callback = callback;
    req->cancelled = false;
    INIT_LIST_HEAD(&req->list);
    memset(&req->response, 0, sizeof(awk_http_response_t));
    req->response.request_id = req->id;
    req->response.url = request->url;

    // 设置 httpcli_ctx
    ctx->url = request->url;
    ctx->cb = http_bridge_cb;
    ctx->priv = req;
    ctx->connection = "close";
    ctx->timeout_millsec = 10000;  // 10秒超时

    // 设置请求方法
    if (request->method == AWK_HTTP_METHOD_POST) {
        ctx->data_format = "application/json";
        if (request->body && request->body->buffer && request->body->length > 0) {
            ctx->post_data = (const char *)request->body->buffer;
            ctx->data_len = (int)request->body->length;
        }
    }

    // 处理自定义 headers（通过 user_http_header 拼接）
    // 注：httpcli 的 user_http_header 最后必须以 \0 结尾，多个 header 用 \r\n 分隔
    // 此处简化处理，如有 headers 则忽略（高德 SDK 内部会自动拼接基础 headers）

    // 加入链表
    list_add_tail(&req->list, &g_network_list);

    // 在当前线程上同步执行 HTTP 请求（这样 SDK 的线程检查才能通过）
    // 注意：network_do_request_sync 结尾会 free(req)，所以 id 必须先取出来再调用，
    // 否则返回的是已释放内存里的值（原移植代码在这里是 use-after-free）。
    uint64_t req_id = req->id;
    network_do_request_sync(req);

    return req_id;
#else
    (void)request;
    (void)callback;
    return 0;
#endif
}

static void awk_aos_network_adapter_cancel_adapter(uint64_t request_id)
{
#if AMAP_NET_EN
    INFO_PRINTF("network cancel start, id=%llu\n", request_id);

    network_request_t *pos, *n;
    list_for_each_entry_safe(pos, n, &g_network_list, list) {
        if (pos->id == request_id) {
            pos->cancelled = true;

            // 尝试取消 HTTP 传输
            if (pos->http_ctx) {
                httpcli_cancel(pos->http_ctx);
            }

            // 回调 on_canceled
            if (pos->callback && pos->callback->on_canceled) {
                pos->response.request_id = request_id;
                pos->callback->on_canceled(pos->callback, &pos->response);
            }

            INFO_PRINTF("network cancel: request %llu cancelled\n", request_id);
            return;
        }
    }

    INFO_PRINTF("network cancel: request %llu not found\n", request_id);
#else
    (void)request_id;
#endif
}
void *your_thread_create_function(void (*func)(void *), void *arg)
{
    INFO_PRINTF("thread create start\n");
    // 如果无多线程，直接调用func，返回NULL
    func(arg);
    return NULL;
}
static uint64_t my_get_thread_id(void)
{
    // 本平台无 get_cur_thread_pid，离线地图单线程，线程 ID 直接返回 0
    return 0;
}

static void amap_gps_marker_refresh(void);  // 地图移动/缩放后让定位点跟着坐标走

static void touch_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_point_t point;
    lv_indev_get_point(lv_indev_get_act(), &point);

    switch (code) {
    case LV_EVENT_PRESSED:
#if AMAP_DRAG_DEFER_RENDER
        s_drag_deferring = true;
        s_drag_last = point;
        s_drag_off.x = 0;
        s_drag_off.y = 0;
        awk_map_touch_begin(mapId, point.x, point.y);
        INFO_PRINTF("awk_map_touch_begin\n");
        /* 按下不重画：地图中心还没变，这时渲染没有新内容可画，却要让手指先等
         * 一整帧 SDK 渲染（本平台上几百 ms~秒级），拖动会明显滞后。 */
        return;
#endif
        awk_map_touch_begin(mapId, point.x, point.y);
        INFO_PRINTF("awk_map_touch_begin\n");
        break;
    case LV_EVENT_PRESSING:
#if AMAP_DRAG_DEFER_RENDER
        if (s_drag_deferring) {
            /* 拖动期间不渲染，只把已渲染内容整体平移跟手：
             * 容器挪 (dx,dy)，下面的瓦片/POI/文字全部跟着走。
             * awk_map_touch_update 仍要调用 —— 它只改 SDK 的地图中心状态
             * （反汇编 awk_map_view_on_touch_update 确认不触发绘制），
             * 松手后才能按最终位置重画。
             * 屏幕边缘新露出的区域暂时显示地图底色，松手渲染后补齐。 */
            lv_coord_t dx = point.x - s_drag_last.x;
            lv_coord_t dy = point.y - s_drag_last.y;
            s_drag_last = point;
            if (s_map_root != NULL && (dx != 0 || dy != 0)) {
                s_drag_off.x += dx;
                s_drag_off.y += dy;
                lv_obj_set_pos(s_map_root, s_drag_off.x, s_drag_off.y);
            }
            awk_map_touch_update(mapId, point.x, point.y);
            /* 蓝点不隐藏，按新的 map_center 重新算屏幕坐标跟着地图平移 */
            amap_gps_marker_refresh();
            return;     /* 跳过下面的 awk_map_do_render() */
        }
#endif
        awk_map_touch_update(mapId, point.x, point.y);
        INFO_PRINTF("awk_map_touch_update\n");
        break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
#if AMAP_DRAG_DEFER_RENDER
        if (s_drag_deferring) {
            s_drag_deferring = false;
            /* 容器归零：子对象坐标是相对容器的，必须回到 (0,0) 才和 SDK 的
             * 坐标系一致，否则重画出来的新内容会整体带上拖动偏移。
             * 归零的标脏和下面的渲染/refr 在同一轮完成，画面不会闪回。
             * 偏移本来就是 0 时跳过：lv_obj_set_local_style_prop 没有"值没变就
             * 返回"的快速路径，白设一次会多一轮整屏标脏。 */
            if (s_map_root != NULL && (s_drag_off.x != 0 || s_drag_off.y != 0)) {
                lv_obj_set_pos(s_map_root, 0, 0);
            }
            s_drag_off.x = 0;
            s_drag_off.y = 0;
        }
#endif
        awk_map_touch_end(mapId, point.x, point.y);
        INFO_PRINTF("awk_map_touch_end\n");
        break;
    default:
        return;
    }

    /* 原来的 printf("运行时间：%dms") 被 amap_perf_frame_end() 里的 total= 取代（同一口径，
     * 顺带给出分项拆解）。要单独看总耗时把下面两行注释掉、恢复那两行即可。 */
    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();
    /* 渲染后的地图姿态才是最终姿态（松手重画、非延迟模式下每帧重画），
     * 蓝点按它重新定位，和地图上对应的位置保持一致。 */
    amap_gps_marker_refresh();
    //psram_heap_stats();
}
/*空函数，用来查看链接前的资源消耗时打开
int32_t awk_init(awk_context_t *context){}
int32_t awk_map_create_view(awk_map_view_param_t param){}
int awk_map_set_level(uint32_t a,float b){}
int32_t awk_map_set_center(uint32_t map_id, awk_map_coord2d_t coord2d){}
int32_t awk_map_do_render(void){};*/
static void amap_render_timer_cb(lv_timer_t *timer)
{
    // awk_map_do_render 是高德 SDK 提供的 int32_t(void)，适配 lv_timer_cb_t 需要包一层
    (void)timer;
    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();
}
/* ==================== POI 显示/隐藏开关 ====================
 * 高德 SDK 在画每一包 POI 之前会先问 on_poi_begin_draw 要不要画（反汇编
 * awk_map_poi_layer_do_render 确认：返回 false 时连 POI 数据都不去 request，
 * 图标和文字整包跳过）。离线包里 POI 图标、POI 文字和路名都在同一个
 * POI/RoadName 数据包里，所以这三样会一起消失（SDK 自己的 poi_labels_hidden
 * 也是这个粒度）。关掉以后每帧省下 draw_bitmap/draw_text 和解码开销。 */
static bool s_poi_hidden = false;   // true = 图面不画 POI（提帧率）

static bool amap_poi_begin_draw_cb(uint32_t map_id, uint32_t tile_x, uint32_t tile_y, uint32_t zoom)
{
    (void)map_id;
    (void)tile_x;
    (void)tile_y;
    (void)zoom;
    return !s_poi_hidden;
}

/* 注册渲染回调。只填 on_poi_begin_draw，其余留 NULL —— 反汇编确认各层的
 * begin/end 回调调用前都会判空，不会因为没填而崩。必须在建图之后调。 */
static void amap_poi_toggle_install(void)
{
    awk_map_render_callback_t cb;
    memset(&cb, 0, sizeof(cb));
    cb.on_poi_begin_draw = amap_poi_begin_draw_cb;
    int32_t ret = awk_map_set_render_callback(cb);
    printf("POI 绘制开关注册: ret=%d\n", ret);
}

static void activate_on_success(const char *device_id, const char *license_id)
{
    INFO_PRINTF("\n========== 设备激活成功 ==========\n");
    INFO_PRINTF("✅ device_id : %s\n", device_id ? device_id : "NULL");
    INFO_PRINTF("✅ license_id: %s\n", license_id ? license_id : "NULL");
    INFO_PRINTF("===================================\n\n");

    /* 地图对象父容器必须最先建：后面第一次渲染就会往里塞瓦片画布。
     * 拖动时只需要挪这个容器，所有地图对象整体跟手（见 AMAP_DRAG_DEFER_RENDER）。 */
#if AMAP_DRAG_DEFER_RENDER
    amap_map_root_create();
#endif

    // 步骤1：创建地图窗口
    awk_map_view_param_t awkParam;
    awkParam.port.width = map_hor;
    awkParam.port.height = map_ver;
    mapId = awk_map_create_view(awkParam);
    INFO_PRINTF("📍 地图创建成功，mapId = %u\n", mapId);
    amap_poi_toggle_install();
    // 步骤2：设置缩放等级和中心点
    awk_map_set_level(mapId, (float)AMAP_MAP_ZOOM_LEVEL);
    awk_map_coord2d_t map_center;
    map_center.lat = 22.20;//39.995273;
    map_center.lon = 113.47;//116.473362;
    awk_map_set_center(mapId, map_center);
    // 挪动事件设置
    lv_obj_add_event_cb(lv_scr_act(), touch_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(lv_scr_act(), touch_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(lv_scr_act(), touch_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(lv_scr_act(), touch_cb, LV_EVENT_PRESS_LOST, NULL);
    // 步骤4：开始绘制
    INFO_PRINTF("开始绘制地图\n");
    lv_timer_t *t1 = lv_timer_create(amap_render_timer_cb, 500, NULL);
    lv_timer_set_repeat_count(t1, 1);
}
static void activate_on_fail(int code, const char *msg)
{
    INFO_PRINTF("\n========== 设备激活失败 ==========\n");
    INFO_PRINTF("❌ code: %d\n", code);
    INFO_PRINTF("❌ msg : %s\n", msg ? msg : "NULL");
    INFO_PRINTF("===================================\n\n");
}
#if AMAP_NET_TEST_EN
/* ============================================================================
 * 网络连通性测试：GET https://www.baidu.com，打印 HTTP 响应，验证网络适配器可用。
 * 注意回调签名必须与 awk_http_response_callback_t 一致（response 是 const 指针），
 * 原移植代码里少写了 const，赋给函数指针会是类型不兼容。
 * ==========================================================================*/
static void test_header(awk_http_response_callback_t *cb, const awk_http_response_t *response)
{
    (void)cb;
    INFO_PRINTF("header received\n");
    INFO_PRINTF("status=%d\n", response->status_code);
}
static void test_body(awk_http_response_callback_t *cb, const awk_http_response_t *response)
{
    (void)cb;
    if (response->body) {
        INFO_PRINTF("body len=%u\n", (unsigned int)response->body->length);
        INFO_PRINTF("%s\n", (char *)response->body->buffer);
    }
}
static void test_success(awk_http_response_callback_t *cb, const awk_http_response_t *response)
{
    (void)cb;
    INFO_PRINTF("http success\n");
    if (response->body) {
        INFO_PRINTF("final len=%u\n", (unsigned int)response->body->length);
    }
}
static void test_fail(awk_http_response_callback_t *cb, const awk_http_response_t *response, int error)
{
    (void)cb;
    (void)response;
    INFO_PRINTF("http fail=%d\n", error);
}
static void test_cancel(awk_http_response_callback_t *cb, const awk_http_response_t *response)
{
    (void)cb;
    (void)response;
    INFO_PRINTF("http canceled\n");
}
void test_baidu_http(void)
{
    awk_http_request_t request;
    awk_http_response_callback_t callback;

    memset(&request, 0, sizeof(request));
    memset(&callback, 0, sizeof(callback));

    request.url = "https://www.baidu.com";

    // GET
    request.method = AWK_HTTP_METHOD_GET;

    // 设置回调
    callback.on_receive_header = test_header;
    callback.on_receive_body   = test_body;
    callback.on_success        = test_success;
    callback.on_fail           = test_fail;
    callback.on_canceled       = test_cancel;

    uint64_t id = awk_aos_network_adapter_send_adapter(&request, &callback);

    INFO_PRINTF("request id=%llu\n", id);
}
#endif // AMAP_NET_TEST_EN

/*============================================================================
 * JLGPU 矢量 / SVG 渲染测试
 *----------------------------------------------------------------------------
 * 目的：验证 Phase 1 的 lv_draw_jlgpu_vector 硬件加速链路是否真正跑通：
 *   SVG 解析 -> lv_draw_vector_dsc_t -> LV_DRAW_TASK_TYPE_VECTOR
 *   -> _jlgpu_evaluate 抢占(score=80) -> lv_draw_jlgpu_vector -> JLGPU 硬件
 *
 * 注意：Phase 1 的 lv_draw_jlgpu_vector.c 只实现了 SOLID 填充，不支持
 *       stroke / 渐变。所以测试图形必须只用 fill，不能带 stroke。
 *
 * 用法：将下方 AMAP_JLGPU_VECTOR_TEST 置 1，AMAP_USE_TILE_DEMO 开头会自动调用。
 *       默认 0 关闭，不影响地图渲染。
 *==========================================================================*/
#define AMAP_JLGPU_VECTOR_TEST 0

void amap_jlgpu_vector_test(void)
{
#if 0
    /* ---------- 测试1：内联 SVG，走完整 SVG -> JLGPU 硬件链路（已关闭） ---------- */
    /* 复杂场景：覆盖 JLGPU 后端支持的每种路径指令，全部 SOLID 填充、无 stroke。
     * 第1行：圆环(evenodd)、椭圆、圆角矩形、五角星(nonzero)、凹多边形
     * 第2行：心形(三次贝塞尔)、胶囊(圆弧A)、半透明叠加、旋转组、二次贝塞尔 */
    static const char svg_data[] =
        "<svg viewBox=\"0 0 1000 320\">"
        /* 圆环：evenodd 挖洞 */
        "<g fill-rule=\"evenodd\" fill=\"#ff0000\">"
        "<circle cx=\"80\" cy=\"80\" r=\"70\"/><circle cx=\"80\" cy=\"80\" r=\"28\"/>"
        "</g>"
        /* 椭圆 */
        "<ellipse cx=\"250\" cy=\"80\" rx=\"85\" ry=\"50\" fill=\"#00aa00\"/>"
        /* 圆角矩形 */
        "<rect x=\"380\" y=\"30\" width=\"170\" height=\"100\" rx=\"35\" fill=\"#0000ff\"/>"
        /* 五角星：自交多边形，默认 nonzero 全实心 */
        "<polygon fill=\"#ffaa00\" points=\"640,20 660,72 714,72 674,100 690,150 640,120 590,150 606,100 566,72 620,72\"/>"
        /* 凹多边形（向右箭头） */
        "<polygon fill=\"#8000ff\" points=\"840,30 920,30 920,90 840,90 880,60\"/>"
        /* 心形：三次贝塞尔 C */
        "<path fill=\"#ff69b4\" d=\"M80,320 C60,300 30,280 30,240 C30,205 60,190 80,165 C100,190 130,205 130,240 C130,280 100,300 80,320 Z\"/>"
        /* 胶囊：圆弧 A -> 三次贝塞尔扁平化 */
        "<path fill=\"#00cccc\" d=\"M220,200 L340,200 A50,50 0 0 1 340,300 L220,300 A50,50 0 0 1 220,200 Z\"/>"
        /* 半透明叠加：fill-opacity 叠加效果 */
        "<circle cx=\"470\" cy=\"250\" r=\"70\" fill=\"#ff0000\" fill-opacity=\"0.5\"/>"
        "<circle cx=\"540\" cy=\"250\" r=\"70\" fill=\"#00ff00\" fill-opacity=\"0.5\"/>"
        /* 旋转组：translate + rotate 矩阵 */
        "<g transform=\"translate(700,200) rotate(30)\">"
        "<rect x=\"0\" y=\"0\" width=\"130\" height=\"60\" fill=\"#ff8800\"/>"
        "</g>"
        /* 二次贝塞尔 Q */
        "<path fill=\"#00ff88\" d=\"M840,190 Q880,150 920,190 Q960,230 1000,190 L1000,310 L840,310 Z\"/>"
        "</svg>";

    static lv_image_dsc_t svg_dsc;
    svg_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    svg_dsc.header.w = 1000;
    svg_dsc.header.h = 320;
    svg_dsc.data_size = sizeof(svg_data) - 1;
    svg_dsc.data = (const uint8_t *)svg_data;

    /* lv_image_set_src 会触发 SVG 解码器 svg_decoder_info 设置 CUSTOM_DRAW，
     * 刷新时 svg_draw 构造 vector dsc -> lv_draw_vector -> JLGPU */
    lv_obj_t *svg = lv_image_create(lv_scr_act());
    lv_image_set_src(svg, &svg_dsc);
    lv_obj_set_pos(svg, 0, 0);
    INFO_PRINTF("jlgpu vector test: svg image created (%dx%d)\n",
                (int)svg_dsc.header.w, (int)svg_dsc.header.h);

    return;
#endif

    /* ---------- 测试2：文件 SVG，从 norflash 读取并走 SVG -> JLGPU 硬件链路 ---------- */
    /* 路径 "storage/res_nor_mode/C/lvgl/svg.svg" 的首字符 's' 同时是 LVGL FS 驱动字母
     * （lv_port_fs_init 注册 's'），lv_fs_resolve_path 剥离首字符后 fs_open 用 --path
     * 恢复完整路径，最终经 VFS fopen 打开该文件。SVG 解码器按扩展名 .svg 走 FILE 分支。 */
    lv_obj_t *svg = lv_image_create(lv_scr_act());
    lv_image_set_src(svg, "storage/res_nor_mode/C/lvgl/svg.svg");
    lv_obj_set_pos(svg, 0, 0);
    lv_obj_t *svg1 = lv_image_create(lv_scr_act());
    lv_image_set_src(svg1, "storage/res_nor_mode/C/lvgl/svg.svg");
    lv_obj_set_pos(svg1, 256, 0);
    lv_obj_t *svg2 = lv_image_create(lv_scr_act());
    lv_image_set_src(svg2, "storage/res_nor_mode/C/lvgl/svg.svg");
    lv_obj_set_pos(svg2, 512, 0);
    lv_obj_t *svg3 = lv_image_create(lv_scr_act());
    lv_image_set_src(svg3, "storage/res_nor_mode/C/lvgl/svg.svg");
    lv_obj_set_pos(svg3, 0, 256);
    uint32_t t_parse2 = get_system_ms();
    lv_disp_t *disp = lv_disp_get_default();
    lv_refr_now(disp);
    uint32_t t_parse1 = get_system_ms();
    printf("JLGPU SVG解析渲染时间：%d", t_parse1 - t_parse2);
    INFO_PRINTF("jlgpu vector test: file svg loaded from storage/res_nor_mode/C/lvgl/svg.svg\n");
    return;
    /* ---------- 测试3：直接矢量路径，绕过 SVG 解析，走 lv_draw_vector -> JLGPU（已废弃，return 之后不可达） ---------- */
    /* 用一个独立小 canvas 作为绘制目标，finish_layer 会立即派发 vector 任务 */
    static uint8_t test_canvas_buf[240 * 120 * 2];  /* RGB565 */
    lv_obj_t *test_canvas = lv_canvas_create(lv_scr_act());
    lv_canvas_set_buffer(test_canvas, test_canvas_buf, 240, 120, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(test_canvas, 0, 100);

    lv_layer_t layer;
    lv_canvas_init_layer(test_canvas, &layer);

    lv_draw_vector_dsc_t *dsc = lv_draw_vector_dsc_create(&layer);
    lv_draw_vector_dsc_set_fill_color32(dsc, lv_color32_make(0, 255, 0, LV_OPA_COVER));

    /* 一个实心圆 */
    lv_vector_path_t *path = lv_vector_path_create(LV_VECTOR_PATH_QUALITY_MEDIUM);
    lv_fpoint_t c = { 60, 60 };
    lv_vector_path_append_circle(path, &c, 50, 50);
    lv_draw_vector_dsc_add_path(dsc, path);
    lv_vector_path_delete(path);

    /* 一个实心矩形（多路径复用同一 dsc） */
    path = lv_vector_path_create(LV_VECTOR_PATH_QUALITY_MEDIUM);
    lv_vector_path_append_rectangle(path, 130, 10, 100, 100, 0, 0);
    lv_draw_vector_dsc_add_path(dsc, path);
    lv_vector_path_delete(path);

    lv_draw_vector(dsc);
    lv_draw_vector_dsc_delete(dsc);

    lv_canvas_finish_layer(test_canvas, &layer);
    INFO_PRINTF("jlgpu vector test: direct circle + rect drawn\n");
}

/*==========================================================================
 * FlatBuffer 瓦片文件自测
 *
 * 读 storage/res_nor_mode/C/lvgl/svg.fb，用手写的纯 C 读取器解成 LVGL SVG DOM，
 * 再走 lv_draw_vector -> LV_DRAW_TASK_TYPE_VECTOR -> lv_draw_jlgpu_vector 画到
 * 一块独立的 canvas 上，肉眼确认解析出来的图形对不对。
 *
 * 用法：把 AMAP_FBS_FILE_TEST 置 1，AMAP_USE_TILE_DEMO 开头会自动调用并 return。
 *       默认 0 关闭，不影响地图渲染。
 *==========================================================================*/
#define AMAP_FBS_FILE_TEST  0
#define AMAP_FBS_FILE_PATH  "storage/res_nor_mode/C/lvgl/temp.fb"
#define AMAP_FBS_FILE_MAX   (1024 * 1024)   /* 超过这个大小就不读了，防呆 */

void amap_fbs_file_test(void)
{
    FILE *fp = fopen(AMAP_FBS_FILE_PATH, "r");
    if (fp == NULL) {
        printf("fbsfile: 打不开 %s\n", AMAP_FBS_FILE_PATH);
        return;
    }
    size_t sz = flen(fp);
    printf("fbsfile: %s size=%u\n", AMAP_FBS_FILE_PATH, (unsigned)sz);
    if (sz < 12 || sz > AMAP_FBS_FILE_MAX) {
        printf("fbsfile: 大小异常，放弃\n");
        fclose(fp);
        return;
    }

    /* 读进 PSRAM。走 awk_file_read_adapter 是为了复用它的内部 SRAM 中转 buffer：
     * SD 的 DMA 直接写 PSRAM 会绕过 CPU cache，数据会错乱。 */
    uint8_t *buf = (uint8_t *)AMAP_MALLOC(sz);
    if (buf == NULL) {
        printf("fbsfile: malloc %u 失败\n", (unsigned)sz);
        fclose(fp);
        return;
    }
    size_t got = awk_file_read_adapter(buf, sz, fp);
    fclose(fp);
    printf("fbsfile: read=%u\n", (unsigned)got);
    if (got != sz) {
        printf("fbsfile: 读取不完整，放弃\n");
        AMAP_FREE(buf);
        return;
    }

    amap_fb_t fb = { buf, (uint32_t)sz };
    const uint8_t *tile = amap_fb_root(&fb);
    if (tile == NULL) {
        AMAP_FREE(buf);
        return;
    }

    /* 两个候选字段号：
     *   0 = tile.fbs 的 Tile.layers
     *   3 = 离线包（根表多出 x/y/z 三个字段）的 layers */
    static const uint32_t cand[2] = { AMAP_FB_TILE_LAYERS, 3 };
    uint32_t nlayers = 0;
    const uint8_t *layers = NULL;
    for (uint32_t c = 0; c < 2 && nlayers == 0; c++) {
        uint32_t n = 0;
        const uint8_t *l = amap_fb_vec(&fb, tile, cand[c], 4, &n);
        printf("fbsfile: 字段 %u 当 layers -> n=%u\n", cand[c], n);
        if (l != NULL && n > 0) {
            layers = l;
            nlayers = n;
        }
    }
    if (nlayers == 0) {
        printf("fbsfile: 两个字段号都解不出 layers\n");
        AMAP_FREE(buf);
        return;
    }

    lv_obj_t *tc = NULL;
    uint8_t *tbuf = NULL;
    int drawn = 0;

    for (uint32_t i = 0; i < nlayers; i++) {
        const uint8_t *ly = amap_fb_vec_tbl(&fb, layers, nlayers, i);
        if (ly == NULL) {
            printf("fbsfile: layer[%u] 表指针为空\n", i);
            continue;
        }
        uint8_t dt = amap_fb_u8_field(&fb, ly, AMAP_FB_LAYER_DATA_TYPE, 0);
        const uint8_t *sv = amap_fb_sub(&fb, ly, AMAP_FB_LAYER_DATA);

        uint16_t w = 0, h = 0;
        uint32_t ng = 0, np = 0;
        if (sv != NULL) {
            w = amap_fb_u16_field(&fb, sv, AMAP_FB_SVG_WIDTH, 0);
            h = amap_fb_u16_field(&fb, sv, AMAP_FB_SVG_HEIGHT, 0);
            const uint8_t *groups = amap_fb_vec(&fb, sv, AMAP_FB_SVG_GROUPS, 4, &ng);
            for (uint32_t g = 0; g < ng; g++) {
                const uint8_t *gr = amap_fb_vec_tbl(&fb, groups, ng, g);
                if (gr == NULL) {
                    continue;
                }
                uint32_t n = 0;
                amap_fb_vec(&fb, gr, AMAP_FB_GROUP_PATHS, 4, &n);
                np += n;
            }
        }
        printf("fbsfile: layer[%u] type=%u sv=%p %ux%u groups=%u paths=%u\n",
               i, dt, (const void *)sv, w, h, ng, np);

        if (dt != AMAP_FB_LAYERDATA_SVGLayer || sv == NULL) {
            continue;
        }
        if (w == 0 || h == 0 || w > 2048 || h > 2048) {
            printf("fbsfile: layer[%u] 尺寸异常 %ux%u，跳过\n", i, w, h);
            continue;
        }

        lv_svg_render_obj_t *list = amap_fbs_build_render_list(&fb, sv);
        if (list == NULL) {
            printf("fbsfile: layer[%u] 渲染对象构造失败\n", i);
            continue;
        }

        /* 第一层建 canvas，后面的层叠画在同一块上（多层的 .fb 本来就该叠着看） */
        if (tc == NULL) {
            tbuf = (uint8_t *)AMAP_MALLOC((uint32_t)w * h * 2);
            if (tbuf == NULL) {
                printf("fbsfile: canvas buffer %ux%u 分配失败\n", w, h);
                lv_svg_render_delete(list);
                break;
            }
            memset(tbuf, 0xFF, (uint32_t)w * h * 2);
            tc = lv_canvas_create(lv_scr_act());
            lv_obj_remove_flag(tc, LV_OBJ_FLAG_SCROLLABLE);
            lv_canvas_set_buffer(tc, tbuf, w, h, LV_COLOR_FORMAT_RGB565);
            lv_obj_set_pos(tc, 0, 0);
            printf("fbsfile: canvas %ux%u @0,0\n", w, h);
        }

        lv_layer_t layer;
        lv_canvas_init_layer(tc, &layer);
        lv_draw_vector_dsc_t *dsc = lv_draw_vector_dsc_create(&layer);
        if (dsc == NULL) {
            lv_svg_render_delete(list);
            lv_canvas_finish_layer(tc, &layer);
            continue;
        }
        /* SVG 坐标就是瓦片坐标，直接画在 canvas 原点 */
        lv_matrix_t matrix;
        lv_matrix_identity(&matrix);
        lv_draw_vector_dsc_set_transform(dsc, &matrix);

        lv_draw_svg_render(dsc, list);
        lv_draw_vector(dsc);
        lv_draw_vector_dsc_delete(dsc);
        lv_canvas_finish_layer(tc, &layer);
        lv_svg_render_delete(list);
        drawn++;
    }

    lv_disp_t *disp = lv_disp_get_default();
    if (disp != NULL) {
        lv_refr_now(disp);
    }
    printf("fbsfile: drawn=%d\n", drawn);

    /* buf 故意不释放：渲染对象里可能还留着指向它的引用，自测入口一直持有到进程结束。 */
    (void)buf;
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
static lv_obj_t *btn_nav = NULL;
static lv_obj_t *btn_lock = NULL;        // 锁车态开关按钮（居中按钮）
static lv_obj_t *btn_head = NULL;        // 车头朝上开关按钮
static lv_obj_t *btn_zoom_in = NULL;     // 放大按钮（+）
static lv_obj_t *btn_zoom_out = NULL;    // 缩小按钮（-）
static lv_obj_t *btn_poi = NULL;         // POI 显示/隐藏按钮（P）
static lv_obj_t *btn_gps = NULL;         // GPS 定位按钮（图标同 demos/map）
static lv_obj_t *s_gps_marker = NULL;    // 定位成功后地图上的蓝色圆点
static lv_obj_t *s_gps_status_label = NULL; // 定位状态提示（Locating... / 成功 / 超时）
static lv_timer_t *s_gps_locate_timer = NULL;
static lv_timer_t *s_gps_status_hide_timer = NULL;  // 成功后自动隐藏提示
static uint32_t s_gps_locate_start_tick = 0;
static bool      s_gps_inited = false;   // gps_init 只做一次
static bool      s_gps_located = false;  // 是否已经拿到过有效定位
static double    s_gps_located_lat = 0.0;
static double    s_gps_located_lon = 0.0;
static bool      s_car_locked = false;   // 当前是否处于锁车态
static bool      s_heading_up = false;   // 当前是否车头朝上（否则正北朝上）
static bool      s_navi_arrived = false; // 本次导航是否已处理过"到达终点"的按钮复位
#if AMAP_NAVI_INFO_PANEL_EN
static bool      s_navi_remain_seen = false; // 是否见过 >0 的全程剩余距离（防首帧 0 值误判到达）
#endif

/* 开/关"锁车态"（车标钉在视图中心）。
 *   locked=true ：先把地图锚点设成屏幕正中心，再切 AWK_NAVI_SHOW_MODE_CAR_POSITION_LOCKED。
 *                 SDK 的锁车态会把地图中心压在车标经纬度上（反汇编确认：
 *                 awk_navi_map_handle_show_car_position_locked 内部调 awk_map_set_center），
 *                 锚点 0.5/0.5 表示"中心点经纬度落在屏幕正中"，两者一配车标就钉死了；
 *                 之后每次定位 SDK 都会重新居中。
 *   locked=false：切回普通态，地图不再跟着车走，得自己拖。
 * 按钮回调和 nav_cb 都走这里，s_car_locked 和 SDK 的实际状态不会打架。
 * 返回 SDK 的返回值，<0 表示失败。 */
static int32_t amap_navi_apply_car_lock(bool locked)
{
    if (locked) {
        /* 锚点必须在切模式之前设：切模式时 SDK 会立刻按当前锚点重算一次居中，
         * 反过来的话第一次居中会落在旧锚点上，要等下一帧才纠正过来。 */
        awk_map_view_anchor_t anchor;
        anchor.anchor_x = 0.5f;
        anchor.anchor_y = 0.5f;
        int32_t aret = awk_map_set_map_view_anchor(mapId, anchor);
        printf("地图锚点设为屏幕中心: ret=%d\n", aret);
    }

    /* 切回锁车态时 SDK 会按 view_config.locked_zoom_level 重新设一次级别
     * （反汇编 awk_navi_map_handle_show_car_position_locked 确认），会把用户用
     * +/- 调过的级别冲掉。先记下当前级别，切完再按回去；不锁时不用管。 */
    float keep_level = locked ? awk_map_get_level(mapId) : -1.0f;

    int32_t ret = awk_navi_set_show_mode(locked ? AWK_NAVI_SHOW_MODE_CAR_POSITION_LOCKED
                                         : AWK_NAVI_SHOW_MODE_NONE);
    s_car_locked = locked;
    if (keep_level >= 0.0f) {
        awk_map_set_level(mapId, keep_level);
    }

    /* 按钮底色跟着状态走：锁着的时候高亮成主题蓝，一眼看出当前状态。
     * 标签文字是固定的 "C"，状态靠颜色区分（ASCII 单字，不依赖中文字库）。 */
    if (btn_lock != NULL) {
        lv_obj_set_style_bg_color(btn_lock, lv_color_hex(locked ? 0x1A73E8 : 0x333333), 0);
    }

    /* 车头朝上只在锁车态下可用：解锁时顺带复位成正北朝上（H 回灰），
     * 否则会留下 H 亮蓝、C 已变灰的矛盾状态。 */
    if (!locked && s_heading_up) {
        awk_navi_set_tracking_mode(AWK_NAVI_TRACKING_MODE_MAP_NORTH);
        s_heading_up = false;
        if (btn_head != NULL) {
            lv_obj_set_style_bg_color(btn_head, lv_color_hex(0x333333), 0);
        }
    }
    return ret;
}

#if AMAP_NAVI_GPS_SIM_EN || AMAP_NAVI_INFO_PANEL_EN
/* 到达终点：C/H 两个按钮回灰，自动退出锁车态并恢复正北朝上。
 *
 * 到达后 SDK 不会自动结束导航，按钮仍然可点；只是 H 必须等 C 重新亮蓝后才能点
 * （见 head_btn_cb 的锁车态判断）。整个过程只做一次：s_navi_arrived 置位后，
 * GPS 模拟和 guide_info 两条到达路径谁后到谁直接返回。 */
static void amap_navi_arrived_reset_view(void)
{
    if (s_navi_arrived) {
        return;
    }
    s_navi_arrived = true;

    /* 走解锁路径：内部会把 C 置灰，并且因为 s_heading_up 为真而一并复位 H */
    amap_navi_apply_car_lock(false);

    /* 兜底再把跟踪模式按一次正北：上面只在 s_heading_up 为真时才复位跟踪模式 */
    awk_navi_set_tracking_mode(AWK_NAVI_TRACKING_MODE_MAP_NORTH);
    s_heading_up = false;
    if (btn_head != NULL) {
        lv_obj_set_style_bg_color(btn_head, lv_color_hex(0x333333), 0);
    }

    /* 切显示模式/跟踪模式只改地图状态，模拟器停下后没有人再触发重绘，这里补一帧 */
    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();
}

/* guide_info 回调由 SDK 内部触发，途中直接切显示模式/重绘不安全，丢到 LVGL 线程再做 */
static void amap_navi_arrived_async(void *user_data)
{
    (void)user_data;
    amap_navi_arrived_reset_view();
}
#endif /* AMAP_NAVI_GPS_SIM_EN || AMAP_NAVI_INFO_PANEL_EN */

/* 锁车态按钮回调：在"锁车态"和"普通态"之间来回切。 */
static void lock_btn_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED) {
        return;
    }
    if (!awk_navi_is_navigating()) {
        printf("锁车态按钮: 还没开始导航，先点 N 规划路线\n");
        return;
    }

    int32_t ret = amap_navi_apply_car_lock(!s_car_locked);
    printf("锁车态按钮: %s ret=%d\n", s_car_locked ? "锁定（车标居中）" : "解锁（可自由拖动）", ret);

    /* 切模式只改地图状态，画面不会自己重画，得补一帧 */
    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();
}

/* 车头朝上按钮回调：正北朝上 <-> 车头朝上。
 *
 * 交给 SDK 的 tracking_mode 处理：导航 View 会按定位里喂给 awk_navi_update_location()
 * 的 heading 调 awk_map_set_roll_angle()（反汇编 awk_navi_map_set_map_status 确认），
 * 瓦片位置由 SDK 转，瓦片内容由渲染侧按每帧读到的 posture.roll_angle 转
 * （见 s_map_roll_deg）。 */
static void head_btn_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED) {
        return;
    }
    if (!awk_navi_is_navigating()) {
        printf("车头朝上按钮: 还没开始导航，先点 N 规划路线\n");
        return;
    }
    /* H 只允许在 C 亮蓝（锁车态）时切换；C 灰着的时候点 H 不响应 */
    if (!s_car_locked) {
        printf("车头朝上按钮: 先点 C 进入锁车态\n");
        return;
    }

    bool on = !s_heading_up;
    int32_t ret = awk_navi_set_tracking_mode(on ? AWK_NAVI_TRACKING_MODE_CAR_NORTH
                  : AWK_NAVI_TRACKING_MODE_MAP_NORTH);
    if (ret != 0) {
        /* -1 一般是"导航没初始化"或"模式没变"，此时不动本地状态，按钮颜色就不会骗人 */
        printf("车头朝上按钮: 切换失败 ret=%d\n", ret);
        return;
    }

    s_heading_up = on;
    /* 按钮底色跟着状态走：蓝 = 车头朝上，灰 = 正北朝上（同锁车态按钮的约定） */
    if (btn_head != NULL) {
        lv_obj_set_style_bg_color(btn_head, lv_color_hex(on ? 0x1A73E8 : 0x333333), 0);
    }
    printf("车头朝上按钮: %s\n", on ? "开（车头朝上）" : "关（正北朝上）");

    /* 切模式只改地图状态，画面不会自己重画。渲染两帧：第一帧把新姿态收进渲染
     * 数据（culling 走 change flag），第二帧才真正画到适配器上（同 nav_cb 末尾）。 */
    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();
    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();
}

/* 缩放按钮共用的处理：在当前级别上加减一档。
 * 级别现取 awk_map_get_level() 而不是自己记账：导航开始、切回锁车态时 SDK 会按
 * view_config.locked_zoom_level 重置级别，自己存的数容易和实际值对不上。 */
static void amap_zoom_apply(float delta)
{
    float level = awk_map_get_level(mapId);
    if (level < 0.0f) {
        level = (float)AMAP_MAP_ZOOM_LEVEL;     /* SDK 还没就绪，退回建图级别 */
    }
    level += delta;
    if (level < (float)AMAP_ZOOM_LEVEL_MIN) {
        level = (float)AMAP_ZOOM_LEVEL_MIN;
    }
    if (level > (float)AMAP_ZOOM_LEVEL_MAX) {
        level = (float)AMAP_ZOOM_LEVEL_MAX;
    }

    int32_t ret = awk_map_set_level(mapId, level);
    printf("缩放按钮: level=%.1f ret=%d\n", level, ret);
    if (ret != 0) {
        return;
    }

    /* 改级别只改地图状态，画面不会自己重画，得补一帧。
     * 17 级以上/离线包缺级时 SDK 会走"低级别数据放大"，渲染侧由 adapter2
     * 记录到整屏画布后再统一提交（见 amap_map_record_tile / amap_map_commit）。 */
    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();

    /* 缩放后同一个经纬度落在不同的屏幕位置，定位蓝点跟着重算 */
    amap_gps_marker_refresh();
}

static void zoom_in_btn_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_SHORT_CLICKED) {
        amap_zoom_apply(AMAP_ZOOM_LEVEL_STEP);
    }
}

static void zoom_out_btn_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_SHORT_CLICKED) {
        amap_zoom_apply(-AMAP_ZOOM_LEVEL_STEP);
    }
}

/* SDK 内部上下文访问器。awk_context_holder.o 导出了这个符号，但公开头文件里没有声明。
 * awk_init 会把调用者传进来的 context 拷贝到 SDK 自己的 buffer，所以改本地
 * static awk_context_t context 对渲染没有影响，只能从这里拿内部指针。 */
extern awk_context_t *awk_context_holder_get_context(void);

/* 地图停着的时候 awk_map_do_render() 其实什么都不画：awk_map_view_do_render 只在
 * need_force_render 为真、posture 变了、或某个层的 need_render() 返回真时才渲染，
 * 否则连 begin/commit 都不调用，上一帧残留的 POI 对象自然也不会被隐藏（这就是
 * 按下 P 后必须挪一下地图 POI 才消失的原因）。翻转 POI 开关只改变回调返回值，
 * 不会让任何层变脏，所以这里临时打开 need_force_render 强制真渲染一帧。 */
static void amap_force_render_frame(void)
{
    awk_context_t *ctx = awk_context_holder_get_context();

    if (ctx != NULL) {
        ctx->need_force_render = true;
    }

    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();

    if (ctx != NULL) {
        ctx->need_force_render = false;
    }
}

/* POI 开关回调：蓝 = 显示 POI，灰 = 隐藏（跳过 POI 绘制，提帧率）。 */
static void poi_btn_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED) {
        return;
    }

    s_poi_hidden = !s_poi_hidden;
    if (btn_poi != NULL) {
        lv_obj_set_style_bg_color(btn_poi, lv_color_hex(s_poi_hidden ? 0x333333 : 0x1A73E8), 0);
    }
    printf("POI 按钮: %s\n", s_poi_hidden ? "隐藏（不画 POI，提帧率）" : "显示");

    /* 强制刷两帧：第一帧让 POI 层按新开关重新收集对象（关掉时不发 draw 回调，
     * commit 会把上一帧残留的 POI 对象隐藏掉），第二帧把结果显示出来。 */
    amap_force_render_frame();
    amap_force_render_frame();
}

/* ============================================================================
 * GPS 定位按钮
 * ----------------------------------------------------------------------------
 * 仿照 demos/map 的定位按钮：点一下打开 GPS 接收机，每 200ms 轮询一次 NMEA，
 * 拿到有效定位（fix_mode > 0）后：
 *   1) 把地图锚点设成屏幕中心，center 到当前经纬度（等价于"回到我的位置"）
 *   2) 在该坐标对应的屏幕位置画一个蓝点（同 demos/map 的定位图标）
 *   3) 提示 "GPS located!" 并 2s 后自动隐藏
 * 15s 没定位到就提示 "GPS locate timeout!" 并停掉轮询。
 * 定位点按当前屏幕坐标钉，用户一拖地图就藏起来（拖完不会再自动重算位置）。
 * ==========================================================================*/

static void amap_gps_show_status(const char *text)
{
    if (s_gps_status_label == NULL) {
        s_gps_status_label = lv_label_create(lv_layer_top());
        lv_label_set_text(s_gps_status_label, "");
        lv_obj_set_width(s_gps_status_label, 240);
        lv_obj_set_style_text_align(s_gps_status_label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_color(s_gps_status_label, lv_color_hex(0xffffff), 0);
        lv_obj_set_style_bg_color(s_gps_status_label, lv_color_hex(0x333333), 0);
        lv_obj_set_style_bg_opa(s_gps_status_label, LV_OPA_70, 0);
        lv_obj_set_style_pad_all(s_gps_status_label, 6, 0);
        lv_obj_set_style_radius(s_gps_status_label, 6, 0);
        lv_obj_align(s_gps_status_label, LV_ALIGN_TOP_MID, 0, 10);
        lv_obj_add_flag(s_gps_status_label, LV_OBJ_FLAG_HIDDEN);
    }

    if (text != NULL && text[0] != '\0') {
        lv_label_set_text(s_gps_status_label, text);
        lv_obj_remove_flag(s_gps_status_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(s_gps_status_label);
    } else {
        lv_label_set_text(s_gps_status_label, "");
        lv_obj_add_flag(s_gps_status_label, LV_OBJ_FLAG_HIDDEN);
    }
}

static void amap_gps_status_hide_cb(lv_timer_t *timer)
{
    amap_gps_show_status("");
    lv_timer_delete(timer);
    s_gps_status_hide_timer = NULL;
}

/* 画定位蓝点（和 demos/map 的当前位置圆点同款：蓝底 + 白边），中心对准 (x, y) */
static void amap_gps_marker_show(int32_t x, int32_t y)
{
    if (s_gps_marker == NULL) {
        s_gps_marker = lv_obj_create(lv_layer_top());
        lv_obj_set_size(s_gps_marker, 18, 18);
        lv_obj_set_style_radius(s_gps_marker, 9, 0);
        lv_obj_set_style_bg_color(s_gps_marker, lv_color_hex(0x1a73e8), 0);
        lv_obj_set_style_bg_opa(s_gps_marker, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(s_gps_marker, 2, 0);
        lv_obj_set_style_border_color(s_gps_marker, lv_color_hex(0xffffff), 0);
        lv_obj_set_style_pad_all(s_gps_marker, 0, 0);
        lv_obj_set_style_shadow_width(s_gps_marker, 0, 0);
        lv_obj_clear_flag(s_gps_marker, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(s_gps_marker, LV_OBJ_FLAG_CLICKABLE);  /* 不拦地图拖动 */
    }
    lv_obj_set_pos(s_gps_marker, x - 9, y - 9);
    lv_obj_remove_flag(s_gps_marker, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_gps_marker);
}

static void amap_gps_marker_hide(void)
{
    if (s_gps_marker != NULL) {
        lv_obj_add_flag(s_gps_marker, LV_OBJ_FLAG_HIDDEN);
    }
}

/* 按定位经纬度重新算屏幕坐标，让蓝点始终钉在地图上的那个位置。
 * 拖动/缩放地图后 SDK 的 map_center 变了，同样的经纬度对应新的屏幕坐标。
 * 导航中不画：当前位置由 SDK 的车标表示，再叠一个 GPS 蓝点会重复。 */
static void amap_gps_marker_refresh(void)
{
    if (!s_gps_located || mapId == 0) {
        return;
    }
    if (awk_navi_is_navigating()) {
        amap_gps_marker_hide();
        return;
    }

    awk_map_coord2d_t pos;
    pos.lat = s_gps_located_lat;
    pos.lon = s_gps_located_lon;

    int32_t px = 0;
    int32_t py = 0;
    if (awk_map_lonlat_to_xy(mapId, pos, &px, &py) == 0) {
        amap_gps_marker_show(px, py);
    }
}

/* 定位成功：居中地图 + 打点 + 提示 */
static void amap_gps_apply_location(double wgs_lat, double wgs_lon)
{
    double lat = wgs_lat;
    double lon = wgs_lon;

#if AMAP_GPS_WGS84_TO_GCJ02
    /* 直接用 SDK 自带的 WGS84 -> 高德坐标(mgs/GCJ02)转换。
     * 不要自己抄网上的简化公式：那个版本带几米的系统偏差，定位点上图会"偏一点"；
     * SDK 这份是和高德底图配套的官方实现，点能严丝合缝压在路面上。 */
    double mgs_lon = 0.0;
    double mgs_lat = 0.0;
    awk_map_wgs84_to_mgs(wgs_lon, wgs_lat, &mgs_lon, &mgs_lat);
    lat = mgs_lat;
    lon = mgs_lon;
#endif

    s_gps_located = true;
    s_gps_located_lat = lat;
    s_gps_located_lon = lon;
#if AMAP_GPS_WGS84_TO_GCJ02
    printf("[GPS] 定位成功: WGS84 %.6f,%.6f -> AMAP %.6f,%.6f\n",
           wgs_lat, wgs_lon, lat, lon);
#else
    printf("[GPS] 定位成功: %.6f,%.6f\n", lat, lon);
#endif

    if (mapId == 0) {
        /* 地图还没建好（激活/建图失败），只记下坐标，不碰 SDK */
        printf("[GPS] 地图未创建，跳过居中\n");
        return;
    }

    /* 锚点设成屏幕正中心，set_center 后定位点就落在屏幕正中；
     * 和锁车态用的是同一套约定（amap_navi_apply_car_lock 里也是 0.5/0.5）。 */
    awk_map_view_anchor_t anchor;
    anchor.anchor_x = 0.5f;
    anchor.anchor_y = 0.5f;
    awk_map_set_map_view_anchor(mapId, anchor);

    awk_map_coord2d_t center;
    center.lat = lat;
    center.lon = lon;
    int32_t cret = awk_map_set_center(mapId, center);
    printf("[GPS] 地图居中: ret=%d\n", cret);

    /* 居中只改地图状态，不补帧画面不会变；强制刷两帧（同锁车态/H 按钮，
     * 第一帧把新姿态收进渲染数据，第二帧真正画出来）。 */
    amap_force_render_frame();
    amap_force_render_frame();

    /* 导航中不画定位蓝点：当前位置由 SDK 的车标表示 */
    if (awk_navi_is_navigating()) {
        amap_gps_marker_hide();
        return;
    }

    /* 屏幕坐标由 SDK 按最新姿态换算，比自己假设"就在正中心"稳 */
    int32_t px = 0;
    int32_t py = 0;
    if (awk_map_lonlat_to_xy(mapId, center, &px, &py) == 0) {
        amap_gps_marker_show(px, py);
    } else {
        amap_gps_marker_show(map_hor / 2, map_ver / 2);
    }
}

static void amap_gps_locate_timer_cb(lv_timer_t *timer)
{
    gps_poll();
    gps_data_t gps;
    gps_get_info(&gps);

    if (gps.valid && gps.fix_mode > 0) {
        double lat = gps.latitude_e7 / 10000000.0;
        double lon = gps.longitude_e7 / 10000000.0;

        printf("[GPS] fix=%d sat=%d\n", gps.fix_mode, gps.satellites_used);
        amap_gps_apply_location(lat, lon);

        amap_gps_show_status("GPS located!");
        if (s_gps_status_hide_timer != NULL) {
            lv_timer_delete(s_gps_status_hide_timer);
        }
        s_gps_status_hide_timer = lv_timer_create(amap_gps_status_hide_cb, 2000, NULL);

        lv_timer_delete(timer);
        s_gps_locate_timer = NULL;
        return;
    }

    if (lv_tick_elaps(s_gps_locate_start_tick) >= AMAP_GPS_LOCATE_TIMEOUT_MS) {
        printf("[GPS] 定位超时\n");
        amap_gps_show_status("GPS locate timeout!");
        lv_timer_delete(timer);
        s_gps_locate_timer = NULL;
        return;
    }

    int poll_cnt = 0;
    int byte_cnt = 0;
    gps_get_debug_counters(&poll_cnt, &byte_cnt);
    printf("[GPS] 定位中... valid:%d fix:%d sat:%d poll:%d byte:%d\n",
           gps.valid, gps.fix_mode, gps.satellites_used, poll_cnt, byte_cnt);
}

/* GPS 定位按钮回调：打开 GPS 并开始轮询，已在定位中就忽略重复点击 */
static void gps_locate_btn_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED) {
        return;
    }
    if (s_gps_locate_timer != NULL) {
        printf("[GPS] 定位进行中，忽略重复点击\n");
        return;
    }
    /* 清掉上一次成功提示的自动隐藏定时器，避免它把本次 Locating 提示提前藏掉 */
    if (s_gps_status_hide_timer != NULL) {
        lv_timer_delete(s_gps_status_hide_timer);
        s_gps_status_hide_timer = NULL;
    }

    if (!s_gps_inited) {
        gps_init();
        s_gps_inited = true;
    }

    printf("[GPS] 开始定位\n");
    amap_gps_show_status("Locating...");
    s_gps_locate_start_tick = lv_tick_get();
    s_gps_locate_timer = lv_timer_create(amap_gps_locate_timer_cb,
                                         AMAP_GPS_POLL_INTERVAL_MS, NULL);
}

/* ============================================================================
 * 导航（路径规划）
 * ==========================================================================*/

/* 导航 View 的文字测量回调。
 * 签名见 awk_navi_defines.h 的 measure_text_callback：float 出参 + void 返回，
 * 和地图渲染那套 awk_render_measure_text_adapter（int32_t 出参 + bool 返回）
 * 不是同一个东西，不能互相赋值。
 * 本 demo 把导航自带的 UI 元素全关了（show_ui_elements=false），量出来的字没有用处，
 * 给 0 不影响路线绘制。 */
static void amap_navi_measure_text(const char *text, const awk_navi_text_style *style,
                                   float *width, float *ascender, float *descender)
{
    (void)text;
    (void)style;
    if (width) {
        *width     = 0.0f;
    }
    if (ascender) {
        *ascender  = 0.0f;
    }
    if (descender) {
        *descender = 0.0f;
    }
}

/* SDK 对四个点覆盖物做了硬校验：start / end / way_point / car 的
 * normal_marker.icon_texture.texture_id 必须 >= 1，否则 awk_init_navi_view 直接返回
 * -101 / -102 / -103 / -104（反汇编 lib 确认的校验顺序就是这个）。
 * 本 demo 暂时不显示这些图标，就上传一张 2x2 全透明纹理占位把校验过掉，
 * 覆盖物本身再设 icon_visible=false，视觉上只剩路线。
 * 返回 texture_id：>0 成功，<=0 失败。 */
static int32_t amap_navi_placeholder_texture(void)
{
    static int32_t tex_id = 0;
    if (tex_id != 0) {
        return tex_id;
    }

    /* 2x2 ARGB8888，全 0 = 全透明。buffer 必须常驻，不能是栈上临时数组。 */
    static uint8_t transparent_px[2 * 2 * 4] = {0};
    awk_map_texture_data_t bmp;
    memset(&bmp, 0, sizeof(bmp));
    bmp.pixel_mode  = AWK_PIXEL_MODE_ARGB_8888;
    bmp.buffer      = transparent_px;
    bmp.buffer_size = sizeof(transparent_px);
    bmp.width       = 2;
    bmp.height      = 2;
    bmp.stride      = 4;
    bmp.view_box.width  = 2;
    bmp.view_box.height = 2;

    tex_id = awk_map_add_texture(&bmp);
    printf("导航占位纹理 texture_id=%d\n", tex_id);
    return tex_id;
}

/* ==================== 程序化图标纹理（车标 / 起点 / 终点） ====================
 * 为什么是"算"出来的：本 SDK 的纹理接口只吃裸像素 —— awk_map_texture_data_t 就是
 * awk_bitmap_t {pixel_mode, buffer, width, height, stride, ...}，没有 SVG 也没有
 * 图片文件这条通路；demo 里也没有现成的图标素材。所以这三张小图直接在代码里按几何
 * 形状生成，省掉三份资源文件。
 *
 * 渲染路径（反汇编确认）：点覆盖物的图标在 SDK 里由 awk_map_point_layer_do_render_marker
 * 绘制，它调的是 render_proxy_draw_bitmap —— 也就是 demo 里**已经实现**的
 * awk_render_bitmap_adapter（POI 图标走的是同一条路）。所以点覆盖物那个
 * awk_render_point_adapter 回调不用实现，这里给出真纹理 + icon_visible=true 就能显示。
 * 车标朝向由 SDK 通过 style->angle 传进来（adapter 里 lv_img_set_angle 转），
 * 所以下面画的一律是"正北朝上"的原始朝向。 */

#define AMAP_NAVI_ICON_SIZE 40      // 图标边长（像素）；SDK 还会按 icon_texture.scale 缩放
/* 每像素的超采样密度：覆盖率有 SS*SS+1 级。原来是 3（10 级），40px 的圆盘上
 * 外圈边缘能看出台阶；4 提到 17 级，代价只是启动时多算一遍（一次性）。 */
#define AMAP_ICON_SS        4

typedef struct {
    uint8_t r, g, b;
} amap_icon_rgb_t;
typedef int (*amap_icon_shape_fn)(float x, float y);   // 入参：归一化坐标，见下

/* 三角形内外判定（半平面法，不关心顶点绕向）。 */
static int amap_icon_in_tri(float px, float py,
                            float ax, float ay, float bx, float by, float cx, float cy)
{
    float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
    float d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
    float d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
    int neg = (d1 < 0.0f) || (d2 < 0.0f) || (d3 < 0.0f);
    int pos = (d1 > 0.0f) || (d2 > 0.0f) || (d3 > 0.0f);
    return !(neg && pos);
}

/* 形状判定统一用"归一化坐标"：以图标中心为原点、半个图标边长 = 1 个单位。
 * 这样改 AMAP_NAVI_ICON_SIZE 时形状自动跟着缩放，顶点不用动。
 * s 是整体缩放，用来把"填充"和"外圈描边"两个版本套同一套顶点。 */

/* 导航箭头：顶点朝上（-y），底边中间往上凹一个口 —— 就是高德/谷歌那个纸飞机。
 * 拆成 (顶点, 左底角, 凹口) 和 (顶点, 凹口, 右底角) 两个三角形。 */
static int amap_icon_arrow(float x, float y, float s)
{
    return amap_icon_in_tri(x, y, 0.0f, -0.82f * s, -0.70f * s, 0.78f * s, 0.0f, 0.20f * s)
           || amap_icon_in_tri(x, y, 0.0f, -0.82f * s, 0.0f, 0.20f * s, 0.70f * s, 0.78f * s);
}

static int amap_icon_disc(float x, float y, float r)
{
    return (x * x + y * y) <= (r * r);
}

/* 给上面两个形状套上 amap_icon_shape_fn 的签名：fill = 填充区，ring = 外圈（描边）区 */
static int amap_icon_arrow_fill(float x, float y)
{
    return amap_icon_arrow(x, y, 1.00f);
}
static int amap_icon_arrow_ring(float x, float y)
{
    return amap_icon_arrow(x, y, 1.15f);
}
static int amap_icon_disc_fill (float x, float y)
{
    return amap_icon_disc (x, y, 0.55f);
}
static int amap_icon_disc_ring (float x, float y)
{
    return amap_icon_disc (x, y, 0.72f);
}

/* 按几何形状生成一张 ARGB_8888 图标并上传成纹理。
 * 每像素 AMAP_ICON_SS×AMAP_ICON_SS 超采样，覆盖率和颜色都按子采样算 ——
 * 外轮廓的 alpha 和内圈描边的颜色分界都能得到抗锯齿。
 *
 * ⚠️ buffer 交给 awk_map_add_texture 之后必须常驻（SDK 只存指针、不拷贝像素），
 *    所以 AMAP_MALLOC 之后**故意不释放**。三个图标各自只在首次用到时生成一次。
 * 返回 texture_id：>0 成功，<=0 失败。 */
static int32_t amap_make_icon_texture(amap_icon_shape_fn is_ring, amap_icon_rgb_t ring_rgb,
                                      amap_icon_shape_fn is_fill, amap_icon_rgb_t fill_rgb,
                                      const char *name)
{
    const int   size = AMAP_NAVI_ICON_SIZE;
    const float half = (float)size * 0.5f;

    uint8_t *px = (uint8_t *)AMAP_MALLOC((uint32_t)size * (uint32_t)size * 4);
    if (px == NULL) {
        printf("导航图标 %s: 像素 buffer 分配失败\n", name);
        return -1;
    }

    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            uint8_t *p = px + ((uint32_t)y * (uint32_t)size + (uint32_t)x) * 4;

            /* SS*SS 超采样。**颜色也要按子采样累加**，不能按像素中心硬判：
             * 填充区（圆盘 r=0.55 / 箭头 scale=1.00）和外圈（0.72 / 1.15）之间
             * 是白色描边，分界如果硬判，那条内圈边界就是一圈台阶 —— 比外轮廓
             * 的锯齿还显眼。按覆盖率把两种颜色加权平均，内外两条边就都平滑了。 */
            int cover = 0;
            int sr = 0, sg = 0, sb = 0;
            for (int sy = 0; sy < AMAP_ICON_SS; sy++) {
                for (int sx = 0; sx < AMAP_ICON_SS; sx++) {
                    float fx = ((float)x + ((float)sx + 0.5f) / AMAP_ICON_SS - half) / half;
                    float fy = ((float)y + ((float)sy + 0.5f) / AMAP_ICON_SS - half) / half;
                    if (!is_ring(fx, fy)) {
                        continue;
                    }
                    cover++;
                    amap_icon_rgb_t c = is_fill(fx, fy) ? fill_rgb : ring_rgb;
                    sr += c.r;
                    sg += c.g;
                    sb += c.b;
                }
            }
            if (cover == 0) {
                p[0] = 0;
                p[1] = 0;
                p[2] = 0;
                p[3] = 0;   // 全透明
                continue;
            }
            /* ARGB_8888 的内存序就是 [A,R,G,B]（见 awk_render_bitmap_adapter_impl 里的换序）。
             * RGB 取"被覆盖的子采样"的均值 —— 直通 alpha，不是预乘。 */
            p[0] = (uint8_t)((cover * 255 + AMAP_ICON_SS * AMAP_ICON_SS / 2) / (AMAP_ICON_SS * AMAP_ICON_SS));
            p[1] = (uint8_t)((sr + cover / 2) / cover);   // R
            p[2] = (uint8_t)((sg + cover / 2) / cover);   // G
            p[3] = (uint8_t)((sb + cover / 2) / cover);   // B
        }
    }

    awk_map_texture_data_t bmp;
    memset(&bmp, 0, sizeof(bmp));
    bmp.pixel_mode  = AWK_PIXEL_MODE_ARGB_8888;
    bmp.buffer      = px;
    bmp.buffer_size = (uint32_t)size * (uint32_t)size * 4;
    bmp.width       = (uint32_t)size;
    bmp.height      = (uint32_t)size;
    bmp.stride      = (uint32_t)size * 4;   // 每像素 4 字节
    bmp.view_box.width  = (uint32_t)size;
    bmp.view_box.height = (uint32_t)size;

    int32_t tex_id = awk_map_add_texture(&bmp);
    printf("导航图标 %s: %dx%d texture_id=%d\n", name, size, size, tex_id);
    return tex_id;
}

/* 车标：蓝底白边的导航箭头（蓝和高德主线同色，压在线上也分得清）。 */
static int32_t amap_navi_car_texture(void)
{
    static int32_t tex_id = -2;   // -2 = 还没生成过；失败也缓存，免得反复 malloc
    if (tex_id == -2) {
        amap_icon_rgb_t white = { 0xFF, 0xFF, 0xFF };
        amap_icon_rgb_t blue  = { 0x1A, 0x73, 0xE8 };
        tex_id = amap_make_icon_texture(amap_icon_arrow_ring, white,
                                        amap_icon_arrow_fill, blue, "车标");
    }
    return tex_id;
}

/* 起点：绿点白边 */
static int32_t amap_navi_start_texture(void)
{
    static int32_t tex_id = -2;
    if (tex_id == -2) {
        amap_icon_rgb_t white = { 0xFF, 0xFF, 0xFF };
        amap_icon_rgb_t green = { 0x1E, 0x8E, 0x3E };
        tex_id = amap_make_icon_texture(amap_icon_disc_ring, white,
                                        amap_icon_disc_fill, green, "起点");
    }
    return tex_id;
}

/* 终点：红点白边 */
static int32_t amap_navi_end_texture(void)
{
    static int32_t tex_id = -2;
    if (tex_id == -2) {
        amap_icon_rgb_t white = { 0xFF, 0xFF, 0xFF };
        amap_icon_rgb_t red   = { 0xE0, 0x34, 0x2B };
        tex_id = amap_make_icon_texture(amap_icon_disc_ring, white,
                                        amap_icon_disc_fill, red, "终点");
    }
    return tex_id;
}

/* 路径规划成功回调。
 *
 * ⚠️ 本平台 printf 只认 %d / %s / %llu，**不认 %u，也不认 %zu**：
 *    %u 会原样打出字母 "u" 并且不消耗对应的那个参数，于是后面所有参数整体错位一格。
 *    之前打出来的 "距离=0m, 时间=2083s" 就是这么来的 —— 实际是 distance=2083、duration=729，
 *    因为 %u 没吃掉参数，%d 依次读到了前一个参数上。
 *    所以这里 size_t / uint32_t 一律显式转 (int) 用 %d 打。 */
/* ==================== 导航 GPS 模拟 ====================
 * 见文件头 AMAP_NAVI_GPS_SIM_* 宏的说明。
 *
 * 点序列是**自己拷一份**的：SDK 的 route_data 生命周期不归 demo 管，
 * 规划回调返回之后随时可能被回收，所以 prepare 阶段就拉平拷走。
 * 分两步（prepare / run）是因为规划回调跑在 nav_cb 的规划接口内部，
 * 那时候导航还没 start，喂定位没意义。
 *
 * 推进：按距离在折线上插值，不按点索引。高德路线点疏密不均，直道上几十米
 * 一个点、拐角处几米一个点；按点推进会让同一个 500ms 在直道上几乎不动、
 * 在拐角上却连转好几次，看起来就是"一到拐角角度疯狂动"。
 *
 * 朝向：取当前位置往前 LOOKAHEAD 米的弦方向，再做一阶低通。直接拿相邻两个点
 * 算方位角的话，拐角处点距可能不到 1 米，6 位小数的坐标量化误差（≈0.11m）
 * 就能让角度抖几十度；前瞻一段距离能把这种噪声稀释掉，过弯时也是渐变的。
 * 低通按最短弧插值，专门处理 359° -> 1° 这种环绕。 */
#define AMAP_PI 3.14159265358979323846

#if AMAP_NAVI_GPS_SIM_EN
typedef struct {
    awk_map_coord2d_t *pts;         // 拷贝的路线点（GCJ02 经纬度，已去掉重复点）
    uint32_t           count;
    uint32_t           seg;         // 当前所在段：pts[seg] -> pts[seg+1]
    double             seg_done;    // 当前段内已走的距离（米）
    double             seg_len;     // 当前段长度（米）
    double             heading;     // 平滑后的朝向（度，正北 0、顺时针）
    bool               has_heading; // 第一帧直接用原始朝向，不要从 0 慢慢转过去
    uint32_t           last_ms;     // 上一帧的时间戳，0 = 还没有（第一帧用 INTERVAL 兜底）
    lv_timer_t        *timer;
} amap_gps_sim_t;
static amap_gps_sim_t s_gps_sim;

static void amap_gps_sim_stop(void)
{
    if (s_gps_sim.timer != NULL) {
        lv_timer_delete(s_gps_sim.timer);
        s_gps_sim.timer = NULL;
    }
    if (s_gps_sim.pts != NULL) {
        AMAP_FREE(s_gps_sim.pts);
        s_gps_sim.pts = NULL;
    }
    s_gps_sim.count       = 0;
    s_gps_sim.seg         = 0;
    s_gps_sim.seg_done    = 0.0;
    s_gps_sim.seg_len     = 0.0;
    s_gps_sim.heading     = 0.0;
    s_gps_sim.has_heading = false;
    s_gps_sim.last_ms     = 0;
}

/* 两点平面距离（米）。路线点离得很近，用两点平均纬度做经度缩放足够。 */
static double amap_dist_m(double lon1, double lat1, double lon2, double lat2)
{
    double dx = (lon2 - lon1) * cos((lat1 + lat2) * 0.5 * AMAP_PI / 180.0) * 111320.0;
    double dy = (lat2 - lat1) * 111320.0;
    return sqrt(dx * dx + dy * dy);
}

/* 朝向：正北为 0、顺时针。两点离得很近，平面近似足够。 */
static double amap_bearing_deg(double lon1, double lat1, double lon2, double lat2)
{
    double dx  = (lon2 - lon1) * cos(lat1 * AMAP_PI / 180.0);
    double dy  = (lat2 - lat1);
    double deg = atan2(dx, dy) * 180.0 / AMAP_PI;
    return (deg < 0.0) ? (deg + 360.0) : deg;
}

/* 第 seg 段的长度（米）。seg 指到最后一个点时返回 0。 */
static double amap_seg_len(uint32_t seg)
{
    if (seg + 1 >= s_gps_sim.count) {
        return 0.0;
    }
    const awk_map_coord2d_t *a = &s_gps_sim.pts[seg];
    const awk_map_coord2d_t *b = &s_gps_sim.pts[seg + 1];
    return amap_dist_m(a->lon, a->lat, b->lon, b->lat);
}

/* 当前位置：在 seg 段内按 seg_done/seg_len 线性插值。 */
static void amap_gps_sim_position(double *lon, double *lat)
{
    uint32_t i = s_gps_sim.seg;
    if (i + 1 >= s_gps_sim.count) {
        *lon = s_gps_sim.pts[s_gps_sim.count - 1].lon;
        *lat = s_gps_sim.pts[s_gps_sim.count - 1].lat;
        return;
    }
    const awk_map_coord2d_t *a = &s_gps_sim.pts[i];
    const awk_map_coord2d_t *b = &s_gps_sim.pts[i + 1];
    double t = (s_gps_sim.seg_len > 0.0) ? (s_gps_sim.seg_done / s_gps_sim.seg_len) : 0.0;
    if (t > 1.0) {
        t = 1.0;
    }
    *lon = a->lon + (b->lon - a->lon) * t;
    *lat = a->lat + (b->lat - a->lat) * t;
}

/* 沿路线往前走 dist 米（可以一次跨过多段）。走到终点后停在最后一个点上。 */
static void amap_gps_sim_advance(double dist)
{
    while (dist > 0.0 && s_gps_sim.seg + 1 < s_gps_sim.count) {
        double remain = s_gps_sim.seg_len - s_gps_sim.seg_done;
        if (remain <= 0.0) {            // 去重后正常不会出现，保险
            s_gps_sim.seg++;
            s_gps_sim.seg_done = 0.0;
            s_gps_sim.seg_len  = amap_seg_len(s_gps_sim.seg);
            continue;
        }
        if (dist < remain) {
            s_gps_sim.seg_done += dist;
            break;
        }
        dist -= remain;
        s_gps_sim.seg++;
        s_gps_sim.seg_done = 0.0;
        s_gps_sim.seg_len  = amap_seg_len(s_gps_sim.seg);
    }
}

/* 从当前位置沿路线往前 lookahead 米取一个目标点，用"当前位置 -> 目标点"的
 * 方位角作为朝向。返回 false 表示目标点就是当前位置（路线走完了），沿用旧朝向。 */
static bool amap_gps_sim_lookahead(double lon, double lat, double *out_deg)
{
    uint32_t seg  = s_gps_sim.seg;
    double   done = s_gps_sim.seg_done;
    double   len  = s_gps_sim.seg_len;
    double   left = AMAP_NAVI_GPS_SIM_LOOKAHEAD;
    double   tlon = lon, tlat = lat;

    while (seg + 1 < s_gps_sim.count) {
        double seg_left = len - done;
        if (seg_left <= 0.0) {          // 保险，同 advance
            seg++;
            done = 0.0;
            len  = amap_seg_len(seg);
            continue;
        }
        if (left <= seg_left) {
            double t = (done + left) / len;
            const awk_map_coord2d_t *a = &s_gps_sim.pts[seg];
            const awk_map_coord2d_t *b = &s_gps_sim.pts[seg + 1];
            tlon = a->lon + (b->lon - a->lon) * t;
            tlat = a->lat + (b->lat - a->lat) * t;
            break;
        }
        left -= seg_left;
        seg++;
        done = 0.0;
        len  = amap_seg_len(seg);
    }

    if (seg + 1 >= s_gps_sim.count) {
        // 剩余路程不足 lookahead，直接拿最后一个点当目标
        tlon = s_gps_sim.pts[s_gps_sim.count - 1].lon;
        tlat = s_gps_sim.pts[s_gps_sim.count - 1].lat;
    }

    if (amap_dist_m(lon, lat, tlon, tlat) < 0.2) {
        return false;
    }
    *out_deg = amap_bearing_deg(lon, lat, tlon, tlat);
    return true;
}

/* 一阶低通，按最短弧插值：359° -> 1° 应该转 +2°，而不是 -358°。 */
static double amap_smooth_heading(double cur, double target)
{
    double d = target - cur;
    while (d > 180.0) {
        d -= 360.0;
    }
    while (d < -180.0) {
        d += 360.0;
    }
    double h = cur + d * AMAP_NAVI_GPS_SIM_HEAD_ALPHA;
    if (h < 0.0) {
        h += 360.0;
    }
    if (h >= 360.0) {
        h -= 360.0;
    }
    return h;
}

static void amap_gps_sim_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    /* 拖动中不推进模拟、也不渲染（AMAP_DRAG_DEFER_RENDER）：此时画面是"已渲染
     * 内容整体平移"，这里重画会把拖动效果冲掉。整帧跳过后 dt 会在下一次回调里
     * 补上，AMAP_NAVI_GPS_SIM_MAX_DIST 会兜住不会一下快进过整段路。 */
    if (amap_drag_is_deferring()) {
        return;
    }
    if (s_gps_sim.pts == NULL || s_gps_sim.count < 2 ||
        s_gps_sim.seg + 1 >= s_gps_sim.count) {
        printf("[GPS模拟] 到达终点，停止\n");
        amap_navi_arrived_reset_view();
        amap_gps_sim_stop();
        return;
    }

    /* 按真实流逝时间推进：回调周期由 awk_map_do_render() 的耗时决定（几百 ms），
     * 不能用 INTERVAL 当步长，否则渲染越慢车走得越慢。
     * 单帧最多走 MAX_DIST 米：喂进去的点本来就在路线上，正常不会脱线，
     * 这个上限只是防"卡了很久之后一口气快进"。 */
    uint32_t now  = get_system_ms();
    uint32_t dt   = (s_gps_sim.last_ms == 0) ? AMAP_NAVI_GPS_SIM_INTERVAL
                    : (now - s_gps_sim.last_ms);
    s_gps_sim.last_ms = now;
    double dist = (double)dt * AMAP_NAVI_GPS_SIM_SPEED / 1000.0;
    if (dist > AMAP_NAVI_GPS_SIM_MAX_DIST) {
        dist = AMAP_NAVI_GPS_SIM_MAX_DIST;
    }
    amap_gps_sim_advance(dist);

    double lon, lat;
    amap_gps_sim_position(&lon, &lat);

    /* 朝向：前瞻一段距离算原始值，再过低通。走完最后一段时前瞻返回 false，
     * heading 保持上一帧的值，正好符合"最后一个点沿用上一段朝向"。 */
    double heading = s_gps_sim.heading;
    double raw;
    if (amap_gps_sim_lookahead(lon, lat, &raw)) {
        heading = s_gps_sim.has_heading ? amap_smooth_heading(s_gps_sim.heading, raw) : raw;
        s_gps_sim.heading     = heading;
        s_gps_sim.has_heading = true;
    }

    int32_t ret = awk_navi_update_location(lon, lat, heading);
    printf("[GPS模拟] 段 %d/%d dt=%dms lon=%.6f lat=%.6f heading=%.0f ret=%d\n",
           (int)(s_gps_sim.seg + 1), (int)s_gps_sim.count, (int)dt,
           lon, lat, heading, ret);

#if AMAP_NAVI_CENTER_MANUAL_EN
    /* 兜底手动居中，见文件头 AMAP_NAVI_CENTER_MANUAL_EN 的说明。
     * 只挪中心点、不动缩放；配合锚点 (0.5,0.5) 车标就落在屏幕正中。 */
    awk_map_coord2d_t car_pos;
    car_pos.lon = lon;
    car_pos.lat = lat;
    int32_t cret = awk_map_set_center(mapId, car_pos);
    printf("[GPS模拟] 手动居中 ret=%d\n", cret);
#endif

    /* 喂完位置得自己渲染一帧，否则要等用户摸屏幕才会动 */
    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();
}

/* 把选中路线的所有 step 的坐标点拉平拷进来（不启动计时器）。 */
static void amap_gps_sim_prepare(awk_navi_route_plan_data_t *rd, int32_t path_index)
{
    amap_gps_sim_stop();

    if (rd == NULL || rd->paths == NULL ||
        path_index < 0 || (size_t)path_index >= rd->path_count) {
        printf("[GPS模拟] 路线数据无效，不启动\n");
        return;
    }

    awk_navi_path_info_t *path = &rd->paths[path_index];
    uint32_t total = 0;
    for (size_t s = 0; s < path->step_count; s++) {
        total += (uint32_t)path->steps[s].point_count;
    }
    if (total < 2) {
        printf("[GPS模拟] 路线点太少(%d)，不启动\n", (int)total);
        return;
    }

    s_gps_sim.pts = (awk_map_coord2d_t *)AMAP_MALLOC(sizeof(awk_map_coord2d_t) * total);
    if (s_gps_sim.pts == NULL) {
        printf("[GPS模拟] 点缓冲分配失败(%d 点)\n", (int)total);
        return;
    }

    /* 拉平 + 去重：step 是按"转向动作"切的，边界正好在拐角上，且后一个 step
     * 的首点往往和前一个 step 的尾点重合。重复点会形成零长度段，
     * atan2(0,0) = 0°（正北），车标每过一个路口就会突然抽一下。
     * 距离小于 MIN_DIST 的相邻点直接丢掉。 */
    uint32_t n = 0;
    for (size_t s = 0; s < path->step_count; s++) {
        awk_navi_step_info_t *st = &path->steps[s];
        for (size_t k = 0; k < st->point_count; k++) {
            const awk_map_coord2d_t *p = &st->points[k];
            if (n > 0) {
                const awk_map_coord2d_t *last = &s_gps_sim.pts[n - 1];
                if (amap_dist_m(last->lon, last->lat, p->lon, p->lat) < AMAP_NAVI_GPS_SIM_MIN_DIST) {
                    continue;
                }
            }
            s_gps_sim.pts[n++] = *p;
        }
    }
    if (n < 2) {
        printf("[GPS模拟] 去重后点太少(%d)，不启动\n", (int)n);
        amap_gps_sim_stop();
        return;
    }

    s_gps_sim.count       = n;
    s_gps_sim.seg         = 0;
    s_gps_sim.seg_done    = 0.0;
    s_gps_sim.seg_len     = amap_seg_len(0);    // 必须在 count 赋值之后
    s_gps_sim.heading     = 0.0;
    s_gps_sim.has_heading = false;
    printf("[GPS模拟] 已备好 %d 个路线点（原始 %d，去重 %d）\n",
           (int)n, (int)total, (int)(total - n));
}

/* 启动模拟。返回 true 表示接管了定位（调用方就不要再喂起点了）。 */
static bool amap_gps_sim_run(void)
{
    if (s_gps_sim.pts == NULL || s_gps_sim.count < 2) {
        return false;
    }
    /* 第一个点立刻喂一次，免得干等一个周期才动 */
    amap_gps_sim_timer_cb(NULL);
    if (s_gps_sim.pts == NULL) {
        return true;    /* 上面那一发已经走完并把自己停掉了 */
    }
    s_gps_sim.timer = lv_timer_create(amap_gps_sim_timer_cb, AMAP_NAVI_GPS_SIM_INTERVAL, NULL);
    printf("[GPS模拟] 启动：%d 个点，刷新间隔 %d ms，车速 %.1f m/s（≈%.0f km/h）\n",
           (int)s_gps_sim.count, AMAP_NAVI_GPS_SIM_INTERVAL,
           (double)AMAP_NAVI_GPS_SIM_SPEED, (double)AMAP_NAVI_GPS_SIM_SPEED * 3.6);
    return true;
}
#else
static void amap_gps_sim_prepare(awk_navi_route_plan_data_t *rd, int32_t path_index)
{
    (void)rd;
    (void)path_index;
}
static bool amap_gps_sim_run(void)
{
    return false;
}
#endif

static void on_route_plan_success(awk_navi_route_plan_callback_t *callback, awk_navi_route_plan_result_t result)
{
    (void)callback;

    printf("路径规划成功\n");

    awk_navi_route_plan_data_t *rd = result.route_data;
    if (rd == NULL) {
        printf("规划结果 route_data 为空\n");
        return;
    }

    printf("起点: %s\n", rd->origin ? rd->origin : "(null)");
    printf("终点: %s\n", rd->destination ? rd->destination : "(null)");
    printf("路线数量: %d\n", (int)rd->path_count);
    printf("选中路线索引: %d\n", rd->selected_path_index);

    // 遍历所有路线
    for (int i = 0; i < (int)rd->path_count; i++) {
        awk_navi_path_info_t *path = &rd->paths[i];
        printf("路线[%d]: 距离=%dm, 时间=%ds, 步骤数=%d\n",
               i, path->distance, path->duration, (int)path->step_count);
    }

    /* 默认选择第一条路线。
     * 这里只选路，不在这里 start_navigation：本 demo 的网络适配是同步实现，
     * 规划接口返回时这个回调已经跑完了，所以在 nav_cb 里等接口返回之后再起导航，
     * 顺序更清楚（start_navigation 的 -2 就是"还没有路线数据"）。 */
    int32_t sret = awk_navi_select_path(0);
    printf("选择路线: ret=%d, 导航内路线数=%d\n", sret, awk_navi_get_path_count());

    /* 趁 rd 还活着，把选中路线的点拷一份给 GPS 模拟用（回调返回后不一定还在）。
     * 这里只是备好数据，真正开跑要等 nav_cb 里导航起来之后。 */
    amap_gps_sim_prepare(rd, 0);
}
// 路径规划失败回调
static void on_route_plan_failed(awk_navi_route_plan_callback_t *callback, int32_t code, const char *message)
{
    printf("路径规划失败: code=%d, message=%s\n", code, message);
}

/* ==================== 右上角导航信息卡 ====================
 * 显示导航中最常用的几项：全路线剩余距离/时间、当前道路、下一步动作、车速。
 *
 * 数据源是 SDK 的 info 回调（awk_navi_guide_info_t）。回调里只把数据拷进
 * 静态缓存并置 dirty，真正的 lv_label_set_text 由 500ms 的 lv_timer 在 LVGL
 * 线程里做 —— 不管 SDK 从哪个线程派发回调，都不在回调里直接碰 UI 对象。
 *
 * 没走 view_config.show_ui_elements：SDK 自带的转向卡片/速度表要图标素材，
 * 本 demo 没有，纯文字卡片更稳，位置也完全由这里控制。 */
#if AMAP_NAVI_INFO_PANEL_EN
typedef struct {
    bool    dirty;                  // 有新数据待刷新
    char    road[64];               // 当前道路名称
    char    tip[96];                // 下一步动作（"左转"/完整 instruction）
    int32_t seg_remain_distance;    // 当前路段剩余距离（米）
    int32_t route_remain_distance;  // 全路线剩余距离（米）
    int32_t route_remain_time;      // 全路线剩余时间（秒）
} amap_navi_info_cache_t;

static amap_navi_info_cache_t s_navi_info_cache;
static lv_obj_t  *s_navi_info_panel;
static lv_obj_t  *s_navi_info_lbl_remain;
static lv_obj_t  *s_navi_info_lbl_road;
static lv_obj_t  *s_navi_info_lbl_turn;
static lv_obj_t  *s_navi_info_lbl_speed;
static lv_timer_t *s_navi_info_timer;

/* 定长拷贝，src 可以为 NULL。 */
static void amap_navi_str_copy(char *dst, size_t cap, const char *src)
{
    size_t i = 0;
    if (cap == 0) {
        return;
    }
    if (src != NULL) {
        while (i + 1 < cap && src[i] != '\0') {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

static void amap_navi_fmt_distance(int32_t meters, char *buf, size_t cap)
{
    if (meters < 0) {
        meters = 0;
    }
    if (meters < 1000) {
        snprintf(buf, cap, "%d米", (int)meters);
    } else {
        snprintf(buf, cap, "%d.%d公里", (int)(meters / 1000), (int)((meters % 1000) / 100));
    }
}

static void amap_navi_fmt_duration(int32_t seconds, char *buf, size_t cap)
{
    if (seconds < 0) {
        seconds = 0;
    }
    if (seconds < 60) {
        snprintf(buf, cap, "%d秒", (int)seconds);
    } else if (seconds < 3600) {
        snprintf(buf, cap, "%d分钟", (int)(seconds / 60));
    } else {
        snprintf(buf, cap, "%d小时%d分", (int)(seconds / 3600), (int)((seconds % 3600) / 60));
    }
}

/* 复用地图文字那套 freetype 字体缓存：同一个字号只创建一次。
 * ttf 加载失败时会退回 montserrat（中文会显示成方框），地图文字也是这样。 */
static const lv_font_t *amap_navi_info_font(uint32_t size)
{
    awk_paint_style_t style;
    memset(&style, 0, sizeof(style));
    style.text_style.font_size = size;
    return amap_get_text_font(&style);
}

static lv_obj_t *amap_navi_info_label_create(lv_obj_t *parent, const lv_font_t *font,
        uint32_t color, const char *text)
{
    lv_obj_t *lbl = lv_label_create(parent);
    lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(color), 0);
    lv_obj_set_width(lbl, LV_PCT(100));
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text(lbl, text);
    return lbl;
}

/* 把缓存刷新到 label。只在 LVGL 线程里调用。 */
static void amap_navi_info_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    if (!s_navi_info_cache.dirty || s_navi_info_panel == NULL) {
        return;
    }
    s_navi_info_cache.dirty = false;

    char buf[160];
    char dist[32];
    char dur[32];

    /* 第一行：全路线剩余距离 / 时间 */
    amap_navi_fmt_distance(s_navi_info_cache.route_remain_distance, dist, sizeof(dist));
#if AMAP_NAVI_INFO_TIME_FROM_SIM && AMAP_NAVI_GPS_SIM_EN
    /* 高德的 route_remain_time 是按它自己的路况/限速模型估的（红绿灯、拥堵都算），
     * 和模拟导航固定的车速对不上，看起来就是"剩余时间跟车速矛盾"。
     * 打开 AMAP_NAVI_INFO_TIME_FROM_SIM 后用 剩余距离/模拟车速 自己算，两者自洽。 */
    int32_t sim_remain_time = 0;
    if (AMAP_NAVI_GPS_SIM_SPEED > 0.1 && s_navi_info_cache.route_remain_distance > 0) {
        sim_remain_time = (int32_t)((double)s_navi_info_cache.route_remain_distance
                                    / AMAP_NAVI_GPS_SIM_SPEED + 0.5);
    }
    amap_navi_fmt_duration(sim_remain_time, dur, sizeof(dur));
#else
    amap_navi_fmt_duration(s_navi_info_cache.route_remain_time, dur, sizeof(dur));
#endif
    snprintf(buf, sizeof(buf), "剩余 %s · %s", dist, dur);
    lv_label_set_text(s_navi_info_lbl_remain, buf);

    /* 第二行：当前道路 */
    if (s_navi_info_cache.road[0] != '\0') {
        snprintf(buf, sizeof(buf), "当前：%s", s_navi_info_cache.road);
    } else {
        snprintf(buf, sizeof(buf), "当前：--");
    }
    lv_label_set_text(s_navi_info_lbl_road, buf);

    /* 第三行：下一步动作 + 距该动作的距离 */
    const char *tip = (s_navi_info_cache.tip[0] != '\0') ? s_navi_info_cache.tip : "继续行驶";
    if (s_navi_info_cache.seg_remain_distance > 0) {
        amap_navi_fmt_distance(s_navi_info_cache.seg_remain_distance, dist, sizeof(dist));
        snprintf(buf, sizeof(buf), "前方 %s：%s", dist, tip);
    } else {
        snprintf(buf, sizeof(buf), "%s", tip);
    }
    lv_label_set_text(s_navi_info_lbl_turn, buf);

    /* 第四行：车速。guide_info 里没有速度字段，模拟导航的车速就是固定值；
     * 用 amap_navi_update_location 喂进去的真实速度这里拿不到。 */
#if AMAP_NAVI_GPS_SIM_EN
    snprintf(buf, sizeof(buf), "车速 %d km/h", (int)(AMAP_NAVI_GPS_SIM_SPEED * 3.6 + 0.5));
#else
    snprintf(buf, sizeof(buf), "车速 -- km/h");
#endif
    lv_label_set_text(s_navi_info_lbl_speed, buf);

    /* 第一条数据到了才显示，避免开机就挂一张空卡片 */
    lv_obj_remove_flag(s_navi_info_panel, LV_OBJ_FLAG_HIDDEN);
}

/* 建卡片（可重复调用）。放在 nav_cb 里、导航初始化之后调：
 * 这时 ttf 字体文件肯定已经可读，不会退回成没有中文字形的内置字体。 */
static void amap_navi_info_panel_create(void)
{
    if (s_navi_info_panel != NULL) {
        return;
    }

    lv_obj_t *panel = lv_obj_create(lv_layer_top());
    s_navi_info_panel = panel;

    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_CLICKABLE);   // 别挡住地图的拖动/点击
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x1e1e1e), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_70, 0);
    lv_obj_set_style_border_width(panel, 0, 0);
    lv_obj_set_style_shadow_width(panel, 0, 0);
    lv_obj_set_style_radius(panel, 8, 0);
    lv_obj_set_style_pad_all(panel, 12, 0);
    lv_obj_set_style_pad_row(panel, 4, 0);
    lv_obj_set_width(panel, AMAP_NAVI_INFO_PANEL_W);
    lv_obj_set_height(panel, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_align(panel, LV_ALIGN_TOP_RIGHT, AMAP_NAVI_INFO_PANEL_X, AMAP_NAVI_INFO_PANEL_Y);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);

    s_navi_info_lbl_remain = amap_navi_info_label_create(panel, amap_navi_info_font(22),
                             0xffffff, "剩余 --");
    s_navi_info_lbl_road   = amap_navi_info_label_create(panel, amap_navi_info_font(16),
                             0xc8c8c8, "当前：--");
    s_navi_info_lbl_turn   = amap_navi_info_label_create(panel, amap_navi_info_font(16),
                             0xffffff, "前方 --");
    s_navi_info_lbl_speed  = amap_navi_info_label_create(panel, amap_navi_info_font(16),
                             0x9fd3ff, "车速 -- km/h");

    s_navi_info_timer = lv_timer_create(amap_navi_info_timer_cb, AMAP_NAVI_INFO_REFRESH_MS, NULL);
}

/* SDK 导航信息回调。只拷数据，不碰 LVGL 对象（见上面的说明）。 */
static void amap_navi_on_guide_info(awk_navi_info_callback_t *callback,
                                    awk_navi_guide_info_t guide_info,
                                    awk_navi_data_info_t data_info)
{
    (void)callback;
    (void)data_info;

    const char *tip = guide_info.turn_tip_text;
    if (tip == NULL || tip[0] == '\0') {
        tip = guide_info.instruction;     // 没有短提示就用完整指令
    }

    amap_navi_str_copy(s_navi_info_cache.road, sizeof(s_navi_info_cache.road),
                       guide_info.current_road_name);
    amap_navi_str_copy(s_navi_info_cache.tip, sizeof(s_navi_info_cache.tip), tip);
    s_navi_info_cache.seg_remain_distance   = guide_info.segment_remain_distance;
    s_navi_info_cache.route_remain_distance = guide_info.route_remain_distance;
    s_navi_info_cache.route_remain_time     = guide_info.route_remain_time;
    s_navi_info_cache.dirty = true;

    /* 到达终点：SDK 的 guide_info 没有到达标志，用"全路线剩余距离归零"兜底。
     * 先见过一次 >0 的剩余距离再认 0，避免数据还没就绪时首帧的 0 值误判。
     * 本回调由 SDK 内部触发，不在这里直接切显示模式/重绘，丢到 LVGL 线程去做。 */
    if (guide_info.route_remain_distance > 0) {
        s_navi_remain_seen = true;
    } else if (s_navi_remain_seen && !s_navi_arrived) {
        lv_async_call(amap_navi_arrived_async, NULL);
    }

    INFO_PRINTF("[导航信息] road=%s tip=%s seg=%dm route=%dm/%ds\n",
                s_navi_info_cache.road, s_navi_info_cache.tip,
                (int)s_navi_info_cache.seg_remain_distance,
                (int)s_navi_info_cache.route_remain_distance,
                (int)s_navi_info_cache.route_remain_time);
}
#endif /* AMAP_NAVI_INFO_PANEL_EN */

void nav_cb()
{
    printf("hello world\n");

    // 导航配置
    static awk_navi_config_t navi_config;
    memset(&navi_config, 0, sizeof(awk_navi_config_t));

    // 设置车标overlay
    awk_map_init_point_overlay(&navi_config.car_overlay);
    navi_config.car_overlay.position.lon = 113.47;//116.473362;
    navi_config.car_overlay.position.lat = 22.20;//39.995273;
    navi_config.car_overlay.normal_marker.icon_texture.scale = 1.0f;
    navi_config.car_overlay.normal_marker.icon_texture.anchor_x = 0.5f;
    navi_config.car_overlay.normal_marker.icon_texture.anchor_y = 0.5f;

    // 设置内存适配器
    navi_config.memory_adapter.mem_malloc = awk_mem_malloc_adapter;
    navi_config.memory_adapter.mem_free = awk_mem_free_adapter;
    navi_config.memory_adapter.mem_calloc = awk_mem_calloc_adapter;
    navi_config.memory_adapter.mem_realloc = awk_mem_realloc_adapter;

    // 初始化导航
    int32_t ret = awk_init_navi(&navi_config);
    if (ret != 0) {
        printf("导航初始化失败: %d\n", ret);
        return;
    }

#if AMAP_NAVI_INFO_PANEL_EN
    /* 右上角导航信息卡：先建 UI，再注册 SDK 的导航信息回调。
     * 回调要在 start_navigation 之前注册，否则首段引导信息会漏掉。 */
    amap_navi_info_panel_create();
    {
        static awk_navi_info_callback_t info_cb;
        if (info_cb.update_guide_info == NULL) {
            memset(&info_cb, 0, sizeof(info_cb));
            info_cb.update_guide_info = amap_navi_on_guide_info;
            int32_t iret = awk_navi_add_info_callback(&info_cb);
            printf("导航信息回调注册: ret=%d\n", iret);
            if (iret != 0) {
                memset(&info_cb, 0, sizeof(info_cb));   // 失败就清空，下次点 N 再试
            }
        }
    }
#endif

    /* ---- 绑定导航 View：这一步不做，路线永远画不出来 ----
     * awk_init_navi() 只初始化导航逻辑；必须再调 awk_init_navi_view() 把导航绑到地图实例上，
     * 导航内部的组件回调才会注册。路线是这些组件回调画上去的：
     *
     *   awk_navi_start_navigation()
     *     └ awk_navi_data_generator_start_navigation()
     *         ├ 派发 UPDATE_ROUTE_GROUP → awk_comp_update_route_group
     *         │                          → awk_navi_map_update_route_group
     *         └ 派发 START_NAVI         → awk_comp_did_start_navi
     *                                    → awk_navi_map_did_start_navi
     *         （两条最后都走到 awk_navi_map_draw_line_and_poi，真正画线）
     *
     * 不绑定 View 的话，日志只会停在 "Successfully processed generator data"，
     * 后面什么都不发生，awk_navi_is_navigating() 也一直是 0（"是否正在导航: 否"）。 */
    static awk_navi_view_config_t view_config;
    memset(&view_config, 0, sizeof(view_config));

    /* 四个点覆盖物（start / end / way_point / car）标着"必须设置"，
     * SDK 还会校验它们的 normal_marker.icon_texture.texture_id >= 1，
     * 否则 awk_init_navi_view 直接返回 -101/-102/-103/-104。
     * 图标是代码里现画的（见 amap_make_icon_texture），SDK 侧走的是
     * awk_render_bitmap_adapter（和 POI 图标同一条路），不用另写 adapter。 */
    int32_t ph_tex    = amap_navi_placeholder_texture();
    int32_t car_tex   = amap_navi_car_texture();
    int32_t start_tex = amap_navi_start_texture();
    int32_t end_tex   = amap_navi_end_texture();

    awk_map_init_point_overlay(&view_config.start_point_overlay);
    awk_map_init_point_overlay(&view_config.end_point_overlay);
    awk_map_init_point_overlay(&view_config.car_overlay);
    view_config.start_point_overlay.icon_visible = (start_tex > 0);
    view_config.end_point_overlay.icon_visible   = (end_tex   > 0);
    view_config.car_overlay.icon_visible         = (car_tex   > 0);

    view_config.start_point_overlay.normal_marker.icon_texture.texture_id = start_tex;
    view_config.start_point_overlay.focus_marker.icon_texture.texture_id  = start_tex;
    view_config.end_point_overlay.normal_marker.icon_texture.texture_id   = end_tex;
    view_config.end_point_overlay.focus_marker.icon_texture.texture_id    = end_tex;
    view_config.car_overlay.normal_marker.icon_texture.texture_id         = car_tex;
    view_config.car_overlay.focus_marker.icon_texture.texture_id          = car_tex;
    view_config.way_point_icon.icon_texture.texture_id                    = ph_tex;   // 途经点本 demo 没有，占位

    /* 锚点/缩放必须显式设：awk_map_init_point_overlay 把 marker 区整个 memset 成 0
     * （反汇编确认），也就是 anchor_x/anchor_y/scale 默认全是 0.0f ——
     * scale=0 会让 SDK 算出来的图标宽高是 0，屏幕上什么都看不到。
     * 三个图标都画在正中间，所以锚点一律 0.5/0.5；车标尤其重要，
     * 旋转是绕锚点转的，锚点不在中心车会甩出去。 */
    view_config.start_point_overlay.normal_marker.icon_texture.scale    = 1.0f;
    view_config.start_point_overlay.normal_marker.icon_texture.anchor_x = 0.5f;
    view_config.start_point_overlay.normal_marker.icon_texture.anchor_y = 0.5f;
    view_config.end_point_overlay.normal_marker.icon_texture.scale      = 1.0f;
    view_config.end_point_overlay.normal_marker.icon_texture.anchor_x   = 0.5f;
    view_config.end_point_overlay.normal_marker.icon_texture.anchor_y   = 0.5f;
    view_config.car_overlay.normal_marker.icon_texture.scale            = 1.0f;
    view_config.car_overlay.normal_marker.icon_texture.anchor_x         = 0.5f;
    view_config.car_overlay.normal_marker.icon_texture.anchor_y         = 0.5f;

    /* 路线：normal_marker = 未走过，focus_marker = 已走过。只要线宽 + 颜色，不需要图片。 */
    /* 线宽/描边由文件头的 AMAP_ROUTE_* 宏控制（单位就是像素） */
    awk_map_init_line_overlay(&view_config.main_line_overlay);
    view_config.main_line_overlay.normal_marker.line_width   = AMAP_ROUTE_LINE_W;
    view_config.main_line_overlay.normal_marker.line_color   = 0xff1a73e8;  // 蓝：未走过
    view_config.main_line_overlay.normal_marker.border_width = AMAP_ROUTE_LINE_BORDER_W;
    view_config.main_line_overlay.normal_marker.border_color = AMAP_ROUTE_LINE_BORDER_C;
    view_config.main_line_overlay.focus_marker.line_width    = AMAP_ROUTE_LINE_W;
    view_config.main_line_overlay.focus_marker.line_color    = 0xff9aa0a6;  // 灰：已走过
    view_config.main_line_overlay.focus_marker.border_width  = AMAP_ROUTE_LINE_BORDER_W;
    view_config.main_line_overlay.focus_marker.border_color  = AMAP_ROUTE_LINE_BORDER_C;

    awk_map_init_line_overlay(&view_config.back_line_overlay);
    view_config.back_line_overlay.normal_marker.line_width = AMAP_ROUTE_BACK_LINE_W;
    view_config.back_line_overlay.normal_marker.line_color = 0xff9aa0a6;  // 备选路线：灰

    /* 文字测量回调（必须设置） */
    view_config.measure_text = amap_navi_measure_text;

    /* 不显示 SDK 自带的 UI 元素（转向卡片/速度表/剩余距离等），本 demo 没有对应图标素材 */
    view_config.show_ui_elements = false;
    /* 让 SDK 内部按定位朝向旋转车标。
     * 这是结构体的第 0 个字段，awk_navi_map_set_car_direction 里读它：
     * 为 0 就整个跳过角度计算，车标永远朝北 —— 定位里喂的 heading 全白费。
     * 注意不能用 awk_navi_should_autorotate_car() 代替：那个函数要求 View 已初始化
     * （内部查 s_navi_view_inited），在 awk_init_navi_view 之前调只会返回 -1。
     * 直接写字段最省事，也跟下面几行的风格一致。 */
    view_config.should_autorotate_car = true;
    /* 走过的路线置灰。默认是 false，不开的话整条线永远是 normal_marker 那个颜色，
     * 定位喂得再多也不会出现"已走过"的灰色段（切分靠 focus_marker）。 */
    view_config.show_grey_after_pass = true;
    view_config.navi_type        = AWK_NAVI_TYPE_RIDE;                // 与下面的 travel_mode=BIKE 对应
    view_config.tracking_mode    = AWK_NAVI_TRACKING_MODE_MAP_NORTH;  // 正北朝上

    /* 显示模式：锁车态 = 地图中心压在车标上、车标钉在视图中心。
     * 默认是 AWK_NAVI_SHOW_MODE_NONE(0)，那种模式下地图不跟着车走，得自己拖。 */
#if AMAP_NAVI_LOCK_CAR_CENTER
    view_config.show_mode = AWK_NAVI_SHOW_MODE_CAR_POSITION_LOCKED;
#else
    view_config.show_mode = AWK_NAVI_SHOW_MODE_NONE;
#endif

    /* ---- 锁车态/全览态的缩放和地图矩形，必须设 ----
     * awk_navi_map_did_start_navi() 画完路线后会立刻调
     * awk_navi_map_handle_show_car_position_locked()，它无条件做两件事：
     *   1) awk_map_set_level(mapId, (float)view_config.locked_zoom_level)
     *   2) awk_map_set_map_view_rect(mapId, view_config.locked_map_rect_area)
     * 留 0 的话：zoom 变 0（整个世界），1.5km 的路线缩成几个像素；
     * 地图视口被设成 0x0，什么都画不出来，触摸坐标也全错（拖动时瓦片乱飞）。 */
    view_config.locked_zoom_level   = AMAP_LOCKED_ZOOM_LEVEL;   // 锁车态缩放级别，导航常用 16~18
    /* 想试 >16 级（复用 16 级离线数据放大）就把 AMAP_LOCKED_ZOOM_LEVEL 设成 17/18：
     *   - tile_style 必须是 AWK_MAP_TILE_STYLE_VECTOR_OP，SDK 才会走"切格子 + view_box"
     *     的放大路径（见 amap_map_record_tile 里按 view_box 反算缩放比的说明）；
     *   - context.limit_min_zoom / limit_max_zoom 默认 0，不夹取；不要把它们设成 16，
     *     否则 awk_map_set_level 会把 17/18 夹回 16；
     *   - offline_map_dir 里必须有 16 级 .svt（本包最高就是 16 级，SDK 启动时自己扫）；
     *   - 渲染端对 view_box/area 的放大处理已在 adapter2 里实现，无需再改。 */
    view_config.locked_overlay_type = 1;    // 1 = 锁车态顶部展示地图
    view_config.locked_map_rect_area.x      = 0;
    view_config.locked_map_rect_area.y      = 0;
    view_config.locked_map_rect_area.width  = map_hor;
    view_config.locked_map_rect_area.height = map_ver;
    view_config.overview_map_rect_area.x      = 0;
    view_config.overview_map_rect_area.y      = 0;
    view_config.overview_map_rect_area.width  = map_hor;
    view_config.overview_map_rect_area.height = map_ver;

    int32_t vret = awk_init_navi_view(mapId, &view_config);
    printf("导航View初始化: ret=%d, mapId=%d\n", vret, (int)mapId);
    if (vret != 0) {
        printf("导航View绑定失败，路线不会绘制\n");
        return;
    }

    /* 上面把 tracking_mode 设成了正北朝上，车头朝上按钮的状态跟着复位；
     * 到达终点标记也一起清掉，本次导航重新从"未到达"开始判断 */
    s_heading_up = false;
    s_navi_arrived = false;
#if AMAP_NAVI_INFO_PANEL_EN
    s_navi_remain_seen = false;
#endif
    if (btn_head != NULL) {
        lv_obj_set_style_bg_color(btn_head, lv_color_hex(0x333333), 0);
    }

    static awk_navi_route_plan_callback_t route_callback;
    memset(&route_callback, 0, sizeof(awk_navi_route_plan_callback_t));
    route_callback.on_route_plan_success = on_route_plan_success;
    route_callback.on_route_plan_failed = on_route_plan_failed;

    // 设置路径规划回调
    awk_navi_set_route_plan_callback(&route_callback);

    // 起点和终点坐标（GCJ02坐标系）
    // 起点优先用 GPS 定位按钮拿到的位置（仿 demos/map：定位结果作为默认导航起点）；
    // 还没定位过就退回下面写死的 demo 坐标。
    double origin_lng = s_gps_located ? s_gps_located_lon : 113.47;//116.473362;
    double origin_lat = s_gps_located ? s_gps_located_lat : 22.20;//39.995273;
    double dest_lng = 113.48;////116.483362;
    double dest_lat = 22.21;//40.005273;
    if (s_gps_located) {
        printf("导航起点使用 GPS 定位: %.6f,%.6f\n", origin_lat, origin_lng);
    }

    // 出行方式：步行、骑行、电动车
    awk_navi_travel_mode travel_mode = AWK_NAVI_TRAVEL_MODE_BIKE;

    // 备选路线数量（0-3），0表示只规划一条路线
    uint32_t alternative_route = 1;

    /* 开始路径规划。
     * 注意：这个接口内部是发 HTTPS 请求到 restapi.amap.com/v5/direction 的，**必须联网**。
     * 本 demo 的网络适配是同步实现（send 里一口气跑完 HTTP 并回调），
     * 所以规划成功回调会在本函数返回之前就执行完，路线此时已经在导航内部了。 */
    uint64_t request_id = awk_navi_plan_route_by_lnglat(origin_lng, origin_lat, dest_lng, dest_lat, travel_mode, alternative_route);
    printf("路径规划请求: request_id=%llu\n", (unsigned long long)request_id);
    if (request_id == 0) {
        printf("路径规划请求失败\n");
        return;
    }

    // 开始导航（必须在路线数据回来之后调，顺序反了 start_navigation 会返回 -2）
    int32_t ret1 = awk_navi_start_navigation();
    printf("开始导航: ret=%d\n", ret1);
    if (ret1 != 0) {
        return;
    }

    /* 导航起来了才允许 draw_polyline 真的画线（见 s_navi_draw_route 处的说明）。
     * 放在这里而不是按钮回调开头：规划失败/start_navigation 失败时不该画。 */
    s_navi_draw_route = true;

    /* 导航期间当前位置交给 SDK 的车标，GPS 定位蓝点隐藏 */
    amap_gps_marker_hide();

#if AMAP_NAVI_LOCK_CAR_CENTER
    /* 导航起来就先进锁车态（宏控制的只是**初始**状态）。
     * 之后随时可以点屏幕上的 "C" 按钮开关，走的是同一个 amap_navi_apply_car_lock()，
     * 所以按钮底色和实际状态始终一致。 */
    printf("初始锁车态: ret=%d\n", amap_navi_apply_car_lock(true));
#endif

    /* 喂一个定位点。
     * 锁车态居中要先看车标经纬度是否有效，无效就整段跳过 awk_map_set_center，
     * 地图会一直停在上一次的视野上。
     * AMAP_NAVI_GPS_SIM_EN=1 时由模拟器按路线点序列持续喂（run 返回 true 就接管了）；
     * 关掉模拟、或没备好路线点时，退回"拿路线起点当当前位置，只喂一次"。 */
    if (!amap_gps_sim_run()) {
        int32_t lret = awk_navi_update_location(origin_lng, origin_lat, 0.0);
        printf("更新定位: ret=%d\n", lret);
    }

    // 检查是否正在导航
    bool is_navigating = awk_navi_is_navigating();
    printf("是否正在导航: %s\n", is_navigating ? "是" : "否");

    /* 立刻渲染一帧。
     * 本 demo 只在 touch_cb 和那个 500ms 一次性 timer 里调 awk_map_do_render()，
     * 而 timer 在开机 0.5s 就用掉了，导航是几十秒后才起来的 —— 不在这里补一帧的话，
     * 路线要等用户下一次触摸屏幕才可能被画出来。
     * 渲染两帧：第一帧把新加的 overlay 收进渲染数据（culling 走 change flag），
     * 第二帧才真正画到适配器上。 */
    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();
    amap_perf_frame_start();
    awk_map_do_render();
    amap_perf_frame_end();
    printf("导航首帧渲染完成\n");
}
void AMAP_USE_TILE_DEMO(void)
{
    psram_heap_stats();
    INFO_PRINTF("LCD Width: %d, Height: %d\n", LCD_W, LCD_H);
    /* 导航按钮 */
    btn_nav = map_btn_create(lv_layer_top(), "N", 1024 - 60, 600 - 60);
    lv_obj_add_event_cb(btn_nav, nav_cb, LV_EVENT_SHORT_CLICKED, NULL);
    /* 锁车态开关（车标居中），摆在导航按钮正上方，样式复用 map_btn_create。
     * 底色蓝 = 锁着，灰 = 没锁；状态由 amap_navi_apply_car_lock() 统一维护。 */
    btn_lock = map_btn_create(lv_layer_top(), "C", 1024 - 60, 600 - 60 - 60);
    lv_obj_add_event_cb(btn_lock, lock_btn_cb, LV_EVENT_SHORT_CLICKED, NULL);
    /* 车头朝上开关（正北朝上 <-> 车头朝上），再往上摆一个。
     * 底色蓝 = 车头朝上，灰 = 正北朝上；状态由 head_btn_cb 统一维护。 */
    btn_head = map_btn_create(lv_layer_top(), "H", 1024 - 60, 600 - 60 - 120);
    lv_obj_add_event_cb(btn_head, head_btn_cb, LV_EVENT_SHORT_CLICKED, NULL);
    /* 放大/缩小，继续往右上一列排：+ 在上、- 在下。标签用 ASCII 的 + 和 -，不依赖中文字库。 */
    btn_zoom_in = map_btn_create(lv_layer_top(), "+", 1024 - 60, 600 - 60 - 240);
    lv_obj_add_event_cb(btn_zoom_in, zoom_in_btn_cb, LV_EVENT_SHORT_CLICKED, NULL);
    btn_zoom_out = map_btn_create(lv_layer_top(), "-", 1024 - 60, 600 - 60 - 180);
    lv_obj_add_event_cb(btn_zoom_out, zoom_out_btn_cb, LV_EVENT_SHORT_CLICKED, NULL);
    /* POI 显示/隐藏，摆在按钮列最上面（+ 的上方）：蓝 = 显示，灰 = 隐藏。
     * 隐藏时 SDK 不再发 POI 的 draw_bitmap/draw_text，帧率提升明显。 */
    btn_poi = map_btn_create(lv_layer_top(), "P", 1024 - 60, 600 - 60 - 300);
    lv_obj_set_style_bg_color(btn_poi, lv_color_hex(0x1A73E8), 0);   // 默认显示 POI
    lv_obj_add_event_cb(btn_poi, poi_btn_cb, LV_EVENT_SHORT_CLICKED, NULL);
    /* GPS 定位（回到我的位置），摆在按钮列最上面。
     * 图标用 LV_SYMBOL_GPS，和 demos/map 的定位按钮是同一个图案。 */
    btn_gps = map_btn_create(lv_layer_top(), LV_SYMBOL_GPS, 1024 - 60, 600 - 60 - 360);
    lv_obj_add_event_cb(btn_gps, gps_locate_btn_cb, LV_EVENT_SHORT_CLICKED, NULL);
#if AMAP_FBS_FILE_TEST
    /* FlatBuffer 瓦片文件自测：读 storage/res_nor_mode/C/lvgl/svg.fb 并画出来 */
    amap_fbs_file_test();
    return;
#endif

#if AMAP_JLGPU_VECTOR_TEST
    /* JLGPU 矢量/SVG 渲染自测：默认关闭，需验证时置 AMAP_JLGPU_VECTOR_TEST 为 1 */
    amap_jlgpu_vector_test();
    return;
#endif
    // 本平台无 storage_device_ready()，改用 VFS 判断 SD 卡目录是否已挂载
    // （根目录 storage/sd1/C/SVG 存在即表示 SD 卡已就绪，与 SDK 读图路径一致）
    /*while (fdir_exist("storage/sd1/C/SVG")) {
        os_time_dly(3);
    }*/
    os_time_dly(30);
#if (AMAP_NET_EN && AMAP_WIFI_WAIT_EN)
    /* WiFi 由 SDK 的 wifi_app_task 按 sdk_config_dashboard.h 里配置的 STA 热点自动连接
     * （TCFG_EXT_WIFI_MODE=0x2 → STA_TEST_MODE），这里只等它 DHCP 拿到 IP。
     *
     * 注意：本板 TCFG_AIC8800D40_ENABLE=1，STA 走外挂 AIC8800D40 模组（wifi_adapter.c），
     * 它的 DHCP 完成事件经 wifi_adapter_event_proxy 转给应用回调，从不喂给 JL 内置状态机。
     * 所以 get_wifi_sta_connect_state() 在本板上恒为初始值 0，永远等不到 DHCP_SUCC；
     * 要查模组自己的 aicwf_net_if_dhcp_done()。 */
    INFO_PRINTF("[amap] 等待 WiFi 连接...\n");
    {
        int wait_ms = 0;
        while (!aicwf_net_if_dhcp_done(0)) {
            os_time_dly(10);   // 每 100ms 检查一次
            wait_ms += 100;
            if ((wait_ms % 1000) == 0) {
                INFO_PRINTF("[amap] 等待中：%dms, dhcp_done=%d\n",
                            wait_ms, aicwf_net_if_dhcp_done(0));
            }
            if (wait_ms >= AMAP_WIFI_WAIT_TIMEOUT_MS) {
                break;
            }
        }
        {
            net_if_t nif = aicwf_net_if_get(0);
            unsigned int ip = 0;
            if (nif) {
                (void)aicwf_net_if_get_ip(nif, (uint32_t *)&ip, NULL, NULL);
            }
            INFO_PRINTF("[amap] WiFi 等待结束：%dms, dhcp_done=%d, ip=%u.%u.%u.%u\n",
                        wait_ms, aicwf_net_if_dhcp_done(0),
                        (unsigned int)((u8 *)&ip)[0], (unsigned int)((u8 *)&ip)[1],
                        (unsigned int)((u8 *)&ip)[2], (unsigned int)((u8 *)&ip)[3]);
        }
    }
#endif
#if AMAP_NET_TEST_EN
    /* 连通性测试：跑一次百度 HTTP 后直接返回，不建图。
     * 验证通过、要正常进地图时把 AMAP_NET_TEST_EN 改回 0 即可。
     * 注：测的是 https，若打印 http fail 可先换成 http://www.baidu.com 排除 TLS/证书因素。 */
    INFO_PRINTF("[amap] 开始网络连通性测试 test_baidu_http()\n");
    test_baidu_http();
    return;
#endif
    lv_obj_remove_flag(lv_scr_act(), LV_OBJ_FLAG_SCROLLABLE);  // 屏幕不可滚动
    lv_obj_set_scrollbar_mode(lv_scr_act(), LV_SCROLLBAR_MODE_OFF);  // 关闭滚动条
    lv_obj_set_style_bg_opa(lv_scr_act(), LV_OPA_TRANSP, LV_PART_MAIN);
    memset(&context, 0, sizeof(awk_context_t)); //务必先memset
    context.tile_pixel_mode = AWK_PIXEL_MODE_RGB_565;
    context.device_id = "ac792amap";
    context.key = "6953e70e8ce4789125e3dcb6bafa3e09";
    context.root_dir = "storage/sd1/C/SVG";            //SDK内部文件夹根路径
    context.offline_map_dir = "storage/sd1/C/svgoff"; // 离线文件路径
    context.tile_mem_cache_max_size = AMAP_TILE_MEM_CACHE_KB;     //栅格图内存缓存限值，单位：KB
    context.tile_disk_cache_max_size = 200;  //栅格图磁盘缓存限值，单位：MB
    context.poi_tile_mem_cache_max_size = AMAP_POI_TILE_MEM_CACHE_KB;  // POI 瓦片内存缓存，单位：KB（避免拖动时反复解析 .pbf，可调大）
    context.poi_tile_disk_cache_max_size = 200;      // POI 瓦片磁盘缓存，单位：MB（落盘不占 RAM）
    context.tile_cache_decoded_bitmap = true;  // 缓存解码后的位图，减少重复解析/光栅化
    context.tile_clip_load = (AMAP_TILE_MEM_CACHE_KB == 0);             // 加载瓦片时就裁剪（tile_mem_cache_max_size=0 时才有效）
    context.tile_load_mode = AWK_MAP_TILE_LOAD_OFFLINE;    //离线模式
    context.tile_style = AWK_MAP_TILE_STYLE_VECTOR_OP;//AWK_MAP_TILE_STYLE_VECTOR;
    context.svg_tile_data_type = AWK_MAP_TILE_SVG_DATA_FBS;  //数据类型选择FBS，默认XML
    //内存相关适配
    context.memory_adapter.mem_malloc = awk_mem_malloc_adapter;
    context.memory_adapter.mem_free = awk_mem_free_adapter;
    context.memory_adapter.mem_calloc = awk_mem_calloc_adapter;
    context.memory_adapter.mem_realloc = awk_mem_realloc_adapter;

    //文件相关适配
    context.file_adapter.file_open = awk_file_open_adapter;
    context.file_adapter.file_close = awk_file_close_adapter;
    context.file_adapter.file_read = awk_file_read_adapter;
    context.file_adapter.file_write = awk_file_write_adapter;
    context.file_adapter.file_mkdir = awk_file_mkdir_adapter;
    context.file_adapter.file_exists = awk_file_exists_adapter;
    context.file_adapter.file_remove = awk_file_remove_adapter;
    context.file_adapter.file_opendir = awk_file_opendir_adapter;
    context.file_adapter.file_closedir = awk_file_closedir_adapter;
    context.file_adapter.file_readdir = awk_file_readdir_adapter;
    context.file_adapter.file_seek = awk_file_seek_adapter;
    context.file_adapter.file_flush = awk_file_flush_adapter;
    context.file_adapter.file_rmdir = awk_file_rmdir_adapter;
    context.file_adapter.file_dir_exists = awk_file_dir_exists_adapter;
    context.file_adapter.file_get_size = awk_file_get_size_adapter;
    context.file_adapter.file_get_last_access = awk_file_get_last_access_adapter;
    context.file_adapter.file_rename = awk_file_rename_adapter;
    context.file_adapter.file_unzip = awk_file_unzip_adapter;
    context.file_adapter.file_tell = awk_file_tell_adapter;

    //网络相关适配
    context.network_adapter.send = awk_aos_network_adapter_send_adapter;
    context.network_adapter.cancel = awk_aos_network_adapter_cancel_adapter;

    //渲染绘制相关适配
    context.render_adapter.begin_drawing = awk_render_begin_drawing_adapter;
    context.render_adapter.commit_drawing = awk_render_commit_drawing_adapter;
    context.render_adapter.draw_point = awk_render_point_adapter;
    context.render_adapter.draw_polyline = awk_render_polyline_adapter;
    context.render_adapter.draw_polygon = awk_render_polygon_adapter;
    context.render_adapter.draw_bitmap = awk_render_bitmap_adapter;
    context.render_adapter.draw_color = awk_render_color_adapter;
    /* FlatBuffer 瓦片 -> 手工构造 SVG DOM -> jlgpu 矢量渲染（见 awk_render_svg_bitmap_adapter2） */
    context.render_adapter.draw_svg_bitmap = awk_render_svg_bitmap_adapter2;
    context.render_adapter.draw_text = awk_render_draw_text_adapter;
    context.render_adapter.measure_text = awk_render_measure_text_adapter;

    //其他系统相关适配
    context.system_adapter.get_system_time = awk_get_system_time_adapter;
    context.system_adapter.log_printf = awk_printf_adapter;
    //线程
    context.thread_adapter.get_thread_id = my_get_thread_id;
    int isOK = awk_init(&context);
    INFO_PRINTF("2590_awk_init : %d\n", isOK);
    if (isOK == 0) {
        awk_device_activate_param_t activate_param = {
            .area      = "mainland",
            .country   = "cn",
            .type      = 0,        // 0 = 新激活
            .data_type = "vector",  // 矢量地图
        };
#if GET_LICENSE
        // 在线激活：需要网络，回调异步返回
        awk_device_active_callback activate_cb = {
            .awk_device_active_on_success = activate_on_success,
            .awk_device_active_on_fail    = activate_on_fail,
        };
        INFO_PRINTF("📱 设备激活已提交，等待回调...\n");
        awk_activate_device(&activate_param, activate_cb);
        // 回调 activate_on_success / activate_on_fail 会在主线程中被调用
        // 主线程必须返回，不能阻塞在这里，否则回调无法送达
#else
        // 离线模式：不能走 awk_activate_device（它需要网络，而 GET_LICENSE=0 时网络适配
        // 是空实现，send 直接返回 0 从不回调 → 激活成功/失败回调永不触发，表现为既无成功也无失败）。
        // 改用本地 license 校验：awk_check_device_activated 检查 root_dir 下的 license 文件，
        // 已激活则直接建图渲染。
        bool activated = awk_check_device_activated(&activate_param, &context);
        INFO_PRINTF("📱 离线激活检查：%s\n", activated ? "已激活" : "未激活");
        if (activated) {
            activate_on_success(context.device_id, NULL);
        } else {
            activate_on_fail(-1, "offline: device not activated (no valid local license)");
        }
#endif
    } else {
        INFO_PRINTF("❌ awk_init 失败，跳过激活\n");
    }

}
#endif //CONFIG_LV9_ENABLE
#endif //AMAP_USE_CANVAS
#endif //LV_USE_DEMO_AMAP

