/*
 * @brief navi数据结构定义
 */

#ifndef _AWK_NAVI_DEFINES_H
#define _AWK_NAVI_DEFINES_H

#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include "awk_defines.h"
#include "map/awk_map_defines.h"
#include "awk_adapter.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 导航模式
 *
 */
typedef enum _awk_navi_mode_type {
    /**
     * @brief 没有开始导航
     *
     */
    AWK_NAVI_MODE_NONE,

    /**
     * @brief 实时导航
     *
     */
    AWK_NAVI_MODE_GPS,

    /**
     * @brief 模拟导航
     *
     */
    AWK_NAVI_MODE_EMULATOR

} awk_navi_mode_type;

/**
 * @brief 导航界面跟随模式
 *
 */
typedef enum _awk_navi_tracking_mode_type {
    /**
     * @brief 0 正北朝上
     *
     */
    AWK_NAVI_TRACKING_MODE_MAP_NORTH,

    /**
     * @brief 1 车头朝上
     *
     */
    AWK_NAVI_TRACKING_MODE_CAR_NORTH,

    /**
     * @brief 2 路线朝上
     *
     */
    AWK_NAVI_TRACKING_MODE_ROUTE_NORTH
} awk_navi_tracking_mode_type;

/**
 * @brief 导航界面显示模式
 *
 */
typedef enum _awk_navi_show_mode_type {
    /**
     * @brief 无
     *
     */
    AWK_NAVI_SHOW_MODE_NONE,

    /**
     * @brief 锁车状态
     *
     */
    AWK_NAVI_SHOW_MODE_CAR_POSITION_LOCKED,

    /**
     * @brief 全览状态
     *
     */
    AWK_NAVI_SHOW_MODE_OVERVIEW,
} awk_navi_show_mode_type;

/**
 * @brief 导航界面显示模式
 *
 */
typedef enum _awk_navi_locked_overlay_type {
    /**
     * @brief 无
     *
     */
    AWK_NAVI_LOCKED_OVERLAY_NONE,

    /**
     * @brief 显示地图
     *
     */
    AWK_NAVI_LOCKED_OVERLAY_MAP,

    /**
     * @brief 显示速度
     *
     */
    AWK_NAVI_LOCKED_OVERLAY_SPEED

} awk_navi_locked_overlay_type;

/**
 * @brief 导航播报类型
 *
 */
typedef enum _awk_sound_string_type {
    /**
     * @brief 默认播报
     *
     */
    AWK_NAVI_SOUND_DEFAULT,

    /**
     * @brief 开始导航
     *
     */
    AWK_NAVI_SOUND_NAVI_START = 3016,

    /**
     * @brief 到达目的地
     *
     */
    AWK_NAVI_SOUND_NAVI_END = 3017,

    /**
     * @brief 偏航播报
     *
     */
    AWK_NAVI_SOUND_YAW = 4003,

    /**
     * @brief 打断类型（播报内容为空），表示下一句播报很重要，可能会打断前句
     *
     */
    AWK_NAVI_SOUND_INTERRUPT

} awk_sound_string_type;

/**
 * @brief 导航类型
 *
 */
typedef enum _awk_navi_type {
    /**
     * @brief 无效值
     *
     */
    AWK_NAVI_TYPE_NONE,

    /**
     * @brief 驾车
     *
     */
    AWK_NAVI_TYPE_DRIVE,

    /**
     * @brief 骑行（自行车）
     *
     */
    AWK_NAVI_TYPE_RIDE,

    /**
     * @brief 步行
     *
     */
    AWK_NAVI_TYPE_WALK,

    /**
     * @brief 骑行（电动车）
     *
     */
    AWK_NAVI_TYPE_ELE_BIKE

} awk_navi_type;

/**
 * @brief 当前的自车位置 since 1.0.0
 *
 */
typedef struct _awk_navi_location_t {
    awk_map_coord2d_t coordinate;      //!< 经纬度
    double accuracy;                   //!<精确度
    double altitude;                   //!<高度
    double heading;                    //!<方向
    int32_t speed;                     //!<速度(km/h)
    int64_t timestamp;                 //!<时间戳, 使用 int64 表示毫秒时间戳
    bool is_match_navi_path;           //!<是否匹配在道路上
    int32_t current_segment_index;     //!<当前所在的segment段的index,从0开始
    int32_t current_link_index;        //!<当前所在的link段的index,从0开始
    int32_t current_point_index;       //!<当前自车位置在当前link段所在的point的index,从0开始
    bool is_network_navi;              //!<当前定位点是否为参与导航的网络点
    char *extData;                     //!< 扩展字段
} awk_navi_location_t;


/**
 * @brief 导航段转向图标类型
 */
typedef enum _awk_navi_icon_type {
    AWK_NAVI_ICON_TYPE_NONE = 0,                       //!< 0 无定义
    AWK_NAVI_ICON_TYPE_DEFAULT,                        //!< 1 车图标
    AWK_NAVI_ICON_TYPE_LEFT,                           //!< 2 左转图标
    AWK_NAVI_ICON_TYPE_RIGHT,                          //!< 3 右转图标
    AWK_NAVI_ICON_TYPE_LEFT_FRONT,                     //!< 4 左前方图标
    AWK_NAVI_ICON_TYPE_RIGHT_FRONT,                    //!< 5 右前方图标
    AWK_NAVI_ICON_TYPE_LEFT_BACK,                      //!< 6 左后方图标
    AWK_NAVI_ICON_TYPE_RIGHT_BACK,                     //!< 7 右后方图标
    AWK_NAVI_ICON_TYPE_LEFT_AND_AROUND,                //!< 8 左转掉头图标
    AWK_NAVI_ICON_TYPE_STRAIGHT,                       //!< 9 直行图标
    AWK_NAVI_ICON_TYPE_ARRIVED_WAY_POINT,              //!< 10 到达途经点图标
    AWK_NAVI_ICON_TYPE_ENTER_ROUNDABOUT,               //!< 11 进入环岛图标
    AWK_NAVI_ICON_TYPE_OUT_ROUNDABOUT,                 //!< 12 驶出环岛图标
    AWK_NAVI_ICON_TYPE_ARRIVED_SERVICE_AREA,           //!< 13 到达服务区图标
    AWK_NAVI_ICON_TYPE_ARRIVED_TOLL_GATE,              //!< 14 到达收费站图标
    AWK_NAVI_ICON_TYPE_ARRIVED_DESTINATION,            //!< 15 到达目的地图标
    AWK_NAVI_ICON_TYPE_ARRIVED_TUNNEL,                 //!< 16 进入隧道图标
    AWK_NAVI_ICON_TYPE_ENTRY_LEFT_RING,                //!< 17 进入环岛图标，左侧通行地区的顺时针环岛
    AWK_NAVI_ICON_TYPE_LEAVE_LEFT_RING,                //!< 18 驶出环岛图标，左侧通行地区的顺时针环岛
    AWK_NAVI_ICON_TYPE_UTURN_RIGHT,                    //!< 19 右转掉头图标，左侧通行地区的掉头
    AWK_NAVI_ICON_TYPE_SPECIAL_CONTINUE,               //!< 20 顺行图标(和直行有区别，顺行图标带有虚线)
    AWK_NAVI_ICON_TYPE_ENTRY_RING_LEFT,                //!< 21 标准小环岛 绕环岛左转，右侧通行地区的逆时针环岛
    AWK_NAVI_ICON_TYPE_ENTRY_RING_RIGHT,               //!< 22 标准小环岛 绕环岛右转，右侧通行地区的逆时针环岛
    AWK_NAVI_ICON_TYPE_ENTRY_RING_CONTINUE,            //!< 23 标准小环岛 绕环岛直行，右侧通行地区的逆时针环岛
    AWK_NAVI_ICON_TYPE_ENTRY_RING_UTURN,               //!< 24 标准小环岛 绕环岛调头，右侧通行地区的逆时针环岛
    AWK_NAVI_ICON_TYPE_ENTRY_LEFT_RING_LEFT,           //!< 25 标准小环岛 绕环岛左转，左侧通行地区的顺时针环岛
    AWK_NAVI_ICON_TYPE_ENTRY_LEFT_RING_RIGHT,          //!< 26 标准小环岛 绕环岛右转，左侧通行地区的顺时针环岛
    AWK_NAVI_ICON_TYPE_ENTRY_LEFT_RING_CONTINUE,       //!< 27 标准小环岛 绕环岛直行，左侧通行地区的顺时针环岛
    AWK_NAVI_ICON_TYPE_ENTRY_LEFT_RING_UTURN,          //!< 28 标准小环岛 绕环岛调头，左侧通行地区的顺时针环岛
    AWK_NAVI_ICON_TYPE_CROSSWALK,                      //!< 29 通过人行横道图标
    AWK_NAVI_ICON_TYPE_FLYOVER,                        //!< 30 通过过街天桥图标
    AWK_NAVI_ICON_TYPE_UNDERPASS,                      //!< 31 通过地下通道图标
    AWK_NAVI_ICON_TYPE_SQUARE,                         //!< 32 通过广场图标
    AWK_NAVI_ICON_TYPE_PARK,                           //!< 33 通过公园图标
    AWK_NAVI_ICON_TYPE_STAIRCASE,                      //!< 34 通过扶梯图标
    AWK_NAVI_ICON_TYPE_LIFT,                           //!< 35 通过直梯图标
    AWK_NAVI_ICON_TYPE_CABLEWAY,                       //!< 36 通过索道图标
    AWK_NAVI_ICON_TYPE_OVERHEAD_PASSAGE,               //!< 37 通过空中通道图标
    AWK_NAVI_ICON_TYPE_PASSAGE,                        //!< 38 通过建筑物穿越通道图标
    AWK_NAVI_ICON_TYPE_WALKS,                          //!< 39 通过行人道路图标
    AWK_NAVI_ICON_TYPE_CRUISES,                        //!< 40 通过游船路线图标
    AWK_NAVI_ICON_TYPE_SIGHTSEEINGBUS,                 //!< 41 通过观光车路线图标
    AWK_NAVI_ICON_TYPE_SLIP,                           //!< 42 通过滑道图标
    AWK_NAVI_ICON_TYPE_STAIR,                          //!< 43 通过阶梯图标
    AWK_NAVI_ICON_TYPE_SLOPE,                          //!< 44 通过斜坡图标
    AWK_NAVI_ICON_TYPE_BRIDGE,                         //!< 45 通过桥图标
    AWK_NAVI_ICON_TYPE_FERRYBOAT,                      //!< 46 通过渡轮图标
    AWK_NAVI_ICON_TYPE_SUBWAY,                         //!< 47 通过地铁图标
    AWK_NAVI_ICON_TYPE_ENTER_BUILDING,                 //!< 48 进入建筑物图标
    AWK_NAVI_ICON_TYPE_LEAVE_BUILDING,                 //!< 49 离开建筑物图标
    AWK_NAVI_ICON_TYPE_BY_ELEVATOR,                    //!< 50 电梯换层图标
    AWK_NAVI_ICON_TYPE_BY_STAIR,                       //!< 51 楼梯换层图标
    AWK_NAVI_ICON_TYPE_ESCALATOR,                      //!< 52 扶梯换层图标
    AWK_NAVI_ICON_TYPE_LOW_TRAFFIC_CROSS,              //!< 53 非导航段通过红绿灯路口图标
    AWK_NAVI_ICON_TYPE_LOW_CROSS,                      //!< 54 非导航段通过普通路口图标
    AWK_NAVI_ICON_TYPE_MERGE_LEFT = 65,                //!< 65 靠左图标
    AWK_NAVI_ICON_TYPE_MERGE_RIGHT = 66,               //!< 66 靠右图标
} awk_navi_icon_type;

