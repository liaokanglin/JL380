/**
 * @file lv_spectrum.c
 * @brief 音乐频谱可视化控件：点阵 / 声浪光柱 / 流光声带 / 底部辉光 / 音频波形。
 *
 * 组件只负责绘制：不持有定时器、不生成数据。调用方周期性 lv_spectrum_set_data()
 * 喂入 0~255 的 32 段电平，内部拷贝后 invalidate，下一帧在 LV_EVENT_DRAW_MAIN 里重绘。
 * 需要随时间流动的视觉在绘制时用 lv_tick_get() 计算。
 */
#include "lv_spectrum_private.h"

#if LV_USE_SPECTRUM

#include "../../../../../src/draw/lv_draw_rect.h"
#include "../../../../../src/draw/lv_draw_line.h"
#include "../../../../../src/misc/lv_area.h"
#include "../../../../../src/misc/lv_color.h"
#include "../../../../../src/misc/lv_color_op.h"
#include "../../../../../src/misc/lv_math.h"
#include "../../../../../src/tick/lv_tick.h"
#include "../../../../../src/core/lv_obj_class_private.h"
#include "../../../../../src/display/lv_display.h"
#include "../../../../../src/stdlib/lv_string.h"

#include <math.h>

/*********************
 *      DEFINES
 *********************/

#define MY_CLASS_DOT        &lv_spectrum_dot_class
#define MY_CLASS_BEAM       &lv_spectrum_beam_class
#define MY_CLASS_RIBBON     &lv_spectrum_ribbon_class
#define MY_CLASS_GLOW       &lv_spectrum_glow_class
#define MY_CLASS_WAVE       &lv_spectrum_wave_class

/* 背景底色（纯黑，衬托霓虹）；WAVE 风格 spec_bg_fill 使用 */
#define SPEC_BG             0x05070bu

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void lv_spectrum_constructor(const lv_obj_class_t *class_p, lv_obj_t *obj);
static void lv_spectrum_event(const lv_obj_class_t *class_p, lv_event_t *e);

static void spectrum_draw_dot(lv_obj_t *obj, lv_layer_t *layer);
static void spectrum_draw_beam(lv_obj_t *obj, lv_layer_t *layer);
static void spectrum_draw_ribbon(lv_obj_t *obj, lv_layer_t *layer);
static void spectrum_draw_glow(lv_obj_t *obj, lv_layer_t *layer);
static void spectrum_draw_wave(lv_obj_t *obj, lv_layer_t *layer);
static lv_opa_t spec_alpha(int32_t milli);
static lv_color_t spec_lerp_color(uint32_t c0, uint32_t c1, int32_t t);
static int32_t spec_level_lerp(lv_spectrum_t *s, int32_t xq);
static float spec_smoothstep(float edge0, float edge1, float x);
static void spec_vgrad_stops(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                             const lv_grad_stop_t *stops, uint8_t n);
static void spec_rect_opa(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                          lv_color_t color, lv_opa_t opa);

/**********************
 *   GLOBAL VARIABLES
 **********************/

const lv_obj_class_t lv_spectrum_dot_class = {
    .base_class = &lv_obj_class,
    .constructor_cb = lv_spectrum_constructor,
    .event_cb = lv_spectrum_event,
    .width_def = LV_SIZE_CONTENT,
    .height_def = LV_SIZE_CONTENT,
    .instance_size = sizeof(lv_spectrum_t),
};

const lv_obj_class_t lv_spectrum_beam_class = {
    .base_class = &lv_obj_class,
    .constructor_cb = lv_spectrum_constructor,
    .event_cb = lv_spectrum_event,
    .width_def = LV_SIZE_CONTENT,
    .height_def = LV_SIZE_CONTENT,
    .instance_size = sizeof(lv_spectrum_t),
};

const lv_obj_class_t lv_spectrum_ribbon_class = {
    .base_class = &lv_obj_class,
    .constructor_cb = lv_spectrum_constructor,
    .event_cb = lv_spectrum_event,
    .width_def = LV_SIZE_CONTENT,
    .height_def = LV_SIZE_CONTENT,
    .instance_size = sizeof(lv_spectrum_t),
};

const lv_obj_class_t lv_spectrum_glow_class = {
    .base_class = &lv_obj_class,
    .constructor_cb = lv_spectrum_constructor,
    .event_cb = lv_spectrum_event,
    .width_def = LV_SIZE_CONTENT,
    .height_def = LV_SIZE_CONTENT,
    .instance_size = sizeof(lv_spectrum_t),
};

const lv_obj_class_t lv_spectrum_wave_class = {
    .base_class = &lv_obj_class,
    .constructor_cb = lv_spectrum_constructor,
    .event_cb = lv_spectrum_event,
    .width_def = LV_SIZE_CONTENT,
    .height_def = LV_SIZE_CONTENT,
    .instance_size = sizeof(lv_spectrum_t),
};

/**********************
 *   COLOR / DRAW HELPERS
 **********************/

static uint8_t spectrum_level_at(lv_spectrum_t *s, uint32_t i)
{
    return i < s->count ? s->level[i] : 0;
}

/* 填充一个矩形（自动规整乱序坐标）。 */
static void spec_bar(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, lv_color_t color)
{
    lv_draw_rect_dsc_t dsc;
    lv_area_t a;

    if (x2 < x1) {
        int32_t t = x1;

        x1 = x2;
        x2 = t;
    }
    if (y2 < y1) {
        int32_t t = y1;

        y1 = y2;
        y2 = t;
    }
    a.x1 = x1;
    a.y1 = y1;
    a.x2 = x2;
    a.y2 = y2;

    lv_draw_rect_dsc_init(&dsc);
    dsc.base.layer = layer;
    dsc.radius = 0;
    dsc.border_width = 0;
    dsc.bg_opa = LV_OPA_COVER;
    dsc.bg_color = color;
    lv_draw_rect(layer, &dsc, &a);
}


/**********************
 *   STATIC FUNCTIONS
 **********************/

static void lv_spectrum_constructor(const lv_obj_class_t *class_p, lv_obj_t *obj)
{
    LV_UNUSED(class_p);

    lv_spectrum_t *s = (lv_spectrum_t *)obj;

    lv_memzero(s->level, sizeof(s->level));
    s->count = LV_SPECTRUM_MAX_BANDS;
    s->glow = 230;          /* 规格默认 glow=0.9 -> 230/255 */
    s->silent = false;

    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
}

static void lv_spectrum_event(const lv_obj_class_t *class_p, lv_event_t *e)
{
    lv_result_t res = lv_obj_event_base(class_p, e);

    if (res != LV_RESULT_OK) {
        return;
    }
    if (lv_event_get_code(e) != LV_EVENT_DRAW_MAIN) {
        return;
    }

    lv_obj_t *obj = lv_event_get_current_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);

    if (obj == NULL || layer == NULL) {
        return;
    }

    if (lv_obj_has_class(obj, MY_CLASS_DOT)) {
        spectrum_draw_dot(obj, layer);
    } else if (lv_obj_has_class(obj, MY_CLASS_BEAM)) {
        spectrum_draw_beam(obj, layer);
    } else if (lv_obj_has_class(obj, MY_CLASS_RIBBON)) {
        spectrum_draw_ribbon(obj, layer);
    } else if (lv_obj_has_class(obj, MY_CLASS_GLOW)) {
        spectrum_draw_glow(obj, layer);
    } else if (lv_obj_has_class(obj, MY_CLASS_WAVE)) {
        spectrum_draw_wave(obj, layer);
    }
}

/*----------------- 点阵频谱（逐行对照 RH31P renderDotMatrix 源码移植）-----------------*/
/* 源码 renderDotMatrix() 177~266（screenEffects.ts）：
 *  纯黑底；silent 时一行 45 点后 return；否则 45 列 × 31 行点阵（bottom=.958h、
 *  stepX=.96w/44、stepY=.0265h）。每列 nx=b/44，band=bandAt(nx)（线性插值），
 *  flutter=.94+.06*sin(t*1.6+b*.5)（数据不变也呼吸），level=clamp01(band*flutter)，
 *  activeRows=max(1,round(level*31*1.1))（下限 1 留底点，1.1 headroom）；暗金强调柱
 *  b∈{23,29,32} 且 level>.25；每列一条按柱高重锚的竖向渐变，柱顶补 2 个近黑余晖点。
 *
 * 平台映射（图元在 ~500 硬上限内）：
 *  - 不逐点 fill（源码 ~1400 点）：每列 1 条竖直渐变（45 条）铺满，再用 44 竖缝 + 30 横缝
 *    纯黑 rect 压出点阵缝隙（黑压黑无副作用）。
 *  - 源码 alpha 叠黑底，c*α 预乘进常量（DOT_GRAD_* 等已是乘积色、不透明）→ 不触发混合。
 *  - LV_GRADIENT_MAX_STOPS=4：金色 5 色标裁成 4 个（砍 .5 中点）。
 *  - 10px 矮点圆角/`shadowBlur=4glow` 收益极小，略去。 */
#define DOT_COLUMNS      45
#define DOT_ROWS         31
#define DOT_IDLE_COLOR   0x050D12u  /* rgba(6,14,20,.9) 叠黑预乘 */
#define DOT_SILENT_COLOR 0x15353Bu  /* rgba(22,56,62,.95) 叠黑预乘 */
#define DOT_FLUTTER_PERIOD_MS 3927U /* sin(t*1.6) 周期 2π/1.6 ≈ 3.927s，取模防长时间浮点漂移 */

typedef struct {
    float pos;
    uint32_t color;     /* 源码 rgba() 颜色×alpha 预乘后的不透明色 */
} spec_dot_stop_t;

/* 普通柱 3 色标：rgba(2,8,16,.80) / rgba(18,46,52,.95) / rgba(14,37,41,.95) */
static const spec_dot_stop_t DOT_GRAD_NORMAL[3] = {
    { 0.00f, 0x02060D },    /* (2,6,13)  */
    { 0.45f, 0x112C31 },    /* (17,44,49) 规格实测柱峰色 rgb(18,46,52) */
    { 1.00f, 0x0D2327 },    /* (13,35,39) */
};

/* 金色柱 4 色标（源码 5 个，砍 .5 中点）：
 * rgba(2,7,14,.80) / rgba(10,28,38,.90) / rgba(56,51,7,.95) / rgba(14,37,41,.95) */
static const spec_dot_stop_t DOT_GRAD_GOLD[4] = {
    { 0.00f, 0x02060B },    /* (2,6,11)   */
    { 0.24f, 0x091922 },    /* (9,25,34)  */
    { 0.78f, 0x353007 },    /* (53,48,7) 暗金峰值，只染中段 */
    { 1.00f, 0x0D2327 },    /* (13,35,39) */
};

/* 一条竖向渐变柱（色标全部不透明）。 */
static void spec_dot_column(lv_layer_t *layer, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                            const spec_dot_stop_t *g, uint8_t n)
{
    lv_grad_stop_t st[LV_GRADIENT_MAX_STOPS];

    for (uint8_t i = 0; i < n; i++) {
        st[i].color = lv_color_hex(g[i].color);
        st[i].opa = LV_OPA_COVER;
        st[i].frac = (uint8_t)(g[i].pos * 255.0f + 0.5f);
    }
    spec_vgrad_stops(layer, x0, y0, x1, y1, st, n);
}

