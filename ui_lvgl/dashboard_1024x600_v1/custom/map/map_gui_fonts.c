#include "lvgl.h"
#include <string.h>
#if LV_USE_GUIBUILDER_SIMULATOR
#include <stdio.h>
#endif
#include "map_gui_fonts.h"
#include "gui_fonts.h"


lv_font_t lv_font_SourceH_16;
lv_font_t *lv_font_SourceH_16_ptr;
void lv_font_SourceH_16_file()
{
    if (lv_font_SourceH_16_ptr != NULL) {
        LV_LOG_ERROR("lv_font_SourceH_16_file\n");
        lv_font_free_bin(lv_font_SourceH_16_ptr);
        lv_font_SourceH_16_ptr = NULL;
        lv_memset(&lv_font_SourceH_16, 0, sizeof(lv_font_t));
    }
    lv_font_SourceH_16_ptr = lv_font_load_bin("storage/res_nor_mode/C/lvgl/SourceH_16.bin");
    if (lv_font_SourceH_16_ptr != NULL) {
        LV_LOG_ERROR("lv_font_SourceH_16_file success\n");
        lv_font_SourceH_16 = *lv_font_SourceH_16_ptr;
    } else {
        LV_LOG_ERROR("Load Fnt Font Failed %s\n", "storage/res_nor_mode/C/lvgl/SourceH_16.bin");
        lv_font_SourceH_16 = *LV_FONT_DEFAULT;
    }
}

lv_font_t lv_font_OPPOS_H_54;
lv_font_t *lv_font_OPPOS_H_54_ptr;
void lv_font_OPPOS_H_54_file()
{
    LV_LOG_ERROR("lv_font_OPPOS_H_54_file\n");
    if (lv_font_OPPOS_H_54_ptr != NULL) {
        LV_LOG_ERROR("lv_font_OPPOS_H_54_file\n");
        lv_font_free_bin(lv_font_OPPOS_H_54_ptr);
        lv_font_OPPOS_H_54_ptr = NULL;
        lv_memset(&lv_font_OPPOS_H_54, 0, sizeof(lv_font_t));
    }
    lv_font_OPPOS_H_54_ptr = lv_font_load_bin("storage/res_nor_mode/C/lvgl/OPPOS_H_54.bin");
    if (lv_font_OPPOS_H_54_ptr != NULL) {
        LV_LOG_ERROR("lv_font_OPPOS_H_54_file success\n");
        lv_font_OPPOS_H_54 = *lv_font_OPPOS_H_54_ptr;
    } else {
        LV_LOG_ERROR("Load Fnt Font Failed %s\n", "storage/res_nor_mode/C/lvgl/OPPOS_H_54.bin");
        lv_font_OPPOS_H_54 = *LV_FONT_DEFAULT;
    }
}

lv_font_t lv_font_SourceH_54;
lv_font_t *lv_font_SourceH_54_ptr;
void lv_font_SourceH_54_file()
{
    LV_LOG_ERROR("lv_font_SourceH_54_file\n");
    if (lv_font_SourceH_54_ptr != NULL) {
        LV_LOG_ERROR("lv_font_SourceH_54_file\n");
        lv_font_free_bin(lv_font_SourceH_54_ptr);
        lv_font_SourceH_54_ptr = NULL;
        lv_memset(&lv_font_SourceH_54, 0, sizeof(lv_font_t));
    }
    lv_font_SourceH_54_ptr = lv_font_load_bin("storage/res_nor_mode/C/lvgl/SourceH_54.bin");
    if (lv_font_SourceH_54_ptr != NULL) {
        LV_LOG_ERROR("lv_font_SourceH_54_file success\n");
        lv_font_SourceH_54 = *lv_font_SourceH_54_ptr;
    } else {
        LV_LOG_ERROR("Load Fnt Font Failed %s\n", "storage/res_nor_mode/C/lvgl/SourceH_54.bin");
        lv_font_SourceH_54 = *LV_FONT_DEFAULT;
    }
}

lv_font_t lv_font_SourceH_32;
lv_font_t *lv_font_SourceH_32_ptr;
void lv_font_SourceH_32_file()
{
    if (lv_font_SourceH_32_ptr != NULL) {
        LV_LOG_ERROR("lv_font_SourceH_32_file\n");
        lv_font_free_bin(lv_font_SourceH_32_ptr);
        lv_font_SourceH_32_ptr = NULL;
        lv_memset(&lv_font_SourceH_32, 0, sizeof(lv_font_t));
    }
    lv_font_SourceH_32_ptr = lv_font_load_bin("storage/res_nor_mode/C/lvgl/SourceH_32.bin");
    if (lv_font_SourceH_32_ptr != NULL) {
        LV_LOG_ERROR("lv_font_SourceH_32_file success\n");
        lv_font_SourceH_32 = *lv_font_SourceH_32_ptr;
    } else {
        LV_LOG_ERROR("Load Fnt Font Failed %s\n", "storage/res_nor_mode/C/lvgl/SourceH_32.bin");
        lv_font_SourceH_32 = *LV_FONT_DEFAULT;
    }
}

