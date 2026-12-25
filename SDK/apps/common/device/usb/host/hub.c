#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".usb.data.bss")
#pragma data_seg(".usb.data")
#pragma code_seg(".usb.text")
#pragma const_seg(".usb.text.const")
#pragma str_literal_override(".usb.text.const")
#endif

#include "system/includes.h"
#include "usb/device/usb_stack.h"
#include "usb/usb_task.h"
#include "usb/host/hub.h"
#include "usb/usb.h"
#include "usb_config.h"
#include "device/device.h"
#include "system/event.h"
#include "usb_ctrl_transfer.h"
#include "app_config.h"

#define LOG_TAG_CONST       USB
#define LOG_TAG             "[HUB]"
#define LOG_ERROR_ENABLE
#define LOG_WARN_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_DUMP_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#if TCFG_HUB_HOST_ENABLE

static u32 _get_hub_descriptor(struct usb_host_device *host_dev, u8 *pBuf)
{
    return usb_control_msg(host_dev,
                           USB_REQ_GET_DESCRIPTOR,
                           USB_DIR_IN | USB_RT_HUB,
                           USB_DT_HUB << 8,
                           0,
                           pBuf,
                           sizeof(struct usb_hub_descriptor));
}
static u32 _set_port_featrue(struct usb_host_device *host_dev, u32 port, u32 feature)
{
    return usb_control_msg(host_dev,
                           USB_REQ_SET_FEATURE,
                           USB_RT_PORT,
                           feature,
                           port,
                           NULL,
                           0);
}
static u32 _clear_port_featrue(struct usb_host_device *host_dev, u32 port, u32 feature)
{
    return usb_control_msg(host_dev,
                           USB_REQ_CLEAR_FEATURE,
                           USB_RT_PORT,
                           feature,
                           port,
                           NULL,
                           0);
}
static u32 _get_port_status(struct usb_host_device *host_dev, u32 port, struct usb_port_status *status)
{
    u32 ret = usb_control_msg(host_dev,
                              USB_REQ_GET_STATUS,
                              USB_DIR_IN | USB_RT_PORT,
                              0,
                              port,
                              status,
                              sizeof(struct usb_port_status));
    return ret;
}
static u32 _get_hub_status(struct usb_host_device *host_dev, struct usb_hub_status *status)
{
    u32 ret = usb_control_msg(host_dev,
                              USB_REQ_GET_STATUS,
                              USB_DIR_IN | USB_RT_HUB,
                              0,
                              0,
                              status,
                              sizeof(struct usb_hub_status));
    return ret;
}
static u32 _clear_hub_featrue(struct usb_host_device *host_dev, u32 feature)
{
    return usb_control_msg(host_dev,
                           USB_REQ_CLEAR_FEATURE,
                           USB_RT_HUB,
                           feature,
                           0,
                           NULL,
                           0);
}

/* _usb_host_unmount 会调 interface_ctrl.release:
   归还 hub 状态 EP 配额 + 整体拔出时逐口卸载子设备(静态身份只清指针不 free) */
static int hub_release(struct usb_host_device *host_dev)
{
    const struct usb_interface_info *usb_if = host_dev->interface_info[0];
    struct hub_device_t *hub = usb_if->dev.hub;
    usb_dev usb_id = host_device2id(host_dev);

    if (hub->status_ep) {
        usb_h_set_ep_isr(host_dev, hub->status_ep | USB_DIR_IN, NULL, NULL);
        usb_free_ep_num(usb_id, hub->status_ep | USB_DIR_IN);
        hub->status_ep = 0;
    }
    /* 上限 7 口: child_dev[8] 为 1 基索引(与 hub_isr 单字节位图覆盖端口 1~7 一致) */
    for (u8 port = 1; port < 8; port++) {
        struct usb_host_device *child_dev = hub->child_dev[port];
        if (child_dev == NULL) {
            continue;
        }
        if (child_dev->private_data.status) {
            usb_host_unmount(usb_id, port);   /* 子设备完整卸载: 接口 release/信号量/APP 通知 */
        }
        hub->child_dev[port] = NULL;   /* 静态身份保留, 只归还槽位 */
    }
    return 0;
}

