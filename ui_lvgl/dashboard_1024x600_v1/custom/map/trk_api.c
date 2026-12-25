/**
 * @file trk_api.c
 * @brief 该文件实现了轨迹相关的接口函数，涵盖轨迹解析、获取轨迹边界、读写轨迹文件、
 *        计算倾斜角度、判断偏航等一系列功能。
 *
 * @author
 * @copyright 2023 by
 */

/*--------------------------------------------------------------------
                            INCLUDES
--------------------------------------------------------------------*/
#include "system/includes.h"
#include "xml_lib.h"
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include <sys/stat.h>
//#include <libc/libc_stat.h>
#include "utl_geo.h"
#include "algo_trackjudge.h"
#include "mlp_tree.h"
#include "mlpfile.h"
#include "trk_api.h"
#include "gfx_pub.h"
//#include "map_port.h"
#include "yzl_file.h"

/* yzl_file.h 已提供 O_RDONLY / SEEK_SET 等宏，此处不再重复定义 */



#define map_malloc      malloc
#define map_free        free

#define PI   3.14159265358979323846

#define PERIOD_POINT_NUMS 100  // 每次读100个数据出来【50个轨迹点】
#define PI_F 3.1415926
#define LIMIT_20_MILE 20
#define LIMIT_30_MILE 30

/*--------------------------------------------------------------------
                            LITERAL CONSTANTS
--------------------------------------------------------------------*/
#define TRK_DEBUG_SUPPORT   1

#ifdef CONFIG_MASS_STORAGE_DISK_NAME
#define INPUTREC_DEFAULT_FILE_PATH "/" CONFIG_MASS_STORAGE_DISK_NAME ":/track/"
#else
#define INPUTREC_DEFAULT_FILE_PATH "/SD:/track/"
#endif

#ifdef CONFIG_MASS_STORAGE_DISK_NAME
#define TMP_FILE_NAME "/" CONFIG_MASS_STORAGE_DISK_NAME ":/MAP/track/data.tmp"
#else
#define TMP_FILE_NAME "/MAP/track/data.tmp"
#endif

#ifndef int32
typedef signed int int32;
#endif

/*--------------------------------------------------------------------
                                TYPES
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                           MEMORY CONSTANTS
--------------------------------------------------------------------*/
// tmp文件的句柄
static file_t tmp_file;

// tmp文件的句柄
static file_t m_file;


//遍历过后的最短距离
double shortest_distance = R_EARTH;
//轨迹文件是否正在读取，如果是，则先不写入
int isRead_flag = 0;
//当前要存储的轨迹文件名
static char cur_trk_filename[52] = {0};
//当前要读取的轨迹文件名
static char cur_tmp_filename[52] = {0};
// 读取轨迹点数量
static int trk_read_num = 0;
// 全局当前坐标
extern utl_geo_coord_t m_cur_coord;
// 轨迹点数量
extern uint16_t num_of_tra;
// 经纬度缓冲区
int32_t *lat_lon_buf_yt = NULL;
// 读取点数量
int read_num = 0;
// 轨迹文件中轨迹点的数量
int file_point_num = 0;
// 记录轨迹的文件保存了多少个点
int gpx_record_num = 0;

/*--------------------------------------------------------------------
                                MACROS
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                             PROCEDURES
--------------------------------------------------------------------*/

/*****************************************************************
 *
 *  Function: trk_parse
 *
 *  Description: 解析轨迹文件，打开临时文件用于存储解析出来的经纬度，
 *               并调用 xml_lib_parse 进行解析。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void trk_parse(void)
{
    // 打开tmp文件，用于存储解析出来的经纬度
    m_file = map_yzl_open(TMP_FILE_NAME, O_RDWR | O_CREAT);
    if (MAP_YZL_FH_INVALID(m_file)) {
        printf("trk::could not open temp file\n");
        return;
    }

    // 如果创建文件无法清空文件，则还需要先清一下

    // 开始解析
    if (!xml_lib_parse(m_file)) {
        printf("trk::could not parse document\n");
        map_yzl_close(m_file);
        m_file = 0;
        return;
    }
}

/*****************************************************************
 *
 *  Function: trk_get_border
 *
 *  Description: 从临时文件中读取经纬度数据，计算并返回轨迹的最小和最大经纬度。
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
bool trk_get_border(double* min_lon, double* min_lat, double* max_lon, double* max_lat)
{
    double lat, lon;
    int32_t buffer[2];
    *min_lat = 90;
    *max_lat = -90;
    *min_lon = 180;
    *max_lon = -180;

    m_file = map_yzl_open(TMP_FILE_NAME, O_RDONLY);

    if (MAP_YZL_FH_INVALID(m_file)) {
        return false;
    }
    while (map_yzl_read(m_file, buffer, sizeof(buffer))) {
        lon = (double)buffer[0] / 1000000;
        lat = (double)buffer[1] / 1000000;
        // dbg_printf("read: %f, %f\r\n", lon, lat);

        if (*min_lat > lat) {
            *min_lat = lat;
        }
        if (*max_lat < lat) {
            *max_lat = lat;
        }
        if (*min_lon > lon) {
            *min_lon = lon;
        }
        if (*max_lon < lon) {
            *max_lon = lon;
        }
    }
    map_yzl_lseek(m_file, 0, SEEK_SET);

    printf("trk: border %f,%f,%f,%f\r\n", *min_lon, *min_lat, *max_lon, *max_lat);
    return true;
}

/*****************************************************************
 *
 *  Function: trk_get_coordinate
 *
 *  Description: 连续获取经纬度，用于导航模式，从文件中解析数据。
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
bool trk_get_coordinate(double* lon, double* lat)
{
    int32_t buffer[2];
    if (MAP_YZL_FH_INVALID(m_file)) {
        printf("**m_filefilep = NULL \n");
        return false;
    }
    if (map_yzl_read(m_file, buffer, sizeof(buffer))) {
        // printf("**xml_lib_fread_success ! \n");
        *lon = (double)buffer[0] / 1000000;
        *lat = (double)buffer[1] / 1000000;
        // 用于打印从GPX轨迹文件中解析出来的经纬度点
        // printf("read:lon = %.06f,lat = %.06f \n",*lon,*lat);
        return true;
    } else {
        printf("**lseek !\n");
        map_yzl_lseek(m_file, 0, SEEK_SET);
        return false;
    }
}

/*****************************************************************
 *
 *  Function: trk_close
 *
 *  Description: 关闭临时文件。
 *
 *  Parameters: None
 *
 *  Return: None
 *
 *****************************************************************/
