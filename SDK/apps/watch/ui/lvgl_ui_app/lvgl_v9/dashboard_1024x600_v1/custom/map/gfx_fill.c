/**
 * @file gfx_draw.c
 * @brief gfx draw functions
 *
 * @author
 * @copyright 2022
 */

/* cpu.h 里有 `typedef unsigned char bool;`，而 gfx_pub.h 先 include 了 <stdbool.h>
 * (把 bool 定成宏 _Bool)，于是那行展开成 `typedef unsigned char _Bool;` 直接报错
 * "cannot combine with previous 'char' declaration specifier"。
 * BOOL_DEFINE_CONFLICT 是 cpu.h:11 自己留的逃生门，跳过那个 typedef。
 * 必须放在任何 include 之前 —— 顺序错了这个宏就来不及生效。
 * 杰理 Makefile 已经 -DBOOL_DEFINE_CONFLICT，这里加 #ifndef 避免重定义告警。 */
#ifndef BOOL_DEFINE_CONFLICT
#define BOOL_DEFINE_CONFLICT
#endif
/*--------------------------------------------------------------------
                              INCLUDES
--------------------------------------------------------------------*/
#include "gfx_pub.h"

/*--------------------------------------------------------------------
                          LITERAL CONSTANTS
--------------------------------------------------------------------*/
#define FP_MAXCOUNT     64
/*--------------------------------------------------------------------
                                TYPES
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                            MEMORY CONSTANTS
--------------------------------------------------------------------*/
extern gfx_color_t m_color;
extern gfx_color_t m_border_color;
int32_t m_fp_cnt;
static int32_t m_xarray[FP_MAXCOUNT];
/* 与 m_xarray 平行：该交点是否来自一条两端 x 相同的边（零宽竖边）。
   只给 GFX_FILL_VSUPP 判定用，排序插入时与 m_xarray 一起搬。 */
static unsigned char m_xvert[FP_MAXCOUNT];

/* 补绘列窗口（声明在 gfx_pub.h）。给弱定义而不是要求移植层提供：
   放移植层就等于库多要 3 个外部符号，客户拿旧移植层编会链接失败。
   集成方定义同名强符号即覆盖。默认 0 = 不夹。 */
__attribute__((weak)) unsigned char g_gfx_clip_en = 0;
__attribute__((weak)) int           g_gfx_clip_x1 = 0;
__attribute__((weak)) int           g_gfx_clip_x2 = 0;

/* 地块接缝补偿宽度（px），0 = 不补。只在 gfx_fill_polygon_landuse()
   调用期间被置位，由 map_plat.c 的弱实现负责置位/还原。 */
__attribute__((weak)) int32_t g_gfx_fill_grow = 0;

extern int gfx_wdth;
extern int gfx_hght;


/*--------------------------------------------------------------------
                                MACROS
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                            PROCEDURES
--------------------------------------------------------------------*/
extern void __draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, gfx_color_t color);

#define TEST_FLAG 1

#if TEST_FLAG

static int16_t last_x = 0;
static uint8_t test_flag_0 = 0;
static uint8_t test_flag = 0;



extern double get_slope(void);
extern uint8_t get_draw_type(void);

#include <math.h>

extern int m_scale;

#include <stdint.h>

gfx_color_t mixed_color = 0;

// RGB565 颜色混合函数（简单平均）
gfx_color_t blend_9_colors_weighted(gfx_color_t c0, gfx_color_t c1, gfx_color_t c2,
                                    gfx_color_t c3, gfx_color_t c4, gfx_color_t c5,
                                    gfx_color_t c6, gfx_color_t c7, gfx_color_t c8)
{
    // 权重：中心像素权重为3，其余为1（总权重11）
    uint32_t r_sum = 0, g_sum = 0, b_sum = 0;

    // 累加所有颜色的 R、G、B 分量（中心像素 c4 权重为3）
    r_sum += ((c0 >> 11) & 0x1F) * 1;
    r_sum += ((c1 >> 11) & 0x1F) * 1;
    r_sum += ((c2 >> 11) & 0x1F) * 1;
    r_sum += ((c3 >> 11) & 0x1F) * 1;
    r_sum += ((c4 >> 11) & 0x1F) * 1;  // 中心像素
    r_sum += ((c5 >> 11) & 0x1F) * 1;
    r_sum += ((c6 >> 11) & 0x1F) * 1;
    r_sum += ((c7 >> 11) & 0x1F) * 1;
    r_sum += ((c8 >> 11) & 0x1F) * 1;

    g_sum += ((c0 >> 5) & 0x3F) * 1;
    g_sum += ((c1 >> 5) & 0x3F) * 1;
    g_sum += ((c2 >> 5) & 0x3F) * 1;
    g_sum += ((c3 >> 5) & 0x3F) * 1;
    g_sum += ((c4 >> 5) & 0x3F) * 1;  // 中心像素
    g_sum += ((c5 >> 5) & 0x3F) * 1;
    g_sum += ((c6 >> 5) & 0x3F) * 1;
    g_sum += ((c7 >> 5) & 0x3F) * 1;
    g_sum += ((c8 >> 5) & 0x3F) * 1;

    b_sum += (c0 & 0x1F) * 1;
    b_sum += (c1 & 0x1F) * 1;
    b_sum += (c2 & 0x1F) * 1;
    b_sum += (c3 & 0x1F) * 1;
    b_sum += (c4 & 0x1F) * 1;  // 中心像素
    b_sum += (c5 & 0x1F) * 1;
    b_sum += (c6 & 0x1F) * 1;
    b_sum += (c7 & 0x1F) * 1;
    b_sum += (c8 & 0x1F) * 1;

    // 计算加权平均值
    uint8_t r_avg = r_sum / 9;
    uint8_t g_avg = g_sum / 9;
    uint8_t b_avg = b_sum / 9;

    // 组合回 RGB565
    return (r_avg << 11) | (g_avg << 5) | b_avg;
}


