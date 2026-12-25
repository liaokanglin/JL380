/**
 * @file mp4_demux.c
 * @brief MP4 解复用（minimp4）。本 TU 含 minimp4.h（带 <stdio.h>），
 *        不得包含 system/includes.h / fs/fs.h / debug.h（FILE 冲突）。
 */
#include <stdint.h>
#include <string.h>

#include "minimp4.h"
#include "mp4_file_io.h"
#include "mp4_mem.h"
#include "mp4_demux.h"

#define MP4_DEMUX_CACHE_SIZE        MP4_FILE_CACHE_SIZE
#define MP4_DEMUX_MIN_FILE_SIZE     (2u * 1024u)
#define MP4_DEMUX_MAX_FILE_SIZE     (256u * 1024u * 1024u)
#define MP4_DEMUX_PARAM_MAX         512u
#define MP4_DEMUX_ASC_MAX           64u
/* 单个视频样本上限：超过按索引损坏处理，避免按伪造 stsz 申请超大缓冲。 */
#define MP4_DEMUX_MAX_VIDEO_SAMPLE  (1024u * 1024u)

#define MP4_FOURCC(a, b, c, d) \
    (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))

#define MP4_SAMPLE_ENTRY_AVC1       MP4_FOURCC('a', 'v', 'c', '1')
#define MP4_OBJECT_TYPE_MP3         0x6Bu   /* MPEG-1/2 audio, 上游未给宏名 */

#define BOX_MOOV                    MP4_FOURCC('m', 'o', 'o', 'v')
#define BOX_TRAK                    MP4_FOURCC('t', 'r', 'a', 'k')
#define BOX_MDIA                    MP4_FOURCC('m', 'd', 'i', 'a')
#define BOX_HDLR                    MP4_FOURCC('h', 'd', 'l', 'r')
#define BOX_EDTS                    MP4_FOURCC('e', 'd', 't', 's')
#define BOX_ELST                    MP4_FOURCC('e', 'l', 's', 't')

#define MP4_DEMUX_MAX_TRACKS        8       /* 只为 elst 记账；超过部分按无 elst 处理 */

struct mp4_demux {
    MP4D_demux_t mp4;
    struct mp4_demux_info info;
    uint8_t param_sets[MP4_DEMUX_PARAM_MAX];   /* Annex-B SPS/PPS blob */
    uint32_t param_len;
    uint8_t asc[MP4_DEMUX_ASC_MAX];            /* AAC AudioSpecificConfig */
    uint32_t asc_len;
    int32_t edit_media_time[MP4_DEMUX_MAX_TRACKS]; /* elst 首个有效 media_time，-1 = 无 */
};

/* minimp4 读回调：返回 0 成功、非 0 失败（注意与 SDK fs 的"返回字节数"相反）。 */
static int mp4_demux_read_cb(int64_t offset, void *buffer, size_t size, void *token)
{
    struct mp4_file *f = (struct mp4_file *)token;

    if (offset < 0) {
        return -1;
    }
    if (size == 0) {
        return 0;
    }
    if (mp4_file_read_at(f, (unsigned int)offset, buffer, (unsigned int)size) != (int)size) {
        return -1;
    }
    return 0;
}

/* 追加一个 NAL（带 4 字节起始码）到参数集 blob。 */
static int mp4_demux_param_put(struct mp4_demux *d, const void *nal, int nal_len)
{
    const uint8_t *p = (const uint8_t *)nal;
    uint8_t *dst;

    if (nal_len <= 0) {
        return 0;
    }
    if (d->param_len + 4u + (uint32_t)nal_len > MP4_DEMUX_PARAM_MAX) {
        return -1;
    }
    dst = d->param_sets + d->param_len;
    dst[0] = 0x00;
    dst[1] = 0x00;
    dst[2] = 0x00;
    dst[3] = 0x01;
    memcpy(dst + 4, p, (size_t)nal_len);
    d->param_len += 4u + (uint32_t)nal_len;
    return 0;
}

