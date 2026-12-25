/*
 * @brief 导航接口
 */

#ifndef awk_navi_h
#define awk_navi_h

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include "awk_navi_defines.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _awk_navi_data_callback_t awk_navi_data_callback_t;
typedef struct _awk_navi_event_callback_t awk_navi_event_callback_t;
typedef struct _awk_navi_info_callback_t awk_navi_info_callback_t;

/**
 * @brief 初始化导航。
 * 注意：使用导航相关功能时，开发者必须先初始化此方法。
 * 调用此方法后，如果未调用awk_init_navi_view，则导航内部只回调导航数据，开发者根据回调的数据进行绘制UI。
 *
 * @param config 导航组件自定义参数
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_init_navi(awk_navi_config_t *config);

/**
 * @brief 反初始化导航。
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_uninit_navi(void);


/**
 * @brief 设置数据回调监听
 * @param callback 回调
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_add_data_callback(awk_navi_data_callback_t *callback);

/**
 * @brief 移除数据回调监听
 * @param callback 回调
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_remove_data_callback(awk_navi_data_callback_t *callback);

/**
 * @brief 设置事件回调监听
 * @param callback 回调
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_add_event_callback(awk_navi_event_callback_t *callback);

/**
 * @brief 移除事件回调监听
 * @param callback 回调
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_remove_event_callback(awk_navi_event_callback_t *callback);

/**
 * @brief 设置导航信息回调监听
 * @param callback 回调
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_add_info_callback(awk_navi_info_callback_t *callback);

/**
 * @brief 移除导航信息回调监听
 * @param callback 回调
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_remove_info_callback(awk_navi_info_callback_t *callback);

/**
 * @brief 初始化导航View。
 * 注意：导航中外部不可以操作地图，比如旋转、缩放等。如果操作会和内部的操纵冲突，会导致地图显示异常。
 *
 * @param map_id 地图id
 * @param config 导航组件自定义参数
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_init_navi_view(uint32_t map_id, awk_navi_view_config_t *view_config);

/**
 * @brief 反初始化导航View。
 *
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_uninit_navi_view(void);

/**
 * @brief 设置点覆盖物单独刷新模式。默认关闭；开启后车标点覆盖物可高频刷新，静态层会在 full render 前自动同步。
 *
 * @param enable 是否开启点覆盖物单独刷新模式
 * @return int32_t {成功返回0}
 */
int32_t awk_navi_set_point_render_split_enabled(bool enable);

/**
 * @brief 是否允许内部来旋转车标，默认为false。请注意，外部设置为false后，内部不会修改车标方向，直到再次设置为true为止。
 * @param {bool} should_autorotate 是否允许内部来旋转车标
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_should_autorotate_car(bool should_autorotate);

/**
 * @brief 设置车标角度，必须先调用awk_navi_should_autorotate_car设置为false后，外部设置的值才会生效。0度朝北，90度朝东，180度朝南，270度朝西。
 *
 * @param {float} angle 车标角度
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_set_car_angle(float angle);

/**
 * @brief 是否显示界面元素，控制除底图和路线相关的所有元素（路线相关：路线、路线上起终点、途经点等）。默认false
 *
 * @param show_ui_elements 是否显示界面元素
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_show_ui_elements(bool show_ui_elements);

/**
 * @brief 传入导航相关 pb 数据，内部会解析数据，解析失败返回 -awk_navi_data_type，返回的-10000表示外层包装的数据结构异常，-10001为反初始化后调用该接口。
 *  原则上，收到-10000、-2、-7、-20 需要重传数据
 * @param data 二进制导航数据
 * @param len 数据长度
 * @return int32_t {成功返回0, 失败返回-awk_navi_data_type}
 */
int32_t awk_navi_data(const uint8_t *data, size_t len);

/**
 * @brief 传入已解析的导航数据结构，直接处理已解析的数据，无需再次解析二进制数据
 * @param compose_data 已解析的导航数据结构
 * @param data_info 数据信息
 * @return int32_t {成功返回0, 失败返回负数错误码}
 */
int32_t awk_navi_data_parsed(const awk_navi_data_t *compose_data, const awk_navi_data_info_t *data_info);


/**
 * @brief 获取传入的map_id
 * @return int32_t {map_id}
 */
