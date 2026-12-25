#include "app_config.h"
#include "os/os_api.h"
#include "task.h"
#include "lbuf.h"
#include "vstream_common.h"
#include "vstream_cmd.h"
#include "crc.h"
#include "kid_wt_app.h"
#if KWT_USE_H264
#include "vstream_h264.h"
#endif


#if 1
#define LOG_TAG_CONST      	VSTREAM_RECEIVER
#define LOG_TAG             "[KWT_VSTREAM_RECV]"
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

#define STREAM_RECV_TASK_NAME       "vstream_recv_task"

#define STREAM_RECV_BUF_NUM_ACTIVE              STREAM_RECV_BUF_NUM
#if KWT_USE_H264
/* H264 视频帧直接在 VIDEO 队列节点里组包, 解析缓冲只留给音频/CMD/FILE。
 * 单帧上限 640B 已覆盖 FILE 522B / AUDIO 480B / CMD 64B, 不再借用
 * STREAM_SPP_RX_PKT_SIZE; H264 帧大小上限仍是 STREAM_PARSE_BUF_SIZE。 */
#define STREAM_PARSE_BUF_SIZE_ACTIVE            640
#else
#define STREAM_PARSE_BUF_SIZE_ACTIVE            STREAM_PARSE_BUF_SIZE
#endif
#define STREAM_PACKET_VIDEO_QUEUE_SIZE_ACTIVE   STREAM_PACKET_VIDEO_QUEUE_SIZE

#define offsetof(type, memb) \
    ((unsigned long)(&((type *)0)->memb))

typedef enum  {
    VIDEO_TYPE_PACKET = 10,
    AUDIO_TYPE_PACKET,
    CMD_TYPE_PACKET,
    FILE_TYPE_PACKET,
    CONTINUE_PARSE_TYPE_PACKET,
    UNKNOW_TYPE_PACKET,
} PACKET_TYPE;

struct lbuf_data_head {
    int len;
    u32 seq;       /* video frame seq (video_seq for H264, frm_head.seq for JPEG) */
    u32 enc_ts;    /* sender encode-complete timestamp (peer timebase) */
    u8 data[0];
};

struct parse_info {
    u8 *data_buf;        //解析出来的数据缓存 (H264 视频不用, 见 pending)
    int data_len;
    PACKET_TYPE packet_type;     //解析出的数据类型(视频/音频)
    u32 old_frame_seq;  //媒体包序列
    u32 total_payload_len;
    u32 frame_seq;
    u32 frame_enc_ts;
#if KWT_USE_H264
    /* H264 视频帧在 VIDEO 队列节点里原地组包: 首分片分配, 后续分片直接写入,
     * 完成时提交同一个节点, 不再二次 memcpy。 */
    struct lbuf_data_head *pending;
    u32 pending_frm_sz;  /* pending 节点声明的帧长, 所有分片必须一致 */
    /* H264 视频帧的丢帧/停流状态机 (见 vstream_h264.h)。 */
    vstream_h264_rx_t h264_rx;
#endif
};
/* 接收端单例: 所有队列在 vstream_receiver_open() 一次性建好, 此后不再分配 */
struct stream_dev {
    struct parse_info parse_info;
    struct lbuff_head *queues[FRAME_TYPE_MAX];
    u8 *queue_mem[FRAME_TYPE_MAX];   /* lbuf_init 的 head 落在 buffer 内, 单独保存以便释放 */
};

/* 接收句柄: 只在 open 创建、close 释放; 任务只经静态 g_rx 访问 */
struct vstream_recv_hdl {
    u8 *recv_cmd_deal_task;
    struct lbuff_head *recv_lbuf_handle;
    u8 *recv_lbuf_ptr;
    struct stream_dev *dev;
};

enum vstream_rx_state {
    VSTREAM_RX_CLOSED = 0,
    VSTREAM_RX_READY,
    VSTREAM_RX_CLOSING,
    VSTREAM_RX_FAULT,
};

enum {
    VSTREAM_MSG_TOKEN = 2,
};

enum {
    VSTREAM_RX_OP_SUB = 0,
    VSTREAM_RX_OP_UNSUB = 1,
};

/* 接收端控制块: 生命周期长于 heap 句柄. close 之后 btstack 若仍派发到
 * vstream_spp_rx_handler, 只会读到 armed==0 并直接返回, 不会解引用已释放内存.
 * state 只由 app_core 写; active_mask 只由 vstream_recv_task 写. */
static struct vstream_rx_ctl {
    struct vstream_recv_hdl *hdl;
    struct stream_dev *dev;
    volatile u8 armed;
    volatile u8 rx_inflight;
    u8 state;
    u16 active_mask;
    u32 req_epoch;
    volatile u32 ack_epoch;   /* recv 任务写 / app_core 轮询: 必须每次重新读取 */
    OS_SEM ctl_ack;
    spinlock_t api_lock;
    volatile int api_refs;    /* core1 消费者增减 / close 轮询: 必须每次重新读取 */
} g_rx;

static void stream_recv_task(void *priv);
static int parse_data_enqueue(u8 *buf, int len);
static int parse_recv_data(u8 *recv_buf, int recv_len, struct stream_dev *dev);
#if KWT_USE_H264
static void parse_info_pending_free(struct parse_info *parse_info);
static void parse_info_pending_abort(struct parse_info *parse_info);
#endif
static int stream_dev_packet_enqueue(struct stream_dev *dev, u8 *buf, int len, PACKET_TYPE type);
static int stream_dev_queue_init(struct stream_dev *dev, int type);
static int stream_dev_queue_deinit(struct stream_dev *dev, int type);
static void stream_dev_queue_drain(struct lbuff_head *hd);
static void stream_dev_drain_all(struct stream_dev *dev);
static int vstream_dev_queue_push(struct stream_dev *dev, int type, u8 *buf, int len);
static int vstream_recv_create_all(struct vstream_recv_hdl **out);
static void vstream_recv_destroy_all(struct vstream_recv_hdl *hdl);
static void vstream_seq_token(int op, u16 mask, u32 epoch);
static int vstream_rx_token(int op, u32 mask);
static int vstream_rx_ctl_request(int op, u32 mask);

/* 解析包类型 → 帧类型; 两者一一对应, 显式列出避免依赖枚举值相邻 */
static int packet_type_to_frame_type(PACKET_TYPE packet_type)
{
    switch (packet_type) {
    case VIDEO_TYPE_PACKET:
        return VIDEO_FRAME;
    case AUDIO_TYPE_PACKET:
        return AUDIO_FRAME;
    case CMD_TYPE_PACKET:
        return CMD_FRAME;
    case FILE_TYPE_PACKET:
        return FILE_FRAME;
    default:
        return -1;
    }
}

/* 线上帧类型 → 解析包类型 */
static PACKET_TYPE frame_type_to_packet_type(u8 frame_type)
{
    switch (frame_type) {
    case VSTREAM_JPEG_TYPE_VIDEO:
#if KWT_USE_H264
    case VSTREAM_H264_TYPE_VIDEO:
#endif
        return VIDEO_TYPE_PACKET;
    case VSTREAM_PCM_TYPE_AUDIO:
        return AUDIO_TYPE_PACKET;
    case VSTREAM_TYPE_CMD:
        return CMD_TYPE_PACKET;
    case VSTREAM_TYPE_FILE:
        return FILE_TYPE_PACKET;
    default:
        return UNKNOW_TYPE_PACKET;
    }
}

