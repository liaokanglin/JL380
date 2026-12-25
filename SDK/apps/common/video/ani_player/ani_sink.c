/**
 * @file ani_sink.c
 * @brief Sink factory plus the I420 -> NV12 put/crop helper used by the fb
 *        backend.
 */
#include "ani_sink.h"
#include "ani_player.h"     /* 统一错误码 enum video_player_err */
#include "ani_mem.h"
#include "asm/dcache.h"

#define LOG_TAG_CONST       VIDEO_ANI
#define LOG_TAG             "[ANI]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

#define ANI_YUV_BLACK_Y        16
#define ANI_YUV_BLACK_UV       128

/* 最近一次 blit 耗时, 见 ani_sink.h。 */
u32 ani_sink_last_blit_us;

static void ani_nv12_fill_black(u8 *dst_y, u8 *dst_uv, u32 y_size, u32 uv_size)
{
    if (dst_y && y_size) {
        memset(dst_y, ANI_YUV_BLACK_Y, y_size);
    }
    if (dst_uv && uv_size) {
        memset(dst_uv, ANI_YUV_BLACK_UV, uv_size);
    }
}

/* Copy the top-left copy_w x copy_h region of an I420 picture into an NV12
 * destination; both sizes are even and already clipped to the destination. */
static void ani_i420_to_nv12_blit(const u8 *src, u32 src_w, u32 src_h,
                                  u32 copy_w, u32 copy_h,
                                  u8 *dst_y, u8 *dst_uv, u32 dst_w)
{
    const u8 *u_plane = src + src_w * src_h;
    const u8 *v_plane = u_plane + (src_w / 2) * (src_h / 2);
    u32 row;

    for (row = 0; row < copy_h; row++) {
        memcpy(dst_y + row * dst_w, src + row * src_w, copy_w);
    }

    for (row = 0; row < copy_h / 2; row++) {
        const u8 *u_row = u_plane + row * (src_w / 2);
        const u8 *v_row = v_plane + row * (src_w / 2);
        u8 *out = dst_uv + row * dst_w;

        for (u32 cx = 0; cx < copy_w / 2; cx++) {
            out[cx * 2] = u_row[cx];
            out[cx * 2 + 1] = v_row[cx];
        }
    }
}

/* ------------------------- 快速路径 -------------------------
 * 需 8 字节对齐、宽度为 8 的倍数且启动自检通过, 否则回退逐字节 C。 */

#define ANI_BLIT_ALIGN          8u
#define ANI_BLIT_MIN_W          16u

/* 0 = 逐字节 C，1 = 快速路径（自检决定） */
static u8 ani_blit_mode;
static u8 ani_blit_selftested;
static u8 ani_blit_used_logged;

/* Y 平面整行/整块拷贝：64 位成对搬运（编译器生成 d[] 成对 load/store，2 条/8 字节） */
static void ani_y_copy64(u8 *dst, const u8 *src, u32 n8)
{
    unsigned long long *dp = (unsigned long long *)dst;
    const unsigned long long *sp = (const unsigned long long *)src;

    for (; n8; n8--) {
        *dp++ = *sp++;
    }
}

/* UV 交织：一次消费 4 个 U + 4 个 V，输出 8 字节 u0 v0 u1 v1 u2 v2 u3 v3。
 * 单一表达式让编译器选 uextra/insert，再按 32 位成对写回。 */
static void ani_uv_zip(u8 *dst, const u8 *u, const u8 *v, u32 n8)
{
    for (; n8; n8--) {
        u32 w0 = (u32)u[0] | ((u32)v[0] << 8) | ((u32)u[1] << 16) | ((u32)v[1] << 24);
        u32 w1 = (u32)u[2] | ((u32)v[2] << 8) | ((u32)u[3] << 16) | ((u32)v[3] << 24);

        ((u32 *)dst)[0] = w0;
        ((u32 *)dst)[1] = w1;
        u += 4;
        v += 4;
        dst += 8;
    }
}

