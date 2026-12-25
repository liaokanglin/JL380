#ifndef _MEM_HEAP_H_
#define _MEM_HEAP_H_


#ifdef __cplusplus
extern "C" {
#endif

#include "typedef.h"

void memory_init(void);
void *malloc(size_t size);
void free(void *pv);
void *dma_malloc(size_t size);
void dma_free(void *pv);
void phy_free(void *pv);
void *phy_malloc(size_t size);

#ifdef __cplusplus
}
#endif

#endif