/**
 * @brief 按25%:75%比例混合两个RGB565颜色
 * @param color1 第一个RGB565颜色（格式：16位，高5位R，中6位G，低5位B）
 * @param color2 第二个RGB565颜色（格式同上）
 * @return 混合后的RGB565颜色
 */
gfx_color_t blend_rgb565_25_75(gfx_color_t color1, gfx_color_t color2)
{
    // 提取color1的R、G、B分量（RGB565格式）
    uint8_t r1 = (color1 >> 11) & 0x1F;  // 红色：5位（0~31）
    uint8_t g1 = (color1 >> 5) & 0x3F;   // 绿色：6位（0~63）
    uint8_t b1 = color1 & 0x1F;          // 蓝色：5位（0~31）

    // 提取color2的R、G、B分量
    uint8_t r2 = (color2 >> 11) & 0x1F;
    uint8_t g2 = (color2 >> 5) & 0x3F;
    uint8_t b2 = color2 & 0x1F;

    // 按25%:75%比例混合各分量（四舍五入处理）
    // 公式：混合值 = (color1分量 * 1 + color2分量 * 3) / 4 （等价于25%和75%）
    uint8_t r_blend = (r1 + r2 * 3 + 2) / 4;  // +2是为了四舍五入（除以4时）
    uint8_t g_blend = (g1 + g2 * 3 + 2) / 4;
    uint8_t b_blend = (b1 + b2 * 3 + 2) / 4;

    // 组合为RGB565格式（高5位R，中6位G，低5位B）
    return (r_blend << 11) | (g_blend << 5) | b_blend;
}


/**
 * 比较周围像素与中心像素是否相同，返回第一个不同的像素值
 * @param x 当前像素x坐标
 * @param y0 当前像素y坐标
 * @return 第一个与中心像素不同的像素值，若全部相同则返回中心像素值
 */
gfx_color_t find_first_different_pixel(int x, int y0)
{
    gfx_color_t color_center = GFX_PIXEL(x + 0, y0 + 0);  // 中心像素值(color_tmp_3)

    // 按顺序比较周围像素
    gfx_color_t color_tmp;

    // 第1行(y0+1)
    color_tmp = GFX_PIXEL(x + 0, y0 + 1);  // color_tmp_0
    if (color_tmp != color_center) {
        return color_tmp;
    }

    color_tmp = GFX_PIXEL(x + 1, y0 + 1);  // color_tmp_1
    if (color_tmp != color_center) {
        return color_tmp;
    }

    color_tmp = GFX_PIXEL(x - 1, y0 + 1);  // color_tmp_2
    if (color_tmp != color_center) {
        return color_tmp;
    }

    // 第2行(y0，已获取中心像素，跳过)

    // 第3行(y0-1)
    color_tmp = GFX_PIXEL(x + 0, y0 - 1);  // color_tmp_6
    if (color_tmp != color_center) {
        return color_tmp;
    }

    color_tmp = GFX_PIXEL(x + 1, y0 - 1);  // color_tmp_7
    if (color_tmp != color_center) {
        return color_tmp;
    }

    color_tmp = GFX_PIXEL(x - 1, y0 - 1);  // color_tmp_8
    if (color_tmp != color_center) {
        return color_tmp;
    }

    // 若全部相同，返回中心像素
    return color_center;
}


extern void set_slope_zero(void);

extern int get_linestart_x(void);

extern int get_lineend_x(void);

//0 - 中间 1 - 左端 2 - 右端
static uint8_t left_right_flag = 0;


#define LINE_DRAW_PRINTF 0

/* 直写一段像素：地图帧缓冲在 no-cache PSRAM 域（启动日志 map frame cache:
 * cbuf1=1），每次 16 位写都是一次独立总线事务。成对写 32 位可把事务数减半，
 * 和 gfx_clear_new() 整屏填充用的是同一招；地址不满足 4 字节对齐时退化成
 * 逐像素写。 */
/* 填充统计（诊断用，由 map_task.c 在道路回调前后清零/打印）：
 * span_calls = draw_hline 调用次数（≈ 扫描行数）
 * span_px    = 实际写出的像素数
 * span_pairs = 能按 32 位成对写的次数（no-cache 域下每次事务省一半） */
