#include "sensor_hub.h"
#include "health_manager.h"
#include "sensor_service.h"
#include "sensor_driver_p11.h"
#include "shm_info_storage.h"
/* pmc_gsensor: P11 模式保留翻腕事件收发与亮灭屏
 * sensor 缺省（TCFG_ACCELER_* 全 0）时只要抬腕亮屏模块打开，服务仍保留：
 * 运行时下发失败但不链接失败 */
#if (TCFG_SPORT_HEALTH_ENABLE && TCFG_SENSOR_HUB && \
	(TCFG_ACCELER_MASTER_ENABLE || TCFG_ACCELER_P11_ENABLE || TCFG_SPORT_HEALTH_DET_WRIST))

#include "ui_core.h"
#include "ui/ui_api.h"

#define LOG_TAG_CONST      	SENSOR_HUB
#define LOG_TAG     		"[SENSOR_SRV_WRIST]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"



#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".sensor_hub.data.bss")
#pragma data_seg(".sensor_hub.data")
#pragma const_seg(".sensor_hub.text.const")
#pragma code_seg(".sensor_hub.text")
#endif

/* 亮/灭屏接口按 UI 形态分派。
 *
 * JLUI：ui_screen_recover/ui_screen_saver，强实现在 ui/jlui_app/ui_screen_saver.c。
 *
 * LVGL：**当前工程没有可用的屏保实现**，只能空实现。原因是
 *   apps/common/ui/lcd/lcd_lvgl_api.c（lv_screen_recover/lv_screen_saver）是
 *   LVGL v8 的文件，硬编码 #include "lvgl_v8/lvgl.h"，LVGL v9 工程不编译它；
 *   lvgl_v9_main.c 里对 lv_screen_recover() 的调用也在 #if 0 里。
 *   apps/common/ui/lcd/lcd_ui_api.c（ui_screen_recover/ui_screen_saver）则整体被
 *   CONFIG_JL_UI_ENABLE 包住，LVGL 下同样不编译。
 *   所以在 LVGL v9 上「抬腕亮屏」目前只有检测没有执行——开关能存能同步，
 *   屏幕不会真的亮/灭。要补齐需先给 v9 实现一套屏保接口（另行评估），
 *   不要在这里随便调背光，否则会和自动息屏的行为不一致。 */
#if CONFIG_JL_UI_ENABLE
extern void ui_screen_recover(u8 recover_cur_page);
extern void ui_screen_saver(void *p);

static void wrist_tilt_screen_on(void)
{
    ui_screen_recover(1);//亮屏
}

static void wrist_tilt_screen_off(void)
{
    ui_screen_saver(NULL);//灭屏
}
#else
static void wrist_tilt_screen_on(void)
{
    log_warn("[wrist] screen on 未接入：LVGL v9 暂无屏保接口");
}

static void wrist_tilt_screen_off(void)
{
    log_warn("[wrist] screen off 未接入：LVGL v9 暂无屏保接口");
}
#endif

void wrist_tilt_event_handler(int wrist_tilt_event)
{
#if CONFIG_JL_UI_ENABLE
    /* 床头时钟屏是 JLUI 专有页面（ID_WINDOW_BEDSIDE_WATCH 定义在
     * include/ui/jlui_app/ui_style.h）。LVGL 工程（watch_320x385_v1）没有该屏，
     * 且 ui_get_current_window_id() 是 JLUI 核心接口，在 LVGL 下不存在，
     * 故整段判断只在 JLUI 编译时生效。 */
    log_info("[wrist] event:%d cur_win:%d", wrist_tilt_event, ui_get_current_window_id());
    /*床头时钟不响应*/
    if (ui_get_current_window_id() == ID_WINDOW_BEDSIDE_WATCH) {
        log_info("%s curr_win is bedside_watch", __func__);
        return;
    }
#else
    log_info("[wrist] event:%d", wrist_tilt_event);
#endif
    switch (wrist_tilt_event) {
    case ALGO_WRIST_UP:
        log_info("[wrist] WRIST_UP -> screen on");
        wrist_tilt_screen_on();
        break;

    case ALGO_WRIST_DOWN:
        log_info("[wrist] WRIST_DOWN -> screen off");
        wrist_tilt_screen_off();
        break;

    default:
        log_info("[wrist] unknown event:%d, ignored", wrist_tilt_event);
        break;
    }
    wrist_tilt_event = ALGO_NOTHING;
}

