#ifndef LVGL_UI_LIB_CONFIG_H
#define LVGL_UI_LIB_CONFIG_H

/*
 * 由 src/draw/jlgpu 目录下的 .c 在 app_config.h 之后包含:
 * 当前方案可能默认使用 JLUI(TCFG_UI_ENABLE/CONFIG_LVGL_UI_ENABLE 为 0),
 * 但核心库里的 jlgpu 代码必须按 LVGL UI 使能编译, 否则这些对象为空。
 *
 * 这里先包含 app_config.h, 再用 #undef/#define 覆盖两个 UI 宏; 之后的
 * #include "app_config.h" 会被 include guard 挡住, 不会改回 0。
 * 不在命令行上加 -include: 导出工具的 CFLAGS 由所有编译行汇总, per-file
 * 参数会被误当成全局参数。
 */
#include "app_config.h"

#undef TCFG_UI_ENABLE
#define TCFG_UI_ENABLE 1

#undef CONFIG_LVGL_UI_ENABLE
#define CONFIG_LVGL_UI_ENABLE 1

#endif /* LVGL_UI_LIB_CONFIG_H */
