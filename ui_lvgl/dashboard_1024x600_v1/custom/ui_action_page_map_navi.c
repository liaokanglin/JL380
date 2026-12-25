#if !LV_USE_GUIBUILDER_SIMULATOR
#include "lv_ui.h"
#include "custom.h"
#include "lvgl.h"
#include "gui_guider.h"
#include "ui_page_map_navi.h"
#if LV_USE_DEMO_iMLite_Map
// 地图 UI 移植入口（custom/map/ui_action_home.c，无对应头文件，此处 extern 声明）
extern void create_navigation_ui(lv_obj_t *parent);
extern void destroy_navigation_ui(void);

//注册页面加载卸载回调
static int gui_src_action_page_map_navi(int action)
{
    printf("--->%s()----->%d, action: %d\n", __func__, __LINE__, action);

    switch (action) {
    case GUI_SCREEN_ACTION_LOAD: {
        printf("GUI_SCREEN_ACTION_LOAD\n");
        lv_ui_page_map_navi *ui_scr = ui_page_map_navi_get();
        if (!ui_scr || !ui_scr->page_map_navi) {
            return -1;
        }
        printf("create_navigation_ui\n");
        create_navigation_ui(ui_scr->page_map_navi);
        break;
    }
    case GUI_SCREEN_ACTION_UNLOAD: {
        printf("GUI_SCREEN_ACTION_UNLOAD\n");
        destroy_navigation_ui();
        break;
    }
    }
    return 0;
}

REGISTER_UI_SCREEN_ACTION_HANDLER(GUI_SCREEN_PAGE_MAP_NAVI)
.onchange = gui_src_action_page_map_navi,
};
#endif
#endif