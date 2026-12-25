#ifndef ASM_PI32V2_IRQ_COMMON_H
#define ASM_PI32V2_IRQ_COMMON_H

#include "asm/hwi.h"

#ifdef CONFIG_HWI_DEBUG
#define ___interrupt
#else
#define ___interrupt 	__attribute__((interrupt("")))
#endif

#endif
