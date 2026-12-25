// *INDENT-OFF*

#if defined (BFLT_AUTH_BURN)
#define     BFLT_ZONE_SIZE 8k
#else
#define     BFLT_ZONE_SIZE 0k
#endif

MEMORY
{
	comm_ram    :   ORIGIN = _UBOOT_LOADER_RAM_START,  LENGTH = _UBOOT_LOADER_RAM_SIZE - BFLT_ZONE_SIZE
	bflt_code(wx)		: ORIGIN = ORIGIN(comm_ram) + LENGTH(comm_ram), LENGTH = BFLT_ZONE_SIZE
}


SECTIONS
{
    . = ORIGIN(comm_ram);
    .text :
    {
        *(.start*)
        *(.text*)
        *(.data*)
        *(.rodata*)
        *(.hsafe.code*)
        *(*.text.cache.L1)

        . = ALIGN(4);

        _device_node_begin = .;
        PROVIDE(device_node_begin = .);
        KEEP(*(.device))
        _device_node_end = .;
        PROVIDE(device_node_end = .);

        . = ALIGN(512);
    } > comm_ram


    .isd_cfg_mem (NOLOAD) : SUBALIGN(4)
    {
        isd_cfg_mem_begin = .;
        . += 256;
        isd_cfg_mem_end = .;
    } > comm_ram


    .bss ALIGN(32) (NOLOAD):
    {
        *(.stack*)
        *(.bss)
        . = ALIGN(32);
    } > comm_ram

    bss_begin  = ADDR(.bss);
    bss_size   = SIZEOF(.bss);
    bss_end    = bss_begin + bss_size;

    loader_ram_begin    = ORIGIN(comm_ram);
    loader_ram_size     = LENGTH(comm_ram);
    empty_memory_size   = loader_ram_size - (bss_end - loader_ram_begin);

#if defined (BFLT_AUTH_BURN)
    _bflt_addr = ORIGIN(bflt_code);
    _bflt_size = LENGTH(bflt_code);
#endif
}



