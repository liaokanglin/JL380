#ifndef _UPDATE_LOADER_DOWNLOAD_H_
#define _UPDATE_LOADER_DOWNLOAD_H_

#include "typedef.h"
#include "update.h"
/*===========================================================================
 * 升级（OTA）模块 —— 传输层/配置层公共头文件
 *
 * 与 update.h 的分工：
 *   update.h              —— 升级方式枚举、升级参数、结果读写等
 *   本文件                —— 升级能力配置项、传输层虚表(update_op_api_t)、
 *                            升级过程入参/回调、各类错误码
 *
 * 注意：下面的 support_* / CONFIG_UPDATE_* 都是【const int 运行期变量】，
 *       不是宏。写 if (CONFIG_UPDATE_ENABLE) 是运行期读内存。
 *       它们的唯一定义处是 apps/earphone/log_config/lib_update_config.c。
 *===========================================================================*/

// extern const int config_update_mode;
/* 是否采用双备份升级方案：1=双备份，0=单备份（来自 CONFIG_DOUBLE_BANK_ENABLE） */
extern const int support_dual_bank_update_en;
/* 双备份方案但 appcore1 区域比 appcore0 小（压缩/差分升级，来自 CONFIG_DOUBLE_BANK_LESS） */
extern const int support_dual_bank_less_en;
/* 双备份使用小 OTA 包（一般用于 TWS 升级，来自 CONFIG_DB_UPDATE_SMALL） */
extern const int support_db_update_small_package;
/* 双备份主动升级模式下不升级资源区（1=不升级） */
extern const int support_dual_bank_not_update_reserve;
/* 是否开启预留区/资源区文件升级 V2 模式 */
extern const int support_user_file_update_v2_en;
extern const int support_vm_data_keep;
extern const int support_jlota_force_push_loader;

/* 升级功能总开关（来自 TCFG_UPDATE_ENABLE，为 0 时整个升级模块不编译） */
extern const int CONFIG_UPDATE_ENABLE;
/* 是否支持 SD 卡/U 盘等存储设备升级（来自 TCFG_UPDATE_STORAGE_DEV_EN） */
extern const int CONFIG_UPDATE_STORAGE_DEV_EN;
/* 是否支持 BLE 测试盒升级（来自 TCFG_UPDATE_BLE_TEST_EN） */
extern const int CONFIG_UPDATE_BLE_TEST_EN;
/* 是否支持 EDR/LMP 测试盒升级（来自 TCFG_UPDATE_BT_LMP_EN） */
extern const int CONFIG_UPDATE_BT_LMP_EN;
/* 多 MCU 串口升级中本机是否为主机 */
extern const int CONFIG_UPDATE_MUTIL_CPU_MASTER;

// #define UPDATE_MODULE_IS_SUPPORT(x) 		(config_update_mode & x)
// #define UPDATE_SUPPORT_DEV_IS_NULL()		(config_update_mode == UPDATE_DEV_NULL)
/* 判断当前固件是否支持双备份升级（升级流程中大量分支依赖它） */
#define UPDATE_DUAL_BANK_IS_SUPPORT()		(1 == support_dual_bank_update_en)


#define UPDATE_DUAL_BANK_IS_SUPPORT()       (1 == support_dual_bank_update_en)
#define UPDATE_KEEP_VM_IS_SUPPORT()         (1 == support_vm_data_keep)
#define UPDATE_PUSH_LOADER_APPBAK()         (&support_dual_bank_update_en != NULL && support_dual_bank_update_en && \
                                            &support_push_loader_appbak != NULL && support_push_loader_appbak)
#define UPDATE_SUPPORT_RESERVE()            (&support_jlota_support_update_reserve != NULL && support_jlota_support_update_reserve)
#define UPDATE_FORCE_PUSH_LOADER()          (&support_jlota_force_push_loader != NULL && support_jlota_force_push_loader)
#define UPDATE_SUPPORT_USER_V2()            (&support_user_file_update_v2_en != NULL &&support_user_file_update_v2_en)


