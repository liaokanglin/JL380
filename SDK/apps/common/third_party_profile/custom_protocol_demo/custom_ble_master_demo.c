/*
 * BLE 主机(多连接) demo
 *
 *   用户开发自定义 BLE 主机的参考:
 *   扫描 -> 匹配 -> 发起连接 -> 搜索 profile -> 使能 notify/indicate -> 收发数据
 *
 * demo中匹配的服务/特征与 custom_protocol.c 中的从机 profile 对应:
 *   PRIMARY_SERVICE   0xae00
 *   CHARACTERISTIC    0xae01  WRITE_WITHOUT_RESPONSE  (主机写)
 *   CHARACTERISTIC    0xae02  NOTIFY                  (主机接收)
 */
#include "system/includes.h"
#include "app_config.h"

#include "btstack/btstack_task.h"
#include "btstack/bluetooth.h"
#include "user_cfg.h"
#include "vm.h"
#include "btcontroller_modules.h"
#include "bt_common.h"

#include "le_client_demo.h"
#include "le_common.h"
#include "ble_user.h"
#include "multi_protocol_main.h"
#include "custom_ble_master_demo.h"
#include "custom_ble_master_test.h"

#if (BT_AI_SEL_PROTOCOL & CUSTOM_DEMO_EN) && (TCFG_BLE_MASTER_MAX_CONN > 0)

#define log_info(x, ...)       printf("[CUST-MASTER]" x " ", ## __VA_ARGS__)
#define log_info_hexdump       put_buf

/* ---------------- 主机参数 ---------------- */

#define CUSTOM_MASTER_MAX_CONN              TCFG_BLE_MASTER_MAX_CONN
#define CUSTOM_MASTER_INVALID_CID           0xFF

#define CUSTOM_MASTER_SCAN_TYPE             SCAN_ACTIVE
#define CUSTOM_MASTER_SCAN_INTERVAL         ADV_SCAN_MS(27)     /* unit: 0.625ms */
#define CUSTOM_MASTER_SCAN_WINDOW           ADV_SCAN_MS(19)     /* unit: 0.625ms */

#define CUSTOM_MASTER_CONN_INTERVAL         (6 * 8)             /* unit: 1.25ms */
#define CUSTOM_MASTER_CONN_LATENCY          0                   /* unit: interval */
#define CUSTOM_MASTER_CONN_TIMEOUT          600                 /* unit: 10ms */
#define CUSTOM_MASTER_CONN_CANCEL_MS        5000                /* 发起连接超时时间 */

/* 多链路时, 从机请求的连接参数更新按该粒度对齐, 减少射频调度冲突 */
#define CUSTOM_MASTER_BASE_INTERVAL_MIN     (6)                 /* unit: 1.25ms, 7.5ms */
#if (CUSTOM_MASTER_MAX_CONN > 2)
#define CUSTOM_MASTER_BASE_INTERVAL_VALUE   (CUSTOM_MASTER_BASE_INTERVAL_MIN * 4)   /* 30ms */
#else
#define CUSTOM_MASTER_BASE_INTERVAL_VALUE   (CUSTOM_MASTER_BASE_INTERVAL_MIN)       /* 7.5ms */
#endif

#define CUSTOM_MASTER_SEARCH_BUF_SIZE       512
#define CUSTOM_MASTER_ATT_MTU               517
#define CUSTOM_MASTER_GATT_ROLE_CLIENT      1                   /* 0: server, 1: client */

/* 让设备同时支持从机(custom_protocol.c)和主机两种角色 */
#define CUSTOM_MASTER_GATT_ROLE_BOTH        2

/* demo 私有状态, 不与 ble_state_e 现有值冲突 */
#define CUSTOM_MASTER_ST_SECURITY_WAIT      0x70    /* 已连接, 等待配对/加密完成 */
#define CUSTOM_MASTER_ST_SECURITY_FAIL      0x71    /* 配对/加密失败, 即将断开 */

#define CUSTOM_MASTER_CCC_NOTIFY_VALUE      0x0001
#define CUSTOM_MASTER_CCC_INDICATE_VALUE    0x0002
#define CUSTOM_MASTER_CCC_HANDLE_OFFSET     1                   /* value handle 后紧跟 CCC 描述符 */

#define CUSTOM_MASTER_ADV_ITEM_HEAD_LEN     2                   /* length + type */
#define CUSTOM_MASTER_MTU_HEAD_LEN          3                   /* ATT 操作码 + handle(2) */

#define CUSTOM_MASTER_NAME_BUF_SIZE         32                  /* 打印设备名的缓存大小 */

/* 与 custom_protocol.c 从机 profile 对应 */
#define CUSTOM_MASTER_SERVICE_UUID16        0xae00
#define CUSTOM_MASTER_WRITE_UUID16          0xae01
#define CUSTOM_MASTER_NOTIFY_UUID16         0xae02

/* ---------------- 数据结构 ---------------- */

/* 搜索到的可操作 handle */
typedef struct {
    uint16_t read_handle;
    uint16_t write_handle;
    uint16_t write_no_respond;
    uint16_t notify_handle;
    uint16_t indicate_handle;
} custom_master_handle_t;

/* 每条主机链路的上下文 */
typedef struct {
    void *hdl;                          /* app_ble 句柄 */
    uint16_t con_handle;                /* 连接句柄, 0 表示未连接 */
    uint16_t att_mtu;                   /* 已减去 ATT 头的 MTU, 0 表示未协商 */
    uint8_t peer_addr[6];               /* 对端地址 */
    uint8_t peer_addr_type;             /* 对端地址类型 */
    uint8_t state;                      /* ble_state_e */
    custom_master_handle_t handle;      /* 搜索到的可操作 handle */

    uint8_t encrypted;                  /* 当前链路已完成加密 */
    uint8_t addr_valid;                 /* peer_addr 已通过成功连接验证, 可用于定向回连 */
    uint8_t reconn_pending;             /* 等待定向回连 */
    uint8_t reconn_tries;               /* 连续回连失败次数 */
    uint8_t search_pending;             /* 已有搜索在进行, 本链路等待补做 */
} custom_master_link_t;

static const target_uuid_t s_target_uuid_table[] = {
    {
        .services_uuid16 = CUSTOM_MASTER_SERVICE_UUID16,
        .characteristic_uuid16 = CUSTOM_MASTER_WRITE_UUID16,
        .opt_type = ATT_PROPERTY_WRITE_WITHOUT_RESPONSE,
    },
    {
        .services_uuid16 = CUSTOM_MASTER_SERVICE_UUID16,
        .characteristic_uuid16 = CUSTOM_MASTER_NOTIFY_UUID16,
        .opt_type = ATT_PROPERTY_NOTIFY,
    },
};

static custom_master_link_t s_link[CUSTOM_MASTER_MAX_CONN];
/* profile 搜索状态机专用缓存, 搜索期间不能被建链参数覆盖 */
static u8 s_master_ram_buffer[CUSTOM_MASTER_SEARCH_BUF_SIZE] __attribute__((aligned(4)));
/* 建链参数独立缓存, 与搜索缓存分离, 避免断连重扫时互相覆盖 */
static struct create_conn_param_t s_create_conn_param __attribute__((aligned(4)));

static const char *s_target_name = CUSTOM_DEMO_BLE_MASTER_TARGET_NAME;
static u8 s_scan_cid = CUSTOM_MASTER_INVALID_CID;   /* 当前正在扫描的链路 */
static u8 s_search_cid = CUSTOM_MASTER_INVALID_CID; /* 当前正在搜索 profile 的链路 */
static u16 s_connect_timer = 0;

/* 配对/加密/回连: 建链->加密->搜 profile 全程串行, 同一时刻只允许一条链路占用 */
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
/* 当前占用"建链 -> 等待加密 -> 搜索 profile"串行流程的链路;
 * INVALID 表示当前没有链路在占用, 可以开始扫描/建链 */
