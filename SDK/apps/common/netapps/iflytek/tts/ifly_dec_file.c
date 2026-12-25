#include "circular_buf.h"
#include "app_config.h"
/* #include "audio_dec.h" */
/* #include "media/pcm_decoder.h" */
#include "tts_main.h"
#include "jlstream.h"
#include "ai_rx_player.h"
#include "audio_config.h"

#if TCFG_IFLYTEK_ENABLE

#define LOG_TAG_CONST       NET_IFLY
#define LOG_TAG             "[IFLY_DEC]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

// mp3/pcm码流由解码节点按帧从tts cbuf取数(见iflytek_tts_rx_frame)
static bool tts_stream_active;
static bool tts_first_frame;     // 起播第一帧还没交给解码器

extern int iflytek_tts_cbuf_data_len(void);
extern int iflytek_tts_cbuf_read_data(u8 *data, int size);
extern int iflytek_tts_cbuf_peek_data(u8 *data, int size);

// 在起播数据里找mp3帧头，返回采样率(0表示没找到)。ch: 1-单声道 2-双声道
// 科大讯飞 lame 下发的是带帧头的mp3流(16k单声道时是 MPEG-2 LSF Layer III)
static u32 iflytek_tts_mp3_probe(const u8 *data, int len, u8 *ch)
{
    static const u16 rate_tbl[3] = {44100, 48000, 32000};
    int i;

    for (i = 0; i + 4 <= len; i++) {
        u32 h = ((u32)data[i] << 24) | ((u32)data[i + 1] << 16) |
                ((u32)data[i + 2] << 8) | data[i + 3];
        u32 ver = (h >> 19) & 0x3;      // 0:MPEG2.5 2:MPEG2 3:MPEG1
        u32 layer = (h >> 17) & 0x3;    // 1:LayerIII
        u32 br_idx = (h >> 12) & 0xf;
        u32 sr_idx = (h >> 10) & 0x3;
        u32 rate;

        if ((h & 0xffe00000) != 0xffe00000 || ver == 1 || layer == 0 ||
            br_idx == 0 || br_idx == 0xf || sr_idx == 0x3) {
            continue;
        }
        rate = rate_tbl[sr_idx];
        if (ver == 2) {
            rate /= 2;
        } else if (ver == 0) {
            rate /= 4;
        }
        if (ch) {
            *ch = (((h >> 6) & 0x3) == 0x3) ? 1 : 2;
        }
        return rate;
    }
    return 0;
}

static bool iflytek_tts_wait_data(u32 need)
{
    int to = 300;   // 最长等待300ms
    while (iflytek_tts_cbuf_data_len() < (int)need) {
        if (to < 10) {
            return false;
        }
        os_time_dly(1);
        to -= 10;
    }
    return true;
}

/*
 * 解码节点按帧从音源取数据的回调(AUDIO_CODING_STREAM_MP3 / PCM)。
 * 流框架在解码节点缺数据时调用本函数: 从tts cbuf取一帧填进stream_frame。
 * cbuf暂时没有数据时返回NODE_STA_SOURCE_NO_DATA, 由源节点tick唤醒后重试。
 */
#define TTS_RX_FRAME_LEN        1024    // 正常每帧最多1K
#define TTS_FIRST_FRAME_LEN     4096    // 起播第一帧尽量给4K, 让解码器一次拿到足够数据
#define TTS_MIN_START_LEN       512     // 攒不够4K时, 至少要有的起播数据量

static enum stream_node_state iflytek_tts_rx_frame(void *file, struct stream_frame **pframe)
{
    struct ai_rx_file_handle *hdl = (struct ai_rx_file_handle *)file;
    struct stream_frame *frame;
    int frame_len;
    int avail;
    int rlen;

