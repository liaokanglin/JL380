#include "app_config.h"
#include "typedef.h"
#include "os/os_api.h"
#include "task.h"
#include "lbuf.h"
#include "crc.h"
#include "vstream_common.h"
#include "vstream_cmd.h"
#if KWT_USE_H264
#include "vstream_h264.h"
#include "kid_wt_video_common.h"
#endif
#include "transfer_stubs.h"

/* #define LOG_TAG_CONST       UI */
#define LOG_TAG             "[KWT_CMD]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_WARN_ENABLE
#undef LOG_WARN_ENABLE
#define LOG_WARN_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"
#include "kid_mem_dbg.h"

/* #define log_error printf */
/* #define log_warn printf — use debug.h LOG_WARN_ENABLE instead */

static u8 vstream_sn = 0;

#define VSTREAM_CMD_DATA_CRC_CHECK 	1//命令包数据校验
struct vstream_cmd_status {
    u8 video_status;	//对讲中
    u8 voice_status;	//语音中
    u8 voice_effect;	//远端音效
    u8 video_cmd_sn;	//sn
    u8 video_break_status;//中断
};//远端状态值缓存
static struct vstream_cmd_status cmd_status;
#define __this (&cmd_status)

static int vstream_cmd_send_with_adk(u8 cmd, u8 *data, int data_len);
int vstream_cmd_send_recv(u8 cmd, u8 cmd_sn, u8 *data, u8 data_len);
//=================================================================//
//				获取状态接口api
//=================================================================//
int vstream_cmd_video_status_get()
{
    return __this->video_status;
}
int vstream_cmd_voice_status_get()
{
    return __this->voice_status;
}
int vstream_cmd_voice_effect_get()
{
    return __this->voice_effect;
}
int vstream_cmd_video_break_get()
{
    return __this->video_break_status;
}
int vstream_cmd_video_status_set(u8 status)
{
    __this->video_status = status;
    log_debug("%s status:%d\n", __func__, status);
    return __this->video_status;
}
int vstream_cmd_voice_status_set(u8 status)
{
    __this->voice_status = status;
    log_debug("%s status:%d\n", __func__, status);
    return __this->voice_status;
}
int vstream_cmd_voice_effect_set(u8 effect)
{
    __this->voice_effect = effect;
    log_debug("%s effect:%d\n", __func__, effect);
    return __this->voice_effect;
}
int vstream_cmd_video_break_set(u8 status)
{
    __this->video_break_status = status;
    log_debug("%s status:%d\n", __func__, status);
    return __this->video_break_status;
}
//=================================================================//
//				发送命令接口api
//=================================================================//
int vstream_cmd_send_video_start()
{
    vstream_cmd_video_break_set(0);
    return vstream_cmd_send_with_adk(VSTREAM_CMD_VIDEO_START, NULL, 0);
}
int vstream_cmd_send_video_stop()
{
    vstream_cmd_video_break_set(0);
    vstream_cmd_video_status_set(0);
    return vstream_cmd_send_with_adk(VSTREAM_CMD_VIDEO_STOP, NULL, 0);
}
int vstream_cmd_send_voice_start()
{
    u8 voice_effect = walkie_talkie_get_effect();
    return vstream_cmd_send_with_adk(VSTREAM_CMD_VOICE_START, &voice_effect, 1);
}
int vstream_cmd_send_voice_stop()
{
    return vstream_cmd_send_with_adk(VSTREAM_CMD_VOICE_STOP, NULL, 0);
}
int vstream_cmd_send_video_reconnect()
{
    return vstream_cmd_send_with_adk(VSTREAM_CMD_VIDEO_RECONN, NULL, 0);
}
//=================================================================//
//				应答命令接口api
//=================================================================//