static int stream_dev_type_get_size(int type)
{
    switch (type) {
    case VIDEO_FRAME:
        return STREAM_PACKET_VIDEO_QUEUE_SIZE_ACTIVE;
    case AUDIO_FRAME:
        return STREAM_PACKET_AUDIO_QUEUE_SIZE;
    case CMD_FRAME:
        return STREAM_PACKET_CMD_QUEUE_SIZE;
    case FILE_FRAME:
        return STREAM_PACKET_FILE_QUEUE_SIZE;
    default:
        log_error("%s: type:%d\n", __func__, type);
        return 0;
    }
}

static int stream_dev_queue_init(struct stream_dev *dev, int type)
{
    int size;

    if (type < 0 || type >= FRAME_TYPE_MAX) {
        log_error("%s: invalid queue type:%d\n", __func__, type);
        return -1;
    }
    /* 一次性创建: 同一队列被初始化两次只可能是代码 bug, 不做惰性补偿 */
    ASSERT(dev->queues[type] == NULL);

    size = stream_dev_type_get_size(type);
    if (size <= 0) {
        return -1;
    }

    dev->queue_mem[type] = KWT_MALLOC(size);   /* malloc redirects to PSRAM (H264 frames are large) */
    if (!dev->queue_mem[type]) {
        log_error("%s: lbuf mem alloc err\n", __func__);
        KWT_MEM_STATS("recv.queue_init malloc fail");
        return -1;
    }
    if (type == VIDEO_FRAME) {
        memset(dev->queue_mem[type], 0, size);   /* malloc is not zeroed */
    }

    dev->queues[type] = lbuf_init(dev->queue_mem[type], size, 4, sizeof(struct lbuf_data_head));
    if (!dev->queues[type]) {
        log_error("%s: lbuf handle init err\n", __func__);
        KWT_FREE(dev->queue_mem[type]);
        dev->queue_mem[type] = NULL;
        return -1;
    }
    log_info("%s: type:%d size:%d succ\n", __func__, type, size);
    if (type == VIDEO_FRAME) {
        KWT_MEM_STATS("recv.queue_init video done");
    }
    return 0;
}

static int stream_dev_queue_deinit(struct stream_dev *dev, int type)
{
    if (type < 0 || type >= FRAME_TYPE_MAX) {
        log_error("%s: invalid queue type:%d\n", __func__, type);
        return -1;
    }
    /* 只由一次性 destroy 路径调用, 四个队列必然都已初始化 */
    ASSERT(dev->queues[type] != NULL);

    KWT_FREE(dev->queue_mem[type]);
    dev->queue_mem[type] = NULL;
    dev->queues[type] = NULL;   /* head 位于被释放的 buffer 内, 一并置空避免悬垂 */
    log_info("%s: type:%d succ\n", __func__, type);
    return 0;
}

/* 只回收帧节点, 不释放 lbuf 内存; 生产者任务仍可能持有该句柄 */
static void stream_dev_queue_drain(struct lbuff_head *hd)
{
    struct lbuf_data_head *h;

    ASSERT(hd);   /* 四个队列在 open 时全部建好, 生命周期覆盖所有 drain 调用 */
    while ((h = lbuf_pop(hd, BIT(0))) != NULL) {
        lbuf_free(h);
    }
}

static void stream_dev_drain_all(struct stream_dev *dev)
{
    int type;

    ASSERT(dev);
    for (type = 0; type < FRAME_TYPE_MAX; type++) {
        stream_dev_queue_drain(dev->queues[type]);
    }
}

/* 唯一的创建点: 句柄/暂存 lbuf/单例 stream_dev/组包缓冲/四个队列全部一次建好.
 * 任一步失败按已建资源逆序回滚, 绝不把半成品交给调用者. */
static int vstream_recv_create_all(struct vstream_recv_hdl **out)
{
    struct vstream_recv_hdl *recv_hdl;
    struct stream_dev *dev;
    int recv_buf_len;
    int type;

    recv_hdl = KWT_ZALLOC(sizeof(struct vstream_recv_hdl));
    if (!recv_hdl) {
        log_error("%s: recv hdl zalloc err\n", __func__);
        KWT_MEM_STATS("recv.hdl zalloc fail");
        return -1;
    }

    recv_buf_len = (STREAM_RECV_BUF_SIZE  + 48) * STREAM_RECV_BUF_NUM_ACTIVE;
    recv_hdl->recv_lbuf_ptr = KWT_ZALLOC(recv_buf_len);
    if (!recv_hdl->recv_lbuf_ptr) {
        log_error("%s: recv lbuf zalloc(%d) err\n", __func__, recv_buf_len);
        KWT_MEM_STATS("recv.lbuf zalloc fail");
        goto err_lbuf_ptr;
    }
    recv_hdl->recv_lbuf_handle = lbuf_init(recv_hdl->recv_lbuf_ptr, recv_buf_len, 4,
                                           sizeof(struct lbuf_data_head));
    if (!recv_hdl->recv_lbuf_handle) {
        log_error("%s: recv lbuf init err\n", __func__);
        goto err_lbuf_handle;
    }

    dev = KWT_ZALLOC(sizeof(struct stream_dev));
    if (!dev) {
        log_error("%s: stream dev alloc err\n", __func__);
        goto err_dev;
    }
    dev->parse_info.data_buf = KWT_MALLOC(STREAM_PARSE_BUF_SIZE_ACTIVE);   /* 音频/CMD/FILE 组包缓冲 */
    if (!dev->parse_info.data_buf) {
        log_error("%s: parse buf alloc err\n", __func__);
        KWT_MEM_STATS("recv.parse_buf malloc fail");
        goto err_parse_buf;
    }
    memset(dev->parse_info.data_buf, 0, STREAM_PARSE_BUF_SIZE_ACTIVE);   /* malloc is not zeroed */
    recv_hdl->dev = dev;

    for (type = 0; type < FRAME_TYPE_MAX; type++) {
        if (stream_dev_queue_init(dev, type)) {
            log_error("%s: queue type:%d init err\n", __func__, type);
            goto err_queues;
        }
    }

    *out = recv_hdl;
    return 0;

err_queues:
    for (type--; type >= 0; type--) {
        stream_dev_queue_deinit(dev, type);
    }
    KWT_FREE(dev->parse_info.data_buf);
err_parse_buf:
    KWT_FREE(dev);
err_dev:
err_lbuf_handle:          /* lbuf_init 失败: 暂存 buffer 已分配, 必须一并释放 */
    KWT_FREE(recv_hdl->recv_lbuf_ptr);
    recv_hdl->recv_lbuf_ptr = NULL;
err_lbuf_ptr:             /* recv_lbuf_ptr 自身分配失败: 无可释放 */
    KWT_FREE(recv_hdl);
    return -1;
}