unsigned int g_gfx_span_calls;
unsigned int g_gfx_span_px;
unsigned int g_gfx_span_pairs;

static void gfx_fill_span_words(gfx_color_t *dst, int32_t count, gfx_color_t col)
{
    uint32_t v = (uint32_t)col | ((uint32_t)col << 16);
    int32_t n = count;

    if (dst == NULL || n <= 0) {
        return;
    }

    /* 先把起点推到 4 字节对齐：只牺牲开头 1 个像素，后面的整段都能成对写。
     * 原来只有"起点本来就有 4 字节对齐"时才用 32 位，细长四边形每行起点 x
     * 随机，实际只有约一半像素享受到；这样改完几乎全部都能成对。 */
    if ((((uintptr_t)dst) & 3u) != 0u) {
        *dst++ = col;
        n--;
    }

    if (n >= 2) {
        uint32_t *dw = (uint32_t *)dst;

        while (n >= 2) {
            *dw++ = v;
            n -= 2;
#if MAP_ROAD_STATS_LOG
            g_gfx_span_pairs++;
#endif
        }
        dst = (gfx_color_t *)dw;
    }
    if (n == 1) {
        *dst = col;
    }
}



/* 快速水平段写：给移植层的填充热循环（道路四边形 DDA）用。
 * 只做 x 裁剪和 y 越界判断，不处理列窗口/填充生长/颜色层级 —— 调用方
 * 必须在这三项都关闭时才走这里（三种情况都开时仍用 draw_hline）。
 * 返回 0 = 已画（即使整段被裁剪），调用方无需再补。 */
void gfx_span_write_fast(int32_t x0, int32_t x1, int32_t y)
{
    int32_t t;

    if (y < 0 || y >= gfx_hght) {
        return;
    }
    if (x0 > x1) {
        t = x0;
        x0 = x1;
        x1 = t;
    }
    if (x0 < 0) {
        x0 = 0;
    }
    if (x1 >= gfx_wdth) {
        x1 = gfx_wdth - 1;
    }
    if (x0 > x1) {
        return;
    }

    gfx_fill_span_words((gfx_color_t *)map_buf + (int32_t)y * gfx_wdth + x0,
                        x1 - x0 + 1, m_color);
}

void draw_hline(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    int16_t x;
    int16_t width;
    int16_t i;
    if (x0 >= gfx_wdth) {
        x0 = gfx_wdth - 1;
    }
    if (x0 < 0) {
        x0 = 0;
    }
    if (x1 >= gfx_wdth) {
        x1 = gfx_wdth - 1;
    }
    if (x1 < 0) {
        x1 = 0;
    }
    /* 补绘列窗口：把本次真正露出的那一列之外的部分夹掉。补绘窄竖带时
     * 行方向已经收住了，列方向若不夹，一条扫描行仍会按整幅画布宽度铺，
     * 像素量与耗时会成几十倍放大。开关关闭时整段跳过，输出不变。 */
    if (g_gfx_clip_en) {
        if ((x0 < g_gfx_clip_x1 && x1 < g_gfx_clip_x1) ||
            (x0 > g_gfx_clip_x2 && x1 > g_gfx_clip_x2)) {
            return;                 /* 整条在窗口外，一个像素都不画 */
        }
        if (x0 < g_gfx_clip_x1) {
            x0 = g_gfx_clip_x1;
        }
        if (x1 < g_gfx_clip_x1) {
            x1 = g_gfx_clip_x1;
        }
        if (x0 > g_gfx_clip_x2) {
            x0 = g_gfx_clip_x2;
        }
        if (x1 > g_gfx_clip_x2) {
            x1 = g_gfx_clip_x2;
        }
    }
    /* 相邻地块公共边在像素坐标下常差 1px，后画的盖不住先画的，缝里会
     * 漏出一条断续细线。这里两端各放 g_gfx_fill_grow 像素补平；必须放在
     * 上面列夹取之后，放完再夹回 [lo,hi]，避免把刚夹掉的列又画回来。
     * 默认 0 = 不补。 */
    if (g_gfx_fill_grow > 0) {
        int32_t lo = 0;
        int32_t hi = gfx_wdth - 1;

        if (g_gfx_clip_en) {
            if (lo < g_gfx_clip_x1) {
                lo = g_gfx_clip_x1;
            }
            if (hi > g_gfx_clip_x2) {
                hi = g_gfx_clip_x2;
            }
        }
        x0 -= g_gfx_fill_grow;
        x1 += g_gfx_fill_grow;
        if (x0 < lo) {
            x0 = lo;
        }
        if (x0 > hi) {
            x0 = hi;
        }
        if (x1 < lo) {
            x1 = lo;
        }
        if (x1 > hi) {
            x1 = hi;
        }
    }
    if (x0 < x1) {
        x = x0;
        width = x1 - x0;
    } else {
        x = x1;
        width = x0 - x1;
    }
#if MAP_ROAD_STATS_LOG
    g_gfx_span_calls++;
    g_gfx_span_px += (unsigned int)width + 1u;
#endif

    /* m_color 是别的编译单元里的全局量（extern），而下面要往 map_buf 里写 ——
     * 编译器无法证明这两者不重叠，于是**每个像素**都得重新读一次 m_color
     * （写 dst[i] 可能"改掉"它）。先取到局部变量 col，循环里就只剩一个常量，
     * 回读 m_color 和地址重算(gfx_wdth 也是 extern 全局)都由这一次替代。
     * dst 也一并提到循环外：原来每个像素都要算一遍 y0*gfx_wdth+x+i。 */
    gfx_color_t col = m_color;
    gfx_color_t *dst = (gfx_color_t *)map_buf + (int32_t)y0 * gfx_wdth + x;

    if (!gfx_color_layer_get()) {
        /* 层级机制关闭：整段直写，no-cache 域下按 32 位成对写。 */
        gfx_fill_span_words(dst, (int32_t)width + 1, col);
    } else {
        /* 层级机制打开：绘制前只问一次"这一色会被谁拦住"（col 整段不变，
         * 不必每像素重算），拿到清单后就地展开：
         *   清单为空 ⇒ 该色已是最高级，谁都挡不住 ⇒ 与关闭时同一条整段直写，
         *              连回读都不用（高速路、导航线走这一支，它们是像素大户）；
         *   清单 1~2 项 ⇒ 每像素几次整数比较（原来是每像素一次函数调用
         *              + 两趟 16 项查表）；
         *   更多项 ⇒ 小循环兜底（未登记的 landuse/水域要挡住所有道路色）。
         * 比较前先短路 old == col：这一色已经在了就不必再写一次 PSRAM，
         * 语义上也等价（gfx_need_draw() 对同色是允许覆盖 = 写同样的值）。 */
        const gfx_color_t *blk = NULL;
        int nb = gfx_color_block_list(col, &blk);

        if (nb <= 0) {
            gfx_fill_span_words(dst, (int32_t)width + 1, col);
        } else if (nb == 1) {
            gfx_color_t b0 = blk[0];

            for (i = 0; i <= width; i++) {
                gfx_color_t old = dst[i];

                if (old != col && old != b0) {
                    dst[i] = col;
                }
            }
        } else if (nb == 2) {
            gfx_color_t b0 = blk[0];
            gfx_color_t b1 = blk[1];

            for (i = 0; i <= width; i++) {
                gfx_color_t old = dst[i];

                if (old != col && old != b0 && old != b1) {
                    dst[i] = col;
                }
            }
        } else {
            int k;

            for (i = 0; i <= width; i++) {
                gfx_color_t old = dst[i];

                if (old == col) {
                    continue;
                }
                for (k = 0; k < nb; k++) {
                    if (old == blk[k]) {
                        break;
                    }
                }
                if (k == nb) {
                    dst[i] = col;
                }
            }
        }
    }
}

