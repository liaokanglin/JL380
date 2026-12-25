
#define __SPI_LCD_DRIVER_H
/*
** 包含board的头文件，确定baord里面开关的屏驱宏
*/
#include "app_config.h"
#include "ui/lcd/lcd_drive.h"
#include "ui/lcd/lcd_conf.h"


/*
** 驱动代码的宏开关
*/
//<<<[qspi屏 454x454]>>>//
#if (TCFG_SPI_LCD_ENABLE && TCFG_LCD_QSPI_ICNA3310B_466x466_ENABLE)

/* #define LCD_DRIVE_CONFIG                    QSPI_RGB565_SUBMODE0_1T8B */
#define LCD_DRIVE_CONFIG                    QSPI_RGB565_SUBMODE1_1T2B
/* #define LCD_DRIVE_CONFIG                    QSPI_RGB565_SUBMODE2_1T2B */

/*
** 包含dbi头文件，屏驱相关的变量和结构体都定义在dbi.h
*/
#include "includes.h"
#include "ui/ui_api.h"


#if 0
#define SCR_X 120
#define SCR_Y 110
#define SCR_W 240
#define SCR_H 240
#define LCD_W 240
#define LCD_H 240
#define LCD_BLOCK_W 240
#define LCD_BLOCK_H 60
#define BUF_NUM 2
#else
#define SCR_X 6
#define SCR_Y 0
#define SCR_W 466
#define SCR_H 466
#define LCD_W 466
#define LCD_H 466
#define LCD_BLOCK_W 466
#if (defined(TCFG_SMART_VOICE_ENABLE) && (TCFG_SMART_VOICE_ENABLE == 1))
#define LCD_BLOCK_H 20
#else /*TCFG_SMART_VOICE_ENABLE == 0*/
#define LCD_BLOCK_H 80
#endif /*TCFG_SMART_VOICE_ENABLE*/
#define BUF_NUM 2
#endif


#define LCD_FORMAT OUTPUT_FORMAT_RGB565

static struct dbi_param lcd_spi_ICNA3310B_param;


/*
** 初始化代码
*/
#if 0
static const u8 lcd_spi_ICNA3310B_cmd_list_poweron[] ALIGNED(4) = {
    _BEGIN_, 0xFE, 0x20, _END_,
    _BEGIN_, 0xF4, 0x5A, _END_,
    _BEGIN_, 0xF5, 0x59, _END_,
    _BEGIN_, 0xFE, 0x40, _END_,
    _BEGIN_, 0x61, 0x01, _END_,
    _BEGIN_, 0x62, 0xCF, _END_,
    _BEGIN_, 0xFE, 0x00, _END_,
    _BEGIN_, 0xc4, 0x80, _END_,
    _BEGIN_, 0x3A, 0x55, _END_,
    _BEGIN_, 0x35, 0x00, _END_,
    _BEGIN_, 0x36, 0x00, _END_,
    _BEGIN_, 0x53, 0x20, _END_,
    _BEGIN_, 0x51, 0xFF, _END_,
    _BEGIN_, 0x63, 0xFF, _END_,
    /* _BEGIN_, 0x2A,0x00,0x10,0x01,0x7F, _END_, */
    /* _BEGIN_, 0x2B,0x00,0x00,0x01,0xBF, _END_, */
    _BEGIN_, 0x11, 0x00, _END_,
    /* _BEGIN_, REGFLAG_DELAY, 120, _END_, */
    _BEGIN_, REGFLAG_CONFIRM, 0x0a, 0x98, 100, _END_,
    _BEGIN_, 0x29, 0x00, _END_,
    /* _BEGIN_, REGFLAG_DELAY, 100, _END_, */
    _BEGIN_, REGFLAG_CONFIRM, 0x0a, 0x9c, 100, _END_,
};
#endif

static const u8 lcd_spi_ICNA3310B_cmd_list_poweron[] ALIGNED(4) = {
    _BEGIN_, 0xfe, 0x00,  _END_,
    _BEGIN_, 0xc4, 0x80,  _END_,

    _BEGIN_, 0x3A, 0x55, _END_,
    _BEGIN_, 0x35, 0x00, _END_,
#if defined(TCFG_LCD_FLIP_ENABLE) && TCFG_LCD_FLIP_ENABLE
    _BEGIN_, 0x36, 0x40, _END_,
#else
    _BEGIN_, 0x36, 0x00, _END_,
#endif
    _BEGIN_, 0x53, 0x20, _END_,
    /* 亮度初值改为 0x00：面板上电不自行点亮，避免"开机/唤醒闪一下最高亮度"。
     * 实际档位由 UI 层在 ui_sysinfo_init()（开机）和 lcd_sleep_ctrl(0)/lcd_bl_open()（唤醒）
     * 通过 lcd_drv_backlight_ctrl() 下发，见 cpu/br33/ui_driver/lcd_drive/lcd_drive.c。 */
    _BEGIN_, 0x51, 0x00, _END_,
    _BEGIN_, 0x63, 0xff, _END_,
    _BEGIN_, 0x2A, 0x00, 0X06, 0X01, 0Xd8, _END_, //0012,01d1
    _BEGIN_, 0x2B, 0x00, 0X00, 0X01, 0Xd1, _END_, //0006,01c8
    /* _BEGIN_, 0x2A, 0x00,0X06,0X01,0XD7, _END_, */
    /* _BEGIN_, 0x2B, 0x00,0X00,0X01,0XD7, _END_, */
    _BEGIN_, 0x11, _END_,
    _BEGIN_, REGFLAG_DELAY, 80, _END_,
    _BEGIN_, 0x29, _END_,
};



