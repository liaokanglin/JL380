#pragma data_seg(".usb.data")
#pragma code_seg(".usb.text")
#pragma const_seg(".usb.text.const")
#pragma str_literal_override(".usb.text.const")

#include <string.h>
#include "usb_ctrl_transfer.h"
#include "usb/host/usb_host.h"
#include "usb_ctrl_transfer.h"
#include "host_uvc.h"
#include "usb_stack.h"
#include "device/device_drive.h"
#include "app_config.h"
#include "init.h"
#include "os/os_api.h"
#include "device_event.h"
/* #include "usb/host/usb_host.h" */

#define LOG_TAG_CONST       USB
#define LOG_TAG             "[USB]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
/* #define LOG_DUMP_ENABLE */    /* uncomment to enable hexdump */

#ifdef LOG_DUMP_ENABLE
#define UVC_HEXDUMP(x, y)  log_debug_hexdump(x, y)
#else
#define UVC_HEXDUMP(x, y)
#endif
#define LOG_CLI_ENABLE
#include "debug.h"

#if TCFG_HOST_UVC_ENABLE

/*static	USB_DEV uvc_ep3;*/
/*static	USB_DEV uvc_ep4;*/
#define     USB_DT_INTERFACE_HEADER_DESCRIPTOR_SIZE	0x0d
#define     STOP_TRANSFER   1
#define 	UVC_SUPPORT_MJEPG_ENABLE		1
#define 	UVC_SUPPORT_H264_ENABLE			1
#define 	UVC_SUPPORT_YUYV_ENABLE			0//707不支持

/*
 * 同时支持 MJPEG 和 H264 的摄像头默认走 H264 通路。
 * 需要 MJPEG 码流的方案(如 dashboard 预览)把该宏置 1, 解析阶段即改为
 * commit MJPEG 格式; 只支持 H264 的摄像头不受影响。
 */
#ifndef TCFG_HOST_UVC_PREFER_MJPEG
#define TCFG_HOST_UVC_PREFER_MJPEG			0
#endif
#if (UVC_SUPPORT_MJEPG_ENABLE+UVC_SUPPORT_H264_ENABLE+UVC_SUPPORT_YUYV_ENABLE)<1
#error "uvc config error: no format enabled!!!!!"
#endif

#define time_get(t,ms)	t = jiffies + msecs_to_jiffies(ms)
#define time_out(a,b)  (((long)(a) - (long)(b)) > 0)

#define  check_ret(ret)\
    if ((int)(ret) < DEV_ERR_NONE) {\
        log_error("err ret = %d\n",ret);\
        return ret;\
    }
#define UVC_BULK_READ_MULT   8
#define UVC_BULK_SAVE_SIZE   (512 * UVC_BULK_READ_MULT)

struct usb_video_manager {
    volatile u8 online;
    volatile u8 open;
    volatile u8 in_irq;
    u8 itf_base;
    const char *name;
    u8 *buffer;
    u8 save_buf[UVC_BULK_SAVE_SIZE];
    u32 frame_cnt;
    struct device dev;
};

static struct usb_video_manager uvc_manager[USB_MAX_HW_NUM];

/*
 * 串行化所有访问 UVC 端点、缓冲区和管理器状态的路径。
 * 加锁顺序固定为 uvc_notify_mutex -> uvc_hw_mutex, 不得反向加锁。
 */
static OS_MUTEX uvc_hw_mutex;

static int uvc_hw_mutex_init(void)
{
    os_mutex_create(&uvc_hw_mutex);
    return 0;
}
late_initcall(uvc_hw_mutex_init);

static int uvc_dummy_stream_out(void *fd, int cnt, void *stream_list, int eof);
static struct usb_uvc *uvc_manager_get_uvc(usb_dev usb_id);
static void usb_intr_config(struct device *device, u8 ep, u8 enable);

/* BULK statistics (global, printed at recording end) */
static u32 g_bulk_rx_pkts = 0;
static u32 g_bulk_rx_bytes = 0;
static u32 g_bulk_rx_errs = 0;
static u32 g_bulk_stream_errs = 0;
static u32 g_bulk_rx_min = 0xFFFFFFFF;
static u32 g_bulk_rx_max = 0;
static u32 g_error_frame_pay_drops = 0;  // DIAG: non-header H264 pkts dropped by error_frame

/* MJPEG的读包/帧尾统计, 停流时打印一次, 用于确认读回
 * 包大小分布、是否命中"逐包带头"压缩以及帧尾是靠哪条路径判出来的。
 */
static struct {
    struct {
        u32 reads;          /* 读回次数 */
        u32 single;         /* 单包读回 */
        u32 multi;          /* 多包读回 */
        u32 compact;        /* 命中逐包带头压缩 */
        u32 short_reads;    /* 不足一个包的读回 */
        u32 eof_eoi;        /* 帧尾由 EOI 字节判出 */
        u32 eof_bit;        /* 帧尾由包头 EOF 位判出 */
        u32 eof_fid;        /* 帧尾由 FID 翻转强制收尾 */
        u32 emit_sof;       /* 发给 stream_out 的 SOF 次数 */
        u32 emit_noerr;     /* 发给 stream_out 的 NO_ERR 次数 */
        u32 emit_eof;       /* 发给 stream_out 的 EOF 次数 */
    } cnt;
    u32 rx_sample;          /* 前 8 次读包原样打印计数 */
    u32 eof_sample;         /* 前 6 次帧尾事件打印计数 */
} g_b2_stat;

static void uvc_bulk2_dump_stats(void)
{
    printf("[B2] reads=%u single=%u multi=%u compact=%u short=%u eof(eoi/bit/fid)=%u/%u/%u\n",
           (unsigned)g_b2_stat.cnt.reads, (unsigned)g_b2_stat.cnt.single,
           (unsigned)g_b2_stat.cnt.multi, (unsigned)g_b2_stat.cnt.compact,
           (unsigned)g_b2_stat.cnt.short_reads,
           (unsigned)g_b2_stat.cnt.eof_eoi, (unsigned)g_b2_stat.cnt.eof_bit,
           (unsigned)g_b2_stat.cnt.eof_fid);
    printf("[B2] emit(sof/noerr/eof)=%u/%u/%u\n",
           (unsigned)g_b2_stat.cnt.emit_sof, (unsigned)g_b2_stat.cnt.emit_noerr,
           (unsigned)g_b2_stat.cnt.emit_eof);
    memset(&g_b2_stat.cnt, 0, sizeof(g_b2_stat.cnt));
}

static u16 g_target_width = 0;
static u16 g_target_height = 0;
static u16 g_target_fps = 0;   /* 0 表示保持摄像头默认帧间隔 */

#define     usbpriv_to_usbid(priv)	((usb_dev)(priv->usb_id))

static u8 usbdev_to_usbid(struct device *device)
{
    struct usb_video_manager *hdl = container_of(device, struct usb_video_manager, dev);
    return hdl->name[3] - '0';

}
/**
 * @brief 由板级平台数据指定 UVC 期望分辨率
 */
void uvc_host_set_target_reso(u16 width, u16 height)
{
    g_target_width = width;
    g_target_height = height;
}

/**
 * @brief 在启动码流前请求 UVC 帧率
 *
 * 帧率通过 Probe/Commit 控制请求中的 dwFrameInterval 下发。只支持离散
 * 帧间隔的摄像头可能拒绝该值, 此时 commit 失败会回退到摄像头默认间隔。
 * @param fps 期望帧率, 0 表示保持摄像头默认值
 */
void uvc_host_set_target_fps(u16 fps)
{
    g_target_fps = fps;
}

int uvc_host_online(void)
{
    int id = 0;
    for (id = 0; id < USB_MAX_HW_NUM; id++) {
        if (uvc_manager[id].online) {
            return id;
        }
    }
    return -EINVAL;
}
static u32 uvc_host_get_frame(usb_dev usb_id)
{
    return uvc_manager[usb_id].frame_cnt;
}
static int uvc_set_power(struct usb_host_device *host_dev, u32 value)
{
    usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev));
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    struct usb_uvc *uvc = uvc_manager_get_uvc(usb_id);
    u8 was_open;
    u32 timeout;

    if (value) {
        return 0;
    }

    /*
     * 先置 offline 再动端点: ISR 守卫和应用层必须立刻停止使用该码流。
     * USB 核此时已清掉 host_dev 状态, 即使并发的 video_init 正持有互斥锁,
     * 它后面的状态检查也会失败。
     */
    hdl->online = 0;
    hdl->open = 0;

    if (!uvc) {
        return 0;
    }

    os_mutex_pend(&uvc_hw_mutex, 0);
    was_open = uvc->camera_open;
    if (was_open) {
        usb_intr_config(&hdl->dev, uvc->host_ep, 0);
    }
    time_get(timeout, 1000);
    while (hdl->in_irq) {
        if (time_out(jiffies, timeout)) {
            log_error("wait uvc exiting isr timeout");
            break;
        }
    }
    uvc->camera_open = 0;
    uvc->stream_out = uvc_dummy_stream_out;
#if !CAMERA_CLOSE_BY_IRQ
    uvc->bak_stream_out = uvc_dummy_stream_out;
#endif
    uvc->priv = NULL;
    uvc->offline = NULL;
    os_mutex_post(&uvc_hw_mutex);

    return 0;
}
static int uvc_get_power(struct usb_host_device *host_dev, u32 value)
{
    usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev));
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    return hdl->online;
}
static int uvc_ioctl(const struct usb_host_device *host_dev, u32 cmd, u32 arg)
{
    struct device_event *ev = (struct device_event *)arg;

    if (cmd != USB_IOCTL_NOTIFY_EVENT || ev == NULL) {
        return 0;
    }
    /*
     * usb_event_notify() 在 class 注册了 ioctl() 时, 会通过 ioctl 下发事件,
     * 而不再走通用的 usb_driver_event_from_host() 投递。这里必须按通用路径
     * 原样转发, 否则 usb_host_video_init() 和 uvc_dev_notify_online() 不会
     * 执行, 摄像头插入后不可见。
     */
    usb_driver_event_from_host(DEVICE_EVENT_FROM_USB_HOST, ev->event,
                               (void *)ev->value);
    return 0;
}
static const struct interface_ctrl uvc_host_ops = {
    .interface_class = USB_CLASS_VIDEO,

    .set_power = uvc_set_power,
    .get_power = uvc_get_power,
    .ioctl = uvc_ioctl,
};
static struct usb_interface_info uvc_host_inf[USB_MAX_HW_NUM] = {
    {
        .ctrl = (struct interface_ctrl *) &uvc_host_ops,
        .dev.uvc = NULL,
    },
};

static struct usb_uvc *uvc_manager_get_uvc(usb_dev usb_id)
{
    return uvc_host_inf[usb_id].dev.uvc;
}

#define device_to_uvc(device)     (uvc_host_inf[usb_id].dev.uvc)

/**
 * @brief       usb video 初始化
 *
 * @param:     usb_id : usb端口ID
 *             0: usb0 fusb
 *             1: usb1 husb
 * @param:     sub_id : 同一usb端口的 子设备id
 *             目前支持husb端口上挂最多2个子设备
 *
 * @return:    0: 成功  非0: 失败
 **/
int usb_host_video_init(const usb_dev usb_id, const u8 sub_id)
{
    int ret = 0;
    struct device *device;
    struct usb_host_device *host_dev;
    struct usb_uvc *uvc;
    u32 maxpsize;
    struct usb_video_manager *hdl = &uvc_manager[sub_id];

    os_mutex_pend(&uvc_hw_mutex, 0);

    device = &hdl->dev;
    host_dev = device_to_usbdev(device);
    if (!host_dev || !host_dev_status(host_dev)) {
        ret = -DEV_ERR_OFFLINE;
        goto __exit_unlock;
    }
    uvc = uvc_host_inf[sub_id].dev.uvc;
    if (!uvc) {
        ret = -DEV_ERR_OFFLINE;
        goto __exit_unlock;
    }
    if (hdl->online) {
        /* 重复的 IN 事件(usb_task.c 已初始化过该端口) */
        ret = 0;
        goto __exit_unlock;
    }

    /* 重新插入前先释放上一轮插拔残留的缓冲区 */
    if (uvc->ep_buffer) {
        usb_h_free_ep_buffer(usb_id, uvc->ep_buffer);
        uvc->ep_buffer = NULL;
    }
    if (hdl->buffer) {
        free(hdl->buffer);
        hdl->buffer = NULL;
    }

    maxpsize = (uvc->wMaxPacketSize & 0x7ff) * (((uvc->wMaxPacketSize >> 11) & 0x3) + 1);
    if (uvc->xfer_type == USB_ENDPOINT_XFER_ISOC) {
        if (usb_id == 0) {
            hdl->buffer = malloc(maxpsize);
        } else if (usb_id == 1) {
            hdl->buffer = malloc(maxpsize * ISO_INTR_CNT);
        }
        if (!hdl->buffer) {
            log_error("err no mem in hdl->buffer");
            ret = -DEV_ERR_INVALID_BUF;
            goto __exit_fail;
        }
        uvc->host_ep = usb_get_ep_num(usb_id, USB_DIR_IN, USB_ENDPOINT_XFER_ISOC);
        if ((int)uvc->host_ep < 0) {
            log_error("uvc get ep_num fail");
            ret = -DEV_ERR_INUSE;
            goto __exit_fail;
        }
        if (usb_id == 0) {
            uvc->ep_buffer = usb_h_alloc_ep_buffer(usb_id, uvc->host_ep | USB_DIR_IN, maxpsize);
        } else if (usb_id == 1) {
            uvc->ep_buffer = usb_h_alloc_ep_buffer(usb_id, uvc->host_ep | USB_DIR_IN, maxpsize * ISO_INTR_CNT);
        }
        if (!uvc->ep_buffer) {
            log_error("uvc alloc ep buffer fail");
            ret = -DEV_ERR_INVALID_BUF;
            goto __exit_fail;
        }
    } else if (uvc->xfer_type == USB_ENDPOINT_XFER_BULK) {
        hdl->buffer = malloc(maxpsize * UVC_BULK_READ_MULT * 2);  //第二份用于保存bulk的上一包
        if (!hdl->buffer) {
            log_error("err no mem in hdl->buffer");
            ret = -DEV_ERR_INVALID_BUF;
            goto __exit_fail;
        }
        if (maxpsize * UVC_BULK_READ_MULT > UVC_BULK_SAVE_SIZE) {
            log_error("FATAL: save_buf too small!");
            ret = -DEV_ERR_INVALID_BUF;
            goto __exit_fail;
        }
        uvc->host_ep = usb_get_ep_num(usb_id, USB_DIR_IN, USB_ENDPOINT_XFER_BULK);
        if ((int)uvc->host_ep < 0) {
            log_error("uvc get ep_num fail");
            ret = -DEV_ERR_INUSE;
            goto __exit_fail;
        }
        uvc->ep_buffer = usb_h_alloc_ep_buffer(usb_id, uvc->host_ep | USB_DIR_IN, maxpsize * UVC_BULK_READ_MULT * 2);  //bulk传输dma使用double buffer
        if (!uvc->ep_buffer) {
            log_error("uvc alloc ep buffer fail");
            ret = -DEV_ERR_INVALID_BUF;
            goto __exit_fail;
        }
    }

    {
        u8 stream_alt = (uvc->format & UVC_VS_FORMAT_FRAME_BASED) ? uvc->h264_if_alt_num : uvc->mjpeg_if_alt_num;
        if (stream_alt != 0) {
            ret = usb_control_msg(host_dev, USB_REQ_SET_INTERFACE, 0x01, 0, uvc->vs_itf_num, NULL, 0);
            if (ret < DEV_ERR_NONE) {
                log_error("USB_REQ_SET_INTERFACE %d to 0 fail", uvc->vs_itf_num);
                goto __exit_fail;
            }
        }
    }

    /* 处理期间可能已经拔线, host 状态被清掉 */
    if (!host_dev_status(host_dev)) {
        ret = -DEV_ERR_OFFLINE;
        goto __exit_fail;
    }

    hdl->online = 1;
    ret = DEV_ERR_NONE;
    goto __exit_unlock;

__exit_fail:
    if (uvc->ep_buffer) {
        usb_h_free_ep_buffer(usb_id, uvc->ep_buffer);
        uvc->ep_buffer = NULL;
    }
    if (hdl->buffer) {
        free(hdl->buffer);
        hdl->buffer = NULL;
    }
__exit_unlock:
    os_mutex_post(&uvc_hw_mutex);
    return ret;
}

static struct device *uvc_host_device_find(const char *name)
{
    if (!name) {
        return NULL;
    }
    usb_dev usb_id = name[3] - '0';
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    if (usb_id >= 0 && usb_id <= 1 && name && hdl->name) {
        if (!strcmp(hdl->name, name)) {
            return &hdl->dev;
        }
    }
    return NULL;
}

static int uvc_dummy_stream_out(void *fd, int cnt, void *stream_list, int eof)
{
    return 0;
}

