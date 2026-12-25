#include "app_config.h"
#include "app_msg.h"
#include "bt_tws.h"
#include "app_main.h"
#include "btstack/avctp_user.h"
#include "multi_protocol_main.h"
#include "custom_protocol.h"
#include "bt_common.h"

#if 1
#define log_info(x, ...)       printf("[CUST-MBLE]" x " ", ## __VA_ARGS__)
#define log_info_hexdump       put_buf
#else
#define log_info(...)
#define log_info_hexdump(...)
#endif


#if (BT_AI_SEL_PROTOCOL & CUSTOM_DEMO_EN) && (TCFG_BLE_SLAVE_MAX_CONN > 1)

extern int bt_modify_name(u8 *new_name);


static u16 custom_adv_interval_min = 150;

static void connection_update_complete_success(u8 *packet)
{
    int con_handle, conn_interval, conn_latency, conn_timeout;

    con_handle = hci_subevent_le_connection_update_complete_get_connection_handle(packet);
    conn_interval = hci_subevent_le_connection_update_complete_get_conn_interval(packet);
    conn_latency = hci_subevent_le_connection_update_complete_get_conn_latency(packet);
    conn_timeout = hci_subevent_le_connection_update_complete_get_supervision_timeout(packet);

    log_info("conn_interval = %d\n", conn_interval);
    log_info("conn_latency = %d\n", conn_latency);
    log_info("conn_timeout = %d\n", conn_timeout);
}

static u8 custom_fill_adv_data(u8 *adv_data)
{
    u8 offset = 0;
    if (offset > ADV_RSP_PACKET_MAX) {
        puts("***adv_data overflow!!!!!!\n");
        return 0;
    }
    return offset;
}

static u8 custom_fill_rsp_data(u8 *rsp_data)
{
    u8 offset = 0;
    const char *name_p = bt_get_local_name();
    int name_len = strlen(name_p);
    offset += make_eir_packet_data(&rsp_data[offset], offset, HCI_EIR_DATATYPE_COMPLETE_LOCAL_NAME, (void *)name_p, name_len);
    if (offset > ADV_RSP_PACKET_MAX) {
        puts("***rsp_data overflow!!!!!!\n");
        return 0;
    }
    return offset;
}


/*************************************************
              多从机(多连接)实现
*************************************************/

/* 每条 BLE 链路的上下文 */
typedef struct {
    void *hdl;                      /* app_ble 句柄, NULL 表示未分配 */
    u16 con_handle;                 /* 本端缓存, 由回调维护(不能实时查询, 见断开时序) */
    u16 att_mtu;                    /* 已减去 ATT 头长度, 0 表示未协商 */
    u8 remote_addr[6];              /* 对端(手机)MAC 地址 */
    u8 remote_addr_vaild;           /* 对端地址是否有效 */
    remote_type_e remote_type;      /* 对端系统类型 */
} custom_ble_link_t;

static custom_ble_link_t custom_ble_link[TCFG_BLE_SLAVE_MAX_CONN];

static void custom_demo_multi_adv_update(void);
static void custom_demo_multi_adv_restart(void);
static void custom_ble_multi_init(void);
static void custom_ble_multi_exit(void);

static void custom_cbk_packet_handler(void *hdl, uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static uint16_t custom_att_read_callback(void *hdl, hci_con_handle_t connection_handle, uint16_t att_handle, uint16_t offset, uint8_t *buffer, uint16_t buffer_size);
static int custom_att_write_callback(void *hdl, hci_con_handle_t connection_handle, uint16_t att_handle, uint16_t transaction_mode, uint16_t offset, uint8_t *buffer, uint16_t buffer_size);
static void ble_att_check_remote_result(u16 con_handle, remote_type_e remote_type);


/* 按句柄定位链路索引, -1 表示未找到 */
static int custom_ble_link_idx_by_hdl(void *hdl)
{
    int i;

    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        if (custom_ble_link[i].hdl == hdl) {
            return i;
        }
    }
    return -1;
}