struct hub_device_t hub_device[USB_MAX_HW_NUM][1];
/* 子设备静态身份池: 设备事件/文件系统 close 是异步的, 拔出后立即 free 会让
   挂着的 close 回调解引用已释放内存(use-after-free) —— 身份常驻, 槽位轮转 */
static struct usb_host_device hub_children[USB_MAX_HW_NUM][8];
static const struct interface_ctrl hub_ctrl = {
    .interface_class = USB_CLASS_HUB,
    .set_power = NULL,//set_power,
    .get_power = NULL,//get_power,
    .ioctl = NULL,
    .release = hub_release,
};
static const struct usb_interface_info _usb_if[USB_MAX_HW_NUM][1] = {
    {
        {
            .ctrl = (struct interface_ctrl *) &hub_ctrl,
            .dev.hub = &hub_device[0][0],
        },
        /* { */
        /*     .ctrl = (struct interface_ctrl *) &hub_ctrl, */
        /*     .dev.hub = &hub_device[0][1], */
        /* }, */
        /* { */
        /*     .ctrl = (struct interface_ctrl *) &hub_ctrl, */
        /*     .dev.hub = &hub_device[0][2], */
        /* }, */
        /* { */
        /*     .ctrl = (struct interface_ctrl *) &hub_ctrl, */
        /*     .dev.hub = &hub_device[0][3], */
        /* }, */
    },
#if USB_MAX_HW_NUM > 1
    {
        {
            .ctrl = (struct interface_ctrl *) &hub_ctrl,
            .dev.hub = &hub_device[1][0],
        },
        /* { */
        /*     .ctrl = (struct interface_ctrl *) &hub_ctrl, */
        /*     .dev.hub = &hub_device[1][1], */
        /* }, */
        /* { */
        /*     .ctrl = (struct interface_ctrl *) &hub_ctrl, */
        /*     .dev.hub = &hub_device[1][2], */
        /* }, */
        /* { */
        /*     .ctrl = (struct interface_ctrl *) &hub_ctrl, */
        /*     .dev.hub = &hub_device[1][3], */
        /* }, */
    },
#endif
};

int usb_hub_parser(struct usb_host_device *host_dev, u8 interface_num, const u8 *pBuf)
{
    const u8 *ptr = pBuf;
    if (host_dev->parent || interface_num != 0) {
        return -1;   /* hub parser 只对根设备 interface 0 有效 */
    }
    log_info("func:%s()\n", "usb_hub_parser");
    const usb_dev usb_id = host_device2id(host_dev);
    const struct usb_interface_info *usb_if = &_usb_if[usb_id][interface_num];
    host_dev->interface_info[interface_num] = usb_if;

    struct usb_interface_descriptor *interface = (struct usb_interface_descriptor *)pBuf;
    pBuf += interface->bLength;
    struct usb_endpoint_descriptor *endpoint = (struct usb_endpoint_descriptor *)pBuf;
    pBuf += endpoint->bLength;

    struct usb_device_descriptor device_desc = {0};
    if (usb_control_msg(host_dev,
                        USB_REQ_GET_DESCRIPTOR,
                        USB_DIR_IN,
                        (USB_DT_DEVICE << 8),
                        0,
                        &device_desc,
                        USB_DT_DEVICE_SIZE
                       )) {
        return -1;
    }
    host_dev->private_data.hub_info.protocol = device_desc.bDeviceProtocol;
    if (device_desc.bDeviceProtocol == USB_HUB_PR_HS_MULTI_TT) {
        pBuf += 16; //暂时只作解析处理, 默认使用 STT 模式
        usb_set_interface(host_dev, 0, 1);
    }
    //STT 固定只有一个IN_ep
    usb_if->dev.hub->ep_pair[0] = endpoint->bEndpointAddress;
    usb_if->dev.hub->interval = endpoint->bInterval;

    return (u32)(pBuf - ptr);
}
static void hub_isr(struct usb_host_device *host_dev, u32 ep)
{
    usb_dev usb_id = host_device2id(host_dev);
    u8 buffer[1] = {0};
    const struct usb_interface_info *usb_if = host_dev->interface_info[0];
    u32 host_ep = ep;
    u32 target_ep = (usb_if->dev.hub->ep_pair[host_ep]) & 0x7f;
    int rx_len = usb_h_ep_read_async(usb_id, host_ep, target_ep, buffer, sizeof(buffer), USB_ENDPOINT_XFER_INT, 0);
    log_info("hub_isr---hub_status:0x%x\n", buffer[0]);
    if (rx_len < 0) {
        /* 读失败不 return: 事件仍要上报, 由任务级 usb_hub_event 的控制传输
           + 末端 re-arm 完成错误恢复(ISR 级单独 re-arm 不足以恢复链路) */
        usb_h_ep_read_async(usb_id, host_ep, target_ep, NULL, 0, USB_ENDPOINT_XFER_INT, 1);
    }

    u8 hub_status = buffer[0];
    /* os_taskq_post_msg(USB_TASK_NAME, 4, USBSTACK_HUB_STATUS_MSG, (u32)host_dev, hub_status, host_ep); */
    u32 event = DEVICE_EVENT_CHANGE;
    u32 value = ((hub_status << 16) | host_ep);
    os_taskq_post_msg(USB_TASK_NAME, 4, USBSTACK_HUB_MSG, event, value, (u32)host_dev);

}

