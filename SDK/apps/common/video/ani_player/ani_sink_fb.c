/**
 * @file ani_sink_fb.c
 * @brief fb-direct sink: 1:1 crop + NV12 copy into a screen framebuffer, no
 *        scaling (anything beyond the target rect is clipped).
 */
#include "ani_sink.h"
#include "ani_player.h"     /* 统一错误码 enum video_player_err */
#include "ani_mem.h"
#include "fb.h"
#include "asm/dcache.h"

#define LOG_TAG_CONST       VIDEO_ANI
#define LOG_TAG             "[ANI]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

struct ani_sink_fb {
    void *fb;
    u16 w;
    u16 h;
    const char *name;       /* fb name, for the fb5 pool size hook */
    u8  ext_enabled;        /* cfg.ext_output requested */
    u8  ext_active;         /* ani_sink_fb_ext_setup() succeeded */
    u8 *ext_curr;           /* decoder current/output slot (published) */
    u8 *ext_ref;            /* decoder reference-DPB slot (pinned) */
    u32 ext_slot_size;      /* usable bytes per slot (from the fb pool hook) */
    struct fb_map_user ext_curr_map;
    struct fb_map_user ext_ref_map;
};

/* video_dec.c 的 fb5 缓冲池强定义；其他方案链接时该符号为 0（弱引用），
 * 此时无法确认显存块够大，MP4 零拷贝共享输出不启用。 */
extern u32 fb_virtual_user_buffer_size(const char *fb_name, void *buf)
__attribute__((weak));

/* jiffies_usec() 约 21.8 分钟回绕, 跨半周期会返回负值, 这里钳 0。 */
static u32 ani_sink_us_since(u32 t0_us)
{
    int off_us = jiffies_usec2offset((unsigned long)t0_us, jiffies_usec());

    return (off_us > 0) ? (u32)off_us : 0;
}

void *ani_sink_fb_open(const struct ani_sink_cfg *cfg)
{
    struct ani_sink_fb *ctx;
    struct fb_draw_info info;
    const char *name = cfg->fb_name ? cfg->fb_name : ANI_SINK_FB_NAME_DEFAULT;

    ctx = malloc(sizeof(*ctx));
    if (ctx == NULL) {
        return NULL;
    }
    memset(ctx, 0, sizeof(*ctx));

    memset(&info, 0, sizeof(info));
    info.name = (char *)name;
    info.x = (u16)cfg->x;
    info.y = (u16)cfg->y;
    info.width = cfg->width;
    info.height = cfg->height;
    /* v_xres/v_yres: VO needs them to locate the UV plane. */
    info.real_width = cfg->width;
    info.real_height = cfg->height;
    info.format = FB_COLOR_FORMAT_YUV420P;   /* NV12 */
    info.fb_num = ANI_SINK_FB_NUM;
    info.combine = 1;

    ctx->fb = fb_draw_open(&info);
    if (ctx->fb == NULL) {
        log_error("fb_draw_open(%s %ux%u) failed", name, cfg->width, cfg->height);
        free(ctx);
        return NULL;
    }
    ctx->w = cfg->width;
    ctx->h = cfg->height;
    ctx->name = name;
    ctx->ext_enabled = cfg->ext_output;

    log_info("fb sink %s %ux%u at %d,%d", name, ctx->w, ctx->h, cfg->x, cfg->y);
    return ctx;
}

/* --------------------------------------------------------------------------
 * MP4 零拷贝共享输出（与 kid_wt_video_h264.c 的 fb5 方案同构）
 *
 * fb5 是双缓冲 (fb_num=2)：槽 A = 解码器"当前帧"，直接重建并送显；槽 B =
 * 解码器唯一一张内部参考帧。两块显存就是两张 DPB，解码器不再 malloc 帧。
 * 参考帧必须保持平面 I420（下一帧运动补偿要读），所以只有 A 原地重排成 NV12；
 * 解码库在把当前帧标为参考时已先拷贝到内部 donor(槽 B)，因此改 A 是安全的。
 * ------------------------------------------------------------------------ */

/* 单块 I420 -> NV12 原地重排，仅 320x240。环走置换，逆映射 g(p)=p/2(偶) /
 * half+(p-1)/2(奇)；leader 表是 g 在 N=38400 下的全部 34 个环最小元素
 * (与 kid_wt_video_h264.c 同一张表)。 */
