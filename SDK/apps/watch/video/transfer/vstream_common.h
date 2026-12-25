#ifndef VSTREAM_COMMON_H
#define VSTREAM_COMMON_H

#include "generic/list.h"
#include "app_config.h"
#include "spp_transfer.h"

#define VSTREAM_PCM_TYPE_AUDIO      1
#define VSTREAM_JPEG_TYPE_VIDEO     2
#define VSTREAM_H264_TYPE_VIDEO     3
#define VSTREAM_PREVIEW_TYPE        4


#define VSTREAM_DATE_TIME_TYPE      5
#define VSTREAM_MEDIA_INFO_TYPE  	6
#define VSTREAM_PLAY_OVER_TYPE      7
#define VSTREAM_GPS_INFO_TYPE	    8
#define VSTREAM_NO_GPS_DATA_TYPE	9
#define VSTREAM_G729_TYPE_AUDIO    10

#define VSTREAM_TYPE_FILE			0X3e//file
#define VSTREAM_TYPE_CMD			0x3f//max


#define VSTREAM_FAST_PLAY_MAKER (1<<6)
#define VSTREAM_LAST_FREG_MAKER (1<<7)
#define VSTREAM_DATA_CRC_CHECK_EN	1
struct frm_head {
    u8 type;
    u8 res;
#if 0
    u8 sample_seq;
#endif
    u16 payload_size;
    u32 seq;
    u32 frm_sz;
    u32 offset;
#if VSTREAM_DATA_CRC_CHECK_EN
    u16 block_crc;
    u16 crc16;//total
#else
    u32 timestamp;
#endif
} __attribute__((packed));

/* Video-only extended header carrying the sender encode-complete timestamp.
 * Audio/cmd/file frames keep the 20-byte struct frm_head wire format; the first
 * 20 bytes here are byte-identical to struct frm_head. */
struct jpeg_frm_head {
    u8  type;
    u8  res;
    u16 payload_size;
    u32 seq;
    u32 frm_sz;
    u32 offset;
#if VSTREAM_DATA_CRC_CHECK_EN
    u16 block_crc;
    u16 crc16;
#else
    u32 timestamp;
#endif
    u32 enc_ts;          /* sender timer_get_ms() at encode completion */
} __attribute__((packed));

typedef char vstream_jpeg_head_prefix_check[
    (sizeof(struct jpeg_frm_head) - sizeof(struct frm_head) == 4) ? 1 : -1];

#define VSTREAM_JPEG_MAX_PAYLOAD (PACKAGE_SIZE - (int)sizeof(struct jpeg_frm_head))

/*
 * Clock-sync control frames on the CMD channel (NTP-style four-timestamp
 * exchange; see vstream_time_sync_*):
 *   REQ   : [0xA5][t1:u32]                    t1 = requester send time
 *   REPLY : [0xA6][t1:u32][t2:u32][t3:u32]    t2/t3 = responder recv/send time
 * The requester stamps the reply's local arrival as t4 and derives
 *   rtt    = (t2 - t1) + (t4 - t3)
 *   offset = ((t4 - t3) - (t2 - t1)) / 2   (local - peer)
 * so the one-way SPP transit delay cancels instead of biasing the offset.
 */
#define VSTREAM_TS_TAG_REQ      0xA5
#define VSTREAM_TS_TAG_REPLY    0xA6
#define VSTREAM_TS_REQ_LEN      5
#define VSTREAM_TS_REPLY_LEN    13

#if KWT_USE_H264
/*
 * H264 丢帧恢复策略 (编译期 A/B):
 *   KWT_H264_STALL_UNTIL_IDR : 丢帧后只停到下一个周期 IDR (旧行为)
 *   KWT_H264_FORCE_IDR       : 丢帧后立即请求对端编一个 IDR (新行为)
 * 覆盖方式: board cfg / 编译命令行 -DKWT_H264_FLOWCONTROL=...
 */
#define KWT_H264_STALL_UNTIL_IDR   0
#define KWT_H264_FORCE_IDR         1

#ifndef KWT_H264_FLOWCONTROL
#define KWT_H264_FLOWCONTROL       KWT_H264_STALL_UNTIL_IDR
#endif

#if KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR
/*
 * 接收端丢帧后请求对端立即编码一个 IDR (force keyframe), 作为 raw CMD 帧
 * 发送 (与时钟同步 0xA5/0xA6 同类, 不是 struct packet_head):
 *   REQ : [0xA7][last_delivered_seq:u32][gop:u16]   共 7 字节
 * last_delivered_seq/gop 为请求方最后成功交付的帧; have_last == 0 时为 0。
 * 无应答: 对端的回应就是下一个 GOP 编号的 IDR。
 */