static u32 hub_status_changed_process(struct usb_host_device *host_dev)
{
    struct usb_hub_status hub_status;
    if (_get_hub_status(host_dev, &hub_status)) {
        return -1;
    }
    unsigned tries = 20;   /* 防坏 hub 持续报 change 挂死任务 */
    while (hub_status.wHubChange && tries--) {
        log_info("hub_status:");
        log_info_hexdump((u8 *)&hub_status, sizeof(struct usb_hub_status));
        if (hub_status.wHubChange & HUB_CHANGE_LOCAL_POWER) {
            _clear_hub_featrue(host_dev, C_HUB_LOCAL_POWER);
        }
        if (hub_status.wHubChange & HUB_CHANGE_OVERCURRENT) {
            _clear_hub_featrue(host_dev, C_HUB_OVER_CURRENT);
        }
        mdelay(10);
        if (_get_hub_status(host_dev, &hub_status)) {
            return -1;
        }
    }
    return 0;
}
static int port_status_changed_process(struct usb_host_device *host_dev, u8 port)
{
    u32 ret = 0;
    struct usb_port_status port_status;
    if (_get_port_status(host_dev, port, &port_status)) {
        return -1;
    }
    u8 connect_status_change = 0;
    u8 reset_change = 0;
    unsigned tries = 20;   /* 防坏 hub 持续报 change 挂死任务 */
    while (port_status.wPortChange && tries--) {
        if (port_status.wPortChange & USB_PORT_STAT_C_CONNECTION) {
            _clear_port_featrue(host_dev, port, USB_PORT_FEAT_C_CONNECTION);
            connect_status_change = 1;
        }
        if (port_status.wPortChange & USB_PORT_STAT_C_ENABLE) {
            _clear_port_featrue(host_dev, port, USB_PORT_FEAT_C_ENABLE);
        }
        if (port_status.wPortChange & USB_PORT_STAT_C_SUSPEND) {
            _clear_port_featrue(host_dev, port, USB_PORT_FEAT_C_SUSPEND);
        }
        if (port_status.wPortChange & USB_PORT_STAT_C_OVERCURRENT) {
            _clear_port_featrue(host_dev, port, USB_PORT_FEAT_C_OVER_CURRENT);
        }
        if (port_status.wPortChange & USB_PORT_STAT_C_RESET) {
            _clear_port_featrue(host_dev, port, USB_PORT_FEAT_C_RESET);
            reset_change = 1;
        }
        mdelay(10);
        if (_get_port_status(host_dev, port, &port_status)) {
            return -1;
        }
    }
    u32 event;
    u32 value = port;
    if (connect_status_change) {
        if (port_status.wPortStatus & USB_PORT_STAT_CONNECTION) {
            /* _set_port_featrue(host_dev, port, USB_PORT_FEAT_RESET); */
            event = DEVICE_EVENT_ONLINE;
            os_taskq_post_msg(USB_TASK_NAME, 4, USBSTACK_HUB_MSG, event, value, (u32)host_dev);
        } else {
            event = DEVICE_EVENT_OUT;
            os_taskq_post_msg(USB_TASK_NAME, 4, USBSTACK_HUB_MSG, event, value, (u32)host_dev);
        }
    }
    if (reset_change && (port_status.wPortStatus & USB_PORT_STAT_ENABLE)) {
        event = DEVICE_EVENT_IN;
        if (port_status.wPortStatus & USB_PORT_STAT_HIGH_SPEED) { //是高速设备
            value |= (USB_SPEED_HIGH << 16);
        } else if (port_status.wPortStatus & USB_PORT_STAT_LOW_SPEED) {
            value |= (USB_SPEED_LOW << 16);
        } else {
            value |= (USB_SPEED_FULL << 16);
        }
        ret = -1;
        os_taskq_post_msg(USB_TASK_NAME, 4, USBSTACK_HUB_MSG, event, value, (u32)host_dev);
    }

    return ret;
}
u32 usb_hub_process(u32 usb_id)
{
    log_info("usb_hub_process:%d", usb_id);

    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);

    struct usb_hub_descriptor hub_desc = {0};
    if (_get_hub_descriptor(host_dev, (u8 *)&hub_desc) ||
        !hub_desc.bNbrPorts || hub_desc.bNbrPorts > 7) {
        log_error("hub: bad descriptor, ports=%d", hub_desc.bNbrPorts);
        return -1;   /* 端口数非法(child_dev[8] 1基索引上限 7) */
    }

    for (u8 port = 1; port <= hub_desc.bNbrPorts; port++) {
        _set_port_featrue(host_dev, port, USB_PORT_FEAT_POWER);
    }
    usb_mdelay((u32)hub_desc.bPwrOn2PwrGood * 2u + 20u);

    struct usb_port_status port_status;
    for (u8 port = 1; port <= hub_desc.bNbrPorts; port++) {
        if (_get_port_status(host_dev, port, &port_status)) {
            continue;
        }
        log_info("port%d_status:", port);
        log_info_hexdump((u8 *)&port_status, sizeof(struct usb_port_status));
    }

    hub_status_changed_process(host_dev);

    const struct usb_interface_info *usb_if = host_dev->interface_info[0];
    /* mount 重试会重跑本函数且不走 unmount/release，旧 status EP 先归还，
       防止配额泄漏(实测: hub 重枚举一次泄漏一个 EP) */
    if (usb_if->dev.hub->status_ep) {
        usb_free_ep_num(usb_id, usb_if->dev.hub->status_ep | USB_DIR_IN);
        usb_if->dev.hub->status_ep = 0;
    }
    usb_if->dev.hub->nbrports = hub_desc.bNbrPorts;
    u32 target_ep = (usb_if->dev.hub->ep_pair[0]) & 0x7f;
    /* hub 状态 EP 数据量极小(1~4B, 12ms 周期)，优先用 EP5/EP6(64B FIFO)，
       把 EP1/EP2(1024B FIFO) 留给 ISO 等大流量端点(split 损坏规避: ISO 要
       路由到无整合器的 EP1/EP2)。INT 分配顺序是 2,1,5,6 —— 先把排在前面的
       EP2/EP1 领作占位，拿到 EP5/6 后归还占位。 */
    u32 held[4];
    u32 held_n = 0;
    u32 host_ep = 0;
    for (u32 i = 0; i < 4; i++) {
        u32 ep = usb_get_ep_num(usb_id, USB_DIR_IN, USB_ENDPOINT_XFER_INT);
        if ((int)ep < 0) {
            break;
        }
        held[held_n++] = ep;
        if (ep == 5 || ep == 6) {
            host_ep = ep;
            break;
        }
    }
    for (u32 i = 0; i < held_n; i++) {
        if (held[i] != host_ep) {
            usb_free_ep_num(usb_id, held[i] | USB_DIR_IN);   /* 归还占位 */
        }
    }
    if (host_ep == 0) {
        host_ep = held_n ? held[0] : (u32) -1;  /* EP5/6 都忙: 退回常规分配 */
    }
    if ((int)host_ep < 0) {
        log_error("hub: no free IN ep");
        return -1;
    }
    usb_if->dev.hub->ep_pair[host_ep] = target_ep;
    usb_if->dev.hub->status_ep = host_ep;   /* 记录配额归属, release/重入时归还 */
    u8 *buffer = (u8 *) & (usb_if->dev.hub->buf);
    printf("hub dma buffer:%x", (u32)buffer);
    usb_h_set_ep_isr(host_dev, host_ep | USB_DIR_IN, hub_isr, (void *)host_dev);
    // usb_write_rxfuncaddr(usb_id, host_ep, host_dev->private_data.devnum);
    usb_hub_rxreg_set(usb_id, host_ep, target_ep, &(host_dev->private_data.hub_info));



    usb_h_ep_config(usb_id,  host_ep | USB_DIR_IN, USB_ENDPOINT_XFER_INT, 1,
                    4, buffer, 64); //interval 间隔有疑问,默认先给 4, HS=1ms, FS=4ms

    usb_h_ep_read_async(usb_id, host_ep, target_ep, NULL, 0, USB_ENDPOINT_XFER_INT, 1);
    return 0;
}



