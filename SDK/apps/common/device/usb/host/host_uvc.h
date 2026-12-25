#ifndef STREAM_NO_ERR
#define STREAM_NO_ERR 0x0
#endif
#ifndef STREAM_ERR
#define STREAM_ERR 0x1
#endif
#ifndef STREAM_EOF
#define STREAM_EOF 0x2
#endif
#ifndef STREAM_SOF
#define STREAM_SOF 0x3
#endif

#ifndef  __HOST_UVC_H__
#define  __HOST_UVC_H__

#include "usb_host.h"
#include "usb.h"
#include "uvc.h"
#include "uvc_device.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------------
 * GUIDs
 */
#define UVC_GUID_UVC_CAMERA	{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01}
#define UVC_GUID_UVC_OUTPUT	{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02}
#define UVC_GUID_UVC_PROCESSING	{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01}
#define UVC_GUID_UVC_SELECTOR	{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02}

#define UVC_GUID_UNIT_EXTENSION 0x92, 0x42, 0x39, 0x46, 0xD1, 0x0C, 0xE3, 0x4A, 0x87, 0x83, 0x31, 0x33, 0xF9, 0xEA, 0xAA, 0x3B
#if 0
#define UVC_GUID_UNIT_EXTENSION     0xAD, 0xCC, 0xB1, 0xC2,\
    0xF6, 0xAB, 0xB8, 0x48,\
    0x8E, 0x37, 0x32, 0xD4,\
    0xF3, 0xA3, 0xFE, 0xEC
#endif
#define UVC_GUID_FORMAT_MJPEG	'M',  'J',  'P',  'G', 0x00, 0x00, 0x10, 0x00, \
    0x80, 0x00, 0x00, 0xaa,0x00, 0x38, 0x9b, 0x71

#define UVC_GUID_FORMAT_YUY2	'Y',  'U',  'Y',  '2', 0x00, 0x00, 0x10, 0x00, \
    0x80, 0x00, 0x00, 0xaa,0x00, 0x38, 0x9b, 0x71

#define UVC_GUID_FORMAT_NV12	'N',  'V',  '1',  '2', 0x00, 0x00, 0x10, 0x00, \
    0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71


#define CAMERA_CLOSE_BY_IRQ     1


struct uvc_event_listener {
    void *priv;
    int (*handler)(void *priv, int event);
};

struct uvc_int_endponit {
    u8 enable;
    int host_ep;
    int epin;
    u32 interval;
    u32 wMaxPacketSize;
    u8 *buffer;
};

struct usb_uvc {
    u8  host_ep;
    u8  ep;
    u16 if_alt_num;
    u32 wMaxPacketSize;
    u32 interval;
    u8 *ep_buffer;
    u32 fps;
    u32 bfh: 1;
    u32 error_frame: 1;
    u32 cur_frame: 8;
    u32 mjpeg_format_index: 8;
    u32 yuyv_format_index: 8;
    u32 h264_format_index: 8;
    u32 reso_num: 8;
    u32 camera_open: 1;
    u32 xfer_type: 2;
    u32 ep_buf_ch: 1;
    u32 unused: 2;
    u32 format: 8;
    u8  vs_itf_num;
    u8  mjpeg_ep;
    u8  mjpeg_vs_itf_num;
    u8  h264_ep;
    u8  h264_vs_itf_num;
    u8  mjpeg_if_alt_num;
    u8  h264_if_alt_num;
    void *priv;
    struct uvc_int_endponit int_ep;
    UVC_STREAM_OUT stream_out;
#if !CAMERA_CLOSE_BY_IRQ
    UVC_STREAM_OUT bak_stream_out;
#endif
    int (*offline)(void *priv);
    void *event_priv;
    int (*event_handler)(void *priv, int event);
    struct uvc_frame_info pframe[0];
};
#define UVC_FORMAT_YUY2     0
#define UVC_FORMAT_NV12     0
#define UVC_FORMAT_MJPG     1



#define FREAME_MAX_WIDTH        1280
#define FREAME_MAX_HEIGHT       720

#define UVC_FRAME_SZIE      (FREAME_MAX_WIDTH * FREAME_MAX_HEIGHT * 2)

#define MJPG_WWIDTH_0     (0x500)
#define MJPG_WHEIGHT_0    (0x2D0)

#define MJPG_WWIDTH_1     (0x0320)
#define MJPG_WHEIGHT_1    (0x0258)

#define MJPG_WWIDTH_2     (0x0280)
#define MJPG_WHEIGHT_2    (0x01E0)

#define MJPG_WWIDTH_3     (0x0160)
#define MJPG_WHEIGHT_3    (0x0120)

#define MJPG_WWIDTH_4     (0x0140)
#define MJPG_WHEIGHT_4    (0x00F0)

#define YUV_WWIDTH_0     (0x500)
#define YUV_WHEIGHT_0    (0x2D0)

#define YUV_WWIDTH_1    (0x0280)
#define YUV_WHEIGHT_1    (0x01E0)

#define YUV_WWIDTH_2     (0x0320)
#define YUV_WHEIGHT_2    (0x0258)