/* 对齐条件判断：不满足就整帧回退 C，不做部分汇编 */
static int ani_blit_fast_ok(const u8 *src, const u8 *dst_y, const u8 *dst_uv,
                            u32 src_w, u32 copy_w, u32 dst_w)
{
    u32 a;

    if (ani_blit_mode == 0) {
        return 0;
    }
    a = (u32)src | (u32)dst_y | (u32)dst_uv;
    return ((a & (ANI_BLIT_ALIGN - 1u)) == 0) &&
           ((src_w & 7u) == 0) && ((dst_w & 7u) == 0) &&
           ((copy_w & 7u) == 0) && (copy_w >= ANI_BLIT_MIN_W);
}

static void ani_i420_to_nv12_blit_fast(const u8 *src, u32 src_w, u32 src_h,
                                       u32 copy_w, u32 copy_h,
                                       u8 *dst_y, u8 *dst_uv, u32 dst_w)
{
    const u8 *u_plane = src + src_w * src_h;
    const u8 *v_plane = u_plane + (src_w / 2) * (src_h / 2);
    u32 uv_stride = src_w / 2;
    u32 row;

    /* Y 平面：整幅无行距差时一次拷完，否则逐行 */
    if (src_w == dst_w && copy_w == src_w) {
        ani_y_copy64(dst_y, src, (copy_w * copy_h) / 8);
    } else {
        for (row = 0; row < copy_h; row++) {
            ani_y_copy64(dst_y + row * dst_w, src + row * src_w, copy_w / 8);
        }
    }

    for (row = 0; row < copy_h / 2; row++) {
        const u8 *u_row = u_plane + row * uv_stride;
        const u8 *v_row = v_plane + row * uv_stride;
        u8 *out = dst_uv + row * dst_w;

        ani_uv_zip(out, u_row, v_row, copy_w / 8);
    }
}

/* 语义自检：同一张合成 I420 分别走逐字节 C 与快速路径，逐字节比对。
 * 不一致就永久回退逐字节 C（例如某种布局让成对读写越界或字节序不符）。 */
static void ani_blit_selftest(void)
{
    const u32 tw = 32;
    const u32 th = 32;
    u32 size = tw * th * 3 / 2;
    u8 *src = NULL;
    u8 *ref = NULL;
    u8 *got = NULL;
    u8 *p_src;
    u8 *p_ref;
    u8 *p_got;
    u32 i;

    if (ani_blit_selftested) {
        return;
    }
    ani_blit_selftested = 1;
    ani_blit_mode = 0;

    src = ani_malloc(size + 16);
    ref = ani_malloc(size + 16);
    got = ani_malloc(size + 16);
    if (src == NULL || ref == NULL || got == NULL) {
        log_error("blit selftest alloc failed, use C");
        goto out;
    }
    /* 手工对齐成 8 字节，模拟真实缓冲的基址 */
    p_src = (u8 *)(((u32)src + 7u) & ~7u);
    p_ref = (u8 *)(((u32)ref + 7u) & ~7u);
    p_got = (u8 *)(((u32)got + 7u) & ~7u);

    for (i = 0; i < size; i++) {
        p_src[i] = (u8)(i * 7u + 3u);   /* 每个字节都不同 */
    }
    memset(p_ref, 0, size);
    memset(p_got, 0, size);

    ani_i420_to_nv12_blit(p_src, tw, th, tw, th, p_ref, p_ref + tw * th, tw);

    memset(p_got, 0, size);
    ani_blit_mode = 1;
    ani_i420_to_nv12_blit_fast(p_src, tw, th, tw, th, p_got, p_got + tw * th, tw);
    if (memcmp(p_ref, p_got, size) != 0) {
        ani_blit_mode = 0;
        log_warn("blit fast path selftest FAIL, use byte C");
    } else {
        log_debug("blit fast path selftest ok");
    }

out:
    if (src) {
        ani_free(src);
    }
    if (ref) {
        ani_free(ref);
    }
    if (got) {
        ani_free(got);
    }
}