static const u8 lcd_cmd_list_sleepout[] ALIGNED(4) = {
    _BEGIN_, 0xfe, 0x00,  _END_,
    _BEGIN_, 0xc4, 0x80,  _END_,

    _BEGIN_, 0x3A, 0x55, _END_,
    _BEGIN_, 0x35, 0x00, _END_,
#if defined(TCFG_LCD_FLIP_ENABLE) && TCFG_LCD_FLIP_ENABLE
    _BEGIN_, 0x36, 0x40, _END_,
#else
    _BEGIN_, 0x36, 0x00, _END_,
#endif
    _BEGIN_, 0x53, 0x20, _END_,
    _BEGIN_, 0x51, 0x00, _END_,
    _BEGIN_, 0x63, 0xff, _END_,
    _BEGIN_, 0x2A, 0x00, 0X0c, 0X01, 0XD1, _END_,
    _BEGIN_, 0x2B, 0x00, 0X06, 0X01, 0Xc8, _END_,
    /* _BEGIN_, 0x2A, 0x00,0X06,0X01,0XD7, _END_, */
    /* _BEGIN_, 0x2B, 0x00,0X00,0X01,0XD7, _END_, */

    _BEGIN_, 0x11, _END_,
    _BEGIN_, REGFLAG_DELAY, 80, _END_,
    _BEGIN_, 0x29, _END_,
};


extern struct lcd_platform_data *lcd_get_platform_data();

static void delay_2ms(int cnt)
{
    if (cnt * 2 > 10) {
        os_time_dly(cnt * 2 / 10 + 1);
    } else {
        mdelay(2 * cnt);
    }
}

static void lcd_send_cmd_enable()
{
    u8 para[2];
    para[0] = 0x5a;
    para[1] = 0x5a;
    lcd_write_cmd(0xc0, para, 2);
    lcd_write_cmd(0xc1, para, 2);
}

static void lcd_send_cmd_disable()
{
    u8 para[2];
    para[0] = 0xa5;
    para[1] = 0xa5;
    lcd_write_cmd(0xc0, para, 2);
    lcd_write_cmd(0xc1, para, 2);
}

static void lcd_adjust_display_brightness(u8 percent)
{
    u16 brightness;
    u8 para[2];

    brightness = percent * 0x3ff / 100;

    para[0] = brightness & 0xff;
    para[1] = (brightness >> 8) & 0x3;

    lcd_write_cmd(0x51, para, 2);
    /* lcd_write_cmd(0x4a, para, 2); //Brightness Value of AOD Mode, 无效果 */
    /* lcd_write_cmd(0x63, para, 2); //Brightness Value of HBM Mode, 无效果 */
}

/*
** lcd背光控制
** 考虑到手表应用lcd背光控制需要更灵活自由，可能需要pwm调光，随时亮灭等
** 因此内部不操作lcd背光，全部由外部自行控制
*/
static int lcd_spi_ICNA3310B_backlight_ctrl(u8 percent)
{
    if (percent) {
        lcd_write_cmd(0x29, NULL, 0);
        if (percent <= 20) {
            lcd_adjust_display_brightness(1);
        } else if (percent <= 40) {
            lcd_adjust_display_brightness(3);
        } else if (percent <= 60) {
            lcd_adjust_display_brightness(6);
        } else if (percent <= 80) {
            lcd_adjust_display_brightness(10);
        } else if (percent <= 100) {
            lcd_adjust_display_brightness(100);
        }
        /* g_printf("lcd backlight percent:%d",percent); */
    } else {
        lcd_write_cmd(0x28, NULL, 0);
    }

    return 0;
}


/*
** lcd电源控制
*/
static int lcd_spi_ICNA3310B_power_ctrl(u8 onoff)
{
    lcd_en_ctrl(onoff);
    return 0;
}


#define DEEP_STANDBY  1

