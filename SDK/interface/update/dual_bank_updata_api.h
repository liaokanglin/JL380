#ifndef _DUAL_BANK_API_H_
#define _DUAL_BANK_API_H_

/*===========================================================================
 * 双备份升级 API（V1 版本）
 *
 * 双备份升级的整体思路：
 *   1. dual_bank_passive_update_init()    —— 告知新固件的 CRC/大小，初始化升级任务
 *   2. dual_bank_update_allow_check()     —— 确认另一块 bank 空间够不够
 *   3. dual_bank_update_write()           —— 边收边写"另一块 bank"（被动写入）
 *   4. dual_bank_update_verify()          —— 回读新 bank 做 CRC 校验
 *   5. dual_bank_update_burn_boot_info()  —— ★ 烧 boot_info，标记新 bank 有效
 *   6. cpu_reset()                        —— 复位后由 boot 代码按 boot_info 切换到新 bank
 *
 * 与 V2 的关系：
 *   打开 ROM_SECURE_BOOT 时本文件直接转发到 dual_bank_updata_api_v2.h；
 *   V2 在 V1 基础上增加了断点续传、静默升级(boot_info 暂存)、暂停回调等能力。
 *   V2 头里提供了一组 static inline 的 V1 兼容封装
 *   （见 dual_bank_updata_api_v2.h 的 DUAL_BANK_PASSIVE_V1_PORTING_V2）。
 *===========================================================================*/

#ifdef ROM_SECURE_BOOT
#include "dual_bank_updata_api_v2.h"
#else


/* @brief:Api for getting the buffer size for temporary storage
 */
/**
 * @brief 获取被动升级所需的最大临时缓存大小
 * @return 需要的缓存字节数
 */
u32 get_dual_bank_passive_update_max_buf(void);

/* @brief:Initializes the update task,and setting the crc value and file size of new fw;
 * @param fw_crc:crc value of new fw file
 * @param fw_size:total size of new fw file
 * @param priv:reserved
 * @param max_ptk_len: Supported maxium length of every programming,it decides the max size of programming every time
 */
/**
 * @brief 初始化被动升级任务，并设置新固件的 CRC 与文件大小
 *
 * 调用后升级库才开始接受 dual_bank_update_write() 写入的数据。
 * 上层协议（第三方 OTA / TWS 同步升级）在收到"开始升级"命令时调用。
 *
 * @param fw_crc      新固件文件的 CRC 值
 * @param fw_size     新固件文件的总大小
 * @param max_pkt_len 单次编程支持的最大长度，决定每次写入的最大数据量
 * @param priv        保留参数
 * @return 0 成功，其他失败
 */
u32 dual_bank_passive_update_init(u32 fw_crc, u32 fw_size, u16 max_pkt_len, void *priv);

/* @brief:exit the update task
 * @param priv:reserved
 */
/**
 * @brief 退出被动升级任务，释放相关资源
 *
 * 升级失败、被中止、或升级结束复位前调用；失败退出时库内部还会擦掉写脏的 bank。
 *
 * @param priv 保留参数
 * @return 0 成功，其他失败
 */
u32 dual_bank_passive_update_exit(void *priv);

/* @brief:Judge whether enough space for new fw file
 * @note: it should be called after dual_bank_passive_update_init(...);
 * @param fw_size:fw size of new fw file
 */
/**
 * @brief 判断另一块 bank 是否有足够空间存放新固件
 * @note 必须在 dual_bank_passive_update_init() 之后调用
 * @param fw_size 新固件文件大小
 * @return 0 表示空间足够，其他表示不足或出错
 */
u32 dual_bank_update_allow_check(u32 fw_size);


/* @brief:copy the data to temporary buffer and notify task to write non-volatile storage
 * @param data:the pointer to download data
 * @param len:the length to download data
 * @param write_complete_cb:callback for programming done,return 0 if no err occurred
*/
/**
 * @brief 把收到的数据拷入临时缓冲区，并通知升级任务写入 Flash
 *
 * 带擦除流程：写之前会先擦除对应区域，因此升级期间会有明显阻塞（不适合边升级边播歌）。
 *
 * @param data              收到的升级数据
 * @param len               数据长度
 * @param write_complete_cb 编程完成回调，无错误返回 0
 * @return 0 成功，其他失败
 */
u32 dual_bank_update_write(void *data, u16 len, int (*write_complete_cb)(void *priv));

/**
 * @brief 只写不擦（配合升级前预擦除使用，即"边升级边播歌"）
 *
 * 需配合 support_dual_bank_update_no_erase 使用：开机时先整块擦除待升级 bank，
 * 升级过程中本接口只做写入，不会阻塞音频播放。
 *
 * @param data              收到的升级数据
 * @param len               数据长度
 * @param write_complete_cb 编程完成回调，无错误返回 0
 * @return 0 成功，其他失败
 */
u32 dual_bank_update_write_only(void *data, u16 len, int (*write_complete_cb)(void *priv));

