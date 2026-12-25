#ifndef NET_CTP_API_H
#define NET_CTP_API_H

/*
 * JL380N 作为 CTP Client 连接记录仪的 CTP Server。
 * 只负责命令通道：连接、保活、APP_ACCESS 握手、收发 topic。
 * 音视频数据由记录仪通过独立端口推流，不走本通道。
 */

int net_ctp_init(void);
int net_ctp_send(const char *topic, const char *content);
int net_ctp_is_connected(void);
unsigned int net_ctp_get_server_ip(void);
int net_ctp_get_server_ip_str(char *buf, int len);

#endif // NET_CTP_API_H
