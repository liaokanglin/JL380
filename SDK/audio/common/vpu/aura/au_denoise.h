#ifndef __AU_DENOISE_H__
#define __AU_DENOISE_H__

#include <stdint.h>
#include <stdlib.h>
#include "debug.h"
#include "task.h"
#include "jiffies.h"
#include "clock.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VERSION_LEN             0x10u
#define AU_OS_SEM               OS_SEM
#define AU_SEM_CREATE(sem)      os_sem_create(sem, 0)
#define AU_SEM_DEL(sem)         os_sem_del(sem, 0)
#define AU_SEM_PEND(sem)        os_sem_pend(sem, 0)
#define AU_SEM_POST(sem)        os_sem_post(sem)
#define AU_DELAY_US(us)         udelay(us)
#define AU_JIFF_US()            jiffies_usec()
#define AU_GET_CLK()            clk_get("sys")

typedef struct {
    uint32_t mode_time; //mode used time ms
    uint32_t denoise_time; //denoise used time ms
} AU_INFO;

uint8_t *AuDenoise_Ver(void);
AU_INFO *AuDenoise_Info(void);

//au denoise asynchronous process api
int AuDenoise_Async_Init(void);
int AuDenoise_Async_Deinit(void);
int AuDenoise_Async_Mode(void);
int AuDenoise_Async_Frame(int16_t *mic_buf, int16_t *bone_buf, int16_t *ref_buf,
                          uint32_t in_len, int16_t *out_buf, uint32_t *out_len,
                          uint8_t alg_en);

//au denoise synchronous process api
int AuDenoise_Sync_Init(void);
int AuDenoise_Sync_Deinit(void);
int AuDenoise_Sync_Frame(int16_t *mic_buf, int16_t *bone_buf, int16_t *ref_buf,
                         uint32_t in_len, int16_t *out_buf, uint32_t *out_len,
                         uint8_t alg_en);
#ifdef __cplusplus
}
#endif

#endif /* __AU_DENOISE_H__ */
