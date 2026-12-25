/** * @file usb_storage.c
 * @brief
 * @author chenrixin@zh-jieli.com
 * @version 1.00
 * @date 2017-02-09
 */
#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".usb.data.bss")
#pragma data_seg(".usb.data")
#pragma code_seg(".usb.text")
#pragma const_seg(".usb.text.const")
#pragma str_literal_override(".usb.text.const")
#endif

#include "cpu/includes.h"
#include "system/timer.h"
#include "system/event.h"
#include "device/ioctl_cmds.h"
#include "usb/host/usb_host.h"
#include "usb_ctrl_transfer.h"
#include "usb_bulk_transfer.h"
#include "device_drive.h"
#include "usb_storage.h"
#include "usb_config.h"
#include "usb_multiplex.h"
#include "app_config.h"
#include "resource_multiplex.h"

#if TCFG_UDISK_ENABLE
#define LOG_TAG_CONST       USB
#define LOG_TAG             "[MSD_HOST]"
#define LOG_ERROR_ENABLE
#define LOG_WARN_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_DUMP_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

static int set_stor_power(struct usb_host_device *host_dev, u32 value);
static int get_stor_power(struct usb_host_device *host_dev, u32 value);
static int usb_stor_release(struct usb_host_device *host_dev);

const struct interface_ctrl udisk_ops = {
    .interface_class = USB_CLASS_MASS_STORAGE,
    .set_power = set_stor_power,
    .get_power = get_stor_power,
    .ioctl = NULL,
    .release = usb_stor_release,
};


static struct mass_storage mass_stor = {0};//SEC(.usb_h_udisk);

static const struct usb_interface_info udisk_inf = {
    .ctrl = (struct interface_ctrl *) &udisk_ops,
    .dev.disk = &mass_stor,
};

static struct device udisk_device ;//SEC(.usb_h_udisk);
static struct udisk_end_desc udisk_ep ;//SEC(.usb_h_udisk);

#define     host_device2disk(host_dev)      (udisk_inf.dev.disk)

/**
 * @brief usb_stor_force_reset
 *
 * @param device
 *
 * @return
 */
static int usb_stor_force_reset(const usb_dev usb_id)
{
    /* struct usb_host_device *host_dev = device_to_usbdev(device);
    const usb_dev usb_id = host_device2id(host_dev); */
    log_info("usb_stor_force_reset");
    return usb_host_force_reset(usb_id);
}
static void usb_stor_set_curlun(struct mass_storage *disk, u32 i)
{
    if (disk) {
        disk->curlun = i;
    }
}
static int usb_stor_get_curlun(struct mass_storage *disk)
{
    if (disk) {
        return disk->curlun;
    }
    return 0;
}
static int usb_stor_txmaxp(struct mass_storage *disk)
{
#if USB_IS_HS_MODE
    return udisk_ep.txmaxp;
#else
    return 0x40;
#endif
}
static int usb_stor_rxmaxp(struct mass_storage *disk)
{
#if USB_IS_HS_MODE
    return udisk_ep.rxmaxp;
#else
    return 0x40;
#endif
}
#define     UDISK_MUTEX_TIMEOUT     5000/10 //5s
#define     UDISK_RELEASE_DRAIN_TIMEOUT     (1 * OS_TICKS_PER_SEC)  //1s, 见usb_stor_release()

static int usb_h_mutex_pend(struct usb_host_device *host_dev)
{
    struct mass_storage *disk = host_device2disk(host_dev);
    /* putchar('{'); */
    /* putchar('^'); */
    /* putchar('['); */

    u32 timeout = UDISK_MUTEX_TIMEOUT;
    int ret = 0;
    usb_dev id = host_device2id(host_dev);

    while (timeout) {
        u32 ot_unit = timeout > 20 ? 20 : timeout;
        timeout -= ot_unit;
        if (usb_otg_online(id) != OTG_STATE_HOST_MODE) {
            log_warn("otg disconnect %d", __LINE__);
            return -DEV_ERR_OFFLINE;
        }

        if (resource_multiplex_is_registered(IO_PORT_DM) && resource_multiplex_has_requester_waiting(IO_PORT_DM, (u32)host_dev)) {
            log_warn("otg disconnect %d, IO be occupyed", __LINE__);
            return -DEV_ERR_OFFLINE;
        }

        ret = os_mutex_pend(&disk->mutex, ot_unit);
        if (ret == OS_TIMEOUT) {
            continue;
        } else {
            break;
        }
    }

    if (ret) {
        r_printf("usb_h_mutex_pend %d ", ret);
    }

    if (ret == OS_TIMEOUT) {
        /* 超时也返回负值: 调用方用 if (ret) 统一判断"没拿到锁" */
        return -OS_TIMEOUT;
    }
    return ret;
}

static int usb_h_mutex_post(struct usb_host_device *host_dev)
{
    struct mass_storage *disk = host_device2disk(host_dev);
    /* putchar(']'); */
    /* putchar('^'); */
    /* putchar('}'); */

    int r = os_mutex_post(&disk->mutex);
    return r;
}

/*
 * 控制器是否仍在 host 模式(DEVCTL bit2)。
 * 该位只在 SIE 工作且连上设备时置位, 拔盘或U盘固件挂死会把它清掉,
 * 是比 DP/DM 静态电平更可靠的"总线还活着"判据。
 */
static bool usb_is_host_mode(struct usb_host_device *host_dev)
{
    const usb_dev usb_id = host_device2id(host_dev);
    return (usb_read_devctl(usb_id) & BIT(2)) ? true : false;
}

/*
 * 掉 host mode 后把"离线"合成成一次正常的设备下线事件, 只上报一次。
 *
 * U盘固件挂死不一定会让 DP/DM 变成低电平, OTG 状态机因此收不到 OUT,
 * 应用层(录音/音乐)会对着死挂载点无限重试。这里由存储驱动在首次确认
 * 掉线时补发一条 OTG OUT, 与真实拔盘的链路一致:
 *   非复用板: 经 usb_stack 的 handle_otg_msg -> usb_host_unmount,
 *             后续由 usb_event_notify 补齐 USB_HOST OUT 与用户事件;
 *   复用板:   直接投递到 dev_mg -> dev_manager_del -> vfs unmount ->
 *             usb_stor_close -> multiplex_suspend 释放 host。
 * 用 OTG 事件而不是 USB_HOST 事件, 是因为各产品线的 dev_status 都只消费
 * OTG 分支, 声卡 (soundbox) 完全不处理 DEVICE_EVENT_FROM_USB_HOST。
 */
static void usb_stor_notify_offline_once(struct usb_host_device *host_dev)
{
    static char otg_name[USB_MAX_HW_NUM][8];
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);

    if (!disk || usb_id >= USB_MAX_HW_NUM) {
        return;
    }
    if (disk->offline_notified) {
        return;
    }
    disk->offline_notified = 1;
    log_warn("udisk lost host mode, report offline once");

    snprintf(otg_name[usb_id], sizeof(otg_name[usb_id]), "h:%d:0", usb_id);
    usb_driver_event_from_otg(DEVICE_EVENT_FROM_OTG, DEVICE_EVENT_OUT, otg_name[usb_id]);
}

static int set_stor_power(struct usb_host_device *host_dev, u32 value)
{
    struct mass_storage *disk = host_device2disk(host_dev);
    if (disk == NULL || disk->dev_status == DEV_IDLE) {
        return 0;
    }
    log_info("set_stor_power() %d ", disk->dev_status);
    if (value != 0) {
        return 0;
    }
    int r = usb_h_mutex_pend(host_dev);
    if (r) {
        /* 没拿到锁不碰状态: dev_status的复位由随后的release()/close()负责 */
        return r;
    }
    if (disk->dev_status == DEV_READ || disk->dev_status == DEV_WRITE) {
        log_warn("disk busy");
    }

    disk->dev_status = DEV_CLOSE;
    usb_h_mutex_post(host_dev);

    log_info("set_stor_power() %d ", disk->dev_status);

    return DEV_ERR_NONE;
}

static int get_stor_power(struct usb_host_device *host_dev, u32 value)
{
    return DEV_ERR_NONE;
}

/**
 * @brief usb_init_cbw
 *
 * @param device
 */
static void usb_init_cbw(struct device *device, u32 dir, u32 opcode, u32 length)
{
    struct mass_storage *disk = host_device2disk(host_dev);

    memset(&disk->cbw, 0x00, sizeof(struct usb_scsi_cbw));
    u32 curlun = usb_stor_get_curlun(disk);
    disk->cbw.dCBWSignature = CBW_SIGNATURE;
    disk->cbw.dCBWTag = rand32();
    disk->cbw.bCBWLUN = curlun;
    disk->cbw.lun = curlun << 5;
    disk->cbw.bmCBWFlags = dir;
    disk->cbw.operationCode = opcode;
    disk->cbw.dCBWDataTransferLength = cpu_to_le32(length);
}

static int usb_stor_check_status(struct usb_host_device *host_dev)
{
    struct mass_storage *disk = host_device2disk(host_dev);

    if (!host_dev) {
        return -DEV_ERR_NOT_MOUNT;
    }
    if (!disk) {
        return -DEV_ERR_NOT_MOUNT;
    }
    if (disk->dev_status == DEV_IDLE) {
        return -DEV_ERR_NOT_MOUNT;
    } else if (disk->dev_status == DEV_CLOSE) {
        return -DEV_ERR_NOT_MOUNT;
    }

    /*
     * 控制器已经掉出 host mode(DEVCTL bit2 被清)时, 上层状态机可能还认为
     * 盘插着(DP/DM 静态电平仍为高, OTG 不会报 OUT), 此时任何传输都会在
     * CBW 阶段失败并刷屏。这里直接判离线, 让应用走正常拔盘流程。
     */
    if (!usb_is_host_mode(host_dev)) {
        return -DEV_ERR_OFFLINE;
    }
    return 0;
}

static int usb_stor_reset(struct device *device)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    int ret = DEV_ERR_NONE;

    if (disk == NULL) {
        return -DEV_ERR_NOT_MOUNT;
    }
    usb_host_clock_lock();
    //mass storage reset request
    ret = set_msd_reset(host_dev);
    return ret;
}

static int usb_stor_resume(struct device *device)
{
    struct usb_device_descriptor device_desc;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    const usb_dev usb_id = host_device2id(host_dev);
    u8 devnum = host_dev->private_data.devnum;
    int ret = DEV_ERR_NONE;
    ret = usb_stor_check_status(host_dev);
    if (ret) {
        return ret;
    }

    usb_host_clock_lock();
    usb_h_resume(usb_id);

    ret = usb_get_device_descriptor(host_dev, &device_desc);
    if (ret == 0) {
        return ret;
    }
    usb_host_force_reset(usb_id);
    ret = set_address(host_dev, devnum);
    if (ret) {
        log_warn("usb_stor_resume() @ %d %x\n", __LINE__, ret);
        usb_sie_close(usb_id);
        return -ret;
    }
    ret = usb_get_device_descriptor(host_dev, &device_desc);
    if (ret) {
        log_warn("usb_stor_resume() @ %d %x\n", __LINE__, ret);
        usb_sie_close(usb_id);
        return -ret;
    }
    return ret;
}
/**
 * @brief usb_stor_inquiry
 *
 * @param device
 *
 * @return
 */