/* 第一条已连接链路的索引, -1 表示当前无连接 */
static int custom_ble_link_idx_connected(void)
{
    int i;

    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        if (custom_ble_link[i].hdl && custom_ble_link[i].con_handle) {
            return i;
        }
    }
    return -1;
}

/* 打印所有 BLE 链路状态, 便于确认当前哪条链路在广播 */
static void custom_ble_link_state_dump(const char *tag)
{
    int i;

    log_info("---- ble link state [%s] ----", tag);
    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        void *hdl = custom_ble_link[i].hdl;

        if (hdl == NULL) {
            log_info("link[%d]: not alloc", i);
            continue;
        }
        log_info("link[%d]: con_handle=0x%x, adv=%d, adv_handle=%d",
                 i, custom_ble_link[i].con_handle,
                 app_ble_adv_state_get(hdl), app_ble_adv_handle_get(hdl));
    }
}

static void custom_ble_link_adv_start(int idx)
{
    void *hdl = custom_ble_link[idx].hdl;
    u8 adv_data[ADV_RSP_PACKET_MAX] = {0};
    u8 rsp_data[ADV_RSP_PACKET_MAX] = {0};
    u8 len;

    if (hdl == NULL) {
        return;
    }

    app_ble_set_adv_param(hdl, custom_adv_interval_min, ADV_IND, ADV_CHANNEL_ALL);

    len = custom_fill_adv_data(adv_data);
    if (len) {
        app_ble_adv_data_set(hdl, adv_data, len);
    }
    len = custom_fill_rsp_data(rsp_data);
    if (len) {
        app_ble_rsp_data_set(hdl, rsp_data, len);
    }

    app_ble_adv_enable(hdl, 1);

    log_info("link[%d] adv start, hdl=%08x, adv_handle=%d, addr:",
             idx, (u32)hdl, app_ble_adv_handle_get(hdl));
    put_buf(app_ble_adv_addr_get(hdl), 6);
}

/*
 * 轮流广播: 保证最多只有一个"未连接"的句柄在广播。
 * 连接完成/断开后调用, 让空闲句柄接管广播, 使后续手机仍能扫描到设备。
 */
static void custom_demo_multi_adv_update(void)
{
    int adv_idx = -1;
    int idle_idx = -1;
    int i;

    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        void *hdl = custom_ble_link[i].hdl;

        if (hdl == NULL || custom_ble_link[i].con_handle) {
            continue;
        }
        if (idle_idx < 0) {
            idle_idx = i;
        }
        if (adv_idx < 0 && app_ble_adv_state_get(hdl)) {
            adv_idx = i;
        }
    }

    if (adv_idx >= 0) {
        return;     /* 已有空闲句柄在广播, 保持不变, 避免广播抖动 */
    }
    if (idle_idx < 0) {
        log_info("adv update: all %d link(s) connected, no adv", TCFG_BLE_SLAVE_MAX_CONN);
        return;     /* 所有句柄都已连接, 无需广播 */
    }

    custom_ble_link_adv_start(idle_idx);
}

/* 广播参数(名称/间隔)变化后重开广播: 先停掉空闲句柄的广播, 再由 update 重新填数据开启 */
static void custom_demo_multi_adv_restart(void)
{
    int i;

    log_info("adv restart: name/interval changed, interval=%d", custom_adv_interval_min);
    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        void *hdl = custom_ble_link[i].hdl;

        if (hdl && !custom_ble_link[i].con_handle && app_ble_adv_state_get(hdl)) {
            log_info("link[%d] adv stop (restart)", i);
            app_ble_adv_enable(hdl, 0);
        }
    }

    custom_demo_multi_adv_update();
}