static void spectrum_draw_dot(lv_obj_t *obj, lv_layer_t *layer)
{
    lv_spectrum_t *s = (lv_spectrum_t *)obj;
    lv_area_t c;
    int32_t cx[DOT_COLUMNS];
    int32_t y0[DOT_ROWS];
    int32_t grid_x0, grid_x1, grid_y0, grid_y1;
    int32_t half;
    float left, step_x, bottom, step_y;

    lv_obj_get_coords(obj, &c);
    /* ---- 1. fillStyle "#000000"；fillRect 整屏 ---- */
    spec_bar(layer, c.x1, c.y1, c.x2, c.y2, lv_color_black());

    int32_t w = lv_area_get_width(&c);
    int32_t h = lv_area_get_height(&c);

    if (w < DOT_COLUMNS * 2 || h < DOT_ROWS * 2) {
        return;
    }

    /* ---- 几何常量（源码 lines 188~200，按控件尺寸等比缩放）---- */
    left   = (float)c.x1 + (float)w * 0.02f;
    step_x = (float)w * 0.96f / (float)(DOT_COLUMNS - 1);
    bottom = (float)c.y1 + (float)h * 0.958f;
    step_y = (float)h * 0.0265f;

    int32_t dot_w = (int32_t)(step_x * 0.64f + 0.5f);
    int32_t dot_h = (int32_t)(step_y * 0.86f + 0.5f);

    if (dot_w < 2) {
        dot_w = 2;
    }
    if (dot_h < 2) {
        dot_h = 2;
    }
    half = dot_w / 2;

    for (int32_t b = 0; b < DOT_COLUMNS; b++) {
        cx[b] = (int32_t)(left + step_x * (float)b + 0.5f);
    }
    /* y0[r] = 第 r 行（自底向上）点的顶边：centerY = bottom - stepY*(r+.5) */
    for (int32_t r = 0; r < DOT_ROWS; r++) {
        y0[r] = (int32_t)(bottom - step_y * ((float)r + 0.5f) - (float)dot_h * 0.5f + 0.5f);
    }
    grid_x0 = cx[0] - half;
    grid_x1 = cx[DOT_COLUMNS - 1] - half + dot_w - 1;
    grid_y0 = y0[DOT_ROWS - 1];
    grid_y1 = y0[0] + dot_h - 1;

    /* ---- 2. silent：一行 45 个点压在中线，return ---- */
    if (s->silent) {
        int32_t row_top = y0[0];
        int32_t row_bot = y0[0] + dot_h - 1;

        spec_bar(layer, grid_x0, row_top, grid_x1, row_bot, lv_color_hex(DOT_SILENT_COLOR));
        for (int32_t b = 0; b + 1 < DOT_COLUMNS; b++) {
            int32_t gx0 = cx[b] - half + dot_w;
            int32_t gx1 = cx[b + 1] - half - 1;

            if (gx1 >= gx0) {
                spec_bar(layer, gx0, row_top, gx1, row_bot, lv_color_black());
            }
        }
        return;
    }

    /* ---- 3. 45 列：每列 1 条重锚渐变 + 柱顶 2 个余晖点 ---- */
    {
        float t = (float)(lv_tick_get() % DOT_FLUTTER_PERIOD_MS) * 0.001f;
        lv_color_t idle = lv_color_hex(DOT_IDLE_COLOR);

        for (int32_t b = 0; b < DOT_COLUMNS; b++) {
            /* bandAt(frame.bands, nx * bandLimit)，bandLimit=1 */
            int32_t band = spec_level_lerp(s, b * 10000 / (DOT_COLUMNS - 1));
            float flutter = 0.94f + 0.06f * sinf(t * 1.6f + (float)b * 0.5f);
            float level = (float)band / 255.0f * flutter;   /* sensitivity = 1.0 */
            int32_t active;
            int32_t x0, x1;

            /* level ∈ [0,1]（flutter ≤ 1.0，band ≤ 255），clamp01 天然成立 */
            active = (int32_t)(level * (float)DOT_ROWS * 1.1f + 0.5f);
            if (active < 1) {
                active = 1;
            }
            if (active > DOT_ROWS) {
                active = DOT_ROWS;
            }

            x0 = cx[b] - half;
            x1 = x0 + dot_w - 1;

            /* 每列按柱高重锚的渐变：顶端 = 最上方点的顶边，底端 = 基线点底边 */
            if (b == 23 || b == 29 || b == 32) {
                if (level > 0.25f) {
                    spec_dot_column(layer, x0, y0[active - 1], x1, y0[0] + dot_h - 1,
                                    DOT_GRAD_GOLD, 4);
                } else {
                    spec_dot_column(layer, x0, y0[active - 1], x1, y0[0] + dot_h - 1,
                                    DOT_GRAD_NORMAL, 3);
                }
            } else {
                spec_dot_column(layer, x0, y0[active - 1], x1, y0[0] + dot_h - 1,
                                DOT_GRAD_NORMAL, 3);
            }

            /* 柱顶上方至多 2 个近黑余晖点（rgba(6,14,20,.9)），避免硬截断 */
            for (int32_t r = active; r < active + 2 && r < DOT_ROWS; r++) {
                spec_bar(layer, x0, y0[r], x1, y0[r] + dot_h - 1, idle);
            }
        }
    }

    /* ---- 4. 黑缝切点阵：先把整片渐变铺出来，再压 44 竖缝 + 30 横缝 ---- */
    for (int32_t b = 0; b + 1 < DOT_COLUMNS; b++) {
        int32_t gx0 = cx[b] - half + dot_w;
        int32_t gx1 = cx[b + 1] - half - 1;

        if (gx1 >= gx0) {
            spec_bar(layer, gx0, grid_y0, gx1, grid_y1, lv_color_black());
        }
    }
    /* 行距 stepY 12.72 > 点高 10.94，缝宽 ~1.8px；取整后为 0 的缝跳过 */
    for (int32_t r = 0; r + 1 < DOT_ROWS; r++) {
        int32_t gy0 = y0[r + 1] + dot_h;
        int32_t gy1 = y0[r] - 1;

        if (gy1 >= gy0) {
            spec_bar(layer, grid_x0, gy0, grid_x1, gy1, lv_color_black());
        }
    }
}

/*----------------- 声浪光柱（逐行对照 RH31P renderWaveBeam 源码移植）-----------------*/
/* 源码 renderWaveBeam() 268~357（screenEffects.ts）：
 *  纯黑底 → 基线 y=.517h（rgba(90,232,242,.55)、shadowBlur=4*glow）→ silent 时 return →
 *  青色环境径向光（0.58w,centerY 起，峰值 .06*glow）→ 150 根胶囊柱 → 脊柱折线。
 *  每柱：stepX=w/150，barWidth=max(2.2,stepX*.42)；nx=i/149；x=stepX*(i+.5)，
 *  center=centerY+sin(nx*pi*1.05+t*.5+.4)*h*.008；level=bandAt(nx)（线性插值）；
 *  flutter=.9+.1*((i*1597334677)%1009)/1009；half=level*h*.4*flutter*edgeFade（edgeFade 两端
 *  4% 收拢）；roundRect 上 1.0*half、下 0.85*half（非对称）。柱色是**屏幕锚定**竖向渐变
 *  （最亮在中线 → 全宽高光带）。脊柱穿过全部柱心（含跳过柱），横向 4 色标。
 *
 * 平台映射（图元预算 960x430 ≈ 426/帧）：
 *  - 柱数按宽度等比缩放：bars=max(8, w*150/1280)（960→112 根）。
 *  - 屏幕锚定渐变：每柱用自适应 2~4 色标精确复刻该段剖面（插 0.28/0.5/0.72 拐点，超 4 个
 *    删间距最小者，平均 alpha 误差 <0.7%）；radius=barW/2 走 GPU roundgrad 成胶囊。
 *    每渐变矩形挂 1KB CLUT，112 根≈115KB，与 GLOW 同量级可承受。
 *  - 径向环境光/柱模糊/脊柱辉光均用同心渐变或加宽低 alpha 矩形/折线近似（无径向/模糊硬件）。 */
#define BEAM_BARS_PER_1280  150     /* 规格 1280 宽 150 根，按控件宽度等比缩放 */
#define BEAM_SPINE_STEP      3      /* 脊柱每 N 根柱取一个折线点（112 -> 38 点） */
#define BEAM_AMB_RINGS       6      /* 环境径向光同心圈数 */
#define BEAM_SENSITIVITY     1.0f   /* ScreenRenderParams.sensitivity 默认 1.0（控件未暴露） */
#define BEAM_CENTER_Q        517    /* centerY = height * 0.517 */
#define BEAM_PI              3.14159265f
#define BEAM_SPINE_MAX       72     /* 脊柱折线点上限 */

/* 屏幕锚定色标（pos 为屏幕纵向比例 0..1；alpha 为千分值 0..1000） */
typedef struct {
    float pos;
    uint32_t color;
    int32_t alpha;
} spec_beam_stop_t;

static const spec_beam_stop_t BEAM_GRAD[5] = {
    { 0.00f, 0x28DCEB,   0 },   /* rgba( 40,220,235, 0) */
    { 0.28f, 0x46EBF5, 550 },   /* rgba( 70,235,245, .55) */
    { 0.50f, 0x96FCFF, 980 },   /* rgba(150,252,255, .98) */
    { 0.72f, 0x46EBF5, 550 },   /* rgba( 70,235,245, .55) */
    { 1.00f, 0x28DCEB,   0 },   /* rgba( 40,220,235, 0) */
};
static const spec_beam_stop_t BEAM_SPINE_GRAD[4] = {
    { 0.00f, 0x46EBF5,  80 },   /* rgba( 70,235,245, .08) */
    { 0.45f, 0xBEFFFF, 900 },   /* rgba(190,255,255, .90) */
    { 0.80f, 0x78F5FA, 550 },   /* rgba(120,245,250, .55) */
    { 1.00f, 0x46EBF5, 200 },   /* rgba( 70,235,245, .20) */
};

/* 在屏幕纵向比例 f(0..1) 处采样 BEAM_GRAD（颜色与 alpha 均线性插值） */
static void spec_beam_grad_at(float f, lv_color_t *col, int32_t *alpha)
{
    int32_t t;

    if (f <= BEAM_GRAD[0].pos) {
        *col = lv_color_hex(BEAM_GRAD[0].color);
        *alpha = BEAM_GRAD[0].alpha;
        return;
    }
    if (f >= BEAM_GRAD[4].pos) {
        *col = lv_color_hex(BEAM_GRAD[4].color);
        *alpha = BEAM_GRAD[4].alpha;
        return;
    }
    for (int32_t i = 0; i < 4; i++) {
        if (f <= BEAM_GRAD[i + 1].pos) {
            float span = BEAM_GRAD[i + 1].pos - BEAM_GRAD[i].pos;

            t = span > 0.0f ? (int32_t)((f - BEAM_GRAD[i].pos) * 255.0f / span) : 255;
            *col = spec_lerp_color(BEAM_GRAD[i].color, BEAM_GRAD[i + 1].color, t);
            *alpha = BEAM_GRAD[i].alpha
                     + (BEAM_GRAD[i + 1].alpha - BEAM_GRAD[i].alpha) * t / 255;
            return;
        }
    }
}

/* 在 [f0,f1] 横向区间采样 BEAM_SPINE_GRAD */
static void spec_beam_spine_at(float f, lv_color_t *col, int32_t *alpha)
{
    int32_t t;

    if (f <= BEAM_SPINE_GRAD[0].pos) {
        *col = lv_color_hex(BEAM_SPINE_GRAD[0].color);
        *alpha = BEAM_SPINE_GRAD[0].alpha;
        return;
    }
    for (int32_t i = 0; i < 3; i++) {
        if (f <= BEAM_SPINE_GRAD[i + 1].pos) {
            float span = BEAM_SPINE_GRAD[i + 1].pos - BEAM_SPINE_GRAD[i].pos;

            t = span > 0.0f ? (int32_t)((f - BEAM_SPINE_GRAD[i].pos) * 255.0f / span) : 255;
            *col = spec_lerp_color(BEAM_SPINE_GRAD[i].color, BEAM_SPINE_GRAD[i + 1].color, t);
            *alpha = BEAM_SPINE_GRAD[i].alpha
                     + (BEAM_SPINE_GRAD[i + 1].alpha - BEAM_SPINE_GRAD[i].alpha) * t / 255;
            return;
        }
    }
    *col = lv_color_hex(BEAM_SPINE_GRAD[3].color);
    *alpha = BEAM_SPINE_GRAD[3].alpha;
}