/* 被其它模块（罗盘）抢占 gsensor 期间为 1：此时开关变化只记意图不下发，
 * 由占用方（ui_action_compass.c）成对置位/清零。 */
static u8 wrist_tilt_suspended;

void wrist_tilt_set_suspended(u8 suspended)
{
    log_debug("[wrist] suspended:%d -> %d", wrist_tilt_suspended, suspended);
    wrist_tilt_suspended = suspended;
}

/* 抬腕检测下发：on=1 请求使能，on=0 请求关闭（跨核 M2P，或 master 直连 sensor_hub） */
static int wrist_tilt_set_p11(int on, const char *from)
{
    log_info("[wrist] %s switch:%d -> p11:%s", from, on, on ? "ENABLE" : "DISABLE");
#if TCFG_ACCELER_MASTER_ENABLE
    return sensor_hub_enable(SENSOR_ALGO_WRIST_TILT, on);
#else
    sensor_driver_p11_ctrl(SHM_MOD_DET_WRIST, on ? SHM_CMD_ENABLE : SHM_CMD_DISABLE);
    return SHM_ERR_OK;
#endif
}

static int wrist_tilt_io_crtl(int cmd, void *priv)
{
    int ret = SHM_ERR_OK;
    switch (cmd) {
    case SHM_CMD_INIT:
    case SHM_CMD_ENABLE:
        /* 开关闸门：使能请求来自 INIT / 罗盘退出 / 开关变化三处，
         * 一律以「抬腕亮屏开关」为准，关闭时下发 DISABLE。 */
        if (wrist_tilt_suspended) {
            /* 占用期间只记意图不下发，罗盘退出时会发 ENABLE 恢复 */
            log_debug("[wrist] %s suspended, defer", (cmd == SHM_CMD_INIT) ? "init" : "enable");
            break;
        }
        ret = wrist_tilt_set_p11(sport_info_raise_wrist_enabled(),
                                 (cmd == SHM_CMD_INIT) ? "init" : "enable");
        break;
    case SHM_CMD_DISABLE:
        /* 强制关闭（罗盘界面进入时占用 gsensor），不过开关闸门 */
        ret = wrist_tilt_set_p11(0, "disable");
        break;
    case SHM_CMD_UPDATE:
        wrist_tilt_event_handler((int)priv);
        break;
    default:
        /* ret = -SHE_ERR_MOD_NO_THIS_CMD; */
        break;
    }

    log_debug("cmd=%d ret:%d", cmd, ret);
    return ret;
}


/* Adapter for .sensor_service segment: enable flag -> legacy io_ctrl cmd */
static int wrist_tilt_enable(int enable)
{
    return wrist_tilt_io_crtl(enable ? SHM_CMD_ENABLE : SHM_CMD_DISABLE, NULL);
}

REGISTER_SPORT_HEALTH_MODULE(wrist_tilt)
{
    .module = SHM_MOD_DET_WRIST,
    .io_ctrl = wrist_tilt_io_crtl,
};

/* sensor_service registration (REQ-013): same impl exposed via function pointer table */
REGISTER_SENSOR_SERVICE(wrist_tilt_service)
{
    .mod        = SHM_MOD_DET_WRIST,
    .init       = NULL,
    .enable     = wrist_tilt_enable,
    .get_result = NULL,
    .set_config = NULL,
};

#else
/* 抬腕检测链路未编译时提供空实现，保证罗盘页面的调用点始终可链接 */
void wrist_tilt_set_suspended(u8 suspended)
{
}
#endif //TCFG_SPORT_HEALTH_ENABLE & TCFG_SENSOR_HUB & (TCFG_ACCELER_MASTER_ENABLE | TCFG_ACCELER_P11_ENABLE | TCFG_SPORT_HEALTH_DET_WRIST)
