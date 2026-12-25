/**
 * @file dashboard_i18n.c
 * @brief dashboard 多国语言：VM 持久化 + app_select 页语言切换按钮。
 *
 * 词条表见 generated/i18n/lv_i18n.c（zh_cn / en / ja / ko）。
 * 语言值存 VM_ID_DASHBOARD_LANG（1 字节索引），掉电记忆。
 */
#if !LV_USE_GUIBUILDER_SIMULATOR
#include "app_config.h"
#endif
#include "lvgl.h"
#include "../generated/gui_guider.h"
#include "../generated/gui_scr/ui_style.h"
#include "../generated/i18n/lv_i18n.h"
#include "../generated/gui_events/i18n_handler.h"
#include "ui_update_page.h"
#include "dashboard_i18n.h"

#if !LV_USE_GUIBUILDER_SIMULATOR
#include "system/includes.h"
#include "user_cfg_id.h"

extern int syscfg_read(u16 item_id, void *buf, u16 len);
extern int syscfg_write(u16 item_id, const void *buf, u16 len);
extern VM_ERR vm_flush2flash(u8 off);
#endif

/* 语言索引：顺序须与 lv_i18n_language_pack[] 一致 */
enum {
    DB_LANG_ZH = 0,
    DB_LANG_EN,
    DB_LANG_JA,
    DB_LANG_KO,
    DB_LANG_NUM,
};

static const char *const LANG_LOCALE[DB_LANG_NUM] = { "zh_cn", "en", "ja", "ko" };
/* 按钮上显示的语言名。只用 ASCII：MiSans 是子集字库，日/韩文字符会缺字显示方框，
 * 纯英文缩写一定能正常渲染。 */
static const char *const LANG_BTN_TEXT[DB_LANG_NUM] = { "CN", "EN", "JP", "KR" };

static u8 s_lang = DB_LANG_ZH;

/* app_select 页上动态创建的语言按钮（页面重建会失效，需重新捕获） */
static lv_obj_t *s_lang_btn = NULL;
static lv_obj_t *s_lang_btn_label = NULL;

static const char *dashboard_i18n_locale(void)
{
    if (s_lang >= DB_LANG_NUM) {
        s_lang = DB_LANG_ZH;
    }
    return LANG_LOCALE[s_lang];
}

static void lang_btn_update_text(void)
{
    if (s_lang_btn_label == NULL || !lv_obj_is_valid(s_lang_btn_label)) {
        return;
    }
    lv_label_set_text(s_lang_btn_label, LANG_BTN_TEXT[s_lang < DB_LANG_NUM ? s_lang : 0]);
    lv_obj_align(s_lang_btn_label, LV_ALIGN_CENTER, 0, 0);
}

/* 把当前语言套到所有已创建页的静态文本 + 升级页标题 + 地图导航提示 + 切换按钮文字 */
static void dashboard_i18n_refresh_all(void)
{
    i18n_refresh_all_texts();
#if !LV_USE_GUIBUILDER_SIMULATOR
    /* ui_update_page_apply_language() 只存在于真机构建(其定义被
     * ui_update_page.c 的 #if !LV_USE_GUIBUILDER_SIMULATOR 包住)，
     * 仿真下不参与编译，此处须同样条件保护，否则链接报 undefined reference。 */
    ui_update_page_apply_language();
#endif
#if LV_USE_DEMO_iMLite_Map
    /* 地图导航页不在 i18n 的 gui_screen_ids[] 里，需单独刷新其导航提示 */
    extern void navi_apply_language_now(void);
    navi_apply_language_now();
#endif
    lang_btn_update_text();
}

/*========================= 切换按钮 =========================*/
static void lang_btn_click_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code != LV_EVENT_SHORT_CLICKED) {
        return;
    }
    /* 守卫：事件目标必须是本语言按钮，且当前活动屏是 app_select。
     * 防止切页动画/误触把点击落到本按钮导致“切页顺手改了语言”。 */
    if (lv_event_get_target(e) != s_lang_btn) {
        return;
    }
    gui_scr_t *act = gui_scr_get_act();
    if (act == NULL || act->id != GUI_SCREEN_PAGE_APP_SELECT) {
        return;
    }
    dashboard_i18n_cycle();
}

