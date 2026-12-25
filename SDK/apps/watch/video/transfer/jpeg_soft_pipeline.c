/*
 * jpeg_soft_pipeline.c — 软件 JPEG 解码, 逐 16 行(一个 MCU 行)回调输出
 *
 * 用途: 受限内存大尺寸拍照方案的第二段。
 *   sensor JPEG 由本模块软解(CPU, 不占 JPEG 硬件模块), 每解完 16 行就回调一次,
 *   把这段 NV12 交给后续 IMC 放大 + 硬件编码, 全程不落整帧 YUV。
 *
 * 复用 TJpgDec(tjpgd.c) 与 kid_wt_video.c 的 "IDCT 块直写 NV12" 范式
 * (跳过 RGB888 往返)。支持 4:2:0(msy==2, 输出 NV12) 与 4:2:2(msy==1, 输出 packed UYVY)。
 *
 * 与 kid_wt_video.c 的差异: kid_wt 把每 MCU 直接写进 fb 的整帧缓冲;
 * 本模块把每个 MCU 行(16 行)写进调用者给的"段缓冲", 每段末尾回调一次。
 */

#include "system/includes.h"
#include "malloc.h"
#include "app_config.h"
#include "app_camera_mpi.h"
#include "tjpgd.h"

/* H264 intercom builds do not use this module; only the oversize-photo path
 * does. Compile the whole implementation out there to avoid the 12KB static
 * TJpgDec pool (g_jd_pool) sitting in .bss. The condition is the vstream H264
 * combination (KWT_USE_H264 alone is also used by non-vstream builds). */
#if !(TCFG_VSTREAM_TRANSFER && KWT_USE_H264)

#define JPSEG_MCU_H      16u        /* 4:2:0 MCU 高 = 16 行 */
#define JPSEG_SEG_LINES  16u        /* 每段输出行数 */

/* TJpgDec 输入流状态 */
typedef struct {
    const u8 *data;
    u32       len;
    u32       off;
} jpseg_in_t;

/* 每段(16行)回调; 返回 0 继续解码, 非 0 中止。
 * seg_y: 段内 Y 平面 (lines 行, stride = stride)
 * seg_uv: 段内 UV 平面 (NV12 交错, lines/2 行, stride = stride) */
typedef int (*jpeg_soft_feed_cb)(void *ctx, const u8 *seg_y, const u8 *seg_uv,
                                 u32 stride, u32 lines);

static JDEC g_jd;
/* 12KB 池, 与 kid_wt_video.c 同款: JD_SZBUF 512 + 表 + MCU buf + 快速 huffman LUT */
static u32  g_jd_pool[3072];

static u8  *g_seg_y;
static u8  *g_seg_uv;
static u32  g_seg_w;
static jpeg_soft_feed_cb g_seg_cb;
static void *g_seg_cb_ctx;

static size_t jpseg_infunc(JDEC *jd, u8 *buf, size_t want)
{
    jpseg_in_t *in = (jpseg_in_t *)jd->device;
    u32 n = in->len - in->off;

    if (n > want) {
        n = want;
    }
    if (buf) {
        memcpy(buf, in->data + in->off, n);
    }
    in->off += n;
    return n;   /* 0 = 流结束 */
}

static inline u8 jpseg_clip16(int v)
{
    return (u8)(v < 0 ? 0 : (v > 255 ? 255 : v));
}

/* 把一个 MCU (16x16, 420) 的 IDCT 块写进段缓冲的第 0..max_lines-1 行。
 * x: 图像列偏移(0..w-16)。段缓冲每轮复用, 段内行号即 MCU 内行号(by)。
 * max_lines: 本段有效行数(末段可能 <16, 需为偶数)。 */
