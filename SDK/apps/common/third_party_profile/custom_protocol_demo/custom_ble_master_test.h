#ifndef _CUSTOM_BLE_MASTER_TEST_H_
#define _CUSTOM_BLE_MASTER_TEST_H_

#include "system/includes.h"

/* 1: 使能主机多链路测试代码 */
#ifndef CUSTOM_DEMO_BLE_MASTER_TEST_EN
#define CUSTOM_DEMO_BLE_MASTER_TEST_EN 0
#endif

/* 1: 连接成功后周期性发送测试包并校验回环
 * 0: 只连接状态, 不发送数据, 仅统计/打印链路连接情况
 *    此时不注册收包回调, 不影响应用层自己的 notify 处理 */
#ifndef CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN
#define CUSTOM_DEMO_BLE_MASTER_TEST_LOOPBACK_EN 0
#endif

/* 搜索的从机名字 */
#ifndef CUSTOM_DEMO_BLE_MASTER_TEST_TARGET_NAME
#define CUSTOM_DEMO_BLE_MASTER_TEST_TARGET_NAME "test_123"
#endif

void custom_ble_master_test_init(void);
void custom_ble_master_test_exit(void);

#endif /* _CUSTOM_BLE_MASTER_TEST_H_ */
