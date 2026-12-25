#ifndef __WDT_H__
#define __WDT_H__

/*
 * 档位值布局是接口契约:
 * 低段(WDT_1MS..WDT_32S)为RCLK档位, WDT_LRC_1MS起为LRC段(LRC段自带时钟源选择),
 * 两段各自内部必须连续, 禁止在段中间插值, 驱动按 time < WDT_LRC_1MS 做段判断
 */
enum {
    WDT_1MS = 0,
    WDT_2MS,
    WDT_4MS,
    WDT_8MS,
    WDT_16MS,
    WDT_32MS,
    WDT_64MS,
    WDT_128MS,
    WDT_256MS,
    WDT_512MS,
    WDT_1S,
    WDT_2S,
    WDT_4S,
    WDT_8S,
    WDT_16S,
    WDT_32S,
    WDT_LRC_1MS,
    WDT_LRC_2MS,
    WDT_LRC_4MS,
    WDT_LRC_8MS,
    WDT_LRC_16MS,
    WDT_LRC_32MS,
    WDT_LRC_64MS,
    WDT_LRC_128MS,
    WDT_LRC_256MS,
    WDT_LRC_512MS,
    WDT_LRC_1S,
    WDT_LRC_2S,
    WDT_LRC_4S,
    WDT_LRC_8S,
    WDT_LRC_16S,
    WDT_LRC_32S,
};

/* 时钟源, 仅废弃接口 wdt_config 使用; 新接口时钟源由档位值自带 */
enum {
    WDT_CLK_RCLK,
    WDT_CLK_LRC,
};

enum wdt_mode {
    WDT_MODE_RESET = 0,     /* 超时直接复位 */
    WDT_MODE_INTERRUPT,     /* 超时先异常dump再复位 */
};

/*
 * 一次性配置并启动: reset模式下配置写入后硬件自动锁存,
 * 除时间域外全部锁定(模式/时钟源/HW_EN/EN), 只许调用一次, 唯一合法调用点是setup_arch;
 * time取本头档位枚举, 段外值驱动内钳位
 */
void wdt_start(u32 time, enum wdt_mode mode);

/* 运行期改时间: 只写时间域, 不碰模式/使能/时钟源, 锁存后唯一可写域 */
void wdt_set_timeout(u32 time);

/* 兼容接口: 等价 wdt_start(time, dump使能?INTERRUPT:RESET), 模式跟构建配置走 */
void wdt_init(u32 time);

/* 废弃接口: clk参数与档位值域可传矛盾组合, 新代码禁用 */
void wdt_config(u32 time, u32 clk, u32 lat) __attribute__((deprecated("Use wdt_start() instead")));

void wdt_enable();
void wdt_disable();
void wdt_clear();
u32 wdt_get_time();//ms

#endif
