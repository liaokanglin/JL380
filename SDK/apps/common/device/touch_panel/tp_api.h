#ifndef _TP_API_H_
#define _TP_API_H_

#include "app_config.h"
#include <stdint.h>

#if TCFG_TOUCH_PANEL_ENABLE

#if !TCFG_TP_COMMON_EN
#if TCFG_TP_CST816D_ENABLE
extern void cst816d_init();
extern void cst816d_deinit();
#define  TP_INIT()    cst816d_init()
#define  TP_DEINIT()  cst816d_deinit()
#endif

#if TCFG_TP_FT3X68_ENABLE
extern void fts_ts_init();
extern void fts_ts_deinit();
#define  TP_INIT()    fts_ts_init()
#define  TP_DEINIT()  fts_ts_deinit()
#endif

#if TCFG_TP_JD9165T_ENABLE
extern void jd9165t_init();
extern void jd9165t_deinit();
#define  TP_INIT()    jd9165t_init()
#define  TP_DEINIT()  jd9165t_deinit()
#endif

#if TCFG_TP_CST3530_ENABLE
extern void cst3530_init();
extern void cst3530_deinit();
#define  TP_INIT()    cst3530_init()
#define  TP_DEINIT()  cst3530_deinit()
#endif
#endif /* !TCFG_TP_COMMON_EN */

#else
#define TP_INIT()
#define TP_DEINIT()
#endif /* TCFG_TOUCH_PANEL_ENABLE */

#if TCFG_TOUCH_PANEL_ENABLE && TCFG_TP_COMMON_EN

#include "tp_drive.h"

int  tp_init(void);
void tp_deinit(void);
void tp_enter_sleep(void);
void tp_exit_sleep(void);
void tp_wait_init(void);
const struct tp_drive *tp_get_drive(void);
void tp_common_start(void);
void tp_common_stop(void);
u8   tp_common_is_idle(void);

#undef  TP_INIT
#undef  TP_DEINIT
#define TP_INIT()    tp_init()
#define TP_DEINIT()  tp_deinit()

#endif /* TCFG_TOUCH_PANEL_ENABLE && TCFG_TP_COMMON_EN */

#endif
