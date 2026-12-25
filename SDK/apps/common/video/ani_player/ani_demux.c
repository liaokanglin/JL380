/**
 * @file ani_demux.c
 * @brief ANI container demuxer (ANI0 / ANI1 / ANI2); reads go through
 *        ani_fread_inv() so callers see the bit-inversion already undone.
 */
#include "ani_demux.h"
#include "ani_player.h"     /* 统一错误码 enum video_player_err */
#include "ani_mem.h"

#define LOG_TAG_CONST       VIDEO_ANI
#define LOG_TAG             "[ANI]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

/* Grow unit buffers in 4 KB steps to avoid one alloc per slightly larger frame. */
#define ANI_ALLOC_ALIGN         4096u
/* How far past the indexed length a unit is read while looking for its end. */
#define ANI_UNIT_LOOKAHEAD      8192u

static u32 ani_rd_le32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static u32 ani_rd_be32(const u8 *p)
{
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | (u32)p[3];
}

/* fread() counterpart that applies the selected bit-inversion.  A byte is
 * inverted iff its absolute offset is below d->inv_limit, so a read straddling
 * the limit is split in two parts. */
static int ani_fread_inv(struct ani_demux *d, void *buf, u32 len)
{
    u8 *p = (u8 *)buf;
    u32 pos;
    u32 head;
    u32 done = 0;
    int r;

    if (len == 0) {
        return 0;
    }

    pos = ftell(d->fp);
    if (pos >= d->inv_limit) {
        return fread(p, 1, len, d->fp);
    }

    head = d->inv_limit - pos;
    if (head > len) {
        head = len;
    }

    r = fread(p, 1, head, d->fp);
    if (r <= 0) {
        return r;
    }
    for (u32 i = 0; i < (u32)r; i++) {
        p[i] = (u8)~p[i];
    }
    done = (u32)r;

    if (done < len) {
        r = fread(p + done, 1, len - done, d->fp);
        if (r < 0) {
            return (int)done;
        }
        done += (u32)r;
    }
    return (int)done;
}

static int ani_read_at(struct ani_demux *d, u32 off, void *buf, u32 len)
{
    if (fseek(d->fp, off, SEEK_SET) != 0) {
        return VIDEO_PLAYER_ERR_READ;
    }
    return ani_fread_inv(d, buf, len);
}

/* Inversion span is chosen at build time; it must match the material. */
static void ani_set_inversion(struct ani_demux *d)
{
#if (ANI_DEMUX_INVERT == ANI_INV_NONE)
    d->inv_limit = 0;
#elif (ANI_DEMUX_INVERT == ANI_INV_HEAD)
    d->inv_limit = (d->file_size < ANI_INV_BYTES) ? d->file_size : ANI_INV_BYTES;
#else
    d->inv_limit = d->file_size;
#endif
}

/* (Re)allocate the shared ANI0/ANI2 unit buffer; kept across frames. */
static int ani_ensure_frame_buf(struct ani_demux *d, u32 need)
{
    u8 *p;

    if (d->frame_buf && d->frame_buf_size >= need) {
        return 0;
    }

    need = (need + ANI_ALLOC_ALIGN - 1) & ~(ANI_ALLOC_ALIGN - 1);
    p = ani_malloc(need);
    if (p == NULL) {
        log_error("frame buf %u alloc failed", need);
        return VIDEO_PLAYER_ERR_NO_MEM;
    }
    if (d->frame_buf) {
        ani_free(d->frame_buf);
    }
    d->frame_buf = p;
    d->frame_buf_size = need;
    return 0;
}