/* 为一根柱生成 2~4 档竖直线性渐变色标：把 BEAM_GRAD 裁剪到 [ft,fb] 屏幕区间。
 * 返回实际色标数（>=2，可直接喂给 LVGL 竖向渐变）。 */
static uint8_t spec_beam_bar_stops(float ft, float fb, lv_grad_stop_t st[4])
{
    static const float KINK[3] = { 0.28f, 0.50f, 0.72f };
    float knots[6];
    int32_t n = 0;
    float span = fb - ft;
    int32_t last;

    if (span < 1e-3f) {
        span = 1e-3f;
        fb = ft + span;         /* 极矮柱：给一个极小跨度，避免除 0（视觉上单一颜色） */
    }

    knots[n++] = ft;
    for (int32_t i = 0; i < 3; i++) {
        if (KINK[i] > ft + 0.004f && KINK[i] < fb - 0.004f) {
            knots[n++] = KINK[i];
        }
    }
    knots[n++] = fb;

    /* 超过 4 个色标：反复删掉间距最小的内部拐点 */
    while (n > 4) {
        int32_t bi = 1;
        float bd = 1e9f;

        for (int32_t j = 1; j < n - 1; j++) {
            float d = LV_MIN(knots[j] - knots[j - 1], knots[j + 1] - knots[j]);

            if (d < bd) {
                bd = d;
                bi = j;
            }
        }
        for (int32_t j = bi; j < n - 1; j++) {
            knots[j] = knots[j + 1];
        }
        n--;
    }

    last = 0;
    for (int32_t i = 0; i < n; i++) {
        lv_color_t col;
        int32_t a;
        int32_t fr = (int32_t)((knots[i] - ft) / span * 255.0f + 0.5f);

        spec_beam_grad_at(knots[i], &col, &a);
        if (fr < last) {
            fr = last;
        }
        if (fr > 255) {
            fr = 255;
        }
        st[i].color = col;
        st[i].opa = spec_alpha(a);
        st[i].frac = (uint8_t)fr;
        last = fr;
    }
    return (uint8_t)n;
}

/* 竖向渐变的圆角柱（radius=barW/2 → 胶囊）。 */
static void spec_beam_bar(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                          int32_t radius, const lv_grad_stop_t *st, uint8_t n)
{
    lv_draw_rect_dsc_t dsc;
    lv_area_t a;

    a.x1 = x1;
    a.y1 = y1;
    a.x2 = x2;
    a.y2 = y2;

    lv_draw_rect_dsc_init(&dsc);
    dsc.base.layer = layer;
    dsc.radius = radius;
    dsc.border_width = 0;
    dsc.bg_opa = LV_OPA_COVER;
    dsc.bg_color = st[n - 1].color;
    dsc.bg_grad.dir = LV_GRAD_DIR_VER;
    dsc.bg_grad.stops_count = n;
    for (uint8_t i = 0; i < n; i++) {
        dsc.bg_grad.stops[i] = st[i];
    }
    lv_draw_rect(layer, &dsc, &a);
}

static void spectrum_draw_beam(lv_obj_t *obj, lv_layer_t *layer)
{
    lv_spectrum_t *s = (lv_spectrum_t *)obj;
    lv_area_t c;
    lv_point_precise_t spine[BEAM_SPINE_MAX];
    uint32_t now = lv_tick_get();

    lv_obj_get_coords(obj, &c);

    /* ---- 1. fillRect 纯黑 #000000 ---- */
    spec_bar(layer, c.x1, c.y1, c.x2, c.y2, lv_color_black());

    int32_t w = lv_area_get_width(&c);
    int32_t h = lv_area_get_height(&c);
    int32_t center_y = c.y1 + h * BEAM_CENTER_Q / 1000;
    lv_opa_t g = s->glow;
    float gf = (float)g / 255.0f;

    /* ---- 2. 水平基线：shadowBlur=4g 的模糊层 + 1.6px@.55 本体 ---- */
    if (g > 5) {
        lv_opa_t halo = spec_alpha((int32_t)(2 * 57 * gf));   /* .225*255≈57，两行分摊 */

        spec_rect_opa(layer, c.x1, center_y - 1, c.x2, center_y - 1, lv_color_hex(0x46EBF5), halo);
        spec_rect_opa(layer, c.x1, center_y + 1, c.x2, center_y + 1, lv_color_hex(0x46EBF5), halo);
    }
    /* lineWidth 1.6 压在一行上：覆盖率 ~1.0，alpha 仍取 .55（视觉上与参考一致） */
    spec_rect_opa(layer, c.x1, center_y, c.x2, center_y, lv_color_hex(0x5AE8F2), spec_alpha(550));

    /* ---- 3. if (params.silent) return ---- */
    if (s->silent) {
        return;
    }

    if (w <= 8 || h <= 8) {
        return;
    }

    /* ---- 4. 青色环境径向光（同心竖向渐变圈，增量反解）---- */
    {
        int32_t cx = c.x1 + w * 58 / 100;
        int32_t r = w * 42 / 100;
        float peak = 0.06f * (gf < 1.0f ? gf : 1.0f);

        if (peak > 0.002f && r > 2) {
            for (int32_t i = BEAM_AMB_RINGS - 1; i >= 0; i--) {
                float f_i = (float)(i + 1) / BEAM_AMB_RINGS;
                float f_n = (float)(i + 2) / BEAM_AMB_RINGS;
                float t_i = peak * (1.0f - f_i);
                float t_n = f_n >= 1.0f ? 0.0f : peak * (1.0f - f_n);
                int32_t rl = r * (i + 1) / BEAM_AMB_RINGS;
                lv_opa_t opa;
                lv_grad_stop_t st[2];

                if (rl < 1 || t_i <= t_n) {
                    continue;
                }
                opa = (lv_opa_t)((t_i - t_n) / (1.0f - t_n) * 255.0f + 0.5f);
                if (opa <= LV_OPA_TRANSP) {
                    continue;
                }
                st[0].color = lv_color_hex(0x0A788C);   /* rgba(10,120,140) */
                st[0].opa = LV_OPA_TRANSP;
                st[0].frac = 0;
                st[1].color = st[0].color;
                st[1].opa = opa;
                st[1].frac = 128;
                spec_vgrad_stops(layer, cx - rl, center_y - rl, cx + rl, center_y, st, 2);
                st[0].opa = opa;
                st[0].frac = 0;
                st[1].opa = LV_OPA_TRANSP;
                st[1].frac = 128;
                spec_vgrad_stops(layer, cx - rl, center_y, cx + rl, center_y + rl, st, 2);
            }
        }
    }

    /* ---- 5. 光柱 + 收集柱心 ---- */
    {
        int32_t bars = w * BEAM_BARS_PER_1280 / 1280;

        if (bars < 8) {
            bars = 8;
        }
        if (bars > 200) {
            bars = 200;
        }

        float step_x = (float)w / (float)bars;
        int32_t bar_w = (int32_t)(step_x * 0.42f + 0.5f);
        int32_t radius = bar_w / 2;
        int32_t spine_n = 0;
        int32_t last_i = bars - 1;
        float phase = (float)(now % 12566U) * 0.0005f;   /* t*.5，t = now/1000；12566ms ≈ 2π/0.0005 */
        int32_t halo_e = g > 5 ? (int32_t)(3.5f * gf + 0.5f) : 0;

        if (bar_w < 1) {
            bar_w = 1;
        }
        if (radius < 1) {
            radius = 1;
        }

        for (int32_t i = 0; i < bars; i++) {
            float nx = (float)i / (float)(bars - 1);
            int32_t x = c.x1 + (int32_t)(step_x * ((float)i + 0.5f) + 0.5f);
            float ang = nx * BEAM_PI * 1.05f + phase + 0.4f;
            int32_t center = (int32_t)((float)center_y + sinf(ang) * (float)h * 0.008f + 0.5f);
            int32_t level = spec_level_lerp(s, i * 10000 / (bars - 1));

            /* 柱心：所有柱都进脊柱（含被跳过的） */
            if ((i % BEAM_SPINE_STEP == 0 || i == last_i) && spine_n < BEAM_SPINE_MAX) {
                spine[spine_n].x = x;
                spine[spine_n].y = center;
                spine_n++;
            }

            if (level * 1000 / 255 <= 2) {
                continue;
            }

            {
                float fade = spec_smoothstep(0.0f, 0.04f, nx)
                             * (1.0f - spec_smoothstep(0.96f, 1.0f, nx));
                /* flutter = .9 + .1*((i*1597334677)%1009)/1009；1597334677%1009==903，
                 * 用 uint32 溢出回绕会得到不同序列，但 (i*903)%1009 与之精确等价。 */
                int32_t flutter = 900 + (int32_t)(((uint32_t)i * 903U % 1009U) * 100U / 1009U);
                float half = (float)level / 255.0f * BEAM_SENSITIVITY * (float)h * 0.4f
                             * ((float)flutter / 1000.0f) * fade;
                int32_t top, bottom;
                float topf, botf;

                if (half < 0.5f) {
                    continue;
                }
                top = center - (int32_t)half;
                bottom = center + (int32_t)(half * 0.85f);
                if (bottom <= top) {
                    continue;
                }
                topf = (float)(top - c.y1) / (float)h;
                botf = (float)(bottom - c.y1) / (float)h;

                /* shadowBlur≈3.5g：两圈外扩低 alpha 近似胶囊高斯弥散 */
                if (halo_e > 0) {
                    int32_t bx0 = x - bar_w / 2;
                    int32_t bx1 = bx0 + bar_w - 1;

                    spec_rect_opa(layer, bx0 - halo_e, top - halo_e,
                                  bx1 + halo_e, bottom + halo_e, lv_color_hex(0x46F0FA), 32);
                    spec_rect_opa(layer, bx0 - halo_e / 2, top - halo_e / 2,
                                  bx1 + halo_e / 2, bottom + halo_e / 2, lv_color_hex(0x46F0FA), 60);
                }

                {
                    lv_grad_stop_t st[4];
                    uint8_t n = spec_beam_bar_stops(topf, botf, st);

                    spec_beam_bar(layer, x - bar_w / 2, top,
                                  x - bar_w / 2 + bar_w - 1, bottom, radius, st, n);
                }
            }
        }

        /* ---- 6. 脊柱折线：横向渐变 + 10g 辉光 ---- */
        for (int32_t k = 0; k + 1 < spine_n; k++) {
            float f = (((float)spine[k].x + (float)spine[k + 1].x) * 0.5f - (float)c.x1) / (float)w;
            lv_color_t col;
            int32_t alpha;
            lv_draw_line_dsc_t dsc;

            if (f < 0.0f) {
                f = 0.0f;
            }
            if (f > 1.0f) {
                f = 1.0f;
            }
            spec_beam_spine_at(f, &col, &alpha);

            if (g > 5) {
                /* shadowBlur≈10g：一条加宽低 alpha 的折线垫底 */
                lv_draw_line_dsc_init(&dsc);
                dsc.base.layer = layer;
                dsc.color = lv_color_hex(0x78FAFF);
                dsc.width = 7;
                dsc.opa = spec_alpha((int32_t)(70 * gf));
                dsc.round_start = 1;
                dsc.round_end = 1;
                dsc.p1 = spine[k];
                dsc.p2 = spine[k + 1];
                lv_draw_line(layer, &dsc);
            }

            lv_draw_line_dsc_init(&dsc);
            dsc.base.layer = layer;
            dsc.color = col;
            dsc.width = 1;              /* 源码 lineWidth 1.1 → 1px 全 alpha 近似 */
            dsc.opa = spec_alpha(alpha);
            dsc.p1 = spine[k];
            dsc.p2 = spine[k + 1];
            lv_draw_line(layer, &dsc);
        }
    }
}

