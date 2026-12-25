#ifndef CAMERA_REC_PAGE_ACTION_H
#define CAMERA_REC_PAGE_ACTION_H

#include "gui_guider.h"

void camera_rec_page_enter(lv_ui *ui);
void camera_rec_page_leave(lv_ui *ui);
void camera_rec_page_preview_toggle(lv_ui *ui);
void camera_rec_page_record_toggle(lv_ui *ui);
void camera_rec_page_playback_open(lv_ui *ui);
void camera_rec_page_playback_prev(lv_ui *ui);
void camera_rec_page_playback_next(lv_ui *ui);

#endif // CAMERA_REC_PAGE_ACTION_H