int usb_uvc_parser(struct usb_host_device *host_dev, u8 interface_num, const u8 *pBuf)
{
    int len = 0;
    int cur_len;
    int cur_type;
    int cur_sub_type;
    int loop = 1;
    int bControlSize;
    int formart_num;
    u32 frame_num;
    u16 wTotalLength = 0;
    u32 wMaxPacketSize = 0;
    u32 AlternateSetting = 0;
    u8 assocition_num = 0;
    u8 format_support = 0;
    struct usb_endpoint_descriptor end_desc;
    struct usb_uvc *real_uvc = NULL;
    /*
     * 解析阶段每种 VS 格式各自维护一张帧表。最终 commit 的格式由
     * usb_uvc_info() 决定(声明了 FRAME_BASED 走 H264, 否则走 MJPEG),
     * cur_frame 必须索引对应的那张表; 摄像头通常列出多种格式,
     * 原实现每个分支都会用自己的表覆盖 pframe[]/cur_frame。
     */
    struct usb_uvc *mjpeg_uvc = NULL;
    u8 mjpeg_cur_frame = 0;
    u8 mjpeg_reso_num = 0;
    struct usb_uvc *h264_uvc = NULL;
    u8 h264_cur_frame = 0;
    u8 h264_reso_num = 0;
#if TCFG_HOST_UVC_PREFER_MJPEG
    u32 mjpeg_fps = 0;
    /*
     * 当前解析格式的端点信息。共享的 ep 字段记录的是整个配置中最大的
     * 端点, 不一定是最终 commit 的那个格式的端点。
     */
    u8 cur_vs_fmt = 0;          /* 1 = MJPEG, 2 = H264 */
    u8 mjpeg_ep = 0;
    u8 mjpeg_vs_itf = 0;
    u8 mjpeg_alt = 0;
    u8 mjpeg_xfer = 0;
    u32 mjpeg_maxpkt = 0;
    u32 mjpeg_interval = 0;
#endif
    struct usb_private_data *private_data = &host_dev->private_data;
    usb_dev usb_id = private_data->usb_id;
    if (interface_num) {
        //同一个usb口下另外一个uvc 设备
        usb_id = 0;
    }
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    u8 int_ep = 0;
    u8 ItfSubClass = 0;
    u8 *pformat;

    struct usb_uvc *uvc = (struct usb_uvc *)zalloc(sizeof(struct usb_uvc));
    if (!uvc) {
        log_error("err no mem in usb_uvc_parser\n\n");
        len = -DEV_ERR_INVALID_BUF;
        goto __err;
    }
    uvc->bfh = 0;
    uvc->cur_frame = 1;
    uvc->stream_out = uvc_dummy_stream_out;

    while (loop) {
        cur_len = *(pBuf + len);
        cur_type = *(pBuf + len + 1);
        cur_sub_type = *(pBuf + len + 2);

        if (!cur_len) {
            break;
        }
        /* UVC_HEXDUMP((u8 *)(pBuf + len), cur_len); */

        u8 cur_vs_itf_num = 0;  /* track current VS interface number for ep sync */
        u8 cur_vs_ep = 0;       /* track current VS endpoint for per-format save */
        /* 修改原因: 原代码只有一个全局的 uvc->ep 和 0 // uvc->vs_itf_num,在双摄设备上,MJPEG 和 H264 分别属于不同的 VS interface,各自有不同的 endpoint。新增这两个局部变量在描述符遍历过程中跟踪当前正在处理的 VS interface 信息。 */

        if (cur_type == USB_DT_INTERFACE_ASSOCIATION) {
            if (*(pBuf + len + 4) != USB_CLASS_VIDEO ||
                *(pBuf + len + 5) != UVC_SC_VIDEO_INTERFACE_COLLECTION) {
                break;
            }
            //	composite device

            log_debug("USB_DT_INTERFACE_ASSOCIATION");
            UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
            if (++assocition_num >= 1) {
                //有2个uvc设备
                break;
            }
        } else if (cur_type == USB_DT_INTERFACE) {
            if (cur_len != USB_DT_INTERFACE_SIZE) {
                len = -USB_DT_INTERFACE;
                goto __err;
            }
            if (*(pBuf + len + 5) != USB_CLASS_VIDEO) {
                break;
            }
            log_debug("USB_DT_INTERFACE");
            UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
            cur_vs_itf_num = *(pBuf + len + 2);  // Track current VS interface number
            uvc->vs_itf_num = cur_vs_itf_num;
            /* 修改原因: 在解析 USB_DT_INTERFACE 描述符时,记录当前 VS interface 的接口号。原代码没有跟踪此信息,导致多 VS interface 设备无法区分 MJPEG 和 H264 各自属于哪个 interface。 */
            AlternateSetting = *(pBuf + len + 3);
            log_debug("AlternateSetting:%d", AlternateSetting);

            if (*(pBuf + len + 6) == UVC_SC_VIDEOCONTROL) {
                ItfSubClass = UVC_SC_VIDEOCONTROL;
                hdl->itf_base = *(pBuf + len + 2);
            } else if (*(pBuf + len + 6) == UVC_SC_VIDEOSTREAMING) {
                ItfSubClass = UVC_SC_VIDEOSTREAMING;
            } else {
                log_error("invalid video subclass");
                len = -USB_DT_INTERFACE;
                goto __err;
            }
        } else if (cur_type == USB_DT_CS_INTERFACE) {
            if (ItfSubClass == UVC_SC_VIDEOCONTROL) {
                switch (cur_sub_type) {
                case UVC_VC_HEADER:
                    log_debug("VC_HEADER:%d %d, uvc ver %02x%02x", len, *(pBuf + len), *(pBuf + len + 4), *(pBuf + len + 3));
                    UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
                    break;

                case UVC_VC_INPUT_TERMINAL:
                    bControlSize = *(pBuf + len + 14);
                    log_debug("VC_INPUT_TERMINAL:%d %d %d", len, *(pBuf + len), bControlSize);
                    UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
                    break;

                case UVC_VC_PROCESSING_UNIT:
                    bControlSize = *(pBuf + len + 7);
                    log_debug("VC_PROCESSING_UNIT:%d %d %d", len, *(pBuf + len), bControlSize);
                    UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
                    break;

                case UVC_VC_OUTPUT_TERMINAL:
                    bControlSize = *(pBuf + len + 8);
                    log_debug("VC_OUTPUT_TERMINAL:%d %d %d", len, *(pBuf + len), bControlSize);
                    UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
                    break;

                case UVC_VC_SELECTOR_UNIT:
                    break;

                case UVC_VC_EXTENSION_UNIT:
                    bControlSize = *(pBuf + len + 20);
                    log_debug("VC_EXTENSION_UNIT:%d %d %d %d",
                              len,
                              *(pBuf + len),
                              bControlSize,
                              *(pBuf + len + 22 + bControlSize));
                    UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
                    break;

                default :
                    log_debug("Unrecognized VC UNIT:%d %d", len, *(pBuf + len));
                    UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
                    break;
                }
            } else if (ItfSubClass == UVC_SC_VIDEOSTREAMING) {
                switch (cur_sub_type) {
                case UVC_VS_INPUT_HEADER:
                    formart_num = *(pBuf + len + 3);
                    bControlSize = *(pBuf + len + 12);
                    memcpy(&wTotalLength, pBuf + len + 4, 2);
                    log_debug("VS_INPUT_HEADER:%d %d %d",
                              wTotalLength,
                              formart_num,
                              bControlSize);
                    UVC_HEXDUMP((u8 *)(pBuf + len), *(pBuf + len));
                    wTotalLength -= *(pBuf + len);
                    break;

                case UVC_VS_FORMAT_MJPEG:
                    format_support = UVC_SUPPORT_MJEPG_ENABLE;
#if TCFG_HOST_UVC_PREFER_MJPEG
                    cur_vs_fmt = 1;
#endif
                    pformat = (u8 *)(pBuf + len);
                    frame_num = pformat[4];
                    uvc->mjpeg_format_index = pformat[3];
                    wTotalLength -= pformat[0];
                    uvc->format += UVC_VS_FORMAT_MJPEG;
                    /* Per-format ep/vs_itf_num saved at end of parser after all endpoints parsed */
                    log_debug("find mjpeg format descriptor %d %d %d",
                              frame_num,

                              pformat[3],
                              wTotalLength);
                    UVC_HEXDUMP(pformat, pformat[0]);
                    uvc->cur_frame = pformat[6];
                    log_debug("default frame id %d", uvc->cur_frame);
                    pformat += pformat[0];
                    uvc->reso_num = frame_num;
                    if (real_uvc == mjpeg_uvc) {
                        real_uvc = NULL;
                    }
                    if (mjpeg_uvc) {
                        free(mjpeg_uvc);
                        mjpeg_uvc = NULL;
                    }
                    if (real_uvc && real_uvc != h264_uvc) {
                        free(real_uvc);
                    }
                    real_uvc = (struct usb_uvc *)zalloc(sizeof(struct usb_uvc) + sizeof(struct uvc_frame_info) * (1 + frame_num));
                    if (!real_uvc) {
                        log_error("err no mem in usb_uvc_parser\n\n");
                        len = -DEV_ERR_INVALID_BUF;
                        goto __err;
                    }
                    for (int i = 0; i < frame_num; i++) {
                        memcpy(&real_uvc->pframe[i].width, &pformat[5], 2);
                        memcpy(&real_uvc->pframe[i].height, &pformat[7], 2);
                        log_debug("frame info %d %d x %d",
                                  1 + i,
                                  real_uvc->pframe[i].width,
                                  real_uvc->pframe[i].height);
                        UVC_HEXDUMP(pformat, pformat[0]);
                        if (g_target_width && g_target_height && real_uvc->pframe[i].width == g_target_width && real_uvc->pframe[i].height == g_target_height) {
                            uvc->cur_frame = i + 1;
                            log_info("MJPEG select board cfg %dx%d frame %d", g_target_width, g_target_height, i + 1);
                        }
                        u32 f_interval = 0;
                        u32 f_interval_step = 0;
                        memcpy(&f_interval, pformat + 21, 4);
                        log_debug("default frame interval %d, fps %d", f_interval, 10000000 / f_interval);
                        uvc->fps = (f_interval ? (10000000 / f_interval) : 0);
                        if (pformat[25] == 0) {
                            memcpy(&f_interval, pformat + 26, 4);
                            log_debug("min frame interval %d, fps %d", f_interval, 10000000 / f_interval);
                            memcpy(&f_interval, pformat + 30, 4);
                            log_debug("max frame interval %d, fps %d", f_interval, 10000000 / f_interval);
                            memcpy(&f_interval_step, pformat + 34, 4);
                            log_debug("frame interval step %d, fps step %d", f_interval_step,
                                      f_interval_step ? (10000000 / f_interval_step) : 0);
                        } else {
                            for (int icnt = 0; icnt < pformat[25]; icnt++) {
                                memcpy(&f_interval, pformat + 26 + 4 * icnt, 4);
                                log_debug("frame interval %d %d, fps %d", icnt, f_interval, 10000000 / f_interval);
                            }
                        }
                        wTotalLength -= pformat[0];
                        cur_len += pformat[0];
                        pformat += pformat[0];
                    }
                    log_info("[UVC] MJPEG selected %dx%d frame %d", real_uvc->pframe[uvc->cur_frame - 1].width, real_uvc->pframe[uvc->cur_frame - 1].height, uvc->cur_frame);
                    mjpeg_uvc = real_uvc;
                    mjpeg_cur_frame = (u8)uvc->cur_frame;
                    mjpeg_reso_num = (u8)uvc->reso_num;
#if TCFG_HOST_UVC_PREFER_MJPEG
                    mjpeg_fps = uvc->fps;
#endif
                    break;

                case UVC_VS_FORMAT_UNCOMPRESSED:
                    format_support = UVC_SUPPORT_YUYV_ENABLE;
                    pformat = (u8 *)(pBuf + len);
                    frame_num = pformat[4];
                    uvc->yuyv_format_index = pformat[3];
                    wTotalLength -= pformat[0];
                    uvc->format += UVC_VS_FORMAT_UNCOMPRESSED;
                    log_debug("find yuy2 frame descriptor %d %d %d",
                              frame_num,
                              pformat[3],
                              wTotalLength);
                    pformat += pformat[0];
                    uvc->reso_num = frame_num;
                    if (real_uvc && real_uvc != mjpeg_uvc && real_uvc != h264_uvc) {
                        free(real_uvc);
                    }
                    real_uvc = (struct usb_uvc *)malloc(sizeof(struct usb_uvc) + sizeof(struct uvc_frame_info) * (1 + frame_num));
                    memset(real_uvc, 0, sizeof(struct usb_uvc) + sizeof(struct uvc_frame_info) * (1 + frame_num));
                    for (int i = 0; i < frame_num; i++) {
                        /* u16 width, heigth; */
                        /* memcpy(&width, &pformat[5], 2); */
                        /* memcpy(&heigth, &pformat[7], 2); */
                        /* log_debug("frame info %d %d*%d", 1 + i, width, */
                        /* heigth); */
                        memcpy(&real_uvc->pframe[i].width, &pformat[5], 2);
                        memcpy(&real_uvc->pframe[i].height, &pformat[7], 2);
                        log_debug("frame info %d %d*%d", 1 + i, real_uvc->pframe[i].width,
                                  real_uvc->pframe[i].height);
                        if (g_target_width && g_target_height &&
                            real_uvc->pframe[i].width == g_target_width &&
                            real_uvc->pframe[i].height == g_target_height) {
                            uvc->cur_frame = i + 1;
                            log_info("YUV select board cfg %dx%d frame %d",
                                     g_target_width, g_target_height, i + 1);
                        }
                        if (!g_target_width || !g_target_height) {
                            if ((real_uvc->pframe[i].width == 1280) &&
                                (real_uvc->pframe[i].height == 720)) {
                                uvc->cur_frame = i + 1;
                                log_info("YUV select fallback 1280x720 frame %d", i + 1);
                            } else if ((real_uvc->pframe[i].width == 640) &&
                                       (real_uvc->pframe[i].height == 480)) {
                                uvc->cur_frame = i + 1;
                                log_info("YUV select fallback 640x480 frame %d", i + 1);
                            }
                        }
                        wTotalLength -= pformat[0];
                        cur_len += pformat[0];
                        pformat += pformat[0];
                    }
                    break;

                case UVC_VS_STILL_IMAGE_FRAME:
                    wTotalLength -= cur_len;
                    log_debug("find still image format descriptor %d", wTotalLength);
                    UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
                    break;
                case UVC_VS_FORMAT_FRAME_BASED:
                    format_support = UVC_SUPPORT_H264_ENABLE;
#if TCFG_HOST_UVC_PREFER_MJPEG
                    cur_vs_fmt = 2;
#endif
                    pformat = (u8 *)(pBuf + len);
                    frame_num = pformat[4];
                    uvc->h264_format_index = pformat[3];
                    wTotalLength -= pformat[0];
                    uvc->format += UVC_VS_FORMAT_FRAME_BASED;
                    /* Per-format ep/vs_itf_num saved at end of parser after all endpoints parsed */
                    log_debug("find format frame base descriptor %d %d %d",
                              frame_num,
                              pformat[3],

                              wTotalLength);
                    UVC_HEXDUMP(pformat, pformat[0]);
                    uvc->cur_frame = pformat[6];
                    log_debug("default frame id %d", uvc->cur_frame);
                    pformat += pformat[0];
                    uvc->reso_num = frame_num;
                    if (real_uvc == h264_uvc) {
                        real_uvc = NULL;
                    }
                    if (h264_uvc) {
                        free(h264_uvc);
                        h264_uvc = NULL;
                    }
                    if (real_uvc && real_uvc != mjpeg_uvc) {
                        free(real_uvc);
                    }
                    real_uvc = (struct usb_uvc *)zalloc(sizeof(struct usb_uvc) + sizeof(struct uvc_frame_info) * (1 + frame_num));
                    if (!real_uvc) {
                        log_error("err no mem in usb_uvc_parser\n\n");
                        len = -DEV_ERR_INVALID_BUF;
                        goto __err;
                    }
                    int h264_1080p_sel = 0;
                    for (int i = 0; i < frame_num; i++) {
                        memcpy(&real_uvc->pframe[i].width, &pformat[5], 2);
                        memcpy(&real_uvc->pframe[i].height, &pformat[7], 2);
                        log_debug("frame info %d %d x %d",
                                  1 + i,
                                  real_uvc->pframe[i].width,
                                  real_uvc->pframe[i].height);
                        UVC_HEXDUMP(pformat, pformat[0]);
                        if (g_target_width && g_target_height &&
                            real_uvc->pframe[i].width == g_target_width &&
                            real_uvc->pframe[i].height == g_target_height) {
                            uvc->cur_frame = i + 1;
                            h264_1080p_sel = 1;
                            log_debug("H264 select board cfg %dx%d frame %d",
                                      g_target_width, g_target_height, i + 1);
                        } else if (!h264_1080p_sel && (real_uvc->pframe[i].width == 640) &&
                                   (real_uvc->pframe[i].height == 480)) {
                            uvc->cur_frame = i + 1;
                            log_debug("H264 select 640x480 frame %d", i + 1);
                        } else if (!h264_1080p_sel && (real_uvc->pframe[i].width == 480) &&
                                   (real_uvc->pframe[i].height == 854)) {
                            uvc->cur_frame = i + 1;
                            log_debug("H264 select 480x854 frame %d", i + 1);
                        }
                        u32 f_interval = 0;
                        u32 f_interval_step = 0;
                        memcpy(&f_interval, pformat + 21, 4);
                        log_debug("default frame interval %d, fps %d", f_interval, 10000000 / f_interval);
                        uvc->fps = (f_interval ? (10000000 / f_interval) : 0);
                        if (pformat[25] == 0) {
                            memcpy(&f_interval, pformat + 26, 4);
                            log_debug("min frame interval %d, fps %d", f_interval, 10000000 / f_interval);
                            memcpy(&f_interval, pformat + 30, 4);
                            log_debug("max frame interval %d, fps %d", f_interval, 10000000 / f_interval);
                            memcpy(&f_interval_step, pformat + 34, 4);
                            log_debug("frame interval step %d, fps step %d", f_interval_step,
                                      f_interval_step ? (10000000 / f_interval_step) : 0);
                        } else {
                            for (int icnt = 0; icnt < pformat[25]; icnt++) {
                                memcpy(&f_interval, pformat + 26 + 4 * icnt, 4);
                                log_debug("frame interval %d %d, fps %d", icnt, f_interval, 10000000 / f_interval);
                            }
                        }
                        wTotalLength -= pformat[0];
                        cur_len += pformat[0];
                        pformat += pformat[0];
                    }
                    h264_uvc = real_uvc;
                    h264_cur_frame = (u8)uvc->cur_frame;
                    h264_reso_num = (u8)uvc->reso_num;
                    break;

                case UVC_VS_COLORFORMAT:
                    wTotalLength -= cur_len;
                    log_debug("find colorformat descriptor %d", wTotalLength);
                    UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
                    break;

                default:
                    wTotalLength -= cur_len;
                    log_debug("unrecognized vs descriptor %d", wTotalLength);
                    UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
                    break;
                }
            }
        } else if (cur_type == USB_DT_CS_ENDPOINT) {
            if (cur_len != 5) {
                len = -USB_DT_CS_ENDPOINT;
                goto __err;
            }

            log_debug("USB_DT_CS_ENDPOINT");
            UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
        } else if (cur_type == USB_DT_ENDPOINT) {
            if (cur_len != USB_DT_ENDPOINT_SIZE) {
                len = -USB_DT_ENDPOINT;
                goto __err;
            }

            log_debug("USB_DT_ENDPOINT");
            UVC_HEXDUMP((u8 *)(pBuf + len), cur_len);
            memcpy(&end_desc, pBuf + len, USB_DT_ENDPOINT_SIZE);

            if (end_desc.bEndpointAddress & USB_DIR_IN) {
                log_debug("Endpoint IN %x", end_desc.bEndpointAddress);
            } else {
                log_debug("Endpoint OUT %x", end_desc.bEndpointAddress);
            }

            log_debug("wMaxPacketSize  = %d, %d additional transaction", end_desc.wMaxPacketSize & 0x7ff, end_desc.wMaxPacketSize >> 11);

            if ((end_desc.bmAttributes & USB_ENDPOINT_XFERTYPE_MASK) == USB_ENDPOINT_XFER_BULK) {
                log_debug(">>>>>XFER_BULK\n");
            } else if ((end_desc.bmAttributes & USB_ENDPOINT_XFERTYPE_MASK) == USB_ENDPOINT_XFER_INT) {
                log_debug(">>>>>XFER_INT = %d\n", end_desc.bInterval);
                int_ep = 1;
            } else if ((end_desc.bmAttributes & USB_ENDPOINT_XFERTYPE_MASK) == USB_ENDPOINT_XFER_ISOC) {
                log_debug(">>>>>XFER_ISOC = %d\n", end_desc.bInterval);
            } else if ((end_desc.bmAttributes & USB_ENDPOINT_XFERTYPE_MASK) == USB_ENDPOINT_XFER_CONTROL) {
                log_debug(">>>>>XFER_CONTROL\n");
            }

#if TCFG_HOST_UVC_PREFER_MJPEG
            /*
             * 记录当前解析格式的码流端点。共享的 ep 字段记录的是整个
             * 配置中最大的端点, 可能属于另一种格式。
             */
            {
                u8 xfer = end_desc.bmAttributes & USB_ENDPOINT_XFERTYPE_MASK;

                if ((xfer == USB_ENDPOINT_XFER_ISOC ||
                     xfer == USB_ENDPOINT_XFER_BULK) && cur_vs_fmt) {
                    u8 ep = end_desc.bEndpointAddress & 0x0f;

                    if (cur_vs_fmt == 1 && end_desc.wMaxPacketSize >= mjpeg_maxpkt) {
                        mjpeg_ep = ep;
                        mjpeg_vs_itf = uvc->vs_itf_num;
                        mjpeg_alt = (u8)AlternateSetting;
                        mjpeg_xfer = xfer;
                        mjpeg_maxpkt = end_desc.wMaxPacketSize;
                        mjpeg_interval = end_desc.bInterval;
                    }
                }
            }
#endif

            if ((end_desc.bmAttributes & USB_ENDPOINT_XFERTYPE_MASK) == USB_ENDPOINT_XFER_INT) {
                uvc->int_ep.epin = end_desc.bEndpointAddress & 0x0f;
                uvc->int_ep.interval = end_desc.bInterval;
                uvc->int_ep.wMaxPacketSize = end_desc.wMaxPacketSize;
                uvc->int_ep.enable = 1;

            } else if ((end_desc.bmAttributes & USB_ENDPOINT_XFERTYPE_MASK) == USB_ENDPOINT_XFER_ISOC) {
                cur_vs_ep = end_desc.bEndpointAddress & 0x0f;
                /* 修改原因: 在解析端点描述符时,将当前端点地址保存到 cur_vs_ep,供后续 FORMAT 描述符解析时使用。原代码没有保存此信息。 */
                if (end_desc.wMaxPacketSize > wMaxPacketSize) {
                    wMaxPacketSize = end_desc.wMaxPacketSize;
                    uvc->ep = end_desc.bEndpointAddress & 0x0f;
                    uvc->wMaxPacketSize = end_desc.wMaxPacketSize;
                    uvc->interval = end_desc.bInterval;
                    uvc->if_alt_num = AlternateSetting;
                    uvc->xfer_type = USB_ENDPOINT_XFER_ISOC;
                }
            } else if ((end_desc.bmAttributes & USB_ENDPOINT_XFERTYPE_MASK) == USB_ENDPOINT_XFER_BULK) {
                cur_vs_ep = end_desc.bEndpointAddress & 0x0f;
                /* 修改原因: 同上,BULK 传输类型也需要保存端点信息。 */
                if (end_desc.wMaxPacketSize > wMaxPacketSize) {
                    wMaxPacketSize = end_desc.wMaxPacketSize;
                    uvc->ep = end_desc.bEndpointAddress & 0x0f;
                    uvc->wMaxPacketSize = end_desc.wMaxPacketSize;
                    uvc->interval = end_desc.bInterval;
                    uvc->if_alt_num = AlternateSetting;
                    uvc->xfer_type = USB_ENDPOINT_XFER_BULK;
                }
            }
            /*log_d("=======[%s - %d] >>>> \nif_alt_num : %d\ninterval : %d\nwMaxPacketSize : %d\n", __FUNCTION__,*/
            /*__LINE__, AlternateSetting, end_desc.bInterval, end_desc.wMaxPacketSize);*/
        } else {
            log_error("error %x", len);
            UVC_HEXDUMP((u8 *)(pBuf + len), 16);
            loop = 0;
            cur_len = 0;
        }
        len += cur_len;
    }

#if TCFG_HOST_UVC_PREFER_MJPEG
    /*
     * 摄像头同时支持 MJPEG 与 H264 时改走 MJPEG。清掉 FRAME_BASED 位后,
     * 后续所有判断(端点、alt 配置、格式索引、帧回调类型)都会走 MJPEG 通路。
     *
     * 注意不能以 mjpeg_maxpkt 为条件: 有些 bulk 摄像头三种格式共用一个端点,
     * 端点描述符排在格式描述符之前, 解析端点时还不知道它属于 MJPEG
     * (mjpeg_maxpkt 为 0)。此时保持解析过程中记录的共享端点即可。
     */
    if (uvc->format & UVC_VS_FORMAT_MJPEG) {
        uvc->format &= ~UVC_VS_FORMAT_FRAME_BASED;
        if (mjpeg_maxpkt) {
            uvc->ep = mjpeg_ep;
            uvc->vs_itf_num = mjpeg_vs_itf;
            uvc->if_alt_num = mjpeg_alt;
            uvc->xfer_type = mjpeg_xfer;
            uvc->wMaxPacketSize = mjpeg_maxpkt;
            uvc->interval = mjpeg_interval;
            uvc->fps = mjpeg_fps;
        }
    }
#endif

    /*
     * format 按位累加了所有 VS 格式, 因此必须按位判断: 同时支持 MJPEG 和
     * YUV 的摄像头会得到 0x0a, 若按相等判断则一个格式的端点都保存不下来。
     */
    if (uvc->format & UVC_VS_FORMAT_FRAME_BASED) {
        uvc->h264_ep = uvc->ep;
        uvc->h264_vs_itf_num = uvc->vs_itf_num;
        uvc->h264_if_alt_num = uvc->if_alt_num;
    } else if (uvc->format & UVC_VS_FORMAT_MJPEG) {
        uvc->mjpeg_ep = uvc->ep;
        uvc->mjpeg_vs_itf_num = uvc->vs_itf_num;
        uvc->mjpeg_if_alt_num = uvc->if_alt_num;
    } else {
        uvc->mjpeg_if_alt_num = uvc->if_alt_num;
    }

    /*
     * usb_uvc_info() 在声明了 FRAME_BASED 时 commit H264, 否则 commit
     * MJPEG, 因此 cur_frame 必须索引对应的那张帧表。
     */
    {
        struct usb_uvc *chosen_uvc = real_uvc;
        u8 chosen_cur_frame = (u8)uvc->cur_frame;
        u8 chosen_reso_num = (u8)uvc->reso_num;

        if ((uvc->format & UVC_VS_FORMAT_FRAME_BASED) && h264_uvc) {
            chosen_uvc = h264_uvc;
            chosen_cur_frame = h264_cur_frame;
            chosen_reso_num = h264_reso_num;
        } else if (mjpeg_uvc) {
            chosen_uvc = mjpeg_uvc;
            chosen_cur_frame = mjpeg_cur_frame;
            chosen_reso_num = mjpeg_reso_num;
        }

        /*
         * real_uvc 指向最后解析的格式帧表, 每个指针只能释放一次。
         * 优先 MJPEG 时可能选中另一张表, 而 real_uvc 仍指向 H264 那张。
         */
        if (mjpeg_uvc && mjpeg_uvc != chosen_uvc) {
            free(mjpeg_uvc);
        }
        if (h264_uvc && h264_uvc != chosen_uvc && h264_uvc != mjpeg_uvc) {
            free(h264_uvc);
        }
        if (real_uvc && real_uvc != chosen_uvc &&
            real_uvc != mjpeg_uvc && real_uvc != h264_uvc) {
            free(real_uvc);
        }
        real_uvc = chosen_uvc;
        if (real_uvc) {
            uvc->cur_frame = chosen_cur_frame;
            uvc->reso_num = chosen_reso_num;
        }
    }

    if (real_uvc) {
        memcpy(real_uvc, uvc, sizeof(*uvc));
    }
    free(uvc);
    uvc = NULL;
    struct usb_uvc *uvc_old = uvc_host_inf[usb_id].dev.uvc;
    if (real_uvc) {
        if (!format_support && uvc_old) {
            uvc_old->ep = real_uvc->ep;
            free(real_uvc);
        } else {
            if (uvc_old) {
                if (!real_uvc->mjpeg_ep && uvc_old->mjpeg_ep) {
                    real_uvc->mjpeg_ep = uvc_old->mjpeg_ep;
                    real_uvc->mjpeg_vs_itf_num = uvc_old->mjpeg_vs_itf_num;
                    real_uvc->mjpeg_if_alt_num = uvc_old->mjpeg_if_alt_num;
                }
                if (!real_uvc->h264_ep && uvc_old->h264_ep) {
                    real_uvc->h264_ep = uvc_old->h264_ep;
                    real_uvc->h264_vs_itf_num = uvc_old->h264_vs_itf_num;
                    real_uvc->h264_if_alt_num = uvc_old->h264_if_alt_num;
                }
                /*
                 * 该端点缓冲属于上一轮插拔周期。只有在 host 离线时释放才安全;
                 * 传输过程中它仍可能是 DMA 目标, 此时宁可泄漏也不能
                 * 留下 use-after-free。
                 */
                if (uvc_old->ep_buffer) {
                    if (!uvc_manager[usb_id].online) {
                        usb_h_free_ep_buffer(usb_id, uvc_old->ep_buffer);
                        uvc_old->ep_buffer = NULL;
                    } else {
                        log_error("uvc: parser replace while online, keep ep buffer");
                    }
                }
                free(uvc_old);
            }
            uvc_host_inf[usb_id].dev.uvc = real_uvc;
        }
    }
    host_dev->interface_info[interface_num] = &uvc_host_inf[usb_id];
    hdl->dev.private_data = host_dev;
    hdl->name = usb_id ? "uvc1" : "uvc0";
    hdl->frame_cnt = 0;

    return len;

__err:
    log_error("error in usb_uvc_parser");
    if (mjpeg_uvc && mjpeg_uvc != real_uvc) {
        free(mjpeg_uvc);
        mjpeg_uvc = NULL;
    }
    if (h264_uvc && h264_uvc != real_uvc && h264_uvc != mjpeg_uvc) {
        free(h264_uvc);
        h264_uvc = NULL;
    }
    if (real_uvc) {
        free(real_uvc);
        real_uvc = NULL;
    }
    if (uvc) {
        free(uvc);
        uvc = NULL;
    }
    return len;
}

