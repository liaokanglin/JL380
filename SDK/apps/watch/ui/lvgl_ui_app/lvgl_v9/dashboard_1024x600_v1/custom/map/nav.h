/**
 * @file yzl_map_port.h
 *
 */

#ifndef __NAV_H__
#define __NAV_H__


#include <math.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>  // 用于sleep函数（仅测试用）
#include "mlpfile.h"
#include "mlp_tree.h"
#include "algo_trackjudge.h"
#include "yzl_file.h"

// ====================== 宏定义 ======================

// 调试打印开关：1启用调试输出，0关闭
#define NAV_DUBUG  1

// 根据调试开关定义打印宏：启用时使用printf，关闭时不输出
#if NAV_DUBUG == 1
#define yzl_printf(fmt, ...) printf(fmt, ##__VA_ARGS__)
#else
#define yzl_printf(fmt, ...)

#endif

#define map_malloc      malloc
#define map_free        free


// #define USE_FILE_TYPE (1)


// ====================== 结构体定义 ======================
// 经纬度坐标结构：存储地理位置信息
typedef struct {
    float lat;        // 纬度(度)：如39.9087°
    float lon;        // 经度(度)：如116.3975°
} Coordinate;

// ====================== 结构体定义 ======================
// 经纬度坐标结构：存储地理位置信息
typedef struct  __attribute__((packed))
{
    Coordinate Coord;
    int index;    // 轨迹的序号
}
Coordinate_new;

// 转向指令类型：定义所有可能的转向动作
typedef enum {
    TURN_STRAIGHT,      // 直行
    TURN_SLIGHT_LEFT,   // 稍向左转
    TURN_LEFT,          // 左转
    TURN_SHARP_LEFT,    // 向左急转
    TURN_SLIGHT_RIGHT,  // 稍向右转
    TURN_RIGHT,         // 右转
    TURN_SHARP_RIGHT,   // 向右急转
    TURN_U_TURN,        // 掉头
    TURN_DESTINATION    // 到达目的地
} TurnDirection;

// 转向点结构：存储导航关键节点信息
typedef struct {
    Coordinate position;      // 转向点位置(经纬度)
    TurnDirection direction;  // 转向类型(左转/右转等)
    double distance_to_next;  // 到下一个转向点的距离(米)
    int index;                // 在原路线中的索引(用于跟踪位置)
    int source_index;                // 在原路线中的索引(用于跟踪位置)
} TurnPoint;

// 移动类型：定义步行与骑行
typedef enum {
    MOVE_WALK = 0,      // 步行
    MOVE_CYCLE,         // 骑行
    MOVE_UNKNOWN        // 未知方式
} MoveType;



// 提示类型：定义所有可能的导航提示
typedef enum {
    PROMPT_NONE,        // 无提示
    PROMPT_STRAIGHT,    // 直行提示
    PROMPT_TURN_LEFT,   // 左转提示
    PROMPT_TURN_RIGHT,  // 右转提示
    PROMPT_SLIGHT_LEFT, // 稍向左转提示
    PROMPT_SLIGHT_RIGHT,// 稍向右转提示
    PROMPT_SHARP_LEFT,  // 向左急转提示
    PROMPT_SHARP_RIGHT, // 向右急转提示
    PROMPT_U_TURN,      // 掉头提示
    PROMPT_ARRIVAL,     // 到达目的地提示
    PROMPT_OFF_ROUTE    // 偏离路线提示
} PromptType;

// 提示强度：定义提示的紧急程度
typedef enum {
    INTENSITY_LOW,      // 低强度（如屏幕显示）
    INTENSITY_HIGH,     // 高强度（如振动+声音）
    INTENSITY_URGENT    // 紧急强度（如强烈振动+大声提示）
} PromptIntensity;

// 提示结构：完整的导航提示信息
typedef struct {
    PromptType type;        // 提示类型(左转/到达等)
    PromptIntensity intensity; // 提示强度(紧急程度)
    double distance;        // 距离目标点的距离(米)
} NavigationPrompt;

