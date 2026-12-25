#ifndef __LCD_PANEL_CAPS_H__
#define __LCD_PANEL_CAPS_H__

#include "typedef.h"

/*
 * SDK 面板能力接口：把“是否带 GRAM / 是否 ramless / 背光类型 / DS 保显能力”
 * 从具体板级/驱动里抽出来，供 UI 低功耗策略统一查询。
 *
 * 默认实现根据当前选中的 lcd_interface / lcd_info 推断；面板驱动或板级可
 * 通过 lcd_panel_caps_set() 覆盖。
 */

enum lcd_panel_backlight_type {
    LCD_BL_NONE = 0,
    LCD_BL_PANEL_CMD,       /* 面板命令调光，如 0x51 */
    LCD_BL_GPIO,            /* 仅 GPIO 开关 */
    LCD_BL_PWM,             /* 外部/主系统 PWM */
    LCD_BL_EXTERNAL,        /* 外部常开调光 IC */
};

struct lcd_panel_caps {
    u8  has_gram;               /* 1=带 GRAM */
    u8  ramless;                /* 1=无 GRAM，亮屏禁止 DS */
    u8  interface;              /* LCD_TYPE_*（dbi.h） */
    u8  backlight_type;         /* enum lcd_panel_backlight_type */
    u16 width;
    u16 height;
    u16 power_on_ms;
    u16 reset_low_ms;
    u8  vci_hold_required;      /* POFF 期间必须保持 VCI */
    u8  ds_hold_supported;      /* GRAM 自刷新，实测签字，默认 0 */
    u8  ds_reinit_supported;    /* 醒后可靠重初始化+全屏重绘，实测签字，默认 0 */
    u8  display_buf_in_psram;   /* 显存/绘制缓冲在 PSRAM */
    u8  psram_hold_supported;   /* POFF 期间 PSRAM 内容保持（实测签字） */
};

const struct lcd_panel_caps *lcd_get_panel_caps(void);
u8 lcd_panel_is_ramless(void);
void lcd_panel_caps_set(const struct lcd_panel_caps *caps);
void lcd_panel_caps_invalidate(void);
void lcd_panel_caps_dump(void);

#endif