/**
 * @brief 导航组件中卡片图标类型
 */
typedef enum _awk_navi_card_view_icon_type {
    AWK_NAVI_ICON_TURN_ARROW = 0,                      //!< 0 转向箭头
} awk_navi_card_view_icon_type;

/**
 * @brief 车辆类型
 */
typedef enum _awk_navi_vehicle_type {
    AWK_NAVI_VEHICLE_TYPE_UNKNOWN = -1,                    //!< 未知
    AWK_NAVI_VEHICLE_TYPE_CAR = 0,                         //!< 小车
    AWK_NAVI_VEHICLE_TYPE_TRUCK = 1,                       //!< 货车
    AWK_NAVI_VEHICLE_TYPE_ELECTRIC_CAR = 2,                //!< 纯电动汽车
    AWK_NAVI_VEHICLE_TYPE_ELECTRIC_TRUCK = 3,              //!< 纯电动货车
    AWK_NAVI_VEHICLE_TYPE_PLUGIN_HYBRID_CAR = 4,           //!< 插电式混动汽车
    AWK_NAVI_VEHICLE_TYPE_PLUGIN_HYBRID_TRUCK = 5,         //!< 插电式混动货车
    AWK_NAVI_VEHICLE_TYPE_SPECIAL_VEHICLE = 6,             //!< 油车特种车辆
    AWK_NAVI_VEHICLE_TYPE_ELECTRIC_SPECIAL_VEHICLE = 7,    //!< 纯电动特种车辆
    AWK_NAVI_VEHICLE_TYPE_PLUGIN_HYBRID_SPECIAL_VEHICLE = 8, //!< 混动特种车辆
    AWK_NAVI_VEHICLE_TYPE_MOTOR_BIKE = 11,                 //!< 摩托车
    AWK_NAVI_VEHICLE_TYPE_MOTOR_ELECTRIC_BIKE = 12,        //!< 纯电动摩托车
    AWK_NAVI_VEHICLE_TYPE_MOTOR_PLUGIN_HYBRID_BIKE = 13,   //!< 插电式混动摩托车
    AWK_NAVI_VEHICLE_TYPE_DIESEL_TRUCK = 17,               //!< 1020新增类型：柴油货车
} awk_navi_vehicle_type;

/**
 * @brief 路径规划类型
 */
typedef enum _awk_navi_route_plan_type {
    AWK_NAVI_ROUTE_PLAN_TYPE_UNKNOWN = 0,                //!< 0 未知
    AWK_NAVI_ROUTE_PLAN_TYPE_COMMON = 1,                 //!< 1 直接算路
    AWK_NAVI_ROUTE_PLAN_TYPE_YAW = 2,                    //!< 2 偏航重算
    AWK_NAVI_ROUTE_PLAN_TYPE_CHANGE_STRATEGIE = 3,       //!< 3 切换算路策略
    AWK_NAVI_ROUTE_PLAN_TYPE_PARALLEL_ROAD = 4,          //!< 4 平行路切换
    AWK_NAVI_ROUTE_PLAN_TYPE_TMC = 5,                    //!< 5 躲避拥堵
    AWK_NAVI_ROUTE_PLAN_TYPE_LIMIT_LINE = 6,             //!< 6 限行算路(车牌限行)
    AWK_NAVI_ROUTE_PLAN_TYPE_DAMAGED_ROAD = 7,           //!< 7 道路关闭
    AWK_NAVI_ROUTE_PLAN_TYPE_CHANGE_JNY_PNT = 9,         //!< 9 停车场模式/沿途搜索设置行程点
    AWK_NAVI_ROUTE_PLAN_TYPE_UPDATE_CITY_DATA = 10,      //!< 10 更新城市数据引起的重算
    AWK_NAVI_ROUTE_PLAN_TYPE_LIMIT_FORBID = 11,          //!< 11 限时禁行引起的重算(在线)
    AWK_NAVI_ROUTE_PLAN_TYPE_MANUAL_REFRESH = 12,        //!< 12 手动刷新
    AWK_NAVI_ROUTE_PLAN_TYPE_MUTI_ROUTE_REQUEST = 14,    //!< 14 导航中请求备选路线
    AWK_NAVI_ROUTE_PLAN_TYPE_DISPATCH = 16,              //!< 16 交警调度请求路线
    AWK_NAVI_ROUTE_PLAN_TYPE_PUSH_ROUTE_DATA = 200       //!< 200 PushRouteData进行导航
} awk_navi_route_plan_type;

/**
 * @brief 高速或城市快速路的出口路牌信息
 *
 */
typedef struct _awk_navi_exit_board_info_t {
    char **exit_names;            //!<出口编号名字
    size_t exit_count;            //!<出口编号名字个数
    char **direction_infos;       //!<路牌方向名字
    size_t direction_count;       //!<路牌方向名字个数
} awk_navi_exit_board_info_t;

/**
 * @brief 当前自车位置到途经点的信息
 *
 */
typedef struct _awk_navi_to_way_point_info_t {
    char *mid;                      //!<途径点POI的id
    awk_map_coord2d_t point;        //!<途径点的坐标
    int32_t remain_distance;        //!<剩余的距离,单位:米
    int32_t remain_time;            //!<剩余的时间,单位:秒
    int32_t traffic_light_num;      //!<获取自车位置到前方第一个途径点的红绿灯数量
} awk_navi_to_way_point_info_t;

/**
 * @brief 导航过程中的没有避开的设施、禁行标志等信息
 *
 */
typedef struct _awk_navi_not_avoid_facility_and_forbidden_info_t {
    int32_t type;                   //!<类型,1:限高; 2:限宽; 3:限重; 4:禁行
    int32_t forbidden_type;         //!<禁行类型,-1:无效; 0:禁止左转; 1:禁止右转; 2:禁止左掉头; 3:禁止右掉头; 4:禁止直行
    int32_t distance;               //!<自车到设施的距离，-1表示没有剩余距离信息。
    awk_map_coord2d_t coordinate;   //!<设施的经纬度
} awk_navi_not_avoid_facility_and_forbidden_info_t;

/**
 * @brief 导航过程中的导航信息 since 1.0.0
 *
 */
