

#ifndef _LE_AUDIO_PLAYER_H_
#define _LE_AUDIO_PLAYER_H_

#include "jlstream.h"

enum AI_SERVICE {
    AI_SERVICE_MEDIA,
    AI_SERVICE_CALL_DOWNSTREAM,
    AI_SERVICE_CALL_UPSTREAM,
    AI_SERVICE_VOICE
};

/*
 * 流式音源(网络TTS等)由 ai_rx_player_open() 的 rx_func 回调按帧供数,
 * 见 jlstream_get_frame(hdl->node->oport, len) 用法。
 */
struct ai_rx_player_param {
    u8 type;
    u8 channel_mode;
    u8 format_mode;
    u16 packet_len;
    u16 frame_dms;		//帧长时间，单位 deci-ms (ms/10)
    u32 coding_type;
    u32 sample_rate;
    u32 bit_rate;
};
struct ai_rx_file_handle {
    void *file;
    void *bt_addr;
    u8 start;
    u8 source;
    u8 reference;
    struct stream_node *node;
    u32 play_latency; //us
    enum stream_node_state(*rx_func)(void *buf, struct stream_frame **pframe);
    struct ai_rx_player_param param;
    const struct stream_file_ops *file_ops;
};


enum  opus_dec_frame_len {
    FRAME_LEN_40 = 0,
    FRAME_LEN_80,
    FRAME_LEN_160,
};
int ai_rx_player_open(u8 *bt_addr, u8 source, struct ai_rx_player_param *param, enum stream_node_state(*rx_func)(void *file, struct stream_frame **pframe));

void ai_rx_player_close(u8 source);

bool ai_rx_player_runing(u8 source);

/* Optional per-instance lifecycle observer; existing callers are unchanged. */
void ai_rx_player_set_event_callback(u8 source,
                                     void (*callback)(void *, int), void *priv);
bool ai_rx_player_any_running(void);

#endif
