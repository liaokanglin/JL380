// *INDENT-OFF*
//
#if CPU_CORE_NUM > 1
#include  "maskrom_stubs_d.ld"
#else
#include  "maskrom_stubs_s.ld"
#endif

#include "maskrom_stubs.h"

//from mask export
ISR_BASE        = _IRQ_MEM_ADDR;

ENTRY(_start);

EXTERN(
    uboot_version
    loader_version
    drivers_version
    lib_ota_loader_version
);

#if defined(__APP_UBOOT)
#include "uboot_ld.c"
#elif defined(__APP_LOADER)
#include "loader_ld.c"
#elif defined(__APP_OTA)
#include "ota_loader_ld.c"
#else
#error "app not found"
#endif




MEMORY
{
	version_ram :   ORIGIN = 0x10000000,  LENGTH = 128
}


SECTIONS
{

	. = ORIGIN(version_ram);
    .version ALIGN(32):
	{
        KEEP(*(.loader.version))
        KEEP(*(.uboot.version))
        KEEP(*(.drivers.version))
        KEEP(*(.ota_loader.version))
        . = ALIGN(32);
	} > version_ram


    /* ASSERT((code_size % 4) == 0,"!!! code Not Align 4 Bytes !!!"); */
    /* ASSERT((bss_size % 4) == 0,"!!! bss Not Align 4 Bytes !!!"); */
}



