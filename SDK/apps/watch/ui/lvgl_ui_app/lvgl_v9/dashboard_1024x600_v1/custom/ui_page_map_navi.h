#if !LV_USE_GUIBUILDER_SIMULATOR
#ifndef UI_PAGE_MAP_NAVI_H
#define UI_PAGE_MAP_NAVI_H
#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include "gui_guider.h"

#if LV_USE_DEMO_iMLite_Map

/* 地图导航页 ID。
 * generated/common.h 的 gui_screen_id_t 由 GUI Builder 生成，不允许改，
 * 而 gui_scr 是按 id 线性查找的，id 不要求连续，这里取 100 避开 generated 已用的 0~7。 */
#define GUI_SCREEN_PAGE_MAP_NAVI 100

typedef struct {
    // Screen page_map_navi (native map demo)
    lv_obj_t *page_map_navi;
} lv_ui_page_map_navi;

/* 把导航页注册进 gui_scr 管理器（custom_init 里调用一次） */
void ui_page_map_navi_init(lv_ui *ui);

/* 取导航页控件结构体；页面未创建时 page_map_navi 为 NULL */
lv_ui_page_map_navi *ui_page_map_navi_get(void);

#endif /* LV_USE_DEMO_iMLite_Map */

#ifdef __cplusplus
}
#endif
#endif /* UI_PAGE_MAP_NAVI_H */
#endif
