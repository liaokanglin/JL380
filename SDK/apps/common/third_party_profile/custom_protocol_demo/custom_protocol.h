#ifndef _CUSTOM_PROTOCOL_H_
#define _CUSTOM_PROTOCOL_H_

#include "system/includes.h"
#include "btstack/le/ble_api.h"
#include "bt_common.h"

/* ---------- BLE 从机配置 ---------- */

/* ---------- BLE profile 数据与 att handl ---------- */
extern const uint8_t custom_demo_profile_data[];
extern void *custom_demo_ble_hdl;

#define ATT_CHARACTERISTIC_2a00_01_VALUE_HANDLE                0x0003
#define ATT_CHARACTERISTIC_ae01_01_VALUE_HANDLE                0x0006
#define ATT_CHARACTERISTIC_ae02_01_VALUE_HANDLE                0x0008
#define ATT_CHARACTERISTIC_ae02_01_CLIENT_CONFIGURATION_HANDLE 0x0009

void custom_demo_all_init(void);
void custom_demo_all_exit(void);
int custom_demo_adv_enable(u8 enable);
int custom_demo_ble_send(u8 *data, u32 len);
int custom_demo_ble_is_connect(void);
int custom_demo_ble_disconnect(void);
int custom_demo_ble_get_att_mtu(void);
void custom_demo_ble_set_adv_interval(u16 adv_interval);
void custom_demo_ble_set_name(const char *name);
u8 *custom_demo_ble_get_addr(void);
/**
 * @return remote_type_e 枚举值：
 *         REMOTE_TYPE_UNKNOWN(0) —— 未连接 / 配对加密尚未完成 / 对方未响应探测；
 *         REMOTE_TYPE_ANDROID(1)、REMOTE_TYPE_IOS(2)
 *
 * @note   需使能 ANCS(TRANS_ANCS_EN) 才能区分 iOS/Android
 */
int custom_demo_ble_get_remote_type(void);
/**
 * @note   param指针指向的内存的生存周期，需同蓝牙工作周期一致
 */
int custom_demo_send_request_connect_parameter(struct conn_update_param_t *param);

int custom_demo_spp_send(u8 *data, u32 len);
void custom_demo_edr_set_name(u8 *name);
void custom_demo_edr_set_addr(u8 *addr, u8 len);

#if (BT_AI_SEL_PROTOCOL & CUSTOM_DEMO_EN) && (TCFG_BLE_SLAVE_MAX_CONN > 1)
/* ---------- BLE 多从机(实现位于 custom_protocol_ble_multi.c) ---------- */
void custom_ble_multi_init(void);
void custom_ble_multi_exit(void);

/* 多从机扩展接口 (index: 0 ~ TCFG_BLE_SLAVE_MAX_CONN-1) */
int custom_demo_ble_get_connect_num(void);
int custom_demo_ble_is_connect_by_index(u8 index);
int custom_demo_ble_send_by_index(u8 index, u8 *data, u32 len);
int custom_demo_ble_disconnect_by_index(u8 index);
int custom_demo_ble_get_att_mtu_by_index(u8 index);
int custom_demo_ble_get_remote_type_by_index(u8 index);
u8 *custom_demo_ble_get_remote_addr_by_index(u8 index);
void *custom_demo_ble_get_hdl_by_index(u8 index);
#endif

#endif

