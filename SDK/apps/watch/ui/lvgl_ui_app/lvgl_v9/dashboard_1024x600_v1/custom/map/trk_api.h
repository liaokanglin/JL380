/**
 * @file trk_api.h
 * @brief 此头文件定义了获取轨迹相关的接口，包括获取轨迹边界、连续获取经纬度、
 *        创建并写入轨迹到 GPX 文件、解析 GPX 文件等功能的函数声明。
 *
 * @author
 * @copyright
 */

#ifndef __TRK_API_H__
#define __TRK_API_H__

#ifdef __cplusplus
extern "C" {
#endif

/*--------------------------------------------------------------------
                            INCLUDES
--------------------------------------------------------------------*/
#include <stdint.h>
#include <stdbool.h>
#include "utl_geo.h"
#include "algo_trackjudge.h"  // 新增，因为使用了 OfftrackDetailStr 结构体

/*--------------------------------------------------------------------
                            LITERAL CONSTANTS
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                                TYPES
--------------------------------------------------------------------*/
/**
 * @brief 轨迹位置结构体，用于存储经纬度信息。
 */
typedef struct {
    int32_t lat;  /**< 纬度 */
    int32_t lon;  /**< 经度 */
} trk_pos_t;

/*--------------------------------------------------------------------
                           MEMORY CONSTANTS
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                                MACROS
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                             PROCEDURES
--------------------------------------------------------------------*/

/*****************************************************************
 *
 *  Function: trk_get_border
 *
 *  Description: 获取轨迹的边界，即最小和最大的经纬度。
 *
 *  Parameters:
 *      - min_lon: 指向用于存储最小经度的变量的指针。
 *      - min_lat: 指向用于存储最小纬度的变量的指针。
 *      - max_lon: 指向用于存储最大经度的变量的指针。
 *      - max_lat: 指向用于存储最大纬度的变量的指针。
 *
 *  Return:
 *      - true: 成功获取轨迹边界。
 *      - false: 获取轨迹边界失败。
 *
 *****************************************************************/
bool trk_get_border(double* min_lon, double* min_lat, double* max_lon, double* max_lat);

/*****************************************************************
 *
 *  Function: trk_get_coordinate
 *
 *  Description: 连续获取经纬度，用于导航模式时从解析的 GPX 文件中提取相关经纬度。
 *
 *  Parameters:
 *      - lon: 指向用于存储经度的变量的指针。
 *      - lat: 指向用于存储纬度的变量的指针。
 *
 *  Return:
 *      - true: 成功获取经纬度。
 *      - false: 获取经纬度失败。
 *
 *****************************************************************/
bool trk_get_coordinate(double* lon, double* lat);

/*****************************************************************
 *
 *  Function: trk_write
 *
 *  Description: 创建并将轨迹数据写入 GPX 文件。
 *
 *  Parameters:
 *      - pname: GPX 文件的名称。
 *      - ptrk: 轨迹数组，存储轨迹的经纬度信息。
 *      - len: 轨迹的数量。
 *
 *  Return:
 *      - true: 成功写入 GPX 文件。
 *      - false: 写入 GPX 文件失败。
 *
 *****************************************************************/
bool trk_write(const char *pname, trk_pos_t *ptrk, uint32_t len);

/*****************************************************************
 *
 *  Function: rec_get_coord
 *
 *  Description: 从轨迹数组 trk_idx 中提取经纬度，用于记录或返航模式。
 *
 *  Parameters:
 *      - lon: 指向用于存储经度的变量的指针。
 *      - lat: 指向用于存储纬度的变量的指针。
 *
 *  Return:
 *      - true: 成功提取经纬度。
 *      - false: 提取经纬度失败。
 *
 *****************************************************************/
bool rec_get_coord(double* lon, double* lat);

/*****************************************************************
 *
 *  Function: trk_parse
 *
 *  Description: 解析 GPX 文件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void trk_parse(void);

/*****************************************************************
 *
 *  Function: trk_close
 *
 *  Description: 关闭解析 GPX 文件的操作。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void trk_close(void);

/*****************************************************************
 *
 *  Function: trk_get_trk_array
 *
 *  Description: 根据解析出的轨迹点数，将解析文件得到的经纬度数据存入数组。
 *
 *  Parameters:
 *      - trk_pointnum: 解析出的轨迹点数。
 *
 *  Return:
 *      - 存储经纬度数据的数组指针，若内存分配失败则返回 NULL。
 *
 *****************************************************************/
int32_t *trk_get_trk_array(int trk_pointnum);

/*****************************************************************
 *
 *  Function: slope_to_angle
 *
 *  Description: 根据两个经纬度坐标计算倾斜角度。
 *
 *  Parameters:
 *      - coord_1: 第一个经纬度坐标。
 *      - coord_2: 第二个经纬度坐标。
 *
 *  Return:
 *      - 计算得到的倾斜角度。
 *
 *****************************************************************/
double slope_to_angle(utl_geo_coord_t coord_1, utl_geo_coord_t coord_2);

/*****************************************************************
 *
 *  Function: map_nav_angle
 *
 *  Description: 根据轨迹点数组和当前经纬度坐标，计算地图的导航倾斜角度。
 *
 *  Parameters:
 *      - track_points: 轨迹点数组，存储轨迹的经纬度信息。
 *      - cur_coord: 当前的经纬度坐标。
 *
 *  Return:
 *      - 计算得到的地图导航倾斜角度。
 *
 *****************************************************************/
double map_nav_angle(int32_t* track_points, utl_geo_coord_t cur_coord);

/*****************************************************************
 *
 *  Function: map_nav_offest
 *
 *  Description: 根据轨迹点数组和当前经纬度坐标，判断当前导航是否偏航，并返回偏移距离。
 *
 *  Parameters:
 *      - track_points: 轨迹点数组，存储轨迹的经纬度信息。
 *      - cur_coord: 当前的经纬度坐标。
 *
 *  Return:
 *      - 当前位置离最近轨迹点的偏移距离。
 *
 *****************************************************************/
int map_nav_offest(int32_t* track_points, utl_geo_coord_t cur_coord);

/*****************************************************************
 *
 *  Function: navi_trackjudge
 *
 *  Description: 判断当前位置是否偏移轨迹，计算当前位置到轨迹的最近距离，
 *               并记录偏移信息到全局变量 navi_offtrackdata 中。
 *
 *  Parameters:
 *      - lonx: 当前经度（统一用5位处理）。
 *      - laty: 当前纬度（统一用5位处理）。
 *      - trackpoints: 轨迹数组。
 *      - track_points: 轨迹点数。
 *
 *  Return:
 *      - 当前位置到轨迹的最近距离，如果为 0 表示未偏离轨迹。
 *
 *****************************************************************/
extern OfftrackDetailStr navi_offtrackdata;
int navi_trackjudge(int32_t lonx, int32_t laty, int32_t trackpoints[], int track_points);

/*****************************************************************
 *
 *  Function: get_tmp_record_num
 *
 *  Description: 获取临时文件保存了多少点
 *
 *  Parameters: 无
 *
 *  Return: 临时文件保存的点数
 *
 *****************************************************************/
int get_tmp_record_num();

/*****************************************************************
*
*	Function: get_tmp_record_num
*
*	Description: 获取轨迹文件有多少点
*
*	Parameters: 无
*	Return: 轨迹文件的点数
*
*****************************************************************/
int get_tmp_trk_num();



/*****************************************************************
 *
 *  Function: set_record_trk_filename
 *
 *  Description: 设置要保存的轨迹文件名 绝对路径
 *
 *  Parameters: 轨迹文件名指针trk_name
 *
 *  Return: void
 *
 *****************************************************************/
void set_record_trk_filename(char* trk_name);

/*****************************************************************
 *
 *  Function: set_read_trk_filename
 *
 *  Description: 设置要读取的轨迹文件名 绝对路径
 *
 *  Parameters: 轨迹文件名指针trk_name
 *
 *  Return: void
 *
 *****************************************************************/
void set_read_trk_filename(char* trk_name);

/*****************************************************************
 *
 *  Function: get_gpx_name
 *
 *  Description: 获取要保存的GPX文件名
 *
 *  Parameters: 无
 *
 *  Return: 要保存的GPX文件名指针
 *
 *****************************************************************/
char *get_gpx_name();

/*****************************************************************
 *
 *  Function: trk_get_coordinate_new
 *
 *  Description: 获取轨迹文件中的轨迹
 *
 *  Parameters: 经度指针lon，纬度指针lat
 *
 *  Return: 成功返回true，失败返回false
 *
 *****************************************************************/
bool trk_get_coordinate_new(double* lon, double* lat);

/*****************************************************************
 *
 *  Function: trk_get_rec_coordinate_new
 *
 *  Description: 获取保存到轨迹文件中的轨迹
 *
 *  Parameters: 经度指针lon，纬度指针lat
 *
 *  Return: 成功返回true，失败返回false
 *
 *****************************************************************/
bool trk_get_rec_coordinate_new(double* lon, double* lat);

/*****************************************************************
 *
 *  Function: trk_get_border_new
 *
 *  Description: 获取轨迹的边界
 *
 *  Parameters: 最小经度指针min_lon，最小纬度指针min_lat，最大经度指针max_lon，最大纬度指针max_lat
 *
 *  Return: 成功返回true，失败返回false
 *
 *****************************************************************/
bool trk_get_border_new(double* min_lon, double* min_lat, double* max_lon, double* max_lat);

/*****************************************************************
 *
 *  Function: trk_record_temp_new
 *
 *  Description: 保存记录的经纬度点到轨迹文件
 *
 *  Parameters: 当前经纬度位置ptrk
 *
 *  Return: 写入的点数
 *
 *****************************************************************/
int trk_record_temp_new(trk_pos_t ptrk);

/*****************************************************************
 *
 *  Function: record_get_coordinate_new
 *
 *  Description: 记录模式下tmp文件连续获取经纬度
 *
 *  Parameters: 纬度指针lon，经度指针lat
 *
 *  Return: 成功返回true，失败返回false
 *
 *****************************************************************/
bool record_get_coordinate_new(double* lon, double* lat);

#ifdef __cplusplus
}
#endif

#endif /* __TRK_API_H__ */