/* 在 app_select 页建一个常驻按钮；已存在且有效则只刷新文字。 */
static void lang_btn_create(lv_ui_page_app_select *ui_scr)
{
    if (ui_scr == NULL || ui_scr->page_app_select == NULL) {
        return;
    }
    /* 页面被 auto_del 销毁重建后旧指针失效：以"对象是否仍有效"为准重新判断 */
    if (s_lang_btn != NULL && lv_obj_is_valid(s_lang_btn)) {
        lang_btn_update_text();
        return;
    }
    s_lang_btn = NULL;
    s_lang_btn_label = NULL;

    lv_obj_t *btn = lv_btn_create(ui_scr->page_app_select);
    if (btn == NULL) {
        return;
    }
    /* 放在左上角时钟下方的空白区，避开 arcmenu/卡片/底部状态栏 */
    lv_obj_set_pos(btn, 20, 150);
    lv_obj_set_size(btn, 120, 56);
    lv_obj_set_scrollbar_mode(btn, LV_SCROLLBAR_MODE_OFF);
    ui_style_set(btn, GUI_CTRL_BUTTON);

    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, LANG_BTN_TEXT[s_lang < DB_LANG_NUM ? s_lang : 0]);
    lv_obj_set_style_pad_all(btn, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, 0);

    lv_obj_add_event_cb(btn, lang_btn_click_cb, LV_EVENT_ALL, NULL);

    /* 关键：lv_btn 默认是 group-def 对象，会被 LVGL 默认按键组自动纳入，
     * 切页的 ADKEY 点击经按键组会落到本按钮上触发 cycle(切语言)。
     * 本按钮只应由触摸/指针点击，不参与按键组导航/聚焦，故从组移除并关可聚焦。 */
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_group_t *grp = lv_group_get_default();
    if (grp != NULL) {
        lv_group_remove_obj(btn);
    }

    s_lang_btn = btn;
    s_lang_btn_label = lbl;
}

/*========================= 对外接口 =========================*/

void dashboard_i18n_boot(void)
{
    lv_i18n_init(lv_i18n_language_pack);
    /* 建屏前就从 VM 读回语言，避免 setup_scr_* 里 _() 先用默认中文、
     * 之后再切语言导致开机闪一下中文。 */
#if !LV_USE_GUIBUILDER_SIMULATOR
    {
        u8 v = DB_LANG_ZH;
        int r = syscfg_read(VM_ID_DASHBOARD_LANG, &v, sizeof(v));
        s_lang = (r == (int)sizeof(v) && v < DB_LANG_NUM) ? v : DB_LANG_ZH;
    }
#else
    s_lang = DB_LANG_ZH;
#endif
    lv_i18n_set_locale(dashboard_i18n_locale());
    printf("[I18N] boot lang=%d (%s)\n", s_lang, dashboard_i18n_locale());
}

void dashboard_i18n_load(void)
{
    /* 在 custom_init 里、建任何页之前调用（VM 此时已就绪）：再读一次 VM 兜底，
     * 防止 boot() 时机 VM 尚未就绪读到了默认中文。读成功后重建 locale 并为
     * 已建屏套用，保证后续懒建的地图导航页也按正确语言建控件。 */
#if !LV_USE_GUIBUILDER_SIMULATOR
    {
        u8 v = DB_LANG_ZH;
        int r = syscfg_read(VM_ID_DASHBOARD_LANG, &v, sizeof(v));
        if (r == (int)sizeof(v) && v < DB_LANG_NUM) {
            s_lang = v;
        }
    }
#endif
    lv_i18n_set_locale(dashboard_i18n_locale());
    dashboard_i18n_refresh_all();
    printf("[I18N] load lang=%d (%s)\n", s_lang, dashboard_i18n_locale());
}

void dashboard_i18n_on_app_select_load(void)
{
    lv_ui_page_app_select *ui_scr = ui_get_scr_ptr(&guider_ui, GUI_SCREEN_PAGE_APP_SELECT);
    if (ui_scr == NULL) {
        return;
    }
    /* setup_scr_page_app_select 末尾已调过 i18n_refresh_texts（此时无按钮），
     * 这里只管按钮本身。 */
    lang_btn_create(ui_scr);
}

void dashboard_i18n_cycle(void)
{
    s_lang = (u8)((s_lang + 1) % DB_LANG_NUM);

    lv_i18n_set_locale(dashboard_i18n_locale());
    dashboard_i18n_refresh_all();   /* 内含按钮文字刷新 */

#if !LV_USE_GUIBUILDER_SIMULATOR
    int r = syscfg_write(VM_ID_DASHBOARD_LANG, &s_lang, sizeof(s_lang));
    if (r <= 0) {
        printf("[I18N] save lang fail: %d\n", r);
    } else {
        vm_flush2flash(1);   /* 确保落盘，断电/关机不丢 */
    }
#endif
    printf("[I18N] switch lang=%d (%s)\n", s_lang, dashboard_i18n_locale());
}