/*----------------- 流光声带（逐行对照 RH31P renderRibbonWave 源码移植）-----------------*/
/* 源码 renderRibbonWave() 359~421（screenEffects.ts）：
 *  纯黑底 → 半径 0.46w 的暗红径向环境光 → "lighter" 叠加下画 6 条丝线。
 *  每条：phase=(line-2.5)*.48、offset=(line-2.5)*h*.007、centerY=.552h；
 *  amp=(h*.048+bass*h*.07+level*h*.022)*sensitivity*(.82+.18*sin(t*.6+line*.9))；
 *  y = centerY+offset + (sin(nx*pi*1.65+phase+t*.26)+.5*sin(nx*pi*.8-t*.18+phase*.6))*amp*gate，
 *  gate=smoothstep(0,.035,nx)*(1-smoothstep(.965,1,nx)) 两端收拢到中线；
 *  水平 5 色标渐变（左红→品红→右紫罗兰，带 alpha），shadowBlur=5*glow。无 silent 分支。
 *
 * 平台映射：
 *  - 沿长度渐变：本体**逐点着色**（每段 2 点、色取段中点，等效连续渐变）；2 点段走 p1/p2
 *    直连省 malloc。
 *  - "lighter" 叠加：JLGPU 固定 SRC_OVER，用丝线自身的半透明 alpha 在交叉处自然叠亮近似。
 *  - shadowBlur：加宽半透明折线铺光晕（宽 +14px / 中 +4px）；光晕色按段色提亮、仅最左端
 *    混红（spec_ribbon_halo_color）。
 *  - 径向环境光：同心竖向渐变矩形（增量反解），中心 alpha ~6%，上下各半环。
 *  - 图元预算：本体 49 点×6 + 中光晕 13 点×6 + 宽光晕 7 点×6 + 环境 20 + 底色 1 ≈ 417/帧。 */
#define RIBBON_LINES        6       /* 丝线数 */
/* 采样点数直接决定每帧图元数（折线按"每对相邻点一个图元"展开），详见 RIBBON_NX 注释。 */
#define RIBBON_PTS          49      /* 本体折线采样点数（非均匀：左门控 12 + 中段 30 + 右门控 9） */
#define RIBBON_HALO_PTS     13      /* 中光晕折线采样点数（均匀，模糊带粗采样看不出） */
#define RIBBON_WIDE_PTS     7       /* 宽光晕折线采样点数（均匀，更粗） */
#define RIBBON_HALO_PX      4       /* 中光晕加宽量（相对本体的额外像素） */
#define RIBBON_WIDE_PX      14      /* 宽光晕加宽量 */
#define RIBBON_HALO_A       0.66f   /* 中光晕 alpha 系数（乘 glow^2；0.66 让均值≈3.0 对齐 Canvas 参考） */
#define RIBBON_WIDE_A       0.27f   /* 宽光晕 alpha 系数（乘 glow^2） */
#define RIBBON_HALO_GAIN    1.22f   /* 光晕色相对段色的提亮系数 */
#define RIBBON_HALO_REDW    0.50f   /* 最左端光晕混入红 0xDC2850 的比例（渐减到 0，见 spec_ribbon_halo_color） */
#define RIBBON_SENSITIVITY  1.0f    /* ScreenRenderParams.sensitivity 默认 1.0（控件未暴露） */
#define RIBBON_CENTER_Q     552     /* centerY = height * 0.552 */
#define RIBBON_AMB_RINGS    10      /* 环境光同心圈数（上下各一半） */

/* 本体非均匀采样：左门控区[0,0.045] 12 点、中段 30 点（步距 ~41px，渐变过渡细腻）、
 * 右门控区[0.97,1] 9 点，共 49 点。两端加密让 smoothstep 门控有足够采样点避免折角；
 * 中段加密让红→紫渐变几乎没有段痕（本体逐点着色，见 spec_ribbon_polyline）。 */
static const float RIBBON_NX[RIBBON_PTS] = {
    0.00000f, 0.00409f, 0.00818f, 0.01227f, 0.01636f, 0.02045f,
    0.02455f, 0.02864f, 0.03273f, 0.03682f, 0.04091f, 0.04500f,
    0.07690f, 0.10879f, 0.14069f, 0.17259f, 0.20448f, 0.23638f,
    0.26828f, 0.30017f, 0.33207f, 0.36397f, 0.39586f, 0.42776f,
    0.45966f, 0.49155f, 0.52345f, 0.55534f, 0.58724f, 0.61914f,
    0.65103f, 0.68293f, 0.71483f, 0.74672f, 0.77862f, 0.81052f,
    0.84241f, 0.87431f, 0.90621f, 0.93810f, 0.97000f, 0.97375f,
    0.97750f, 0.98125f, 0.98500f, 0.98875f, 0.99250f, 0.99625f,
    1.00000f,
};
#define RIBBON_PI           3.14159265f

/* 平滑阶跃（源码 smoothstep）：用于两条丝线端部的收拢门控 */
static float spec_smoothstep(float edge0, float edge1, float x)
{
    float t = (x - edge0) / (edge1 - edge0);

    if (t < 0.0f) {
        t = 0.0f;
    }
    if (t > 1.0f) {
        t = 1.0f;
    }
    return t * t * (3.0f - 2.0f * t);
}

/* 源码 rgba() 的 alpha 千分值 -> LVGL opa */
static lv_opa_t spec_alpha(int32_t milli)
{
    if (milli <= 0) {
        return LV_OPA_TRANSP;
    }
    if (milli >= 1000) {
        return LV_OPA_COVER;
    }
    return (lv_opa_t)((milli * 255 + 500) / 1000);
}

/* 线性插值混色（t: 0..255，0->c0，255->c1）。
 * lv_color_mix(c1, c0, t) 的首参权重是 t。 */
static lv_color_t spec_lerp_color(uint32_t c0, uint32_t c1, int32_t t)
{
    if (t <= 0) {
        return lv_color_hex(c0);
    }
    if (t >= 255) {
        return lv_color_hex(c1);
    }
    return lv_color_mix(lv_color_hex(c1), lv_color_hex(c0), (lv_opa_t)t);
}

/* 竖向/横向多色标渐变（2~4 色标，JLGPU 线性渐变路径） */
static void spec_vgrad_stops(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                             const lv_grad_stop_t *stops, uint8_t n)
{
    lv_draw_rect_dsc_t dsc;
    lv_area_t a;

    if (x2 < x1) {
        int32_t t = x1;
        x1 = x2;
        x2 = t;
    }
    if (y2 < y1) {
        int32_t t = y1;
        y1 = y2;
        y2 = t;
    }
    a.x1 = x1;
    a.y1 = y1;
    a.x2 = x2;
    a.y2 = y2;

    lv_draw_rect_dsc_init(&dsc);
    dsc.base.layer = layer;
    dsc.radius = 0;
    dsc.border_width = 0;
    dsc.bg_opa = LV_OPA_COVER;
    dsc.bg_color = stops[0].color;
    dsc.bg_grad.dir = LV_GRAD_DIR_VER;
    dsc.bg_grad.stops_count = n;
    for (uint8_t i = 0; i < n; i++) {
        dsc.bg_grad.stops[i] = stops[i];
    }
    lv_draw_rect(layer, &dsc, &a);
}

/* 水平渐变的 5 个色标（源码 createLinearGradient(0,0,w,0) 的 stop） */
typedef struct {
    float pos;          /* 0..1 横向位置 */
    uint32_t color;
    float alpha;        /* 源码 alpha 0..1 */
} spec_ribbon_stop_t;

static const spec_ribbon_stop_t RIBBON_GRAD[5] = {
    { 0.00f, 0xDC263E, 0.55f },     /* rgba(220,  38,  62, .55) 红 */
    { 0.25f, 0xE12D4B, 0.95f },     /* rgba(225,  45,  75, .95) 绯红 */
    { 0.55f, 0xC82864, 0.85f },     /* rgba(200,  40, 100, .85) 品红 */
    { 0.78f, 0x7D2DA0, 0.60f },     /* rgba(125,  45, 160, .60) 紫 */
    { 1.00f, 0x552DB9, 0.40f },     /* rgba( 85,  45, 185, .40) 蓝紫 */
};

/* 水平渐变采样：f 为 0..1 横向位置，返回颜色与 alpha(0..1) */
static void spec_ribbon_grad(float f, lv_color_t *col, float *alpha)
{
    int32_t t;

    if (f <= RIBBON_GRAD[0].pos) {
        *col = lv_color_hex(RIBBON_GRAD[0].color);
        *alpha = RIBBON_GRAD[0].alpha;
        return;
    }
    if (f >= RIBBON_GRAD[4].pos) {
        *col = lv_color_hex(RIBBON_GRAD[4].color);
        *alpha = RIBBON_GRAD[4].alpha;
        return;
    }
    for (int32_t i = 0; i < 4; i++) {
        if (f <= RIBBON_GRAD[i + 1].pos) {
            float span = RIBBON_GRAD[i + 1].pos - RIBBON_GRAD[i].pos;

            t = span > 0.0f ? (int32_t)((f - RIBBON_GRAD[i].pos) * 255.0f / span) : 255;
            *col = spec_lerp_color(RIBBON_GRAD[i].color, RIBBON_GRAD[i + 1].color, t);
            *alpha = RIBBON_GRAD[i].alpha
                     + (RIBBON_GRAD[i + 1].alpha - RIBBON_GRAD[i].alpha) * (float)t / 255.0f;
            return;
        }
    }
}

/* 环境光 alpha(0..1) 随半径比例 f(0..1)：源码 0 -> .07、50% -> .03、100% -> 0 */
static float spec_ribbon_amb_alpha(float f)
{
    if (f <= 0.5f) {
        return 0.07f - 0.04f * f / 0.5f;
    }
    return 0.03f - 0.03f * (f - 0.5f) / 0.5f;
}

/* 环境光颜色随半径比例 f 从 (140,18,45) 过渡到 (80,10,55)，再淡向黑 */
static lv_color_t spec_ribbon_amb_color(float f)
{
    if (f <= 0.5f) {
        return spec_lerp_color(0x8C122D, 0x500A37, (int32_t)(f * 510.0f));
    }
    return spec_lerp_color(0x500A37, 0x000000, (int32_t)((f - 0.5f) * 510.0f));
}

/* 径向环境光的同心层近似：环 i 半径 rl=r*(i+1)/N，每环的 alpha 增量按
 * (t_i - t_next)/(1 - t_next) 反解，叠加后任意半径处的合成值等于源码色标。
 * 圆形拆成上下两个半环（各用一条竖向渐变近似径向的垂直剖面）。 */
