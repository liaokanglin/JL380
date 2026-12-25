#ifndef _RDEC_HW_H
#define _RDEC_HW_H

#include "typedef.h"

#define RDEC_FREQ   (1000*16)//预设采样频率
#define RDEC_TIME   10000 //预设定时模式定时周期 单位:us

typedef enum : u8 {
    RDEC_PHASE_1 = 0,
    RDEC_PHASE_2,
    RDEC_PHASE_4,
} rdec_phase_mode;

typedef JL_QDEC_TypeDef     RDEC;
#define RDEC0               JL_QDEC0
#define RDEC1               JL_QDEC1
#define RDEC2               JL_QDEC2

#define RDEC_HW_MAX_NUM        3
#define RDEC_REG_BASE_ADDR  JL_QDEC0
#define RDEC_REG_OFFSET     ((u32)RDEC1 - (u32)RDEC0)//字节偏移
#define IRQ_RDECx_IDX_LIST  IRQ_QDEC0_IDX, IRQ_QDEC1_IDX, IRQ_QDEC2_IDX
#define     RDEC_A_FUNC_TAB_LIST  PORT_FUNC_QDEC0_SIN0

#define     RDEC_B_FUNC_TAB_LIST  PORT_FUNC_QDEC0_SIN1

//RDECx_CON reg
#define RDEC_SPND       16 //bit16~bit31
// #define RDEC_RESERVED   11 //bit11~bit15
#define RDEC_INT_MODE   10
#define RDEC_MODE       8 //bit8~bit9
#define RDEC_PND        7
#define RDEC_CPND       6
// #define RDEC_RESERVED   2 //bit2~bit5
#define RDEC_POL        1
#define RDEC_EN         0

//RDECx_SMP     8bit
//RDECx_DAT     8bit
//RDECx_DBE     8bit

typedef enum : u8 {
    RDEC_0 = 0,
    RDEC_1,
    RDEC_2,
    RDEC_x,
} rdec_dev;

#endif
