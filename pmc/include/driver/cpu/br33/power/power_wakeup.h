#ifndef __POWER_WAKEUP_H__
#define __POWER_WAKEUP_H__

typedef enum {
    RISING_EDGE = 1,
    FALLING_EDGE,
    BOTH_EDGE,
} P33_IO_WKUP_EDGE;

void power_wakeup_init();

void p33_io_wakeup_set_callback(u32(*callback)(u32 imap, P33_IO_WKUP_EDGE edge));
/* P33 io 唤醒寄存器由大核配置，q32f 只声明归属：
 * 已声明的 imap 被 q32s 转发给 q32f 并清 pending，未声明的仍唤醒主系统 */
void p33_io_wkup_claim(u32 gpio);
void p33_io_wkup_release(u32 gpio);

#endif