/* TWS 同步升级启动参数：主耳把自己的升级信息同步给从耳，
 * 从耳据此独立走一遍同样的被动升级流程 */
struct __tws_ota_para {
    u32 fm_size;                /* 固件总大小 */
    u32 fm_crc;                 /* 固件 CRC */
    u16 max_pkt_len;            /* 每次传输的最大包长 */
    u32 param_len;              /* 附加参数长度 */
    void *param;                /* 附加参数（升级参数结构体） */
};

/* 用户自定义芯片/预留区升级的文件信息（文件名、长度、CRC、目标地址等） */
struct userfile_info {
    u32 file_len;               /* 文件长度 */
    u32 file_crc;               /* 文件 CRC */
    u32 addr;                   /* 目标地址 */
    u16 max_pkt_len;            /* 最大包长 */
    u8 file_type;               /* 文件类型 */
    u8 file_name[16];           /* 文件名 */
};

/* 升级错误上报结构：升级库在通道退出时通过 state_cbk 的 priv 参数回传 */
typedef struct _ret_code {
    int stu;                    /* 状态：0 成功，1 内容相同无需升级，<0 失败 */
    u8 err_code;                /* 错误码，取值见下面的 UPDATE_RESULT_xxx */
    void *priv;                 /* 附加私有数据 */
    u32 detail;                 /* 细节码：当前为去掉 RAW 标志后的 err_code，被动升级预留 */
} update_ret_code_t;

/* TWS 同步升级接口：升级库通过这张虚表驱动对耳完成同步升级。
 * 由 update_tws_new.c / update_tws_new_less.c 实现，
 * 在 update_init_common_handle() 中经 tws_sync_update_api_register() 注册进库 */
typedef struct _update_op_api_tws {
    //for tws ota start
    int (*tws_ota_start)(void *priv);                                   /* 启动对耳同步升级 */
    int (*tws_ota_data_send)(u8 *buf, u16 len);                         /* 给对耳发升级数据 */
    int (*tws_ota_err)(u8);                                             /* 通知对耳升级出错 */
    u16(*enter_verfiy_hdl)(void *priv);                                 /* 进入校验阶段 */
    u16(*exit_verify_hdl)(u8 *, u8 *);                                  /* 退出校验阶段 */
    u16(*update_boot_info_hdl)(void *priv);                             /* 同步烧写 boot_info */
    int (*tws_ota_result_hdl)(u8);                                      /* 升级结果同步 */
    int (*tws_ota_data_send_pend)(void);                                /* 等待上一包发送完成 */
    //for user chip update
    int (*tws_ota_user_chip_update_send)(u8 cmd, u8 *buf, u16 len);     /* 用户芯片升级命令同步 */
    int (*tws_ota_user_chip_update_send_data)(u8 *buf, u16 len, u16 pack_crc, void *priv); /* 用户芯片升级数据同步 */
    u32(*tws_ota_request_peer_crc_info_hdl)(void);                      /* 请求对耳 CRC 信息（bank_less 用） */
} update_op_tws_api_t;  //给tws同步升级用的接口

/**
 * @brief 获取 TWS 同步升级接口
 * @return 接口指针；若对耳未连接则返回 NULL（表示不需要同步升级）
 */
update_op_tws_api_t *get_tws_update_api(void);

/**
 * @brief 注册 TWS 同步升级用的 CRC 计算函数（主从耳算法必须一致）
 * @param crc_init_hdl CRC 初始化回调
 * @param crc_calc_hdl CRC 累加回调
 */
void tws_sync_update_crc_handler_register(void (*crc_init_hdl)(void), u32(*crc_calc_hdl)(u32 init_crc, const void *data, u32 len));

/**
 * @brief 退出 sniff 并关闭 sniff，保证升级期间链路不被低功耗打断
 */
void update_start_exit_sniff(void);

/**
 * @brief 设置/清除"正在升级"状态（会阻止系统进低功耗关机）
 * @param status 1=正在升级，0=升级结束
 */
void set_ota_status(u8 status);