void trk_close(void)
{
    printf("H_trk_close \n");
    if (!MAP_YZL_FH_INVALID(m_file)) {
        map_yzl_lseek(m_file, 0, SEEK_SET);
        int close_ret = map_yzl_close(m_file);
        printf("JJJ_the_close_ret = %d \n", close_ret);
        m_file = 0;
    }
    if (!MAP_YZL_FH_INVALID(tmp_file)) {
        map_yzl_lseek(tmp_file, 0, SEEK_SET);
        int close_ret = map_yzl_close(tmp_file);
        printf("JJJ_the_close_ret = %d \n", close_ret);
        tmp_file = 0;
    }
}

/*****************************************************************
 *
 *  Function: trk_write
 *
 *  Description: 创建一个GPX文件，并将轨迹数据写入该文件。
 *
 *  Parameters:
 *      - pname: 文件名。
 *      - ptrk: 轨迹数组。
 *      - len: 轨迹数量。
 *
 *  Return:
 *      - true: 写入成功。
 *      - false: 写入失败。
 *
 *****************************************************************/
bool trk_write(const char *pname, trk_pos_t *ptrk, uint32_t len)
{
    char buffer[128];
    file_t file;
    uint32_t i;
    const char *pstr;
    char *pdata;
    if (len <= 2) {
        printf("track:: too few points!\n");
        return false;
    }

    snprintf(buffer, 128, "%s", pname);
    printf("***JJJJJ_the_buffer = %s \n", buffer);

    // 创建一个GPX文件，并且以可读可写方式打开
    file = map_yzl_open(buffer, O_RDWR | O_CREAT);
    if (file < 0) {
        printf("track:: write file failed!\n");
        return false;
    }
    printf("*djoasjdioc \n");
    pdata = (char *)map_malloc(256);
    if (pdata == NULL) {
        map_yzl_close(file);
        printf("track:: malloc buffer failed!\n");
        return false;
    }
    pstr = "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n";
    map_yzl_write(file, pstr, strlen(pstr));
    pstr = "<gpx xmlns=\"http://www.topografix.com/GPX/1/1\">\r\n";
    map_yzl_write(file, pstr, strlen(pstr));
    pstr = "  <trk xmlns=\"\">\r\n";
    map_yzl_write(file, pstr, strlen(pstr));
    snprintf(pdata, 256, "    <name>trk_%s</name>\r\n", pname);
    map_yzl_write(file, pdata, strlen(pdata));
    pstr = "    <trkseg>\r\n";
    map_yzl_write(file, pstr, strlen(pstr));
    for (i = 0; i < len; i++) {
        snprintf(pdata, 256, "      <trkpt lat=\"%f\" lon=\"%f\"/>\r\n", (float)ptrk[i].lat / 1000000, (float)ptrk[i].lon / 1000000);
        map_yzl_write(file, pdata, strlen(pdata));
        printf("*IOJHOIAHUI \n");
    }
    pstr = "    </trkseg>\r\n";
    map_yzl_write(file, pstr, strlen(pstr));
    pstr = "  </trk>\r\n";
    map_yzl_write(file, pstr, strlen(pstr));
    pstr = "</gpx>\r\n";
    map_yzl_write(file, pstr, strlen(pstr));
    map_free(pdata);
    map_yzl_close(file);
    printf("trk_write:finished \n");
    return true;
}

// 轨迹数组
extern trk_pos_t *ptrk;
// 轨迹数（记录轨迹后+1）
extern uint16_t  trk_idx;
// 轨迹总数（记录轨迹后+1）
extern uint16_t  trk_rec_idx;
// 已画轨迹数（切换模式时注意清0）
extern uint16_t  trk_draw_idx;

extern utl_geo_coord_t m_draw_coord;

// ************* 解析出来的轨迹点数(在库里面，要保留) **************************

/*****************************************************************
 *
 *  Function: slope_to_angle
 *
 *  Description: 根据两个经纬度坐标计算倾斜角度。
 *
 *  Parameters:
 *      - coord_1: 上一个经纬度坐标。
 *      - coord_2: 当前经纬度坐标。
 *
 *  Return:
 *      - 计算得到的倾斜角度。
 *
 *****************************************************************/
double slope_to_angle(utl_geo_coord_t coord_1, utl_geo_coord_t coord_2)
{
    // rt_kprintf("slope_to_angle \n");
    // 定义2个坐标
    gfx_point_t pos_1 = {0};
    gfx_point_t pos_2 = {0};

    // 通过经纬度获取到当前位置
    map_coord_get_pos(coord_1, &pos_1);
    map_coord_get_pos(coord_2, &pos_2);

    pos_1.y = gfx_hght - pos_1.y;
    pos_2.y = gfx_hght - pos_2.y;

    // rt_kprintf("Pos1:x = %d ,y = %d \n", pos_1.x, pos_1.y);
    // rt_kprintf("Pos2:x = %d ,y = %d \n", pos_2.x, pos_2.y);
#if 0
    // 计算斜率
    double slope = (double)(pos_2.y - pos_1.y) / (double)(pos_2.x - pos_1.x);
    rt_kprintf("Slope:x = %.02f \n", slope);

    // 计算倾斜角度
    double angle = atan(slope) * (180.0 / PI);
    rt_kprintf("Angle:x = %.02f \n", angle);
#else

    //计算倾斜角度
    double angle = atan2((double)(pos_2.y - pos_1.y), (double)(pos_2.x - pos_1.x)) * (180.0 / PI_F);
    // rt_kprintf("Angle:x = %.02f \n", angle);

#endif

    return angle;
}