/* 唯一的销毁点: 只由 close 在生产者 join、refs 归零之后调用 */
static void vstream_recv_destroy_all(struct vstream_recv_hdl *hdl)
{
    int type;

    /* 只在完整创建成功后被调用; 部分失败由图内的回滚路径处理 */
    ASSERT(hdl);
    ASSERT(hdl->dev);
    ASSERT(hdl->recv_lbuf_ptr);

#if KWT_USE_H264
    /* 半帧仍在 VIDEO 队列节点里, 必须先于队列内存释放 */
    parse_info_pending_free(&hdl->dev->parse_info);
#endif
    for (type = 0; type < FRAME_TYPE_MAX; type++) {
        stream_dev_queue_deinit(hdl->dev, type);
    }
    KWT_FREE(hdl->dev->parse_info.data_buf);
    hdl->dev->parse_info.data_buf = NULL;
    KWT_FREE(hdl->dev);
    hdl->dev = NULL;

    KWT_FREE(hdl->recv_lbuf_ptr);
    hdl->recv_lbuf_ptr = NULL;
    hdl->recv_lbuf_handle = NULL;   /* head 位于被释放的 buffer 内, 一并置空避免悬垂 */

    KWT_FREE(hdl);
    KWT_MEM_STATS("recv.destroy done");
}

/* 单一创建点: 句柄 + 暂存 lbuf + 单例 stream_dev + 组包缓冲 + 四个队列 +
 * ctl 信号量 + recv 任务全部在这里建好; 之后不再有任何惰性分配/初始化.
 * 只有 app_core 调用. */
int vstream_receiver_open(void)
{
    struct vstream_recv_hdl *recv_hdl = NULL;
    int ret;

    if (g_rx.state == VSTREAM_RX_READY) {
        log_info("%s: stream already opened\n", __func__);
        return 0;
    }
    if (g_rx.state != VSTREAM_RX_CLOSED) {
        log_error("%s: receiver state:%d, refuse to open\n", __func__, g_rx.state);
        return -1;
    }

    ret = vstream_recv_create_all(&recv_hdl);
    if (ret) {
        log_error("%s: recv hdl create err:%d\n", __func__, ret);
        return ret;
    }

    /* 构造参数: CMD/FILE 的消费者是开机即存在的 LVGL "ui" 任务 */
    recv_hdl->recv_cmd_deal_task = (u8 *)"ui";

    spin_lock_init(&g_rx.api_lock);
    if (os_sem_create(&g_rx.ctl_ack, 0)) {
        log_error("%s: ctl sem create err\n", __func__);
        vstream_recv_destroy_all(recv_hdl);
        return -1;
    }

    g_rx.hdl = recv_hdl;
    g_rx.dev = recv_hdl->dev;
    g_rx.active_mask = VSTREAM_RX_MASK_ALWAYS;
    g_rx.req_epoch = 0;
    g_rx.ack_epoch = 0;
    g_rx.api_refs = 0;
    g_rx.rx_inflight = 0;
    g_rx.state = VSTREAM_RX_READY;

    /* priv 传 NULL: 任务只经静态 g_rx 访问, 句柄生命期完全由 app_core 负责 */
    ret = task_create(stream_recv_task, NULL, STREAM_RECV_TASK_NAME);
    if (ret) {
        log_error("%s: recv task create err:%d\n", __func__, ret);
        g_rx.state = VSTREAM_RX_CLOSED;
        g_rx.hdl = NULL;
        g_rx.dev = NULL;
        os_sem_del(&g_rx.ctl_ack, 0);
        vstream_recv_destroy_all(recv_hdl);
        return -1;
    }

    /* 任务存在之后才允许线上生产者投递 */
    OS_ENTER_CRITICAL();
    g_rx.armed = 1;
    OS_EXIT_CRITICAL();

    KWT_MEM_STATS("receiver.open done");
    return 0;
}

/* 拆卸顺序 (生产者先于消费者, 最后才释放):
 *   CLOSING(拒绝新 acquire) -> 关线上入口 + 等在飞 handler -> 会话位退订
 *   -> join recv 任务 -> 排空暂存 ring + 四队列 -> 等 api_refs 归零 -> free.
 * 每个有界等待超时都只置 FAULT 泄漏, 绝不在生产者/消费者仍存活时释放. */
int vstream_receiver_close(void)
{
    struct vstream_recv_hdl *recv_hdl;
    struct lbuf_data_head *head;
    u16 leftover;
    int joined = 0;
    int i;

    if (g_rx.state == VSTREAM_RX_CLOSED) {
        log_info("%s: already closed\n", __func__);
        return 0;
    }
    if (g_rx.state == VSTREAM_RX_FAULT) {
        log_error("%s: receiver in FAULT, refuse to free\n", __func__);
        return -1;
    }

    /* 先切 CLOSING: 新的 acquire 被拒绝; 已持有的节点由 api_refs 计数 */
    spin_lock(&g_rx.api_lock);
    g_rx.state = VSTREAM_RX_CLOSING;
    spin_unlock(&g_rx.api_lock);

    /* 关掉线上生产者入口, 再等最后一个在飞的 handler 退出 */
    OS_ENTER_CRITICAL();
    g_rx.armed = 0;
    OS_EXIT_CRITICAL();
    for (i = 0; i < VSTREAM_RX_QUIESCE_TICKS && g_rx.rx_inflight; i++) {
        os_time_dly(1);
    }
    if (g_rx.rx_inflight) {
        log_error("%s: rx_inflight=%d not drained, leak\n", __func__, g_rx.rx_inflight);
        g_rx.state = VSTREAM_RX_FAULT;
        return -1;
    }

    /* 异常路径下残留的会话位: 由 recv 任务补做退订+排空 (此时任务仍在) */
    leftover = g_rx.active_mask & (VSTREAM_RX_MASK_VIDEO | VSTREAM_RX_MASK_AUDIO);
    if (leftover) {
        vstream_rx_token(VSTREAM_RX_OP_UNSUB, leftover);
    }

    /* 有界 join: 任务收到 del_req 后排空暂存 ring 并 del_res */
    for (i = 0; i < VSTREAM_RX_JOIN_TICKS; i++) {
        if (os_task_del_req(STREAM_RECV_TASK_NAME) == OS_TASK_NOT_EXIST) {
            joined = 1;
            break;
        }
        os_taskq_post(STREAM_RECV_TASK_NAME, 1, 0);
        os_time_dly(1);
    }
    if (!joined) {
        log_error("%s: recv task join timeout, leak\n", __func__);
        g_rx.state = VSTREAM_RX_FAULT;
        return -1;
    }

    recv_hdl = g_rx.hdl;
    ASSERT(recv_hdl);

    /* 生产者已停, 排空暂存 ring 与四个队列的帧节点 */
    while ((head = lbuf_pop(recv_hdl->recv_lbuf_handle, BIT(0))) != NULL) {
        lbuf_free(head);
    }
    stream_dev_drain_all(g_rx.dev);

    /* 等所有已交给消费者的节点归还 (jlstream 节点与 LVGL 回调无法 join) */
    for (i = 0; i < VSTREAM_RX_REFS_TICKS && g_rx.api_refs > 0; i++) {
        os_time_dly(1);
    }
    if (g_rx.api_refs > 0) {
        log_error("%s: api_refs=%d not released, leak\n", __func__, g_rx.api_refs);
        g_rx.state = VSTREAM_RX_FAULT;
        return -1;
    }

    vstream_recv_destroy_all(recv_hdl);
    g_rx.hdl = NULL;
    g_rx.dev = NULL;
    os_sem_del(&g_rx.ctl_ack, 0);
    g_rx.state = VSTREAM_RX_CLOSED;
    KWT_MEM_STATS("receiver.close done");
    return 0;
}