/*
 * 匹配 UVC 的 VideoControl 接口, 让 host 框架把设备交给 usb_uvc_parser()。
 * 只匹配 VC(subclass 1): parser 一次调用就会解析完整的 VC+VS 描述符组,
 * 紧随其后的 VideoStreaming 接口不能再匹配一次。
 */
static bool _usb_uvc_match(const struct usb_device_descriptor *device_desc,
                           const struct usb_interface_descriptor *interface_desc,
                           const u8 *cfg_buf, u32 cfg_len)
{
    return interface_desc->bInterfaceClass == USB_CLASS_VIDEO &&
           interface_desc->bInterfaceSubClass == UVC_SC_VIDEOCONTROL;
}

USB_HOST_CLASS_REGISTER(_usb_uvc_match, usb_uvc_parser,
                        USB_CLASS_VIDEO, "uvc%d");

#define     USB_GET_REQ		(USB_DIR_IN|USB_TYPE_CLASS|USB_RECIP_INTERFACE)
#define     USB_SET_REQ		(USB_DIR_OUT|USB_TYPE_CLASS|USB_RECIP_INTERFACE)

int uvc_host_req_processing_unit(void *fd, struct uvc_processing_unit *pu)
{
    struct device *device = (struct device *)fd;
    int err = 0;
    struct usb_host_device *host_dev = device_to_usbdev(device);

    err = usb_control_msg(host_dev, pu->request, pu->type, pu->value, pu->index, (u8 *)pu->buf, pu->len);

    return err;
}

static u8 Video_Probe_Commit_Control[26] = {
    0x00, 0x00,                     //bmHint
    0x01,                           //FormatIndex
    0x01,                           //FrameIndex
    DW1BYTE(FRAME_FPS_0), DW2BYTE(FRAME_FPS_0), DW3BYTE(FRAME_FPS_0), DW4BYTE(FRAME_FPS_0), //dwFrameInterval Frame interval in 100 ns units.
    0x00, 0x00,                     //KeyFrameRate
    0x00, 0x00,                     //PFrameRate
    0x00, 0x27,                     //CompQuanlity
    0x00, 0x00,                     //CompWindowsSize
    0x00, 0x00, //0x32,0x00,                      //Delay
    DW1BYTE(300 * 1024), DW2BYTE(300 * 1024), DW3BYTE(300 * 1024), DW4BYTE(300 * 1024), //MaxVideoFrameSize
    LOBYTE(512), HIBYTE(512), 0x00, 0x00, //MaxPayLoadTransferSize
};