    *pframe = NULL;
    // 播放已停止, 不再供数(线程可能还在取帧, 尽快退出)
    if (!tts_stream_active) {
        return NODE_STA_RUN | NODE_STA_SOURCE_NO_DATA;
    }
    avail = iflytek_tts_cbuf_data_len();
    if (avail <= 0) {
        // 数据还没到(边收边播), 等下一轮tick再取
        return NODE_STA_RUN | NODE_STA_SOURCE_NO_DATA;
    }
    frame_len = tts_first_frame ? TTS_FIRST_FRAME_LEN : TTS_RX_FRAME_LEN;
    if (avail > frame_len) {
        avail = frame_len;
    }
    frame = jlstream_get_frame(hdl->node->oport, avail);
    if (!frame) {
        return NODE_STA_RUN;
    }
    rlen = iflytek_tts_cbuf_read_data(frame->data, avail);
    if (rlen <= 0) {
        jlstream_free_frame(frame);
        return NODE_STA_RUN | NODE_STA_SOURCE_NO_DATA;
    }
    frame->len = rlen;
    tts_first_frame = false;
    *pframe = frame;
    return NODE_STA_RUN;
}

static void iflytek_tts_audio_begin(void)
{
    struct ai_rx_player_param param = {0};
#if IFLY_TTS_USE_PCM
    param.coding_type = AUDIO_CODING_PCM;
#else
    param.coding_type = AUDIO_CODING_STREAM_MP3;
#endif
    param.sample_rate = 16000;
    param.channel_mode = AUDIO_CH_MIX;
    param.type = AI_SERVICE_VOICE;

    tts_stream_active = true;
    tts_first_frame = true;

#if !IFLY_TTS_USE_PCM
    // 起播前尽量攒够第一帧4K再打开解码器; 300ms内没凑够, 只要有512字节也先起播, 避免没声音
    if (!iflytek_tts_wait_data(TTS_FIRST_FRAME_LEN) &&
        (iflytek_tts_cbuf_data_len() < TTS_MIN_START_LEN)) {
        log_error("tts no data at open: %d\n", iflytek_tts_cbuf_data_len());
        tts_stream_active = false;
        return;
    }
    log_info("tts start buffered: %d\n", iflytek_tts_cbuf_data_len());
    u8 head[64] = {0};
    u8 ch = 0;
    int hlen = iflytek_tts_cbuf_peek_data(head, sizeof(head));
    u32 rate = iflytek_tts_mp3_probe(head, hlen, &ch);
    if (rate) {
        param.sample_rate = rate;
        log_info("mp3 head: %02x %02x %02x %02x, rate %d, ch %d\n",
                 head[0], head[1], head[2], head[3], rate, ch);
    } else {
        // 帧头不合法(比如前面带ID3标签/数据错位)，库里也能自己找同步字，这里只提示
        log_error("mp3 sync not found: %02x %02x %02x %02x\n",
                  head[0], head[1], head[2], head[3]);
    }
#endif

    log_info("tts audio begin, coding: %s, rate: %d, buffered: %d\n",
             IFLY_TTS_USE_PCM ? "pcm" : "mp3", param.sample_rate,
             iflytek_tts_cbuf_data_len());

    extern void audio_app_volume_set(u8 state, s16 volume, u8 fade);
    s16 max_vol = app_audio_volume_max_query(AppVol_MUSIC);
    if (max_vol <= 0) {
        max_vol = 100;
    }
    audio_app_volume_set(APP_AUDIO_STATE_MUSIC, max_vol, 1);

    int ret = ai_rx_player_open(NULL, 0, &param, iflytek_tts_rx_frame);
    if (ret) {
        // 播放器没起来，别把供数标志留在 true，否则后面按"在播"处理
        log_error("ai_rx_player_open fail: %d\n", ret);
        tts_stream_active = false;
    }
}

static void iflytek_tts_audio_start(void *arg)
{
    iflytek_tts_audio_begin();
}

void iflytek_tts_audio_play()
{
    iflytek_tts_audio_start(NULL);
}

void iflytek_tts_audio_stop(void *arg)
{
    tts_stream_active = false;
    ai_rx_player_close(0);
}

bool ifly_net_tts_dec_check_run(void)
{
    extern bool ai_rx_player_runing(u8 source);
    if (ai_rx_player_runing(0)) {
        return true;
    }
    return false;
}

#endif
