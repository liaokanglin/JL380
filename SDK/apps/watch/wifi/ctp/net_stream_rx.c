/**
 * @file net_stream_rx.c
 * @brief 接收记录仪的实时流数据（UDP），完成音视频组帧
 */
#include "app_config.h"

#if defined(TCFG_NET_CAMERA_REC_ENABLE) && TCFG_NET_CAMERA_REC_ENABLE

#include "system/includes.h"
#include "os/os_api.h"
#include "sock_api/sock_api.h"
#include "server/rt_stream_pkg.h"
#include <stdlib.h>
#include <string.h>
#include "net_ctp_api.h"
#include "net_stream_rx.h"
#include "net_stream_disp.h"

#define LOG_TAG_CONST       NET_STREAM_RX
#define LOG_TAG             "[STREAM_RX]"
#define LOG_ERROR_ENABLE
#define LOG_WARN_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_DUMP_ENABLE
#include "debug.h"

#define NET_STREAM_RX_PORT          2224
#define NET_STREAM_RX_UDP_MAX       (4 * 1460)

#define NET_STREAM_RX_VIDEO_MAX     (256 * 1024)
#define NET_STREAM_RX_AUDIO_MAX     (32 * 1024)

#if TCFG_PSRAM_DEV_ENABLE
#define NET_STREAM_MALLOC(s)        malloc_psram(s)
#define NET_STREAM_FREE(p)          free_psram(p)
#else
#define NET_STREAM_MALLOC(s)        malloc(s)
#define NET_STREAM_FREE(p)          free(p)
#endif

/* 按记录仪 VIDEO_PARAM 默认值打开实时流 */
#define NET_STREAM_RX_WIDTH         640
#define NET_STREAM_RX_HEIGHT        480
#define NET_STREAM_RX_FPS           25
#define NET_STREAM_RX_FORMAT        0

struct stream_frame_rx {
    u8 *buf;
    u32 cap;
    u32 len;
    u32 seq;
    u32 frm_sz;
    u8 active;
};

static void *s_stream_sock;
static volatile u8 s_stream_run;
static int s_stream_pid;
static struct stream_frame_rx s_video_rx;
static struct stream_frame_rx s_audio_rx;
static u32 s_video_cnt;
static u32 s_audio_cnt;

void net_stream_rx_audio_frame(const u8 *data, u32 len, u32 seq);
void net_stream_rx_video_frame(const u8 *data, u32 len, u32 seq);

/* 业务层可重定义这两个弱函数，接入解码/显示 */
__attribute__((weak)) void net_stream_rx_audio_frame(const u8 *data, u32 len, u32 seq)
{
    (void)data;
    (void)len;
    (void)seq;
}

__attribute__((weak)) void net_stream_rx_video_frame(const u8 *data, u32 len, u32 seq)
{
    (void)data;
    (void)len;
    (void)seq;
}

static void net_stream_rx_frame_done(u8 type, const u8 *data, u32 len, u32 seq)
{
    if (type == PCM_TYPE_AUDIO) {
        if (s_audio_cnt < 3 || (s_audio_cnt % 50) == 0) {
            log_debug("pcm seq=%u size=%u\n", seq, len);
        }
        s_audio_cnt++;
        net_stream_rx_audio_frame(data, len, seq);
    } else {
        if (s_video_cnt < 3 || (s_video_cnt % 25) == 0) {
            log_debug("video seq=%u size=%u\n", seq, len);
        }
        s_video_cnt++;
        net_stream_rx_video_frame(data, len, seq);
    }
}

static void net_stream_rx_chunk(const struct frm_head *head, const u8 *payload)
{
    u8 type = head->type & ~(LAST_FREG_MAKER | FAST_PLAY_MAKER);
    struct stream_frame_rx *rx;

    if (type == PCM_TYPE_AUDIO) {
        rx = &s_audio_rx;
    } else if (type == JPEG_TYPE_VIDEO || type == H264_TYPE_VIDEO) {
        rx = &s_video_rx;
    } else {
        return;
    }

    if (head->frm_sz == 0 || head->offset > head->frm_sz ||
        head->payload_size > head->frm_sz - head->offset) {
        return;
    }

    if (head->frm_sz > rx->cap) {
        if (head->offset == 0) {
            log_warn("drop type=%u size=%u cap=%u\n",
                     type, head->frm_sz, rx->cap);
        }
        return;
    }

    if (head->offset == 0) {
        rx->active = 1;
        rx->seq = head->seq;
        rx->frm_sz = head->frm_sz;
        rx->len = 0;
    } else if (!rx->active || rx->seq != head->seq || head->offset != rx->len) {
        return;
    }

    memcpy(rx->buf + head->offset, payload, head->payload_size);
    rx->len = head->offset + head->payload_size;

    if ((head->type & LAST_FREG_MAKER) || rx->len >= rx->frm_sz) {
        if (rx->len == rx->frm_sz) {
            net_stream_rx_frame_done(type, rx->buf, rx->frm_sz, rx->seq);
        }
        rx->active = 0;
    }
}

