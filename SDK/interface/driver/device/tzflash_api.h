#ifndef  __TZFLASH_API_H__
#define  __TZFLASH_API_H__

#include "device.h"

struct flash_rw {
    u32 addr;
    u32 len;
    void *buffer;
};

struct flash_wps_area_cfg {
    u32 start_addr;//任意地址,非对齐时不包含地址所在块
    u32 end_addr;//任意地址,非对齐时不包含地址所在块
    u8 lock_en;//1:保护, 0:解保护
} __attribute__((packed)); //size(1byte)

struct flash_info_t {
    u32 capacity;
    u32 flash_id;
    u8 uuid[16];
    u8 data_width;
    u8 read_mode;
    u8 async_mode: 1;
    u8 recover_continue_mode: 1;
    u8 res: 6;

#ifndef ROM_SECURE_BOOT
    //loader add:
    u8 is4byte_mode;
    /* u8 flash_idx; */
    u8 spi_idx;
    u8 cs_io;
    // struct device norflash_dev_t;//load
#endif
};




struct tzspi_target {
    void (*suspend)(u32 id);
    void (*resume)(u32 id);
};

#define REGISTER_TZSPI_TARGET(target) \
        const struct tzspi_target target SEC_USED(.tzspi_target)

extern const struct tzspi_target tzspi_target_begin[];
extern const struct tzspi_target tzspi_target_end[];

#define list_for_each_tzspi_target(p) \
    for (p = tzspi_target_begin; p < tzspi_target_end; p++)

void tzflash_init();
// #ifdef ROM_SECURE_BOOT
extern void *tzflash_flash2cpu_addr(u32 phy_addr);
#define tzflash_open(x,y,z)       tzflash_init()
// #endif
extern int tzflash_ioctl(void *device, u32 cmd, u32 arg);//return:0:ok; <0:error
extern int tzflash_write(void *device, const void *buffer, u32 len, u32 addr);
extern int tzflash_read(void *device, void *buffer, u32 len, u32 addr);

u32 tzflash_get_flash_capacity();
u8 *tzflash_get_flash_uuid();
u8 *get_norflash_uuid(void);
u8 *tzflash_get_uuid(void);
u32 tzflash_get_flash_id();
u32 norflash_get_uuid(u8 *uuid);
void tzflash_dump();

/*
 * flash 深度掉电控制，必须成对使用：
 *   tzflash_enter_powerdown();     // 发 0xB9，SFC 保持挂起
 *   ...                            // 此区间禁止访问 flash（否则死机）
 *   tzflash_release_powerdown(d);  // 发 0xAB 并恢复 SFC，d 为释放延迟(us)
 *
 * 说明：enter 之后 SFC 处于挂起状态，以保证 CPU 不从已掉电的 flash 取指；
 *       必须由 release 恢复。两者之间任何 flash 访问都会死机。
 */
void tzflash_enter_powerdown(void);
void tzflash_release_powerdown(u32 delay);

u32 syscfg_read_otp(u32 id, u8 *buf, u32 len);

/*
 * OTP 区服务接口
 * offset 一律相对 OTP 区起始(0 起), 页偏移与跨页由驱动内部处理。
 * 返回: 读/写 = 实际传输字节数, erase = 0; 负值失败:
 *         -1 无 OTP 信息, -2 参数非法, -3 offset 越界(读/写)或物理失败(擦),
 *         -4 len 超出剩余(写)
 * 注意: write/erase 仅在该平台开启 TZFLASH_OTP_ERASE_WRITE_EN 时才有实现,
 *       未开启时符号不存在 -> 链接期报错(便于发现误用, 不做运行期空实现)
 */
u32 tzflash_otp_size(void);
u32 tzflash_read_otp_api(void *buf, u32 len, u32 off);
u32 tzflash_write_otp_api(const u8 *buf, u32 len, u32 off);
u32 tzflash_erase_otp_api(u32 off);//擦除 off 所在的一个 OTP page(页粒度)
void tzflash_otp_dump(void);
// u8 *tzflash_get_uuid(void);


//写保护区间缓存:
#define FLASH_WPS_AREA_GROUP_SIZE  1
// 获取flash写保护模式
//return <0:error;  0:no; 1:wps,2:wp
int tzflash_get_write_protect_mode();
//开关写保护功能(wps/wp)
//lock:1:开写保护, 0:关保护
//saddr:wps模式有效
//return <0:error,实际地址:ok
int tzflash_set_write_protect(u8 lock, u32 saddr, u32 eaddr);
//设置wps保护区域
//return <0:error,0:ok
int tzflash_cfg_wps_area(struct flash_wps_area_cfg *wps_area, u32 area_group_size);
//获取wps状态
enum tzflash_wps_status_mode tzflash_get_wps_status();
void tzflash_change_mode();//dtr(clk),continue

void votp_cfg_addr_patch(void);

//获取认证码(三元组、序列号)信息
void *rsv_auth_analysis(void);

#endif

