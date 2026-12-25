/**@file        usb_host.h
  * @brief      usb_host驱动头文件（做主机）
  * @details    结构体声明，功能函数声明
  * @author     jieli
  * @date       2021-8-1
  * @version    V1.0
  * @copyright  Copyright(c)2010-2021   珠海市杰理科技股份有限公司
  *********************************************************
  * @attention
  * 硬件平台：AC695N
  * SDK版本：AC695N_V1.0.0_SDK
  * @修改日志：
  * <table>
  * <tr><th>Date        <th>Version     <th>Author      <th>Description
  * <tr><td>2021-8-1    <td>1.0         <td>jieli       <td>创建初始版本
  * </table>
  *
  *********************************************************
  */
#ifndef  __USB_HOST_H__
#define  __USB_HOST_H__
#include "os_api.h"
#include "device/device.h"
#include "usb/usb.h"
#include "usb/ch9.h"
#include "usb/usb_phy.h"
// #include "usb_config.h"


#define USB_HUB      0

/**@struct  usb_private_data
  * @brief  usb_private_data私有数据结构体\n
  * 自定义一些私有数据信息存储在该结构体中
  */
struct usb_private_data {
    usb_dev usb_id; ///<USB的id号，如：0 : USB0 ; 1 : USB1
    u8 status; ///<当前状态,如：0:上线 ; 1:下线
    u8 devnum; ///<设备编号
    u8 ep0_max_packet_size;///<端点0最大包长，单位：byte
#if USB_HUB
    struct usb_hub_info hub_info;
#endif
    /* ///<以下为保留信息，暂时未使用
    u8 speed; ///<传输速度
    u16 vendor_id; ///<供应商
    u16 product_id; ///<产品id号
    u16 language; ///<语言
    u8 manufacturer[64]; ///<制造商
    u8 product[64]; ///<产品序列
    */
};

struct usb_host_device;
#define USB_IOCTL_NOTIFY_EVENT      1
/**@struct  interface_ctrl
  * @brief  interface_ctrl
  */
struct interface_ctrl {
    u8 interface_class;
    int (*set_power)(struct usb_host_device *host_dev, u32 value);
    int (*get_power)(struct usb_host_device *host_dev, u32 value);
    int (*ioctl)(const struct usb_host_device *host_dev, u32 cmd, u32 arg);
    int (*release)(struct usb_host_device *host_dev);
};

/**@struct  usb_interface_info
  *@brief   usb_interface_info
  */
struct usb_interface_info {
    struct interface_ctrl *ctrl;
    union {
        struct mass_storage *disk;
        struct adb_device_t *adb;
        struct hid_device_t *hid;
        struct aoa_device_t *aoa;
        struct audio_device_t *audio;
        struct wireless_device_t *wireless;
        struct hub_device_t *hub;
        struct usb_uvc      *uvc;
        void *p;
    } dev;
};
#ifdef USB_HW_20
#define     MAX_HOST_INTERFACE  9
#else
#define     MAX_HOST_INTERFACE  7
#endif

/**@struct  usb_host_device
  *@brief   usb_host_device
  */
struct usb_host_device {
#if USB_HUB
    struct usb_host_device *parent;
#endif
    OS_SEM *sem;
    OS_MUTEX *mutex;
    struct usb_private_data private_data;
    const struct usb_interface_info *interface_info[MAX_HOST_INTERFACE];
};


/**@struct usb_host_class_item_t
  * @brief USB host class driver registration item, placed in linker section ".usb.host.class"
  */
typedef struct {
    u8  interface_class;   /**< USB class constant for event notification dispatch */
    const char *event_name;/**< Event name format string (e.g. "udisk%d") */
    bool (*match)(const struct usb_device_descriptor *device_desc,
                  const struct usb_interface_descriptor *interface_desc,
                  const u8 *cfg_buf, u32 cfg_len);
    int (*parser)(struct usb_host_device *host_dev, u8 interface_num, const u8 *pBuf);
} usb_host_class_item_t;

#define USB_HOST_CLASS_REGISTER(match_fn, parser_fn, if_class, evt_name) \
    const usb_host_class_item_t __usb_host_class_##match_fn \
        __attribute__((section(".usb.host.class"), used, aligned(4))) = { \
        .interface_class = (u8)(if_class), \
        .event_name      = (evt_name), \
        .match           = (match_fn), \
        .parser          = (parser_fn), \
    }

#define     device_to_usbdev(device)	((struct usb_host_device *)((device)->private_data))
#define     usbdev_to_usbpriv(host)	((struct usb_private_data *)(&host->private_data))
#define     usbpriv_to_usbid(priv)	((usb_dev)(priv->usb_id))



/**@brief   USB设备id号获取
  * @param[in]  usb_host_device定义的结构体指针
  * @return     USB设备的id号，如 0:USB0 ; 1:USB1
  * @par    示例：
  * @code
  * host_device2id(host_dev);   获取host_dev的USB设备id号
  * @endcode
  */
u32 host_device2id(const struct usb_host_device *host_dev);

/**@brief   USB设备状态获取
  * @param[in]  usb_host_device定义的结构体指针
  * @return     USB设备的状态，如 0:下线 ; 1:上线
  * @par    示例：
  * @code
  * host_dev_status(host_dev);   获取host_dev的USB设备状态
  * @endcode
  */