static void net_stream_rx_parse(const u8 *data, u32 len)
{
    struct frm_head head;
    u32 pos = 0;

    while (pos + sizeof(head) <= len) {
        memcpy(&head, data + pos, sizeof(head));
        if (head.payload_size > len - pos - sizeof(head)) {
            break;
        }
        net_stream_rx_chunk(&head, data + pos + sizeof(head));
        pos += sizeof(head) + head.payload_size;
    }
}

static void net_stream_rx_task(void *priv)
{
    struct sockaddr_in from;
    socklen_t from_len;
    u8 *udp_buf;
    int ret;

    (void)priv;

    udp_buf = NET_STREAM_MALLOC(NET_STREAM_RX_UDP_MAX);
    if (!udp_buf) {
        log_error("no mem for udp buf\n");
        return;
    }

    while (s_stream_run) {
        from_len = sizeof(from);
        ret = sock_recvfrom(s_stream_sock, udp_buf, NET_STREAM_RX_UDP_MAX, 0,
                            (struct sockaddr *)&from, &from_len);
        if (ret <= 0) {
            os_time_dly(1);
            continue;
        }
        net_stream_rx_parse(udp_buf, ret);
    }

    NET_STREAM_FREE(udp_buf);
}

int net_stream_rx_init(void)
{
    struct sockaddr_in addr;
    int ret;

    if (s_stream_run) {
        return 0;
    }

    s_video_rx.cap = NET_STREAM_RX_VIDEO_MAX;
    s_audio_rx.cap = NET_STREAM_RX_AUDIO_MAX;
    s_video_rx.buf = NET_STREAM_MALLOC(s_video_rx.cap);
    s_audio_rx.buf = NET_STREAM_MALLOC(s_audio_rx.cap);
    if (!s_video_rx.buf || !s_audio_rx.buf) {
        goto exit;
    }

    s_stream_sock = sock_reg(AF_INET, SOCK_DGRAM, 0, NULL, NULL);
    if (!s_stream_sock) {
        goto exit;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(NET_STREAM_RX_PORT);
    ret = sock_bind(s_stream_sock, (struct sockaddr *)&addr, sizeof(addr));
    if (ret) {
        log_error("bind %d fail: %d\n", NET_STREAM_RX_PORT, ret);
        goto exit;
    }

    sock_set_recv_timeout(s_stream_sock, 1000);
    s_stream_run = 1;
    ret = thread_fork("net_stream_rx", 14, 2048, 0, &s_stream_pid,
                      net_stream_rx_task, NULL);
    if (ret) {
        s_stream_run = 0;
        goto exit;
    }

    log_info("udp %d ready\n", NET_STREAM_RX_PORT);
    return 0;

exit:
    if (s_stream_sock) {
        sock_unreg(s_stream_sock);
        s_stream_sock = NULL;
    }
    if (s_video_rx.buf) {
        NET_STREAM_FREE(s_video_rx.buf);
        s_video_rx.buf = NULL;
    }
    if (s_audio_rx.buf) {
        NET_STREAM_FREE(s_audio_rx.buf);
        s_audio_rx.buf = NULL;
    }
    return -1;
}

/* 预览默认不带音频：VIDEO_MIC.mic 控制 WL82 实时流音频，需在开流前下发，停止后恢复 */
#ifndef TCFG_NET_STREAM_AUDIO_ENABLE
#define TCFG_NET_STREAM_AUDIO_ENABLE    0
#endif

#define NET_STREAM_MIC_OFF_JSON     "{\"op\":\"PUT\",\"param\":{\"mic\":\"0\"}}"
#define NET_STREAM_MIC_ON_JSON      "{\"op\":\"PUT\",\"param\":{\"mic\":\"1\"}}"

int net_stream_rx_open(void)
{
    char content[96];
    int ret;

#if !TCFG_NET_STREAM_AUDIO_ENABLE
    net_ctp_send("VIDEO_MIC", NET_STREAM_MIC_OFF_JSON);
#endif

    snprintf(content, sizeof(content),
             "{\"op\":\"PUT\",\"param\":{\"w\":\"%d\",\"h\":\"%d\",\"fps\":\"%d\",\"format\":\"%d\"}}",
             NET_STREAM_RX_WIDTH, NET_STREAM_RX_HEIGHT,
             NET_STREAM_RX_FPS, NET_STREAM_RX_FORMAT);

    ret = net_ctp_send("OPEN_RT_STREAM", content);

#if !TCFG_NET_STREAM_AUDIO_ENABLE
    if (ret < 0) {
        net_ctp_send("VIDEO_MIC", NET_STREAM_MIC_ON_JSON);
    }
#endif
    return ret;
}

int net_stream_rx_close(void)
{
    int ret;

    net_stream_disp_stop();
    /* 记录仪 CLOSE_RT_STREAM 必须带 status 字段，否则 atoi(NULL) 会异常 */
    ret = net_ctp_send("CLOSE_RT_STREAM", "{\"op\":\"PUT\",\"param\":{\"status\":\"1\"}}");

#if !TCFG_NET_STREAM_AUDIO_ENABLE
    net_ctp_send("VIDEO_MIC", NET_STREAM_MIC_ON_JSON);
#endif
    return ret;
}

#endif
