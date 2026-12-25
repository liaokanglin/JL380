#include "vstream_h264.h"

#if KWT_USE_H264

#include <string.h>

/* ==========================================================================
 * Annex-B NAL 扫描
 * ========================================================================== */

int vstream_h264_classify(const u8 *buf, u32 len)
{
    u32 i = 0;
    int saw_p = 0;

    if (!buf || len < 4) {
        return VSTREAM_H264_FRAME_UNKNOWN;
    }

    while (i + 2 < len) {
        if (buf[i] == 0 && buf[i + 1] == 0) {
            u32 j = i + 2;

            /* 吞掉连续 0: 兼容 00 00 01 与 00 00 00 01 / 更多前导 0 */
            while (j < len && buf[j] == 0) {
                j++;
            }
            if (j < len && buf[j] == 1) {
                u32 h = j + 1;          /* NAL header 在 0x01 之后 */

                if (h >= len) {
                    break;              /* 起始码在缓冲区尾部, 没有 header */
                }
                if ((buf[h] & 0x80) == 0) {
                    u8 nal_type = buf[h] & 0x1f;

                    if (nal_type == 5) {
                        return VSTREAM_H264_FRAME_I;   /* IDR slice */
                    }
                    if (nal_type == 1) {
                        saw_p = 1;                     /* non-IDR slice */
                    }
                    /* 6 SEI / 7 SPS / 8 PPS / 9 AUD / 12 filler: 忽略 */
                }
                i = h + 1;
                continue;
            }
        }
        i++;
    }

    /* 没有 NAL 的畸形帧按 P 处理: 绝不能当作恢复点。 */
    return saw_p ? VSTREAM_H264_FRAME_P : VSTREAM_H264_FRAME_UNKNOWN;
}

/* ==========================================================================
 * 发送侧
 * ========================================================================== */

void vstream_h264_tx_reset(vstream_h264_tx_t *tx)
{
    if (!tx) {
        return;
    }
    memset(tx, 0, sizeof(*tx));
    tx->gop = 0;
}

void vstream_h264_tx_prepare(vstream_h264_tx_t *tx, const u8 *buf, u32 len,
                             u32 *video_seq, u16 *gop, u8 *is_i)
{
    int kind;
    u8 i_frame;

    if (!tx) {
        return;
    }

    kind = vstream_h264_classify(buf, len);
    i_frame = (kind == VSTREAM_H264_FRAME_I) ? 1 : 0;

    if (i_frame) {
        tx->gop++;
    }

    if (video_seq) {
        *video_seq = tx->video_seq;
    }
    if (gop) {
        *gop = tx->gop;
    }
    if (is_i) {
        *is_i = i_frame;
    }

    /* 即使调用者随后因发送队列满而丢帧, 序号也必须前进。 */
    tx->video_seq++;
}

/* ==========================================================================
 * 接收侧
 * ========================================================================== */

void vstream_h264_rx_reset(vstream_h264_rx_t *rx)
{
    if (!rx) {
        return;
    }
    memset(rx, 0, sizeof(*rx));
}

void vstream_h264_rx_note_loss(vstream_h264_rx_t *rx)
{
    if (!rx) {
        return;
    }
    if (!rx->stalled) {
        rx->stalled = 1;
        rx->lost_events++;
#if KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR
        /* 新的 stall episode: 重新给强制 IDR 请求计数。
         * 全局最小间隔 (idr_req_try_ms) 故意不清, 防止 丢帧/恢复 高频振荡时
         * 每个周期都制造一个大 IDR。 */
        rx->idr_req_count = 0;
#endif
    }
}