static void jpseg_mcu_to_seg_420(JDEC *jd, unsigned int x, unsigned int max_lines)
{
    const int16_t *Y0 = jd->mcubuf;      /* 4 luma blocks, raster ordered */
    const int16_t *Y1 = Y0 + 64;
    const int16_t *Y2 = Y1 + 64;
    const int16_t *Y3 = Y2 + 64;
    const int16_t *Cb = Y3 + 64;         /* chroma (half-res for 4:2:0) */
    const int16_t *Cr = Cb + 64;
    u32 w = g_seg_w;
    unsigned int rx = (x + 16u <= w) ? 16u : (w - x);   /* 右边界裁剪 */
    unsigned int ry = (max_lines < 16u) ? max_lines : 16u;
    unsigned int by, bx;

    /* Y 平面 */
    for (by = 0; by < ry; by++) {
        u8 *y_out = g_seg_y + by * w + x;
        unsigned int br = by & 7u;                     /* 8x8 块内行号 */
        const int16_t *blkL, *blkR;
        if (by < 8u) {
            blkL = Y0 + br * 8;
            blkR = Y1 + br * 8;
        } else {
            blkL = Y2 + br * 8;
            blkR = Y3 + br * 8;
        }
        for (bx = 0; bx < 8u; bx++) {
            if (bx < rx) {
                y_out[bx] = jpseg_clip16(blkL[bx]);
            }
            if (bx + 8u < rx) {
                y_out[bx + 8u] = jpseg_clip16(blkR[bx]);
            }
        }
    }

    /* UV 平面: NV12 交错, 8x8 chroma 块 -> lines/2 行 */
    for (by = 0; by < ry / 2u; by++) {
        u8 *uv_row = g_seg_uv + by * w + (x >> 1) * 2u;
        const int16_t *cb = Cb + by * 8;
        const int16_t *cr = Cr + by * 8;
        for (bx = 0; bx < rx / 2u; bx++) {
            uv_row[bx * 2u]     = jpseg_clip16(cb[bx]);
            uv_row[bx * 2u + 1u] = jpseg_clip16(cr[bx]);
        }
    }
}

/* 把一个 MCU (16x8, 422) 转成 packed UYVY, 写到段缓冲第 seg_row 行起。
 * 422 的 mcubuf = [Y0(px0..7)][Y1(px8..15)][Cb(8x8)][Cr(8x8)], chroma 半宽全高。
 * UYVY 布局: 每 2 像素 4 字节 = U Y(2i) V Y(2i+1)。段缓冲为 packed, 2 字节/像素。 */
static void jpseg_mcu_to_seg_422(JDEC *jd, unsigned int x, unsigned int seg_row)
{
    const int16_t *Y0 = jd->mcubuf;      /* px 0..7 */
    const int16_t *Y1 = Y0 + 64;         /* px 8..15 */
    const int16_t *Cb = Y1 + 64;
    const int16_t *Cr = Cb + 64;
    u32 w = g_seg_w;
    unsigned int by, i;

    for (by = 0; by < 8u; by++) {
        u8 *row = g_seg_y + ((u32)seg_row + by) * w * 2u;
        for (i = 0; i < 8u; i++) {
            unsigned int idx = 2u * i;
            int yv0, yv1;
            u8 *p = row + (x + idx) * 2u;

            if (idx < 8u) {
                yv0 = Y0[by * 8 + idx];
                yv1 = Y0[by * 8 + idx + 1u];
            } else {
                yv0 = Y1[by * 8 + idx - 8u];
                yv1 = Y1[by * 8 + idx - 7u];
            }
            p[0] = jpseg_clip16(Cb[by * 8 + i]);   /* U */
            p[1] = jpseg_clip16(yv0);              /* Y(2i) */
            p[2] = jpseg_clip16(Cr[by * 8 + i]);   /* V */
            p[3] = jpseg_clip16(yv1);              /* Y(2i+1) */
        }
    }
}

/*
 * 软解一帧 JPEG, 逐 16 行回调输出 NV12。
 *   jpeg/len   : 输入 JPEG 数据 (需整帧)
 *   seg_buf    : 段缓冲。420(NV12) 需 width*16*3/2 字节; 422(packed UYVY) 需 width*16*2 字节。
 *   seg_buf_sz : 段缓冲大小
 *   cb/ctx     : 每 16 行回调
 * 返回 0 成功; <0 失败。
 */
