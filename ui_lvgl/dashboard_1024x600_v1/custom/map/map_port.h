/**
 * @file yzl_map_port.h
 * @brief 该头文件定义了地图相关功能的接口和常量，包括地图任务的创建与关闭、
 *        地图绘制、事件处理、模式切换等功能的函数声明，以及一些地图相关的常量定义。
 *
 * @author
 * @copyright
 */

#ifndef __YZL_MAP_PORT_H__
#define __YZL_MAP_PORT_H__

/*--------------------------------------------------------------------
 *                            INCLUDES
 *--------------------------------------------------------------------*/
#include "lvgl.h"
#include "utl_geo.h"
#include "mlpfile.h"
#include "gfx_pub.h"
//#include <rtthread.h> // 思澈平台头文件
//#include <rtdevice.h>
//#include "littlevgl2rtt.h"
//#include "lv_ext_resource_manager.h"
//#include "gui_app_fwk.h"
//#include "custom_trans_anim.h"
#include "map_task.h"
//#include "lv_event.h" // JL: 已包含在 lvgl.h 中

/*--------------------------------------------------------------------
 *                            ENUMERATIONS
 *--------------------------------------------------------------------*/
// 比例尺相关页面枚举
enum {
    PAGE_MAP = 0,
    PAGE_MAP_TOOL = 1,
    PAGE_MAP_TRAIL = 2,
    PAGE_MAP_DELETE,
    PAGE_MAP_MODE_CHOSE,
    PAGE_MAP_SELECT,
};

/*--------------------------------------------------------------------
 *                            CONSTANTS
 *--------------------------------------------------------------------*/
// 最大轨迹数量
#define MAX_TRK_NUM 100
// 地图刷新周期
#define REDRAW_TIME 10
// 认证名称
#define NV_YZL_AUTH_NAME "yzl_auth"

