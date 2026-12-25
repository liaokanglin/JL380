
#ifndef  __CRC_H__
#define  __CRC_H__

#include "generic/typedef.h"


u16 chip_crc16(const void *ptr, u32 len);

u16 chip_crc16_with_init(void *ptr, u32 len, u16 init);

void CrcDecode(void  *buf, u16 len);

void crc_encode(void *buf, u32 len, const u8 *crckey, u32 offset);
u16 crc16_xmodem(const void *buff, u32 len, u16 crc);

#define JL_CRC32_INIT   0x2CE6CA64
u32  chip_crc32(void *ptr, u32 len, u32 init);


#define CRC16(x,y)  chip_crc16(x,y)


#endif

