#ifndef _UPDATE_H_
#define _UPDATE_H_

#include "typedef.h"

/*===========================================================================
 * 升级（OTA）模块 —— 核心公共头文件
 *
 * 本文件是整个升级功能的"核心公共头文件"层，被三方共同使用：
 *   1. SDK 应用层（apps/common/update.c）
 *   2. 升级库（update.a）
 *   3. 芯片内置的 uboot / loader（读 UPDATA_PARM 决定怎么升级）
 *
 * 升级方式分两大类（由 TCFG_DUAL_BANK_ENABLE 选择）：
 *   单备份（=0）：app 下载固件到升级区 → 填 UPDATA_PARM → 复位 → loader 擦写唯一一份 app
 *   双备份（=1）：app 直接写另一块 bank → 校验 → 烧 boot_info → 复位切 bank
 *
 * 重要：UPDATA_TYPE 的枚举值是三方共享的协议约定，已有取值不可重排。
 *===========================================================================*/

/* 升级标志区（位于 RAM，由链接脚本 sdk_ld.c 分配，UPDATA_SIZE 各芯片不同）
 * 布局：[BOOT_STATUS_ADDR 8字节][UPDATA_FLAG_ADDR 处的 UPDATA_PARM] */
extern u32 UPDATA_BEG;
extern u32 UPDATA_SIZE;

/* UPDATA_PARM 在标志区内的地址（跳过开头预留的 8 字节） */
#define UPDATA_FLAG_ADDR		((void *)((u32)&UPDATA_BEG + 0x08))
/* 升级跳转标志区起始地址，预留8个bytes；单备份跳转前会往里写魔数（如 "SDKJUMP"） */
#define BOOT_STATUS_ADDR		((void *)((u32)&UPDATA_BEG)) //预留8个bytes

/* 升级方式/结果的基准魔数，用 0x5A00 起头是为了防止 CRC 恰好为 0 的误判 */
#define UPDATA_MAGIC            (0x5A00)        //防止CRC == 0 的情况

#define MY_STR(x)  #x
#define STRCHANGE(x) MY_STR(x)

void latch_io_set_protect(u32 *gpio_cfg, const char *cfg_str);

/* 升级结果码：记录在 UPDATA_PARM.parm_result，由 uboot/loader 或 app 写入，
 * 下次开机由 update_result_get() 读取，update_result_deal() 据此播提示音 */
typedef enum {
    UPDATA_NON = UPDATA_MAGIC,  /* 0x5A00 无升级 / 未升级 */
    UPDATA_READY,               /* 参数已备好，等待 uboot 执行升级 */
    UPDATA_SUCC,                /* 升级成功 */
    UPDATA_PARM_ERR,            /* 升级参数错误 */
    UPDATA_DEV_ERR,             /* 设备错误 */
    UPDATA_KEY_ERR,             /* 密钥校验错误 */
} UPDATA_RESULT;

/* 升级方式（通道）枚举。
 * 低 16 位存在 UPDATA_PARM.parm_type，高 16 位存在 update_result_get() 的返回值中 */
typedef enum {
    USB_UPDATA = UPDATA_MAGIC,      //0x5A00
    SD0_UPDATA,                     //0x5A01
    SD1_UPDATA,                     //0x5A02
    PC_UPDATA,                      //0x5A03
    UART_UPDATA,                    //0x5A04
    BT_UPDATA,                      //0x5A05
    BLE_APP_UPDATA,                 //0x5A06
    SPP_APP_UPDATA,                 //0x5A07
    DUAL_BANK_UPDATA,               //0x5A08
    BLE_TEST_UPDATA,                //0x5A09
    NORFLASH_UPDATA,                //0x5A0A
    //NOTE:以上的定义不要调整,新升级方式在此添加,注意加在USER_NORFLASH_UFW_UPDATA之前;
    USER_NORFLASH_UFW_UPDATA,       //0x5A0B
    USER_LC_FLASH_UFW_UPDATA,       //0x5A0C
    USB_HID_UPDATA,                 //0x5A0D
    DEV_NORFLASH_UFW_UPDATA,        //0x5A0E
    NET_UFW_UPDATA,                 //0x5A0F
    USER_NANDFLASH_UFW_UPDATA,      //0x5A10
    TESTBOX_UART_UPDATA,            //0x5A11
    UPDIFF_FLASH_UPDATA,            //0x5A12
    COMBAK_FLASH_UPDATA,            //0x5A13
    SMCOM_FLASH_UPDATA,             //0x5A14
    DEV_UPDATA_MAX,
    NON_DEV = 0xFFFF,
} UPDATA_TYPE;

