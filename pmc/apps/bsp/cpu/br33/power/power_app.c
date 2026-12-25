#include "power_interface.h"
#include "main.h"
#include "init.h"
#include "gpio.h"

#define LOG_TAG_CONST       PMU
#define LOG_TAG             "[PMU]"
#include "log.h"

/* VC30FX INT 唤醒口：本文件的 io_wkup_callback 按该 imap 分发，
 * 边沿/上下拉配置由大核的 p33_io_wakeup_port_init() 完成 */
#if TCFG_HR_SENSOR_SAMPLE_BY_IO_INT
#define HR_WKUP_GPIO        VC30FX_INT_PIN
#define HR_WKUP_IMAP        gpio_to_imap(HR_WKUP_GPIO)
#endif

/* gsensor INT 唤醒口：IO 中断取数(WTM)与静止休眠(AOI)共用同一 INT 脚 */
#if TCFG_SPORT_HEALTH_GSENSOR_EN && \
    (CONFIG_SENSOR_SLEEP_ENABLE || TCFG_GSENSOR_SAMPLE_BY_IO_INT)
#define GS_WKUP_GPIO        TCFG_GSENSOR_INT_PIN
#define GS_WKUP_IMAP        gpio_to_imap(GS_WKUP_GPIO)
#endif

/* sensorhub不配置唤醒寄存器（配置权归大核），只声明哪些 imap 的 io 唤醒归自己：
 * 表内 imap 的唤醒转发给sensorhub并清 pending，
 * 表外（主系统自己的 io 唤醒）保持 pending 唤醒主系统 */
#define WKUP_CLAIM_NUM      (MAX_WAKEUP_PORT - 1)

static u8 wkup_claim_imap[WKUP_CLAIM_NUM];
/* 引用计数：GS/HR 可能声明同一 imap（如共用 PD08），release 只减本路引用 */
static u8 wkup_claim_ref[WKUP_CLAIM_NUM];

/* gpio 编号 -> p33 imap；无对应输入通道的口（如 F 口）返回 0 */
static u32 gpio_to_imap(u32 gpio)
{
    u32 port = gpio / IO_GROUP_NUM;
    u32 pin  = gpio % IO_GROUP_NUM;

    switch (port) {
    case GPIOA_INDEX:
        return (pin <= 13) ? (PA0_IN + pin) : 0;
    case GPIOB_INDEX:
        return (pin <= 12) ? (PB0_IN + pin) : 0;
    case GPIOC_INDEX:
        return (pin <= 15) ? (PC0_IN + pin) : 0;
    case GPIOD_INDEX:
        return (pin <= 12) ? (PD0_IN + pin) : 0;
    case GPIOE_INDEX:
        return (pin <= 4)  ? (PE0_IN + pin) : 0;
    case GPIOG_INDEX:
        return (pin <= 3)  ? (PG0_IN + pin) : 0;
    case GPIOH_INDEX:
        return (pin <= 8)  ? (PH0_IN + pin) : 0;
    case GPIOP_INDEX:
        return (pin == 0)  ? PT0_IN : 0;        /* P33 输入 imap 只到 PP0 */
    default:
        return 0;
    }
}

static void wkup_filter_sync(void)
{
    u8 msg[1 + MAX_WAKEUP_PORT] = {PMU_WKUP_MSG};
    u32 cnt = 0;
    u32 i;

    for (i = 0; i < WKUP_CLAIM_NUM; i++) {
        if (wkup_claim_imap[i]) {
            msg[1 + cnt++] = wkup_claim_imap[i];
        }
    }

    if (m2p_post_msg(MSG_POWER, 0, msg, sizeof(msg)) != MSG_NO_ERROR) {
        log_warn("wkup filter sync fail, %d claim(s)", (int)cnt);
        return;
    }

    log_info("wkup filter sync: %d claim(s)", (int)cnt);
}

void p33_io_wkup_claim(u32 gpio)
{
    u32 imap;
    u32 i;

    if ((s32)gpio < 0) {
        log_error("wkup claim: invalid gpio %d", (s32)gpio);
        return;
    }
    imap = gpio_to_imap(gpio);

    if (imap == 0) {
        log_error("wkup claim: gpio %d no imap", (int)gpio);
        return;
    }

    for (i = 0; i < WKUP_CLAIM_NUM; i++) {
        if (wkup_claim_imap[i] == imap) {
            if (wkup_claim_ref[i] < 0xff) {
                wkup_claim_ref[i]++;
            }
            return;                         /* 已被声明，只加引用 */
        }
    }
    for (i = 0; i < WKUP_CLAIM_NUM; i++) {
        if (wkup_claim_imap[i] == 0) {
            wkup_claim_imap[i] = (u8)imap;
            wkup_claim_ref[i] = 1;
            wkup_filter_sync();
            return;
        }
    }

    log_error("wkup claim table full, gpio %d", (int)gpio);
}

void p33_io_wkup_release(u32 gpio)
{
    u32 imap;
    u32 i;

    if ((s32)gpio < 0) {
        log_error("wkup release: invalid gpio %d", (s32)gpio);
        return;
    }
    imap = gpio_to_imap(gpio);

    for (i = 0; i < WKUP_CLAIM_NUM; i++) {
        if (wkup_claim_imap[i] == imap) {
            if (wkup_claim_ref[i] > 1) {
                wkup_claim_ref[i]--;
                return;                     /* 还有其他使用者，保留声明 */
            }
            wkup_claim_imap[i] = 0;
            wkup_claim_ref[i] = 0;
            wkup_filter_sync();
            return;
        }
    }
}

u32 io_wkup_callback(u32 imap, P33_IO_WKUP_EDGE edge)
{
#if TCFG_SPORT_HEALTH_GSENSOR_EN && \
    (CONFIG_SENSOR_SLEEP_ENABLE || TCFG_GSENSOR_SAMPLE_BY_IO_INT)
    if (imap == GS_WKUP_IMAP) {
        task_post_msg(NULL, 1, MSG_P11_SENSOR_IRQ);
        return 1;
    }
#endif

#if TCFG_HR_SENSOR_SAMPLE_BY_IO_INT
    if (imap == HR_WKUP_IMAP) {
        task_post_msg(NULL, 1, MSG_P11_SENSOR_IRQ);
        return 1;
    }
#endif

    return 0;
}

void msys_sleep_enter_callback()
{

}

void msys_sleep_exit_callback()
{

}

void power_early_flowing()
{
    power_early_init(0);

}
/* 厂商示例：q32f 不配置 P33 唤醒寄存器，保留函数体仅作 imap/filter 报文格式参考 */
void p33_io_edge_filter_config()
{
    return;
    u8 filter[9] = {
        [0] = PMU_WKUP_MSG,
        [1] = PE4_IN,
        [2] = 0,
        [3] = 0,
        [4] = 0,
        [5] = 0,
        [6] = 0,
        [7] = 0,
        [8] = 0,
    };

    m2p_post_msg(MSG_POWER, 0, (u8 *)filter, sizeof(filter));
}

int power_later_flowing()
{
    power_later_init(0);
    /* p33_io_edge_filter_config() 不再调用：filter 表改由 p33_io_wkup_claim() 动态下发 */

    return 0;
}

late_initcall(power_later_flowing);