static void custom_ble_link_connect_complete(int idx, u8 *packet)
{
    if (idx < 0) {
        return;
    }

    custom_ble_link[idx].con_handle = little_endian_read_16(packet, 4);
    custom_ble_link[idx].att_mtu = 0;
    custom_ble_link[idx].remote_type = REMOTE_TYPE_UNKNOWN;
    /* 对端地址直接取自连接完成事件(偏移8, 6字节), 与单连接实现一致 */
    memcpy(custom_ble_link[idx].remote_addr, &packet[8], 6);
    custom_ble_link[idx].remote_addr_vaild = 1;

    log_info("link[%d] HCI_SUBEVENT_LE_CONNECTION_COMPLETE: con_handle %0x", idx, custom_ble_link[idx].con_handle);
    put_buf(custom_ble_link[idx].remote_addr, 6);

    custom_demo_multi_adv_update();
    custom_ble_link_state_dump("connected");
}

static void custom_ble_link_disconnect_complete(int idx, u8 reason)
{
    if (idx >= 0) {
        log_info("link[%d] con_handle:0x%x HCI_EVENT_DISCONNECTION_COMPLETE : %0x", idx, custom_ble_link[idx].con_handle, reason);
        custom_ble_link[idx].con_handle = 0;
        custom_ble_link[idx].att_mtu = 0;
        custom_ble_link[idx].remote_addr_vaild = 0;
        custom_ble_link[idx].remote_type = REMOTE_TYPE_UNKNOWN;
    }

    custom_demo_multi_adv_update();
    custom_ble_link_state_dump("disconnected");
}

static void custom_cbk_packet_handler(void *hdl, uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
    int idx = custom_ble_link_idx_by_hdl(hdl);
    u16 con_handle;

    if (packet_type != HCI_EVENT_PACKET) {
        return;
    }

    switch (hci_event_packet_get_type(packet)) {
    case ATT_EVENT_CAN_SEND_NOW:
        log_info("ATT_EVENT_CAN_SEND_NOW");
        break;

    case ATT_EVENT_MTU_EXCHANGE_COMPLETE:
        if (idx >= 0) {
            custom_ble_link[idx].att_mtu = att_event_mtu_exchange_complete_get_MTU(packet) - 3;
            log_info("link[%d] ATT MTU:%d", idx, custom_ble_link[idx].att_mtu);
        }
        break;

    case HCI_EVENT_ENCRYPTION_CHANGE:
        con_handle = little_endian_read_16(packet, 3);
        log_info("HCI_EVENT_ENCRYPTION_CHANGE= %d\n", packet[2]);
        if (packet[2] == 0) {
            /* 配对加密完成后再探测对端系统类型 */
            att_server_set_check_remote(con_handle, ble_att_check_remote_result);
        }
        break;

    case HCI_EVENT_LE_META:
        switch (hci_event_le_meta_get_subevent_code(packet)) {
        case HCI_SUBEVENT_LE_CONNECTION_COMPLETE:
            custom_ble_link_connect_complete(idx, packet);
            break;
        case L2CAP_EVENT_CONNECTION_PARAMETER_UPDATE_RESPONSE:
            con_handle = little_endian_read_16(packet, 4);
            log_info("link[%d] L2CAP_EVENT_CONNECTION_PARAMETER_UPDATE_RESPONSE %0x", idx, con_handle);
            break;
        case HCI_SUBEVENT_LE_CONNECTION_UPDATE_COMPLETE:
            log_info("link[%d] HCI_SUBEVENT_LE_CONNECTION_UPDATE_COMPLETE", idx);
            connection_update_complete_success(packet);
            break;
        default:
            break;
        }
        break;

    case HCI_EVENT_DISCONNECTION_COMPLETE:
        custom_ble_link_disconnect_complete(idx, packet[5]);
        break;

    default:
        break;
    }
}

