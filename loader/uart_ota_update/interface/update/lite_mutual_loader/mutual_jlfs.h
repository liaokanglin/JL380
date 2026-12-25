#ifndef  __MUTUAL_JLFS_H__
#define  __MUTUAL_JLFS_H__

// #include "common.h"
// #include "fat.h"

#include "typedef.h"
#include "timer.h"
#include "delay.h"
#include "printf.h"

#ifdef __DEBUG
#define jlfs_puts			puts
#define jlfs_printf			printf
#define jlfs_put_buf		put_buf
#else
#define jlfs_puts(a)
#define jlfs_printf(...)
#define jlfs_put_buf(a,b)
#endif


extern u32 SFC_MEMORY_START_ADDR;
extern u32 SEC_OTA_CODE_BEGIN;
extern u32 UPDATA_BEG;
extern u32 UPDATA_SIZE;

#define UART_UPDATE_FLAG_ADDR   (u32)(&UPDATA_BEG)
#define UPDATE_FLAG_ADDR        ((u32)(&UPDATA_BEG) + 0x8)

struct data_info {
    u32 addr;
    u32 len;
    u32 run_addr;
};

struct jlfs_flash_head {
    u16 head_crc;
    u16 size4burner;
    char vid[4];
    u32 flash_size;
    u8 fs_version;
    u8 BlockAlignSize;
    u16 SpecialOptFlag;
    char pid[16];
};

struct jlfs_file_head {
    u16 head_crc;
    u16 data_crc;
    u32 addr;
    u32 len;
    u8 attr;
    u8 res;
    u16 index;
    char name[16];
};

struct ufw_syd_head_v1 {
    u16 Crc;                // crc16 for this struct
    u16 CrcOfSydFileHead;
    u32 FileLength;         // file length
    u16 FileCount;          // 此FW文件中包含的子文件个数
    u16 Version;
    u16 HeadAlignmentSize;
    u16 Res;
    char szChipName[16];    // 此FW文件对应的芯片类型，如AC690X，AC691X
    u32 Res2[4];
    u32 Res3[4];
};// _GNU_PACKED_;

struct ufw_file_head_v1 {
    u8 FileType;            // 文件类型
    u8 Res;                 // 保留
    u16 Index;              // 文件索引号
    u16 Crc;                // 明文数据的校验码
    u16 Version;            // 本结构体版本
    u32 Addr;               // 地址
    u32 Length;             // 数据长度
    u32 AllLength;          // 数据长度+尾部对齐的数据长度
    u32 EncryptedAddr;      // 加密数据的地址偏移（相对u32Addr的地址）
    u32 EncryptedLength;    // 加密的数据长度
    union {
        // 当文件类型是FILE_TYPE_FW_RESERVE_ZONE_FILE有效
        struct {
            u32 ReserveZoneAddress;
            u32 ReserveZoneLength;
            char szReserveZoneName[12];
        } _GNU_PACKED_;
        struct {
            u32 Res0;                 // 保留
            u32 Res1[4];             // 保留
            u32 Res2[4];             // 保留
        } _GNU_PACKED_;
    };
    char name[16];
};// _GNU_PACKED_;

struct compress_head {
    u16 crc_head;
    u16 crc_data;
    u32 originalSize;
    u32 run_addr;
    u32 arg;//ota_loader end addr
    char name[16];
};

// u8 get_ufw_file_data_info(FIL *fp, char *file_name, struct data_info *info);
// u8 check_ufw_jlisd_data_info(FIL *fp, struct data_info *info);
// u8 get_ota_file_data_info(FIL *fp, struct data_info *ota_info, char *file_name, struct data_info *info);
// u32 get_ufw_jlisd_app_dir_head_addr(FIL *fp, struct data_info *info);
// u32 get_flash_app_dir_head_addr(u32 *BlockAlignSize);


u32 mutual_f_open(void *fp, char *path, u8 mode);
u32 mutual_f_seek(void *fp, u32 offsize);
u32 mutual_f_read(void *fp, void *buff, u32 btr);

#endif