/* ip_addr 保留在签名里以兼容既有调用方; 接收端为单例, 该参数被忽略.
 * 返回 -1 只表示"队列为空或接收端已关闭", 不会是"尚未创建". */
int vstream_recv_acquire_frame_meta(u32 ip_addr, u8 **frame_buf, int *frame_len,
                                    FRAME_TYPE frame_type,
                                    u32 *frame_seq, u32 *frame_enc_ts)
{
    struct lbuff_head *hd;
    struct lbuf_data_head *head;

    (void)ip_addr;
    if (!frame_buf || !frame_len) {
        return -1;
    }
    if ((int)frame_type < 0 || frame_type >= FRAME_TYPE_MAX) {
        log_error("%s: invalid frame_type:%d\n", __func__, frame_type);
        return -1;
    }

    /* kas_ce 在 core1, close 在 core0: 状态判断与 api_refs++ 必须原子 */
    spin_lock(&g_rx.api_lock);
    if (g_rx.state != VSTREAM_RX_READY || !g_rx.dev) {
        spin_unlock(&g_rx.api_lock);
        return -1;
    }
    hd = g_rx.dev->queues[frame_type];
    ASSERT(hd);   /* 四个队列在 open 时全部建好 */
    head = lbuf_pop(hd, BIT(0));
    if (head) {
        g_rx.api_refs++;
    }
    spin_unlock(&g_rx.api_lock);

    if (!head) {
        return -1;
    }

    *frame_buf = head->data;
    *frame_len = head->len;
    if (frame_seq) {
        *frame_seq = head->seq;
    }
    if (frame_enc_ts) {
        *frame_enc_ts = head->enc_ts;
    }

#if VSTREAM_DATA_CRC_CHECK_EN
    if (frame_type == VIDEO_FRAME) {
        int crc16 = CRC16(head->data, head->len);
        log_debug("%s: head:0x%x crc16:0x%x", __func__, (u32)head, crc16);
    }
#endif
    log_debug("%s: type:%d succ\n", __func__, frame_type);
    return 0;
}

int vstream_recv_acquire_frame(u32 ip_addr, u8 **frame_buf, int *frame_len, FRAME_TYPE frame_type)
{
    return vstream_recv_acquire_frame_meta(ip_addr, frame_buf, frame_len,
                                           frame_type, NULL, NULL);
}

void video_stream_recv_release_frame(u8 *frame_buf)
{
    struct lbuf_data_head *head;

    if (!frame_buf) {
        return;
    }

    //偏移得到lbuf头
    head = (struct lbuf_data_head *)(frame_buf - offsetof(struct lbuf_data_head, data));
    /* 释放与计数在 close 取同一把锁: close 观察到 refs==0 时不会再有人碰这些节点 */
    spin_lock(&g_rx.api_lock);
    lbuf_free(head);
    if (g_rx.api_refs > 0) {
        g_rx.api_refs--;
    }
    spin_unlock(&g_rx.api_lock);
}

#if KWT_USE_H264
static u8 s_h264_prev_stalled;

/* 会话边界 (订阅/退订) 复位边沿检测, 避免下一会话误报 resume。 */
static void h264_stall_event_reset(void)
{
    s_h264_prev_stalled = 0;
}

/* 两种 flow-control 构建都打印: 停流/恢复是 A/B 对比的基准事件。
 * 状态机本身 (vstream_h264.c) 保持 SDK-free, 不打印。 */
static void h264_stall_event_poll(struct parse_info *parse_info)
{
    vstream_h264_rx_t *rx = &parse_info->h264_rx;

    if (rx->stalled && !s_h264_prev_stalled) {
        log_info("[H264RX] stall: last seq=%u gop=%u lost=%u",
                 rx->last_delivered_seq, rx->last_gop, rx->lost_events);
    } else if (!rx->stalled && s_h264_prev_stalled) {
        log_info("[H264RX] resume: seq=%u gop=%u resumed=%u dropped=%u",
                 rx->last_delivered_seq, rx->last_gop, rx->resumed_events,
                 rx->dropped_frames);
    }
    s_h264_prev_stalled = rx->stalled;
}
#endif

#if KWT_USE_H264 && (KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR)
extern u32 timer_get_ms(void);

#define VSTREAM_H264_RX_STAT_INTERVAL_MS  5000u

/* 丢帧后请求对端立即编码一个 IDR。状态机 (vstream_h264.c) 决定"该不该发",
 * 这里只负责入队以及成功/失败记账。仅在 VIDEO 已订阅(解码器存在)时调用。 */
static void h264_idr_request_poll(struct parse_info *parse_info, u32 now)
{
    static u32 last_stat_ms;
    vstream_h264_rx_t *rx = &parse_info->h264_rx;

    if (vstream_h264_rx_idr_request_due(rx, now)) {
        u32 seq = rx->last_delivered_seq;
        u16 gop = rx->last_gop;

        if (vstream_idr_request_send(seq, gop) == 0) {
            vstream_h264_rx_idr_request_sent(rx, now);
            log_info("[H264RX] idr_req #%u seq=%u gop=%u",
                     rx->idr_req_count, seq, gop);
        } else {
            /* CMD 单槽被占/发送端未开: 不消耗退避档位, 300ms 后重试。 */
            vstream_h264_rx_idr_request_failed(rx, now);
        }
    }

    /* 这组计数器此前从不打印; 恢复时延要靠 lost/resumed/idr 对比。 */
    if ((u32)(now - last_stat_ms) >= VSTREAM_H264_RX_STAT_INTERVAL_MS) {
        log_info("[H264RX] lost=%u resumed=%u dropped=%u broken=%u idr=%u fail=%u",
                 rx->lost_events, rx->resumed_events, rx->dropped_frames,
                 rx->broken_frames, rx->idr_req_sent, rx->idr_req_fail);
        last_stat_ms = now;
    }
}
#endif