static uint16_t custom_att_read_callback(void *hdl, hci_con_handle_t connection_handle, uint16_t att_handle, uint16_t offset, uint8_t *buffer, uint16_t buffer_size)
{
    uint16_t att_value_len = 0;
    uint16_t handle = att_handle;

    log_info("<-------------read_callback, handle= 0x%04x,buffer= %08x", handle, (u32)buffer);
    switch (handle) {
    case ATT_CHARACTERISTIC_2a00_01_VALUE_HANDLE: {
        const char *gap_name = bt_get_local_name();
        att_value_len = strlen(gap_name);
        if ((offset >= att_value_len) || (offset + buffer_size) > att_value_len) {
            break;
        }
        if (buffer) {
            memcpy(buffer, &gap_name[offset], buffer_size);
            att_value_len = buffer_size;
        }
        break;
    }
    case ATT_CHARACTERISTIC_ae02_01_CLIENT_CONFIGURATION_HANDLE:
        if (buffer) {
            /* CCC 按连接保存, 多连接下必须带 connection_handle 查询 */
            buffer[0] = multi_att_get_ccc_config(connection_handle, handle);
            buffer[1] = 0;
        }
        att_value_len = 2;
        break;
    default:
        break;
    }

    return att_value_len;
}

static int custom_att_write_callback(void *hdl, hci_con_handle_t connection_handle, uint16_t att_handle, uint16_t transaction_mode, uint16_t offset, uint8_t *buffer, uint16_t buffer_size)
{
    int idx = custom_ble_link_idx_by_hdl(hdl);
    uint16_t handle = att_handle;

    log_info("<-------------write_callback, hdl=%08x, handle= 0x%04x, size= %d", (u32)hdl, handle, buffer_size);
    switch (handle) {
    case ATT_CHARACTERISTIC_ae01_01_VALUE_HANDLE:
        log_info("link[%d] rx(%d):\n", idx, buffer_size);
        put_buf(buffer, buffer_size);
        // test: 用同一条链路回传数据给主机
        if (idx >= 0) {
            custom_demo_ble_send_by_index((u8)idx, buffer, buffer_size);
        }
        break;
    case ATT_CHARACTERISTIC_ae02_01_CLIENT_CONFIGURATION_HANDLE:
        log_info("\nlink[%d] write ccc:%04x, %02x\n", idx, handle, buffer[0]);
        multi_att_set_ccc_config(connection_handle, handle, buffer[0]);
        break;
    default:
        break;
    }

    return 0;
}

static void ble_att_check_remote_result(u16 con_handle, remote_type_e remote_type)
{
    int i;

    log_info("con_handle %d: remote_type= %d\n", con_handle, remote_type);
    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        if (custom_ble_link[i].con_handle == con_handle) {
            custom_ble_link[i].remote_type = remote_type;
            break;
        }
    }
}


/***************** 与单从机模式同名的对外接口 *****************/

int custom_demo_adv_enable(u8 enable)
{
    int i;

    log_info("custom_demo_adv_enable: %d", enable);
    if (enable) {
        custom_demo_multi_adv_update();
    } else {
        for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
            void *hdl = custom_ble_link[i].hdl;

            if (hdl && !custom_ble_link[i].con_handle && app_ble_adv_state_get(hdl)) {
                log_info("link[%d] adv stop", i);
                app_ble_adv_enable(hdl, 0);
            }
        }
    }
    custom_ble_link_state_dump(enable ? "adv_enable" : "adv_disable");
    return 0;
}

int custom_demo_ble_send(u8 *data, u32 len)
{
    int idx = custom_ble_link_idx_connected();

    if (idx < 0) {
        log_info("custom_demo_ble_send: no ble link connected\n");
        return -1;
    }
    return custom_demo_ble_send_by_index((u8)idx, data, len);
}

int custom_demo_ble_is_connect(void)
{
    return (custom_ble_link_idx_connected() >= 0) ? TRUE : FALSE;
}

int custom_demo_ble_disconnect(void)
{
    int i;

    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        if (custom_ble_link[i].hdl && app_ble_get_hdl_con_handle(custom_ble_link[i].hdl)) {
            app_ble_disconnect(custom_ble_link[i].hdl);
        }
    }
    return 0;
}

