#ifndef  __CLOCK_API_H__
#define  __CLOCK_API_H__




#include "clock_hw.h"
#include "delay.h"

#define MHz (1000000L)

u32 clk_get(const char *clk_name);

/* void sys_clk_init(u32 osc_type, u32 osc_freq, u32 sys_clk); */
extern int clk_set(const char *name, int clk);
//void clk_set(u32 hsb_clk, u32 lsb_clk, u32 sfc_clk);
void clk_set_with_args(void *clk_args);

#endif  /*CLOCK_H*/