static u8 s_air_cid = CUSTOM_MASTER_INVALID_CID;
/* 正在等待配对/加密完成的链路;
 * INVALID 表示当前没有链路处于 SECURITY_WAIT */
static u8 s_security_cid = CUSTOM_MASTER_INVALID_CID;
/* 等待加密的超时定时器 id;
 * 加密成功/失败/断开/退出时都要删除并清零 */
static u16 s_security_timer = 0;
/* 本次正在执行定向回连的链路;
 * INVALID 表示当前没有定向回连, 扫描匹配可以正常建链 */
static u8 s_reconnect_cid = CUSTOM_MASTER_INVALID_CID;
/* 定向回连的调度/重试定时器;
 * 到点后从 reconn_pending 的链路里挑一条发起连接 */
static u16 s_reconnect_timer = 0;
/* 模块正在退出(custom_ble_master_exit); 置 1 后禁止再发起扫描/建链/回连,
 * 防止退出后定时器或回调重新拉起连接 */
static u8 s_exiting = 0;
#endif

static custom_ble_master_recv_cb_t s_recv_cb = NULL;
static custom_ble_master_state_cb_t s_state_cb = NULL;
static custom_ble_master_search_cb_t s_search_cb = NULL;

/* ---------------- 内部接口声明 ---------------- */

static void custom_master_packet_handler(void *hdl, uint8_t packet_type, uint16_t channel,
        uint8_t *packet, uint16_t size);
static void custom_master_scan_enable(u8 enable);
static void custom_master_scan_start(void);
static const char *custom_master_get_match_name(void);
static const char *custom_master_addr_str(const u8 *addr);
static int custom_master_connect_device(u8 cid, u8 *addr, u8 addr_type);
static void custom_master_start_search(u8 cid);
static void custom_master_search_finish(void);
static void custom_master_disconnected(u8 cid, u8 reason);

#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
static bool custom_master_air_busy(void);
static bool custom_master_any_reconn_pending(void);
static void custom_master_reconnect_kick(u32 delay_ms);
static void custom_master_reconnect_run(void *priv);
static void custom_master_reconnect_failed(u8 cid, const char *why);
static void custom_master_security_wait_stop(void);
static void custom_master_security_fail(u8 cid, const char *why);
#endif

/* ---------------- 链路查找/状态 ---------------- */

static int custom_master_cid_by_hdl(void *hdl)
{
    int i;

    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        if (s_link[i].hdl == hdl) {
            return i;
        }
    }
    return -1;
}

static int custom_master_cid_by_con_handle(u16 con_handle)
{
    int i;

    if (con_handle == 0) {
        return -1;
    }
    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        if (s_link[i].con_handle == con_handle) {
            return i;
        }
    }
    return -1;
}

/* 返回可用于扫描/连接的链路索引, -1 表示没有空闲链路 */
static int custom_master_idle_cid(void)
{
    int i;

    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        if (s_link[i].hdl == NULL || s_link[i].con_handle) {
            continue;
        }
        if (s_link[i].state == BLE_ST_SCAN || s_link[i].state == BLE_ST_CREATE_CONN) {
            continue;
        }
        return i;
    }
    return -1;
}

static void custom_master_set_state(u8 cid, u8 state)
{
    if (cid >= CUSTOM_MASTER_MAX_CONN) {
        return;
    }
    if (s_link[cid].state == state) {
        return;
    }

    log_info("link[%d] state:%x->%x", cid, s_link[cid].state, state);
    s_link[cid].state = state;
    if (s_state_cb) {
        s_state_cb(cid, state);
    }
}

/* ---------------- 扫描与连接 ---------------- */

/* 清除中间层记录的 client 对端地址。断开/建链失败后必须调用,
 * 否则旧地址残留在句柄上, 同地址再次连上时会误派发连接完成事件 */
static void custom_master_unbind_client_addr(u8 cid)
{
    u8 zero_addr[6] = { 0 };

    if (cid >= CUSTOM_MASTER_MAX_CONN || s_link[cid].hdl == NULL) {
        return;
    }
    app_ble_att_client_status(s_link[cid].hdl, zero_addr);
}

/* 设置扫描参数后在指定链路上开关扫描 */
static void custom_master_scan_enable(u8 enable)
{
    ble_state_e state;
    int cid;
    int ret;

    if (enable) {
        if (s_scan_cid != CUSTOM_MASTER_INVALID_CID) {
            return;
        }
        cid = custom_master_idle_cid();
        if (cid < 0) {
            log_info("no idle link to scan");
            return;
        }
        s_scan_cid = (u8)cid;

        /* 先置扫描状态, 保证 adv report 能被处理 */
        custom_master_set_state(s_scan_cid, BLE_ST_SCAN);
        ble_op_set_scan_param(CUSTOM_MASTER_SCAN_TYPE, CUSTOM_MASTER_SCAN_INTERVAL,
                              CUSTOM_MASTER_SCAN_WINDOW);
        ret = ble_op_scan_enable2(1, 0);
        if (ret) {
            log_info("link[%d] scan enable failed:%d", s_scan_cid, ret);
        }
        log_info("link[%d] scan start, target name:%s", s_scan_cid,
                 custom_master_get_match_name() ? custom_master_get_match_name() : "NULL");
        return;
    }

    if (s_scan_cid == CUSTOM_MASTER_INVALID_CID) {
        return;
    }

    ble_op_scan_enable2(0, 0);
    state = s_link[s_scan_cid].state;
    if (state == BLE_ST_SCAN) {
        custom_master_set_state(s_scan_cid, BLE_ST_IDLE);
    }
    log_info("link[%d] scan stop", s_scan_cid);
    s_scan_cid = CUSTOM_MASTER_INVALID_CID;
}

static void custom_master_scan_start(void)
{
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    if (s_exiting) {
        return;
    }
    /* 建链/加密/搜索或定向回连进行中时, 先不扫描, 避免并发建链 */
    if (custom_master_air_busy() || custom_master_any_reconn_pending()) {
        log_info("AIR: scan deferred (air busy / reconnect pending)");
        return;
    }
#else
    /* 建链或 profile 搜索进行中时先不扫描:
     * 断连重扫若与在建链路/搜索并发, 会破坏建链与搜索的时序 */
    if (s_search_cid != CUSTOM_MASTER_INVALID_CID || s_connect_timer != 0) {
        log_info("scan deferred (search/connect busy)");
        return;
    }
#endif
    custom_master_scan_enable(1);
}

static void custom_master_connect_timeout(void *priv)
{
    u8 cid = (u8)(u32)priv;

    s_connect_timer = 0;
    if (cid >= CUSTOM_MASTER_MAX_CONN || s_link[cid].state != BLE_ST_CREATE_CONN) {
        return;
    }

    log_info("link[%d] create conn timeout", cid);
    ble_op_create_connection_cancel();
    custom_master_set_state(cid, BLE_ST_CONNECT_FAIL);
    custom_master_unbind_client_addr(cid);
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    if (cid == s_reconnect_cid) {
        custom_master_reconnect_failed(cid, "timeout");
        return;
    }
    s_air_cid = CUSTOM_MASTER_INVALID_CID;
#endif
    custom_master_scan_start();
}