static void stream_recv_task(void *priv)
{
    struct lbuf_data_head *head;
    int msg[32];
    int ret;

    (void)priv;   /* 任务只经静态 g_rx 访问接收端 */

    for (;;) {
        ret = os_taskq_pend(NULL, msg, ARRAY_SIZE(msg));
        if (os_task_del_req(OS_TASK_SELF) == OS_TASK_DEL_REQ) {
            log_info("%s: del!", __func__);
            /* del_res 之前把暂存 ring 排空, 之后自己就不再被调度.
             * hdl 在 join 完成前一直有效 (close 在 join 之后才 free). */
            ASSERT(g_rx.hdl);
            while ((head = lbuf_pop(g_rx.hdl->recv_lbuf_handle, BIT(0))) != NULL) {
                lbuf_free(head);
            }
            os_task_del_res(OS_TASK_SELF);
        }

        if (ret != OS_TASKQ) {
            continue;
        }

        switch (msg[0]) {
        case VSTREAM_MSG_RECV:
            ASSERT(g_rx.hdl);
            head = lbuf_pop(g_rx.hdl->recv_lbuf_handle, BIT(0));
            if (!head) {
                break;
            }
            parse_data_enqueue(head->data, head->len);
            lbuf_free(head);
#if KWT_USE_H264
            /* 未订阅 VIDEO 时组包状态机仍在跑, 不能在没有解码器时打印/请求。 */
            if (g_rx.dev && (g_rx.active_mask & VSTREAM_RX_MASK_VIDEO)) {
                h264_stall_event_poll(&g_rx.dev->parse_info);
#if KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR
                h264_idr_request_poll(&g_rx.dev->parse_info, timer_get_ms());
#endif
            }
#endif
            break;
        case VSTREAM_MSG_TOKEN:
            /* msg[1]=op, msg[2]=mask, msg[3]=该 token 自己的请求 epoch */
            if (msg[1] == VSTREAM_RX_OP_SUB || msg[1] == VSTREAM_RX_OP_UNSUB) {
                vstream_seq_token(msg[1], (u16)msg[2], (u32)msg[3]);
            } else {
                log_error("%s: bad token op:%d\n", __func__, msg[1]);
            }
            break;
        default:
            break;
        }
    }
}

void vstream_spp_rx_handler(u8 *buf, u16 len)
{
    /* SPP 收包统计: 1s 打印一次, 用于区分"对端没发/传输断"与"本地解析卡住" */
    extern u32 timer_get_ms(void);
    static u32 rx_pkt_cnt = 0;
    static u32 rx_byte_cnt = 0;
    static u32 rx_dump_ms = 0;
    static u32 rx_post_drop = 0;
    struct vstream_recv_hdl *hdl;
    struct lbuf_data_head *head;
    int ret;
    u32 now;

    /* 状态判断与 rx_inflight++ 必须原子: close 关掉 armed 后在临界区里等它归零.
     * btstack 与 vstream_recv_task 同在 core 0, 临界区即可串行化两者. */
    OS_ENTER_CRITICAL();
    if (!g_rx.armed || !g_rx.hdl) {
        OS_EXIT_CRITICAL();
        return;
    }
    g_rx.rx_inflight++;
    hdl = g_rx.hdl;
    OS_EXIT_CRITICAL();

    ASSERT(len <= STREAM_RECV_BUF_SIZE);

    now = timer_get_ms();
    rx_pkt_cnt++;
    rx_byte_cnt += len;
    if (now - rx_dump_ms >= 1000) {
        log_info("%s: rx: %u pkts/s, %u B/s\n", __func__, rx_pkt_cnt, rx_byte_cnt);
        rx_pkt_cnt = 0;
        rx_byte_cnt = 0;
        rx_dump_ms = now;
    }

    head = lbuf_alloc(hdl->recv_lbuf_handle, STREAM_RECV_BUF_SIZE);
    if (!head) {
        int max = lbuf_free_space(hdl->recv_lbuf_handle);
        int total = lbuf_remain_space(hdl->recv_lbuf_handle);
        log_error("%s: get buf error(len:%d max:%d total:%d)\n", __func__, len, max, total);
    } else {
        head->len = len;
        memcpy(head->data, buf, len);
        lbuf_push(head, BIT(0));
        log_debug("%s: succ(len:%d)\n", __func__, len);
    }

    /* 投递失败是协议状况, 不是静默丢弃: 计数并打印 (节点留在 ring 里由 close 排空) */
    ret = os_taskq_post_type(STREAM_RECV_TASK_NAME, VSTREAM_MSG_RECV, 0, NULL);
    if (ret) {
        rx_post_drop++;
        log_error("%s: post recv msg err:%d, drop cnt:%u\n", __func__, ret, rx_post_drop);
    }

    OS_ENTER_CRITICAL();
    g_rx.rx_inflight--;
    OS_EXIT_CRITICAL();
}

void vstream_recv_deal_cb(int type)
{
    extern int vstream_cmd_recv(u8 * data, int len);
    extern int vstream_file_save(u8 * data, int len);
    u8 *data = NULL;
    int data_len = 0;

    if (type != CMD_FRAME && type != FILE_FRAME) {
        log_error("%s: type:%d\n", __func__, type);
        return;
    }

    if (vstream_recv_acquire_frame(0, &data, &data_len, type) < 0 || !data) {
        log_error("%s: acquire %s frame failed\n", __func__, type == CMD_FRAME ? "cmd" : "file");
        return;
    }

    if (type == CMD_FRAME) {
        vstream_cmd_recv(data, data_len);
    } else {
        vstream_file_save(data, data_len);
    }
    video_stream_recv_release_frame(data);
}

void vstream_recv_deal(int type)
{
    u8 *deal_task;
    int msg[3];
    int ret;

    /* open 时作为构造参数固定下来; 落到 app_core 只作为字段为空的兜底 */
    deal_task = g_rx.hdl->recv_cmd_deal_task;
    if (!deal_task) {
        deal_task = (u8 *)"app_core";
    }
    msg[0] = (int)vstream_recv_deal_cb;
    msg[1] = 1;
    msg[2] = type;

    ret = os_taskq_post_type((const char *)deal_task, Q_CALLBACK, 3, msg);
    if (ret) {
        log_error("%s: post %s err:%d (type:%d)\n", __func__, deal_task, ret, type);
    }
}

static int parse_data_enqueue(u8 *buf, int len)
{
    struct stream_dev *dev = g_rx.dev;
    PACKET_TYPE type;
    int ret;

    /* 解析路径不再分配任何东西: stream_dev 在 open 时已建好 */
    ASSERT(dev);

    ret = parse_recv_data(buf, len, dev);
    if (ret) {
        log_error("%s: parse recv packet err:%d\n", __func__, ret);
        return -1;
    }

    type = dev->parse_info.packet_type;
    if (type == CONTINUE_PARSE_TYPE_PACKET) {
        /* 半帧, 继续等待后续分片 */
        return 0;
    }
    if (type != VIDEO_TYPE_PACKET && type != AUDIO_TYPE_PACKET &&
        type != CMD_TYPE_PACKET && type != FILE_TYPE_PACKET) {
        log_error("%s: unknown packet type:%d\n", __func__, type);
        return -1;
    }

    ret = stream_dev_packet_enqueue(dev, dev->parse_info.data_buf, dev->parse_info.data_len, type);
    if (ret) {
        log_error("%s: packet enqueue err:%d\n", __func__, ret);
        return -1;
    }

    log_debug("%s: succ!", __func__);
    return 0;
}