int32_t awk_navi_get_map_id(void);

/**
 * @brief 导航界面跟随模式
 * @param tracking_mode:模式北朝上、车头朝上
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_set_tracking_mode(awk_navi_tracking_mode_type tracking_mode);

/**
 * @brief 导航界面显示模式
 * @param show_mode:锁车状态、全览状态、普通状态
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_set_show_mode(awk_navi_show_mode_type show_mode);

/**
 * @brief 锁车态下，显示覆盖物的类型
 * @param overlay_type:顶部中间位置显示地图还是显示速度信息
 * @return int32_t {成功返回0, 失败返回-1}
 */
int32_t awk_navi_set_locked_overlay_type(awk_navi_locked_overlay_type overlay_type);

/**
 * @brief 当前是否正在导航中
 * @return bool {导航中返回true, 未在导航中返回false}
 */
bool awk_navi_is_navigating(void);

#pragma mark 通过导航调用地图
/**
 * @brief 设置地图级别，方法的调用需要在主流程线程中
 * @param {uint32_t} map_id 地图实例id
 * @param {float} level 地图级别
 * @return {成功返回0, 失败返回error: -1表示没有初始化 -3初始化的线程和当前调用不一致 -4表示level级别不合法}
 */
int32_t awk_navi_set_map_level(uint32_t map_id, float level);

#pragma mark 路径规划相关接口

/**
 * @brief 基于经纬度进行路径规划
 * @param origin_lng 起点经度
 * @param origin_lat 起点纬度
 * @param dest_lng 终点经度
 * @param dest_lat 终点纬度
 * @param travel_mode 出行方式
 * @param alternative_route 备选路线数量（0-3）
 * @return {成功返回请求ID, 失败返回0}
 * @note 当AWK_ENABLE_NAVI_ROUTE未开启时，返回0
 */
uint64_t awk_navi_plan_route_by_lnglat(double origin_lng, double origin_lat,
                                       double dest_lng, double dest_lat,
                                       awk_navi_travel_mode travel_mode,
                                       uint32_t alternative_route);

/**
 * @brief 基于POI进行路径规划
 * @param origin POI起点信息
 * @param destination POI终点信息
 * @param travel_mode 出行方式
 * @param alternative_route 备选路线数量（0-3）
 * @return {成功返回请求ID, 失败返回0}
 * @note 当AWK_ENABLE_NAVI_ROUTE未开启时，返回0
 */
uint64_t awk_navi_plan_route_by_poi(awk_navi_poi_info_t *origin,
                                    awk_navi_poi_info_t *destination,
                                    awk_navi_travel_mode travel_mode,
                                    uint32_t alternative_route);

/**
 * @brief 取消路径规划请求
 * @param request_id 请求ID
 * @note 当AWK_ENABLE_NAVI_ROUTE未开启时，此方法不执行任何操作
 */
void awk_navi_cancel_route_plan(uint64_t request_id);

/**
 * @brief 设置路径规划结果回调
 * @param callback 路径规划回调
 * @return {成功返回0, 失败返回错误码: -1表示未初始化, -2表示参数错误, -10003表示feature未开启}
 */
int32_t awk_navi_set_route_plan_callback(awk_navi_route_plan_callback_t *callback);

/**
 * @brief 移除路径规划结果回调
 * @param callback 路径规划回调
 * @return {成功返回0, 失败返回错误码: -1表示未初始化, -2表示参数错误, -10003表示feature未开启}
 */
int32_t awk_navi_clear_route_plan_callback(awk_navi_route_plan_callback_t *callback);

/**
 * @brief 选择路径（多路径时）
 * @param path_index 路径索引
 * @return {成功返回0, 失败返回错误码: -1表示未初始化, -2表示索引越界, -10003表示feature未开启}
 */
int32_t awk_navi_select_path(int32_t path_index);

/**
 * @brief 更新定位信息
 * @param lon 经度
 * @param lat 纬度
 * @param heading 方向角度
 * @return {成功返回0, 失败返回错误码: -1表示未初始化, -10003表示feature未开启}
 */
int32_t awk_navi_update_location(double lon, double lat, double heading);

/**
 * @brief 更新位置匹配配置
 * @param config 位置匹配配置参数
 * @return 0表示成功，负数表示错误码, -10003表示feature未开启
 */
