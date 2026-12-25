#ifndef VSTREAM_CMD_H
#define VSTREAM_CMD_H


typedef enum {
    VSTREAM_CMD_HEARTBEAT_PARCKET	= 0X01,

    VSTREAM_CMD_VIDEO_START			= 0x20,
    VSTREAM_CMD_VIDEO_STOP,
    VSTREAM_CMD_VOICE_START,
    VSTREAM_CMD_VOICE_STOP,
    VSTREAM_CMD_VIDEO_RECONN,

    VSTREAM_CMD_CHAT_START			= 0x40,
    VSTREAM_CMD_CHAT_STOP,

    VSTREAM_CMD_CHAT_MEME,
    VSTREAM_CMD_CHAT_TEXT,
    VSTREAM_CMD_CHAT_MUSIC,
    VSTREAM_CMD_CHAT_VOICE,
    VSTREAM_CMD_CHAT_PHOTO,

    VSTREAM_CMD_USER_CMD			= 0XFF,
} VSTREAM_CMD;

enum {
    VSTREAM_CMD_TYPE_SEND_WITH_ASK = 0XC0,
    VSTREAM_CMD_TYPE_SEND_WITOUT_ASK = 0X80,
    VSTREAM_CMD_TYPE_RECV = 0X00,
};
enum {
    VSTREAM_CMD_DISCONENT,
    VSTREAM_CMD_CONNENT,
};
struct packet_head {
    u32 magic_a;

    u8 type;
    u8 cmd;
    u8 cmd_sn;
    u8 version;

    u16 data_crc;
    u16 data_len;

    u8 data[0];
};

#pragma pack(1)//不对齐编译
struct packet_end {
    u8 magic_b;
};
#pragma pack(0)//对齐编译

#define VSTREAM_MAGIC_A 0XFEDCBA
#define VSTREAM_MAGIC_B 0xEF

typedef enum {
    VSTREAM_CMD_NO_ERR,
    VSTREAM_CMD_PACKET_ERR,
    VSTREAM_CMD_TYPE_ERR,
    VSTREAM_CMD_SEND_ERR,
} VSTREAM_CMD_ERR;

int vstream_cmd_send_recv(u8 cmd, u8 cmd_sn, u8 *data, u8 data_len);
int vstream_cmd_send_with_adk_sn(u8 cmd, u8 *cmd_sn, u8 *data, int data_len);
int vstream_cmd_send_with_adk(u8 cmd, u8 *data, int data_len);
int vstream_cmd_recv(u8 *data, int len);
//对讲设置
int vstream_cmd_send_video_start();
int vstream_cmd_send_video_stop();
int vstream_cmd_video_status_get();
int vstream_cmd_send_video_reconnect();
int vstream_cmd_answer_video_ctrl(u8 ctrl);
//语音设置
int vstream_cmd_send_voice_start();
int vstream_cmd_send_voice_stop();
int vstream_cmd_voice_status_get();

int vstream_cmd_video_status_set(u8 status);
int vstream_cmd_voice_status_set(u8 status);

int vstream_cmd_video_break_set(u8 status);
int vstream_cmd_video_break_get();

/* Video end-to-end latency tracing: NTP-style clock sync per session. */
void vstream_time_sync_start(void);
int  vstream_time_sync_request(void);
void vstream_time_sync_poll(void);
int  vstream_time_sync_on_frame(const u8 *buf, int len);
void vstream_time_sync_reset(void);

#if TCFG_VSTREAM_TRANSFER && KWT_USE_H264 && (KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR)
/* 接收端丢帧后请求对端立即编码 IDR (raw CMD 帧 0xA7, 非 packet_head)。
 * send 非阻塞、无 malloc; CMD 单槽被占时返回 -1, 调用者按退避重试。 */
int vstream_idr_request_send(u32 last_delivered_seq, u16 gop);
/* 对端 CMD 帧拦截: 是本类帧则消费并触发 video_ops.xsmt.request_idr()。 */
int vstream_idr_request_on_frame(const u8 *buf, int len);
#endif

/* H264 专用: 采集端从 VPSS offline 通道取到一帧的时刻, 即端到端时延的 0 点。
 * 该时间戳作为本帧帧头的 enc_ts 发到接收端, 后续 encode_complete/send_begin/
 * receive_complete, decode_begin/done, disp_complete 事件都以它为基准。 */
void vstream_video_stat_encode_begin(u32 now_ms);
void vstream_video_stat_encode(u32 seq, u32 enc_ts_ms);
void vstream_video_stat_send_begin(u32 seq, u32 enc_ts_ms, u32 now_ms);
void vstream_video_stat_receive(u32 seq, u32 enc_ts_peer_ms);
void vstream_video_stat_decode_begin(u32 seq, u32 enc_ts_peer_ms, u32 now_ms);
void vstream_video_stat_decode_done(u32 seq, u32 enc_ts_peer_ms, u32 now_ms);
/* 解码端在 fb_draw_putmap 时登记该 fb buffer 地址及帧 seq/enc_ts; LVGL 视频
 * 显示在渲染结束回调里用同一个 baddr 触发 disp_complete(只匹配登记过的 buffer,
 * 本地相机/VO 帧不会误报). */
void vstream_video_stat_dec_putmap(void *baddr, u32 seq, u32 enc_ts_peer_ms);
void vstream_video_stat_disp_complete(void *baddr, u32 now_ms);
#endif /* VSTREAM_CMD_H */
