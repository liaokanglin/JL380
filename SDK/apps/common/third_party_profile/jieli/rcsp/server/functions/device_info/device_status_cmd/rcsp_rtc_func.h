#ifndef __RCSP_RTC_FUNC_H__
#define __RCSP_RTC_FUNC_H__
#include "typedef.h"
#include "app_config.h"

void rcsp_update_alarm_info(void);

/*
 * APP 通过 RCSP 增删改闹钟后调用。
 *
 * 这里只改了 SDK 闹钟引擎(alarm_api.c)。UI 侧可能另有一张自己的闹钟表，
 * 需要借这个回调把 APP 的改动同步过去，否则 UI 会一直显示旧数据，
 * 而且下一次 UI 全量重建引擎时会把 APP 的改动顶掉。
 *
 * 默认空实现；手表侧在 watch_settings.c 提供强实现。
 */
void rcsp_rtc_alarm_app_changed(void);

#endif