/*
** 设置lcd进入睡眠
*/
static void lcd_spi_ICNA3310B_entersleep(void)
{
    u8 dstb = 0x01;

    lcd_write_cmd(0x28, NULL, 0);
    lcd_write_cmd(0x10, NULL, 0);
    os_time_dly(120 / 10 + 1);	// delay 120ms
#if DEEP_STANDBY
    lcd_write_cmd(0x4f, &dstb, sizeof(dstb));
    delay_2ms(102 / 2);	// delay 120ms
    struct lcd_platform_data *lcd_dat = lcd_get_platform_data();
    if (lcd_dat && lcd_dat->pin_te != NO_CONFIG_PORT) {
        gpio_set_mode(IO_PORT_SPILT(lcd_dat->pin_te), PORT_HIGHZ);
    }
#endif

}



/*
** 设置lcd退出睡眠
*/
static void lcd_spi_ICNA3310B_exitsleep(void)
{
#if DEEP_STANDBY
    struct lcd_platform_data *lcd_dat = (struct lcd_platform_data *)lcd_get_platform_data();
    if (lcd_dat && lcd_dat->pin_reset != NO_CONFIG_PORT) {
        gpio_set_mode(IO_PORT_SPILT(lcd_dat->pin_reset), PORT_OUTPUT_LOW);
        delay_2ms(4);	// 8ms 低脉冲，满足 Deep Standby 退出 >3ms
        gpio_set_mode(IO_PORT_SPILT(lcd_dat->pin_reset), PORT_OUTPUT_HIGH);
        delay_2ms(4);	// 后续 lcd_write_cmd/初始化流程自带延时
    }

    lcd_write_cmd(0x11, NULL, 0);
    delay_2ms(5);
    lcd_write_cmd(0x29, NULL, 0);
    delay_2ms(5);

    lcd_init(&lcd_spi_ICNA3310B_param, &lcd_dat->dbi_hw);
    lcd_drv_cmd_list((u8 *)lcd_cmd_list_sleepout, sizeof(lcd_cmd_list_sleepout) / sizeof(lcd_cmd_list_sleepout[0]));
#else
    lcd_write_cmd(0x11, NULL, 0);
    delay_2ms(5);	// delay 120ms
    lcd_write_cmd(0x29, NULL, 0);
#endif
}


static u32 lcd_spi_ICNA3310B_read_id()
{
    u8 id[3];
    lcd_read_cmd(0x04, id, sizeof(id));
    return (id[0] << 16 | id[1] << 8 | id[2]);
}

static struct dbi_param lcd_spi_ICNA3310B_param = {
    .scr_x    = SCR_X,
    .scr_y	  = SCR_Y,
    .scr_w	  = SCR_W,
    .scr_h	  = SCR_H,

    .in_width  = SCR_W,
    .in_height = SCR_H,
    .in_format = LCD_FORMAT,

    .lcd_width  = LCD_W,
    .lcd_height = LCD_H,

    .lcd_type = LCD_TYPE_SPI,

    .buffer_num = BUF_NUM,
    .buffer_size = LCD_BLOCK_W * LCD_BLOCK_H * (LCD_FORMAT == OUTPUT_FORMAT_RGB888 ? 3 : 2),

    .fps = 63,
    /* .high_precision_freq_en = true, */

    .spi = {
        .spi_mode = SPI_IF_MODE(LCD_DRIVE_CONFIG),
        .pixel_type = PIXEL_TYPE(LCD_DRIVE_CONFIG),
        .out_format = OUT_FORMAT(LCD_DRIVE_CONFIG),
        /* .port = SPI_PORTA, */
        .spi_dat_mode = SPI_MODE_UNIDIR,
    },

    .debug_mode_en = false,
    .debug_mode_color = 0xff0000,
};

REGISTER_LCD_DEVICE(ICNA3310B) = {
    .logo = "ICNA3310B",
    .row_addr_align    = 2,
    .column_addr_align = 2,

    .lcd_cmd = (void *) &lcd_spi_ICNA3310B_cmd_list_poweron,
    .cmd_cnt = sizeof(lcd_spi_ICNA3310B_cmd_list_poweron) / sizeof(lcd_spi_ICNA3310B_cmd_list_poweron[0]),
    .param   = (void *) &lcd_spi_ICNA3310B_param,

    .reset = NULL,	// 没有特殊的复位操作，用内部普通复位函数即可
    .backlight_ctrl = lcd_spi_ICNA3310B_backlight_ctrl,
    .power_ctrl = lcd_spi_ICNA3310B_power_ctrl,
    .entersleep = lcd_spi_ICNA3310B_entersleep,
    .exitsleep = lcd_spi_ICNA3310B_exitsleep,
    .read_id = lcd_spi_ICNA3310B_read_id,
    .lcd_id = 0x331000,
};


#endif



