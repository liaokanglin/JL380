// *INDENT-OFF*
#include "app_config.h"
#include "sdk_config.h"
/* #include "audio_config_def.h" */

/* ==================================  BR35 SDK memory ============================================

 _______________
|    update     |
|_______________|___ RAM_LIMIT_H
|     HEAP      |
|_______________|___ data_code_pc_limit_H
| audio overlay |
|_______________|
|   data_code   |
|_______________|___ data_code_pc_limit_L
|     bss       |
|_______________|
|     data      |
|_______________|
|     TLB       |
|_______________|
|   irq_stack   |
|_______________|
|   boot info   |
|_______________|___ RAM_LIMIT_L
|rom export ram |
|_______________|___ 0x100200
|   isr base    |
|_______________|___ 0x100000

 =============================================================================================== */

#if (defined(CONFIG_FPGA_ENABLE) && defined(CONFIG_BR33_FPGA_VERIFY_VDO_EN))
#include "maskrom_stubs_s_vdo.ld"
#elif CPU_CORE_NUM > 1
#include "maskrom_stubs_d.ld"
#else
#include "maskrom_stubs_s.ld"
#endif

/* 独立启动入口已裁减: 不再 EXTERN(_start), loader 由主系统经 .api_tab 调用 */
EXTERN(
#include "sdk_used_list.c"
);

UPDATE_SIZE = 0x200;
UPDATE_BEG = 0x7fbfe00;


EX_CODE_BEGIN = 0x7f00000;//0x7ef9000;//0x10054c;
EX_CODE_SIZE  = 0x1f000;
/* EX_CODE_SIZE  = 0xc0000; */
EX_CODE_END	  = EX_CODE_BEGIN + EX_CODE_SIZE;
EX_RAM_BEGIN  = EX_CODE_BEGIN + EX_CODE_SIZE;
EX_RAM_SIZE   = UPDATE_BEG - EX_RAM_BEGIN;

RAM_LIMIT_L     = _MASK_EXPORT_MEM_BEGIN  + _MASK_EXPORT_MEM_SIZE;
RAM_LIMIT_H     = UPDATE_BEG;
PHY_RAM_SIZE    = RAM_LIMIT_H - RAM_LIMIT_L;

RAM0_BEG = RAM_LIMIT_L;
RAM0_END = RAM_LIMIT_H;
RAM0_SIZE = EX_RAM_SIZE;

//from mask export
ISR_BASE       = _IRQ_MEM_ADDR;

/* RAM0_BEG = RAM_LIMIT_L; */
/* RAM0_END = RAM_LIMIT_H; */
/* RAM0_SIZE = RAM0_END - RAM0_BEG; */


PSRAM_BEGIN     = 0x14000000;

#if !TCFG_PSRAM_DEV_ENABLE
FREE_DACHE_WAY = TCFG_FREE_DCACHE_WAY;
FREE_IACHE_WAY = TCFG_FREE_ICACHE_WAY;
DCACHE_RAM_SIZE = FREE_DACHE_WAY*8K;
ICACHE_RAM_SIZE = FREE_IACHE_WAY*8K;
PSRAM_SIZE      = 0;
#else
// 使能psram时,默认不将cache当ram用
FREE_DACHE_WAY = 0;
FREE_IACHE_WAY = 0;
DCACHE_RAM_SIZE = 0;
ICACHE_RAM_SIZE = 0;
PSRAM_SIZE      = TCFG_PSRAM_SIZE;
#endif

PSRAM_END       = PSRAM_BEGIN + PSRAM_SIZE;

MEMORY
{
	code0(rx) : ORIGIN = EX_CODE_BEGIN, LENGTH = EX_CODE_SIZE
	ram0(rwx) : ORIGIN = EX_RAM_BEGIN, LENGTH = EX_RAM_SIZE

    psram(rwx)        : ORIGIN = PSRAM_BEGIN, LENGTH = PSRAM_SIZE
}

/* ENTRY(_start) */