int32_t awk_navi_update_pos_match_config(const awk_navi_pos_match_config_t *config);

/**
 * @brief 获取当前位置匹配配置
 * @param config 输出的位置匹配配置
 * @return 0表示成功，负数表示错误码, -10003表示feature未开启
 */
int32_t awk_navi_get_pos_match_config(awk_navi_pos_match_config_t *config);

#pragma mark 偏航重算配置相关接口

/**
 * @brief 更新偏航重算配置
 * @param config 偏航重算配置参数
 * @return 0表示成功，负数表示错误码: -1表示未初始化, -2表示参数错误, -10003表示feature未开启
 */
int32_t awk_navi_update_reroute_config(const awk_navi_reroute_config_t *config);

/**
 * @brief 获取当前偏航重算配置
 * @param config 输出的偏航重算配置
 * @return 0表示成功，负数表示错误码: -1表示未初始化, -2表示参数错误, -10003表示feature未开启
 */
int32_t awk_navi_get_reroute_config(awk_navi_reroute_config_t *config);

/**
 * @brief 获取默认的偏航重算配置
 * @param config 输出的默认偏航重算配置
 * @note 当AWK_ENABLE_NAVI_ROUTE未开启时，此方法不执行任何操作
 */
void awk_navi_get_default_reroute_config(awk_navi_reroute_config_t *config);

/**
 * @brief 开始导航
 * @return {成功返回0, 失败返回错误码: -1表示未初始化, -2表示没有路线数据, -10003表示feature未开启}
 */
int32_t awk_navi_start_navigation(void);

/**
 * @brief 停止导航
 * @return {成功返回0, 失败返回错误码: -1表示未初始化, -10003表示feature未开启}
 */
int32_t awk_navi_stop_navigation(void);

/**
 * @brief 获取当前选中的路径索引
 * @return 路径索引，失败返回-1, -10003表示feature未开启
 */
int32_t awk_navi_get_selected_path_index(void);

/**
 * @brief 获取当前路线总数
 * @return 路线数量，无路线返回0, -10003表示feature未开启
 */
int32_t awk_navi_get_path_count(void);

/**
 * @brief 获取指定路线的摘要信息
 * @param path_index 路径索引
 * @param summary 输出参数，路线摘要信息
 * @return {成功返回0, 失败返回错误码: -1表示未初始化, -2表示索引越界, -3表示无路线数据, -10003表示feature未开启}
 */
int32_t awk_navi_get_path_summary(int32_t path_index, awk_navi_path_summary_t *summary);

#pragma mark UI 导航数据回调

/**
 * @brief 导航数据回调
 */
struct _awk_navi_data_callback_t {
    /**
     * @brief 导航路线更新回调
     * @param {awk_navi_data_callback_t} *callback
     * @param {awk_navi_route_group_t} route_group 行中导航数据
     * @return {*}
     */
    void (*update_navi_route_group) (awk_navi_data_callback_t *callback, awk_navi_route_group_t route_group, awk_navi_data_info_t data_info);

    /**
     * @brief 导航信息更新回调
     * @param {awk_navi_data_callback_t} *callback
     * @param {awk_navi_info_t} navi_info 行中导航数据
     * @return {*}
     */
    void (*update_navi_info) (awk_navi_data_callback_t *callback, awk_navi_info_t navi_info, awk_navi_data_info_t data_info);

    /**
     * @brief 自车位置更新回调
     * @param {awk_navi_data_callback_t} *callback
     * @param {awk_navi_location_t} navi_location 自车位置
     * @return {*}
     */
    void (*update_navi_location) (awk_navi_data_callback_t *callback, awk_navi_location_t navi_location, awk_navi_data_info_t data_info);

    /**
     * @brief 导航中的转向图标更新回调
     * @param {awk_navi_data_callback_t} *callback
     * @param {awk_navi_icon_type} turn_icon_type 导航段转向图标类型,参考 awk_navi_icon_type
     * @return {*}
     */
    void (*update_turn_info) (awk_navi_data_callback_t *callback, awk_navi_icon_type turn_icon_type, awk_navi_data_info_t data_info);