static void vstream_h264_rx_start_frame(vstream_h264_rx_t *rx,
                                        u32 video_seq, u16 gop, u8 is_i,
                                        u32 frm_sz)
{
    int gap = 0;

    if (!rx->have_last) {
        /* 会话第一帧必须是 I, 否则解码器没有参考帧。 */
        if (!is_i) {
            gap = 1;
        }
    } else if (video_seq != rx->last_delivered_seq + 1) {
        gap = 1;
    }

    if (gap) {
        vstream_h264_rx_note_loss(rx);
    }

    rx->in_frame       = 1;
    rx->frame_seq      = video_seq;
    rx->frame_size     = frm_sz;
    rx->frame_next_off = 0;
    rx->frame_is_i     = is_i;
    rx->frame_gop      = gop;
    rx->frame_broken   = 0;
#if KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR
    /* 对端每编一个 IDR gop 就 +1 (在发送队列分配之前), 因此这里看到的
     * 是最新 GOP, 包括 stalled 期间被我们整帧丢弃的 P 帧。 */
    rx->last_seen_gop  = gop;
#endif

    /* stalled 期间只接受 I 帧; I 帧本身仍可能因分片丢失而失败。 */
    rx->frame_accept = (!rx->stalled || is_i) ? 1 : 0;
    if (!rx->frame_accept) {
        rx->dropped_frames++;
    }
}

int vstream_h264_rx_fragment(vstream_h264_rx_t *rx,
                             u32 video_seq, u16 gop, u8 is_i,
                             u32 offset, u32 payload_size, u32 frm_sz)
{
    if (!rx) {
        return 0;
    }
    if (payload_size == 0 || frm_sz == 0 || offset > frm_sz ||
        payload_size > frm_sz - offset) {
        vstream_h264_rx_note_loss(rx);
        return 0;
    }

    if (!rx->in_frame) {
        if (offset != 0) {
            /* 帧首分片丢失: 后续分片属于一个无法组包的帧。 */
            vstream_h264_rx_note_loss(rx);
            return 0;
        }
        vstream_h264_rx_start_frame(rx, video_seq, gop, is_i, frm_sz);
    } else if (video_seq != rx->frame_seq) {
        if (offset != 0) {
            /* 上一个帧还没收完就来了别的帧的中间分片: 忽略。 */
            return 0;
        }
        /* 新帧开始时上一帧仍未组完 -> 上一帧丢失。 */
        if (rx->frame_accept && !rx->frame_broken) {
            vstream_h264_rx_note_loss(rx);
        }
        vstream_h264_rx_start_frame(rx, video_seq, gop, is_i, frm_sz);
    } else if (offset == 0) {
        /* 同一帧的第一个分片重复出现: 无法信任本帧。 */
        rx->frame_broken = 1;
        rx->frame_accept = 0;
        rx->broken_frames++;
        vstream_h264_rx_note_loss(rx);
        return 0;
    }

    if (!rx->frame_accept) {
        return 0;
    }

    if (offset != rx->frame_next_off) {
        /* 分片空洞/重叠。 */
        rx->frame_broken = 1;
        rx->frame_accept = 0;
        rx->broken_frames++;
        vstream_h264_rx_note_loss(rx);
        return 0;
    }

    rx->frame_next_off += payload_size;
    return 1;
}

int vstream_h264_rx_frame_complete(vstream_h264_rx_t *rx)
{
    if (!rx || !rx->in_frame) {
        return 0;
    }

    if (rx->frame_accept && !rx->frame_broken &&
        rx->frame_next_off == rx->frame_size) {
        return 1;   /* 等待 commit/abort */
    }

    if (rx->frame_accept) {
        vstream_h264_rx_note_loss(rx);
        rx->broken_frames++;
    }
    rx->in_frame = 0;
    return 0;
}

void vstream_h264_rx_frame_commit(vstream_h264_rx_t *rx)
{
    if (!rx || !rx->in_frame) {
        return;
    }

    rx->last_delivered_seq = rx->frame_seq;
    rx->have_last          = 1;
    rx->last_gop           = rx->frame_gop;
    rx->delivered_frames++;

    if (rx->frame_is_i && rx->stalled) {
        rx->stalled = 0;
        rx->resumed_events++;
#if KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR
        rx->idr_req_count = 0;   /* episode 结束; 全局间隔仍保留 */
#endif
    }

    rx->in_frame = 0;
}

