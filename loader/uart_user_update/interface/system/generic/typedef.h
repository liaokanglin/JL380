#ifndef  __TYPEDEF_H__
#define  __TYPEDEF_H__

#include "string.h"


#ifndef __ASSEMBLY__

#ifndef bool
typedef unsigned char   		bool;
#endif

typedef unsigned char   		u8, BOOL;
typedef char            		s8;
#if defined(__GCC_RISCV__)
#include <stdint.h>
#include <stddef.h>
#else
typedef signed char             int8_t;
#endif
typedef unsigned short  		u16;
typedef signed short    		s16;
typedef unsigned int    		u32;
typedef signed int      		s32;
typedef unsigned long long 		u64;
#if !defined(__GCC_RISCV__)
typedef unsigned long long int	uint64_t;
#endif
typedef u32						FOURCC;
typedef long long               s64;
typedef unsigned long long      u64;
#if !defined(__GCC_RISCV__)
typedef unsigned char		uint8_t;
typedef unsigned short int	uint16_t;
typedef unsigned int		uint32_t;
#endif

#ifndef NULL
#define NULL ((void*)0)
#endif

#endif

#define     PRINTF_FLOAT    0


#define BIT(n)                      (1U << (n))
#define     BitSET(REG,POS)     ((REG) |= (1L << (POS)))
#define     BitCLR(REG,POS)     ((REG) &= (~(1L<< (POS))))
#define     BitXOR(REG,POS)     ((REG) ^= (~(1L << (POS))))
#define     BitCHK_1(REG,POS)   (((REG) & (1L << (POS))) == (1L << (POS)))
#define     BitCHK_0(REG,POS)   (((REG) & (1L << (POS))) == 0x00)
#define     testBit(REG,POS)    ((REG) & (1L << (POS)))

#define     clrBit(x,y)         (x) &= ~(1L << (y))
#define     setBit(x,y)         (x) |= (1L << (y))


#define readb(addr)   *((volatile unsigned char*)(addr))
#define readw(addr)   *((volatile unsigned short *)(addr))
#define readl(addr)   *((volatile unsigned long*)(addr))

#define writeb(addr, val)  *((volatile unsigned char*)(addr)) = (u8)(val)
#define writew(addr, val)  *((volatile unsigned short *)(addr)) = (u16)(val)
#define writel(addr, val)  *((volatile unsigned long*)(addr)) = (u32)(val)


#define ARRAY_SIZE(array) (sizeof(array)/sizeof(array[0]))

#define AT(x)           __attribute__((section(#x)))
#define sec_used(x)     __attribute__((section(#x),used))
#define ALIGNE(x) 		__attribute__((aligned(x)))
#define ALIGNED(x)      __attribute__((aligned(x)))

#define SET_INTERRUPT       __attribute__((interrupt("")))
#define ___interrupt 	   SET_INTERRUPT
#define _GNU_PACKED_	            __attribute__((packed))
#define _WEAK_	                    __attribute__((weak))
#define _NOINLINE_        __attribute__((noinline))
#define _INLINE_	    __attribute__((always_inline))
#define SEC(x)          __attribute__((section(#x)))
#define sec(x)          __attribute__((section(#x)))
#define LP_BT_AT(x)   __attribute__((section(#x)))

#define NOT_KEEP_RAM        //sec(.not_keep_ram)

#define AT_VOLATILE_CACHE_CODE_LOWPOWER
#define BT_AT(x)

#define FALSE 0
#define TRUE  1

#define false 0
#define true  1

#define SFR(sfr, start, len, dat) \
	(sfr = (sfr & ~((~(0xffffffff << (len))) << (start))) | \
	 (((dat) & (~(0xffffffff << (len)))) << (start)))

// 只适用32位以内数据比较
#define LOOP_OVERTAKE(a, b, n) \
	((((a) - (b)) & ((1ULL << (n)) - 1)) < ((1UL << ((n) - 1))))

#define ALIGN_4BYTE(size)   ((size+3)&0xfffffffc)

#if defined(SFC_MODE_EN)
#define AT_SPI_CODE         AT(.vm_sfc.text.cache)
#else
#define AT_SPI_CODE
#endif

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif


#include "hw_sfr.h"
#endif  /*TYPEDEF_H*/
