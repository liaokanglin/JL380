#ifndef  __TZSFC_COMMON_H__
#define  __TZSFC_COMMON_H__


/*
 * tzsfc 公共头: 只能由各平台 interface/driver/cpu/{CPU}/asm/tzsfc.h
 * 在定义完下列平台差异宏之后 include, 不要直接 include 本文件:
 *   TZFLASH_SFC / TZFLASH_SFCDEC / TZFLASH_BOOTMMU / TZFLASH_SPI  SFC 寄存器别名
 *   SPI0_DODI_DISABLE()          关闭 SPI0 DODI 的寄存器操作
 *   FLASH_CPU_ADDR_END           flash 的 CPU 映射地址上限
 *   SFC_SUPPORT_DTR_MODE         是否支持 DTR 模式
 * 可选开关(不定义则默认 0):
 *   SFC_LEGACY_SFCX_MODE         旧一代 sfcx_mode 枚举编码(br27/br28)
 *   SFC_SUPPORT_DATA_WIDTH_API   声明 get_sfc_data_width()(SFC_HW_VER=v4 平台)
 */

#ifndef SFC_LEGACY_SFCX_MODE
#define SFC_LEGACY_SFCX_MODE    0
#endif

#ifndef SFC_SUPPORT_DATA_WIDTH_API
#define SFC_SUPPORT_DATA_WIDTH_API    0
#endif

#ifndef TZFLASH_SFC
#error "TZFLASH_SFC must be defined before including tzsfc_common.h"
#endif
#ifndef TZFLASH_SFCDEC
#error "TZFLASH_SFCDEC must be defined before including tzsfc_common.h"
#endif
#ifndef TZFLASH_BOOTMMU
#error "TZFLASH_BOOTMMU must be defined before including tzsfc_common.h"
#endif
#ifndef TZFLASH_SPI
#error "TZFLASH_SPI must be defined before including tzsfc_common.h"
#endif
#ifndef SPI0_DODI_DISABLE
#error "SPI0_DODI_DISABLE must be defined before including tzsfc_common.h"
#endif
#ifndef FLASH_CPU_ADDR_END
#error "FLASH_CPU_ADDR_END must be defined before including tzsfc_common.h"
#endif
#ifndef SFC_SUPPORT_DTR_MODE
#error "SFC_SUPPORT_DTR_MODE must be defined before including tzsfc_common.h"
#endif

#ifndef TZFLASH_LOADER2CACHE_MODE_EN
#define TZFLASH_LOADER2CACHE_MODE_EN    1//loader cache mode
#endif
#define SFC_SUPPORT_PART_NDEC_MODE    1
#define  CACHE_LINE_COUNT  32
#if SFC_LEGACY_SFCX_MODE
enum sfcx_mode {
    NORMAL_READ = 0,//old:0b0000  //CMD 1bit, ADDR 1bit clk < 30MHz
    FAST_READ = 1,      //old:0b0001  //CMD 1bit, ADDR 1bit
    DUAL_FAST_READ_OUTPUT = 2,      //CMD 1 WIRE, ADDR 1 WIRE  //old:0b0010
    QUAD_FAST_READ_OUTPUT = 3,      //CMD 1 WIRE, ADDR 1 WIRE  //old:0b0011
    DUAL_FAST_READ_IO = 4,          //CMD 1 WIRE, ADDR 2 WIRE  //old:0b0100
    QUAD_FAST_READ_IO = 5,          //CMD 1 WIRE, ADDR 4 WIRE  //old:0b0101
    DUAL_WIRE_SEND_COMMAND_MODE = 8,//CMD 2 WIRE, ADDR 2 WIRE
    QUAD_WIRE_SEND_COMMAND_MODE = 9,//CMD 4 WIRE, ADDR 4 WIRE

    DUAL_FAST_READ_IO_CONTINUE = 0x16, //CMD 1 WIRE,no cmd ADDR 2 WIRE  //old:0b0110
    QUAD_FAST_READ_IO_CONTINUE = 0x17, //CMD 1 WIRE,no cmd ADDR 4 WIRE//old:0b0111
    // QUAD_WIRE_SEND_COMMAND_IO_CONTINUE = 0x19,//CMD 4 WIRE,no cmd ADDR 4 WIRE
};
// 旧一代编码(br27/br28, SFC_HW_VER=v1):
//   2~5 为 FAST_READ 系列, 8/9 为 SEND_COMMAND 系列;
//   新一代(br29+)将 2/3 分配给 SEND_COMMAND, 两代同一数值
//   语义互换, 驱动代码不能跨代混用枚举数值;
//   枚举数值由 maskrom 内 tzsfc 驱动解释, 受 ROM ABI 约束
//   只允许原样搬运, 不允许改值或重排序;
#else
enum sfcx_mode {
    NORMAL_READ = 0,//old:0b0000  //CMD 1bit, ADDR 1bit clk < 30MHz
    FAST_READ = 1,      //old:0b0001  //CMD 1bit, ADDR 1bit
    DUAL_WIRE_SEND_COMMAND_MODE = 2,//CMD 2 WIRE, ADDR 2 WIRE
    QUAD_WIRE_SEND_COMMAND_MODE = 3,//CMD 4 WIRE, ADDR 4 WIRE
    DUAL_FAST_READ_OUTPUT = 4,      //CMD 1 WIRE, ADDR 1 WIRE  //old:0b0010
    QUAD_FAST_READ_OUTPUT = 5,      //CMD 1 WIRE, ADDR 1 WIRE  //old:0b0011
    DUAL_FAST_READ_IO = 6,          //CMD 1 WIRE, ADDR 2 WIRE  //old:0b0100
    QUAD_FAST_READ_IO = 7,          //CMD 1 WIRE, ADDR 4 WIRE  //old:0b0101