lv_font_t lv_font_DIN_CB_20;
lv_font_t *lv_font_DIN_CB_20_ptr;
void lv_font_DIN_CB_20_file()
{
    if (lv_font_DIN_CB_20_ptr != NULL) {
        LV_LOG_ERROR("lv_font_DIN_CB_20_file\n");
        lv_font_free_bin(lv_font_DIN_CB_20_ptr);
        lv_font_DIN_CB_20_ptr = NULL;
        lv_memset(&lv_font_DIN_CB_20, 0, sizeof(lv_font_t));
    }
    lv_font_DIN_CB_20_ptr = lv_font_load_bin("storage/res_nor_mode/C/lvgl/DIN_CB_20.bin");
    if (lv_font_DIN_CB_20_ptr != NULL) {
        LV_LOG_ERROR("lv_font_DIN_CB_20_file success\n");
        lv_font_DIN_CB_20 = *lv_font_DIN_CB_20_ptr;
    } else {
        LV_LOG_ERROR("Load Fnt Font Failed %s\n", "storage/res_nor_mode/C/lvgl/DIN_CB_20.bin");
        lv_font_DIN_CB_20 = *LV_FONT_DEFAULT;
    }
}

lv_font_t lv_font_OPPOS_M_18;
lv_font_t *lv_font_OPPOS_M_18_ptr;
void lv_font_OPPOS_M_18_file()
{
    if (lv_font_OPPOS_M_18_ptr != NULL) {
        LV_LOG_ERROR("lv_font_OPPOS_M_18_file\n");
        lv_font_free_bin(lv_font_OPPOS_M_18_ptr);
        lv_font_OPPOS_M_18_ptr = NULL;
        lv_memset(&lv_font_OPPOS_M_18, 0, sizeof(lv_font_t));
    }
    lv_font_OPPOS_M_18_ptr = lv_font_load_bin("storage/res_nor_mode/C/lvgl/OPPOS_M_18.bin");
    if (lv_font_OPPOS_M_18_ptr != NULL) {
        LV_LOG_ERROR("lv_font_OPPOS_M_18_file success\n");
        lv_font_OPPOS_M_18 = *lv_font_OPPOS_M_18_ptr;
    } else {
        LV_LOG_ERROR("Load Fnt Font Failed %s\n", "storage/res_nor_mode/C/lvgl/OPPOS_M_18.bin");
        lv_font_OPPOS_M_18 = *LV_FONT_DEFAULT;
    }
}

void init_map_gui_fonts()
{
    lv_font_SourceH_16_file();
    lv_font_SourceH_32_file();
    lv_font_OPPOS_H_54_file();
    lv_font_DIN_CB_20_file();
    lv_font_OPPOS_M_18_file();
    lv_font_SourceH_54_file();
}

void free_map_gui_fonts()
{
    if (lv_font_OPPOS_H_54_ptr != NULL) {
        lv_font_free_bin(lv_font_OPPOS_H_54_ptr);
        lv_font_OPPOS_H_54_ptr = NULL;
        lv_memset(&lv_font_OPPOS_H_54, 0, sizeof(lv_font_t));
    }
    if (lv_font_DIN_CB_20_ptr != NULL) {
        lv_font_free_bin(lv_font_DIN_CB_20_ptr);
        lv_font_DIN_CB_20_ptr = NULL;
        lv_memset(&lv_font_DIN_CB_20, 0, sizeof(lv_font_t));
    }
    if (lv_font_OPPOS_M_18_ptr != NULL) {
        lv_font_free_bin(lv_font_OPPOS_M_18_ptr);
        lv_font_OPPOS_M_18_ptr = NULL;
        lv_memset(&lv_font_OPPOS_M_18, 0, sizeof(lv_font_t));
    }
    if (lv_font_SourceH_54_ptr != NULL) {
        lv_font_free_bin(lv_font_SourceH_54_ptr);
        lv_font_SourceH_54_ptr = NULL;
        lv_memset(&lv_font_SourceH_54, 0, sizeof(lv_font_t));
    }
    if (lv_font_SourceH_32_ptr != NULL) {
        lv_font_free_bin(lv_font_SourceH_32_ptr);
        lv_font_SourceH_32_ptr = NULL;
        lv_memset(&lv_font_SourceH_32, 0, sizeof(lv_font_t));
    }
    if (lv_font_SourceH_16_ptr != NULL) {
        lv_font_free_bin(lv_font_SourceH_16_ptr);
        lv_font_SourceH_16_ptr = NULL;
        lv_memset(&lv_font_SourceH_16, 0, sizeof(lv_font_t));
    }
}