static int ani_parse_header(struct ani_demux *d)
{
    u8 hdr[ANI_HDR_MIN_LEN];
    int r;

    r = ani_read_at(d, 0, hdr, sizeof(hdr));
    if (r != (int)sizeof(hdr)) {
        log_error("header read %d/%u", r, (u32)sizeof(hdr));
        return VIDEO_PLAYER_ERR_READ;
    }

    if (!memcmp(hdr, ANI_MAGIC_ANI0, ANI_MAGIC_LEN)) {
        d->format = ANI_FORMAT_ANI0;
    } else if (!memcmp(hdr, ANI_MAGIC_ANI1, ANI_MAGIC_LEN)) {
        d->format = ANI_FORMAT_ANI1;
    } else if (!memcmp(hdr, ANI_MAGIC_ANI2, ANI_MAGIC_LEN)) {
        d->format = ANI_FORMAT_ANI2;
    } else {
        log_error("bad magic %02x %02x %02x %02x", hdr[0], hdr[1], hdr[2], hdr[3]);
        return VIDEO_PLAYER_ERR_MAGIC;
    }

    d->idx_pos  = ani_rd_le32(hdr + 4);
    d->idx_len  = ani_rd_le32(hdr + 8);
    d->data_pos = ani_rd_le32(hdr + 12);
    d->data_len = ani_rd_le32(hdr + 16);
    log_debug("hdr fmt=%u idx=%u@%u data=%u+%u inv=%u", (unsigned)d->format,
              d->idx_len, d->idx_pos, d->data_pos, d->data_len, d->inv_limit);
    return 0;
}

static int ani_data_area_ok(const struct ani_demux *d)
{
    if (d->data_pos >= d->file_size ||
        d->file_size - d->data_pos < ANI_FRAME_HEAD_SKIP) {
        log_error("data_pos %u outside file %u", d->data_pos, d->file_size);
        return 0;
    }
    return 1;
}

/* Tell the two observed index layouts apart; returns 1 for the newer one. */
static int ani0_idx_len_end(const u8 *tab, u32 cnt)
{
    u32 sum = 0;

    for (u32 i = 1; i < cnt; i++) {
        sum += ani_rd_le32(tab + i * 8);
        if (sum != ani_rd_le32(tab + i * 8 + 4)) {
            return 0;
        }
    }
    return cnt > 1;
}

static int ani_open_ani0(struct ani_demux *d)
{
    if (d->idx_len == 0 || (d->idx_len % 8) != 0 || d->idx_len > ANI_DEMUX_IDX_MAX) {
        log_error("bad idxlen %u", d->idx_len);
        return VIDEO_PLAYER_ERR_HEADER;
    }
    if (!ani_data_area_ok(d)) {
        return VIDEO_PLAYER_ERR_HEADER;
    }

    d->frame_cnt = d->idx_len / 8;
    d->idx_tab = ani_malloc(d->idx_len);
    if (d->idx_tab == NULL) {
        log_error("idx tab %u alloc failed", d->idx_len);
        return VIDEO_PLAYER_ERR_NO_MEM;
    }

    if (ani_read_at(d, ANI_HDR_MIN_LEN, d->idx_tab, d->idx_len) != (int)d->idx_len) {
        log_error("idx tab read failed");
        return VIDEO_PLAYER_ERR_READ;
    }

    d->ani0_len_end = (u8)ani0_idx_len_end(d->idx_tab, d->frame_cnt);
    d->idx_first = 0;
    if (d->ani0_len_end) {
        /* Skip leading table entries that are not frames. */
        while (d->idx_first < d->frame_cnt &&
               ani_rd_le32(d->idx_tab + d->idx_first * 8 + 4) <
               ani_rd_le32(d->idx_tab + d->idx_first * 8)) {
            d->idx_first++;
        }
    }
    d->unit_idx = d->idx_first;

    log_info("ANI0 file=%u idx=%u frames=%u data=%u+%u inv=%u idx=%s",
             d->file_size, d->idx_len, d->frame_cnt, d->data_pos, d->data_len,
             d->inv_limit, d->ani0_len_end ? "len+end" : "off+len");
    return 0;
}