static int stream_dev_packet_enqueue(struct stream_dev *dev, u8 *buf, int len, PACKET_TYPE type)
{
    int frame_type = packet_type_to_frame_type(type);
    int ret;

    if (frame_type < 0) {
        log_error("%s: unknown packet type:%d\n", __func__, type);
        return -1;
    }

    /* 时钟同步 CMD 帧只在接收端消费(请求帧还会就地回 REPLY), 不入队也不下发业务层。 */
    if (type == CMD_TYPE_PACKET && vstream_time_sync_on_frame(buf, len)) {
        return 0;
    }
#if KWT_USE_H264 && (KWT_H264_FLOWCONTROL == KWT_H264_FORCE_IDR)
    /* 对端丢帧后的强制 IDR 请求: 同上, 就地在接收任务里消费。 */
    if (type == CMD_TYPE_PACKET && vstream_idr_request_on_frame(buf, len)) {
        return 0;
    }
#endif

    /* 按类型的生产者门控: 消费者没订阅就不入队. 置位/清位只发生在
     * vstream_recv_task 里(与这里同一个任务), 因此无需加锁且全序. */
    if (!(g_rx.active_mask & BIT(frame_type))) {
#if KWT_USE_H264
        if (frame_type == VIDEO_FRAME) {
            /* H264: 完整帧被丢弃 = 解码器少了一帧参考, 停到下一个 I;
             * 若帧还在队列节点里, 一并释放。 */
            parse_info_pending_abort(&dev->parse_info);
        }
#endif
        return 0;
    }

    if (frame_type == VIDEO_FRAME) {
        vstream_video_stat_receive(dev->parse_info.frame_seq,
                                   dev->parse_info.frame_enc_ts);
    }
    ret = vstream_dev_queue_push(dev, frame_type, buf, len);
    if (ret) {
        log_error("%s: push err:%d\n", __func__, ret);
#if KWT_USE_H264
        if (frame_type == VIDEO_FRAME) {
            parse_info_pending_abort(&dev->parse_info);
        }
#endif
        return ret;
    }

#if KWT_USE_H264
    if (frame_type == VIDEO_FRAME) {
        /* 只有真正交到消费者队列才更新"已交付序号"; I 帧在这里解除 stalled。 */
        vstream_h264_rx_frame_commit(&dev->parse_info.h264_rx);
    }
#endif

    if (type == AUDIO_TYPE_PACKET) {
        extern void kid_audio_dec_resume(void);
        kid_audio_dec_resume(); // 收数后激活解码
    } else if (type == CMD_TYPE_PACKET || type == FILE_TYPE_PACKET) {
        vstream_recv_deal(frame_type);
    }
    return 0;
}

#if KWT_USE_H264
/* H264 视频帧的组包节点: 首分片从 VIDEO 队列分配, 后续分片直接写它。
 * 释放节点但不动状态机 (状态机已自行开始新帧时使用)。 */
static void parse_info_pending_free(struct parse_info *parse_info)
{
    if (parse_info->pending) {
        lbuf_free(parse_info->pending);
        parse_info->pending = NULL;
        parse_info->pending_frm_sz = 0;
    }
}

/* 帧作废: 释放半成品节点并让状态机停到下一个 I 帧。 */
static void parse_info_pending_abort(struct parse_info *parse_info)
{
    parse_info_pending_free(parse_info);
    vstream_h264_rx_frame_abort(&parse_info->h264_rx);
}
#endif

static int vstream_dev_queue_push(struct stream_dev *dev, int type, u8 *buf, int len)
{
    struct lbuff_head *hd;
    struct lbuf_data_head *head;

    if (type < 0 || type >= FRAME_TYPE_MAX) {
        log_error("%s: invalid queue type:%d\n", __func__, type);
        return -1;
    }
    hd = dev->queues[type];
    ASSERT(hd);   /* 四个队列在 open 时全部建好 */

#if KWT_USE_H264
    /* H264: 分片已由 parse_recv_data 直接写进这个节点的 data[], 这里只提交,
     * 不再分配第二个节点、也不再 memcpy。len/seq/enc_ts 在帧完成时已写好。 */
    if (type == VIDEO_FRAME && dev->parse_info.pending) {
        head = dev->parse_info.pending;
        dev->parse_info.pending = NULL;
    } else
#endif
    {
        head = lbuf_alloc(hd, len);
        if (!head) {
            log_error("%s: queue is full, drop frame\n", __func__);
            return -1;
        }

        head->len = len;
        head->seq = (type == VIDEO_FRAME) ? dev->parse_info.frame_seq : 0;
        head->enc_ts = (type == VIDEO_FRAME) ? dev->parse_info.frame_enc_ts : 0;
        memcpy(head->data, buf, len);
    }

#if VSTREAM_DATA_CRC_CHECK_EN
    int crc16 = CRC16(head->data, head->len);
    log_debug("%s: head:0x%x crc16:0x%x", __func__, (u32)head, crc16);
#endif
    lbuf_push(head, BIT(0));

    return 0;
}

/* ----------------------------------------------------------------------------
 * 订阅/退订: 由 recv 任务(唯一的 active_mask 写者)执行, 完成后回 ack.
 * 退订的 ack 即是"不会再有该类型的帧进入队列"的证明; 此时消费者对象仍须存活.
 * epoch 随 token 一起投递并原样回带, 因此一次超时请求的迟到 ack 只能确认它
 * 自己那一次的 epoch, 无法满足后续请求.
 * -------------------------------------------------------------------------- */
static void vstream_seq_token(int op, u16 mask, u32 epoch)
{
    int type;

    switch (op) {
    case VSTREAM_RX_OP_SUB:
        g_rx.active_mask |= mask;
#if KWT_USE_H264
        if (mask & VSTREAM_RX_MASK_VIDEO) {
            /* 新视频会话: 从"等待第一个 I 帧"开始, 不继承上一会话状态。 */
            parse_info_pending_free(&g_rx.dev->parse_info);
            vstream_h264_rx_reset(&g_rx.dev->parse_info.h264_rx);
            h264_stall_event_reset();
            h264_stall_event_reset();
        }
#endif
        log_info("%s: sub mask:0x%x -> 0x%x\n", __func__, mask, g_rx.active_mask);
        break;
    case VSTREAM_RX_OP_UNSUB:
        g_rx.active_mask &= ~mask;
        for (type = 0; type < FRAME_TYPE_MAX; type++) {
            if (mask & BIT(type)) {
                stream_dev_queue_drain(g_rx.dev->queues[type]);
            }
        }
#if KWT_USE_H264
        if (mask & VSTREAM_RX_MASK_VIDEO) {
            /* 视频会话结束: 半帧节点必须先释放, H264 丢帧/停流状态与序号
             * 一并归零, 下一会话从新发送端的 video_seq=0 重新开始。 */
            parse_info_pending_free(&g_rx.dev->parse_info);
            vstream_h264_rx_reset(&g_rx.dev->parse_info.h264_rx);
            h264_stall_event_reset();
        }
#endif
        if (g_rx.active_mask == VSTREAM_RX_MASK_ALWAYS) {
            /* 会话结束: 复位共享的组包/序号状态, 避免半帧残留被下一会话误解码 */
            g_rx.dev->parse_info.old_frame_seq = 0;
            g_rx.dev->parse_info.total_payload_len = 0;
            g_rx.dev->parse_info.data_len = 0;
            g_rx.dev->parse_info.frame_seq = 0;
            g_rx.dev->parse_info.frame_enc_ts = 0;
        }
        log_info("%s: unsub mask:0x%x -> 0x%x\n", __func__, mask, g_rx.active_mask);
        break;
    default:
        /* 非法 token 不 ack: 否则会冒充某个请求的完成 */
        log_error("%s: bad op:%d\n", __func__, op);
        return;
    }

    /* 只回带 token 自己的 epoch, 绝不读全局 req_epoch (那是"当前最新请求") */
    g_rx.ack_epoch = epoch;
    os_sem_post(&g_rx.ctl_ack);
}

