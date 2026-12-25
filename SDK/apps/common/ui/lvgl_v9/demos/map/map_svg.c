/*
 * Minimal SVG rasterizer for the OSM vector tiles (ported from the AC792 map).
 * See map_svg.h for the supported subset.
 *
 * 光栅化思路：把每个元素的边收集起来，用扫描线 + 非零环绕规则填面。
 * 描边不单独实现（圆角/斜接规则太多），而是把每段线扩成一个四边形
 * （两端各延长半个线宽，等效于平头帽 + 圆形拐点），和面一样走
 * 非零填充。所有四边形都按同一方向绕，重叠部分不会被抵消成洞。
 * 每像素行取 MAP_SVG_SUBSAMPLES 个子扫描线，水平方向按端点小数
 * 覆盖率累加，得到基本平滑的边缘。
 */

#include "lv_conf.h"
#if LV_USE_DEMO_MAP

#include "map_svg.h"
#include <string.h>
#include <math.h>

/* 单条 path 由 osm_to_bin.py 限制在 200 个点内，这里留两倍余量 */
#define SVG_PATH_MAX_POINTS   512
#define SVG_MAX_SUBPATHS      256
#define SVG_MAX_EDGES         1024
#define SVG_MAX_ATTRS         12

/* 每个像素行的子扫描线数：1 = 无垂直抗锯齿，越高越平滑也越慢。
 * AC792 上取 2；需要更平滑/更快可在编译参数里覆盖。 */
#ifndef MAP_SVG_SUBSAMPLES
#define MAP_SVG_SUBSAMPLES    2
#endif

#define SVG_PI                3.14159265f

typedef struct {
    float x;
    float y;
} svg_point_t;

typedef struct {
    float x0;
    float y0;
    float x1;
    float y1;
} svg_edge_t;

typedef struct {
    uint16_t start;
    uint16_t count;
    bool closed;
} svg_subpath_t;

typedef struct {
    svg_point_t points[SVG_PATH_MAX_POINTS];
    svg_subpath_t subpaths[SVG_MAX_SUBPATHS];
    int point_count;
    int subpath_count;
} svg_path_t;

typedef struct {
    const char *name;
    uint32_t name_len;
    const char *value;
    uint32_t value_len;
} svg_attr_t;

typedef struct {
    float x;
    int8_t dir;     /* +1: edge goes down, -1: edge goes up */
} svg_cross_t;

/* 当前 path 的解析结果 */
static svg_path_t s_path;

/* 待填充的边（每批最多 SVG_MAX_EDGES 条） */
static svg_edge_t s_edges[SVG_MAX_EDGES];
static int s_edge_count;

/* 扫描线工作区 */
static float s_cov[MAP_SVG_MAX_SIZE];
static int16_t s_bucket[MAP_SVG_MAX_SIZE + 1];
static int16_t s_edge_next[SVG_MAX_EDGES];
static int16_t s_active[SVG_MAX_EDGES];
static svg_cross_t s_cross[SVG_MAX_EDGES];

uint16_t map_svg_rgb_to_565(uint32_t rgb)
{
    return (uint16_t)((((rgb >> 19) & 0x1F) << 11) |
                      (((rgb >> 10) & 0x3F) << 5) |
                      ((rgb >> 3) & 0x1F));
}

void map_svg_canvas_fill(map_svg_canvas_t *canvas, uint32_t rgb)
{
    uint16_t color;
    size_t count;

    if (canvas == NULL || canvas->pixels == NULL ||
        canvas->width <= 0 || canvas->height <= 0) {
        return;
    }

    color = map_svg_rgb_to_565(rgb);
    count = (size_t)canvas->width * (size_t)canvas->height;
    for (size_t i = 0; i < count; i++) {
        canvas->pixels[i] = color;
    }
}

static int svg_floorf(float v)
{
    int i = (int)v;

    return v < (float)i ? i - 1 : i;
}

static int svg_ceilf(float v)
{
    int i = (int)v;

    return v > (float)i ? i + 1 : i;
}

