#include "app_config.h"
#include "system/spinlock.h"
#include "os/os_api.h"
#include "task.h"
#include "lbuf.h"
#include "spp_transfer.h"
#include "vstream_common.h"
#include "vstream_cmd.h"
#include "kid_wt_app.h"
#include "crc.h"

#if KWT_USE_H264
#include "vstream_h264.h"          /* H264 帧头字段: video_seq / gop / I 帧标志 */
#endif

#if 1
#define LOG_TAG_CONST      	VSTREAM_SENDER
#define LOG_TAG             "[KWT_VSTREAM_SEND]"
#define LOG_ERROR_ENABLE
//#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"
#else
#define log_info(...)
#define log_debug(...)
#define log_error(...)
#endif
#include "kid_mem_dbg.h"

#if TCFG_VSTREAM_TRANSFER

extern u32 timer_get_ms(void);

struct lbuf_data_head {
    int len;
    u8 type;
#if KWT_USE_H264
    /* H264 视频帧元数据: vstream_send_frame() 里分类, 发送任务填帧头。 */
    u8  is_i;
    u16 gop;
    u32 video_seq;
#endif
    u32 frame_seq;   /* frame seq assigned at enqueue (wire frm_head.seq) */
    u32 enc_ts;      /* encode-complete timestamp */
    u8 data[0];
};

struct stream_info {
    u8                 task_exit;
    struct lbuff_head *queues[VSTREAM_QUEUE_MAX];
    u8                *queue_mem[VSTREAM_QUEUE_MAX];
    u8                *udp_send_buf;
    u32                seq;
    spinlock_t         seq_lock;   /* frame_seq is assigned by every producer */
#if KWT_USE_H264
    vstream_h264_tx_t  h264_tx;
    /* 发送侧丢帧计数: 与链路丢包区分, 现场日志一眼可见。 */
    u32                h264_drop_empty;
    u32                h264_drop_oversize;
    u32                h264_drop_alloc;
#endif
};

static struct stream_info *g_stream_info = NULL;

/* ============================================================================
 * Transfer instrumentation: real (success-only) send FPS + per-stage timing.
 *
 * The send task drains cmd/audio/video/file queues and hands each fragment to
 * spp_send.  Per-fragment wall time is accumulated and dumped once per second
 * from the send task (success-only: a video frame is counted only when every
 * fragment reached spp_send).  frame_ms = avg wall time per video frame;
 * pkt_ms = avg wall time per fragment; spp_ms = avg time inside spp_send.
 * ============================================================================ */
struct send_stats {
    u32 video_frames;   /* video frames fully written (all fragments sent) */
    u32 video_bytes;
    u32 video_frags;    /* fragments across those video frames */
    u32 write_ms;       /* wall time inside vstream_write_data (video) */
    u32 spp_ms;         /* wall time inside spp_send */
    u32 frags_all;      /* total fragments sent, all types */
    u32 frags_dropped;
    u32 last_dump_ms;
};
static struct send_stats g_send_stats;

static void send_stats_dump(void)
{
    u32 now = jiffies_msec();
    u32 vf, nf, na;

    if (jiffies_msec2offset(g_send_stats.last_dump_ms, now) < 1000) {
        return;
    }
    vf = g_send_stats.video_frames ? g_send_stats.video_frames : 1;
    nf = g_send_stats.video_frags  ? g_send_stats.video_frags  : 1;
    na = g_send_stats.frags_all     ? g_send_stats.frags_all   : 1;
    log_info("[SENDSTAT] fps=%u B/s=%u frame_ms=%u pkt_ms=%u spp_ms=%u pkt/s=%u dropped=%u drop_rate=0.%02u",
             g_send_stats.video_frames,
             g_send_stats.video_bytes,
             g_send_stats.write_ms / vf,
             g_send_stats.write_ms / nf,
             g_send_stats.spp_ms / na,
             g_send_stats.frags_all,
             g_send_stats.frags_dropped,
             g_send_stats.frags_dropped * 100 / na);
#if KWT_USE_H264
    if (g_stream_info) {
        log_info("[SENDSTAT] h264_drop empty=%u oversize=%u alloc=%u",
                 g_stream_info->h264_drop_empty,
                 g_stream_info->h264_drop_oversize,
                 g_stream_info->h264_drop_alloc);
    }
#endif
    g_send_stats.video_frames = 0;
    g_send_stats.video_bytes  = 0;
    g_send_stats.video_frags  = 0;
    g_send_stats.write_ms     = 0;
    g_send_stats.spp_ms       = 0;
    g_send_stats.frags_all    = 0;
    g_send_stats.frags_dropped = 0;
    g_send_stats.last_dump_ms = now;
}