typedef struct _awk_navi_info_t {
    awk_navi_mode_type navi_mode;                                       //!<导航信息更新类型
    awk_navi_icon_type icon_type;                                       //!<导航段转向图标类型
    char *current_road_name;                                            //!<当前道路名称
    char *next_road_name;                                               //!<下条道路名称
    int32_t route_remain_distance;                                      //!<离终点剩余距离(单位:米)
    int32_t route_remain_time;                                          //!<离终点预估剩余时间(单位:秒)
    int32_t current_segment_index;                                      //!<当前所在的segment段的index,从0开始
    int32_t segment_remain_distance;                                    //!<当前路段剩余距离(单位:米)
    int32_t segment_remain_time;                                        //!<当前路段预估剩余时间(单位:秒)
    int32_t current_link_index;                                         //!<当前所在的link段的index,从0开始
    int32_t current_point_index;                                        //!<当前自车位置在当前link段所在的point的index,从0开始
    int32_t route_drive_distance;                                       //!<已经行驶的里程(单位:米).
    int32_t route_drive_time;                                           //!<已经行驶的用时,单位:秒.
    awk_navi_not_avoid_facility_and_forbidden_info_t not_avoid_info;    //!<没有避开的设施、禁行标志等信息
    int32_t route_remain_traffic_light_count;                           //!<当前路径剩余的红绿灯数量.
    awk_navi_to_way_point_info_t *to_way_point_infos;                   //!<当前自车位置到各途经点的信息.
    size_t to_way_point_count;                                          //!<途径点个数
    awk_navi_exit_board_info_t exit_board_info;                         //!<当前自车所在的高速或城市快速路的出口路牌信息.
    char *extData;                                                      //!< 扩展字段
} awk_navi_info_t;

#pragma mark UI
/**
 * @brief 文本飘向
 *
 */
typedef enum _awk_navi_text_position {
    TEXT_POSITION_LEFT,
    TEXT_POSITION_RIGHT,
    TEXT_POSITION_TOP,
    TEXT_POSITION_BOTTOM
} awk_navi_text_position;

/**
 * @brief 文字样式
 *
 */
typedef struct _awk_navi_text_style {
    char *font_name;        //!< 字体名称
    uint32_t font_color;    //!< 字体颜色，使用 ARGB 格式,例如 0xffd3d3d3
    uint32_t font_size;     //!< 字体大小
    awk_font_weight_t font_weight; //!< 字体粗细程度
    int32_t space;          //!< 字符间距，默认为0，无额外间距
} awk_navi_text_style;

/**
 * @brief 矩形区域定义
 */
typedef struct _awk_navi_rect_area_t {
    float x;           //!< x坐标
    float y;           //!< y坐标
    float width;       //!< 区域宽度, 单位：像素
    float height;      //!< 区域高度, 单位：像素
} awk_navi_rect_area_t;

/**
 * @brief 边距设置
 */
typedef struct _awk_navi_padding_t {
    float top;            //!< 上边距，单位像素
    float bottom;         //!< 下边距
    float left;           //!< 左边距
    float right;          //!< 右边距
} awk_navi_padding_t;

/**
 * @brief 矩形区域定义
 */
typedef struct _awk_navi_scene_rect_area_t {
    awk_navi_rect_area_t normal_rect;           //!< 普通态坐标
    awk_navi_rect_area_t locked_rect;           //!< 锁车态坐标
    awk_navi_rect_area_t overview_rect;         //!< 全览态坐标
} awk_navi_scene_rect_area_t;

/**
 * @brief 文字标签
 *
 */
typedef struct _awk_navi_label {
    awk_navi_rect_area_t text_rect;                     //!< text 位置及大小
    awk_navi_scene_rect_area_t custom_text_rect;        //!< 用户自定义不同导航模式下显示的位置
    char *text;                                         //!< 文字内容。不支持自定义，由内部生成
    awk_navi_text_style text_style;                     //!< 文字样式
    awk_navi_padding_t padding;                         //!< 边距设置
} awk_navi_label;

/**
 * @brief icon
 *
 */
typedef struct _awk_navi_icon {
    awk_navi_rect_area_t rect;              //!<位置及大小
    awk_navi_scene_rect_area_t custom_icon_rect;    //!< 用户自定义不同导航模式下显示的位置
    awk_navi_icon_type icon_type;           //!< 图标类型，比如转向箭头。不支持自定义
    uint32_t icon_id;                       //!< 图标id，根据不同的图标类型，返回对应的ID
} awk_navi_icon;

/**
 * @brief 车道线数据信息
 *
 */
typedef struct _awk_navi_lane_info_t {
    int32_t *lane_back_info;                //!< 车道背景信息
    size_t lane_back_count;                 //!< 车道背景数量
    int32_t *lane_select_info;              //!< 车道前景信息
    size_t lane_select_count;               //!< 车道背景数量
    char *extData;                          //!< 扩展字段
} awk_navi_lane_info_t;

/**
 * @brief 不同类型导航下，需传入的组件 size
 */
typedef struct _awk_navi_type_rect_t {
    awk_navi_rect_area_t walk_rect;         //!< 步行
    awk_navi_rect_area_t ride_rect;         //!< 骑行
    awk_navi_rect_area_t drive_rect;        //!< 驾车
} awk_navi_type_rect_t;

/**
 * @brief 光柱图样式
 *
 */
typedef struct _awk_navi_traffi_bar_style {
    uint32_t remain_distance_color;         //!< 剩余距离的绘制颜色
    uint32_t drive_distance_color;          //!< 已行驶距离的绘制颜色
    awk_navi_rect_area_t via_style;         //!< 途经点位置(配置时设置为放在光柱图起点处的位置)和宽高配置
    bool delete_arrived_via;                //!< 是否删除经过的途经点，默认false
} awk_navi_traffi_bar_style;

/**
 * @brief 图标 + 文字标签
 */
typedef struct _awk_navi_icon_label {
    awk_navi_rect_area_t icon_rect;                 //!< 图标尺寸
    awk_navi_scene_rect_area_t custom_icon_rect;    //!< 用户自定义不同导航模式下显示的位置
    awk_navi_label label;                    //!< 主标签,显示提示信息
} awk_navi_icon_label;

/**
 * @brief 导航信息卡片，包含一个图片，两行文本。
 *
 */
typedef struct _awk_navi_info_card_component {
    awk_navi_icon icon;                              //!< icon
    awk_navi_label distance_label;                   //!< 距离
    awk_navi_label unit_label;                       //!< 单位
    awk_navi_label turn_label;                       //!< 转向
    awk_navi_label road_label;                       //!< 道路名字
    bool hidden;                            //!< 是否隐藏，默认false
} awk_navi_info_card_component;

/**
 * @brief 脉速表组件
 */
typedef struct _awk_navi_speed_component {
    awk_navi_label speed_label;                         //!< 速度
    awk_navi_label unit_label;                          //!< 单位
    bool hidden;                                        //!< 是否隐藏，默认false
} awk_navi_speed_component;

/**
 * @brief 剩余距离组件
 */
typedef struct _awk_navi_remain_distance_component {
    awk_navi_label remain_distance_label;               //!< 剩余距离
    awk_navi_label unit_label;                          //!< 单位
    bool hidden;                                        //!< 是否隐藏，默认false
} awk_navi_remain_distance_component;

/**
 * @brief 剩余时间组件
 */
typedef struct _awk_navi_remain_time_component {
    awk_navi_label big_time_label;                   //!< 天/小时
    awk_navi_label big_unit_label;          //!< 单位，天/小时
    awk_navi_label small_time_label;                  //!< 分钟
    awk_navi_label small_unit_label;        //!< 单位，分钟
    bool hidden;                            //!< 是否隐藏，默认false
} awk_navi_remain_time_component;

/**
 * @brief 后方来车组件
 */
typedef struct _awk_navi_rear_vehicle_component {
    awk_navi_rect_area_t icon_rect;                 //!< 图标尺寸
    awk_navi_scene_rect_area_t custom_icon_rect;    //!< 用户自定义不同导航模式下显示的位置
    awk_navi_label label;                    //!< 主标签,显示提示信息
    bool hidden;                                    //!< 是否隐藏，默认false
} awk_navi_rear_vehicle_component;

/**
 * @brief 红绿灯倒计时组件
 */
typedef struct _awk_navi_traffic_signal_info_component {
    awk_navi_icon_label icon_label;
    awk_navi_label count_down_label;            //!< 倒计时
    awk_navi_label unit_label;                  //!< 单位 s
    bool hidden;                                //!< 是否隐藏，默认false
} awk_navi_traffic_signal_info_component;

/**
 * @brief 车道线信息
 * 0-直行; 1-左转; 2-直行和左转; 3-右转;
 * 4-直行和右转; 5-左转掉头; 6-左转和右转; 7-直行和左转和右转;
 * 8-右转掉头; 9-直行和左转掉头; 10-直行和右转掉头; 11-左转和左转掉头;
 * 12-右转和右转掉头; 13-直行左侧道路变宽; 14-左转和左转掉头左侧变宽; 16-直行和左转和左掉头;
 * 17-右转和左掉头; 18-左转和左掉头和右转; 19-直行和右转和左掉头; 20-左转和右掉头; 21-公交车道; 23-可变车道;
 * 255-只会出现在laneSelectInfo，表示目前规划的路径，不可以走这个车道
 *
 * 示例：
 * 车道背景信息，例如：@"1|0|0|4"，表示当前道路有4个车道，分别为"左转|直行|直行|右转+直行"
 * 车道前景信息，其个数一定和车道背景信息一样，例如：@"255|0|0|0"，表示选择了当前道路的第2、3、4三个直行车道。
 *  custom_text_rect：所有车道线该展示的区域
 *
 */