SECTIONS
{

    . = ORIGIN(code0);
    .text ALIGN(4):SUBALIGN(4)
    {
        PROVIDE(text_rodata_begin = .);

		. = ALIGN(4);
        API_TAB_BEGIN = .;
		KEEP(*(.api_tab))
		API_TAB_END = .;

        *(.startup.text)

		*(.text)
		*(.text*)
		*(.*.text)

		. = ALIGN(4);
		*(.rodata)
		*(.rodata*)
		*(.*.rodata)

		. = ALIGN(4);
		__VERSION_BEGIN = .;
        KEEP(*(.sys.version))
        __VERSION_END = .;

        *(.noop_version)

        . = ALIGN(4);
        lcd_interface_begin = .;
        KEEP(*(.lcd_if_info))
        lcd_interface_end = .;

        . = ALIGN(4);
        lcd_device_begin = .;
        KEEP(*(.lcd_device_info))
        lcd_device_end = .;

		. = ALIGN(4);
		KEEP(*(.ui_entry_const))
		. = ALIGN(4);
		KEEP(*(.ui_entry_code))

		. = ALIGN(4);
		KEEP(*(.ui_entry_data))

		. = ALIGN(4);
		KEEP(*(.ui_entry_bss))

        . = ALIGN(4);
        *(.data)
        *(.data*)
        *(.*.data)

        . = ALIGN(4);
        *(.bss)
        *(.bss*)
        *(.*.bss)

        . = ALIGN(4);
        *(.volatile_ram)

        *(.mem_heap)

		. = ALIGN(32);


		. = ALIGN(32);
        *(.must_ram_code)
		. = ALIGN(32);
        *(.gpio.text.cache.L1)
		. = ALIGN(32);
        *(.gpio.text.cache.L2)
		. = ALIGN(32);
        *(.volatile_ram_code)
		. = ALIGN(32);
        *(.memory.text.cache.L1)
		. = ALIGN(32);
        *(.spin_lock.text.cache.L1)
		. = ALIGN(32);
        *(.power_driver.text.cache.L1)
		. = ALIGN(32);
        /* dcache.c 用 code_seg(".cache") 放置 cache 维护函数；漏掉此规则会让它成为
        ** 孤儿段，不被 download.sh 打包，调用 DcuFlushinvRegion 会跳到未加载地址死机 */
        *(.cache)
		. = ALIGN(32);
	  } > code0


    . = ORIGIN(ram0);


	//TLB 起始需要4K 对齐；
    .mmu_tlb ALIGN(0x1000):
    {
        *(.mmu_tlb_segment);
    } > ram0

	.data ALIGN(32):SUBALIGN(4)
	{
		. = ALIGN(32);
    } > ram0

	.data_code ALIGN(32):SUBALIGN(4)
	{
		data_code_pc_limit_begin = .;
		. = ALIGN(32);
    } > ram0
	data_code_pc_limit_end = .;

	.bss ALIGN(32):SUBALIGN(4)
    {
        . = ALIGN(32);
        *(.mem_malloc)
    } > ram0

    /* . = ORIGIN(ram0); */
	.boot_info ALIGN(32):
	{
        *(.boot_info)
        . = ALIGN(256);
        // 需要避免与uboot和maskrom冲突
        *(.debug_record)
        . = ALIGN(4);
	} > ram0

	.irq_stack ALIGN(32):
    {
        _cpu0_sstack_begin = .;
        *(.cpu0_stack)
        _cpu0_sstack_end = .;
		. = ALIGN(4);

        _cpu1_sstack_begin = .;
        *(.cpu1_stack)
        _cpu1_sstack_end = .;
		. = ALIGN(4);

    } > ram0

    _HEAP_BEGIN = . ;
#if CONFIG_LCD_BUF_STATIC_RAM_LEN
    _HEAP_END = UPDATE_BEG - CONFIG_LCD_BUF_STATIC_RAM_LEN;
#else
    _HEAP_END = UPDATE_BEG;
#endif
	_LCD_BUF_STATIC_START = _HEAP_END;
	_LCD_BUF_STATIC_END = UPDATE_BEG;

PROVIDE(HEAP_BEGIN = _HEAP_BEGIN);
PROVIDE(HEAP_END = _HEAP_END);
_MALLOC_SIZE = _HEAP_END - _HEAP_BEGIN;
PROVIDE(MALLOC_SIZE = _HEAP_END - _HEAP_BEGIN);

    . = ORIGIN(psram);
    .ps_ram_data_code ALIGN(32):
    {
        *(.psram_data)
        *(.psram_code)
        . = ALIGN(4);
    } > psram

    .ps_ram_bss ALIGN(32):
    {
        *(.psram_bss)
#if	TCFG_PSRAM_DEV_ENABLE
		*(.memp_memory_x)
#endif
        . = ALIGN(4);
    } > psram

    .ps_ram_noinit ALIGN(32):
    {
        *(.psram_noinit)
        . = ALIGN(4);
    } > psram

    _PSRAM_HEAP_BEGIN = .;
    _PSRAM_HEAP_END = PSRAM_END;
PROVIDE(PSRAM_HEAP_BEGIN = _PSRAM_HEAP_BEGIN);
PROVIDE(PSRAM_HEAP_END = _PSRAM_HEAP_END);
}

//================== mmu tlb addr check ======================
// mmu tlb的位置不合理,可能会由于对齐产生较大的内存空隙(空隙无法使用)
/* ASSERT(ADDR(.mmu_tlb) <= 0x101000,"mmu tlb location unreasonable !!!"); */