static int vstream_write_data(struct stream_info *info, u8 *buffer, size_t len, u8 type,
                              u32 frame_seq, u32 enc_ts
#if KWT_USE_H264
                              , u32 video_seq, u16 gop, u8 is_i
#endif
                             );

/* 队列大小 / 对齐参数, 下标为 enum vstream_queue.
 * H264 构建每个队列只保留 1 个槽 (一帧在飞), 大小 = 单帧上限 + lbuf 每节点
 * 固定开销 (hentry 24B + priv head 20B + 缓冲头 36B, 预留 96B); FILE 不变. */
static u32 vstream_queue_size(enum vstream_queue qid)
{
    switch (qid) {
    case VSTREAM_QUEUE_CMD:
#if KWT_USE_H264
        return 1 * (CMD_STREAM_BUF_ALIGN + 32) + 64;      /* 160 */
#else
        return CMD_STREAM_PACKET_NUM   * (CMD_STREAM_BUF_ALIGN + 32)   + 64;
#endif
    case VSTREAM_QUEUE_AUDIO:
#if KWT_USE_H264
        return 1 * (AUDIO_STREAM_BUF_ALIGN + 32) + 64;    /* 696 */
#else
        return AUDIO_STREAM_PACKET_NUM * (AUDIO_STREAM_BUF_ALIGN + 32) + 64;
#endif
    case VSTREAM_QUEUE_VIDEO:
#if KWT_USE_H264
        return VSTREAM_H264_VIDEO_QUEUE_SIZE;   /* 17,504: one frame in flight */
#else
        return VIDEO_STREAM_PACKET_NUM * (VIDEO_STREAM_BUF_ALIGN + 32) + 64;
#endif
    case VSTREAM_QUEUE_FILE:
        return FILE_STREAM_PACKET_NUM  * (FILE_STREAM_BUF_ALIGN + 32)  + 64;   /* 1,152 不变 */
    default:
        return 0;
    }
}

static int vstream_queue_align(enum vstream_queue qid)
{
    switch (qid) {
    case VSTREAM_QUEUE_CMD:
        return CMD_STREAM_BUF_ALIGN;
    case VSTREAM_QUEUE_AUDIO:
        return AUDIO_STREAM_BUF_ALIGN;
    case VSTREAM_QUEUE_VIDEO:
        return VIDEO_STREAM_BUF_ALIGN;
    case VSTREAM_QUEUE_FILE:
        return FILE_STREAM_BUF_ALIGN;
    default:
        return 0;
    }
}

static enum vstream_queue vstream_type_to_queue(u8 type)
{
    switch (type) {
    case VSTREAM_JPEG_TYPE_VIDEO:
    case VSTREAM_H264_TYPE_VIDEO:
        return VSTREAM_QUEUE_VIDEO;
    case VSTREAM_PCM_TYPE_AUDIO:
        return VSTREAM_QUEUE_AUDIO;
    case VSTREAM_TYPE_CMD:
        return VSTREAM_QUEUE_CMD;
    case VSTREAM_TYPE_FILE:
        return VSTREAM_QUEUE_FILE;
    default:
        return VSTREAM_QUEUE_MAX;
    }
}