static inline bool svg_is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static inline bool svg_is_alpha(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static inline bool svg_is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static bool svg_tag_is(const char *name, const char *end, const char *tag)
{
    size_t len = strlen(tag);

    return (size_t)(end - name) == len && memcmp(name, tag, len) == 0;
}

/* ---------------- 数值 / 属性解析 ---------------- */

static const char *svg_skip_sep(const char *p, const char *end)
{
    while (p < end && (svg_is_space(*p) || *p == ',')) {
        p++;
    }
    return p;
}

static bool svg_parse_number(const char **pp, const char *end, float *out)
{
    const char *p = svg_skip_sep(*pp, end);
    bool neg = false;
    bool has_digit = false;
    float value = 0.0f;
    float frac = 0.1f;

    if (p < end && (*p == '+' || *p == '-')) {
        neg = (*p == '-');
        p++;
    }

    while (p < end && svg_is_digit(*p)) {
        value = value * 10.0f + (float)(*p - '0');
        has_digit = true;
        p++;
    }
    if (p < end && *p == '.') {
        p++;
        while (p < end && svg_is_digit(*p)) {
            value += (float)(*p - '0') * frac;
            frac *= 0.1f;
            has_digit = true;
            p++;
        }
    }

    if (!has_digit) {
        return false;
    }

    /* 转换器输出固定一位小数，指数形式只是兜底 */
    if (p < end && (*p == 'e' || *p == 'E')) {
        const char *q = p + 1;
        bool exp_neg = false;
        bool exp_digit = false;
        int exp = 0;

        if (q < end && (*q == '+' || *q == '-')) {
            exp_neg = (*q == '-');
            q++;
        }
        while (q < end && svg_is_digit(*q)) {
            if (exp < 100) {
                exp = exp * 10 + (*q - '0');
            }
            exp_digit = true;
            q++;
        }
        if (exp_digit) {
            float scale = 1.0f;

            while (exp-- > 0) {
                scale *= 10.0f;
            }
            value = exp_neg ? value / scale : value * scale;
            p = q;
        }
    }

    *out = neg ? -value : value;
    *pp = p;
    return true;
}

static float svg_attr_number(const svg_attr_t *attr, float fallback)
{
    const char *p;
    float value;

    if (attr == NULL) {
        return fallback;
    }
    p = attr->value;
    if (!svg_parse_number(&p, attr->value + attr->value_len, &value)) {
        return fallback;
    }
    return value;
}

static const svg_attr_t *svg_attr_find(const svg_attr_t *attrs, int count,
                                       const char *name)
{
    size_t len = strlen(name);

    for (int i = 0; i < count; i++) {
        if (attrs[i].name_len == len &&
            memcmp(attrs[i].name, name, len) == 0) {
            return &attrs[i];
        }
    }
    return NULL;
}

/* 解析 "#rrggbb" / "#rgb"；"none" 或无法识别时返回 false */
static bool svg_parse_color(const svg_attr_t *attr, uint16_t *out)
{
    const char *p;
    uint32_t rgb = 0;
    int digits;

    if (attr == NULL || attr->value_len == 0 || attr->value[0] != '#') {
        return false;
    }

    p = attr->value + 1;
    digits = (int)attr->value_len - 1;

    if (digits == 3) {
        for (int i = 0; i < 3; i++) {
            int v;
            char c = p[i];

            if (c >= '0' && c <= '9') {
                v = c - '0';
            } else if (c >= 'a' && c <= 'f') {
                v = c - 'a' + 10;
            } else if (c >= 'A' && c <= 'F') {
                v = c - 'A' + 10;
            } else {
                return false;
            }
            rgb = (rgb << 8) | (uint32_t)(v * 17);
        }
    } else if (digits == 6) {
        for (int i = 0; i < 6; i++) {
            int v;
            char c = p[i];

            if (c >= '0' && c <= '9') {
                v = c - '0';
            } else if (c >= 'a' && c <= 'f') {
                v = c - 'a' + 10;
            } else if (c >= 'A' && c <= 'F') {
                v = c - 'A' + 10;
            } else {
                return false;
            }
            rgb = (rgb << 4) | (uint32_t)v;
        }
    } else {
        return false;
    }

    *out = map_svg_rgb_to_565(rgb);
    return true;
}

/* 解析标签属性，p 指向标签名之后；返回停在 '/' 或 '>' 的位置 */
static const char *svg_parse_attrs(const char *p, const char *end,
                                   svg_attr_t *attrs, int *out_count)
{
    int count = 0;

    while (p < end) {
        const char *name;
        const char *name_end;
        const char *value;
        const char *value_end;
        char quote;

        while (p < end && svg_is_space(*p)) {
            p++;
        }
        if (p >= end || *p == '/' || *p == '>') {
            break;
        }

        name = p;
        while (p < end && !svg_is_space(*p) &&
               *p != '=' && *p != '/' && *p != '>') {
            p++;
        }
        name_end = p;

        while (p < end && svg_is_space(*p)) {
            p++;
        }
        if (p >= end || *p != '=') {
            continue;   /* 无值属性，忽略 */
        }
        p++;
        while (p < end && svg_is_space(*p)) {
            p++;
        }

        quote = '\0';
        if (p < end && (*p == '"' || *p == '\'')) {
            quote = *p++;
        }
        value = p;
        if (quote != '\0') {
            while (p < end && *p != quote) {
                p++;
            }
        } else {
            while (p < end && !svg_is_space(*p) && *p != '/' && *p != '>') {
                p++;
            }
        }
        value_end = p;
        if (quote != '\0' && p < end) {
            p++;
        }

        if (name_end > name && count < SVG_MAX_ATTRS) {
            attrs[count].name = name;
            attrs[count].name_len = (uint32_t)(name_end - name);
            attrs[count].value = value;
            attrs[count].value_len = (uint32_t)(value_end - value);
            count++;
        }
    }

    *out_count = count;
    return p;
}

/* ---------------- 路径解析 ---------------- */

static void svg_path_reset(void)
{
    s_path.point_count = 0;
    s_path.subpath_count = 0;
}

static void svg_path_begin(void)
{
    svg_subpath_t *sub;

    if (s_path.subpath_count >= SVG_MAX_SUBPATHS) {
        return;
    }
    sub = &s_path.subpaths[s_path.subpath_count++];
    sub->start = (uint16_t)s_path.point_count;
    sub->count = 0;
    sub->closed = false;
}

static void svg_path_add_point(float x, float y)
{
    svg_subpath_t *sub;

    if (s_path.subpath_count == 0) {
        svg_path_begin();
    }
    if (s_path.subpath_count == 0 ||
        s_path.point_count >= SVG_PATH_MAX_POINTS) {
        return;
    }
    sub = &s_path.subpaths[s_path.subpath_count - 1];
    s_path.points[s_path.point_count].x = x;
    s_path.points[s_path.point_count].y = y;
    s_path.point_count++;
    sub->count++;
}

/*
 * 只处理 M/L/Z（含小写相对坐标）。转换器不会输出其它指令。
 */
static void svg_parse_path(const char *p, const char *end)
{
    float cur_x = 0.0f;
    float cur_y = 0.0f;
    char cmd = 0;

    while (p < end) {
        p = svg_skip_sep(p, end);
        if (p >= end) {
            break;
        }

        if (svg_is_alpha(*p)) {
            cmd = *p++;
            if (cmd == 'Z' || cmd == 'z') {
                if (s_path.subpath_count > 0) {
                    s_path.subpaths[s_path.subpath_count - 1].closed = true;
                }
                cmd = 0;
            }
            continue;
        }

        if (cmd == 'M' || cmd == 'm' || cmd == 'L' || cmd == 'l') {
            float x;
            float y;

            if (!svg_parse_number(&p, end, &x) ||
                !svg_parse_number(&p, end, &y)) {
                break;
            }

            if (cmd == 'm' || cmd == 'l') {
                x += cur_x;
                y += cur_y;
            }

            if (cmd == 'M' || cmd == 'm') {
                svg_path_begin();
                svg_path_add_point(x, y);
                /* M 之后没有重复指令的数字按 L 处理（SVG 规范） */
                cmd = (cmd == 'M') ? 'L' : 'l';
            } else {
                svg_path_add_point(x, y);
            }
            cur_x = x;
            cur_y = y;
        } else {
            break;      /* 不支持的指令：放弃剩余部分 */
        }
    }
}

/* ---------------- 扫描线填充 ---------------- */

static void svg_emit_edge(float x0, float y0, float x1, float y1)
{
    svg_edge_t *e;

    if (y0 == y1) {
        return;     /* 水平边不参与扫描线求交 */
    }
    if (s_edge_count >= SVG_MAX_EDGES) {
        return;
    }

    e = &s_edges[s_edge_count++];
    e->x0 = x0;
    e->y0 = y0;
    e->x1 = x1;
    e->y1 = y1;
}

/* 把区间 [xa, xb] 的覆盖率按像素小数部分累加进 cov */
static void svg_cov_add(float *cov, int width, float xa, float xb, float weight)
{
    int i0;
    int i1;

    if (xb <= 0.0f || xa >= (float)width || xb <= xa) {
        return;
    }
    if (xa < 0.0f) {
        xa = 0.0f;
    }
    if (xb > (float)width) {
        xb = (float)width;
    }

    i0 = (int)xa;
    i1 = (int)xb;
    if (i1 >= width) {
        i1 = width - 1;
    }
    if (i0 >= width) {
        return;
    }

    if (i0 == i1) {
        cov[i0] += (xb - xa) * weight;
        return;
    }

    cov[i0] += ((float)(i0 + 1) - xa) * weight;
    for (int i = i0 + 1; i < i1; i++) {
        cov[i] += weight;
    }
    cov[i1] += (xb - (float)i1) * weight;
}

static inline uint16_t svg_blend565(uint16_t dst, uint16_t src, uint32_t alpha)
{
    uint32_t inv;
    uint32_t r;
    uint32_t g;
    uint32_t b;

    if (alpha >= 255) {
        return src;
    }

    inv = 255 - alpha;
    r = ((dst >> 11) & 0x1F) * inv + ((src >> 11) & 0x1F) * alpha;
    g = ((dst >> 5) & 0x3F) * inv + ((src >> 5) & 0x3F) * alpha;
    b = (dst & 0x1F) * inv + (src & 0x1F) * alpha;

    return (uint16_t)((((r + 127) / 255) << 11) |
                      (((g + 127) / 255) << 5) |
                      ((b + 127) / 255));
}

/*
 * 把已收集的边按非零环绕规则填充到画布，然后清空边列表。
 */
static void svg_flush(map_svg_canvas_t *canvas, uint16_t color)
{
    const int width = canvas->width;
    const int height = canvas->height;
    float ymin_all = 1.0e9f;
    float ymax_all = -1.0e9f;
    int row_start;
    int row_end;
    int active = 0;

    if (s_edge_count == 0) {
        return;
    }

    for (int i = 0; i <= height; i++) {
        s_bucket[i] = -1;
    }

    for (int i = 0; i < s_edge_count; i++) {
        const svg_edge_t *e = &s_edges[i];
        float ymin = e->y0 < e->y1 ? e->y0 : e->y1;
        float ymax = e->y0 < e->y1 ? e->y1 : e->y0;
        int row;

        if (ymin < ymin_all) {
            ymin_all = ymin;
        }
        if (ymax > ymax_all) {
            ymax_all = ymax;
        }

        row = svg_floorf(ymin);
        if (row < 0) {
            row = 0;
        }
        if (row > height - 1) {
            row = height - 1;
        }
        s_edge_next[i] = s_bucket[row];
        s_bucket[row] = (int16_t)i;
    }

    row_start = svg_floorf(ymin_all);
    if (row_start < 0) {
        row_start = 0;
    }
    row_end = svg_ceilf(ymax_all);
    if (row_end > height) {
        row_end = height;
    }
    if (row_start >= row_end) {
        s_edge_count = 0;
        return;
    }

    for (int row = row_start; row < row_end; row++) {
        for (int i = s_bucket[row]; i >= 0; i = s_edge_next[i]) {
            if (active < SVG_MAX_EDGES) {
                s_active[active++] = (int16_t)i;
            }
        }

        /* 只清/混合本行实际可能覆盖的 x 范围，避免每条扫描行都处理整幅宽度 */
        int rx0 = width - 1;
        int rx1 = 0;

        for (int k = 0; k < active; k++) {
            const svg_edge_t *e = &s_edges[s_active[k]];
            float lo = e->x0 < e->x1 ? e->x0 : e->x1;
            float hi = e->x0 < e->x1 ? e->x1 : e->x0;
            int a = svg_floorf(lo);
            int b = svg_ceilf(hi);

            if (a < 0) {
                a = 0;
            }
            if (a > width - 1) {
                a = width - 1;
            }
            if (b > width - 1) {
                b = width - 1;
            }
            if (a < rx0) {
                rx0 = a;
            }
            if (b > rx1) {
                rx1 = b;
            }
        }
        if (rx1 < rx0) {
            continue;
        }

        memset(&s_cov[rx0], 0, sizeof(float) * (size_t)(rx1 - rx0 + 1));

        for (int sub = 0; sub < MAP_SVG_SUBSAMPLES; sub++) {
            float sy = (float)row +
                       ((float)sub + 0.5f) / (float)MAP_SVG_SUBSAMPLES;
            int crossings = 0;
            int winding = 0;
            bool inside = false;
            float span_start = 0.0f;

            for (int k = 0; k < active; k++) {
                const svg_edge_t *e = &s_edges[s_active[k]];
                float ay = e->y0;
                float by = e->y1;
                float t;

                if (crossings >= SVG_MAX_EDGES) {
                    break;      /* 极端的自交图形，丢弃多余交点 */
                }
                if (!((ay <= sy && by > sy) || (by <= sy && ay > sy))) {
                    continue;
                }
                t = (sy - ay) / (by - ay);
                s_cross[crossings].x = e->x0 + t * (e->x1 - e->x0);
                s_cross[crossings].dir = by > ay ? 1 : -1;
                crossings++;
            }

            if (crossings == 0) {
                continue;
            }

            /* 交点按 x 排序（数量很小，插入排序足够） */
            for (int i = 1; i < crossings; i++) {
                svg_cross_t tmp = s_cross[i];
                int j = i - 1;

                while (j >= 0 && s_cross[j].x > tmp.x) {
                    s_cross[j + 1] = s_cross[j];
                    j--;
                }
                s_cross[j + 1] = tmp;
            }

            for (int i = 0; i < crossings; i++) {
                int prev = winding;

                winding += s_cross[i].dir;
                if (!inside && prev == 0 && winding != 0) {
                    inside = true;
                    span_start = s_cross[i].x;
                } else if (inside && prev != 0 && winding == 0) {
                    inside = false;
                    svg_cov_add(s_cov, width, span_start, s_cross[i].x,
                                1.0f / (float)MAP_SVG_SUBSAMPLES);
                }
            }
        }

        {
            uint16_t *row_pixels = canvas->pixels + (size_t)row * (size_t)width;
            float row_bottom = (float)(row + 1);

            for (int x = rx0; x <= rx1; x++) {
                float c = s_cov[x];

                if (c <= 0.0f) {
                    continue;
                }
                if (c > 1.0f) {
                    c = 1.0f;
                }
                row_pixels[x] = svg_blend565(row_pixels[x], color,
                                             (uint32_t)(c * 255.0f + 0.5f));
            }

            /* 丢掉已经扫过的边，保持活动表尽量短 */
            {
                int keep = 0;

                for (int k = 0; k < active; k++) {
                    const svg_edge_t *e = &s_edges[s_active[k]];
                    float ymax = e->y0 > e->y1 ? e->y0 : e->y1;

                    if (ymax > row_bottom) {
                        s_active[keep++] = s_active[k];
                    }
                }
                active = keep;
            }
        }
    }

    s_edge_count = 0;
}

/* ---------------- 图元绘制 ---------------- */

static void svg_fill_path(map_svg_canvas_t *canvas, uint16_t color)
{
    for (int s = 0; s < s_path.subpath_count; s++) {
        const svg_subpath_t *sub = &s_path.subpaths[s];
        int n = sub->count;

        if (n < 3) {
            continue;
        }

        for (int i = 0; i < n; i++) {
            const svg_point_t *a = &s_path.points[sub->start + i];
            const svg_point_t *b = &s_path.points[sub->start + (i + 1) % n];

            svg_emit_edge(a->x, a->y, b->x, b->y);
        }
    }

    svg_flush(canvas, color);
}

static void svg_stroke_path(map_svg_canvas_t *canvas, uint16_t color,
                            float width)
{
    float hw = width * 0.5f;

    if (hw <= 0.01f) {
        return;
    }

    for (int s = 0; s < s_path.subpath_count; s++) {
        const svg_subpath_t *sub = &s_path.subpaths[s];
        int n = sub->count;
        int segments = sub->closed ? n : n - 1;

        if (n < 2 || segments <= 0) {
            continue;
        }

        for (int i = 0; i < segments; i++) {
            const svg_point_t *a = &s_path.points[sub->start + i];
            const svg_point_t *b = &s_path.points[sub->start + (i + 1) % n];
            float dx = b->x - a->x;
            float dy = b->y - a->y;
            float len = sqrtf(dx * dx + dy * dy);
            float ux;
            float uy;
            float nx;
            float ny;
            float ax;
            float ay;
            float bx;
            float by;

            if (len < 0.01f) {
                continue;
            }

            ux = dx / len;
            uy = dy / len;
            nx = -uy * hw;
            ny = ux * hw;

            /* 两端各延长半个线宽，拐点和线段接缝处不会留缺口 */
            ax = a->x - ux * hw;
            ay = a->y - uy * hw;
            bx = b->x + ux * hw;
            by = b->y + uy * hw;

            svg_emit_edge(ax + nx, ay + ny, bx + nx, by + ny);
            svg_emit_edge(bx + nx, by + ny, bx - nx, by - ny);
            svg_emit_edge(bx - nx, by - ny, ax - nx, ay - ny);
            svg_emit_edge(ax - nx, ay - ny, ax + nx, ay + ny);

            if (s_edge_count > SVG_MAX_EDGES - 8) {
                svg_flush(canvas, color);
            }
        }
    }

    svg_flush(canvas, color);
}

static void svg_emit_disc(float cx, float cy, float r, bool ccw)
{
    int segments;
    float px;
    float py;

    if (r <= 0.0f) {
        return;
    }

    segments = (int)(r * 2.0f) + 12;
    if (segments < 16) {
        segments = 16;
    } else if (segments > 48) {
        segments = 48;
    }

    px = cx + r;
    py = cy;

    for (int i = 1; i <= segments; i++) {
        float angle = 2.0f * SVG_PI * (float)i / (float)segments;
        float nx;
        float ny;

        if (!ccw) {
            angle = -angle;
        }
        nx = cx + r * cosf(angle);
        ny = cy + r * sinf(angle);
        svg_emit_edge(px, py, nx, ny);
        px = nx;
        py = ny;
    }
}

static void svg_draw_circle(map_svg_canvas_t *canvas,
                            float cx, float cy, float r,
                            bool has_fill, uint16_t fill_color,
                            bool has_stroke, uint16_t stroke_color,
                            float stroke_width)
{
    if (r <= 0.0f) {
        return;
    }

    if (has_fill) {
        svg_emit_disc(cx, cy, r, true);
        svg_flush(canvas, fill_color);
    }

    if (has_stroke && stroke_width > 0.0f) {
        float ro = r + stroke_width * 0.5f;
        float ri = r - stroke_width * 0.5f;

        if (ri <= 0.01f) {
            svg_emit_disc(cx, cy, ro, true);
        } else {
            /* 外环逆时针、内环顺时针，非零填充得到圆环 */
            svg_emit_disc(cx, cy, ro, true);
            svg_emit_disc(cx, cy, ri, false);
        }
        svg_flush(canvas, stroke_color);
    }
}

/* ---------------- 文档遍历 ---------------- */

static void svg_render_path(map_svg_canvas_t *canvas,
                            const svg_attr_t *attrs, int attr_count)
{
    const svg_attr_t *d = svg_attr_find(attrs, attr_count, "d");
    const svg_attr_t *fill_attr = svg_attr_find(attrs, attr_count, "fill");
    const svg_attr_t *stroke_attr = svg_attr_find(attrs, attr_count, "stroke");
    const svg_attr_t *width_attr = svg_attr_find(attrs, attr_count, "stroke-width");
    uint16_t fill_color = 0;
    uint16_t stroke_color = 0;
    bool has_fill;
    bool has_stroke;
    float width;

    if (d == NULL || d->value_len == 0) {
        return;
    }

    has_fill = svg_parse_color(fill_attr, &fill_color);
    has_stroke = svg_parse_color(stroke_attr, &stroke_color);
    width = svg_attr_number(width_attr, 1.0f);

    svg_path_reset();
    svg_parse_path(d->value, d->value + d->value_len);

    if (has_fill) {
        svg_fill_path(canvas, fill_color);
    } else {
        s_edge_count = 0;
    }

    if (has_stroke && width > 0.0f) {
        svg_stroke_path(canvas, stroke_color, width);
    } else {
        s_edge_count = 0;
    }
}

static void svg_render_circle(map_svg_canvas_t *canvas,
                              const svg_attr_t *attrs, int attr_count)
{
    const svg_attr_t *fill_attr = svg_attr_find(attrs, attr_count, "fill");
    const svg_attr_t *stroke_attr = svg_attr_find(attrs, attr_count, "stroke");
    const svg_attr_t *width_attr = svg_attr_find(attrs, attr_count, "stroke-width");
    uint16_t fill_color = 0;
    uint16_t stroke_color = 0;
    bool has_fill;
    bool has_stroke;
    float cx = svg_attr_number(svg_attr_find(attrs, attr_count, "cx"), 0.0f);
    float cy = svg_attr_number(svg_attr_find(attrs, attr_count, "cy"), 0.0f);
    float r = svg_attr_number(svg_attr_find(attrs, attr_count, "r"), 0.0f);
    float width = svg_attr_number(width_attr, 1.0f);

    has_fill = svg_parse_color(fill_attr, &fill_color);
    has_stroke = svg_parse_color(stroke_attr, &stroke_color);

    svg_draw_circle(canvas, cx, cy, r,
                    has_fill, fill_color,
                    has_stroke, stroke_color, width);
}

bool map_svg_render(map_svg_canvas_t *canvas, const char *svg, uint32_t len)
{
    const char *p;
    const char *end;

    if (canvas == NULL || canvas->pixels == NULL ||
        canvas->width <= 0 || canvas->height <= 0 ||
        canvas->width > MAP_SVG_MAX_SIZE ||
        canvas->height > MAP_SVG_MAX_SIZE || svg == NULL) {
        return false;
    }

    p = svg;
    end = svg + len;

    while (p < end) {
        const char *lt = memchr(p, '<', (size_t)(end - p));
        const char *name;
        const char *name_end;
        svg_attr_t attrs[SVG_MAX_ATTRS];
        int attr_count = 0;

        if (lt == NULL) {
            break;
        }

        name = lt + 1;
        name_end = name;
        while (name_end < end && (svg_is_alpha(*name_end) ||
                                  *name_end == ':')) {
            name_end++;
        }
        if (name_end == name) {
            p = lt + 1;
            continue;
        }

        p = svg_parse_attrs(name_end, end, attrs, &attr_count);

        if (svg_tag_is(name, name_end, "path")) {
            svg_render_path(canvas, attrs, attr_count);
        } else if (svg_tag_is(name, name_end, "circle")) {
            svg_render_circle(canvas, attrs, attr_count);
        }
        /* <svg> 根元素、</svg> 等一律忽略 */
    }

    return true;
}

#endif /* LV_USE_DEMO_MAP */