int jpeg_soft_decode_16line(const u8 *jpeg, u32 len,
                            u8 *seg_buf, u32 seg_buf_sz,
                            jpeg_soft_feed_cb cb, void *ctx)
{
    jpseg_in_t in;
    JRESULT jr;
    u32 w, h, need, mcu_lines, rows_per_seg;
    unsigned int x, y;
    uint16_t rst, rsc;
    int cb_ret = 0;

    if (!jpeg || !len || !seg_buf || !cb) {
        return -1;
    }

    in.data = jpeg;
    in.len  = len;
    in.off  = 0;

    memset(&g_jd, 0, sizeof(g_jd));
    jr = jd_prepare(&g_jd, jpseg_infunc, g_jd_pool, sizeof(g_jd_pool), &in);
    if (jr != JDR_OK) {
        printf("[jpseg] jd_prepare failed r=%d len=%u\n", jr, len);
        return -1;
    }
    if (g_jd.msx != 2 || (g_jd.msy != 2 && g_jd.msy != 1)) {
        printf("[jpseg] unsupported sampling msx=%u msy=%u\n", g_jd.msx, g_jd.msy);
        return -1;
    }

    w = g_jd.width;
    h = g_jd.height;
    /* 段固定 16 行: 420 = 1 个 MCU 行(16行); 422 = 2 个 MCU 行(各 8 行) */
    mcu_lines = (u32)g_jd.msy * 8u;      /* 420:16, 422:8 */
    rows_per_seg = (g_jd.msy == 2) ? 1u : 2u;
    /* 420: NV12 = w*16*3/2; 422: packed UYVY = w*16*2 */
    need = w * JPSEG_SEG_LINES * (g_jd.msy == 2 ? 3u : 4u) / 2u;
    if (seg_buf_sz < need) {
        printf("[jpseg] seg buf too small: %u < %u (w=%u)\n", seg_buf_sz, need, w);
        return -1;
    }

    g_seg_y = seg_buf;
    g_seg_uv = (g_jd.msy == 2) ? (seg_buf + w * JPSEG_SEG_LINES) : NULL;
    g_seg_w = w;
    g_seg_cb = cb;
    g_seg_cb_ctx = ctx;

    g_jd.scale = 0;
    g_jd.dcv[2] = g_jd.dcv[1] = g_jd.dcv[0] = 0;
    rst = rsc = 0;

    /* 段 = 16 行: 420 一次解 1 个 MCU 行; 422 一次解 2 个 MCU 行(各 8 行) */
    for (y = 0; y < h; y += JPSEG_SEG_LINES) {
        u32 lines = h - y;
        u32 r;
        if (lines > JPSEG_SEG_LINES) {
            lines = JPSEG_SEG_LINES;
        }

        for (r = 0; r < rows_per_seg; r++) {
            u32 seg_row = r * mcu_lines;
            for (x = 0; x < w; x += 16u) {
                if (g_jd.nrst && rst++ == g_jd.nrst) {
                    jr = jd_restart(&g_jd, rsc++);
                    if (jr != JDR_OK) {
                        printf("[jpseg] jd_restart failed r=%d @(%u,%u)\n", jr, x, y);
                        return -1;
                    }
                    rst = 1;
                }
                jr = jd_mcu_load(&g_jd);
                if (jr != JDR_OK) {
                    printf("[jpseg] jd_mcu_load failed r=%d @(%u,%u)\n", jr, x, y);
                    return -1;
                }
                if (g_jd.msy == 2) {
                    jpseg_mcu_to_seg_420(&g_jd, x, lines);
                } else {
                    jpseg_mcu_to_seg_422(&g_jd, x, seg_row);
                }
            }
        }

        /* 段末尾: 把这段 lines 行交给后续(IMC 放大 + 硬件编码) */
        cb_ret = g_seg_cb(g_seg_cb_ctx, g_seg_y, g_seg_uv, w, lines);
        if (cb_ret != 0) {
            printf("[jpseg] feed cb aborted at y=%u ret=%d\n", y, cb_ret);
            return -1;
        }
    }

    return 0;
}

/* ============================================================================
 * 整帧软解: IDCT 块直写调用者提供的 NV12 平面
 * ============================================================================ */