static int _usb_stor_inquiry(struct device *device)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);

    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);

    //cppcheck-suppress unreadVariable
    int ret = DEV_ERR_NONE;
    struct inquiry_data inquiry;

    log_info("usb_stor_inquiry disk =%x", (u32)disk);

    u32 total_lun = disk->lun;
    u32 init_lun = 0;

    for (int i = 0; i <= total_lun; i ++) {
        usb_stor_set_curlun(disk, i);
        usb_init_cbw(device, USB_DIR_IN, INQUIRY, sizeof(struct inquiry_data));
        disk->cbw.bCBWLength = 0x06;
        disk->cbw.lba[2] = sizeof(struct inquiry_data);

        //cbw
        ret = usb_bulk_only_send(device,
                                 udisk_ep.host_epout,
                                 txmaxp,
                                 udisk_ep.target_epout,
                                 (u8 *)&disk->cbw,
                                 sizeof(struct usb_scsi_cbw));

        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stor_inquiry:%d %x\n", __LINE__, ret);
            goto __exit;
        }

        //data
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    (u8 *)&inquiry,
                                    sizeof(struct inquiry_data));

        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stor_inquiry:%d %x\n", __LINE__, ret);
            goto __exit;
        } else if (ret != sizeof(struct inquiry_data)) {
            log_warn("_usb_stor_inquiry:%d %x\n", __LINE__, ret);
            ret = -DEV_ERR_UNKNOW;
            goto __exit;
        }

        /* printf_buf(&inquiry, sizeof(struct inquiry_data)); */
        //csw
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    (u8 *)&disk->csw,
                                    sizeof(struct usb_scsi_csw));

        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stor_inquiry:%d %x\n", __LINE__, ret);
            goto __exit;
        } else if (ret != sizeof(struct usb_scsi_csw)) {
            ret = -DEV_ERR_UNKNOW;
            log_warn("_usb_stor_inquiry:%d %x\n", __LINE__, ret);
            goto __exit;
        }
        if (inquiry.PeripheralDeviceType) {
            if (init_lun == i) {
                if (init_lun < total_lun) {
                    init_lun++;
                } else {
                    init_lun = 0;
                }
            }
        }
    }
    usb_stor_set_curlun(disk, init_lun);

    return DEV_ERR_NONE;
__exit:
    log_warn("_usb_stor_inquiry---%d %x\n", __LINE__, ret);
    return ret;
}

static int usb_stor_inquiry(struct device *device)
{
    int ret;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    ret = usb_stor_check_status(host_dev);
    if (ret) {
        return ret;
    }
    ret = usb_h_mutex_pend(host_dev);
    if (ret) {
        /*
         * 没拿到锁就绝对不能碰设备: 拔盘时pend返回-DEV_ERR_OFFLINE,
         * 超时返回-OS_TIMEOUT。继续往下会在没有互斥保护的情况下访问
         * 已经拆掉的传输层, 并且post一把自己没持有的锁。
         */
        log_warn("usb_h_mutex_pend fail %d, %d", ret, __LINE__);
        return ret;
    }
    usb_host_clock_lock();
    ret = _usb_stor_inquiry(device);
    usb_h_mutex_post(host_dev);
    return ret;
}
/**
 * @brief usb_stor_test_unit_ready
 *
 * @param device
 *
 * @return
 */
static int _usb_stor_test_unit_ready(struct device *device)
{
    int ret = DEV_ERR_NONE;

    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);

    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);

    usb_init_cbw(device, 0, TEST_UNIT_READY, 0);
    disk->cbw.bCBWLength = 6;
    //cbw
    ret = usb_bulk_only_send(device,
                             udisk_ep.host_epout,
                             txmaxp,
                             udisk_ep.target_epout,
                             (u8 *)&disk->cbw,
                             sizeof(struct usb_scsi_cbw));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_test_unit_ready:%d\n", __LINE__);
        goto __exit;
    }

    //csw
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                (u8 *)&disk->csw,
                                sizeof(struct usb_scsi_csw));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_test_unit_ready:%d %x", __LINE__, ret);
        goto __exit;
    } else if (ret != sizeof(struct usb_scsi_csw)) {
        ret = -DEV_ERR_UNKNOW;
        log_warn("_usb_stor_test_unit_ready:%d %x", __LINE__, ret);
        goto __exit;
    }

    return DEV_ERR_NONE;
__exit:
    log_warn("_usb_stor_test_unit_ready---%d %x", __LINE__, ret);
    return ret;
}
static int usb_stor_test_unit_ready(struct device *device)
{
    int ret;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    ret = usb_stor_check_status(host_dev);
    if (ret) {
        return ret;
    }
    ret = usb_h_mutex_pend(host_dev);
    if (ret) {
        /*
         * 没拿到锁就绝对不能碰设备: 拔盘时pend返回-DEV_ERR_OFFLINE,
         * 超时返回-OS_TIMEOUT。继续往下会在没有互斥保护的情况下访问
         * 已经拆掉的传输层, 并且post一把自己没持有的锁。
         */
        log_warn("usb_h_mutex_pend fail %d, %d", ret, __LINE__);
        return ret;
    }
    usb_host_clock_lock();
    ret = _usb_stor_test_unit_ready(device);
    usb_h_mutex_post(host_dev);
    return ret;
}

/**
 * @brief usb_stor_mode_sense6
 *
 * @param device
 *
 * @return
 *
 * @brief disk write protect inquiry
 */
static int _usb_stor_mode_sense6(struct device *device)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);
    u8 *cdb;
    int ret = DEV_ERR_NONE;
    u8 data_buf[4];

    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);

    usb_init_cbw(device, USB_DIR_IN, MODE_SENSE, 4);
    disk->cbw.bCBWLUN = 6;
    cdb = (u8 *)&disk->cbw.operationCode;
    cdb[1] = 0;  // PC | DBD
    cdb[2] = 0x1c;  //page code
    cdb[3] = 0;  //subpage code
    cdb[4] = 192;  //allocation length
    cdb[5] = 0;  //control;
    //cbw
    ret = usb_bulk_only_send(device,
                             udisk_ep.host_epout,
                             txmaxp,
                             udisk_ep.target_epout,
                             (u8 *)&disk->cbw,
                             sizeof(struct usb_scsi_cbw));
    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_mode_sense6:%d %x", __LINE__, ret);
        goto __exit;
    }

    //data
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp, udisk_ep.target_epin,
                                data_buf,
                                sizeof(data_buf));
    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_mode_sense6:%d %x", __LINE__, ret);
        goto __exit;
    }
    disk->read_only = data_buf[2] == 0x80 ? 1 : 0;  //write protect

    //csw
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                (u8 *)&disk->csw,
                                sizeof(struct usb_scsi_csw));
    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_mode_sense6:%d %x", __LINE__, ret);
        goto __exit;
    } else if (ret != sizeof(struct usb_scsi_csw)) {
        ret = -DEV_ERR_NONE;
        log_warn("_usb_stor_mode_sense6:%d %x", __LINE__, ret);
        goto __exit;
    }

    return DEV_ERR_NONE;
__exit:
    log_warn("_usb_stor_mode_sense6---%d %x", __LINE__, ret);
    return ret;
}
static int usb_stor_mode_sense6(struct device *device)
{
    int ret;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    ret = usb_stor_check_status(host_dev);
    if (ret) {
        return ret;
    }
    ret = usb_h_mutex_pend(host_dev);
    if (ret) {
        /*
         * 没拿到锁就绝对不能碰设备: 拔盘时pend返回-DEV_ERR_OFFLINE,
         * 超时返回-OS_TIMEOUT。继续往下会在没有互斥保护的情况下访问
         * 已经拆掉的传输层, 并且post一把自己没持有的锁。
         */
        log_warn("usb_h_mutex_pend fail %d, %d", ret, __LINE__);
        return ret;
    }
    usb_host_clock_lock();
    ret = _usb_stor_mode_sense6(device);
    usb_h_mutex_post(host_dev);
    return ret;
}
/**
 * @brief usb_stor_request_sense
 *
 * @param device
 *
 * @return
 */
static int _usb_stor_request_sense(struct device *device)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);
    int ret = DEV_ERR_NONE;

    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);

    usb_init_cbw(device, USB_DIR_IN, REQUEST_SENSE, sizeof(struct request_sense_data));
    disk->cbw.bCBWLength = 0xC;
    disk->cbw.lba[2] = sizeof(struct request_sense_data);
    //cbw
    ret = usb_bulk_only_send(device,
                             udisk_ep.host_epout,
                             txmaxp,
                             udisk_ep.target_epout,
                             (u8 *)&disk->cbw,
                             sizeof(struct usb_scsi_cbw));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_request_sense:%d %x", __LINE__, ret);
        goto __exit;
    }

    //data
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                (u8 *)&disk->sense,
                                sizeof(struct request_sense_data));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_request_sense:%d %x", __LINE__, ret);
        goto __exit;
    } else if (ret != sizeof(struct request_sense_data)) {
        ret = -DEV_ERR_NONE;
        log_warn("_usb_stor_request_sense:%d %x", __LINE__, ret);
        goto __exit;
    }

    /* printf_buf(&private_data->dev.disk->sense, sizeof(struct REQUEST_SENSE_DATA)); */
    //csw
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                (u8 *)&disk->csw,
                                sizeof(struct usb_scsi_csw));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_request_sense:%d %x", __LINE__, ret);
        goto __exit;
    } else if (ret != sizeof(struct usb_scsi_csw)) {
        ret = -DEV_ERR_UNKNOW;
        log_warn("_usb_stor_request_sense:%d %x", __LINE__, ret);
        goto __exit;
    }

    return DEV_ERR_NONE;
__exit:
    log_warn("_usb_stor_request_sense---%d %x", __LINE__, ret);
    return ret;
}
static int usb_stor_request_sense(struct device *device)
{
    int ret;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    ret = usb_stor_check_status(host_dev);
    if (ret) {
        return ret;
    }
    ret = usb_h_mutex_pend(host_dev);
    if (ret) {
        /*
         * 没拿到锁就绝对不能碰设备: 拔盘时pend返回-DEV_ERR_OFFLINE,
         * 超时返回-OS_TIMEOUT。继续往下会在没有互斥保护的情况下访问
         * 已经拆掉的传输层, 并且post一把自己没持有的锁。
         */
        log_warn("usb_h_mutex_pend fail %d, %d", ret, __LINE__);
        return ret;
    }
    usb_host_clock_lock();
    ret = _usb_stor_request_sense(device);
    usb_h_mutex_post(host_dev);
    return ret;
}

/**
 * @brief usb_stor_read_capacity
 *
 * @param device
 *
 * @return
 */
static int _usb_stor_read_capacity(struct device *device)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);
    int ret = DEV_ERR_NONE;

    if (disk == NULL) {
        return -DEV_ERR_NOT_MOUNT;
    }

    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);

    u32 curlun = usb_stor_get_curlun(disk);

    usb_init_cbw(device, USB_DIR_IN, READ_CAPACITY, 8);
    disk->cbw.bCBWLength = 0xA;
    disk->cbw.bmCBWFlags = USB_DIR_IN;
    disk->cbw.operationCode = READ_CAPACITY;
    disk->capacity[curlun].block_size = 0;
    disk->capacity[curlun].block_num = 0;

    //cbw
    ret = usb_bulk_only_send(device,
                             udisk_ep.host_epout,
                             txmaxp,
                             udisk_ep.target_epout,
                             (u8 *)&disk->cbw,
                             sizeof(struct usb_scsi_cbw));


    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_read_capacity:%d %x", __LINE__, ret);
        goto __exit;
    }

    //data
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                (u8 *)&disk->capacity[curlun],
                                sizeof(struct read_capacity_data));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_read_capacity:%d %x", __LINE__, ret);
        goto __exit;
    } else if (ret != sizeof(struct read_capacity_data)) {
        ret = -DEV_ERR_UNKNOW;
        log_warn("_usb_stor_read_capacity:%d %x", __LINE__, ret);
        goto __exit;
    }

    disk->capacity[curlun].block_size = be32_to_cpu(disk->capacity[curlun].block_size);
    disk->capacity[curlun].block_num = be32_to_cpu(disk->capacity[curlun].block_num) + 1;
    log_info("block_size=%d", disk->capacity[curlun].block_size);
    log_info("block_num=%d", disk->capacity[curlun].block_num);
    //csw
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                (u8 *)&disk->csw,
                                sizeof(struct usb_scsi_csw));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_read_capacity:%d %x", __LINE__, ret);
        goto __exit;
    } else if (ret != sizeof(struct usb_scsi_csw)) {
        ret = -DEV_ERR_UNKNOW;
        log_warn("_usb_stor_read_capacity:%d %x", __LINE__, ret);
        goto __exit;
    }

    return DEV_ERR_NONE;
__exit:
    log_warn("_usb_stor_read_capacity---%d %x", __LINE__, ret);
    return ret;
}
static int usb_stor_read_capacity(struct device *device)
{
    int ret;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    ret = usb_stor_check_status(host_dev);
    if (ret) {
        return ret;
    }
    ret = usb_h_mutex_pend(host_dev);
    if (ret) {
        /*
         * 没拿到锁就绝对不能碰设备: 拔盘时pend返回-DEV_ERR_OFFLINE,
         * 超时返回-OS_TIMEOUT。继续往下会在没有互斥保护的情况下访问
         * 已经拆掉的传输层, 并且post一把自己没持有的锁。
         */
        log_warn("usb_h_mutex_pend fail %d, %d", ret, __LINE__);
        return ret;
    }
    usb_host_clock_lock();
    ret = _usb_stor_read_capacity(device);
    usb_h_mutex_post(host_dev);
    return ret;
}