/* 投递一次 token 并等待它的 ack (有界); 调用者须保证 recv 任务存在 */
static int vstream_rx_token(int op, u32 mask)
{
    int msg[3];
    u32 epoch;
    int ret;
    int i;

    epoch = ++g_rx.req_epoch;
    msg[0] = op;
    msg[1] = (int)mask;
    msg[2] = (int)epoch;   /* epoch 必须随 token 走, 不能由 ack 侧再读全局 */

    ret = os_taskq_post_type(STREAM_RECV_TASK_NAME, VSTREAM_MSG_TOKEN, 3, msg);
    if (ret) {
        log_error("%s: token op:%d post err:%d\n", __func__, op, ret);
        return -1;
    }

    /* 有界等待 (3 x VSTREAM_RX_ACK_TICKS). epoch 不匹配的迟到 ack 只消耗信号量
     * 计数, 不占用等待预算: 它既不能满足本次请求, 也不会让本次请求提前失败. */
    for (i = 0; i < 3;) {
        ret = os_sem_pend(&g_rx.ctl_ack, VSTREAM_RX_ACK_TICKS);
        if (g_rx.ack_epoch == epoch) {
            return 0;
        }
        if (ret) {
            i++;
        }
    }
    log_error("%s: token op:%d mask:0x%x epoch:%u ack timeout (ack_epoch:%u)\n",
              __func__, op, mask, epoch, g_rx.ack_epoch);
    return -1;
}

static int vstream_rx_ctl_request(int op, u32 mask)
{
    if (g_rx.state != VSTREAM_RX_READY) {
        if (op == VSTREAM_RX_OP_UNSUB) {
            if (g_rx.state == VSTREAM_RX_FAULT) {
                /* FAULT 时 recv 任务可能仍然存活: 退订无法被证明已完成,
                 * 不能向调用者声称"不会再有帧入队" */
                log_error("%s: receiver FAULT, unsubscribe unverified\n", __func__);
                return -1;
            }
            /* CLOSED/CLOSING: 没有生产者可停, 退订视作已完成 */
            return 0;
        }
        log_error("%s: state:%d, refuse to subscribe\n", __func__, g_rx.state);
        return -1;
    }
    return vstream_rx_token(op, mask);
}

int vstream_recv_subscribe(u32 frame_mask)
{
    return vstream_rx_ctl_request(VSTREAM_RX_OP_SUB, frame_mask);
}

int vstream_recv_unsubscribe(u32 frame_mask)
{
    return vstream_rx_ctl_request(VSTREAM_RX_OP_UNSUB, frame_mask);
}