/* 把 avcC 里的 SPS/PPS 逐 NAL 取出并按 Annex-B 拼好；MP4D_read_sps/pps 返回裸 NAL。
 * 返回 0 成功；-1 表示参数集超出缓冲（伪造文件），整轨不可用。 */
static int mp4_demux_build_params(struct mp4_demux *d, unsigned track)
{
    const void *nal;
    int nal_len;
    int i;

    for (i = 0; i < MINIMP4_MAX_SPS; i++) {
        nal = MP4D_read_sps(&d->mp4, track, i, &nal_len);
        if (nal == NULL || nal_len <= 0) {
            break;
        }
        if (mp4_demux_param_put(d, nal, nal_len) != 0) {
            return -1;
        }
    }
    for (i = 0; i < MINIMP4_MAX_PPS; i++) {
        nal = MP4D_read_pps(&d->mp4, track, i, &nal_len);
        if (nal == NULL || nal_len <= 0) {
            break;
        }
        if (mp4_demux_param_put(d, nal, nal_len) != 0) {
            return -1;
        }
    }
    return 0;
}

static int mp4_demux_is_aac_track(const MP4D_track_t *tr)
{
    switch (tr->object_type_indication) {
    case MP4_OBJECT_TYPE_AUDIO_ISO_IEC_14496_3:
    case MP4_OBJECT_TYPE_AUDIO_ISO_IEC_13818_7_MAIN_PROFILE:
    case MP4_OBJECT_TYPE_AUDIO_ISO_IEC_13818_7_LC_PROFILE:
    case MP4_OBJECT_TYPE_AUDIO_ISO_IEC_13818_7_SSR_PROFILE:
        return 1;
    default:
        return 0;
    }
}

/* 单轨最大样本字节数（stsz 表）；无表返回 0。 */
static uint32_t mp4_demux_max_entry(const MP4D_track_t *tr)
{
    uint32_t max_sample = 0;
    unsigned i;

    if (tr->entry_size) {
        for (i = 0; i < tr->sample_count; i++) {
            if (tr->entry_size[i] > max_sample) {
                max_sample = tr->entry_size[i];
            }
        }
    }
    return max_sample;
}

/* 扫描轨道表：视频 avc1、音频 AAC 优先 MP3 兜底。返回错误码或 VIDEO_PLAYER_OK。 */
static int mp4_demux_scan_tracks(struct mp4_demux *d, int *vtrack, int *atrack, int *mtrack)
{
    MP4D_demux_t *mp4 = &d->mp4;
    struct mp4_demux_info *info = &d->info;
    MP4D_track_t *tr;
    unsigned i;

    *vtrack = -1;
    *atrack = -1;
    *mtrack = -1;

    for (i = 0; i < mp4->track_count; i++) {
        tr = &mp4->track[i];
        if (tr->sample_count == 0) {
            continue;
        }
        if (tr->handler_type == MP4D_HANDLER_TYPE_VIDE) {
            if (tr->object_type_indication == MP4_OBJECT_TYPE_AVC &&
                tr->sample_entry == MP4_SAMPLE_ENTRY_AVC1 &&
                tr->dsi != NULL && tr->dsi_bytes > 0) {
                if (*vtrack < 0) {
                    *vtrack = (int)i;
                }
            } else {
                info->unsupported |= MP4_DEMUX_UNSUP_VIDEO;
            }
        } else if (tr->handler_type == MP4D_HANDLER_TYPE_SOUN) {
            if (mp4_demux_is_aac_track(tr)) {
                if (*atrack < 0) {
                    *atrack = (int)i;
                }
            } else if (tr->object_type_indication == MP4_OBJECT_TYPE_MP3) {
                if (*mtrack < 0) {
                    *mtrack = (int)i;
                }
            } else {
                info->unsupported |= MP4_DEMUX_UNSUP_AUDIO;
            }
        }
    }

    if (*vtrack < 0) {
        info->unsupported |= MP4_DEMUX_NO_VIDEO;
        /* 有视频轨但编码不支持 → CODEC；连视频轨都没有 → HEADER。 */
        return (info->unsupported & MP4_DEMUX_UNSUP_VIDEO) ? VIDEO_PLAYER_ERR_CODEC : VIDEO_PLAYER_ERR_HEADER;
    }
    return VIDEO_PLAYER_OK;
}