#else

/* 注意：TEST_FLAG == 0 的这一支**不参与编译**（上面是 #define TEST_FLAG 1），
 * 颜色层级机制只打在参与编译的那一份 draw_hline/add_point 里。若哪天把
 * TEST_FLAG 改成 0，这一支的 GFX_PIXEL(x + i, y0) = m_color 也要套上
 * gfx_color_layer_get()/gfx_need_draw() 的判断，否则层级机制会静默失效
 * （编译能过、开关看着是开的、就是不生效）。 */
void draw_hline(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    int16_t x;
    int16_t width;
    int16_t i;
    if (x0 >= gfx_wdth) {
        x0 = gfx_wdth - 1;
    }
    if (x0 < 0) {
        x0 = 0;
    }
    if (x1 >= gfx_wdth) {
        x1 = gfx_wdth - 1;
    }
    if (x1 < 0) {
        x1 = 0;
    }
    if (x0 < x1) {
        x = x0;
        width = x1 - x0;
    } else {
        x = x1;
        width = x0 - x1;
    }
    /* ---- 填充快路径 ----
     * 原主循环对**每个像素**都跑一遍"端面淡出"那一大套分支（slope / left_right_flag /
     * test_flag、十几处比较；历史上还有逐像素 get_slope()/fabs()），实测约
     * 1.1us/像素，比整屏 clear(40ns/px) 慢近 30 倍。这里给一条直写快路径：
     * 整条 span 指针递增写 m_color。外缘抗锯齿仍由 gfx_draw_line 的 Wu 负责。
     * 置 0 退回原实现做 A/B。 */
#ifndef MAP_FILL_FASTPATH
#define MAP_FILL_FASTPATH 1
#endif
#if MAP_FILL_FASTPATH
    {
        gfx_color_t *p = (gfx_color_t *)map_buf + (int32_t)y0 * gfx_wdth + x;
        int16_t n;

        for (n = 0; n <= width; n++) {
            p[n] = m_color;
        }
        return;
    }
#endif

    /* 循环不变量：draw_type / slope / |slope| 在整条 span 里不变。
     * 原来 get_slope()、get_draw_type() 和十几次 fabs(slope) 都在**每像素**
     * 里调，软浮点下每像素几百个周期 —— 这是 draw_hline 约 1.1us/px 的主项。
     * 提到循环外后语义不变（slope 由 calculate_slope 在整条线画之前算好）。 */
    const uint8_t draw_type_c = get_draw_type();
    const double slope_c = (draw_type_c == 0) ? get_slope() : 0.0;
    const double abs_slope_c = fabs(slope_c);

// 	for (i = 0; i <= width; i++)
// 	{
// 		GFX_PIXEL(x + i, y0) = m_color;
// 	}
// }
#if (LINE_DRAW_PRINTF)
    MAP_LIB_PRINTF("H:x0:%d,y0:%d,x1:%d,y1:%d,last_x:%d,x:%d,width:%d \n", x0, y0, x1, y1, last_x, x, width);
#endif
    if (get_lineend_x() == x1) {
        left_right_flag = 2;//右端不要太多
    } else if (get_linestart_x() == x0) {
        left_right_flag = 1;//左端不要太多
    } else if (get_linestart_x() != x0 && get_lineend_x() != x1) {
        left_right_flag = 0;
    }
#if (LINE_DRAW_PRINTF)
    MAP_LIB_PRINTF("#0_get_linestart_x:%d,get_lineend_x:%d,left_right_flag=%d \n", get_linestart_x(), get_lineend_x(), left_right_flag);
#endif
    if (get_lineend_x() == x0) {
        left_right_flag = 1;//右端不要太多
    } else if (get_linestart_x() == x1) {
        left_right_flag = 2;//左端不要太多
    } else if (get_linestart_x() != x0 && get_lineend_x() != x1) {
        left_right_flag = 0;
    }


    if (get_linestart_x() == x1 && get_lineend_x() == x0) {
        // set_slope(0);
        set_slope_zero();
        left_right_flag = 0;
#if (LINE_DRAW_PRINTF)
        MAP_LIB_PRINTF("set_slope(0) \n");
#endif
    } else if (get_linestart_x() == x0 && get_lineend_x() == x1) {
        // set_slope(0);
        set_slope_zero();
        left_right_flag = 0;
        //printf("set_slope(0) \n");
    }
#if (LINE_DRAW_PRINTF)
    MAP_LIB_PRINTF("#1_get_linestart_x:%d,get_lineend_x:%d,left_right_flag=%d \n", get_linestart_x(), get_lineend_x(), left_right_flag);
#endif



    // if(get_lineend_x() == x0 || get_linestart_x() == x1)
    // {
    // left_right_flag = 3;
    // }


    if (last_x != x) {
        last_x = x;
        // printf("test_flag = 0,last_x=%d,x=%d \n",last_x,x);
        test_flag = 0;
        test_flag_0 = 0;
    } else {
        test_flag_0 = 1;
    }

    // printf("draw_hline: \n");
    // 绘制水平线
    for (i = 0; i <= width; i++) {
        // printf("(%d,%d)\n",x+i,y0);
        if (0 == draw_type_c) {
            GFX_PIXEL(x + i, y0) = m_color;//GFX_RGB(255, 0, 0);//m_color;
        } else {
            GFX_PIXEL(x + i, y0) = m_color;//
        }

#if 1

        if (0 == i || width == i) { // && 0 == test_flag)

#if 0
            gfx_color_t color_tmp_0 = GFX_PIXEL(x + i, y0 + 1);
            gfx_color_t color_tmp_1 = GFX_PIXEL(x + i + 1, y0 + 1);
            gfx_color_t color_tmp_2 = GFX_PIXEL(x + i - 1, y0 + 1);

            gfx_color_t color_tmp_3 = GFX_PIXEL(x + i, y0);
            gfx_color_t color_tmp_4 = GFX_PIXEL(x + i + 1, y0);
            gfx_color_t color_tmp_5 = GFX_PIXEL(x + i - 1, y0);

            gfx_color_t color_tmp_6 = GFX_PIXEL(x + i, y0 - 1);
            gfx_color_t color_tmp_7 = GFX_PIXEL(x + i + 1, y0 - 1);
            gfx_color_t color_tmp_8 = GFX_PIXEL(x + i - 1, y0 - 1);

            mixed_color = blend_9_colors_weighted(
                              color_tmp_0, color_tmp_1, color_tmp_2,
                              color_tmp_3, color_tmp_4, color_tmp_5,
                              color_tmp_6, color_tmp_7, color_tmp_8
                          );
#else




            gfx_color_t color_tmp_0 = GFX_PIXEL(x + i, y0);

            gfx_color_t color_tmp_1 = find_first_different_pixel(x + i, y0);

            mixed_color = blend_rgb565_25_75(color_tmp_0, color_tmp_1);

#endif



            // m_color = mixed_color;
#if (LINE_DRAW_PRINTF)
            MAP_LIB_PRINTF("mixed_color = 0X%08X \n", mixed_color);
#endif
            // mixed_color = GFX_RGB(231, 150, 158);

        }


        if (0 == draw_type_c) { // && m_scale == 17)
            double slope = slope_c;
#if (LINE_DRAW_PRINTF)
            MAP_LIB_PRINTF("XXX:slope = %f \n", slope_c);
#endif
            int slope_offset = 0;
            // printf("abs_slope_c = %f \n",abs_slope_c);

            if (abs_slope_c <= 0.4) {
                if (0 < abs_slope_c && abs_slope_c < 0.1) {
                    slope_offset = 10;
                } else if (0.1 <= abs_slope_c && abs_slope_c < 0.2) {
                    slope_offset = 4;
                } else if (0.2 <= abs_slope_c && abs_slope_c < 0.25) {
                    slope_offset = 3;
                } else if (0.25 <= abs_slope_c && abs_slope_c < 0.4) {
                    slope_offset = 2;
                }

                slope_offset = width / 6;// - 1;
                if (slope_offset <= 0) {
                    slope_offset = 2;
                } else if (slope_offset > 10) {
                    slope_offset = 10;
                }

                // printf("TEST#0:slope_offset = %d \n",slope_offset);

                uint16_t start_offset = 0;
                uint16_t end_offset = 0;

#if 0

                if (0 == test_flag_0) {
                    start_offset = slope_offset;
                    end_offset = width;//-1;
                } else if (1 == test_flag_0) {
                    start_offset = 0;//1;
                    end_offset = width - slope_offset;
                }

#else

                // slope_offset = 4;

                if (0 == left_right_flag) {
                    start_offset = slope_offset;//1;
                    end_offset = width - slope_offset;
                } else if (1 == left_right_flag) {
                    start_offset = 0;//1;
                    end_offset = width - slope_offset;
                } else if (2 == left_right_flag) {
                    start_offset = slope_offset;
                    end_offset = width - 0;//-1;
                } else if (3 == left_right_flag) {
                    // printf("hiuhciuwehiuc \n");
                    start_offset = 0;//1;
                    end_offset = width;
                }



#endif


                if (abs_slope_c == 0) {

                    slope_offset = 0;
                    start_offset = slope_offset;
                    end_offset = width - slope_offset;
                }

#if (LINE_DRAW_PRINTF)
                MAP_LIB_PRINTF("TEST#0:slope_offset = %d,slope = %f,i = %d,width = %d,test_flag_0 = %d \n", slope_offset, slope, i, width, test_flag_0);
#endif


                if (i < start_offset || i > end_offset) {
                    if (x + i >= 0 && x + i <= gfx_wdth && y0 >= 0 && y0 <= gfx_hght) {
                        GFX_PIXEL(x + i, y0) = mixed_color;//GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
                    }
                }
            }

            else if (abs_slope_c > 1) {

                if (1.0 < abs_slope_c && abs_slope_c < 4.0) {
                    slope_offset = 2;//2;
                } else  if (4.0 <= abs_slope_c && abs_slope_c < 5.0) {
                    slope_offset = 4;//4;
                } else  if (5.0 <= abs_slope_c && abs_slope_c < 10.0) {
                    slope_offset = 6;
                } else  if (10.0 <= abs_slope_c && abs_slope_c < 20.0) {
                    slope_offset = 8;//8;
                } else  if (abs_slope_c > 20.0) {
                    slope_offset = 10;//10;
                }
                // slope_offset = 8;
#if (LINE_DRAW_PRINTF)
                MAP_LIB_PRINTF("TEST#1:slope_offset = %d,test_flag = %d,slope = %f,i = %d,width = %d \n", slope_offset, test_flag, slope, i, width);
#endif
                if (test_flag < slope_offset) {
                    if (slope > 0.0) {
                        if (i == 0) {
                            test_flag++;
                            // printf("i=0=>FF(%d,%d)\n",x+i-1,y0);
                            if (x + i - 1 >= 0 && x + i - 1 <= gfx_wdth && y0 >= 0 && y0 <= gfx_hght) {
                                GFX_PIXEL(x + i - 1, y0) = mixed_color;//GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
                            }
                        }
                        if (i == width) {
                            test_flag++;
                            // printf("i=width=>FF(%d,%d)\n",x+i,y0);
                            if (x + i >= 0 && x + i <= gfx_wdth && y0 >= 0 && y0 <= gfx_hght) {
                                GFX_PIXEL(x + i, y0) = mixed_color;//GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
                            }
                        }
                    } else {
                        if (i == 0) {
                            test_flag++;
                            // printf("FF(%d,%d)\n",x+i,y0);
                            if (x + i >= 0 && x + i <= gfx_wdth && y0 >= 0 && y0 <= gfx_hght) {
                                GFX_PIXEL(x + i, y0) = mixed_color;//GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
                            }
                        }
                        if (i == width) {
                            test_flag++;
                            // printf("FF(%d,%d)\n",x+i,y0);
                            if (x + i + 1 >= 0 && x + i + 1 <= gfx_wdth && y0 >= 0 && y0 <= gfx_hght) {
                                GFX_PIXEL(x + i + 1, y0) = mixed_color;//GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
                            }
                        }
                    }

                }
            }
        }
#endif
        // else if( slope > 0 )
        // {

        //     if(-4.0 <= slope && slope < -2.0)
        //     {
        //         slope_offset = 2;
        //     }
        //     else  if(-5.0 <= slope && slope < -4.0)
        //     {
        //         slope_offset = 4;
        //     }
        //     else  if(-5.0 <= slope && slope < -4.0)
        //     {
        //         slope_offset = 6;
        //     }
        //     else  if(-20.0 <= slope && slope < -10.0)
        //     {
        //         slope_offset = 8;
        //     }
        //     else  if(slope < -20.0)
        //     {
        //         slope_offset = 10;
        //     }

        //     if(test_flag < slope_offset)
        //     {
        //         if(i == 0)
        //         {
        //             test_flag++;
        //             // printf("FF(%d,%d)\n",x+i,y0);
        //             GFX_PIXEL(x + i, y0) = GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
        //         }
        //         if(i == width)
        //         {
        //             test_flag++;
        //             // printf("FF(%d,%d)\n",x+i,y0);
        //             GFX_PIXEL(x + i + 1, y0) = GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
        //         }
        //     }
        // }

#if (TEST_FLAG == 0)
        // if(i < 5 || i > width-5)
        // {
        //     GFX_PIXEL(x + i, y0) = GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
        // }
        // if((5 < i && i < 10) || (i > width && i < width-5))
        // {
        //     GFX_PIXEL(x + i, y0) = GFX_RGB(231, 150, 158);//GFX_RGB(221, 97, 107);
        // }

        if (i < 3 || i > width - 3) {
            GFX_PIXEL(x + i, y0) = GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
        }
        // #elif (TEST_FLAG == 1)
        // if(i < 4 || i > width-4)
        // {
        //     GFX_PIXEL(x + i, y0) = GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
        // }
        // #elif(TEST_FLAG == 2)

        if (test_flag < 10) {
            if (i == 0) {
                test_flag++;
                MAP_LIB_PRINTF("FF(%d,%d)\n", x + i, y0);
                GFX_PIXEL(x + i - 1, y0) = GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
            }
            if (i == width) {
                test_flag++;
                MAP_LIB_PRINTF("FF(%d,%d)\n", x + i, y0);
                GFX_PIXEL(x + i, y0) = GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
            }
        }

#elif(TEST_FLAG == 3)

        if (test_flag < 2) {
            if (i == 0) {
                test_flag++;
                MAP_LIB_PRINTF("FF(%d,%d)\n", x + i, y0);
                GFX_PIXEL(x + i, y0) = GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
            }
            if (i == width) {
                test_flag++;
                MAP_LIB_PRINTF("FF(%d,%d)\n", x + i, y0);
                GFX_PIXEL(x + i + 1, y0) = GFX_RGB(231, 150, 158);//GFX_RGB(111, 97, 107);//GFX_RGB(255, 255, 255);
            }
        }

#endif
    }
}