/* 传输层虚表：不同升级通道（蓝牙/串口/SD卡/RCSP…）各自实现这一组文件操作，
 * 升级库的 download_loop 通过它拉取升级文件数据，从而与具体通道解耦 */
typedef struct _update_op_api_t {
    void (*ch_init)(void (*resume_hdl)(void *priv), int (*sleep_hdl)(void *priv)); /* 通道初始化，注册续传/休眠回调 */
    u16(*f_open)(void);                                     /* 打开升级文件，返回 0 成功 */
    u16(*f_read)(void *fp, u8 *buff, u16 len);              /* 读取升级数据 */
    int (*f_seek)(void *fp, u8 type, u32 offset);           /* 定位升级文件偏移 */
    u16(*f_stop)(u8 err);                                   /* 关闭升级文件 */
    int (*notify_update_content_size)(void *priv, u32 size);/* 通知待升级文件总大小 */
    void (*ch_exit)(void *priv);                            /* 通道退出清理 */
    void (*ch_exit_v2)(void *priv, update_ret_code_t *ret);
    int (*ch_update_param_fill)(UPDATA_PARM *p);
    void (*ch_jump_handle)(void);
} update_op_api_t;

/* 各通道的传输层实现（定义在升级库中） */
extern const update_op_api_t lmp_ch_update_op;   /* EDR/LMP 测试盒升级 */
extern const update_op_api_t strg_ch_update_op;  /* SD 卡/U 盘升级 */
extern const update_op_api_t rcsp_update_op;     /* RCSP（杰理 APP）升级 */

#define UPDATE_SEAGNMENT_EN		1

/* loader 下载结果 */
enum {
    UPDATE_LOADER_OK  = 1,      /* loader 下载成功 */
    UPDATE_LOADER_ERR,          /* loader 下载失败 */
};

/* 分包标志：标识当前包在整包中的位置 */
enum {
    PKT_FLAG_MIDDLE = 0,        /* 中间包 */
    PKT_FLAG_FIRST,             /* 首包 */
    PKT_FLAG_LAST,              /* 末包 */
};

//update result code bitmap
/* 错误码位图标志：置位表示 err_code 是位图而非单一错误码 */
#define UPDATE_RESULT_FLAG_BITMAP 		BIT(7)

//update result code;
/* 升级错误码：由升级库填在 update_ret_code_t.err_code，
 * 应用层在 state_cbk(UPDATE_CH_EXIT) 时读取，用于判断失败原因 */
enum {
    UPDATE_RESULT_ERR_NONE = 0,
    UPDATE_RESULT_FILE_SIZE_ERR = 0x1, 	//文件大小错误
    UPDATE_RESULT_LOADER_SIZE_ERR = 0x2, //loader大小错误
    UPDATE_RESULT_LOADER_VERIFY_ERR,    //update loader校验失败
    UPDATE_RESULT_REMOTE_FILE_HEAD_ERR, //读升级文件头错误

    UPDATE_RESULT_LOCAL_FILE_HEAD_ERR = 0x5, //读flash文件头错误
    UPDATE_RESULT_NOT_FIND_TARGET_FILE_ERR, //找不到目标文件(ota.bin找不到对应loader)
    UPDATE_RESULT_FILE_OPERATION_ERR,       //文件操作失败
    UPDATE_RESULT_FLASH_DATA_VERIFY_ERR,    //flash数据校验失败

    UPDATE_RESULT_UBOOT_NOT_MATCH = 0x09,  //UBOOT不匹配
    UPDATE_RESULT_PRODUCT_INFO_NOT_MATCH = 0x0a, //芯片型号不匹配
    UPDATE_RESULT_EX_DSP_UPDATE_ERR,		//外部IC升级出错;
    UPDATE_RESULT_CFG_UPDATE_ERR,			//配置升级出错

    UPDATE_RESULT_FLASH_ERASE_ERR = 0x0d,	  //flash 擦失败(可能是写保护)
    UPDATE_RESULT_REMOTE_FILE_NOT_MATCH,      //升级文件不匹配
    UPDATE_RESULT_ANC_CFG_UPDATE_ERR,         //ANC配置升级出错
    UPDATE_RESULT_ANC_COEF_UPDATE_ERR = 0x10, //ANC配置升级出错