static int custom_master_connect_device(u8 cid, u8 *addr, u8 addr_type)
{
    struct create_conn_param_t *param = &s_create_conn_param;

    if (cid >= CUSTOM_MASTER_MAX_CONN || s_link[cid].hdl == NULL || addr == NULL) {
        return -1;
    }
    if (s_link[cid].state == BLE_ST_CREATE_CONN) {
        log_info("link[%d] already creating conn", cid);
        return -2;
    }

#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    s_air_cid = cid;
    s_link[cid].reconn_pending = 0;
#endif

    memcpy(s_link[cid].peer_addr, addr, 6);
    s_link[cid].peer_addr_type = addr_type;

    /* 绑定该句柄为 client 角色, 连接完成后事件会路由到该句柄 */
    app_ble_att_client_status(s_link[cid].hdl, addr);
    custom_master_set_state(cid, BLE_ST_CREATE_CONN);

    param->conn_interval = CUSTOM_MASTER_CONN_INTERVAL;
    param->conn_latency = CUSTOM_MASTER_CONN_LATENCY;
    param->supervision_timeout = CUSTOM_MASTER_CONN_TIMEOUT;
    param->peer_address_type = addr_type;
    memcpy(param->peer_address, addr, 6);

    log_info("link[%d] connecting: addr:%s type:%d", cid,
             custom_master_addr_str(addr), addr_type);
    ble_op_create_connection(param);

    if (s_connect_timer) {
        sys_timeout_del(s_connect_timer);
    }
    s_connect_timer = sys_timeout_add((void *)(u32)cid, custom_master_connect_timeout,
                                      CUSTOM_MASTER_CONN_CANCEL_MS);
    return 0;
}

/* ---------------- 配对/加密/绑定/回连 ---------------- */

#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN

static bool custom_master_air_busy(void)
{
    return (s_air_cid != CUSTOM_MASTER_INVALID_CID) ||
           (s_search_cid != CUSTOM_MASTER_INVALID_CID) ||
           (s_connect_timer != 0);
}

static bool custom_master_any_reconn_pending(void)
{
    int i;

    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        if (s_link[i].reconn_pending) {
            return true;
        }
    }
    return false;
}

/* 当前建链/加密/搜索结束后, 优先处理等待回连的链路, 否则恢复扫描 */
static void custom_master_next_air_op(void)
{
    if (s_exiting) {
        return;
    }
    if (custom_master_any_reconn_pending()) {
        custom_master_reconnect_kick(1);
        return;
    }
    custom_master_scan_start();
}

static void custom_master_security_wait_stop(void)
{
    if (s_security_timer) {
        sys_timeout_del(s_security_timer);
        s_security_timer = 0;
    }
    s_security_cid = CUSTOM_MASTER_INVALID_CID;
}

static void custom_master_security_wait_timeout(void *priv)
{
    u8 cid = (u8)(u32)priv;

    s_security_timer = 0;
    s_security_cid = CUSTOM_MASTER_INVALID_CID;

    if (cid >= CUSTOM_MASTER_MAX_CONN || s_link[cid].con_handle == 0 ||
        s_link[cid].encrypted) {
        return;
    }

    log_info("SEC: link[%d] encryption timeout, disconnect", cid);
    custom_master_security_fail(cid, "timeout");
}

/* 进入"等待配对/加密完成"状态并启动超时;
 * 真正的配对/加密由协议栈发起(应用层只通过 sm_set_master_request_pair 打开开关), 这里只等待结果 */
static void custom_master_security_wait_start(u8 cid)
{
    custom_master_security_wait_stop();

    /* 先置等待状态, 避免加密事件在定时器创建前到达时被忽略 */
    custom_master_set_state(cid, CUSTOM_MASTER_ST_SECURITY_WAIT);
    s_security_cid = cid;
    s_security_timer = sys_timeout_add((void *)(u32)cid, custom_master_security_wait_timeout,
                                       CUSTOM_DEMO_BLE_MASTER_SEC_TIMEOUT_MS);
}

static void custom_master_security_ok(u8 cid)
{
    if (cid >= CUSTOM_MASTER_MAX_CONN ||
        s_link[cid].state != CUSTOM_MASTER_ST_SECURITY_WAIT) {
        return;
    }

    custom_master_security_wait_stop();
    custom_master_set_state(cid, BLE_ST_CONNECT);
    log_info("SEC: link[%d] encryption ready, start profile search", cid);
    custom_master_start_search(cid);
}

static void custom_master_security_fail(u8 cid, const char *why)
{
    if (cid >= CUSTOM_MASTER_MAX_CONN ||
        s_link[cid].state != CUSTOM_MASTER_ST_SECURITY_WAIT) {
        return;
    }

    custom_master_security_wait_stop();
    s_link[cid].encrypted = 0;
    if (s_link[cid].reconn_tries < 0xFF) {
        s_link[cid].reconn_tries++;
    }
    custom_master_set_state(cid, CUSTOM_MASTER_ST_SECURITY_FAIL);
    log_info("SEC: link[%d] security fail (%s), disconnect", cid, why);

    if (s_link[cid].con_handle) {
        ble_op_disconnect(s_link[cid].con_handle);
    } else {
        s_link[cid].reconn_pending = 0;
        custom_master_set_state(cid, BLE_ST_DISCONN);
        custom_master_next_air_op();
    }
}

static void custom_master_reconnect_kick(u32 delay_ms)
{
    if (s_exiting) {
        return;
    }
    if (s_reconnect_timer) {
        sys_timeout_del(s_reconnect_timer);
        s_reconnect_timer = 0;
    }
    s_reconnect_timer = sys_timeout_add(NULL, custom_master_reconnect_run, delay_ms);
}

static void custom_master_reconnect_run(void *priv)
{
    u8 cid;
    u8 addr[6];
    u8 addr_type;

    (void)priv;

    s_reconnect_timer = 0;
    if (s_exiting) {
        return;
    }

    /* 共享 buffer / 单次建链: 等当前 air 操作结束再回连 */
    if (custom_master_air_busy()) {
        custom_master_reconnect_kick(100);
        return;
    }

    for (cid = 0; cid < CUSTOM_MASTER_MAX_CONN; cid++) {
        if (s_link[cid].reconn_pending) {
            break;
        }
    }
    if (cid >= CUSTOM_MASTER_MAX_CONN) {
        custom_master_scan_start();
        return;
    }

    custom_master_scan_enable(0);

    memcpy(addr, s_link[cid].peer_addr, sizeof(addr));
    addr_type = s_link[cid].peer_addr_type;

    s_link[cid].reconn_pending = 0;
    s_reconnect_cid = cid;
    s_air_cid = cid;

    log_info("RECONN: link[%d] start directed attempt %d/%d addr:%s type:%d",
             cid, s_link[cid].reconn_tries + 1, CUSTOM_DEMO_BLE_MASTER_RECONN_RETRY,
             custom_master_addr_str(addr), addr_type);

    if (custom_master_connect_device(cid, addr, addr_type) != 0) {
        custom_master_reconnect_failed(cid, "start fail");
    }
}

static void custom_master_reconnect_failed(u8 cid, const char *why)
{
    s_reconnect_cid = CUSTOM_MASTER_INVALID_CID;
    s_air_cid = CUSTOM_MASTER_INVALID_CID;
    if (s_link[cid].reconn_tries < 0xFF) {
        s_link[cid].reconn_tries++;
    }

    log_info("RECONN: link[%d] attempt failed (%s), tries:%d/%d",
             cid, why, s_link[cid].reconn_tries, CUSTOM_DEMO_BLE_MASTER_RECONN_RETRY);

    if (s_link[cid].addr_valid &&
        s_link[cid].reconn_tries < CUSTOM_DEMO_BLE_MASTER_RECONN_RETRY) {
        s_link[cid].reconn_pending = 1;
        custom_master_reconnect_kick(CUSTOM_DEMO_BLE_MASTER_RECONN_RETRY_DELAY_MS);
    } else {
        s_link[cid].reconn_pending = 0;
        log_info("RECONN: link[%d] retries exhausted, fallback to scan", cid);
        custom_master_next_air_op();
    }
}