static int _usb_stro_read_cbw_request(struct device *device, u32 num_lba, u32 lba)
{
    //cppcheck-suppress unreadVariable
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);

    const u32 txmaxp = usb_stor_txmaxp(disk);
    u32 rx_len = num_lba * 512;  //filesystem uses the fixed BLOCK_SIZE
    u32 cur_lba = lba;
    int ret = 0;

    disk->dev_status = DEV_READ;
    disk->suspend_cnt = 0;
    usb_init_cbw(device, USB_DIR_IN, READ_10, rx_len);
    disk->cbw.bCBWLength = 0xA;

    cur_lba = cpu_to_be32(cur_lba);
    memcpy(disk->cbw.lba, &cur_lba, sizeof(cur_lba));

    disk->cbw.LengthH = HIBYTE(num_lba);
    disk->cbw.LengthL = LOBYTE(num_lba);

    //cbw
    ret = usb_bulk_only_send(device,
                             udisk_ep.host_epout,
                             txmaxp,
                             udisk_ep.target_epout,
                             (u8 *)&disk->cbw,
                             sizeof(struct usb_scsi_cbw));

    if (ret < DEV_ERR_NONE) {
        if (disk->dev_status != DEV_CLOSE) {
            disk->dev_status = DEV_OPEN;
        }
        log_warn("_usb_stro_read_cbw_request---%d %x", __LINE__, ret);
        return ret;
    }
    return num_lba;
}
static int _usb_stro_read_csw(struct device *device)
{
    //cppcheck-suppress unreadVariable
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);
    int ret = 0;
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                (u8 *)&disk->csw,
                                sizeof(struct usb_scsi_csw));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stro_read_csw:%d ret:%d\n", __LINE__, ret);
    } else if (ret != sizeof(struct usb_scsi_csw)) {
        ret = -DEV_ERR_UNKNOW;
        log_warn("_usb_stro_read_csw:%d %x", __LINE__, ret);
    }
    return ret;
}

static int _usb_stor_read_block_finish(struct device *device, void *pBuf)
{
    //cppcheck-suppress unreadVariable
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    //const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);
    int ret = DEV_ERR_NONE;
    while (disk->remain_len) {
        //读完剩余的包,再开始下一次请求
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    pBuf,
                                    512);
        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stor_read_block_finish:%d %x", __LINE__, ret);
            goto __exit;
        }
        disk->remain_len -= 512;
        disk->prev_lba++;
        if (disk->remain_len == 0) {
            //csw
            ret = usb_bulk_only_receive(device,
                                        udisk_ep.host_epin,
                                        rxmaxp,
                                        udisk_ep.target_epin,
                                        (u8 *)&disk->csw,
                                        sizeof(struct usb_scsi_csw));
            if (ret < DEV_ERR_NONE) {
                log_warn("_usb_stor_read_block_finish:%d %x", __LINE__, ret);
                goto __exit;
            } else if (ret != sizeof(struct usb_scsi_csw)) {
                ret = -DEV_ERR_UNKNOW;
                log_warn("_usb_stor_read_block_finish:%d %x", __LINE__, ret);
                goto __exit;
            }
            disk->dev_status = DEV_OPEN;
            disk->prev_lba -= 1;
        }
    }

__exit:
    return ret;
}

#if UDISK_4K_SECTOR_READ_BUFFERLESS
static int _usb_stor_read_big_block(struct device *device, u32 sector_size, void *pBuf, u32 num_lba, u32 lba)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);
    int ret = 0;
    u8 blocks_in_sector =  sector_size / 512;
    u8 req_offset = lba % blocks_in_sector; //计算block数据偏移量
    u32 remain_blocks = 0;
    u32 sector_lba;
    u32 sector_num;
    u8 send_cbw = 0;

    //y_printf("lba %u numlba %u prev_lba %u req_offset %u sector_size %u remain %u\n",
    //         lba, num_lba, disk->prev_lba, req_offset, sector_size, disk->remain_len);

    if ((lba <= disk->prev_lba) || (lba >= disk->align_end_lba) || (disk->remain_len == 0)) {
        //地址不连续时(地址小于上一次地址; 地址和上一次地址不属于同一个sector)
        send_cbw = 1;
    } else {
        //扇区内跳lba的情况，要舍弃掉
        while (disk->prev_lba + 1 < lba) {
            ret = usb_bulk_only_receive(device,
                                        udisk_ep.host_epin,
                                        rxmaxp,
                                        udisk_ep.target_epin,
                                        pBuf,
                                        512);
            if (ret < DEV_ERR_NONE) {
                log_warn("_usb_stor_read_big_block:%d %x", __LINE__, ret);
                goto __exit;
            }
            disk->prev_lba++;
            disk->remain_len -= 512;
        }
        remain_blocks = min(disk->align_end_lba - lba, num_lba);
        //y_printf("remain %u\n", remain_blocks);
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    pBuf,
                                    remain_blocks * 512);
        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stor_read_big_block:%d %x", __LINE__, ret);
            goto __exit;
        }
        disk->remain_len -= remain_blocks * 512;
        if (disk->remain_len == 0) {
            //csw
            ret = usb_bulk_only_receive(device,
                                        udisk_ep.host_epin,
                                        rxmaxp,
                                        udisk_ep.target_epin,
                                        (u8 *)&disk->csw,
                                        sizeof(struct usb_scsi_csw));

            if (ret < DEV_ERR_NONE) {
                log_warn("_usb_stor_read_big_block:%d %x", __LINE__, ret);
                goto __exit;
            } else if (ret != sizeof(struct usb_scsi_csw)) {
                ret = -DEV_ERR_UNKNOW;
                log_warn("_usb_stor_read_big_block:%d %x", __LINE__, ret);
                goto __exit;
            }
            disk->dev_status = DEV_OPEN;
        }
        if (num_lba > remain_blocks) {
            pBuf = (u8 *)pBuf + remain_blocks * 512;
            lba += remain_blocks;
            num_lba -= remain_blocks;
            req_offset = 0;
            send_cbw = 1;
            //y_printf("_usb_stor_read_big_block() %d\n", __LINE__);
        } else {
            disk->prev_lba = lba + remain_blocks - 1;
            //y_printf("_usb_stor_read_big_block() %d\n", __LINE__);
            return remain_blocks;
        }
    }

    if (send_cbw) {
        ret = _usb_stor_read_block_finish(device, pBuf);
        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stor_read_big_block:%d %x", __LINE__, ret);
            goto __exit;
        }
        disk->dev_status = DEV_READ;
        disk->suspend_cnt = 0;
        disk->align_start_lba = lba - req_offset;
        disk->align_end_lba = (lba + num_lba + (blocks_in_sector - 1)) / blocks_in_sector * blocks_in_sector;
        sector_lba = disk->align_start_lba / blocks_in_sector;
        sector_num = (disk->align_end_lba - disk->align_start_lba) / blocks_in_sector;
        //y_printf("start %u end %u SecLba %u SecNum %u\n",
        //         disk->align_start_lba, disk->align_end_lba, sector_lba, sector_num);
        usb_init_cbw(device, USB_DIR_IN, READ_10, sector_num * sector_size);
        disk->cbw.bCBWLength = 0xA;

        sector_lba = cpu_to_be32(sector_lba);
        memcpy(disk->cbw.lba, &sector_lba, 4);

        disk->cbw.LengthH = HIBYTE(sector_num);
        disk->cbw.LengthL = LOBYTE(sector_num);
        //cbw
        ret = usb_bulk_only_send(device,
                                 udisk_ep.host_epout,
                                 txmaxp,
                                 udisk_ep.target_epout,
                                 (u8 *)&disk->cbw,
                                 sizeof(struct usb_scsi_cbw));

        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stor_read_big_block:%d %x", __LINE__, ret);
            goto __exit;
        }

        disk->remain_len = sector_num * sector_size;
    }
    //data
    while (req_offset) {
        //循环读取,直到读取到偏移量所在的数据为止
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    pBuf,
                                    512);
        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stor_read_big_block:%d %x", __LINE__, ret);
            goto __exit;
        }
        disk->remain_len -= 512;
        req_offset--;
    }

    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                pBuf,
                                num_lba * 512);
    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_read_big_block:%d %x", __LINE__, ret);
        goto __exit;
    }
    disk->remain_len -= num_lba * 512;
    disk->prev_lba = lba + num_lba - 1;

    if (!disk->remain_len) { //读完data,需要读csw
        //csw
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    (u8 *)&disk->csw,
                                    sizeof(struct usb_scsi_csw));

        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stor_read_big_block:%d %x", __LINE__, ret);
            goto __exit;
        } else if (ret != sizeof(struct usb_scsi_csw)) {
            ret = -DEV_ERR_UNKNOW;
            log_warn("_usb_stor_read_big_block:%d %x", __LINE__, ret);
            goto __exit;
        }
        disk->dev_status = DEV_OPEN;
    }

    return num_lba + remain_blocks;