int32_t *track_array = NULL;
int32_t *trk_get_trk_array(int trk_pointnum);

static int test_one_time = 0;

int track_offset_flag = 0;
double map_angle_close = 0;

double get_map_angle(void)
{
    // return 0;
    // printf("get_map_angle=>track_offset_flag=%d \n",track_offset_flag);

    // printf("get_map_angle_close=>return:%f \n",map_angle_close);
    return map_angle_close;

}

/*****************************************************************
*
*	Function: toRadians
*
*	Description: 将角度转换为弧度
*
*	Parameters: 角度值degree
*	Return: 弧度值
*
*****************************************************************/
double toRadians(double degree)
{
    return degree * PI_F / 180.0;
}

/*****************************************************************
*
*	Function: haversineDistance
*
*	Description: 计算两点间的距离
*
*	Parameters: 第一个点的经纬度p1，第二个点的经纬度p2
*	Return: 两点间的距离
*
*****************************************************************/
// Haversine 公式计算两点间的球面距离
double haversineDistance(utl_geo_coord_t p1, utl_geo_coord_t p2)
{
    // 将经纬度转换为弧度
    double lat1 = toRadians(p1.latitude);
    double lon1 = toRadians(p1.longitude);
    double lat2 = toRadians(p2.latitude);
    double lon2 = toRadians(p2.longitude);

    // 计算经纬度差值
    double dLat = lat2 - lat1;
    double dLon = lon2 - lon1;

    // Haversine 公式的核心计算部分
    double a = sin(dLat / 2) * sin(dLat / 2) +
               cos(lat1) * cos(lat2) *
               sin(dLon / 2) * sin(dLon / 2);
    double c = 2 * atan2(sqrt(a), sqrt(1 - a));

    // 返回两点间的球面距离
    return R_EARTH * c;
}

/*****************************************************************
*
*	Function: isWithinRange
*
*	Description: 检查给定的经纬度是否在指定的范围内
*
*	Parameters: 待检查的点point，最小坐标minCoord，最大坐标maxCoord
*	Return: 如果在范围内返回true，否则返回false
*
*****************************************************************/
bool isWithinRange(utl_geo_coord_t point, utl_geo_coord_t minCoord, utl_geo_coord_t maxCoord)
{
    // rt_kprintf("point:longitude=%f,latitude=%f \n", point.longitude, point.latitude);
    // rt_kprintf("minCoord:longitude=%f,latitude=%f \n", minCoord.longitude, minCoord.latitude);
    // rt_kprintf("maxCoord:longitude=%f,latitude=%f \n", maxCoord.longitude, maxCoord.latitude);
    return (point.longitude >= minCoord.longitude && point.longitude <= maxCoord.longitude &&
            point.latitude >= minCoord.latitude && point.latitude <= maxCoord.latitude);
}

