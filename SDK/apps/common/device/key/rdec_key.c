#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".rdec_key.data.bss")
#pragma data_seg(".rdec_key.data")
#pragma const_seg(".rdec_key.text.const")
#pragma code_seg(".rdec_key.text")
#endif
#include "app_config.h"
#include "system/includes.h"
#include "gpio.h"
#include "rdec.h"
#include "system/timer.h"
#include "key_driver.h"
#include "rdec_key.h"

#if TCFG_RDEC_KEY_ENABLE

extern const struct rdec_platform_data rdec_key_data;
static const struct rdec_platform_data *__this = NULL;

static u32 rdec_id;

#if TCFG_UI_LOWPOWER_EN
/* 旋转也是用户活动：RDEC 事件不经过 key_driver_scan，需要主动刷新 LP 活动，
 * 否则补步后会立刻回睡，同一卡点的上升沿会被再补一步。 */
static void rdec_lp_activity(void)
{
    extern void ui_lp_set_key_down(u8 down) __attribute__((weak));
    if (ui_lp_set_key_down) {
        ui_lp_set_key_down(0);
    }
}
#else
#define rdec_lp_activity()  do {} while (0)
#endif

#if TCFG_RDEC_LP_WAKE_EN
static u8 s_rdec_wake_inited;
static u32 s_rdec_wake_gpio_a;
static u32 s_rdec_wake_gpio_b;
static volatile u8 s_rdec_wake_pending;
static volatile u32 s_rdec_wake_cnt;
static volatile u8 s_rdec_slept;
/* 进睡前 A/B 相位：bit1=A, bit0=B */
static volatile u8 s_rdec_phase_at_enter;
/* 睡眠窗口内第一个边沿：相位(1=A,2=B) 与类型(0=下降,1=上升) */
static volatile u8 s_rdec_first_phase;
static volatile u8 s_rdec_first_type;
/* 硬件优先：唤醒后先让 QDEC 重装并给 150ms 观察窗，硬件计到步就不补；
 * 观察窗内无硬件计数才用查表方向补一步，避免同一格补步+硬件重复计数。 */
static volatile s8 s_rdec_pending_dir;
static volatile u32 s_rdec_synth_deadline;
/* 最近一次硬件计步的方向：机械抖动会让“窗口首沿”在两相间随机，
 * 连续转动时用硬件方向做先验，比首沿查表更可靠。 */
static volatile s8 s_rdec_last_dir;
/* 最近一次 RDEC 事件(硬件或补步)的时间：用于判断“连续转动”先验是否可靠 */
static volatile u32 s_rdec_last_event_ms;

#define RDEC_HIST_SAMPLES    6
#define RDEC_HIST_OBSERVE_MS 150
#define RDEC_HIST_MASK       ((1u << (RDEC_HIST_SAMPLES * 2)) - 1)

static volatile u16 s_rdec_phase_hist;
static volatile u8 s_rdec_hist_last;
static volatile u8 s_rdec_hist_inited;
static volatile u8 s_rdec_hist_ambig;
static volatile u8 s_rdec_sleep_cb_cnt;
static volatile s8 s_rdec_phys_half;
static volatile s8 s_rdec_sw_steps;
static volatile unsigned long s_rdec_sw_start;

/* Seed the AB phase history from the current stable encoder state. */
static void rdec_hist_seed(u8 state)
{
    state &= 3;
    s_rdec_phase_hist = (u16)state;
    s_rdec_hist_last = state;
    s_rdec_hist_inited = 1;
    s_rdec_phys_half = 0;
    s_rdec_hist_ambig = 0;
}

static void rdec_hist_add_step(s8 dir)
{
    if (s_rdec_sw_steps == 0) {
        s_rdec_sw_start = jiffies_msec();
    }
    s_rdec_sw_steps = (s8)(s_rdec_sw_steps + dir);
}

/* Soft phase patterns; direction is inverted compared with hardware QDEC. */
static s8 rdec_hist_soft_dir(u16 hist)
{
    u8 data = (u8)(hist & 0x3f);

    if (data == 0x0b || data == 0x34) {
        return 1;
    }
    if (data == 0x07 || data == 0x38) {
        return -1;
    }
    return 0;
}

