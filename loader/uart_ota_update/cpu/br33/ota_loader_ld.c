// *INDENT-OFF*
//

/*  BR33 RAM mapping
 *
 *  +--------------------------------------------------------+
 *  |                br33 RAM mapping                        |
 *  +-------------------------------------------0x7FC0000 ---|  EX_CODE_END(高地址)
 *  |               UPDATE_PARAM                   (0x200)   |  位于 EX_CODE 顶部
 *  +-------------------------------------------0x7FBFE00 ---|  UPDATE_BEGIN
 *  |                                                        |
 *  |               EX_CODE                    (768K:0xC0000)|
 *  |                                                        |
 *  +-------------------------------------------0x7F00000 ---|  EX_CODE_BEGIN
 *  |                                                        |
 *  |               OTA_FIRST                                |  SEC_DEAL=1 一级loader
 *  +-------------------------------------------0x7EF8000 ---|  OTA_FIRST_BEGIN
 *  |                                                        |
 *  |               OTA_SECOND                 (216K:0x36000)|
 *  +-------------------------------------------0x7EC2000 ---|  UBOOT_END/OTA_SECOND_BEGIN
 *  |               UBOOT                        (8K:0x2000) |
 *  +-------------------------------------------0x7EC0000 ---|  UBOOT_BEGIN(低地址)
 *  +--------------------------------------------------------+
 *
 *  OTA_LOADER_SEC_DEAL=1: 本工程为一级loader, 链接到 OTA_FIRST(0x7EF8000);
 *                         运行时把二级loader加载到 OTA_SECOND(0x7EC2000, SEC_OTA_CODE_BEGIN)
 *  OTA_LOADER_SEC_DEAL=0: 本工程直接作为二级loader, 链接到 OTA_SECOND(0x7EC2000)
 *  无一级loader(NO_SEC_OTA_MODULE)时, OTA_SECOND 可延伸到 EX_CODE_BEGIN(0x7F00000),
 *  即 248K:0x3E000
 */

/* p11_code.bin 的真实字节数,由 cpu/br33/Makefile 以 -DP11_SIZE=xxx 注入到链接脚本预处理 */
#ifndef P11_SIZE
#define P11_SIZE 0
#endif

UPDATA_SIZE     = 0x200;

#if FPGA_BR33_COMPILE_DEBUG
// TODO:不同sof的ram大小不同,FPGA暂时固定为该地址
/* UPDATA_BEG    = 0x7ec0000 + 0x40000 - UPDATA_SIZE; */
UPDATA_BEG    = 0x7fbfe00;
#else
UPDATA_BEG    = _MASK_EXPORT_MEM_BEGIN - UPDATA_SIZE;
#endif
UPDATA_BEGIN = UPDATA_BEG;

EX_CODE_BEGIN = 0x7f00000;
EX_CODE_SIZE = 0xc0000;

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
OTA_CODE_BEGIN  =   _OTA_FIRST_CODE_BEGIN; //跑ram
SEC_OTA_CODE_BEGIN   = _OTA_SECOND_CODE_BEGIN;         /*二级LOADER中第一级loader RAM地址*/
OTA_CODE_SIZE   = UPDATA_BEG - OTA_CODE_BEGIN;
#else
OTA_CODE_BEGIN   = _OTA_SECOND_CODE_BEGIN; //跑ram
#if defined(NO_SEC_OTA_MODULE)
/* 没有一级loader占住 OTA_FIRST, 可直接用到 EX_CODE_BEGIN, 多32K */
OTA_CODE_SIZE   = EX_CODE_BEGIN - OTA_CODE_BEGIN;
#else
OTA_CODE_SIZE    = _OTA_FIRST_CODE_BEGIN - OTA_CODE_BEGIN;
#endif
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
    ex_code    : ORIGIN = EX_CODE_BEGIN,            LENGTH = EX_CODE_SIZE
#else
	text_code   : ORIGIN = OTA_CODE_BEGIN,  			LENGTH = OTA_CODE_SIZE
	text_ram   : ORIGIN = RAM0_BEG, 		LENGTH = RAM0_SIZE
#endif

}

/* btctrler 以静态库形式参与链接，仅靠 KEEP(.p2m_msg_handler) 并不能把库成员拉进来；
 * 这里把 hw_bt_pmc.c 的处理函数声明为未定义符号，强制链接器从
 * btctrler_<suffix>.a 中抽取 hw_bt_pmc.o，否则主系统收不到 P11 发来的 MSG_BT_MAIN。 */