#endif

int16_t get_prev_diff_y(gfx_point_t* points, uint16_t num, int32_t i, int32_t y0)
{
    int32_t j;
    int32_t y1;

    for (j = 0; j < num - 1; j++) {
        i = (i != 0) ? i - 1 : num - 1;
        y1 = points[i].y;
        if (y1 != y0) {
            return y1;
        }
    }
    return y0;
}

/*********************************************************************
*
*       _Add
*
*  This function adds a point into the sorted array
*/
void addx(int32_t x, int32_t from_vert_edge)
{
    if (x < 0) {
        x = 0;
    } else if (x >= gfx_wdth) {
        x = gfx_wdth - 1;
    }
    if (m_fp_cnt < FP_MAXCOUNT) {
        int i;
        unsigned char v = (from_vert_edge != 0) ? 1u : 0u;
        /* Move all entries to the right (bigger x-value) */
        for (i = m_fp_cnt; i; i--) {
            if (m_xarray[i - 1] < x) {
                break;
            }
            m_xarray[i] = m_xarray[i - 1];
            m_xvert[i] = m_xvert[i - 1];
        }
        /* Insert new entry */
        m_xarray[i] = x;
        m_xvert[i] = v;
        m_fp_cnt++;
    }
}
void add_point(int32_t x, int32_t y, int32_t y0, int32_t y1)
{
    if ((y0 ^ y1) >= 0) {
        if (x >= 0 && x < gfx_wdth && y >= 0 && y < gfx_hght) {
            /* 顶点像素也要过层级检查：这里一次只写一个点，不在热循环里，
             * 不值得为它铺开 draw_hline() 那几条分支；只把"逐像素查两趟层级表"
             * 换成预计算的拦截清单。一次遍历就能把多边形边界上每个顶点都过一遍，
             * 这里的调用次数并不比像素数少多少。 */
            gfx_color_t *pixel = &GFX_PIXEL(x, y);
            const gfx_color_t *blk = NULL;
            int nb = gfx_color_block_list(m_color, &blk);

            if (nb > 0) {
                int k;
                gfx_color_t old = *pixel;

                if (old == m_color) {
                    return;                 /* 已经是这个色：连回读后重写都省掉 */
                }
                for (k = 0; k < nb; k++) {
                    if (old == blk[k]) {
                        return;             /* 被更高级的颜色挡住 */
                    }
                }
            }
            *pixel = m_color;
        }
    } else {
        addx(x, 0);
    }
}

