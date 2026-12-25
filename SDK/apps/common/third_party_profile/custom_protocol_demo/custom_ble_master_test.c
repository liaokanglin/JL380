/*
 * BLE 主机多链路测试 用户不需要理会
 *
 * CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN = 1:
 *   多主机链接情况, 周期性发送带序号的测试包, 从机回环后校验序号和内容,
 *   统计每条链路的收发/丢包/错误。
 * = 0:
 *   只连接状态, 不发送数据, 仅打印链路连接情况。
 */
#include "system/includes.h"
#include "app_config.h"
#include "custom_ble_master_demo.h"
#include "custom_ble_master_test.h"

#if (BT_AI_SEL_PROTOCOL & CUSTOM_DEMO_EN) && (TCFG_BLE_MASTER_MAX_CONN > 0) && CUSTOM_DEMO_BLE_MASTER_TEST_EN

#define log_info(x, ...)       printf("[CUST-MTEST]" x " ", ## __VA_ARGS__)
#define log_info_hexdump       put_buf

#define TEST_MAX_LINK          TCFG_BLE_MASTER_MAX_CONN
#define TEST_SEND_PERIOD_MS    100
#define TEST_STATS_PERIOD_MS   1000        /* 固定 1s 打印一次统计, 与发送周期无关 */

#if CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN
#define TEST_PAYLOAD_LEN       20
#define TEST_HDR_LEN           5           /* magic0, magic1, cid, seq_lo, seq_hi */
#define TEST_MAGIC0            'T'
#define TEST_MAGIC1            'E'
#endif

typedef struct {
    u8 connected;           /* 链路 profile 搜索完成, 可以收发 */
    u16 tx_seq;             /* 下一条发送序号 */
    u16 expect_seq;         /* 期望的回环序号 */
    u32 tx_cnt;
    u32 rx_cnt;
    u32 drop_cnt;           /* 发送失败(缓存满等) */
    u32 err_cnt;            /* 序号不连续/链路不匹配(次数) */
    u32 lost_cnt;           /* 回环丢失包数(按序号缺口累计) */
} test_link_t;

static test_link_t s_test_link[TEST_MAX_LINK];
#if CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN
static u16 s_send_timer = 0;
#endif
static u16 s_stats_timer = 0;

static void test_reset_link(u8 cid)
{
    memset(&s_test_link[cid], 0, sizeof(test_link_t));
}

static void test_link_dump(u8 cid)
{
#if CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN
    test_link_t *link = &s_test_link[cid];
    /* 已发出但还没收到回环的包数: 持续变大说明从机回复在丢/被卡住 */
    u16 inflight = (u16)(link->tx_seq - link->expect_seq);

    log_info("link[%d] tx:%u rx:%u drop:%u err:%u lost:%u inflight:%u",
             cid, link->tx_cnt, link->rx_cnt, link->drop_cnt, link->err_cnt,
             link->lost_cnt, inflight);
#else
    log_info("link[%d] connected, mtu:%d", cid, custom_ble_master_get_mtu(cid));
#endif
}

static void test_state_cb(u8 cid, ble_state_e state)
{
    if (cid >= TEST_MAX_LINK) {
        return;
    }

    switch (state) {
    case BLE_ST_SEARCH_COMPLETE:
        test_reset_link(cid);
        s_test_link[cid].connected = 1;
        log_info("link[%d] ready, mtu:%d", cid, custom_ble_master_get_mtu(cid));
        break;
    case BLE_ST_DISCONN:
    case BLE_ST_CONNECT_FAIL:
        if (s_test_link[cid].connected) {
            s_test_link[cid].connected = 0;
#if CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN
            test_link_dump(cid);
#else
            log_info("link[%d] disconnected", cid);
#endif
        }
        break;
    default:
        break;
    }
}