static u8 *g_frame_y;
static u8 *g_frame_uv;
static u32  g_frame_stride;
static u32  g_frame_w;
static u32  g_frame_h;
static u32  g_frame_down = 1;   /* 1 = 全尺寸; 4 = 宽高各 /4 (PIP 显示) */

/* RGB888 MCU → NV12。g_frame_down 控制输出尺寸: 每 down x down 个源像素取
 * 左上角一个 Y, 每 2*down 个源像素取一个 UV 对 (420 输出)。down=1 即原来的
 * 逐像素路径; 4:2:2/灰度等走通用 jd_decomp 的流据此缩进 80x60。 */
static int jpseg_bgr_to_nv12_outfunc(JDEC *jd, void *bitmap, JRECT *rect)
{
    const u8 *bgr = (const u8 *)bitmap;
    u32 w = (u32)rect->right - rect->left + 1;
    u32 h = (u32)rect->bottom - rect->top + 1;
    u8 *y_plane = g_frame_y;
    u8 *uv_plane = g_frame_uv;
    u32 stride = g_frame_stride;
    u32 down = g_frame_down;
    u32 x, y;

    (void)jd;

    if (!y_plane || !uv_plane) {
        return 0;
    }

    for (y = 0; y < h; y += down) {
        u32 img_y = (rect->top + y) / down;      /* 输出行 */
        const u8 *row = bgr + y * w * 3;
        u8 *y_out = y_plane + img_y * stride;
        for (x = 0; x < w; x += down) {
            u32 img_x = (rect->left + x) / down; /* 输出列 */
            const u8 *p = row + x * 3;
            int b = p[0], g = p[1], r = p[2];

            y_out[img_x] = (u8)(((66 * r + 129 * g + 25 * b + 128) >> 8) + 16);
            if ((img_x & 1) == 0 && (img_y & 1) == 0) {
                u32 uv_off = (img_y >> 1) * stride + (img_x >> 1) * 2;
                uv_plane[uv_off]     = (u8)(((-38 * r - 74 * g + 112 * b + 128) >> 8) + 128);
                uv_plane[uv_off + 1] = (u8)(((112 * r - 94 * g - 18 * b + 128) >> 8) + 128);
            }
        }
    }
    return 1;
}

/* MCU 直写: down=1 全尺寸写入; down=4 每 4x4 源像素取 1 个 (宽高各 /4),
 * 用于把远端画面缩进 80x60 的 PIP framebuffer (320x240 / 4)。 */
static void jpseg_mcu_to_frame_420(JDEC *jd, unsigned int x, unsigned int y, unsigned int down)
{
    const int16_t *Y0 = jd->mcubuf;
    const int16_t *Y1 = Y0 + 64;
    const int16_t *Y2 = Y1 + 64;
    const int16_t *Y3 = Y2 + 64;
    const int16_t *Cb = Y3 + 64;
    const int16_t *Cr = Cb + 64;
    u8 *y_plane = g_frame_y;
    u8 *uv_plane = g_frame_uv;
    u32 stride = g_frame_stride;
    unsigned int rx, ry;
    unsigned int ox, oy, orx, ory, orx_uv, ory_uv;
    unsigned int i, j;

    if (!y_plane || !uv_plane) {
        return;
    }

    rx = (x + 16u <= g_frame_w) ? 16u : (g_frame_w - x);
    ry = (y + 16u <= g_frame_h) ? 16u : (g_frame_h - y);

    ox = x / down;
    oy = y / down;
    orx = (rx + down - 1u) / down;
    ory = (ry + down - 1u) / down;

    for (j = 0; j < ory; j++) {
        u8 *y_out = y_plane + (oy + j) * stride + ox;
        unsigned int src_by = j * down;
        unsigned int br = src_by & 7u;
        const int16_t *blkL, *blkR;

        if (src_by < 8u) {
            blkL = Y0 + br * 8;
            blkR = Y1 + br * 8;
        } else {
            blkL = Y2 + br * 8;
            blkR = Y3 + br * 8;
        }
        for (i = 0; i < orx; i++) {
            unsigned int src_bx = i * down;
            y_out[i] = jpseg_clip16(src_bx < 8u ? blkL[src_bx] : blkR[src_bx - 8u]);
        }
    }

    orx_uv = ((rx / 2u) + down - 1u) / down;
    ory_uv = ((ry / 2u) + down - 1u) / down;
    for (j = 0; j < ory_uv; j++) {
        u8 *uv_row = uv_plane + ((y >> 1) / down + j) * stride + ((x >> 1) / down) * 2u;
        const int16_t *cb = Cb + (j * down) * 8;
        const int16_t *cr = Cr + (j * down) * 8;

        for (i = 0; i < orx_uv; i++) {
            unsigned int src_bx = i * down;
            uv_row[i * 2u]     = jpseg_clip16(cb[src_bx]);
            uv_row[i * 2u + 1u] = jpseg_clip16(cr[src_bx]);
        }
    }
}