    /**
     * @brief 导航中的下下路口转向图标更新回调
     * @param {awk_navi_data_callback_t} *callback
     * @param {awk_navi_icon_type} turn_icon_type 导航段转向图标类型,参考 awk_navi_icon_type
     * @return {*}
     */
    void (*update_next_turn_info) (awk_navi_data_callback_t *callback, awk_navi_icon_type turn_icon_type, awk_navi_data_info_t data_info);

    /**
     * @brief 导航中后方来车提醒
     * @param {awk_navi_data_callback_t} *callback
     * @param {char} *message
     * @return {*}
     */
    void (*show_rear_appr_vehicle) (awk_navi_data_callback_t *callback, awk_navi_rear_vehicle_info_t rear_vehicle_info, awk_navi_data_info_t data_info);

    /**
     * @brief 隐藏导航中后方来车提醒
     * @param {awk_navi_data_callback_t} *callback
     * @return {*}
     */
    void (*hide_rear_appr_vehicle) (awk_navi_data_callback_t *callback, awk_navi_data_info_t data_info);

    /**
     * @brief 导航中的红绿灯倒计时数据更新
     * @param {awk_navi_data_callback_t} *callback
     * @param {char} *message
     * @return {*}
     */
    void (*show_traffic_signal) (awk_navi_data_callback_t *callback, awk_navi_traffic_signal_info_t traffic_signal_info, awk_navi_data_info_t data_info);

    /**
     * @brief 隐藏导航中的红绿灯倒计时数据
     * @param {awk_navi_data_callback_t} *callback
     * @return {*}
     */
    void (*hide_traffic_signal) (awk_navi_data_callback_t *callback, awk_navi_data_info_t data_info);

    /**
     * @brief 导航中的车道线信息显示回调
     * @param {awk_navi_data_callback_t} *callback
     * @param {awk_navi_lane_info_t}lane_info 车道线数据信息
     * @return {*}
     */
    void (*show_lane_info) (awk_navi_data_callback_t *callback, awk_navi_lane_info_t lane_info, awk_navi_data_info_t data_info);

    /**
     * @brief 导航中的车道线信息隐藏回调
     * @param {awk_navi_data_callback_t} *callback
     * @return {*}
     */
    void (*hide_lane_info) (awk_navi_data_callback_t *callback, awk_navi_data_info_t data_info);

    /**
     * @brief 红绿灯数量显示
     * @param {awk_navi_data_callback_t} *callback
     * @param num 红绿灯数
     */
    void (*show_traffic_light_num) (awk_navi_data_callback_t *callback, int32_t num, awk_navi_data_info_t data_info);
};

#pragma mark UI 导航事件回调

/**
 * @brief 导航事件回调
 */
struct _awk_navi_event_callback_t {
    /**
     * @brief 算路成功通知回调
     * @param {awk_navi_event_callback_t} *callback
     * @param {awk_navi_data_calc_success_info_t} calc_success 算路成功信息
     * @return {*}
     */
    void (*update_navi_calc_success)(awk_navi_event_callback_t *callback, awk_navi_data_calc_success_info_t calc_success, awk_navi_data_info_t data_info);

    /**
      * @brief  算路失败通知回调
      * @param {awk_navi_event_callback_t} *callback
      * @param {awk_navi_data_calc_failed_info_t} calc_failed 算路失败信息
      * @return {*}
      */
    void (*update_navi_calc_failed)(awk_navi_event_callback_t *callback, awk_navi_data_calc_failed_info_t calc_failed, awk_navi_data_info_t data_info);

    /**
     * @brief 开始导航回调
     * @param {awk_navi_event_callback_t} *callback
     * @param {awk_start_navi_info_t} start_navi_info
     * @return {*}
     */
    void (*did_start_navi)(awk_navi_event_callback_t *callback, awk_start_navi_info_t start_navi_info, awk_navi_data_info_t data_info);

    /**
     * @brief 导航播报信息回调
     * @param {awk_navi_event_callback_t} *callback
     * @param {awk_navi_sound_info_t} sound_info 语音播放信息
     * @return {*}
     */
    void (*play_navi_sound_string)(awk_navi_event_callback_t *callback, awk_navi_sound_info_t sound_info, awk_navi_data_info_t data_info);