int custom_demo_ble_get_att_mtu(void)
{
    int idx = custom_ble_link_idx_connected();

    return (idx >= 0) ? custom_ble_link[idx].att_mtu : 0;
}

void custom_demo_ble_set_adv_interval(u16 adv_interval)
{
    custom_adv_interval_min = adv_interval;
    custom_demo_multi_adv_restart();
}

void custom_demo_ble_set_name(const char *name)
{
    bt_modify_name((u8 *)name);
    custom_demo_multi_adv_restart();
}

u8 *custom_demo_ble_get_addr(void)
{
    if (custom_ble_link[0].hdl == NULL) {
        return NULL;
    }
    return app_ble_adv_addr_get(custom_ble_link[0].hdl);
}

int custom_demo_ble_get_remote_type(void)
{
    int idx = custom_ble_link_idx_connected();

    return (idx >= 0) ? custom_ble_link[idx].remote_type : REMOTE_TYPE_UNKNOWN;
}

int custom_demo_send_request_connect_parameter(struct conn_update_param_t *param)
{
    int i;
    int ret = BLE_CMD_STACK_NOT_RUN;

    if (param == NULL) {
        return BLE_CMD_PARAM_ERROR;
    }

    log_info("update_request:-%d-%d-%d-%d-\n", param->interval_min, param->interval_max, param->latency, param->timeout);
    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        u16 con_handle = app_ble_get_hdl_con_handle(custom_ble_link[i].hdl);

        if (con_handle) {
            ret = ble_user_cmd_prepare(BLE_CMD_REQ_CONN_PARAM_UPDATE, 2, con_handle, param);
        }
    }
    return ret;
}


/***************** 多从机扩展接口 *****************/

int custom_demo_ble_get_connect_num(void)
{
    int i;
    int num = 0;

    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        if (custom_ble_link[i].hdl && custom_ble_link[i].con_handle) {
            num++;
        }
    }
    return num;
}

int custom_demo_ble_is_connect_by_index(u8 index)
{
    if (index >= TCFG_BLE_SLAVE_MAX_CONN) {
        return FALSE;
    }
    return (custom_ble_link[index].hdl && custom_ble_link[index].con_handle) ? TRUE : FALSE;
}

int custom_demo_ble_send_by_index(u8 index, u8 *data, u32 len)
{
    int ret;

    if (index >= TCFG_BLE_SLAVE_MAX_CONN || custom_ble_link[index].hdl == NULL) {
        return -1;
    }

    ret = app_ble_att_send_data(custom_ble_link[index].hdl, ATT_CHARACTERISTIC_ae02_01_VALUE_HANDLE, data, len, ATT_OP_AUTO_READ_CCC);
    if (ret) {
        log_info("link[%d] send fail\n", index);
    }
    return ret;
}

int custom_demo_ble_disconnect_by_index(u8 index)
{
    if (index >= TCFG_BLE_SLAVE_MAX_CONN || custom_ble_link[index].hdl == NULL) {
        return -1;
    }
    if (app_ble_get_hdl_con_handle(custom_ble_link[index].hdl)) {
        app_ble_disconnect(custom_ble_link[index].hdl);
    }
    return 0;
}

int custom_demo_ble_get_att_mtu_by_index(u8 index)
{
    if (index >= TCFG_BLE_SLAVE_MAX_CONN) {
        return 0;
    }
    return custom_ble_link[index].att_mtu;
}

int custom_demo_ble_get_remote_type_by_index(u8 index)
{
    if (index >= TCFG_BLE_SLAVE_MAX_CONN) {
        return REMOTE_TYPE_UNKNOWN;
    }
    return custom_ble_link[index].remote_type;
}

u8 *custom_demo_ble_get_remote_addr_by_index(u8 index)
{
    if (index >= TCFG_BLE_SLAVE_MAX_CONN || !custom_ble_link[index].remote_addr_vaild) {
        return NULL;
    }
    return custom_ble_link[index].remote_addr;
}

