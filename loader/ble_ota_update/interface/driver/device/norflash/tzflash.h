#ifndef  __TZFLASH_H__
#define  __TZFLASH_H__
#include "typedef.h"
/******************sfc********************/
extern u8 get_sfc_data_width(void);
extern void sfc_suspend(u32 enable_spi);
extern void sfc_resume(u32 disable_spi);
extern u32 _SFC_MEMORY_START_ADDR[];
extern u32 _SFC_MEMORY_END_ADDR[];
extern u32 _SFC_MEMORY_CACHE_SIZE[];
// extern u32 _SFC_MMU_START_ADDR[];
// extern u32 _SFC_MMU_SIZE[];


struct read_mode_t {
    union {
        struct {
            u32 read_mode: 16;
            u32 dummy: 4;
            u32 indly: 4;
            u32 res: 7;
            u32 dtr_en: 1;
        };
        u32 value;
    };
};

struct flash_rw {
    u32 addr;
    u32 len;
    void *buffer;
};

struct tzflash_operation {
    u32 addr;
    u8 *data_buf;
    u32 data_len;
    u32 cmd_width: 4; //0,1,2,4 //0:表示没有该项
    u32 addr_width: 4; //0,1,2,4

    u32 mode_width: 4; //0,1,2,4
    u32 dummy_width: 4; //0,1,2,4
    u32 dummy_dir: 1; //0:写, 1:读

    u32 write_en_sel: 2; //0:没有，1：non volatile，2：volatile

    u32 data_dir: 1; //0:写, 1:读
    u32 data_width: 4; //0,1,2,4

    u32 cmd: 8;
    u8 mode;
    u8 dummy_len;//byte len
    u8 addr_4byte_en;
};

struct flash_reg {
    u8 cmd[4];
    u8 sr_value[4];
    u8 sr_mask[4];
    u8 num_of_reg: 2;
    u8 wr_en_mode: 1;
    u8 continue_mode: 4;
    u8 rev: 1;
};

void tzspi_enter_spi_mode();
void tzspi_exit_spi_mode();
void tzflash_release_power_donw();
void tzflash_enter_4byte_addr();
void tzflash_exit_4byte_addr();
int tzflash_write_reg(const struct flash_reg *reg);
int tzflash_read_reg(struct flash_reg *reg);
int tzflash_update_reg(struct flash_reg *reg_wr, struct  flash_reg *reg_rd);
void tzflash_set_quad(u8 enable);



struct tzspi_config_data {
    u8 data_width: 3; //0 1 2 4
    u8 port: 1; //0 1
    u8 baud: 4; //0~15

    u8 rst: 1;// 0 1
    u8 rst_delay_ms: 4; // 0~15
    u8 mode: 3;
};
int tzflash_cpu2flash_addr(const void *logic_addr);
void *tzflash_flash2cpu_addr(u32 phy_addr);
int tzflash_write(void *device, const void *buffer, u32 len, u32 addr);
int tzflash_read(void *device, void *buffer, u32 len, u32 addr);
int tzflash_read_raw(void *device, void *buffer, u32 len, u32 addr);
int tzflash_erase(void *device, u32 cmd, u32 addr);
int tzflash_ioctl(void *device, u32 cmd, u32 arg);

int tzflash_spi_init(const struct tzspi_config_data *pdata);
void tzflash_sfc_init(u32 data_width, u32 mode, u32 base_addr, u32 capacity);
void tzflash_sfc_reinit(u32 data_width, u32 value);
void sfc_timing_fixup(void);
int tzflash_erase_zone(void *device, u32 addr, u32 len);


#ifdef ROM_SECURE_BOOT

struct jlfs_image_head_t {
    const struct jlfs_file_head *flash_head;
    const struct jlfs_file_head *uboot;
    const struct jlfs_file_head *isd_config;
    const struct jlfs_file_head *votp_cfg;
    const struct jlfs_file_head *app_dir_head;
    const struct jlfs_file_head *app_a_head; //app.bin
    const struct jlfs_file_head *app_dir_head2;
    const struct jlfs_file_head *app_b_head; //app.bin
    const void *uboot_entry;
    const void *ini_entry;
    const void *app_a_entry;
    const void *app_b_entry;
    u32 app_mmu_entry;
    u32 uboot_mmu_entry;
    u32 base_addr;
};
extern struct jlfs_image_head_t jlfs_image_head;

u32 tzflash_check_wire_mode(u32 baud, u32 port);
void boot_mmu_init(u32 app_mmu_entry, u32 app_real_entry);


//mc03,sh59 tzflash_sfc_reinit函数错误重新写

#else

