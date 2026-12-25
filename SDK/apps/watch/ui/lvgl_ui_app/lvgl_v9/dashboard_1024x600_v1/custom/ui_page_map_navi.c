/**
 * @file ui_page_map_navi.c
 * @brief 地图导航页（page_map_navi）的页面定义与事件
 *
 * 原来这部分代码写在本工程 generated/ 下（common.h / gui_guider.h / gui_guider.c /
 * gui_events/events_init.* / gui_scr/setup_scr_page_map_navi.c），会被 GUI Builder
 * 重新生成时冲掉。现在全部收敛到 custom/，generated/ 保持生成原样。
 *
 * generated 侧只保留公共接口：
 *   - gui_scr_create()        （LVGL kernel，页面注册）
 *   - ui_style_set()          （generated/gui_scr/ui_style.c，默认样式）
 *   - gui_scr_action_cb()     （lvgl_v9_main.c，LOAD/UNLOAD 动作分发）
 *   - scr_loaded_handler()    （generated/gui_events/events_init.c，消息系统初始化）
 */
#if !LV_USE_GUIBUILDER_SIMULATOR
#include "lvgl.h"
#include "gui_guider.h"
#include "ui_page_map_navi.h"
#include "map/map_gui_fonts.h"

#if LV_USE_DEMO_iMLite_Map

/* generated/gui_events/events_init.c 中的公共页面 LOADED 回调 */
extern void scr_loaded_handler(lv_event_t *e);
/* lvgl_v9_main.c 中的页面动作分发 */
extern void gui_scr_action_cb(int page_id, int action);

static lv_ui_page_map_navi s_page_map_navi;

static void page_map_navi_screen_event_handler(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_SCREEN_LOAD_START: {
        gui_scr_action_cb(GUI_SCREEN_PAGE_MAP_NAVI, GUI_SCREEN_ACTION_LOAD);
        break;
    }
    case LV_EVENT_SCREEN_UNLOADED: {
        gui_scr_action_cb(GUI_SCREEN_PAGE_MAP_NAVI, GUI_SCREEN_ACTION_UNLOAD);
        break;
    }
    default:
        break;
    }
}

static lv_obj_t *setup_scr_page_map_navi(lv_ui *ui)
{
    s_page_map_navi.page_map_navi = lv_obj_create(NULL);
    if (s_page_map_navi.page_map_navi == NULL) {
        return NULL;
    }
    lv_obj_set_scrollbar_mode(s_page_map_navi.page_map_navi, LV_SCROLLBAR_MODE_OFF);
    ui_style_set(s_page_map_navi.page_map_navi, GUI_CTRL_SCR);

    lv_obj_update_layout(s_page_map_navi.page_map_navi);

    lv_obj_add_event_cb(s_page_map_navi.page_map_navi, scr_loaded_handler, LV_EVENT_SCREEN_LOADED, ui);
    lv_obj_add_event_cb(s_page_map_navi.page_map_navi, page_map_navi_screen_event_handler, LV_EVENT_ALL, ui);

    return s_page_map_navi.page_map_navi;
}

static void unload_scr_page_map_navi(lv_ui *ui)
{
    (void)ui;
    s_page_map_navi.page_map_navi = NULL;
}

void ui_page_map_navi_init(lv_ui *ui)
{
    (void)ui;
    /* 地图字库原来是 generated/gui_guider.c 的 setup_ui() 里加载的，挪到这里，
     * 开机时随导航页注册一起加载一次（函数内部会先释放旧字库，可重复调用） */
    init_map_gui_fonts();

    gui_scr_create(GUI_SCREEN_PAGE_MAP_NAVI, "page_map_navi", NULL,
                   (gui_scr_setup_cb_t)setup_scr_page_map_navi,
                   (gui_scr_unload_cb_t)unload_scr_page_map_navi);
}

lv_ui_page_map_navi *ui_page_map_navi_get(void)
{
    return &s_page_map_navi;
}

#endif /* LV_USE_DEMO_iMLite_Map */
#endif