static void spec_ribbon_ambient(lv_layer_t *layer, const lv_area_t *c, int32_t w, int32_t h, lv_opa_t g)
{
    int32_t cx = c->x1 + w * 56 / 100;
    int32_t cy = c->y1 + h * RIBBON_CENTER_Q / 1000;
    int32_t r = w * 46 / 100;

    if (g == LV_OPA_TRANSP || r < 2) {
        return;
    }
    for (int32_t i = RIBBON_AMB_RINGS - 1; i >= 0; i--) {
        float f_i = (float)(i + 1) / RIBBON_AMB_RINGS;
        float f_n = (float)(i + 2) / RIBBON_AMB_RINGS;
        int32_t rl = r * (i + 1) / RIBBON_AMB_RINGS;
        float a_i, a_n;
        lv_opa_t opa;
        lv_color_t col;
        lv_grad_stop_t st[2];

        if (rl < 1) {
            continue;
        }
        a_i = spec_ribbon_amb_alpha(f_i);
        a_n = f_n > 1.0f ? 0.0f : spec_ribbon_amb_alpha(f_n);
        if (a_i <= a_n) {
            continue;
        }
        opa = (lv_opa_t)((a_i - a_n) / (1.0f - a_n) * (float)g);
        if (opa <= LV_OPA_TRANSP) {
            continue;
        }
        col = spec_ribbon_amb_color(f_i);

        /* 上半：从环外沿(透明)向中心淡入 */
        st[0].color = col;
        st[0].opa = LV_OPA_TRANSP;
        st[0].frac = 0;
        st[1].color = col;
        st[1].opa = opa;
        st[1].frac = 255;
        spec_vgrad_stops(layer, cx - rl, cy - rl, cx + rl, cy, st, 2);

        /* 下半：从中心淡出到环外沿 */
        st[0].opa = opa;
        st[0].frac = 0;
        st[1].opa = LV_OPA_TRANSP;
        st[1].frac = 255;
        spec_vgrad_stops(layer, cx - rl, cy, cx + rl, cy + rl, st, 2);
    }
}

/* 在 RGB888 空间取横向渐变 f 处的分量（供光晕提亮用；lv_color_t 是 RGB565，
 * 直接乘会把 5/6bit 通道算错，所以这里从 RIBBON_GRAD 的 hex 重新插值）。 */
static void spec_ribbon_grad_888(float f, int32_t *r, int32_t *g, int32_t *b)
{
    int32_t a, c, t;

    f = LV_CLAMP(0.0f, f, 1.0f);
    if (f <= RIBBON_GRAD[0].pos) {
        a = 0;
        c = 0;
        t = 0;
    } else if (f >= RIBBON_GRAD[4].pos) {
        a = 4;
        c = 4;
        t = 0;
    } else {
        a = 0;
        while (a < 3 && f > RIBBON_GRAD[a + 1].pos) {
            a++;
        }
        c = a + 1;
        {
            float span = RIBBON_GRAD[c].pos - RIBBON_GRAD[a].pos;
            t = span > 0.0f ? (int32_t)((f - RIBBON_GRAD[a].pos) * 255.0f / span + 0.5f) : 0;
        }
    }
    {
        uint32_t ca = RIBBON_GRAD[a].color;
        uint32_t cc = RIBBON_GRAD[c].color;
        int32_t r0 = (ca >> 16) & 0xFF, g0 = (ca >> 8) & 0xFF, b0 = ca & 0xFF;
        int32_t r1 = (cc >> 16) & 0xFF, g1 = (cc >> 8) & 0xFF, b1 = cc & 0xFF;

        *r = r0 + (r1 - r0) * t / 255;
        *g = g0 + (g1 - g0) * t / 255;
        *b = b0 + (b1 - b0) * t / 255;
    }
}

/* 光晕颜色：段色按 RIBBON_HALO_GAIN 提亮；仅最左 20% 混入递减的红 0xDC2850，
 * 让左端保持暖红晕、中段起光晕跟随真实色相（紫段就是紫晕），不再被固定红把过渡搅脏。
 * 在 RGB888 空间算，避免 RGB565 通道位宽问题。f 为段在 0..1 的横向位置。 */
static lv_color_t spec_ribbon_halo_color(float f)
{
    int32_t r, g, b, rr, gg, bb;
    float mixr = f < 0.20f ? RIBBON_HALO_REDW * (1.0f - f / 0.20f) : 0.0f;

    spec_ribbon_grad_888(f, &r, &g, &b);
    rr = LV_MIN(255, (int32_t)(r * RIBBON_HALO_GAIN));
    gg = LV_MIN(255, (int32_t)(g * RIBBON_HALO_GAIN));
    bb = LV_MIN(255, (int32_t)(b * RIBBON_HALO_GAIN));
    if (mixr > 0.0f) {
        rr = (int32_t)(rr * (1.0f - mixr) + 0xDC * mixr);
        gg = (int32_t)(gg * (1.0f - mixr) + 0x28 * mixr);
        bb = (int32_t)(bb * (1.0f - mixr) + 0x50 * mixr);
    }
    return lv_color_make((uint8_t)rr, (uint8_t)gg, (uint8_t)bb);
}

/* 一段折线的描边（分色折线），供光晕/本体复用。
 * 只有 2 点时走 p1/p2 直连（lv_draw_line 对 points==NULL 不 malloc）；
 * 逐点着色每帧有几百个 2 点段，用 p1/p2 省掉每段一次 lv_malloc。 */
static void spec_ribbon_stroke(lv_layer_t *layer, lv_point_precise_t *pts, int32_t n,
                               lv_color_t color, int32_t width, lv_opa_t opa)
{
    lv_draw_line_dsc_t dsc;

    if (n < 2 || opa <= LV_OPA_TRANSP) {
        return;
    }
    lv_draw_line_dsc_init(&dsc);
    dsc.base.layer = layer;
    dsc.color = color;
    dsc.width = width;
    dsc.opa = opa;
    if (n == 2) {
        dsc.p1 = pts[0];
        dsc.p2 = pts[1];
    } else {
        dsc.points = pts;
        dsc.point_cnt = n;
    }
    lv_draw_line(layer, &dsc);
}

/* 一条丝线的一帧：本体逐点着色（每段 2 点、色取段中点，等效沿长度的连续渐变）；
 * 光晕同样逐点着色（粗采样）。先铺宽光晕、中光晕，再铺本体，保证色相最纯的本体压顶。
 * 近似源码 shadowBlur=5*glow 的柔光扩散（JLGPU 无模糊硬件，用加宽折线叠出）。 */
static void spec_ribbon_polyline(lv_layer_t *layer, lv_point_precise_t *pts, int32_t n,
                                 lv_point_precise_t *halo, int32_t hn,
                                 lv_point_precise_t *wide, int32_t wn,
                                 int32_t x0, int32_t w, int32_t width,
                                 lv_opa_t halo_opa, lv_opa_t wide_opa)
{
    /* ---- 宽光晕：逐点着色 ---- */
    if (wide_opa > LV_OPA_TRANSP) {
        for (int32_t k = 0; k + 1 < wn; k++) {
            float f = ((float)(wide[k].x + wide[k + 1].x) * 0.5f - (float)x0) / (float)w;

            spec_ribbon_stroke(layer, &wide[k], 2,
                               spec_ribbon_halo_color(LV_CLAMP(0.0f, f, 1.0f)),
                               width + RIBBON_WIDE_PX, wide_opa);
        }
    }

    /* ---- 中光晕：逐点着色 ---- */
    if (halo_opa > LV_OPA_TRANSP) {
        for (int32_t k = 0; k + 1 < hn; k++) {
            float f = ((float)(halo[k].x + halo[k + 1].x) * 0.5f - (float)x0) / (float)w;

            spec_ribbon_stroke(layer, &halo[k], 2,
                               spec_ribbon_halo_color(LV_CLAMP(0.0f, f, 1.0f)),
                               width + RIBBON_HALO_PX, halo_opa);
        }
    }

    /* ---- 本体：逐点着色（每段 2 点，色取该段中点）---- */
    for (int32_t k = 0; k + 1 < n; k++) {
        float f = ((float)(pts[k].x + pts[k + 1].x) * 0.5f - (float)x0) / (float)w;
        lv_color_t col;
        float alpha;

        spec_ribbon_grad(LV_CLAMP(0.0f, f, 1.0f), &col, &alpha);
        spec_ribbon_stroke(layer, &pts[k], 2, col, width,
                           (lv_opa_t)LV_MIN(255, (int32_t)(alpha * 255.0f + 0.5f)));
    }
}

/* 丝线在 nx(0..1) 处的纵向位置 */
static float spec_ribbon_curve_y(float nx, float phase, float amp, float t, float y0)
{
    float gate = spec_smoothstep(0.0f, 0.035f, nx) * (1.0f - spec_smoothstep(0.965f, 1.0f, nx));

    if (gate <= 0.001f) {
        return y0;      /* 两端 gate→0，曲线收拢到中线 */
    }
    return y0 + (sinf(nx * RIBBON_PI * 1.65f + phase + t * 0.26f)
                 + sinf(nx * RIBBON_PI * 0.8f - t * 0.18f + phase * 0.6f) * 0.5f)
           * amp * gate;
}

static void spectrum_draw_ribbon(lv_obj_t *obj, lv_layer_t *layer)
{
    lv_spectrum_t *s = (lv_spectrum_t *)obj;
    lv_area_t c;
    lv_point_precise_t pts[RIBBON_PTS];
    lv_point_precise_t halo[RIBBON_HALO_PTS];
    lv_point_precise_t wide[RIBBON_WIDE_PTS];
    uint32_t now = lv_tick_get();

    lv_obj_get_coords(obj, &c);

    /* ---- 1. fillRect 纯黑（源码 fillStyle="#000000"，不走控件默认底色） ---- */
    spec_bar(layer, c.x1, c.y1, c.x2, c.y2, lv_color_black());

    int32_t w = lv_area_get_width(&c);
    int32_t h = lv_area_get_height(&c);

    if (w <= 8 || h <= 8) {
        return;
    }

    /* time = frame.time * params.speed（speed 默认 1，控件未暴露）。 */
    float t = (float)(now % 3600000U) / 1000.0f;

    /* 源码只用 bass 与 level 两个标量：bass 取最低 1/4 频段均值，level 取全频段均值，
     * 归一到 0..1。 */
    uint32_t count = s->count ? s->count : 1;
    uint32_t bass_n = count / 4 > 0 ? count / 4 : 1;
    uint32_t bass_sum = 0, level_sum = 0;

    for (uint32_t b = 0; b < bass_n; b++) {
        bass_sum += spectrum_level_at(s, b);
    }
    for (uint32_t b = 0; b < count; b++) {
        level_sum += spectrum_level_at(s, b);
    }
    float bass = (float)bass_sum / ((float)bass_n * 255.0f);
    float level = (float)level_sum / ((float)count * 255.0f);

    float glow = (float)s->glow / 255.0f;           /* 源码 glow = min(1, params.glow) */

    /* ---- 2. 径向环境光 ---- */
    spec_ribbon_ambient(layer, &c, w, h, s->glow);

    /* ---- 3/4. 6 条丝线 ---- */
    float center_y = (float)c.y1 + (float)h * RIBBON_CENTER_Q / 1000.0f;
    /* 双层光晕：宽光晕（+RIBBON_WIDE_PX，低 alpha）近似 shadowBlur 的远程扩散，
     * 中光晕（+RIBBON_HALO_PX）撑起近场柔光。离线对拍（960x430）用它把均值亮度
     * 从 1.2 拉到 ~3.0、16 档竖向剖面宽度对齐 Canvas 参考。 */
    lv_opa_t halo_opa = (lv_opa_t)(glow * glow * RIBBON_HALO_A * 255.0f);
    lv_opa_t wide_opa = (lv_opa_t)(glow * glow * RIBBON_WIDE_A * 255.0f);

    for (int32_t line = 0; line < RIBBON_LINES; line++) {
        float df = (float)line - (float)(RIBBON_LINES - 1) / 2.0f;    /* line-2.5 */
        float phase = df * 0.48f;
        float offset = df * (float)h * 0.007f;
        float amp = ((float)h * 0.048f + bass * (float)h * 0.07f + level * (float)h * 0.022f)
                    * RIBBON_SENSITIVITY
                    * (0.82f + 0.18f * sinf(t * 0.6f + (float)line * 0.9f));
        int32_t width = (line % 3 == 2) ? 2 : 1; /* 1.15/1.37/1.59px 取整为 1/1/2 */
        float y0 = center_y + offset;

        for (int32_t k = 0; k < RIBBON_PTS; k++) {
            pts[k].x = (float)c.x1 + RIBBON_NX[k] * (float)w;
            pts[k].y = spec_ribbon_curve_y(RIBBON_NX[k], phase, amp, t, y0);
        }
        for (int32_t k = 0; k < RIBBON_HALO_PTS; k++) {
            float nx = (float)k / (float)(RIBBON_HALO_PTS - 1);

            halo[k].x = (float)c.x1 + (float)k * (float)w / (float)(RIBBON_HALO_PTS - 1);
            halo[k].y = spec_ribbon_curve_y(nx, phase, amp, t, y0);
        }
        for (int32_t k = 0; k < RIBBON_WIDE_PTS; k++) {
            float nx = (float)k / (float)(RIBBON_WIDE_PTS - 1);

            wide[k].x = (float)c.x1 + (float)k * (float)w / (float)(RIBBON_WIDE_PTS - 1);
            wide[k].y = spec_ribbon_curve_y(nx, phase, amp, t, y0);
        }

        spec_ribbon_polyline(layer, pts, RIBBON_PTS, halo, RIBBON_HALO_PTS,
                             wide, RIBBON_WIDE_PTS, c.x1, w, width, halo_opa, wide_opa);
    }
}

