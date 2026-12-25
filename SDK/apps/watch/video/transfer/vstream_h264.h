/**
 * @brief  vstream 层的 H264 丢帧恢复逻辑 (纯逻辑, 无 SDK 依赖).
 *
 *         发送侧: 扫描 Annex-B NAL, 判断一帧是否含 IDR, 并维护
 *         video_seq (每个 H264 帧 +1) 与 gop (每个 IDR +1)。
 *         接收侧: 跟踪视频帧序号/分片偏移/GOP; 一旦检测到丢帧 (整帧丢失、
 *         分片缺失、CRC 错误、队列满丢弃), 进入 stalled 状态, 丢弃后续 P 帧,
 *         直到收到一个完整 I 帧才恢复。
 *
 *         本文件被 PC harness (kwt_h264_test) 和固件共同编译, 因此不得引用
 *         任何 SDK 头文件/函数。
 */
#ifndef __VSTREAM_H264_H__
#define __VSTREAM_H264_H__

#include "vstream_common.h"

#if KWT_USE_H264

/* 帧分类 */
enum {
    VSTREAM_H264_FRAME_UNKNOWN = 0,
    VSTREAM_H264_FRAME_P,
    VSTREAM_H264_FRAME_I,
};

/*
 * 扫描 Annex-B 码流, 返回 VSTREAM_H264_FRAME_I / _P / _UNKNOWN。
 * IDR (NAL type 5) 优先: 只要任一 NAL 是 IDR 就返回 I。
 * 3/4 字节起始码、前导 0、多 slice、SEI/SPS/PPS 混排均可处理。
 */
int vstream_h264_classify(const u8 *buf, u32 len);

/* ==========================================================================
 * 发送侧
 * ========================================================================== */

typedef struct {
    u32 video_seq;   /* 下一个视频帧序号 */
    u16 gop;         /* 当前 GOP 编号 (首个 IDR 之前为 0) */
} vstream_h264_tx_t;

void vstream_h264_tx_reset(vstream_h264_tx_t *tx);

/*
 * 分类一帧并分配序号。
 * 无论调用者随后是否成功入队, video_seq 都会前进 —— 发送队列丢帧时,
 * 接收端必须能看到序号空洞。
 *   video_seq: 本帧视频序号
 *   gop:       本帧 GOP 编号
 *   is_i:      1 = 含 IDR
 */
void vstream_h264_tx_prepare(vstream_h264_tx_t *tx, const u8 *buf, u32 len,
                             u32 *video_seq, u16 *gop, u8 *is_i);

/* ==========================================================================
 * 接收侧
 * ========================================================================== */

typedef struct {
    /* 已交付给解码器的最后一帧 (只有入队成功才更新) */
    u32 last_delivered_seq;
    u8  have_last;
    u8  stalled;          /* 1 = 等待下一个完整 I 帧 */

    /* 当前正在组包的帧 */
    u8  in_frame;
    u8  frame_accept;     /* 1 = 拷贝本帧分片; 0 = 整帧丢弃 */
    u8  frame_is_i;
    u8  frame_broken;     /* 分片乱序/重叠 */
    u32 frame_seq;
    u32 frame_next_off;   /* 期望的下一个分片 offset */
    u32 frame_size;
    u16 frame_gop;

    u16 last_gop;

#if KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR
    /* --- 丢帧后强制 IDR 请求 (接收端驱动) --- */
    u32 idr_req_last_ms;  /* 上次成功请求的时刻 (本 episode 的退避基准) */
    u32 idr_req_try_ms;   /* 上次尝试(成功或失败)的时刻, 全局最小间隔基准 */
    u16 idr_req_gop;      /* 发出请求时最后见到的 GOP 编号 */
    u16 last_seen_gop;    /* 帧头见到的最新 GOP (含 stalled 期间被丢弃的 P 帧) */
    u8  idr_req_tried;    /* 是否尝试过 (区分 try_ms == 0) */
    u8  idr_req_count;    /* 本次 stall episode 内成功发出的请求数 */
#endif

    /* 诊断计数 (只增) */
    u32 lost_events;      /* 进入 stalled 的次数 */
    u32 dropped_frames;   /* stalled 期间整帧丢弃的帧数 */
    u32 delivered_frames; /* 交给解码器的帧数 */
    u32 resumed_events;   /* 由 I 帧恢复的次数 */
    u32 broken_frames;    /* 分片乱序/CRC/收尾失败而丢弃的帧数 */
#if KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR
    u32 idr_req_sent;     /* 成功入队的 IDR 请求数 */
    u32 idr_req_fail;     /* 入队失败的 IDR 请求数 (CMD 槽被占/发送端未开) */
#endif
} vstream_h264_rx_t;

