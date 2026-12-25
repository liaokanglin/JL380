

#ifndef _INTERCOM_RX_PLAYER_H_
#define _INTERCOM_RX_PLAYER_H_

#include "jlstream.h"

enum INTERCOM_SERVICE {
    INTERCOM_SERVICE_VOICE
};

struct intercom_rx_player_param {
    u8 type;
    u8 channel_mode;
    u8 format_mode;
    u16 packet_len;
    u16 frame_dms;		//帧长时间，单位 deci-ms (ms/10)
    u32 coding_type;
    u32 sample_rate;
    u32 bit_rate;
};
struct intercom_rx_file_handle {
    void *file;
    void *bt_addr;
    u8 start;
    u8 source;
    u8 reference;
    struct stream_node *node;
    u32 play_latency; //us
    enum stream_node_state(*rx_func)(void *buf, struct stream_frame **pframe);
    struct intercom_rx_player_param param;
    const struct stream_file_ops *file_ops;
};


enum  opus_dec_frame_len {
    FRAME_LEN_40 = 0,
    FRAME_LEN_80,
    FRAME_LEN_160,
};
int intercom_rx_player_open(u8 *bt_addr, u8 source, struct intercom_rx_player_param *param, enum stream_node_state(*rx_func)(void *file, struct stream_frame **pframe));


void intercom_rx_player_close(u8 source);

bool intercom_rx_player_runing(u8 source);

/* 设置对讲下行(RX)音量并立即生效: vol_0_10 = 0..10 档, 映射到流程音量节点的
 * 0..cfg_level_max。app 音量只更新名为 "Music" 的 volume 节点
 * (audio_volume_mixer.c 的 dvol_type), 对讲流程(0x26)里的音量节点若不同名,
 * 音量键就改不到它(UI 变了声音不变)。这里按 UUID 找本流的 volume 节点,
 * 用 SET_VOL 命令下发(不受 online_update_disable 限制)。
 * volume 节点是 Q14 定点增益, 不能加正 dB(会溢出), 额外增益走 Gain 节点
 * (INTERCOM_RX_VOICE_GAIN_DB, 默认 +12dB), 见 STREAM_EVENT_START。
 * 必须在 app_core 上下文调用(见 audio_app_open / kwt_rx_volume_set_req)。
 * 返回 0 成功; -ENOENT 无该 source 的播放器; 其它负值为节点错误。 */
int intercom_rx_player_volume_set_level(u8 source, u8 vol_0_10);

#endif