static int vstream_queue_init(struct stream_info *info, enum vstream_queue qid)
{
    u32 size;
    u8 *mem;

    if (!info) {
        log_error("%s: info is null\n", __func__);
        return -1;
    }
    if (qid >= VSTREAM_QUEUE_MAX) {
        log_error("%s: invalid queue %d\n", __func__, qid);
        return -1;
    }
    if (info->queues[qid]) {
        log_error("%s: queue %d has been initialized\n", __func__, qid);
        return -2;
    }

    size = vstream_queue_size(qid);
    mem = KWT_MALLOC(size);
    if (!mem) {
        log_error("%s: malloc(%u) failed (queue %d)\n", __func__, size, qid);
        KWT_MEM_STATS("sender.queue_init malloc fail");
        return -1;
    }
    memset(mem, 0, size);   /* malloc is not zeroed */

    info->queue_mem[qid] = mem;
    info->queues[qid] = lbuf_init(mem, size, 4, sizeof(struct lbuf_data_head));
    log_info("%s: queue %d size=%u remain=%d succ\n", __func__, qid, size,
             lbuf_remain_space(info->queues[qid]));
    KWT_MEM_STATS("sender.queue_init done");
    return 0;
}

static int vstream_queue_deinit(struct stream_info *info, enum vstream_queue qid)
{
    if (!info) {
        log_error("%s: info is null\n", __func__);
        return -1;
    }
    if (qid >= VSTREAM_QUEUE_MAX) {
        log_error("%s: invalid queue %d\n", __func__, qid);
        return -1;
    }
    if (!info->queues[qid]) {
        /* close() 会遍历所有队列, 未初始化的可选队列直接跳过 */
        return 0;
    }

    KWT_FREE(info->queue_mem[qid]);
    info->queue_mem[qid] = NULL;
    info->queues[qid] = NULL;   /* head 位于被释放的 buffer 内, 一并置空避免悬垂 */
    log_info("%s: queue %d succ\n", __func__, qid);
    KWT_MEM_STATS("sender.queue_deinit done");
    return 0;
}

int vstream_sender_queue_init(enum vstream_queue qid)
{
    return vstream_queue_init(g_stream_info, qid);
}

int vstream_sender_queue_deinit(enum vstream_queue qid)
{
    return vstream_queue_deinit(g_stream_info, qid);
}

