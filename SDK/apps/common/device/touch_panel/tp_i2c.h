#ifndef _TP_I2C_H_
#define _TP_I2C_H_

#include "generic/typedef.h"

int  tp_i2c_init(void);
void tp_i2c_deinit(void);
int  tp_i2c_reset(void);
int  tp_i2c_read_regs(u8 dev7, const u8 *reg, u8 reg_len, u8 *buf, u16 len);
int  tp_i2c_write_regs(u8 dev7, const u8 *reg, u8 reg_len, const u8 *buf, u16 len);
int  tp_i2c_read_regs_stop_start(u8 dev7, const u8 *reg, u8 reg_len, u8 *buf, u16 len);

#endif