static const u16 ani_i420_nv12_leaders_320x240[] = {
    0, 1, 3, 5, 7, 9, 11, 13, 19, 21, 23, 29, 39, 43, 47, 53, 57,
    95, 133, 141, 209, 215, 235, 247, 329, 423, 817, 893, 987,
    2021, 2679, 4085, 6251, 38399,
};

static void ani_i420_to_nv12_inplace_320x240(u8 *frame)
{
    u32 n = 320u * 240u / 2u;   /* 色度区字节数 */
    u32 half = n / 2;           /* 单个色度平面大小 */
    u8 *a = frame + 320u * 240u;
    u32 k;

    for (k = 0; k < ARRAY_SIZE(ani_i420_nv12_leaders_320x240); k++) {
        u32 start = ani_i420_nv12_leaders_320x240[k];
        u32 cur = start;
        u8 tmp = a[cur];

        for (;;) {
            u32 next = (cur & 1u) ? (half + ((cur - 1u) >> 1)) : (cur >> 1);

            if (next == start) {
                a[cur] = tmp;
                break;
            }
            a[cur] = a[next];
            cur = next;
        }
    }
}

int ani_sink_fb_ext_setup(void *opaque, u32 need, u8 **curr, u8 **ref,
                          u32 *slot_size)
{
    struct ani_sink_fb *ctx = (struct ani_sink_fb *)opaque;
    struct fb_map_user m0;
    struct fb_map_user m1;
    u32 s0 = 0;
    u32 s1 = 0;

    if (ctx == NULL || ctx->fb == NULL || !ctx->ext_enabled ||
        curr == NULL || ref == NULL || slot_size == NULL || need == 0) {
        return -1;
    }
    if (ctx->ext_active) {
        *curr = ctx->ext_curr;
        *ref = ctx->ext_ref;
        *slot_size = ctx->ext_slot_size;
        return 0;
    }

    /* 第一次 getmap 拿当前槽，第二次拿参考槽：validate_get_buffer() 会返回
     * 另一块并把 fh->buf_locked 指向它（参考槽从此不再交给显示消费者）。 */
    memset(&m0, 0, sizeof(m0));
    memset(&m1, 0, sizeof(m1));
    if (fb_draw_getmap(ctx->fb, &m0) != 0 || m0.baddr == NULL) {
        log_error("%s: getmap curr failed", __func__);
        return -1;
    }
    if (fb_draw_getmap(ctx->fb, &m1) != 0 || m1.baddr == NULL) {
        log_error("%s: getmap ref failed", __func__);
        goto fail_idle0;
    }
    if (m0.baddr == m1.baddr || m0.uv_baddr != NULL || m1.uv_baddr != NULL ||
        (((u32)m0.baddr | (u32)m1.baddr) & 15u) != 0u) {
        log_error("%s: bad slots curr=%p ref=%p uv=%p/%p", __func__,
                  m0.baddr, m1.baddr, m0.uv_baddr, m1.uv_baddr);
        goto fail_idle_both;
    }

    if (fb_virtual_user_buffer_size != NULL) {
        s0 = fb_virtual_user_buffer_size(ctx->name, m0.baddr);
        s1 = fb_virtual_user_buffer_size(ctx->name, m1.baddr);
    }
    if (s0 < need || s1 < need) {
        log_warn("%s: slot too small (%u/%u < %u), ext off", __func__,
                 (unsigned)s0, (unsigned)s1, (unsigned)need);
        goto fail_idle_both;
    }

    ctx->ext_curr = m0.baddr;
    ctx->ext_ref = m1.baddr;
    ctx->ext_slot_size = s0 < s1 ? s0 : s1;
    ctx->ext_curr_map = m0;
    ctx->ext_ref_map = m1;
    ctx->ext_active = 1;

    *curr = ctx->ext_curr;
    *ref = ctx->ext_ref;
    *slot_size = ctx->ext_slot_size;
    log_info("%s: ext slots curr=%p ref=%p size=%u", __func__,
             ctx->ext_curr, ctx->ext_ref, (unsigned)ctx->ext_slot_size);
    return 0;

fail_idle_both:
    /* 只把状态改回 IDLE，不走 putmap（参考槽内容不是可显示画面）。 */
    (void)dev_ioctl(ctx->fb, FBIOPUT_FBUFFER_IDLE, (u32)&m1);
fail_idle0:
    (void)dev_ioctl(ctx->fb, FBIOPUT_FBUFFER_IDLE, (u32)&m0);
    return -1;
}