#define YUV_WWIDTH_3     (0x0160)
#define YUV_WHEIGHT_3    (0x0120)

#define YUV_WWIDTH_4     (0x0140)
#define YUV_WHEIGHT_4    (0x00F0)

#define FRAME_FPS_0         (10000000/30)
#define FRAME_FPS_1         (10000000/30)
#define FRAME_FPS_2         (10000000/30)
#define FRAME_FPS_3         (10000000/30)
#define FRAME_FPS_4         (10000000/30)

#if UVC_FORMAT_YUY2||UVC_FORMAT_NV12
#define ISO_EP_INTERVAL     1
#else
#define ISO_EP_INTERVAL     1
#endif

#define UVC_DWCLOCKFREQUENCY    0x01c9c380

#define UVC_IT_TERMINALID       1
#define UVC_OT_TERMINALID       2
#define UVC_PU_TERMINALID       3
#define UVC_EXT_TERMINALID      4



///////////Video Class
/* USB VIDEO INTERFACE TYPE */
#define VIDEO_CTL_INTFACE_TYPE         1
#define VIDEO_STEAM_INTFACE_TYPE       2

/* Video BFH */
#define UVC_FID     0x01
#define UVC_EOF     0x02
#define UVC_PTS     0x04
#define UVC_SCR     0x08
#define UVC_RES     0x10
#define UVC_STI     0x20
#define UVC_ERR     0x40
#define UVC_EOH     0x80


#define 	VIDEO_INF_NUM                   2

#define SINGLE_UVC	1

/*  ISO_INTR_MODE = 2 开启uvc iso 8包合1接收功能
 *  usb2.0 iso包125us起一次中断, 开启8包合1后,每8个iso包产生一次中断,即 1ms产生一次中断
 *  注意:如果iso包长度为0,计数器不会累计,因此可能不会1ms产生一次中断,而是多于1ms才产生一次中断
 *  */
#define ISO_INTR_MODE 0 //1 iso_intr_cnt
// #define ISO_INTR_MODE 1 //1 iso_intr_cnt
// #define ISO_INTR_MODE 2 //2 iso_intr_cnt

#if (ISO_INTR_MODE == 2)
#if (SINGLE_UVC== 1)
#define ISO_INTR_CNT	8
#else
#define ISO_INTR_CNT	4
#endif
#else
#define ISO_INTR_CNT	1
#endif

extern int usb_uvc_parser(struct usb_host_device *host_dev, u8 interface_num, const u8 *pBuf);
extern void *uvc_host_open(void *arg);
extern int uvc_force_reset(void *fd);
extern int uvc_host_close(void *fd);
extern int uvc_host_open_camera(void *fd);
extern int uvc_host_close_camera(void *fd);
extern int uvc_host_online(void);
extern int uvc_host_req_processing_unit(void *fd, struct uvc_processing_unit *pu);
extern int uvc_host_get_pix_table(void *fd, struct uvc_frame_info **pix_table);
extern int uvc_host_set_pix(void *fd, int index);
extern int uvc_host_set_fps(void *fd, int fps);
extern int uvc2usb_ioctl(void *fd, u32 cmd, void *arg);
extern int uvc_host_get_fps(void *fd);
//extern int uvc_get_device_id(void *fd, struct usb_device_id *id);
int usb_host_video_init(const usb_dev usb_id, const u8 sub_id);
extern int uvc_dev_notify_online(char *name);
extern void uvc_dev_notify_offline(void);
extern u32 uvc_host_get_fmt(void);
extern int uvc_host_get_cur_resolution(int *width, int *height);
extern void uvc_host_frame_cb_register(void (*cb)(const u8 *data, u32 len, u8 is_h264));
extern int uvc_host_get_reso_count(void);
extern int uvc_host_get_reso_by_index(int index, u16 *width, u16 *height);
extern int uvc_host_get_fps_val(void);
extern int uvc_host_get_fmt_type(void);
extern void uvc_host_start_camera(void);
extern void uvc_host_stop_camera(void);
/* 调试: 打印 MJPEG 保存路径的漏斗统计([MJ] 行), 停流时由 usb_video.c 调用 */
extern void uvc_host_jpeg_dbg_dump(void);
extern void uvc_host_set_target_reso(u16 width, u16 height);
extern void uvc_host_set_target_fps(u16 fps);
/* 起流前在任务上下文预分配 H264 单帧累积缓冲(无 PSRAM 板子按 SRAM 尺寸分配) */
extern void uvc_h264_accum_prealloc(void);
/* 主机侧 H264 统计: 整帧完成数 / 传输错误丢帧数 / STREAM_ERR 次数 */
extern volatile u32 g_uvc_h264_frame_cnt;
extern volatile u32 g_uvc_h264_drop_cnt;
extern volatile u32 g_uvc_h264_err_cnt;
extern int uvc_host_select_frame(u16 width, u16 height);
extern u8 uvc_host_is_h264_format(void);
#ifdef __cplusplus
}
#endif




#endif  /*HOST_UVC_H*/



