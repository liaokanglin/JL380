/**
 * @file app_map.h
 * @brief 地图应用层接口（从思澈平台移植到杰理平台）
 */

#ifndef __APP_MAP_H__
#define __APP_MAP_H__

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 地图运行状态 */
// uint8_t get_map_run_status(void);
void // set_map_run_status(uint8_t status);

/* 缓冲区初始化 */
void app_ls_map_origin_init(void);

/* 控件显隐 */
void map_hide_all(void);
void map_show_all(void);

/* 画布刷新 */
void canvas_flash_fun(void);

/* 地图页面入口/退出 */
void app_jump_map(void);
void close_map_view(void);

/* 建筑物/名称/等高线展示 */
void show_name_and_contour(lv_obj_t* canvas);
// void show_name_and_contour_new(lv_obj_t* canvas);

#ifdef __cplusplus
}
#endif

#endif /* __APP_MAP_H__ */
