#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".lcd_panel_caps.data.bss")
#pragma data_seg(".lcd_panel_caps.data")
#pragma const_seg(".lcd_panel_caps.text.const")
#pragma code_seg(".lcd_panel_caps.text")
#endif

#include "app_config.h"
#include "system/includes.h"
#include "lcd/lcd_drive.h"
#include "dbi.h"
#include "lcd_panel_caps.h"

#if (TCFG_UI_ENABLE && (TCFG_SPI_LCD_ENABLE || TCFG_LCD_OLED_ENABLE))

static struct lcd_panel_caps s_lcd_caps;
static u8 s_lcd_caps_valid;

static void lcd_panel_caps_fill_default(struct lcd_panel_caps *caps)
{
    struct lcd_interface *lcd = lcd_get_hdl();
    struct lcd_info info = {0};

    memset(caps, 0, sizeof(*caps));

    if (lcd && lcd->get_screen_info) {
        lcd->get_screen_info(&info);
    }

    caps->interface = info.interface;
    caps->width = info.width;
    caps->height = info.height;
    caps->ramless = (info.interface == LCD_TYPE_SPI_RAMLESS) ? 1 : 0;
    caps->has_gram = caps->ramless ? 0 : 1;
    caps->backlight_type = LCD_BL_PANEL_CMD;
    caps->vci_hold_required = 1;
    caps->display_buf_in_psram = TCFG_PSRAM_DEV_ENABLE ? 1 : 0;
    /* DS 保显/重初始化/PSRAM 保持都必须由板级实测签字，默认 0 */
    caps->ds_hold_supported = TCFG_UI_LOWPOWER_EN ? 1 : 0;
    caps->ds_reinit_supported = 0;
    caps->psram_hold_supported = 0;
}

__attribute__((weak)) const struct lcd_panel_caps *lcd_get_panel_caps(void)
{
    if (!s_lcd_caps_valid) {
        lcd_panel_caps_fill_default(&s_lcd_caps);
        s_lcd_caps_valid = 1;
    }
    return &s_lcd_caps;
}

u8 lcd_panel_is_ramless(void)
{
    const struct lcd_panel_caps *caps = lcd_get_panel_caps();
    return caps ? caps->ramless : 1;
}

void lcd_panel_caps_set(const struct lcd_panel_caps *caps)
{
    if (!caps) {
        return;
    }
    s_lcd_caps = *caps;
    s_lcd_caps_valid = 1;
}

void lcd_panel_caps_invalidate(void)
{
    s_lcd_caps_valid = 0;
}

void lcd_panel_caps_dump(void)
{
    const struct lcd_panel_caps *caps = lcd_get_panel_caps();
    if (!caps) {
        return;
    }
    printf("[LCD_CAPS] if=%d gram=%d ramless=%d bl=%d %dx%d vci_hold=%d hold=%d reinit=%d psram_buf=%d psram_hold=%d\n",
           caps->interface, caps->has_gram, caps->ramless, caps->backlight_type,
           caps->width, caps->height, caps->vci_hold_required,
           caps->ds_hold_supported, caps->ds_reinit_supported,
           caps->display_buf_in_psram, caps->psram_hold_supported);
}

#else

const struct lcd_panel_caps *lcd_get_panel_caps(void)
{
    return NULL;
}

u8 lcd_panel_is_ramless(void)
{
    return 1;
}

void lcd_panel_caps_set(const struct lcd_panel_caps *caps)
{
    (void)caps;
}

void lcd_panel_caps_invalidate(void)
{
}

void lcd_panel_caps_dump(void)
{
}

#endif