void flushx(int32_t y)
{
    uint32_t i;
    int32_t x0;
    bool on;

    on = false;
    x0 = 0;
    for (i = 0; i < m_fp_cnt; i++) {
        if (on) {
            /* 窄条不画（与 AC8117 gfx_port.c 的 map_flushx 一致）：
             * tile 裁剪后的舌片取整会配对成 (x,x) 或 (x,x+1)，draw_hline 画出来
             * 就是贯穿整列/整行的 1~2px 假线 —— 屏幕上那条"绿色细竖线"就是它。
             * 差值 < GFX_FILL_MIN_SPAN(=2，即宽度 < 3px) 的一律跳过。
             * 原来的 VSUPP 特判只挡"两端同 x 且两条都是竖边"的零宽段，
             * (x,x+1) 这种 2px 假条漏过去了。 */
            if ((m_xarray[i] - x0) >= GFX_FILL_MIN_SPAN) {
                draw_hline(x0, y, m_xarray[i], y);
            }
        }
        x0 = m_xarray[i];
        on = !on;
    }
}

void gfx_fill_rect(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    uint32_t i;
    uint32_t j;
    for (i = y0; i < y1; i++) {
        for (j = x0; j < x1; j++) {
            GFX_PIXEL(j, i) = m_color;
        }
    }
}

