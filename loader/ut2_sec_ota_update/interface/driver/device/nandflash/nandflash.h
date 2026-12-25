#ifndef _NANDFLASH_H
#define _NANDFLASH_H

#include "typedef.h"

typedef enum {
    NAND_SUCCESS = 0,
    NAND_ECC_CORRECTED = 1,
    NAND_ERROR_ECC = 2,
    NAND_ERROR_P_FAIL = 3,
    NAND_ERROR_E_FAIL = 4,
    NAND_ERROR_TIME_OUT = 5,
    NAND_ERROR_ADDR = 6,
    NAND_ERROR_EINVAL = 22, /* Invalid argument */
} NAND_Result;

NAND_Result nand_flash_page_write(uint32_t block, uint32_t page, uint32_t offset, uint8_t *data, uint32_t data_size);
NAND_Result nand_flash_page_read(uint32_t block, uint32_t page, uint32_t column_address, uint8_t *data, uint32_t data_size);
NAND_Result nand_flash_erase(uint32_t addr);

#define NANDFLASH_DEV_PLATFORM_DATA_BEGIN(data) \
	const struct nandflash_dev_platform_data data = {

#define NANDFLASH_DEV_PLATFORM_DATA_END()  \
};

extern const struct device_operations nandflash_dev_ops;

#endif