static int ani_open_ani1(struct ani_demux *d)
{
    u32 plen = d->file_size - ANI_MAGIC_LEN;
    int r;

    if (plen == 0 || plen > ANI_DEMUX_STREAM_MAX) {
        log_error("ANI1 payload %u unsupported", plen);
        return VIDEO_PLAYER_ERR_FILE_SIZE;
    }

    d->stream_buf = ani_malloc(plen);
    if (d->stream_buf == NULL) {
        log_error("ANI1 stream %u alloc failed", plen);
        return VIDEO_PLAYER_ERR_NO_MEM;
    }

    if (fseek(d->fp, ANI_MAGIC_LEN, SEEK_SET) != 0) {
        return VIDEO_PLAYER_ERR_READ;
    }
    r = ani_fread_inv(d, d->stream_buf, plen);
    if (r != (int)plen) {
        log_error("ANI1 read %d/%u", r, plen);
        return VIDEO_PLAYER_ERR_READ;
    }

    d->stream_len = plen;
    log_info("ANI1 file=%u stream=%u inv=%u", d->file_size, plen, d->inv_limit);
    return 0;
}

static int ani_open_ani2(struct ani_demux *d)
{
    if (!ani_data_area_ok(d)) {
        return VIDEO_PLAYER_ERR_HEADER;
    }

    d->stream_off = d->data_pos + ANI_FRAME_HEAD_SKIP;
    log_info("ANI2 file=%u data=%u+%u", d->file_size, d->data_pos, d->data_len);
    return 0;
}

/* Locate the first start code inside the unit prefix; 0 when there is none. */
static int ani_unit_payload(const u8 *p, u32 len, u32 *off)
{
    for (u32 k = 0; k <= ANI_FRAME_HEAD_SKIP + 1u && k + 3 <= len; k++) {
        if (p[k] == 0 && p[k + 1] == 0 && p[k + 2] == 1) {
            *off = k;
            return 1;
        }
    }
    return 0;
}

/* First start code at or after 'from', or 'len' when there is none. */
static u32 ani_start_code_from(const u8 *p, u32 len, u32 from)
{
    for (u32 k = from; k + 3 <= len; k++) {
        if (p[k] == 0 && p[k + 1] == 0 && p[k + 2] == 1) {
            return k;
        }
    }
    return len;
}