static void custom_master_encryption_change(u8 *packet, u16 size)
{
    u8 status;
    u8 encrypted;
    u16 con_handle;
    int cid;

    (void)size;

    status = packet[2];
    con_handle = little_endian_read_16(packet, 3);
    encrypted = packet[5];
    cid = custom_master_cid_by_con_handle(con_handle);

    if (cid < 0 || s_link[cid].con_handle != con_handle) {
        return;
    }

    if (status) {
        /* key miss 等场景协议栈会按 pair_redo 重新配对, 这里不主动断开,
         * 等待重新加密成功, 或由 SEC_TIMEOUT 兜底 */
        log_info("SEC: link[%d] encryption failed status:0x%x, wait re-pair", cid, status);
        return;
    }
    if (!encrypted) {
        log_info("SEC: link[%d] encryption disabled", cid);
        return;
    }

    s_link[cid].encrypted = 1;
    log_info("SEC: link[%d] encryption success (con_handle:0x%x)", cid, con_handle);

    if (s_link[cid].state == CUSTOM_MASTER_ST_SECURITY_WAIT) {
        custom_master_security_ok((u8)cid);
    }
}

/* per-hdl SM 事件: 只做日志和失败处理, Just Works 已由 app_ble 自动确认 */
static void custom_master_sm_process(int cid, u8 *packet, u16 size)
{
    sm_just_event_t *event = (void *)packet;

    (void)size;

    if (cid < 0) {
        return;
    }
    if (s_link[cid].con_handle == 0 || s_link[cid].con_handle != event->con_handle) {
        return;
    }

    switch (hci_event_packet_get_type(packet)) {
    case SM_EVENT_JUST_WORKS_REQUEST:
        log_info("SEC: link[%d] just works request", cid);
        break;
    case SM_EVENT_PASSKEY_DISPLAY_NUMBER:
        log_info("SEC: link[%d] passkey display", cid);
        break;
    case SM_EVENT_PASSKEY_INPUT_NUMBER:
        log_info("SEC: link[%d] passkey input required", cid);
        break;
    case SM_EVENT_PAIR_PROCESS:
        switch (event->data[0]) {
        case SM_EVENT_PAIR_SUB_ADD_LIST_SUCCESS:
            log_info("SEC: link[%d] bond saved to remote_device_list", cid);
            break;
        case SM_EVENT_PAIR_SUB_ADD_LIST_FAILED:
            log_info("SEC: link[%d] bond save failed (list full?)", cid);
            break;
        case SM_EVENT_PAIR_SUB_RECONNECT_START:
            log_info("SEC: link[%d] reconnect encryption start", cid);
            break;
        case SM_EVENT_PAIR_SUB_PIN_KEY_MISS:
            log_info("SEC: link[%d] key miss, pair redo enabled", cid);
            break;
        case SM_EVENT_PAIR_SUB_PAIR_FAIL:
        case SM_EVENT_PAIR_SUB_PAIR_TIMEOUT:
            log_info("SEC: link[%d] pair process fail, sub:0x%02x", cid, event->data[0]);
            custom_master_security_fail((u8)cid, "pair fail");
            break;
        case SM_EVENT_PAIR_SUB_ENCRYPTION_FAIL:
            /* key miss 时协议栈会按 pair_redo 重新配对, 这里不主动断开, 交给加密超时兜底 */
            log_info("SEC: link[%d] encryption fail, sub:0x%02x, wait re-pair", cid,
                     event->data[0]);
            break;
        case SM_EVENT_PAIR_SUB_SEND_DISCONN:
            log_info("SEC: link[%d] stack will disconnect", cid);
            custom_master_security_wait_stop();
            break;
        default:
            log_info("SEC: link[%d] pair process sub:0x%02x", cid, event->data[0]);
            break;
        }
        break;
    default:
        break;
    }
}

#endif /* CUSTOM_DEMO_BLE_MASTER_SECURITY_EN */

/* ---------------- 广播匹配 ---------------- */

/* 未显式设置目标名时, 默认匹配本机蓝牙名: 两块相同固件的板子上电后可互连 */
static const char *custom_master_get_match_name(void)
{
    if (s_target_name != NULL && s_target_name[0] != '\0') {
        return s_target_name;
    }
    return bt_get_local_name();
}

/* 打印用地址字符串, 按常见 MAC 显示顺序(高位在前) */
static const char *custom_master_addr_str(const u8 *addr)
{
    static char buf[18];

    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             addr[5], addr[4], addr[3], addr[2], addr[1], addr[0]);
    return buf;
}

/* 从广播包中提取设备名, 找到返回 true */
static bool custom_master_adv_name(const adv_report_t *report, char *name, u8 size)
{
    u8 offset = 0;
    u8 item_len;
    u8 type;
    u8 name_len;

    if (name == NULL || size == 0) {
        return false;
    }
    name[0] = '\0';

    while (offset + CUSTOM_MASTER_ADV_ITEM_HEAD_LEN <= report->length) {
        item_len = report->data[offset];
        if (item_len == 0) {
            break;
        }
        if (offset + item_len + 1 > report->length) {
            break;
        }

        type = report->data[offset + 1];
        if (type == HCI_EIR_DATATYPE_COMPLETE_LOCAL_NAME ||
            type == HCI_EIR_DATATYPE_SHORTENED_LOCAL_NAME) {
            name_len = item_len - 1;
            if (name_len >= size) {
                name_len = size - 1;
            }
            memcpy(name, &report->data[offset + CUSTOM_MASTER_ADV_ITEM_HEAD_LEN], name_len);
            name[name_len] = '\0';
            return true;
        }
        offset += item_len + 1;
    }
    return false;
}

/* 打印扫描到的设备: 只有解析到设备名时才打印 */
static void custom_master_scan_log(const adv_report_t *report)
{
    char name[CUSTOM_MASTER_NAME_BUF_SIZE];

    if (!custom_master_adv_name(report, name, sizeof(name))) {
        return;
    }

    log_info("scan dev: name:%s addr:%s type:%d rssi:%d",
             name, custom_master_addr_str(report->address), report->address_type,
             report->rssi);
}

static bool custom_master_name_match(const u8 *name, u8 name_len)
{
    const char *target = custom_master_get_match_name();
    u8 target_len;

    if (target == NULL || target[0] == '\0') {
        return false;
    }

    /* 避免部分设备的广播名结尾带'\0' 也算进字段长度*/
    while (name_len > 0 && name[name_len - 1] == '\0') {
        name_len--;
    }

    target_len = (u8)strlen(target);
    if (name_len != target_len) {
        return false;
    }
    return memcmp(name, target, name_len) == 0;
}

/* 解析广播数据, 按设备名匹配; 广播包不合法时直接返回 false */
static bool custom_master_adv_match(const adv_report_t *report)
{
    u8 offset = 0;
    u8 item_len;
    u8 type;
    const u8 *data;

    while (offset + CUSTOM_MASTER_ADV_ITEM_HEAD_LEN <= report->length) {
        item_len = report->data[offset];
        if (item_len == 0) {
            break;
        }
        if (offset + item_len + 1 > report->length) {
            break;
        }

        type = report->data[offset + 1];
        data = &report->data[offset + CUSTOM_MASTER_ADV_ITEM_HEAD_LEN];
        if (type == HCI_EIR_DATATYPE_COMPLETE_LOCAL_NAME ||
            type == HCI_EIR_DATATYPE_SHORTENED_LOCAL_NAME) {
            if (custom_master_name_match(data, item_len - 1)) {
                return true;
            }
        }
        offset += item_len + 1;
    }
    return false;
}

/* 对端地址是否已被其它链路占用(已连接或正在建链)。
 * 对端从机连接后仍会继续广播, 不能仅凭扫描结果判断其空闲 */