/*----------------- 底部辉光（逐行对照 RH31P renderGlowSpectrum 源码移植）-----------------*/
/* 源码 renderGlowSpectrum() 423~519（screenEffects.ts）：
 *  纯黑底 → 底部发光线（横向 3 色标、lineWidth 1.6、shadowBlur=4*glow，颜色 alpha 是常量、
 *  glow 只缩放阴影）→ silent 时 return → 环境光 → 粉/紫两团径向 bloom → 底部基础光晕 →
 *  72 柱。每柱：stepX=w/72、barWidth=stepX*.5、radius=barWidth/2；nx=i/71；
 *  flutter=.94+.06*((i*2654435761)%997)/997；barHeight=level*h*.55*flutter；
 *  柱色 nx<.55 由 (255,62,128)→(245,52,155)、否则 →(150,55,215)；
 *  柱内竖向渐变 alpha 1.0/.9@45%/.42@80%/.08@100%；shadowBlur=11*glow。
 *
 * 平台映射（图元预算 ≈ 341/帧）：
 *  - 径向渐变：JLGPU 无真径向 → 用同心竖向渐变矩形叠加，每圈 alpha 按增量反解
 *    (t_i-t_{i+1})/(1-t_{i+1})，叠加后半径处合成 alpha 精确等于源码色标值。
 *  - blur：无模糊硬件 → 柱阴影用同心外扩矩形，按目标剖面 T(d)=.25*(1-d/blur)^2 逐圈反解。
 *  - 圆角：dsc.radius 走 roundgrad 矢量路径，72 柱可接受。
 *  - (2654435761%997==30，源码大整数取模用 (i*30)%997 精确等价) */
#define GLOW_BARS          72
#define GLOW_MAX_H_RATIO    0.55f   /* barHeight = level * sensitivity * h * 0.55 * flutter */
#define GLOW_SENSITIVITY    1.0f    /* ScreenRenderParams.sensitivity 默认 1.0（控件未暴露） */
#define GLOW_AMB_START      0.62f   /* 环境光起点 height*0.62 */
#define GLOW_BASE_H         28      /* 底部基础光晕高度 */
#define GLOW_HALO_PX        11      /* 柱 shadowBlur = 11 * glow */
#define GLOW_BASE_BLUR       4      /* 发光线 shadowBlur = 4 * glow */
#define GLOW_BLOOM_RINGS    24      /* 每团 bloom 的同心圈数 */
#define GLOW_SHADOW_RINGS    3      /* 柱阴影外扩圈数（72*3=216 图元；对拍 3/4/5 圈精度几乎相同，取最少） */

/* 频段电平在 0..10000 横向位置上的**线性插值**（源码 bandAt 的定点版）。
 * 源码 bandAt 是直接线性插值，不加平滑包络。 */
static int32_t spec_level_lerp(lv_spectrum_t *s, int32_t xq)
{
    uint32_t count = s->count ? s->count : 1;
    int32_t pos, b, f, a, c;

    if (count < 2) {
        return spectrum_level_at(s, 0);
    }
    pos = xq * (int32_t)(count - 1);
    b = pos / 10000;
    if (b > (int32_t)count - 2) {
        b = (int32_t)count - 2;
    }
    f = (pos - b * 10000) * 255 / 10000;
    a = spectrum_level_at(s, (uint32_t)b);
    c = spectrum_level_at(s, (uint32_t)(b + 1));
    return a + (c - a) * f / 255;
}

static void spec_hgrad_stops(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                             const lv_grad_stop_t *stops, uint8_t n)
{
    lv_draw_rect_dsc_t dsc;
    lv_area_t a;

    if (x2 < x1) {
        int32_t t = x1;
        x1 = x2;
        x2 = t;
    }
    if (y2 < y1) {
        int32_t t = y1;
        y1 = y2;
        y2 = t;
    }
    a.x1 = x1;
    a.y1 = y1;
    a.x2 = x2;
    a.y2 = y2;

    lv_draw_rect_dsc_init(&dsc);
    dsc.base.layer = layer;
    dsc.radius = 0;
    dsc.border_width = 0;
    dsc.bg_opa = LV_OPA_COVER;
    dsc.bg_color = stops[0].color;
    dsc.bg_grad.dir = LV_GRAD_DIR_HOR;
    dsc.bg_grad.stops_count = n;
    for (uint8_t i = 0; i < n; i++) {
        dsc.bg_grad.stops[i] = stops[i];
    }
    lv_draw_rect(layer, &dsc, &a);
}

/* 纯色半透明矩形（shadow/阴影近似用，自动规整坐标） */
static void spec_rect_opa(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                          lv_color_t color, lv_opa_t opa)
{
    lv_draw_rect_dsc_t dsc;
    lv_area_t a;

    if (opa <= LV_OPA_MIN) {
        return;
    }
    if (x2 < x1) {
        int32_t t = x1;
        x1 = x2;
        x2 = t;
    }
    if (y2 < y1) {
        int32_t t = y1;
        y1 = y2;
        y2 = t;
    }
    a.x1 = x1;
    a.y1 = y1;
    a.x2 = x2;
    a.y2 = y2;

    lv_draw_rect_dsc_init(&dsc);
    dsc.base.layer = layer;
    dsc.radius = 0;
    dsc.border_width = 0;
    dsc.bg_opa = opa;
    dsc.bg_color = color;
    lv_draw_rect(layer, &dsc, &a);
}

/*------------------- 径向 bloom 的同心层近似 -------------------*/
/* 源码 createRadialGradient(cx,h,0 -> cx,h,r)，色标沿半径线性插值（含 alpha）。
 * N 圈同心竖向渐变矩形，第 i 圈(0=最外)：
 *   半径 f_i=(i+1)/N，rl=r*f_i，覆盖 [cx-rl, bot-rl]..[cx+rl, bot]
 *   底部 alpha = 增量 (t_i - t_{i+1})/(1 - t_{i+1})，t_i 为 f_i 处的目标 alpha
 *   顶部 alpha = 0（近似圆形径向在垂直方向的淡出）
 * 叠加后任意半径处合成值 = 源码色标值。 */
typedef struct {
    int32_t pos;        /* 半径比例 0..255 */
    uint32_t color;
    int32_t alpha;      /* 源码 alpha 千分值 0..1000 */
} spec_bloom_stop_t;

static void spec_bloom_sample(const spec_bloom_stop_t *stops, int32_t stop_cnt, int32_t pos,
                              lv_color_t *col, int32_t *opa)
{
    int32_t k = 0, t, a;

    if (pos < stops[0].pos) {
        pos = stops[0].pos;
    }
    if (pos > stops[stop_cnt - 1].pos) {
        pos = stops[stop_cnt - 1].pos;
    }
    while (k + 2 < stop_cnt && pos > stops[k + 1].pos) {
        k++;
    }
    if (stops[k + 1].pos > stops[k].pos) {
        t = (pos - stops[k].pos) * 255 / (stops[k + 1].pos - stops[k].pos);
    } else {
        t = 255;
    }
    if (t < 0) {
        t = 0;
    }
    if (t > 255) {
        t = 255;
    }

    a = stops[k].alpha + (stops[k + 1].alpha - stops[k].alpha) * t / 255;
    *col = spec_lerp_color(stops[k].color, stops[k + 1].color, t);
    *opa = spec_alpha(a);
}

static void spec_bloom(lv_layer_t *layer, int32_t cx, int32_t bot_y, int32_t r,
                       const spec_bloom_stop_t *stops, int32_t stop_cnt)
{
    if (r < 1 || stop_cnt < 2 || stops[0].alpha <= 0) {
        return;
    }
    for (int32_t i = GLOW_BLOOM_RINGS - 1; i >= 0; i--) {
        int32_t f_i = (i + 1) * 255 / GLOW_BLOOM_RINGS;
        int32_t f_n = (i + 2) * 255 / GLOW_BLOOM_RINGS;
        int32_t rl = r * (i + 1) / GLOW_BLOOM_RINGS;
        lv_color_t col;
        int32_t t_i, t_next, a_i;

        if (rl < 1) {
            continue;
        }
        spec_bloom_sample(stops, stop_cnt, f_i, &col, &t_i);
        if (f_n > 255) {
            t_next = 0;
        } else {
            spec_bloom_sample(stops, stop_cnt, f_n, &col, &t_next);
        }
        if (t_i <= t_next) {
            continue;
        }
        a_i = (t_i - t_next) * 255 / LV_MAX(1, 255 - t_next);
        if (a_i < 1) {
            continue;
        }
        if (a_i > 255) {
            a_i = 255;
        }
        {
            lv_grad_stop_t st[2] = {
                { .color = col, .opa = LV_OPA_TRANSP, .frac = 0 },
                { .color = col, .opa = (lv_opa_t)a_i, .frac = 255 },
            };
            spec_vgrad_stops(layer, cx - rl, bot_y - rl, cx + rl, bot_y, st, 2);
        }
    }
}

/*------------------- 柱阴影的同心层近似 -------------------*/
/* 源码 shadowColor=(color,.5)、shadowBlur=11*glow：Canvas 对 roundRect 轮廓做高斯模糊。
 * 目标剖面 T(d) = 64 * (1 - d/blur)^3（0..255），柱外 d=0 处 64、d=blur 处 0；
 * 高斯台阶边缘恰为阴影色 alpha 的一半，故 T(0)=.5*.5*255≈64；三次方比平方
 * 更快收敛，与 erfc 的远场尾部形状吻合（相邻柱 6~7px 处实测不偏亮）。
 * N 圈外扩矩形，第 k 圈(0=最外) e_k=blur*(N-k)/N，只加"该距离目标值 - 前一圈累计值"的增量。 */
