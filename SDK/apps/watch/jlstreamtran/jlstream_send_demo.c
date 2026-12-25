/**
 * @file    jlstream_send_demo.c
 * @brief   0x37 流媒体 Pull 模式发送端 (DEVICE → APP 实时图传)
 *
 * 链路:
 *   摄像头 (VI → VPSS → VENC/JPEG)
 *        └─ app_camera_stream_media 回调
 *              └─ 帧槽位 (一帧在发 + 一帧待发，待发槽被新帧覆盖)
 *                    └─ 发送任务 → jlstm_tx_data() → RCSP 0x37 (SPP/BLE)
 *
 * 发送节奏:
 *   带宽远低于摄像头帧率，发送端不做限速，一帧完整发完后再取下一帧。
 *   发送期间摄像头继续出帧，只保留最新的一帧待发（覆盖旧的待发帧），
 *   因此实际帧率由链路带宽决定，但发出去的永远是最新画面。
 *
 * 控制:
 *   APP 发起 Start(0x01, dir=0, type=0x02 Camera) → 本模块打开摄像头并起流
 *   APP 发起 Stop(0x02) / RCSP 断链         → 停止出流并释放摄像头
 *
 * 说明:
 *   - 与 jlstream_recv_demo.c 的 Push(dir=1) 方向互不干扰，两者各自注册回调。
 *   - 摄像头一帧就是完整 JPEG，按协议 data_type=0x03 (含头+数据) 发送。
 */

#include "system/includes.h"
#include "app_config.h"
#include "stream_media.h"
#include "rcsp_manage.h"
#include "crc.h"

#define LOG_TAG_CONST       JLSTM_SEND
#define LOG_TAG             "[JLSTM SEND]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

#if (defined(TCFG_RCSP_STREAM_MEDIA_EN) && TCFG_RCSP_STREAM_MEDIA_EN) && \
    TCFG_VIDEO0_ENABLE && (TCFG_CAMERA_SPI_ENABLE || TCFG_CAMERA_DVP_ENABLE)

#include "app_camera_mpi.h"

#define JLSTM_SEND_CAM_ID           0
#define JLSTM_SEND_CAM_NUMBER       1
#define JLSTM_SEND_CAM_WIDTH        320
#define JLSTM_SEND_CAM_HEIGHT       240
#define JLSTM_SEND_CAM_FPS          15
#define JLSTM_SEND_CAM_QUALITY      40
#define JLSTM_SEND_STREAM_BUF_SIZE  (64 * 1024)

/* 帧槽位: 一个给发送任务用，另一个缓存最新的一帧。
 * 发送一帧的时间远大于采集间隔，待发槽会被新帧覆盖，保证发的是最新画面。
 * 320x240@q40 的 JPEG 约 8~15KB，24KB 留足余量。 */
#define JLSTM_SEND_SLOT_NUM         2
#define JLSTM_SEND_SLOT_SIZE        (24 * 1024)

/* 传感器型号跟随摄像头接口: SPI 与 DVP 用的不是同一颗,
 * 不能用 TCFG_VIDEO_SENSOR_NAME(板上固定为 DVP 的 NT99141)。
 * 选择逻辑与 ui_action_camera.c 保持一致。 */
#if TCFG_CAMERA_SPI_ENABLE
#define JLSTM_SEND_SENSOR_NAME      "GC0310"
#else
#define JLSTM_SEND_SENSOR_NAME      "NT99141"
#endif

enum {
    Q_JLSTM_SEND_TASK_KILL = (Q_USER + 130),
    Q_JLSTM_SEND_TASK_START,
    Q_JLSTM_SEND_TASK_STOP,
};

enum {
    JLSTM_SEND_STATE_IDLE = 0,
    JLSTM_SEND_STATE_STREAMING,
    JLSTM_SEND_STATE_STOPPING,
};

struct jlstm_send_slot {
    u8 *buf;
    u32 len;
    u32 stamp;              /* 采集序号，发送任务总是取最新的一帧 */
    volatile u8 ready;      /* 摄像头已填好，等待发送 */
    volatile u8 sending;    /* 发送任务正在使用 */
};

struct jlstm_send_handle {
    char task_name[32];
    OS_SEM frame_sem;
    OS_MUTEX frame_lock;
    u8 lock_inited;

    struct jlstm_send_slot slots[JLSTM_SEND_SLOT_NUM];
    u32 frame_cnt;          /* 采集帧计数，写入槽位时递增 */

    volatile u8 state;
    u8 tx_index;
    app_camera_handle_t cam;