int vstream_cmd_answer_video_ctrl(u8 ctrl)
{
    if (ctrl == VSTREAM_CMD_CONNENT) {
        // B端接受通话时立即标记已连接，防止后续VIDEO_START重置UI
        vstream_cmd_video_status_set(1);
    }
    int ret = vstream_cmd_send_recv(VSTREAM_CMD_VIDEO_START, __this->video_cmd_sn, &ctrl, 1);
    __this->video_cmd_sn = 0;
    return ret;
}
static int vstream_cmd_ask_video_start(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    log_info("%s cmd:0x%x sn:%d \n", __func__, cmd, cmd_sn);
    int ret = VSTREAM_CMD_NO_ERR;
    // 已处于通话中，忽略新的来电请求
    if (vstream_cmd_video_status_get()) {
        return ret;
    }
    __this->video_cmd_sn = cmd_sn;
    vstream_cmd_video_break_set(0);
    walkie_talkie_talk_sel_show();
    return ret;
}
static int vstream_cmd_ask_video_stop(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    int ret = VSTREAM_CMD_NO_ERR;

    vstream_cmd_video_break_set(0);
    walkie_talkie_hangup_show();
    return ret;
}
static int vstream_cmd_ask_voice_start(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    int ret = VSTREAM_CMD_NO_ERR;

    //配置解码音效
    vstream_cmd_voice_effect_set(data[0]);
    //配置语音状态
    vstream_cmd_voice_status_set(1);
    //显示语音logo
    walkie_talkie_talk_voice_pic_show();
    return ret;
}
static int vstream_cmd_ask_voice_stop(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    int ret = VSTREAM_CMD_NO_ERR;
    //清除语音状态
    vstream_cmd_voice_status_set(0);
    //隐藏语音logo
    walkie_talkie_talk_voice_pic_hide();
    return ret;
}
static int vstream_cmd_ask_video_reconnect(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    printf("%s cmd:0x%x sn:%d \n", __func__, cmd, cmd_sn);
    int ret = VSTREAM_CMD_NO_ERR;
    vstream_cmd_video_status_set(1);
    vstream_cmd_video_break_set(0);
    vstream_cmd_send_recv(cmd, cmd_sn, NULL, 0);
    return ret;
}
//默认应答
static int vstream_cmd_answer_default(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    return vstream_cmd_send_recv(cmd, cmd_sn, NULL, 0);
}
//=================================================================//
//				回复包处理接口api
//=================================================================//
static int vstream_cmd_recv_video_start(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    int ret = VSTREAM_CMD_NO_ERR;
    if (data && len) {
        //设置对讲状态
        vstream_cmd_video_status_set(data[0]);
        if (data[0] == 0) {
            //切换页面
            walkie_talkie_page_return();
        }
    }
    return ret;
}
static int vstream_cmd_recv_video_stop(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    int ret = VSTREAM_CMD_NO_ERR;
    walkie_talkie_hangup_show();
    return ret;
}
static int vstream_cmd_recv_video_reconn(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    int ret = VSTREAM_CMD_NO_ERR;
    vstream_cmd_video_break_set(0);
    return ret;
}
//=================================================================//
//				公共流程
//=================================================================//
//包信息校验
static int vstream_cmd_packet_check(u8 *total_data, int total_len)
{
    struct packet_head *send_head = (struct packet_head *)total_data;
    struct packet_end *send_end = (struct packet_end *)(send_head->data + send_head->data_len);
    if (send_head->magic_a != VSTREAM_MAGIC_A) {
        log_error("%s magic_a:%x \n", __func__, send_head->magic_a);
        return -VSTREAM_CMD_PACKET_ERR;
    }
    if (send_end->magic_b != VSTREAM_MAGIC_B) {
        log_error("%s magic_b:%x \n", __func__, send_head->magic_a);
        return -VSTREAM_CMD_PACKET_ERR;
    }
#if VSTREAM_CMD_DATA_CRC_CHECK
    int data_crc = CRC16((u8 *)send_head->data, send_head->data_len);
    if (send_head->data_crc != data_crc) {
        log_error("%s crc:%x:%x\n", __func__, send_head->data_crc, data_crc);
        return -VSTREAM_CMD_PACKET_ERR;
    }
#endif
    return VSTREAM_CMD_NO_ERR;
}
int vstream_send_file(u8 cmd, u8 *data, int data_len)
{
    int send_ret = 0;
    //send
    int retry = 5;
    do {
        send_ret = vstream_send_frame(data, data_len, VSTREAM_TYPE_FILE);
        log_debug("%s cmd:%d data_len:%d retry:%d ret:%d\n", __func__, cmd, data_len, retry, send_ret);
        if (send_ret == data_len) {
            retry = 0;
        } else {
            os_time_dly(3);
            retry --;
        }
    } while (retry);
    /* ASSERT(send_ret); */
    if (send_ret == 0) {
        return -VSTREAM_CMD_SEND_ERR;
    }
    return 0;
}
//命令发送A->B
int vstream_cmd_send_with_adk_sn(u8 cmd, u8 *cmd_sn, u8 *data, int data_len)
{
    int send_ret = 0;
    int send_len = sizeof(struct  packet_head) + sizeof(struct packet_end) + data_len;
    u8 *send_data = KWT_MALLOC(send_len);
    if (!send_data) {
        log_error("%s malloc(%d) failed\n", __func__, send_len);
        KWT_MEM_STATS("cmd.send_with_adk malloc fail");
        return -VSTREAM_CMD_SEND_ERR;
    }
    struct packet_head *send_head = (struct packet_head *)send_data;
    struct packet_end *send_end = (struct packet_end *)(send_data + (sizeof(struct packet_head) + data_len));
    memset(send_head, 0, sizeof(struct  packet_head));
    memset(send_end, 0, sizeof(struct packet_end));
    send_head->magic_a = VSTREAM_MAGIC_A;
    send_head->type = VSTREAM_CMD_TYPE_SEND_WITH_ASK;
    send_head->cmd = cmd;
    send_head->cmd_sn = vstream_sn++;
    send_head->data_len = data_len;
#if VSTREAM_CMD_DATA_CRC_CHECK
    send_head->data_crc = CRC16(data, data_len);
#endif//VSTREAM_CMD_DATA_CRC_CHECK

    memcpy(send_head->data, data, data_len);
    send_end->magic_b = VSTREAM_MAGIC_B;

    if (cmd_sn) {
        *cmd_sn = send_head->cmd_sn;
    }

    log_info("%s cmd:%d data_len:%d\n", __func__, cmd, data_len);
    /* log_debug_hexdump(send_data, send_len); */
    //send
    int retry = 5;
    do {
        send_ret = vstream_send_frame(send_data, send_len, VSTREAM_TYPE_CMD);
        log_debug("%s cmd:%d data_len:%d retry:%d\n", __func__, cmd, data_len, retry);
        if (send_ret == send_len) {
            retry = 0;
        } else {
            os_time_dly(3);
            retry --;
        }
    } while (retry);
    KWT_FREE(send_data);
    //没发出去
    /* ASSERT(send_ret); */
    if (send_ret == 0) {
        return -VSTREAM_CMD_SEND_ERR;
    }
    return 0;
}
int vstream_cmd_send_with_adk(u8 cmd, u8 *data, int data_len)
{
    u8 sn;
    return  vstream_cmd_send_with_adk_sn(cmd, &sn, data, data_len);
}
//回复命令
int vstream_cmd_send_recv(u8 cmd, u8 cmd_sn, u8 *data, u8 data_len)
{
    int send_ret = 0;
    int send_len = sizeof(struct  packet_head) + sizeof(struct packet_end) + data_len;
    u8 *send_data = KWT_MALLOC(send_len);
    if (!send_data) {
        log_error("%s malloc(%d) failed\n", __func__, send_len);
        KWT_MEM_STATS("cmd.send_recv malloc fail");
        return -VSTREAM_CMD_SEND_ERR;
    }
    struct packet_head *send_head = (struct packet_head *)send_data;
    struct packet_end *send_end = (struct packet_end *)(send_data + (sizeof(struct packet_head) + data_len));
    memset(send_head, 0, sizeof(struct  packet_head));
    memset(send_end, 0, sizeof(struct packet_end));
    send_head->magic_a = VSTREAM_MAGIC_A;
    send_head->type = VSTREAM_CMD_TYPE_RECV;
    send_head->cmd = cmd;
    send_head->cmd_sn = cmd_sn;
    send_head->data_len = data_len;
#if VSTREAM_CMD_DATA_CRC_CHECK
    send_head->data_crc = CRC16(data, data_len);
#endif//VSTREAM_CMD_DATA_CRC_CHECK

    memcpy(send_head->data, data, data_len);
    send_end->magic_b = VSTREAM_MAGIC_B;
    log_info("%s cmd:%d data_len:%d\n", __func__, cmd, data_len);
    /* log_debug_hexdump(send_data, send_len); */
    //send
    int retry = 3;
    do {
        send_ret = vstream_send_frame(send_data, send_len, VSTREAM_TYPE_CMD);
        log_debug("%s cmd:%d data_len:%d retry:%d\n", __func__, cmd, data_len, retry);
        if (send_ret == send_len) {
            retry = 0;
        } else {
            retry --;
        }
    } while (retry);
    KWT_FREE(send_data);
    //没发出去
    ASSERT(send_ret);
    if (send_ret == 0) {
        return -VSTREAM_CMD_SEND_ERR;
    }
    return 0;
}