void ani_nv12_put_i420(u8 *dst_y, u8 *dst_uv, u32 dst_w, u32 dst_h,
                       const struct ani_frame *f)
{
    u32 eff_w;
    u32 eff_h;
    u32 copy_w;
    u32 copy_h;

    if (!dst_y || !dst_uv || !f || !f->yuv || !dst_w || !dst_h) {
        return;
    }

    eff_w = f->disp_w ? f->disp_w : f->coded_w;
    eff_h = f->disp_h ? f->disp_h : f->coded_h;
    if (eff_w > f->coded_w) {
        eff_w = f->coded_w;
    }
    if (eff_h > f->coded_h) {
        eff_h = f->coded_h;
    }

    copy_w = (eff_w < dst_w) ? eff_w : dst_w;
    copy_h = (eff_h < dst_h) ? eff_h : dst_h;
    copy_w &= ~1u;
    copy_h &= ~1u;
    log_debug("blit %ux%u->%ux%u copy=%ux%u mode=%u", f->coded_w, f->coded_h,
              dst_w, dst_h, copy_w, copy_h, ani_blit_mode);

    /* Only the bands the picture does not reach need clearing: the blit below
     * rewrites everything else, so a steady-state frame costs no full memset. */
    if (copy_h < dst_h) {
        u32 y_band = (dst_h - copy_h) * dst_w;
        u32 uv_rows = dst_h / 2 - copy_h / 2;

        ani_nv12_fill_black(dst_y + copy_h * dst_w, dst_uv + (copy_h / 2) * dst_w,
                            y_band, uv_rows * dst_w);
    }
    if (copy_w && copy_w < dst_w) {
        for (u32 row = 0; row < copy_h; row++) {
            memset(dst_y + row * dst_w + copy_w, ANI_YUV_BLACK_Y, dst_w - copy_w);
        }
        for (u32 row = 0; row < copy_h / 2; row++) {
            memset(dst_uv + row * dst_w + copy_w, ANI_YUV_BLACK_UV, dst_w - copy_w);
        }
    }

    if (copy_w && copy_h) {
        if (ani_blit_fast_ok(f->yuv, dst_y, dst_uv, f->coded_w, copy_w, dst_w)) {
            if (!ani_blit_used_logged) {
                ani_blit_used_logged = 1;
                log_debug("blit fast path in use %ux%u", copy_w, copy_h);
            }
            ani_i420_to_nv12_blit_fast(f->yuv, f->coded_w, f->coded_h, copy_w, copy_h,
                                       dst_y, dst_uv, dst_w);
        } else {
            ani_i420_to_nv12_blit(f->yuv, f->coded_w, f->coded_h, copy_w, copy_h,
                                  dst_y, dst_uv, dst_w);
        }
    }
}

/* --------------------------------------------------------------------------
 * Callback backend: NV12 ring owned by the sink, published to a consumer that
 * samples it directly (LVGL/jlgpu).  No fb dependency.
 * ------------------------------------------------------------------------ */

struct ani_sink_cb_ctx {
    ani_sink_frame_cb_t cb;
    void *user;
    u8 num;             /* ring depth */
    u8 cur;             /* next slot to write */
    u32 seq;            /* published frame counter */
    u32 w;
    u32 h;
    u32 y_size;
    u32 uv_size;
    void *alloc[ANI_SINK_CB_BUF_MAX];   /* malloc pointers, for free() */
    u8 *y[ANI_SINK_CB_BUF_MAX];         /* 16-byte aligned Y plane */
    u8 *uv[ANI_SINK_CB_BUF_MAX];        /* 16-byte aligned UV plane */
};

static u8 *ani_cb_align16(void *p)
{
    return (u8 *)(((u32)p + 15u) & ~15u);
}

static void ani_sink_cb_free_bufs(struct ani_sink_cb_ctx *c)
{
    u8 i;

    for (i = 0; i < c->num; i++) {
        if (c->alloc[i]) {
            ani_free(c->alloc[i]);
            c->alloc[i] = NULL;
        }
        c->y[i] = NULL;
        c->uv[i] = NULL;
    }
}