typedef struct _awk_navi_lane_component {
    awk_navi_rect_area_t rect;                      //!< 位置及大小
    awk_navi_scene_rect_area_t custom_text_rect;    //!< 用户自定义不同导航模式下显示的位置
    float alpha;                                    //!< 透明度，默认1.0。取值范围 [0.0, 1.0]
    awk_navi_lane_info_t lane_info;                 //!< 车道线信息
    float width;                                    //!< 单个车道线的宽度
    float height;                                   //!< 单个车道线的高度
    bool hidden;                                    //!< 是否隐藏，默认false
} awk_navi_lane_component;

/**
 * @brief 光柱图组件
 *
 */
typedef struct _awk_navi_traffic_bar_component {
    awk_navi_rect_area_t remain_distance_rect;           //!< 剩余距离位置及大小
    awk_navi_rect_area_t drive_distance_rect;            //!< 已行驶距离位置及大小
    awk_navi_traffi_bar_style style;                     //!< 样式
    awk_navi_type_rect_t car_rect;                       //!< 车标 rect，骑行、步行、驾车三种模式的 size
    awk_navi_rect_area_t *via_info;                      //!< 途经点信息
    size_t via_count;                                    //!< 途经点个数
    bool hidden;                                         //!< 是否隐藏，默认否
    awk_navi_type type;                                  //!< 当前导航类型，骑行、步行、驾车
} awk_navi_traffic_bar_component;

/**
 * @brief 北向上组件
 */
typedef struct _awk_navi_north_up_component {
    awk_navi_rect_area_t icon_rect;                 //!< 图标尺寸
    awk_navi_scene_rect_area_t custom_icon_rect;    //!< 用户自定义不同导航模式下显示的位置
    awk_navi_label label;                    //!< 主标签,显示提示信息
    bool hidden;                                    //!< 是否隐藏，默认false
} awk_navi_north_up_component;

/**
 * @brief 红绿灯数量组件
 */
typedef struct _awk_navi_traffic_num_component {
    awk_navi_rect_area_t icon_rect;                 //!< 图标尺寸
    awk_navi_scene_rect_area_t custom_icon_rect;    //!< 用户自定义不同导航模式下显示的位置
    awk_navi_label label;                    //!< 主标签,显示提示信息
    bool hidden;                                    //!< 是否隐藏，默认false
} awk_navi_traffic_num_component;

/**
 * @brief 导航自定义 View 数据回调
 */
typedef struct _awk_navi_view_callback_t awk_navi_view_callback_t;
struct _awk_navi_view_callback_t {

    /**
     * @brief 剩余距离变更回调函数指针
     * @param remain_distance 剩余距离组件
     */
    void (*update_remain_distance)(awk_navi_remain_distance_component remain_distance);

    /**
     * @brief 剩余时间变更回调函数指针
     * @param remian_time 剩余时间组件
     */
    void (*update_remain_time)(awk_navi_remain_time_component remian_time);

    /**
     * @brief 光柱图变更回调函数指针
     * @param bar 光柱图组件
     */
    void (*update_traffic_bar)(awk_navi_traffic_bar_component bar);

    /**
     * @brief 导航信息卡片变更回调函数指针
     * @param navi_info_card 导航信息卡片组件
     */
    void (*update_navi_info_card)(awk_navi_info_card_component navi_info_card);

    /**
     * @brief 速度变更回调函数指针
     * @param speed_info 速度信息组件
     */
    void (*update_speed_info)(awk_navi_speed_component speed_info);

    /**
     * @brief 红绿灯信息变更回调函数指针
     * @param traffic_signal 红绿灯信号组件
     */
    void (*update_traffic_signal)(awk_navi_traffic_signal_info_component traffic_signal);

    /**
     * @brief 后方来车提醒回调函数指针
     * @param rear_vehicle 后方来车组件
     */
    void (*update_rear_vehicle)(awk_navi_rear_vehicle_component rear_vehicle);

    /**
     * @brief 北向上变更回调函数指针
     */
    void (*update_north_up)(awk_navi_north_up_component north_up);

    /**
     * @brief 车道线信息变更回调函数指针
     * @param lane 车道线组件
     */
    void (*update_lane)(awk_navi_lane_component lane);

    /**
     * @brief 红绿灯数量信息
     * @param traffic_light_num 红绿灯数量组件
     */
    void (*update_traffic_light_num)(awk_navi_traffic_num_component traffic_light_num);
};

typedef void (*measure_text_callback)(const char* text, const awk_navi_text_style* style,
                                      float *width, float *ascender, float *descender);
/**
 * @brief 导航自定义View配置信息
 *
 */
typedef struct _awk_navi_view_config_t {
    bool should_autorotate_car;                                 //!< 是否允许内部来旋转车标，默认为false
    bool show_ui_elements;                                      //!< 是否显示界面元素,控制除底图、路线的所有元素，默认false
    bool show_grey_after_pass;                                  //!< 走过的路线是否置灰，默认false
    uint32_t locked_zoom_level;                                 //!< 锁车态默认的zoomLevel
    awk_navi_tracking_mode_type tracking_mode;                  //!< 跟随模式，0 正北朝上，1 车头朝上，2 路线朝上。默认正北朝上
    bool ignore_navi_data_tracking_mode;                        //!< 是否忽略导航数据中的模式切换操作(AWK_NAVI_DATA_TYPE_TRACKING_MODE_INFO)，默认false
    awk_navi_show_mode_type show_mode;                          //!< 显示模式，1 锁车态，2 全览态， 3 普通态
    awk_navi_type navi_type;                                    //!< 导航类型，1 驾车，2 骑行（自行车）， 3 步行， 4 骑行（电动车）
    awk_navi_locked_overlay_type locked_overlay_type;           //!< 锁车态顶部展示样式，0 未知，1 地图，2 速度
    awk_rect_area_t locked_map_rect_area;                       //!< 锁车态地图 rect
    awk_rect_area_t overview_map_rect_area;                     //!< 全览态地图 rect
    awk_edge_insets_t overview_edge_insets;                     //!< 全览态下地图边距设置
    awk_navi_info_card_component turn_info_card;                //!< 转向信息卡片组件
    awk_navi_speed_component speed;                             //!< 脉速表组件
    awk_navi_remain_distance_component remain_distance;         //!< 剩余距离组件
    awk_navi_remain_time_component remain_time;                 //!< 剩余时间组件
    awk_navi_rear_vehicle_component rear_appr_vehicle_tips;     //!< 后方来车提示信息组件
    awk_navi_traffic_signal_info_component traffic_signal_tips; //!< 红绿灯倒计时提示信息组件
    awk_navi_lane_component navi_lane;                          //!< 车道线组件
    awk_navi_traffic_bar_component traffic_bar;                 //!< 光柱图组件
    awk_navi_north_up_component north_up;                       //!< 北向上组件
    awk_navi_traffic_num_component traffic_light;               //!< 红绿灯数量组件
    int32_t overlay_marker_priority;                            //!< 绘制优先级
    awk_map_point_overlay_t start_point_overlay;                //!< 起点overlay（必须设置）
    awk_map_point_overlay_t end_point_overlay;                  //!< 终点overlay（必须设置）
    awk_map_point_overlay_marker_t way_point_icon;              //!< 途经点marker（必须设置）
    awk_map_point_overlay_t car_overlay;                        //!< 车标overlay（必须设置）
    awk_map_polyline_overlay_t main_line_overlay;               //!< 主路线overlay（必须设置），normal_marker为未走过路线颜色，focus_marker为已走过路线颜色
    awk_map_polyline_overlay_t back_line_overlay;               //!< 备选路线overlay（必须设置）
    awk_navi_view_callback_t view_callback;                     //!< 导航自定义 View 数据回调
    measure_text_callback measure_text;                         //!< 文字测量回调（必须设置）
} awk_navi_view_config_t;

/**
 * @brief 导航配置信息
 *
 */
typedef struct _awk_navi_config_t {
    awk_map_point_overlay_t car_overlay;            //!< 车标overlay
    awk_memory_adapter_t memory_adapter;            //!< 内存相关代理
    awk_fast_memory_adapter_t fast_memory_adapter;  //!< 内存相关代理(针对大内存进行优化)
} awk_navi_config_t;

/**
 * @brief 道路等级枚举
 *
 */
