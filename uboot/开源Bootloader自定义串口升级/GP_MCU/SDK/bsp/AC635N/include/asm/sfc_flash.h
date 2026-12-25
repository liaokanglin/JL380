#ifndef SFC_FLASH_H
#define SFC_FLASH_H

#include "ioctl.h"
#include "ioctl_cmds.h"

#define IOCTL_SET_VM_INFO               _IOW('V', 1, 1)
#define IOCTL_GET_VM_INFO               _IOW('V', 2, 1)


int norflash_open(const char *name, void **device, void *arg);

int norflash_read(void *device, void *buf, u32 len, u32 offset);

int norflash_write(void *device, void *buf, u32 len, u32 offset);

int norflash_erase(u32 cmd, u32 addr);

void read_flash_id();

u8 *get_norflash_uuid(void);

int norflash_ioctl(void *device, u32 cmd, u32 arg);

int norflash_origin_read(u8 *buf, u32 offset, u32 len);

u32 flash_addr2cpu_addr(u32 offset);

u32 cpu_addr2flash_addr(u32 offset);





#endif