static int ani_sink_cb_alloc_bufs(struct ani_sink_cb_ctx *c, u32 w, u32 h)
{
    u32 y_size = w * h;
    u32 uv_size = y_size / 2u;
    /* 两个平面各自 16 字节对齐，最坏多花 30 字节对齐余量 */
    u32 need = y_size + uv_size + 64u;
    u8 i;

    for (i = 0; i < c->num; i++) {
        u8 *base = (u8 *)ani_malloc(need);
        if (base == NULL) {
            log_error("cb nv12 buf %u alloc %u failed", i, need);
            goto fail;
        }
        c->alloc[i] = base;
        c->y[i] = ani_cb_align16(base);
        c->uv[i] = ani_cb_align16(c->y[i] + y_size);
    }
    c->w = w;
    c->h = h;
    c->y_size = y_size;
    c->uv_size = uv_size;
    log_info("cb nv12 ring %ux%u x%u (y=%u uv=%u)", w, h, c->num,
             c->y_size, c->uv_size);
    return 0;

fail:
    ani_sink_cb_free_bufs(c);
    return -1;
}

static int ani_sink_cb_push(struct ani_sink_cb_ctx *c, const struct ani_frame *f)
{
    u32 w = f->disp_w ? f->disp_w : f->coded_w;
    u32 h = f->disp_h ? f->disp_h : f->coded_h;
    u8 *dst_y;
    u8 *dst_uv;
    struct ani_sink_frame fr;

    if (w == 0 || h == 0 || (w & 1u) || (h & 1u)) {
        return VIDEO_PLAYER_ERR_PARAM;
    }

    if (c->y[0] == NULL) {
        if (ani_sink_cb_alloc_bufs(c, w, h) != 0) {
            return VIDEO_PLAYER_ERR_NO_MEM;
        }
    } else if (c->w != w || c->h != h) {
        /* 中途换分辨率：旧缓冲仍被上层引用，不能就地释放，直接丢弃该帧 */
        log_error("cb res change %ux%u -> %ux%u unsupported", c->w, c->h, w, h);
        return VIDEO_PLAYER_ERR_PARAM;
    }

    dst_y = c->y[c->cur];
    dst_uv = c->uv[c->cur];
    ani_nv12_put_i420(dst_y, dst_uv, w, h, f);
    DcuFlushinvRegion((unsigned int *)dst_y, c->y_size);
    DcuFlushinvRegion((unsigned int *)dst_uv, c->uv_size);

    fr.y = dst_y;
    fr.uv = dst_uv;
    fr.width = w;
    fr.height = h;
    fr.y_stride = w;
    fr.uv_stride = w;
    fr.seq = ++c->seq;
    c->cur = (u8)((c->cur + 1u) % c->num);

    if (c->cb) {
        c->cb(c->user, &fr);
    }
    return VIDEO_PLAYER_OK;
}

static void *ani_sink_cb_open(const struct ani_sink_cfg *cfg)
{
    struct ani_sink_cb_ctx *c = (struct ani_sink_cb_ctx *)ani_malloc(sizeof(*c));

    if (c == NULL) {
        return NULL;
    }
    memset(c, 0, sizeof(*c));
    c->cb = cfg->frame_cb;
    c->user = cfg->user;
    c->num = cfg->buf_num ? cfg->buf_num : ANI_SINK_CB_BUF_NUM;
    if (c->num > ANI_SINK_CB_BUF_MAX) {
        c->num = ANI_SINK_CB_BUF_MAX;
    }
    return c;
}

static void ani_sink_cb_close(void *opaque)
{
    struct ani_sink_cb_ctx *c = (struct ani_sink_cb_ctx *)opaque;

    if (c == NULL) {
        return;
    }
    ani_sink_cb_free_bufs(c);
    ani_free(c);
}