    DUAL_FAST_READ_IO_CONTINUE = 0x16, //CMD 1 WIRE,no cmd ADDR 2 WIRE  //old:0b0110
    QUAD_FAST_READ_IO_CONTINUE = 0x17, //CMD 1 WIRE,no cmd ADDR 4 WIRE//old:0b0111
    QUAD_WIRE_SEND_COMMAND_IO_CONTINUE = 0x13,//CMD 4 WIRE,no cmd ADDR 4 WIRE
};
// 新一代编码(br29+, SFC_HW_VER=v2/v3/v4):
//   2/3 为 SEND_COMMAND 系列, 4~7 为 FAST_READ 系列,
//   与旧一代(br27/br28)同一数值语义互换, 互不兼容;
//   枚举数值由 maskrom 内 tzsfc 驱动解释, 受 ROM ABI 约束
//   只允许原样搬运, 不允许改值或重排序;
//   平台选择哪一代由 asm/tzsfc.h 中的 SFC_LEGACY_SFCX_MODE 决定;
//   老平台的 QUAD_WIRE_SEND_COMMAND_IO_CONTINUE(0x19) 未启用;
#endif
extern u32 _SFC_TRIM_CODE_START;
extern u32 _SFC_TRIM_CODE_END;
extern u32 _SFC_MEMORY_START_ADDR[];
extern u32 _SFC_MEMORY_CACHE_SIZE[];
extern void sfc_resume(u32 disable_spi);
extern void sfc_suspend(u32 enable_spi);
extern u8 get_sfc_read_mode(void);
// get_sfc_data_width() 仅 SFC_HW_VER=v4 平台(br31/br33/br63/br67)
// 的 maskrom 提供, 由 tzsfc_v4.c 调用;
// 其余平台的 ROM 无此符号, 不能无条件声明,
// 否则新代码在老平台上会从链接错误退化为运行期缺符号;
// 平台用 SFC_SUPPORT_DATA_WIDTH_API 开启本声明;
// br56(SFC_HW_VER=v3) 支持 DTR 但 ROM 无此符号, 与 v4 平台区分;
// 声明位置需与旧文件一致: 紧跟 get_sfc_read_mode 之后;
#if SFC_SUPPORT_DATA_WIDTH_API
extern u8 get_sfc_data_width(void);
// 上面 #if 分支内保持有输出行, 与两分支的注释行数配合,
// 使预处理输出与拆分前的旧文件逐字节一致;
// (clang/gcc -E 对超过 8 行的连续非输出行折叠为 0 空行)
// 详见 lib/driver/tzflash/docs/tzsfc_unify_design.md 的等价性校验一节;
#else
// 空分支: 本平台无 get_sfc_data_width 符号;
// 注释行数与其他分支配合, 保证预处理输出与旧文件一致;
#endif
#include "lib_driver_config.h"
extern void sfc_drop_cache(void *ptr, u32 len);
enum sfcx_mode  sfc0_get_mode();
u32 sfc0_is_dtr_mode();
u32 sfc0_is_addr_4byte_mode();
u32 sfc0_is_continue_mode();
s8 sfc0_get_dummy();
s8 sfc0_get_dat_indly();
void sfc0_continue_switch(u8 continue_en);
void sfc0_dtr_continue_init(u8 dtr_mode, u8 continue_mode, s8 dummy_num);//base:ini
int clock_set_sfc_and_trim_dat_indly(u32 sfc_freq, u32 pll_sfc_sel, u32 pll_sfc_div, u32 pll_sfc_sel_last, u32 pll_sfc_div_last);

u32 sfc0_get_offset_addr();
u32 sfc0_get_enc_zone(u32 *saddr, u32 *eaddr);
void sfc0_set_enc_zone(u32 saddr, u32 eaddr);

int sfc_clk_trim_bk_check(u32 sfc_freq);
#endif