#define  TZFLASH_SFC_EN 1//sfc读
#define  TZFLASH_SFC_DEC_EN 0//sfc加密读
#endif
int tzflash_read_otp(void *device, void *buffer, u32 len, u32 addr);


#define  EXFLASH_SFC_EN 0//sfc读








struct flash_func_len {
    u16 all_len;
    u8 version;
    u8 func_len;//lb
    u8 sta_len;//lb
    u8 func_otp;//lb
    u8 func_dtr;
    u8 func_wp;//bp,tb,sec,cmp
    u8 func_wps;
    u8 func_wps_op;
    u8 func_qe;
    u8 func_srp;
    u8 func_sus;
    u8 func_dc;
    u8 func_drv;
    u8 func_mpm;//dp

    u8 func_qpi;
    u8 func_init;
    u8 func_read_continue;
} __attribute__((packed));

#define TZFLASH_STA_NUM 4
struct flash_sta_cmd {
    u8 sta_cmd_r[TZFLASH_STA_NUM];
    u8 sta_cmd_w[TZFLASH_STA_NUM];
} __attribute__((packed));

struct flash_otp_cfg {//flash otp信息
    u32 otp_offset[5];//otp page的偏移地址组数
    u16 otp_page_size;//otp的page大小
    u8 otp_NumberOfpage;//otp的page数量
    // struct flash_reg lock_cfg[2];//read,write
    u8 wr_en_cmd;//0x50h:sr,0x06h:wr_en
    u8 sr_mask[TZFLASH_STA_NUM];
    u8 sr_value[TZFLASH_STA_NUM];//注意:锁定后不可擦写,sr的值也常是1
} __attribute__((packed));

struct flash_wps_cfg {//flash wps信息
    u8 wr_en_cmd;//0x50h:sr,0x06h:wr_en
    u8 sr_mask[TZFLASH_STA_NUM];
    u8 sr_value[TZFLASH_STA_NUM];
    // struct flash_reg r_reg_cfg;//read
    // struct flash_reg w_reg_cfg;//write
} __attribute__((packed));

struct flash_wps_op_cfg {
    u8	r_cmd[2];
    u8	w_cmd[2];
    u8	cfg_mask;
    u8	cfg_value;
    struct tzflash_operation read_op;
    struct tzflash_operation write_op;
} __attribute__((packed));

struct flash_wp_cfg {   //写保护配置信息
    u8 numOfwp_array;//写保护参数的个数
    u8 wr_en_cmd;//0x50h:sr,06h:
    u8 sr_mask[TZFLASH_STA_NUM]; //sr要保留或修改的bit
    struct {
        u8 sr_value[TZFLASH_STA_NUM]; //写保护sr取值
        u16 wp_addr;//写保护结束地址,单位K
    } wp_array[0]; //写保护的组数，修改可变长
} __attribute__((packed));

struct flash_dtr_cfg {
    s8 x1_dummy;//-1:使用默认值
    s8 x2_dummy;//-1:使用默认值
    s8 x4_dummy;//-1:使用默认值,-2:不支持
} __attribute__((packed));

enum tzflash_wps_status_mode {
    NORFLASH_WPS_NO_INIT = 0,//未初始化 或 不支持wps
    NORFLASH_WPS_NO_SUPPORT,
    NORFLASH_WPS_OPEN,
    NORFLASH_WPS_POFF,
};


struct flash_dev_sta_info {
    struct flash_func_len func_cfg;
    struct flash_sta_cmd sta_cfg;
    u8 *cfg_ptr;
};

struct flash_reg_param {
    int reg_mask;//需配置的reg映射
    u8 sr_mask[TZFLASH_STA_NUM];
    u8 sr_value[TZFLASH_STA_NUM];
    u8 wr_en_cmd;//0x50h:sr,0x06h:wr_en
};

struct wps_addr_info {
    u8 lock_en;
    u32 wp_saddr;
    u32 wp_eaddr;
};

void flash_poweron_base(u32 port, u32 out0_time, u32 poweron_time, void (*custom_udelay)(u32), void (*custom_mdelay)(u32));
void flash_poweroff_base(u32 port, u32 out0_time, u32 discharge_time, void (*custom_udelay)(u32), void (*custom_mdelay)(u32));
int tzflash_params_v3_wp(u32 wp_addr, int index, struct flash_wp_cfg *cfg);
int tzflash_get_flash_v3_wp_func_value(u8 *cfg_buf);
int tzflash_cfg_wps(u8 enable, struct flash_wps_cfg *cfg);
int tzflash_set_wps_lock(u8 lock, u32 saddr, u32 eaddr);
void tzflash_remove_wps_all_lock();

#endif  /*TZFLASH_H*/