/* 从指定队列取出一个分片并发送。取到并处理完返回 1, 队列为空/未初始化返回 0。 */
static int vstream_queue_send_one(struct stream_info *info, enum vstream_queue qid)
{
    struct lbuff_head *hd = info->queues[qid];
    struct lbuf_data_head *lbuf_data;
    u8 *data;
    u32 len;

    if (!hd) {
        return 0;
    }

    lbuf_data = lbuf_pop(hd, BIT(0));
    if (!lbuf_data) {
        return 0;
    }

    data = lbuf_data->data;
    len  = lbuf_data->len;
#if !KWT_USE_H264
    /* JPEG 8 字节头需要跳过; H264 Annex-B 没有这种头 */
    if (qid == VSTREAM_QUEUE_VIDEO && (data[0] != 0xFF || data[1] != 0xD8)) {
        data += 8;
        len  -= 8;
    }
#endif
    if (lbuf_data->type == VSTREAM_JPEG_TYPE_VIDEO
#if KWT_USE_H264
        || lbuf_data->type == VSTREAM_H264_TYPE_VIDEO
#endif
       ) {
#if KWT_USE_H264
        u32 stat_seq = (lbuf_data->type == VSTREAM_H264_TYPE_VIDEO)
                       ? lbuf_data->video_seq : lbuf_data->frame_seq;
#else
        u32 stat_seq = lbuf_data->frame_seq;
#endif
        vstream_video_stat_send_begin(stat_seq, lbuf_data->enc_ts, timer_get_ms());
    }
#if KWT_USE_H264
    if (vstream_write_data(info, data, len, lbuf_data->type,
                           lbuf_data->frame_seq, lbuf_data->enc_ts,
                           lbuf_data->video_seq, lbuf_data->gop,
                           lbuf_data->is_i) != len) {
#else
    if (vstream_write_data(info, data, len, lbuf_data->type,
                           lbuf_data->frame_seq, lbuf_data->enc_ts) != len) {
#endif
        if (qid == VSTREAM_QUEUE_FILE) {
            struct chat_data_mult_packet *file_head = (struct chat_data_mult_packet *)lbuf_data->data;
            log_error("%s: file write data err drop:%d\n", __func__, file_head->offset);
        } else {
            log_error("%s: queue %d write data err(len=%u)\n", __func__, qid, lbuf_data->len);
        }
    }

    lbuf_free(lbuf_data);
    return 1;
}

static void vstream_pkg_send_task(void *priv)
{
    int msg[32];
    struct stream_info *info  = priv;
    int qid;

    while (!info->task_exit) {
        //if (os_taskq_pend(NULL, msg, ARRAY_SIZE(msg)) != OS_TASKQ) {
        //    continue;
        //}
        if (os_task_del_req(OS_TASK_SELF) == OS_TASK_DEL_REQ) {
            os_task_del_res(OS_TASK_SELF);
        }

        /* 每次唤醒只发一个分片, 按 enum 顺序(即服务优先级: cmd > audio > video > file) */
        for (qid = 0; qid < VSTREAM_QUEUE_MAX; qid++) {
            if (vstream_queue_send_one(info, qid)) {
                break;
            }
        }

        vstream_time_sync_poll();

        os_time_dly(1);
    }

    log_info("%s: done");
}

int vstream_sender_open(struct vstream_info *s_info)
{
    if (g_stream_info) {
        log_info("stream already opened \n");
        return 0;
    }

    struct stream_info *info = (struct stream_info *)KWT_CALLOC(1, sizeof(struct stream_info));

    if (info == NULL) {
        log_error("%s %d->Error in zalloc()\n", __func__, __LINE__);
        KWT_MEM_STATS("sender.open calloc fail");
        return -1;
    }

    spin_lock_init(&info->seq_lock);

    info->udp_send_buf = (u8 *)KWT_ZALLOC(UDP_SEND_BUF_SIZE);
    if (info->udp_send_buf == NULL) {
        log_error("%s %d->Error in zalloc()\n", __func__, __LINE__);
        KWT_MEM_STATS("sender.open udp_buf zalloc fail");
        goto err;
    }

    /* 必须在 task_create 之前设置，防止任务立即运行时看到 NULL */
    g_stream_info = info;

    if (vstream_queue_init(info, VSTREAM_QUEUE_CMD) != 0) {
        log_error("%s %d->Error cmd lbuf init\n", __func__, __LINE__);
        g_stream_info = NULL;  /* 回退 */
        goto err;
    }

    if (task_create(vstream_pkg_send_task, info, "vstream_pkg_send_task")) {
        log_error("%s %d->Error task create\n", __func__, __LINE__);
        g_stream_info = NULL;  /* 回退 */
        vstream_queue_deinit(info, VSTREAM_QUEUE_CMD);
        goto err;
    }
    log_info("%s succ!\n", __func__);
    KWT_MEM_STATS("sender.open done");
    return 0;

err:
    if (info->udp_send_buf) {
        KWT_FREE(info->udp_send_buf);
    }
    KWT_FREE(info);

    return -1;
}
int vstream_sender_close(void)
{
    int qid;

    if (!g_stream_info) {
        log_error("stream already close \n");
        return 0;
    }

    struct stream_info *info  = g_stream_info;
    g_stream_info = NULL;  /* 立即置空，防止重入/并发访问 */

    while (OS_TASK_NOT_EXIST != os_task_del_req("vstream_pkg_send_task")) {
        os_taskq_post("vstream_pkg_send_task", 1, 0);
        os_time_dly(1);
    }
    info->task_exit = 1;

    if (info->udp_send_buf) {
        KWT_FREE(info->udp_send_buf);
        info->udp_send_buf = NULL;
    }
    for (qid = 0; qid < VSTREAM_QUEUE_MAX; qid++) {
        vstream_queue_deinit(info, qid);
    }
    KWT_FREE(info);

    log_info("%s succ!\n", __func__);
    KWT_MEM_STATS("sender.close done");
    return 0;
}

/* 重连后复位发送端序号, 与首次上电一致。视频/音频队列已由
 * video_ops.xsmt.stop/audio_app_stop 里的 vstream_sender_queue_deinit 重建,
 * 这里只需复位跨会话单调递增的 seq。在 kwt_stream_start(媒体启动前)调用,
 * 此时无并发发送。 */
void vstream_sender_reset(void)
{
    if (!g_stream_info) {
        return;
    }
    struct stream_info *info = (struct stream_info *)g_stream_info;
    spin_lock(&info->seq_lock);
    info->seq = 0;
    spin_unlock(&info->seq_lock);
#if KWT_USE_H264
    /* video_seq / gop 故意不在重连时归零: 该函数在 SPP 已连上、采集线程可能
     * 仍存活时由 app_core 调用, 归零会与在飞帧竞争, 让接收端看到序号回退。
     * 计数器在 sender_open() 时从 0 开始, 同一会话内保持单调。 */
#endif
    log_info("%s succ!\n", __func__);
}

int vstream_send_frame(u8 *buffer, size_t len, u8 type)
{
    return vstream_send_frame_ts(buffer, len, type, timer_get_ms());
}

int vstream_send_frame_ts(u8 *buffer, size_t len, u8 type, u32 enc_ts)
{
    extern u32 timer_get_ms(void);
    struct lbuf_data_head *lbuf_data = NULL;
    struct lbuff_head *hd;
    enum vstream_queue qid;
    int align;
    int unit;
#if KWT_USE_H264
    u32 video_seq = 0;
    u16 gop = 0;
    u8 is_i = 0;
#endif
    u32 begin = timer_get_ms();


    if (!g_stream_info) {
        log_error("stream info null \n");
        return -1;
    }

    /* 零长度帧没有意义, 也不能消耗一个 video_seq (否则制造假空洞)。 */
    if (len == 0) {
#if KWT_USE_H264
        if (type == VSTREAM_H264_TYPE_VIDEO && g_stream_info) {
            ((struct stream_info *)g_stream_info)->h264_drop_empty++;
        }
#endif
        return -1;
    }

    struct stream_info *info = (struct stream_info *)g_stream_info;

    qid = vstream_type_to_queue(type);
    if (qid >= VSTREAM_QUEUE_MAX) {
        log_error("%s: unknown type %d\n", __func__, type);
        return -1;
    }

    hd = info->queues[qid];
    if (!hd) {
        log_error("%s: queue %d is not initialized\n", __func__, qid);
        return -1;
    }

#if KWT_USE_H264
    /* 分类 + 分配序号。必须在 lbuf_alloc 之前: 即使本帧随后因队列满被丢弃,
     * video_seq 也已前进, 接收端才能看到序号空洞并停到下一个 I 帧。 */
    if (type == VSTREAM_H264_TYPE_VIDEO) {
        vstream_h264_tx_prepare(&info->h264_tx, buffer, (u32)len,
                                &video_seq, &gop, &is_i);
        /* 超过组包缓冲上限的帧必须整帧丢弃, 但 video_seq 已经前进, 接收端
         * 会看到空洞并停到下一个 I 帧 —— 不能让它悄悄消失。 */
        if (len > VSTREAM_H264_MAX_FRAME_SIZE) {
            info->h264_drop_oversize++;
            log_error("%s: h264 frame %u > max %u, dropped (video_seq=%u)\n", __func__,
                      (u32)len, (u32)VSTREAM_H264_MAX_FRAME_SIZE, video_seq);
            return -1;
        }
    }
#endif

    /* H264 视频帧按实际长度精确分配 (17,408B + 80B 开销 <= 17,504B 槽);
     * 其余帧向上取整到 unit 的整数倍 —— 必须是 (len+unit-1)/unit, 不能用
     * len/unit+1: 后者在 len 恰为 unit 整数倍时多要一个 unit, 单槽队列
     * (H264 的 CMD 64B / AUDIO 600B) 会因此整槽分配失败。 */
    unit  = vstream_queue_align(qid);
    align = (type != VSTREAM_H264_TYPE_VIDEO) ? (int)(((len + unit - 1) / unit) * unit) : (int)len;

    lbuf_data = lbuf_alloc(hd, align);
    if (!lbuf_data) {
#if KWT_USE_H264
        if (type == VSTREAM_H264_TYPE_VIDEO) {
            info->h264_drop_alloc++;
            log_error("%s: h264 alloc drop video_seq=%u len=%u remained=%u",
                      __func__, video_seq, (u32)len, lbuf_remain_space(hd));
        }
#endif
        log_error("%s: failed to allocate slot: requested=%u, remained=%u", __func__, align, lbuf_remain_space(hd));
        return -1;
    }

    u32 frame_seq;
    spin_lock(&info->seq_lock);
    frame_seq = info->seq++;
    spin_unlock(&info->seq_lock);

    lbuf_data->len = len;
    lbuf_data->type = type;
    lbuf_data->frame_seq = frame_seq;
    lbuf_data->enc_ts = enc_ts;
#if KWT_USE_H264
    if (type == VSTREAM_H264_TYPE_VIDEO) {
        lbuf_data->is_i      = is_i;
        lbuf_data->gop       = gop;
        lbuf_data->video_seq = video_seq;
    }
#endif
    memcpy(lbuf_data->data, buffer, len);

    /* Log encode_complete before publishing the slot: once lbuf_push() makes
     * the frame visible, the send task may pop it and log send_begin. */
    if (type == VSTREAM_JPEG_TYPE_VIDEO || type == VSTREAM_H264_TYPE_VIDEO) {
#if KWT_USE_H264
        u32 stat_seq = (type == VSTREAM_H264_TYPE_VIDEO) ? video_seq : frame_seq;
#else
        u32 stat_seq = frame_seq;
#endif
        vstream_video_stat_encode(stat_seq, enc_ts);
    }

    lbuf_push(lbuf_data, BIT(0));

    //os_taskq_post("vstream_pkg_send_task", 1, 0);

    log_info("%s: %ums, ret=%d", __func__, timer_get_ms() - begin, len);

    return len;
}

// May blocked due to SPP congestion
static int vstream_rt_vpkg_write(struct stream_info *info, u8 *buffer, size_t len)
{
    int ret;
    u32 t1;

    t1 = jiffies_msec();

#define VSTREAM_SEND_RETRY_CNT  3
#if (VSTREAM_SEND_RETRY_CNT > 0)
    for (u32 retry = 0; retry < VSTREAM_SEND_RETRY_CNT; ++retry) {
        ret = spp_send(buffer, len);
        if (ret == 0) {
            break;
        }
        log_error("%s: failed: spp is busy; retry=%u", __func__, retry + 1);
        os_time_dly(1);
    }
#else
    ret = spp_send(buffer, len);
#endif

    g_send_stats.spp_ms += (jiffies_msec() - t1);
    g_send_stats.frags_all++;
    if (ret != 0) {
        g_send_stats.frags_dropped++;
    }

    return ret;
}

static int vstream_write_data(struct stream_info *info, u8 *buffer, size_t len, u8 type,
                              u32 frame_seq, u32 enc_ts
#if KWT_USE_H264
                              , u32 video_seq, u16 gop, u8 is_i
#endif
                             )
{
    log_info("%s", __func__);

    u16 payload_len = 0;
    u32 total_udp_send = 0;
    union {
        struct frm_head      common;
        struct jpeg_frm_head jpeg;
#if KWT_USE_H264
        struct h264_frm_head h264;
#endif
    } head;
    struct frm_head *frame_head = &head.common;
    u32 head_size = sizeof(struct frm_head);
    u32 max_payload = MAX_PAYLOAD;

    memset(&head, 0, sizeof(head));
    if (type == VSTREAM_JPEG_TYPE_VIDEO) {
        head_size   = sizeof(struct jpeg_frm_head);
        max_payload = (u32)VSTREAM_JPEG_MAX_PAYLOAD;
        head.jpeg.enc_ts = enc_ts;
    }
#if KWT_USE_H264
    else if (type == VSTREAM_H264_TYPE_VIDEO) {
        head_size   = sizeof(struct h264_frm_head);
        max_payload = (u32)H264_MAX_PAYLOAD;
        head.h264.gop       = gop;
        head.h264.video_seq = video_seq;
        head.h264.enc_ts    = enc_ts;
        if (is_i) {
            head.h264.res |= VSTREAM_H264_I_FRAME_MAKER;
        }
    }
#endif
    int ret;
    u32 t_start = jiffies_msec();
    u32 nfrags = 0;

    frame_head->offset = 0;
    frame_head->frm_sz = len;
    frame_head->type &= ~VSTREAM_LAST_FREG_MAKER;
    frame_head->type |=  type;
    frame_head->seq = frame_seq;
#if VSTREAM_DATA_CRC_CHECK_EN
    frame_head->crc16 = CRC16(buffer, len);
#else
    frame_head->timestamp = 0;
#endif
    u32 remain_len = len;
    u32 nfrags_total = (len + max_payload - 1) / max_payload;
    frame_head->block_crc = 0;

    while (remain_len) {
        log_debug("remain_len:%d", remain_len);
        payload_len = (remain_len < max_payload) ? (u16)remain_len : (u16)max_payload;
        if (nfrags + 1 == nfrags_total) {
            frame_head->type |= VSTREAM_LAST_FREG_MAKER;
        }

        frame_head->payload_size = payload_len;
#if VSTREAM_DATA_CRC_CHECK_EN
        frame_head->block_crc = CRC16(buffer + frame_head->offset, payload_len);
        vsteam_frame_head_dump(frame_head, __func__, __LINE__);
#endif
        memcpy(info->udp_send_buf + total_udp_send, frame_head, head_size);
        total_udp_send += head_size;

        memcpy(info->udp_send_buf + total_udp_send, buffer + frame_head->offset, payload_len);

        total_udp_send += payload_len;

        ret = vstream_rt_vpkg_write(info, info->udp_send_buf, total_udp_send);
        if (ret != 0) {
            log_error("%s %d error!\n", __func__, len);
            return -1;
        }
        total_udp_send = 0;
        nfrags++;

        remain_len -= payload_len;
        frame_head->offset += payload_len;
    }

    log_info("%s seq=%u len=%d succ!", __func__, frame_head->seq, len);

    /* success-only send stats: only frames whose every fragment reached spp_send */
    if (type == VSTREAM_JPEG_TYPE_VIDEO || type == VSTREAM_H264_TYPE_VIDEO) {
        g_send_stats.video_frames++;
        g_send_stats.video_bytes += len;
        g_send_stats.video_frags += nfrags;
        g_send_stats.write_ms += (jiffies_msec() - t_start);
        send_stats_dump();
    }

    return len;
}
void vsteam_frame_head_dump(struct frm_head *head, const char *func, int line)
{
#if VSTREAM_DATA_CRC_CHECK_EN
    log_debug("%s call:%s line:%d head:0x%x head_size(%u) type:%d res:%d payload_size:%d seq:%d frm_sz:%d offset:%d block_crc:0x%x crc16:0x%x",
              __func__, func, line, (u32)head, (unsigned int)sizeof(struct frm_head), head->type, head->res, head->payload_size, head->seq, head->frm_sz, head->offset, head->block_crc, head->crc16);
#else
    log_debug("%s call:%s line:%d head:0x%x head_size(%u) type:%d res:%d payload_size:%d seq:%d frm_sz:%d offset:%d time:%d",
              __func__, func, line, (u32)head, (unsigned int)sizeof(struct frm_head), head->type, head->res, head->payload_size, head->seq, head->frm_sz, head->offset, head->timestamp);
#endif
}


#endif /*#if TCFG_VSTREAM_TRANSFER*/