__exit:
    if (disk->dev_status != DEV_CLOSE) {
        disk->dev_status = DEV_OPEN;
    }
    disk->prev_lba = 0;
    disk->remain_len = 0;
    disk->align_start_lba = 0;
    disk->align_end_lba = 0;
    usb_stor_force_reset(host_device2id(host_dev));
    log_warn("_usb_stor_read_big_block---%d %x", __LINE__, ret);
    return 0;
}
#else
static int _usb_stor_read_big_block(struct device *device, u32 sector_size, void *pBuf, u32 num_lba, u32 lba)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);
    int ret = 0;
    u8 blocks_in_sector =  sector_size / 512;
    u8 req_offset = lba % blocks_in_sector; //计算block数据偏移量
    u32 remain_blocks = 0;
    u32 sector_lba;
    /* u32 sector_num; */
    u8 send_cbw = 0;
    u32 current_blocks;
    u32 num_lba_2;
    u8 *read_ptr;

    u32 *p_align_start_lba;
    u32 *p_align_end_lba;
    u8 **p_udisk_cache_buf;

    //y_printf("lba %u numlba %u req_offset %u sector_size %u\n",
    //         lba, num_lba, req_offset, sector_size);

    if (disk->udisk_cache_buf == NULL) {
        disk->udisk_cache_buf = malloc(sector_size);
        if (disk->udisk_cache_buf == NULL) {
            log_warn("_usb_stor_read_big_block() %d no ram", __LINE__);
            return -DEV_ERR_INVALID_BUF;
        }
    }
    if (disk->udisk_cache_buf_for_lut == NULL) {
        disk->udisk_cache_buf_for_lut = malloc(sector_size);
        if (disk->udisk_cache_buf_for_lut == NULL) {
            log_warn("_usb_stor_read_big_block() %d no ram", __LINE__);
            return -DEV_ERR_INVALID_BUF;
        }
    }

    if ((lba >= disk->align_start_lba) &&
        (lba < disk->align_end_lba) &&
        (disk->align_start_lba < disk->align_end_lba)) {

        remain_blocks = min(disk->align_end_lba - lba, num_lba);
        //y_printf("remain %u\n", remain_blocks);
        memcpy(pBuf, disk->udisk_cache_buf + req_offset * 512, remain_blocks * 512);
        if (num_lba > remain_blocks) {
            pBuf = (u8 *)pBuf + remain_blocks * 512;
            lba += remain_blocks;
            num_lba -= remain_blocks;
            req_offset = 0;
            send_cbw = 1;
        } else {
            return remain_blocks;
        }
    } else if ((lba >= disk->align_start_lba_for_lut) &&
               (lba < disk->align_end_lba_for_lut) &&
               (disk->align_start_lba_for_lut < disk->align_end_lba_for_lut)) {

        remain_blocks = min(disk->align_end_lba_for_lut - lba, num_lba);
        //y_printf("lut remain %u\n", remain_blocks);
        memcpy(pBuf, disk->udisk_cache_buf_for_lut + req_offset * 512, remain_blocks * 512);
        if (num_lba > remain_blocks) {
            pBuf = (u8 *)pBuf + remain_blocks * 512;
            lba += remain_blocks;
            num_lba -= remain_blocks;
            req_offset = 0;
            send_cbw = 1;
        } else {
            return remain_blocks;
        }
    } else {
        send_cbw = 1;
    }

    if (send_cbw) {
        disk->dev_status = DEV_READ;
        num_lba_2 = num_lba;
        while (num_lba_2) {
            current_blocks = min(blocks_in_sector - req_offset, num_lba_2);
            if ((lba < disk->fs_fatbase[0]) ||
                (lba >= disk->fs_fatbase[0] && lba < disk->fs_database[0]) ||
                (lba >= disk->fs_fatbase[1] && lba < disk->fs_database[1]) ||
                (lba >= disk->fs_fatbase[2] && lba < disk->fs_database[2]) ||
                (lba >= disk->fs_fatbase[3] && lba < disk->fs_database[3])) {
                p_align_start_lba = &disk->align_start_lba_for_lut;
                p_align_end_lba = &disk->align_end_lba_for_lut;
                p_udisk_cache_buf = &disk->udisk_cache_buf_for_lut;
                //y_printf("use lut cache\n");
            } else {
                p_align_start_lba = &disk->align_start_lba;
                p_align_end_lba = &disk->align_end_lba;
                p_udisk_cache_buf = &disk->udisk_cache_buf;
                //y_printf("use data cache\n");
            }
            *p_align_start_lba = lba - req_offset;
            *p_align_end_lba = *p_align_start_lba + blocks_in_sector;
            sector_lba = *p_align_start_lba / blocks_in_sector;
            /* sector_num = 1; */

            //y_printf("start %u end %u SecLba %u cur %d\n",
            //         *p_align_start_lba, *p_align_end_lba, sector_lba, current_blocks);
            usb_init_cbw(device, USB_DIR_IN, READ_10, sector_size);
            disk->cbw.bCBWLength = 0xA;

            sector_lba = cpu_to_be32(sector_lba);
            memcpy(disk->cbw.lba, &sector_lba, 4);

            disk->cbw.LengthH = 0;
            disk->cbw.LengthL = 1;

            //cbw
            ret = usb_bulk_only_send(device,
                                     udisk_ep.host_epout,
                                     txmaxp,
                                     udisk_ep.target_epout,
                                     (u8 *)&disk->cbw,
                                     sizeof(struct usb_scsi_cbw));

            if (ret < DEV_ERR_NONE) {
                log_warn("_usb_stor_read_big_block:%d\n", __LINE__);
                goto __exit;
            }

            //如果地址对齐到大扇区，而且足够存放一个大扇区的数据，则直接读到
            //pBuf，否则先读到cache里面，再从cache读到pBuf
            if (req_offset == 0 && current_blocks == blocks_in_sector) {
                read_ptr = pBuf;
            } else {
                read_ptr = *p_udisk_cache_buf;
            }

            ret = usb_bulk_only_receive(device,
                                        udisk_ep.host_epin,
                                        rxmaxp,
                                        udisk_ep.target_epin,
                                        read_ptr,
                                        sector_size);
            if (ret < DEV_ERR_NONE) {
                log_warn("_usb_stor_read_big_block:%d\n", __LINE__);
                goto __exit;
            }
            //printf_buf(read_ptr, sector_size);

            if (read_ptr == pBuf) {
                //如果是最后一包，要将读出来的数据拷贝到cache
                if (num_lba_2 == current_blocks) {
                    memcpy(*p_udisk_cache_buf, pBuf, sector_size);
                }
            } else {
                memcpy(pBuf, *p_udisk_cache_buf + req_offset * 512, current_blocks * 512);
            }

            //csw
            ret = usb_bulk_only_receive(device,
                                        udisk_ep.host_epin,
                                        rxmaxp,
                                        udisk_ep.target_epin,
                                        (u8 *)&disk->csw,
                                        sizeof(struct usb_scsi_csw));

            if (ret < DEV_ERR_NONE) {
                log_warn("_usb_stor_read_big_block:%d\n", __LINE__);
                goto __exit;
            } else if (ret != sizeof(struct usb_scsi_csw)) {
                ret = -DEV_ERR_UNKNOW;
                log_warn("_usb_stor_read_big_block:%d\n", __LINE__);
                goto __exit;
            }

            pBuf += current_blocks * 512;
            lba += current_blocks;
            num_lba_2 -= current_blocks;
            req_offset = lba % blocks_in_sector;
        }
        disk->dev_status = DEV_OPEN;
    }
    return num_lba + remain_blocks;

__exit:
    if (disk->dev_status != DEV_CLOSE) {
        disk->dev_status = DEV_OPEN;
    }
    disk->align_start_lba = 0;
    disk->align_end_lba = 0;
    disk->align_start_lba_for_lut = 0;
    disk->align_end_lba_for_lut = 0;
    usb_stor_force_reset(host_device2id(host_dev));
    log_warn("_usb_stor_read_big_block---%d", __LINE__);
    return ret;
}
#endif

int _usb_stor_async_wait_sem(struct usb_host_device *host_dev)
{
    int ret = 0;
#if UDISK_READ_512_ASYNC_ENABLE
    if (get_async_mode() == BULK_ASYNC_MODE_SEM_PEND) {
        set_async_mode(BULK_ASYNC_MODE_EXIT);
        ret = usb_sem_pend(host_dev, 100);
        if (ret) {
            log_warn("usb async ret timeout %d", ret);
            return -DEV_ERR_TIMEOUT;
        }
    }
#endif
    return ret;
}
#if UDISK_READ_BIGBLOCK_ASYNC_ENABLE
static int _usb_stro_read_async(struct device *device, void *pBuf, u32 num_lba, u32 lba)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);

    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);
    int ret = 0;
    u8 read_block_num = UDISK_READ_ASYNC_BLOCK_NUM;
    u32 rx_len = num_lba * 512;  //filesystem uses the fixed BLOCK_SIZE
    /* r_printf("read lba : %d %d\n",lba,disk->remain_len); */
    if ((lba != disk->async_prev_lba + 1)  || disk->remain_len == 0) {
        //这里要确保上次cbw 请求的数据读取完毕
        //data
        while (disk->remain_len) {
            ret = usb_bulk_only_receive(device,
                                        udisk_ep.host_epin,
                                        rxmaxp,
                                        udisk_ep.target_epin,
                                        NULL,
                                        rx_len);
            disk->remain_len -= rx_len;
            if (ret < DEV_ERR_NONE) {
                log_warn("_usb_stro_read_async:%d\n", __LINE__);
                disk->remain_len = 0; //data 接收错误直接发csw
            }
            if (disk->remain_len == 0) {
                //csw
                ret = usb_bulk_only_receive(device,
                                            udisk_ep.host_epin,
                                            rxmaxp,
                                            udisk_ep.target_epin,
                                            (u8 *)&disk->csw,
                                            sizeof(struct usb_scsi_csw));
                if (ret < DEV_ERR_NONE) {
                    log_warn("_usb_stro_read_async:%d\n", __LINE__);
                } else if (ret != sizeof(struct usb_scsi_csw)) {
                    ret = -DEV_ERR_UNKNOW;
                    log_warn("_usb_stro_read_async:%d\n", __LINE__);
                }
                break;
            }
        }
        _usb_stro_read_cbw_request(device, read_block_num, lba); //cbw
        disk->remain_len = read_block_num * 512;
        //data
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    pBuf,
                                    rx_len);
        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stro_read_async:%d\n", __LINE__);
            goto __exit;
        }
        disk->remain_len -= rx_len;
    } else {
        //地址连续,直接读取预读的数据
        //data
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    pBuf,
                                    rx_len);
        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stro_read_async:%d\n", __LINE__);
            goto __exit;
        }
        disk->remain_len -= rx_len;
        if (disk->remain_len == 0) {
            //预读数据读完，发csw
            //csw
            ret = usb_bulk_only_receive(device,
                                        udisk_ep.host_epin,
                                        rxmaxp,
                                        udisk_ep.target_epin,
                                        (u8 *)&disk->csw,
                                        sizeof(struct usb_scsi_csw));
            if (ret < DEV_ERR_NONE) {
                log_warn("_usb_stro_read_async:%d\n", __LINE__);
                goto __exit;
            } else if (ret != sizeof(struct usb_scsi_csw)) {
                ret = -DEV_ERR_UNKNOW;
                log_warn("_usb_stro_read_async:%d\n", __LINE__);
                goto __exit;
            }
        }
    }
    disk->async_prev_lba = lba;

    disk->dev_status = DEV_OPEN;
    return num_lba;
__exit:
    if (disk->dev_status != DEV_CLOSE) {
        disk->dev_status = DEV_OPEN;
    }
    log_warn("_usb_stro_read_async---%d", __LINE__);
    return 0;
}
#endif
#if UDISK_READ_512_ASYNC_ENABLE
static int _usb_stro_read_async(struct device *device, void *pBuf, u32 num_lba, u32 lba)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);

    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);
    int ret = 0;
    u32 rx_len = num_lba * 512;  //filesystem uses the fixed BLOCK_SIZE
    u8 read_block_num = UDISK_READ_ASYNC_BLOCK_NUM;
    /* r_printf("lba : %d %d\n",lba,disk->remain_len); */
    if (_usb_stor_async_wait_sem(host_dev)) {
        goto __exit;
    }

    if ((lba != disk->async_prev_lba + 1)) {
        if (disk->remain_len == 0) {
            if (disk->need_send_csw) {
                //已取完data,需要发csw
                ret = _usb_stro_read_csw(device);
                if (ret < DEV_ERR_NONE) {
                    log_warn("_usb_stro_read_async:%d %d\n", __LINE__, ret);
                    goto __exit;
                }
                disk->need_send_csw = 0;
            }
        }
        //这里要确保上次cbw 请求的数据读取完毕
        //data
        while (disk->remain_len) {
            ret = usb_bulk_only_receive(device,
                                        udisk_ep.host_epin,
                                        rxmaxp,
                                        udisk_ep.target_epin,
                                        NULL,
                                        rx_len);
            disk->remain_len -= rx_len;
            if (ret != rx_len) {
                log_warn("_usb_stro_read_async:%d %d\n", __LINE__, ret);
                disk->remain_len = 0; //data 接收错误直接发csw
                goto __exit;
            }
            if (disk->remain_len == 0) {
                //csw
                ret = usb_bulk_only_receive(device,
                                            udisk_ep.host_epin,
                                            rxmaxp,
                                            udisk_ep.target_epin,
                                            (u8 *)&disk->csw,
                                            sizeof(struct usb_scsi_csw));
                if (ret != sizeof(struct usb_scsi_csw)) {
                    ret = -DEV_ERR_UNKNOW;
                    log_warn("_usb_stro_read_async:%d\n", __LINE__);
                    goto __exit;
                }
                break;
            }
        }
        ret = _usb_stro_read_cbw_request(device, read_block_num, lba); //cbw
        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stro_read_async:%d\n", __LINE__);
            goto __exit;
        }
        disk->remain_len = read_block_num * 512;
        //data
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    pBuf,
                                    rx_len);
        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stro_read_async:%d\n", __LINE__);
            goto __exit;
        }
        disk->remain_len -= rx_len;
        if (disk->remain_len == 0) {
            ret = _usb_stro_read_csw(device);
            if (ret != sizeof(struct usb_scsi_csw)) {
                ret = -DEV_ERR_UNKNOW;
                log_warn("_usb_stro_read_async:%d\n", __LINE__);
                goto __exit;
            }
        }
    } else {
        memcpy(pBuf, disk->udisk_512_buf, rx_len);
        if (disk->remain_len == 0) {
            ret = _usb_stro_read_csw(device);
            if (ret != sizeof(struct usb_scsi_csw)) {
                ret = -DEV_ERR_UNKNOW;
                log_warn("_usb_stro_read_async:%d\n", __LINE__);
                goto __exit;
            }
        }
    }
    disk->async_prev_lba = lba;
    //异步预读
    if (disk->remain_len == 0) {
        ret = _usb_stro_read_cbw_request(device, read_block_num, lba + 1); //cbw
        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stro_read_async:%d\n", __LINE__);
            goto __exit;
        }
        disk->remain_len = read_block_num * 512;
    }
    //data
    ret = usb_bulk_receive_async_no_wait(device,
                                         udisk_ep.host_epin,
                                         rxmaxp,
                                         udisk_ep.target_epin,
                                         disk->udisk_512_buf,
                                         rx_len);
    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stro_read_async:%d\n", __LINE__);
        goto __exit;
    }
    disk->remain_len -= rx_len;
    if (disk->remain_len == 0) {
        //data请求完,等待发送csw
        disk->need_send_csw = 1;
    }

    disk->dev_status = DEV_OPEN;
    return num_lba;
