/* UVC 摄像头 MJPEG 帧结构校验, 见 cam_uvc_jpeg_check.h。
 *
 * 只做校验, 不改数据。纯 C, 不依赖 SDK, 便于在 PC 上用同一份源码验证
 * 真实抓取的 JPEG。 */

#include "cam_uvc_jpeg_check.h"
#include <string.h>

#define JC_MAX_COMP   4
#define JC_BLOCK_STOP 0x7fffffff

struct jc_huff {
    uint16_t mincode[17];
    int32_t  maxcode[18];
    uint16_t valptr[17];
    uint8_t  values[256];
};

struct jc_comp {
    uint8_t id;
    uint8_t h;
    uint8_t v;
    uint8_t td;     /* DC 表号 */
    uint8_t ta;     /* AC 表号 */
};

/* 熵编码数据读取器。
 * real: 已装入的真实数据位数(不含填充); used: 已消费的位数。
 * 数据耗尽(遇到标记/越界)后继续供 0 位, 由 used>real 标记"读到了填充位"。 */
struct jc_br {
    const uint8_t *p;
    uint32_t len;
    uint32_t pos;
    uint32_t buf;
    int      cnt;
    uint32_t real;
    uint32_t used;
    uint8_t  last_byte;   /* 最后一个真实熵编码字节(其低位是全 1 填充) */
    uint8_t  pad;      /* 已经读到过填充位 */
    uint8_t  eoi_hit;  /* 填充期间遇到过 EOI */
};

/* 装填位缓冲。真实字节计入 real; 遇到标记(FF 后非 00)或数据越界后
 * 继续补 0 位, 不增加 real, 于是 used>real 就表示"读到了填充位"。 */
static void jc_br_fill(struct jc_br *br)
{
    while (br->cnt <= 24) {
        uint32_t b = 0;
        uint32_t is_real = 0;

        if (br->pos < br->len) {
            b = br->p[br->pos];
            if (b == 0xFF) {
                uint8_t nx = (br->pos + 1 < br->len) ? br->p[br->pos + 1] : 0xD9;

                if (nx == 0x00) {
                    br->pos += 2;
                    is_real = 1;
                } else {
                    if (nx == 0xD9) {
                        br->eoi_hit = 1;
                    }
                    b = 0;
                }
            } else {
                br->pos++;
                is_real = 1;
            }
        }
        if (is_real) {
            br->real += 8;
            br->last_byte = (uint8_t)b;
        }
        br->buf = (br->buf << 8) | b;
        br->cnt += 8;
    }
}

static uint32_t jc_br_get(struct jc_br *br, int n)
{
    uint32_t v;

    if (n <= 0) {
        return 0;
    }
    if (br->cnt < n) {
        jc_br_fill(br);
    }
    v = (br->buf >> (br->cnt - n)) & ((1u << n) - 1u);
    br->cnt -= n;
    br->used += (uint32_t)n;
    if (br->used > br->real) {
        br->pad = 1;
    }
    if (br->cnt >= 32) {
        br->buf = 0;
    } else {
        br->buf &= ((1u << br->cnt) - 1u);
    }
    return v;
}

static void jc_huff_build(struct jc_huff *t, const uint8_t *counts,
                          const uint8_t *values, int nvals)
{
    int code = 0;
    int k = 0;
    int l;

    memset(t, 0, sizeof(*t));
    for (l = 1; l <= 16; l++) {
        t->valptr[l] = (uint16_t)k;
        t->mincode[l] = (uint16_t)code;
        code += counts[l - 1];
        k += counts[l - 1];
        t->maxcode[l] = counts[l - 1] ? code - 1 : -1;
        code <<= 1;
    }
    t->maxcode[17] = JC_BLOCK_STOP;
    if (k > 256) {
        k = 256;
    }
    if (nvals < k) {
        k = nvals;
    }
    memcpy(t->values, values, (size_t)k);
}

static int jc_huff_decode(struct jc_br *br, const struct jc_huff *t)
{
    int code = 0;
    int l;

    for (l = 1; l <= 16; l++) {
        int idx;

        code = (code << 1) | (int)jc_br_get(br, 1);
        if (t->maxcode[l] >= 0 && code <= t->maxcode[l]) {
            idx = (int)t->valptr[l] + code - (int)t->mincode[l];
            if (idx < 0 || idx >= 256) {
                return -1;
            }
            return t->values[idx];
        }
    }
    return -1;
}

