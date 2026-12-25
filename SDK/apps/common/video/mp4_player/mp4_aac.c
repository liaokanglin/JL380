/**
 * @file mp4_aac.c
 * @brief ASC 解析 + LATM AudioMuxElement 头生成。
 */
#include "system/includes.h"
#include "mp4_aac.h"

#define LOG_TAG_CONST       VIDEO_MP4
#define LOG_TAG             "[MP4]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

static const uint32_t mp4_aac_rates[13] = {
    96000, 88200, 64000, 48000, 44100, 32000, 24000,
    22050, 16000, 12000, 11025, 8000, 7350
};

struct mp4_aac_br {
    const uint8_t *p;
    uint32_t bytes;
    uint32_t pos;       /* 位游标 */
    uint8_t err;
};

static uint32_t mp4_aac_br_read(struct mp4_aac_br *br, int n)
{
    uint32_t v = 0;
    int i;

    for (i = 0; i < n; i++) {
        uint32_t byte_pos = br->pos >> 3;

        if (byte_pos >= br->bytes) {
            br->err = 1;
            return 0;
        }
        v = (v << 1) | ((br->p[byte_pos] >> (7u - (br->pos & 7u))) & 1u);
        br->pos++;
    }
    return v;
}

/* 采样率 → 索引：精确命中返回 0；否则取最近索引并返回 1。 */
static int mp4_aac_rate_index(uint32_t rate, uint8_t *index)
{
    uint32_t best_diff = 0xFFFFFFFFu;
    uint8_t best = 0;
    int i;

    for (i = 0; i < (int)(sizeof(mp4_aac_rates) / sizeof(mp4_aac_rates[0])); i++) {
        uint32_t diff = (mp4_aac_rates[i] > rate) ?
                        (mp4_aac_rates[i] - rate) : (rate - mp4_aac_rates[i]);
        if (diff < best_diff) {
            best_diff = diff;
            best = (uint8_t)i;
            if (diff == 0) {
                break;
            }
        }
    }
    *index = best;
    return (best_diff == 0) ? 0 : 1;
}

/* 读 4 bit 采样率索引（含 15=显式 24 bit 频率）。返回索引；<0 = ASC 非法。 */
static int mp4_aac_read_rate(struct mp4_aac_br *br, uint32_t *rate, uint8_t *index)
{
    uint32_t f;

    f = mp4_aac_br_read(br, 4);
    if (f == 15) {
        /* 显式采样率，索引表里只能取最近值并告警 */
        *rate = mp4_aac_br_read(br, 24);
        if (mp4_aac_rate_index(*rate, index)) {
            log_warn("explicit rate %u not in table, use %u",
                     (unsigned)*rate, (unsigned)mp4_aac_rates[*index]);
        }
        return 0;
    }
    if (f >= 13) {
        return -1;
    }
    *index = (uint8_t)f;
    *rate = mp4_aac_rates[f];
    return 0;
}

/* 显式 SBR/PS：首个 samplingFrequencyIndex 是核心层采样率（ISO 14496-3），
 * extensionSamplingFrequencyIndex 才是输出重采样率；这里折回核心层 AOT。 */
static uint32_t mp4_aac_fold_sbr(struct mp4_aac_br *br, uint32_t aot, struct mp4_aac_cfg *cfg)
{
    uint32_t ext_fidx;
    uint32_t core_aot;

    ext_fidx = mp4_aac_br_read(br, 4);
    if (ext_fidx == 15) {
        (void)mp4_aac_br_read(br, 24);
    }
    core_aot = mp4_aac_br_read(br, 5);
    if (core_aot == 31) {
        core_aot = 32 + mp4_aac_br_read(br, 6);
    }
    if (br->err || core_aot == 0) {
        core_aot = 2;
    }
    log_warn("HE-AAC: aot=%u ps=%u core=%u core_rate=%u ext_idx=%u",
             (unsigned)aot, (unsigned)(aot == 29), (unsigned)core_aot,
             (unsigned)cfg->sample_rate, (unsigned)ext_fidx);
    cfg->sbr = 1;
    return core_aot;
}

int mp4_aac_parse_asc(const uint8_t *asc, uint32_t len, uint8_t fallback_channels,
                      struct mp4_aac_cfg *cfg)
{
    struct mp4_aac_br br;
    uint32_t aot;
    uint32_t channels;
    uint8_t index = 0;

    if (asc == NULL || len == 0 || cfg == NULL) {
        return MP4_AAC_ERR_PARAM;
    }
    memset(cfg, 0, sizeof(*cfg));
    memset(&br, 0, sizeof(br));
    br.p = asc;
    br.bytes = len;

    aot = mp4_aac_br_read(&br, 5);
    if (aot == 31) {
        aot = 32 + mp4_aac_br_read(&br, 6);
    }
    if (mp4_aac_read_rate(&br, &cfg->sample_rate, &index) != 0) {
        return MP4_AAC_ERR_ASC;
    }

    channels = mp4_aac_br_read(&br, 4);
    if (br.err) {
        return MP4_AAC_ERR_ASC;
    }
    if (aot == 5 || aot == 29) {
        aot = mp4_aac_fold_sbr(&br, aot, cfg);
    }

    if (aot < 1 || aot > 4) {
        /* 解码器的 ASC 解析只认 2/5（都要归到 LC），其它对象类型按 LC 试播 */
        log_warn("aot %u not supported by latm decoder, fall back to LC", (unsigned)aot);
        aot = 2;
    }

    if (channels == 0 || channels > 7) {
        uint32_t bad = channels;

        channels = fallback_channels ? fallback_channels : 2;
        if (channels > 7) {
            channels = 2;
        }
        log_warn("channel_config %u invalid, use %u", (unsigned)bad, (unsigned)channels);
    }

