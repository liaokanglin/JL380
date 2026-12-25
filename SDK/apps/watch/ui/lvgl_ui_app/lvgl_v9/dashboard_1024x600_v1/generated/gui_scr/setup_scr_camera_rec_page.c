/*Generate Code, Do NOT Edit!*/
#include "lvgl.h"
#if LV_USE_GUIBUILDER_SIMULATOR
#include <stdio.h>
#endif
#include <stdlib.h>
#include "../gui_guider.h"
#include "../gui_events/events_init.h"
#include "../gui_events/callback_handler.h"
#include "../gui_events/i18n_handler.h"
#include "../gui_timelines/gui_timelines.h"
#include "../../custom/custom.h"
#include "string.h"


lv_obj_t *setup_scr_camera_rec_page(lv_ui *ui)
{
    lv_ui_camera_rec_page * ui_scr = ui_get_scr_ptr(ui, GUI_SCREEN_CAMERA_REC_PAGE);
    if (ui_scr == NULL) {
        ui_scr = lv_malloc(sizeof(lv_ui_camera_rec_page));
        if (ui_scr == NULL) {
            return NULL;
        }
        lv_memset(ui_scr, 0, sizeof(lv_ui_camera_rec_page));
        ui->camera_rec_page = ui_scr;
    }

    //Write codes camera_rec_page
    ui_scr->camera_rec_page = lv_obj_create(NULL);
    lv_obj_set_scrollbar_mode(ui_scr->camera_rec_page, LV_SCROLLBAR_MODE_OFF);
    ui_style_set(ui_scr->camera_rec_page, GUI_CTRL_SCR);

    //Write codes camera_rec_page_digitclock_1
    ui_scr->camera_rec_page_digitclock_1 = lv_label_create(ui_scr->camera_rec_page);
    lv_label_set_text_fmt(ui_scr->camera_rec_page_digitclock_1, "%04d-%02d-%02d %02d:%02d:%02d", 2026, 10, 01, 0, 0, 0);
    lv_obj_set_style_text_align(ui_scr->camera_rec_page_digitclock_1, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ui_scr->camera_rec_page_digitclock_1, -5, 553);
    lv_obj_set_size(ui_scr->camera_rec_page_digitclock_1, 357, 45);
    ui_style_set(ui_scr->camera_rec_page_digitclock_1, GUI_CTRL_DIGITALCLOCK);

    //Set style for camera_rec_page_digitclock_1. Part: LV_PART_MAIN, State: LV_STATE_DEFAULT
    lv_obj_set_style_outline_color(ui_scr->camera_rec_page_digitclock_1, lv_color_make(0xff, 0xff, 0xff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_opa(ui_scr->camera_rec_page_digitclock_1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_scr->camera_rec_page_digitclock_1, &lv_font_fangsong_30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(ui_scr->camera_rec_page_digitclock_1, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_image_opa(ui_scr->camera_rec_page_digitclock_1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    //Write codes camera_rec_page_imgbtn_1
    ui_scr->camera_rec_page_imgbtn_1 = lv_imgbtn_create(ui_scr->camera_rec_page);
    lv_obj_center(ui_scr->camera_rec_page_imgbtn_1);
    lv_obj_set_size(ui_scr->camera_rec_page_imgbtn_1, 80, 80);
    lv_obj_set_scrollbar_mode(ui_scr->camera_rec_page_imgbtn_1, LV_SCROLLBAR_MODE_OFF);
    ui_style_set(ui_scr->camera_rec_page_imgbtn_1, GUI_CTRL_IMGBTN);
    lv_imagebutton_set_src(ui_scr->camera_rec_page_imgbtn_1, LV_IMGBTN_STATE_RELEASED, NULL, gui_get_res_path(GUI_RES_IMAGE_4225207_0_PNG), NULL);
    lv_imagebutton_set_src(ui_scr->camera_rec_page_imgbtn_1, LV_IMGBTN_STATE_PRESSED, NULL, gui_get_res_path(GUI_RES_IMAGE_4225207_0_PNG), NULL);
    lv_imagebutton_set_src(ui_scr->camera_rec_page_imgbtn_1, LV_IMGBTN_STATE_CHECKED_RELEASED, NULL, gui_get_res_path(GUI_RES_IMAGE_4225207_1_PNG), NULL);
    lv_imagebutton_set_src(ui_scr->camera_rec_page_imgbtn_1, LV_IMGBTN_STATE_CHECKED_PRESSED, NULL, gui_get_res_path(GUI_RES_IMAGE_4225207_1_PNG), NULL);
    lv_obj_add_flag(ui_scr->camera_rec_page_imgbtn_1, LV_OBJ_FLAG_CHECKABLE);
    ui_scr->camera_rec_page_imgbtn_1_label = lv_label_create(ui_scr->camera_rec_page_imgbtn_1);
    lv_label_set_text(ui_scr->camera_rec_page_imgbtn_1_label, "");
    lv_obj_set_style_pad_all(ui_scr->camera_rec_page_imgbtn_1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(ui_scr->camera_rec_page_imgbtn_1_label, LV_ALIGN_CENTER, 0, 0);

    //Write codes camera_rec_page_img_4
    ui_scr->camera_rec_page_img_4 = lv_image_create(ui_scr->camera_rec_page);
    lv_image_set_src(ui_scr->camera_rec_page_img_4, gui_get_res_path(GUI_RES_IMAGE_4225207_3_PNG));
    lv_image_set_pivot(ui_scr->camera_rec_page_img_4, 0, 0);
    lv_image_set_rotation(ui_scr->camera_rec_page_img_4, 0);
    lv_image_set_scale(ui_scr->camera_rec_page_img_4, 256);
    lv_image_set_inner_align(ui_scr->camera_rec_page_img_4, LV_IMAGE_ALIGN_TOP_LEFT);
    // Compensate for the odd image width to leave equal gaps on both sides.
    lv_obj_align(ui_scr->camera_rec_page_img_4, LV_ALIGN_CENTER, -189, 0);
    lv_obj_set_size(ui_scr->camera_rec_page_img_4, 77, 80);
    lv_obj_add_flag(ui_scr->camera_rec_page_img_4, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(ui_scr->camera_rec_page_img_4, LV_OBJ_FLAG_HIDDEN);
    ui_style_set(ui_scr->camera_rec_page_img_4, GUI_CTRL_IMG);

    //Write codes camera_rec_page_img_5
    ui_scr->camera_rec_page_img_5 = lv_image_create(ui_scr->camera_rec_page);
    lv_image_set_src(ui_scr->camera_rec_page_img_5, gui_get_res_path(GUI_RES_IMAGE_4225207_2_PNG));
    lv_image_set_pivot(ui_scr->camera_rec_page_img_5, 0, 0);
    lv_image_set_rotation(ui_scr->camera_rec_page_img_5, 0);
    lv_image_set_scale(ui_scr->camera_rec_page_img_5, 256);
    lv_image_set_inner_align(ui_scr->camera_rec_page_img_5, LV_IMAGE_ALIGN_TOP_LEFT);
    lv_obj_align(ui_scr->camera_rec_page_img_5, LV_ALIGN_CENTER, 188, 0);
    lv_obj_set_size(ui_scr->camera_rec_page_img_5, 77, 80);
    lv_obj_add_flag(ui_scr->camera_rec_page_img_5, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(ui_scr->camera_rec_page_img_5, LV_OBJ_FLAG_HIDDEN);
    ui_style_set(ui_scr->camera_rec_page_img_5, GUI_CTRL_IMG);

    //Write codes camera_rec_page_lbl_1
    ui_scr->camera_rec_page_lbl_1 = lv_label_create(ui_scr->camera_rec_page);
    lv_label_set_text(ui_scr->camera_rec_page_lbl_1, _("CAMERA_REC_PREVIEW"));
    lv_label_set_long_mode(ui_scr->camera_rec_page_lbl_1, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align(ui_scr->camera_rec_page_lbl_1, LV_ALIGN_TOP_MID, 0, 20);
    lv_obj_set_size(ui_scr->camera_rec_page_lbl_1, 161, 59);
    lv_obj_set_scrollbar_mode(ui_scr->camera_rec_page_lbl_1, LV_SCROLLBAR_MODE_OFF);
    ui_style_set(ui_scr->camera_rec_page_lbl_1, GUI_CTRL_LABEL);

    //Set style for camera_rec_page_lbl_1. Part: LV_PART_MAIN, State: LV_STATE_DEFAULT
    lv_obj_set_style_text_font(ui_scr->camera_rec_page_lbl_1, &lv_font_fangsong_30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(ui_scr->camera_rec_page_lbl_1, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);

    //Write codes camera_rec_page_imgbtn_4
    ui_scr->camera_rec_page_imgbtn_4 = lv_imgbtn_create(ui_scr->camera_rec_page);
    lv_obj_set_pos(ui_scr->camera_rec_page_imgbtn_4, 35, 25);
    lv_obj_set_size(ui_scr->camera_rec_page_imgbtn_4, 64, 64);
    lv_obj_set_scrollbar_mode(ui_scr->camera_rec_page_imgbtn_4, LV_SCROLLBAR_MODE_OFF);
    ui_style_set(ui_scr->camera_rec_page_imgbtn_4, GUI_CTRL_IMGBTN);

    //Set style for camera_rec_page_imgbtn_4. Part: LV_PART_MAIN, State: LV_STATE_DEFAULT
    lv_obj_set_style_bg_color(ui_scr->camera_rec_page_imgbtn_4, lv_color_make(0xE6, 0xEB, 0x12), LV_PART_MAIN | LV_STATE_DEFAULT);

    //Set style for camera_rec_page_imgbtn_4. Part: LV_PART_MAIN, State: LV_STATE_PRESSED
    lv_obj_set_style_bg_color(ui_scr->camera_rec_page_imgbtn_4, lv_color_make(0xBD, 0x14, 0x14), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_image_recolor(ui_scr->camera_rec_page_imgbtn_4, lv_color_make(0xA4, 0xE6, 0x01), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_image_recolor_opa(ui_scr->camera_rec_page_imgbtn_4, 128, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_imagebutton_set_src(ui_scr->camera_rec_page_imgbtn_4, LV_IMGBTN_STATE_RELEASED, NULL, gui_get_res_path(GUI_RES_001_3D_VIDEO_PNG), NULL);
    lv_imagebutton_set_src(ui_scr->camera_rec_page_imgbtn_4, LV_IMGBTN_STATE_PRESSED, NULL, gui_get_res_path(GUI_RES_001_3D_VIDEO_PNG), NULL);
    lv_obj_add_flag(ui_scr->camera_rec_page_imgbtn_4, LV_OBJ_FLAG_CHECKABLE);
    ui_scr->camera_rec_page_imgbtn_4_label = lv_label_create(ui_scr->camera_rec_page_imgbtn_4);
    lv_label_set_text(ui_scr->camera_rec_page_imgbtn_4_label, "");
    lv_obj_set_style_pad_all(ui_scr->camera_rec_page_imgbtn_4, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(ui_scr->camera_rec_page_imgbtn_4_label, LV_ALIGN_CENTER, 0, 0);

    //Write codes camera_rec_page_imgbtn_2
    ui_scr->camera_rec_page_imgbtn_2 = lv_imgbtn_create(ui_scr->camera_rec_page);
    lv_obj_set_pos(ui_scr->camera_rec_page_imgbtn_2, 150, 25);
    lv_obj_set_size(ui_scr->camera_rec_page_imgbtn_2, 64, 64);
    lv_obj_set_scrollbar_mode(ui_scr->camera_rec_page_imgbtn_2, LV_SCROLLBAR_MODE_OFF);
    ui_style_set(ui_scr->camera_rec_page_imgbtn_2, GUI_CTRL_IMGBTN);

    //Set style for camera_rec_page_imgbtn_2. Part: LV_PART_MAIN, State: LV_STATE_PRESSED
    lv_obj_set_style_image_recolor(ui_scr->camera_rec_page_imgbtn_2, lv_color_make(0xA4, 0xE6, 0x01), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_image_recolor_opa(ui_scr->camera_rec_page_imgbtn_2, 128, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_imagebutton_set_src(ui_scr->camera_rec_page_imgbtn_2, LV_IMGBTN_STATE_RELEASED, NULL, gui_get_res_path(GUI_RES_002_GALLERY_PNG), NULL);
    lv_imagebutton_set_src(ui_scr->camera_rec_page_imgbtn_2, LV_IMGBTN_STATE_PRESSED, NULL, gui_get_res_path(GUI_RES_002_GALLERY_PNG), NULL);
    lv_obj_add_flag(ui_scr->camera_rec_page_imgbtn_2, LV_OBJ_FLAG_CHECKABLE);
    ui_scr->camera_rec_page_imgbtn_2_label = lv_label_create(ui_scr->camera_rec_page_imgbtn_2);
    lv_label_set_text(ui_scr->camera_rec_page_imgbtn_2_label, "");
    lv_obj_set_style_pad_all(ui_scr->camera_rec_page_imgbtn_2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(ui_scr->camera_rec_page_imgbtn_2_label, LV_ALIGN_CENTER, 0, 0);

    lv_obj_update_layout(ui_scr->camera_rec_page);
    ui_scr->camera_rec_page_del = false;
    i18n_refresh_texts(GUI_SCREEN_CAMERA_REC_PAGE);

    //Init events for screen
    events_init_camera_rec_page(ui);
    return ui_scr->camera_rec_page;
}
void unload_scr_camera_rec_page(lv_ui *ui)
{
    ui_free_scr_ptr(ui, GUI_SCREEN_CAMERA_REC_PAGE);
}