/* ============================================================================
 * Video end-to-end latency tracing -- NTP-style clock synchronisation.
 *
 * The old scheme exchanged a single [0xA5][timer_get_ms] anchor and latched
 *     offset = local_rx_ms - peer_tx_ms
 * which equals the true clock offset PLUS the SPP one-way transit delay.  Every
 * frame was therefore reported ~OWD too early end to end.
 *
 * Each side now runs a four-timestamp exchange on the CMD channel:
 *
 *      requester                              responder
 *   t1 = local send  ──── REQ[t1] ────►       t2 = local recv
 *   t4 = local recv  ◄── REPLY[t1,t2,t3] ───  t3 = local send
 *
 *     rtt    = (t2 - t1) + (t4 - t3)
 *     offset = ((t4 - t3) - (t2 - t1)) / 2      (local - peer)
 *
 * where peer_to_local(ts) = ts + offset, exactly as the stat helpers below use
 * it.  With a symmetric forward/reverse transit the one-way delay cancels
 * instead of biasing the offset; only the asymmetry remains.  Several samples
 * are exchanged per session and the smallest-RTT one is kept, since it has the
 * least queueing asymmetry.
 * ========================================================================== */
#define TIME_SYNC_RETRY_MS      300
#define TIME_SYNC_TX_ATTEMPTS   5
#define TIME_SYNC_MIN_GAP_MS    100
#define TIME_SYNC_MAX_RTT_MS    5000