void gfx_fill_circle(int32_t x, int32_t y, uint16_t r)
{
    int a, b;
    int di;
    a = 0;
    b = r;
    di = 3 - (r << 1);

    while (a <= b) {
        __draw_line(x + a, y - b, x + a, y + b, m_color);
        __draw_line(x - a, y - b, x - a, y + b, m_color);
        __draw_line(x + b, y - a, x + b, y + a, m_color);
        __draw_line(x - b, y - a, x - b, y + a, m_color);
        a++;
        if (di < 0) {
            di += 4 * a + 6;
        } else {
            di += 10 + 4 * (a - b);
            b--;
        }
    }
}

/* 覆盖 lib_demo.a(gfx_draw.c) 里的 gfx_clear()。
 *
 * 库版实测 1024x816 要 440~570ms(同一份代码两次测量，噪声就有 30%)：835584 个
 * 像素、平均 500~680ns/像素，而 PSRAM 跑的是 400MHz —— 这跟带宽没关系。把
 * lib_demo.a 的 gfx_draw.o(LLVM bitcode) 导成汇编能看到它的原形就是
 *
 *     for (i = 0; i < gfx_hght; i++)
 *         for (j = 0; j < gfx_wdth; j++)
 *             map_buf[i * gfx_wdth + j] = color;
 *
 * 而内层循环每一圈都要把 gfx_wdth / i / j / color / map_buf 指针从栈上重新读一遍
 * (r0 = [sp+24]、r4 = [sp+36]、r5 = [sp+32]...)，再用一条 32 位乘法重算
 * i * gfx_wdth + j，最后才写一个 16 位。十几条指令里一半是栈访问。这就是"每个
 * 像素都在做可以提到循环外的事"，和 draw_hline 那条斜率阶梯是同一类毛病
 * (那个修完 landuse 从 531ms 掉到 32ms)。
 *
 * 改成按 32 位字填：一次写两个像素，地址每圈 +4，循环里既没有乘法也没有栈重载。
 * 清屏是纯色填充，天然适合这么做。
 *
 * 必须直写、不能套 gfx_need_draw()：清屏是给整帧打底，被层级挡住的像素会把上一帧
 * 的残留留下来(gfx_fill_rect 同样是直写)。 */
