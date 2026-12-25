#ifndef _BT_PMC_IOCTL_MSG_H_
#define _BT_PMC_IOCTL_MSG_H_


enum edr_link_msg {
    BT_UPDATA_GET_FLAG,
    BT_UPDATA_CLR_FLAG,
    BT_UPDATA_CONTROL,
    PMC_BREDR_INIT,
};


typedef struct {
    u8 addr[6];
    char local_name[32];
    int (*uboot_revic_handle)(void *, int);
    u16 super_timeout_value;
    u16 jl_chip_id;
    u8 scan_en;
    u8 rf_max_power;
    u8 config_inquiry_scan_power;
    u8 config_page_scan_power;
    s16 rf_offset;
} PMC_BREDR_INIT_PARA;

#define GET_BUF_PARA_LEN(byte_buf_len) (((byte_buf_len)+3)/4)
#define BT_PMC_MAGIC  0xDEADBEEF
#define BT_PMC_ACK    0xF0F05A5A
#define BT_PMC_NACK    0xA5A50F0F

extern PMC_BREDR_INIT_PARA bredr_init_para;

extern void pmc_bredr_init(int *_para);

#endif