#define EPSILON 1e-9  // 定义一个极小的误差范围
extern float GpsDistance5Bit(int32_t LonA, int32_t LatA, int32_t LonB, int32_t LatB);
/*****************************************************************
*
*	Function: GpsDistanceToSegment
*
*	Description: 计算点到线段的距离及交点坐标
*
*	Parameters: 点point，线段起点segStart，线段终点segEnd，距离指针distance，交点坐标指针intersection
*	Return: void
*
*****************************************************************/
void GpsDistanceToSegment(utl_geo_coord_t point, utl_geo_coord_t segStart, utl_geo_coord_t segEnd, double* distance, utl_geo_coord_t* intersection)
{
    if (distance == NULL || intersection == NULL) {
        printf("Error: distance or intersection pointer is NULL.\n");
        return;
    }

    // printf("Input point: (%f, %f)\n", point.latitude, point.longitude);
    // printf("Segment start: (%f, %f)\n", segStart.latitude, segStart.longitude);
    // printf("Segment end: (%f, %f)\n", segEnd.latitude, segEnd.longitude);

    // 计算线段两端点的距离
    // printf("Calling GpsDistance5Bit with:\n");
    // printf("  LonA = segStart.longitude * 100000 = %f * 100000 = %d\n", segStart.longitude, (int32_t)(segStart.longitude * 100000));
    // printf("  LatA = segStart.latitude * 100000 = %f * 100000 = %d\n", segStart.latitude, (int32_t)(segStart.latitude * 100000));
    // printf("  LonB = segEnd.longitude * 100000 = %f * 100000 = %d\n", segEnd.longitude, (int32_t)(segEnd.longitude * 100000));
    // printf("  LatB = segEnd.latitude * 100000 = %f * 100000 = %d\n", segEnd.latitude, (int32_t)(segEnd.latitude * 100000));

    double segLength = GpsDistance5Bit(
                           (int32_t)(segStart.longitude * 100000),
                           (int32_t)(segStart.latitude * 100000),
                           (int32_t)(segEnd.longitude * 100000),
                           (int32_t)(segEnd.latitude * 100000)
                       );
    // printf("Segment length: %f\n", segLength);

    // 检查线段是否为一个点
    if (segLength < 1e-6) {
        *distance = haversineDistance(point, segStart);
        *intersection = segStart;
        // rt_kprintf("Segment is a point. Distance: %f, Intersection: (%f, %f)\n", *distance, intersection->latitude, intersection->longitude);
        return;
    }

    // 计算向量 dot 积
    double dot1 = ((point.latitude - segStart.latitude) * (segEnd.latitude - segStart.latitude) * 10000000000) +
                  ((point.longitude - segStart.longitude) * (segEnd.longitude - segStart.longitude) * 10000000000);
    double t = dot1 / (segLength * segLength);
    // 将 t 限制在 [0, 1] 范围内
    t = fmax(0, fmin(1, t));
    // printf("Projection parameter t: %f,dot1=%f,segLength=%f \n", t,dot1,segLength);
    if ((fabs(t) < EPSILON) || (fabs(t - 1) < EPSILON)) {
        printf("YGYGUYu \n");
        *distance = -1;
        intersection->longitude = 200;
        intersection->latitude = 200;
        return ;
    }

    // 计算投影点的经纬度
    intersection->latitude = segStart.latitude + t * (segEnd.latitude - segStart.latitude);
    intersection->longitude = segStart.longitude + t * (segEnd.longitude - segStart.longitude);
    // printf("Projection point: (%f, %f)\n", intersection->latitude, intersection->longitude);

    // 计算点到投影点的距离
    *distance = haversineDistance(point, *intersection);
    // printf("Distance from point to projection: %f\n", *distance);

    // 确定线段的经纬度边界
    utl_geo_coord_t max_coord;
    utl_geo_coord_t min_coord;

    if (segStart.longitude > segEnd.longitude) {
        max_coord.longitude = segStart.longitude;
        min_coord.longitude = segEnd.longitude;
    } else {
        max_coord.longitude = segEnd.longitude;
        min_coord.longitude = segStart.longitude;
    }

    if (segStart.latitude > segEnd.latitude) {
        max_coord.latitude = segStart.latitude;
        min_coord.latitude = segEnd.latitude;
    } else {
        max_coord.latitude = segEnd.latitude;
        min_coord.latitude = segStart.latitude;
    }

    // printf("Segment longitude range: [%f, %f]\n", min_coord.longitude, max_coord.longitude);
    // printf("Segment latitude range: [%f, %f]\n", min_coord.latitude, max_coord.latitude);

    // 检查投影点是否在线段范围内
    if (!isWithinRange(*intersection, min_coord, max_coord)) {
        // printf("Projection point is out of segment range.\n");
        double distToStart = haversineDistance(point, segStart);
        double distToEnd = haversineDistance(point, segEnd);
        // printf("Distance to segment start: %f\n", distToStart);
        // printf("Distance to segment end: %f\n", distToEnd);
        if (distToStart < distToEnd) {
            *distance = distToStart;
            *intersection = segStart;
            // printf("Closer to segment start. New distance: %f, New intersection: (%f, %f)\n", *distance, intersection->latitude, intersection->longitude);
        } else {
            *distance = distToEnd;
            *intersection = segEnd;
            // printf("Closer to segment end. New distance: %f, New intersection: (%f, %f)\n", *distance, intersection->latitude, intersection->longitude);
        }
    } else {
        // 为了更准确判断投影点是否真的在线段上，这里增加一个向量方向判断
        utl_geo_coord_t vecSeg = {segEnd.latitude - segStart.latitude, segEnd.longitude - segStart.longitude};
        utl_geo_coord_t vecProj = {intersection->latitude - segStart.latitude, intersection->longitude - segStart.longitude};
        double dotSegProj = vecSeg.latitude * vecProj.latitude + vecSeg.longitude * vecProj.longitude;
        double dotProjSeg = vecProj.latitude * vecSeg.latitude + vecProj.longitude * vecSeg.longitude;
        if (dotSegProj < 0 || dotProjSeg < 0) {
            // printf("Projection point is not actually on the segment based on vector direction.\n");
            double distToStart = haversineDistance(point, segStart);
            double distToEnd = haversineDistance(point, segEnd);
            if (distToStart < distToEnd) {
                *distance = distToStart;
                *intersection = segStart;
                // printf("Closer to segment start. New distance: %f, New intersection: (%f, %f)\n", *distance, intersection->latitude, intersection->longitude);
            } else {
                *distance = distToEnd;
                *intersection = segEnd;
                // printf("Closer to segment end. New distance: %f, New intersection: (%f, %f)\n", *distance, intersection->latitude, intersection->longitude);
            }
        } else {
            // printf("Projection point is within segment range.\n");
        }
    }

    // rt_kprintf("Final Distance: %f, Final Intersection: (%f, %f)\n", *distance, intersection->latitude, intersection->longitude);
}
extern int nav_trk_buffer_num;
double map_trk_offset_new(int32_t* track_points, double* angle_close, double* angle_far, utl_geo_coord_t* cur_coord)
{
    // printf("map_trk_offset_new \n");

    if (NULL == track_points) {
        return -1;
    }


    int trk_num = PERIOD_POINT_NUMS / 2;
    utl_geo_coord_t cur_coord_tmp = {0};

    //如果路线文件中的轨迹点数小于一次性读出来的数据
    if (trk_num > file_point_num) {
        trk_num = file_point_num;
    }

    trk_num = nav_trk_buffer_num / 2;

    cur_coord_tmp = *cur_coord;

    //获取当前经纬度最近的轨迹点
    int32_t lonx = (int32_t)(cur_coord_tmp.longitude * 1000000);
    int32_t laty = (int32_t)(cur_coord_tmp.latitude * 1000000);

    // printf("AA_the_lonx = %d ,laty = %d \n", lonx, laty);

    //通过轨迹数组，轨迹数量，当前的经纬度，获取最近的轨迹点index
#if 0
    extern int findtrackindex(int32_t trackpoints[], int trackpointnum, float lonx, float laty);
    int32_t track_points_index = findtrackindex(track_points, trk_num * 2, lonx, laty);
#else
    extern int findNearestSegmentIndex(int32_t trackpoints[], int trackpointnum, float lonx, float laty);
    int32_t track_points_index = findNearestSegmentIndex(track_points, trk_num * 2, cur_coord_tmp.longitude, cur_coord_tmp.latitude);


#endif
    if (track_points_index < 0 || track_points_index >= trk_num * 2) {
        // MapTrkOffsetResult result = {0, -1};
        return 0;
    }
    // printf("AA_the_track_points_index = %d \n", track_points_index);

    // 特殊情况：如果当前点离轨迹数组中的最后一个点最近，则需要计算这个点与上一个点的轨迹点，否则数组越界
    if (track_points_index >= trk_num * 2 - 2) {
        track_points_index = trk_num * 2 - 4;
    }

    // printf("11_the_track_points_index = %d \n", track_points_index);

    utl_geo_coord_t coord_1 = {0};
    utl_geo_coord_t coord_2 = {0};
    utl_geo_coord_t coord_3 = {0};

    //获取离当前位置最近的轨迹点，以及下一个轨迹点
    coord_1.longitude = (double)track_points[track_points_index] / 1000000;    //最近中心点
    coord_1.latitude = (double)track_points[track_points_index + 1] / 1000000;

    coord_2.longitude = (double)track_points[track_points_index + 2] / 1000000;    //最近中心点下一个点
    coord_2.latitude = (double)track_points[track_points_index + 3] / 1000000;

    coord_3.longitude = (double)track_points[track_points_index - 2] / 1000000;    //最近中心点上一个点
    coord_3.latitude = (double)track_points[track_points_index - 1] / 1000000;

    // printf("AA_the_coord_1.lon = %.6f,lat = %.6f \n", coord_1.longitude, coord_1.latitude);
    // printf("AA_the_coord_2.lon = %.6f,lat = %.6f \n", coord_2.longitude, coord_2.latitude);
    // printf("AA_the_coord_3.lon = %.6f,lat = %.6f \n", coord_3.longitude, coord_3.latitude);


    //对这2个点进行求角度的操作，获取其倾斜角度
    /********************************  获取靠近轨迹的角度 **********************************************/
    // *angle_close = slope_to_angle(coord_1, coord_2);
    // printf("*angle_close= %f\n", *angle_close);

    /********************************  获取远离轨迹的角度 **********************************************/
#if 0
    *angle_far = slope_to_angle(cur_coord_tmp, coord_1);
    printf("*angle_far0 = %f\n", *angle_far);
    // 计算若要让点1在下，点2在上且两点垂直时应旋转的角度
    // double vertical_angle = 270 + *angle_far;
    *angle_far += 270;
#else

    * angle_far = slope_to_angle(cur_coord_tmp, coord_1);
    // printf("*angle_far0= %f\n", *angle_far);

    // 向右旋转90度，并确保角度在0-360度范围内
    *angle_far = fmod(*angle_far - 90 + 360, 360);
    // printf("*angle_far1#= %f\n", *angle_far);

#endif
    //前一个线段的距离
    double distance1 = 0;
    utl_geo_coord_t intersection1 = { 0 };

    //后一个线段的距离
    double distance2 = 0;
    utl_geo_coord_t intersection2 = { 0 };



    //如果是第一个点，则不需要这个点前面的线段了，因为没有
    if (track_points_index != 0) {
        //获取当前点距离前一个线段的距离，以及交点坐标
        GpsDistanceToSegment(cur_coord_tmp, coord_3, coord_1, &distance1, &intersection1);
    } else {
        distance1 = -1;
        intersection1.longitude = 200;
        intersection1.latitude = 200;
    }

    //获取当前点距离后一个线段的距离，以及交点坐标
    GpsDistanceToSegment(cur_coord_tmp, coord_1, coord_2, &distance2, &intersection2);

    // printf("MMM_the_distance1=%f,intersection1.lon=%f,lat=%f \n", distance1, intersection1.longitude, intersection1.latitude);
    // printf("MMM_the_distance2=%f,intersection2.lon=%f,lat=%f \n", distance2, intersection2.longitude, intersection2.latitude);


    /********************************  获取交点 **********************************************/
    if (distance1 <= LIMIT_20_MILE && distance1 >= 0) {
        //如果最短距离小于距离2，或者距离2不是在轨迹上
        if (distance1 < distance2 || -1 == distance2) {
            cur_coord->longitude = intersection1.longitude;
            cur_coord->latitude = intersection1.latitude;
            // printf("111_cur_coord.lon=%f,lat=%f \n", cur_coord->longitude, cur_coord->latitude);
            // printf("TEST1118:*cur_coord-[%f,%f]-%d \n", cur_coord->longitude, cur_coord->latitude, __LINE__);

            /*********  获取靠近轨迹的角度【当前点的上一条线段】 **********************************************/
            *angle_close = slope_to_angle(coord_3, coord_1);
            //90+angle_close
            // printf("*angle_close1= %f\n", *angle_close);
            *angle_close = -(*angle_close) - 90; //为了使竖线能90°垂直向上
            // printf("*angle_close1#= %f\n", *angle_close);
            return 0;
        }
    }
    //else
    if (distance2 <= LIMIT_20_MILE && distance2 >= 0) {
        if (distance2 < distance1 || -1 == distance1) {
            cur_coord->longitude = intersection2.longitude;
            cur_coord->latitude = intersection2.latitude;
            // printf("222_cur_coord.lon=%f,lat=%f \n", cur_coord->longitude, cur_coord->latitude);
            // printf("TEST1118:*cur_coord-[%f,%f]-%d \n", cur_coord->longitude, cur_coord->latitude, __LINE__);

            /**********  获取靠近轨迹的角度【当前点的下一条线段】 **********************************************/
            *angle_close = slope_to_angle(coord_1, coord_2);
            //90+angle_close
            // printf("*angle_close2= %f\n", *angle_close);
            *angle_close = -(*angle_close) - 90; //为了使竖线能90°垂直向上
            // printf("*angle_close2#= %f\n", *angle_close);
            return 0;
        }
    }
    return 0;
}