u32 usb_hub_event(struct usb_host_device *host_dev, u8 status, u32 host_ep)
{
    int ret = 0;
    if (status == 0) {
        return ret;
    }


    if (status & 0x01) { //hub change detected
        hub_status_changed_process(host_dev);
    }
    //hub change detected
    const struct usb_interface_info *usb_if = host_dev->interface_info[0];
    for (u8 port = 1; port <= usb_if->dev.hub->nbrports; port++) {
        if (status & BIT(port)) {
            ret = port_status_changed_process(host_dev, port);
        }
    }
    usb_dev usb_id = host_device2id(host_dev);
    u32 target_ep = (usb_if->dev.hub->ep_pair[host_ep]) & 0x7f;
    usb_h_ep_read_async(usb_id, host_ep, target_ep, NULL, 0, USB_ENDPOINT_XFER_INT, 1);
    return ret;
}

u32 usb_hub_port_event(struct usb_host_device *host_dev, u32 value, enum hub_port_event port_event)
{
    u8 port = value & 0xFF;
    if (!port || port >= 8) {
        return -1;   /* 运行时守卫(assert_d release 版为空) */
    }
    u8 speed = value >> 16;
    struct usb_host_device *child_dev;
    struct hub_device_t *hub = host_dev->interface_info[0]->dev.hub;
    usb_dev usb_id = host_device2id(host_dev);
    switch (port_event) {
    case USB_HUB_PORT_OUT:
        usb_host_unmount(usb_id, port);
        hub->child_dev[port] = NULL;   /* 静态身份保留, 只归还槽位 */
        break;
    case USB_HUB_PORT_IN:
        child_dev = &hub_children[usb_id][port];   /* 静态身份池, 不 malloc */
        log_info("child_dev:0x%x\n", (u32)child_dev);
        memset(child_dev, 0, sizeof(struct usb_host_device));
        hub->child_dev[port] = child_dev;
        child_dev->parent = host_dev;
        child_dev->private_data.hub_info.parent_devnum = host_dev->private_data.devnum;
        child_dev->private_data.hub_info.port = port;
        child_dev->private_data.hub_info.speed = speed;
        /* 子设备路由协议继承 hub 当前 TT 模式(此前恒 0, MTT hub 的 D7 路由位失效) */
        child_dev->private_data.hub_info.protocol = host_dev->private_data.hub_info.protocol;
        mdelay(10);
        usb_host_mount(usb_id,
                       port,
                       TCFG_USB_HOST_MOUNT_RETRY,
                       TCFG_USB_HOST_MOUNT_RESET,
                       TCFG_USB_HOST_MOUNT_TIMEOUT);
        break;
    case USB_HUB_PORT_RESET:
        _set_port_featrue(host_dev, port, USB_PORT_FEAT_RESET);
        break;
    default:
        break;
    }
    return 0;
}





























static bool _usb_hub_match(const struct usb_device_descriptor *device_desc,
                           const struct usb_interface_descriptor *interface_desc,
                           const u8 *cfg_buf, u32 cfg_len)
{
    return (interface_desc->bInterfaceClass == USB_CLASS_HUB);
}

USB_HOST_CLASS_REGISTER(_usb_hub_match, usb_hub_parser,
                        USB_CLASS_HUB, "hub%d");

#endif
