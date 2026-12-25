#include "system/includes.h"
#include "app_config.h"
#include "app_msg.h"
#include "btstack/avctp_user.h"
#include "app_ble_spp_api.h"
#include "JL_rcsp_packet.h"
#include "vstream_common.h"
#include "spp_transfer.h"
#include "kid_wt_app.h"

#define LOG_TAG             "[KWT_SPP]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"
#include "kid_mem_dbg.h"

#if TCFG_VSTREAM_TRANSFER

//蓝牙库 相关控制
unsigned int user_emitter_set_profile_judge = 0;

//蓝牙库函数声明
extern void rfcomm_change_credits_setting(u16 init_credits, u8 base);
extern void set_bt_tx_buf_max_size(int max_size);
extern int user_spp_data_packet_cache_get(bd_addr_t addr);
extern u32 get_bredr_tx_remain_size();
extern u8 get_role_type_by_addr(u8 *addr);
extern void spp_user_max_sending_packet_num_set(u8 max_num);

///---接收器还是发射器---///
#define ROLE_RECEIVER     0
#define ROLE_EMITTER      1
#define ROLE_UNACTIVE     2   //一拖二的时候不活跃设备

#define SPP_MAX_SENDING_PACKET_NUM  32  //蓝牙底层spp发送缓存

static void *spp_hdl = NULL;

#if DATA_TRANSFER_TEST
static u16 send_tid;
static u8 send_test_data[PACKAGE_SIZE];
void data_transfer_test_open(void);
void data_transfer_test_close(void);
#endif

#if PACKET_TRANS_TEST
static u16 packet_tid;
#define PACKET_TEST_PERIOD 3*1000     //spp发送最短间隔7ms
void packet_transfer_test_open(void);
void packet_transfer_test_close(void);
#endif

u8 kwt_spp_connected = 0;

static volatile u8 spp_busy_state;
static volatile unsigned long spp_busy_since_ms;   /* spp_busy_state 置位时刻, 用于检测丢失的 send-ok */

static void spp_state_callback(void *hdl, void *remote_addr, u8 state)
{
    log_info("%s: state=%u", __func__, state);

    switch (state) {
    case SPP_USER_ST_CONNECT:
        log_info("kwt spp connect#########\n");
        // 将 custom_demo_spp_hdl 绑定到连接上的设备地址，否则后续会收到所有已连接设备地址的事件和数据
        app_spp_set_filter_remote_addr(spp_hdl, remote_addr);
        kwt_spp_connected = 1;
        /* 新连接必须从干净的 TX 状态开始: spp_busy_state 只由 send-ok 或断线清除,
         * 上一条链路丢失的 wakeup 会把它永久留在 1, 导致新连接所有帧在本地被丢弃。 */
        spp_busy_state = 0;
        spp_busy_since_ms = 0;

#if TCFG_VSTREAM_TRANSFER && !DATA_TRANSFER_TEST
        {
            int msg[3] = {0};
            extern void kwt_stream_start(void);
            msg[0] = (int)kwt_stream_start;
            os_taskq_post_type("app_core", Q_CALLBACK, 3, msg);
        }
#endif
#if DATA_TRANSFER_TEST
        {
            int msg[3] = {0};
            msg[0] = (int)data_transfer_test_open;
            os_taskq_post_type("app_core", Q_CALLBACK, 3, msg);
        }
#endif
#if PACKET_TRANS_TEST
        {
            int msg[3] = {0};
            msg[0] = (int)packet_transfer_test_open;
            os_taskq_post_type("app_core", Q_CALLBACK, 3, msg);
        }
#endif //PACKET_TRANS_TEST
        break;

    case SPP_USER_ST_DISCONN:
        kwt_spp_connected = 0;
        spp_busy_state = 0;
        spp_busy_since_ms = 0;
        log_info("kwt spp disconnect#########\n");

#if DATA_TRANSFER_TEST
        data_transfer_test_close();
#endif
#if PACKET_TRANS_TEST
        packet_transfer_test_close();
#endif
#if TCFG_VSTREAM_TRANSFER
        {
            int msg[3] = {0};
            extern void kwt_stream_stop(void);
            msg[0] = (int)kwt_stream_stop;
            os_taskq_post_type("app_core", Q_CALLBACK, 3, msg);
        }
#endif
        break;
    };
}

static void data_transfer_test_rx_handler(u8 *buf, u16 len);

static void spp_recieve_callback(void *hdl, void *remote_addr, u8 *buf, u16 len)
{
    wdt_clear();

#if DATA_TRANSFER_TEST
    data_transfer_test_rx_handler(buf, len);
#else
    vstream_spp_rx_handler(buf, len);
#endif
}

/* 链路已断(对端掉电 / 监督超时): 复位一次性 TX 状态。
 * SPP_USER_ST_DISCONN 不一定送达 —— 监督超时(lmp_rm_conn_timeout)只拆 ACL,
 * 底层不再回调 SPP 状态, kwt_spp_connected 与 spp_busy_state 会一直保持,
 * 视频再也回不来。所以 HCI 断开路径和 busy 超时路径都要显式调用本函数。 */
void spp_link_lost_reset(void)
{
    if (!spp_busy_state && !kwt_spp_connected) {
        return;
    }
    log_error("%s: reset tx state (busy=%u connected=%u)",
              __func__, spp_busy_state, kwt_spp_connected);
    spp_busy_state = 0;
    spp_busy_since_ms = 0;
    kwt_spp_connected = 0;
}