/*****************************************************************
 *
 *  Function: map_nav_angle
 *
 *  Description: 返回地图的倾斜角度，根据实时位置的变化，找到离当前位置最近的两个轨迹点，
 *               计算这两个点之间的倾斜角度。
 *
 *  Parameters:
 *      - track_points: 经纬度数组，存储轨迹点的经纬度信息。
 *      - cur_coord: 当前经纬度坐标。
 *
 *  Return:
 *      - 计算得到的地图倾斜角度。
 *
 *****************************************************************/
double map_nav_angle(int32_t* track_points, utl_geo_coord_t cur_coord)
{
    if (NULL == track_points) {
        return 0;
    }

    // 获取当前经纬度最近的轨迹点
    int32_t lonx = (int32_t)(cur_coord.longitude * 100000);
    int32_t laty = (int32_t)(cur_coord.latitude * 100000);

    // 通过轨迹数组，轨迹数量，当前的经纬度，获取最近的轨迹点index
    int trk_num = 8;//get_parse_num();
    extern int findtrackindex(int32_t trackpoints[], int trackpointnum, float lonx, float laty);
    int32_t track_points_index = findtrackindex(track_points, trk_num * 2, lonx, laty);

    // 特殊情况：如果当前点离轨迹数组中的最后一个点最近，则需要计算这个点与上一个点的轨迹点，否则数组越界
    if (track_points_index >= trk_num * 2 - 2) {
        track_points_index = trk_num * 2 - 4;
    }

    utl_geo_coord_t coord_1 = {0};
    utl_geo_coord_t coord_2 = {0};

    // 获取离当前位置最近的轨迹点，以及下一个轨迹点
    coord_1.longitude = (double)track_points[track_points_index] / 100000;
    coord_1.latitude = (double)track_points[track_points_index + 1] / 100000;
    coord_2.longitude = (double)track_points[track_points_index + 2] / 100000;
    coord_2.latitude = (double)track_points[track_points_index + 3] / 100000;

    // 对这2个点进行求角度的操作，获取其倾斜角度
    double map_nav_angle = slope_to_angle(coord_1, coord_2);

    return map_nav_angle;
}

