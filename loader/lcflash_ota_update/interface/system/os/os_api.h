#ifndef  __OS_API_H__
#define  __OS_API_H__


#include "typedef.h"
#include "os/os_error.h"

typedef volatile u32 OS_SEM ;
typedef volatile u32 OS_MUTEX ;
#define     OS_ERR_NONE 0

void os_time_dly(int tick);
int os_mutex_pend(OS_MUTEX *p_mutex, int timeout);
int os_mutex_post(OS_MUTEX *p_mutex);
int os_mutex_create(OS_MUTEX *p_mutex);
int os_mutex_del(OS_MUTEX *p_mutex, int block);

int os_sem_create(OS_SEM *p_sem, int cnt);
int os_sem_pend(OS_SEM *sem, unsigned int timeout);
int os_sem_post(OS_SEM *sem);
int os_sem_set(OS_SEM *sem, int init_val);
int os_sem_del(OS_SEM  *p_sem, int block);



#endif  /*OS_API_H*/
