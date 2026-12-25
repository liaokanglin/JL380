#ifndef __UI_LP_POLICY_H__
#define __UI_LP_POLICY_H__

#include <stdint.h>

/*
 * UI 低功耗纯策略（无 SDK 依赖，供固件与主机单测共用）。
 * 只做 DEEP_SLEEP：display_on=0 时返回 1（走原灭屏路径）。
 */
struct ui_lp_policy_input {
    uint8_t  enabled;
    uint8_t  display_on;
    uint8_t  ramless;
    uint8_t  ds_hold;
    uint8_t  ds_reinit;
    uint8_t  touch_down;
    uint8_t  key_down;
    uint16_t idle_cnt;
    uint32_t elapsed_ms;
    uint32_t delay_ms;
};

static inline uint8_t ui_lp_policy_allow(const struct ui_lp_policy_input *in)
{
    if (!in) {
        return 0;
    }
    if (!in->display_on) {
        return 1;
    }
    if (!in->enabled) {
        return 0;
    }
    if (in->ramless) {
        return 0;
    }
    if (!in->ds_hold && !in->ds_reinit) {
        return 0;
    }
    if (in->touch_down || in->key_down || in->idle_cnt) {
        return 0;
    }
    if (in->elapsed_ms < in->delay_ms) {
        return 0;
    }
    return 1;
}

#endif