/*****************************************************************
 *
 *  Function: trk_get_trk_array
 *
 *  Description: 用于解析文件之后，获取文件的经纬度数据，将其存入数组中。
 *               该数组最后需要手动释放。
 *
 *  Parameters:
 *      - trk_pointnum: 解析出的轨迹数。
 *
 *  Return:
 *      - 存储经纬度数据的数组指针，如果分配内存失败则返回 NULL。
 *
 *****************************************************************/
bool trk_get_coordinate_new(double* lon, double* lat);
int32_t *trk_get_trk_array(int trk_pointnum)
{
    double lon = 0;
    double lat = 0;
    int trackpoints_index = 0;

    // 申请空间，trk_pointnum是经纬度组数量，而trk_pointarray是单个点，故需*2
    int32_t *trk_pointarray = (int32_t *)map_malloc(trk_pointnum * 2 * sizeof(int32_t));
    if (trk_pointarray == NULL) {
        return NULL;
    }

    while (trk_get_coordinate_new(&lon, &lat)) {
        trk_pointarray[trackpoints_index] = lon * 100000;       // 获取经度
        trk_pointarray[trackpoints_index + 1] = lat * 100000;     // 获取纬度
        trackpoints_index += 2;
    }

    // data.tmp文件光标回到开头位置
    map_yzl_lseek(m_file, 0, SEEK_SET);

    return trk_pointarray;
}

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
OfftrackDetailStr navi_offtrackdata;
int navi_trackjudge(int32_t lonx, int32_t laty, int32_t trackpoints[], int track_points)
{
    int dis_tmp = 0;

    // 经纬度为0过滤判断
    if (lonx == 0 && laty == 0) {
        return 0;
    }

    // loadgpsstore,传入的轨迹，loadgpslen轨迹大小
    dis_tmp = trackjudge(trackpoints, track_points, lonx, laty);

    if (dis_tmp != 0) { // 偏离轨迹
        navi_offtrackdata.WhetherinTrack = 0;
        navi_offtrackdata.DirectionAngle = get_DirectionAngle(trackpoints, track_points, lonx, laty);
        navi_offtrackdata.NearestDistance = dis_tmp;
    } else {
        navi_offtrackdata.WhetherinTrack = 1;
    }
    return dis_tmp;
}

/*****************************************************************
 *
 *  Function: map_nav_offest
 *
 *  Description: 返回当前导航是否处于偏航状态，计算当前位置离最近轨迹点的偏移距离。
 *
 *  Parameters:
 *      - track_points: 经纬度数组，存储轨迹点的经纬度信息。
 *      - cur_coord: 当前经纬度坐标。
 *
 *  Return:
 *      - 当前位置离最近轨迹点的偏移距离。
 *
 *****************************************************************/
int map_nav_offest(int32_t* track_points, utl_geo_coord_t cur_coord)
{
    // 离最近的点偏移了多少米？
    int offset = 0;

    if (NULL == track_points) {
        return 0;
    }

    // 获取当前经纬度最近的轨迹点
    int32_t lonx = (int32_t)(cur_coord.longitude * 100000);
    int32_t laty = (int32_t)(cur_coord.latitude * 100000);

    // 获取解析得到的轨迹点个数
    int trk_num = file_point_num;
    printf("trk_num = %d \n", trk_num);

    offset = navi_trackjudge(lonx, laty, track_points, trk_num * 2);
    printf("MMM_the_offset = %d \n", offset);

    return offset;
}

/*****************************************************************
*
*	Function: get_tmp_record_num
*
*	Description: 获取临时文件保存了多少点
*
*	Parameters: 无
*	Return: 临时文件保存的点数
*
*****************************************************************/
int get_tmp_record_num()
{
    return gpx_record_num;
}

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
int get_tmp_trk_num()
{
    return file_point_num;
}