static JRESULT jpseg_decomp_frame_420(JDEC *jd, unsigned int down)
{
    const unsigned int mx = 16, my = 16;
    unsigned int x, y;
    uint16_t rst, rsc;
    JRESULT rc;

    jd->scale = 0;
    jd->dcv[2] = jd->dcv[1] = jd->dcv[0] = 0;
    rst = rsc = 0;

    for (y = 0; y < jd->height; y += my) {
        for (x = 0; x < jd->width; x += mx) {
            if (jd->nrst && rst++ == jd->nrst) {
                rc = jd_restart(jd, rsc++);
                if (rc != JDR_OK) {
                    return rc;
                }
                rst = 1;
            }
            rc = jd_mcu_load(jd);
            if (rc != JDR_OK) {
                return rc;
            }
            jpseg_mcu_to_frame_420(jd, x, y, down);
        }
    }
    return JDR_OK;
}

int jpeg_soft_decode_nv12_scaled(const uint8_t *jpeg, uint32_t len,
                                 uint8_t *y_plane, uint8_t *uv_plane,
                                 uint32_t stride, uint32_t max_w, uint32_t max_h,
                                 uint8_t down)
{
    jpseg_in_t in;
    JRESULT jr;

    if (down != 1 && down != 4) {
        return -1;
    }
    if (!jpeg || !len || !y_plane || !uv_plane || !max_w || !max_h || stride < max_w) {
        return -1;
    }

    in.data = jpeg;
    in.len  = len;
    in.off  = 0;

    memset(&g_jd, 0, sizeof(g_jd));
    jr = jd_prepare(&g_jd, jpseg_infunc, g_jd_pool, sizeof(g_jd_pool), &in);
    if (jr != JDR_OK) {
        printf("[jpseg] frame jd_prepare failed r=%d len=%u\n", jr, len);
        return -1;
    }
    if (g_jd.width > max_w * down || g_jd.height > max_h * down) {
        printf("[jpseg] frame SOF %ux%u exceeds %ux%u (down=%u)\n",
               g_jd.width, g_jd.height, max_w, max_h, down);
        return -1;
    }
    if (down != 1 && ((g_jd.width & 15u) ||
                      (g_jd.height % (u32)(g_jd.msy * 8u)))) {
        /* 降采样按 MCU 边界取样: 420 MCU 16x16, 422 MCU 16x8 */
        printf("[jpseg] %ux%u not MCU-aligned for down=%u\n",
               g_jd.width, g_jd.height, down);
        return -1;
    }

    g_frame_y = y_plane;
    g_frame_uv = uv_plane;
    g_frame_stride = stride;
    g_frame_w = g_jd.width;      /* 源尺寸, 供 MCU 边缘裁剪 */
    g_frame_h = g_jd.height;
    g_frame_down = down;         /* 通用 outfunc 的降采样因子 */

    if (g_jd.msx == 2 && g_jd.msy == 2) {
        jr = jpseg_decomp_frame_420(&g_jd, down);
    } else {
        /* 4:2:2 (msy==1)/灰度等走通用 jd_decomp; 降采样在 NV12 outfunc 内取样。 */
        jr = jd_decomp(&g_jd, jpseg_bgr_to_nv12_outfunc, 0);
    }

    if (jr != JDR_OK) {
        printf("[jpseg] frame decode failed r=%d\n", jr);
        return -1;
    }
    return 0;
}