static u32 StreamInterfaceNum_get_cur(struct device *device, u16 id)
{
    u32 ret;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    usb_dev usb_id = host_device2id(host_dev);
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    struct usb_uvc *uvc = device_to_uvc(device);
    if (!uvc) {
        return -1;
    }
    id = cpu_to_be16(id);
    ret = usb_control_msg(host_dev, UVC_GET_CUR, USB_GET_REQ, id, uvc->vs_itf_num, Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));
    //log_debug("%s:%x\n",__FUNCTION__,id);
    check_ret(ret);
    return DEV_ERR_NONE;
}
static u32 StreamInterfaceNum_set_cur(struct device *device, u16 id)
{
    u32 ret;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    usb_dev usb_id = host_device2id(host_dev);
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    struct usb_uvc *uvc = device_to_uvc(device);
    if (!uvc) {
        return -1;
    }
    id = cpu_to_be16(id);
    u8 set_fmt_idx = (uvc->format & UVC_VS_FORMAT_FRAME_BASED) ? uvc->h264_format_index : uvc->mjpeg_format_index;
    Video_Probe_Commit_Control[2] = set_fmt_idx;
    Video_Probe_Commit_Control[3] = uvc->cur_frame;
    log_debug("%s:fmt_idx:%x cur_frame:%x\n", __func__, set_fmt_idx, uvc->cur_frame);
    ret = usb_control_msg(host_dev, UVC_SET_CUR, USB_SET_REQ, id, uvc->vs_itf_num, Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));
    //log_debug("%s:%x\n",__FUNCTION__,usb_id);
    check_ret(ret);
    return DEV_ERR_NONE;
}
static void Stream_head_analysis(u8 *rx_addr)
{
#if 0
    u32 frame_cnt = 0, scr = 0;
    u16 sof_count = 0;
    /// Stream Head
    rx_addr[0x00] = 0x0C;//Head Length
    rx_addr[0x01] = hdr->bfh_val; //BFH[0] [7:0]={EOH,ERR,STI,RES,SCR,PTS,EOF,FID}
    /* rx_addr[0x1] &= ~(BIT(2) | BIT(3) | BIT(5) | BIT(6)); */
    frame_cnt = hdr->frame_cnt;
    rx_addr[0x02] = frame_cnt ;//PTS[7:0]
    rx_addr[0x03] = (frame_cnt >> 8); //PTS[15:8]
    rx_addr[0x04] = (frame_cnt >> 16) ; //PTS[23:16]
    rx_addr[0x05] = (frame_cnt >> 24) ; //PTS[31:24]
    scr = hdr->scr;
    rx_addr[0x06] = DW1BYTE(scr);//SCR[7:0]
    rx_addr[0x07] = DW2BYTE(scr);//SCR[15:8]
    rx_addr[0x08] = DW3BYTE(scr);//SCR[23:16]
    rx_addr[0x09] = DW4BYTE(scr);//SCR[31:24]
    sof_count = hdr->sof_cnt;
    rx_addr[0x0A] = LOBYTE(sof_count); //SCR[42:32] 1KHz SOF token counter
    rx_addr[0x0B] = HIBYTE(sof_count); //SCR[47:42] res set to 0.
#endif
}

static struct uvc_stream_list uvc_global_l[USB_MAX_HW_NUM][ISO_INTR_CNT];

static void vs_iso_handler(struct usb_host_device *host_dev, u32 ep)
{
    usb_dev usb_id;
    int rx_len;
    u8 *start_addr;
    u8 error_flag = 0;
    /* u8 stream_state = 0; */
    u32 maxpsize;
    static u32 trans_err_cnt[USB_MAX_HW_NUM] = {0};
    struct device *device;
    struct usb_uvc *uvc;
    if (!host_dev) {
        return;
    }
    usb_id = host_device2id(host_dev);
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    device = &hdl->dev;
    if (!device) {
        return;
    }
    uvc = device_to_uvc(device);
    hdl->in_irq = 1;
    if (!uvc || !hdl->online || !hdl->open) {
        hdl->in_irq = 0;
        return;
    }
    maxpsize = (uvc->wMaxPacketSize & 0x7ff) * (((uvc->wMaxPacketSize >> 11) & 0x3) + 1);
    rx_len = usb_h_ep_read_async(usb_id, uvc->host_ep, uvc->ep, hdl->buffer, maxpsize, USB_ENDPOINT_XFER_ISOC, 0);
    if (rx_len < 0) {
        uvc->error_frame = 1;
        {
            static int rxn = 0;
            if (rxn < 3) {
                log_error("[RX_NEG] rx_len<0 set error_frame=1\n");
                rxn++;
            }
        }
        if (uvc->stream_out) {
            g_bulk_stream_errs++;
            uvc->stream_out(uvc->priv, -1, NULL, STREAM_ERR);
        }
        trans_err_cnt[usb_id]++;
        if (trans_err_cnt[usb_id] >= 1000) {
            trans_err_cnt[usb_id] = 0;
            usb_host_force_reset(usb_id);
        }
    } else {
        trans_err_cnt[usb_id] = 0;
    }
    usb_h_ep_read_async(usb_id, uvc->host_ep, uvc->ep, NULL, 0, USB_ENDPOINT_XFER_ISOC, 1);
    start_addr = hdl->buffer;
    struct uvc_stream_list *uvc_list = uvc_global_l[usb_id];
    if (rx_len > 0 && rx_len > start_addr[0]) {
        rx_len -= start_addr[0];
        error_flag = start_addr[1];
        /* if (!uvc->error_frame) { */
        uvc_list->addr = start_addr + start_addr[0];
        uvc_list->length = rx_len;
        /* } */
        if (start_addr[0] != 0x0c && start_addr[0] != 0x02) {
            log_debug("start_addr = %x", start_addr[0]);
            uvc->error_frame = 1;
            if (uvc->stream_out) {
                g_bulk_stream_errs++;
                uvc->stream_out(uvc->priv, -1, NULL, STREAM_ERR);
            }
        }
        //BFH[0] [7:0]={EOH,ERR,STI,RES,SCR,PTS,EOF,FID}
        if ((error_flag & BIT(6)) && uvc->error_frame == 0) {
            g_bulk_stream_errs++;
        }
        if (error_flag & BIT(1)) { //endof frame
            if (!uvc->error_frame) {
                if (uvc->stream_out) {
                    uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_EOF);
                    /* stream_state = STREAM_EOF; */
                    hdl->frame_cnt++;
                }
            }
            uvc->error_frame = 0;//clear error_frame pending
        } else {
            if (!uvc->error_frame) {
                if (uvc->bfh != (error_flag & BIT(0))) { //new frame
                    uvc->bfh = error_flag & BIT(0);//clear error_frame pending
                    if (uvc->stream_out) {
                        uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                        /* stream_state = STREAM_SOF; */
                    }
                } else {
                    if (uvc->stream_out) {
                        uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                        /* stream_state = STREAM_NO_ERR; */
                    }
                }
            }
        }
    }

    hdl->in_irq = 0;
}
static void vs_iso_burst_handler(struct usb_host_device *host_dev, u32 ep)
{
#if ISO_INTR_MODE == 2

    usb_dev usb_id;
    int rx_len;
    int total_rx_len;
    u8 *start_addr;
    u8 error_flag = 0;
    /* u8 stream_state = 0; */
    u32 maxpsize;
    u32 rlen_table[8];
    u32 uvc_pos = 0;
    u32 valid_cnt = 0;
    static u32 trans_err_cnt[USB_MAX_HW_NUM] = {0};
    struct device *device;
    struct usb_uvc *uvc;

    if (!host_dev) {
        return;
    }
    usb_id = host_device2id(host_dev);
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    device = &hdl->dev;
    if (!device) {
        return;
    }
    uvc = device_to_uvc(device);
    hdl->in_irq = 1;
    if (!uvc || !hdl->online || !hdl->open) {
        hdl->in_irq = 0;
        return;
    }
    maxpsize = (uvc->wMaxPacketSize & 0x7ff) * (((uvc->wMaxPacketSize >> 11) & 0x3) + 1);
    total_rx_len = usb_h_ep_burst_read_async(usb_id, uvc->host_ep, uvc->ep, ISO_INTR_CNT, rlen_table, hdl->buffer, maxpsize * ISO_INTR_CNT, USB_ENDPOINT_XFER_ISOC, 0);
    if (total_rx_len < 0) {
        uvc->error_frame = 1;
        if (uvc->stream_out) {
            g_bulk_stream_errs++;
            uvc->stream_out(uvc->priv, -1, NULL, STREAM_ERR);
        }
        trans_err_cnt[usb_id]++;
        if (trans_err_cnt[usb_id] >= 1000) {
            trans_err_cnt[usb_id] = 0;
            usb_host_force_reset(usb_id);
        }
    } else {
        trans_err_cnt[usb_id] = 0;
        /* printf("total_len %d\n", total_rx_len); */
        /* printf_buf(hdl->buffer, total_rx_len); */
    }
    //触发下一次接收
    usb_h_ep_burst_read_async(usb_id, uvc->host_ep, uvc->ep, 0, NULL, NULL, 0, USB_ENDPOINT_XFER_ISOC, 1);
    start_addr = hdl->buffer;
    struct uvc_stream_list *uvc_list = uvc_global_l[usb_id];
    if (total_rx_len > 0) {
        for (int i = 0; i < ISO_INTR_CNT; i++) {
            rx_len = rlen_table[i];
            /* printf("r %d\n", rx_len); */
            /* printf_buf(start_addr, rx_len); */
            if (rx_len > start_addr[0]) {
                rx_len -= start_addr[0];
            } else {
                /* start_addr += rx_len; */
                start_addr += (rx_len + 3) / 4 * 4;
                continue;
            }
            error_flag = start_addr[1];
            if (!uvc->error_frame) {
                uvc_list[uvc_pos + valid_cnt].addr = start_addr + start_addr[0];
                uvc_list[uvc_pos + valid_cnt].length = rx_len;
                valid_cnt++;
            }
            if (start_addr[0] != 0x0c && start_addr[0] != 0x02) {
                log_debug("start_addr = %x", start_addr[0]);
                uvc->error_frame = 1;
                valid_cnt = 0;
                if (uvc->stream_out) {
                    g_bulk_stream_errs++;
                    uvc->stream_out(uvc->priv, -1, NULL, STREAM_ERR);
                }
            }
            //BFH[0] [7:0]={EOH,ERR,STI,RES,SCR,PTS,EOF,FID}
            if ((error_flag & BIT(6)) && uvc->error_frame == 0) {
                g_bulk_stream_errs++;
            }
            if ((error_flag & BIT(1)) && !(uvc->format & UVC_VS_FORMAT_FRAME_BASED)) { //endof frame
                if (!uvc->error_frame) {
                    if (uvc->stream_out) {
                        uvc->stream_out(uvc->priv, valid_cnt, &uvc_list[uvc_pos], STREAM_EOF);
                        /* stream_state = STREAM_EOF; */
                        hdl->frame_cnt++;
                        uvc_pos += valid_cnt;
                    }

                }
                valid_cnt = 0;
                uvc->error_frame = 0;//clear error_frame pending
            }
            if (uvc->bfh != (error_flag & BIT(0))) { //new frame
                uvc->bfh = error_flag & BIT(0);//clear error_frame pending
                if (!uvc->error_frame) {
                    uvc_pos += (valid_cnt - 1);
                    valid_cnt = 1;
                } else {
                    uvc_pos += valid_cnt;
                    valid_cnt = 0;
                }
                if (uvc->stream_out) {
                    uvc->stream_out(uvc->priv, -1, NULL, STREAM_SOF);
                    /* stream_state = STREAM_SOF; */
                }
                uvc->error_frame = 0;//clear error_frame pending
            }

            start_addr += rx_len + start_addr[0];
        }
        if (!uvc->error_frame && valid_cnt) {
            if (uvc->stream_out) {
                uvc->stream_out(uvc->priv, valid_cnt, &uvc_list[uvc_pos], STREAM_NO_ERR);
                /* stream_state = STREAM_NO_ERR; */
            }
        }
    }
    hdl->in_irq = 0;
#endif
}
static void vs_bulk_handler(struct usb_host_device *host_dev, u32 ep)
{
    usb_dev usb_id;
    u8 _header;
    int rx_len;
    u8 *start_addr;
    u8 error_flag = 0;
    /* u8 stream_state = 0; */
    u8 *last_buf;
    static u32 trans_err_cnt[USB_MAX_HW_NUM] = {0};
    static u32 last_len[USB_MAX_HW_NUM];
    static u32 frame_len[USB_MAX_HW_NUM];
    static u32 bulk_rx_bytes[USB_MAX_HW_NUM] = {0};
    static u8 mjpeg_active1[USB_MAX_HW_NUM] = {0};
    u32 maxpsize;
    struct device *device;
    struct usb_uvc *uvc;
    if (!host_dev) {
        return;
    }
    usb_id = host_device2id(host_dev);
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    device = &hdl->dev;
    if (!device) {
        return;
    }
    uvc = device_to_uvc(device);
    hdl->in_irq = 1;
    if (!uvc || !hdl->online || !hdl->open) {
        hdl->in_irq = 0;
        return;
    }
    maxpsize = (uvc->wMaxPacketSize & 0x7ff) * (((uvc->wMaxPacketSize >> 11) & 0x3) + 1);
    rx_len = usb_h_ep_read_async(usb_id, uvc->host_ep, uvc->ep, hdl->buffer, maxpsize * UVC_BULK_READ_MULT, USB_ENDPOINT_XFER_BULK, 0);//异步读取当前数据包
    if (rx_len > 0) {
        memcpy(hdl->save_buf, hdl->buffer, rx_len);
    }
    start_addr = hdl->save_buf;
    usb_h_ep_read_async(usb_id, uvc->host_ep, uvc->ep, NULL, 0, USB_ENDPOINT_XFER_BULK, 1);
    {
        /* update global stats */
        if (rx_len > 0) {
            g_bulk_rx_pkts++;
            g_bulk_rx_bytes += rx_len;
            if (rx_len < g_bulk_rx_min) {
                g_bulk_rx_min = rx_len;
            }
            if (rx_len > g_bulk_rx_max) {
                g_bulk_rx_max = rx_len;
            }
        } else if (rx_len < 0) {
            g_bulk_rx_errs++;
        }
    }
    if (rx_len < 0) {
        uvc->error_frame = 1;
        {
            static int rxn = 0;
            if (rxn < 3) {
                log_error("[RX_NEG] rx_len<0 set error_frame=1\n");
                rxn++;
            }
        }
        if (uvc->stream_out) {
            g_bulk_stream_errs++;
            uvc->stream_out(uvc->priv, -1, NULL, STREAM_ERR);
        }
        trans_err_cnt[usb_id]++;
        if (trans_err_cnt[usb_id] >= 1000) {
            trans_err_cnt[usb_id] = 0;
            usb_host_force_reset(usb_id);
        }
    } else {
        trans_err_cnt[usb_id] = 0;
    }

    struct uvc_stream_list *uvc_list = uvc_global_l[usb_id];
    if (rx_len > 0) {
        _header = 0;
        last_buf = &hdl->buffer[maxpsize];
        if (rx_len == 0 || rx_len > maxpsize) {
            static int rx0_cnt = 0;
            if (rx_len == 0 && rx0_cnt < 5) {
                // printf("[RX0] rx_len=0 early return #%d (maxpsize=%d)\n", rx0_cnt, maxpsize);
                rx0_cnt++;
            }
            hdl->in_irq = 0;
            return;
        }
        if ((uvc->format & UVC_VS_FORMAT_FRAME_BASED) && rx_len <= 12) {
            int all_zero = 1;
            for (int zi = 0; zi < rx_len; zi++) {
                if (start_addr[zi]) {
                    all_zero = 0;
                    break;
                }
            }
            if (all_zero) {
                hdl->in_irq = 0;
                return;
            }
        }
        if (uvc->format & UVC_VS_FORMAT_FRAME_BASED) {
            if (start_addr[0] == 0x0c) {
                if ((start_addr[1] & 0x80) == 0x80) {
                    if (start_addr[1] == 0x8f && rx_len <= start_addr[0]) {
                        hdl->in_irq = 0;
                        return;
                    }
                    if ((start_addr[0x0c] == 0x00) &&
                        (start_addr[0x0d] == 0x00) &&
                        (start_addr[0x0e] == 0x00) &&
                        (start_addr[0x0f] == 0x01)) {
                        _header = 1;
                    }
                }
            } else if (start_addr[0] == 0x02) {
                if ((start_addr[1] & 0x80) == 0x80) {
                    if ((start_addr[0x02] == 0x00) &&
                        (start_addr[0x03] == 0x00) &&
                        (start_addr[0x04] == 0x00) &&
                        (start_addr[0x05] == 0x01)) {
                        _header = 1;
                    }
                }
            }
        } else {
            if (start_addr[0] == 0x0c) {
                if ((start_addr[1] & 0x8c) == 0x8c || (start_addr[1] & 0x8c) == 0x80) {
                    if (start_addr[1] == 0x8f && rx_len <= 0x0c) {
                        hdl->in_irq = 0;
                        return;

                    }
                    _header = 1;
                    if (start_addr[0x0c] == 0xff && start_addr[0x0d] == 0xd8) {
                        _header = 1;
                    }
                    if (*(u32 *)(&start_addr[0x0c]) == 0x1000000) {
                        _header = 1;
                    }
                } else if (((start_addr[1] & 0x0c) == 0x0c) || ((start_addr[1] & 0x0c) == 0x08)) {
                    /* Sony-style header: BIT(3) or BIT(2) set, BIT(7) clear.
                     * For EOF-only pkt (12B): accept directly.
                     * For data pkt (>12B): confirm with SOI at offset 12. */
                    if (rx_len == 0x0c || (rx_len > 0x0c && start_addr[0x0c] == 0xff && start_addr[0x0d] == 0xd8)) {
                        _header = 1;
                        if (rx_len > 0x0c) {
                            mjpeg_active1[usb_id] = 1;
                        }
                    } else if (mjpeg_active1[usb_id]) {
                        _header = 1;
                    }
                } else if (start_addr[1] == 0x02 || start_addr[1] == 0x03) {
                    if (*(u32 *)(&start_addr[0x0c]) == 0x1000000) {
                        _header = 1;
                    } else {
                        _header = 1; /* BIT(1) EOF header, no H264 start code */
                        {
                            static int hh_cnt = 0;
                            if (hh_cnt < 5) {
                                // printf("[HDR_FIX] _header\n");
                                hh_cnt++;
                            }
                        }
                    }
                } else {
                    /* BULK: 12-byte header with unrecognized bmHeaderInfo.
                     * In BULK mode every packet starts with a UVC header,
                     * so accept it unconditionally. */
                    _header = 1;
                    if (rx_len > 0x0c && start_addr[0x0c] == 0xff && start_addr[0x0d] == 0xd8) {
                        mjpeg_active1[usb_id] = 1;
                    }
                }
            } else if (start_addr[0] == 0x02) {
                /* BULK 2-byte UVC header: bHeaderLength=2 means this IS a header.
                 * Don't require EOH(bit7) - many devices don't set it. */
                _header = 1;
                if (rx_len > 2 && start_addr[0x02] == 0xff && start_addr[0x03] == 0xd8) {
                    mjpeg_active1[usb_id] = 1;
                }
            } else {
                /* BULK: unknown bHeaderLength - if in MJPEG stream, treat as header. */
                if (mjpeg_active1[usb_id]) {
                    start_addr[0] = 0;
                    _header = 1;
                }
            }
        }
        if (_header) {
            if (rx_len >= start_addr[0]) {
                rx_len -= start_addr[0];
            }
            uvc_list->addr = start_addr + start_addr[0];
            uvc_list->length = rx_len;
            error_flag = start_addr[1];
            if ((error_flag & BIT(6)) && (uvc->error_frame == 0)) {
                /* For MJPEG BULK: many cameras set ERR(bit6) unreliably.
                 * Ignore it to avoid dropping valid frames. */
                if (!mjpeg_active1[usb_id]) {
                    {
                        static int b6_cnt = 0;
                        if (b6_cnt < 10) {
                            // printf("[STATE] BIT6 ERR ef=%02x len=%d fcnt=%d\n", error_flag, rx_len, hdl->frame_cnt);
                            b6_cnt++;
                        }
                    }
                    uvc->error_frame = 1;
                    frame_len[usb_id] = 0;
                    if (uvc->stream_out) {
                        uvc->stream_out(uvc->priv, -1, NULL, STREAM_ERR);
                    }
                    g_bulk_stream_errs++;
                }
            }
            if ((error_flag & BIT(1)) && !(uvc->format & UVC_VS_FORMAT_FRAME_BASED)) {
                if (mjpeg_active1[usb_id] && (error_flag & BIT(6))) {
                    /* ERR+EOF: segment boundary, not frame end. Keep accumulating. */
                    if (!uvc->error_frame && uvc_list->length && uvc->stream_out) {
                        uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                    }
                    bulk_rx_bytes[usb_id] += rx_len;
                    frame_len[usb_id] += rx_len;
                    // {static u32 seg1=0;if(seg1<200){printf("[SEG_END1] ef=%02x flen=%d\r\n",error_flag,frame_len[usb_id]);seg1++;}}
                } else {
                    /* EOF without ERR (or non-MJPEG): real frame end. */
                    if (!uvc->error_frame) {
                        if (uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_EOF);
                            hdl->frame_cnt++;
                        }
                    }
                    {
                        static int eof_dbg = 0;
                        if (eof_dbg < 20) {
                            // printf("[EOF_DBG] BULK EOF ef=%02x len=%d frame_cnt=%d\n", error_flag, rx_len, hdl->frame_cnt);
                            eof_dbg++;
                        }
                    }
                    {
                        // printf("[EOF_SUM] fr#%d pkts=%d hdr_ok=%d hdr_bad=%d\r\n",
                    }
                    uvc->error_frame = 0;
                    frame_len[usb_id] = 0;
                    mjpeg_active1[usb_id] = 0;
                }
            } else if (uvc->bfh != (error_flag & BIT(0))) {
                uvc->bfh = error_flag & BIT(0);
                u8 orig_hdr_len = start_addr[0];
                if (uvc->format & UVC_VS_FORMAT_FRAME_BASED) {
                    if (!uvc->error_frame) {
                        if (uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 0, uvc_list, STREAM_EOF);
                            hdl->frame_cnt++;
                        }
                    }
                    uvc->error_frame = 0;
                    if (uvc_list->length) {
                        if (uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                        }
                        bulk_rx_bytes[usb_id] += rx_len;
                        frame_len[usb_id] = rx_len;
                    }
                    {
                        static int fid1 = 0;
                        if (fid1 < 10) {
                            // printf("[STATE] FID-CHG ef=%02x rx_len=%d fcnt=%d\n", error_flag, rx_len, hdl->frame_cnt);
                            fid1++;
                        }
                    }
                } else {
                    if ((last_len[usb_id] >= 2 &&
                         last_buf[last_len[usb_id] - 2] == 0xff &&
                         last_buf[last_len[usb_id] - 1] == 0xd9) ||
                        (last_len[usb_id] == 1 && last_buf[last_len[usb_id] - 1] == 0xd9) ||
                        (last_len[usb_id] >= 4 && last_buf[last_len[usb_id] - 4] == 0x55 && last_buf[last_len[usb_id] - 3] == 0xAA && last_buf[last_len[usb_id] - 2] == 0x66 && last_buf[last_len[usb_id] - 1] == 0xCC)) {
                        if (!uvc->error_frame) {
                            if (uvc->stream_out) {
                                uvc->stream_out(uvc->priv, 0, uvc_list, STREAM_EOF);
                                hdl->frame_cnt++;
                            }
                        }
                        if (uvc_list->length) {
                            if (uvc->stream_out) {
                                uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                            }
                            uvc->error_frame = 0;
                            bulk_rx_bytes[usb_id] += rx_len;
                            frame_len[usb_id] = rx_len;
                        }
                    } else if (last_len[usb_id] >= 2) {
                        if (!uvc->error_frame) {
                            if (uvc->stream_out) {
                                uvc->stream_out(uvc->priv, 0, uvc_list, STREAM_EOF);
                                hdl->frame_cnt++;
                            }
                        }
                        if (uvc_list->length) {
                            {
                                static int sf_cnt = 0;
                                if (sf_cnt < 10) {
                                    // printf("[STATE] SOF ef=%02x len=%d fcnt=%d\n", error_flag, rx_len, hdl->frame_cnt);
                                    sf_cnt++;
                                }
                            }
                            if (uvc->stream_out) {
                                uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                            }
                            uvc->error_frame = 0;
                            bulk_rx_bytes[usb_id] += rx_len;
                            frame_len[usb_id] = rx_len;
                        }
                    } else {
                        if (last_len[usb_id] == 0 && uvc_list->length) {
                            if (uvc->stream_out) {
                                uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                            }
                            uvc->error_frame = 0;
                            bulk_rx_bytes[usb_id] += rx_len;
                            frame_len[usb_id] = rx_len;
                        } else {
                            uvc->error_frame = 1;
                            if (uvc->stream_out) {
                                g_bulk_stream_errs++;
                                uvc->stream_out(uvc->priv, -1, NULL, STREAM_ERR);
                            }
                            frame_len[usb_id] = 0;
                        }
                    }
                }
            } else if (uvc->format & UVC_VS_FORMAT_FRAME_BASED) {
                {
                    static int nc_cnt = 0;
                    if (nc_cnt < 10) {
                        // printf("[STATE] NOCHG ef=%02x len=%d fcnt=%d\n", error_flag, rx_len, hdl->frame_cnt);
                        nc_cnt++;
                    }
                }
                if (!uvc->error_frame && uvc_list->length) {
                    if (uvc->stream_out) {
                        uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                    }
                    bulk_rx_bytes[usb_id] += rx_len;
                    frame_len[usb_id] += rx_len;
                }
            } else {
                if (!uvc->error_frame && uvc_list->length && uvc->stream_out) {
                    uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                }
                bulk_rx_bytes[usb_id] += rx_len;
                frame_len[usb_id] += rx_len;
            }
            last_len[usb_id] = rx_len;
            memcpy(last_buf, start_addr + start_addr[0], rx_len);
        } else {
            uvc_list->addr = start_addr;
            uvc_list->length = rx_len;
            /* Non-header H264 packets are pure payload - no UVC header to strip. */

            if (!uvc->error_frame) {
                if (uvc->stream_out) {
                    uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                }
                bulk_rx_bytes[usb_id] += rx_len;
                frame_len[usb_id] += rx_len;
            } else if (uvc->format & UVC_VS_FORMAT_FRAME_BASED) {
                g_error_frame_pay_drops++;
                {
                    static int pd = 0;
                    if (pd < 10) {
                        pd++;
                        log_error("[PAY_DROP] err_frame=1 drop len=%d\n", rx_len);
                    }
                }
            }
            last_len[usb_id] = rx_len;
            memcpy(last_buf, start_addr, rx_len);
        }
    }
    hdl->in_irq = 0;
}

