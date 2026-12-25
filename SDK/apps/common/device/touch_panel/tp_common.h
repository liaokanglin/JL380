#ifndef _TP_COMMON_H_
#define _TP_COMMON_H_

#include "tp_api.h"

struct touch_event;

int  tp_common_post_event(struct touch_event *e);
void tp_common_start(void);
void tp_common_stop(void);
u8   tp_common_is_idle(void);
u32  tp_common_last_alive_ms(void);
void tp_common_reset_input_state(u8 keep_last);
u8   tp_common_task_started(void);
u8   tp_is_active(void);
u8   tp_is_initializing(void);
void tp_force_release(void);

#endif