typedef enum _awk_road_class {
    /**
     * @brief 高速公路
     *
     */
    AWK_ROAD_CLASS_HIGH_WAY = 0,

    /**
     * @brief 国道
     *
     */
    AWK_ROAD_CLASS_NATIONAL = 1,

    /**
     * @brief 省道
     *
     */
    AWK_ROAD_CLASS_PROVINCIAL = 2,

    /**
     * @brief 县道
     *
     */
    AWK_ROAD_CLASS_COUNTY = 3,

    /**
     * @brief 乡公路
     *
     */
    AWK_ROAD_CLASS_VILLAGE = 4,

    /**
     * @brief 县乡村内部道路
     *
     */
    AWK_ROAD_CLASS_COUNTY_INTERNAL = 5,

    /**
     * @brief 主要大街、城市快速道
     *
     */
    AWK_ROAD_CLASS_MAIN_STREET = 6,

    /**
     * @brief 主要道路
     *
     */
    AWK_ROAD_CLASS_MAIN = 7,

    /**
     * @brief 次要道路
     *
     */
    AWK_ROAD_CLASS_MINOR = 8,

    /**
     * @brief 普通道路
     *
     */
    AWK_ROAD_CLASS_NORMAL = 9,

    /**
     * @brief 非导航道路
     *
     */
    AWK_ROAD_CLASS_NOT_NAVI = 10
} awk_road_class;

/**
 * @brief 道路形态枚举
 *
 */
typedef enum _awk_form_way {
    AWK_FORM_WAY_NONE = 0,               //!< 无效
    AWK_FORM_WAY_MAIN = 1,               //!< 主路
    AWK_FORM_WAY_INTERNAL = 2,           //!< 路口内部道路
    AWK_FORM_WAY_JCT = 3,                //!< JCT道路
    AWK_FORM_WAY_ROUNDABOUT = 4,         //!< 环岛
    AWK_FORM_WAY_REST_AREA = 5,          //!< 服务区
    AWK_FORM_WAY_RAMP = 6,               //!< 匝道
    AWK_FORM_WAY_SIDE = 7,               //!< 辅路
    AWK_FORM_WAY_RAMP_JCT = 8,           //!< 匝道与JCT
    AWK_FORM_WAY_EXIT = 9,               //!< 出口
    AWK_FORM_WAY_ENTRANCE = 10,          //!< 入口
    AWK_FORM_WAY_TURN_RIGHT_A = 11,      //!< A类右转专用道
    AWK_FORM_WAY_TURN_RIGHT_B = 12,      //!< B类右转专用道
    AWK_FORM_WAY_TURN_LEFT_A = 13,       //!< A类左转专用道
    AWK_FORM_WAY_TURN_LEFT_B = 14,       //!< B类左转专用道
    AWK_FORM_WAY_NORMAL = 15,            //!< 普通道路
    AWK_FORM_WAY_TURN_BOTH = 16,         //!< 左右转专用道
    AWK_FORM_WAY_REST_JCT = 53,          //!< 服务区与JCT
    AWK_FORM_WAY_REST_RAMP = 56,         //!< 服务区与匝道
    AWK_FORM_WAY_REST_RAMP_JCT = 58      //!< 服务区与匝道以及JCT
} awk_form_way;

/**
 * @brief 路况状态枚举
 *
 */
typedef enum _awk_route_status {
    AWK_ROUTE_STATUS_UNKNOWN = 0,         //!< 未知状态
    AWK_ROUTE_STATUS_SMOOTH = 1,          //!< 通畅
    AWK_ROUTE_STATUS_SLOW = 2,            //!< 缓行
    AWK_ROUTE_STATUS_JAM = 3,             //!< 阻塞
    AWK_ROUTE_STATUS_SERIOUS_JAM = 4,     //!< 严重阻塞
    AWK_ROUTE_STATUS_DEFAULT = 5,         //!< 默认路况（内部道路）
    AWK_ROUTE_STATUS_FINE_OPEN = 6        //!< 极其畅通
} awk_route_status;

/**
 * @brief 道路类型枚举
 *
 */
typedef enum _awk_link_type {
    AWK_LINK_TYPE_NORMAL = 0,            //!< 普通道路
    AWK_LINK_TYPE_FAIRWAY = 1,           //!< 航道
    AWK_LINK_TYPE_UNDERPASS = 2,         //!< 隧道
    AWK_LINK_TYPE_BRIDGE = 3,            //!< 桥梁
    AWK_LINK_TYPE_ELEVATED = 4,          //!< 高架路
    AWK_LINK_TYPE_NULL = -1              //!< 无效
} awk_link_type;

/**
 * @brief 道路所有权类型枚举
 *
 */
typedef enum _awk_ownership_type {
    AWK_OWNERSHIP_PUBLIC = 0,            //!< 公共道路
    AWK_OWNERSHIP_INTERNAL = 1,          //!< 内部道路
    AWK_OWNERSHIP_PRIVATE = 2,           //!< 私有道路
    AWK_OWNERSHIP_UNDERGROUND = 3,       //!< 地下停车场道路
    AWK_OWNERSHIP_3D_PARK = 4            //!< 立体停车场道路
} awk_ownership_type;

/**
 * @brief 电子眼类型枚举
 *
 */
typedef enum _awk_camera_type {
    AWK_CAMERA_TYPE_SPEED = 0,           //!< 测速摄像头
    AWK_CAMERA_TYPE_SURVEILLANCE = 1,    //!< 监控摄像头
    AWK_CAMERA_TYPE_RED_LIGHT = 2,       //!< 闯红灯摄像头
    AWK_CAMERA_TYPE_VIOLATION = 3,       //!< 违章摄像头
    AWK_CAMERA_TYPE_BUS_LANE = 4,        //!< 公交专用道摄像头
    AWK_CAMERA_TYPE_EMERGENCY = 5,       //!< 应急车道摄像头
    AWK_CAMERA_TYPE_BICYCLE = 6,         //!< 非机动车道摄像头
    AWK_CAMERA_TYPE_INTERVAL_START = 8,  //!< 区间测速起点
    AWK_CAMERA_TYPE_INTERVAL_END = 9,    //!< 区间测速终点
    AWK_CAMERA_TYPE_MOBILE = 10,         //!< 流动测速
    AWK_CAMERA_TYPE_ETC = 11             //!< ETC收费
} awk_camera_type;

/**
 * @brief 路线图标点类型枚举
 *
 */
typedef enum _awk_route_icon_point_type {
    AWK_ROUTE_ICON_POINT_FOOT = 0,        //!< 步行扎点
    AWK_ROUTE_ICON_POINT_VEHICLE = 1,     //!< 汽车轮渡
    AWK_ROUTE_ICON_POINT_MANNED = 2,      //!< 载人轮渡
    AWK_ROUTE_ICON_POINT_NULL = -1        //!< 无效类型
} awk_route_icon_point_type;

/**
 * @brief 道路设施类型枚举
 *
 */
typedef enum _awk_facility_type {
    AWK_FACILITY_NULL = 0,               //!< 无
    AWK_FACILITY_LEFT_MERGE = 1,         //!< 左侧合流
    AWK_FACILITY_RIGHT_MERGE = 2,        //!< 右侧合流
    AWK_FACILITY_SHARP_TURN = 3,         //!< 急转弯
    AWK_FACILITY_REVERSE_TURN = 4,       //!< 反向转弯
    AWK_FACILITY_LINKING_TURN = 5,       //!< 连续转弯
    AWK_FACILITY_ACCIDENT_AREA = 6,      //!< 事故多发地
    AWK_FACILITY_FALLING_ROCKS = 7,      //!< 注意落石
    AWK_FACILITY_RAILWAY = 8,            //!< 铁路道口
    AWK_FACILITY_SLIPPERY = 9,           //!< 易滑
    AWK_FACILITY_MAX_SPEED = 10,         //!< 最大限速标志
    AWK_FACILITY_MIN_SPEED = 11,         //!< 最小限速标志
    AWK_FACILITY_VILLAGE = 12,           //!< 村庄
    AWK_FACILITY_LEFT_NARROW = 13,       //!< 左侧变窄
    AWK_FACILITY_RIGHT_NARROW = 14,      //!< 右侧变窄
    AWK_FACILITY_BOTH_NARROW = 15,       //!< 两侧变窄
    AWK_FACILITY_CROSSWIND = 16,         //!< 横风区
    AWK_FACILITY_TRUCK_HEIGHT = 81,      //!< 货车限高
    AWK_FACILITY_TRUCK_WIDTH = 82,       //!< 货车限宽
    AWK_FACILITY_TRUCK_WEIGHT = 83,      //!< 货车限重
    AWK_FACILITY_CHECK_POINT = 91        //!< 货车检查站
} awk_facility_type;

/**
 * @brief 区间测速动态信息
 *
 */
typedef struct _awk_interval_camera_dynamic_info_t {
    int32_t length;                  //!< 区间总长度
    int32_t remain_distance;         //!< 剩余长度
    int32_t average_speed;           //!< 平均速度
    int32_t reasonable_speed;        //!< 建议速度
} awk_interval_camera_dynamic_info_t;

/**
 * @brief 电子眼信息
 *
 */