    UPDATE_RESULT_OTA_TWS_NO_RSP,             //对耳同步升级传输数据没有回复
    UPDATE_RESULT_RESOURCE_LIMIT,			  //资源不足
    UPDATE_RESULT_OTA_TWS_START_ERR,          //对耳启动升级失败
    UPDATE_RESULT_OTA_TWS_CRC_ERROR,          //对耳校验失败

    UPDATE_RESULT_OTA_APP_EXIT = 0x15,        //升级过程APP强制退出
    UPDATE_RESULT_TWS_NO_CONNECT,             //对耳未连接
    UPDATE_RESULT_READ_REMOTE_FILE_ERR,       //读取不到远端数据
    UPDATE_RESULT_UFW_FLASH_HEAD_CRC_ERR,     //校验远端文件里的FLASH_HEAD失败

    UPDATE_RESULT_UFW_CODE_HEAD_CRC_ERR = 0x19,      //校验远端文件里的APP_CODE_HEAD失败
    UPDATE_RESULT_UFW_ALGIN_OF_OFFSET_MATCH_ERR,  //升级文件中找不到和本地对齐和偏移方式一致的文件
    UPDATE_RESULT_UFW_CANNOT_FIND_VM_AREA,  //升级文件中找不到vm区域信息
    UPDATE_RESULT_LOADER_HEAD_CRC_ERR,      //校验LOADER_HEAD失败，检查ota.bin前面数据是否为00

    UPDATE_RESULT_LOADER_WRITE_ERR = 0x1d,         //写loader失败
    UPDATE_RESULT_DUALBANK_GET_UFW_APP_HEAD_ERR,   //双备份获取远端APP_head失败
    UPDATE_RESULT_DUALBANK_GET_LOCAL_APP_HEAD_ERR, //双备份获取本地APP_head失败
    UPDATE_RESULT_DUALBANK_APP_HEAD_NOT_MATCH,     //双备份本地和远端APP分解线不匹配

    UPDATE_RESULT_LOCAL_VM_NOT_ENOUGH_FOR_LOADER_SIZE = 0x21,	//本地vm大小不足加载loader code(需缩小loader code的大小)
    UPDATE_RESULT_REMOTE_VM_NOT_ENOUGH_FOR_LOADER_SIZE,  //升级文件vm大小无法适配loader code(减少升级文件可解决)

    //蓝牙相关err
    UPDATE_RESULT_BT_UPDATE_OVER = 0x23,    /* 蓝牙升级结束（非错误） */
    UPDATE_RESULT_BT_UPDATE_KEY_ERR,        /* 蓝牙升级密钥错误 */
    UPDATE_RESULT_BT_UPDATE_CONNECT_ERR,    /* 蓝牙升级连接错误 */

    //IDU安全固件升级
    UPDATE_RESULT_IDU_HEAD_CHECK_FAIL = 0x60,   /* IDU 固件头校验失败 */
    UPDATE_RESULT_IDU_FHEAD_CHECK_FAIL,         /* IDU 固件头校验失败 */
    UPDATE_RESULT_IDU_WRITE_ADDR_ERR,           /* IDU 写入地址错误 */
    UPDATE_RESULT_IDU_APP_BOOT_INFO_CHECK_ERR,  /* IDU app boot_info 校验错误 */
    UPDATE_RESULT_IDU_APP_VERIFY_ERR,           /* IDU app 校验失败 */

    /* 兜底错误码：失败路径未细分具体原因时使用 */
    UPDATE_RESULT_INTERNAL_ERR = 0x65,
};

/**
 * @brief 获取本次升级结束时的错误码
 *
 * 由升级库在每次升级开始时清零，由 update_stop() 在失败路径上写入。
 * 外部也可以在 UPDATE_CH_EXIT 回调的 update_ret_code_t.err_code 中拿到同样的值。
 * @return UPDATE_RESULT_xxx；0 表示没有错误
 */
