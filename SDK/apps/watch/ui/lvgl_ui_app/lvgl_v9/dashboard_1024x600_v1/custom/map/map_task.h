/**
 * @file map_task.h
 * @brief This header file defines the public interfaces and data structures related to the map task.
 *        It includes function declarations for starting and closing the map task, sending messages,
 *        handling map drawing and track drawing, and other map-related operations. It also defines
 *        the message types and the structure for passing messages in the map task system.
 */

#ifndef _MAP_TASK_H
#define _MAP_TASK_H


#include "utl_geo.h"
#include "gfx_pub.h"
#include <stdbool.h>

/*********************
 *      TYPEDEFS
 *********************/
typedef uint8_t task_msg_t;

/**
 * @brief Enumeration of map message types.
 */
typedef enum map_msg_type {
    MSG_MAP_DATA,     // 绘制地图
    MSG_TACK_DATA,    // 绘制轨迹
    MSG_GPX_PARSE,    // 解析GPX文件
    MSG_MAP_DATA_2,   // 补充绘制
} map_msg_type;

/*
 * 渲染到应用持有的像素缓冲中的完整地图帧。
 * 地图渲染器不拥有该内存：调用者必须保证其在 map_render_frame() 返回前有效。
 * 该接口特意独立于 gps_map_info.map_ratio[]，以便用于 LVGL 前后台缓冲对，
 * 防止旧地图任务覆盖正在显示的帧。
 */
typedef struct {
    utl_geo_coord_t center;
    utl_geo_coord_t coord_min;
    utl_geo_coord_t coord_max;
    /* 地图 SDK 查询时使用的正北源坐标尺寸；最终写入的画布尺寸由调用者传入。 */
    uint16_t source_width;
    uint16_t source_height;
    /* 已烘焙到本帧像素中的车头朝上航向，单位为 0.1 度。 */
    int16_t heading_tenths;
} map_render_frame_info_t;

/**
 * @brief Structure for application messages.
 */
struct app_msg {
    map_msg_type type;
};

/*********************
 *      FUNCTION DECLARATIONS
 *********************/

/*****************************************************************
 *
 *  Function: app_send_msg_to_map_task
 *
 *  Description: Send a message to the map task.
 *
 *  Parameters:
 *      - msg: Pointer to the message to be sent.
 *      - len: Length of the message.
 *
 *  Return:
 *      - true if the message is sent successfully, false otherwise.
 *
 *****************************************************************/
bool app_send_msg_to_map_task(void *msg, uint16_t len);

/*****************************************************************
 *
 *  Function: map_task_enable
 *
 *  Description: Enable or disable the map task.
 *
 *  Parameters:
 *      - en: true to enable the task, false to disable it.
 *
 *  Return: None
 *
 *****************************************************************/
void map_task_enable(bool en);

/*****************************************************************
 *
 *  Function: map_task_get_status
 *
 *  Description: Get the status of the map task.
 *
 *  Parameters: None
 *
 *  Return:
 *      - true if the task is enabled, false otherwise.
 *
 *****************************************************************/
bool map_task_get_status(void);

/*****************************************************************
 *
 *  Function: map_task_start
 *
 *  Description: Start the map task.
 *
 *  Parameters: None
 *
 *  Return:
 *      - 0 on success, a negative error code on failure.
 *
 *****************************************************************/
int map_task_start(void);

/*
 * 将一帧正北朝上的地图渲染到 buffer。本函数不执行 LVGL 对象操作，设计为由
 * 地图预加载线程调用。不得与旧地图任务的绘制路径并发调用。
 */
bool map_render_frame(void *buffer, uint16_t width, uint16_t height,
                      const utl_geo_coord_t *center, int scale,
                      map_render_frame_info_t *frame_info);

/* 将北向地图图元在 CPU 端变换为车头朝上的完整帧。最终画布仍为 width x height；
 * 渲染器仅扩大地图 SDK 的查询范围，避免矩形旋转后出现四角空白。 */
bool map_render_heading_frame(void *buffer, uint16_t width, uint16_t height,
                              const utl_geo_coord_t *center, int scale,
                              int16_t heading_tenths,
                              map_render_frame_info_t *frame_info);

/* 通过将 source 的重叠区复制到 target，并仅绘制新露出的地图条带来构建帧。
 * heading_tenths 与完整帧一致，支持车头朝上旋转。source 与 target 必须不同。
 * offset 表示目标缓冲的像素平移量：负 X 值会将已有像素向左移动。 */
