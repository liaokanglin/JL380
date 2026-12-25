#include "app_config.h"
#include "sport_data_func.h"
#include "ui/ui_api.h"
#include "system/init.h"
#include "health_manager/health_manager.h"


#if (JL_RCSP_SENSORS_DATA_OPT)

__attribute__((weak))
void data_func_attr_weather_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
}

/* 心率/血氧 GET 处理函数: 原同目录老架构实现(sport_data_heart_rate.c 等)在 BR33 已不存在、从未参与编译,
 * 故改挂现役 health_manager API。sub_mask: bit0=当前/bit1=最小/bit2=最大; 0xff 整天缓存分支未实现。 */
enum {
    SPORT_DATA_REAL_TIME = 0,	/* bit0: 当前值 */
    SPORT_DATA_MIN,				/* bit1: 最小值 */
    SPORT_DATA_MAX,				/* bit2: 最大值 */
};

static u8 sport_data_clamp_u8(int v)
{
    return (v < 0) ? 0 : ((v > 0xff) ? 0xff : (u8)v);
}

static u32 sport_data_func_attr_heart_rate_get(void *priv, u8 attr, u8 sub_mask, u8 *buf, u16 buf_size, u32 offset)
{
    /* static: 指针会存入 resp_data, 供 multi_pack_update 在本函数返回后读取 */
    static u8 data[3];
    u16 data_len = 0;

    if (sub_mask & BIT(SPORT_DATA_REAL_TIME)) {
        data[data_len++] = sport_data_clamp_u8(sport_health_heart_rate_get_cur());
    }
    if (sub_mask & BIT(SPORT_DATA_MIN)) {
        data[data_len++] = sport_data_clamp_u8(sport_health_heart_rate_get_min());
    }
    if (sub_mask & BIT(SPORT_DATA_MAX)) {
        data[data_len++] = sport_data_clamp_u8(sport_health_heart_rate_get_max());
    }

    u32 rlen = add_one_attr_with_submask_huge(buf, buf_size, offset, attr, sub_mask, data, data_len);
    /* callback_param 传 NULL: data 由本文件 static 持有, 无需回调 free */
    sport_data_global_var_deal(priv, attr, sub_mask, data, data_len, rlen, NULL);

    return rlen;
}

static u32 sport_data_func_attr_blood_oxygen_get(void *priv, u8 attr, u8 sub_mask, u8 *buf, u16 buf_size, u32 offset)
{
    static u8 data[3];
    u16 data_len = 0;

    if (sub_mask & BIT(SPORT_DATA_REAL_TIME)) {
        data[data_len++] = sport_data_clamp_u8(sport_health_blood_oxygen_get_cur());
    }
    if (sub_mask & BIT(SPORT_DATA_MIN)) {
        data[data_len++] = sport_data_clamp_u8(sport_health_blood_oxygen_get_min());
    }
    if (sub_mask & BIT(SPORT_DATA_MAX)) {
        data[data_len++] = sport_data_clamp_u8(sport_health_blood_oxygen_get_max());
    }

    u32 rlen = add_one_attr_with_submask_huge(buf, buf_size, offset, attr, sub_mask, data, data_len);
    sport_data_global_var_deal(priv, attr, sub_mask, data, data_len, rlen, NULL);

    return rlen;
}

static const sport_attr_get_func target_common_sport_func_get_tab[SPORTS_DATA_FUNC_ATTR_TYPE_GET_MAX] = {
    [SPORTS_DATA_FUNC_ATTR_TYPE_HEART_RATE 		          ] = sport_data_func_attr_heart_rate_get,
    /* [SPORTS_DATA_FUNC_ATTR_TYPE_AIR_PRESSURE 		      ] = sport_data_func_attr_air_pressure_get, */
    /* [SPORTS_DATA_FUNC_ATTR_TYPE_ALTITUDE 		          ] = sport_data_func_attr_altitude_get, */
    /* [SPORTS_DATA_FUNC_ATTR_TYPE_EXERCISE_STEPS 		      ] = sport_data_func_attr_exercise_steps_get, */
    /* [SPORTS_DATA_FUNC_ATTR_TYPE_PRESSURE_DETECTION        ] = sport_data_func_attr_pressure_detection_get, */
    [SPORTS_DATA_FUNC_ATTR_TYPE_BLOOD_OXYGEN 	          ] = sport_data_func_attr_blood_oxygen_get,
    /* [SPORTS_DATA_FUNC_ATTR_TYPE_TRAINING_LOAD 	          ] = sport_data_func_attr_training_load_get, */
    /* [SPORTS_DATA_FUNC_ATTR_TYPE_MAX_OXYGEN_UPTAKE         ] = sport_data_func_attr_max_oxygen_uptake_get, */
    /* [SPORTS_DATA_FUNC_ATTR_TYPE_EXERCISE_RECOVERY_TIME    ] = sport_data_func_attr_exercise_recovery_time_get, */
    /* [SPORTS_DATA_FUNC_ATTR_TYPE_SPORTS_INFORMATION 	      ] = sport_data_func_attr_sports_information_get, */
};

static const attr_set_func target_common_func_set_tab[DATA_FUNC_ATTR_TYPE_SET_MAX] = {
    [DATA_FUNC_ATTR_TYPE_LOCATION	 		          ] = NULL,
    [DATA_FUNC_ATTR_TYPE_WEATHER	 		          ] = data_func_attr_weather_set,
    [DATA_FUNC_ATTR_TYPE_NOTICE 		              ] = NULL,
    [DATA_FUNC_ATTR_TYPE_NOTICE_REMOVE 		          ] = NULL,
};

static const rcsp_sport_data_opt_t rcsp_sport_data_opt = {
    .sport_data_get_tab =  target_common_sport_func_get_tab,
    .sport_data_get_tab_num = SPORTS_DATA_FUNC_ATTR_TYPE_GET_MAX,
    .sport_data_set_tab = target_common_func_set_tab,
    .sport_data_set_tab_num = DATA_FUNC_ATTR_TYPE_SET_MAX,
};


int rcsp_sport_data_trans(void)
{
    rcsp_register_sport_data_opt_interface((rcsp_sport_data_opt_t *)&rcsp_sport_data_opt);
    return 0;
}

late_initcall(rcsp_sport_data_trans);

#endif /* if (TCFG_SPORT_HEALTH_ENABLE && JL_RCSP_SENSORS_DATA_OPT) */