u8 update_get_err_code(void);

/**
 * @brief 把 UPDATE_RESULT_xxx 错误码转换成可读字符串，便于日志打印
 * @param code 错误码（带不带 UPDATE_RESULT_FLAG_BITMAP 均可）
 * @return 静态字符串，不会返回 NULL
 */
const char *update_result_str(u8 code);

#include "system/task.h"
/* 升级任务内部使用的完整上下文（升级库内部用，应用层一般不直接操作） */
typedef struct _update_type_info_t {
    int type;                                           /* 升级方式 UPDATA_TYPE */
    u8  task_en;                                        /* 是否由升级库创建任务 */
    void (*cb)(void *priv, int type, u8 cmd);           /* 通用命令回调 */
    void *cb_priv;                                      /* 回调私有数据 */
    update_op_api_t *p_op_api;                          /* 传输层虚表 */
    void (*common_state_cbk)(int type, u32 status, u32 code); /* 公共状态回调 */
    OS_SEM update_sem;                                  /* 同步信号量 */
} update_type_info_t;

/* 启动一次升级的入参：各升级通道填好后调用 app_active_update_task_init() */
typedef struct _update_mode_info_t {
    s32 type;                                           /* 升级方式 UPDATA_TYPE */
    void (*state_cbk)(int type, u32 status, void *priv);/* 本通道的状态回调，priv 为 update_ret_code_t* */
    const update_op_api_t *p_op_api;                    /* 传输层虚表 */
    u8 task_en;                                         /* 是否由升级库创建任务 */
} update_mode_info_t;

/* 通道成功上报信息：在 UPDATE_CH_SUCESS_REPORT 状态由库填好，
 * 单备份流程靠它拿到 loader 地址与参数写入回调，才能跳转 loader */
typedef struct _succ_report_t {
    u32 loader_saddr;                                   /* loader 在 Flash 中的起始地址 */
    u32 priv_param;                                     /* 私有参数 */
    s32(*update_param_write_hdl)(u32 priv, u8 *buf, u16 len); /* 把 UPDATA_PARM 写入 Flash 的回调 */
} succ_report_t;

// #define UPDATE_DEV_NULL			0
// #define UPDATE_BT_LMP_EN		BIT(0)
// #define UPDATE_STORAGE_DEV_EN	BIT(1)
// #define UPDATE_UART_EN			BIT(2)
// #define UPDATE_APP_EN	     	BIT(3)   //包括APP升级还有其他升级方式，如串口升级（非测试盒方式）
// #define UPDATE_BLE_TEST_EN		BIT(4)

/* 用户自定义目标升级接口（V1，主动拉取模式）：
 * 用于升级外部 IC / 预留区文件等"非主固件"内容 */
typedef struct _user_chip_update_t {
    const s8 *file_name;                                /* 目标文件名 */
    int (*update_init)(void *priv, const update_op_api_t *file_ops); /* 初始化 */
    int (*update_get_len)(void);                        /* 获取待升级数据长度 */
    int (*update_loop)(void *priv);                     /* 升级循环（在任务中反复调用） */
    u32 retry_cnt;
    int (*update_release)(void *priv);
} user_chip_update_t;

/* 用户目标升级的描述信息：告诉升级库目标是谁、多大、放哪 */
typedef struct _user_chip_info_t {
    union {
        struct {
            u32 file_addr;                              /* 源文件地址 */
        };
        struct {
            u32 addr;                                   /* 目标地址 */
        };
    };
    u32 len;                                            /* 数据长度 */
    union {
        u16 crc;                                        /* 数据 CRC */
        u16 files_info_len;                             /* 文件信息长度 */
    };
    u32 dev_addr;                                       /* 器件地址 */
    u8 type;                                            /* 目标类型 */
    u8 name[16];                                        /* 目标名 */
    void *priv;                                         /* 私有数据 */
} user_chip_update_info_t;

/* 用户自定义目标升级接口（V2）：在 V1 基础上增加"被动写入"和"断点续传"能力，
 * 适合由上层协议（如第三方 OTA）主动推数据的场景 */