/* Update the soft phase history and queue one software step per full AB cycle. */
static void rdec_hist_update(u8 state)
{
    u8 prev;
    s8 dir;

    state &= 3;
    if (!s_rdec_hist_inited) {
        rdec_hist_seed(state);
        return;
    }
    prev = s_rdec_hist_last;
    if (state == prev) {
        return;
    }
    if (((prev ^ state) != 1) && ((prev ^ state) != 2)) {
        s_rdec_phys_half = 0;
        s_rdec_phase_hist = (u16)state;
        s_rdec_hist_last = state;
        s_rdec_hist_ambig = 1;
        return;
    }
    s_rdec_hist_last = state;
    s_rdec_phase_hist = (u16)(((s_rdec_phase_hist << 2) | state) & RDEC_HIST_MASK);
    if (((state >> 1) & 1) != (state & 1)) {
        return;
    }
    dir = rdec_hist_soft_dir(s_rdec_phase_hist);
    if (dir) {
        s_rdec_phys_half = (s8)(s_rdec_phys_half - dir);
        if (s_rdec_phys_half >= 2) {
            s_rdec_phys_half -= 2;
            rdec_hist_add_step(1);
        } else if (s_rdec_phys_half <= -2) {
            s_rdec_phys_half += 2;
            rdec_hist_add_step(-1);
        }
    }
    if (state == 3 && (s_rdec_phys_half == 1 || s_rdec_phys_half == -1)) {
        s_rdec_phys_half = 0;
    }
}

/* Derive the next AB state from the edge type, falling back to sampled level. */
static u8 rdec_hist_edge_state(u8 cur, P33_IO_WKUP_EDGE edge, u8 phase)
{
    u8 prev;
    u8 bit;
    u8 next;

    if (!s_rdec_hist_inited) {
        return cur;
    }
    prev = s_rdec_hist_last;
    bit = (phase == 1) ? 2 : 1;
    next = (edge == RISING_EDGE) ? (u8)(prev | bit) : (u8)(prev & (u8)~bit);
    if (next == prev && cur != prev &&
        (((prev ^ cur) == 1) || ((prev ^ cur) == 2))) {
        next = cur;
    }
    return next;
}

#if TCFG_UI_LP_AUTOTEST
/* 边沿级 trace：中断里只写环形缓冲，扫描里统一打印，避免 ISR 里刷串口 */
#define RDEC_EDGE_RING_N 64
struct rdec_edge_rec {
    u32 ms;
    u8 ph;
    u8 ty;
};
static volatile struct rdec_edge_rec s_edge_ring[RDEC_EDGE_RING_N];
static volatile u8 s_edge_head;
static volatile u8 s_edge_tail;
#endif

/* 发一个延迟补步（硬件没计到的整格卡点） */
static void rdec_lp_emit_synth(s8 dir)
{
#if TCFG_RDEC_LP_SYNTH_STEP
    struct key_event synth = {0};

    if (!dir || !__this || !__this->num) {
        return;
    }
    synth.init = 1;
    synth.type = KEY_DRIVER_TYPE_RDEC;
    synth.event = KEY_ACTION_RDEC_ROTATE;
    synth.value = dir * TCFG_RDEC_LP_SYNTH_STEP;
    synth.tmr = sys_timer_get_ms();
#if TCFG_UI_LP_AUTOTEST
    printf("[RDEC_LP] wake synth %d (deferred)\n", synth.value);
#endif
    s_rdec_last_event_ms = jiffies_msec();
    rdec_lp_activity();
    key_event_handler(&synth);
#else
    (void)dir;
#endif
}

