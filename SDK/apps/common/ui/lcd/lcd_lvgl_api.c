#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".lcd_lvgl_api.data.bss")
#pragma data_seg(".lcd_lvgl_api.data")
#pragma const_seg(".lcd_lvgl_api.text.const")
#pragma code_seg(".lcd_lvgl_api.text")
#endif

#include "lvgl.h"
#define BOOL_DEFINE_CONFLICT
#include "app_config.h"

#if CONFIG_LVGL_UI_ENABLE
#include "system/includes.h"
#include "lcd_lvgl_api.h"
#include "ui_core.h"
#include "dbi.h"
#include "lcd/lcd_drive.h"
#include "btstack/avctp_user.h"


struct lv_server_env {
    u8 init: 1;
    u8 key_lock : 1;
    u8 lcd_bl_idle_flag : 1;
    u8 lcd_need_keep_open: 1;
    u8 open_flag: 1;
    u16 ui_auto_shut_down_timer;
    u16 shut_down_time;
};

#if     TCFG_SDFILE_INSERT_FLASH_ENABLE
#define LVGL_MODE_PHY_BASE            TCFG_SDFILE_FLASH_DEV_PATY_BASE
#else
#define LVGL_MODE_PHY_BASE  0
#endif

static const u32 lv_phy_addr = LVGL_MODE_PHY_BASE;
static u8 screen_saver_status = 0;
static struct lv_server_env __ui_display = {0};
#define __this (&__ui_display)

#define UI_TASK_NAME	"ui"
int lcd_sleep_ctrl(u8 enter);
int lcd_sleep_status();
void lcd_bl_open();
static u8 lv_auto_shut_down_disable(void);
static void lv_auto_shut_down_enable(void);
static void lv_lcd_sleep_out(void);
static void lv_lcd_sleep_in(void);
static void lv_wake_full_refr_schedule(void);
void lcd_wait_busy();
void lvgl_ui_task_suspend_resume(uint8_t state);
void lv_set_lcd_keep_open_flag(u8 flag);
void lv_set_screen_saver_status(u8 status);

#if LCD_POWER_DOWN_EN
void lcd_reinit_wait_finish(void);
#endif

#if CONFIG_LV9_ENABLE
/*v9 的推屏走 jlgpu 独立线程 + 双缓冲，让 LCD 掉电前需要把在飞的帧排干*/
void lv_jlgpu_run_disp_drain(void);
#endif

#if LV_USE_DRAW_JLGPU_LIST == 2
/*有界等待 DBI 空闲(卡死则强制恢复)，详见 lv_port_disp.c 里的实现*/
void lv_jl_lcd_wait_or_recover_stuck(void);
#endif

u32 lv_get_phy_addr(void)
{
    return lv_phy_addr;
}

//进入屏保
void lv_screen_saver(void *p)
{
    if (!lcd_sleep_status()) {
        //关闭自动息屏定时器
        lv_auto_shut_down_disable();
        //lvgl挂起
        lvgl_ui_task_suspend_resume(0);
        lv_lcd_sleep_in();
    }
}

/*app 可覆盖：lcd_bl_open() 只能恢复到被息屏写成 0 的 backlight_status，
 *需按用户设定亮度重新点亮，否则要等 app 的 1s 兜底轮询。默认空实现。*/
__attribute__((weak)) void lv_screen_recover_backlight(void)
{
}

//退出屏保
int lv_screen_recover(void)
{
    if (lv_get_screen_saver_status()) {

        lv_lcd_sleep_out();
        __this->lcd_bl_idle_flag = 0;

#if LCD_POWER_DOWN_EN
        lcd_reinit_wait_finish();
#endif
        lcd_bl_open();//开启屏幕背光
        lv_screen_recover_backlight();

        lv_set_screen_saver_status(0);

        //lvgl全屏刷新
        lv_obj_invalidate(lv_screen_active());
        //稍晚再强制刷一帧兜底(见 lv_wake_full_refr_schedule 的注释)
        lv_wake_full_refr_schedule();

        return 0;
    }
    return 1;
}