/**
 * @brief       探测并剥除"逐包带头"BULK 读回中的 UVC 载荷头
 *
 * @param:      buf:       读回数据(会被就地压缩)
 * @param:      len:       读回长度
 * @param:      maxpsize:  UVC 包大小
 * @param:      flag:      输出, 最后一个包的 bmHeaderInfo(FID 取这一包)
 * @param:      any_eof:   输出, 任一包带 EOF(bit1) 则为 1(帧尾在本段内)
 *
 * @return:     压紧后的长度; 未命中逐包带头特征时返回 len
 **/
static int bulk2_compact_hdr_pkts(u8 *buf, int len, u32 maxpsize,
                                  u8 *flag, u8 *any_eof)
{
    int off;
    int out = 0;
    u8 last = 0;
    u8 eof = 0;

    /* 单包读回由原有包头识别逻辑处理, 这里只处理多包读回 */
    if (buf == NULL || maxpsize < 16 || maxpsize >= (u32)len) {
        return len;
    }
    if (buf[0] != 0x02 && buf[0] != 0x0c) {
        return len;
    }
    for (off = (int)maxpsize; off < len; off += (int)maxpsize) {
        if (buf[off] != 0x02 && buf[off] != 0x0c) {
            return len;
        }
    }

    for (off = 0; off < len;) {
        int pkt = len - off;
        int hlen;

        if (pkt > (int)maxpsize) {
            pkt = (int)maxpsize;
        }
        if (buf[off] == 0x02) {
            hlen = 2;
        } else if (buf[off] == 0x0c) {
            hlen = 0x0c;
        } else {
            hlen = 0;
        }
        if (hlen > 0 && hlen <= pkt) {
            last = buf[off + 1];
            if (last & 0x02) {
                eof = 1;
            }
            memmove(buf + out, buf + off + hlen, (size_t)(pkt - hlen));
            out += pkt - hlen;
        } else {
            memmove(buf + out, buf + off, (size_t)pkt);
            out += pkt;
        }
        off += pkt;
    }
    *flag = last;
    *any_eof = eof;
    return out;
}

/**
 * @brief       uvc bulk 第2路接收
 *              usb0 bulk将走这个函数,usb1上的第2路uvc设备接收也会走这个函数
 *
 * @param:      host_dev: usb句柄
 * @param:      ep: 接收端点
 *
 * @return:     null
 **/