/* 解一个 8x8 数据块。返回 0 成功, 否则 CAM_UVC_JPEG_ERR_*。
 * pred 为该分量的 DC 预测值, 用于检查 DC 系数范围。 */
static int jc_decode_block(struct jc_br *br, const struct jc_huff *dc,
                           const struct jc_huff *ac, int *pred)
{
    int s;
    int k;

    s = jc_huff_decode(br, dc);
    /* 8bit baseline 的 DC 差类别不超过 11; 更大的只可能来自数据错位 */
    if (s < 0 || s > 11) {
        return CAM_UVC_JPEG_ERR_HUFF;
    }
    if (s != 0) {
        int bits = (int)jc_br_get(br, s);
        int diff = (bits & (1 << (s - 1))) ? bits : bits - (1 << s) + 1;

        *pred += diff;
        if (*pred < -2047 || *pred > 2047) {
            return CAM_UVC_JPEG_ERR_COEF;
        }
    }

    k = 1;
    while (k < 64) {
        int rs;
        int r;
        int n;

        rs = jc_huff_decode(br, ac);
        if (rs < 0) {
            return CAM_UVC_JPEG_ERR_HUFF;
        }
        r = rs >> 4;
        n = rs & 15;
        if (n == 0) {
            if (r != 15) {
                break;                  /* EOB */
            }
            k += 16;                    /* ZRL */
            continue;
        }
        if (n > 10) {
            /* 8bit baseline 的 AC 值类别不超过 10 */
            return CAM_UVC_JPEG_ERR_COEF;
        }
        k += r;
        if (k > 63) {
            return CAM_UVC_JPEG_ERR_COEF;   /* 游程越界, 熵数据错位 */
        }
        jc_br_get(br, n);
        k++;
    }
    return 0;
}

int cam_uvc_jpeg_check(const uint8_t *data, uint32_t len,
                       struct cam_uvc_jpeg_info *info)
{
    struct jc_huff dc_tbl[4];
    struct jc_huff ac_tbl[4];
    struct jc_comp frame_comp[JC_MAX_COMP];
    struct jc_comp scan_comp[JC_MAX_COMP];
    struct cam_uvc_jpeg_info local;
    struct cam_uvc_jpeg_info *inf = info ? info : &local;
    uint32_t pos;
    uint32_t entropy_off = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    uint16_t dri = 0;
    int ncomp = 0;
    int nscan = 0;
    int hmax = 1;
    int vmax = 1;
    int mcus_x;
    int mcus_y;
    int total;
    int reason = CAM_UVC_JPEG_OK;
    int i;

    memset(inf, 0, sizeof(*inf));
    memset(dc_tbl, 0, sizeof(dc_tbl));
    memset(ac_tbl, 0, sizeof(ac_tbl));

    if (data == NULL || len < 4 || data[0] != 0xFF || data[1] != 0xD8) {
        inf->reason = CAM_UVC_JPEG_ERR_FORMAT;
        return CAM_UVC_JPEG_ERR_FORMAT;
    }

