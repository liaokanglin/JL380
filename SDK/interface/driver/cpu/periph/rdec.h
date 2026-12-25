#ifndef _RDEC_H
#define _RDEC_H

#include "asm/rdec_hw.h"

typedef enum : u8 {
    RDEC_WORK_AUTO = 0, //自动增减
    RDEC_WORK_TIMER, //定时模式
    RDEC_WORK_INTR, //中断模式
} rdec_work_mode;

typedef void (*rdec_irq_callback)(u32 id); //回调函数

struct rdec_config {
    u32 rdec_a; //编码器A相
    u32 rdec_b; //编码器B相
    rdec_phase_mode phase_mode; //编码器模式
    rdec_work_mode work_mode; //工作模式
    rdec_dev rdec_x;//硬件模块选择
    u8 irq_priority;
    rdec_irq_callback irq_cb;
};

u32 rdec_init(const struct rdec_config *cfg);
u32 rdec_deinit(u32 id);
u32 rdec_start(u32 id);
u32 rdec_pause(u32 id);
u32 rdec_resume(u32 id);
int rdec_get_value(u32 id);
void rdec_dump();
void rdec_set_freq(u32 freq); //设置编码器采样频率(Hz), 默认 RDEC_FREQ
u32 rdec_get_freq(void); //获取当前编码器采样频率(Hz)

//以下为硬件层接口, 由 lib/driver/rdec/rdec_hw_vX.c 实现-------------------------------
void rdec_hw_reg_config(const struct rdec_config *cfg, u32 *con, u32 *smp); //组装寄存器配置(SPND/MODE/INT_MODE/SMP/POL/EN)
void rdec_hw_freq_sync(RDEC *RDECx); //lsb 时钟变化时重新计算 SPND
void rdec_hw_gpio_config(const struct rdec_config *cfg, u32 id); //配置编码器 IO
void rdec_hw_gpio_deconfig(const struct rdec_config *cfg, u32 id); //释放编码器 IO

#endif
