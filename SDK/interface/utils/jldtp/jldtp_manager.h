#ifndef JLDTP_MANAGER_H
#define JLDTP_MANAGER_H


#include "jldtp/jldtp_multi_channel.h"
#include "jldtp/jldtp_channel_ids.h"

enum {
    MULTI_CHIP_ID_1 = 0,
    MULTI_CHIP_ID_2,
    MULTI_CHIP_ID_3,
    MULTI_CHIP_ID_4,
};	// 芯片ID


enum jldtp_cmd {
    JLDTP_CMD_BEGIN = 20,
    JLDTP_CMD_TWS_ADDR,				// TWS地址，用于设置TWS配对地址
    JLDTP_CMD_ENTER_MODE,			// 主机进入非蓝牙模式时从机收到
    JLDTP_CMD_EXIT_MODE,			// 主机退出非蓝牙模式时从机收到
    JLDTP_CMD_OPEN_AUDIO_PLAYER,	// 从机开启JLDTP音频播放器
    JLDTP_CMD_CLOSE_AUDIO_PLAYER,	// 从机关闭JLDTP音频播放器
    JLDTP_CMD_BT_STATUS = 0xa0,
    JLDTP_CMD_BT_MAP = 0xa1,

}; // JLDTP命令

/* 传输类型宏（供预处理器 #if 使用，enum值在 #if 中不可用） */
#define CHIP_CONN_TYPE_UART     0
#define CHIP_CONN_TYPE_SPI      1

struct multi_chip_conn_config {
    u8 role;                     // JLDTP_MASTER / JLDTP_SLAVE
    u8 remote_chip_id;           // MULTI_CHIP_ID_1~4
    u16 mtu_size;                // 传输MTU大小
    void *periph_cfg;            // 外设配置指针
};

/**
 * @brief JLDTP硬件初始化
 *
 * @param configs multi_chip_conn_config
 * @param config_num multi_chip_conn_config结构体的数量
 *
 * @return 0
 */
int jldtp_manager_init(const struct multi_chip_conn_config *configs, u8 config_num);

/**
 * @brief JLDTP硬件资源释放
 */
void jldtp_manager_deinit(void);

/**
 * @brief JLDTP控制器启动
 * 需要先调用jldtp_manager_init进行硬件初始化后，在主任务中调用该函数进行功能开启
 */
void jldtp_manager_start();

/**
 * @brief 获取对应chip id的串口通道句柄
 *
 * @param chip_id 芯片ID，见枚举MULTI_CHIP_ID
 *
 * @return jldtp_mc_handle_t 串口多通道句柄
 */
jldtp_mc_handle_t jldtp_manager_get_mc_handle(u8 chip_id);

jldtp_handle_t jldtp_manager_get_dtp_handle(u8 chip_id);
/**
 * @brief jldtp发送命令和简单u32参数（常用于短数据）
 *
 * @param chip_id 芯片ID，见枚举MULTI_CHIP_ID
 * @param jldtp_cmd
 * @param arg u32
 *
 * @return jldtp_result_t
 */
int jldtp_manager_send_msg(u8 chip_id, enum jldtp_cmd cmd, u32 arg);

/**
 * @brief jldtp发送命令和数据（常用于长数据和根据mtu配置的需要分包的数据）
 *
 * @param chip_id 芯片ID，见枚举MULTI_CHIP_ID
 * @param jldtp_cmd
 * @param data 数据
 * @param len 数据长度
 *
 * @return jldtp_result_t
 */
int jldtp_manager_send_data(u8 chip_id, enum jldtp_cmd cmd, u8 *data, u16 len);

/**
 * @brief 获取对应的芯片ID设置的通讯角色，仅主机才能给从机主动发信息
 *
 * @param chip_id 芯片ID，见枚举MULTI_CHIP_ID
 *
 * @return role 详细见interface/utils/jldtp/jldtp.h的角色定义，如：JLDTP_MASTER
 */
int jldtp_manager_get_role(u8 chip_id);

/**
 * @brief 给对应的芯片ID设置通讯角色，仅主机才能给从机主动发信息
 *
 * @param chip_id 芯片ID，见枚举MULTI_CHIP_ID
 * @param role 详细见interface/utils/jldtp/jldtp.h的角色定义，如：JLDTP_MASTER
 */
void jldtp_manager_set_role(u8 chip_id, u8 role);

/**
 * @brief 设置chip_id的通讯通道配置信息
 *
 * @param chip_id 芯片ID，见枚举MULTI_CHIP_ID
 *
 * @return jldtp_channel_t 串口通道句柄
 */
jldtp_channel_t jldtp_manager_open_channel(u8 chip_id, jldtp_channel_config_t *config);

/**
 * @brief 通知对端关闭DAC
 * 常用于同步开关声音
 */
void jldtp_audio_close(void);

/**
 * @brief 通知对端开启DAC
 * 常用于同步开关声音
 */
void jldtp_audio_open(void);


/* ======================== JLDTP 统一测试接口 ======================== */

/** @brief 启用 JLDTP 统一测试（默认关闭，不区分SPI/UART）
 *  测试内容：
 *    - 带宽统计 (bps)
 *    - 响应时间 (avg / min / max)
 *    - 包长 512 到 MTU 分5组,每组测10次,做统计
 *    - 测试期间暂停心跳/控制帧,仅传输数据帧
 */
#define JLDTP_TEST_ENABLE 0

#if JLDTP_TEST_ENABLE

void jldtp_test_init(jldtp_handle_t handle, u8 role, u16 mtu);
void jldtp_test_deinit(void);

#if 0
/* SPI 传输层 ISR 时序测试 GPIO 翻转宏（逻辑分析仪用） */
#define JLDTP_TEST_GPIO_TOGGLE_PA8()  do { JL_PORTA->OUT ^= BIT(8); } while(0)
#define JLDTP_TEST_GPIO_TOGGLE_PA9()  do { JL_PORTA->OUT ^= BIT(9); } while(0)
#define JLDTP_TEST_GPIO_TOGGLE_PA10()  do { JL_PORTA->OUT ^= BIT(10); } while(0)
#else
#define JLDTP_TEST_GPIO_TOGGLE_PA8()
#define JLDTP_TEST_GPIO_TOGGLE_PA9()
#define JLDTP_TEST_GPIO_TOGGLE_PA10()
#endif

#endif /* JLDTP_TEST_ENABLE */

#endif