//================ OVERLAY Code Info Export ==================//
#ifndef CONFIG_CODE_MOVABLE_ENABLE
/* aec_addr = ADDR(.overlay_aec); */
/* aec_begin = data_code_begin + data_code_size; */
/* aec_size =  SIZEOF(.overlay_aec); */

/* aac_addr = ADDR(.overlay_aac); */
/* aac_begin = aec_begin + aec_size; */
/* aac_size =  SIZEOF(.overlay_aac); */
#endif

//================ psram ==================//
#ifndef CONFIG_CODE_MOVABLE_ENABLE
/* ps_ram_data_code_begin = aac_begin + aac_size; */
ps_ram_data_code_begin = 0;//aac_begin + aac_size;
#else
ps_ram_data_code_begin = data_code_begin + data_code_size;
#endif
ps_ram_data_code_addr = ADDR(.ps_ram_data_code);
ps_ram_data_code_size = SIZEOF(.ps_ram_data_code);

//================== Section Info Export ====================//
text_begin  = ADDR(.text);
text_size   = SIZEOF(.text);
text_end    = text_begin + text_size;
ASSERT((text_size % 4) == 0,"!!! text_size Not Align 4 Bytes !!!");

bss_begin = ADDR(.bss);
bss_size  = SIZEOF(.bss);
bss_end    = bss_begin + bss_size;
ASSERT((bss_size % 4) == 0,"!!! bss_size Not Align 4 Bytes !!!");

data_addr = ADDR(.data);
data_begin = text_begin + text_size;
data_size =  SIZEOF(.data);
ASSERT((data_size % 4) == 0,"!!! data_size Not Align 4 Bytes !!!");

data_code_addr = ADDR(.data_code);
data_code_begin = data_begin + data_size;
data_code_size =  SIZEOF(.data_code);
ASSERT((data_code_size % 4) == 0,"!!! data_code_size Not Align 4 Bytes !!!");

//===================== HEAP Info Export =====================//
/* ASSERT(_HEAP_BEGIN >= bss_begin,"_HEAP_BEGIN < bss_begin"); */
/* ASSERT(_HEAP_BEGIN >= data_addr,"_HEAP_BEGIN < data_addr"); */
/* ASSERT(_HEAP_BEGIN >= data_code_addr,"_HEAP_BEGIN < data_code_addr"); */
//ASSERT(_HEAP_BEGIN >= moveable_slot_addr,"_HEAP_BEGIN < moveable_slot_addr");
//ASSERT(_HEAP_BEGIN >= __report_overlay_begin,"_HEAP_BEGIN < __report_overlay_begin");
//

ASSERT(MALLOC_SIZE  >= 0x8000, "heap space too small !")

//============================================================//
//=== report section info begin:
//============================================================//
report_text_beign = ADDR(.text);
report_text_size = SIZEOF(.text);
report_text_end = report_text_beign + report_text_size;

report_mmu_tlb_begin = ADDR(.mmu_tlb);
report_mmu_tlb_size = SIZEOF(.mmu_tlb);
report_mmu_tlb_end = report_mmu_tlb_begin + report_mmu_tlb_size;

report_boot_info_begin = ADDR(.boot_info);
report_boot_info_size = SIZEOF(.boot_info);
report_boot_info_end = report_boot_info_begin + report_boot_info_size;

report_irq_stack_begin = ADDR(.irq_stack);
report_irq_stack_size = SIZEOF(.irq_stack);
report_irq_stack_end = report_irq_stack_begin + report_irq_stack_size;

report_data_begin = ADDR(.data);
report_data_size = SIZEOF(.data);
report_data_end = report_data_begin + report_data_size;

report_bss_begin = ADDR(.bss);
report_bss_size = SIZEOF(.bss);
report_bss_end = report_bss_begin + report_bss_size;

report_data_code_begin = ADDR(.data_code);
report_data_code_size = SIZEOF(.data_code);
report_data_code_end = report_data_code_begin + report_data_code_size;


ps_ram_bss_addr = ADDR(.ps_ram_bss);
ps_ram_bss_size = SIZEOF(.ps_ram_bss);


ps_ram_noinit_addr = ADDR(.ps_ram_noinit);
ps_ram_noinit_size = SIZEOF(.ps_ram_noinit);

report_heap_beign = _HEAP_BEGIN;
report_heap_size = _HEAP_END - _HEAP_BEGIN;
report_heap_end = _HEAP_END;


br33_PHY_RAM_SIZE = PHY_RAM_SIZE;
br33_SDK_RAM_SIZE = report_mmu_tlb_size + \
					report_boot_info_size + \
					report_irq_stack_size + \
					report_data_size + \
					report_bss_size + \
					report_data_code_size + \
					report_heap_size;
//============================================================//
//=== report section info end
//============================================================//