bool map_render_stitch_frame(void *target, const void *source,
                             uint16_t width, uint16_t height,
                             const utl_geo_coord_t *center, int scale,
                             int16_t heading_tenths, int offset_x, int offset_y,
                             map_render_frame_info_t *frame_info);

/* 取得后台完整帧已换算到最终画布坐标的导航折线路径。该接口只复制数据，
 * 实际路线图层更新必须由 LVGL 所在线程调用。 */
uint16_t map_render_copy_route_points(gfx_point_t *points,
                                      uint16_t max_points);

/*****************************************************************
 *
 *  Function: map_task_close
 *
 *  Description: Close the map task.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void map_task_close(void);

/*****************************************************************
 *
 *  Function: map_init
 *
 *  Description: Initialize the map with a given scale.
 *
 *  Parameters:
 *      - scale: The scale for initializing the map.
 *
 *  Return: None
 *
 *****************************************************************/
void map_init(int scale);

/*****************************************************************
 *
 *  Function: map_draw_is_busy
 *
 *  Description: Check if the map is currently being drawn.
 *
 *  Parameters: None
 *
 *  Return:
 *      - true if the map is being drawn, false otherwise.
 *
 *****************************************************************/
bool map_draw_is_busy(void);

/*****************************************************************
 *
 *  Function: map_draw_set_busy
 *
 *  Description: Set the busy status of the map drawing process.
 *
 *  Parameters:
 *      - is_busy: true if the map is being drawn, false otherwise.
 *
 *  Return: None
 *
 *****************************************************************/
void map_draw_set_busy(bool is_busy);

/*****************************************************************
 *
 *  Function: map_get_m_data_ready
 *
 *  Description: Get the readiness status of the map data.
 *
 *  Parameters: None
 *
 *  Return:
 *      - The readiness status of the map data.
 *
 *****************************************************************/
uint8_t map_get_m_data_ready(void);

/*****************************************************************
 *
 *  Function: map_set_m_coord_min
 *
 *  Description: Set the minimum coordinate for map drawing.
 *
 *  Parameters:
 *      - coord: The minimum coordinate to be set.
 *
 *  Return: None
 *
 *****************************************************************/
void map_set_m_coord_min(utl_geo_coord_t coord);

/*****************************************************************
 *
 *  Function: map_set_m_coord_max
 *
 *  Description: Set the maximum coordinate for map drawing.
 *
 *  Parameters:
 *      - coord: The maximum coordinate to be set.
 *
 *  Return: None
 *
 *****************************************************************/
void map_set_m_coord_max(utl_geo_coord_t coord);

/*****************************************************************
 *
 *  Function: map_draw
 *
 *  Description: Draw the map with a given scale.
 *
 *  Parameters:
 *      - scale: The scale for drawing the map.
 *
 *  Return: None
 *
 *****************************************************************/
void map_draw(int scale);

/*****************************************************************
 *
 *  Function: map_draw_again
 *
 *  Description: Trigger an additional map drawing operation.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void map_draw_again(void);

/*****************************************************************
 *
 *  Function: judge_buf_index
 *
 *  Description: Judge the buffer index based on the given scale.
 *
 *  Parameters:
 *      - scale: The scale used to determine the buffer index.
 *
 *  Return:
 *      - The buffer index.
 *
 *****************************************************************/
int judge_buf_index(int scale);

/*****************************************************************
 *
 *  Function: map_data_ready
 *
 *  Description: Check if the map data is ready.
 *
 *  Parameters: None
 *
 *  Return:
 *      - The readiness status of the map data.
 *
 *****************************************************************/
uint8_t map_data_ready(void);

/*****************************************************************
 *
 *  Function: map_draw_trk_and_dash
 *
 *  Description: Draw the track and dashed lines on the map.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void map_draw_trk_and_dash();

/*****************************************************************
 *
 *  Function: map_draw_nav
 *
 *  Description: Draw the map in navigation mode.
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void map_draw_nav();

/*****************************************************************
 *
 *  Function: compute_map_center
 *
 *  Description: Calculate the center point of the map before drawing.
 *
 *  Parameters:
 *      - index: Index related to the map buffer.
 *      - range_flag: Flag indicating if the current coordinates are out of range.
 *
 *  Return: None
 *
 *****************************************************************/
void compute_map_center(int index, int range_flag);

/*********************
 *      MACROS
 *********************/
#define send_msg_to_map_task(msg, len) \
    app_send_msg_to_map_task(msg, len)

#endif /* _MAP_TASK_H */