static int mp4_demux_fill_video(struct mp4_demux *d, int vtrack)
{
    MP4D_track_t *tr = &d->mp4.track[vtrack];
    struct mp4_demux_info *info = &d->info;
    uint32_t max_sample;

    info->video_track = (uint32_t)vtrack;
    info->video_samples = tr->sample_count;
    info->video_timescale = tr->timescale ? tr->timescale : 1000u;
    info->length_size = (uint8_t)(tr->CodecDescription.avc1.lengthSizeMinusOne + 1u);
    if (info->length_size > 4) {
        return VIDEO_PLAYER_ERR_HEADER;
    }
    info->width = (uint16_t)tr->SampleDescription.video.width;
    info->height = (uint16_t)tr->SampleDescription.video.height;

    max_sample = mp4_demux_max_entry(tr);
    if (max_sample == 0) {
        return VIDEO_PLAYER_ERR_HEADER;
    }
    if (max_sample > MP4_DEMUX_MAX_VIDEO_SAMPLE) {
        return VIDEO_PLAYER_ERR_UNIT;
    }
    info->video_max_sample = max_sample;

    if (mp4_demux_build_params(d, (unsigned)vtrack) != 0 || d->param_len == 0) {
        return VIDEO_PLAYER_ERR_HEADER;
    }
    return VIDEO_PLAYER_OK;
}

static void mp4_demux_fill_audio(struct mp4_demux *d, int atrack, int is_mp3)
{
    MP4D_track_t *tr;
    struct mp4_demux_info *info = &d->info;

    if (atrack < 0) {
        return;
    }
    tr = &d->mp4.track[atrack];
    info->audio_track = (uint32_t)atrack;
    info->audio_samples = tr->sample_count;
    info->audio_timescale = tr->timescale ? tr->timescale : 1000u;
    info->audio_codec = is_mp3 ? MP4_AUDIO_MP3 : MP4_AUDIO_AAC;
    info->audio_sample_rate = tr->SampleDescription.audio.samplerate_hz;
    if (info->audio_sample_rate == 0) {
        info->audio_sample_rate = info->audio_timescale;
    }
    info->audio_channels = (uint16_t)tr->SampleDescription.audio.channelcount;
    if (info->audio_channels == 0) {
        info->audio_channels = 1;
    }
    info->audio_max_sample = mp4_demux_max_entry(tr);

    /* 编码器延迟：elst media_time（媒体时基）除以首帧时长 = 要跳过的样本数。
     * sgpd/sbgp 的 roll 组只是随机访问的预卷提示，不作跳过依据。 */
    if (atrack < MP4_DEMUX_MAX_TRACKS && d->edit_media_time[atrack] > 0) {
        unsigned frame_bytes = 0;
        unsigned dts = 0;
        unsigned pts = 0;
        unsigned dur = 0;

        MP4D_frame_offset(&d->mp4, (unsigned)atrack, 0, &frame_bytes, &dts, &pts, &dur, NULL);
        if (dur > 0) {
            uint32_t skip = (uint32_t)d->edit_media_time[atrack] / dur;
            if (skip > 0 && skip < info->audio_samples) {
                info->audio_skip_samples = skip;
            }
        }
    }

    if (info->audio_codec == MP4_AUDIO_AAC && tr->dsi && tr->dsi_bytes) {
        uint32_t n = tr->dsi_bytes;
        if (n > MP4_DEMUX_ASC_MAX) {
            n = MP4_DEMUX_ASC_MAX;
        }
        memcpy(d->asc, tr->dsi, n);
        d->asc_len = n;
    }
}

static void mp4_demux_note_duration(struct mp4_demux *d)
{
    if (d->mp4.timescale) {
        uint64_t dur = ((uint64_t)d->mp4.duration_hi << 32) | d->mp4.duration_lo;
        uint64_t ms = dur * 1000u / d->mp4.timescale;
        d->info.duration_ms = (ms > 0xFFFFFFFFu) ? 0xFFFFFFFFu : (uint32_t)ms;
    }
}

