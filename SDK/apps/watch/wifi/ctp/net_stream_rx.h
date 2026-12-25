#ifndef NET_STREAM_RX_H
#define NET_STREAM_RX_H

/*
 * 接收记录仪的实时流数据（UDP），完成音视频组帧。
 */

int net_stream_rx_init(void);
int net_stream_rx_open(void);
int net_stream_rx_close(void);

#endif // NET_STREAM_RX_H