__exit:
    if (disk->dev_status != DEV_CLOSE) {
        disk->dev_status = DEV_OPEN;
    }
    log_warn("_usb_stro_read_async---%d", __LINE__);
    return 0;
}
#endif

//****************************youning***********************************----->
#if UDISK_READ_AHEAD_ENABLE

static int _usb_stor_read_ahead_cbw(struct device *device, void *pBuf, u32 num_lba, u32 lba)
{
    //log_info("func:_usb_stor_read_ahead_cbw,line:%d\n", __LINE__);

    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const u32 curlun = usb_stor_get_curlun(disk);
    u8 read_block_num = UDISK_READ_AHEAD_BLOCK_NUM; //需要预读扇区数量
    if (lba + read_block_num - 1 >= disk->capacity[curlun].block_num) {
        read_block_num = disk->capacity[curlun].block_num - lba;
        log_info("usb_read_ahead over capacity!!!%d,%d,%d\n", read_block_num, disk->capacity[curlun].block_num - 1, lba);
    }
    disk->remain_len = read_block_num * 512;
    int ret = 0;
    ret = _usb_stro_read_cbw_request(device, read_block_num, lba); //cbw
    check_usb_read_ahead(ret);

    return 0;

__exit:
    return ret;
}

static int _usb_stor_read_ahead_data(struct device *device, void *pBuf, u32 num_lba, u32 lba)
{
    //log_info("func:_usb_stor_read_ahead_data,line:%d\n", __LINE__);

    if (num_lba == 0) {
        return 0;
    }
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);

    u32 rx_len = num_lba * 512;
    int ret;

    if (disk->remain_len != 0) {
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    pBuf,
                                    rx_len);
        check_usb_read_ahead(ret);

        disk->remain_len -= rx_len;
        disk->udisk_read_ahead_lba_last = lba + num_lba - 1;
    }

    if (disk->remain_len == 0) {
        ret = _usb_stro_read_csw(device);
        check_usb_read_ahead(ret);
    }

    return 0;

__exit:
    return ret;
}

static int _usb_stor_read_ahead(struct device *device, void *pBuf, u32 num_lba, u32 lba)
{
    //log_info("func:_usb_stor_read_ahead,line:%d\n", __LINE__);

    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);

    int ret = 0;
    if ((lba != disk->udisk_read_ahead_lba_last + 1) || disk->remain_len == 0) {
        ret = _usb_stor_read_ahead_data(device, NULL, disk->remain_len / 512, lba); //预读中止，把上一次的剩下的读完
        check_usb_read_ahead(ret);

        ret = _usb_stor_read_ahead_cbw(device, pBuf, num_lba, lba);
        check_usb_read_ahead(ret);

        ret = _usb_stor_read_ahead_data(device, pBuf, num_lba, lba);
        check_usb_read_ahead(ret);
    } else {
        ret = _usb_stor_read_ahead_data(device, pBuf, num_lba, lba);
        check_usb_read_ahead(ret);
    }

    return num_lba; //read success
__exit:
    return 0;   //read error
}

#endif
//****************************youning***********************************<-----

/**
 * @brief usb_stor_read 从U盘的lba扇区读取num_lba个扇区
 *
 * @param device 设备句柄
 * @param pBuf 读buffer缓冲区，芯片所有memory都可以
 * @param lba 需要读取的扇区地址
 * @param num_lba 需要读取的扇区数量
 *
 * @return 负数表示失败
 * 			大于0的表示读取的字节数(Byte)
 */
static int _usb_stor_read(struct device *device, void *pBuf, u32 num_lba, u32 lba)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);

    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);
    const u32 curlun = usb_stor_get_curlun(disk);

    u8 read_retry = 0;
    int ret;
    /* u32 rx_len = num_lba * disk->capacity[curlun].block_size; */
    u32 rx_len = num_lba * 512;  //filesystem uses the fixed BLOCK_SIZE

    if (disk->capacity[curlun].block_size > 512) {
        // 扇区大于512Byte
        return _usb_stor_read_big_block(device, disk->capacity[curlun].block_size, pBuf, num_lba, lba);
    }

    if (lba + num_lba - 1 >= disk->capacity[curlun].block_num) {
        return -DEV_ERR_OVER_CAPACITY;
    }
#if (UDISK_READ_BIGBLOCK_ASYNC_ENABLE || UDISK_READ_512_ASYNC_ENABLE)
    if (disk->async_en) {
        return _usb_stro_read_async(device, pBuf, num_lba, lba);
    }
#endif

#if UDISK_READ_AHEAD_ENABLE

    if (disk->udisk_read_ahead_en) {
        ;
        return _usb_stor_read_ahead(device, pBuf, num_lba, lba);
    }
#endif

    ret = _usb_stro_read_cbw_request(device, num_lba, lba);
    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_read:%d %x", __LINE__, ret);
        goto __exit;
    }

    //data
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                pBuf,
                                rx_len);
    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_read:%d %x", __LINE__, ret);
        goto __exit;
    }

    //csw
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                (u8 *)&disk->csw,
                                sizeof(struct usb_scsi_csw));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_read:%d %x", __LINE__, ret);
        goto __exit;
    } else if (ret != sizeof(struct usb_scsi_csw)) {
        ret = -DEV_ERR_UNKNOW;
        log_warn("_usb_stor_read:%d %x", __LINE__, ret);
        goto __exit;
    }

    disk->dev_status = DEV_OPEN;
    return num_lba;

__exit:
    if (disk->dev_status != DEV_CLOSE) {
        disk->dev_status = DEV_OPEN;
    }
    log_warn("_usb_stor_read---%d %x", __LINE__, ret);
    return 0;
}
static int usb_stor_read(struct device *device, void *pBuf, u32 num_lba, u32 lba)
{
    int ret;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    ret = usb_stor_check_status(host_dev);
    if (ret) {
        if (ret == -DEV_ERR_OFFLINE) {
            usb_stor_notify_offline_once(host_dev);
        }
        return ret;
    }
    ret = usb_h_mutex_pend(host_dev);
    if (ret) {
        /*
         * 没拿到锁就绝对不能碰设备: 拔盘时pend返回-DEV_ERR_OFFLINE,
         * 超时返回-OS_TIMEOUT。继续往下会在没有互斥保护的情况下访问
         * 已经拆掉的传输层, 并且post一把自己没持有的锁。
         */
        log_warn("usb_h_mutex_pend fail %d, %d", ret, __LINE__);
        if (ret == -DEV_ERR_OFFLINE) {
            usb_stor_notify_offline_once(host_dev);
        }
        return ret;
    }
    usb_host_clock_lock();
    ret = _usb_stor_read(device, pBuf, num_lba, lba);
    usb_h_mutex_post(host_dev);
    return ret;
}

/**
 * @brief usb_stor_write 写数据到U盘
 *
 * @param device
 * @param pBuf 数据buffer
 * @param lba   需要写入的扇区地址
 * @param num_lba 需要写入的扇区数量
 *
 * @return 负数表示写入失败
 * 		正数为写入的字节数 (Byte)
 */
static int _usb_stor_write(struct device *device, void *pBuf,  u32 num_lba, u32 lba)
{
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);
    u32 ret;

    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);
    const u32 curlun = usb_stor_get_curlun(disk);

    if (lba + num_lba - 1 >= disk->capacity[curlun].block_num) {
        log_error("block_num:%d lba: %d num_lba: %d", disk->capacity[curlun].block_num, lba, num_lba);
        return -DEV_ERR_OVER_CAPACITY;
    }

    if (disk->capacity[curlun].block_size > 512) {
        log_warn(" _usb_stor_write disk bolock size %d not support write", disk->capacity[curlun].block_size);
        return -DEV_ERR_NO_WRITE;
    }

    if (disk->read_only) {
        log_warn("_usb_stor_write %d", __LINE__);
        return -DEV_ERR_NO_WRITE;
    }

    /* u32 tx_len = num_lba * disk->capacity[curlun].block_size; */
    u32 tx_len = num_lba * 512;  //filesystem uses the fixed BLOCK_SIZE

#if (UDISK_READ_BIGBLOCK_ASYNC_ENABLE || UDISK_READ_512_ASYNC_ENABLE)
    /* r_printf("write lba : %d %d txlen:%d\n",lba,disk->remain_len,tx_len); */
    /* 确保预读read剩余的包读完，才开始写 */
    _usb_stor_async_wait_sem(host_dev);
    while (disk->remain_len) {
        ret = usb_bulk_only_receive(device,
                                    udisk_ep.host_epin,
                                    rxmaxp,
                                    udisk_ep.target_epin,
                                    NULL,
                                    tx_len);
        if (ret < DEV_ERR_NONE) {
            log_warn("_usb_stor_write:%d\n", __LINE__);
            goto __exit;
        }
        disk->remain_len -= tx_len;
        disk->need_send_csw = 1;
    }
    if (disk->remain_len == 0) {
        //csw
        if (disk->need_send_csw) {
            ret = _usb_stro_read_csw(device);
            if (ret < DEV_ERR_NONE) {
                log_warn("_usb_stor_write:%d\n", __LINE__);
                goto __exit;
            } else if (ret != sizeof(struct usb_scsi_csw)) {
                ret = -DEV_ERR_UNKNOW;
                log_warn("_usb_stor_write:%d\n", __LINE__);
                goto __exit;
            }
        }
        disk->need_send_csw = 0;
        disk->async_prev_lba = 0;
    }
#endif

#if UDISK_READ_AHEAD_ENABLE

    if (disk->remain_len) {
        _usb_stor_read_ahead_data(device, NULL, disk->remain_len / 512, disk->udisk_read_ahead_lba_last + 1); //预读中止，把上一次的剩下的读完
        disk->udisk_read_ahead_lba_last = -1;
    }

#endif

    disk->dev_status = DEV_WRITE;
    disk->suspend_cnt = 0;
    usb_init_cbw(device, USB_DIR_OUT, WRITE_10, tx_len);

    disk->cbw.bCBWLength = 0xA;

    lba = cpu_to_be32(lba);
    memcpy(disk->cbw.lba, &lba, sizeof(lba));

    disk->cbw.LengthH = HIBYTE(num_lba);
    disk->cbw.LengthL = LOBYTE(num_lba);

    //cbw
    ret = usb_bulk_only_send(device,
                             udisk_ep.host_epout,
                             txmaxp,
                             udisk_ep.target_epout,
                             (u8 *)&disk->cbw,
                             sizeof(struct usb_scsi_cbw));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_write:%d\n", __LINE__);
        goto __exit;
    }

    //data
    ret = usb_bulk_only_send(device,
                             udisk_ep.host_epout,
                             txmaxp,
                             udisk_ep.target_epout,
                             pBuf,
                             tx_len);

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_write:%d\n", __LINE__);
        goto __exit;
    }

    //csw
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                (u8 *)&disk->csw,
                                sizeof(struct usb_scsi_csw));

    if (ret < DEV_ERR_NONE) {
        log_warn("_usb_stor_write:%d\n", __LINE__);
        goto __exit;
    } else if (ret != sizeof(struct usb_scsi_csw)) {
        ret = -DEV_ERR_UNKNOW;
        goto __exit;
    }

    if (disk->csw.bCSWStatus) {
        ret = usb_stor_request_sense(device);
        if (ret) {
            ret = -DEV_ERR_OFFLINE;
        }

        if (ret == -DEV_ERR_OFFLINE) {
            log_warn("_usb_stor_write:%d\n", __LINE__);
            goto __exit;
        }
        log_warn("usb_stor_sense =%x", disk->sense.SenseKey);
        return 0;
    }

    disk->dev_status = DEV_OPEN;
    return  num_lba;//DEV_ERR_NONE;