// sd
/* SD 卡控制器编号（1 对应 SD_CONTROLLER_0） */
enum {
    SD_CONTROLLER_0 = 1,
    SD_CONTROLLER_1,
};
/* SD 卡 IO 引脚组选择：区分 SD0/SD1 两组控制器各自可用的 IO 组 */
enum {
    SD0_IO_A = 1,
    SD0_IO_B,
    SD1_IO_A,
    SD1_IO_B,
    SD0_IO_C,
    SD0_IO_D,
    SD0_IO_E,
    SD0_IO_F,
};
/* SD 卡升级参数：描述用哪个控制器、哪组 IO、检测方式、最高波特率等，
 * 由板级配置填好后随 UPDATA_PARM 传给 uboot，由 uboot 完成 SD 升级 */
typedef struct _UPDATA_SD {
    u8 control_type;            /* SD 控制器类型，取 SD_CONTROLLER_0/1 */
    u8 control_io;              /* SD IO 组，取 SD0_IO_A 等 */
    u8 online_check_way;        /* 在线检测方式 */
    u8 max_data_baud;           /* 最大数据波特率 */
    u16 wDevTimeOutMax;         /* 设备最大超时时间 */
    u8 per_online_status;       /* 上电时设备的在线状态 */
    u8 hc_mode;                 /* 是否 High Capacity(SDHC) 模式 */
    u8(*io_det_func)(void);     /* IO 在线检测回调 */
    u8 power;                   /* 供电控制 */
    u8 control_io_clk;          /* CLK 脚 */
    u8 control_io_cmd;          /* CMD 脚 */
    u8 control_io_dat;          /* DAT 脚 */
} UPDATA_SD;

/* U 盘升级参数：保存 USB 的 LDO trim 值，uboot 侧据此初始化 USB PHY */
typedef struct _UPDATE_UDISK {
    union {
        struct {
            u8 rx_ldo_trim;     /* RX LDO trim 值 */
            u8 tx_ldo_trim;     /* TX LDO trim 值 */
        } param;
        u8 buf[32];             /* 按 32 字节整块读写用 */
    } u;
} UPDATE_UDISK;

// uart
/* 串口升级参数：指定 TX/RX 脚、波特率与超时 */
typedef struct _UPDATA_UART {
    u32  control_io_tx;      //<IO口对接
    u32  control_io_rx;      //<IO口对接
    u32  control_baud;        //<波特率
    u32  control_timeout;  //<超时，单位10ms
} UPDATA_UART; /*共12个bytes*/


/* UPDATA_PARM 的校验魔数，用于判断参数区内容是否有效 */
#define UPDATE_PARAM_MAGIC		0x5441
/* 升级参数结构体：app → uboot/loader 的"交接单"，也是 uboot → app 的结果回传。
 * 单备份流程中由 update_mode_api_v2() 填好后写入 Flash 与 RAM 的 UPDATA_FLAG_ADDR，
 * 复位后由 uboot/loader 读取；升级完成后再由 uboot 回写 parm_result */
typedef struct _UPDATA_PARM {
    u16 parm_crc;               /* 本结构体前 6 字节的 CRC16，用于校验参数有效性 */
    u16 parm_type;              //UPDATA_TYPE:sdk pass parm to uboot
    u16 parm_result;            //UPDATA_TYPE:uboot return result to sdk
    u16 magic;					//0x5441
    //8byte
    union {
        struct {
            u8  file_path[32];         //updata file path
        };
        struct {
            u8  file_patch[32];         //updata file path
        };
        struct {
            u8  nand_param[32];
        };
    };
    u8  parm_priv[28];          //sd updata
    //64byte
    u32 vm_bak_addr;
    u32 ota_addr;               /* loader 在 Flash 中的地址（来自 succ_report.loader_saddr） */
    u16 ext_arg_len;            /* 扩展参数区长度 */
    u16 ext_arg_crc;            /* 扩展参数区 CRC16 */
    //8 byte
} UPDATA_PARM;

/* 扩展参数类型：随 UPDATA_PARM 一起下发给 uboot/loader 的补充信息 */
enum EXT_ARG_TYPE {
    EXT_LDO_TRIM_RES = 0,       /* LDO trim 结果 */
    EXT_JUMP_FLAG,              /* 跳转标志 */
    EXT_BT_MAC_ADDR,            /* 蓝牙 MAC 地址 */

