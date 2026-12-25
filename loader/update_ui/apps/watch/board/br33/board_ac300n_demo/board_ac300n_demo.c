#include "app_config.h"
#include "sdk_config.h"
#include "dbi.h"
#include "ui/lcd_spi/lcd_drive.h"
#include "ui/ui_api.h"
#include "asm/psram_api.h"
#include "asm/cpu.h"

#if 1//def CONFIG_BOARD_AC300N_DEMO

const struct dbi_signal_remap develop_board_qspi_signal_remap_tab[] = {
    {DBI_CSX, TCFG_LCD_PIN_CS},//SPI/MCU - DBI_CSX, RGB - VSYNC
    {DBI_SCL, TCFG_LCD_PIN_SCL},//SPI - SCL, MCU - WRX, RGB - DCLK

#if ((defined TCFG_LCD_PIN_RWX)&&(TCFG_LCD_PIN_RWX != NO_CONFIG_PORT))
    {DBI_RWX, TCFG_LCD_PIN_RWX},
#endif
#if ((defined TCFG_LCD_PIN_DC)&&(TCFG_LCD_PIN_DC != NO_CONFIG_PORT))
    {DBI_DCX, TCFG_LCD_PIN_DC},
#endif

    //data
    {DBI_D0, TCFG_LCD_PIN_D0},
#if ((defined TCFG_LCD_PIN_DATA_NUM)&&(TCFG_LCD_PIN_DATA_NUM > 1))
    {DBI_D1, TCFG_LCD_PIN_D1},
#if ((defined TCFG_LCD_PIN_DATA_NUM)&&(TCFG_LCD_PIN_DATA_NUM == 4))
    {DBI_D2, TCFG_LCD_PIN_D2},
    {DBI_D3, TCFG_LCD_PIN_D3},
#endif // TCFG_LCD_PIN_DATA_NUM == 4
#endif // TCFG_LCD_PIN_DATA_NUM > 1
};

// MCU 接口信号映射（8bit）：由板级 TCFG_LCD_MCU_PIN_* 配置决定
const struct dbi_signal_remap dbi_8bit_mcu_signal_remap_tab[] = {
    {DBI_CSX, TCFG_LCD_MCU_PIN_CS},//SPI/MCU - DBI_CSX
    {DBI_DCX, TCFG_LCD_MCU_PIN_DC},//SPI/MCU - DBI_DCX(RS)
    {DBI_SCL, TCFG_LCD_MCU_PIN_RWX},//SPI - SCL, MCU - WRX
#if ((defined TCFG_LCD_MCU_PIN_RDX)&&(TCFG_LCD_MCU_PIN_RDX != NO_CONFIG_PORT))
    {DBI_RWX, TCFG_LCD_MCU_PIN_RDX},//MCU - RDX
#endif

    {DBI_D0,  TCFG_LCD_MCU_PIN_D0},
    {DBI_D1,  TCFG_LCD_MCU_PIN_D1},
    {DBI_D2,  TCFG_LCD_MCU_PIN_D2},
    {DBI_D3,  TCFG_LCD_MCU_PIN_D3},
    {DBI_D4,  TCFG_LCD_MCU_PIN_D4},
    {DBI_D5,  TCFG_LCD_MCU_PIN_D5},
    {DBI_D6,  TCFG_LCD_MCU_PIN_D6},
    {DBI_D7,  TCFG_LCD_MCU_PIN_D7},
};