uint8_t lv_get_screen_saver_status()
{
    return screen_saver_status;
}

void lv_set_screen_saver_status(u8 status)
{
    screen_saver_status = status;
}

/*唤醒后延时整屏重刷：首帧可能落在屏唤醒窗口内被丢弃且脏区已清，需延时补刷一帧。
 *200ms 用户无感，又足以越过屏唤醒时间。*/
#define LV_WAKE_FULL_REFR_DELAY_MS	200

static lv_timer_t *s_wake_full_refr_timer = NULL;

/*跑在 LVGL 任务里(lv_timer)，所以能安全地碰 LVGL 对象*/
static void lv_wake_full_refr_timer_cb(lv_timer_t *timer)
{
    lv_timer_pause(timer);

    if (!__ui_display.init || lv_get_screen_saver_status()) {
        return;//这段时间里又息屏了，不用刷
    }

    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(NULL);//不等下一个刷新周期，立刻出这一帧
}

/*唤醒时挂一次"稍晚强制整屏重刷"。定时器只建一次，之后靠 reset+resume 复用。*/
static void lv_wake_full_refr_schedule(void)
{
    if (s_wake_full_refr_timer == NULL) {
        s_wake_full_refr_timer = lv_timer_create(lv_wake_full_refr_timer_cb, LV_WAKE_FULL_REFR_DELAY_MS, NULL);
        if (s_wake_full_refr_timer == NULL) {
            LV_LOG_ERROR("create wake full refr timer failed\n");
            return;
        }
    }

    lv_timer_reset(s_wake_full_refr_timer);
    lv_timer_resume(s_wake_full_refr_timer);
}

uint8_t lv_get_ui_open_flag()
{
    return __this->open_flag;
}

void lv_set_ui_open_flag(uint8_t flag)
{
    __this->open_flag = !!flag;
}

void lv_set_lcd_keep_open_flag(uint8_t flag)
{
    __this->lcd_need_keep_open = !!flag;
}

void lv_ui_auto_shut_down_re_run(void)
{
#if TCFG_UI_SHUT_DOWN_TIME
    if (__this->ui_auto_shut_down_timer) {
        sys_timer_re_run(__this->ui_auto_shut_down_timer);
    }
#endif
}

void set_lcd_bl_idle_flag(u8 flag)
{
    __this->lcd_bl_idle_flag = flag;
}

static u8 lv_lcd_bl_idle_query(void)
{
    return __this->lcd_bl_idle_flag;
}
REGISTER_LP_TARGET(lv_lcd_backlight_lp_target) = {
    .name = "lv_lcd_backlight",
    .is_idle = lv_lcd_bl_idle_query,
};

static int ui_relate_uninit()
{
    LV_LOG_INFO("ui relate uninit.\n");
    return 0;
}

static void lv_lcd_sleep_in(void)
{
    if (!__ui_display.init) {
        return;
    }
    __this->open_flag = 0;

    if (!lcd_sleep_status()) {
#if CONFIG_LV9_ENABLE
        lv_jlgpu_run_disp_drain();//先排干在飞的帧
#endif
#if LV_USE_DRAW_JLGPU_LIST == 2
        /*清屏前先确保 DBI 空闲：推屏线程已停，没人再做卡死自愈*/
        lv_jl_lcd_wait_or_recover_stuck();
#endif
        /*必须用 link_safe 版本清屏，机理见 lcd_drive.c 里 lcd_clear_link_safe() 的注释。
         *它自己不等推屏，清完这里再等一次(同样要有界)，等完才敢让 LCD 掉电。*/
        lcd_clear_link_safe(0, 0, lcd_get_screen_width() - 1, 0, lcd_get_screen_height() - 1);
#if LV_USE_DRAW_JLGPU_LIST == 2
        lv_jl_lcd_wait_or_recover_stuck();
#endif
        lcd_sleep_ctrl(true);//进入低功耗
        ui_relate_uninit();
        __this->lcd_bl_idle_flag = 1;
        lv_set_screen_saver_status(1);//设置屏幕处于休眠状态
    }
}