#if CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN
static void test_recv_cb(u8 cid, u8 *data, u16 len)
{
    test_link_t *link;
    u16 seq;

    if (cid >= TEST_MAX_LINK || data == NULL || len < TEST_HDR_LEN) {
        return;
    }
    /* 过滤从机自身/RCSP 的其他 notify, 只处理测试包 */
    if (data[0] != TEST_MAGIC0 || data[1] != TEST_MAGIC1) {
        return;
    }

    link = &s_test_link[cid];
    if (data[2] != cid) {
        link->err_cnt++;
        return;
    }

    seq = data[3] | ((u16)data[4] << 8);
    if (seq == link->expect_seq) {
        link->expect_seq++;
        link->rx_cnt++;
        return;
    }

    /* 序号不连续: 用 u16 差值判断是"往前跳"(中间丢了包)还是"旧包/重复包" */
    {
        u16 gap = (u16)(seq - link->expect_seq);

        link->rx_cnt++;
        if (gap != 0 && gap < 0x8000) {
            /* 正常前进, 中间缺了 gap 个回环包(从机 notify 丢包/上行丢包/主机漏收) */
            link->lost_cnt += (u32)gap;
            link->err_cnt++;
            link->expect_seq = seq + 1;
        } else {
            /* 序号往回走: 重复或乱序, 不推进 expect_seq */
            link->err_cnt++;
        }
    }
}

static u16 test_fill_payload(u8 cid, u16 seq, u8 *buf, u16 buf_size, u16 len)
{
    u16 i;

    if (len > buf_size) {
        len = buf_size;
    }
    if (len < TEST_HDR_LEN) {
        return 0;
    }

    buf[0] = TEST_MAGIC0;
    buf[1] = TEST_MAGIC1;
    buf[2] = cid;
    buf[3] = seq & 0xff;
    buf[4] = seq >> 8;
    for (i = TEST_HDR_LEN; i < len; i++) {
        buf[i] = (u8)(i + cid);
    }
    return len;
}

static void test_send_to_link(u8 cid)
{
    test_link_t *link = &s_test_link[cid];
    u8 buf[TEST_PAYLOAD_LEN];
    u16 len;
    int mtu;
    int ret;

    mtu = custom_ble_master_get_mtu(cid);
    len = (mtu > 0 && mtu < TEST_PAYLOAD_LEN) ? (u16)mtu : TEST_PAYLOAD_LEN;
    len = test_fill_payload(cid, link->tx_seq, buf, sizeof(buf), len);
    if (len == 0) {
        return;
    }

    ret = custom_ble_master_send(cid, buf, len);
    if (ret == 0) {
        link->tx_seq++;
        link->tx_cnt++;
    } else {
        link->drop_cnt++;
    }
}

static void test_send_timer(void *priv)
{
    u8 cid;

    for (cid = 0; cid < TEST_MAX_LINK; cid++) {
        if (s_test_link[cid].connected) {
            test_send_to_link(cid);
        }
    }
}
#endif /* CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN */

static void test_stats_timer(void *priv)
{
    u8 cid;
    u8 has_link = 0;

    for (cid = 0; cid < TEST_MAX_LINK; cid++) {
        if (s_test_link[cid].connected) {
            has_link = 1;
            break;
        }
    }
    if (!has_link) {
        return;
    }

    log_info("----------------------------------------");

    for (cid = 0; cid < TEST_MAX_LINK; cid++) {
        if (s_test_link[cid].connected) {
            test_link_dump(cid);
        }
    }
}

void custom_ble_master_test_init(void)
{
    memset(s_test_link, 0, sizeof(s_test_link));

#if CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN
    custom_ble_master_register_recv_callback(test_recv_cb);
    s_send_timer = sys_timer_add(NULL, test_send_timer, TEST_SEND_PERIOD_MS);
#endif
    custom_ble_master_register_state_callback(test_state_cb);
    custom_ble_master_set_target_name(CUSTOM_DEMO_BLE_MASTER_TEST_TARGET_NAME);
    s_stats_timer = sys_timer_add(NULL, test_stats_timer, TEST_STATS_PERIOD_MS);
    log_info("init, target:%s, max_link:%d, loopback:%d",
             CUSTOM_DEMO_BLE_MASTER_TEST_TARGET_NAME, TEST_MAX_LINK,
             CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN);
}

void custom_ble_master_test_exit(void)
{
#if CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN
    if (s_send_timer) {
        sys_timer_del(s_send_timer);
        s_send_timer = 0;
    }
    custom_ble_master_register_recv_callback(NULL);
#endif
    if (s_stats_timer) {
        sys_timer_del(s_stats_timer);
        s_stats_timer = 0;
    }

    custom_ble_master_register_state_callback(NULL);
}

#else /* test disabled */

void custom_ble_master_test_init(void)
{
}

void custom_ble_master_test_exit(void)
{
}

#endif