    u8 start_pending;
    u8 pending_index;

    u32 last_rcsp_check_ms;
};

static struct jlstm_send_handle *jlstm_send;
#define __this (jlstm_send)

/* ==================== 能力注册 ==================== */

static int jlstm_send_capability_init(void)
{
    jlstm_dev_capability_t cap;

    memset(&cap, 0, sizeof(cap));
    cap.cam_count = 1;
    cap.cams[0].number = JLSTM_SEND_CAM_NUMBER;
    cap.cams[0].codec_bitmap = BIT(0);      /* bit0: JPEG */
    cap.cams[0].max_width = JLSTM_SEND_CAM_WIDTH;
    cap.cams[0].max_height = JLSTM_SEND_CAM_HEIGHT;
    cap.cams[0].max_fps = JLSTM_SEND_CAM_FPS;

    /* 与 jlstream_recv_demo 的 local_dev 能力按字段合并，避免互相覆盖 */
    jlstm_set_device_capability(&cap);
    return 0;
}
early_initcall(jlstm_send_capability_init);

/* ==================== 帧槽位 ==================== */

static int jlstm_send_slots_alloc(void)
{
    int i;

    for (i = 0; i < JLSTM_SEND_SLOT_NUM; i++) {
        if (__this->slots[i].buf) {
            continue;
        }
        __this->slots[i].buf = (u8 *)malloc(JLSTM_SEND_SLOT_SIZE);
        if (!__this->slots[i].buf) {
            log_error("frame slot alloc fail");
            return -1;
        }
    }
    return 0;
}

static void jlstm_send_slots_reset(void)
{
    int i;

    if (!__this || !__this->lock_inited) {
        return;
    }
    os_mutex_pend(&__this->frame_lock, 0);
    for (i = 0; i < JLSTM_SEND_SLOT_NUM; i++) {
        __this->slots[i].len = 0;
        __this->slots[i].ready = 0;
        __this->slots[i].sending = 0;
    }
    os_mutex_post(&__this->frame_lock);

    /* 清掉残留计数，避免下次启动立即触发发送 */
    while (os_sem_pend(&__this->frame_sem, -1) != OS_TIMEOUT) {
    }
}

static void jlstm_send_slots_free(void)
{
    int i;

    jlstm_send_slots_reset();
    for (i = 0; i < JLSTM_SEND_SLOT_NUM; i++) {
        if (__this->slots[i].buf) {
            free(__this->slots[i].buf);
            __this->slots[i].buf = NULL;
        }
    }
}

/* 摄像头出流线程回调: 只做拷贝入槽，绝不阻塞 */
static void jlstm_send_frame_cb(const uint8_t *data, uint32_t len, void *priv)
{
    struct jlstm_send_handle *h = (struct jlstm_send_handle *)priv;
    struct jlstm_send_slot *dst = NULL;
    int i;
    u8 need_post = 0;

    if (!h || !data || !len || h->state != JLSTM_SEND_STATE_STREAMING) {
        return;
    }
    if (len > JLSTM_SEND_SLOT_SIZE) {
        log_error("frame too large: %u > %d", len, JLSTM_SEND_SLOT_SIZE);
        return;
    }

    os_mutex_pend(&h->frame_lock, 0);
    /* 1. 优先空槽 */
    for (i = 0; i < JLSTM_SEND_SLOT_NUM; i++) {
        if (h->slots[i].buf && !h->slots[i].ready && !h->slots[i].sending) {
            dst = &h->slots[i];
            need_post = 1;
            break;
        }
    }
    /* 2. 没有空槽：覆盖"待发送"的旧帧，绝不碰正在发送的槽。
     *    发送一帧的耗时远大于采集间隔，这样待发帧永远是最新画面。 */
    if (!dst) {
        for (i = 0; i < JLSTM_SEND_SLOT_NUM; i++) {
            if (h->slots[i].buf && h->slots[i].ready && !h->slots[i].sending) {
                dst = &h->slots[i];
                break;
            }
        }
    }
    if (dst) {
        dst->ready = 0;         /* 覆盖期间不能让发送端取走 */
        dst->len = len;
        dst->stamp = ++h->frame_cnt;
        memcpy(dst->buf, data, len);
        dst->ready = 1;
    }
    os_mutex_post(&h->frame_lock);

    /* 覆盖已有待发帧时信号量早已有计数，避免重复 post 导致计数膨胀 */
    if (need_post) {
        os_sem_post(&h->frame_sem);
    }
}

