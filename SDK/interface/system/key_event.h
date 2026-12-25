#ifndef KEY_EVENT_H
#define KEY_EVENT_H

#include "system/event.h"

/*
 * 按键事件来源（4 字符码）。KEY_EVENT_FROM_TWS 定义在 system/event.h。
 * 键值宏（KEY_POWER 等）由 apps/common/device/key/key_driver.h 提供，
 * 本头文件不重复定义。
 */
#ifndef KEY_EVENT_FROM_KEY
#define KEY_EVENT_FROM_KEY     (('K' << 24) | ('E' << 16) | ('Y' << 8) | '\0')
#endif

#ifndef KEY_EVENT_FROM_USER
#define KEY_EVENT_FROM_USER    (('K' << 24) | ('U' << 16) | ('S' << 8) | '\0')
#endif

/*
 * 事件总线上的按键动作枚举（SYS_KEY_EVENT payload 使用）。
 * interface/ui/jlui/ui/ui_core.h 直接包含本头文件复用该枚举。
 */
enum key_event_action {
    KEY_EVENT_CLICK = 0,
    KEY_EVENT_LONG,
    KEY_EVENT_HOLD,
    KEY_EVENT_UP,
    KEY_EVENT_DOWN,
    KEY_EVENT_DOUBLE_CLICK,
    KEY_EVENT_TRIPLE_CLICK,
    KEY_EVENT_FOURTH_CLICK,
    KEY_EVENT_FIRTH_CLICK,
    KEY_EVENT_RDEC_ROTATE,
    KEY_EVENT_RDEC_UP,
    KEY_EVENT_RDEC_DOWN,
    KEY_EVENT_USER,
    KEY_EVENT_MAX,
};

/* 该结构体同时被按键驱动（key_driver.h）和事件总线（SYS_KEY_EVENT payload）
 * 使用，定义以驱动侧布局为准。key_driver.h 直接包含本头文件，不再重复定义。 */
struct key_event {
    u8 init;
    u8 type;
    u8 event;
    s8 value;
    u8 long_time;
    u32 tmr;
};

void sys_key_event_disable(void);

void sys_key_event_enable(void);

void sys_key_event_filter_disable(void);

void sys_key_event_filter_enable(void);

int sys_key_event_notify(int from, struct key_event *event);

int sys_key_event_notify_no_filter(int from, struct key_event *event);

#endif /* KEY_EVENT_H */