#define VSTREAM_IDR_REQ_TAG      0xA7
#define VSTREAM_IDR_REQ_LEN      7
#endif /* KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR */

/*
 * H264 专用视频帧头.
 *
 * 只有 VSTREAM_H264_TYPE_VIDEO 使用本结构; 音频/命令/文件帧仍然使用上面的
 * 20 字节 struct frm_head, 因此非视频流量在 H264 构建里保持改动前的线上格式。
 * 前 20 字节与 struct frm_head 完全一致 (type..crc16), 公共字段可按
 * struct frm_head 访问; gop/video_seq 是追加字段。
 *
 * video_seq: 只统计 H264 视频帧, 每"尝试发送"一帧 +1 (包括在发送队列里
 *            因空间不足被丢弃的帧) —— 接收端据此检测整帧丢失。
 * gop:       每遇到一个 IDR 帧 +1; 同一 GOP 内的帧 (I 及其后的 P) 共享
 *            同一个编号, 首个 IDR 为 1。
 * res bit0:  VSTREAM_H264_I_FRAME_MAKER, 本帧含 IDR NAL (NAL type 5)。
 */
#define VSTREAM_H264_I_FRAME_MAKER  (1u << 0)
#define VSTREAM_H264_MAX_FRAME_SIZE (16 * 1024 + 1024)   /* soft264 AU 上限 16 KiB */
/* TX (vstream_sender) video queue: one maximum-size AU + lbuf head/node
 * overhead, i.e. one frame in flight. The RX queue is intentionally larger
 * (STREAM_PACKET_VIDEO_QUEUE_SIZE below) because it must also hold the frame
 * being reassembled / awaiting decode. */
#define VSTREAM_H264_VIDEO_QUEUE_SIZE (1 * (VSTREAM_H264_MAX_FRAME_SIZE + 32) + 64)   /* 17,504 */

struct h264_frm_head {
    u8  type;
    u8  res;
    u16 payload_size;
    u32 seq;
    u32 frm_sz;
    u32 offset;
    u16 block_crc;
    u16 crc16;
    u16 gop;
    u16 reserved;
    u32 video_seq;
    u32 enc_ts;          /* sender timer_get_ms() at encode completion */
} __attribute__((packed));

/* 编译期保证追加字段只加在 frm_head 之后 (前缀逐字节一致)。 */
typedef char vstream_h264_head_prefix_check[
    (sizeof(struct h264_frm_head) - sizeof(struct frm_head) == 12) ? 1 : -1];

#define H264_MAX_PAYLOAD (PACKAGE_SIZE - (int)sizeof(struct h264_frm_head))
#endif /* KWT_USE_H264 */

void vsteam_frame_head_dump(struct frm_head *head, const char *func, int line);



/*
 *********************************************************************************************************
 *                                             发送
 *********************************************************************************************************
 */
//COMMON
#define FILE_PACKET_SIZE			512
#define UDP_SEND_BUF_SIZE           PACKAGE_SIZE
#define MAX_PAYLOAD                 (UDP_SEND_BUF_SIZE - sizeof(struct frm_head))
//CMD
//音频1帧512
//图片1帧不超过6k
//这里预留3*6+2
#define AUDIO_STREAM_PACKET_NUM		2
#define CMD_STREAM_PACKET_NUM		(2)
#define FILE_STREAM_PACKET_NUM		(2)
#define VIDEO_STREAM_PACKET_NUM 	2
#define VIDEO_STREAM_BUF_ALIGN		(TCFG_JPEG_MAX_SIZE)
#define AUDIO_STREAM_BUF_ALIGN		(600)
#define CMD_STREAM_BUF_ALIGN		(64)
#define FILE_STREAM_BUF_ALIGN		(64)

#define VSTREAM_SPP_TX_CTRL_INTERVAL    10  //ms

struct vstream_info {
    int sample_rate;
    int abr_kbps;
    int fps;
};

/* 发送队列索引; 顺序即 send task 的服务优先级 */
enum vstream_queue {
    VSTREAM_QUEUE_CMD = 0,
    VSTREAM_QUEUE_AUDIO,
    VSTREAM_QUEUE_VIDEO,
    VSTREAM_QUEUE_FILE,
    VSTREAM_QUEUE_MAX,
};

