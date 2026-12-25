
#ifndef  __RANDOM_H__
#define  __RANDOM_H__



#include "sfr.h"
#include "cpu.h"

u32 hw_random();
int rand_bytes(u8 *buf, int len);

u32 sw_rand();
void sw_srand(u32 seed);

#endif  /*RANDOM_H*/