void vstream_h264_rx_frame_abort(vstream_h264_rx_t *rx)
{
    if (!rx || !rx->in_frame) {
        return;
    }

    if (rx->frame_accept) {
        vstream_h264_rx_note_loss(rx);
    }
    rx->in_frame = 0;
}

/* ==========================================================================
 * 丢帧后强制 IDR 请求
 * ========================================================================== */
#if KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR

/* idr_req_count == 1/2/3 时距上次请求的最小退避; [0] 未使用。 */
static const u16 vstream_h264_idr_backoff_ms[VSTREAM_H264_IDR_REQ_MAX] = {
    0, 300, 800, 1500
};

int vstream_h264_rx_idr_request_due(const vstream_h264_rx_t *rx, u32 now_ms)
{
    u32 elapsed;

    if (!rx || !rx->stalled) {
        return 0;
    }
    if (rx->idr_req_count >= VSTREAM_H264_IDR_REQ_MAX) {
        return 0;   /* 本 episode 已用尽, 回到周期 GOP */
    }
    /* 全局节流: 成功或失败都算一次尝试, 避免 CMD 单槽被刷爆。 */
    if (rx->idr_req_tried &&
        (u32)(now_ms - rx->idr_req_try_ms) < VSTREAM_H264_IDR_REQ_MIN_GAP) {
        return 0;
    }
    if (rx->idr_req_count == 0) {
        return 1;   /* 停滞刚发生: 立即请求 (含 have_last == 0) */
    }

    elapsed = now_ms - rx->idr_req_last_ms;

    /* 对端 GOP 已前进 = 它确实编了 IDR, 但我们没完整收到 (空中丢失或
     * 发送端单槽队列丢帧)。此时不必等满指数退避。 */
    if (rx->last_seen_gop != rx->idr_req_gop &&
        elapsed >= VSTREAM_H264_IDR_REQ_CONFIRM) {
        return 1;
    }

    return elapsed >= vstream_h264_idr_backoff_ms[rx->idr_req_count] ? 1 : 0;
}

void vstream_h264_rx_idr_request_sent(vstream_h264_rx_t *rx, u32 now_ms)
{
    if (!rx) {
        return;
    }
    rx->idr_req_tried    = 1;
    rx->idr_req_try_ms   = now_ms;      /* idr_req_tried 区分"从未尝试" */
    rx->idr_req_last_ms  = now_ms;
    rx->idr_req_gop      = rx->last_seen_gop;
    if (rx->idr_req_count < 0xFF) {
        rx->idr_req_count++;
    }
    rx->idr_req_sent++;
}

void vstream_h264_rx_idr_request_failed(vstream_h264_rx_t *rx, u32 now_ms)
{
    if (!rx) {
        return;
    }
    /* 不消耗退避档位, 但全局间隔从这次失败开始计, 防止忙等重试。 */
    rx->idr_req_tried  = 1;
    rx->idr_req_try_ms = now_ms;
    rx->idr_req_fail++;
}

int vstream_h264_idr_req_build(u8 *buf, u32 cap, u32 last_delivered_seq, u16 gop)
{
    if (!buf || cap < VSTREAM_IDR_REQ_LEN) {
        return 0;
    }
    buf[0] = VSTREAM_IDR_REQ_TAG;
    memcpy(buf + 1, &last_delivered_seq, sizeof(last_delivered_seq));
    memcpy(buf + 5, &gop, sizeof(gop));
    return VSTREAM_IDR_REQ_LEN;
}

int vstream_h264_idr_req_parse(const u8 *buf, u32 len,
                               u32 *last_delivered_seq, u16 *gop)
{
    u32 seq;
    u16 g;

    if (!buf || len != VSTREAM_IDR_REQ_LEN || buf[0] != VSTREAM_IDR_REQ_TAG) {
        return 0;
    }
    memcpy(&seq, buf + 1, sizeof(seq));
    memcpy(&g, buf + 5, sizeof(g));
    if (last_delivered_seq) {
        *last_delivered_seq = seq;
    }
    if (gop) {
        *gop = g;
    }
    return VSTREAM_IDR_REQ_LEN;
}

#endif /* KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR */

#endif /* KWT_USE_H264 */