void *custom_demo_ble_get_hdl_by_index(u8 index)
{
    if (index >= TCFG_BLE_SLAVE_MAX_CONN) {
        return NULL;
    }
    return custom_ble_link[index].hdl;
}


/***************** 多从机初始化/退出 *****************/

static void custom_ble_multi_init(void)
{
    ASSERT((TCFG_BLE_SLAVE_MAX_CONN <= config_btctler_le_hw_nums) && (TCFG_BLE_SLAVE_MAX_CONN <= config_le_hci_connection_num));
    u8 ble_addr[6] = {0};
#if TCFG_BT_BLE_BREDR_SAME_ADDR
    memcpy(ble_addr, (void *)bt_get_mac_addr(), 6);
#else
    bt_make_ble_address(ble_addr, (void *)bt_get_mac_addr());
#endif

    int i;

    log_info("custom_ble_multi_init, max_conn=%d\n", TCFG_BLE_SLAVE_MAX_CONN);
    log_info("ble addr:");
    put_buf((uint8_t *)ble_addr, 6);

    if (config_le_gatt_server_num < TCFG_BLE_SLAVE_MAX_CONN) {
        log_info("WARN: config_le_gatt_server_num(%d) < TCFG_BLE_SLAVE_MAX_CONN(%d)\n",
                 config_le_gatt_server_num, TCFG_BLE_SLAVE_MAX_CONN);
    }

    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        void *hdl;

        if (custom_ble_link[i].hdl) {
            continue;
        }

        hdl = app_ble_hdl_alloc();
        if (hdl == NULL) {
            log_info("ble hdl[%d] alloc err !\n", i);
            return;
        }

        /* 所有句柄使用同一 MAC, 轮流广播, 手机扫描时设备只出现一次 */
        app_ble_set_mac_addr(hdl, (void *)ble_addr);
        app_ble_profile_set(hdl, custom_demo_profile_data);
        app_ble_att_read_callback_register(hdl, custom_att_read_callback);
        app_ble_att_write_callback_register(hdl, custom_att_write_callback);
        app_ble_att_server_packet_handler_register(hdl, custom_cbk_packet_handler);
        app_ble_hci_event_callback_register(hdl, custom_cbk_packet_handler);
        app_ble_l2cap_packet_handler_register(hdl, custom_cbk_packet_handler);

        custom_ble_link[i].hdl = hdl;
        custom_ble_link[i].con_handle = 0;
        custom_ble_link[i].att_mtu = 0;
        custom_ble_link[i].remote_addr_vaild = 0;
        custom_ble_link[i].remote_type = REMOTE_TYPE_UNKNOWN;
    }

    custom_demo_ble_hdl = custom_ble_link[0].hdl;   /* 兼容其它模块对首条链路的引用 */
    custom_demo_multi_adv_update();
    custom_ble_link_state_dump("init");
}

static void custom_ble_multi_exit(void)
{
    int i;

    log_info("custom_ble_multi_exit\n");
    for (i = 0; i < TCFG_BLE_SLAVE_MAX_CONN; i++) {
        void *hdl = custom_ble_link[i].hdl;

        if (hdl == NULL) {
            continue;
        }
        if (app_ble_get_hdl_con_handle(hdl)) {
            app_ble_disconnect(hdl);
        }
        app_ble_hdl_free(hdl);

        custom_ble_link[i].hdl = NULL;
        custom_ble_link[i].con_handle = 0;
        custom_ble_link[i].att_mtu = 0;
        custom_ble_link[i].remote_addr_vaild = 0;
    }
    custom_demo_ble_hdl = NULL;
}

#endif /* (BT_AI_SEL_PROTOCOL & CUSTOM_DEMO_EN) && (TCFG_BLE_SLAVE_MAX_CONN > 1) */