static void rdec_lp_wake_common(P33_IO_WKUP_EDGE edge, u8 phase)
{
    u8 a = gpio_read(s_rdec_wake_gpio_a) ? 1 : 0;
    u8 b = gpio_read(s_rdec_wake_gpio_b) ? 1 : 0;
    u8 cur = (u8)((a << 1) | b);
    u8 hist_state = rdec_hist_edge_state(cur, edge, phase);

    s_rdec_wake_cnt++;
    if (s_rdec_slept) {
        if (s_rdec_sleep_cb_cnt < 0xff) {
            s_rdec_sleep_cb_cnt++;
        }
        if (s_rdec_sleep_cb_cnt > 1) {
            s_rdec_hist_ambig = 1;
        } else {
            rdec_hist_update(hist_state);
        }
    } else {
        rdec_hist_update(hist_state);
    }
    /* Refresh LP activity on each edge so a pending QDEC count is not lost before scan. */
    rdec_lp_activity();
#if TCFG_UI_LP_AUTOTEST
    {
        u8 nh = (u8)((s_edge_head + 1) % RDEC_EDGE_RING_N);

        if (nh != s_edge_tail) {
            s_edge_ring[s_edge_head].ms = jiffies_msec();
            s_edge_ring[s_edge_head].ph = phase;
            s_edge_ring[s_edge_head].ty = (edge == FALLING_EDGE) ? 0 : 1;
            s_edge_head = nh;
        }
    }
#endif
    if (s_rdec_first_phase == 0) {
        s_rdec_first_phase = phase;
        s_rdec_first_type = (edge == FALLING_EDGE) ? 0 : 1;
    }
    s_rdec_wake_pending = 1;
}

static void rdec_lp_wakeup_callback_a(P33_IO_WKUP_EDGE edge)
{
    rdec_lp_wake_common(edge, 1);
}

static void rdec_lp_wakeup_callback_b(P33_IO_WKUP_EDGE edge)
{
    rdec_lp_wake_common(edge, 2);
}

/* 方向 = 进睡相位 + 窗口内第一个边沿(相位/类型) 决定的四态转移。
 * 覆盖卡点跨睡眠窗口（如 B↓ 在醒着、A↓ 在睡眠）的情况。 */
static s8 rdec_dir_from_first_edge(u8 state, u8 phase, u8 type)
{
    switch (state) {
    case 3: /* 11 */
        if (type == 0 && phase == 1) {
            return 1;    /* A↓ 先：正转 */
        }
        if (type == 0 && phase == 2) {
            return -1;   /* B↓ 先：反转 */
        }
        break;
    case 2: /* 10 */
        if (type == 0 && phase == 1) {
            return -1;   /* A↓ */
        }
        if (type == 1 && phase == 2) {
            return 1;    /* B↑ */
        }
        break;
    case 1: /* 01 */
        if (type == 0 && phase == 2) {
            return 1;    /* B↓ */
        }
        if (type == 1 && phase == 1) {
            return -1;   /* A↑ */
        }
        break;
    case 0: /* 00 */
        if (type == 1 && phase == 1) {
            return 1;    /* A↑ */
        }
        if (type == 1 && phase == 2) {
            return -1;   /* B↑ */
        }
        break;
    }
    return 0;
}

/* 每次进睡前重新武装 A/B 两相 P33 唤醒并恢复上拉/DIE，并标记“发生过睡眠”；
 * 同时清首个下降沿相位记录。 */
static u8 rdec_lp_target_enter(void)
{
    s_rdec_slept = 1;
    s_rdec_first_phase = 0;
    s_rdec_first_type = 0;
    s_rdec_sleep_cb_cnt = 0;
    if (s_rdec_wake_inited) {
        /* 记录进睡瞬间的 A/B 相位，供唤醒后判方向 */
        u8 a = gpio_read(s_rdec_wake_gpio_a) ? 1 : 0;
        u8 b = gpio_read(s_rdec_wake_gpio_b) ? 1 : 0;
        s_rdec_phase_at_enter = (u8)((a << 1) | b);
        gpio_set_mode(IO_PORT_SPILT(s_rdec_wake_gpio_a), PORT_INPUT_PULLUP_10K);
        gpio_hw_set_die(IO_PORT_SPILT(s_rdec_wake_gpio_a), 1);
        p33_io_wakeup_enable(s_rdec_wake_gpio_a, 1);
        gpio_set_mode(IO_PORT_SPILT(s_rdec_wake_gpio_b), PORT_INPUT_PULLUP_10K);
        gpio_hw_set_die(IO_PORT_SPILT(s_rdec_wake_gpio_b), 1);
        p33_io_wakeup_enable(s_rdec_wake_gpio_b, 1);
    }
    return 0;
}

DEEPSLEEP_TARGET_REGISTER(rdec_lp_ds) = {
    .name = "rdec_lp",
    .enter = rdec_lp_target_enter,
};

