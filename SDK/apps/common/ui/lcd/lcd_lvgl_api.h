/**
 * @file lcd_lvgl_api.h
 *
 */

#ifndef LCD_LVGL_API_H
#define LCD_LVGL_API_H

#ifdef __cplusplus
extern "C" {
#endif

void lv_screen_manage_init(void);
void lv_screen_manage_deinit(void);
int lv_screen_recover(void);
void lv_ui_auto_shut_down_re_run(void);
uint8_t lv_get_screen_saver_status();
void lv_set_lcd_keep_open_flag(uint8_t flag);
uint32_t lv_get_phy_addr(void);
void lv_set_shut_down_time(u16 time);
void lv_ui_auto_shut_down_modify(void);

/*app 层可覆盖：深睡唤醒后按用户亮度立刻点亮背光*/
void lv_screen_recover_backlight(void);

#endif