static bool custom_master_peer_in_use(const u8 *addr, u8 addr_type)
{
    int i;

    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        if (s_link[i].con_handle == 0 && s_link[i].state != BLE_ST_CREATE_CONN) {
            continue;
        }
        if (s_link[i].peer_addr_type != addr_type) {
            continue;
        }
        if (memcmp(s_link[i].peer_addr, addr, 6) == 0) {
            return true;
        }
    }
    return false;
}

static void custom_master_adv_report(const adv_report_t *report)
{
    u8 cid = s_scan_cid;

    if (cid == CUSTOM_MASTER_INVALID_CID || cid >= CUSTOM_MASTER_MAX_CONN) {
        return;
    }
    if (s_link[cid].state != BLE_ST_SCAN) {
        return;
    }

    custom_master_scan_log(report);

#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    /* 定向回连进行中, 暂不响应扫描匹配, 避免并发建链 */
    if (s_reconnect_cid != CUSTOM_MASTER_INVALID_CID) {
        return;
    }
#endif

    if (!custom_master_adv_match(report)) {
        return;
    }

    /* 对端同一从机可能保持广播(支持多连接), 已连接/正在建链的地址直接跳过 */
    if (custom_master_peer_in_use(report->address, report->address_type)) {
        return;
    }

    log_info("link[%d] match device: addr:%s type:%d rssi:%d", cid,
             custom_master_addr_str(report->address), report->address_type, report->rssi);
    custom_master_scan_enable(0);
    if (custom_master_connect_device(cid, (u8 *)report->address, report->address_type) != 0) {
        custom_master_scan_start();
    }
}

/* ---------------- profile 搜索 ---------------- */

static void custom_master_record_handle(u8 cid, const target_uuid_t *t_uuid, u16 value_handle)
{
    custom_master_handle_t *handle = &s_link[cid].handle;

    switch (t_uuid->opt_type) {
    case ATT_PROPERTY_READ:
        handle->read_handle = value_handle;
        break;
    case ATT_PROPERTY_WRITE:
        handle->write_handle = value_handle;
        break;
    case ATT_PROPERTY_WRITE_WITHOUT_RESPONSE:
        handle->write_no_respond = value_handle;
        break;
    case ATT_PROPERTY_NOTIFY:
        handle->notify_handle = value_handle;
        break;
    case ATT_PROPERTY_INDICATE:
        handle->indicate_handle = value_handle;
        break;
    default:
        break;
    }
}

static void custom_master_check_uuid_match(const search_result_t *result)
{
    u32 i;
    const target_uuid_t *t_uuid;

    if (s_search_cid >= CUSTOM_MASTER_MAX_CONN) {
        return;
    }

    for (i = 0; i < ARRAY_SIZE(s_target_uuid_table); i++) {
        t_uuid = &s_target_uuid_table[i];
        if (result->services.uuid16 != t_uuid->services_uuid16) {
            continue;
        }
        if (result->characteristic.uuid16 != t_uuid->characteristic_uuid16) {
            continue;
        }
        if ((t_uuid->opt_type & result->characteristic.properties) != t_uuid->opt_type) {
            continue;
        }

        log_info("match uuid:%04x, value_handle:%04x", t_uuid->characteristic_uuid16,
                 result->characteristic.value_handle);
        custom_master_record_handle(s_search_cid, t_uuid, result->characteristic.value_handle);
        break;
    }
}

static void custom_master_enable_notify(u8 cid)
{
    custom_master_link_t *link = &s_link[cid];
    u16 ccc_value = CUSTOM_MASTER_CCC_NOTIFY_VALUE;

    if (link->con_handle == 0) {
        return;
    }

    if (link->handle.notify_handle) {
        log_info("link[%d] write notify ccc:%04x", cid, link->handle.notify_handle);
        ble_op_multi_att_send_data(link->con_handle,
                                   link->handle.notify_handle + CUSTOM_MASTER_CCC_HANDLE_OFFSET,
                                   (u8 *)&ccc_value, sizeof(ccc_value), ATT_OP_WRITE);
    }

    if (link->handle.indicate_handle) {
        ccc_value = CUSTOM_MASTER_CCC_INDICATE_VALUE;
        log_info("link[%d] write indicate ccc:%04x", cid, link->handle.indicate_handle);
        ble_op_multi_att_send_data(link->con_handle,
                                   link->handle.indicate_handle + CUSTOM_MASTER_CCC_HANDLE_OFFSET,
                                   (u8 *)&ccc_value, sizeof(ccc_value), ATT_OP_WRITE);
    }
}

static void custom_master_start_search(u8 cid)
{
    if (cid >= CUSTOM_MASTER_MAX_CONN || s_link[cid].con_handle == 0) {
        return;
    }
    if (s_search_cid != CUSTOM_MASTER_INVALID_CID) {
        /* 同一时刻只允许一个 profile 搜索, 记录等待, 等当前搜索结束后补做 */
        s_link[cid].search_pending = 1;
        log_info("link[%d] search busy, wait for link[%d]", cid, s_search_cid);
        return;
    }

    /* 搜索期间不允许扫描匹配新设备, 避免建链与搜索状态机并发 */
    if (s_scan_cid != CUSTOM_MASTER_INVALID_CID) {
        custom_master_scan_enable(0);
    }

    s_link[cid].search_pending = 0;
    s_search_cid = cid;
    memset(&s_link[cid].handle, 0, sizeof(custom_master_handle_t));

    user_client_init(s_link[cid].con_handle, s_master_ram_buffer, CUSTOM_MASTER_SEARCH_BUF_SIZE);
    if (ARRAY_SIZE(s_target_uuid_table) == 0) {
        user_client_set_search_complete();
        custom_master_search_finish();
        return;
    }

    log_info("link[%d] start search profile, con_handle:0x%x", cid, s_link[cid].con_handle);
    ble_op_search_profile_all();
}

/* 启动等待中的 profile 搜索, 返回 true 表示已启动一条 */
static bool custom_master_start_pending_search(void)
{
    int i;

    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        if (!s_link[i].search_pending) {
            continue;
        }
        s_link[i].search_pending = 0;
        if (s_link[i].con_handle == 0) {
            continue;
        }
        custom_master_start_search((u8)i);
        return true;
    }
    return false;
}

static void custom_master_search_finish(void)
{
    u8 cid = s_search_cid;

    if (cid >= CUSTOM_MASTER_MAX_CONN) {
        return;
    }

    s_search_cid = CUSTOM_MASTER_INVALID_CID;
    custom_master_enable_notify(cid);
    custom_master_set_state(cid, BLE_ST_SEARCH_COMPLETE);
    log_info("link[%d] search profile complete", cid);

#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    s_link[cid].reconn_tries = 0;
    s_air_cid = CUSTOM_MASTER_INVALID_CID;
    log_info("SEC: link[%d] READY (encrypted + profile)", cid);
#endif

    /* 优先补做等待中的搜索, 否则恢复扫描/回连 */
    if (custom_master_start_pending_search()) {
        return;
    }

#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    /* 优先处理其它等待回连的链路, 否则继续扫描下一台设备 */
    custom_master_next_air_op();
#else
    /* 若还有空闲链路, 继续扫描下一台设备 */
    custom_master_scan_start();
#endif
}

/* 协议栈内部调用: 搜索 profile 结果 */
void user_client_report_search_result(search_result_t *result_info)
{
    if (result_info == (void *) - 1) {
        custom_master_search_finish();
        return;
    }

    /* 用户可记录任意 service/characteristic 的 handle */
    if (s_search_cid < CUSTOM_MASTER_MAX_CONN && s_search_cb) {
        s_search_cb(s_search_cid, result_info);
    }

    custom_master_check_uuid_match(result_info);
}

