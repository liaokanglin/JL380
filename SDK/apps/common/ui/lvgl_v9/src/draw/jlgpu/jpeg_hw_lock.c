/**
 * @file jpeg_hw_lock.c
 * @brief Serialize the single BR33 JPEG/GXDEC engine between mpi_vdec and LVGL C3.
 *
 * A binary semaphore is used instead of an OS mutex on purpose: the JPEG
 * decode can run on the same task as the LVGL C3 draw (blocking vdec mode),
 * and an owner-recursive mutex would let it through.  A semaphore is
 * task-agnostic, so a same-task request from the other domain blocks until the
 * C3 GPU run finishes.
 */
#if !LV_USE_GUIBUILDER_SIMULATOR
#include "app_config.h"
#include "system/includes.h"

static OS_SEM s_jpeg_hw_sem;

/* JPEG decode domain: one pend/post per decode stream.
 * timeout_ticks == 0 waits forever; returns 0 on success, -1 on timeout. */
__attribute__((used)) int mpi_vdec_jpeg_decode_lock(unsigned int timeout_ticks)
{
    return (os_sem_pend(&s_jpeg_hw_sem, timeout_ticks) == OS_ERR_NONE) ? 0 : -1;
}

__attribute__((used)) void mpi_vdec_jpeg_decode_unlock(void)
{
    os_sem_post(&s_jpeg_hw_sem);
}

static int jpeg_hw_lock_init(void)
{
    os_sem_create(&s_jpeg_hw_sem, 1);
    return 0;
}
late_initcall(jpeg_hw_lock_init);
#endif /* !LV_USE_GUIBUILDER_SIMULATOR */