__exit:
    if (disk->dev_status != DEV_CLOSE) {
        disk->dev_status = DEV_OPEN;
    }
    log_warn("_usb_stor_write---%d\n", __LINE__);
    /* usb_stor_force_reset(usb_id); */
    return 0;
}
static int usb_stor_write(struct device *device, void *pBuf,  u32 num_lba, u32 lba)
{
    int ret;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    ret = usb_stor_check_status(host_dev);
    if (ret) {
        if (ret == -DEV_ERR_OFFLINE) {
            usb_stor_notify_offline_once(host_dev);
        }
        return ret;
    }
    ret = usb_h_mutex_pend(host_dev);
    if (ret) {
        /*
         * 没拿到锁就绝对不能碰设备: 拔盘时pend返回-DEV_ERR_OFFLINE,
         * 超时返回-OS_TIMEOUT。继续往下会在没有互斥保护的情况下访问
         * 已经拆掉的传输层, 并且post一把自己没持有的锁。
         */
        log_warn("usb_h_mutex_pend fail %d, %d", ret, __LINE__);
        if (ret == -DEV_ERR_OFFLINE) {
            usb_stor_notify_offline_once(host_dev);
        }
        return ret;
    }
    usb_host_clock_lock();
    ret = _usb_stor_write(device, pBuf, num_lba, lba);
    usb_h_mutex_post(host_dev);
    return ret;
}
#if ENABLE_DISK_HOTPLUG
static void usb_stor_tick_handle(void *arg)
{
    struct device *device = (struct device *)arg;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);//(device);
    const usb_dev usb_id = host_device2id(host_dev);

    int ret;

    r_printf("A");
    if (disk == NULL) {
        return;
    }
    r_printf("B");
    if (disk->dev_status == DEV_OPEN) {
        r_printf("C");
        ret = usb_stor_read_capacity(device);
        r_printf("D");
    }

#if 0
#if 1
    disk->suspend_cnt++;
    if ((disk->suspend_cnt > 6) && (disk->dev_status == DEV_OPEN)) {
        usb_h_entry_suspend(usb_id);
        disk->suspend_cnt = 0;
        disk->dev_status = DEV_SUSPEND;
    }
#else
    ret = usb_stor_test_unit_ready(device);
    if (ret < DEV_ERR_NONE) {
        return ;
    }
    if (disk->csw.bCSWStatus) {
        usb_stor_request_sense(device);
        /* puts("request sense\n"); */
        /* put_buf((u8 *)&disk->sense, sizeof(disk->sense)); */
        if ((disk->sense.SenseKey & 0x0f) == NOT_READY) {
            if (disk->sense.ASC == 0x3a && disk->sense.ASCQ == 0x00) {
                disk->media_sta_cur = 0;
            }
        } else if ((disk->sense.SenseKey & 0x0f) == UNIT_ATTENTION) {
            if (disk->sense.ASC == 0x28 && disk->sense.ASCQ == 0x00) {
                disk->media_sta_cur = 1;
            }
        }
    } else {
        disk->media_sta_cur = 1;
    }

    if (disk->media_sta_cur != disk->media_sta_prev) {
        if (disk->media_sta_cur) {
            log_info("udisk media insert");
            usb_stor_read_capacity(device);
            usb_stor_mode_sense6(device);
        } else {
            log_info("udisk media eject");
        }
    }
    disk->media_sta_prev = disk->media_sta_cur;
#endif
#endif
}
#endif

static int usb_stor_start_stop_unit(struct device *device, u8 start)
{
    int ret;

    //cppcheck-suppress unreadVariable
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);

    const u32 txmaxp = usb_stor_txmaxp(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);

    /* 初始化 CBW */
    usb_init_cbw(device, 0, START_STOP, 0);
    disk->cbw.bCBWLength = 6;

    /*
     * CDB 填充（6 bytes）
     */
    disk->cbw.lun      = 0x00;        /* CDB[1]，一般填 0 */
    disk->cbw.lba[0]   = 0x00;        /* CDB[2] */
    disk->cbw.lba[1]   = 0x00;        /* CDB[3] */
    disk->cbw.lba[2]   = 0x00;
    disk->cbw.lba[3]   = 0x00;
    disk->cbw.Reserved = 0x00;        /* CDB[3] / padding */

    /* CDB[4]: Start / LoEj */
    if (start) {
        disk->cbw.lba[2] = 0x01;     /* Start = 1 */
    } else {
        disk->cbw.lba[2] = 0x00;     /* Stop */
    }

    disk->cbw.LengthL = 0x00;         /* Control */
    disk->cbw.XLength = 0x00;

    /* ----------------- 发送 CBW ----------------- */
    ret = usb_bulk_only_send(device,
                             udisk_ep.host_epout,
                             txmaxp,
                             udisk_ep.target_epout,
                             (u8 *)&disk->cbw,
                             sizeof(struct usb_scsi_cbw));
    if (ret < DEV_ERR_NONE) {
        return ret;
    }

    /* ----------------- 接收 CSW ----------------- */
    ret = usb_bulk_only_receive(device,
                                udisk_ep.host_epin,
                                rxmaxp,
                                udisk_ep.target_epin,
                                (u8 *)&disk->csw,
                                sizeof(struct usb_scsi_csw));
    if (ret != sizeof(struct usb_scsi_csw)) {
        return -DEV_ERR_UNKNOW;
    }

    return DEV_ERR_NONE;
}

typedef enum {
    ST_INQUIRY = 0,
    ST_TEST_UNIT_READY,
    ST_READ_CAPACITY,
    ST_REQUEST_SENSE,
    ST_ABORT,       //init中途放弃：必须走末尾统一复位，不能直接return
    ST_DONE = 0xff
} stor_state_t;
static int handle_sense(struct device *device, struct mass_storage *disk)
{
    int ret = usb_stor_request_sense(device);
    if (ret < 0) {
        return ret;
    }

    if ((disk->sense.SenseKey & 0x0f) != NO_SENSE) {
        if (disk->sense.SenseKey == NOT_READY) {
            usb_stor_start_stop_unit(device, 1);
            os_time_dly(20);
        }
    }

    return ret;
}
void change_lun(struct device *device, struct mass_storage *disk)
{
    u32 lun = disk->curlun;
    disk->curlun++;
    if (disk->curlun > disk->lun) {
        disk->curlun = 0;
    }
    if (lun != disk->curlun) {
        log_info("change lun %d ---> %d", lun, disk->curlun);
    }

}
/**
 * @brief usb_stor_init
 *
 * @param device
 *
 * @return
 */
int usb_stor_init(struct device *device)
{
    int ret = DEV_ERR_NONE;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);

    log_info("usb_stor_init() disk = %x", disk);

    if (!host_dev_status(host_dev)) {
        return -DEV_ERR_OFFLINE;
    }
    if (!disk) {
        log_error("%s not enough memory");
        return -DEV_ERR_OUTOFMEMORY;
    }
    if (disk->init_done) {
        return DEV_ERR_NONE;
    }

    /* 新的一次挂载会话, 复位"已上报离线"标志 */
    disk->offline_notified = 0;
    disk->dev_status = DEV_INIT;

    u8 lun = 0;
    ret = get_msd_max_lun(host_dev, &lun);
    if (ret != DEV_ERR_NONE) {
        /* disk->dev_status = DEV_IDLE; */
        /* usb_stor_force_reset(usb_id); */
        log_error("ret = %d\n", ret);
        /* return ret; */
    }
    /* os_time_dly(10); */

    disk->lun = lun;

    disk->sense.SenseKey = NO_SENSE;

    stor_state_t state = ST_INQUIRY;

    for (int retry = 15; retry > 0 && state != ST_DONE; retry--) {

        lun = disk->curlun;

        if (usb_otg_online(usb_id) != OTG_STATE_HOST_MODE) {
            log_warn("otg disconnect %d", __LINE__);
            ret = -DEV_ERR_OFFLINE;
            state = ST_ABORT;
            break;
        }

        if (resource_multiplex_is_registered(IO_PORT_DM) && resource_multiplex_has_requester_waiting(IO_PORT_DM, (u32)host_dev)) {
            log_warn("otg disconnect %d, IO be occupyed", __LINE__);
            ret = -DEV_ERR_OFFLINE;
            state = ST_ABORT;
            break;
        }

        switch (state) {

        case ST_INQUIRY:
            log_info("--- inquiry disk[%d] ---", lun);
            ret = usb_stor_inquiry(device);
            if (ret < DEV_ERR_NONE) {
                os_time_dly(50);
                break;
            }
            state = ST_TEST_UNIT_READY;
            break;

        case ST_TEST_UNIT_READY:
            log_info("--- test unit ready disk[%d] ---", lun);
            ret = usb_stor_test_unit_ready(device);

            if (ret < DEV_ERR_NONE) {
                os_time_dly(50);
                break;
            }

            if (disk->csw.bCSWStatus && disk->sense.SenseKey != NO_SENSE) {
                disk->sense.SenseKey = NO_SENSE;
                state = ST_TEST_UNIT_READY;
                change_lun(device, disk);
                break;
            }
            if (disk->csw.bCSWStatus) {
                state = ST_REQUEST_SENSE;
                break;
            }

            disk->sense.SenseKey = NO_SENSE;
            state = ST_READ_CAPACITY;
            break;

        case ST_READ_CAPACITY:
            log_info("--- read capacity disk[%d] ---", lun);
            ret = usb_stor_read_capacity(device);

            if (ret < DEV_ERR_NONE) {
                os_time_dly(50);
                break;
            }

            if (disk->csw.bCSWStatus) {
                state = ST_REQUEST_SENSE;
                break;
            }

            log_info("udisk mount succ disk[%d] ", lun);
            state = ST_DONE;

            break;

        case ST_REQUEST_SENSE:
            log_info("--- read sense disk[%d] ---", lun);
            ret = handle_sense(device, disk);
            state = ST_TEST_UNIT_READY;
            os_time_dly(50);
            break;


        case ST_DONE:
        case ST_ABORT:
            /* ST_ABORT只会由上面的offline判断置位并立即break，走到这里只是兜底 */
            break;
        }

        if (ret == -DEV_ERR_OFFLINE) {
            log_warn("disk offline");
            break;
        }
    }


    if (state != ST_DONE) {
        disk->dev_status = DEV_IDLE;
        log_warn("unit not ready, sense key %x, state %d\n", disk->sense.SenseKey, state);
        if (ret >= DEV_ERR_NONE) {
            /* ST_ABORT时保留 -DEV_ERR_OFFLINE，不被覆盖 */
            ret = -DEV_ERR_NOT_READY;
        }
        disk->init_done = 0;
    } else {
#if ENABLE_DISK_HOTPLUG
        disk->media_sta_cur = 1;
        disk->media_sta_prev = 1;
        /* disk->test_unit_ready_tick = sys_timer_add(device,usb_stor_tick_handle,1000); */
#endif
        disk->init_done = 1;
    }
    return ret;
}

/**
 * @brief usb_stor_ioctrl
 *
 * @param device
 * @param cmd 支持下面的命令
 * 			|命令|功能|
 * 			|---|---|
 * 			|IOCTL_GET_ID|U盘位于总线的地址0表示不在线|
 * 			|IOCTL_GET_BLOCK_SIZE|获取扇区大小|
 * 			|IOCTL_GET_CAPACITY|获取磁盘容量|
 * 			|IOCTL_GET_MAX_LUN|获取最大磁盘数量<最大支持两个磁盘>|
 * 			|IOCTL_GET_CUR_LUN|获取当前的磁盘号|
 * 			|IOCTL_SET_CUR_LUN|设置当前的磁盘号|
 * @param arg
 *
 * @return 0----成功
 * 		  其他值---失败-
 */