int jpeg_soft_decode_nv12(const uint8_t *jpeg, uint32_t len,
                          uint8_t *y_plane, uint8_t *uv_plane,
                          uint32_t stride, uint32_t max_w, uint32_t max_h)
{
    return jpeg_soft_decode_nv12_scaled(jpeg, len, y_plane, uv_plane,
                                        stride, max_w, max_h, 1);
}

/* ============================================================================
 * 集成入口: 软解 sensor JPEG 逐 16 行 → replay → IMC 放大 → 硬件编目标 JPEG
 *
 * 用于受限内存大尺寸拍照第二段。调用者需已知 sensor 尺寸(src_w/src_h)与目标尺寸。
 * 返回 0 成功, <0 失败。
 * ============================================================================ */

static int jpeg_soft_feed_to_oversize(void *ctx, const u8 *seg_y, const u8 *seg_uv,
                                      u32 stride, u32 lines)
{
    return app_camera_oversize_feed((app_camera_oversize_handle_t)ctx,
                                    seg_y, seg_uv, stride, lines);
}

/* 缩略图源帧喂入: 把与主图同一份 sensor JPEG 再软解一遍, 逐 16 行喂进缩略图小链。
 * 复用主链的 seg_buf(两遍软解串行, 不同时进行), 从而保证缩略图与主图同帧同裁剪 ——
 * 这正是它不复用 take_small_photo 另抓一帧的原因。 */
typedef struct {
    const u8 *jpeg;
    u32 jpeg_len;
    u8 *seg_buf;
    u32 seg_buf_sz;
} jpeg_soft_thumb_in_t;

static int jpeg_soft_feed_thumb(app_camera_oversize_handle_t h, void *user)
{
    jpeg_soft_thumb_in_t *t = (jpeg_soft_thumb_in_t *)user;

    return jpeg_soft_decode_16line(t->jpeg, t->jpeg_len, t->seg_buf, t->seg_buf_sz,
                                   jpeg_soft_feed_to_oversize, h);
}