extern u32 timer_get_ms(void);

static volatile u8  g_ts_valid;
static volatile s32 g_ts_peer_offset;
static volatile u32 g_ts_best_rtt;
static volatile u32 g_ts_last_req;
static volatile u8  g_ts_tx_left;

static s32 vstream_peer_to_local(u32 peer_ms)
{
    return (s32)peer_ms + g_ts_peer_offset;
}

static void vstream_put_u32le(u8 *p, u32 v)
{
    memcpy(p, &v, sizeof(v));
}

static u32 vstream_get_u32le(const u8 *p)
{
    u32 v;

    memcpy(&v, p, sizeof(v));
    return v;
}

int vstream_time_sync_request(void)
{
    u8 pkt[VSTREAM_TS_REQ_LEN];
    u32 now = timer_get_ms();

    if (g_ts_tx_left == 0 || (now - g_ts_last_req) < TIME_SYNC_MIN_GAP_MS) {
        return 0;
    }

    pkt[0] = VSTREAM_TS_TAG_REQ;
    vstream_put_u32le(pkt + 1, now);
    if (vstream_send_frame(pkt, sizeof(pkt), VSTREAM_TYPE_CMD) != (int)sizeof(pkt)) {
        return -1;      /* not accepted: retry on the next poll */
    }
    g_ts_last_req = now | 1;
    g_ts_tx_left--;
    return 0;
}

void vstream_time_sync_start(void)
{
    g_ts_valid = 0;
    g_ts_peer_offset = 0;
    g_ts_best_rtt = 0;
    g_ts_last_req = 0;
    g_ts_tx_left = TIME_SYNC_TX_ATTEMPTS;
    vstream_time_sync_request();
}

void vstream_time_sync_poll(void)
{
    if (g_ts_tx_left == 0) {
        return;
    }
    if ((timer_get_ms() - g_ts_last_req) >= TIME_SYNC_RETRY_MS) {
        vstream_time_sync_request();
    }
}

void vstream_time_sync_reset(void)
{
    g_ts_valid = 0;
    g_ts_peer_offset = 0;
    g_ts_best_rtt = 0;
    g_ts_last_req = 0;
    g_ts_tx_left = 0;
}

/* Responder side: echo t1, add our receive/send stamps.  Every request is
 * answered, whether or not this side has already latched its own offset. */