typedef struct _user_chip_update_v2_t {
    u32 retry_cnt;                                      /* 重试次数 */
    int (*update_init)(void *priv, const update_op_api_t *file_ops, u8 type, u8 *file_name, int (*update_info_get)(u8 type, user_chip_update_info_t *info, void *priv)); /* 主动模式初始化 */
    int (*update_get_len)(void);                        /* 获取待升级数据长度 */
    int (*update_loop)(void *priv);                     /* 主动模式升级循环 */
    int (*update_release)(void *priv);                  /* 释放资源 */
    void *(*update_passive_init)(void *priv, u32 one_len, u8 type, u8 *file_name, int (*update_info_get)(u8 type, user_chip_update_info_t *info, void *priv)); /* 被动模式初始化，返回写上下文 */
    int (*update_passive_write_init)(void *priv, void *node);   /* 被动模式写初始化 */
    int (*update_passive_write)(void *priv, void *node, u8 *buff, u32 len); /* 被动模式写入数据 */
    int (*update_passive_verify)(void *priv, void *node);       /* 被动模式校验 */
    /* 断点续传(模型A): 重建写上下文并把写指针/擦除水位定位到文件内偏移offset,
     * offset由适配层保证为对齐回退点(器件地址4K对齐), 返回非0表示无法续传 */
    int (*update_passive_resume)(void *priv, void *node, u32 offset);
} user_chip_update_v2_t;

typedef struct _update_size_t {
    u8 type;
} update_type_t;

/* 长度查询类型：决定 update_get_len() 返回哪一部分的长度 */
enum UPDATE_SIZE_TYPE {
    UPDATE_LEN_TYPE_CONTENT = 0,    /* 内容长度 */
    UPDATE_LEN_TYPE_LOADER,         /* loader 长度 */
    UPDATE_LEN_TYPE_EX_IC,          /* 外部 IC 固件长度 */
};

/* 升级速度优化选项 */
enum UPDATE_SPEED_OPTIMIZE_TPYE {
    UPDATE_SPEED_WRITE_REQ_ASYNC,   /* 异步写请求 */
    UPDATE_SPEED_CACHE_EN,          /* 写缓存使能 */
};

#define UPDATE_SPEED_OPTIMIZE_EN	1
#define USER_FILE_UPDATE_V2_EN		1
#define TCFG_SFC_ENCRY_ENABLE               0 // 是否加密写和解密读 //temp, todo...
#define FLASH_PROTECT_OPT_BEFORE_UPDATE		1 // 写保护 //temp, todo...

#if USER_FILE_UPDATE_V2_EN
/**
 * @brief 注册用户目标升级 V2 接口（主动模式）
 * @param user_update_v2_ins 接口实例
 */
void register_user_chip_update_v2_handle(const user_chip_update_v2_t *user_update_v2_ins);

/**
 * @brief 注册用户目标升级 V2 接口（被动模式）
 * @param user_update_v2_ins 接口实例
 */
void register_user_chip_passive_update_v2_handle(const user_chip_update_v2_t *user_update_v2_ins);

/**
 * @brief 被动模式用户目标升级初始化
 * @param pinfo 目标文件信息
 * @return 0 成功，其他失败
 */
int pupdate_user_chip_init(struct userfile_info *pinfo);

/**
 * @brief 被动模式用户目标升级释放
 * @return 0 成功，其他失败
 */
int pupdate_user_chip_release(void);

/**
 * @brief 被动模式用户目标升级写入数据
 * @param buff 数据缓冲区
 * @param len  数据长度
 * @return 0 成功，其他失败
 */
int pupdate_user_chip_write(u8 *buff, u32 len);

/**
 * @brief 被动模式用户目标升级校验
 * @return 0 成功，其他失败
 */
int pupdate_user_chip_verify(void);

#endif

/**
 * @brief 注册用户目标升级接口（V1）
 * @param user_update_ins 接口实例
 */
void register_user_chip_update_handle(const user_chip_update_t *user_update_ins);