/* 在 app_core 上拆会话(kwt_stream_stop 会退订并拆解码/fb/音频, 幂等)。 */
static void spp_post_stream_stop(void)
{
    int msg[3] = {0};
    extern void kwt_stream_stop(void);
    msg[0] = (int)kwt_stream_stop;
    os_taskq_post_type("app_core", Q_CALLBACK, 3, msg);
}

int spp_send(u8 *data, u32 len)
{
    if (!spp_hdl) {
        log_error("%s: spp is not initialized", __func__);
        return -1;
    }

    if (!kwt_spp_connected) {
        log_error("%s: spp is not connected", __func__);
        return -1;
    }

    extern u32 get_bredr_tx_remain_size(void);
    if (get_bredr_tx_remain_size() < SPP_TX_MIN_RAM_LIMIT) {
        log_error("%s: not enough tx_remain size: %u", __func__, get_bredr_tx_remain_size());
        return -1;
    }

    if (spp_busy_state) {
        log_error("%s: spp is busy", __func__);
        return -1;
    }

    spp_busy_state = 1;
    spp_busy_since_ms = jiffies_msec();

    int ret = app_spp_data_send(spp_hdl, data, len);
    if (ret != 0) {
        spp_busy_state = 0;
        spp_busy_since_ms = 0;
        log_error("%s: app_spp_data_send failed: ret=%d", __func__, ret);
    }

    return ret;
}

static void spp_wakeup_callback(void *p)
{
    spp_busy_state = 0;
    spp_busy_since_ms = 0;
}

int spp_protocol_init(void)
{
    spp_hdl = app_spp_hdl_alloc(0x0);

    if (spp_hdl == NULL) {
        log_error("%s: failed to allocate spp_hdl", __func__);
        return -1;
    }

    /* 重新初始化也必须从干净状态开始(上一会话可能留下了 busy 标志)。 */
    spp_busy_state = 0;
    spp_busy_since_ms = 0;
    kwt_spp_connected = 0;

    app_spp_recieve_callback_register(spp_hdl, spp_recieve_callback);
    app_spp_state_callback_register(spp_hdl, spp_state_callback);
    app_spp_wakeup_callback_register(spp_hdl, spp_wakeup_callback);
    rfcomm_change_credits_setting(0x30, 0x15);
    spp_user_max_sending_packet_num_set(SPP_MAX_SENDING_PACKET_NUM);
    set_bt_tx_buf_max_size(15 * 1024);
    bt_set_support_3M_size(1);

    log_info("%s successed", __func__);
    return 0;
}

void spp_protocol_deinit(void)
{
    if (NULL != app_spp_get_hdl_remote_addr(spp_hdl)) {
        app_spp_disconnect(spp_hdl);
    }

    app_spp_hdl_free(spp_hdl);
    spp_hdl = NULL;
}

u8 *kwt_spp_get_remote_addr(void)
{
    return app_spp_get_hdl_remote_addr(spp_hdl);
}

#if DATA_TRANSFER_TEST
void data_transfer_test_cb(void *p)
{
    if (spp_send(send_test_data, sizeof(send_test_data)) == 0) {
        tx_bytes += sizeof(send_test_data);
    }
}

static volatile u32 rx_bytes;
static volatile u32 tx_bytes;
static volatile u32 seqno;
static u16 stat_tid;

typedef struct {
    u32 seqno;
    u32 time;
} test_data_t;

static void data_transfer_test_stat(void *p)
{
    log_error("spp rx rate: %u B/s", rx_bytes);
    log_error("spp tx rate: %u B/s", tx_bytes);
    rx_bytes = 0;
    tx_bytes = 0;
}

static void data_transfer_test_rx_handler(u8 *buf, u16 len)
{
    rx_bytes += len;
}

void data_transfer_test_open(void)
{
    if (send_tid) {
        return;
    }

    send_tid = sys_timer_add(NULL, data_transfer_test_cb,   PACKET_PERIOD);
    stat_tid = sys_timer_add(NULL, data_transfer_test_stat, 1000);
}

void data_transfer_test_close(void)
{
    if (!send_tid) {
        return;
    }

    sys_timer_del(send_tid);
    sys_timer_del(stat_tid);
    send_tid = 0;
    stat_tid = 0;
}
#endif

#if PACKET_TRANS_TEST
void packet_transfer_test_cb(void *p)
{
    int jpeg_data_len = 2 * 1024;
    u8 *jpeg_data = KWT_MALLOC(jpeg_data_len);
    for (int i = 0; i < jpeg_data_len; i++) {
        jpeg_data[i] = i;
    }
    vstream_send_frame(jpeg_data, jpeg_data_len, VSTREAM_JPEG_TYPE_VIDEO);
    KWT_FREE(jpeg_data);
    printf("%s %d", __func__, __LINE__);
}
void packet_transfer_test_open(void)
{
    printf("%s %d", __func__, __LINE__);
    if (!packet_tid) {
        printf("%s %d", __func__, __LINE__);
        vstream_sender_queue_init(VSTREAM_QUEUE_VIDEO);
        packet_tid = sys_timer_add(NULL, packet_transfer_test_cb, PACKET_TEST_PERIOD);
    }

}
void packet_transfer_test_close(void)
{
    printf("%s %d", __func__, __LINE__);
    if (packet_tid) {
        sys_timer_del(packet_tid);
        packet_tid = 0;
        vstream_sender_queue_deinit(VSTREAM_QUEUE_VIDEO);
    }
}
#endif//PACKET_TRANS_TEST
#endif /*#if TCFG_VSTREAM_TRANSFER*/