void vstream_h264_rx_reset(vstream_h264_rx_t *rx);

/*
 * 处理一个视频分片 (在拷贝 payload 到组包缓冲之前调用)。
 * 返回 1: 该分片属于可交付的帧, 调用者应拷贝 payload;
 * 返回 0: 该分片属于被丢弃的帧 (stalled 且非 I, 或分片乱序)。
 *
 * frm_sz 必须来自本帧第一个分片; 后续分片必须与之一致。
 */
int vstream_h264_rx_fragment(vstream_h264_rx_t *rx,
                             u32 video_seq, u16 gop, u8 is_i,
                             u32 offset, u32 payload_size, u32 frm_sz);

/* 组包完成 (frame_next_off == frame_size) 后调用。
 * 返回 1 = 帧完整且可交付; 返回 0 = 帧损坏/不完整, 已按丢帧处理。 */
int vstream_h264_rx_frame_complete(vstream_h264_rx_t *rx);

/* 帧成功入队给消费者: 更新 last_delivered_seq, I 帧解除 stalled。 */
void vstream_h264_rx_frame_commit(vstream_h264_rx_t *rx);

/* 帧未交付 (队列满/CRC 错/解析错误): 保持 stalled, 等待下一个 I。 */
void vstream_h264_rx_frame_abort(vstream_h264_rx_t *rx);

/* 外部检测到的丢帧 (整帧丢失/CRC/越界): 进入 stalled。 */
void vstream_h264_rx_note_loss(vstream_h264_rx_t *rx);

/* ==========================================================================
 * 丢帧后强制 IDR 请求 (纯逻辑, 时钟由调用者传入, 便于 PC harness 测试)
 * ========================================================================== */
#if KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR

#define VSTREAM_H264_IDR_REQ_MAX      4
#define VSTREAM_H264_IDR_REQ_MIN_GAP  300u  /* 全局最小间隔 ms (跨 episode 不清零) */
#define VSTREAM_H264_IDR_REQ_CONFIRM  100u  /* 观察到新 GOP 后确认 IDR 丢失的等待 ms */

/*
 * stalled 期间由接收任务轮询: 返回 1 表示"现在应发一个 IDR 请求"。
 * 首次请求立即返回 1 (含 have_last == 0); 之后按 300/800/1500 ms 退避,
 * 每个 stall episode 最多 VSTREAM_H264_IDR_REQ_MAX 次。
 * 若对端 GOP 已前进 (它确实编了 IDR 但我们没收到), 可提前重试。
 */
int  vstream_h264_rx_idr_request_due(const vstream_h264_rx_t *rx, u32 now_ms);

/* 请求成功入队 / 入队失败 (CMD 单槽被占)。失败不消耗退避档位。 */
void vstream_h264_rx_idr_request_sent(vstream_h264_rx_t *rx, u32 now_ms);
void vstream_h264_rx_idr_request_failed(vstream_h264_rx_t *rx, u32 now_ms);

/* 线上请求帧编解码 (raw CMD payload, 非 packet_head)。
 * 返回写入/匹配的字节数; build 在 cap 不足时返回 0, parse 在 tag/长度不匹配时返回 0。 */
int vstream_h264_idr_req_build(u8 *buf, u32 cap, u32 last_delivered_seq, u16 gop);
int vstream_h264_idr_req_parse(const u8 *buf, u32 len,
                               u32 *last_delivered_seq, u16 *gop);

#endif /* KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR */

#endif /* KWT_USE_H264 */

#endif /* __VSTREAM_H264_H__ */