static int usb_stor_ioctrl(struct device *device, u32 cmd, u32 arg)
{
    int ret = DEV_ERR_NONE;
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);
    u32 devnum = host_dev->private_data.devnum;
    u32 curlun = usb_stor_get_curlun(disk);
    const u32 rxmaxp = usb_stor_rxmaxp(disk);

    if (disk == NULL) {
        return -ENOTTY;
    }

    switch (cmd) {
    case IOCTL_GET_ID:
        *(u32 *)arg = devnum;
        break;

    case IOCTL_GET_BLOCK_SIZE:
        *(u32 *)arg = disk->capacity[curlun].block_size;
        break;

    case IOCTL_GET_BLOCK_NUMBER:
        *(u32 *)arg = disk->capacity[curlun].block_num;
        break;

    case IOCTL_GET_CAPACITY:
        *(u32 *)arg = disk->capacity[curlun].block_num;
        break;

    case IOCTL_GET_MAX_LUN:
        *(u32 *)arg = disk->lun;
        break;

    case IOCTL_GET_CUR_LUN:
        *(u32 *)arg = curlun;
        break;

    case IOCTL_SET_CUR_LUN:
        if (arg > disk->lun) {
            return -EINVAL;
        }
        usb_stor_set_curlun(disk, arg);
        ret = usb_stor_read_capacity(device);
        if (ret < 0) {
            log_warn("usb disk unit%d is not ready", curlun);
            return -EFAULT;
        } else if (disk->csw.bCSWStatus) {
            usb_stor_request_sense(device);
            if (disk->sense.SenseKey != NO_SENSE) {
                log_warn("usb disk unit%d is not ready", curlun);
            }
            return -EFAULT;
        }
        /* usb_stor_mode_sense6(device); */
        break;

    case IOCTL_CHECK_WRITE_PROTECT:
        if (disk->read_only) {
            *(u32 *)arg = 1;
        } else {
            *(u32 *)arg = 0;
        }
        break;

    case IOCTL_GET_STATUS:
#if ENABLE_DISK_HOTPLUG
        if (disk->media_sta_cur) {
#else
        if (1) {
#endif
            log_info("usb disk unit%d is online", curlun);
            *(u32 *)arg = 1;
        } else {
            log_info("usb disk unit%d is offline", curlun);
            *(u32 *)arg = 0;
        }
        break;

    case IOCTL_SET_FORCE_RESET:
        ret = usb_stor_force_reset(usb_id);
        break;
    case IOCTL_SET_ASYNC_MODE:
        log_info(">> UDISK IOCTL_SET_ASYNC_MODE %d\n", arg);
        usb_host_clock_lock();
#if (UDISK_READ_BIGBLOCK_ASYNC_ENABLE || UDISK_READ_512_ASYNC_ENABLE)
        ret = usb_h_mutex_pend(host_dev);
        _usb_stor_async_wait_sem(host_dev);
        if (arg == 0) {
            if (disk->remain_len == 0) {
                if (disk->need_send_csw) {
                    //已取完data,需要发csw
                    ret = _usb_stro_read_csw(device);
                    if (ret < DEV_ERR_NONE) {
                        log_warn("usb_stor_ioctrl:%d ret:%d\n", __LINE__, ret);
                    } else if (ret != sizeof(struct usb_scsi_csw)) {
                        ret = -DEV_ERR_UNKNOW;
                        log_warn("usb_stor_ioctrl:%d\n", __LINE__);
                    }
                    disk->need_send_csw = 0;
                }
            }
            //这里要确保上次cbw 请求的数据读取完毕
            //data
            while (disk->remain_len) {
                ret = usb_bulk_only_receive(device,
                                            udisk_ep.host_epin,
                                            rxmaxp,
                                            udisk_ep.target_epin,
                                            NULL,
                                            512);
                disk->remain_len -= 512;
                if (ret < DEV_ERR_NONE) {
                    log_warn("usb_stor_ioctrl:%d\n", __LINE__);
                    disk->remain_len = 0; //data 接收错误直接发csw
                }
                if (disk->remain_len == 0) {
                    //csw
                    ret = usb_bulk_only_receive(device,
                                                udisk_ep.host_epin,
                                                rxmaxp,
                                                udisk_ep.target_epin,
                                                (u8 *)&disk->csw,
                                                sizeof(struct usb_scsi_csw));
                    if (ret < DEV_ERR_NONE) {
                        log_warn("usb_stor_ioctrl:%d\n", __LINE__);
                    } else if (ret != sizeof(struct usb_scsi_csw)) {
                        ret = -DEV_ERR_UNKNOW;
                        log_warn("usb_stor_ioctrl:%d\n", __LINE__);
                    }
                    break;
                }
            }
        }
        disk->async_en = arg;
        disk->async_prev_lba = MASS_LBA_INIT;
        disk->need_send_csw = 0;
        set_async_mode(BULK_ASYNC_MODE_EXIT);
        if (ret == 0) {
            usb_h_mutex_post(host_dev);
        }
#endif

#if UDISK_READ_AHEAD_ENABLE
        /* printf("last lba %d, remain_len %d\n", disk->udisk_read_ahead_lba_last, disk->remain_len); */
        ret = usb_h_mutex_pend(host_dev);
        if (ret == 0) {
            if (arg == 0) {
                u32 lba = disk->udisk_read_ahead_lba_last + 1;
                /* printf("remain_len %d, lba %d\n", disk->remain_len, lba); */
                ret = _usb_stor_read_ahead_data(device, NULL, disk->remain_len / 512, lba); //预读中止，把上一次的剩下的读完
                check_usb_read_ahead(ret);
            }
            disk->udisk_read_ahead_lba_last = -1;
            disk->udisk_read_ahead_en = arg;
            usb_h_mutex_post(host_dev);
        }
#endif
        break;

#if (UDISK_4K_SECTOR_READ_BUFFERLESS == 0)
    case IOCTL_SET_FS_BASE_ADDR:
        if (((u32 *)arg)[0] < 4) {
            u32 part = ((u32 *)arg)[0];
            u32 fatbase = ((u32 *)arg)[1];
            u32 database = ((u32 *)arg)[2];
            disk->fs_fatbase[part] = fatbase;
            disk->fs_database[part] = database;
            log_info("fs part%d fatbase %x database %x\n", part, fatbase, database);
        }
        break;
#endif

    default:
        return -ENOTTY;
    }

    return ret;
}

/**
 * @brief usb_msd_parser
 *
 * @param device
 * @param pBuf
 *
 * @return
 */
int usb_msd_parser(struct usb_host_device *host_dev, u8 interface_num, const u8 *pBuf)
{
    struct usb_interface_descriptor *interface = (struct usb_interface_descriptor *)pBuf;
    pBuf += sizeof(struct usb_interface_descriptor);
    int len = sizeof(struct usb_interface_descriptor);
    const usb_dev usb_id = host_device2id(host_dev);

    udisk_device.private_data = host_dev;

    host_dev->interface_info[interface_num] = &udisk_inf;

    for (int endnum = 0; endnum < interface->bNumEndpoints; endnum++) {
        struct usb_endpoint_descriptor *end_desc = (struct usb_endpoint_descriptor *)pBuf;

        if (end_desc->bDescriptorType != USB_DT_ENDPOINT ||
            end_desc->bLength != USB_DT_ENDPOINT_SIZE) {
            log_warn("ep bDescriptorType = %d bLength = %d", end_desc->bDescriptorType, end_desc->bLength);
            return -USB_DT_ENDPOINT;
        }

        len += USB_DT_ENDPOINT_SIZE;
        pBuf += USB_DT_ENDPOINT_SIZE;

        if ((end_desc->bmAttributes & USB_ENDPOINT_XFERTYPE_MASK) == USB_ENDPOINT_XFER_BULK) {
            if (end_desc->bEndpointAddress & USB_DIR_IN) {
                if (udisk_ep.host_epin == 0) {
                    udisk_ep.host_epin = usb_get_ep_num(usb_id, USB_DIR_IN, USB_ENDPOINT_XFER_BULK);
                }
                udisk_ep.target_epin = end_desc->bEndpointAddress & 0x0f;
#if USB_IS_HS_MODE
                udisk_ep.rxmaxp = end_desc->wMaxPacketSize;
#endif
                log_info("D(%d)->H(%d)", udisk_ep.target_epin, udisk_ep.host_epin);
            } else {
                if (udisk_ep.host_epout == 0) {
                    udisk_ep.host_epout = usb_get_ep_num(usb_id, USB_DIR_OUT, USB_ENDPOINT_XFER_BULK);
                }
                udisk_ep.target_epout = end_desc->bEndpointAddress & 0x0f;
#if USB_IS_HS_MODE
                udisk_ep.txmaxp = end_desc->wMaxPacketSize;
#endif
                log_info("H(%d)->D(%d)",  udisk_ep.host_epout, udisk_ep.target_epout);
            }
        }
    }

    if (udisk_ep.epin_buf == NULL) {
        udisk_ep.epin_buf = usb_h_alloc_ep_buffer(usb_id, udisk_ep.host_epin | USB_DIR_IN, usb_stor_rxmaxp(udisk_inf.dev.disk) * 2);
    }
#ifdef USB_HW_20
#if USB_HUB
    usb_hub_rxreg_set(usb_id, udisk_ep.host_epin, udisk_ep.target_epin, &(host_dev->private_data.hub_info));
#else
    usb_write_rxfuncaddr(usb_id, udisk_ep.host_epin, host_dev->private_data.devnum);
#endif
#endif
    usb_h_ep_config(usb_id, udisk_ep.host_epin | USB_DIR_IN, USB_ENDPOINT_XFER_BULK, 0, 0, udisk_ep.epin_buf, usb_stor_rxmaxp(udisk_inf.dev.disk));


    if (udisk_ep.epout_buf == NULL) {
        udisk_ep.epout_buf = usb_h_alloc_ep_buffer(usb_id, udisk_ep.host_epout | USB_DIR_OUT, usb_stor_txmaxp(udisk_inf.dev.disk));
    }
#ifdef USB_HW_20
#if USB_HUB
    usb_hub_txreg_set(usb_id, udisk_ep.host_epout, udisk_ep.target_epout, &(host_dev->private_data.hub_info));
#else
    usb_write_txfuncaddr(usb_id, udisk_ep.host_epout, host_dev->private_data.devnum);
#endif
#endif
    usb_h_ep_config(usb_id, udisk_ep.host_epout | USB_DIR_OUT, USB_ENDPOINT_XFER_BULK, 0, 0, udisk_ep.epout_buf, usb_stor_txmaxp(udisk_inf.dev.disk));

    return len;
}

static int usb_stor_release(struct usb_host_device *host_dev)
{
    int ret = DEV_ERR_NONE;
    int drain_ret = 0;
    const usb_dev usb_id = host_device2id(host_dev);
    struct mass_storage *disk = host_device2disk(host_dev);
    log_info("usb_stor_release");

    if (disk->init_done == 0) {
        log_warn("disk->init_done == 0 not mount");
    }

    /*
     * 释放EP buffer前必须等在飞的读写退出。
     *
     * usb_stor_read/write全程持disk->mutex(见usb_stor_read/usb_stor_write),
     * 拿到锁 == 没有读者在跑, DMA不会再写进epin_buf/epout_buf。否则拔盘时
     * 读任务的传输还在进行, 这里把DMA buffer还给堆, 后面就会踩内存。
     *
     * 为什么不用usb_h_mutex_pend(): 它在usb_otg_online() != OTG_STATE_HOST_MODE
     * 时立刻返回-DEV_ERR_OFFLINE(usb_storage.c顶部的判断), 而拔盘正是这个场景,
     * 用它排空等于一个都不等。所以这里直接调os_mutex_pend。
     *
     * 为什么1s够: 读者内部的usb_sem_pend每200ms重查一次usb_otg_online()
     * (usb_host.c的usb_sem_pend), 拔盘后最多一拍就带错误返回并退出临界区,
     * 1s是5倍余量。超时也照常释放(配合usb_h_ep_write_async等处的判空,
     * 传输层拿到非法DMA地址会安全返回错误, 不会踩内存)。
     */
    if (disk->mutex_created) {
        drain_ret = os_mutex_pend(&disk->mutex, UDISK_RELEASE_DRAIN_TIMEOUT);
        if (drain_ret) {
            log_error("usb_stor_release drain timeout %d, force free", drain_ret);
        }
    } else {
        log_error("usb_stor_release: mutex not created, devices_init() not run?");
    }

    if (udisk_ep.epin_buf) {
        usb_h_free_ep_buffer(usb_id, udisk_ep.epin_buf);
        udisk_ep.epin_buf = NULL;
    }
    if (udisk_ep.epout_buf) {
        usb_h_free_ep_buffer(usb_id, udisk_ep.epout_buf);
        udisk_ep.epout_buf = NULL;
    }
    if (udisk_ep.host_epin != 0) {
        usb_free_ep_num(usb_id, udisk_ep.host_epin | USB_DIR_IN);
        udisk_ep.host_epin = 0;
    }
    if (udisk_ep.host_epout != 0) {
        usb_free_ep_num(usb_id, udisk_ep.host_epout | USB_DIR_OUT);
        udisk_ep.host_epout = 0;
    }

    if (drain_ret == 0) {
        os_mutex_post(&disk->mutex);
    }

    disk->init_done = 0;
    disk->dev_status = DEV_IDLE;
    usb_storage_multiplex_host_released(host_dev);
    return ret;
}

