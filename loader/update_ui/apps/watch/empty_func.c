// ==================================================================
// 链接期 no-op 桩(empty_func):
//   loader_ui 不独立运行, 由主系统加载后经 .api_tab 调用, 无 OS/独立
//   启动, 也不允许链接整套 SDK 子系统。
//   因此把被本工程实际拉入的驱动/打印代码(DBI/DSI/LCD/PSRAM/log 等)
//   所引用的 OS/时间戳接口用空实现顶掉(强符号, 阻止从
//   system.a/cpu.a 拉取真实实现; 空函数可被 LTO 折叠, 不进最终镜像)。
//   —— 该集合 = 缺失时链接器报 undefined reference 的最小集合;
//      删除任一函数镜像都会变化或无法链接(已逐项验证)。
// ==================================================================
#include "typedef.h"
#include "app_config.h"
#include "ui.h"
#include "asm/gpio_hw.h"
#include "ui/lcd_spi/lcd_drive.h"
#include "ui/ui_draw_arc.h"
#include "update_status.h"
#include "ui_entry.h"

u32 clk_get(const char *name)
{
    return 0;
}

/* 屏蔽 lib/system/cpu/common.c(jiffies 实现): 它依赖无定义的全局 `jiffies`
 * 与 tick timer 硬件; loader 无 OS, 仅需要"当前时间戳"逻辑时用 0 顶掉 */
unsigned long jiffies_msec()
{
    return 0;
}

int jiffies_msec2offset(unsigned long begin_msec, unsigned long end_msec)
{
    return (int)(end_msec - begin_msec);
}

int os_sem_create(OS_SEM *p_sem, int cnt)
{
    return 0;
}

int os_sem_pend(OS_SEM *p_sem, int timeout)
{
    return 0;
}

int os_sem_post(OS_SEM *p_sem)
{
    return 0;
}

void os_time_dly(int tick)
{
}

int os_mutex_create(OS_MUTEX *p_mutex)
{
    return 0;
}

__attribute__((always_inline))
void delay(unsigned int ncycle)
{
    while (ncycle--) {
        asm volatile("nop");
    }
}

void EcuInitial(void)
{
}

u32 psram_get_used_block(void)
{
    return 0;
}

void psram_heap_reset(void)
{
}

void psram_heap_register_powerdown_handle(void (*handle)(void))
{
}

void psram_heap_register_flush_dcu_handle(void (*handle)(void *Pv, size_t xLength))
{
}