EXTERN(p2bt_irq_handler)

SECTIONS
{
#if defined(__UPDATE_RUN_RAM)
    . = ORIGIN(text_ram);
    .text :
    {
        *(.start*)
        *(.text*)
        *(.*.text)
        *(.bt_stack_code)
        *(.bt_stack_code.*)
        *(*_code)
        *(*_text)
        *(.rodata*)
        *(.*.text.const)
        *(.cmac_app_const)
        *(.bt_stack_const)
        *(.ble_rf_const)
        *(*_const)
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
        /* BLE 控制器的常量/数据必须随 .text 一起进镜像：
         * __UPDATE_RUN_RAM 下启动代码不拷贝 .data(data_size=0)，
         * 放在 .p11(NOLOAD) 之后的独立段既不在镜像内也不会被清零，
         * 会保留 RAM 残留值(stack_run_loop_head 等指针变成野指针) */
        *(.ble_rf_data)
        *(.bt_stack_data)
        *(*_data)
        *(.hsafe.code*)
        *(.volatile_ram_code)
        _SPI_CODE_START = .;
        *(.vm_sfc.text.cache)
            . = ALIGN(32);
        _SPI_CODE_END = .;
        *(.*.text.cache.L1)

		. = ALIGN(4);
		p2m_msg_handler_begin = .;
		PROVIDE(p2m_msg_handler_begin = .);
		KEEP(*(.p2m_msg_handler))
		PROVIDE(p2m_msg_handler_end = .);
		p2m_msg_handler_end = .;

        . = ALIGN(4);
        _device_node_begin = .;
        PROVIDE(device_node_begin = .);
        KEEP(*(.device))
        _device_node_end = .;
        PROVIDE(device_node_end = .);

        . = ALIGN(32);
    } > text_ram

    /* p11_code.bin 运行时紧随 .text 之后,占位避免被 .bss/heap 覆盖 */
#ifdef CONFIG_LOAD_PMC_ENABLE
    .p11 (NOLOAD):
    {
        . = . + P11_SIZE;
    } > text_ram
#endif
#else
    . = ORIGIN(text_code);
    .text :
    {
        *(.start*)
        *(.text*)
        *(.*.text)
        *(.bt_stack_code)
        *(.bt_stack_code.*)
        *(*_code)
        *(*_text)
        *(.rodata*)
        *(.*.text.const)
        *(.cmac_app_const)
        *(.bt_stack_const)
        *(.ble_rf_const)
        *(*_const)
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
        /* 同 __UPDATE_RUN_RAM 分支：归入 .data，由启动代码 data 拷贝段统一初始化 */
        *(.ble_rf_data)
        *(.bt_stack_data)
        *(*_data)
        *(.volatile_ram_code)
        . = ALIGN(32);
    } > text_ram
#endif

    /* 注意：不要再把 .ble_rf_data/.bt_stack_data 放到 .p11 之后的独立段。
     * p11 镜像是 NOLOAD 占位、运行时追加在镜像末尾，.p11 之后的内容
     * 既不在烧录镜像内，也不在启动代码的 data/bss 初始化范围内。 */

    .bss ALIGN(32) (NOLOAD):
    {
        _cpu0_sstack_begin = .;
        *(.stack*)
        _cpu0_sstack_end = .;

        *(.bss)
        *(.*.data.bss)
        *(.ble_rf_bss)
        *(.bt_stack_bss)
        *(*_bss)
        *(.usb_ep0)
        *(.usb_config_var)
        *(.update_buf)
        /* *(.bredr_rxtx_bulk) */
        . = ALIGN(32);
    } > text_ram

    .bt_bss ALIGN(32) (NOLOAD) :SUBALIGN(4)
    {
        *(.bd_base)
        *(.comm_rf_para)
        *(.bd_base1)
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

bt_ram_begin = ADDR(.bt_bss);
bt_ram_size  = SIZEOF(.bt_bss);

#if defined(__UPDATE_RUN_RAM)
data_addr  = 0 ;
data_begin = 0 ;
data_size =  0;

p11_begin = text_end ;
p11_size =  P11_SIZE;
#else
data_addr  = ADDR(.data) ;
data_begin = text_end ;
data_size =  SIZEOF(.data) ;
data_end    = data_begin + data_size;

p11_begin = data_end ;
p11_size =  P11_SIZE;
#endif