/**
 * @brief RCSP 升级的 loader 下载初始化（内部会调 app_active_update_task_init）
 * @param update_type 升级方式 UPDATA_TYPE
 * @param result_cbk  结果回调
 */
void rcsp_update_loader_download_init(int update_type, void (*result_cbk)(void *priv, u8 type, u8 cmd));

/**
 * @brief 【核心入口】启动一次主动式升级
 *
 * 升级库据此创建/驱动升级任务，内部按配置选择以下之一：
 *   single_bank_update_loop      单备份
 *   dual_bank_update_loop        双备份
 *   dual_bank_less_update_loop   双备份(bank_less，压缩/差分)
 *   norflash_update_loop         loader 在外部 NorFlash
 * 升级过程中通过 info->p_op_api 拉数据，通过 info->state_cbk 回报状态。
 *
 * @param info 升级入参，见 update_mode_info_t
 * @return 0 成功，其他失败
 */
int app_active_update_task_init(update_mode_info_t *info);

/**
 * @brief 校验升级文件（ufw）是否合法
 * @param ufw_addr 升级文件在 Flash 中的地址
 * @param ufw_read 读 Flash 回调
 * @return 0 成功，其他失败
 */
int update_file_verify(u32 ufw_addr, s32(*ufw_read)(void *buf, u32 addr, u32 len));

/**
 * @brief 获取当前双备份升级已写入的偏移
 * @return 已写入偏移
 */
u32 dual_bank_curr_write_offset_get(void);

/**
 * @brief 设置双备份升级的写入偏移（用于断点续传恢复）
 * @param offset 偏移量
 * @return 0 成功，其他失败
 */
int dual_bank_curr_write_offset_set(u32 offset);

/**
 * @brief 异步发起一次写请求（速度优化用）
 * @return 0 成功，其他失败
 */
int update_write_req_async(void);

/**
 * @brief 设置写缓存长度（速度优化用）
 * @param cache_len 缓存长度
 * @return 0 成功，其他失败
 */
int update_write_cache_len_set(u32 cache_len);

//==========================================================//
//  		           获取升级进度信息                     //
//注意: 只有双备份升级可以获取该信息                        //
//==========================================================//
/* 升级进度信息（仅双备份升级可用） */
typedef struct _update_percent_info {
    u32 total_len;  //固件总升级大小
    u32 finish_len; //当前完成升级大小
    u32 percent;    //当前进度百分比
} update_percent_info;

//注册升级进度更新回调函数:
/**
 * @brief 注册升级进度更新回调（进度变化时由升级库回调）
 * @param handle 进度回调
 */
void register_update_percent_info_callback_handle(void (*handle)(update_percent_info *info));

//查询当前升级进度信息:
/**
 * @brief 查询当前升级进度
 * @param info 进度信息回填
 */
void update_percent_info_query(update_percent_info *info);

/* 多合一升级文件（mutil ufw）中的单个子文件描述 */
typedef struct _MUTIL_UFW_INFO {
    u16 ufw_crc;                /* 子文件 CRC */
    u32 ufw_addr;               /* 子文件在 Flash 中的地址 */
    u32 ufw_len;                /* 子文件长度 */
    char name[16];              /* 子文件名 */
} mutil_ufw_info;

/**
 * @brief 在升级文件中查找并校验目标文件
 * @param fd   文件句柄
 * @param info 目标文件信息
 * @return 0 成功，其他失败
 */
u32 update_target_check(void *fd, void *info);
/**
 * @brief 蓝牙升级设置偏移地址（用于续传）
 * @param offset 偏移量
 */
void bt_update_set_offset_addr(u32 offset);

/* 升级特性开关 */
enum {
    CONFIG_UPDATE_FEATRUES_CONTENT_COMPARE_EN = 0,  /* 内容比对使能 */
    CONFIG_UPDATE_FEATRUES_PUSH_LOADER_ONLY_EN,
    CONFIG_UPDATE_FEATRUES_UPDATE_RES_ONLY_EN,
};

#endif /*_UPDATE_LOADER_DOWNLOAD_H_*/