/* ---------------- edts/elst：音频起始跳过（编码器延迟） ---------------- */

static uint32_t mp4_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* 读 off 处的 box 头：*body 为负载起点，*next 为下一个 box 起点。
 * box 树来自不可信文件，尺寸越界一律返回 -1。 */
static int mp4_box_at(struct mp4_file *f, uint32_t off, uint32_t end,
                      uint32_t *type, uint32_t *body, uint32_t *next)
{
    uint8_t h[8];
    uint32_t size;

    if (off + 8 > end || mp4_file_read_at(f, off, h, 8) != 8) {
        return -1;
    }
    size = mp4_be32(h);
    *type = mp4_be32(h + 4);
    if (size == 1) {
        if (off + 16 > end || mp4_file_read_at(f, off + 8, h, 8) != 8 || mp4_be32(h) != 0) {
            return -1;                          /* largesize 高 32 位非 0：不认 */
        }
        size = mp4_be32(h + 4);
        *body = off + 16;
    } else if (size == 0) {
        size = end - off;                       /* 延伸到父 box 末尾 */
        *body = off + 8;
    } else {
        *body = off + 8;
    }
    if (size < 8 || off + size > end) {
        return -1;
    }
    *next = off + size;
    return 0;
}

/* 在 [start, end) 的子 box 中找第一个 want。 */
static int mp4_box_find(struct mp4_file *f, uint32_t start, uint32_t end, uint32_t want,
                        uint32_t *body, uint32_t *box_end)
{
    uint32_t off = start;
    uint32_t type;
    uint32_t b;
    uint32_t next;

    while (mp4_box_at(f, off, end, &type, &b, &next) == 0) {
        if (type == want) {
            *body = b;
            *box_end = next;
            return 0;
        }
        off = next;
    }
    return -1;
}

/* elst 的 media_time 是"媒体时基起点"，音频用它表达编码器延迟（常见一帧 1024）。
 * media_time = -1 是空编辑，只是表现层延时，跳过。v1 的 64 位值超出 int32 视为无效。 */
static void mp4_demux_read_edit(struct mp4_demux *d, struct mp4_file *f,
                                uint32_t trak_b, uint32_t trak_e, unsigned ti)
{
    uint8_t buf[20];
    uint32_t mdia_b, mdia_e;
    uint32_t hdlr_b, hdlr_e;
    uint32_t edts_b, edts_e;
    uint32_t elst_b, elst_e;
    uint32_t ver, count, i, need;
    uint64_t pos;
    int32_t mt;

    /* 只要音频轨：hdlr 负载第 9..12 字节是 handler_type */
    if (mp4_box_find(f, trak_b, trak_e, BOX_MDIA, &mdia_b, &mdia_e) != 0 ||
        mp4_box_find(f, mdia_b, mdia_e, BOX_HDLR, &hdlr_b, &hdlr_e) != 0 ||
        hdlr_e - hdlr_b < 12 ||
        mp4_file_read_at(f, hdlr_b, buf, 12) != 12 ||
        buf[8] != 's' || buf[9] != 'o' || buf[10] != 'u' || buf[11] != 'n') {
        return;
    }
    if (mp4_box_find(f, trak_b, trak_e, BOX_EDTS, &edts_b, &edts_e) != 0 ||
        mp4_box_find(f, edts_b, edts_e, BOX_ELST, &elst_b, &elst_e) != 0 ||
        elst_e - elst_b < 8 ||
        mp4_file_read_at(f, elst_b, buf, 8) != 8) {
        return;
    }
    ver = buf[0];
    count = mp4_be32(buf + 4);                  /* version/flags + entry_count */
    if (count == 0 || count > 16) {
        return;
    }
    need = (ver == 1) ? 20u : 12u;              /* segment_duration + media_time + rate */
    pos = (uint64_t)elst_b + 8;
    for (i = 0; i < count; i++) {
        if (pos + need > elst_e || mp4_file_read_at(f, (uint32_t)pos, buf, need) != (int)need) {
            return;
        }
        if (ver == 1) {
            if (mp4_be32(buf + 8) == 0 && mp4_be32(buf + 12) < 0x7FFFFFFFu) {
                mt = (int32_t)mp4_be32(buf + 12);
            } else {
                mt = -1;
            }
        } else {
            mt = (int32_t)mp4_be32(buf + 4);
        }
        if (mt >= 0) {
            d->edit_media_time[ti] = mt;
            return;
        }
        pos += need;
    }
}

