#ifndef __DELAY_H__
#define __DELAY_H__

#include "typedef.h"

void rc_udelay(u32 usec);
void udelay(u32 usec);

void mdelay(u32 msec);

void delay_nops(volatile u32 t);

#endif
