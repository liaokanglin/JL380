#ifndef MAP_GUI_FONTS_H
#define MAP_GUI_FONTS_H
#ifdef __cplusplus
extern "C" {
#endif

#if LVGL_VERSION_MAJOR == 7
#include "lv_font/lv_font.h"
#else
#include "src/font/lv_font.h"
#endif

extern lv_font_t lv_font_OPPOS_H_54;
extern lv_font_t lv_font_DIN_CB_20;
extern lv_font_t lv_font_OPPOS_M_18;
extern lv_font_t lv_font_SourceH_54;
extern lv_font_t lv_font_SourceH_32;
extern lv_font_t lv_font_SourceH_16;

void init_map_gui_fonts();
void free_map_gui_fonts();

#ifdef __cplusplus
}
#endif
#endif