// 当前设备状态：存储导航过程中的实时信息
typedef struct {
    Coordinate current_position; // 当前设备位置
    double current_heading;      // 当前航向(度)：0°为正北，顺时针递增
    double current_speed;        // 当前速度(m/s)
    int next_turn_index;         // 下一个转向点的索引(在turn_points数组中)
    bool is_navigating;          // 是否正在导航(到达目的地后为false)
    TurnPoint *turn_points;      // 转向点数组(导航的关键节点)
    int num_turns;               // 转向点数量

    // 文件分段读取相关
    char turn_file_path[256];     // 转向点文件路径
    // FILE* turn_file;              // 转向点文件句柄
    file_t turn_file;             // 转向点文件句柄
    int total_turns;              // 总转向点数量（从文件读取或初始化时记录）
    TurnPoint *batch_turns;       // 当前批次加载的转向点（最多5个）
    int batch_count;              // 当前批次的数量
    int batch_start_index;        // 当前批次在全局的起始索引（用于匹配next_turn_index）
    int cur_turn_status;          // 当前点与拐点的关系：0 - 接近 1 - 远离

} NavigationState;





/**
 * @brief 初始化导航系统（导航功能入口，需最先调用）
 * @param filename 路线数据文件路径（如 ".GPX" 格式文件，包含完整经纬度序列）
 * @param reverse 轨迹路线是正向还是反向？ture为反向，false为正向
 * @return 初始化结果：0 表示成功，-1 表示失败（如文件打开失败、内存分配失败）
 * @note 调用前需确保文件路径合法且有读权限；重复调用会返回成功并打印提示
 */
// int nav_system_init(const char* filename,bool reverse) ;
int nav_system_init(const char* filename, int64_t file_size, bool reverse);


/**
 * @brief 实时更新导航状态并生成当前导航提示（导航过程中需周期性调用）
 * @param curr_lat 当前位置纬度（单位：度，范围 [-90, 90]）
 * @param curr_lon 当前位置经度（单位：度，范围 [-180, 180]）
 * @param heading 当前行进方向（单位：度，0° 为正北，顺时针递增）
 * @param speed 当前行进速度（单位：米/秒，非负）
 * @return 导航提示结构体（包含提示类型、提示强度、距离下一个拐点的距离）
 * @note 调用前需确保 nav_system_init 已成功执行；建议调用周期 1~5 秒
 */
NavigationPrompt nav_system_update(float curr_lat, float curr_lon, double heading, double speed);

/**
 * @brief 释放导航系统资源（导航结束后调用，避免内存泄漏）
 * @param 无参数
 * @return 无返回值
 * @note 调用后需重新执行 nav_system_init 才能再次使用导航功能；会关闭打开的文件、释放动态内存
 */
void nav_system_deinit();

/**
 * @brief 设置导航提示的距离阈值（控制何时触发“接近拐点”“到达拐点”提示）
 * @param near 近程提示阈值（单位：米，当距离下一个拐点小于该值时触发近程提示）
 * @param arrival 到达提示阈值（单位：米，当距离下一个拐点小于该值时触发到达提示）
 * @return 无返回值
 * @note 建议设置 near > arrival（如 near=30 米、arrival=5 米）；默认值需参考内部初始化逻辑
 */
void set_prompt_distance(int near, int arrival);


/**
 * @brief 设置当前行进模式（用于适配不同场景下的导航逻辑，如步行、骑行）
 * @param type 行进模式枚举（如 MOVE_WALK 表示步行、MOVE_CYCLE 表示骑行）
 * @return 无返回值
 * @note 不同行进模式会影响拐点判断精度、提示触发频率（如步行模式阈值更小）
 */
void set_move_type(MoveType type);


//传入要解析的轨迹文件的句柄
void set_track_file_handle(file_t file_hadle);