int jpeg_soft_oversize_photo(app_camera_handle_t ctx, const app_camera_photo_attr_t *attr,
                             uint16_t dst_w, uint16_t dst_h)
{
    app_camera_oversize_handle_t h;
    u32 sensor_buf_sz, seg_buf_sz, jpeg_len = 0;
    u16 src_w, src_h;
    u8 *sensor_buf, *seg_buf, *seg_buf_raw;
    int ret;
    extern u32 timer_get_ms(void);
    u32 t0, t1, t2, mem0, mem1, mem2, mem3;

    if (!ctx || !attr || !dst_w || !dst_h) {
        return -1;
    }

    t0 = timer_get_ms();
    mem0 = (u32)memory_get_size(P_MEMORY_UNUSED);

    /* 1. sensor 尺寸 + 分配 sensor JPEG 缓冲 (与第一段码流池同源) */
    if (app_camera_get_sensor_size(ctx, &src_w, &src_h) != 0) {
        printf("[jpseg] get sensor size fail\n");
        return -1;
    }
    sensor_buf_sz = APP_CAMERA_OVERSIZE_SENSOR_BUF_SIZE(src_w, src_h);
    sensor_buf = zalloc(sensor_buf_sz);
    if (!sensor_buf) {
        printf("[jpseg] sensor buf alloc fail %u\n", sensor_buf_sz);
        return -1;
    }

    /* 2. 第一段: 在线编 sensor 尺寸 JPEG 到 RAM */
    if (app_camera_capture_sensor_jpeg(ctx, attr, sensor_buf, sensor_buf_sz, &jpeg_len) != 0
        || !jpeg_len) {
        printf("[jpseg] capture sensor jpeg fail\n");
        free(sensor_buf);
        return -1;
    }
    t1 = timer_get_ms();
    mem1 = (u32)memory_get_size(P_MEMORY_UNUSED);
    printf("[jpseg] sensor jpeg %ux%u len=%u | stage1 %ums, free_mem=%uKB\n",
           src_w, src_h, jpeg_len, t1 - t0, mem1 >> 10);

    /* 3. 段缓冲 (16 行) */
    /* 段缓冲上界: 422 packed UYVY = w*16*2 字节。
     * replay dev 的 DMA 要求源地址 8 字节对齐(mpi_replay_dev_send 对非对齐地址告警),
     * 而 zalloc 只保证 4 字节对齐, 故多要 8 字节并把基址上取整, 释放时回退到原始指针。 */
    seg_buf_sz = (u32)src_w * JPSEG_SEG_LINES * 2u;
    seg_buf_raw = zalloc(seg_buf_sz + 8u);
    if (!seg_buf_raw) {
        printf("[jpseg] seg buf alloc fail %u\n", seg_buf_sz);
        free(sensor_buf);
        return -1;
    }
    seg_buf = (u8 *)(((u32)seg_buf_raw + 7u) & ~7u);

    /* 数字变焦已在第一段(sensor JPEG)裁掉, 第二段是纯放大, 这里恒不裁 ——
     * 喂 JPEG 那一级的 IMC 上带 crop 会破坏环的背压(实测 1.5x/2.1x/3.0x 全部超时)。
     * 第一段已在 app_camera_capture_sensor_jpeg 里按同一判据裁过, 缩略图小链与主图链同源,
     * 两边都不再裁, 否则会裁两次。 */
    uint8_t apply_zoom = 0;

    /* 4. 缩略图(可选): 用同一份 sensor JPEG 再软解一遍喂进 320x240 小链, 生成 APP1 存进
     * ctx 内部缓冲。小链跑完即拆、不与主图链共存, 排在前面只因 APP1 只在主图 venc 创建时能挂入。
     * 失败只告警: 主图照常出, 只是缺 EXIF 缩略图。 */
    if (attr->thumbnail_enable) {
        jpeg_soft_thumb_in_t thumb_in = {
            .jpeg = sensor_buf,
            .jpeg_len = jpeg_len,
            .seg_buf = seg_buf,
            .seg_buf_sz = seg_buf_sz,
        };
        if (app_camera_oversize_make_thumb(ctx, attr, src_w, src_h, apply_zoom,
                                           jpeg_soft_feed_thumb, &thumb_in) != 0) {
            printf("[jpseg] thumbnail skipped\n");
        }
    }

    /* 5. 第二段: 建链 → 软解逐 16 行喂 → 收尾 */
    h = app_camera_oversize_begin(ctx, attr, src_w, src_h, dst_w, dst_h, apply_zoom);
    if (!h) {
        printf("[jpseg] oversize begin failed\n");
        free(seg_buf_raw);
        free(sensor_buf);
        return -1;
    }

    mem2 = (u32)memory_get_size(P_MEMORY_UNUSED);

    ret = jpeg_soft_decode_16line(sensor_buf, jpeg_len, seg_buf, seg_buf_sz,
                                  jpeg_soft_feed_to_oversize, h);
    free(seg_buf_raw);
    free(sensor_buf);

    /* 无论解码成败都要收尾(end 内部负责等输出/拆链/resume 显示) */
    if (app_camera_oversize_end(h) != 0) {
        ret = -1;
    }

    t2 = timer_get_ms();
    mem3 = (u32)memory_get_size(P_MEMORY_UNUSED);
    printf("[jpseg] stage2(soft-dec+scale+enc) %ums\n", t2 - t1);
    printf("[jpseg] ==== TOTAL %ums (stage1=%u stage2=%u) | free_mem KB: start=%u after_s1=%u after_begin=%u end=%u\n",
           t2 - t0, t1 - t0, t2 - t1, mem0 >> 10, mem1 >> 10, mem2 >> 10, mem3 >> 10);
    return ret;
}

/* 强实现: 覆盖 common 层(app_camera_photo.c)的弱实现,
 * 使 app_camera_take_photo → take_large_photo 内部自动走本路径, 调用方接口不变。 */
int app_camera_oversize_soft_photo(app_camera_handle_t ctx, const app_camera_photo_attr_t *attr,
                                   uint16_t dst_w, uint16_t dst_h)
{
    return jpeg_soft_oversize_photo(ctx, attr, dst_w, dst_h);
}

#endif /* !(TCFG_VSTREAM_TRANSFER && KWT_USE_H264) */

