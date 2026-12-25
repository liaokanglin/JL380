
#ifndef  __WEBUSB_H__
#define  __WEBUSB_H__


u32 webusb_desc_config(const usb_dev usb_id, u8 *ptr, u32 *cur_itf_num);
u32 webusb_set_wakeup_handle(void (*handle)(struct usb_device_t *usb_device));
u32 webusb_register(const usb_dev usb_id);
u32 webusb_release(const usb_dev usb_id);

/* 设置 bulk OUT 接收回调 (数据到达时在 ISR 上下文调用) */
void webusb_set_rx_hook(void *priv, void (*rx_hook)(void *priv, u8 *buf, u32 len));
/* 是否已注册 (webusb_register 成功后返回 1) */
u8 is_webusb_register(void);


#endif  /*WEBUSB_H*/




