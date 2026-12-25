/*Generate Code, Do NOT Edit!*/
#include "./i18n_handler.h"

void i18n_refresh_texts(int32_t scr_id)
{

	if (scr_id == GUI_SCREEN_PAGE_APP_SELECT && guider_ui.page_app_select) {
		lv_ui_page_app_select * ui_scr = ui_get_scr_ptr(&guider_ui, GUI_SCREEN_PAGE_APP_SELECT);
		if (ui_scr->page_app_select_lbl_mode != NULL && lv_obj_is_valid(ui_scr->page_app_select_lbl_mode)) {
			lv_label_set_text(ui_scr->page_app_select_lbl_mode, _("MODE_COMFORT"));
			const lv_font_t * font = _font("MODE_COMFORT");
			if (font != NULL) {
				lv_obj_set_style_text_font(ui_scr->page_app_select_lbl_mode, font, LV_PART_MAIN|LV_STATE_DEFAULT);
			}
		}

		if (ui_scr->page_app_select_lbl_5 != NULL && lv_obj_is_valid(ui_scr->page_app_select_lbl_5)) {
			lv_label_set_text(ui_scr->page_app_select_lbl_5, _("ODO_TOTAL"));
			const lv_font_t * font = _font("ODO_TOTAL");
			if (font != NULL) {
				lv_obj_set_style_text_font(ui_scr->page_app_select_lbl_5, font, LV_PART_MAIN|LV_STATE_DEFAULT);
			}
		}

		if (ui_scr->page_app_select_lbl_8 != NULL && lv_obj_is_valid(ui_scr->page_app_select_lbl_8)) {
			lv_label_set_text(ui_scr->page_app_select_lbl_8, _("TRIP_CURRENT"));
			const lv_font_t * font = _font("TRIP_CURRENT");
			if (font != NULL) {
				lv_obj_set_style_text_font(ui_scr->page_app_select_lbl_8, font, LV_PART_MAIN|LV_STATE_DEFAULT);
			}
		}

		if (ui_scr->page_app_select_lbl_17 != NULL && lv_obj_is_valid(ui_scr->page_app_select_lbl_17)) {
			lv_label_set_text(ui_scr->page_app_select_lbl_17, _("NAV_ARRIVE_DEMO"));
			const lv_font_t * font = _font("NAV_ARRIVE_DEMO");
			if (font != NULL) {
				lv_obj_set_style_text_font(ui_scr->page_app_select_lbl_17, font, LV_PART_MAIN|LV_STATE_DEFAULT);
			}
		}

		if (ui_scr->page_app_select_lbl_14 != NULL && lv_obj_is_valid(ui_scr->page_app_select_lbl_14)) {
			lv_label_set_text(ui_scr->page_app_select_lbl_14, _("NAV_ROAD_DEMO"));
			const lv_font_t * font = _font("NAV_ROAD_DEMO");
			if (font != NULL) {
				lv_obj_set_style_text_font(ui_scr->page_app_select_lbl_14, font, LV_PART_MAIN|LV_STATE_DEFAULT);
			}
		}

	}

	if (scr_id == GUI_SCREEN_CAMERA_REC_PAGE && guider_ui.camera_rec_page) {
		lv_ui_camera_rec_page * ui_scr = ui_get_scr_ptr(&guider_ui, GUI_SCREEN_CAMERA_REC_PAGE);
		if (ui_scr->camera_rec_page_lbl_1 != NULL && lv_obj_is_valid(ui_scr->camera_rec_page_lbl_1)) {
			lv_label_set_text(ui_scr->camera_rec_page_lbl_1, _("CAMERA_REC_PREVIEW"));
			const lv_font_t * font = _font("CAMERA_REC_PREVIEW");
			if (font != NULL) {
				lv_obj_set_style_text_font(ui_scr->camera_rec_page_lbl_1, font, LV_PART_MAIN|LV_STATE_DEFAULT);
			}
		}

	}
}

void i18n_refresh_all_texts()
{
	for (int i = 0; i < sizeof(gui_screen_ids) / sizeof(gui_screen_ids[0]); i++) {
		i18n_refresh_texts(gui_screen_ids[i]);
	}
}