    /* 1. 段结构: 走到 SOS */
    pos = 2;
    while (pos + 1 < len) {
        uint8_t m;
        uint32_t seg_len;

        if (data[pos] != 0xFF) {
            reason = CAM_UVC_JPEG_ERR_FORMAT;
            goto out;
        }
        while (pos + 1 < len && data[pos + 1] == 0xFF) {
            pos++;                      /* 允许填充 FF */
        }
        if (pos + 1 >= len) {
            reason = CAM_UVC_JPEG_ERR_SHORT;
            goto out;
        }
        m = data[pos + 1];
        if (m == 0xD9) {                /* SOS 之前就 EOI */
            reason = CAM_UVC_JPEG_ERR_SHORT;
            goto out;
        }
        if (m == 0xD8) {                /* 嵌套 SOI */
            reason = CAM_UVC_JPEG_ERR_FORMAT;
            goto out;
        }
        if (m == 0x01 || (m >= 0xD0 && m <= 0xD7)) {
            pos += 2;
            continue;
        }
        if (pos + 4 > len) {
            reason = CAM_UVC_JPEG_ERR_SHORT;
            goto out;
        }
        seg_len = ((uint32_t)data[pos + 2] << 8) | data[pos + 3];
        if (seg_len < 2 || pos + 2 + seg_len > len) {
            reason = CAM_UVC_JPEG_ERR_SHORT;
            goto out;
        }
        switch (m) {
        case 0xC0:                      /* baseline */
        case 0xC1: {                    /* extended sequential, 8bit */
            const uint8_t *d = data + pos + 4;

            if (seg_len < 8) {
                reason = CAM_UVC_JPEG_ERR_SHORT;
                goto out;
            }
            if (d[0] != 8) {
                reason = CAM_UVC_JPEG_ERR_UNSUPPORT;
                goto out;
            }
            height = (uint16_t)((d[1] << 8) | d[2]);
            width = (uint16_t)((d[3] << 8) | d[4]);
            ncomp = d[5];
            if (ncomp < 1 || ncomp > JC_MAX_COMP ||
                seg_len < (uint32_t)(8 + 3 * ncomp)) {
                reason = CAM_UVC_JPEG_ERR_FORMAT;
                goto out;
            }
            hmax = vmax = 1;
            for (i = 0; i < ncomp; i++) {
                const uint8_t *c = d + 6 + 3 * i;

                frame_comp[i].id = c[0];
                frame_comp[i].h = (uint8_t)(c[1] >> 4);
                frame_comp[i].v = (uint8_t)(c[1] & 15);
                if (frame_comp[i].h < 1 || frame_comp[i].h > 4 ||
                    frame_comp[i].v < 1 || frame_comp[i].v > 4) {
                    reason = CAM_UVC_JPEG_ERR_FORMAT;
                    goto out;
                }
                if (frame_comp[i].h > hmax) {
                    hmax = frame_comp[i].h;
                }
                if (frame_comp[i].v > vmax) {
                    vmax = frame_comp[i].v;
                }
            }
            break;
        }
        case 0xC2:                      /* progressive: 不校验 */
            reason = CAM_UVC_JPEG_ERR_UNSUPPORT;
            goto out;
        case 0xC3:
        case 0xC5:
        case 0xC6:
        case 0xC7:
        case 0xC9:
        case 0xCA:
        case 0xCB:
        case 0xCD:
        case 0xCE:
        case 0xCF:
            reason = CAM_UVC_JPEG_ERR_UNSUPPORT;
            goto out;
        case 0xC4: {                    /* DHT */
            uint32_t p = pos + 4;
            uint32_t end = pos + 2 + seg_len;

            while (p + 17 <= end) {
                uint8_t tc = (uint8_t)(data[p] >> 4);
                uint8_t th = (uint8_t)(data[p] & 15);
                const uint8_t *counts = data + p + 1;
                int nvals = 0;
                int t;

                for (t = 0; t < 16; t++) {
                    nvals += counts[t];
                }
                if (nvals > 256 || p + 17 + (uint32_t)nvals > end) {
                    reason = CAM_UVC_JPEG_ERR_FORMAT;
                    goto out;
                }
                if (th < 4) {
                    if (tc == 0) {
                        jc_huff_build(&dc_tbl[th], counts,
                                      data + p + 17, nvals);
                    } else if (tc == 1) {
                        jc_huff_build(&ac_tbl[th], counts,
                                      data + p + 17, nvals);
                    }
                }
                p += 17 + (uint32_t)nvals;
            }
            break;
        }
        case 0xDD:                      /* DRI */
            if (seg_len >= 4) {
                dri = (uint16_t)((data[pos + 4] << 8) | data[pos + 5]);
            }
            break;
        case 0xDA: {                    /* SOS */
            const uint8_t *d = data + pos + 4;

            if (seg_len < 4 || d[0] < 1 || d[0] > JC_MAX_COMP) {
                reason = CAM_UVC_JPEG_ERR_FORMAT;
                goto out;
            }
            nscan = d[0];
            if (seg_len < (uint32_t)(4 + 2 * nscan)) {
                reason = CAM_UVC_JPEG_ERR_SHORT;
                goto out;
            }
            for (i = 0; i < nscan; i++) {
                const uint8_t *c = d + 1 + 2 * i;
                int j;
                int found = -1;

                for (j = 0; j < ncomp; j++) {
                    if (frame_comp[j].id == c[0]) {
                        found = j;
                        break;
                    }
                }
                if (found < 0) {
                    reason = CAM_UVC_JPEG_ERR_FORMAT;
                    goto out;
                }
                scan_comp[i] = frame_comp[found];
                scan_comp[i].td = (uint8_t)(c[1] >> 4);
                scan_comp[i].ta = (uint8_t)(c[1] & 15);
            }
            entropy_off = pos + 2 + seg_len;
            goto scan;
        }
        default:
            break;                      /* DQT/APPn/COM 等跳过 */
        }
        pos += 2 + seg_len;
    }

