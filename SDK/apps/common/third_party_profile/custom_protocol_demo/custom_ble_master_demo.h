#ifndef _CUSTOM_BLE_MASTER_DEMO_H_
#define _CUSTOM_BLE_MASTER_DEMO_H_

#include "system/includes.h"
#include "ble_user.h"
#include "btstack/le/att.h"

/* ---------- BLE 主机(多连接) demo 配置 ---------- */
/* 默认搜索的设备名; 为 NULL 时使用 bt_get_local_name(), 两块相同固件的板子上电后可互连;
 * 运行时可通过 custom_ble_master_set_target_name() 修改 */
#ifndef CUSTOM_DEMO_BLE_MASTER_TARGET_NAME
#define CUSTOM_DEMO_BLE_MASTER_TARGET_NAME NULL
#endif

/* ---------- 配对/加密/绑定/回连配置 ---------- */
/* 1: 主机连接后主动配对/加密, 加密完成后再搜索 profile; 0: 保持原有明文流程 */
#ifndef CUSTOM_DEMO_BLE_MASTER_SECURITY_EN
#define CUSTOM_DEMO_BLE_MASTER_SECURITY_EN            0
#endif
/* 连接后等待加密完成的超时时间(ms), 超时断开重连 */
#ifndef CUSTOM_DEMO_BLE_MASTER_SEC_TIMEOUT_MS
#define CUSTOM_DEMO_BLE_MASTER_SEC_TIMEOUT_MS         10000
#endif
/* 断线后首次定向回连延迟(ms) */
#ifndef CUSTOM_DEMO_BLE_MASTER_RECONN_DELAY_MS
#define CUSTOM_DEMO_BLE_MASTER_RECONN_DELAY_MS        500
#endif
/* 定向回连最大尝试次数, 超过后回退扫描 */
#ifndef CUSTOM_DEMO_BLE_MASTER_RECONN_RETRY
#define CUSTOM_DEMO_BLE_MASTER_RECONN_RETRY           3
#endif
/* 定向回连失败后的重试间隔(ms) */
#ifndef CUSTOM_DEMO_BLE_MASTER_RECONN_RETRY_DELAY_MS
#define CUSTOM_DEMO_BLE_MASTER_RECONN_RETRY_DELAY_MS  500
#endif

/* 收到主机 notify/indicate 数据时的回调, cid 为链路索引 */
typedef void (*custom_ble_master_recv_cb_t)(u8 cid, u8 *data, u16 len);
/* 主机链路状态变化回调, cid 为链路索引, state 为 ble_state_e */
typedef void (*custom_ble_master_state_cb_t)(u8 cid, ble_state_e state);
/* 搜索结果回调: cid 为链路索引, result 仅在回调期间有效, 需要的数据请自行保存 */
typedef void (*custom_ble_master_search_cb_t)(u8 cid, const search_result_t *result);

/* 初始化/退出 BLE 主机, 初始化后按默认配置自动开始扫描 */
void custom_ble_master_init(void);
void custom_ble_master_exit(void);

/* 扫描控制; start 会在空闲链路上开启扫描, 没有空闲链路时返回非 0 */
int custom_ble_master_scan_start(void);
int custom_ble_master_scan_stop(void);

/* 指定地址发起连接, 成功返回链路索引, 失败返回负值 */
int custom_ble_master_connect(u8 *addr, u8 addr_type);
/* 断开指定链路/全部链路 */
int custom_ble_master_disconnect(u8 cid);
int custom_ble_master_disconnect_all(void);

/* 已连接的链路数量 / 指定链路是否已连接 */
int custom_ble_master_get_connect_num(void);
int custom_ble_master_is_connect(u8 cid);
/* 指定链路是否已完成加密; 安全功能关闭时, 已连接即返回 TRUE */
int custom_ble_master_is_encrypted(u8 cid);
/* 向指定链路发送数据(优先使用 write without response), 返回 0 成功;
 * len 不应超过 custom_ble_master_get_mtu() 返回的 MTU payload */
int custom_ble_master_send(u8 cid, u8 *data, u16 len);

/* 使用指定的 handle 和 ATT 操作类型发送数据; */
int custom_ble_master_send_by_handle(u8 cid, u16 handle, att_op_type_e op_type, u8 *data, u16 len);
/* 获取链路协商后的 ATT MTU payload(已减去 3 字节 ATT 头), 0 表示未协商 */
int custom_ble_master_get_mtu(u8 cid);
/* 获取链路对端地址, 未连接返回 NULL */
u8 *custom_ble_master_get_peer_addr(u8 cid);

/* 设置扫描匹配的设备名; name 为 NULL 或空串时使用本机蓝牙名(bt_get_local_name()) */
void custom_ble_master_set_target_name(const char *name);
void custom_ble_master_register_recv_callback(custom_ble_master_recv_cb_t cb);
void custom_ble_master_register_state_callback(custom_ble_master_state_cb_t cb);
void custom_ble_master_register_search_callback(custom_ble_master_search_cb_t cb);

#endif /* _CUSTOM_BLE_MASTER_DEMO_H_ */
