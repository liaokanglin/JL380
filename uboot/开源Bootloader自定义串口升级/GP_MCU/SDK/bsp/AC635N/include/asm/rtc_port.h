#ifndef __RTC_PORT_H__
#define __RTC_PORT_H__

#include "typedef.h"
#include "asm/gpio.h"

#define IO_PORT_PR_00               (IO_MAX_NUM + 0)
#define IO_PORT_PR_01               (IO_MAX_NUM + 1)
#define IO_PORT_PR_02               (IO_MAX_NUM + 2)
#define IO_PORT_PR_03               (IO_MAX_NUM + 3)
#define IO_PORT_PR_04               (IO_MAX_NUM + 4)

#define GPIOR                       (IO_MAX_NUM)
#define GPIOUSB                     (IO_MAX_NUM + USB_IO_OFFSET)
#define GPIOP33                     (IO_MAX_NUM + P33_IO_OFFSET)

/**
 * @brief 配置RTC_IO的DIR(PR0 PR1)
 *
 * @param port : 0:PR0 1:PR1
 *
 * @return
 */
int rtc_port_pr_in(u8 port);

/**
 * @brief 读取RTC_IO的输入值(PR0 PR1)
 *
 * @param port : 0:PR0 1:PR1
 *
 * @return : 0:低电平 1:高电平
 */
int rtc_port_pr_read(u8 port);

/**
 * @brief 配置RTC_IO的输出值(PR0 PR1)
 *
 * @param port : 0:PR0 1:PR1
 * @param on : 输出值
 *
 * @return 0:成功 非0:失败
 */
int rtc_port_pr_out(u8 port, bool on);

/**
 * @brief 配置RTC_IO强驱动(PR0 PR1)
 *
 * @param port : 0:PR0 1:PR1
 * @param on : 是否强驱动
 *
 * @return 0:成功 非0:失败
 */
int rtc_port_pr_hd(u8 port, bool on);

/**
 * @brief 配置RTC_IO上拉(PR0 PR1)
 *
 * @param port : 0:PR0 1:PR1
 * @param on : 是否上拉
 *
 * @return 0:成功 非0:失败
 */
int rtc_port_pr_pu(u8 port, bool on);

/**
 * @brief 配置RTC_IO下拉(PR0 PR1)
 *
 * @param port : 0:PR0 1:PR1
 * @param on : 是否下拉
 *
 * @return 0:成功 非0:失败
 */
int rtc_port_pr_pd(u8 port, bool on);

/**
 * @brief 配置RTC_IO的die(PR0 PR1)
 *
 * @param port : 0:PR0 1:PR1
 * @param on : die
 *
 * @return 0:成功 非0:失败
 */
int rtc_port_pr_die(u8 port, bool on);

/**
 * @brief 配置RTC_IO为唤醒口(PR0 PR1)
 *
 * @param port : 0:PR0 1:PR1
 * @param en : 是否作为唤醒口
 *
 * @return 0:成功 非0:失败
 */
int rtc_port_pr_wkup_en_port(u8 port, bool en);

/**
 * @brief 配置RTC_IO边沿唤醒(PR0 PR1)
 *
 * @param port : 0:PR0 1:PR1
 * @param up_down : 0:上升沿 1:下降沿
 *
 * @return 0:成功 非0:失败
 */
int rtc_port_pr_wkup_edge(u8 port, bool up_down);

/**
 * @brief 清除RTC_IO唤醒pnd标记(PR0 PR1)
 *
 * @param port : 0:PR0 1:PR1
 *
 * @return 0:成功 非0:失败
 */
int rtc_port_pr_wkup_clear_pnd(u8 port);

int __rtc_port_pr_wkup_clear_pnd();


#endif // __RTC_API_H__