    reason = CAM_UVC_JPEG_ERR_SHORT;    /* 没找到 SOS */
    goto out;

scan:
    if (nscan < 1 || width == 0 || height == 0) {
        reason = CAM_UVC_JPEG_ERR_FORMAT;
        goto out;
    }
    if (dri != 0) {
        /* 带重启间隔的帧无法用整帧连续扫描校验, 不做判断(摄像头不走这条路径) */
        reason = CAM_UVC_JPEG_ERR_UNSUPPORT;
        goto out;
    }

    {
        int mw = 8 * ((nscan == 1) ? scan_comp[0].h : hmax);
        int mh = 8 * ((nscan == 1) ? scan_comp[0].v : vmax);

        mcus_x = (width + mw - 1) / mw;
        mcus_y = (height + mh - 1) / mh;
    }
    total = mcus_x * mcus_y;
    inf->mcus_total = (uint32_t)total;
    inf->width = width;
    inf->height = height;
    inf->components = (uint8_t)ncomp;

    {
        struct jc_br br;
        int dc_pred[JC_MAX_COMP];
        int mcu;
        int rc = 0;

        memset(&br, 0, sizeof(br));
        br.p = data;
        br.len = len;
        br.pos = entropy_off;
        memset(dc_pred, 0, sizeof(dc_pred));

        for (mcu = 0; mcu < total && rc == 0; mcu++) {
            int s;

            for (s = 0; s < nscan && rc == 0; s++) {
                int nh = (nscan == 1) ? 1 : scan_comp[s].h;
                int nv = (nscan == 1) ? 1 : scan_comp[s].v;
                int by;
                int bx;
                const struct jc_huff *dct = &dc_tbl[scan_comp[s].td & 3];
                const struct jc_huff *act = &ac_tbl[scan_comp[s].ta & 3];

                for (by = 0; by < nv && rc == 0; by++) {
                    for (bx = 0; bx < nh && rc == 0; bx++) {
                        rc = jc_decode_block(&br, dct, act, &dc_pred[s]);
                    }
                }
            }

            if (rc == 0 && br.pad) {
                /* 读到了填充位: 熵数据在本 MCU 处理过程中就用完了 */
                rc = CAM_UVC_JPEG_ERR_MARKER;
            }
        }

        inf->mcus_done = (uint32_t)mcu;
        if (rc != 0) {
            reason = rc;
            goto out;
        }
        if (mcu < total) {
            reason = CAM_UVC_JPEG_ERR_SHORT;
            goto out;
        }
        /* 解完后真实数据最多剩最后一个字节的填充位, 且按规范填充位是全 1 */
        {
            uint32_t left = (br.real > br.used) ? (br.real - br.used) : 0;

            if (br.real < br.used || left > 7) {
                reason = CAM_UVC_JPEG_ERR_SHORT;
                goto out;
            }
            if (left && (br.last_byte & ((1u << left) - 1u)) !=
                ((1u << left) - 1u)) {
                reason = CAM_UVC_JPEG_ERR_TAIL;
                goto out;
            }
        }
        if (!br.eoi_hit) {
            /* 预读没有碰到 EOI 时, 直接看缓冲区尾部 */
            if (len < 2 || data[len - 2] != 0xFF || data[len - 1] != 0xD9) {
                reason = CAM_UVC_JPEG_ERR_TAIL;
                goto out;
            }
        }
    }

out:
    inf->reason = (uint8_t)reason;
    if (reason == CAM_UVC_JPEG_ERR_UNSUPPORT) {
        return CAM_UVC_JPEG_OK;
    }
    return reason;
}
