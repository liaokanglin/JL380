#ifndef __DUAL_CONN_H__
#define __DUAL_CONN_H__

extern bool check_page_mode_active(void);

#if TCFG_USER_TWS_ENABLE
extern void tws_dual_conn_close();
#else
extern void dual_conn_close();
extern void dual_conn_user_bt_connect(u8 *addr);
#if TCFG_USER_EMITTER_ENABLE
/* NULL suspends headset reconnect until the next explicit selection. */
void dual_conn_emitter_select_device(u8 *addr);
void dual_conn_emitter_forget_device(u8 *addr);
/* Called only for a peer identified as an A2DP Source / HFP AG peer. */
u8 dual_conn_emitter_accept_source(u8 *addr);
u8 dual_conn_emitter_reconnect_allowed(u8 *addr);
#endif
#endif

#endif
