#ifndef __UI_ENTRY_H
#define __UI_ENTRY_H

#include "asm/includes.h"
#include "app_config.h"


typedef struct _export_api_t {
    //debug接口
    int (*printf)(const char *format, ...);
    int (*print)(char **out, char *end, const char *format, va_list args);
    void (*put_buf)(const u8 *buf, u32 len);
    u16(*sys_timer_add)(void *priv, void (*func)(void *priv), u32 msec);
    u16(*sys_timeout_add)(void *priv, void (*func)(void *priv), u32 msec);
    void (*sys_timer_del)(u16 t);
    void (*irq_disable)(void);
    void (*irq_enable)(void);
    void (*mdelay)(u32 msec);
    void (*request_irq_func)(u8 index, u8 priority, void (*handler)(void), u8 cpu_id);
} ex_api_t;



extern ex_api_t *p_ex_api;

#if LOG_DEBUG_ENABLE
#define LCD_PRINTF  if(p_ex_api && p_ex_api->printf ) \
                          p_ex_api->printf
#else
#define LCD_PRINTF
#endif // LOG_DEBUG_ENABLE

#endif