//推屏使用有专门硬件模块,不是普通spi模块,io固定,根据屏幕驱动类似输出时序
LCD_SPI_PLATFORM_DATA_BEGIN(lcd_spi_data) = {
    .pin_reset = TCFG_LCD_PIN_RESET,
    .pin_en = TCFG_LCD_PIN_EN,
    .pin_en_ex = NO_CONFIG_PORT,
    .pin_te = TCFG_LCD_PIN_TE,
    .pin_bl = TCFG_LCD_PIN_BL,
    // DBI io映射
#if defined(TCFG_LCD_RGB_ST7701S_480x800_ENABLE) && TCFG_LCD_RGB_ST7701S_480x800_ENABLE
    //RGB接口，需要初始化
    .dbi_hw = {
        .remap_tab = dbi_24bit_rgb_signal_remap_tab,
        .remap_tab_size = sizeof(dbi_24bit_rgb_signal_remap_tab) / sizeof(dbi_24bit_rgb_signal_remap_tab[0]),
        .rgb = {//任意gpio
            .data_bus = DATA_BUS_24BIT,
            .use_soft_spi = true,
            .soft_spi_cs = IO_PORTH_01,
            .soft_spi_scl = IO_PORTH_02,
            .soft_spi_sda = IO_PORTH_03,
        },
    }
#elif defined(TCFG_LCD_RGB_480x272_ENABLE) && TCFG_LCD_RGB_480x272_ENABLE
    //RGB接口，不用初始化
    .dbi_hw = {
        .remap_tab = dbi_8bit_rgb_signal_remap_tab,
        .remap_tab_size = sizeof(dbi_8bit_rgb_signal_remap_tab) / sizeof(dbi_8bit_rgb_signal_remap_tab[0]),
        .eva_link_mode = LINKAGE_MODE_DMM,
        .rgb = {
            .data_bus = DATA_BUS_8BIT,
        }
    }
#elif defined(TCFG_LCD_MCU_JD5858_360x360_ENABLE) && TCFG_LCD_MCU_JD5858_360x360_ENABLE
    // MCU接口
    .dbi_hw = {
        .remap_tab = dbi_8bit_mcu_signal_remap_tab,
        .remap_tab_size = sizeof(dbi_8bit_mcu_signal_remap_tab) / sizeof(dbi_8bit_mcu_signal_remap_tab[0]),
        .mcu = {
            .data_bus = DATA_BUS_8BIT,
        }
    }
#elif (defined(TCFG_LCD_MCU_ST7789V_240x320_ENABLE) && TCFG_LCD_MCU_ST7789V_240x320_ENABLE)
    // MCU接口(儿童相机/对讲机 8bit ST7789V)
#if (TCFG_DBI_TYPE != CONFIG_DBI_TYPE_MCU)
#error "DBI TYPE ERROR, is MCU"
#endif
    .dbi_hw = {
        .remap_tab = dbi_8bit_mcu_signal_remap_tab,
        .remap_tab_size = sizeof(dbi_8bit_mcu_signal_remap_tab) / sizeof(dbi_8bit_mcu_signal_remap_tab[0]),
        .mcu = {
            .data_bus = DATA_BUS_8BIT,
        }
    }
#elif defined(TCFG_LCD_MCU_D54E4PA7551B_XP26_400x240_ENABLE) && TCFG_LCD_MCU_D54E4PA7551B_XP26_400x240_ENABLE
    // MCU接口
    .dbi_hw = {
        .remap_tab = dbi_18bit_mcu_signal_remap_tab,
        .remap_tab_size = sizeof(dbi_18bit_mcu_signal_remap_tab) / sizeof(dbi_18bit_mcu_signal_remap_tab[0]),
        .mcu = {
            .data_bus = DATA_BUS_9BIT,
        }
    }
#elif (defined(TCFG_LCD_MIPI_ST7701S_480x854_ENABLE) && TCFG_LCD_MIPI_ST7701S_480x854_ENABLE) ||\
      (defined(TCFG_LCD_MIPI_ILI9881C_800x1280_ENABLE) && TCFG_LCD_MIPI_ILI9881C_800x1280_ENABLE) || \
	  (defined(TCFG_LCD_MIPI_CO5300_466x466_ENABLE) && TCFG_LCD_MIPI_CO5300_466x466_ENABLE) || \
	  (defined(TCFG_LCD_MIPI_JD9165T_1024x600_ENABLE) && TCFG_LCD_MIPI_JD9165T_1024x600_ENABLE)
#if (TCFG_DBI_TYPE != CONFIG_DBI_TYPE_MIPI)
#error "DBI TYPE ERROR, is MIPI"
#endif
    .dbi_hw = {
        .mipi = {
            .lane_num = TCFG_MIPI_PIN_DATA_NUM,
            .x0_sel = TCFG_MIPI_PIN_X0,
            .x0_inv = TCFG_MIPI_X0_INV,
            .x1_sel = TCFG_MIPI_PIN_X1,
            .x1_inv = TCFG_MIPI_X1_INV,
            .x2_sel = TCFG_MIPI_PIN_X2,
            .x2_inv = TCFG_MIPI_X2_INV,

            // lcd_reset_enter -> LP11 -> lcd_reset_exit复位流程(部分MIPI屏需要按照该复位流程进行复位)
            .lcd_reset_pin = TCFG_LCD_PIN_RESET,
            .lcd_reset_enter = lcd_reset_enter,
            .lcd_reset_exit = lcd_reset_exit,
        }
    }
#else
#if (TCFG_DBI_TYPE != CONFIG_DBI_TYPE_SPI)
#error "DBI TYPE ERROR, is SPI"
#endif
    .dbi_hw = {
        .remap_tab = develop_board_qspi_signal_remap_tab,
        .remap_tab_size = sizeof(develop_board_qspi_signal_remap_tab) / sizeof(develop_board_qspi_signal_remap_tab[0]),
    }
#endif
    LCD_SPI_PLATFORM_DATA_END()
};

const struct ui_devices_cfg ui_cfg_data = {
    .type = 0,//TFT_LCD,
    .private_data = (void *) &lcd_spi_data,
};


#if TCFG_PSRAM_DEV_ENABLE
PSRAM_PLATFORM_DATA_BEGIN(psram_config)
.power_port = TCFG_PSRAM_POWER_PORT,//power io
.port = TCFG_PSRAM_PORT_SEL	,//默认A口
.mode = TCFG_PSRAM_MODE,//4线读写
.init_clk = TCFG_PSRAM_INIT_CLK,//hz
PSRAM_PLATFORM_DATA_END()
#endif//TCFG_PSRAM_DEV_ENABLE

void eva_init_code(void);
void board_init()
{
    eva_init_code();
#if TCFG_PSRAM_DEV_ENABLE
    psram_init(&psram_config);
#endif
}

#endif
