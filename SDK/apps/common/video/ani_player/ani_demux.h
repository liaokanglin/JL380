/**
 * @file ani_demux.h
 * @brief ANI (JieLi watch animation) container demuxer — ANI0 / ANI1 / ANI2.
 *        只依赖 SDK 文件系统；勿与 TinyH264 头文件同编译单元（<stdio.h> 的 FILE 撞名）。
 */
#ifndef __ANI_DEMUX_H__
#define __ANI_DEMUX_H__

#include "system/includes.h"

/* Magic values ("ANI0" ... as read after the inversion wrapper). */
#define ANI_MAGIC_ANI0          "ANI0"
#define ANI_MAGIC_ANI1          "ANI1"
#define ANI_MAGIC_ANI2          "ANI2"
#define ANI_MAGIC_LEN           4

/* Storage mode of the material: ANI_DEMUX_INVERT picks how much of the file is
 * stored bit-inverted.  ANI_INV_ALL is the default. */
#define ANI_INV_NONE            0
#define ANI_INV_HEAD            1
#define ANI_INV_ALL             2
#ifndef ANI_DEMUX_INVERT
#define ANI_DEMUX_INVERT        ANI_INV_ALL
#endif
/* Head length used by ANI_INV_HEAD. */
#define ANI_INV_BYTES           4096u
/* Minimum header length. */
#define ANI_HDR_MIN_LEN         20u
/* Upper bound of the unit prefix searched before the payload. */
#define ANI_FRAME_HEAD_SKIP     4u

/* Upper bounds used to reject corrupt headers instead of allocating blindly. */
#ifndef ANI_DEMUX_IDX_MAX
#define ANI_DEMUX_IDX_MAX       (16u * 1024u)          /* index table bytes */
#endif
#ifndef ANI_DEMUX_FRAME_MAX
#define ANI_DEMUX_FRAME_MAX     (512u * 1024u)         /* one ANI0/ANI2 unit */
#endif
#ifndef ANI_DEMUX_STREAM_MAX
#define ANI_DEMUX_STREAM_MAX    (2u * 1024u * 1024u)   /* whole ANI1 payload */
#endif

enum ani_format {
    ANI_FORMAT_UNKNOWN = 0,
    ANI_FORMAT_ANI0,
    ANI_FORMAT_ANI1,
    ANI_FORMAT_ANI2,
};

struct ani_demux_info {
    enum ani_format format;
    u32 file_size;
    u32 idx_pos;        /* raw header field */
    u32 idx_len;        /* index table bytes (ANI0) */
    u32 data_pos;
    u32 data_len;
    u32 frame_cnt;      /* ANI0: idx_len / 8; others: 0 (unknown) */
};

struct ani_demux {
    FILE *fp;
    enum ani_format format;
    u32 file_size;
    u32 idx_pos;
    u32 idx_len;
    u32 data_pos;
    u32 data_len;

    /* Leading bytes stored bit-inverted, set from ANI_DEMUX_INVERT. */
    u32 inv_limit;

    u8 *idx_tab;        /* ANI0: frame_cnt * 2 u32 pairs */
    u32 frame_cnt;
    u32 idx_first;      /* first playable ANI0 index */
    u8 ani0_len_end;    /* index pair layout variant */
    u32 ani0_next_off;  /* byte offset right after the last ANI0 unit */

    u8 *frame_buf;      /* ANI0/ANI2 reused unit buffer */
    u32 frame_buf_size;

    u8 *stream_buf;     /* ANI1 whole payload */
    u32 stream_len;

    u32 unit_idx;       /* next ANI0 index; ANI1 handed-out flag; ANI2 counter */
    u32 stream_off;     /* ANI2 sequential read offset (ANI1 cursor lives in the player) */

    u8 opened;
};

/**
 * @brief Open and parse an .ani file.
 *
 * @return 0 on success, VIDEO_PLAYER_ERR_* negative code on error (ani_player.h).
 */
int ani_demux_open(struct ani_demux *d, const char *path);

void ani_demux_close(struct ani_demux *d);

/**
 * @brief Rewind playback to the first unit / stream offset zero.
 */
void ani_demux_rewind(struct ani_demux *d);

/**
 * @brief Fetch the next container unit.
 *
 * ANI0/ANI2: returns one indexed / length-prefixed unit in d->frame_buf.
 * ANI1     : returns the whole Annex-B payload once (d->stream_buf) and then 0.
 *
 * @param frame  output pointer, valid until the next call / close
 * @param len    output length in bytes
 *
 * @return 1 = unit available, 0 = end of stream, VIDEO_PLAYER_ERR_* negative code on error
 */
int ani_demux_next_frame(struct ani_demux *d, u8 **frame, u32 *len);

/**
 * @brief Fill the parsed container information (for logs / diagnostics).
 */
void ani_demux_get_info(const struct ani_demux *d, struct ani_demux_info *info);

#endif /* __ANI_DEMUX_H__ */
