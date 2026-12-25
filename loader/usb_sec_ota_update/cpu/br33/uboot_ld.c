// *INDENT-OFF*
//



UPDATA_SIZE     = 0x200;

// TODO:不同sof的ram大小不同,FPGA暂时固定为该地址
#if FPGA_BR33_COMPILE_DEBUG
/* UPDATA_BEGIN    = 0x7ec0000 + 0x40000 - UPDATA_SIZE; */
UPDATA_BEGIN    = 0x7fbfe00;
#else
UPDATA_BEGIN    = _MASK_EXPORT_MEM_BEGIN - UPDATA_SIZE;
#endif
UBOOT_RAM_SIZE  = 8K;

#ifdef ROM_SECURE_BOOT
#else
#endif

MEMORY
{
    cache_ram   :   ORIGIN = 0x1000000 ,  LENGTH = 8K
	code_zone   :   ORIGIN =__SFC_MEMORY_START_ADDR + 0x110 ,  LENGTH = 32K
	sram_zone   :   ORIGIN = _UBOOT_LOADER_RAM_START,  LENGTH = UBOOT_RAM_SIZE
}

SECTIONS
{
    . = ORIGIN(cache_ram);
    .bss_cache ALIGN(4) (NOLOAD):
    {
    } > cache_ram

    . = ORIGIN(code_zone);
    .text ALIGN(4):SUBALIGN(4)
    {
        text_begin = . ;
        KEEP(*(.start*))
        *(.text*)
        *(*.text)
        *(.rodata*)
        . = ALIGN(4);
        *(*.text.const)
        . = ALIGN(4);

        _device_node_begin = .;
        PROVIDE(device_node_begin = .);
        KEEP(*(.device))
        _device_node_end = .;
        PROVIDE(device_node_end = .);

        . = ALIGN(4);
        __usb_class_start = .;
        PROVIDE(__usb_class_start = .);
        KEEP(*(.usb.class))
        PROVIDE(__usb_class_end = .);
        __usb_class_end = .;

        text_end = . ;

    } > code_zone

    . = ORIGIN(sram_zone);
    .data ALIGN(4):SUBALIGN(4)
    {
        *(*.text.cache.L1)
        *(.data*)
        *(*.data.data)
        . = ALIGN(4);

    } > sram_zone

    .bss ALIGN(4) (NOLOAD):SUBALIGN(4)
    {
        *(.stack*)
        *(.bss)
        *(*.data.bss)
        . = ALIGN(4);
    } > sram_zone

    .bss_noinit ALIGN(4) (NOLOAD):SUBALIGN(4)
    {
        *(.bss_noinit)
        . = ALIGN(4);
    } > sram_zone

    .heap_buf ALIGN(4):
    {
        PROVIDE(_heap_start = .);
        . = LENGTH(sram_zone) + ORIGIN(sram_zone);
        PROVIDE(_heap_end = .);
    } > sram_zone


    data_addr = ADDR(.data);
    data_begin = text_end;
    data_size = SIZEOF(.data);

    bss_begin  = ADDR(.bss);
    bss_size   = SIZEOF(.bss);
    bss_end    = bss_begin + bss_size;

}



