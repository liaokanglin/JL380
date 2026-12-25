#ifndef __AU1311_CONFIG__H__
#define __AU1311_CONFIG__H__

#include <stdint.h>

void au1311_init(void);
void au1311_deinit(void);
void au1311_i2c_write_byte(uint8_t reg, uint8_t data);
void au1311_i2c_read_byte(uint8_t reg, uint8_t *pdata);
void au1311_init(void);

#endif
