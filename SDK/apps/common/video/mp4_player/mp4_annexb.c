/**
 * @file mp4_annexb.c
 * @brief AVCC(长度前缀) → Annex-B(00 00 00 01 起始码) 转换实现。
 *        TinyH264(video_1_*) 只吃 Annex-B，ANI 容器也是 Annex-B，这里做对齐。
 */
#include <stdint.h>
#include <string.h>

#include "mp4_mem.h"
#include "mp4_annexb.h"

#define MP4_ANNEXB_START_CODE_LEN   4u

static uint32_t mp4_annexb_read_len(const uint8_t *p, uint8_t length_size)
{
    uint32_t v = 0;
    uint8_t i;

    for (i = 0; i < length_size; i++) {
        v = (v << 8) | p[i];
    }
    return v;
}

/* 第一遍扫描结果：校验长度字段的同时记录本帧自带的参数集与 IDR。 */
struct mp4_annexb_scan_out {
    int idr;
    int sps;
    int pps;
};

/* 第一遍：校验整帧长度字段并找 IDR/SPS/PPS。返回 0 表示样本结构合法。 */
static int mp4_annexb_scan(const struct mp4_annexb *ab, const uint8_t *raw, uint32_t raw_len,
                           struct mp4_annexb_scan_out *out)
{
    uint32_t pos = 0;
    uint32_t nals = 0;

    out->idr = 0;
    out->sps = 0;
    out->pps = 0;

    while (pos < raw_len) {
        uint32_t n;

        if (raw_len - pos < ab->length_size) {
            return VIDEO_PLAYER_ERR_ANNEXB_NAL;
        }
        n = mp4_annexb_read_len(raw + pos, ab->length_size);
        pos += ab->length_size;
        if (n == 0 || n > raw_len - pos) {
            return VIDEO_PLAYER_ERR_ANNEXB_NAL;
        }
        if (nals >= MP4_ANNEXB_MAX_NAL) {
            return VIDEO_PLAYER_ERR_ANNEXB_NAL;
        }
        switch (raw[pos] & 0x1Fu) {
        case MP4_ANNEXB_NAL_IDR:
            out->idr = 1;
            break;
        case MP4_ANNEXB_NAL_SPS:
            out->sps = 1;
            break;
        case MP4_ANNEXB_NAL_PPS:
            out->pps = 1;
            break;
        default:
            break;
        }
        pos += n;
        nals++;
    }
    if (pos != raw_len || nals == 0) {
        return VIDEO_PLAYER_ERR_ANNEXB_NAL;
    }

    return VIDEO_PLAYER_OK;
}