/**
 * @brief 获取准备返航时轨迹的长度
 * @return 轨迹的长度
 * @note 用于获取剩余距离传参用，建议用APP下发的轨迹长度会更加精准，如果没有可用本接口替代
 */
float get_total_route_length(void);

/**
 * @brief 设置轨迹抽希采样值（建议1000以上，现默认赋值是3000）
 * @param num 轨迹抽希采样值
 * @note 建议不要太小，否则抽希后计算得到的距离值会稍有偏差
 */
void map_set_simplification_num(int num);

/**
 * @brief 获取轨迹抽希采样值
 * @return 轨迹抽希采样值
 * @note
 */
int map_get_simplification_num(void);

/**
 * @brief 获取当前点在轨迹上离终点的剩余距离
 * @param trackdistance 原始轨迹长度，或者传入接口get_total_route_length()的返回值(单位：米）
 * @param lonx 当前位置的经度
 * @param laty 当前位置的纬度
 * @param liv_trackjudge 当前是否处于偏航状态
 * @return 当前点在轨迹上离终点的剩余距离(单位：米）
 * @note
 */
float get_navi_remaindistance(float trackdistance, float lonx, float laty, int liv_trackjudge);


/**
 * @brief 设置步行状态下的靠近阈值与即将到达阈值
 * @param near      靠近阈值(单位：米）
 * @param arrival   即将到达阈值(单位：米）
 * @note 默认arrival是10米，near是20米
 */
void set_walk_prompt_distance(int near, int arrival);


/**
 * @brief 设置骑行状态下的靠近阈值与即将到达阈值
 * @param near      靠近阈值(单位：米）
 * @param arrival   即将到达阈值(单位：米）
 * @note 默认arrival是30米，near是50米
 */
void set_cycle_prompt_distance(int near, int arrival);

/**
 * @brief 获取当前导航算法是否在运行
 * @return 返回值为true，在运行.返回值为false，没有在运行
 * @note
 */
bool nav_get_system_run_status(void);


/**
 * 反转坐标数组的顺序（适配反向轨迹的段内顺序）
 * @param coords      坐标数组
 * @param count       坐标数量
 */
void reverse_coords(Coordinate* coords, int count);

/**
 * @brief 算法初始化
 * @note
 */
int nav_system_init_step1(void);


/**
 * @brief 算法预处理
 * @param segment           分段读取到的轨迹段
 * @param segment_count     轨迹段的长度（配置为200个轨迹点）
 * @param is_first_read     是否为第1次读取
 * @return 返回值>0，成功.返回值<=0 ，失败
 * @note
 */
int nav_system_init_step3(Coordinate* segment, int segment_count, bool is_first_read);


/**
 * @brief 拐弯提醒算法核心处理
 * @param segment               分段读取到的轨迹段
 * @param segment_count         轨迹段的长度（配置为200个轨迹点）
 * @param prev_segment_last     上一段预留轨迹（没用！！）
 * @param prev_last_count       上一段预留轨迹个数（没用！！）
 * @param temp_turn_buf         拐点数据（经过该函数后就有数据了）
 * @param temp_turn_count       拐点数据的个数（经过该函数后就有值了）
 * @param TEMP_TURN_MAX         拐点数据上限（配置为50）
 * @param reverse               是否为反向读取
 * @param is_last_segment       是否为反向模式的最后一段
 * @param is_forward_last_segment   是否为正向向模式的最后一段
 * @return 返回值>0，成功.返回值<=0 ，失败
 * @note 拐弯提醒算法核心处理,每读一段轨迹调用1次，输入的是segment，得到的是temp_turn_buf
 */
int nav_system_init_step4(Coordinate* segment,
                          int segment_count,
                          Coordinate* prev_segment_last,
                          int prev_last_count,
                          TurnPoint* temp_turn_buf,
                          int *temp_turn_count,
                          int TEMP_TURN_MAX,
                          bool reverse,
                          int is_last_segment,
                          int is_forward_last_segment,
                          file_t turn_file);