SLEEP_TARGET_REGISTER(rdec_lp_sleep) = {
    .name = "rdec_lp",
    .enter = rdec_lp_target_enter,
};

static struct _p33_io_wakeup_config s_rdec_wake_cfg_a = {
    /* 必须显式指定输入上拉：0 值是 PORT_OUTPUT_LOW，会把引脚配成输出拉低 */
    .pullup_down_mode = PORT_INPUT_PULLUP_10K,
    .edge = BOTH_EDGE,
    /* 1ms 滤波跳过 0.2-0.75ms 触点振铃，稳定相位 >=22ms 不受影响 */
    .filter = PORT_FLT_1ms,
    .callback = rdec_lp_wakeup_callback_a,
};

static struct _p33_io_wakeup_config s_rdec_wake_cfg_b = {
    .pullup_down_mode = PORT_INPUT_PULLUP_10K,
    .edge = BOTH_EDGE,
    /* 1ms 滤波跳过 0.2-0.75ms 触点振铃，稳定相位 >=22ms 不受影响 */
    .filter = PORT_FLT_1ms,
    .callback = rdec_lp_wakeup_callback_b,
};

void rdec_lp_set_enable(u8 enable)
{
    if (!s_rdec_wake_inited) {
        return;
    }
    p33_io_wakeup_enable(s_rdec_wake_gpio_a, enable ? 1 : 0);
    p33_io_wakeup_enable(s_rdec_wake_gpio_b, enable ? 1 : 0);
}
#endif
void rdec_get_key_value(void *p)
{
    int i;
    s8 rdec_data;
    struct key_event key = {0};

    if (!__this->enable) {
        return;
    }

#if TCFG_UI_LP_AUTOTEST
    {
        /* 心跳：只在主核醒着时打印，用于区分“睡死”与“卡死” */
        static u32 s_hb;
        if ((++s_hb % 50) == 0) {
            printf("[RDEC_LP] hb\n");
        }
    }
    while (s_edge_tail != s_edge_head) {
        u8 t = s_edge_tail;

        printf("[RDEC_EDGE] t=%u ph=%d ty=%d\n",
               s_edge_ring[t].ms, s_edge_ring[t].ph, s_edge_ring[t].ty);
        s_edge_tail = (u8)((t + 1) % RDEC_EDGE_RING_N);
    }
#endif

#if TCFG_RDEC_LP_WAKE_EN
    if (s_rdec_wake_pending) {
        s_rdec_wake_pending = 0;
#if TCFG_UI_LP_AUTOTEST
        printf("[RDEC_LP] p33 evt=%u phase=%d first=%d/%d slept=%d\n",
               s_rdec_wake_cnt, s_rdec_phase_at_enter,
               s_rdec_first_phase, s_rdec_first_type, s_rdec_slept);
#endif
        if (s_rdec_hist_ambig) {
            u8 ab = (u8)((gpio_read(s_rdec_wake_gpio_a) ? 2 : 0) |
                         (gpio_read(s_rdec_wake_gpio_b) ? 1 : 0));

            rdec_hist_seed(ab);
            s_rdec_sw_steps = 0;
            s_rdec_sw_start = 0;
        }
        /* 只有“睡眠窗口内的边沿”才算唤醒；醒着时的边沿不能补步。
         * QDEC 在睡眠中掉电，醒来寄存器被还原(EN 仍为 1)，不能用 EN 判断。 */
        if (s_rdec_slept) {
            s_rdec_slept = 0;
            /* 唤醒本身就是用户活动：保持约 1s 清醒，让后续卡点由硬件 QDEC 计数
             * （否则无事件 -> 立刻回睡 -> 每格都落在睡眠里，硬件永远计不到）。 */
            rdec_lp_activity();
            /* P33 唤醒按“先上升后下降”投递，窗口首沿时序不可靠，不能用它判向。
             * 只有最近 1s 内刚有 RDEC 事件（连续转动）才用上次方向补步；
             * 否则宁可不补（丢一次点击），也绝不反向跳步，行为与关低功耗版一致。 */
            {
                u8 reliable = (s_rdec_last_dir != 0) &&
                              ((u32)(jiffies_msec() - s_rdec_last_event_ms) < 1000);
                s8 dir = reliable ? s_rdec_last_dir : 0;

                if (s_rdec_pending_dir) {
                    s8 prev = s_rdec_pending_dir;
                    s_rdec_pending_dir = 0;
#if TCFG_UI_LP_AUTOTEST
                    printf("[RDEC_LP] flush prev=%d\n", prev);
#endif
                    rdec_lp_emit_synth(prev);
                }
                if (dir) {
                    s_rdec_pending_dir = dir;
                    s_rdec_synth_deadline = jiffies_msec() + 150;
                }
#if TCFG_UI_LP_AUTOTEST
                printf("[RDEC_LP] defer dir=%d rel=%d last=%d (phase=%d first=%d/%d)\n",
                       dir, reliable, s_rdec_last_dir, s_rdec_phase_at_enter,
                       s_rdec_first_phase, s_rdec_first_type);
#endif
            }
            s_rdec_first_phase = 0;
            s_rdec_first_type = 0;
            for (i = 0; i < __this->num; i++) {
                const struct rdec_config wake_cfg = {
                    .rdec_a = __this->rdec[i].sin_portA,
                    .rdec_b = __this->rdec[i].sin_portB,
                    .phase_mode = __this->rdec[i].phase_mode,
                    .work_mode = RDEC_WORK_AUTO,
                    .rdec_x = RDEC_0,
                };
                rdec_deinit(rdec_id);
                rdec_id = rdec_init(&wake_cfg);
                rdec_start(rdec_id);
            }
            s_rdec_sleep_cb_cnt = 0;
#if TCFG_UI_LP_AUTOTEST
            printf("[RDEC_LP] wake recover\n");
#endif
        } else {
            s_rdec_first_phase = 0;
            s_rdec_first_type = 0;
        }
    } else if (s_rdec_slept) {
        /* 这次睡眠不是 RDEC 边沿唤醒的：清标志，避免之后的醒着边沿被误判 */
        s_rdec_slept = 0;
        s_rdec_first_phase = 0;
        s_rdec_first_type = 0;
        s_rdec_sleep_cb_cnt = 0;
    }
#endif

    for (i = 0; i < __this->num; i++) {
        rdec_data = rdec_get_value(rdec_id);
        if (rdec_data != 0) {
#if TCFG_UI_LP_AUTOTEST
            printf("[RDEC] val=%d con=0x%x\n", rdec_data, JL_QDEC0->CON);
#endif
#if TCFG_RDEC_LP_WAKE_EN
            if (rdec_data > 0) {
                s_rdec_last_dir = 1;
            } else if (rdec_data < 0) {
                s_rdec_last_dir = -1;
            }
            s_rdec_last_event_ms = jiffies_msec();
#endif
#if TCFG_RDEC_LP_WAKE_EN
            if (s_rdec_pending_dir) {
                /* 硬件已经计到这一步：取消延迟补步，避免重复计数 */
                s_rdec_pending_dir = 0;
#if TCFG_UI_LP_AUTOTEST
                printf("[RDEC_LP] hw wins\n");
#endif
            }
            if (s_rdec_sw_steps != 0) {
                /* Hardware QDEC takes priority; consume matching software step. */
                if ((rdec_data > 0 && s_rdec_sw_steps > 0) ||
                    (rdec_data < 0 && s_rdec_sw_steps < 0)) {
                    int mag = (rdec_data > 0) ? rdec_data : -(int)rdec_data;

                    while (mag-- > 0 && s_rdec_sw_steps != 0) {
                        s_rdec_sw_steps = (s8)(s_rdec_sw_steps +
                                               ((rdec_data > 0) ? -1 : 1));
                    }
                } else {
                    s_rdec_sw_steps = 0;
                }
            }
#endif
            key.init = 1;
            key.type = KEY_DRIVER_TYPE_RDEC;
            key.event = KEY_ACTION_RDEC_ROTATE;
            key.value = rdec_data;
            key.tmr = sys_timer_get_ms();
            rdec_lp_activity();
            key_event_handler(&key);
        }
    }

#if TCFG_RDEC_LP_WAKE_EN
    if (s_rdec_sw_steps != 0 &&
        jiffies_msec2offset(s_rdec_sw_start, jiffies_msec()) >= RDEC_HIST_OBSERVE_MS) {
        s8 dir = (s_rdec_sw_steps > 0) ? 1 : -1;
        struct key_event sw_key = {0};

        s_rdec_sw_steps = (s8)(s_rdec_sw_steps - dir);
        sw_key.init = 1;
        sw_key.type = KEY_DRIVER_TYPE_RDEC;
        sw_key.event = KEY_ACTION_RDEC_ROTATE;
        sw_key.value = dir;
        sw_key.tmr = sys_timer_get_ms();
        rdec_lp_activity();
        key_event_handler(&sw_key);
    }
#endif

#if TCFG_RDEC_LP_WAKE_EN && TCFG_RDEC_LP_SYNTH_STEP
    /* 观察窗内硬件没有计步（整格都落在睡眠里）：按查表方向补一步 */
    if (s_rdec_pending_dir && (s32)(jiffies_msec() - s_rdec_synth_deadline) >= 0) {
        s8 dir = s_rdec_pending_dir;

        s_rdec_pending_dir = 0;
        rdec_lp_emit_synth(dir);
    }
#endif
}