/* 协议栈内部调用: notify/indicate/read 数据 */
void user_client_report_data_callback(att_data_report_t *report_data)
{
    int cid = custom_master_cid_by_con_handle(report_data->conn_handle);

    if (cid < 0) {
        log_info("report data unknown conn_handle:0x%x", report_data->conn_handle);
        return;
    }

    log_info("link[%d] rx type:%02x len:%d", cid, report_data->packet_type, report_data->blob_length);

    if (s_recv_cb != NULL) {
        s_recv_cb((u8)cid, report_data->blob, report_data->blob_length);
    }
}

/* 协议栈内部调用: 对端请求更新连接参数, 返回 0 表示接受 */
int l2cap_connection_update_request_just(u8 *packet, hci_con_handle_t handle)
{
    log_info("conn update request, handle:0x%x, interval:%d~%d, latency:%d, timeout:%d",
             handle, little_endian_read_16(packet, 0), little_endian_read_16(packet, 2),
             little_endian_read_16(packet, 4), little_endian_read_16(packet, 6));

#if (CUSTOM_MASTER_MAX_CONN > 1)
    /* 多链路时把从机请求的间隔对齐到统一粒度, 减少射频调度冲突 */
    u16 max_interval = little_endian_read_16(packet, 2);
    u16 cfg_interval = CUSTOM_MASTER_BASE_INTERVAL_VALUE;

    while (max_interval >= (cfg_interval + CUSTOM_MASTER_BASE_INTERVAL_VALUE)) {
        cfg_interval += CUSTOM_MASTER_BASE_INTERVAL_VALUE;
    }
    little_endian_store_16(packet, 0, cfg_interval);
    little_endian_store_16(packet, 2, cfg_interval);
    log_info("handle:0x%x confirm interval:%d", handle, cfg_interval);
#endif

    return 0;
}

/* ---------------- 连接事件处理 ---------------- */

static void custom_master_connection_complete(u8 cid, u8 *packet)
{
    u16 con_handle;
    u8 status;

    if (cid >= CUSTOM_MASTER_MAX_CONN) {
        return;
    }

    /* app_ble 按 client_conn_addr 分发连接完成事件: 曾经连过同一地址的旧句柄
     * 也会收到本事件并被覆盖 con_handle。只接受本链路自己发起的建链 */
    if (s_link[cid].state != BLE_ST_CREATE_CONN || s_link[cid].con_handle != 0) {
        log_info("link[%d] ignore conn complete, state:%x con_handle:0x%x", cid,
                 s_link[cid].state, s_link[cid].con_handle);
        /* 恢复被中间层覆盖的句柄映射, 避免该链路的断开事件丢失 */
        app_ble_set_filter_con_handle(s_link[cid].hdl, s_link[cid].con_handle);
        return;
    }

    if (s_connect_timer) {
        sys_timeout_del(s_connect_timer);
        s_connect_timer = 0;
    }

    status = hci_subevent_le_connection_complete_get_status(packet);
    if (status) {
        log_info("link[%d] connect failed: addr:%s type:%d status:0x%x", cid,
                 custom_master_addr_str(s_link[cid].peer_addr), s_link[cid].peer_addr_type,
                 status);
        custom_master_set_state(cid, BLE_ST_CONNECT_FAIL);
        custom_master_unbind_client_addr(cid);
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
        if (cid == s_reconnect_cid) {
            custom_master_reconnect_failed(cid, "connect status");
            return;
        }
        s_air_cid = CUSTOM_MASTER_INVALID_CID;
#endif
        custom_master_scan_start();
        return;
    }

    con_handle = hci_subevent_le_connection_complete_get_connection_handle(packet);
    s_link[cid].con_handle = con_handle;
    s_link[cid].att_mtu = 0;
    memcpy(s_link[cid].peer_addr, &packet[8], 6);
    s_link[cid].peer_addr_type = packet[7];

    s_link[cid].addr_valid = 1;
    s_link[cid].encrypted = 0;
    s_link[cid].reconn_pending = 0;
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    if (cid == s_reconnect_cid) {
        s_reconnect_cid = CUSTOM_MASTER_INVALID_CID;
    }
#endif

    log_info("================ link[%d] CONNECT SUCCESS ================", cid);
    log_info("link[%d] connected: addr:%s type:%d con_handle:0x%x",
             cid, custom_master_addr_str(&packet[8]), packet[7], con_handle);
    log_info("==========================================================\n");
    custom_master_set_state(cid, BLE_ST_CONNECT);

#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    log_info("SEC: link[%d] connected, wait encryption (timeout %dms)", cid,
             CUSTOM_DEMO_BLE_MASTER_SEC_TIMEOUT_MS);
    custom_master_security_wait_start(cid);
#else
    custom_master_start_search(cid);
#endif
}

static void custom_master_disconnected(u8 cid, u8 reason)
{
    u8 prev_state;

    if (cid >= CUSTOM_MASTER_MAX_CONN) {
        return;
    }

    prev_state = s_link[cid].state;
    log_info("*************** link[%d] DISCONNECTED ***************", cid);
    log_info("link[%d] disconnected: addr:%s type:%d reason:0x%x prev state:%x con_handle:0x%x",
             cid, custom_master_addr_str(s_link[cid].peer_addr), s_link[cid].peer_addr_type,
             reason, prev_state, s_link[cid].con_handle);
    log_info("******************************************************\n");
    if (s_search_cid == cid) {
        s_search_cid = CUSTOM_MASTER_INVALID_CID;
    }
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    if (s_air_cid == cid) {
        s_air_cid = CUSTOM_MASTER_INVALID_CID;
    }
    if (s_security_cid == cid) {
        custom_master_security_wait_stop();
    }
    s_link[cid].encrypted = 0;
#endif

    s_link[cid].con_handle = 0;
    s_link[cid].att_mtu = 0;
    s_link[cid].search_pending = 0;
    memset(&s_link[cid].handle, 0, sizeof(custom_master_handle_t));
    custom_master_unbind_client_addr(cid);

    custom_master_set_state(cid, BLE_ST_DISCONN);

#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    if (s_exiting) {
        return;
    }

    /* 上层主动断开: 不回连 */
    if (prev_state == BLE_ST_SEND_DISCONN) {
        s_link[cid].reconn_pending = 0;
        s_link[cid].reconn_tries = 0;
        custom_master_next_air_op();
        return;
    }

    /* 配对/加密失败(或等待中被对端断开)导致断开: 按重试次数决定定向回连还是回退扫描 */
    if (prev_state == CUSTOM_MASTER_ST_SECURITY_WAIT &&
        s_link[cid].reconn_tries < 0xFF) {
        s_link[cid].reconn_tries++;
    }
    if (prev_state == CUSTOM_MASTER_ST_SECURITY_FAIL ||
        prev_state == CUSTOM_MASTER_ST_SECURITY_WAIT) {
        if (s_link[cid].addr_valid &&
            s_link[cid].reconn_tries < CUSTOM_DEMO_BLE_MASTER_RECONN_RETRY) {
            s_link[cid].reconn_pending = 1;
            custom_master_reconnect_kick(CUSTOM_DEMO_BLE_MASTER_RECONN_RETRY_DELAY_MS);
        } else {
            s_link[cid].reconn_pending = 0;
            log_info("RECONN: link[%d] retries exhausted, fallback to scan", cid);
            custom_master_next_air_op();
        }
        return;
    }

    s_link[cid].reconn_tries = 0;
    if (s_link[cid].addr_valid) {
        s_link[cid].reconn_pending = 1;
        log_info("RECONN: link[%d] schedule directed reconnect in %dms", cid,
                 CUSTOM_DEMO_BLE_MASTER_RECONN_DELAY_MS);
        if (s_scan_cid != CUSTOM_MASTER_INVALID_CID) {
            custom_master_scan_enable(0);
        }
        custom_master_reconnect_kick(CUSTOM_DEMO_BLE_MASTER_RECONN_DELAY_MS);
    } else {
        custom_master_next_air_op();
    }