static void vs_bulk_handler2(struct usb_host_device *host_dev, u32 ep)
{
    /* log_debug("[UVC_DBG] bulk_irq2 triggered ep=%d", ep); */

    usb_dev usb_id;
    u8 _header;
    u8 flag_override = 0;
    u8 flag_override_en = 0;
    int rx_len;
    u8 *start_addr;
    u8 error_flag = 0;
    /* u8 stream_state = 0; */
    u8 *last_buf;
    static u32 trans_err_cnt[USB_MAX_HW_NUM] = {0};
    static u32 last_len[USB_MAX_HW_NUM];
    static u32 frame_len[USB_MAX_HW_NUM];
    static u32 frame_pkt_cnt[USB_MAX_HW_NUM] = {0};
    static u32 bulk_rx_bytes2[USB_MAX_HW_NUM] = {0};
    static u8 mjpeg_active2[USB_MAX_HW_NUM] = {0};
    static u8 frame_done2[USB_MAX_HW_NUM] = {0};
    static u8 prev_ff2[USB_MAX_HW_NUM] = {0};
    static u8 prev_was_short[USB_MAX_HW_NUM] = {1};

    u32 maxpsize;
    struct device *device;
    struct usb_uvc *uvc;
    if (!host_dev) {
        return;
    }
    /* putchar('2'); */

    usb_id = host_device2id(host_dev);
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    device = &hdl->dev;
    if (!device) {
        return;
    }
    uvc = uvc_host_inf[usb_id].dev.uvc;//device_to_uvc(device);
    hdl->in_irq = 1;
    if (!uvc || !hdl->online || !hdl->open) {
        hdl->in_irq = 0;
        return;
    }
    maxpsize = (uvc->wMaxPacketSize & 0x7ff) * (((uvc->wMaxPacketSize >> 11) & 0x3) + 1);
    rx_len = usb_h_ep_read_async(usb_id, uvc->host_ep, uvc->ep, hdl->buffer, maxpsize * UVC_BULK_READ_MULT, USB_ENDPOINT_XFER_BULK, 0);
    {
        /* update global stats */
        if (rx_len > 0) {
            g_bulk_rx_pkts++;
            g_bulk_rx_bytes += rx_len;
            if (rx_len < g_bulk_rx_min) {
                g_bulk_rx_min = rx_len;
            }
            if (rx_len > g_bulk_rx_max) {
                g_bulk_rx_max = rx_len;
            }
        } else if (rx_len < 0) {
            g_bulk_rx_errs++;
        }
    }
    if (rx_len < 0) {
        uvc->error_frame = 1;
        {
            static int rxn = 0;
            if (rxn < 3) {
                log_error("[RX_NEG] rx_len<0 set error_frame=1\n");
                rxn++;
            }
        }
        if (uvc->stream_out) {
            g_bulk_stream_errs++;
            uvc->stream_out(uvc->priv, -1, NULL, STREAM_ERR);
        }
        trans_err_cnt[usb_id]++;
        if (trans_err_cnt[usb_id] >= 1000) {
            trans_err_cnt[usb_id] = 0;
            usb_host_force_reset(usb_id);
        }
    } else {
        trans_err_cnt[usb_id] = 0;
    }

    if (rx_len > 0) {
        memcpy(hdl->save_buf, hdl->buffer, rx_len);
    }
    start_addr = hdl->save_buf;
    usb_h_ep_read_async(usb_id, uvc->host_ep, uvc->ep, NULL, 0, USB_ENDPOINT_XFER_BULK, 1);
    struct uvc_stream_list *uvc_list = uvc_global_l[0/*usb_id*/];
    if (rx_len > 0) {
        _header = 0;
        last_buf = &hdl->buffer[maxpsize];
        /* read 请求的长度是 maxpsize * UVC_BULK_READ_MULT, EPBUF 延迟取数时
         * 一次会带回多包。以前这里先用 > maxpsize 把整段丢掉, 造成码流
         * 中间成段缺失(拍照局部花屏/截断, 且丢掉的 EOI 让多帧累积成一帧)。
         * 一次读取的载荷头只在段首, 整段按一个载荷处理即可。 */
        if (rx_len == 0 || rx_len > UVC_BULK_SAVE_SIZE) {
            goto __bulk2_exit;
        }
        if ((uvc->format & UVC_VS_FORMAT_FRAME_BASED) && rx_len <= 12) {
            int all_zero = 1;
            for (int zi = 0; zi < rx_len; zi++) {
                if (start_addr[zi]) {
                    all_zero = 0;
                    break;
                }
            }
            if (all_zero) {
                goto __bulk2_exit;
            }
        }

        u8 orig_hdr_len = start_addr[0];
        if (uvc->format & UVC_VS_FORMAT_FRAME_BASED) {
            if (start_addr[0] == 0x0c) {
                if ((start_addr[1] & 0x80) == 0x80) {
                    if (start_addr[1] == 0x8f && rx_len <= start_addr[0]) {
                        goto __bulk2_exit;
                    }
                    if ((start_addr[0x0c] == 0x00) &&
                        (start_addr[0x0d] == 0x00) &&
                        (start_addr[0x0e] == 0x00) &&
                        (start_addr[0x0f] == 0x01)) {
                        _header = 1;
                    }
                }
            } else if (start_addr[0] == 0x02) {
                if ((start_addr[1] & 0x80) == 0x80) {
                    if ((start_addr[0x02] == 0x00) &&
                        (start_addr[0x03] == 0x00) &&
                        (start_addr[0x04] == 0x00) &&
                        (start_addr[0x05] == 0x01)) {
                        _header = 1;
                    }
                }
            }
        } else {
            /* 先探测"逐包带头"的多包读回: 命中时把内嵌包头剥掉、整段压紧,
             * 帧标志直接用压缩时取到的 bmHeaderInfo(EOF 取或, FID 取最后
             * 一包), 不再走下面的单包包头识别。 */
            u8 pkts_flag = 0;
            u8 pkts_eof = 0;
            int compact_len = bulk2_compact_hdr_pkts(start_addr, rx_len,
                              maxpsize, &pkts_flag, &pkts_eof);
            /* BULK 模式每次读到的数据(chunk)都以 UVC 载荷头开头:
             *  - bHeaderLength=2 时首字节就是 0x02, 不要求 EOH 位 —— 部分
             *    摄像头不置位, 只认 EOH 会把 2 字节包头当数据拷进 JPEG;
             *  - 12 字节头要求 EOH 或 Sony 风格(bmHeaderInfo bit2/bit3);
             *  - 首字节既不是 0x02 也不是 0x0c, 才是同一载荷的后续分段,
             *    必须原样拷贝。 */
            g_b2_stat.cnt.reads++;
            if (rx_len > (int)maxpsize) {
                g_b2_stat.cnt.multi++;
            } else {
                g_b2_stat.cnt.single++;
                if (rx_len < (int)maxpsize) {
                    g_b2_stat.cnt.short_reads++;
                }
            }
            /* 调试: 每会话(开机后)前 8 次读包打印原始首字节, 确认包头形态。 */
            if (g_b2_stat.rx_sample < 8) {
                printf("[B2RX] #%u len=%d maxp=%u b=%02x%02x%02x%02x%02x%02x%02x%02x\n",
                       (unsigned)g_b2_stat.rx_sample, rx_len, (unsigned)maxpsize,
                       start_addr[0], start_addr[1], start_addr[2], start_addr[3],
                       start_addr[4], start_addr[5], start_addr[6], start_addr[7]);
                g_b2_stat.rx_sample++;
            }
            if (compact_len != rx_len) {
                g_b2_stat.cnt.compact++;
                rx_len = compact_len;
                flag_override = pkts_flag | (pkts_eof ? BIT(1) : 0);
                flag_override_en = 1;
                start_addr[0] = 0;      /* 包头已在压缩时剥掉 */
                _header = 1;
            } else if (mjpeg_active2[usb_id] && !prev_was_short[usb_id] &&
                       rx_len == maxpsize) {
                /* 上一包是满长包 ⇒ 本包是同一载荷的后续分段。不能再看首字节
                 * 是不是 0x02/0x0c: 部分摄像头第 2 包固定以 JPEG 量化表数值
                 * 0x02 开头, 按包头处理会被剥掉 2 字节并误读出 EOF 位,
                 * 每帧只拼 1KB 左右就提前收尾。 */
                _header = 0;
            } else if (mjpeg_active2[usb_id] && !prev_was_short[usb_id] &&
                       !frame_done2[usb_id] && rx_len < maxpsize && rx_len >= 2 &&
                       start_addr[rx_len - 2] == 0xff && start_addr[rx_len - 1] == 0xd9) {
                /* 帧尾短包(以 EOI 结尾)一定是载荷。哪怕首字节恰好是 0x0c/0x02,
                 * 也不能当包头解析: 剥掉 2/12 字节后帧尾残缺, 存下的 JPEG
                 * 底部会出现花屏/彩色条纹。 */
                _header = 0;
            } else if (start_addr[0] == 0x0c) {
                if ((start_addr[1] & 0x8c) == 0x8c || (start_addr[1] & 0x8c) == 0x80) {
                    if (start_addr[1] == 0x8f && rx_len <= 0x0c) {
                        goto __bulk2_exit;
                    }
                    _header = 1;
                } else if (((start_addr[1] & 0x0c) == 0x0c) || ((start_addr[1] & 0x0c) == 0x08)) {
                    u8 was_mjpeg_active = mjpeg_active2[usb_id];
                    if (!mjpeg_active2[usb_id] && !frame_done2[usb_id]) {
                        mjpeg_active2[usb_id] = 1;
                    }
                    if (rx_len == 0x0c || (rx_len > 0x0c && start_addr[0x0c] == 0xff && start_addr[0x0d] == 0xd8)) {
                        _header = 1;
                        if (rx_len > 0x0c) {
                            if (was_mjpeg_active) {
                                start_addr[0] += 2;
                            }
                        }
                    } else {
                        _header = 1;
                    }
                } else if (start_addr[1] == 0x02 || start_addr[1] == 0x03) {
                    _header = 1;
                } else {
                    _header = 1;
                }
            } else if (start_addr[0] == 0x02) {
                _header = 1;
            } else {
                if (mjpeg_active2[usb_id]) {
                    _header = 0;
                } else {
                    start_addr[0] = 0x0c;
                    _header = 1;
                }
            }
        }
        if (_header) {
            if (rx_len >= start_addr[0]) {
                rx_len -= start_addr[0];
            }
            uvc_list->addr = start_addr + start_addr[0];
            uvc_list->length = rx_len;
            error_flag = start_addr[1];
            if (flag_override_en) {
                /* 逐包带头压缩后的段: 包头已剥掉, 用压缩时汇总的
                 * bmHeaderInfo(EOF 或、FID 取最后一包)代替首字节。 */
                error_flag = flag_override;
            }

            if (uvc->format & UVC_VS_FORMAT_FRAME_BASED) {
                /* ---- H264: FID-based frame boundary ---- */
                if ((error_flag & BIT(6)) && (uvc->error_frame == 0)) {
                    uvc->error_frame = 1;
                    frame_len[usb_id] = 0;
                    if (uvc->stream_out) {
                        uvc->stream_out(uvc->priv, -1, NULL, STREAM_ERR);
                    }
                    g_bulk_stream_errs++;
                }
                if (uvc->bfh != (error_flag & BIT(0))) {
                    uvc->bfh = error_flag & BIT(0);
                    if (!uvc->error_frame) {
                        if (uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 0, uvc_list, STREAM_EOF);
                            hdl->frame_cnt++;
                        }
                    }
                    uvc->error_frame = 0;
                    if (uvc_list->length) {
                        if (uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                        }
                        bulk_rx_bytes2[usb_id] += rx_len;
                        frame_len[usb_id] = rx_len;
                    }
                } else {
                    if (!uvc->error_frame && uvc_list->length && uvc->stream_out) {
                        uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                    }
                    bulk_rx_bytes2[usb_id] += rx_len;
                    frame_len[usb_id] += rx_len;
                }
                last_len[usb_id] = rx_len;
                memcpy(last_buf, start_addr + start_addr[0], rx_len);
            } else {
                /* ---- MJPEG: SOI/EOI-based frame boundary ---- */
                /* FID(载荷头 bit0) 每帧翻转一次: 与本帧上一包不同, 说明这是
                 * 新帧的第一个载荷。若上一帧因丢包/摄像头未置 EOF 位而没有
                 * 收到 EOI(EOI 不在某个 512 包末尾时就会漏判), 这里用帧号
                 * 翻转强制收尾。否则多帧会不断累积进 persist 缓冲, 拍到的
                 * "一帧"其实是好几帧拼起来, 解码自然花屏/尺寸异常。
                 * 收尾用 cnt=0 只发 EOF, 本包数据留给下面新帧的逻辑。 */
                u8 fid = error_flag & BIT(0);
                /* 本段带 EOF(bit1)时, 帧尾(EOI)一定在本段数据里, 交给下面的
                 * EOI 逻辑收尾(帧尾字节和 EOI 都会留在缓冲里, 裁剪能得到
                 * 完整帧); 此时若再用 FID 强行收尾, 这段帧尾数据会被丢掉。 */
                if (mjpeg_active2[usb_id] && !(error_flag & BIT(1)) &&
                    fid != uvc->bfh) {
                    g_b2_stat.cnt.eof_fid++;
                    if (uvc->stream_out) {
                        uvc->stream_out(uvc->priv, 0, uvc_list, STREAM_EOF);
                        hdl->frame_cnt++;
                    }
                    mjpeg_active2[usb_id] = 0;
                    frame_done2[usb_id] = 1;
                    uvc->error_frame = 0;
                    frame_pkt_cnt[usb_id] = 0;
                    frame_len[usb_id] = 0;
                }
                uvc->bfh = fid;
                {
                    u8 *payload = (u8 *)uvc_list->addr;
                    u8 has_soi = (rx_len >= 2 && payload[0] == 0xff && payload[1] == 0xd8);
                    u32 soi_pos = 0;
                    if (!has_soi && frame_done2[usb_id] && rx_len >= 2) {
                        for (int _k = 0; _k < rx_len - 1; _k++) {
                            if (payload[_k] == 0xff && payload[_k + 1] == 0xd8) {
                                has_soi = 1;
                                soi_pos = _k;
                                break;
                            }
                        }
                    }
                    u8 has_eoi = 0;
                    if (mjpeg_active2[usb_id] && (error_flag & BIT(1))) {
                        has_eoi = 1;
                        g_b2_stat.cnt.eof_bit++;
                    }
                    if (rx_len >= 2 && !has_eoi) {
                        if (payload[rx_len - 2] == 0xff && payload[rx_len - 1] == 0xd9) {
                            has_eoi = 1;
                            g_b2_stat.cnt.eof_eoi++;
                        }
                    }
                    if (!has_eoi && prev_ff2[usb_id] && rx_len >= 1 && payload[0] == 0xd9) {
                        has_eoi = 1;
                        g_b2_stat.cnt.eof_eoi++;
                    }
                    prev_ff2[usb_id] = (rx_len >= 1 && payload[rx_len - 1] == 0xff) ? 1 : 0;
                    prev_was_short[usb_id] = (rx_len < (maxpsize - start_addr[0])) ? 1 : 0;

                    if (has_eoi && mjpeg_active2[usb_id] && !uvc->error_frame) {
                        if (uvc_list->length && uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                        }
                        frame_pkt_cnt[usb_id]++;
                        if (g_b2_stat.eof_sample < 6) {
                            printf("[B2EOF] hdr path eoi, hlen=%d pkt=%d flen=%u ef=%02x so=%d\n",
                                   start_addr[0], rx_len, (unsigned)frame_len[usb_id],
                                   error_flag, uvc->stream_out ? 1 : 0);
                            g_b2_stat.eof_sample++;
                        }
                        if (uvc->stream_out) {
                            g_b2_stat.cnt.emit_eof++;
                            uvc->stream_out(uvc->priv, 0, uvc_list, STREAM_EOF);
                            hdl->frame_cnt++;
                        }
                        mjpeg_active2[usb_id] = 0;
                        frame_done2[usb_id] = 1;
                        uvc->error_frame = 0;
                        bulk_rx_bytes2[usb_id] += rx_len;
                        frame_pkt_cnt[usb_id] = 0;
                        frame_len[usb_id] = 0;
                    } else if (frame_done2[usb_id] && has_soi) {
                        u32 adj_len = rx_len - soi_pos;
                        uvc_list->addr = payload + soi_pos;
                        uvc_list->length = adj_len;
                        if (!uvc->error_frame && adj_len > 0 && uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                            frame_pkt_cnt[usb_id]++;
                        }
                        mjpeg_active2[usb_id] = 1;
                        frame_done2[usb_id] = 0;
                        uvc->error_frame = 0;
                        bulk_rx_bytes2[usb_id] += adj_len;
                        frame_len[usb_id] = adj_len;
                    } else if (!mjpeg_active2[usb_id] && !frame_done2[usb_id] && has_soi) {
                        if (!uvc->error_frame && uvc_list->length && uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                            frame_pkt_cnt[usb_id]++;
                        }
                        mjpeg_active2[usb_id] = 1;
                        frame_done2[usb_id] = 0;
                        uvc->error_frame = 0;
                        bulk_rx_bytes2[usb_id] += rx_len;
                        frame_len[usb_id] = rx_len;
                    } else if (mjpeg_active2[usb_id]) {
                        if (!uvc->error_frame && uvc_list->length && uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                            frame_pkt_cnt[usb_id]++;
                        }
                        bulk_rx_bytes2[usb_id] += rx_len;
                        frame_len[usb_id] += rx_len;
                    } else if (frame_done2[usb_id]) {
                        /* Between frames: discard data until next SOI */
                    } else {
                        if (uvc_list->length && uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                            frame_pkt_cnt[usb_id]++;
                        }
                        mjpeg_active2[usb_id] = 1;
                        frame_done2[usb_id] = 0;
                        uvc->error_frame = 0;
                        bulk_rx_bytes2[usb_id] += rx_len;
                        frame_len[usb_id] = rx_len;
                    }
                }
                last_len[usb_id] = rx_len;
                memcpy(last_buf, start_addr + start_addr[0], rx_len);
            }
        } else {
            uvc_list->addr = start_addr;
            uvc_list->length = rx_len;

            if (uvc->format & UVC_VS_FORMAT_FRAME_BASED) {
                /* ---- H264: non-header payload ---- */
                if (!uvc->error_frame) {
                    if (uvc->stream_out) {
                        uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                    }
                    bulk_rx_bytes2[usb_id] += rx_len;
                    frame_len[usb_id] += rx_len;
                } else {
                    g_error_frame_pay_drops++;
                }
                last_len[usb_id] = rx_len;
                memcpy(last_buf, start_addr, rx_len);
            } else {
                /* ---- MJPEG: non-header SOI/EOI ---- */
                {
                    u8 *payload = start_addr;
                    u8 has_soi = (rx_len >= 2 && payload[0] == 0xff && payload[1] == 0xd8);
                    u32 soi_pos = 0;
                    if (!has_soi && frame_done2[usb_id] && rx_len >= 2) {
                        for (int _k = 0; _k < rx_len - 1; _k++) {
                            if (payload[_k] == 0xff && payload[_k + 1] == 0xd8) {
                                has_soi = 1;
                                soi_pos = _k;
                                break;
                            }
                        }
                    }
                    u8 has_eoi = 0;
                    if (rx_len >= 2 && !has_eoi) {
                        if (payload[rx_len - 2] == 0xff && payload[rx_len - 1] == 0xd9) {
                            has_eoi = 1;
                        }
                    }
                    if (!has_eoi && prev_ff2[usb_id] && rx_len >= 1 && payload[0] == 0xd9) {
                        has_eoi = 1;
                    }
                    prev_ff2[usb_id] = (rx_len >= 1 && payload[rx_len - 1] == 0xff) ? 1 : 0;
                    prev_was_short[usb_id] = (rx_len < maxpsize) ? 1 : 0;

                    if (has_eoi && mjpeg_active2[usb_id] && !uvc->error_frame) {
                        if (uvc_list->length && uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                        }
                        frame_pkt_cnt[usb_id]++;
                        if (g_b2_stat.eof_sample < 6) {
                            printf("[B2EOF] raw path eoi, pkt=%d flen=%u so=%d\n",
                                   rx_len, (unsigned)frame_len[usb_id],
                                   uvc->stream_out ? 1 : 0);
                            g_b2_stat.eof_sample++;
                        }
                        if (uvc->stream_out) {
                            g_b2_stat.cnt.emit_eof++;
                            uvc->stream_out(uvc->priv, 0, uvc_list, STREAM_EOF);
                            hdl->frame_cnt++;
                        }
                        mjpeg_active2[usb_id] = 0;
                        frame_done2[usb_id] = 1;
                        uvc->error_frame = 0;
                        bulk_rx_bytes2[usb_id] += rx_len;
                        frame_pkt_cnt[usb_id] = 0;
                        frame_len[usb_id] = 0;
                    } else if (frame_done2[usb_id] && has_soi) {
                        u32 adj_len = rx_len - soi_pos;
                        uvc_list->addr = payload + soi_pos;
                        uvc_list->length = adj_len;
                        if (!uvc->error_frame && adj_len > 0 && uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                            frame_pkt_cnt[usb_id]++;
                        }
                        mjpeg_active2[usb_id] = 1;
                        frame_done2[usb_id] = 0;
                        uvc->error_frame = 0;
                        bulk_rx_bytes2[usb_id] += adj_len;
                        frame_len[usb_id] = adj_len;
                    } else if (!mjpeg_active2[usb_id] && !frame_done2[usb_id] && has_soi) {
                        if (!uvc->error_frame && uvc_list->length && uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_SOF);
                            frame_pkt_cnt[usb_id]++;
                        }
                        mjpeg_active2[usb_id] = 1;
                        frame_done2[usb_id] = 0;
                        uvc->error_frame = 0;
                        bulk_rx_bytes2[usb_id] += rx_len;
                        frame_len[usb_id] = rx_len;
                    } else if (mjpeg_active2[usb_id] && !uvc->error_frame) {
                        if (uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                            frame_pkt_cnt[usb_id]++;
                        }
                        bulk_rx_bytes2[usb_id] += rx_len;
                        frame_len[usb_id] += rx_len;
                    } else if (frame_done2[usb_id]) {
                        /* Between frames: discard data until next SOI */
                    } else if (!uvc->error_frame) {
                        if (uvc->stream_out) {
                            uvc->stream_out(uvc->priv, 1, uvc_list, STREAM_NO_ERR);
                            frame_pkt_cnt[usb_id]++;
                        }
                        bulk_rx_bytes2[usb_id] += rx_len;
                        frame_len[usb_id] += rx_len;
                    }
                }
                last_len[usb_id] = rx_len;
                memcpy(last_buf, start_addr, rx_len);
            }
        }
    }
__bulk2_exit:
    hdl->in_irq = 0;
}