/*****************************************************************
*
*	Function: set_record_trk_filename
*
*	Description: 设置要保存的轨迹文件名 绝对路径
*
*	Parameters: 轨迹文件名指针trk_name
*	Return: void
*
*****************************************************************/
void set_record_trk_filename(char* trk_name)
{
    //1.赋值GPX文件名
    printf("JJ_the_cur_trk_filename = %s,gpx_name = %s \n", cur_trk_filename, trk_name);
    memset(cur_trk_filename, 0, sizeof(cur_trk_filename));
    memcpy(cur_trk_filename, trk_name, strlen(trk_name));

    //2.清除文件中内容
    m_file = map_yzl_open(cur_trk_filename, O_RDWR | O_CREAT);
    printf("ZA+>ret = %p \n", m_file);
    map_yzl_lseek(m_file, 0, SEEK_SET);
    if (MAP_YZL_FH_INVALID(m_file)) {
        printf("ZA:trk:ret < 0\n");
        return;
    }
}

/*****************************************************************
*
*	Function: set_trk_filename
*
*	Description: 设置要读取的轨迹文件名 绝对路径
*
*	Parameters: 轨迹文件名指针trk_name
*	Return: void
*
*****************************************************************/
void set_read_trk_filename(char* trk_name)
{
    //1.赋值GPX文件名
    printf("JJ_the_read_trk_filename = %s,gpx_name = %s \n", cur_tmp_filename, trk_name);
    memset(cur_tmp_filename, 0, sizeof(cur_tmp_filename));
    memcpy(cur_tmp_filename, trk_name, strlen(trk_name));

    //2.清除文件中内容
    tmp_file = map_yzl_open(cur_tmp_filename, O_RDONLY);
    printf("ZA+>ret = %p \n", tmp_file);
    map_yzl_lseek(tmp_file, 0, SEEK_SET);
    if (MAP_YZL_FH_INVALID(tmp_file)) {
        printf("ZA:trk:ret < 0\n");
        return;
    }
}

/*****************************************************************
*
*	Function: get_gpx_name
*
*	Description: 获取要保存的GPX文件名
*
*	Parameters: 无
*	Return: 要保存的GPX文件名指针
*
*****************************************************************/
char *get_gpx_name()
{
    return cur_trk_filename;
}

/*****************************************************************
*
*	Function: trk_get_coordinate_new
*
*	Description: 获取轨迹文件中的轨迹
*
*	Parameters: 经度指针lon，纬度指针lat
*	Return: 成功返回true，失败返回false
*
*****************************************************************/
bool trk_get_coordinate_new(double* lon, double* lat)
{
    isRead_flag = 1;

    if (NULL == lat_lon_buf_yt) {
        lat_lon_buf_yt = map_malloc(sizeof(int32_t) * PERIOD_POINT_NUMS);
        if (NULL == lat_lon_buf_yt) {
            // printf("lat_lon_buf_yt malloc fail \n");
            isRead_flag = 0;
            return false;
        }
        if (MAP_YZL_FH_INVALID(tmp_file)) {
            // printf("trk:ready open file %s \n", cur_tmp_filename);
            tmp_file = map_yzl_open(cur_tmp_filename, O_RDONLY);
            if (MAP_YZL_FH_INVALID(tmp_file)) {
                // printf("trk::could not open %s \n", cur_tmp_filename);
                isRead_flag = 0;
                return false;
            }
        }
    }

    if (0 == read_num % PERIOD_POINT_NUMS) {
        // printf("trk_get_coordinate_yt:read_num=%d \n", read_num);

        //清空
        memset(lat_lon_buf_yt, 0, sizeof(int32_t) * PERIOD_POINT_NUMS);

        //一次读取100个经纬度
        map_yzl_read(tmp_file, (void*)lat_lon_buf_yt, sizeof(int32_t) * PERIOD_POINT_NUMS);

        //重置0
        read_num = 0;
    }

    *lon = (double)lat_lon_buf_yt[read_num] / 1000000;
    *lat = (double)lat_lon_buf_yt[read_num + 1] / 1000000;

    // printf("TEST:*lon=%f,*lat=%f \n", *lon, *lat);

    read_num += 2;

    if (0 != *lon && 0 != *lat) {
        isRead_flag = 0;
        return true;
    } else {
        // printf("22222 \n");
        map_yzl_lseek(tmp_file, 0, SEEK_SET);
        map_free(lat_lon_buf_yt);
        lat_lon_buf_yt = NULL;
        read_num = 0;
        isRead_flag = 0;
        int close_ret = map_yzl_close(tmp_file);
        tmp_file = 0;
        // printf("CLOSE_RET = %d \n", close_ret);
        return false;
    }
}

/*****************************************************************
*
*	Function: trk_get_rec_coordinate_new
*
*	Description: 获取保存到轨迹文件中的轨迹
*
*	Parameters: 经度指针lon，纬度指针lat
*	Return: 成功返回true，失败返回false
*
*****************************************************************/
bool trk_get_rec_coordinate_new(double* lon, double* lat)
{
    isRead_flag = 1;

    if (NULL == lat_lon_buf_yt) {
        lat_lon_buf_yt = map_malloc(sizeof(int32_t) * PERIOD_POINT_NUMS);
        if (NULL == lat_lon_buf_yt) {
            printf("lat_lon_buf_yt malloc fail \n");
            isRead_flag = 0;
            return false;
        }

        if (MAP_YZL_FH_INVALID(m_file)) {
            printf("trk:ready open file %s \n", cur_trk_filename);
            m_file = map_yzl_open(cur_trk_filename, O_RDWR | O_CREAT);
            if (MAP_YZL_FH_INVALID(m_file)) {
                printf("trk::could not open %s \n", cur_trk_filename);
                isRead_flag = 0;
                return false;
            }
        }
        //回到开头
        map_yzl_lseek(m_file, 0, SEEK_SET);
    }

    if (0 == read_num % PERIOD_POINT_NUMS) {
        printf("trk_get_rec_coordinate_new:read_num=%d \n", read_num);

        //清空
        memset(lat_lon_buf_yt, 0, sizeof(int32_t) * PERIOD_POINT_NUMS);
        //一次读取100个经纬度
        map_yzl_read(m_file, (void*)lat_lon_buf_yt, sizeof(int32_t) * PERIOD_POINT_NUMS);

        //重置0
        read_num = 0;
    }

    *lon = (double)lat_lon_buf_yt[read_num] / 1000000;
    *lat = (double)lat_lon_buf_yt[read_num + 1] / 1000000;

    printf("TEST:*lon=%f,*lat=%f \n", *lon, *lat);

    read_num += 2;

    if (0 != *lon && 0 != *lat) {
        isRead_flag = 0;
        return true;
    } else {
        printf("22222 \n");
        map_yzl_lseek(m_file, 0, SEEK_SET);
        map_free(lat_lon_buf_yt);
        lat_lon_buf_yt = NULL;
        read_num = 0;
        isRead_flag = 0;

//        int close_ret = map_yzl_close(m_file);
//		m_file = 0;
//        printf("CLOSE_RET = %d \n", close_ret);
        return false;
    }
}

