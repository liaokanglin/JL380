#ifndef __DEVICE_H__
#define __DEVICE_H__

#include "typedef.h"
#include "atomic.h"
#include "ioctl_cmds.h"

struct dev_node {
    const char *name;
    const struct device_operations *ops;
    void *priv_data;
};

struct device {
    atomic_t ref;
    void *private_data;
    const struct device_operations *ops;
    void *platform_data;
    void *driver_data;
};

struct device_operations {
    int (*open)(const char *name, struct device **device, void *arg); ///<设备开启
    int (*read)(struct device *device, void *buf, u32 len, u32); ///<读操作
    int (*write)(struct device *device, void *buf, u32 len, u32); ///<写操作
    int (*seek)(struct device *device, u32 offset, int orig); ///<设备搜索
    int (*ioctl)(struct device *device, u32 cmd, u32 arg); ///<I/O控制
    int (*close)(struct device *device); ///<设备关闭

};


#define REGISTER_DEVICES(node) \
    const struct dev_node node[] sec_used(.device)



void *dev_open(const char *name, void *arg);

int dev_read(void *device, void *buf, u32 len);

int dev_write(void *device, void *buf, u32 len);

int dev_ioctl(void *device, int cmd, u32 arg);

int dev_close(void *device);

int dev_bulk_read(void *_device, void *buf, u32 offset, u32 len);

int dev_bulk_write(void *_device, void *buf, u32 offset, u32 len);

int dev_bulk_erase(void *_device, u32 offset, u32 len);

void set_device_offset(u32 offset);

u32 get_device_offset(void);

#endif