    EXT_RF_PA_INFO,             /* RF PA 参数 */
    EXT_RESERVED_UPDATE, // 用于sdk传入参数控制是否升级预留区域
    EXT_RESET_TIME_WITHOUT_CONN, // 用于sdk传入未连接状态保持多久就重启的超时时间
    EXT_SD_IO_INFO, //gpio不对应时，sd卡初始化脚由字符串传入
    EXT_BT_WLA_INFO,            /* 蓝牙白名单/配对信息 */
    EXT_MUTIL_UPDATE_NAME,      /* 多 MCU 升级的目标文件名 */
    EXT_USER_API_BIN_INFO,
    EXT_NEW_SDK_UPD_AGAIN,
    EXT_NAND_PARM = 0x11,       /* NAND Flash 参数 */
    EXT_TYPE_MAX = 0xff,        /* 哨兵，非法类型 */
};

/* 一条扩展参数的描述：类型 + 长度 + 数据指针 */
struct ext_arg_t {
    u8 type;                    /* 取值见 EXT_ARG_TYPE */
    u8 len;                     /* data 的有效长度 */
    u8 *data;                   /* 数据首地址 */
};

typedef struct loader_handle {
    u32(*read_hdl)(void *buf, u32 addr, u32 len);
    u32(*write_hdl)(void *buf, u32 addr, u32 len);
    u32(*erase_hdl)(u32 cmd, u32 addr);
} loader_hdl_t;

typedef struct loader_area {
    int type;
    u32 start_addr;
    u32 usable_size;
    u32(*read_hdl)(void *buf, u32 addr, u32 len);
    u32(*write_hdl)(void *buf, u32 addr, u32 len);
    u32(*erase_hdl)(u32 cmd, u32 addr);
    void *priv;
    u32 result;
} loader_area_t;

#define UPDATE_PRIV_PARAM_LEN	32
#define UPDATA_PARM_SIZE        (256)

/*---------------------------------------------------------------------------
 * 升级核心 API
 *-------------------------------------------------------------------------*/

/**
 * @brief 单备份升级的"跳转 loader"总入口（双备份流程不会走到这里）
 *
 * 内部流程：填 UPDATA_PARM → 写入 Flash 与 RAM 标志区 → 关闭硬件/关中断 →
 * 调用 priv_update_jump_handle 复位。调用本函数后不会再返回正常代码路径。
 *
 * @param type                  升级方式，取值见 UPDATA_TYPE
 * @param priv_param_fill_hdl   私有参数填充回调，可传 NULL
 * @param priv_update_jump_handle 跳转/复位回调，由各升级通道自己实现（内部一般 cpu_reset()）
 */
void update_mode_api_v2(UPDATA_TYPE type, void (*priv_param_fill_hdl)(UPDATA_PARM *p), void (*priv_update_jump_handle)(int type));

/**
 * @brief 把私有参数拷贝进 UPDATA_PARM.parm_priv
 * @param p        待填充的升级参数
 * @param priv     私有数据首地址
 * @param priv_len 私有数据长度，超过 UPDATE_PRIV_PARAM_LEN 会被截断
 */
void update_param_priv_fill(UPDATA_PARM *p, void *priv, u16 priv_len);

/**
 * @brief 读取上次升级的结果（从 RAM 的 UPDATA_FLAG_ADDR 读 UPDATA_PARM）
 *
 * 会做 CRC 校验，读完即清零标志区。返回值为 (type << 16) | result。
 * @return 高 16 位是 UPDATA_TYPE，低 16 位是 UPDATA_RESULT
 */
u16 update_result_get(void);

/**
 * @brief 判断本次开机是否是升级后的首次启动
 * @return true 表示是升级后的首次启动
 */
bool device_is_first_start();

/**
 * @brief 开机时处理升级结果：读结果、播成功/失败提示音、做必要的善后
 * @return 1 表示本次开机是升级引起，0 表示不是
 */
int update_result_deal();

/**
 * @brief 设置升级结果（升级通道在成功/失败时调用，之后一般紧接着复位）
 * @param result (UPDATA_TYPE << 16) | UPDATA_RESULT
 */
void update_result_set(u16 result);

/**
 * @brief 清空升级结果标志
 */
void update_clear_result();

/**
 * @brief 判断上一次升级是否成功（供业务层决定是否走首次开机流程）
 * @return true 表示升级成功启动
 */
bool update_success_boot_check(void);

/**
 * @brief 查询升级期间是否允许进入 sniff（低功耗）
 * @return 1 允许进 sniff，0 不允许
 */
extern int update_check_sniff_en(void);

typedef void(*update_handler_t)(void);