int mp4_annexb_init(struct mp4_annexb *ab, uint32_t max_sample, uint8_t length_size,
                    const uint8_t *param_sets, uint32_t param_len)
{
    uint32_t cap;

    if (ab == NULL || max_sample == 0 || length_size < 1 || length_size > 4) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    if (param_len && param_sets == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    memset(ab, 0, sizeof(*ab));

    /* 尾部多留 param_len 字节存参数集原始副本：解码器去防竞争字节是原地改写输入，
     * 常驻前缀 buf[0, param_len) 会被污染，每次补发前都要从副本恢复。 */
    cap = param_len + max_sample + MP4_ANNEXB_START_CODE_LEN * MP4_ANNEXB_MAX_NAL;
    ab->buf = (uint8_t *)mp4_mem_alloc(cap + param_len);
    if (ab->buf == NULL) {
        return VIDEO_PLAYER_ERR_NO_MEM;
    }
    ab->params = ab->buf + cap;
    ab->cap = cap;
    ab->length_size = length_size;
    if (param_len) {
        memcpy(ab->buf, param_sets, param_len);
        memcpy(ab->params, param_sets, param_len);
        ab->param_len = param_len;
    }
    ab->len = ab->param_len;
    return VIDEO_PLAYER_OK;
}

void mp4_annexb_exit(struct mp4_annexb *ab)
{
    if (ab == NULL) {
        return;
    }
    if (ab->buf) {
        mp4_mem_free(ab->buf);
    }
    memset(ab, 0, sizeof(*ab));
}

int mp4_annexb_convert(struct mp4_annexb *ab, const uint8_t *raw, uint32_t raw_len,
                       int force_params, int *has_idr)
{
    struct mp4_annexb_scan_out scan;
    uint32_t write_pos;
    uint32_t pos;
    int need_prefix;
    int ret;

    if (has_idr) {
        *has_idr = 0;
    }
    if (ab == NULL || ab->buf == NULL || raw == NULL || raw_len == 0) {
        return VIDEO_PLAYER_ERR_PARAM;
    }

    /* 先扫一遍拿到 IDR/SPS/PPS 标记，才能决定帧首是否补参数集（同一遍里顺带校验长度字段）。 */
    ret = mp4_annexb_scan(ab, raw, raw_len, &scan);
    if (ret != VIDEO_PLAYER_OK) {
        return ret;
    }

    /* 补前缀：首帧（force_params）或本帧含 IDR；但样本自带完整 SPS+PPS 时不再重复补发
     * ——重复参数集会被解码器判成新的 AU 边界，反而把这一帧拆坏。 */
    need_prefix = (force_params || scan.idr) && ab->param_len && !(scan.sps && scan.pps);
    if (need_prefix) {
        /* 解码器上一轮已在 buf 头部原地去防竞争字节，这里必须先从原始副本恢复。 */
        memcpy(ab->buf, ab->params, ab->param_len);
        ab->out_off = 0;
    } else {
        ab->out_off = ab->param_len;
    }

    /* 帧数据永远写在常驻参数集之后：不带前缀的帧不能覆盖掉 buf 头部的参数集。
     * 容量判据不预先按 NAL 计数估算，改为写循环里边写边查剩余空间，
     * 判据只依赖实际写入的字节数（u32 比较，不涉及 64 位运算）。 */
    write_pos = ab->param_len;
    if (write_pos > ab->cap) {
        return VIDEO_PLAYER_ERR_ANNEXB_OVERFLOW;
    }

    pos = 0;
    while (pos < raw_len) {
        uint32_t n = mp4_annexb_read_len(raw + pos, ab->length_size);

        pos += ab->length_size;
        if (ab->cap - write_pos < MP4_ANNEXB_START_CODE_LEN + n) {
            return VIDEO_PLAYER_ERR_ANNEXB_OVERFLOW;
        }
        ab->buf[write_pos + 0] = 0x00;
        ab->buf[write_pos + 1] = 0x00;
        ab->buf[write_pos + 2] = 0x00;
        ab->buf[write_pos + 3] = 0x01;
        write_pos += MP4_ANNEXB_START_CODE_LEN;
        memcpy(ab->buf + write_pos, raw + pos, n);
        write_pos += n;
        pos += n;
    }
    ab->len = write_pos - ab->out_off;

    if (has_idr) {
        *has_idr = scan.idr;
    }
    return VIDEO_PLAYER_OK;
}

const uint8_t *mp4_annexb_data(const struct mp4_annexb *ab)
{
    return (ab && ab->buf) ? (ab->buf + ab->out_off) : NULL;
}

uint32_t mp4_annexb_len(const struct mp4_annexb *ab)
{
    return ab ? ab->len : 0;
}

/* RBSP 位读器：只用来读 PPS 头三个语法元素。参数集 blob 是 Annex-B（含防竞争字节），
 * 但 PPS 前 3 个字段（pps_id/sps_id/entropy_coding_mode_flag）位于 RBSP 最前几个字节，
 * 不可能出现 00 00 03，无需去防竞争。 */
struct mp4_annexb_bits {
    const uint8_t *p;
    uint32_t bits;
    uint32_t pos;
};

static int mp4_annexb_bits_get(struct mp4_annexb_bits *b, uint32_t n, uint32_t *v)
{
    uint32_t i;
    uint32_t r = 0;

    if (b->pos + n > b->bits) {
        return -1;
    }
    for (i = 0; i < n; i++) {
        r = (r << 1) | ((uint32_t)(b->p[b->pos >> 3] >> (7u - (b->pos & 7u))) & 1u);
        b->pos++;
    }
    *v = r;
    return 0;
}

/* ue(v) 指数哥伦布 */
static int mp4_annexb_bits_ue(struct mp4_annexb_bits *b, uint32_t *v)
{
    uint32_t zeros = 0;
    uint32_t one = 0;
    uint32_t suffix = 0;

    while (one == 0) {
        if (mp4_annexb_bits_get(b, 1, &one) != 0) {
            return -1;
        }
        if (one == 0 && ++zeros > 31u) {
            return -1;
        }
    }
    if (zeros && mp4_annexb_bits_get(b, zeros, &suffix) != 0) {
        return -1;
    }
    *v = ((1u << zeros) - 1u) + suffix;
    return 0;
}

int mp4_annexb_params_cabac(const uint8_t *param_sets, uint32_t param_len)
{
    uint32_t pos = 0;

    if (param_sets == NULL) {
        return 0;
    }
    while (pos + 5u <= param_len) {
        struct mp4_annexb_bits b;
        uint32_t pps_id = 0;
        uint32_t sps_id = 0;
        uint32_t cabac = 0;

        if (!(param_sets[pos] == 0x00 && param_sets[pos + 1] == 0x00 &&
              param_sets[pos + 2] == 0x00 && param_sets[pos + 3] == 0x01)) {
            pos++;
            continue;
        }
        if ((param_sets[pos + 4u] & 0x1Fu) != MP4_ANNEXB_NAL_PPS) {
            pos += 5u;
            continue;
        }
        b.p = param_sets + pos + 5u;
        b.bits = (param_len - pos - 5u) * 8u;
        b.pos = 0;
        if (mp4_annexb_bits_ue(&b, &pps_id) != 0 ||
            mp4_annexb_bits_ue(&b, &sps_id) != 0 ||
            mp4_annexb_bits_get(&b, 1, &cabac) != 0) {
            return 0;   /* 解析不了按 CAVLC 处理，不误拦 */
        }
        return (int)cabac;
    }
    return 0;
}

/* ---------------- SPS 尺寸解析（零拷贝共享输出几何预检） ---------------- */

/* se(v)：ue(v) 的符号映射 */
static int mp4_annexb_bits_se(struct mp4_annexb_bits *b, int32_t *v)
{
    uint32_t k;

    if (mp4_annexb_bits_ue(b, &k) != 0) {
        return -1;
    }
    *v = (k & 1u) ? (int32_t)((k + 1u) >> 1) : -(int32_t)(k >> 1);
    return 0;
}

/* 去掉防竞争字节（00 00 03 -> 00 00）；SPS 很短，超出栈缓冲直接失败。 */
static int mp4_annexb_sps_deescape(const uint8_t *src, uint32_t len,
                                   uint8_t *dst, uint32_t cap, uint32_t *out_len)
{
    uint32_t i;
    uint32_t n = 0;
    uint32_t zeros = 0;

    for (i = 0; i < len; i++) {
        uint8_t c = src[i];

        if (zeros >= 2u && c == 0x03u) {
            zeros = 0;
            continue;       /* emulation_prevention_three_byte */
        }
        if (n >= cap) {
            return -1;
        }
        dst[n++] = c;
        zeros = (c == 0x00u) ? zeros + 1u : 0u;
    }
    *out_len = n;
    return 0;
}

static int mp4_annexb_skip_scaling_list(struct mp4_annexb_bits *b, uint32_t size)
{
    uint32_t j;
    int32_t delta = 0;
    int32_t next = 8;

    for (j = 0; j < size; j++) {
        if (next != 0) {
            if (mp4_annexb_bits_se(b, &delta) != 0) {
                return -1;
            }
            next = (next + delta + 256) % 256;
        }
    }
    return 0;
}

/* 解析单条 SPS（nal 指向 NAL header，nal_len 含 header）。 */
static int mp4_annexb_parse_one_sps(const uint8_t *nal, uint32_t nal_len,
                                    uint32_t *w, uint32_t *h, uint32_t *crop)
{
    uint8_t rbsp[256];
    uint32_t rbsp_len = 0;
    uint32_t i;
    uint32_t v;
    uint32_t profile;
    uint32_t chroma = 1;
    uint32_t log2_max_frame_num;
    uint32_t poc_type;
    uint32_t frame_mbs_only;
    uint32_t crop_flag = 0;
    uint32_t w_mbs;
    uint32_t h_mbs;
    struct mp4_annexb_bits b;

    if (nal == NULL || nal_len <= 1u ||
        mp4_annexb_sps_deescape(nal + 1u, nal_len - 1u, rbsp, sizeof(rbsp),
                                &rbsp_len) != 0) {
        return -1;
    }

    b.p = rbsp;
    b.bits = rbsp_len * 8u;
    b.pos = 0;

    if (mp4_annexb_bits_get(&b, 8, &profile) != 0 ||      /* profile_idc */
        mp4_annexb_bits_get(&b, 8, &v) != 0 ||            /* constraint flags */
        mp4_annexb_bits_get(&b, 8, &v) != 0 ||            /* level_idc */
        mp4_annexb_bits_ue(&b, &v) != 0) {                /* sps_id */
        return -1;
    }
    if (profile == 100u || profile == 110u || profile == 122u ||
        profile == 244u || profile == 44u || profile == 83u ||
        profile == 86u || profile == 118u || profile == 128u ||
        profile == 138u || profile == 139u || profile == 134u ||
        profile == 135u) {
        uint32_t separate_colour_plane = 0;

        if (mp4_annexb_bits_ue(&b, &chroma) != 0 ||
            (chroma == 3u && mp4_annexb_bits_get(&b, 1, &separate_colour_plane) != 0) ||
            mp4_annexb_bits_ue(&b, &v) != 0 ||            /* bit_depth_luma_minus8 */
            mp4_annexb_bits_ue(&b, &v) != 0 ||            /* bit_depth_chroma_minus8 */
            mp4_annexb_bits_get(&b, 1, &v) != 0 ||        /* qpprime_y_zero_bypass */
            mp4_annexb_bits_get(&b, 1, &v) != 0) {        /* seq_scaling_matrix_present */
            return -1;
        }
        if (v) {
            uint32_t lists = (chroma != 3u) ? 8u : 12u;

            for (i = 0; i < lists; i++) {
                uint32_t present = 0;

                if (mp4_annexb_bits_get(&b, 1, &present) != 0) {
                    return -1;
                }
                if (present &&
                    mp4_annexb_skip_scaling_list(&b, (i < 6u) ? 16u : 64u) != 0) {
                    return -1;
                }
            }
        }
    }

    if (mp4_annexb_bits_ue(&b, &log2_max_frame_num) != 0 ||   /* log2_max_frame_num_minus4 */
        mp4_annexb_bits_ue(&b, &poc_type) != 0) {             /* pic_order_cnt_type */
        return -1;
    }
    if (poc_type == 0u) {
        if (mp4_annexb_bits_ue(&b, &v) != 0) {
            return -1;
        }
    } else if (poc_type == 1u) {
        int32_t sv;
        uint32_t num_cycle = 0;

        if (mp4_annexb_bits_get(&b, 1, &v) != 0 ||
            mp4_annexb_bits_se(&b, &sv) != 0 ||
            mp4_annexb_bits_se(&b, &sv) != 0 ||
            mp4_annexb_bits_ue(&b, &num_cycle) != 0) {
            return -1;
        }
        for (i = 0; i < num_cycle; i++) {
            if (mp4_annexb_bits_se(&b, &sv) != 0) {
                return -1;
            }
        }
    }

    if (mp4_annexb_bits_ue(&b, &v) != 0 ||                    /* max_num_ref_frames */
        mp4_annexb_bits_get(&b, 1, &v) != 0 ||                /* gaps_in_frame_num */
        mp4_annexb_bits_ue(&b, &w_mbs) != 0 ||                /* pic_width_in_mbs_minus1 */
        mp4_annexb_bits_ue(&b, &h_mbs) != 0 ||                /* pic_height_in_map_units_minus1 */
        mp4_annexb_bits_get(&b, 1, &frame_mbs_only) != 0) {   /* frame_mbs_only_flag */
        return -1;
    }
    if (!frame_mbs_only) {
        if (mp4_annexb_bits_get(&b, 1, &v) != 0) {            /* mb_adaptive_frame_field */
            return -1;
        }
    }
    if (mp4_annexb_bits_get(&b, 1, &v) != 0 ||                /* direct_8x8_inference */
        mp4_annexb_bits_get(&b, 1, &crop_flag) != 0) {        /* frame_cropping_flag */
        return -1;
    }
    if (crop_flag) {
        for (i = 0; i < 4u; i++) {
            if (mp4_annexb_bits_ue(&b, &v) != 0) {
                return -1;
            }
        }
    }

    *w = (w_mbs + 1u) * 16u;
    *h = (2u - frame_mbs_only) * (h_mbs + 1u) * 16u;
    *crop = crop_flag;
    return (*w && *h) ? 0 : -1;
}

int mp4_annexb_params_sps_size(const uint8_t *param_sets, uint32_t param_len,
                               uint32_t *w, uint32_t *h, int *has_crop)
{
    uint32_t pos = 0;
    uint32_t first_w = 0;
    uint32_t first_h = 0;
    uint32_t first_crop = 0;
    int found = 0;

    if (param_sets == NULL || w == NULL || h == NULL) {
        return -1;
    }

    /* 校验 avcC 里的每一条 SPS：任何一条不是同一尺寸/带裁剪都不能开零拷贝
     * （PPS 可能引用非第一条 SPS）。 */
    while (pos + 5u <= param_len) {
        const uint8_t *nal;
        uint32_t rem;
        uint32_t nal_len = 0;
        uint32_t sw = 0;
        uint32_t sh = 0;
        uint32_t sc = 0;
        uint32_t i;

        if (!(param_sets[pos] == 0x00 && param_sets[pos + 1u] == 0x00 &&
              param_sets[pos + 2u] == 0x00 && param_sets[pos + 3u] == 0x01) ||
            (param_sets[pos + 4u] & 0x1Fu) != MP4_ANNEXB_NAL_SPS) {
            pos++;
            continue;
        }

        nal = param_sets + pos + 4u;   /* 含 NAL header */
        rem = param_len - (uint32_t)(nal - param_sets);
        for (i = 4u; i + 2u < rem; i++) {
            if (nal[i] == 0x00 && nal[i + 1u] == 0x00 && nal[i + 2u] == 0x01) {
                nal_len = i;
                break;
            }
        }
        if (nal_len == 0) {
            nal_len = rem;
        }
        if (mp4_annexb_parse_one_sps(nal, nal_len, &sw, &sh, &sc) != 0) {
            return -1;
        }
        if (!found) {
            first_w = sw;
            first_h = sh;
            first_crop = sc;
            found = 1;
        } else if (sw != first_w || sh != first_h || sc != first_crop) {
            return -1;      /* 多条 SPS 尺寸/裁剪不一致, 无法保证几何 */
        }
        pos = (uint32_t)(nal - param_sets) + nal_len;
    }

    if (!found) {
        return -1;
    }
    *w = first_w;
    *h = first_h;
    if (has_crop) {
        *has_crop = (int)first_crop;
    }
    return 0;
}

int mp4_annexb_sps_in_buffer(const uint8_t *buf, uint32_t len,
                             uint32_t *w, uint32_t *h, int *has_crop)
{
    uint32_t pos = 0;
    uint32_t first_w = 0;
    uint32_t first_h = 0;
    uint32_t first_crop = 0;
    int found = 0;

    if (buf == NULL || w == NULL || h == NULL) {
        return -1;
    }
    while (pos + 4u <= len) {
        uint32_t sc;
        uint32_t nh;

        if (buf[pos] == 0x00 && buf[pos + 1u] == 0x00 && buf[pos + 2u] == 0x01) {
            sc = 3u;
        } else if (buf[pos] == 0x00 && buf[pos + 1u] == 0x00 &&
                   buf[pos + 2u] == 0x00 && buf[pos + 3u] == 0x01) {
            sc = 4u;
        } else {
            pos++;
            continue;
        }
        nh = pos + sc;                  /* NAL header */
        if (nh >= len) {
            break;
        }
        if ((buf[nh] & 0x1Fu) == MP4_ANNEXB_NAL_SPS) {
            uint32_t e;
            uint32_t sw = 0;
            uint32_t sh = 0;
            uint32_t scrop = 0;

            for (e = nh + 1u; e + 2u < len; e++) {
                if (buf[e] == 0x00 && buf[e + 1u] == 0x00 && buf[e + 2u] == 0x01) {
                    break;
                }
            }
            if (e + 2u >= len) {
                e = len;
            }
            if (mp4_annexb_parse_one_sps(buf + nh, e - nh, &sw, &sh, &scrop) == 0) {
                if (!found) {
                    first_w = sw;
                    first_h = sh;
                    first_crop = scrop;
                    found = 1;
                } else if (sw != first_w || sh != first_h || scrop != first_crop) {
                    return -1;
                }
            }
            pos = (e < len) ? e : len;
            continue;
        }
        pos = nh + 1u;
    }

    if (found) {
        *w = first_w;
        *h = first_h;
        if (has_crop) {
            *has_crop = (int)first_crop;
        }
        return 1;
    }
    return 0;
}