static void lv_lcd_sleep_out(void)
{
    if (!__ui_display.init) {
        return;
    }

    if (__this->open_flag) {
        return;
    }

    if (lv_get_screen_saver_status()) {
        __this->open_flag = 1;
        lv_auto_shut_down_enable();//开启自动息屏
        lcd_sleep_ctrl(false);     //退出低功耗
        lcd_wait_busy();
    }
}

//开启自动息屏定时器
static void lv_auto_shut_down_enable(void)
{
    u32 rets;
    __asm__ volatile("%0 = rets":"=r"(rets));
#if TCFG_UI_SHUT_DOWN_TIME
    if (!__ui_display.init) {
        return;
    }
#if TCFG_USER_BT_CLASSIC_ENABLE
    if (bt_get_call_status() != BT_CALL_HANGUP) {
        LV_LOG_INFO("%s call_status:%d", __func__, bt_get_call_status());
        return;
    }
#endif
    if (__this->lcd_need_keep_open) {
        LV_LOG_INFO("need keep open");
        return;
    }
    if (__this->ui_auto_shut_down_timer == 0) {
        if (__ui_display.shut_down_time == 0) {
            __ui_display.shut_down_time = 10;
        }
        if (__ui_display.shut_down_time > 20) {
            /* __ui_display.shut_down_time = 20; */
        }
        LV_LOG_INFO("[%s]time:%d rets:0x%x\n", __func__, __ui_display.shut_down_time, rets);
        __this->ui_auto_shut_down_timer = sys_timeout_add(NULL, lv_screen_saver, __ui_display.shut_down_time * 1000);
    }
#endif
}

//关闭自动息屏定时器
u8 lv_auto_shut_down_disable(void)
{
    u32 rets;
    __asm__ volatile("%0 = rets":"=r"(rets));
#if TCFG_UI_SHUT_DOWN_TIME
    if (__this->ui_auto_shut_down_timer) {
        LV_LOG_INFO("[%s]rets:0x%x", __func__, rets);
        sys_timeout_del(__this->ui_auto_shut_down_timer);
        __this->ui_auto_shut_down_timer = 0;
        return true;
    }
    return false;
#endif
    return false;
}

//设置自动息屏(深睡)时间，单位：秒
void lv_set_shut_down_time(u16 time)
{
    __ui_display.shut_down_time = time;
}

//按新的 shut_down_time 重设定时器
void lv_ui_auto_shut_down_modify(void)
{
#if TCFG_UI_SHUT_DOWN_TIME
    if (__this->ui_auto_shut_down_timer) {
        sys_timer_modify(__this->ui_auto_shut_down_timer, __ui_display.shut_down_time * 1000);
    } else {
        /*开机时若因通话中/保持常亮等原因没把定时器建起来，这里补建一次，
         *否则 modify 会静默失败，深睡永远不会发生。*/
        lv_auto_shut_down_enable();
    }
#endif
}

//初始化息屏管理
void lv_screen_manage_init(void)
{
    __this->init = 1;
    //添加自动熄屏定时器
    lv_auto_shut_down_enable();
}

//卸载息屏管理：注销自动息屏定时器与唤醒刷新定时器
void lv_screen_manage_deinit(void)
{
    lv_auto_shut_down_disable();
    if (s_wake_full_refr_timer) {
        lv_timer_delete(s_wake_full_refr_timer);
        s_wake_full_refr_timer = NULL;
    }
    __this->init = 0;
}





#endif//CONFIG_LVGL_UI_ENABLE