static void usb_intr_config(struct device *device, u8 ep, u8 enable)
{
    u8 id = usbpriv_to_usbid(usbdev_to_usbpriv(device_to_usbdev(device)));
    struct usb_host_device *host_dev = device_to_usbdev(device);
    if (enable) {
        usb_set_intr_rxe(id, ep);
    } else {
        usb_h_set_ep_isr(host_dev, ep, NULL, NULL);
        usb_clr_intr_rxe(id, ep);
        usb_write_rxcsr(id, ep, RXCSRH_ClrDataTog | RXCSRH_FlushFIFO);
        usb_write_rxinterval(id, ep, 0);
        /* usb_write_fifosize(id, ep, 0); */  //默认都没开
    }
}
static void iso_ep_rx_init(struct device *device)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev));
    struct usb_uvc *uvc = device_to_uvc(device);
    u8 devnum = host_dev->private_data.devnum;

    usb_write_rxfuncaddr(usb_id, uvc->host_ep, devnum);
    if (usb_id == 0) {
        usb_h_set_ep_isr(host_dev, uvc->host_ep | USB_DIR_IN, vs_iso_handler, host_dev);
        usb_h_ep_config(usb_id, uvc->host_ep | USB_DIR_IN, USB_ENDPOINT_XFER_ISOC, 1, uvc->interval, uvc->ep_buffer, uvc->wMaxPacketSize);
        usb_h_ep_read_async(usb_id, uvc->host_ep, uvc->ep, NULL, 0, USB_ENDPOINT_XFER_ISOC, 1);
    } else if (usb_id == 1) {
#if ISO_INTR_MODE == 2
        usb_h_set_ep_isr(host_dev, uvc->host_ep | USB_DIR_IN, vs_iso_burst_handler, host_dev);
        usb_write_fifosize(usb_id, uvc->host_ep, BIT(5) | BIT(4) | BIT(3) | (ISO_INTR_CNT - 1));
        usb_h_ep_config(usb_id, uvc->host_ep | USB_DIR_IN, USB_ENDPOINT_XFER_ISOC, 1, uvc->interval, uvc->ep_buffer, uvc->wMaxPacketSize);
        usb_h_ep_burst_read_async(usb_id, uvc->host_ep, uvc->ep, 0, NULL, NULL, 0, USB_ENDPOINT_XFER_ISOC, 1);
#else
        usb_h_set_ep_isr(host_dev, uvc->host_ep | USB_DIR_IN, vs_iso_handler, host_dev);
        usb_h_ep_config(usb_id, uvc->host_ep | USB_DIR_IN, USB_ENDPOINT_XFER_ISOC, 1, uvc->interval, uvc->ep_buffer, uvc->wMaxPacketSize);
        usb_h_ep_read_async(usb_id, uvc->host_ep, uvc->ep, NULL, 0, USB_ENDPOINT_XFER_ISOC, 1);

#endif
    }
}
static void bulk_ep_rx_init(struct device *device)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    void *bulk_rx_handler = NULL;
    usb_dev usb_id = usbdev_to_usbid(device);
    if (usb_id == 1) {
        bulk_rx_handler = vs_bulk_handler;
    } else {
        bulk_rx_handler = vs_bulk_handler2;
    }
    struct usb_uvc *uvc = device_to_uvc(device);

    u8 devnum = host_dev->private_data.devnum;
    usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev));

    struct usb_video_manager *hdl = &uvc_manager[usb_id];

    usb_write_rxfuncaddr(usb_id, uvc->host_ep, devnum);

    usb_h_set_ep_isr(host_dev, uvc->host_ep | USB_DIR_IN, bulk_rx_handler, host_dev);
    usb_h_ep_config(usb_id, uvc->host_ep | USB_DIR_IN, USB_ENDPOINT_XFER_BULK, 1, uvc->interval, uvc->ep_buffer, uvc->wMaxPacketSize);

    usb_h_ep_read_async(usb_id, uvc->host_ep, uvc->ep, NULL, 0, USB_ENDPOINT_XFER_BULK, 1);
}

static int uvc_host_close_camera_inner(void *fd)
{
    int ret;
    struct device *device;
    struct usb_uvc *uvc;
    struct usb_host_device *host_dev;
    u8 status;
    u32 timeout;
    device = (struct device *)fd;
    if (!device) {
        return DEV_ERR_NONE;
    }
    host_dev = device_to_usbdev(device);
    if (!host_dev) {
        return DEV_ERR_NONE;
    }
    /* usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev)); */
    usb_dev usb_id = usbdev_to_usbid(device);
    uvc = device_to_uvc(device);
    if (!uvc) {
        return DEV_ERR_NONE;
    }
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    if (!hdl->online || !host_dev_status(host_dev)) {
        return DEV_ERR_NONE;
    }
    status = host_dev_status(host_dev);
    time_get(timeout, 1000);

    if (uvc->xfer_type == USB_ENDPOINT_XFER_ISOC) {
#if (STOP_TRANSFER == 0)
#if CAMERA_CLOSE_BY_IRQ
        while (hdl->in_irq) {
            if (time_out(jiffies, timeout)) {
                log_error("wait uvc exiting isr timeout");
                break;
            }
        }
        usb_intr_config(device, uvc->host_ep, 0);
#endif
        if (uvc->camera_open) {
#if !CAMERA_CLOSE_BY_IRQ
            uvc->stream_out = uvc_dummy_stream_out;
#endif
            return DEV_ERR_NONE;
        }
        if (status) {
            ret = usb_control_msg(host_dev, USB_REQ_SET_INTERFACE, 0x01, 0, uvc->vs_itf_num, NULL, 0);
            log_debug("USB_REQ_SET_INTERFACE %d to %d", 0x01, 0);
        }

#else  /*STOP_TRANSFER*/
        if (uvc->camera_open) {
#if !CAMERA_CLOSE_BY_IRQ
            uvc->stream_out = uvc_dummy_stream_out;
#endif
#if CAMERA_CLOSE_BY_IRQ
            while (hdl->in_irq) {
                if (time_out(jiffies, timeout)) {
                    log_error("wait uvc exiting isr timeout");
                    break;
                }
            }
            usb_intr_config(device, uvc->host_ep, 0);
#endif
            if (status) {
                usb_control_msg(host_dev, USB_REQ_SET_INTERFACE, 0x01, 0, uvc->vs_itf_num, NULL, 0);
                log_debug("USB_REQ_SET_INTERFACE %d to %d", 0x01, 0);
            }
            uvc->camera_open = 0;

        }
#endif

    } else if (uvc->xfer_type == USB_ENDPOINT_XFER_BULK) {
#if !CAMERA_CLOSE_BY_IRQ
        uvc->stream_out = uvc_dummy_stream_out;
#endif
        while (hdl->in_irq) {
            if (time_out(jiffies, timeout)) {
                log_error("wait uvc exiting isr timeout");
                break;
            }
        }
        usb_intr_config(device, uvc->host_ep, 0);
        uvc->camera_open = 0;
        if (status) {
            if (uvc->format & UVC_VS_FORMAT_FRAME_BASED && uvc->h264_ep) {
                uvc->ep = uvc->h264_ep;
                uvc->vs_itf_num = uvc->h264_vs_itf_num;
            } else if (uvc->format & UVC_VS_FORMAT_MJPEG && uvc->mjpeg_ep) {
                uvc->ep = uvc->mjpeg_ep;
                uvc->vs_itf_num = uvc->mjpeg_vs_itf_num;
            }
            ret = usb_control_msg(host_dev, USB_REQ_SET_INTERFACE, 0x01, 0, uvc->vs_itf_num, NULL, 0);
            log_debug("USB_REQ_SET_INTERFACE %d to 0 (close)", uvc->vs_itf_num);
            //clear endpoint feature, halt endpoint
            (void)ret;
            ret = usb_control_msg(host_dev, USB_REQ_CLEAR_FEATURE, 0x02, 0, uvc->ep | USB_DIR_IN, NULL, 0);
            log_debug("USB_REQ_CLEAR_FEATURE");
            check_ret(ret);

            Video_Probe_Commit_Control[0]  = 0;
            Video_Probe_Commit_Control[1]  = 0;
            u8 close_fmt_idx = (uvc->format & UVC_VS_FORMAT_FRAME_BASED) ? uvc->h264_format_index : uvc->mjpeg_format_index;
            Video_Probe_Commit_Control[2]  = close_fmt_idx;
            Video_Probe_Commit_Control[3]  = uvc->cur_frame;
            log_debug("%s:fmt_idx:%x cur_frame:%x\n", __func__, close_fmt_idx, uvc->cur_frame);
            ret = usb_control_msg(host_dev, UVC_SET_CUR, USB_SET_REQ, 0x0100, uvc->vs_itf_num, Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));
            check_ret(ret);
            log_debug("Video Probe Control SET_CUR");
            UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));

            ret = usb_control_msg(host_dev, UVC_GET_CUR, USB_GET_REQ, 0x0100, uvc->vs_itf_num, Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));
            check_ret(ret);
            log_debug("Video Probe Control GET_CUR");
            UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));

            ret = usb_control_msg(host_dev, UVC_SET_CUR, USB_SET_REQ, 0x0100, uvc->vs_itf_num, Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));
            check_ret(ret);
            log_debug("Video Probe Control SET_CUR");
            UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));

            ret = usb_control_msg(host_dev, UVC_GET_CUR, USB_GET_REQ, 0x0100, uvc->vs_itf_num, Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));
            check_ret(ret);
            log_debug("Video Probe Control GET_CUR");
            UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));

            u8 tmp_buf[10];
            ret = usb_control_msg(host_dev, UVC_GET_DEF, USB_GET_REQ, 0x1400, (0x01 << 8) | hdl->itf_base, tmp_buf, 0x0a);
            check_ret(ret);
            log_debug("CameraTerminal GET_DEF");
            UVC_HEXDUMP(tmp_buf, ret);

            memset(tmp_buf, 0, sizeof(tmp_buf));
            ret = usb_control_msg(host_dev, UVC_SET_CUR, USB_SET_REQ, 0x1400, (0x01 << 8) | hdl->itf_base, tmp_buf, 0x0a);
            check_ret(ret);
            log_debug("CameraTerminal SET_CUR");
            UVC_HEXDUMP(tmp_buf, ret);
        }
    }
    return DEV_ERR_NONE;
}

int uvc_host_close_camera(void *fd)
{
    int ret;

    os_mutex_pend(&uvc_hw_mutex, 0);
    ret = uvc_host_close_camera_inner(fd);
    os_mutex_post(&uvc_hw_mutex);

    return ret;
}

static int usb_uvc_info(struct device *device);

static int uvc_host_open_camera_inner(void *fd)
{
    u32 ret;
    struct device *device;
    struct usb_uvc *uvc;
    struct usb_host_device *host_dev;
    device = (struct device *)fd;
    if (!device) {
        return -DEV_ERR_OFFLINE;
    }
    /*ret = uvc_host_close_camera(device);*/
    host_dev = device_to_usbdev(device);
    if (!host_dev) {
        return -DEV_ERR_OFFLINE;
    }
    /* usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev)); */
    usb_dev usb_id = usbdev_to_usbid(device);
    uvc = device_to_uvc(device);
    if (!uvc) {
        return -DEV_ERR_OFFLINE;
    }
    struct usb_video_manager *hdl = &uvc_manager[usb_id];
    if (!hdl->online || !host_dev_status(host_dev)) {
        return -DEV_ERR_OFFLINE;
    }

    uvc->bfh = 0;
    uvc->error_frame = 0;

    if (uvc->xfer_type == USB_ENDPOINT_XFER_ISOC) {
        log_debug("USB_ENDPOINT_XFER_ISOC\n");
#if (STOP_TRANSFER == 0)
        if (uvc->camera_open) {
#if !CAMERA_CLOSE_BY_IRQ
            uvc->stream_out = uvc->bak_stream_out;
#endif
            log_debug("warning: UVC ALREADY OPEN\n\n\n");
            return 0;
        }
        u8 bulk_alt = (uvc->format & UVC_VS_FORMAT_FRAME_BASED) ? uvc->h264_if_alt_num : uvc->mjpeg_if_alt_num;
        if (bulk_alt != 0) {
            ret = usb_control_msg(host_dev, USB_REQ_SET_INTERFACE, 0x01, bulk_alt, uvc->vs_itf_num, NULL, 0);
            log_debug("USB_REQ_SET_INTERFACE %d to %d", uvc->vs_itf_num, uvc->if_alt_num);
            check_ret(ret);
        }
        usb_uvc_info(device);
        if (!hdl->online || !host_dev_status(host_dev)) {
            return -DEV_ERR_OFFLINE;
        }
        iso_ep_rx_init(device);
        uvc->camera_open = 1;
#else  /*STOP_TRANSFER*/
        if (!uvc->camera_open) {
#if !CAMERA_CLOSE_BY_IRQ
            uvc->stream_out = uvc->bak_stream_out;
#endif
            u8 bulk_alt = (uvc->format & UVC_VS_FORMAT_FRAME_BASED) ? uvc->h264_if_alt_num : uvc->mjpeg_if_alt_num;
            if (bulk_alt != 0) {
                ret = usb_control_msg(host_dev, USB_REQ_SET_INTERFACE, 0x01, bulk_alt, uvc->vs_itf_num, NULL, 0);
                log_debug("USB_REQ_SET_INTERFACE %d to %d", uvc->vs_itf_num, uvc->if_alt_num);
                check_ret(ret);
            }
            usb_uvc_info(device);
            if (!hdl->online || !host_dev_status(host_dev)) {
                return -DEV_ERR_OFFLINE;
            }
            iso_ep_rx_init(device);
            uvc->camera_open = 1;
        }
#endif

    } else if (uvc->xfer_type == USB_ENDPOINT_XFER_BULK) {
        log_debug("USB_ENDPOINT_XFER_BULK\n");
        if (uvc->format & UVC_VS_FORMAT_FRAME_BASED && uvc->h264_ep) {
            uvc->ep = uvc->h264_ep;
            uvc->vs_itf_num = uvc->h264_vs_itf_num;
        } else if (uvc->format & UVC_VS_FORMAT_MJPEG && uvc->mjpeg_ep) {
            uvc->ep = uvc->mjpeg_ep;
            uvc->vs_itf_num = uvc->mjpeg_vs_itf_num;
        }
        u8 bulk_alt = (uvc->format & UVC_VS_FORMAT_FRAME_BASED) ? uvc->h264_if_alt_num : uvc->mjpeg_if_alt_num;
        if (bulk_alt != 0) {
            ret = usb_control_msg(host_dev, USB_REQ_SET_INTERFACE, 0x01, bulk_alt, uvc->vs_itf_num, NULL, 0);
            log_debug("USB_REQ_SET_INTERFACE %d to %d (BULK open)", uvc->vs_itf_num, bulk_alt);
            check_ret(ret);
        }
        usb_uvc_info(device);
        if (!hdl->online || !host_dev_status(host_dev)) {
            return -DEV_ERR_OFFLINE;
        }
        bulk_ep_rx_init(device);
#if !CAMERA_CLOSE_BY_IRQ
        uvc->stream_out = uvc->bak_stream_out;
#endif
        uvc->camera_open = 1;
    }
    log_info("uvc usb open ok");
    return DEV_ERR_NONE;
}

int uvc_host_open_camera(void *fd)
{
    int ret;

    os_mutex_pend(&uvc_hw_mutex, 0);
    ret = uvc_host_open_camera_inner(fd);
    os_mutex_post(&uvc_hw_mutex);

    return ret;
}

#define USE_HUSB    0

#define UVC_CTRL_RETRY  2

/*
 * 部分 bulk UVC 摄像头在码流空闲一段时间后会持续 NAK 控制端点,
 * 表现为控制传输超时。这里额外重试 UVC_CTRL_RETRY 次, 并在最终失败时
 * 打印具体是哪一步(probe/commit): 通用传输层只会报 "offline", 看不出失败点。
 */
static int uvc_ctrl_transfer(struct usb_host_device *host_dev, u8 request,
                             u8 request_type, u16 value, u16 index,
                             void *data, u16 size, const char *step)
{
    int ret = 0;
    int i;

    for (i = 0; i <= UVC_CTRL_RETRY; i++) {
        ret = usb_control_msg(host_dev, request, request_type, value, index,
                              data, size);
        if (ret >= 0) {
            break;
        }
    }
    if (ret < 0) {
        log_error("uvc ctrl %s failed, ret=%d", step, ret);
    }

    return ret;
}

static int usb_uvc_info(struct device *device)
{
#if USE_HUSB
    u8 tmp_Video_Probe_Commit_Control[26] = {
        0x00, 0x00,
        0x02,//1 yuv 2 mjpg
        0x01,//6 1280*720 5 640*360 1 640*480
        0x15, 0x16, 0x05, 0x00,
        0x00, 0x00,
        0x00, 0x00,
        0x00, 0x00,
        0x00, 0x00,
        0x20, 0x00,
        0x00, 0x60, 0x09, 0x00,
        0x00, 0x0c, 0x00, 0x00
    };
    StreamInterfaceNum_get_cur(device, 1);
    memcpy(Video_Probe_Commit_Control, tmp_Video_Probe_Commit_Control, 26);
    StreamInterfaceNum_set_cur(device, 1);

    StreamInterfaceNum_get_cur(device, 1);
    UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));

    memcpy(Video_Probe_Commit_Control, tmp_Video_Probe_Commit_Control, 26);
    StreamInterfaceNum_set_cur(device, 1);
    memcpy(Video_Probe_Commit_Control, tmp_Video_Probe_Commit_Control, 26);
    StreamInterfaceNum_set_cur(device, 2);

    //StreamInterfaceNum_get_cur(device,1);
    UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));
