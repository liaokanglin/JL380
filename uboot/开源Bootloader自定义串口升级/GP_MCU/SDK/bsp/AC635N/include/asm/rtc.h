/**
 * @file rtc.h
 * @brief rtc模块头文件
 * @author chengzeqiang@zh-jieli.com
 * @version V1.0
 * @date 2021-07-30
 */
#ifndef __RTC_H__
#define __RTC_H__

#include "typedef.h"

/**@enum
 * @brief 定义R3唤醒源的类型
 */
enum {
    R3_WKUP_SRC_ALM = 0,		///< 闹钟唤醒
    R3_WKUP_SRC_FLAG,
    R3_WKUP_SRC_PORT = 3,		///< 端口唤醒
    R3_WKUP_SRC_512HZ,  		///< 512Hz时基唤醒
    R3_WKUP_SRC_64HZ,   		///< 64Hz时基唤醒
    R3_WKUP_SRC_2HZ,    		///< 2Hz时基唤醒
    R3_WKUP_SRC_1HZ,    		///< 1Hz时基唤醒
};

/**@struct sys_time
 * @brief 定义存储rtc时间信息结构体
 */
struct sys_time {
    u16 crc;		///< 校验位
    u16 year;		///< 年份
    u8 month;		///< 月份
    u8 day; 		///< 日期
    u8 hour;		///< 小时
    u8 min;			///< 分钟
    u8 sec;			///< 秒
};

/**@struct rtc_data
 * @brief 定义rtc模块配置结构体
 */
struct rtc_data {
    struct sys_time *default_sys_time;			///< 初始默认时间
    struct sys_time *default_alarm;				///< 初始默认闹钟时间
    void (*cbfun)(u8);							///< 闹钟唤醒回调函数,若不用可填NULL
    u8 clk_sel;									///< 选择时钟源 1:32k 2:BTOSC_24M 3:BTOSC_12M
    u8 ldo_in;									///< 选择内置LDO
};




/**
 * @brief rtc模块初始化
 *
 * @param arg : rtc参数配置结构体
 *
 * @return 0 成功
 */
int rtc_init(struct rtc_data *arg);

/**
 * @brief 闹钟控制开关
 *
 * @param set_alarm	: 0为关闭闹钟，1为开启闹钟
 */
void rtc_set_alarm_ctrl(u8 set_alarm);

/**
 * @brief 配置rtc时间
 *
 * @param curr_time : 需写入的rtc时间结构体
 */
void rtc_write_time(struct sys_time *curr_time);

/**
 * @brief 读取rtc时间
 *
 * @param curr_time : 存放读取时间的rtc时间结构体
 */
void rtc_read_time(struct sys_time *curr_time);

/**
 * @brief 配置闹钟时间
 *
 * @param alarm_time : 需配置的闹钟时间
 */
void rtc_write_alarm(struct sys_time *alarm_time);

/**
 * @brief 读取闹钟时间
 *
 * @param alarm_time : 存放读取闹钟的rtc结构体
 */
void rtc_read_alarm(struct sys_time *alarm_time);

/**
 * @brief 打印当前rtc时间
 */
void rtc_time_dump(void);

#endif // __RTC_H__