int host_dev_status(const struct usb_host_device *host_dev);

/**@brief   获取usb_host_device结构体的信息
  * @param[in]  USB的id号
  * @return     结构体信息的存储首地址
  * @par    示例：
  * @code
  * struct usb_host_device *host_dev = &host_devices[usb_id];
  * @endcode
  */
const struct usb_host_device *host_id2device(const usb_dev id);



typedef void(*usb_h_interrupt)(struct usb_host_device *, u32 ep);

/**@brief   USB_sem初始化
  * @param[in]  usb_host_device定义的结构体指针
  * @return     0:成功
  * @par    示例：
  * @code
  * host_sem_init(host_dev);
  * @endcode
  */
int usb_sem_init(struct usb_host_device *host_dev);

/**@brief   USB_sem申请一个信号量
  * @param[in]  usb_host_device定义的结构体指针
  * @param[in]  timeout 超时时间设置,单位ms
  * @return
  * @par    示例：
  * @code
  * host_sem_pend(host_dev,1000);
  * @endcode
  */
int usb_sem_pend(struct usb_host_device *host_dev, u32 timeout);

/**@brief   USB_sem释放一个信号量
  * @param[in]  usb_host_device定义的结构体指针
  * @return     0:成功
  * @par    示例：
  * @code
  * host_sem_psot(host_dev);
  * @endcode
  */
int usb_sem_post(struct usb_host_device *host_dev);

/**@brief   USB_sem删除
  * @param[in]  usb_host_device定义的结构体指针
  * @return
  * @par    示例：
  * @code
  * host_sem_del(host_dev);
  * @endcode
  */
int usb_sem_del(struct usb_host_device *host_dev);

int usb_mutex_init(struct usb_host_device *host_dev);

int usb_mutex_pend(struct usb_host_device *host_dev, u32 timeout);

int usb_mutex_post(struct usb_host_device *host_dev);

int usb_mutex_del(struct usb_host_device *host_dev);

/**@brief   USB主机模式设置端点中断
  * @param[in]  usb_host_device定义的结构体指针
  * @param[in]  ep 端点号
  * @param[in]  hander usb_h_interrupt定义的指针函数
  * @param[in]  *p
  * @return     无
  * @par    示例：
  * @code
  * usb_h_set_ep_isr(host_dev , 0 , func , host_dev);
  * @endcode
  */
void usb_h_set_ep_isr(struct usb_host_device *host_dev, u32 ep, usb_h_interrupt hander, void *p);

/**@brief   USB主机设置中断处理函数
  * @param[in]  usb_id USB的id号
  * @param[in]  ep 端点号
  * @param[in]  hander  usb_h_interrupt定义的指针函数
  * @return     0:成功
  * @par    示例：
  * @code
  * usb_h_set_intr_hander(usb_id , 0 , func);
  * @endcode
  */
u32 usb_h_set_intr_hander(const usb_dev usb_id, u32 ep, usb_h_interrupt hander);

/**@brief   USB主机模式挂载
  * @param[in]  usb_id USB的id号
  * @param[in]  retry 主机挂载重试次数
  * @param[in]  reset_delay 复位等待延时 单位ms
  * @param[in]  mount_timeout 挂载超时时间 单位ms
  * @return
  * @par    示例：
  * @code
  * usb_host_mount(usb_id , 5 , 10 , 1000 );
  * @endcode
  */
u32 usb_host_mount(const usb_dev id, u32 port, u32 retry, u32 reset_delay, u32 mount_timeout);

/**@brief   USB主机模式卸载
  * @param[in]  usb_id USB的id号
  * @return     0:成功
  * @par    示例：
  * @code
  * usb_host_unmount(usb_id);
  * @endcode
  */
u32 usb_host_unmount(const usb_dev usb_id, u32 port);

/**@brief   USB主机模式重新挂载
  * @param[in]  usb_id USB的id号
  * @param[in]  retry 主机挂载重试次数
  * @param[in]  delay 复位等待延时 单位ms
  * @param[in]  ot 挂载超时时间 单位ms
  * @param[in]  notify 事件发送开关 1:开启 0:关闭
  * @return     0:成功
  * @par    示例：
  * @code
  * usb_host_remount(usb_id , 5 , 10 , 1000 , 1);
  * @endcode
  */
u32 usb_host_remount(const usb_dev usb_id, u32 port, u32 retry, u32 delay, u32 ot, u8 notify);

/**@brief   USB主机模式挂起
  * @param[in]  usb_id USB的id号
  * @return     无
  * @par    示例：
  * @code
  * usb_host_suspend(usb_id);
  * @endcode
  */
void usb_host_suspend(const usb_dev usb_id);

/**@brief   USB主机模式恢复
  * @param[in]  usb_id USB的id号
  * @return     无
  * @par    示例：
  * @code
  * usb_host_resume(usb_id);
  * @endcode
  */
void usb_host_resume(const usb_dev usb_id);

int usb_host_force_reset(const usb_dev usb_id);

void usb_host_clock_lock(void);

void usb_host_clock_unlock(void *priv);

//不使用结构体，以便不同芯片可以传不同的参数：
//即流式参数 parm[0], parm[1], ...
void usb_private_param_config(u8 *parm, u32 parm_len);

#endif  /*USB_HOST_H*/