static void vstream_time_sync_on_request(u32 peer_t1)
{
    u8 pkt[VSTREAM_TS_REPLY_LEN];
    u32 t2 = timer_get_ms();
    u32 t3 = timer_get_ms();

    pkt[0] = VSTREAM_TS_TAG_REPLY;
    vstream_put_u32le(pkt + 1, peer_t1);
    vstream_put_u32le(pkt + 5, t2);
    vstream_put_u32le(pkt + 9, t3);
    if (vstream_send_frame(pkt, sizeof(pkt), VSTREAM_TYPE_CMD) != (int)sizeof(pkt)) {
        log_warn("time sync: reply send failed");
    }
}

/* Requester side: t4 is the moment this reply reaches us. */
static void vstream_time_sync_on_reply(const u8 *buf)
{
    u32 t1 = vstream_get_u32le(buf + 1);
    u32 t2 = vstream_get_u32le(buf + 5);
    u32 t3 = vstream_get_u32le(buf + 9);
    u32 t4 = timer_get_ms();
    s32 a = (s32)(t2 - t1);     /* peer recv - local send  */
    s32 b = (s32)(t4 - t3);     /* local recv - peer send  */
    s32 rtt = (s32)((s64)a + b);
    s32 offset;

    if (rtt < 0 || rtt > TIME_SYNC_MAX_RTT_MS) {
        log_warn("time sync: bogus rtt %dms (t1=%u t2=%u t3=%u t4=%u)",
                 rtt, t1, t2, t3, t4);
        return;
    }
    offset = (s32)(((s64)b - a) / 2);

    /* Keep the least-queued sample; only it has trustworthy symmetry. */
    if (g_ts_valid && (u32)rtt >= g_ts_best_rtt) {
        return;
    }
    g_ts_peer_offset = offset;
    g_ts_best_rtt = (u32)rtt;
    g_ts_valid = 1;
    log_info("time sync: rtt=%dms offset=%dms (peer=%ums local=%ums)",
             rtt, offset, t3, t4);
}

int vstream_time_sync_on_frame(const u8 *buf, int len)
{
    if (!buf) {
        return 0;
    }
    if (len == VSTREAM_TS_REQ_LEN && buf[0] == VSTREAM_TS_TAG_REQ) {
        vstream_time_sync_on_request(vstream_get_u32le(buf + 1));
        return 1;
    }
    if (len == VSTREAM_TS_REPLY_LEN && buf[0] == VSTREAM_TS_TAG_REPLY) {
        vstream_time_sync_on_reply(buf);
        return 1;
    }
    return 0;
}

#if TCFG_VSTREAM_TRANSFER && KWT_USE_H264 && (KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR)
/* 接收端丢帧后请求对端立即编码一个 IDR。
 * 与时钟同步一样走 raw CMD 帧: 无 malloc、非阻塞, 不经过 packet_head / ui 任务。 */
int vstream_idr_request_send(u32 last_delivered_seq, u16 gop)
{
    u8 pkt[VSTREAM_IDR_REQ_LEN];
    int n = vstream_h264_idr_req_build(pkt, sizeof(pkt), last_delivered_seq, gop);

    if (n <= 0) {
        return -1;
    }
    return (vstream_send_frame(pkt, (size_t)n, VSTREAM_TYPE_CMD) == n) ? 0 : -1;
}

int vstream_idr_request_on_frame(const u8 *buf, int len)
{
    u32 seq;
    u16 gop;

    if (!vstream_h264_idr_req_parse(buf, (u32)len, &seq, &gop)) {
        return 0;
    }

    log_info("peer idr_req seq=%u gop=%u", seq, gop);
    if (video_ops.xsmt.request_idr) {
        video_ops.xsmt.request_idr(seq, gop);
    }
    return 1;   /* 已消费, 不再下发业务层 */
}
#endif

static void vstream_stat_log(const char *event, u32 seq, s32 rel_ms, int valid)
{
    if (valid) {
        log_info("[VSTAT] seq=%u %s %dms", seq, event, rel_ms);
    } else {
        log_info("[VSTAT] seq=%u %s nosync", seq, event);
    }
}

void vstream_video_stat_encode_begin(u32 now_ms)
{
    (void)now_ms;
    /* 端到端时间轴的 0 点; 没有 seq (video_seq 在发送时才分配)。 */
    log_info("[VSTAT] encode_begin 0ms");
}

