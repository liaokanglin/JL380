#ifndef __SHM_SIM_H__
#define __SHM_SIM_H__

#include "app_config.h"
#include "health_manager/health_manager.h"

/* 运动健康模拟数据（测试用，开关见 board_jl681n_demo_cfg.h 的
 * TCFG_SPORT_HEALTH_SIM_ENABLE）：无传感器/无 pmc 算法时按真实 RTC 产生
 * 心率、血氧、日常活动数据，并按正常落盘格式生成当日数据文件。 */
#if (TCFG_SPORT_HEALTH_ENABLE && TCFG_SPORT_HEALTH_SIM_ENABLE)

/* 心率模拟值：80~90 之间随机波动 */
u8 shm_sim_heart_rate_get(void);
/* 血氧模拟值：95~99 之间随机波动 */
u8 shm_sim_blood_oxygen_get(void);
/* 日常活动模拟值：按当日 00:00 起 1 步/秒累计，距离 0.75m/步，热量 0.03kcal/步。
 * storage 为模块已保存的历史累计，out 返回"本段增量"，与模块 storage + algo 口径一致
 * （storage 传 NULL 表示按 0 处理）。 */
int shm_sim_daily_active_get(const struct daily_active *storage, struct algo_value *out);
/* 按当前 RTC 补齐当日模拟数据并落盘：只补到最近一次应当落盘的整点。幂等，
 * 同一日期同一整点内重复调用直接返回。整点、校时、主动保存时调用。 */
int shm_sim_sync_files(void);
/* 校时钩子：rtc_update_time_api() 里调用，用于按新时刻重锚并补齐当日文件 */
void shm_sim_on_time_sync(void);

#endif /* TCFG_SPORT_HEALTH_ENABLE && TCFG_SPORT_HEALTH_SIM_ENABLE */

#endif /* __SHM_SIM_H__ */