void gfx_clear_new(gfx_color_t color)
{
    uint32_t words = (uint32_t)gfx_wdth * (uint32_t)gfx_hght;
    gfx_color_t *p = (gfx_color_t *)map_buf;
    uint32_t v;

#if MAP_GPU_ROADS_ENABLE
    /* 新的一帧：道路命令表清空（worker 边渲染边收，present 时消费）。 */
    g_map_gpu_road_num = 0;
    g_map_gpu_road_overflow = 0;
#endif

    if (words == 0) {
        return;
    }

    v = (uint32_t)color | ((uint32_t)color << 16);

    /* map_buf 来自 malloc_psram()/LVGL 画布，本来就是 4 字节对齐；这里只是防御，
     * 保证下面按"字"写的地址对齐。 */
    if (((uintptr_t)p & 3U) != 0) {
        *p++ = color;
        words--;
    }

    {
        uint32_t *w = (uint32_t *)p;

        /* 一圈 16 字节(8 个像素)：四条 32 位写。 */
        while (words >= 8) {
            w[0] = v;
            w[1] = v;
            w[2] = v;
            w[3] = v;
            w += 4;
            words -= 8;
        }
        while (words >= 2) {
            *w++ = v;
            words -= 2;
        }
        /* 奇数个像素时的尾巴(w * h 是奇数只可能出现在裁剪画布上)。 */
        if (words) {
            *(gfx_color_t *)w = color;
        }
    }
}