/* 按 trak 出现顺序记账（与 minimp4 的轨道编号一致），音频轨在 fill_audio 里再取用。 */
static void mp4_demux_read_edits(struct mp4_demux *d, struct mp4_file *f)
{
    uint32_t end = mp4_file_size(f);
    uint32_t moov_b, moov_e;
    uint32_t off, type, body, next;
    unsigned i;
    unsigned ti = 0;

    for (i = 0; i < MP4_DEMUX_MAX_TRACKS; i++) {
        d->edit_media_time[i] = -1;
    }
    if (mp4_box_find(f, 0, end, BOX_MOOV, &moov_b, &moov_e) != 0) {
        return;
    }
    off = moov_b;
    while (ti < MP4_DEMUX_MAX_TRACKS &&
           mp4_box_at(f, off, moov_e, &type, &body, &next) == 0) {
        if (type == BOX_TRAK) {
            mp4_demux_read_edit(d, f, body, next, ti);
            ti++;
        }
        off = next;
    }
}

/* 选轨并填 info。 */
static int mp4_demux_pick_tracks(struct mp4_demux *d)
{
    struct mp4_demux_info *info = &d->info;
    int vtrack;
    int atrack;
    int mtrack;
    int is_mp3 = 0;
    int ret;

    info->video_track = MP4_DEMUX_TRACK_NONE;
    info->audio_track = MP4_DEMUX_TRACK_NONE;

    ret = mp4_demux_scan_tracks(d, &vtrack, &atrack, &mtrack);
    if (ret != VIDEO_PLAYER_OK) {
        return ret;
    }
    ret = mp4_demux_fill_video(d, vtrack);
    if (ret != VIDEO_PLAYER_OK) {
        return ret;
    }

    /* 音频轨：AAC 优先，其次 MP3 */
    if (atrack < 0 && mtrack >= 0) {
        atrack = mtrack;
        is_mp3 = 1;
        info->unsupported |= MP4_DEMUX_MP3_FALLBACK;
    }
    mp4_demux_fill_audio(d, atrack, is_mp3);
    mp4_demux_note_duration(d);
    return VIDEO_PLAYER_OK;
}

/* 打开文件并校验大小；失败返回 NULL 且 *ret 已填错误码。 */
static struct mp4_file *mp4_demux_open_file(const char *path, uint32_t *size, int *ret)
{
    int ferr = VIDEO_PLAYER_OK;
    struct mp4_file *f;
    unsigned int sz;

    f = mp4_file_open(path, MP4_DEMUX_CACHE_SIZE, &ferr);
    if (f == NULL) {
        /* mp4_file_open 直接返回统一错误码（enum video_player_err），无需再映射。 */
        *ret = ferr;
        return NULL;
    }

    sz = mp4_file_size(f);
    if (sz < MP4_DEMUX_MIN_FILE_SIZE || sz > MP4_DEMUX_MAX_FILE_SIZE) {
        mp4_file_close(f);
        *ret = VIDEO_PLAYER_ERR_FILE_SIZE;
        return NULL;
    }
    *size = sz;
    return f;
}

struct mp4_demux *mp4_demux_open(const char *path, int *err)
{
    struct mp4_demux *d;
    struct mp4_file *f;
    int ret;

    if (err) {
        *err = VIDEO_PLAYER_OK;
    }
    if (path == NULL) {
        if (err) {
            *err = VIDEO_PLAYER_ERR_PARAM;
        }
        return NULL;
    }