/**
 * @brief 初始化收尾工作
 * @param temp_turn_buf         拐点数据（前面已经处理后的拐点数据）
 * @param temp_turn_count       拐点数据的个数
 * @param turn_file             拐点数据文件句柄
 * @param turn_file_path        拐点数据文件路径
 * @return 返回值>0，成功.返回值<=0 ，失败
 * @note 初始化收尾工作，根据上步得到的temp_turn_buf，完成初始化的收尾工作
 */
int nav_system_init_step5(int temp_turn_count,
                          TurnPoint* temp_turn_buf,
                          file_t turn_file,
                          char *turn_file_path);

/**
 * @brief 算法预处理
 * @param segment           分段读取到的轨迹段
 * @param segment_count     轨迹段的长度（配置为200个轨迹点）
 * @param is_first_read     是否为第1次读取
 * @param read_file_count   第几次分段读取
 * @return 返回值>0，成功.返回值<=0 ，失败
 * @note
 */
int nav_system_init_step3_new(Coordinate* segment, int segment_count, bool is_first_read, int read_file_count);


/**
 * @brief 拐弯提醒算法核心处理
 * @param segment               分段读取到的轨迹段
 * @param segment_count         轨迹段的长度（配置为200个轨迹点）
 * @param prev_segment_last     上一段预留轨迹（没用！！）
 * @param prev_last_count       上一段预留轨迹个数（没用！！）
 * @param temp_turn_buf         拐点数据（经过该函数后就有数据了）
 * @param temp_turn_count       拐点数据的个数（经过该函数后就有值了）
 * @param TEMP_TURN_MAX         拐点数据上限（配置为50）
 * @param reverse               是否为反向读取
 * @param is_last_segment       是否为反向模式的最后一段
 * @param is_forward_last_segment   是否为正向向模式的最后一段
 * @param turn_file             拐点文件
 * @param read_file_count       第几次分段读取
 * @return 返回值>0，成功.返回值<=0 ，失败
 * @note 拐弯提醒算法核心处理,每读一段轨迹调用1次，输入的是segment，得到的是temp_turn_buf
 */
int nav_system_init_step4_new(Coordinate* segment, int segment_count,
                              Coordinate* prev_segment_last,
                              int prev_last_count,
                              TurnPoint* temp_turn_buf,
                              int *temp_turn_count,
                              int TEMP_TURN_MAX,
                              bool reverse,
                              int is_last_segment,
                              int is_forward_last_segment,
                              file_t turn_file,
                              int read_file_count);



/**
 * @brief 初始化收尾工作
 * @param temp_turn_buf         拐点数据（前面已经处理后的拐点数据）
 * @param temp_turn_count       拐点数据的个数
 * @param turn_file             拐点数据文件句柄
 * @param turn_file_path        拐点数据文件路径
 * @return 返回值>0，成功.返回值<=0 ，失败
 * @note 初始化收尾工作，根据上步得到的temp_turn_buf，完成初始化的收尾工作
 */
int nav_system_init_step5_new(int temp_turn_count, TurnPoint* temp_turn_buf, file_t turn_file, char* turn_file_path);


/**
 * @brief 实时更新导航状态并生成当前导航提示（导航过程中需周期性调用）
 * @param curr_lat 当前位置纬度（单位：度，范围 [-90, 90]）
 * @param curr_lon 当前位置经度（单位：度，范围 [-180, 180]）
 * @param heading 当前行进方向（单位：度，0° 为正北，顺时针递增）
 * @param speed 当前行进速度（单位：米/秒，非负）
 * @param Yaw 当前是否偏航
 * @return 导航提示结构体（包含提示类型、提示强度、距离下一个拐点的距离）
 * @note 调用前需确保 nav_system_init 已成功执行；建议调用周期 1~5 秒
 */
NavigationPrompt nav_system_update_new(float curr_lat, float curr_lon, double heading, double speed, bool Yaw) ;

#endif /* __NAV_H__ */