typedef struct _awk_camera_info_t {
    awk_camera_type type;                               //!< 类型
    int32_t speed_limit;                                //!< 限速值
    awk_map_coord2d_t location;                         //!< 位置坐标
    int32_t distance;                                   //!< 距离
    awk_interval_camera_dynamic_info_t interval_info;   //!< 区间测速信息
} awk_camera_info_t;

/**
 * @brief 导航路段结构体
 *
 */
typedef struct _awk_navi_link_t {
    awk_map_coord2d_t *coordinates;    //!< 路段所有坐标点
    size_t coord_count;               //!< 坐标点数量
    int32_t length;                   //!< 路段长度(米)
    int32_t time;                     //!< 预计时间(秒)
    char *road_name;                  //!< 道路名称
    awk_road_class road_class;        //!< 道路等级
    awk_form_way form_way;            //!< 道路形态
    bool has_traffic_light;           //!< 是否有红绿灯
    awk_route_status traffic_status;  //!< 路况状态
    int32_t traffic_fine_status;      //!< 详细交通状态
    awk_link_type link_type;          //!< Link的类型
    awk_ownership_type ownership_type;//!< Link的ownership类型
} awk_navi_link_t;

/**
 * @brief 路线标签
 *
 */
typedef struct _awk_route_label_t {
    int32_t type;                    //!< 标签类型
    char *content;                   //!< 标签内容
} awk_route_label_t;

/**
 * @brief 限行信息
 *
 */
typedef struct _awk_restriction_info_t {
    int32_t title_type;              //!< 限行类型
    char *title;                     //!< 标题
    char *tips;                      //!< 提示信息
    int32_t city_code;               //!< 城市代码
} awk_restriction_info_t;

/**
 * @brief 全路线剩余ETA信息
 */
typedef struct _awk_navi_route_eta_info_t {
    int32_t remain_distance;         //!< 剩余距离(单位:米)
    int32_t remain_time;             //!< 剩余时间(单位:秒)
} awk_navi_route_eta_info_t;

/**
 * @brief 当前路段剩余ETA信息
 */
typedef struct _awk_navi_segment_eta_info_t {
    int32_t remain_distance;         //!< 当前路段剩余距离(单位:米)
} awk_navi_segment_eta_info_t;

/**
 * @brief 事件提醒信息
 */
typedef struct _awk_navi_event_remind_info_t {
    awk_navi_icon_type turn_action;  //!< 转向动作类型
    char *turn_tip_text;             //!< 转向提示文字信息
} awk_navi_event_remind_info_t;

/**
 * @brief 导航指引信息
 * @note 包含当前道路名称、转向指令提示、方向信息、剩余距离和时间等完整导航信息
 *       整合了原 awk_navi_event_remind_info_t 和 awk_navi_segment_eta_info_t 的信息
 */
typedef struct _awk_navi_guide_info_t {
    char *current_road_name;         //!< 当前道路名称
    char *next_road_name;            //!< 下一条道路名称
    awk_navi_icon_type icon_type;    //!< 转向图标类型（方向信息）
    char *turn_tip_text;             //!< 转向提示文字（如："左转"、"右转"等简短提示）
    char *instruction;               //!< 导航指令文本（完整的导航指令，对应 step_info 的 instruction）
    int32_t segment_remain_distance; //!< 当前路段剩余距离(单位:米)
    int32_t segment_remain_time;     //!< 当前路段剩余时间(单位:秒)
    int32_t route_remain_distance;   //!< 全路线剩余距离(单位:米)
    int32_t route_remain_time;       //!< 全路线剩余时间(单位:秒)
} awk_navi_guide_info_t;

/**
 * @brief 导航总结信息
 * @note 包含导航过程中的统计信息：总实际时间、走过的总路程、平均速度
 */
typedef struct _awk_navi_summary_info_t {
    int32_t total_actual_time;       //!< 导航总实际时间(单位:秒)
    int32_t total_distance;          //!< 走过的总路程(单位:米)
    int32_t average_speed;           //!< 平均速度(单位:km/h)
} awk_navi_summary_info_t;

/**
 * @brief 交通状态
 *
 */
typedef struct _awk_traffic_status_t {
    awk_route_status status;         //!< 路况状态
    int32_t fine_status;             //!< 详细状态
    int32_t length;                  //!< 路段长度
} awk_traffic_status_t;

/**
 * @brief 路段分组
 *
 */
typedef struct _awk_group_segment_t {
    char *group_name;                //!< 分组名称
    int32_t distance;                //!< 距离
    int32_t toll;                    //!< 收费金额
    int32_t start_segment_id;        //!< 起始段ID
    int32_t segment_count;           //!< 段数量
    bool is_waypoint;                //!< 是否途经点
} awk_group_segment_t;

/**
 * @brief 禁行信息
 *
 */
typedef struct _awk_forbidden_info_t {
    int32_t type;                     //!< 禁行类型
    char *vehicle_type;               //!< 车辆类型
    awk_map_coord2d_t location;       //!< 位置
    char *time_desc;                  //!< 时间描述
    char *road_name;                  //!< 道路名称
} awk_forbidden_info_t;

/**
 * @brief 路线图标点
 *
 */
typedef struct _awk_route_icon_point_t {
    awk_route_icon_point_type type;   //!< 类型
    awk_map_coord2d_t location;       //!< 位置
} awk_route_icon_point_t;

/**
 * @brief 道路设施信息
 *
 */
typedef struct _awk_road_facility_info_t {
    awk_facility_type type;           //!< 设施类型
    awk_map_coord2d_t location;       //!< 位置
    char *road_name;                  //!< 道路名称
} awk_road_facility_info_t;

/**
 * @brief 交通事件信息
 *
 */
typedef struct _awk_traffic_incident_info_t {
    char *title;                      //!< 标题
    awk_map_coord2d_t location;       //!< 位置
    int32_t title_type;               //!< 事件类型
} awk_traffic_incident_info_t;

/**
 * @brief 途经点信息
 *
 */
typedef struct _awk_way_point_info_t {
    char *mid;                        //!< POI ID
    awk_map_coord2d_t location;       //!< 位置
    uint64_t segment_index;           //!< 段索引
    uint64_t point_index;             //!< 点索引
} awk_way_point_info_t;

/**
 * @brief 导航引导段
 *
 */
typedef struct _awk_guide_segment_t {
    awk_navi_icon_type icon_type;    //!< 图标类型
    char *detailed_desc;             //!< 详细描述
    bool is_waypoint;                //!< 是否途经点
} awk_guide_segment_t;

/**
 * @brief 导航引导组
 *
 */
typedef struct _awk_guide_group_t {
    char *group_name;                //!< 组名称
    int32_t distance;                //!< 距离
    awk_navi_icon_type icon_type;    //!< 图标类型
    int32_t time;                    //!< 时间
    awk_map_coord2d_t location;       //!< 位置
    awk_guide_segment_t *segments;   //!< 引导段数组
    size_t segment_count;            //!< 引导段数量
    int32_t traffic_light_count;     //!< 红绿灯数量
} awk_guide_group_t;

/**
 * @brief 导航路段
 *
 */
typedef struct _awk_navi_segment_t {
    awk_map_coord2d_t *coordinates;   //!< 坐标数组
    size_t coord_count;              //!< 坐标数量
    awk_navi_link_t *links;          //!< 路段数组
    size_t link_count;               //!< 路段数量
    int32_t length;                  //!< 长度
    int32_t time;                    //!< 时间
    awk_navi_icon_type icon_type;    //!< 图标类型
    int32_t charge_length;           //!< 收费长度
    int32_t toll_cost;               //!< 收费金额
    int32_t traffic_light_count;     //!< 红绿灯数量
    bool is_waypoint;                //!< 是否途经点
} awk_navi_segment_t;

/**
 * @brief 导航路线
 *
 */
typedef struct _awk_navi_route_t {
    int32_t length;                                  //!< 总长度 since 1.0.0
    int32_t time;                                    //!< 总时间 since 1.0.0
    awk_navi_point_bounds_t bounds;                  //!< 矩形区域 since 1.0.0
    awk_map_coord2d_t center;                        //!< 中心点 since 1.0.0
    awk_map_coord2d_t *coordinates;                  //!< 坐标数组
    size_t coord_count;                              //!< 坐标数量
    awk_map_coord2d_t start;                         //!< 起点 since 1.0.0
    awk_map_coord2d_t end;                           //!< 终点 since 1.0.0
    awk_navi_segment_t *segments;                    //!< 导航段数组 since 1.0.0
    size_t segment_count;                            //!< 导航段数量 since 1.0.0
    awk_camera_info_t *cameras;                      //!< 电子眼数组
    size_t camera_count;                             //!< 电子眼数量
    awk_route_label_t *labels;                       //!< 标签数组
    size_t label_count;                              //!< 标签数量
    int32_t toll_cost;                               //!< 总收费
    awk_restriction_info_t restriction;              //!< 限行信息
    awk_traffic_status_t *traffic;                   //!< 交通状态数组
    size_t traffic_count;                            //!< 交通状态数量
    awk_group_segment_t *groups;                     //!< 分组数组
    size_t group_count;                              //!< 分组数量
    int32_t *city_codes;                             //!< 城市代码数组
    size_t city_count;                               //!< 城市数量
    awk_map_coord2d_t *traffic_lights;               //!< 红绿灯位置数组
    size_t light_count;                              //!< 红绿灯数量
    awk_forbidden_info_t *forbidden;                 //!< 禁行信息数组
    size_t forbidden_count;                          //!< 禁行信息数量
    awk_road_facility_info_t *facilities;            //!< 设施信息数组
    size_t facility_count;                           //!< 设施数量
    awk_route_icon_point_t *icon_points;             //!< 图标点数组
    size_t icon_point_count;                         //!< 图标点数量
    awk_traffic_incident_info_t *incidents;          //!< 事件信息数组
    size_t incident_count;                           //!< 事件数量
    awk_way_point_info_t *waypoints;                 //!< 途经点信息数组 since 1.0.0
    size_t waypoint_count;                           //!< 途经点数量 since 1.0.0
    int32_t *style_indexes;                          //!< 样式索引数组
    size_t style_count;                              //!< 样式数量
    uint64_t route_id;                               //!< 路线ID since 1.0.0
    awk_guide_group_t *guide_groups;                 //!< 引导组数组
    size_t guide_group_count;                        //!< 引导组数量
    char *extData;                                   //!< 扩展字段
} awk_navi_route_t;


