#ifndef __PRINTF_H__
#define __PRINTF_H__

#include <stdarg.h>
#include "typedef.h"

extern const char libs_debug;

void put_u4hex(u8 dat);
void put_u8hex(unsigned char dat);
void put_u16hex(unsigned short dat);
void put_u32hex(unsigned int dat);
void put_buf(const void *buf, u32 len);
void printf_buf(const void *buf, u32 len);
int printf(const char *format, ...);
int xprintf(const char *format, ...);
int puts(const char *out);
int putchar(int a);
int sprintf(char *out, const char *format, ...);


#endif