/* @brief: caculate all the data had flashed,and compare with the cre value intializeed when update init;
 * @crc_init_hdl:if it equals NULL,use internal implementation(CRC16-CCITT Standard);otherwise,use user's customization;
 * @crc_calc_hdl:if it equals NULL,use internal implementation(CRC16-CCITT Standard);otherwise,use user's customization;
 * @verify_result_hdl:when the verification completed,this callback for result notification;
 *                    if crc_res equals 1,crc verification passed,if 0,the verification failed.
*/
/**
 * @brief 回读已写入的固件并计算 CRC，与初始化时传入的 fw_crc 比对
 *
 * @param crc_init_hdl       CRC 初始化回调；传 NULL 使用内部实现（CRC16-CCITT）
 * @param crc_calc_hdl       CRC 累加回调；传 NULL 使用内部实现（CRC16-CCITT）
 * @param verify_result_hdl  校验完成回调，calc_crc 为 1 表示校验通过，0 表示失败
 * @return 0 成功，其他失败
 */
u32 dual_bank_update_verify(void (*crc_init_hdl)(void), u32(*crc_calc_hdl)(u32 init_crc, const void *data, u32 len), int (*verify_result_hdl)(int calc_crc));


/* @brief:After the new fw verification succeed,call this api to program the new boot info for new fw
 * @param burn_boot_info_result_hdl:this callback for error notification
 *                                  if err equals 0,the operate to burn boot info succeed,other value means to fail.
 */
/**
 * @brief 【关键步骤】校验通过后，烧写新固件的 boot_info
 *
 * boot_info 记录了"该从哪块 bank 启动"。烧写成功后复位，boot 代码即会切到新 bank。
 * 这一步之前失败都只是本次升级作废，老固件不受影响。
 *
 * @param burn_boot_info_result_hdl 结果回调，err 为 0 表示烧写成功
 * @return 0 成功，其他失败
 */
u32 dual_bank_update_burn_boot_info(int (*burn_boot_info_result_hdl)(int err));

/* 指定要清除 boot_info 的 bank */
enum {

    CLEAR_APP_RUNNING_BANK = 0,     /* 清除"当前运行 bank"的 boot_info：复位后会切到另一块 bank */
    CLEAR_APP_UPDATE_BANK,          /* 清除"待升级 bank"的 boot_info：作废本次升级 */
};

/* @brief:this api for erasing the boot info of specific bank,it should be called much carefully
 * @param type:it decides which bank's boot info would be erased;
 *             clean the boot info of running bank and call system_reset,system will run the other bank if available;
 */
/**
 * @brief 擦除指定 bank 的 boot_info（慎用）
 *
 * 典型用途：TWS 对耳同步升级时，若对耳确认失败，清掉待升级 bank 的 boot_info
 * 以避免左右耳固件版本不一致。
 *
 * @param type 取值见上面枚举；清除运行 bank 后配合复位可切到另一块 bank
 * @return 0 成功，其他失败
 */
int flash_update_clr_boot_info(u8 type);

/* @brief:this api for user read flash data to calculate crc
 * @param offset: the offset relative to update area
          read_buf: user data buffer
          read_len: read length
   @returns: Actual read length
 */
/**
 * @brief 读取待升级区域的数据，供上层自行计算 CRC
 * @param offset   相对于升级区域的偏移
 * @param read_buf 用户数据缓冲区
 * @param read_len 期望读取长度
 * @return 实际读取到的长度
 */
u32 dual_bank_update_read_data(u32 offset, u8 *read_buf, u32 read_len);

/**
 * @brief 不依赖外部 CRC 的校验接口（内部自行计算并比对）
 * @param verify_result_hdl 校验结果回调，calc_crc 为 1 表示通过
 * @return 校验结果
 */
u8 dual_bank_update_verify_without_crc_new(int (*verify_result_hdl)(int calc_crc));

/**
 * @brief 获取待升级目标地址，在调用dual_bank_passive_update_init之后使用有效
 */
u32 dual_bank_passive_update_get_target_update_addr(void);

/* 查询是否正在双备份升级 */
extern u32 dual_bank_update_exist_flag_get(void);

/**
 * @brief 获取另一块 bank 的起始地址与大小
 * @param start_addr 回填起始地址
 * @param len        回填大小
 * @return 0 成功，其他失败
 */
int dual_bank_update_info_get(u32 *start_addr, u32 *len);

/**
 * @brief 擦除另一块 bank
 * @param opt 擦除选项
 * @return 0 成功，其他失败
 */
int dual_bank_erase_other_bank(u8 opt);

/**
 * @brief 检查/清理升级区域
 *
 * opt 不同语义不同：升级前预擦（配合 no_erase 模式）用 0，
 * 升级失败后清掉写脏的区域用 1。
 *
 * @param opt 操作选项
 */
void dual_bank_check_flash_update_area(u8 opt);

#endif

#endif

