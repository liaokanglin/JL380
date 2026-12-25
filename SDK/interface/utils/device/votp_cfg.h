#ifndef _VOTP_CFG_H_
#define _VOTP_CFG_H_

struct otp_cfg_item {
    u32 crc16_low: 8;
    u32 id: 12;
    u32 len: 12;
    u8 data[0];
} __attribute__((packed));

extern int votp_read(u32 id, void *buff, u32 len);
extern int votp_get_ptr(u32 id, const void **p, u32 len);
// extern int votp_write(u32 id, void *buff, u32 len);


// 认证码(三元组、序列号)信息
typedef struct __auth_header {
    u16 crc16;
    u16 data_len;
    const u8 data_p[];
} __attribute__((packed)) auth_header_t;

#endif