/**
 * @brief 导航路线映射表
 */
typedef struct _awk_navi_route_map {
    uint64_t route_id;               //!< 路线ID
    awk_navi_route_t route;          //!< ID对应的路线
} awk_navi_route_map_t;

/**
 * @brief 导航路线组
 *
 */
typedef struct _awk_navi_route_group_t {
    uint64_t current_route_id;        //!< 当前路线ID
    awk_navi_route_t current_route;   //!< 当前路线
    uint64_t *route_ids;              //!< 路线ID数组
    size_t route_id_count;            //!< 路线ID数量
    awk_navi_route_map_t *routes;     //!< 路线数组
    size_t route_count;               //!< 路线数量
} awk_navi_route_group_t;

/**
 * @brief 导航数据类型枚举
 *
 */
typedef enum _awk_navi_data_type {
    AWK_NAVI_DATA_TYPE_NONE = 0,                         //!< 无
    AWK_NAVI_DATA_TYPE_CALC_SUCCESS = 1,                 //!< 算路成功 since 1.0.0
    AWK_NAVI_DATA_TYPE_UPDATE_ROUTE_GROUP = 2,           //!< 路线数据更新 since 1.0.0
    AWK_NAVI_DATA_TYPE_CALC_FAILED = 3,                  //!< 算路失败 since 1.0.0
    AWK_NAVI_DATA_TYPE_UPDATE_NAVI_INFO = 4,             //!< 行中导航信息 since 1.0.0
    AWK_NAVI_DATA_TYPE_UPDATE_TURN_ICON = 5,             //!< 导航中的转向图标更新
    AWK_NAVI_DATA_TYPE_UPDATE_NEXT_TURN_ICON = 6,        //!< 导航中的下下个转向图标更新
    AWK_NAVI_DATA_TYPE_START_NAVI = 7,                   //!< 开始导航（第一次有路线真正开始导航）since 1.0.0
    AWK_NAVI_DATA_TYPE_PLAY_NAVI_SOUND = 8,              //!< 播报导航信息
    AWK_NAVI_DATA_TYPE_ARRIVED_WAY_POINT = 9,            //!< 到达途经点 since 1.0.0
    AWK_NAVI_DATA_TYPE_SHOW_REAR_APPR_VEHICLE = 10,      //!< 后方来车提醒 since 1.0.0
    AWK_NAVI_DATA_TYPE_HIDE_REAR_APPR_VEHICLE = 11,      //!< 后方来车提醒信息隐藏 since 1.0.0
    AWK_NAVI_DATA_TYPE_SHOW_TRAFFIC_SIGNAL = 12,         //!< 红绿灯倒计时，实时更新 since 1.0.0
    AWK_NAVI_DATA_TYPE_HIDE_TRAFFIC_SIGNAL = 13,         //!< 红绿灯倒计时信息隐藏 since 1.0.0
    AWK_NAVI_DATA_TYPE_SHOW_LANE_INFO = 14,              //!< 车道线数据 since 1.0.0
    AWK_NAVI_DATA_TYPE_HIDE_LANE_INFO = 15,              //!< 车道线隐藏 since 1.0.0
    AWK_NAVI_DATA_TYPE_UPDATE_NAVI_LOCATION = 16,        //!< 定位信息 since 1.0.0
    AWK_NAVI_DATA_TYPE_TRAFFIC_BAR_INFO = 17,            //!< 光柱图信息
    AWK_NAVI_DATA_TYPE_TRACKING_MODE_INFO = 18,          //!< 跟随模式 since 1.0.0
    AWK_NAVI_DATA_TYPE_RESET = 19,                       //!< 重置
    AWK_NAVI_DATA_TYPE_HIGH_LIGHT_CHANGED = 20,          //!< 高亮路线变更 since 1.0.0
    AWK_NAVI_DATA_TYPE_STOP_NAVI = 100,                  //!< 结束导航 since 1.0.0
    AWK_NAVI_DATA_TYPE_ARRIVED_DESTINATION = 200         //!< 到达目的地 since 1.0.0
} awk_navi_data_type;

/**
 * @brief 数据来源
 */
typedef enum _awk_navi_data_source {
    AWK_NAVI_DATA_SOURCE_OPEN = 0,                     //!< 用户 App 内集成开平 SDK，并导航
    AWK_NAVI_DATA_SOURCE_SELF_NAVI = 1,                //!< 数据来自自导航
    AWK_NAVI_DATA_SOURCE_AMAP = 2,                     //!< 数据来自 AMap
    AWK_NAVI_DATA_SOURCE_USER = 3                      //!< 数据来自用户
} awk_navi_data_source;

/**
 * @brief 导航数据信息
 *
 */
typedef struct _awk_navi_data_info_t {
    awk_navi_data_source source;     //!< 数据来源
} awk_navi_data_info_t;

/**
 * @brief 导航数据结构体
 *
 */
typedef struct _awk_navi_data_t {
    awk_navi_data_type type;     //!< 数据类型
    awk_navi_data_source source; //!< 数据来源
    uint8_t *data;               //!< 数据内容
    size_t len;                  //!< 数据长度
    char *version;               //!< 数据协议版本
} awk_navi_data_t;

/**
 * @brief 转向图标信息
 *
 */
typedef struct _awk_navi_turn_info_t {
    awk_navi_icon_type icon_type;       //!< 导航段转向图标类型 since 1.0.0
    char *extData;                      //!< 扩展字段
} awk_navi_turn_info_t;

/**
 * @brief 开始导航信息
 *
 */
typedef struct _awk_start_navi_info_t {
    awk_navi_mode_type navi_mode;       //!< 导航模式：没有开始导航、实时导航、模拟导航
    awk_navi_type navi_type;            //!< 导航类型：无效值、驾车、骑行（自行车）、步行、骑行（电动车）
    char *extData;                      //!< 扩展字段
} awk_start_navi_info_t;

/**
 * @brief 语音播放信息
 *
 */
typedef struct _awk_navi_sound_info_t {
    awk_sound_string_type sound_type;    //!< 导航播报类型
    char *sound_string;                  //!< 语音播报内容
    char *extData;                       //!< 扩展字段
} awk_navi_sound_info_t;

/**
 * @brief 到达途经点信息
 *
 */
typedef struct _awk_navi_waypoint_info_t {
    int32_t waypoint_index;             //!< 途经点索引
    char *mid;                          //!< 途径点POI的id
    awk_map_coord2d_t point;            //!< 途径点的坐标
    char *extData;                      //!< 扩展字段
} awk_navi_waypoint_info_t;

/**
 * @brief 导航类型通知
 *
 */
typedef struct _awk_navi_type_info_t {
    awk_navi_type type;                  //!< 导航类型
} awk_navi_type_info_t;

/**
 * @brief 后方来车提醒信息
 *
 */
typedef struct _awk_navi_rear_vehicle_info_t {
    awk_navi_vehicle_type vehicle_type;     //!< 车辆类型
    char *action_id;                        //!< action_id
    bool is_end;                            //!< 是否结束
    char *extData;                          //!< 扩展字段
} awk_navi_rear_vehicle_info_t;

/**
 * @brief 红绿灯倒计时信息
 *
 */
typedef struct _awk_navi_traffic_signal_info_t {
    int32_t status;                         //!< 红绿灯红绿灯状态
    uint64_t remain_time;                   //!< 红绿灯倒计时剩余时间
    char *extData;                          //!< 扩展字段
} awk_navi_traffic_signal_info_t;

/**
 * @brief 算路成功信息
 */
typedef struct _awk_navi_data_calc_success_info {
    awk_navi_route_plan_type route_plan_type;  //!< 路径规划类型
    char *extData;                             //!< 扩展字段
} awk_navi_data_calc_success_info_t;

