#ifndef MSYS_SDK_CONFIG_H
#define MSYS_SDK_CONFIG_H

#define SUB_CASE_TYPE_WATCH                 0                // 手表
#define SUB_CASE_TYPE_AI_GLASSES            1                // AI眼镜
#define SUB_CASE_TYPE_DASHBOARD             2                // 仪表盘
#define SUB_CASE_TYPE_KID_CAMERA            3                // 儿童相机
#define SUB_CASE_TYPE_KID_INTERCOM 			4                // 儿童对讲机

#define TCFG_SUB_CASE_TYPE                        SUB_CASE_TYPE_DASHBOARD // 子项目

#define TCFG_PSRAM_DEV_ENABLE                     1                // PSRAM 使能
#define TCFG_PSRAM_SIZE                           0x800000         // PSRAM容量

#define TCFG_CLOCK_OSC_HZ                         24000000         // 晶振频率

#define TCFG_UI_ENABLE                            1                // GUI配置
#if TCFG_UI_ENABLE
#define CONFIG_JL_UI_ENABLE                       0                // JLUI
#define CONFIG_LVGL_UI_ENABLE                     1                // LVGL
#define TCFG_LCD_TP_USE_SAME_PWR                  1                // 触摸和屏幕公用电源
#define TCFG_TP_PIN_PWR                           NO_CONFIG_PORT   // 电源控制
#define TCFG_TP_PIN_RESET                         IO_PORTB_01      // 复位IO
#define TCFG_TP_PIN_INT                           IO_PORTB_04      // 中断IO
#define TCFG_TP_PIN_IIC_CH                        0x0              // IIC通道
#define CONFIG_DBI_TYPE_SPI                       0                // SPI
#define CONFIG_DBI_TYPE_MIPI                      1                // MIPI
#define CONFIG_DBI_TYPE_RGB                       2                // RGB
#define CONFIG_DBI_TYPE_MCU                       3                // MCU
#define TCFG_DBI_TYPE                             CONFIG_DBI_TYPE_MIPI // 接口类型
#define TCFG_LCD_PIN_EN                           NO_CONFIG_PORT   // 电源控制
#define TCFG_LCD_PIN_RESET                        IO_PORTB_11      // 复位IO
#define TCFG_LCD_PIN_BL                           IO_PORTE_04      // 背光控制
#define TCFG_LCD_PIN_BL_TYPE                      0                // 背光控制类型
#define TCFG_UI_LOWPOWER_EN                       0                // 允许亮屏进低功耗使能
#define TCFG_UI_LP_ENTER_DELAY_MS                 1000             // 活动结束后延迟进SLEEP(ms)
#define TCFG_UI_LP_TICK_MS                        100              // 缓进入节拍(ms)
#define TCFG_TP_COMMON_EN                         1                // 新TP公共层(0=旧单驱动)
#define TCFG_TP_LP_QUIET_MS                       300              // UP后静默窗口(ms)
#define TCFG_LCD_PIN_TE                           NO_CONFIG_PORT   // LCD TE
#define TCFG_LCD_PIN_CS                           IO_PORTB_05      // LCD CS
#define TCFG_LCD_PIN_SCL                          IO_PORTB_06      // LCD SCL
#define TCFG_LCD_PIN_RWX                          NO_CONFIG_PORT   // LCD RWX
#define TCFG_LCD_PIN_DC                           NO_CONFIG_PORT   // LCD DCX
#define TCFG_LCD_PIN_DATA_NUM                     4                // DATA数设置
#define TCFG_LCD_PIN_D0                           IO_PORTB_07      // SPI D0
#define TCFG_LCD_PIN_D1                           IO_PORTB_08      // SPI D1
#define TCFG_LCD_PIN_D2                           IO_PORTB_09      // SPI D2
#define TCFG_LCD_PIN_D3                           IO_PORTB_10      // SPI D3
#define TCFG_LCD_MCU_PIN_CS                       IO_PORTB_08      // LCD MCU CS
#define TCFG_LCD_MCU_PIN_RDX                      IO_PORTB_11      // LCD MCU RDX
#define TCFG_LCD_MCU_PIN_RWX                      IO_PORTB_06      // LCD MCU RWX
#define TCFG_LCD_MCU_PIN_DC                       IO_PORTB_07      // LCD MCU DCX
#define TCFG_LCD_MCU_PIN_DATA_NUM                 8                // DATA数设置
#define TCFG_LCD_MCU_PIN_DATA_CYCLE               1                // CYCLE数设置
#define TCFG_LCD_MCU_PIN_D0                       IO_PORTB_05      // MCU D0
#define TCFG_LCD_MCU_PIN_D1                       IO_PORTB_04      // MCU D1
#define TCFG_LCD_MCU_PIN_D2                       IO_PORTB_03      // MCU D2
#define TCFG_LCD_MCU_PIN_D3                       IO_PORTB_02      // MCU D3
#define TCFG_LCD_MCU_PIN_D4                       IO_PORTB_01      // MCU D4
#define TCFG_LCD_MCU_PIN_D5                       IO_PORTB_00      // MCU D5
#define TCFG_LCD_MCU_PIN_D6                       IO_PORTA_12      // MCU D6
#define TCFG_LCD_MCU_PIN_D7                       IO_PORTA_11      // MCU D7
#define TCFG_LCD_MCU_PIN_D8                       NO_CONFIG_PORT   // MCU D8
#define TCFG_LCD_MCU_PIN_D9                       NO_CONFIG_PORT   // MCU D9
#define TCFG_LCD_MCU_PIN_D10                      NO_CONFIG_PORT   // MCU D10
#define TCFG_LCD_MCU_PIN_D11                      NO_CONFIG_PORT   // MCU D11
#define TCFG_LCD_MCU_PIN_D12                      NO_CONFIG_PORT   // MCU D12
#define TCFG_LCD_MCU_PIN_D13                      NO_CONFIG_PORT   // MCU D13
#define TCFG_LCD_MCU_PIN_D14                      NO_CONFIG_PORT   // MCU D14
#define TCFG_LCD_MCU_PIN_D15                      NO_CONFIG_PORT   // MCU D15
#define TCFG_LCD_MCU_PIN_D16                      NO_CONFIG_PORT   // MCU D16
#define TCFG_LCD_MCU_PIN_D17                      NO_CONFIG_PORT   // MCU D17
#define TCFG_LCD_RGB_PIN_VSYNC                    IO_PORTB_08      // LCD RGB VSYNC
#define TCFG_LCD_RGB_PIN_HSYNC                    IO_PORTB_11      // LCD RGB HSYNC
#define TCFG_LCD_RGB_PIN_DCLK                     IO_PORTB_06      // LCD RGB DCLK
#define TCFG_LCD_RGB_PIN_DEN                      IO_PORTB_07      // LCD RGB DEN
#define TCFG_LCD_RGB_USE_SOFT_SPI                 0                // 使用软件SPI
#define TCFG_LCD_RGB_PIN_SPI_CS                   IO_PORTC_08      // LCD RGB SPI CS
#define TCFG_LCD_RGB_PIN_SPI_SCL                  IO_PORTC_05      // LCD RGB SPI SCL
#define TCFG_LCD_RGB_PIN_SPI_SDA                  IO_PORTC_07      // LCD RGB SPI SDA
#define TCFG_LCD_RGB_PIN_DATA_NUM                 8                // DATA数设置
#define TCFG_LCD_RGB_PIN_DATA_CYCLE               1                // CYCLE数设置
#define TCFG_LCD_RGB_PIN_D0                       IO_PORTB_05      // RGB D0
#define TCFG_LCD_RGB_PIN_D1                       IO_PORTB_04      // RGB D1
#define TCFG_LCD_RGB_PIN_D2                       IO_PORTB_03      // RGB D2
#define TCFG_LCD_RGB_PIN_D3                       IO_PORTB_02      // RGB D3
#define TCFG_LCD_RGB_PIN_D4                       IO_PORTB_01      // RGB D4
#define TCFG_LCD_RGB_PIN_D5                       IO_PORTB_00      // RGB D5
#define TCFG_LCD_RGB_PIN_D6                       IO_PORTA_12      // RGB D6
#define TCFG_LCD_RGB_PIN_D7                       IO_PORTA_11      // RGB D7
#define TCFG_MIPI_PIN_DATA_NUM                    2                // DATA数设置
#define TCFG_MIPI_PIN_X0                          DSI_MAP_CK_LANE  // MIPI X0
#define TCFG_MIPI_X0_INV                          0                // X0翻转DPDN
#define TCFG_MIPI_PIN_X1                          DSI_MAP_D1_LANE  // MIPI X1
#define TCFG_MIPI_X1_INV                          0                // X1翻转DPDN
#define TCFG_MIPI_PIN_X2                          DSI_MAP_D0_LANE  // MIPI X2
#define TCFG_MIPI_X2_INV                          0                // X2翻转DPDN
#endif // TCFG_UI_ENABLE

#endif