int vstream_sender_open(struct vstream_info *s_info);
int vstream_sender_close(void);
void vstream_sender_reset(void);
int vstream_send_frame(u8 *buffer, size_t len, u8 type);
int vstream_send_frame_ts(u8 *buffer, size_t len, u8 type, u32 enc_ts);

int vstream_sender_queue_init(enum vstream_queue qid);
int vstream_sender_queue_deinit(enum vstream_queue qid);
#if TCFG_VSTREAM_TRANSFER
/*
 *********************************************************************************************************
 *                                            接收
 *********************************************************************************************************
 */

#define VSTREAM_MSG_RECV                    1

#define STREAM_SPP_RX_PKT_SIZE             704     /* SPP 单次回调上限 ~674B, 留余量 */
#define STREAM_RECV_BUF_SIZE               STREAM_SPP_RX_PKT_SIZE
#define STREAM_RECV_BUF_NUM				   8
#if KWT_USE_H264
/* soft264 单个 AU 上限 16 KiB (H264E_ROW_STREAMING 的 au_capacity),
 * 12 KiB 的 JPEG 上限会把大 IDR 整帧拒收, 而 IDR 正是丢帧后恢复所需。 */
#define STREAM_PARSE_BUF_SIZE              VSTREAM_H264_MAX_FRAME_SIZE
#else
#define STREAM_PARSE_BUF_SIZE              TCFG_JPEG_MAX_SIZE         //max(video,audio,cmd)
#endif
#define STREAM_CARRY_BUF_SIZE              (PACKAGE_SIZE + STREAM_RECV_BUF_SIZE + 64)
#if KWT_USE_H264
/*
 * H264 接收队列: 按"帧数 x 单帧上限 + 每槽固定开销"精确计算.
 * lbuf 模型: 缓冲头 36B; 每节点 hentry 24B + priv head 12B (struct lbuf_data_head).
 * 槽数沿用 *_STREAM_PACKET_NUM (AUDIO/CMD/FILE 均为 2), 单帧上限:
 *   AUDIO 480B (G.711 480B/60ms), CMD 64B, FILE 522B.
 * VIDEO 队列至少容纳 1 个 IDR + 1 个 P 帧: lbuf 头 36B + IDR 节点
 * (36 + 17,408B) + P 节点 (36 + P). 24,576B (24KiB) 在最大 IDR 之外仍给
 * P 帧留 ~7KB; 实测 IDR ~10.5KB 时留 ~14KB. 发送端仍是单帧在飞 (17,504B).
 */
#define VSTREAM_RX_LBUF_HEAD_SIZE          36
#define VSTREAM_RX_NODE_OVERHEAD           (24 + 12)
#define VSTREAM_RX_AUDIO_FRAME_MAX         480
#define VSTREAM_RX_FILE_FRAME_MAX          522
#define STREAM_PACKET_VIDEO_QUEUE_SIZE     24576
#define STREAM_PACKET_AUDIO_QUEUE_SIZE     (VSTREAM_RX_LBUF_HEAD_SIZE + AUDIO_STREAM_PACKET_NUM	* (VSTREAM_RX_NODE_OVERHEAD + VSTREAM_RX_AUDIO_FRAME_MAX))
#define STREAM_PACKET_CMD_QUEUE_SIZE       (VSTREAM_RX_LBUF_HEAD_SIZE + CMD_STREAM_PACKET_NUM   * (VSTREAM_RX_NODE_OVERHEAD + CMD_STREAM_BUF_ALIGN))
#define STREAM_PACKET_FILE_QUEUE_SIZE	   (VSTREAM_RX_LBUF_HEAD_SIZE + FILE_STREAM_PACKET_NUM  * (VSTREAM_RX_NODE_OVERHEAD + VSTREAM_RX_FILE_FRAME_MAX))
#else
#define STREAM_PACKET_VIDEO_QUEUE_SIZE     (VIDEO_STREAM_PACKET_NUM * VIDEO_STREAM_BUF_ALIGN + 256)
#define STREAM_PACKET_AUDIO_QUEUE_SIZE     (AUDIO_STREAM_PACKET_NUM	* AUDIO_STREAM_BUF_ALIGN + 256)
#define STREAM_PACKET_CMD_QUEUE_SIZE       (CMD_STREAM_PACKET_NUM   * CMD_STREAM_BUF_ALIGN   + 256)
#define STREAM_PACKET_FILE_QUEUE_SIZE	   (FILE_STREAM_PACKET_NUM  * FILE_STREAM_BUF_ALIGN  + 256)
#endif

