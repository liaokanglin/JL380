#ifndef NET_PLAYBACK_H
#define NET_PLAYBACK_H

/*
 * 记录仪回放：获取录像文件列表、请求回放并在本地显示回放流。
 * start/stop 由 UI 线程调用，prev/next 可在回放中切换文件（首尾循环）。
 */

int net_playback_start(void);
void net_playback_stop(void);
int net_playback_prev(void);
int net_playback_next(void);
int net_playback_get_current_name(char *buf, int len);
void net_playback_on_ctp_notify(const char *topic, const char *content);
void net_playback_on_ctp_disconnect(void);

#endif /* NET_PLAYBACK_H */
