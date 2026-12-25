#ifndef _TP_DRIVE_H_
#define _TP_DRIVE_H_

#include "generic/typedef.h"

#define TP_CHECK_OK           0
#define TP_CHECK_IOERR       (-1)
#define TP_CHECK_MISMATCH    (-2)
#define TP_CHECK_UNCONFIGURED (-3)
#define TP_CHECK_UNKNOWN_ID  (-4)
#define TP_MAX_DRIVES        8

struct tp_point {
    s16 x;
    s16 y;
    u8  pressed;
};

struct tp_config {
    u16 vk_x;
    u16 vk_y;
    u8  x_mirror;
    u8  y_mirror;
    u8  sw_x_y;
    u8  tp_fps;
    u16 vk_x_move;
    u16 vk_y_move;
    u16 vk_x_y_diff;
    u16 energy_xdistance;
    u16 energy_ydistance;
    u8  hold_move_tolerance;
    u8  hold_count;
    u8  single_sliding;
    u8  use_global_move_filter;
    u16 move_filter_distance;
    u8  lvgl_rotate;
    u8  sleep_release_bus;
    u8  sleep_highz_reset;
    u8  sleep_highz_int;
    u8  lp_use_ui_idle;
    u8  recover_on_ioerr;
};

struct tp_drive {
    const char *name;
    u8   probe_priority;
    void (*reset)(void);
    int (*check_id)(void);
    int (*probe_recover)(void);
    int (*hw_init)(void);
    int (*hw_recover)(void);
    void (*hw_deinit)(void);
    int (*read_point)(struct tp_point *pt);
    void (*enter_sleep)(void);
    void (*exit_sleep)(void);
    const struct tp_config config;
};

#define REGISTER_TP_DEVICE(tp) \
    const struct tp_drive tp sec(.tp_device_info) __attribute__((used))

extern const struct tp_drive tp_device_begin[];
extern const struct tp_drive tp_device_end[];

static inline u32 tp_drive_count(void)
{
    return (u32)(tp_device_end - tp_device_begin);
}

void tp_ui_lock_begin(void);
void tp_ui_lock_end(void);

#ifndef TCFG_TP_DEBUG_LOG
#define TCFG_TP_DEBUG_LOG 0
#endif

#if TCFG_TP_DEBUG_LOG
#define TP_DBG(fmt, ...) printf("[TP_DBG] " fmt "\n", ##__VA_ARGS__)
#else
#define TP_DBG(fmt, ...) do {} while (0)
#endif

#if TCFG_TP_DEBUG_LOG || TCFG_UI_LP_AUTOTEST
#define TP_DBG_RECOVER(fmt, ...) printf(fmt "\n", ##__VA_ARGS__)
#else
#define TP_DBG_RECOVER(fmt, ...) do {} while (0)
#endif

#if TCFG_TP_COMMON_EN && ( \
    (defined TCFG_TP_AXS5106_ENABLE && TCFG_TP_AXS5106_ENABLE) || \
    (defined TCFG_TP_BL6133_ENABLE && TCFG_TP_BL6133_ENABLE) || \
    (defined TCFG_TP_CST3530_ENABLE && TCFG_TP_CST3530_ENABLE) || \
    (defined TCFG_TP_CST816S_ENABLE && TCFG_TP_CST816S_ENABLE) || \
    (defined TCFG_TP_FT6336G_ENABLE && TCFG_TP_FT6336G_ENABLE) || \
    (defined TCFG_TP_IT7259E_ENABLE && TCFG_TP_IT7259E_ENABLE))
#error "Unmigrated TP driver enabled with TCFG_TP_COMMON_EN=1; set TCFG_TP_COMMON_EN=0"
#endif

#endif