static int ani_next_ani0(struct ani_demux *d, u8 **frame, u32 *len)
{
    const u8 *it;
    u32 off;
    u32 plen;
    u32 pay;
    int r;

    while (d->unit_idx < d->frame_cnt) {
        it = d->idx_tab + d->unit_idx * 8;
        d->unit_idx++;

        if (d->ani0_len_end) {
            plen = ani_rd_le32(it);
            off = ani_rd_le32(it + 4);
            if (plen <= ANI_FRAME_HEAD_SKIP || off < plen || off > d->data_len) {
                log_warn("ani0 unit %u bad span len=%u end=%u",
                         d->unit_idx - 1, plen, off);
                continue;
            }
            off = d->data_pos + off - plen;
        } else {
            off = ani_rd_le32(it);
            plen = ani_rd_le32(it + 4);
            if (plen == 0 || off > d->data_len || plen > d->data_len - off) {
                log_error("ani0 unit %u out of range off=%u len=%u",
                          d->unit_idx - 1, off, plen);
                continue;
            }
            off = d->data_pos + ANI_FRAME_HEAD_SKIP + off;
        }

        if (plen > ANI_DEMUX_FRAME_MAX ||
            off > d->file_size || plen > d->file_size - off) {
            log_error("ani0 unit %u beyond file off=%u len=%u",
                      d->unit_idx - 1, off, plen);
            continue;
        }

        if (d->ani0_len_end) {
            u8 head[ANI_FRAME_HEAD_SKIP + 4];
            u32 limit;
            u32 start;
            u32 avail;
            u32 rlen;
            u32 k;

            if (off + sizeof(head) > d->file_size) {
                log_error("ani0 unit %u beyond file off=%u len=%u",
                          d->unit_idx - 1, off, plen);
                continue;
            }
            r = ani_read_at(d, off, head, sizeof(head));
            if (r != (int)sizeof(head)) {
                return VIDEO_PLAYER_ERR_READ;
            }

            if (ani_unit_payload(head, sizeof(head), &pay)) {
                start = off + pay;
                if (start < d->ani0_next_off) {
                    start = d->ani0_next_off;
                }
            } else {
                /* A damaged offset still leaves the units back to back. */
                if (d->ani0_next_off == 0) {
                    log_warn("ani0 unit %u has no start code, skipped",
                             d->unit_idx - 1);
                    continue;
                }
                start = d->ani0_next_off;
            }

            limit = d->data_pos + d->data_len;
            if (limit > d->file_size) {
                limit = d->file_size;
            }
            if (start >= limit) {
                continue;
            }
            avail = limit - start;

            /* The index can end a frame early, so read past it and stop at the
             * next start code, which is where the following unit begins. */
            rlen = plen + ANI_UNIT_LOOKAHEAD;
            if (rlen > avail) {
                rlen = avail;
            }
            if (ani_ensure_frame_buf(d, rlen) != 0) {
                return VIDEO_PLAYER_ERR_NO_MEM;
            }
            r = ani_read_at(d, start, d->frame_buf, rlen);
            if (r != (int)rlen) {
                log_error("ani0 unit %u read %d/%u", d->unit_idx - 1, r, rlen);
                return VIDEO_PLAYER_ERR_READ;
            }

            k = (plen > ANI_FRAME_HEAD_SKIP) ? (plen - ANI_FRAME_HEAD_SKIP) : 0;
            k = ani_start_code_from(d->frame_buf, rlen, k);
            if (k < rlen) {
                rlen = k;
            } else {
                rlen = (plen < avail) ? plen : avail;
            }
            if (rlen <= ANI_FRAME_HEAD_SKIP) {
                continue;
            }

            d->ani0_next_off = start + rlen;
            *frame = d->frame_buf;
            *len = rlen;
            log_debug("ani0 unit %u off=%u len=%u (len+end)",
                      d->unit_idx - 1, start, rlen);
            return 1;
        }

        if (ani_ensure_frame_buf(d, plen) != 0) {
            return VIDEO_PLAYER_ERR_NO_MEM;
        }

        r = ani_read_at(d, off, d->frame_buf, plen);
        if (r != (int)plen) {
            log_error("ani0 unit %u read %d/%u", d->unit_idx - 1, r, plen);
            return VIDEO_PLAYER_ERR_READ;
        }
        if (!ani_unit_payload(d->frame_buf, plen, &pay)) {
            log_warn("ani0 unit %u has no start code, skipped", d->unit_idx - 1);
            continue;
        }

        *frame = d->frame_buf + pay;
        *len = plen - pay;
        log_debug("ani0 unit %u off=%u len=%u (off+len)",
                  d->unit_idx - 1, off + pay, plen - pay);
        return 1;
    }
    return 0;
}

static int ani_next_ani1(struct ani_demux *d, u8 **frame, u32 *len)
{
    /* The whole Annex-B payload is handed out exactly once per rewind(); the
     * player advances inside it with the decoder's readBytes. */
    if (d->unit_idx > 0) {
        return 0;
    }
    d->unit_idx++;

    *frame = d->stream_buf;
    *len = d->stream_len;
    return 1;
}

static int ani_next_ani2(struct ani_demux *d, u8 **frame, u32 *len)
{
    u8 lb[ANI_FRAME_HEAD_SKIP];
    u32 plen;
    u32 left;
    int r;

    if (d->stream_off >= d->file_size) {
        return 0;
    }
    left = d->file_size - d->stream_off;
    if (left < ANI_FRAME_HEAD_SKIP) {
        log_warn("ANI2 %u trailing bytes ignored", left);
        return 0;
    }

    r = ani_read_at(d, d->stream_off, lb, sizeof(lb));
    if (r != (int)sizeof(lb)) {
        return 0;
    }
    plen = ani_rd_be32(lb);

    if (plen == 0 || plen > ANI_DEMUX_FRAME_MAX || plen > left - ANI_FRAME_HEAD_SKIP) {
        log_error("ANI2 unit %u bad len %u at %u", d->unit_idx, plen, d->stream_off);
        /* The length field is our only frame boundary: a bad one is fatal for
         * this pass, so end the stream (the player applies repeat handling)
         * instead of retrying the same garbage unit forever. */
        d->stream_off = d->file_size;
        return VIDEO_PLAYER_ERR_UNIT;
    }

    if (ani_ensure_frame_buf(d, plen) != 0) {
        return VIDEO_PLAYER_ERR_NO_MEM;
    }

    r = ani_read_at(d, d->stream_off + ANI_FRAME_HEAD_SKIP, d->frame_buf, plen);
    if (r != (int)plen) {
        log_error("ANI2 unit %u read %d/%u", d->unit_idx, r, plen);
        return VIDEO_PLAYER_ERR_READ;
    }

    d->stream_off += ANI_FRAME_HEAD_SKIP + plen;
    d->unit_idx++;

    *frame = d->frame_buf;
    *len = plen;
    log_debug("ani2 unit %u len=%u", d->unit_idx - 1, plen);
    return 1;
}

