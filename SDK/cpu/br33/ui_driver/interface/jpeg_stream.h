#ifndef __jpeg_stream__
#define __jpeg_stream__

#include "app_config.h"
int jljpeg_stream_init();
int jljpeg_stream_deinit();

void jljpeg_stream_src_data_lock();
void jljpeg_stream_src_data_unlock();
int jljpeg_stream_src_data_lock_check();

int jljpeg_stream_src_data_copy(u8 *buf, int size, int copy);
int jljpeg_stream_src_data_len_get();
u8 *jljpeg_stream_src_data_get();

/* framebuffer 数据更新处理器: 返回 1 表示本模块已处理本帧(仅语义标记, 分发不中断), 0 表示未处理 */
typedef int (*fb_updata_handler_t)(u8 fb_index, u8 *baddr);

int fb_updata_handler_register(fb_updata_handler_t handler);    //注册, 幂等
int fb_updata_handler_unregister(fb_updata_handler_t handler);  //注销, 与 register 配对

#endif// __jpeg_stream__
