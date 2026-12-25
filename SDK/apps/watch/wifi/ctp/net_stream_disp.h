#ifndef NET_STREAM_DISP_H
#define NET_STREAM_DISP_H

int net_stream_disp_start(void);
int net_stream_disp_frame(const unsigned char *data, unsigned int len);
int net_stream_disp_playback_start(void);
int net_stream_disp_playback_frame(const unsigned char *data, unsigned int len);
void net_stream_disp_stop(void);

#endif // NET_STREAM_DISP_H