void vstream_video_stat_encode(u32 seq, u32 enc_ts_ms)
{
#if KWT_USE_H264
    /* H264: enc_ts 是采集起点, 这里测的是 "采集 -> 编码 -> 交付发送队列" 的耗时 */
    vstream_stat_log("encode_complete", seq, (s32)(timer_get_ms() - enc_ts_ms), 1);
#else
    (void)enc_ts_ms;
    vstream_stat_log("encode_complete", seq, 0, 1);
#endif
}

void vstream_video_stat_send_begin(u32 seq, u32 enc_ts_ms, u32 now_ms)
{
    vstream_stat_log("send_begin", seq, (s32)(now_ms - enc_ts_ms), 1);
}

void vstream_video_stat_receive(u32 seq, u32 enc_ts_peer_ms)
{
    u32 now = timer_get_ms();

    if (!g_ts_valid) {
        vstream_stat_log("receive_complete", seq, 0, 0);
        return;
    }
    vstream_stat_log("receive_complete", seq,
                     (s32)now - vstream_peer_to_local(enc_ts_peer_ms), 1);
}

void vstream_video_stat_decode_begin(u32 seq, u32 enc_ts_peer_ms, u32 now_ms)
{
    if (!g_ts_valid) {
        vstream_stat_log("decode_begin", seq, 0, 0);
        return;
    }
    vstream_stat_log("decode_begin", seq,
                     (s32)now_ms - vstream_peer_to_local(enc_ts_peer_ms), 1);
}

void vstream_video_stat_decode_done(u32 seq, u32 enc_ts_peer_ms, u32 now_ms)
{
    if (!g_ts_valid) {
        vstream_stat_log("decode_complete", seq, 0, 0);
        return;
    }
    vstream_stat_log("decode_complete", seq,
                     (s32)now_ms - vstream_peer_to_local(enc_ts_peer_ms), 1);
}

/* 已 putmap、等待 LVGL 渲染完成的帧. fb 是双缓冲, 解码/渲染允许有一两帧在飞,
 * 所以按地址留一个小环; 渲染结束回调命中同一地址才上报 disp_complete.
 * 解码线程与 LVGL 渲染都在 ui 任务里, 这里不需要额外加锁. */
#define VSTAT_DEC_FB_NUM    4
static struct {
    void *baddr;
    u32   seq;
    u32   enc_ts_ms;
} g_vstat_dec_fb[VSTAT_DEC_FB_NUM];
static u8 g_vstat_dec_fb_wr;

void vstream_video_stat_dec_putmap(void *baddr, u32 seq, u32 enc_ts_peer_ms)
{
    u8 i;

    if (baddr == NULL) {
        return;
    }

    /* 同一 buffer 会被下一帧复用: 先清掉旧记录, 免得旧 seq 抢走新帧的完成事件 */
    for (i = 0; i < VSTAT_DEC_FB_NUM; i++) {
        if (g_vstat_dec_fb[i].baddr == baddr) {
            g_vstat_dec_fb[i].baddr = NULL;
        }
    }

    g_vstat_dec_fb[g_vstat_dec_fb_wr].baddr      = baddr;
    g_vstat_dec_fb[g_vstat_dec_fb_wr].seq        = seq;
    g_vstat_dec_fb[g_vstat_dec_fb_wr].enc_ts_ms  = enc_ts_peer_ms;
    g_vstat_dec_fb_wr = (g_vstat_dec_fb_wr + 1) % VSTAT_DEC_FB_NUM;
}

void vstream_video_stat_disp_complete(void *baddr, u32 now_ms)
{
    u8 i;

    if (baddr == NULL) {
        return;
    }

    for (i = 0; i < VSTAT_DEC_FB_NUM; i++) {
        if (g_vstat_dec_fb[i].baddr != baddr) {
            continue;
        }

        u32 seq     = g_vstat_dec_fb[i].seq;
        u32 enc_ts  = g_vstat_dec_fb[i].enc_ts_ms;
        g_vstat_dec_fb[i].baddr = NULL;   /* 每帧只上报一次 */

        if (!g_ts_valid) {
            vstream_stat_log("disp_complete", seq, 0, 0);
            return;
        }
        vstream_stat_log("disp_complete", seq,
                         (s32)now_ms - vstream_peer_to_local(enc_ts), 1);
        return;
    }
    /* 地址未登记: 本地相机 VO 帧或非解码帧, 不上报 */
}