    /**
     * @brief 到达途经点回调
     * @param {awk_navi_event_callback_t} *callback
     * @param {awk_navi_waypoint_info_t} waypoint_info 途经点索引
     * @return {*}
     */
    void (*arrived_way_point)(awk_navi_event_callback_t *callback, awk_navi_waypoint_info_t waypoint_info, awk_navi_data_info_t data_info);

    /**
      * @brief 跟随模式变更回调
      * @param {awk_navi_data_callback_t} *callback
      * @param {awk_navi_tracking_mode_info_t} tracking_mode 跟随模式类型
      * @return {*}
      */
    void (*update_tracking_mode) (awk_navi_event_callback_t *callback, awk_navi_tracking_mode_info_t tracking_mode, awk_navi_data_info_t data_info);

    /**
      * @brief 显示模式变更回调
      * @param {awk_navi_data_callback_t} *callback
      * @param {awk_navi_show_mode_type} show_mode 跟随模式类型
      * @return {*}
      */
    void (*update_show_mode) (awk_navi_event_callback_t *callback, awk_navi_show_mode_type show_mode, awk_navi_data_info_t data_info);

    /**
      * @brief 通知是否在导航中
      * @param {awk_navi_data_callback_t} *callback
      * @param {awk_navi_show_mode_type} navigation 是否在导航中
      * @return {*}
      */
    void (*update_is_navigation) (awk_navi_event_callback_t *callback, bool is_navigation);

    /**
     * @brief 重置
     * @param {awk_navi_event_callback_t} *callback
     * @return {*}
     */
    void (*on_reset)(awk_navi_event_callback_t *callback, awk_navi_data_info_t data_info);

    /**
      * @brief 高亮路线变更回调
      * @param {awk_navi_data_callback_t} *callback
      * @param {awk_navi_high_light_changed_info_t} high_light_changed_info 高亮路线信息
      * @return {*}
      */
    void (*update_highlight_route) (awk_navi_event_callback_t *callback, awk_navi_high_light_changed_info_t high_light_changed_info, awk_navi_data_info_t data_info);

    /**
     * @brief 停止导航
     * @param {awk_navi_event_callback_t} *callback
     * @return {*}
     */
    void (*stop_navi)(awk_navi_event_callback_t *callback, awk_navi_data_info_t data_info);

    /**
     * @brief 到达目的地
     * @param {awk_navi_event_callback_t} *callback
     * @return {*}
     */
    void (*on_arrived_destination)(awk_navi_event_callback_t *callback, awk_navi_data_info_t data_info);

    /**
     * @brief 显隐地图
     * @param {awk_navi_event_callback_t} *callback
     * @param show_map 是否显示地图
     * @param map_id 地图id
     */
    void (*show_map) (awk_navi_event_callback_t *callback, uint32_t map_id, bool show_map);
};

#pragma mark UI 导航信息回调

/**
 * @brief 导航信息回调
 * @note awk_navi_guide_info_t 包含了完整的导航信息：
 *       - 道路名称（当前和下一条）
 *       - 转向指令和图标类型
 *       - 当前路段剩余距离和时间
 *       - 全路线剩余距离和时间
 */
struct _awk_navi_info_callback_t {
    /**
     * @brief 导航指引信息回调，包含完整的导航信息
     * @param {awk_navi_info_callback_t} *callback
     * @param {awk_navi_guide_info_t} guide_info 导航指引信息，包含道路名称、转向指令、方向信息、剩余距离和时间
     * @param {awk_navi_data_info_t} data_info 数据信息
     * @return {*}
     */
    void (*update_guide_info)(awk_navi_info_callback_t *callback, awk_navi_guide_info_t guide_info, awk_navi_data_info_t data_info);

    /**
     * @brief 导航总结信息回调，包含导航过程中的统计信息
     * @param {awk_navi_info_callback_t} *callback
     * @param {awk_navi_summary_info_t} summary_info 导航总结信息，包含总实际时间、走过的总路程、平均速度
     * @param {awk_navi_data_info_t} data_info 数据信息
     * @return {*}
     */
    void (*update_summary_info)(awk_navi_info_callback_t *callback, awk_navi_summary_info_t summary_info, awk_navi_data_info_t data_info);
};

#ifdef __cplusplus
}
#endif

#endif /* awk_navi_h */