int ani_sink_create(struct ani_sink *s, const struct ani_sink_cfg *cfg)
{
    if (s == NULL || cfg == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    /* 只有 fb 后端需要显示区域；空后端/回调后端允许宽高为 0。 */
    if (cfg->mode == ANI_SINK_MODE_FB_DIRECT &&
        (cfg->width == 0 || cfg->height == 0 ||
         cfg->x < 0 || cfg->y < 0)) {
        return VIDEO_PLAYER_ERR_PARAM;
    }

    memset(s, 0, sizeof(*s));
    s->mode = cfg->mode;

    switch (cfg->mode) {
    case ANI_SINK_MODE_FB_DIRECT:
        /* 先做语义自检，决定 blit 走哪一档 */
        ani_blit_selftest();
        s->ctx = ani_sink_fb_open(cfg);
        break;
    case ANI_SINK_MODE_NULL:
        /* 非空占位：push 直接丢弃画面，只保留解码统计 */
        s->ctx = s;
        log_info("sink: decode-only, frames dropped");
        break;
    case ANI_SINK_MODE_CALLBACK:
        ani_blit_selftest();
        s->ctx = ani_sink_cb_open(cfg);
        if (s->ctx) {
            log_info("sink: nv12 callback, %u buffers",
                     ((struct ani_sink_cb_ctx *)s->ctx)->num);
        }
        break;
    default:
        log_error("bad sink mode %u", cfg->mode);
        return VIDEO_PLAYER_ERR_SINK_MODE;
    }

    if (s->ctx == NULL) {
        log_error("sink mode %u open failed", cfg->mode);
        return VIDEO_PLAYER_ERR_SINK_OPEN;
    }
    log_debug("sink created: mode=%u %ux%u at %d,%d", cfg->mode, cfg->width,
              cfg->height, cfg->x, cfg->y);
    return VIDEO_PLAYER_OK;
}

int ani_sink_push(struct ani_sink *s, const struct ani_frame *f)
{
    if (s == NULL || s->ctx == NULL || f == NULL || f->yuv == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }

    switch (s->mode) {
    case ANI_SINK_MODE_FB_DIRECT:
        return ani_sink_fb_push(s->ctx, f);
    case ANI_SINK_MODE_NULL:
        return VIDEO_PLAYER_OK;
    case ANI_SINK_MODE_CALLBACK:
        return ani_sink_cb_push(s->ctx, f);
    default:
        return VIDEO_PLAYER_ERR_SINK_MODE;
    }
}

int ani_sink_ext_setup(struct ani_sink *s, u32 need, u8 **curr, u8 **ref,
                       u32 *slot_size)
{
    if (s == NULL || s->ctx == NULL || curr == NULL || ref == NULL ||
        slot_size == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    switch (s->mode) {
    case ANI_SINK_MODE_FB_DIRECT:
        return ani_sink_fb_ext_setup(s->ctx, need, curr, ref, slot_size);
    default:
        return VIDEO_PLAYER_ERR_SINK_MODE;
    }
}

int ani_sink_ext_publish(struct ani_sink *s, const struct ani_frame *f)
{
    if (s == NULL || s->ctx == NULL || f == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    switch (s->mode) {
    case ANI_SINK_MODE_FB_DIRECT:
        return ani_sink_fb_ext_publish(s->ctx, f);
    default:
        return VIDEO_PLAYER_ERR_SINK_MODE;
    }
}

void ani_sink_ext_reset(struct ani_sink *s)
{
    if (s == NULL || s->ctx == NULL) {
        return;
    }
    if (s->mode == ANI_SINK_MODE_FB_DIRECT) {
        ani_sink_fb_ext_reset(s->ctx);
    }
}

void ani_sink_close(struct ani_sink *s)
{
    if (s == NULL) {
        return;
    }

    if (s->ctx) {
        if (s->mode == ANI_SINK_MODE_FB_DIRECT) {
            ani_sink_fb_close(s->ctx);
        } else if (s->mode == ANI_SINK_MODE_CALLBACK) {
            ani_sink_cb_close(s->ctx);
        }
        s->ctx = NULL;
    }
}