/**
 * @brief 算路失败信息
 */
typedef struct _awk_navi_data_calc_failed_info {
    awk_navi_route_plan_type route_plan_type;  //!< 路径规划类型
    char *calc_failed_info;                    //!< 算路失败信息（调用者负责分配和释放内存）
    char *extData;                             //!< 扩展字段
} awk_navi_data_calc_failed_info_t;

/**
 * @brief 高亮路线变更
 */
typedef struct _awk_navi_high_light_changed_info {
    uint64_t route_id;                          //!< 高亮路线 ID
    char *extData;                              //!< 扩展字段
} awk_navi_high_light_changed_info_t;

/**
 * @brief 跟随模式数据
 */
typedef struct {
    awk_navi_tracking_mode_type tracking_mode;  //!< 跟随模式
    char *extData;                              //!< 扩展字段
} awk_navi_tracking_mode_info_t;

#pragma mark 路径规划相关数据结构

/**
 * @brief 路径规划出行方式枚举（公开）
 */
typedef enum _awk_navi_travel_mode {
    AWK_NAVI_TRAVEL_MODE_WALK = 0,          //!< 步行
    AWK_NAVI_TRAVEL_MODE_BIKE = 1,          //!< 骑行（自行车）
    AWK_NAVI_TRAVEL_MODE_EBIKE = 2          //!< 电动车
} awk_navi_travel_mode;

/**
 * @brief 转向动作枚举
 */
typedef enum _awk_navi_turn_action {
    AWK_NAVI_TURN_ACTION_STRAIGHT = 0,          //!< 直行
    AWK_NAVI_TURN_ACTION_LEFT = 1,              //!< 左转
    AWK_NAVI_TURN_ACTION_RIGHT = 2,             //!< 右转
    AWK_NAVI_TURN_ACTION_LEFT_FRONT = 3,        //!< 左前方
    AWK_NAVI_TURN_ACTION_RIGHT_FRONT = 4,       //!< 右前方
    AWK_NAVI_TURN_ACTION_UTURN = 5,             //!< 掉头
    AWK_NAVI_TURN_ACTION_ARRIVE = 6             //!< 到达目的地
} awk_navi_turn_action;

/**
 * @brief 路径规划错误码
 */
typedef enum _awk_navi_route_error_t {
    AWK_NAVI_ROUTE_ERROR_NONE = 0,              //!< 无错误
    AWK_NAVI_ROUTE_ERROR_NETWORK = 1,           //!< 网络错误
    AWK_NAVI_ROUTE_ERROR_PARSE = 2,             //!< 解析错误
    AWK_NAVI_ROUTE_ERROR_CANCELED = 3,          //!< 已取消
    AWK_NAVI_ROUTE_ERROR_TIMEOUT = 4,           //!< 超时
    AWK_NAVI_ROUTE_ERROR_INVALID_PARAM = 5,     //!< 参数错误
    AWK_NAVI_ROUTE_ERROR_NO_ROUTE = 6           //!< 无路线
} awk_navi_route_error_t;

/**
 * @brief 导航步骤信息
 */
typedef struct _awk_navi_step_info_t {
    char *instruction;                          //!< 导航指令文本
    char *orientation;                          //!< 方向（东北、西南等）
    char *road_name;                            //!< 道路名称
    int32_t step_distance;                      //!< 步骤距离（米）
    int32_t duration;                           //!< 预计耗时（秒）
    awk_navi_turn_action action;                //!< 转向动作
    char *assistant_action;                     //!< 辅助动作文本
    awk_map_coord2d_t *points;                  //!< 该步骤的坐标点数组
    size_t point_count;                         //!< 坐标点数量
} awk_navi_step_info_t;

/**
 * @brief 导航路径信息
 */
typedef struct _awk_navi_path_info_t {
    int32_t distance;                           //!< 总距离（米）
    int32_t duration;                           //!< 总耗时（秒）
    awk_navi_step_info_t *steps;                //!< 步骤数组
    size_t step_count;                          //!< 步骤数量
} awk_navi_path_info_t;

/**
 * @brief 路线规划数据
 */
typedef struct _awk_navi_route_plan_data_t {
    char *origin;                               //!< 起点坐标字符串（经度,纬度）
    char *destination;                          //!< 终点坐标字符串（经度,纬度）
    awk_navi_path_info_t *paths;                //!< 路径数组（多个可选路径）
    size_t path_count;                          //!< 路径数量
    int32_t selected_path_index;                //!< 当前选中的路径索引
    awk_navi_travel_mode travel_mode;           //!< 出行方式
} awk_navi_route_plan_data_t;

/**
 * @brief 转向提示回调函数类型
 */
typedef struct _awk_navi_turn_guide_callback_t awk_navi_turn_guide_callback_t;

/**
 * @brief 转向提示信息
 */
typedef struct _awk_navi_turn_guide_info_t {
    awk_navi_icon_type action;          //!< 转向动作
    int32_t distance;                   //!< 距离转向点的距离（米）
    char *road_name;                    //!< 道路名称
    char *instruction;                  //!< 转向指令文本
} awk_navi_turn_guide_info_t;

/**
 * @brief 转向提示回调
 */
struct _awk_navi_turn_guide_callback_t {
    /**
     * @brief 转向提示回调函数
     * @param callback 回调对象
     * @param guide_info 转向提示信息
     */
    void (*on_turn_guide)(awk_navi_turn_guide_callback_t *callback, awk_navi_turn_guide_info_t guide_info);
};

/**
 * @brief 路径规划完成回调函数类型
 */
typedef struct _awk_navi_route_plan_callback_t awk_navi_route_plan_callback_t;

/**
 * @brief 路径规划结果
 */
typedef struct _awk_navi_route_plan_result_t {
    int32_t code;                               //!< 结果码，0表示成功
    char *message;                              //!< 结果消息
    awk_navi_route_plan_data_t *route_data;     //!< 路线规划数据
    awk_navi_route_plan_type type;              //!< 算路类型（使用已定义的 awk_navi_route_plan_type 枚举）
} awk_navi_route_plan_result_t;

/**
 * @brief 路径规划完成回调
 */
struct _awk_navi_route_plan_callback_t {
    /**
     * @brief 路径规划成功回调
     * @param callback 回调对象
     * @param result 规划结果
     */
    void (*on_route_plan_success)(awk_navi_route_plan_callback_t *callback, awk_navi_route_plan_result_t result);

    /**
     * @brief 路径规划失败回调
     * @param callback 回调对象
     * @param code 错误码
     * @param message 错误信息
     */
    void (*on_route_plan_failed)(awk_navi_route_plan_callback_t *callback, int32_t code, const char *message);
};

/**
 * @brief POI信息（用于路径规划）
 */
typedef struct _awk_navi_poi_info_t {
    char *poi_id;                       //!< POI ID
    char *name;                         //!< POI名称
    awk_map_coord2d_t coordinate;       //!< POI坐标
} awk_navi_poi_info_t;

/**
 * @brief 路线摘要信息（用于多路线展示）
 */
typedef struct _awk_navi_path_summary_t {
    int32_t path_index;                 //!< 路线索引
    int32_t distance;                   //!< 总距离（米）
    int32_t duration;                   //!< 预计时间（秒）
    int32_t traffic_light_count;        //!< 红绿灯数量
    char *strategy_name;                //!< 策略名称（如"推荐"、"最短"、"躲避拥堵"）
    bool is_recommended;                //!< 是否为推荐路线
} awk_navi_path_summary_t;

/**
 * @brief 位置匹配配置
 */
typedef struct _awk_navi_pos_match_config_t {
    double match_threshold;          //!< 匹路阈值（米），默认50米
    bool enable_off_route_detection; //!< 是否启用偏航检测，默认true
    double off_route_threshold;      //!< 偏航阈值（米），默认100米
} awk_navi_pos_match_config_t;

/**
 * @brief 偏航重算配置
 */
typedef struct _awk_navi_reroute_config_t {
    bool enable_auto_reroute;               //!< 是否启用自动偏航重算，默认 true
    uint32_t reroute_delay_ms;              //!< 偏航后延迟触发重算的时间（毫秒），默认 3000
    uint32_t min_reroute_interval_ms;       //!< 两次重算的最小间隔（毫秒），默认 8000
    uint32_t max_reroute_count;             //!< 单次导航最大重算次数，0表示不限制，默认 5

    // 连续偏航动态提升配置
    bool enable_consecutive_boost;          //!< 是否启用连续偏航动态提升间隔，默认 true
    uint32_t consecutive_off_route_threshold; //!< 连续偏航次数阈值，达到后提升重算间隔，默认 3
    uint32_t extended_reroute_interval_ms;  //!< 连续偏航后的扩展重算间隔（毫秒），默认 12000

    // 静止状态检测配置
    bool enable_stationary_check;           //!< 是否启用静止状态检测，默认 true
    int32_t stationary_speed_threshold;     //!< 静止速度阈值（km/h），速度低于此值视为静止，默认 1
} awk_navi_reroute_config_t;

#ifdef __cplusplus
}
#endif

#endif
