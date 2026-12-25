/*
 * BR33 仪表：软关机 + RTC 闹钟唤醒例程（手动调用，不自动启动）。
 *
 * 流程：调用 start() -> 运行 15 秒 -> 设置 15 秒后的闹钟 -> 软关机。
 * 唤醒会重新启动系统；每次启动都调用 start()，即可循环测试。
 * 闹钟从设置时开始计时，关机收尾也占用这 15 秒。
 *
 * 测试方法：
 * 1. 将本文件加入工程，开启 TCFG_APP_RTC_EN。
 * 2. 在 app_core 线程中，rtc_init()、alarm_init() 和应用初始化完成后调用：
 *      extern void dashboard_rtc_wakeup_demo_start(void);
 *      dashboard_rtc_wakeup_demo_start();
 *
 * 使用说明：
 * - 其他闹钟正常调度；如有更早到期的闹钟，设备可能提前唤醒。
 * - TCFG_AUTO_POWERON_ENABLE 应开启，以便唤醒后自动开机。
 */

#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".dashboard_rtc_wakeup_demo.data.bss")
#pragma data_seg(".dashboard_rtc_wakeup_demo.data")
#pragma const_seg(".dashboard_rtc_wakeup_demo.text.const")
#pragma code_seg(".dashboard_rtc_wakeup_demo.text")
#endif

#include "app_config.h"
#include "system/includes.h"
#include "alarm.h"
#include "poweroff.h"
#include "rtc/rtc_dev.h"
#include "asm/power_interface.h"

#if TCFG_APP_RTC_EN

#define DEMO_RUN_TIME_MS       (15 * 1000)
#define DEMO_WAKEUP_DELAY_SEC  15
#define DEMO_ALARM_INDEX       0

static u16 demo_poweroff_timer;

void dashboard_rtc_wakeup_demo_start(void);

static int demo_set_alarm(void)
{
    struct sys_time now = {0};
    struct sys_time back = {0};
    T_ALARM alarm = {0};
    u32 ret = rtc_read_time(&now);

    /* 本 SDK 已验证 rtc_read_time() 返回 0 时也能读到有效时间，
     * 因此打印返回值，并用读回的日期时间作基本范围检查。
     */
    printf("[RTC_WAKEUP_DEMO] now %d-%d-%d %d:%d:%d, ret=%u\n",
           now.year, now.month, now.day, now.hour, now.min, now.sec, ret);
    if (now.year < 2020 || now.year > 2099 ||
        now.month < 1 || now.month > 12 || now.day < 1 || now.day > 31 ||
        now.hour > 23 || now.min > 59 || now.sec > 59) {
        printf("[RTC_WAKEUP_DEMO] invalid RTC time, cancel poweroff\n");
        return -1;
    }

    alarm.index = DEMO_ALARM_INDEX;
    alarm.sw = 1;
    alarm.mode = E_ALARM_MODE_ONCE;
    alarm.time = now;
    datetime_add_seconds(&alarm.time, DEMO_WAKEUP_DELAY_SEC);

    /* 应用闹钟层会写硬件闹钟并保存 VM，也会选取最早到期的闹钟。 */
    if (alarm_add(&alarm, DEMO_ALARM_INDEX) != E_SUCCESS) {
        printf("[RTC_WAKEUP_DEMO] alarm_add failed, cancel poweroff\n");
        return -1;
    }

    rtc_read_alarm(&back);
    printf("[RTC_WAKEUP_DEMO] alarm want %d:%d:%d, readback %d:%d:%d\n",
           alarm.time.hour, alarm.time.min, alarm.time.sec,
           back.hour, back.min, back.sec);
    /* 存在更早的其他闹钟时，硬件读回时间可以与本例程的预约时间不同。 */
    return 0;
}

static void demo_poweroff(void *priv)
{
    demo_poweroff_timer = 0;
    if (demo_set_alarm()) {
        return;
    }
#if TCFG_EXT_WIFI_ENABLE
    /*
     * wifi_off 必须在 sys_enter_soft_poweroff() 之前：否则 platform_uninitcall
     * 会先关 SDIO(sd0)，WiFi 再 deinit 会 CMD52 超时，导致后续软关机卡死。
     */
    int wifi_adapter_module_power_off(void);
    wifi_adapter_module_power_off();
    os_time_dly(10);          /* 再留 100ms 给模块彻底断电 */
#endif
    printf("[RTC_WAKEUP_DEMO] enter soft poweroff\n");
    sys_enter_soft_poweroff(POWEROFF_NORMAL);
}

/* 在初始化完成后的 app_core 线程调用，定时回调也在该线程执行。 */
void dashboard_rtc_wakeup_demo_start(void)
{
    if (demo_poweroff_timer) {
        return;
    }

    printf("[RTC_WAKEUP_DEMO] boot: rtc_alarm_wakeup=%d, gpio_wakeup=%d\n",
           is_wakeup_source(PWR_RTC_WK_REASON_ALM),
           is_wakeup_source(PWR_WK_REASON_PORT_EDGE));
    printf("[RTC_WAKEUP_DEMO] run %d ms, then arm alarm +%d seconds\n",
           DEMO_RUN_TIME_MS, DEMO_WAKEUP_DELAY_SEC);
    demo_poweroff_timer = sys_timeout_add(NULL, demo_poweroff, DEMO_RUN_TIME_MS);
    if (!demo_poweroff_timer) {
        printf("[RTC_WAKEUP_DEMO] create timer failed\n");
    }
}

#endif /* TCFG_APP_RTC_EN */