/**
 * @brief 追加一条扩展参数到 UPDATA_PARM 的扩展参数区
 * @param p        待填充的升级参数
 * @param ext_type 扩展类型，取值见 EXT_ARG_TYPE
 * @param ext_data 数据首地址
 * @param ext_len  数据长度
 */
void update_param_ext_fill(UPDATA_PARM *p, u8 ext_type, u8 *ext_data, u8 ext_len);

/**
 * @brief 从升级文件中解析机器码/机器号（用于多 MCU 方案区分目标芯片）
 * @param buf 数据缓冲区
 * @param len 缓冲区长度
 * @return 解析出的机器号
 */
u32 update_get_machine_num(u8 *buf, u32 len);


/**
 * @brief 设置串口升级的重试时间
 * @param time 重试时间
 */
void uart_update_set_retry_time(u32 time);
/**
 * @brief 启动多 MCU 串口交互升级任务
 * @param p                  传给升级任务的参数（update_type_info_t）
 * @param update_set_addr_hdl 设置升级地址的回调
 * @param task_en            是否由升级库创建任务
 * @return 0 成功，其他失败
 */
int update_interactive_task_start(void *p, void (*update_set_addr_hdl)(u32), u8 task_en);
/**
 * @brief 提前擦除升级区域（"边升级边播歌"场景在开机时预擦，避免升级中擦除阻塞音频）
 */
void update_early_erase(void);

/**
 * @brief 判断是否在升级
 *
 * @result 0:不在升级 1:在升级
 */
u32 classic_update_task_exist_flag_get(void);

/* 升级通道状态机：由升级库在流程各阶段回调给应用层 */
typedef enum _UPDATE_STATE_T {
    UPDATE_TASK_INIT,           /* 任务初始化 */
    UPDATE_CH_INIT,             /* 通道初始化（开始升级） */
    UPDATE_CH_SUCESS_REPORT,    /* 通道成功上报（此处拿到 loader 地址等关键信息） */
    UPDATE_CH_EXIT,             /* 通道退出（升级结束，成功或失败） */
    UPDATE_CH_SAME,             /* 与上一次状态相同 */
    UPDATE_CH_NAND_INFO,

    UPDATE_CH_END,
    UPDATE_TASK_DEINIT,
} UPDATE_STATE_T;

typedef enum _EXT_UPDATE_STATE_T {
    EX_UPDATE_CH_READ_TO = UPDATE_CH_END,
    EX_UPDATE_CH_LOAD_OTA_START,
    EX_UPDATE_CH_UPDATE_START,
    EX_UPDATE_CH_OTA_RT_OUT,
} EXT_UPDATE_STATE_T;

/* 升级目标描述：某些"目标"（如外部 IC）需要在升级前关闭自身驱动 */
struct update_target {
    char *name;                 /* 目标名 */
    update_handler_t driver_close; /* 关闭该目标驱动的回调 */
};

typedef struct nand_flash_loader_params_t {
    u32 id;
    u32 data_len;
    u8 *data;
} nand_cfg_parm;
/**
 * @brief 把一个 update_target 注册到 .update_target 段（链接脚本自动收集首尾符号）
 * 升级前会遍历用于关闭一些目标驱动
 */
#define REGISTER_UPDATE_TARGET(target) \
        const struct update_target target sec(.update_target)


extern const struct update_target update_target_begin[];
extern const struct update_target update_target_end[];

/* 遍历所有已注册的升级目标 */
#define list_for_each_update_target(p) \
    for (p = update_target_begin; p < update_target_end; p++)

extern u32 update_res_param_opt(u32 res_saddr, u8 ex_arg_type, u8 *res_param_content, u8 opt);
extern void after_update_btif_resume(u16 result);

/**
 * @brief 获取双备份升级的断点信息（每 64KB 记录一次写入偏移，存于 VM）
 * @return 已写入的偏移量，0 表示没有断点记录
 */
u32 dual_bank_update_bp_info_get(void);

/**
 * @brief 打开 Flash 写保护（升级结束/失败时调用，防止误写）
 */
void norflash_set_write_protect_en(void);

/**
 * @brief 解除 Flash 写保护（升级开始时调用）
 */
void norflash_set_write_protect_remove(void);

/**
 * @brief 设置测试盒 BLE 升级时使用的蓝牙地址
 * @param addr 6 字节蓝牙地址
 */
void testbox_ble_set_addr(u8 *addr);

/**
 * @brief 读取升级标志
 * @return 升级标志值
 */
u16 update_flag_get();

#endif