#else
    custom_master_scan_start();
#endif
}

static void custom_master_le_meta_event(int cid, u8 *packet)
{
    u8 subevent;

    if (cid < 0) {
        return;
    }

    subevent = hci_event_le_meta_get_subevent_code(packet);
    switch (subevent) {
    case HCI_SUBEVENT_LE_CONNECTION_COMPLETE:
        custom_master_connection_complete((u8)cid, packet);
        break;
    case HCI_SUBEVENT_LE_CONNECTION_UPDATE_COMPLETE: {
        u16 conn_handle = hci_subevent_le_connection_update_complete_get_connection_handle(packet);
        u16 conn_interval = hci_subevent_le_connection_update_complete_get_conn_interval(packet);
        u16 conn_latency = hci_subevent_le_connection_update_complete_get_conn_latency(packet);
        u16 conn_timeout = hci_subevent_le_connection_update_complete_get_supervision_timeout(packet);

        log_info("link[%d] conn param update complete: handle:0x%04x "
                 "interval:%d(%dus) latency:%d timeout:%d(%dms)",
                 cid, conn_handle, conn_interval, conn_interval * 1250,
                 conn_latency, conn_timeout, conn_timeout * 10);
        break;
    }
    case HCI_SUBEVENT_LE_DATA_LENGTH_CHANGE:
        log_info("link[%d] data length change", cid);
        break;
    case HCI_SUBEVENT_LE_PHY_UPDATE_COMPLETE:
        log_info("link[%d] phy update complete", cid);
        break;
    default:
        break;
    }
}

static void custom_master_packet_handler(void *hdl, uint8_t packet_type, uint16_t channel,
        uint8_t *packet, uint16_t size)
{
    int cid = custom_master_cid_by_hdl(hdl);
    int conn_cid;
    u16 con_handle;

    (void)channel;
    (void)size;

    if (packet_type != HCI_EVENT_PACKET) {
        return;
    }

    switch (hci_event_packet_get_type(packet)) {
    case ATT_EVENT_MTU_EXCHANGE_COMPLETE:
        con_handle = little_endian_read_16(packet, 2);
        conn_cid = custom_master_cid_by_con_handle(con_handle);
        if (conn_cid >= 0) {
            s_link[conn_cid].att_mtu = att_event_mtu_exchange_complete_get_MTU(packet) -
                                       CUSTOM_MASTER_MTU_HEAD_LEN;
            log_info("link[%d] ATT_EVENT_MTU_EXCHANGE_COMPLETE, mtu:%d", conn_cid,
                     s_link[conn_cid].att_mtu);
        }
        break;

    case HCI_EVENT_ENCRYPTION_CHANGE:
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
        custom_master_encryption_change(packet, size);
#else
        log_info("link[%d] encryption change:%d", cid, packet[2]);
#endif
        break;

#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    case SM_EVENT_JUST_WORKS_REQUEST:
    case SM_EVENT_PASSKEY_DISPLAY_NUMBER:
    case SM_EVENT_PASSKEY_INPUT_NUMBER:
    case SM_EVENT_PAIR_PROCESS:
        custom_master_sm_process(cid, packet, size);
        break;
#endif

    case HCI_EVENT_LE_META:
        custom_master_le_meta_event(cid, packet);
        break;

    case HCI_EVENT_DISCONNECTION_COMPLETE:
        con_handle = little_endian_read_16(packet, 3);
        conn_cid = custom_master_cid_by_con_handle(con_handle);
        if (conn_cid >= 0) {
            custom_master_disconnected((u8)conn_cid, packet[5]);
        } else {
            log_info("disconnect unknown con_handle:0x%x reason:0x%x", con_handle, packet[5]);
        }
        break;

    case GAP_EVENT_ADVERTISING_REPORT:
        /* 扫描是全局的, 事件会广播到所有句柄, 只由正在扫描的链路处理 */
        if (cid >= 0 && cid == s_scan_cid) {
            custom_master_adv_report((adv_report_t *)&packet[2]);
        }
        break;

    default:
        break;
    }
}

/* gatt client 全局事件入口, 事件链路上不带 hdl, 只用于协议栈内部通知 */
static void custom_master_gatt_client_packet_handler(uint8_t packet_type, uint16_t channel,
        uint8_t *packet, uint16_t size)
{
    custom_master_packet_handler(NULL, packet_type, channel, packet, size);
}

/* ---------------- 初始化/退出 ---------------- */

/* 扫描中或正在建链时不允许进入低功耗; 连接建立完成后允许低功耗 */
static u8 custom_master_idle_query(void)
{
    int i;

    if (s_scan_cid != CUSTOM_MASTER_INVALID_CID) {
        return 0;
    }
    if (s_connect_timer) {
        return 0;
    }
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    /* 加密等待或回连期间不允许低功耗, 避免超时/回连被延后 */
    if (s_security_timer || s_reconnect_timer || custom_master_any_reconn_pending()) {
        return 0;
    }
#endif
    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        if (s_link[i].state == BLE_ST_CREATE_CONN) {
            return 0;
        }
    }
    return 1;
}

REGISTER_LP_TARGET(custom_ble_master_target) = {
    .name = "custom_ble_master",
    .is_idle = custom_master_idle_query,
};

static void custom_master_link_alloc(void)
{
    int i;
    void *hdl;

    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        hdl = app_ble_hdl_alloc();
        if (hdl == NULL) {
            log_info("ble hdl[%d] alloc failed", i);
            return;
        }

        app_ble_att_server_packet_handler_register(hdl, custom_master_packet_handler);
        app_ble_hci_event_callback_register(hdl, custom_master_packet_handler);
        app_ble_l2cap_packet_handler_register(hdl, custom_master_packet_handler);
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
        app_ble_sm_event_callback_register(hdl, custom_master_packet_handler);
#endif

        s_link[i].hdl = hdl;
        s_link[i].con_handle = 0;
        s_link[i].att_mtu = 0;
        custom_master_set_state((u8)i, BLE_ST_INIT_OK);
    }
}

void custom_ble_master_init(void)
{
    log_info("custom_ble_master_init, max_conn:%d", CUSTOM_MASTER_MAX_CONN);
    if (config_le_gatt_client_num == 0) {
        log_info("gatt client not enabled, skip ble master demo");
        return;
    }
    if (CUSTOM_MASTER_MAX_CONN > config_le_gatt_client_num) {
        log_info("WARN: max_conn(%d) > config_le_gatt_client_num(%d)",
                 CUSTOM_MASTER_MAX_CONN, config_le_gatt_client_num);
    }

    memset(s_link, 0, sizeof(s_link));
    s_scan_cid = CUSTOM_MASTER_INVALID_CID;
    s_search_cid = CUSTOM_MASTER_INVALID_CID;
    s_connect_timer = 0;
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    s_air_cid = CUSTOM_MASTER_INVALID_CID;
    s_security_cid = CUSTOM_MASTER_INVALID_CID;
    s_reconnect_cid = CUSTOM_MASTER_INVALID_CID;
    s_security_timer = 0;
    s_reconnect_timer = 0;
    s_exiting = 0;

    /* SM 的 IO 能力/认证要求/密钥长度由 multi_protocol_main.c 中的
     * app_ble_sm_init(IO_CAPABILITY_NO_INPUT_NO_OUTPUT,
     *                 SM_AUTHREQ_SECURE_CONNECTION | SM_AUTHREQ_BONDING, 7, 0) 完成;
     * 这里只打开"主机主动配对"和"key miss 重新配对" */
    sm_set_master_request_pair(1);
    sm_set_master_pair_redo(1);
    log_info("SEC: master auto pair enabled, security timeout:%dms",
             CUSTOM_DEMO_BLE_MASTER_SEC_TIMEOUT_MS);
#endif

    /* 从机(custom_protocol.c)与主机同时存在, 配置为 server + client */
    ble_stack_gatt_role(CUSTOM_MASTER_GATT_ROLE_BOTH);
    ble_vendor_set_default_att_mtu(CUSTOM_MASTER_ATT_MTU);
    gatt_client_init();
    gatt_client_register_packet_handler(custom_master_gatt_client_packet_handler);

    custom_master_link_alloc();

#if CUSTOM_DEMO_BLE_MASTER_TEST_EN
    custom_ble_master_test_init();
#endif

    custom_master_scan_start();
}

