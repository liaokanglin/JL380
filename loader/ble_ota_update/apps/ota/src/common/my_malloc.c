
#include "typedef.h"
#include "printf.h"

#define log_info  printf

void free(void *p);
void *malloc(unsigned long size);
void *zalloc(unsigned long size);
void *my_free(void *pv)
{
    free(pv);
    return NULL;
}

void *my_zalloc(u32 size)
{
    return zalloc(size);
}

void *my_malloc0(u32 size)
{
    return malloc(size);
}


