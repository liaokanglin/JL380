// *INDENT-OFF*
//



UPDATA_SIZE     = 0x200;

#if FPGA_BR33_COMPILE_DEBUG
// TODO:不同sof的ram大小不同,FPGA暂时固定为该地址
/* UPDATA_BEG    = 0x7ec0000 + 0x40000 - UPDATA_SIZE; */
UPDATA_BEG    = 0x7fbfe00;
#else
UPDATA_BEG    = _MASK_EXPORT_MEM_BEGIN - UPDATA_SIZE;
#endif
UPDATA_BEGIN = UPDATA_BEG;



RAM_LIMIT_L     = _RAM_LIMIT_L;
RAM_LIMIT_H     = UPDATA_BEG;
PHY_RAM_SIZE    = RAM_LIMIT_H - RAM_LIMIT_L;

RAM0_BEG 		= RAM_LIMIT_L; /*注意不要和uboot重叠 */
RAM0_SIZE 		= PHY_RAM_SIZE;

#if defined(__UPDATE_RUN_RAM) //跑ram

#ifndef __UBOOT_RAM_SIZE
// 这个宏应该在maskrom_stubs.ld中手动定义,如果没有定义则默认定义一个
#define __UBOOT_RAM_SIZE  0x2000
#endif
/* _OTA_FIRST_CODE_BEGIN   =  RAM_LIMIT_H - OTA_CODE_SIZE; //跑ram */
_OTA_FIRST_CODE_BEGIN   = 0x7EF8000;  // 可根据实际进行跳转,FPGA暂时设置为该地址
_OTA_SECOND_CODE_BEGIN  = __UBOOT_LOADER_RAM_START + __UBOOT_RAM_SIZE;
#if (OTA_LOADER_SEC_DEAL == 1)
OTA_CODE_SIZE   = 28K;
OTA_CODE_BEGIN  =   _OTA_FIRST_CODE_BEGIN; //跑ram
SEC_OTA_CODE_BEGIN   = _OTA_SECOND_CODE_BEGIN;         /*二级LOADER中第一级loader RAM地址*/
#else
OTA_CODE_BEGIN   = _OTA_SECOND_CODE_BEGIN; //跑ram
OTA_CODE_SIZE    = _OTA_FIRST_CODE_BEGIN - OTA_CODE_BEGIN;
#endif

#else
OTA_CODE_BEGIN   = __SFC_START_ADDR + 0x100 ; //跑flash
OTA_CODE_SIZE    = 2M;
#endif

/* UPDATA_BREDR_BASE_BEG = 0x2F0000; */

#ifdef ROM_SECURE_BOOT
#else
#endif

MEMORY
{
#if defined(__UPDATE_RUN_RAM)
	text_ram   : ORIGIN = OTA_CODE_BEGIN, 		LENGTH = OTA_CODE_SIZE
#else
	text_code   : ORIGIN = OTA_CODE_BEGIN,  			LENGTH = OTA_CODE_SIZE
	text_ram   : ORIGIN = RAM0_BEG, 		LENGTH = RAM0_SIZE
#endif

}
SECTIONS
{
#if defined(__UPDATE_RUN_RAM)
    . = ORIGIN(text_ram);
    .text :
    {
        *(.start*)
        *(.text*)
        *(.*.text)
        *(.rodata*)
        *(.*.text.const)
        . = ALIGN(4);
        __usb_class_start = .;
        PROVIDE(__usb_class_start = .);
        KEEP(*(.usb.class))
        PROVIDE(__usb_class_end = .);
        __usb_class_end = .;

        . = ALIGN(4);
        __usb_host_class_start = .;
        PROVIDE(__usb_host_class_start = .);
        KEEP(*(.usb.host.class))
        PROVIDE(__usb_host_class_end = .);
        __usb_host_class_end = .;

        *(.data*)
        *(.*.data)
        *(.hsafe.code*)
        *(.volatile_ram_code)
        _SPI_CODE_START = .;
        *(.vm_sfc.text.cache)
            . = ALIGN(32);
        _SPI_CODE_END = .;
        *(.*.text.cache.L1)

        . = ALIGN(4);
        _device_node_begin = .;
        PROVIDE(device_node_begin = .);
        KEEP(*(.device))
        _device_node_end = .;
        PROVIDE(device_node_end = .);

        . = ALIGN(32);
    } > text_ram
#else
    . = ORIGIN(text_code);
    .text :
    {
        *(.start*)
        *(.text*)
        *(.*.text)
        *(.rodata*)
        *(.*.text.const)
        . = ALIGN(4);
        __usb_class_start = .;
        PROVIDE(__usb_class_start = .);
        KEEP(*(.usb.class))
        PROVIDE(__usb_class_end = .);
        __usb_class_end = .;

        . = ALIGN(4);
        __usb_host_class_start = .;
        PROVIDE(__usb_host_class_start = .);
        KEEP(*(.usb.host.class))
        PROVIDE(__usb_host_class_end = .);
        __usb_host_class_end = .;

        _SPI_CODE_START = .;
        *(.vm_sfc.text.cache)
            . = ALIGN(32);
        _SPI_CODE_END = .;

        . = ALIGN(4);
        _device_node_begin = .;
        PROVIDE(device_node_begin = .);
        KEEP(*(.device))
        _device_node_end = .;
        PROVIDE(device_node_end = .);

        . = ALIGN(32);
    } > text_code

    . = ORIGIN(text_ram);
    .data ALIGN(32):
    {
        *(.*.text.cache.L1)
        *(.data*)
        *(.*.data)
        *(.volatile_ram_code)
        . = ALIGN(32);
    } > text_ram
#endif


    .bss ALIGN(32) (NOLOAD):
    {
        _cpu0_sstack_begin = .;
        *(.stack*)
        _cpu0_sstack_end = .;

        *(.bss)
        *(.*.data.bss)
        *(.usb_ep0)
        *(.usb_config_var)
        *(.update_buf)
        /* *(.bredr_rxtx_bulk) */
        . = ALIGN(32);
    } > text_ram

    .bss_noinit ALIGN(32) (NOLOAD):
    {
        *(.bss_noinit)
        . = ALIGN(32);
    } > text_ram



	/* . = ORIGIN(ex_code); */
	/* .ex_code (NOLOAD) :SUBALIGN(4) */
	/* { */
	/* 	. = LENGTH(ex_code); */
	/* } > ex_code */

	//cppcheck-suppress preprocessorErrorDirective
#if 0
	. = ORIGIN(reserved);
	.ver_tag ALIGN(4):
	{
		KEEP(*(.version_tag1))
		KEEP(*(.version_tag2))
		KEEP(*(.version_tag3))
		. = ALIGN(4);
	} > reserved

	. = ORIGIN(version_ram);
    .version ALIGN(32):
	{
        *(.ota_loader.version)
        . = ALIGN(32);
	} > version_ram
#endif

     .heap_buf ALIGN(4)://for systerm timer
    {
        PROVIDE(_heap_start = .);
        . = LENGTH(text_ram) + ORIGIN(text_ram);
        PROVIDE(_heap_end = .);
    } > text_ram



}


//================== Section Info Export ====================//
text_begin  = ADDR(.text);
text_size   = SIZEOF(.text);
text_end    = text_begin + text_size;

bss_begin  = ADDR(.bss);
bss_size   = SIZEOF(.bss);

#if defined(__UPDATE_RUN_RAM)
data_addr  = 0 ;
data_begin = 0 ;
data_size =  0;
#else
data_addr  = ADDR(.data) ;
data_begin = text_end ;
data_size =  SIZEOF(.data) ;
#endif