static void spec_bar_shadow(lv_layer_t *layer, int32_t x, int32_t top_y, int32_t bar_w,
                            int32_t bottom, int32_t blur, lv_color_t col)
{
    int32_t t_prev = 0;

    if (blur <= 0) {
        return;
    }
    for (int32_t k = 0; k < GLOW_SHADOW_RINGS; k++) {
        int32_t e = blur * (GLOW_SHADOW_RINGS - k) / GLOW_SHADOW_RINGS;
        int32_t rem, t_k, p_k;

        if (e < 1) {
            e = 1;
        }
        rem = blur - e;
        if (rem < 0) {
            rem = 0;
        }
        /* T0 = 48：两侧相邻柱光晕在缝隙处叠加，相比单柱 erfc 理论值 64 略降，
         * 实测（离线对拍参考渲染）缝隙亮度 43 -> 30，与参考 27 对齐 */
        t_k = 48 * rem * rem * rem / (blur * blur * blur);
        if (t_k > t_prev) {
            p_k = (t_k - t_prev) * 255 / LV_MAX(1, 255 - t_prev);
            if (p_k > 0) {
                spec_rect_opa(layer, x - e, top_y - e, x + bar_w - 1 + e, bottom, col,
                              (lv_opa_t)LV_MIN(255, p_k));
            }
        }
        t_prev = t_k;
    }
}

static void spectrum_draw_glow(lv_obj_t *obj, lv_layer_t *layer)
{
    lv_spectrum_t *s = (lv_spectrum_t *)obj;
    lv_area_t c;

    lv_obj_get_coords(obj, &c);
    int32_t w = lv_area_get_width(&c);
    int32_t h = lv_area_get_height(&c);
    uint32_t count = s->count ? s->count : 1;
    int32_t bottom = c.y2;
    int32_t g = s->glow;        /* 源码 glow = Math.min(1, params.glow) */

    /* ---- 1. fillRect 纯黑 #000000 ---- */
    spec_bar(layer, c.x1, c.y1, c.x2, c.y2, lv_color_black());

    if (w <= 8 || count < 2) {
        return;
    }

    /* ---- 2. 底部发光线 + shadowBlur=4g ---- */
    {
        int32_t ly = bottom - 1;
        int32_t blur = (GLOW_BASE_BLUR * g + 127) / 255;     /* 4*glow */

        if (blur > 0) {
            /* Canvas 镰刀边缘 alpha=.45 的半强度≈.225，3 圈外扩近似 */
            for (int32_t k = 0; k < 3; k++) {
                int32_t e = (blur * (3 - k) + 2) / 3;
                int32_t rem, p_k, t_k, t_prev;

                if (e < 1) {
                    e = 1;
                }
                rem = blur - e;
                if (rem < 0) {
                    rem = 0;
                }
                t_k = 57 * rem * rem / LV_MAX(1, blur * blur);   /* .225*255≈57 */
                t_prev = 57 * (blur - (blur * (3 - k + 1) / 3)) * (blur - (blur * (3 - k + 1) / 3))
                         / LV_MAX(1, blur * blur);
                if (k == 0) {
                    t_prev = 0;
                }
                p_k = (t_k > t_prev) ? (t_k - t_prev) * 255 / LV_MAX(1, 255 - t_prev) : 0;
                if (p_k > 0) {
                    spec_rect_opa(layer, c.x1, ly - e, c.x2, ly + 1,
                                  lv_color_hex(0xFF46AA), (lv_opa_t)LV_MIN(255, p_k));
                }
            }
        }
        {
            /* 发光线本体：源码 lineWidth 1.6 压在 y=h-1 上 → 底行覆盖 0.8、
             * 上一行覆盖 0.2（规格 §6 实测静音底行 rgb(117,32,64) ≈ 255*.55*.8）。
             * 用两个 1px 高的横向渐变按覆盖率折算 alpha 画出。 */
            lv_grad_stop_t st3[3] = {
                { .color = lv_color_hex(0xFF4682), .opa = spec_alpha(440), .frac = 0 },
                { .color = lv_color_hex(0xFF3CAF), .opa = spec_alpha(440), .frac = 140 },
                { .color = lv_color_hex(0xAA3CDC), .opa = spec_alpha(360), .frac = 255 },
            };
            lv_grad_stop_t st3b[3] = {
                { .color = lv_color_hex(0xFF4682), .opa = spec_alpha(110), .frac = 0 },
                { .color = lv_color_hex(0xFF3CAF), .opa = spec_alpha(110), .frac = 140 },
                { .color = lv_color_hex(0xAA3CDC), .opa = spec_alpha(90),  .frac = 255 },
            };
            spec_hgrad_stops(layer, c.x1, ly - 1, c.x2, ly - 1, st3b, 3);   /* 上行 0.2 覆盖 */
            spec_hgrad_stops(layer, c.x1, ly, c.x2, ly, st3, 3);            /* 底行 0.8 覆盖 */
        }
    }

    /* ---- 3. if (params.silent) return ---- */
    if (s->silent) {
        return;
    }

    /* ---- 4. 环境光 0.62h..h ---- */
    if (g > 0) {
        int32_t amb_top = c.y1 + (int32_t)(h * GLOW_AMB_START);
        lv_grad_stop_t st[3] = {
            { .color = lv_color_hex(0x5A145A), .opa = LV_OPA_TRANSP,             .frac = 0 },
            { .color = lv_color_hex(0x96146E), .opa = spec_alpha(70 * g / 255),  .frac = 140 },
            { .color = lv_color_hex(0xDC1E96), .opa = spec_alpha(260 * g / 255), .frac = 255 },
        };
        spec_vgrad_stops(layer, c.x1, amb_top, c.x2, bottom, st, 3);
    }

    /* ---- 5. 粉 bloom (0.32w, h) r=0.42w ---- */
    {
        const spec_bloom_stop_t st[3] = {
            { 0,   0xFF3787, 160 * g / 255 },
            { 115, 0xDC1978,  50 * g / 255 },
            { 255, 0xA00F5A,   0 },
        };
        spec_bloom(layer, c.x1 + w * 32 / 100, bottom, w * 42 / 100, st, 3);
    }

    /* ---- 6. 紫 bloom (0.78w, h) r=0.45w ---- */
    {
        const spec_bloom_stop_t st[3] = {
            { 0,   0xAA37E1, 140 * g / 255 },
            { 115, 0x8228BE,  40 * g / 255 },
            { 255, 0x5A1E96,   0 },
        };
        spec_bloom(layer, c.x1 + w * 78 / 100, bottom, w * 45 / 100, st, 3);
    }

    /* ---- 7. 底部基础光晕 h-28..h ---- */
    if (g > 0) {
        int32_t bg_top = bottom - GLOW_BASE_H;

        if (bg_top < c.y1) {
            bg_top = c.y1;
        }
        lv_grad_stop_t st[2] = {
            { .color = lv_color_hex(0xFF32A0), .opa = LV_OPA_TRANSP,             .frac = 0 },
            { .color = lv_color_hex(0xFF37AF), .opa = spec_alpha(200 * g / 255), .frac = 255 },
        };
        spec_vgrad_stops(layer, c.x1, bg_top, c.x2, bottom, st, 2);
    }

    /* ---- 8/9. 72 柱（前 8 步） ---- */
    {
        /* pitch = w/72（源码浮点）。柱宽 = pitch*0.5 四舍五入（参数 960x430 时 ≈6.67 -> 7；
         * 1280 宽时 8.89 -> 9，与规格 §6 的柱基色采样位置一致）。 */
        int32_t step_x100 = (w * 100) / GLOW_BARS;
        int32_t bar_w = (step_x100 + 100) / 200;      /* 四舍五入 */
        int32_t radius = bar_w / 2;
        int32_t max_h = (int32_t)(h * GLOW_MAX_H_RATIO * GLOW_SENSITIVITY);
        int32_t blur = (GLOW_HALO_PX * g + 127) / 255;       /* 11*glow */

        if (bar_w < 1) {
            bar_w = 1;
        }
        if (radius < 1) {
            radius = 1;
        }

        for (int32_t i = 0; i < GLOW_BARS; i++) {
            int32_t nx = i * 10000 / (GLOW_BARS - 1);
            int32_t lv_s = spec_level_lerp(s, nx);
            int32_t flutter, bh, x, top_y;
            lv_color_t col;

            if (lv_s * 1000 / 255 <= 2) {
                continue;
            }
            /* flutter = 0.94 + 0.06*((i*2654435761 % 997)/997)。
             * 源码是 JS 大整数取模；C 用 uint32 会溢出回绕得到不同序列。
             * 2654435761 % 997 == 30，故 (i*2654435761)%997 == (i*30)%997 精确等价。 */
            flutter = 940 + (int32_t)(((uint32_t)i * 30U % 997U) * 60 / 997);
            bh = (int32_t)((int64_t)lv_s * max_h * flutter / (255 * 1000));
            if (bh < 1) {
                continue;
            }
            x = c.x1 + (step_x100 * i + (step_x100 - bar_w * 200) / 2) / 100;
            top_y = bottom - bh;

            if (nx < 5500) {
                col = spec_lerp_color(0xFF3E80, 0xF5349B, nx * 255 / 5500);
            } else {
                col = spec_lerp_color(0xF5349B, 0x9637D7, (nx - 5500) * 255 / 4500);
            }

            spec_bar_shadow(layer, x, top_y, bar_w, bottom, blur, col);

            /* 柱体：4 色标竖向渐变 + 顶部圆角、底部被控件裁成平底。
             * 源码渐变轴 (0,h)->(0,h-bh) 换算到矩形（多画 radius）：
             *   源 1.0 -> frac bh/full_h；源 .9@45% -> 0.55*bh/full_h；
             *   源 .42@80% -> 0.20*bh/full_h；源 .08@100% -> frac 0 */
            {
                lv_draw_rect_dsc_t dsc;
                lv_area_t a;
                int32_t full_h = bh + radius;
                uint8_t f90 = (uint8_t)((int64_t)55 * bh * 255 / (full_h * 100));
                uint8_t f42 = (uint8_t)((int64_t)20 * bh * 255 / (full_h * 100));
                uint8_t f100 = (uint8_t)((int64_t)bh * 255 / full_h);

                if (f42 > f90) {
                    f42 = f90;
                }
                if (f90 > f100) {
                    f90 = f100;
                }

                a.x1 = x;
                a.y1 = top_y;
                a.x2 = x + bar_w - 1;
                a.y2 = bottom + radius;

                lv_draw_rect_dsc_init(&dsc);
                dsc.base.layer = layer;
                dsc.radius = radius;
                dsc.border_width = 0;
                dsc.bg_opa = LV_OPA_COVER;
                dsc.bg_color = col;
                dsc.bg_grad.dir = LV_GRAD_DIR_VER;
                dsc.bg_grad.stops_count = 4;
                dsc.bg_grad.stops[0].color = col;
                dsc.bg_grad.stops[0].opa = spec_alpha(80);     /* .08 顶端 */
                dsc.bg_grad.stops[0].frac = 0;
                dsc.bg_grad.stops[1].color = col;
                dsc.bg_grad.stops[1].opa = spec_alpha(420);    /* .42 @80% 柱高 */
                dsc.bg_grad.stops[1].frac = f42;
                dsc.bg_grad.stops[2].color = col;
                dsc.bg_grad.stops[2].opa = spec_alpha(900);    /* .90 @45% 柱高 */
                dsc.bg_grad.stops[2].frac = f90;
                dsc.bg_grad.stops[3].color = col;
                dsc.bg_grad.stops[3].opa = LV_OPA_COVER;       /* 1.00 基线 */
                dsc.bg_grad.stops[3].frac = f100;
                lv_draw_rect(layer, &dsc, &a);
            }
        }
    }
}

/* 画纯黑背景矩形（底色，避免控件区域残留/透出）。 */
static void spec_bg_fill(lv_layer_t *layer, const lv_area_t *c)
{
    spec_bar(layer, c->x1, c->y1, c->x2, c->y2, lv_color_hex(SPEC_BG));
}

/* 频段电平按位置平滑插值（smoothstep）：直接取整段电平会在频段交界处留下
 * 斜率突变，画到流光丝线上就是明显的折痕。xq 为 0..10000 的横向位置。 */
