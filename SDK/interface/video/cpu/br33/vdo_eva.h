#ifndef _VDO_EVA_H
#define _VDO_EVA_H

#include "typedef.h"
#include "asm/includes.h"
/* #include "os/os_type.h" */
#include "system/spinlock.h"

/*vdo eva dev*/
typedef enum {
    VDO_EVA_DEV_GPU = 0,
    VDO_EVA_DEV_JPEG,      /* VPU: JPG/JXENC/NCHENC/GXDEC 总开关 */
    VDO_EVA_DEV_ISC,       /* IPU: image sensor interface */
    VDO_EVA_DEV_REP,       /* IPU: replay */
    VDO_EVA_DEV_IMC,       /* IPU: image processing */
    VDO_EVA_DEV_DBI,       /* lcd */

    VDO_EVA_DEV_MAX,
} vdo_eva_dev_t;

/* extern OS_MUTEX vdo_eva_mutex; */
/* #define VDO_EVA_MUTEX_PEND()	os_mutex_pend(&vdo_eva_mutex, 0); */
/* #define VDO_EVA_MUTEX_POST()	os_mutex_post(&vdo_eva_mutex); */

extern spinlock_t vdo_eva_spinlock;
#define VDO_EVA_MUTEX_PEND()	spin_lock(&vdo_eva_spinlock);
#define VDO_EVA_MUTEX_POST()	spin_unlock(&vdo_eva_spinlock);

/* --------------------------------------------------------------------------*/
/**
 * @brief vdo_eva_enable，eva使能
 *
 * @param eva_dev: eva模块
 * @param enable: 1-使能；0-不使能
 *
 */
/* ----------------------------------------------------------------------------*/
void vdo_eva_enable(vdo_eva_dev_t eva_dev, u8 enable);

/* --------------------------------------------------------------------------*/
/**
 * @brief vdo_eva_is_working，eva检查
 *
 * @return : 1-使能；0-不使能
 *
 */
/* ----------------------------------------------------------------------------*/
int vdo_eva_is_working(void);

#endif