__attribute__((weak))
const struct rdec_platform_data  *get_rdeckey_platform_data()
{
    return NULL;
}

int rdec_key_init(void)
{
    /* __this = &rdec_key_data; */
    __this = get_rdeckey_platform_data();
    if (!__this) {
        return -EINVAL;
    }
    if (!__this->enable) {
        return KEY_NOT_SUPPORT;
    }

#if TCFG_UI_LOWPOWER_EN
    /* UI 低功耗：QDEC 用 1kHz 采样，跳过触点 0.2~0.75ms 振铃 */
    rdec_set_freq(1000);
#endif

    for (int i = 0; i < __this->num; i++) {
        const struct rdec_config user_cfg = {
            .rdec_a = __this->rdec[i].sin_portA,
            .rdec_b = __this->rdec[i].sin_portB,
            .phase_mode = __this->rdec[i].phase_mode,
            .work_mode = RDEC_WORK_AUTO,
            .rdec_x = RDEC_0,
        };

        gpio_set_mode(IO_PORT_SPILT(__this->rdec[i].sin_portA), __this->rdec[i].sin_portA_io_mode);
        gpio_set_mode(IO_PORT_SPILT(__this->rdec[i].sin_portB), __this->rdec[i].sin_portB_io_mode);
        rdec_id = rdec_init(&user_cfg);
        rdec_start(rdec_id);
        sys_s_hi_timer_add(NULL, rdec_get_key_value, __this->rdec[i].scan_time);

#if TCFG_RDEC_LP_WAKE_EN
        if (!s_rdec_wake_inited) {
            s_rdec_wake_gpio_a = __this->rdec[i].sin_portA;
            s_rdec_wake_gpio_b = __this->rdec[i].sin_portB;
            s_rdec_wake_cfg_a.gpio = s_rdec_wake_gpio_a;
            s_rdec_wake_cfg_b.gpio = s_rdec_wake_gpio_b;
            p33_io_wakeup_port_init(&s_rdec_wake_cfg_a);
            /* B 相也注册：用“首个下降沿相位”判方向，避免唤醒延迟导致
             * 电平采样失真。通道不足时此调用会断言，需与 GS/HR 协调。 */
            p33_io_wakeup_port_init(&s_rdec_wake_cfg_b);
            /* 启动即武装：ui_lp_screen_on() 在无亮灭屏事件时不会调用 */
            p33_io_wakeup_enable(s_rdec_wake_gpio_a, 1);
            p33_io_wakeup_enable(s_rdec_wake_gpio_b, 1);
            s_rdec_wake_inited = 1;
        }
#endif
    }

#if TCFG_RDEC_LP_WAKE_EN
    if (__this->num) {
        u8 ab = (u8)((gpio_read(__this->rdec[0].sin_portA) ? 2 : 0) |
                     (gpio_read(__this->rdec[0].sin_portB) ? 1 : 0));

        rdec_hist_seed(ab);
        s_rdec_sw_steps = 0;
        s_rdec_sw_start = 0;
        s_rdec_sleep_cb_cnt = 0;
    }
#endif

    printf("[rdec] rdec_key_init ");

    return rdec_id;
}


#endif  /* #if TCFG_RDEC_KEY_ENABLE */

