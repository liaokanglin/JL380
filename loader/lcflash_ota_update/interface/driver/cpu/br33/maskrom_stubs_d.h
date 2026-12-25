#ifndef  __MASKROM_STUBS_H__
#define  __MASKROM_STUBS_H__

#define    __SFC_MEMORY_START_ADDR         0x8000000
#define    __SFC_MEMORY_END_ADDR           0xfffffff
#define    __SFC_MMU_START_ADDR            0x6000000
#define    __SFC_MMU_SIZE                  0x2000000
#define    __SFC_MEMORY_CACHE_SIZE         0x20000000
#define    __MASK_ROM_ADDR                 0x7eb8000
#define    __MASK_ROM_END                  0x7ec0000
#define    __PVK_EFUSE_READ                0x7ebffc4
#define    __IRQ_MEM_ADDR                  0x7fe1e00
#define    __RAM_LIMIT_L                   0x7ec0000
#define    __RAM_LIMIT_H                   0x7fc0000
#define    __MASK_USED_MEM_END             0x7fbfdc4
#define    __MASK_EXPORT_MEM_BEGIN         0x7e5fec0
#define    __MASK_EXPORT_MEM_SIZE          0x10a
#define    __UBOOT_LOADER_RAM_START        0x7ec0000
#define    __UBOOT_LOADER_RAM_END          0x7fbf300
#define    __UBOOT_LOADER_RAM_SIZE         0xff300
#define    __UBOOT_RAM_SIZE                0x2000

#endif  /* __MASKROM_STUBS_H__ */