/**
 * @brief usb_stor_open
 *
 * @param node
 * @param device
 * @param arg
 *
 * @return
 */
static int usb_stor_open(const char *name, struct device **device, void *arg)
{
    int ret;
    *device = &udisk_device;
    struct usb_host_device *host_dev = device_to_usbdev(*device);
    struct mass_storage *disk = host_device2disk(host_dev);

    log_info("=====================usb_stor_open===================== %d", disk->dev_status);

    if (disk->dev_status != DEV_IDLE) {
        if (disk->dev_status == DEV_CLOSE) {
            log_warn("disk->dev_status == DEV_CLOSE not mount");
            return -DEV_ERR_NOT_MOUNT;
        }
        if (disk->dev_status == DEV_INIT) {
            /* 另一个任务正在init，此时交出去会拿到还没初始化完的盘 */
            log_warn("disk->dev_status == DEV_INIT busy");
            return -DEV_ERR_NOT_MOUNT;
        }
        /* 设备已经打开，直接返回成功 */
        return DEV_ERR_NONE;
    }

    if (!disk->mutex_created) {
        /* 正常不会发生: 锁由usb_stor_device_init()在开机时建好(同受TCFG_UDISK_ENABLE守卫)。
           放在resume之前检查, 避免占完DM资源又退出去 */
        log_error("udisk mutex not created, devices_init() not run?");
        return -DEV_ERR_NOT_MOUNT;
    }

    /*
     * 只有IDLE->OPEN这一次才占用DM并挂载host,
     * 与__exit_fail和usb_stor_close里的suspend一一对应
     */
    ret = usb_storage_multiplex_resume(host_id2device(0));
    if (ret) {
        return -DEV_ERR_NOT_MOUNT;
    }

    disk->remain_len = 0;
    disk->prev_lba = 0;
    disk->suspend_cnt = 0;
#if (UDISK_READ_BIGBLOCK_ASYNC_ENABLE || UDISK_READ_512_ASYNC_ENABLE)
    disk->async_prev_lba = MASS_LBA_INIT;
    disk->need_send_csw = 0;
    disk->async_en = 0;  //默认关闭预读模式
    set_async_mode(BULK_ASYNC_MODE_EXIT);
#if UDISK_READ_512_ASYNC_ENABLE
    if (!disk->udisk_512_buf) {
        disk->udisk_512_buf = zalloc(512);
    }
#endif
#endif
#if UDISK_READ_AHEAD_ENABLE
    disk->udisk_read_ahead_lba_last = -1;
    disk->remain_len = 0;
    disk->udisk_read_ahead_en = 0;
#endif
    ret = usb_stor_init(*device);
    if (ret) {
        log_error("usb_stor_init err %d\n", ret);
        ret = -ENODEV;
        goto __exit_fail;
    }
    log_info("device %x", (u32)*device);

    ret = usb_h_mutex_pend(host_dev);
    if (ret) {
        /*
         * init过程中设备被拔掉/被占用: 不能把DEV_OPEN交出去,
         * 也不能post一把自己没持有的锁。状态要清干净,
         * 否则dev_status会永远停在DEV_INIT, 后续open全部失败。
         */
        log_warn("usb_stor_open pend fail %d", ret);
        disk->dev_status = DEV_IDLE;
        disk->init_done = 0;
        ret = -DEV_ERR_OFFLINE;
        goto __exit_fail;
    }
    log_info("mass storage dev name %s", name);
    disk->dev_status = DEV_OPEN;
    usb_h_mutex_post(host_dev);

    return DEV_ERR_NONE;

__exit_fail:
    usb_storage_multiplex_suspend(host_id2device(0));
    return ret;
}

/**
 * @brief usb_stor_close
 *
 * @param device
 *
 * @return
 */
static int usb_stor_close(struct device *device)
{
    log_info("usb_stor_close---%d\n", __LINE__);
    struct usb_host_device *host_dev = device_to_usbdev(device);
    struct mass_storage *disk = host_device2disk(host_dev);
    const usb_dev usb_id = host_device2id(host_dev);
    int ret = OS_ERR_NONE;
    log_info("=====================usb_stor_close===================== %p %p ", host_dev, disk);
    if (disk == NULL) {
        log_error("disk == NULL");
        return DEV_ERR_NONE;
    }
    if (disk->dev_status == DEV_IDLE) {
        /* 已经关过,或者host侧已经release过,但互斥量和DM资源仍要回收 */
        log_warn("disk->dev_status == DEV_IDLE not mount");
        goto __tail;
    }
    ret = usb_h_mutex_pend(host_dev);

    if (disk->capacity[disk->curlun].block_size > 512) {
        int status = usb_stor_check_status(host_dev);
        if (status) {
#if UDISK_4K_SECTOR_READ_BUFFERLESS
            if (disk->remain_len && ret == OS_ERR_NONE) {
                /* 只有拿到锁才flush: _usb_stor_read_block_finish会碰传输层,
                   没拿到锁(离线/超时)时设备已不可用, 不能碰 */
                u8 *tmpbuf = malloc(512);
                if (tmpbuf) {
                    _usb_stor_read_block_finish(device, tmpbuf);
                    free(tmpbuf);
                } else {
                    log_error("fail to flush %u sector",
                              disk->capacity[disk->curlun].block_size);
                }
            }
#else
            disk->align_start_lba = 0;
            disk->align_end_lba = 0;
            disk->align_start_lba_for_lut = 0;
            disk->align_end_lba_for_lut = 0;
            if (disk->udisk_cache_buf) {
                free(disk->udisk_cache_buf);
                disk->udisk_cache_buf = NULL;
            }
            if (disk->udisk_cache_buf_for_lut) {
                free(disk->udisk_cache_buf_for_lut);
                disk->udisk_cache_buf_for_lut = NULL;
            }
            memset(disk->fs_fatbase, 0, sizeof(disk->fs_fatbase));
            memset(disk->fs_database, 0, sizeof(disk->fs_database));
#endif
        }
    }

    usb_clr_intr_rxe(usb_id, udisk_ep.host_epin);

    disk->dev_status = DEV_IDLE;

    if (ret != OS_ERR_NONE) {
        log_warn("disk close pend timeout!!!\n");
    } else {
        usb_h_mutex_post(host_dev);
    }
    log_info("=====================usb_stor_close===================== 1222 ");

__tail:
    /*
     * 这里不再删锁: disk->mutex由usb_stor_device_init()开机建好后常驻。
     * 原实现在这里os_mutex_del(&disk->mutex, 0) + memset清零, 有两个问题:
     * 1. block=0是OS_DEL_NO_PEND(与OS_DEL_ALWAYS相对), 有人在持锁/排队时删不掉
     *    (对照le_connected.c用OS_DEL_NO_PEND后检查返回值的用法, 以及usb_host.c的
     *    usb_mutex_del用1), 但下面的memset照样把内核事件对象清零, 还清掉
     *    mutex_created, 下次open会再create一把盖在同一块内存上。
     *    注: os_mutex_ 的实现只在预编译库
     *    interface/liba_store/system/liba/<cpu>/system.a 里, 本仓库没有源码,
     *    这条语义是从全仓库一致用法推断的。
     * 2. 紧随其后的usb_storage_multiplex_suspend()会一路回调到
     *    usb_stor_release(), 那里需要用这把锁等读者退出, 锁必须还活着。
     */
    disk->init_done = 0;
#if UDISK_READ_512_ASYNC_ENABLE
    if (disk->udisk_512_buf) {
        free(disk->udisk_512_buf);
        disk->udisk_512_buf = NULL;
    }
#endif
    usb_storage_multiplex_suspend(host_id2device(0));

    return DEV_ERR_NONE;
}

static bool usb_stor_online(const struct dev_node *node)
{
    /*
     * 控制器号从设备节点名解析("udisk0"->0, "udisk1"->1), 这样多控制器
     * 平台能区分是哪一路 U 盘在查询在线状态。当前所有平台 USB_MAX_HW_NUM
     * 都是 1, 解析结果恒为 0, 行为与写死 0 一致; 但保留按名字取号,
     * 避免以后支持多控制器时又对着错误的一路查询。
     */
    usb_dev usb_id = 0;
    if (node && node->name && !strncmp(node->name, "udisk", 5)
        && node->name[5] >= '0' && node->name[5] <= '9') {
        usb_id = (usb_dev)(node->name[5] - '0');
        if (usb_id >= USB_MAX_HW_NUM) {
            usb_id = USB_MAX_HW_NUM - 1;   /* 夹紧到合法范围, 防止越界访问 otg 数组 */
        }
    }

    if (resource_multiplex_is_registered(IO_PORT_DM)) {
        if (usb_otg_online(usb_id) == OTG_STATE_HOST_MODE) {
            return true;
        }
        return false;
    }
    struct mass_storage *disk = udisk_inf.dev.disk;;
    if (disk) {
        //return true;//disk->media_sta_cur ? true : false;
        /*
         * epin_buf 要等 usb_stor_release 才释放, 单看它无法区分
         * "盘还在"和"控制器掉了 host mode 但状态机还没卸载",
         * 后者会让录音等模块对着死挂载点反复重试, 所以补上 devctl 判断。
         */
        if (udisk_ep.epin_buf == NULL) {
            return false;
        }
        return (usb_read_devctl(usb_id) & BIT(2)) ? true : false;
    }
    return false;
}

/*
 * 开机建一次, 之后永不删除
 *
 * disk->mutex保护整个SCSI命令串行(usb_h_mutex_pend/post), 也是
 * usb_stor_release()用来"等在飞读写退出"的那把锁。devices_init()在开机时
 * 遍历.device段调用一次, 此时{ "udisk0", &mass_storage_ops, NULL }的注册
 * 与本文件的函数体守卫同为TCFG_UDISK_ENABLE, 所以注册了就一定会被调。
 * 放在这里(而不是open里建/close里删)是因为usb_stor_release有三条到达路径,
 * 其中一条(usb_stor_close -> usb_storage_multiplex_suspend -> release)会在
 * release之前把锁删掉, 会话级锁在那里没法用来排空。
 */
static int usb_stor_device_init(const struct dev_node *node, void *arg)
{
    int err = 0;
    if (!mass_stor.mutex_created) {
        memset(&mass_stor.mutex, 0, sizeof(mass_stor.mutex));
        err = os_mutex_create(&mass_stor.mutex);
        if (err) {
            /* devices_init()会对非0返回ASSERT, 好过带着一把零锁继续跑 */
            log_error("udisk mutex create err %d", err);
            return err;
        }
        mass_stor.mutex_created = 1;
    }
    log_info("udisk device init");
    return 0;
}

const struct device_operations mass_storage_ops = {
    .init = usb_stor_device_init,
    .online = usb_stor_online,
    .open = usb_stor_open,
    .read = usb_stor_read,
    .write = usb_stor_write,
    .ioctl = usb_stor_ioctrl,
    .close = usb_stor_close,
};

static u8 usb_stor_idle_query(void)
{
    struct mass_storage *disk = host_device2disk(host_dev);
    if (disk) {
        return (disk->dev_status == DEV_IDLE) ? true : false;
    }
    return true;
}

REGISTER_LP_TARGET(usb_stor_lp_target) = {
    .name = "udisk",
    .is_idle = usb_stor_idle_query,
};

static bool _usb_msd_match(const struct usb_device_descriptor *device_desc,
                           const struct usb_interface_descriptor *interface_desc,
                           const u8 *cfg_buf, u32 cfg_len)
{
    return (interface_desc->bInterfaceClass == USB_CLASS_MASS_STORAGE &&
            interface_desc->bInterfaceProtocol == 0x50);
}

USB_HOST_CLASS_REGISTER(_usb_msd_match, usb_msd_parser,
                        USB_CLASS_MASS_STORAGE, "udisk%d");

#endif