int ani_sink_fb_ext_publish(void *opaque, const struct ani_frame *f)
{
    struct ani_sink_fb *ctx = (struct ani_sink_fb *)opaque;
    u8 *dst_y;
    u8 *dst_uv;
    u32 y_size;
    u32 uv_size;

    if (ctx == NULL || !ctx->ext_active || f == NULL || f->yuv == NULL) {
        return -1;
    }

    y_size = (u32)ctx->w * ctx->h;
    uv_size = y_size / 2u;

    if (f->yuv == ctx->ext_curr) {
        /* 解码器直接重建进当前槽：原地重排。几何必须与 fb 完全一致，
         * 否则重排/显示都会按错误 stride 读。 */
        if (f->coded_w != ctx->w || f->coded_h != ctx->h) {
            log_error("%s: coded %ux%u != fb %ux%u", __func__,
                      f->coded_w, f->coded_h, ctx->w, ctx->h);
            return -2;
        }
        ani_i420_to_nv12_inplace_320x240(ctx->ext_curr);
    } else {
        /* 解码器回退到内部当前帧（外部缓冲不足/SPS 变大）：拷贝到当前槽再送显。 */
        dst_y = ctx->ext_curr_map.baddr;
        dst_uv = ctx->ext_curr_map.uv_baddr ? ctx->ext_curr_map.uv_baddr
                 : (ctx->ext_curr_map.baddr + y_size);
        ani_nv12_put_i420(dst_y, dst_uv, ctx->w, ctx->h, f);
    }

    DcuFlushinvRegion((unsigned int *)ctx->ext_curr, y_size);
    DcuFlushinvRegion((unsigned int *)(ctx->ext_curr + y_size), uv_size);
    fb_draw_putmap(ctx->fb, &ctx->ext_curr_map);
    return 1;
}

void ani_sink_fb_ext_reset(void *opaque)
{
    struct ani_sink_fb *ctx = (struct ani_sink_fb *)opaque;

    if (ctx == NULL || !ctx->ext_active) {
        return;
    }
    /* 参考槽从未 putmap，只恢复状态；当前槽最后一帧已正常送显。 */
    (void)dev_ioctl(ctx->fb, FBIOPUT_FBUFFER_IDLE, (u32)&ctx->ext_ref_map);
    ctx->ext_active = 0;
    ctx->ext_curr = NULL;
    ctx->ext_ref = NULL;
}

int ani_sink_fb_push(void *opaque, const struct ani_frame *f)
{
    struct ani_sink_fb *ctx = (struct ani_sink_fb *)opaque;
    struct fb_map_user map;
    u32 dst_w = ctx->w;
    u32 dst_h = ctx->h;
    u32 y_size = dst_w * dst_h;
    u32 uv_size = dst_w * dst_h / 2;
    u32 t_us;
    u8 *dst_y;
    u8 *dst_uv;

    if (ctx->fb == NULL || f->yuv == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }

    memset(&map, 0, sizeof(map));
    if (fb_draw_getmap(ctx->fb, &map) != 0 || map.baddr == NULL) {
        log_error("fb getmap failed");
        return VIDEO_PLAYER_ERR_SINK_PUSH;
    }

    dst_y = map.baddr;
    dst_uv = map.uv_baddr ? map.uv_baddr : (map.baddr + dst_w * dst_h);

    /* Crop to the target rect; margins are letterboxed by the helper. */
    t_us = (u32)jiffies_usec();
    ani_nv12_put_i420(dst_y, dst_uv, dst_w, dst_h, f);
    ani_sink_last_blit_us = ani_sink_us_since(t_us);

    DcuFlushinvRegion((unsigned int *)dst_y, y_size);
    DcuFlushinvRegion((unsigned int *)dst_uv, uv_size);

    fb_draw_putmap(ctx->fb, &map);
    log_debug("fb push %ux%u blit=%uus", dst_w, dst_h, ani_sink_last_blit_us);
    return 0;
}

void ani_sink_fb_close(void *opaque)
{
    struct ani_sink_fb *ctx = (struct ani_sink_fb *)opaque;

    if (ctx == NULL) {
        return;
    }
    /* 参考槽可能仍处于 LOCK（ext 模式），先释放再拆 fb。 */
    ani_sink_fb_ext_reset(ctx);
    if (ctx->fb) {
        fb_draw_close(ctx->fb);
        ctx->fb = NULL;
    }
    free(ctx);
}