/*****************************************************************
*
*	Function: trk_get_border_new
*
*	Description: 获取轨迹的边界
*
*	Parameters: 最小经度指针min_lon，最小纬度指针min_lat，最大经度指针max_lon，最大纬度指针max_lat
*	Return: 成功返回true，失败返回false
*
*****************************************************************/
bool trk_get_border_new(double* min_lon, double* min_lat, double* max_lon, double* max_lat)
{
    double lat, lon;

    *min_lat = 90;
    *max_lat = -90;
    *min_lon = 180;
    *max_lon = -180;
    printf("cur_tmp_filename=%s \n", cur_tmp_filename);
    tmp_file = map_yzl_open(cur_tmp_filename, O_RDWR);
    if (MAP_YZL_FH_INVALID(tmp_file)) {
        printf("cur_tmp_filename is error!");
        return false;
    }
    map_yzl_lseek(tmp_file, 0, SEEK_SET);
    file_point_num = 0;
    while (trk_get_coordinate_new(&lon, &lat)) {
        file_point_num++;
        printf("read:lon = %f, lat = %f \r\n", lon, lat);

        if (*min_lat > lat) {
            *min_lat = lat;
        }
        if (*max_lat < lat) {
            *max_lat = lat;
        }
        if (*min_lon > lon) {
            *min_lon = lon;
        }
        if (*max_lon < lon) {
            *max_lon = lon;
        }
    }
    tmp_file = map_yzl_open(cur_tmp_filename, O_RDWR);
    map_yzl_lseek(tmp_file, 0, SEEK_SET);

    printf("trk: border %f,%f,%f,%f\r\n", *min_lon, *min_lat, *max_lon, *max_lat);
    return true;
}

/*****************************************************************
*
*	Function: trk_record_temp_new
*
*	Description: 保存记录的经纬度点到轨迹文件
*
*	Parameters: 当前经纬度位置ptrk
*	Return: 写入的点数
*
*****************************************************************/
int trk_record_temp_new(trk_pos_t ptrk)
{
    //如果正在轨迹轨迹读取轨迹文件，则暂时不要写入
    printf("isRead_flag = %d \n", isRead_flag);
    if (isRead_flag) {
        return gpx_record_num;
    }

    char buffer[128];

    /********** 打开文件 **********/
    snprintf(buffer, 128, "%s", cur_trk_filename);
    printf("cur_trk_filename file:%s,%s\n", cur_trk_filename, buffer);

    //如果    //如果tmp文件句柄为空，则还未打开
    if (MAP_YZL_FH_INVALID(m_file)) {
        printf("have_not_open_the_tmp_file \n");
        //可追加方式打开tmp文件
        m_file = map_yzl_open(buffer, O_RDWR | O_APPEND);
        printf("ZZZ=ret = %p \n", m_file);

        if (MAP_YZL_FH_INVALID(m_file)) {
            printf("creat_file! \n");
            map_yzl_close(m_file);
            m_file = map_yzl_open(buffer, O_RDWR | O_APPEND | O_CREAT);
            if (0 <= m_file) {
                printf("FS_O_CREATE_success \n");
            } else {
                printf("FS_O_CREATE_fail \n");
            }
        } else {
            printf("FS_O_OPEN_success \n");
        }
    } else {
        printf("OPEN_temp_success \n");
    }


    map_yzl_lseek(m_file, gpx_record_num * 2 * sizeof(int32_t), SEEK_SET);
    /********** 写入数据 **********/
    map_yzl_write(m_file, &ptrk.lon, sizeof(ptrk.lon));
    map_yzl_write(m_file, &ptrk.lat, sizeof(ptrk.lat));

    /********** 写入个数加1 **********/
    gpx_record_num++;

    printf("have_write_lon=%d,lat=%d,gpx_record_num=%d \n", ptrk.lon, ptrk.lat, gpx_record_num);
    map_yzl_lseek(m_file, 0, SEEK_SET);

    return gpx_record_num;
}


static bool has_returned_error = false;
/*****************************************************************
*
*	Function: record_get_coordinate_new
*
*	Description: 记录模式下tmp文件连续获取经纬度
*
*	Parameters: 纬度指针lon，经度指针lat
*	Return: 成功返回true，失败返回false
*
*****************************************************************/
bool record_get_coordinate_new(double* lon, double* lat)
{

    printf("K_the_has_returned_error = %d,trk_read_num=%d,num_of_tra=%d \n", has_returned_error, trk_read_num, num_of_tra);
    if (true == has_returned_error) {
        has_returned_error = false;
        return false;
    }
    if (trk_get_rec_coordinate_new(lon, lat)/* && trk_read_num < num_of_tra*/) {
        printf("tmp_file_fread_success! \n");
        has_returned_error = false; // 重置错误标志
        trk_read_num++;
        return true;
    } else {
        if (!has_returned_error) {
            *lon = m_cur_coord.longitude;
            *lat = m_cur_coord.latitude;
            printf("tmp_file_fseek \n");
            has_returned_error = true; // 设置错误标志
            trk_read_num = 0;
            read_num = 0;
            return true;
        }
        return false;
    }
}