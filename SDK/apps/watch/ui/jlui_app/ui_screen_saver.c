#include "app_config.h"
#include "timer.h"
#include "jlui_app/ui_style.h"

#define LOG_TAG_CONST       UI_SCREEN_SAVER
#define LOG_TAG             "[UI_SCREEN_SAVER]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#if (defined(CONFIG_UI_STYLE_JL_PUBLIC_MODLS_ENABLE)) ||(defined(CONFIG_UI_STYLE_JL_CSC_PUBLIC_MODLS_ENABLE))

#if (TCFG_UI_ENABLE &&TCFG_SPI_LCD_ENABLE && (!TCFG_SIMPLE_LCD_ENABLE))

#include "jlui_app/res_config.h"
#include "jlui_app/ui_api.h"
#include "ui_sys_param.h"
extern u8 get_charge_online_flag(void);


static int standby_before_watch_style = -1;
static int auto_goto_dial_timer;
static int auto_goto_dial_enable = 1;
static u8 screen_saver_status = 0;

extern int standby_watch_get_style();

__attribute__((weak)) u8 get_standby_watch_en()
{
    return 0;
}

__attribute__((weak)) void set_bright_screen_on_off(u8 on_off)
{

}

u8 get_screen_saver_status()
{
    return screen_saver_status;
}

void set_screen_saver_status(u8 status)
{
    screen_saver_status = status;
}

void auto_goto_dial_timer_del()
{
    if (auto_goto_dial_timer) {
        sys_timeout_del(auto_goto_dial_timer);
        auto_goto_dial_timer = 0;
    }
}
static void bedside_watch_show()
{
    if (!get_ui_init_status()) {
        return;
    }

    set_ui_open_flag(0);

    if (!get_screen_saver_status()) {
        UI_HIDE_CURR_WINDOW();//关闭当前页面
        UI_SHOW_WINDOW(ID_WINDOW_BEDSIDE_WATCH);
        ui_auto_shut_down_disable();
        /* ui_touch_timer_delete(); */
    }
}
static void standby_watch_show()
{
    if (!get_ui_init_status()) {
        return;
    }

    set_ui_open_flag(0);

    if (!get_screen_saver_status()) {
        standby_before_watch_style = watch_get_style();
        if (true != watch_set_style(standby_watch_get_style())) {
            printf("standby_watch_show set watch style fail");
        }
#if UI_WATCH_RES_ENABLE
        UI_HIDE_CURR_WINDOW();//关闭当前页面
#endif
        UI_SHOW_WINDOW(ID_WINDOW_DIAL);
        ui_auto_shut_down_disable();
        ui_touch_timer_delete();
    }
}

static void standby_watch_hide(u8 recover_cur_page)
{
    if (!get_ui_init_status()) {
        return;
    }

    if (get_ui_open_flag()) {
        return;
    }

    if (get_screen_saver_status()) {
        if (true != watch_set_style(standby_before_watch_style)) {
            printf("standby_watch_hide set watch style fail");
        }

        set_ui_open_flag(1);

        /* ui_auto_shut_down_enable(); // 如果唤醒后的界面有disable，这里会把它重新打开 */
#if UI_WATCH_RES_ENABLE
        if (recover_cur_page) {
            ui_auto_shut_down_enable();
            UI_SHOW_WINDOW(0);//恢复当前ui
        }
#endif
        ui_touch_timer_start();
    }
}

void auto_goto_dial_page(void *p)
{
    u8 i;
    u32 *mem_id = get_ui_mem_id();
#if (defined TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE) && TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE
    if (mem_id[get_ui_mem_id_size() - 1] != ID_WINDOW_DIAL) {
        for (i = 1; i <=  get_ui_mem_id_size() - 1; i++) {
            mem_id[i - 1] = mem_id[i];
        }
        mem_id[get_ui_mem_id_size() - 1] = ID_WINDOW_DIAL;
    }

#else
    if (auto_goto_dial_timer) {
        auto_goto_dial_timer = 0;
        if (mem_id[get_ui_mem_id_size() - 1] != ID_WINDOW_DIAL) {
            for (i = 1; i <=  get_ui_mem_id_size() - 1; i++) {
                mem_id[i - 1] = mem_id[i];
            }
            mem_id[get_ui_mem_id_size() - 1] = ID_WINDOW_DIAL;
        }
    }
#endif
}


extern int ui_auto_shut_down_timer ;
void ui_screen_saver(void *p)
{
    if (get_ui_sys_param(bed_light) && get_charge_online_flag()) {
        bedside_watch_show();
    } else if (get_standby_watch_en()) {
        standby_watch_show();
    } else {
        ui_backlight_close();
    }

#if (defined TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE) && TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE
    auto_goto_dial_page(NULL);
#else
    if (auto_goto_dial_enable) {
        if (auto_goto_dial_timer == 0) {
            auto_goto_dial_timer = sys_timeout_add(NULL, auto_goto_dial_page, 5000);
        }
    }
#endif
}

void ui_auto_goto_dial_enable(void)
{
    auto_goto_dial_enable = 1;
}

void ui_auto_goto_dial_disable(void)
{
    auto_goto_dial_enable = 0;
}
//退出屏保
void ui_screen_recover(u8 recover_cur_page)
{
    set_bright_screen_on_off(0);
    if (get_standby_watch_en()) {
        standby_watch_hide(recover_cur_page);
    } else {
        ui_backlight_open(recover_cur_page);
    }
}

#else

void ui_auto_goto_dial_disable(void)
{

}


void ui_auto_goto_dial_enable(void)
{

}
#endif



#endif //(defined CONFIG_JL_UI_ENABLE && CONFIG_JL_UI_ENABLE)
