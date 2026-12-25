/**
 * @file algo_trackjudge.h
 * @brief 此头文件定义了轨迹判断相关的常量、结构体及函数，用于实现轨迹偏离判断、角度计算等功能。
 *
 * @author
 * @copyright
 */

#ifndef ALGO_TRACKJUDGE_H
#define ALGO_TRACKJUDGE_H

/*--------------------------------------------------------------------
 *                            INCLUDES
 *--------------------------------------------------------------------*/
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <stdint.h>

/*--------------------------------------------------------------------
 *                      LITERAL CONSTANTS
 *--------------------------------------------------------------------*/
/** 地球半径，单位为米 */
#define R_EARTH 6371004
/** 圆周率 */
#define PI 3.14159265358979323846
/** 轨迹偏离的距离阈值 */
#define THREHOLD_TRACK 30

/*--------------------------------------------------------------------
 *                             TYPES
 *--------------------------------------------------------------------*/
/**
 * @brief 记录偏离轨迹的详细信息。
 */
typedef struct {
    uint8_t WhetherinTrack;  /**< 是否在轨迹上：在轨迹上为 1；不在为 0 */
    uint16_t DirectionAngle; /**< 偏离轨迹时的角度，顺时针方向 */
    uint32_t NearestDistance; /**< 偏离轨迹时离轨迹最近距离 */
} OfftrackDetailStr;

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
 *  Function: findtrackindex
 *
 *  Description: 查找目标位置在轨迹点数组中的最近轨迹点索引。
 *
 *  Parameters:
 *      - trackpoints: 轨迹点数组，每个轨迹点包含经度和纬度信息。
 *      - trackpointnum: 轨迹点的数量。
 *      - lonx: 目标位置的经度。
 *      - laty: 目标位置的纬度。
 *
 *  Return:
 *      - int: 最近轨迹点的索引，若未找到则返回 -1。
 *
 *****************************************************************/
int findtrackindex(int32_t trackpoints[], int trackpointnum, float lonx, float laty);

/*****************************************************************
 *
 *  Function: getangle
 *
 *  Description: 计算两点之间的角度。
 *
 *  Parameters:
 *      - LonA: 点 A 的经度。
 *      - LatA: 点 A 的纬度。
 *      - LonB: 点 B 的经度。
 *      - LatB: 点 B 的纬度。
 *
 *  Return:
 *      - float: 两点之间的角度。
 *
 *****************************************************************/
float getangle(int32_t LonA, int32_t LatA, int32_t LonB, int32_t LatB);

/*****************************************************************
 *
 *  Function: trackjudge
 *
 *  Description: 判断目标位置是否偏离轨迹。
 *
 *  Parameters:
 *      - trackpoints: 轨迹点数组，每个轨迹点包含经度和纬度信息。
 *      - trackpointnum: 轨迹点的数量。
 *      - lonx: 目标位置的经度。
 *      - laty: 目标位置的纬度。
 *
 *  Return:
 *      - int: 若在轨迹上返回 1，不在轨迹上返回 0。
 *
 *****************************************************************/
int trackjudge(int32_t trackpoints[], int trackpointnum, float lonx, float laty);

/*****************************************************************
 *
 *  Function: set_limit_distanse
 *
 *  Description: 设置轨迹偏离的极限偏移距离。
 *
 *  Parameters:
 *      - dis: 要设置的极限偏移距离。
 *
 *  Return: None
 *
 *****************************************************************/
void set_limit_distanse(int dis);

/*****************************************************************
 *
 *  Function: get_limit_distanse
 *
 *  Description: 获取轨迹偏离的极限偏移距离。
 *
 *  Return:
 *      - int: 当前设置的极限偏移距离。
 *
 *****************************************************************/
int get_limit_distanse(void);

/*****************************************************************
 *
 *  Function: get_DirectionAngle
 *
 *  Description: 计算目标位置偏离轨迹的角度。
 *
 *  Parameters:
 *      - trackpoints: 轨迹点数组，每个轨迹点包含经度和纬度信息。
 *      - trackpointnum: 轨迹点的数量。
 *      - lonx: 目标位置的经度。
 *      - laty: 目标位置的纬度。
 *
 *  Return:
 *      - float: 目标位置偏离轨迹的角度。
 *
 *****************************************************************/
float get_DirectionAngle(int32_t trackpoints[], int trackpointnum, float lonx, float laty);

/*****************************************************************
 *
 *  Function: get_DirectionAngle
 *
 *  Description: 计算目标位置偏离轨迹的角度。
 *
 *  Parameters:
 *      - trackdistance    路径总距离（单位：米），表示规划路径的全长
 *      - lonx             当前GPS经度（原始值，未修正）
 *      - laty             当前GPS纬度（原始值，未修正）
 *      - liv_trackjudge   偏航判断标志（0：未偏航，非0：已偏航）
 *
 *  Return:
 *      - float           返回导航剩余距离（单位：米）；
 *                           导航未激活时返回0；偏航/非偏航状态返回对应计算值
 *
 * */
float get_navi_remaindistance(float trackdistance, float lonx, float laty, int liv_trackjudge);

float GpsDistance5Bit(int32_t LonA, int32_t LatA, int32_t LonB, int32_t LatB);

#endif