#ifdef __cplusplus
extern "C" {
#endif

/*--------------------------------------------------------------------
 *                            EXTERNAL VARIABLES
 *--------------------------------------------------------------------*/
// 地图全局信息
extern struct gps_map_t gps_map_info;
// 蓝色指北针的x坐标
extern int point_x;
// 蓝色指北针的y坐标
extern int point_y;
// 显示GPS轨迹处理函数
extern uint8_t show_gps_track_handle(char *path);


/*--------------------------------------------------------------------
 *                            FUNCTION PROTOTYPES
 *--------------------------------------------------------------------*/
/*****************************************************************
 *
 *  Function: map_task_create
 *
 *  Description: 创建地图任务。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void map_task_create(void);

/*****************************************************************
 *
 *  Function: map_task_close
 *
 *  Description: 关闭地图任务。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void map_task_close(void);

/*****************************************************************
 *
 *  Function: map_draw
 *
 *  Description: 根据指定的比例尺绘制地图。
 *
 *  Parameters:
 *      - scale: 地图绘制的比例尺。
 *
 *  Return: None
 *
 *****************************************************************/
void map_draw(int scale);

/*****************************************************************
 *
 *  Function: rgb565_to_bmp
 *
 *  Description: 将RGB565格式的图像数据转换为BMP格式。
 *
 *  Parameters:
 *      - src: 指向RGB565格式图像数据的指针。
 *      - w: 图像的宽度。
 *      - h: 图像的高度。
 *
 *  Return:
 *      - int: 转换结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int rgb565_to_bmp(uint16_t *src, uint16_t w, uint16_t h);

/*****************************************************************
 *
 *  Function: judge_buf_index
 *
 *  Description: 根据比例尺判断缓冲区索引。
 *
 *  Parameters:
 *      - scale: 地图比例尺。
 *
 *  Return:
 *      - int: 缓冲区索引。
 *
 *****************************************************************/
int judge_buf_index(int scale);

/*****************************************************************
 *
 *  Function: send_map_repaint_msg
 *
 *  Description: 发送地图重绘消息。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void send_map_repaint_msg();

/*****************************************************************
 *
 *  Function: map_event_handler_enlarge
 *
 *  Description: 处理地图放大事件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void map_event_handler_enlarge();

/*****************************************************************
 *
 *  Function: map_event_handler_reduce
 *
 *  Description: 处理地图缩小事件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void map_event_handler_reduce();

/*****************************************************************
 *
 *  Function: map_event_handler_show_trk
 *
 *  Description: 处理展示轨迹文件的事件。
 *
 *  Parameters:
 *      - trk_file: 轨迹文件的路径。
 *
 *  Return: None
 *
 *****************************************************************/
void map_event_handler_show_trk(char* trk_file);

/*****************************************************************
 *
 *  Function: on_gps_timer
 *
 *  Description: GPS定时器回调函数，处理GPS定时相关操作。
 *
 *  Parameters:
 *      - parameter: 定时器传递的参数。
 *
 *  Return: None
 *
 *****************************************************************/
void on_gps_timer(void *parameter);

/* 读取当前模拟 GPS 插值位置；每次发布后由采样任务推进一次时间。 */
utl_geo_coord_t get_cur_gps(void);
void map_simulated_gps_advance(uint32_t elapsed_ms);
void map_simulated_gps_set_paused(bool paused);
bool map_simulated_gps_is_paused(void);
/* 第一圈（整条模拟轨迹）是否已经跑完。第二圈起调用方要停掉导航判断，
 * 否则接缝瞬移会让 nav 库写出越界下标打死芯片，见 map_port.c 的定义处。 */
bool map_simulated_gps_lap1_done(void);
/* 重开导航之后清掉本圈标志，让下一圈继续做导航判断（循环提醒）。 */
void map_simulated_gps_clear_lap1_done(void);

/* GPS 速度快照，通过 seq-lock 无锁读写 */
typedef struct {
    volatile uint32_t sequence;
    volatile int32_t  longitude_e6;
    volatile int32_t  latitude_e6;
    volatile int16_t  heading_tenths;
    volatile uint32_t speed_mmps;
} gps_snapshot_t;

bool map_get_gps_snapshot(utl_geo_coord_t *coord, int16_t *heading_tenths,
                          uint32_t *speed_mmps, uint32_t *version);
uint32_t map_update_gps_speed_mmps(utl_geo_coord_t coord);
void map_gps_speed_reset(void);
void map_gps_process(utl_geo_coord_t gps_coord);

/*****************************************************************
 *
 *  Function: record_mode_start_handle
 *
 *  Description: 处理开始记录轨迹模式的事件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void record_mode_start_handle();

/*****************************************************************
 *
 *  Function: return_mode_start_handle
 *
 *  Description: 处理开始轨迹返航模式的事件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void return_mode_start_handle();

/*****************************************************************
 *
 *  Function: record_mode_stop_handle
 *
 *  Description: 处理结束轨迹记录模式的事件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void record_mode_stop_handle();

/*****************************************************************
 *
 *  Function: return_cur_pos_handle
 *
 *  Description: 处理回到当前位置的事件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void return_cur_pos_handle();

/*****************************************************************
 *
 *  Function: redraw_all
 *
 *  Description: 重新绘制所有地图信息。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void redraw_all();

/*****************************************************************
 *
 *  Function: change_start_point_handle
 *
 *  Description: 处理切换导航轨迹起点的事件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void change_start_point_handle();

/*****************************************************************
 *
 *  Function: _btn_evt_handler_change_mode_rouline
 *
 *  Description: 处理切换到地貌模式按钮的事件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void _btn_evt_handler_change_mode_rouline(void);

/*****************************************************************
 *
 *  Function: _btn_evt_handler_change_mode_mix
 *
 *  Description: 处理切换到混合模式按钮的事件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void _btn_evt_handler_change_mode_mix(void);

/*****************************************************************
 *
 *  Function: _btn_evt_handler_change_mode_contour
 *
 *  Description: 处理切换到等高线模式按钮的事件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void _btn_evt_handler_change_mode_contour(void);

/*****************************************************************
 *
 *  Function: nav_offset
 *
 *  Description: 判断导航时轨迹是否偏移。
 *
 *  Parameters:
 *      - cur_coord: 当前的地理坐标。
 *
 *  Return:
 *      - int: 轨迹偏移状态，具体含义根据实现确定。
 *
 *****************************************************************/
int nav_offset(utl_geo_coord_t cur_coord);

/*****************************************************************
 *
 *  Function: set_map_page
 *
 *  Description: 设置当前地图页面。
 *
 *  Parameters:
 *      - page: 要设置的地图页面编号。
 *
 *  Return: None
 *
 *****************************************************************/
void set_map_page(uint8_t page);

/*****************************************************************
 *
 *  Function: get_map_page
 *
 *  Description: 获取当前地图页面。
 *
 *  Parameters: None
 *
 *  Return:
 *      - uint8_t: 当前地图页面编号。
 *
 *****************************************************************/
uint8_t get_map_page(void);

/*****************************************************************
 *
 *  Function: get_rec_starttime
 *
 *  Description: 获取记录模式的开始时间。
 *
 *  Parameters: None
 *
 *  Return:
 *      - time_t: 记录模式的开始时间。
 *
 *****************************************************************/
time_t get_rec_starttime(void);

/*****************************************************************
 *
 *  Function: set_rec_starttime
 *
 *  Description: 设置记录模式的开始时间。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void set_rec_starttime(void);

/*****************************************************************
 *
 *  Function: get_nav_starttime
 *
 *  Description: 获取导航模式的开始时间。
 *
 *  Parameters: None
 *
 *  Return:
 *      - time_t: 导航模式的开始时间。
 *
 *****************************************************************/
time_t get_nav_starttime(void);

/*****************************************************************
 *
 *  Function: set_nav_starttime
 *
 *  Description: 设置导航模式的开始时间。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void set_nav_starttime(void);

/*****************************************************************
 *
 *  Function: enlarge_event_callback
 *
 *  Description: 地图放大事件的回调函数。
 *
 *  Parameters:
 *      - e: LVGL事件结构体指针。
 *
 *  Return: None
 *
 *****************************************************************/
void enlarge_event_callback(lv_event_t *e);

/*****************************************************************
 *
 *  Function: reduce_event_callback
 *
 *  Description: 地图缩小事件的回调函数。
 *
 *  Parameters:
 *      - e: LVGL事件结构体指针。
 *
 *  Return: None
 *
 *****************************************************************/
void reduce_event_callback(lv_event_t *e);

/*****************************************************************
 *
 *  Function: set_map_mode
 *
 *  Description: 设置地图模式。
 *
 *  Parameters:
 *      - mode: 要设置的地图模式。
 *
 *  Return: None
 *
 *****************************************************************/
void set_map_mode(uint8_t mode);

/*****************************************************************
 *
 *  Function: get_map_mode
 *
 *  Description: 获取当前地图模式。
 *
 *  Parameters: None
 *
 *  Return:
 *      - uint8_t: 当前地图模式。
 *
 *****************************************************************/
uint8_t get_map_mode(void);

double slope_to_angle_road_pos(int x0, int y0, int x1, int y1);

void find_symmetric_point(gfx_point_t center, gfx_point_t endpoint, gfx_point_t *result);

void get_real_points(lv_point_t point_down0, lv_point_t point_up0, lv_point_t* point_down1, lv_point_t* point_up1, double map_angle);

#ifdef __cplusplus
}
#endif

#endif