//回复包处理A->B->A
static int vstream_cmd_recv_deal(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    int ret = VSTREAM_CMD_NO_ERR;
    log_info("%s cmd:%d cmd:sn%d data_len:%d", __func__, cmd, cmd_sn, len);
    switch (cmd) {
    case VSTREAM_CMD_VIDEO_START:
        //开始视频通讯
        ret = vstream_cmd_recv_video_start(cmd, cmd_sn, data, len);
        break;
    case VSTREAM_CMD_VIDEO_STOP:
        ret = vstream_cmd_recv_video_stop(cmd, cmd_sn, data, len);
        //结束视频通讯
        break;
    case VSTREAM_CMD_VIDEO_RECONN:
        vstream_cmd_recv_video_reconn(cmd, cmd_sn, data, len);
        break;
    case VSTREAM_CMD_CHAT_MEME:
    case VSTREAM_CMD_CHAT_TEXT:
    case VSTREAM_CMD_CHAT_MUSIC:
    case VSTREAM_CMD_CHAT_VOICE:
    case VSTREAM_CMD_CHAT_PHOTO:
        ret = vstream_cmd_recv_chat(cmd, cmd_sn, data, len);
        break;
    default:
        break;
    }
    if (ret) {
        log_error("%s err:%d\n", __func__, ret);
    }
    return ret;
}
//应答B->A
static int vstream_cmd_answer(u8 cmd, u8 cmd_sn, u8 *data, int len)
{
    int ret = VSTREAM_CMD_NO_ERR;
    log_info("%s cmd:%d cmd:sn%d data_len:%d", __func__, cmd, cmd_sn, len);
    switch (cmd) {
    case  VSTREAM_CMD_VIDEO_START:
        //弹窗确认是否通讯;
        ret = vstream_cmd_ask_video_start(cmd, cmd_sn, data, len);
        break;
    case  VSTREAM_CMD_VIDEO_STOP:
        //关闭弹窗
        ret = vstream_cmd_ask_video_stop(cmd, cmd_sn, data, len);
        break;
    case VSTREAM_CMD_VOICE_START:
        ret = vstream_cmd_ask_voice_start(cmd, cmd_sn, data, len);
        break;
    case VSTREAM_CMD_VOICE_STOP:
        ret = vstream_cmd_ask_voice_stop(cmd, cmd_sn, data, len);
        break;
    case  VSTREAM_CMD_VIDEO_RECONN:
        ret = vstream_cmd_ask_video_reconnect(cmd, cmd_sn, data, len);
        break;
    case VSTREAM_CMD_CHAT_MEME:
    case VSTREAM_CMD_CHAT_TEXT:
    case VSTREAM_CMD_CHAT_MUSIC:
    case VSTREAM_CMD_CHAT_VOICE:
    case VSTREAM_CMD_CHAT_PHOTO:
        ret = vstream_cmd_ask_chat(cmd, cmd_sn, data, len);
        break;
    default:
        ret = vstream_cmd_answer_default(cmd, cmd_sn, data, len);
        break;
    }
    if (ret) {
        log_error("%s err:%d\n", __func__, ret);
    }
    return ret;
}
//应答/接收数据入口
int vstream_cmd_recv(u8 *data, int len)
{
    int ret = VSTREAM_CMD_NO_ERR;
    ret = vstream_cmd_packet_check(data, len);
    if (ret) {
        log_warn("%s err:%d\n", __func__, ret);
        return ret;
    }
    log_debug("%s %d", __func__, __LINE__);
    /* log_debug_hexdump(data, len); */
    struct packet_head *head = (struct packet_head *)data;
    if (head->type == VSTREAM_CMD_TYPE_SEND_WITH_ASK) {
        ret = vstream_cmd_answer(head->cmd, head->cmd_sn, head->data, head->data_len);
    } else if (head->type == VSTREAM_CMD_TYPE_RECV) {
        ret = vstream_cmd_recv_deal(head->cmd, head->cmd_sn, head->data, head->data_len);
    } else {
        ret = -VSTREAM_CMD_TYPE_ERR;
    }

    if (ret) {
        log_error("%s err:%d\n", __func__, ret);
    }
    return ret;
}
