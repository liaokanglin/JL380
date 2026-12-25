/**
 * @file utl_geo.h
 * @brief 该头文件定义了地理坐标处理相关的类型和函数，用于实现地理坐标转换、距离计算等功能。
 *
 * @author
 * @copyright
 */

#ifndef __UTL_GEO_H__
#define __UTL_GEO_H__

#ifdef __cplusplus
extern "C" {
#endif

/*--------------------------------------------------------------------
 *                            INCLUDES
 *--------------------------------------------------------------------*/
#include <stdint.h>

/*--------------------------------------------------------------------
 *                      LITERAL CONSTANTS
 *--------------------------------------------------------------------*/
// 目前暂无常量定义

/*--------------------------------------------------------------------
 *                             TYPES
 *--------------------------------------------------------------------*/
/**
 * @brief 表示地理坐标，包含经度和纬度。
 */
typedef struct {
    double longitude;  /**< 经度 */
    double latitude;   /**< 纬度 */
} utl_geo_coord_t;

/**
 * @brief 表示二维平面上的点，包含 x 和 y 坐标。
 */
typedef struct {
    int x;  /**< x 坐标 */
    int y;  /**< y 坐标 */
} utl_geo_point_t;

/**
 * @brief 表示地图瓦片，包含 x、y 和 z 坐标。
 */
typedef struct {
    int x;  /**< 瓦片的 x 坐标 */
    int y;  /**< 瓦片的 y 坐标 */
    int z;  /**< 瓦片的层级 */
} utl_geo_tile_t;

/*--------------------------------------------------------------------
 *                      MEMORY CONSTANTS
 *--------------------------------------------------------------------*/
// 目前暂无内存相关常量定义

/*--------------------------------------------------------------------
 *                          MACROS
 *--------------------------------------------------------------------*/
// 目前暂无宏定义

/*--------------------------------------------------------------------
 *                        PROCEDURES
 *--------------------------------------------------------------------*/
/*****************************************************************
 *
 *  Function: utl_geo_wgs2gcj
 *
 *  Description: 将 WGS84 坐标转换为 GCJ02 坐标。
 *
 *  Parameters:
 *      - in: 输入的 WGS84 坐标指针。
 *      - out: 输出的 GCJ02 坐标指针。
 *
 *  Return: None
 *
 *****************************************************************/
void utl_geo_wgs2gcj(utl_geo_coord_t* in, utl_geo_coord_t* out);

/*****************************************************************
 *
 *  Function: utl_geo_gcj2wgs
 *
 *  Description: 将 GCJ02 坐标转换为 WGS84 坐标。
 *
 *  Parameters:
 *      - in: 输入的 GCJ02 坐标指针。
 *      - out: 输出的 WGS84 坐标指针。
 *
 *  Return: None
 *
 *****************************************************************/
void utl_geo_gcj2wgs(utl_geo_coord_t* in, utl_geo_coord_t* out);

/*****************************************************************
 *
 *  Function: utl_geo_wgs84totile
 *
 *  Description: 将 WGS84 坐标转换为地图瓦片坐标。
 *
 *  Parameters:
 *      - coordinate: 输入的 WGS84 坐标指针。
 *      - tile: 输出的地图瓦片坐标指针。
 *
 *  Return: None
 *
 *****************************************************************/
void utl_geo_wgs84totile(utl_geo_coord_t* coordinate, utl_geo_tile_t* tile);

/*****************************************************************
 *
 *  Function: utl_geo_tiletowgs84
 *
 *  Description: 将地图瓦片坐标转换为 WGS84 坐标。
 *
 *  Parameters:
 *      - tile: 输入的地图瓦片坐标指针。
 *      - coordinate: 输出的 WGS84 坐标指针。
 *
 *  Return: None
 *
 *****************************************************************/
void utl_geo_tiletowgs84(utl_geo_tile_t* tile, utl_geo_coord_t* coordinate);

/*****************************************************************
 *
 *  Function: utl_geo_get_distance_by_lat
 *
 *  Description: 根据纬度计算两点间的距离。
 *
 *  Parameters:
 *      - lat1: 第一个点的纬度。
 *      - lat2: 第二个点的纬度。
 *
 *  Return:
 *      - double: 两点间的距离。
 *
 *****************************************************************/
double utl_geo_get_distance_by_lat(double lat1, double lat2);

/*****************************************************************
 *
 *  Function: utl_geo_get_distance_by_lon
 *
 *  Description: 根据经度计算两点间的距离。
 *
 *  Parameters:
 *      - lon1: 第一个点的经度。
 *      - lon2: 第二个点的经度。
 *
 *  Return:
 *      - double: 两点间的距离。
 *
 *****************************************************************/
double utl_geo_get_distance_by_lon(double lon1, double lon2);

/*****************************************************************
 *
 *  Function: utl_geo_get_latitude_by_dist
 *
 *  Description: 根据距离和给定位置计算纬度。
 *
 *  Parameters:
 *      - dist: 距离。
 *      - pos: 给定的位置坐标。
 *
 *  Return:
 *      - double: 计算得到的纬度。
 *
 *****************************************************************/
double utl_geo_get_latitude_by_dist(double dist, utl_geo_coord_t pos);

/*****************************************************************
 *
 *  Function: utl_geo_get_longitude_by_dist
 *
 *  Description: 根据距离和给定位置计算经度。
 *
 *  Parameters:
 *      - dist: 距离。
 *      - pos: 给定的位置坐标。
 *
 *  Return:
 *      - double: 计算得到的经度。
 *
 *****************************************************************/
double utl_geo_get_longitude_by_dist(double dist, utl_geo_coord_t pos);

/*****************************************************************
 *
 *  Function: utl_geo_get_calc_distance
 *
 *  Description: 计算两个地理坐标之间的距离。
 *
 *  Parameters:
 *      - pos1: 第一个地理坐标。
 *      - pos2: 第二个地理坐标。
 *
 *  Return:
 *      - double: 两个坐标之间的距离。
 *
 *****************************************************************/
double utl_geo_get_calc_distance(utl_geo_coord_t pos1, utl_geo_coord_t pos2);

#ifdef __cplusplus
}
#endif

#endif /* __UTL_GEO_H__ */
