#ifndef __JLJPEG_USB_H__
#define __JLJPEG_USB_H__

#include "generic/typedef.h"

/*
 * JLJPEG 视频通过 USB(webusb bulk OUT)一帧一帧接收显示。
 *
 * 帧协议 (host -> device, 小端, 固定 20 字节 header, 无 magic):
 *
 *   offset  size  field
 *   0       4     type         0=video, 1=audio
 *   4       4     length       payload 字节数, 不含 header
 *   8       4     bit_rate     host 填 0
 *   12      8     union        见下
 *
 *   offset 12..19 是 8 字节 union:
 *     video: width u16 @12, height u16 @14, frame_type u8 @16, pad u8 x3 @17
 *     audio: sampling_rate u32 @12, bit_depth u8 @16, nchannels u8 @17,
 *            codec u8 @18 (0=PCM, 1=MP3, 2=AAC), pad u8 @19
 *
 *   一帧 = header(20 字节) + payload(length 字节)
 *
 * host 端发送约定:
 *   1. 从 AVI 的 movi 区取出 00dc chunk 的数据, 即一帧完整 JLJPEG 图;
 *   2. 在数据前拼 20 字节 header, type=0, length 写帧长度, frame_type=0;
 *   3. header + payload 作为一次 bulk transfer 发送, 设备侧仍按 <=64 字节分包接收。
 *
 * 音频包(type=1): payload 为裸音频(PCM/MP3/AAC), 经 cbuffer 接入 jlstream
 * 播放流水线(见 jljpeg_usb.c 的 jljpeg_audio_rx_func), 与视频共用同一 20 字节 header。
 */

#define JLJPEG_USB_HDR_LEN      20           /* type(4)+length(4)+bit_rate(4)+width(2)+height(2)+frame_type(1)+pad(3) */
#define JLJPEG_USB_FRAME_MAX    (128 * 1024) /* 单帧最大 128KB */

/* 对外接口: 启动/停止 USB JLJPEG 接收显示 */
void jljpeg_usb_start(void);
void jljpeg_usb_stop(void);

/*
 * 归还一帧 USB 池 buffer。
 *
 * 接收任务把整帧投递给 LVGL UI 后不再持有 buffer; UI 侧在解码/显示完成
 * (换新帧时释放旧帧, 或清理时释放当前帧)后调用本函数把 buffer 交回接收池。
 *
 * 必须调用本函数, 不能用 screen_map_jpeg_buf_release(): 后者是 screen_mirror
 * 的池(strong 定义在 screen_mirror.c:253), 会把 buffer 归还到错误的池。
 */
void jljpeg_usb_buf_release(void *buf);

#endif /* __JLJPEG_USB_H__ */
