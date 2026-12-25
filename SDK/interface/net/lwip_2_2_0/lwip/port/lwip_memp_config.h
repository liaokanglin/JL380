#ifndef LWIP_MEMP_CONFIG_H
#define LWIP_MEMP_CONFIG_H

/*
 * lwIP 内存池运行时策略配置
 *
 * 常量由 apps/<app>/log_config/lib_net_config.c 提供:
 *   config_lwip_memp_alloc_mode
 *       0 - 静态(启动时一次性预分配全部池, 行为等同原静态池)
 *       1 - 申请一次后不释放(按需申请, 释放后保留在池内)
 *       2 - 动态申请释放(每次 malloc/free)
 *   config_lwip_memp_use_psram
 *       0 - 内部 SRAM
 *       1 - PSRAM(需 TCFG_PSRAM_DEV_ENABLE=1)
 *
 * 库内提供 weak 默认值(0/0), 未配置的工程保持原静态池行为。
 */
#define LWIP_MEMP_ALLOC_MODE_STATIC     0
#define LWIP_MEMP_ALLOC_MODE_ONCE       1
#define LWIP_MEMP_ALLOC_MODE_DYNAMIC    2

extern const int config_lwip_memp_alloc_mode;
extern const int config_lwip_memp_use_psram;

#endif /* LWIP_MEMP_CONFIG_H */
