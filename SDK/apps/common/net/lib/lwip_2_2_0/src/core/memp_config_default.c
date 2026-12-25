/**
 * @file
 * lwIP 内存池策略的默认配置
 *
 * 这两个常量通常由 apps/<app>/log_config/lib_net_config.c 以强符号提供。
 * 本文件单独成目标文件, 放在归档中: 只有当应用工程没有定义对应符号时,
 * 链接器才会把本成员从 lwip_2_2_0.a 中抽取出来, 从而保证:
 *   1) 未配置的工程保持原静态池行为;
 *   2) 已配置的工程不会因为 LTO 折叠到 weak 默认值而失效。
 */

#include "lwip_memp_config.h"

/* 0 - 静态等价(启动预分配), 1 - 按需申请不释放, 2 - 动态申请释放 */
__attribute__((weak)) const int config_lwip_memp_alloc_mode = LWIP_MEMP_ALLOC_MODE_STATIC;

/* 0 - 内部 SRAM, 1 - PSRAM */
__attribute__((weak)) const int config_lwip_memp_use_psram = 0;