static int jlstm_send_one_frame(void)
{
    struct jlstm_send_slot *slot = NULL;
    u8 *data = NULL;
    u32 len = 0;
    u16 crc;
    int i;

    if (os_sem_pend(&__this->frame_sem, -1) != OS_NO_ERR) {
        return 0;
    }

    os_mutex_pend(&__this->frame_lock, 0);
    for (i = 0; i < JLSTM_SEND_SLOT_NUM; i++) {
        if (!__this->slots[i].ready) {
            continue;
        }
        /* 多个待发帧时取最新的，避免发出比上一帧还旧的画面 */
        if (!slot || __this->slots[i].stamp > slot->stamp) {
            slot = &__this->slots[i];
        }
    }
    if (slot) {
        slot->ready = 0;
        slot->sending = 1;
        data = slot->buf;
        len = slot->len;
    }
    os_mutex_post(&__this->frame_lock);

    if (!slot) {
        return 0;
    }

    crc = CRC16_with_initval(data, len, 0);
    jlstm_tx_data(__this->tx_index, JLSTM_DT_HAS_HEADER | JLSTM_DT_HAS_DATA,
                  jiffies_msec(), crc, data, len);

    os_mutex_pend(&__this->frame_lock, 0);
    slot->len = 0;
    slot->sending = 0;
    os_mutex_post(&__this->frame_lock);
    return 1;
}

/* ==================== 摄像头启停（任务上下文） ==================== */

static int jlstm_send_camera_start(void)
{
    /* 固定按本机配置出图: 设备能力上报的也是这套值(App 承受能力高于设备,
     * 不需要协商)。摄像头侧会再按 sensor 实际帧率收敛一次, 配置低于 sensor
     * 帧率时由 VPSS 丢帧, 编码器只跑目标帧率。 */
    app_camera_stream_media_attr_t attr = {
        .width = JLSTM_SEND_CAM_WIDTH,
        .height = JLSTM_SEND_CAM_HEIGHT,
        .fps = JLSTM_SEND_CAM_FPS,
        .quality = JLSTM_SEND_CAM_QUALITY,
        .stream_buf_size = JLSTM_SEND_STREAM_BUF_SIZE,
    };

    if (app_camera_open(JLSTM_SEND_CAM_ID, JLSTM_SEND_SENSOR_NAME,
                        &__this->cam) != APP_CAMERA_OK) {
        log_error("camera open fail");
        __this->cam = NULL;
        return -1;
    }

    if (app_camera_stream_media_start(__this->cam, &attr,
                                      jlstm_send_frame_cb, __this) != APP_CAMERA_OK) {
        log_error("camera jpeg stream start fail");
        app_camera_close(&__this->cam);
        return -1;
    }

    log_info("camera stream start: req %ux%u@%ufps, actual fps=%u",
             attr.width, attr.height, attr.fps,
             app_camera_stream_media_get_fps(__this->cam));

    return 0;
}

static void jlstm_send_camera_stop(void)
{
    if (!__this->cam) {
        return;
    }
    app_camera_stream_media_stop(__this->cam);
    app_camera_close(&__this->cam);
    __this->cam = NULL;
}

static void jlstm_send_do_start(void)
{
    if (__this->cam) {
        return;
    }
    if (jlstm_send_slots_alloc() != 0) {
        __this->state = JLSTM_SEND_STATE_IDLE;
        __this->tx_index = 0xff;
        return;
    }
    log_info("start camera stream, index=%d", __this->tx_index);
    if (jlstm_send_camera_start() != 0) {
        jlstm_send_slots_free();
        __this->state = JLSTM_SEND_STATE_IDLE;
        __this->tx_index = 0xff;
        log_error("start camera stream fail");
    }
}

static void jlstm_send_do_stop(void)
{
    log_info("stop camera stream");
    jlstm_send_camera_stop();
    jlstm_send_slots_free();
    __this->state = JLSTM_SEND_STATE_IDLE;
    __this->tx_index = 0xff;

    /* 停止期间又收到 Start：这里补启动，避免 APP 直接重启失败 */
    if (__this->start_pending) {
        __this->start_pending = 0;
        __this->tx_index = __this->pending_index;
        __this->state = JLSTM_SEND_STATE_STREAMING;
        jlstm_send_do_start();
    }
}

/* ==================== 发送任务 ==================== */