int ani_demux_open(struct ani_demux *d, const char *path)
{
    int ret;

    if (d == NULL || path == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    memset(d, 0, sizeof(*d));

    d->fp = fopen(path, "r");
    if (d->fp == NULL) {
        log_error("open %s failed", path);
        return VIDEO_PLAYER_ERR_OPEN;
    }

    /* flen() returns 0 both for an empty file and on failure; either way the
     * file cannot hold our 20-byte header, so both cases are rejected below. */
    d->file_size = flen(d->fp);
    if (d->file_size < ANI_HDR_MIN_LEN) {
        log_error("file %s too small (%u)", path, d->file_size);
        ret = VIDEO_PLAYER_ERR_FILE_SIZE;
        goto err;
    }

    /* The inversion span must be known before the first read goes through
     * ani_fread_inv(), the header included. */
    ani_set_inversion(d);

    ret = ani_parse_header(d);
    if (ret != 0) {
        goto err;
    }

    switch (d->format) {
    case ANI_FORMAT_ANI0:
        ret = ani_open_ani0(d);
        break;
    case ANI_FORMAT_ANI1:
        ret = ani_open_ani1(d);
        break;
    case ANI_FORMAT_ANI2:
        ret = ani_open_ani2(d);
        break;
    default:
        ret = VIDEO_PLAYER_ERR_MAGIC;
        break;
    }
    if (ret != 0) {
        goto err;
    }

    d->opened = 1;
    return 0;

err:
    ani_demux_close(d);
    return ret;
}

void ani_demux_close(struct ani_demux *d)
{
    if (d == NULL) {
        return;
    }
    if (d->fp) {
        fclose(d->fp);
        d->fp = NULL;
    }
    if (d->idx_tab) {
        ani_free(d->idx_tab);
        d->idx_tab = NULL;
    }
    if (d->frame_buf) {
        ani_free(d->frame_buf);
        d->frame_buf = NULL;
    }
    if (d->stream_buf) {
        ani_free(d->stream_buf);
        d->stream_buf = NULL;
    }
    d->opened = 0;
}

void ani_demux_rewind(struct ani_demux *d)
{
    if (d == NULL || !d->opened) {
        return;
    }
    d->unit_idx = d->idx_first;
    d->ani0_next_off = 0;
    if (d->format == ANI_FORMAT_ANI2) {
        d->stream_off = d->data_pos + ANI_FRAME_HEAD_SKIP;
    }
    log_debug("rewind to unit %u", d->idx_first);
}

int ani_demux_next_frame(struct ani_demux *d, u8 **frame, u32 *len)
{
    if (d == NULL || frame == NULL || len == NULL || !d->opened) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    *frame = NULL;
    *len = 0;

    switch (d->format) {
    case ANI_FORMAT_ANI0:
        return ani_next_ani0(d, frame, len);
    case ANI_FORMAT_ANI1:
        return ani_next_ani1(d, frame, len);
    case ANI_FORMAT_ANI2:
        return ani_next_ani2(d, frame, len);
    default:
        return VIDEO_PLAYER_ERR_STATE;
    }
}

void ani_demux_get_info(const struct ani_demux *d, struct ani_demux_info *info)
{
    if (d == NULL || info == NULL) {
        return;
    }
    info->format = d->format;
    info->file_size = d->file_size;
    info->idx_pos = d->idx_pos;
    info->idx_len = d->idx_len;
    info->data_pos = d->data_pos;
    info->data_len = d->data_len;
    info->frame_cnt = d->frame_cnt;
}