void custom_ble_master_exit(void)
{
    int i;

    log_info("custom_ble_master_exit");
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    s_exiting = 1;
#endif

#if CUSTOM_DEMO_BLE_MASTER_TEST_EN
    custom_ble_master_test_exit();
#endif

    if (s_connect_timer) {
        sys_timeout_del(s_connect_timer);
        s_connect_timer = 0;
    }
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    if (s_security_timer) {
        sys_timeout_del(s_security_timer);
        s_security_timer = 0;
    }
    if (s_reconnect_timer) {
        sys_timeout_del(s_reconnect_timer);
        s_reconnect_timer = 0;
    }
    s_security_cid = CUSTOM_MASTER_INVALID_CID;
    s_reconnect_cid = CUSTOM_MASTER_INVALID_CID;
    s_air_cid = CUSTOM_MASTER_INVALID_CID;
#endif
    custom_master_scan_enable(0);

    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        if (s_link[i].con_handle) {
            ble_op_disconnect(s_link[i].con_handle);
        }
        if (s_link[i].hdl) {
            app_ble_hdl_free(s_link[i].hdl);
        }
        s_link[i].hdl = NULL;
        s_link[i].con_handle = 0;
        s_link[i].state = BLE_ST_NULL;
        s_link[i].encrypted = 0;
        s_link[i].reconn_pending = 0;
        s_link[i].reconn_tries = 0;
    }

    s_recv_cb = NULL;
    s_state_cb = NULL;
    s_search_cb = NULL;
}

/* ---------------- 对外接口 ---------------- */

int custom_ble_master_scan_start(void)
{
    if (s_scan_cid != CUSTOM_MASTER_INVALID_CID) {
        return 0;
    }
    if (custom_master_idle_cid() < 0) {
        return -1;
    }
    custom_master_scan_start();
    return 0;
}

int custom_ble_master_scan_stop(void)
{
    custom_master_scan_enable(0);
    return 0;
}

int custom_ble_master_connect(u8 *addr, u8 addr_type)
{
    int cid;

    if (addr == NULL) {
        return -1;
    }

    custom_master_scan_enable(0);
    cid = custom_master_idle_cid();
    if (cid < 0) {
        log_info("no idle link to connect");
        return -2;
    }

    if (custom_master_connect_device((u8)cid, addr, addr_type) != 0) {
        return -3;
    }
    return cid;
}

int custom_ble_master_disconnect(u8 cid)
{
    if (cid >= CUSTOM_MASTER_MAX_CONN || s_link[cid].con_handle == 0) {
        return -1;
    }

    custom_master_set_state(cid, BLE_ST_SEND_DISCONN);
    ble_op_disconnect(s_link[cid].con_handle);
    return 0;
}

static void custom_master_disconnect_all_internal(void)
{
    int i;

    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        if (s_link[i].con_handle) {
            custom_ble_master_disconnect((u8)i);
        }
    }
}

int custom_ble_master_disconnect_all(void)
{
    custom_master_disconnect_all_internal();
    return 0;
}

int custom_ble_master_get_connect_num(void)
{
    int i;
    int num = 0;

    for (i = 0; i < CUSTOM_MASTER_MAX_CONN; i++) {
        if (s_link[i].con_handle) {
            num++;
        }
    }
    return num;
}

int custom_ble_master_is_connect(u8 cid)
{
    if (cid >= CUSTOM_MASTER_MAX_CONN) {
        return FALSE;
    }
    return s_link[cid].con_handle ? TRUE : FALSE;
}

int custom_ble_master_is_encrypted(u8 cid)
{
    if (cid >= CUSTOM_MASTER_MAX_CONN) {
        return FALSE;
    }
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    return s_link[cid].encrypted ? TRUE : FALSE;
#else
    return s_link[cid].con_handle ? TRUE : FALSE;
#endif
}

static int custom_master_send_data(u8 cid, u16 handle, u8 op_type, u8 *data, u16 len)
{
    u32 remain = 0;
    int ret;

    if (cid >= CUSTOM_MASTER_MAX_CONN || data == NULL || len == 0 || handle == 0) {
        return -1;
    }
    if (s_link[cid].con_handle == 0) {
        return -2;
    }
#if CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
    if (!s_link[cid].encrypted) {
        return -4;      /* 等加密完成后再发, 数据走加密链路 */
    }
#endif

    ble_op_multi_att_get_remain(s_link[cid].con_handle, &remain);
    if (len > remain) {
        log_info("link[%d] send buff full, len:%d remain:%d", cid, len, remain);
        return APP_BLE_BUFF_FULL;
    }

    ret = ble_op_multi_att_send_data(s_link[cid].con_handle, handle, data, len, op_type);
    if (ret == BLE_BUFFER_FULL) {
        return APP_BLE_BUFF_FULL;
    }
    return ret;
}

int custom_ble_master_send(u8 cid, u8 *data, u16 len)
{
    u16 handle;
    u8 op_type;

    if (cid >= CUSTOM_MASTER_MAX_CONN) {
        return -1;
    }

    /* write without response 无需对端应答, 优先使用; 没有则使用普通 write */
    if (s_link[cid].handle.write_no_respond) {
        handle = s_link[cid].handle.write_no_respond;
        op_type = ATT_OP_WRITE_WITHOUT_RESPOND;
    } else if (s_link[cid].handle.write_handle) {
        handle = s_link[cid].handle.write_handle;
        op_type = ATT_OP_WRITE;
    } else {
        log_info("link[%d] no write handle", cid);
        return -3;
    }

    return custom_master_send_data(cid, handle, op_type, data, len);
}

int custom_ble_master_send_by_handle(u8 cid, u16 handle, att_op_type_e op_type, u8 *data, u16 len)
{
    return custom_master_send_data(cid, handle, (u8)op_type, data, len);
}

int custom_ble_master_get_mtu(u8 cid)
{
    if (cid >= CUSTOM_MASTER_MAX_CONN) {
        return 0;
    }
    return s_link[cid].att_mtu;
}

u8 *custom_ble_master_get_peer_addr(u8 cid)
{
    if (cid >= CUSTOM_MASTER_MAX_CONN || s_link[cid].con_handle == 0) {
        return NULL;
    }
    return s_link[cid].peer_addr;
}

void custom_ble_master_set_target_name(const char *name)
{
    s_target_name = name;
    log_info("target name:%s", (name && name[0]) ? name : "NULL");
}

void custom_ble_master_register_recv_callback(custom_ble_master_recv_cb_t cb)
{
    s_recv_cb = cb;
}

void custom_ble_master_register_state_callback(custom_ble_master_state_cb_t cb)
{
    s_state_cb = cb;
}

void custom_ble_master_register_search_callback(custom_ble_master_search_cb_t cb)
{
    s_search_cb = cb;
}

#else /* (BT_AI_SEL_PROTOCOL & CUSTOM_DEMO_EN) && (TCFG_BLE_MASTER_MAX_CONN > 0) */

/* 主机 demo 关闭时提供空实现, 保证 multi_protocol_main.c 的调用可链接 */
void custom_ble_master_init(void)
{
}

void custom_ble_master_exit(void)
{
}

int custom_ble_master_is_encrypted(u8 cid)
{
    return FALSE;
}

#endif