    d = mp4_mem_alloc(sizeof(*d));
    if (d == NULL) {
        if (err) {
            *err = VIDEO_PLAYER_ERR_NO_MEM;
        }
        return NULL;
    }
    memset(d, 0, sizeof(*d));

    f = mp4_demux_open_file(path, &d->info.file_size, &ret);
    if (f == NULL) {
        goto fail;
    }
    if (!MP4D_open(&d->mp4, mp4_demux_read_cb, f, (int64_t)d->info.file_size)) {
        ret = VIDEO_PLAYER_ERR_HEADER;
        mp4_file_close(f);
        goto fail_close_mp4;
    }
    /* moov 已全部读入内存；edts/elst minimp4 不解析，这里补一遍（需要文件句柄） */
    mp4_demux_read_edits(d, f);
    mp4_file_close(f);

    ret = mp4_demux_pick_tracks(d);
    if (ret != VIDEO_PLAYER_OK) {
        goto fail_close_mp4;
    }

    if (err) {
        *err = VIDEO_PLAYER_OK;
    }
    return d;

fail_close_mp4:
    MP4D_close(&d->mp4);    /* 内部已释放的指针都置 NULL，重复调用安全 */
fail:
    mp4_mem_free(d);
    if (err) {
        *err = ret;
    }
    return NULL;
}

void mp4_demux_close(struct mp4_demux *d)
{
    if (d == NULL) {
        return;
    }
    MP4D_close(&d->mp4);
    mp4_mem_free(d);
}

void mp4_demux_get_info(const struct mp4_demux *d, struct mp4_demux_info *info)
{
    if (d == NULL || info == NULL) {
        return;
    }
    *info = d->info;
}

static int mp4_demux_get_sample(MP4D_demux_t *mp4, uint32_t track, uint32_t idx,
                                uint32_t count, struct mp4_sample *s)
{
    unsigned frame_bytes = 0;
    unsigned dts = 0;
    unsigned pts = 0;
    unsigned duration = 0;
    MP4D_file_offset_t offset;

    if (s == NULL || track >= mp4->track_count || idx >= count) {
        return VIDEO_PLAYER_ERR_PARAM;
    }

    /* is_sync 传 NULL：minimp4 的实现按 stss 线性回溯，逐样本调用会退化成 O(n²)。 */
    offset = MP4D_frame_offset(mp4, track, idx, &frame_bytes, &dts, &pts, &duration, NULL);
    if (frame_bytes == 0) {
        return VIDEO_PLAYER_ERR_UNIT;
    }
    if ((uint64_t)offset + frame_bytes > (uint64_t)mp4->read_size) {
        return VIDEO_PLAYER_ERR_UNIT;
    }

    s->offset = (uint32_t)offset;
    s->size = frame_bytes;
    s->dts = dts;
    s->pts = pts;
    s->duration = duration;
    return VIDEO_PLAYER_OK;
}

int mp4_demux_video_sample(struct mp4_demux *d, uint32_t idx, struct mp4_sample *s)
{
    if (d == NULL || d->info.video_track == MP4_DEMUX_TRACK_NONE) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    return mp4_demux_get_sample(&d->mp4, d->info.video_track, idx,
                                d->info.video_samples, s);
}

int mp4_demux_audio_sample(struct mp4_demux *d, uint32_t idx, struct mp4_sample *s)
{
    if (d == NULL || d->info.audio_track == MP4_DEMUX_TRACK_NONE) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    return mp4_demux_get_sample(&d->mp4, d->info.audio_track, idx,
                                d->info.audio_samples, s);
}

const uint8_t *mp4_demux_param_sets(const struct mp4_demux *d, uint32_t *len)
{
    if (d == NULL || d->param_len == 0) {
        if (len) {
            *len = 0;
        }
        return NULL;
    }
    if (len) {
        *len = d->param_len;
    }
    return d->param_sets;
}

const uint8_t *mp4_demux_asc(const struct mp4_demux *d, uint32_t *len)
{
    if (d == NULL || d->asc_len == 0) {
        if (len) {
            *len = 0;
        }
        return NULL;
    }
    if (len) {
        *len = d->asc_len;
    }
    return d->asc;
}