static int parse_recv_data(u8 *recv_buf, int recv_len, struct stream_dev *dev)
{
    u32 position = 0;
    const u32 common_head_size = sizeof(struct frm_head);
    struct parse_info *parse_info;

    if (!recv_buf || !dev) {
        return -1;
    }
    parse_info = &dev->parse_info;

    do {
        struct frm_head *head_info;
#if KWT_USE_H264
        struct h264_frm_head *h264_head = NULL;
#endif
        u32 frame_head_size = common_head_size;
        u32 limit;
        u8 frame_type;
        PACKET_TYPE packet_type;
        int complete;
        int copy_frag = 1;

        /* 每个分片都要重新校验长度: 一个 rx 缓冲区可能带多个 [header+payload],
         * 尾部不足一个帧头时不能在帧头上越界读取。 */
        if (recv_len < (int)common_head_size) {
            log_error("%s: remain recv_len %d too short\n", __func__, recv_len);
            return -1;
        }

        /* 先读 type 字节 (h264_frm_head 与 frm_head 的 type 都在 offset 0),
         * 再按类型选择帧头长度。 */
        frame_type = (*(u8 *)(recv_buf + position)) & ~VSTREAM_FAST_PLAY_MAKER;
        frame_type &= ~VSTREAM_LAST_FREG_MAKER;

        if (frame_type == VSTREAM_JPEG_TYPE_VIDEO) {
            frame_head_size = sizeof(struct jpeg_frm_head);
        }
#if KWT_USE_H264
        if (frame_type == VSTREAM_H264_TYPE_VIDEO) {
            frame_head_size = sizeof(struct h264_frm_head);
        }
#endif
        if ((u32)recv_len < frame_head_size) {
            log_error("%s: recv_len %d < head %u\n", __func__, recv_len, frame_head_size);
            return -1;
        }

        head_info = (struct frm_head *)(recv_buf + position);
#if KWT_USE_H264
        if (frame_type == VSTREAM_H264_TYPE_VIDEO) {
            h264_head = (struct h264_frm_head *)head_info;
        }
#endif

        packet_type = frame_type_to_packet_type(frame_type);
        if (packet_type == UNKNOW_TYPE_PACKET) {
            log_error("%s: recv type err:%d\n", __func__, head_info->type);
            parse_info->packet_type = UNKNOW_TYPE_PACKET;
            return 0;
        }

        /* H264 视频帧仍以 STREAM_PARSE_BUF_SIZE 为上限; 解析缓冲只服务
         * 音频/CMD/FILE (H264 构建下为 STREAM_PARSE_BUF_SIZE_ACTIVE = 640B)。 */
        limit =
#if KWT_USE_H264
            h264_head ? (u32)STREAM_PARSE_BUF_SIZE :
#endif
            (u32)STREAM_PARSE_BUF_SIZE_ACTIVE;
        if (head_info->frm_sz > limit) {
            log_error("%s: frame size too large:%d\n", __func__, head_info->frm_sz);
#if KWT_USE_H264
            if (h264_head) {
                parse_info_pending_abort(parse_info);
            }
#endif
            return -1;
        }

        recv_len = recv_len - (int)(frame_head_size + head_info->payload_size);
        if (recv_len < 0) {
            log_error("%s: remain recv_len err:%d\n", __func__, recv_len);
            return -1;
        }

        /* 非 H264 路径保持原有"seq 前进或 offset==0 即新帧"的重组规则;
         * H264 视频帧由 vstream_h264_rx_* 状态机跟踪帧边界。 */
        if (
#if KWT_USE_H264
            !h264_head &&
#endif
            (head_info->seq > parse_info->old_frame_seq || head_info->offset == 0)) {
            parse_info->old_frame_seq = head_info->seq;
            parse_info->total_payload_len = 0;
        }

        /* head_info->offset 是线上原始 u32, 未校验过; 越界(或 32 位回绕)会让
         * 写入覆盖组包缓冲之外的内存。用减法形式比较, 避免 offset + payload_size
         * 自身溢出后绕回小值绕过检查。H264 以 pending 节点的容量(首分片 frm_sz)
         * 为界: 后续分片改用更小的 frm_sz 也不能缩容, 改大则在下面按常量校验拒绝。 */
#if KWT_USE_H264
        if (h264_head) {
            limit = parse_info->pending ? parse_info->pending_frm_sz
                    : head_info->frm_sz;
        } else
#endif
        {
            limit = STREAM_PARSE_BUF_SIZE_ACTIVE;
        }
        if ((u32)head_info->offset >= limit ||
            head_info->payload_size > limit - (u32)head_info->offset) {
            log_error("%s: reassembly offset out of bounds: offset=%u payload=%u\n",
                      __func__, head_info->offset, head_info->payload_size);
#if KWT_USE_H264
            if (h264_head) {
                parse_info_pending_abort(parse_info);
            }
#endif
            return -1;
        }

#if KWT_USE_H264
        if (h264_head) {
            copy_frag = vstream_h264_rx_fragment(&parse_info->h264_rx,
                                                 h264_head->video_seq,
                                                 h264_head->gop,
                                                 (h264_head->res & VSTREAM_H264_I_FRAME_MAKER) ? 1 : 0,
                                                 head_info->offset,
                                                 head_info->payload_size,
                                                 head_info->frm_sz);
        }
#endif

        if (copy_frag) {
#if VSTREAM_DATA_CRC_CHECK_EN
            u16 block_crc = CRC16((recv_buf + position) + frame_head_size,
                                  head_info->payload_size);
            if (block_crc != head_info->block_crc) {
                log_error("%s: block crc:0x%x != 0x%x\n", __func__, block_crc, head_info->block_crc);
#if KWT_USE_H264
                if (h264_head) {
                    parse_info_pending_abort(parse_info);
                    /* H264: 坏分片只毁掉这一帧, 继续解析同一 rx 缓冲区里
                     * 后续分片 (SPP 可能合并投递), 不要把整包丢掉。 */
                    position += (frame_head_size + head_info->payload_size);
                    continue;
                }
#endif
                return -1;
            }
#endif
#if KWT_USE_H264
            if (h264_head) {
                if (head_info->offset == 0) {
                    /* 新帧首分片: 状态机可能已放弃上一帧并开始本帧, 旧节点直接释放。 */
                    parse_info_pending_free(parse_info);
                    parse_info->pending = lbuf_alloc(dev->queues[VIDEO_FRAME],
                                                     head_info->frm_sz);
                    if (!parse_info->pending) {
                        log_error("%s: video queue full, drop frame\n", __func__);
                        vstream_h264_rx_frame_abort(&parse_info->h264_rx);
                        return -1;
                    }
                    parse_info->pending_frm_sz = head_info->frm_sz;
                } else if (!parse_info->pending ||
                           head_info->frm_sz != parse_info->pending_frm_sz) {
                    /* 分片 frm_sz 与首分片不一致 (或节点已丢): 整帧作废,
                     * 不能按本分片自己声明的 frm_sz 重新计算容量。 */
                    log_error("%s: frm_sz changed %u != %u\n", __func__,
                              head_info->frm_sz,
                              parse_info->pending ? parse_info->pending_frm_sz : 0);
                    parse_info_pending_abort(parse_info);
                    position += (frame_head_size + head_info->payload_size);
                    continue;
                }
                memcpy(parse_info->pending->data + head_info->offset,
                       (recv_buf + position) + frame_head_size,
                       head_info->payload_size);
            } else
#endif
            {
                memcpy(parse_info->data_buf + head_info->offset,
                       (recv_buf + position) + frame_head_size,
                       head_info->payload_size);
            }
        }
#if KWT_USE_H264
        else if (h264_head) {
            /* 状态机拒绝本分片: 本帧无法组包, 释放半成品节点, 等下一个 I 帧。 */
            parse_info_pending_abort(parse_info);
        }
#endif

        parse_info->total_payload_len += head_info->payload_size;

        /* 接收到完整一帧 */
#if KWT_USE_H264
        if (h264_head) {
            /* H264 用 offset 算术判断帧尾, 不用累计字节数: 累计数无法发现
             * 分片空洞/重叠。 */
            complete = ((u32)head_info->offset + head_info->payload_size == head_info->frm_sz);
        } else
#endif
        {
            complete = (parse_info->total_payload_len == head_info->frm_sz);
        }

        /* copy_frag==0 的 H264 分片已作废, 不再参与"帧完成"判定。 */
        if (complete
#if KWT_USE_H264
            && (!h264_head || copy_frag)
#endif
           ) {
            log_info("%s: frame complete: seq=%u frm_sz=%u type=%d\n",
                     __func__, head_info->seq, head_info->frm_sz, frame_type);
            parse_info->frame_seq = head_info->seq;
            parse_info->frame_enc_ts = 0;
            if (frame_type == VSTREAM_JPEG_TYPE_VIDEO) {
                parse_info->frame_enc_ts = ((struct jpeg_frm_head *)head_info)->enc_ts;
            }
#if KWT_USE_H264
            else if (h264_head) {
                parse_info->frame_seq = h264_head->video_seq;
                parse_info->frame_enc_ts = h264_head->enc_ts;
            }
#endif
            parse_info->data_len = (int)head_info->frm_sz;
            parse_info->total_payload_len = 0;

#if KWT_USE_H264
            if (h264_head) {
                if (!parse_info->pending) {
                    /* 不应发生: 状态机判定完整却没有组包节点 */
                    log_error("%s: complete without pending node\n", __func__);
                    vstream_h264_rx_frame_abort(&parse_info->h264_rx);
                    parse_info->packet_type = CONTINUE_PARSE_TYPE_PACKET;
                    return 0;
                }
                if (!vstream_h264_rx_frame_complete(&parse_info->h264_rx)) {
                    /* 状态机判定本帧损坏 (分片空洞/重叠/正在停流): 整帧丢弃,
                     * 不交付解码器; 下一个 I 帧到达后自动恢复。 */
                    parse_info_pending_abort(parse_info);
                    parse_info->packet_type = CONTINUE_PARSE_TYPE_PACKET;
                    return 0;
                }
            }
#endif

#if VSTREAM_DATA_CRC_CHECK_EN
            u8 *frame_data = parse_info->data_buf;
#if KWT_USE_H264
            if (h264_head) {
                frame_data = parse_info->pending->data;
            }
#endif
            int crc16 = CRC16(frame_data, parse_info->data_len);
            if (crc16 != head_info->crc16) {
                log_error("%s: frame crc:0x%x != 0x%x\n", __func__, crc16, head_info->crc16);
                vsteam_frame_head_dump(head_info, __func__, __LINE__);
#if KWT_USE_H264
                if (h264_head) {
                    parse_info_pending_abort(parse_info);
                    parse_info->packet_type = CONTINUE_PARSE_TYPE_PACKET;
                    return 0;
                }
#endif
                return -1;
            }
#endif
#if KWT_USE_H264
            if (h264_head) {
                /* 帧已在队列节点里组好: 写完成元数据, 由 enqueue 路径直接提交,
                 * 不再做第二次 memcpy。 */
                parse_info->pending->len = (int)head_info->frm_sz;
                parse_info->pending->seq = h264_head->video_seq;
                parse_info->pending->enc_ts = h264_head->enc_ts;
            }
#endif
            parse_info->packet_type = packet_type;
            return 0;
        }

        position += (frame_head_size + head_info->payload_size);
    } while (recv_len > 0);

    parse_info->packet_type = CONTINUE_PARSE_TYPE_PACKET;
    return 0;
}

#endif /*#if TCFG_VSTREAM_TRANSFER*/