    cfg->object_type = (uint8_t)aot;
    cfg->sample_index = index;
    cfg->channels = (uint8_t)channels;
    log_debug("asc: aot=%u rate=%u sidx=%u ch=%u", (unsigned)aot,
              (unsigned)cfg->sample_rate, (unsigned)index, (unsigned)channels);
    return MP4_AAC_OK;
}

int mp4_aac_default_cfg(uint32_t sample_rate, uint16_t channels, struct mp4_aac_cfg *cfg)
{
    uint8_t index = 0;

    if (cfg == NULL || sample_rate == 0) {
        return MP4_AAC_ERR_PARAM;
    }
    memset(cfg, 0, sizeof(*cfg));
    if (mp4_aac_rate_index(sample_rate, &index)) {
        log_warn("rate %u not in table, use index %u", (unsigned)sample_rate,
                 (unsigned)mp4_aac_rates[index]);
    }
    cfg->object_type = 2;   /* AAC-LC */
    cfg->sample_index = index;
    cfg->sample_rate = sample_rate;
    cfg->channels = channels ? (uint8_t)channels : 2;
    if (cfg->channels > 7) {
        cfg->channels = 2;
    }
    return MP4_AAC_OK;
}

/* 位写入器（MSB 先行），只增位不清位：写头之前调用方已把这段清零。 */
struct mp4_aac_bw {
    u8 *p;
    u32 bits;
};

static void mp4_aac_bw_put(struct mp4_aac_bw *w, u32 v, u32 n)
{
    while (n--) {
        u8 mask = (u8)(1u << (7u - (w->bits & 7u)));

        if ((v >> n) & 1u) {
            w->p[w->bits >> 3] |= mask;
        } else {
            w->p[w->bits >> 3] &= (u8)~mask;
        }
        w->bits++;
    }
}

uint32_t mp4_aac_latm_hdr_len(uint32_t payload_len)
{
    /* 长度域 = floor(载荷/255) 个 255 再加 1 个终止字节；45bit 配置 + 该长度域
     * 共 6+L 字节，L = payload/255+1，即 7 + payload/255。 */
    return 7u + payload_len / 255u;
}

/* 生成一帧的 StreamMuxConfig + PayloadLengthInfo。
 * 解码器的 ASC 解析（AudioSpecificConfigFromBitfile_bt）只接受 AOT=2/5、
 * 采样率索引 0..11、声道 ≤7、frameLengthFlag=0，所以这里强制 LC 并把越界索引降到 11。 */
int mp4_aac_latm_header(const struct mp4_aac_cfg *cfg, uint32_t payload_len, uint8_t *dst)
{
    struct mp4_aac_bw w;
    u32 hlen;
    u32 left;

    if (cfg == NULL || dst == NULL) {
        return MP4_AAC_ERR_PARAM;
    }
    if (payload_len == 0 || payload_len > MP4_AAC_LATM_MAX_FRAME ||
        cfg->channels < 1 || cfg->channels > 7) {
        return MP4_AAC_ERR_FRAME;
    }
    hlen = mp4_aac_latm_hdr_len(payload_len);
    memset(dst, 0, hlen);
    w.p = dst;
    w.bits = 0;

    mp4_aac_bw_put(&w, 0, 1);               /* useSameStreamMux=0：本帧自带配置 */
    mp4_aac_bw_put(&w, 0, 1);               /* audioMuxVersion */
    mp4_aac_bw_put(&w, 1, 1);               /* allStreamsSameTimeFraming（0 会被拒） */
    mp4_aac_bw_put(&w, 0, 6);               /* numSubFrames-1，必须 0 */
    mp4_aac_bw_put(&w, 0, 4);               /* numProgram-1，必须 0 */
    mp4_aac_bw_put(&w, 0, 3);               /* numLayer-1，必须 0 */
    mp4_aac_bw_put(&w, 2, 5);               /* ASC: audioObjectType=AAC-LC */
    mp4_aac_bw_put(&w, (cfg->sample_index <= 11) ? cfg->sample_index : 11, 4);
    mp4_aac_bw_put(&w, cfg->channels, 4);
    mp4_aac_bw_put(&w, 0, 3);               /* GASpecificConfig 全 0（frameLengthFlag=0） */
    mp4_aac_bw_put(&w, 0, 3);               /* frameLengthType=0 → 走 255 逃逸长度域 */
    mp4_aac_bw_put(&w, 0xFF, 8);            /* latmBufferFullness：未知 */
    mp4_aac_bw_put(&w, 0, 1);               /* otherDataPresent */
    mp4_aac_bw_put(&w, 0, 1);               /* crcCheckPresent */

    /* 载荷长度：解码器累加 8bit，遇 255 继续，所以恰好 255 时要补一个 0 */
    left = payload_len;
    while (left >= 255) {
        mp4_aac_bw_put(&w, 255, 8);
        left -= 255;
    }
    mp4_aac_bw_put(&w, left, 8);
    return (int)hlen;
}

void mp4_aac_latm_pack(uint8_t *unit, uint32_t hlen, uint32_t payload_len)
{
    u8 first;
    u32 i;

    if (unit == NULL || hlen == 0 || payload_len == 0) {
        return;
    }
    first = unit[hlen];
    /* 载荷整体左移 3bit：载荷从 bit(45+8L) 起，正好落在头末字节的第 5 位之后 */
    for (i = 0; i < payload_len; i++) {
        u8 cur = unit[hlen + i];
        u8 nxt = (i + 1 < payload_len) ? unit[hlen + i + 1] : 0;

        unit[hlen + i] = (u8)((cur << 3) | (nxt >> 5));
    }
    unit[hlen - 1] |= (u8)(first >> 5);
}