#else
    int ret = 0;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    if (!host_dev) {
        return -1;
    }
    /* usb_dev usb_id = host_device2id(host_dev); */
    usb_dev usb_id = usbdev_to_usbid(device);
    struct usb_uvc *uvc = device_to_uvc(device);
    struct usb_video_manager *hdl = &uvc_manager[usb_id];

    u8 vs_itf = uvc->vs_itf_num;
    u8 fmt_idx = (uvc->format & UVC_VS_FORMAT_FRAME_BASED) ? uvc->h264_format_index : uvc->mjpeg_format_index;
    ret = uvc_ctrl_transfer(host_dev, UVC_GET_CUR, USB_GET_REQ, 0x0100, vs_itf,
                            Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control),
                            "probe GET_CUR");

    log_debug("Video Probe Control GET_CUR");
    UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));

    u32 max_payload = (uvc->wMaxPacketSize & 0x7ff) * (((uvc->wMaxPacketSize >> 11) & 0x3) + 1);
    Video_Probe_Commit_Control[22] = LOBYTE(max_payload);
    Video_Probe_Commit_Control[23] = HIBYTE(max_payload);
    Video_Probe_Commit_Control[24] = 0;
    Video_Probe_Commit_Control[25] = 0;

    ret = uvc_ctrl_transfer(host_dev, UVC_SET_CUR, USB_SET_REQ, 0x0100, vs_itf,
                            Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control),
                            "probe SET_CUR");
    log_debug("Video Probe Control SET_CUR");
    UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));

    ret = uvc_ctrl_transfer(host_dev, UVC_GET_MIN, USB_GET_REQ, 0x0100, vs_itf,
                            Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control),
                            "probe GET_MIN");
    log_debug("Video Probe Control GET_MIN");
    UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));

    ret = uvc_ctrl_transfer(host_dev, UVC_GET_MAX, USB_GET_REQ, 0x0100, vs_itf,
                            Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control),
                            "probe GET_MAX");
    log_debug("Video Probe Control GET_MAX");
    UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));

    ret = uvc_ctrl_transfer(host_dev, UVC_GET_CUR, USB_GET_REQ, 0x0100, vs_itf,
                            Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control),
                            "probe GET_CUR #2");
    log_debug("Video Probe Control GET_CUR");
    UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));

    {
        u32 default_interval = Video_Probe_Commit_Control[4] | (Video_Probe_Commit_Control[5] << 8) |
                               (Video_Probe_Commit_Control[6] << 16) | (Video_Probe_Commit_Control[7] << 24);

        Video_Probe_Commit_Control[2] = fmt_idx;
        Video_Probe_Commit_Control[3] = uvc->cur_frame;
        if (g_target_fps) {
            /* dwFrameInterval 的单位是 100ns */
            u32 interval = 10000000UL / g_target_fps;

            Video_Probe_Commit_Control[4] = (u8)(interval & 0xff);
            Video_Probe_Commit_Control[5] = (u8)((interval >> 8) & 0xff);
            Video_Probe_Commit_Control[6] = (u8)((interval >> 16) & 0xff);
            Video_Probe_Commit_Control[7] = (u8)((interval >> 24) & 0xff);
        }
        ret = uvc_ctrl_transfer(host_dev, UVC_SET_CUR, USB_SET_REQ, 0x0200, vs_itf,
                                Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control),
                                "commit SET_CUR");
        log_debug("Video Commit Control SET_CUR");
        UVC_HEXDUMP(Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control));
        if (ret < 0 && g_target_fps) {
            /* 并非所有摄像头都接受任意帧率, 回退到 commit 前读到的帧间隔 */
            Video_Probe_Commit_Control[4] = (u8)(default_interval & 0xff);
            Video_Probe_Commit_Control[5] = (u8)((default_interval >> 8) & 0xff);
            Video_Probe_Commit_Control[6] = (u8)((default_interval >> 16) & 0xff);
            Video_Probe_Commit_Control[7] = (u8)((default_interval >> 24) & 0xff);
            ret = uvc_ctrl_transfer(host_dev, UVC_SET_CUR, USB_SET_REQ, 0x0200, vs_itf,
                                    Video_Probe_Commit_Control, sizeof(Video_Probe_Commit_Control),
                                    "commit SET_CUR retry");
        }
        if (ret >= 0 && g_target_fps) {
            /*
             * 不回读 commit 控制: 部分摄像头在这里对 GET_CUR 返回 STALL 或
             * 超时(每次约 2.5s), 会把码流启动拖慢数秒。实际帧率以码流为准,
             * 直接采用摄像头已接受的请求值。
             */
            uvc->fps = g_target_fps;
        }
    }

#endif
    return DEV_ERR_NONE;
}

static void toogle_port()
{

}

struct status_packet_format {
    u8 bStatusType;//bit0-3 : 0=Reserved, 1=VideoControl interface, 2 = VideoStreaming interface
    u8 bOriginator;//ID of Teriminal, Unit or Interface
};

struct status_vc_packet {
    u8 bEvent;//0x0 : Control Change , 0x1 - 0xFF : Reserved
    u8 bSelector;//Report the Control Selector of th control that issued the interrupt
    u8 bAttribute;//0x0:Control value change, 0x1:Control info change, 0x2:Control failure change, 0x3-0xff : Reserved
    u8 bValue;//0x0:Equivalent to the result of a GET_CUR request, 0x1:GET_INFO request, 0x2:GET_CUR request on VC_REQUEST_ERROR_CODE_CONTROL
};

struct status_vs_packet {
    u8 bEvent;//0x0:Button Press, 0x1-0xff:Stream Error
    u8 bValue;//Button Press--0x0:button released, 0x1:button pressed
};

void *uvc_host_open(void *arg)
{
    struct uvc_host_param *info = (struct uvc_host_param *)arg;
    struct usb_uvc *uvc;
    struct device *device;
    struct usb_host_device *host_dev;
    struct usb_video_manager *hdl;
    usb_dev usb_id = 0;

    device = uvc_host_device_find(info->name);
    if (!device) {
        log_debug("err uvc_host_open device NULL\n");
        return NULL;
    }

    os_mutex_pend(&uvc_hw_mutex, 0);
    host_dev = device_to_usbdev(device);
    if (!host_dev || !host_dev_status(host_dev)) {
        log_error("uvc host open while offline");
        os_mutex_post(&uvc_hw_mutex);
        return NULL;
    }

    if (info->name) {
        usb_id = info->name[3] - '0';
        /* usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev)); */
    }
    hdl = &uvc_manager[usb_id];
    if (!hdl->online) {
        log_error("uvc host open while manager offline");
        os_mutex_post(&uvc_hw_mutex);
        return NULL;
    }
    if (hdl->open) {
        log_error("uvc host reopen !!!");
        os_mutex_post(&uvc_hw_mutex);
        return device;
    }
    atomic_inc(&(device->ref));
    uvc = device_to_uvc(device);
    if (uvc) {
        uvc->priv = info->priv;
#if !CAMERA_CLOSE_BY_IRQ
        if (!uvc->camera_open) {
            uvc->stream_out = info->uvc_stream_out;

        }
        uvc->bak_stream_out = info->uvc_stream_out;
#else
        uvc->stream_out = info->uvc_stream_out;
#endif
        uvc->offline = info->uvc_out;
    }
    hdl->open = 1;
    os_mutex_post(&uvc_hw_mutex);

    return device;
}

int uvc_host_close(void *fd)
{
    struct device *device = (struct device *)fd;
    struct usb_uvc *uvc;
    struct usb_host_device *host_dev;

    if (!device || (device->private_data == NULL)) {
        return DEV_ERR_NONE;
    }

    os_mutex_pend(&uvc_hw_mutex, 0);
    if (atomic_dec_and_test(&device->ref)) {
        struct usb_video_manager *hdl = container_of(device, struct usb_video_manager, dev);
        host_dev = device_to_usbdev(device);
        if (host_dev) {
            usb_dev usb_id = hdl->name[3] - '0';
            log_info("uvc_host_close %s\n", hdl->name);
            /* usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev)); */
            uvc = device_to_uvc(device);
            if (uvc) {
                /* usb_intr_config(device, uvc->host_ep, 0); */
                uvc->stream_out = uvc_dummy_stream_out;
#if !CAMERA_CLOSE_BY_IRQ
                uvc->bak_stream_out = uvc_dummy_stream_out;
#endif
                uvc->priv = NULL;
                uvc->offline = NULL;
            }
            /* struct usb_video_manager *hdl = &uvc_manager[usb_id]; */
            hdl->open = 0;
        }
    }
    os_mutex_post(&uvc_hw_mutex);

    return DEV_ERR_NONE;
}

int uvc_host_get_pix_table(void *fd, struct uvc_frame_info **pix_table)
{
    struct device *device = (struct device *)fd;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    if (!host_dev) {
        return -1;
    }
    /* usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev)); */
    usb_dev usb_id = usbdev_to_usbid(device);
    struct usb_uvc *uvc = device_to_uvc(device);

    if (uvc && uvc->reso_num) {
        *pix_table = uvc->pframe;
        return uvc->reso_num;
    }
    return 0;
}

int uvc_host_get_fps(void *fd)
{
    struct device *device = (struct device *)fd;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    if (!host_dev) {
        return -1;
    }
    /* usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev)); */
    usb_dev usb_id = usbdev_to_usbid(device);
    struct usb_uvc *uvc = device_to_uvc(device);
    if (uvc) {
        return uvc->fps;
    }
    return 25;
}

int uvc_host_set_pix(void *fd, int index)
{
    struct device *device = (struct device *)fd;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    if (!host_dev) {
        return -1;
    }
    /* usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev)); */
    usb_dev usb_id = usbdev_to_usbid(device);
    struct usb_uvc *uvc = device_to_uvc(device);

    if (uvc) {
        // printf("[DBG_SETPIX] SET cur_frame=%d\n", index);
        uvc->cur_frame = index;
    } else {
        // printf("[DBG_SETPIX] uvc=NULL, NOT set!\n");
    }
    return 0;
}

int uvc_force_reset(void *fd)

{
    struct device *device = (struct device *)fd;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    if (!host_dev) {
        return -1;
    }
    usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev));
    uvc_host_close_camera(fd);
    return usb_host_force_reset(usb_id);
}

int uvc2usb_ioctl(void *fd, u32 cmd, void *arg)
{
#if 0
    struct device *device = (struct device *)fd;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    if (!host_dev) {
        return -ENODEV;
    }
    usb_dev usb_id = usbpriv_to_usbid(usbdev_to_usbpriv(host_dev));
    struct usb_uvc *uvc = device_to_uvc(device);

    if (!uvc) {
        return -ENODEV;
    }
    switch (cmd) {
    case UVCIOC_SET_EVENT_LISTENER:
        struct uvc_event_listener *listener = (struct uvc_event_listener *)arg;
        uvc->event_priv = listener->priv;
        uvc->event_handler = listener->handler;
        break;
    default:
        return host_device_ioctl(host_dev, cmd, arg);
    }
#endif
    return 0;
}

u32 uvc_host_get_fmt(void)
{
    int id = uvc_host_online();

    if (id < 0 || id >= USB_MAX_HW_NUM || !uvc_host_inf[id].dev.uvc) {
        return 0;
    }

    return (uvc_host_inf[id].dev.uvc->format == UVC_VS_FORMAT_UNCOMPRESSED) ? 1 : 0;
}

int uvc_host_get_cur_resolution(int *width, int *height)
{
    int id = uvc_host_online();
    if (id < 0) {
        goto fallback;
    }
    struct usb_video_manager *hdl = &uvc_manager[id];
    if (!hdl->online) {
        goto fallback;
    }
    struct usb_uvc *uvc = uvc_host_inf[id].dev.uvc;
    if (!uvc || !uvc->reso_num) {
        goto fallback;
    }
    /* cur_frame is 1-indexed (UVC bFrameIndex), pframe[] is 0-indexed */
    int idx = (int)uvc->cur_frame - 1;
    if (idx < 0 || idx >= uvc->reso_num) {
        idx = 0;
    }
    if (width) {
        *width = uvc->pframe[idx].width;
    }
    if (height) {
        *height = uvc->pframe[idx].height;
    }
    return 0;

fallback:
    if (width) {
        *width = 640;
    }
    if (height) {
        *height = 480;
    }
    return -1;
}

u8 uvc_host_is_h264_format(void)
{
    int id = uvc_host_online();

    if (id < 0) {
        return 0;
    }
    struct usb_uvc *uvc = uvc_host_inf[id].dev.uvc;
    if (uvc && (uvc->format & UVC_VS_FORMAT_FRAME_BASED)) {
        return 1;
    }
    return 0;
}

#define JPEG_HEAD 	0xE0FFD8FF
#define JPEG_HEAD1 	0xC0FFD8FF

static int net_jpeg_pkg_head_check(u32 head)
{
    if (uvc_host_get_fmt()) {
        return true;
    }

    if (head == JPEG_HEAD) {
        return true;
    } else if (head == JPEG_HEAD1) {
        return true;
    }
    return 0;
}

static int jpeg_pkg_head_check(u32 head)
{
    if (uvc_host_get_fmt()) {
        return true;
    }

    if (head == JPEG_HEAD) {
        return true;
    } else if (head == JPEG_HEAD1) {
        return true;
    }
    return 0;
}

int uvc_host_get_reso_count(void)
{
    int id = uvc_host_online();
    if (id < 0) {
        return 0;
    }
    struct usb_video_manager *hdl = &uvc_manager[id];
    if (!hdl->online) {
        return 0;
    }
    struct usb_uvc *uvc = uvc_host_inf[id].dev.uvc;
    if (!uvc || !uvc->reso_num) {
        return 0;
    }
    return uvc->reso_num;
}

int uvc_host_get_reso_by_index(int index, u16 *width, u16 *height)
{
    int id = uvc_host_online();
    if (id < 0 || !width || !height) {
        return -1;
    }
    struct usb_video_manager *hdl = &uvc_manager[id];
    if (!hdl->online) {
        return -1;
    }
    struct usb_uvc *uvc = uvc_host_inf[id].dev.uvc;
    if (!uvc || index >= uvc->reso_num) {
        return -1;
    }
    *width  = uvc->pframe[index].width;
    *height = uvc->pframe[index].height;
    return 0;
}

/*
 * 选择最接近请求尺寸的 MJPEG 帧: 精确匹配优先, 否则取不超过请求的
 * 最大帧, 因此 1280x720 的请求在最大只支持 640x480 的摄像头上仍可用。
 * 该选择通过 uvc->cur_frame 在 uvc_host_start_camera() 的 probe/commit
 * 请求中生效, 所以必须在启动码流之前调用。
 */
int uvc_host_select_frame(u16 width, u16 height)
{
    int id = uvc_host_online();
    struct usb_video_manager *hdl;
    struct usb_uvc *uvc;
    int best = -1;
    int i;

    if (id < 0) {
        return -1;
    }
    hdl = &uvc_manager[id];
    if (!hdl->online) {
        return -1;
    }
    uvc = uvc_host_inf[id].dev.uvc;
    if (uvc == NULL || uvc->reso_num == 0) {
        return -1;
    }

    for (i = 0; i < uvc->reso_num; i++) {
        if (uvc->pframe[i].width == width && uvc->pframe[i].height == height) {
            best = i;
            break;
        }
        if (uvc->pframe[i].width <= width && uvc->pframe[i].height <= height) {
            if (best < 0 ||
                (u32)uvc->pframe[i].width * uvc->pframe[i].height >
                (u32)uvc->pframe[best].width * uvc->pframe[best].height) {
                best = i;
            }
        }
    }
    if (best < 0) {
        /* 没有满足请求的帧: 退回最大的帧 */
        best = 0;
        for (i = 1; i < uvc->reso_num; i++) {
            if ((u32)uvc->pframe[i].width * uvc->pframe[i].height >
                (u32)uvc->pframe[best].width * uvc->pframe[best].height) {
                best = i;
            }
        }
    }

    uvc->cur_frame = best + 1;

    return 0;
}

int uvc_host_get_fps_val(void)
{
    int id = uvc_host_online();
    if (id < 0) {
        return 25;
    }
    struct usb_video_manager *hdl = &uvc_manager[id];
    if (!hdl->online) {
        return 25;
    }
    struct usb_uvc *uvc = uvc_host_inf[id].dev.uvc;
    if (!uvc) {
        return 25;
    }
    return uvc->fps;
}

int uvc_host_get_fmt_type(void)
{
    int id = uvc_host_online();
    if (id < 0) {
        return 0;
    }
    struct usb_video_manager *hdl = &uvc_manager[id];
    if (!hdl->online) {
        return 0;
    }
    struct usb_uvc *uvc = uvc_host_inf[id].dev.uvc;
    if (!uvc) {
        return 0;
    }
    return uvc->format;
}

void uvc_host_start_camera(void)
{
    int id = uvc_host_online();
    if (id < 0) {
        return;
    }
    struct usb_video_manager *hdl = &uvc_manager[id];
    if (!hdl->online) {
        return;
    }
    if (!hdl->open) {
        return;
    }
    uvc_host_open_camera(&hdl->dev);
}

void uvc_host_stop_camera(void)
{
    int id = uvc_host_online();
    if (id < 0) {
        return;
    }
    struct usb_video_manager *hdl = &uvc_manager[id];
    if (!hdl->online || !hdl->open) {
        return;
    }
    uvc_host_close_camera(&hdl->dev);
    /* 停流后打印本段 MJPEG 码流的读包/帧尾统计, 供现场日志确认读回
     * 包形态与帧尾判定路径(H264 流时全为 0)。 */
    uvc_bulk2_dump_stats();
    /* MJPEG 保存路径漏斗统计(uvc_host.c 内实现)。 */
    uvc_host_jpeg_dbg_dump();
}

#endif // USB_HOST_UVC