static void jlstm_send_task(void *priv)
{
    int msg[8];

    log_info("[TASK] jlstm send task started");

    while (1) {
        if (os_taskq_accept(ARRAY_SIZE(msg), msg) == OS_TASKQ) {
            switch (msg[0]) {
            case Q_JLSTM_SEND_TASK_START:
                if (__this->state == JLSTM_SEND_STATE_STREAMING) {
                    jlstm_send_do_start();
                }
                break;

            case Q_JLSTM_SEND_TASK_STOP:
                if (__this->state != JLSTM_SEND_STATE_IDLE) {
                    jlstm_send_do_stop();
                }
                break;

            case Q_JLSTM_SEND_TASK_KILL:
                jlstm_send_do_stop();
                log_info("[TASK] jlstm send task exit");
                os_sem_post((OS_SEM *)msg[1]);
                os_time_dly(-1);
                return;
            }
        }

        if (__this->state == JLSTM_SEND_STATE_STREAMING) {
            if (!jlstm_send_one_frame()) {
                os_time_dly(1);
            }

            /* RCSP 断链兜底：没有 Stop 命令时主动释放摄像头 */
            if (jiffies_msec2offset(__this->last_rcsp_check_ms,
                                    jiffies_msec()) >= 1000) {
                __this->last_rcsp_check_ms = jiffies_msec();
                if (get_rcsp_connect_status() == 0) {
                    log_info("rcsp disconnected, stop stream");
                    jlstm_send_do_stop();
                }
            }
        } else {
            os_time_dly(1);
        }
    }
}

static int jlstm_send_task_init(void)
{
    if (__this) {
        return 0;
    }

    __this = (struct jlstm_send_handle *)malloc(sizeof(struct jlstm_send_handle));
    if (!__this) {
        return -1;
    }
    memset(__this, 0, sizeof(*__this));
    __this->tx_index = 0xff;

    os_sem_create(&__this->frame_sem, 0);
    os_mutex_create(&__this->frame_lock);
    __this->lock_inited = 1;

    snprintf(__this->task_name, sizeof(__this->task_name), "jlstm_send_task");
    if (os_task_create(jlstm_send_task, __this, 12, 1024, 1024, __this->task_name)) {
        log_error("jlstm send task create fail");
        os_sem_del(&__this->frame_sem, OS_DEL_ALWAYS);
        os_mutex_del(&__this->frame_lock, OS_DEL_ALWAYS);
        free(__this);
        __this = NULL;
        return -1;
    }

    return 0;
}

/* ==================== 0x37 控制命令回调 ==================== */

/**
 * @brief 0x37 控制命令响应回调
 *
 * 仅处理 Pull(dir=0) 的摄像头 Start/Stop。
 * Push(dir=1) 方向由 jlstream_recv_demo.c 注册的回调处理。
 */
static void jlstm_send_resp_cb(u8 option, u8 type, u8 index, u8 status, u8 num)
{
    u8 dir = (option >> 4) & 0x01;
    u8 base = option & 0x0F;

    switch (base) {
    case JLSTM_OPTION_START_STREAM:
        if (dir != 0 || type != JLSTM_DEV_CAMERA || status != 0x00) {
            return;
        }
        if (num != JLSTM_SEND_CAM_NUMBER) {
            log_error("unknown camera number: %d", num);
            return;
        }
        if (!__this && jlstm_send_task_init() != 0) {
            log_error("send task init fail");
            return;
        }
        if (__this->state == JLSTM_SEND_STATE_IDLE) {
            __this->tx_index = index;
            __this->state = JLSTM_SEND_STATE_STREAMING;
            __this->last_rcsp_check_ms = jiffies_msec();
            os_taskq_post_type(__this->task_name, Q_JLSTM_SEND_TASK_START, 0, NULL);
        } else if (__this->state == JLSTM_SEND_STATE_STOPPING) {
            __this->pending_index = index;
            __this->start_pending = 1;
        }
        break;

    case JLSTM_OPTION_STOP_STREAM:
        if (!__this || __this->state == JLSTM_SEND_STATE_IDLE) {
            return;
        }
        if (index != __this->tx_index) {
            return;
        }
        __this->state = JLSTM_SEND_STATE_STOPPING;
        os_taskq_post_type(__this->task_name, Q_JLSTM_SEND_TASK_STOP, 0, NULL);
        break;

    default:
        break;
    }
}

REGISTER_JLSTM_TX_RESPONSE_OPS(jlstm_send_tx_ops) = {
    .callback = jlstm_send_resp_cb,
};

#endif /* TCFG_RCSP_STREAM_MEDIA_EN && TCFG_VIDEO0_ENABLE && (TCFG_CAMERA_SPI_ENABLE || TCFG_CAMERA_DVP_ENABLE) */