static int32_t spec_level_smooth(lv_spectrum_t *s, int32_t xq)
{
    uint32_t count = s->count ? s->count : 1;
    int32_t pos, b, f, f2, w, a, c;

    if (count < 2) {
        return spectrum_level_at(s, 0);
    }

    pos = xq * (int32_t)(count - 1);
    b = pos / 10000;
    if (b > (int32_t)count - 2) {
        b = (int32_t)count - 2;
    }
    f = (pos - b * 10000) * 32768 / 10000;    /* Q15 段内分数 */
    f2 = f * f / 32768;
    w = 3 * f2 - 2 * (f2 * f / 32768);        /* smoothstep 权重 3f²-2f³（Q15，两端斜率为 0） */

    a = spectrum_level_at(s, (uint32_t)b);
    c = spectrum_level_at(s, (uint32_t)(b + 1));
    return a + (c - a) * w / 32768;
}

/*----------------- 音频波形（心电式折线：平缓处走直线，峰区化成细条柱丛）-----------------*/
/* 电平过门限后平方锐化：低值贴中线走直线，高值陡起成尖峰；峰区用一排细条柱代替实心填充。 */
#define WAVE_PTS        144     /* 折线采样点数 */
#define WAVE_LEVEL_GATE 56      /* 低于该电平(0~255)直接走平线 */
#define WAVE_BAR_STEP   5       /* 峰区细柱横向间距（约 3px 柱 + 2px 缝） */
#define WAVE_BAR_MAX    110     /* 细柱数量上限（每柱 3 段 rect，控制每帧图元数） */
#define WAVE_BAR_MIN_PCT 22     /* 峰高达到最大振幅的百分比以上才挂柱丛 */

/* 确定性伪随机：-128..127（细柱长短轻微抖动，避免出现规整的栅栏感） */
static int32_t spec_jitter(uint32_t seed)
{
    uint32_t h = seed * 2654435761U;

    h ^= h >> 15;
    h *= 0x846ca68bU;
    h ^= h >> 13;
    return (int32_t)(h & 0xFF) - 128;
}

/* 电平 → 峰值偏移（0..amp）：门限以下为 0，以上平方锐化（Q8 归一化 0..255）。 */
static int32_t spec_wave_offset(uint8_t lv, int32_t amp)
{
    if (lv <= WAVE_LEVEL_GATE) {
        return 0;
    }
    int32_t v = ((int32_t)lv - WAVE_LEVEL_GATE) * 255 / (255 - WAVE_LEVEL_GATE);

    return amp * v * v / (255 * 255);
}

static void spectrum_draw_wave(lv_obj_t *obj, lv_layer_t *layer)
{
    lv_spectrum_t *s = (lv_spectrum_t *)obj;
    lv_area_t c;
    uint32_t now = lv_tick_get();
    static lv_point_precise_t pts[WAVE_PTS];

    lv_obj_get_coords(obj, &c);
    spec_bg_fill(layer, &c);

    int32_t w = lv_area_get_width(&c);
    int32_t h = lv_area_get_height(&c);
    int32_t mid_y = c.y1 + h / 2;
    int32_t amp = h * 4 / 5;           /* 主峰最大振幅（留上下边距） */
    uint32_t count = s->count ? s->count : 1;

    if (w <= 8 || h <= 8 || count < 2) {
        return;
    }

    /* 极淡中线：平线段的"底" */
    spec_bar(layer, c.x1, mid_y, c.x2, mid_y, lv_color_hex(0x1a2431));

    /* 折线：横向位置 → 平滑插值电平（复用为主的 spec_level_smooth）→ 平方锐化偏移 */
    for (int32_t k = 0; k < WAVE_PTS; k++) {
        int32_t xq = k * 10000 / (WAVE_PTS - 1);
        int32_t lv_s = spec_level_smooth(s, xq);

        pts[k].x = c.x1 + (int32_t)((int64_t)k * w / (WAVE_PTS - 1));
        pts[k].y = mid_y - spec_wave_offset((uint8_t)lv_s, amp);
    }

    /* 峰区细柱丛：沿全宽按 WAVE_BAR_STEP 采样曲线高度，超过门限的峰挂细柱，柱间留缝。
     * 柱长叠加确定性随机抖动，随 now 缓慢呼吸。 */
    {
        int32_t bars = 0;

        for (int32_t bx = c.x1; bx <= c.x2 && bars < WAVE_BAR_MAX; bx += WAVE_BAR_STEP) {
            int32_t xq = (bx - c.x1) * 10000 / w;
            int32_t lv_s = spec_level_smooth(s, xq);
            int32_t off = spec_wave_offset((uint8_t)lv_s, amp);
            int32_t top;

            /* 峰区判定：偏移量达到峰值的一定比例就挂柱丛，再往下的低值区保持纯直线 */
            if (off * 100 < amp * WAVE_BAR_MIN_PCT) {
                continue;
            }
            /* 柱长短随机 ±12%，让梳齿参差 */
            {
                int32_t jit = spec_jitter((uint32_t)(bx / WAVE_BAR_STEP) * 31U + now / 90U);

                off += off * jit / 1100;
            }
            top = mid_y - off;
            if (off < 4) {
                continue;
            }

            /* 柱体：2px 宽，从尖顶向下挂，三段渐暗 */
            {
                int32_t seg = off / 3;
                lv_color_t hi = lv_color_hex(0xD8F4F4);
                lv_color_t mid = lv_color_hex(0x7FC6C6);
                lv_color_t lo = lv_color_hex(0x3E7A7A);

                spec_bar(layer, bx, top, bx + 1, top + seg, hi);
                spec_bar(layer, bx, top + seg + 1, bx + 1, top + seg * 2, mid);
                spec_bar(layer, bx, top + seg * 2 + 1, bx + 1, mid_y, lo);
            }
            bars++;
        }
    }

    /* 折线画在柱之后，保证峰顶轮廓清晰 */
    {
        lv_draw_line_dsc_t dsc;

        lv_draw_line_dsc_init(&dsc);
        dsc.base.layer = layer;
        dsc.color = lv_color_hex(0x3A6A6A);
        dsc.width = 4;
        dsc.opa = LV_OPA_20;
        dsc.points = pts;
        dsc.point_cnt = WAVE_PTS;
        lv_draw_line(layer, &dsc);

        lv_draw_line_dsc_init(&dsc);
        dsc.base.layer = layer;
        dsc.color = lv_color_hex(0x6FBFBF);
        dsc.width = 2;
        dsc.opa = LV_OPA_COVER;
        dsc.points = pts;
        dsc.point_cnt = WAVE_PTS;
        lv_draw_line(layer, &dsc);
    }
}

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_obj_t *lv_spectrum_dot_create(lv_obj_t *parent)
{
    return lv_obj_class_create_obj(MY_CLASS_DOT, parent);
}

lv_obj_t *lv_spectrum_beam_create(lv_obj_t *parent)
{
    return lv_obj_class_create_obj(MY_CLASS_BEAM, parent);
}

lv_obj_t *lv_spectrum_ribbon_create(lv_obj_t *parent)
{
    return lv_obj_class_create_obj(MY_CLASS_RIBBON, parent);
}

lv_obj_t *lv_spectrum_glow_create(lv_obj_t *parent)
{
    return lv_obj_class_create_obj(MY_CLASS_GLOW, parent);
}

lv_obj_t *lv_spectrum_wave_create(lv_obj_t *parent)
{
    return lv_obj_class_create_obj(MY_CLASS_WAVE, parent);
}

/* 风格 → class 映射表 */
static const lv_obj_class_t *const SPECTRUM_STYLE_CLASS[LV_SPECTRUM_STYLE_NUM] = {
    MY_CLASS_DOT,
    MY_CLASS_BEAM,
    MY_CLASS_RIBBON,
    MY_CLASS_GLOW,
    MY_CLASS_WAVE,
};

/* 风格 → 名称（用于 UI 显示） */
static const char *const SPECTRUM_STYLE_NAME[LV_SPECTRUM_STYLE_NUM] = {
    "DOT", "BEAM", "RIBBON", "GLOW", "WAVE",
};

lv_obj_t *lv_spectrum_create(lv_obj_t *parent, lv_spectrum_style_t style)
{
    if (style >= LV_SPECTRUM_STYLE_NUM) {
        style = LV_SPECTRUM_STYLE_DOT;
    }
    return lv_obj_class_create_obj(SPECTRUM_STYLE_CLASS[style], parent);
}

const char *lv_spectrum_style_name(lv_spectrum_style_t style)
{
    if (style >= LV_SPECTRUM_STYLE_NUM) {
        return "?";
    }
    return SPECTRUM_STYLE_NAME[style];
}

void lv_spectrum_set_data(lv_obj_t *obj, const uint8_t *levels, uint32_t n)
{
    lv_spectrum_t *s;

    if (obj == NULL || levels == NULL || n == 0) {
        return;
    }
    if (!lv_obj_has_class(obj, MY_CLASS_DOT) &&
        !lv_obj_has_class(obj, MY_CLASS_BEAM) &&
        !lv_obj_has_class(obj, MY_CLASS_RIBBON) &&
        !lv_obj_has_class(obj, MY_CLASS_GLOW) &&
        !lv_obj_has_class(obj, MY_CLASS_WAVE)) {
        return;
    }
    if (n > LV_SPECTRUM_MAX_BANDS) {
        n = LV_SPECTRUM_MAX_BANDS;
    }

    s = (lv_spectrum_t *)obj;
    lv_memcpy(s->level, levels, n);
    if (n < s->count) {
        lv_memzero(&s->level[n], s->count - n);
    }
    s->count = (uint8_t)n;
    lv_obj_invalidate(obj);
}

void lv_spectrum_set_glow(lv_obj_t *obj, uint8_t glow)
{
    if (obj == NULL) {
        return;
    }
    if (!lv_obj_has_class(obj, MY_CLASS_DOT) &&
        !lv_obj_has_class(obj, MY_CLASS_BEAM) &&
        !lv_obj_has_class(obj, MY_CLASS_RIBBON) &&
        !lv_obj_has_class(obj, MY_CLASS_GLOW) &&
        !lv_obj_has_class(obj, MY_CLASS_WAVE)) {
        return;
    }

    ((lv_spectrum_t *)obj)->glow = glow;
    lv_obj_invalidate(obj);
}

void lv_spectrum_set_silent(lv_obj_t *obj, bool silent)
{
    if (obj == NULL) {
        return;
    }
    if (!lv_obj_has_class(obj, MY_CLASS_DOT) &&
        !lv_obj_has_class(obj, MY_CLASS_BEAM) &&
        !lv_obj_has_class(obj, MY_CLASS_RIBBON) &&
        !lv_obj_has_class(obj, MY_CLASS_GLOW) &&
        !lv_obj_has_class(obj, MY_CLASS_WAVE)) {
        return;
    }

    ((lv_spectrum_t *)obj)->silent = silent;
    lv_obj_invalidate(obj);
}

void lv_spectrum_set_accent(lv_obj_t *obj, lv_color_t color)
{
    if (obj == NULL) {
        return;
    }
    if (!lv_obj_has_class(obj, MY_CLASS_DOT) &&
        !lv_obj_has_class(obj, MY_CLASS_BEAM) &&
        !lv_obj_has_class(obj, MY_CLASS_RIBBON) &&
        !lv_obj_has_class(obj, MY_CLASS_GLOW) &&
        !lv_obj_has_class(obj, MY_CLASS_WAVE)) {
        return;
    }

    /* 各效果当前使用内置默认配色，accent 暂不参与绘制；保留接口供将来扩展。 */
    LV_UNUSED(color);
    lv_obj_invalidate(obj);
}

#endif /* LV_USE_SPECTRUM */