/* 接收帧类型; 取值同时作为接收端队列数组下标 */
typedef enum {
    VIDEO_FRAME = 0,
    AUDIO_FRAME,
    CMD_FRAME,
    FILE_FRAME,
    FRAME_TYPE_MAX,
} FRAME_TYPE;

/* 按类型的生产者门控掩码 (bit = FRAME_TYPE).
 * CMD/FILE 的消费者是开机即存在的 LVGL "ui" 任务, 故 open 时即置位且从不下线;
 * VIDEO/AUDIO 只在各自的消费者(解码线程 / jlstream 节点)建好之后才订阅. */
#define VSTREAM_RX_MASK_VIDEO   BIT(VIDEO_FRAME)
#define VSTREAM_RX_MASK_AUDIO   BIT(AUDIO_FRAME)
#define VSTREAM_RX_MASK_CMD     BIT(CMD_FRAME)
#define VSTREAM_RX_MASK_FILE    BIT(FILE_FRAME)
#define VSTREAM_RX_MASK_ALWAYS  (VSTREAM_RX_MASK_CMD | VSTREAM_RX_MASK_FILE)

/* 有界等待上限 (单位: tick, OS_TICKS_PER_SEC = 100) */
#define VSTREAM_RX_ACK_TICKS       20   /* 200 ms token ack */
#define VSTREAM_RX_QUIESCE_TICKS   50   /* 500 ms rx_inflight drain */
#define VSTREAM_RX_JOIN_TICKS      200  /* 2 s task join */
#define VSTREAM_RX_REFS_TICKS      200  /* 2 s api_refs drain */

int vstream_receiver_open(void);
int vstream_receiver_close(void);
void vstream_spp_rx_handler(u8 *buf, u16 len);

/* 订阅/退订: app_core only; 必须在消费者对象创建之后 subscribe,
 * 在消费者对象销毁之前 unsubscribe (unsubscribe 返回即证明不会再入队). */
int vstream_recv_subscribe(u32 frame_mask);
int vstream_recv_unsubscribe(u32 frame_mask);

int vstream_recv_acquire_frame(u32 ip_addr, u8 **frame_buf, int *frame_len, FRAME_TYPE frame_type);
int vstream_recv_acquire_frame_meta(u32 ip_addr, u8 **frame_buf, int *frame_len,
                                    FRAME_TYPE frame_type,
                                    u32 *frame_seq, u32 *frame_enc_ts);
void video_stream_recv_release_frame(u8 *frame_buf);
#endif /* TCFG_VSTREAM_TRANSFER */
enum {
    CHAT_TYPE_MEME,		//表情包
    CHAT_TYPE_TEXT,		//文本
    CHAT_TYPE_MUSIC,	//音乐

    CHAT_TYPE_VOICE,	//语音
    CHAT_TYPE_PIC,		//图片

    CHAT_TYPE_MAX,
};
enum {
    //发送
    FILE_STATUS_SEND = 0,
    //接收
    FILE_STATUS_RECV = 1,
    //中间态
    FILE_STATUS_LOADING = 0xFE,
    FILE_STATUS_ERROR = 0XFF,
};
#pragma pack(1)//不对齐编译
struct chat_data_storage {
    u8 type;
    u8 recv;//收到的数据
    u8 data[0];
};
struct chat_data_mult_packet {
    int offset;		//数据偏移
    int total_len;	//总长度
    u16 data_len;
    u8 data[0];
};
#pragma pack(0)//对齐编译


void kid_wt_chat_save_dump(struct chat_data_storage *save);
int kid_wt_char_get_rec_data_total();
int kid_wt_chat_get_rec_data_by_index(int index, struct chat_data_storage *save);
int vstream_cmd_ask_chat(u8 cmd, u8 cmd_sn, u8 *data, int len);
int vstream_cmd_recv_chat(u8 cmd, u8 cmd_sn, u8 *data, int len);
int vstream_cmd_send_chat(u8 type, u8 *data, int data_len);
int vstream_cmd_send_chat_save(u8 cmd, u8 *data, int data_len, u8 status);
#endif

/* ============================================================================
 * UI / File system constants — 源 701n demo 中定义，目标 SDK 需对接
 * ============================================================================ */

/* File type IDs (chat record) are now defined in data_storage/data_storage.h;
   do NOT redefine F_TYPE_CHAT_REC here to avoid clashing with the SDK type system. */

/* ============================================================================
 * Standard file I/O compatibility — 源 SDK fwrite(fp,buf,len) → 标准 fwrite(buf,1,len,fp)
 * ============================================================================ */
#ifndef fwrite3
#define fwrite3(fp, buf, len)   fwrite(buf, 1, len, fp)
#endif
