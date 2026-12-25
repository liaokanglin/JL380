#ifndef HEALTH_MANAGER_CONFIG_H
#define HEALTH_MANAGER_CONFIG_H

/* ==========================================================================
 * 运动健康配置（JL681N / WATCH case 默认值）
 *
 * 事实源：src/SENSOR配置.json -> sdk_config.h
 * 本文件承载宏默认值与派生关系；sdk_config.h 导出的同名宏会覆盖这里的 #ifndef。
 *
 * 命名约定：
 *   TCFG_GSENSOR_*    Gsensor 专属
 *   TCFG_HRSENSOR_*   Hrsensor 专属
 *   TCFG_SENSOR_*     小核 sensorhub 同名宏（桥接/能力位）
 *   TCFG_SPORT_HEALTH_*  大核业务模块/派生开关
 *
 * 注意：旧的 TCFG_GSENSOR_ENABLE 是工厂级 gsensor 开关，会拉起 RCSP/充电代码里
 * 未实现的 gSensor_* 符号，必须保持 0；本文件不复用它作为“传感器使能”。
 * ========================================================================== */

/* ---------- 0. 总开关 / 双传感器使能 ---------- */
#ifndef TCFG_SPORT_HEALTH_MANAGER_ENABLE
#ifdef TCFG_GSENSOR_ENABLE
#define TCFG_SPORT_HEALTH_MANAGER_ENABLE        TCFG_GSENSOR_ENABLE
#else
#define TCFG_SPORT_HEALTH_MANAGER_ENABLE        0
#endif
#endif
#define TCFG_SPORT_HEALTH_ENABLE                TCFG_SPORT_HEALTH_MANAGER_ENABLE

#ifndef TCFG_GSENSOR_CONFIG_ENABLE
#define TCFG_GSENSOR_CONFIG_ENABLE              TCFG_SPORT_HEALTH_ENABLE
#endif
#ifndef TCFG_HRSENSOR_CONFIG_ENABLE
#define TCFG_HRSENSOR_CONFIG_ENABLE                    TCFG_SPORT_HEALTH_ENABLE
#endif

#define TCFG_SPORT_HEALTH_GSENSOR_EN \
    (TCFG_SPORT_HEALTH_ENABLE && TCFG_GSENSOR_CONFIG_ENABLE)
#define TCFG_SPORT_HEALTH_HR_EN \
    (TCFG_SPORT_HEALTH_ENABLE && TCFG_HRSENSOR_CONFIG_ENABLE)
#define TCFG_SPORT_HEALTH_SENSOR_EN \
    (TCFG_SPORT_HEALTH_GSENSOR_EN || TCFG_SPORT_HEALTH_HR_EN)

/* ---------- 1. 功能模块默认值（未导出时兜底） ---------- */
/* 纯业务模块：保持"跟随总闸"的行为 */
#ifndef TCFG_SPORT_HEALTH_SPORT
#define TCFG_SPORT_HEALTH_SPORT                 TCFG_SPORT_HEALTH_ENABLE
#endif
#ifndef TCFG_SPORT_HEALTH_DAILY_ACTIVE
#define TCFG_SPORT_HEALTH_DAILY_ACTIVE          TCFG_SPORT_HEALTH_ENABLE
#endif
#ifndef TCFG_SPORT_HEALTH_SLEEP
#define TCFG_SPORT_HEALTH_SLEEP                 TCFG_SPORT_HEALTH_ENABLE
#endif
#ifndef TCFG_SPORT_HEALTH_DET_MENSE
#define TCFG_SPORT_HEALTH_DET_MENSE             TCFG_SPORT_HEALTH_ENABLE
#endif
#ifndef TCFG_SPORT_HEALTH_DET_WEAR
#define TCFG_SPORT_HEALTH_DET_WEAR              TCFG_SPORT_HEALTH_ENABLE
#endif
/* 依赖传感器算法的模块：未导出时默认关闭 */
#ifndef TCFG_SPORT_HEALTH_HEART_RATE
#define TCFG_SPORT_HEALTH_HEART_RATE            0
#endif
#ifndef TCFG_SPORT_HEALTH_BLOOD_OXYGEN
#define TCFG_SPORT_HEALTH_BLOOD_OXYGEN          0
#endif
#ifndef TCFG_SPORT_HEALTH_DET_WRIST
#define TCFG_SPORT_HEALTH_DET_WRIST             0
#endif

/* 依赖加速度数据的模块集合 */
#define TCFG_SPORT_HEALTH_NEED_GSENSOR \
    (TCFG_SPORT_HEALTH_SPORT || TCFG_SPORT_HEALTH_DAILY_ACTIVE || \
     TCFG_SPORT_HEALTH_SLEEP || TCFG_SPORT_HEALTH_DET_WRIST)

/* ---------- 2. Gsensor 配置默认值 ---------- */
#ifndef TCFG_GSENSOR_RUN_CORE
#define TCFG_GSENSOR_RUN_CORE                   0
#endif
#ifndef TCFG_GSENSOR_ALGO_RUN_CORE
#define TCFG_GSENSOR_ALGO_RUN_CORE              0
#endif
#ifndef TCFG_GSENSOR_IIC_CH
#define TCFG_GSENSOR_IIC_CH                     6
#endif
#ifndef TCFG_GSENSOR_INT_PIN
#define TCFG_GSENSOR_INT_PIN                    NO_CONFIG_PORT
#endif
#ifndef TCFG_GSENSOR_PIN_PWR
#define TCFG_GSENSOR_PIN_PWR                    NO_CONFIG_PORT
#endif
#ifndef TCFG_GSENSOR_PWR_LEVEL
#define TCFG_GSENSOR_PWR_LEVEL                  1
#endif
#ifndef TCFG_GSENSOR_SLEEP_ENABLE
#define TCFG_GSENSOR_SLEEP_ENABLE               0
#endif
#ifndef TCFG_GSENSOR_SAMPLE_BY_IO_INT
#define TCFG_GSENSOR_SAMPLE_BY_IO_INT           0
#endif
#ifndef TCFG_GSENSOR_CODE_LEVEL
#define TCFG_GSENSOR_CODE_LEVEL                 2
#endif
#ifndef TCFG_GSENSOR_DRIVER_TIMER_PERIOD
#define TCFG_GSENSOR_DRIVER_TIMER_PERIOD        200
#endif
#ifndef TCFG_GSENSOR_UPDATE_PERIOD
#define TCFG_GSENSOR_UPDATE_PERIOD              1000
#endif

/* ---------- 3. Hrsensor 配置默认值 ---------- */
#ifndef TCFG_HRSENSOR_RUN_CORE
#define TCFG_HRSENSOR_RUN_CORE                  0
#endif
#ifndef TCFG_HRSENSOR_ALGO_RUN_CORE
#define TCFG_HRSENSOR_ALGO_RUN_CORE             0
#endif
#ifndef TCFG_HRSENSOR_IIC_CH
#define TCFG_HRSENSOR_IIC_CH                    6
#endif
#ifndef TCFG_HRSENSOR_INT_PIN
#define TCFG_HRSENSOR_INT_PIN                   NO_CONFIG_PORT
#endif
#ifndef TCFG_HRSENSOR_PIN_PWR
#define TCFG_HRSENSOR_PIN_PWR                   NO_CONFIG_PORT
#endif
#ifndef TCFG_HRSENSOR_PWR_LEVEL
#define TCFG_HRSENSOR_PWR_LEVEL                 1
#endif
#ifndef TCFG_HRSENSOR_SLEEP_ENABLE
#define TCFG_HRSENSOR_SLEEP_ENABLE              0
#endif
/* 默认按 IO 中断取数：旧行为就是“配了 INT 脚即走中断” */
#ifndef TCFG_HRSENSOR_SAMPLE_BY_IO_INT
#define TCFG_HRSENSOR_SAMPLE_BY_IO_INT          1
#endif
#ifndef TCFG_HRSENSOR_HR_LEVEL
#define TCFG_HRSENSOR_HR_LEVEL                  3
#endif
#ifndef TCFG_HRSENSOR_DRIVER_TIMER_PERIOD
#define TCFG_HRSENSOR_DRIVER_TIMER_PERIOD       200
#endif
#ifndef TCFG_HRSENSOR_UPDATE_PERIOD
#define TCFG_HRSENSOR_UPDATE_PERIOD             1000
#endif

/* ---------- 4. 双分组约束 ---------- */
/* 共用一条 I2C / 一个取数定时器 / 一个算法节拍：两字段必须相同 */
#if TCFG_HRSENSOR_IIC_CH != TCFG_GSENSOR_IIC_CH
#error "Gsensor/Hrsensor 的 IIC 组别相同（共用一条 I2C），如果要用不同i2c需要修改代码"
#endif
#if TCFG_HRSENSOR_DRIVER_TIMER_PERIOD != TCFG_GSENSOR_DRIVER_TIMER_PERIOD
#error "Gsensor/Hrsensor 的驱动取数周期必须相同（共用 pmc 取数定时器），或者修改应用逻辑"
#endif
#if TCFG_HRSENSOR_UPDATE_PERIOD != TCFG_GSENSOR_UPDATE_PERIOD
#error "Gsensor/Hrsensor 的算法更新周期必须相同（共用 pmc 算法节拍），或者修改应用逻辑"
#endif
/* HR 代码段位置只支持 0(全RAM) / 3(全Flash) */
#if (TCFG_HRSENSOR_HR_LEVEL == 1) || (TCFG_HRSENSOR_HR_LEVEL == 2)
#error "Hrsensor 代码段位置只支持 0(全RAM) / 3(全Flash)，或者修改应用逻辑"
#endif

/* 共享宏（下游代码继续用旧名） */
#define TCFG_SENSOR_RUN_CORE                    TCFG_GSENSOR_RUN_CORE
#define TCFG_SENSOR_ALGO_RUN_CORE               TCFG_GSENSOR_ALGO_RUN_CORE
#define TCFG_SENSOR_IIC_CH                      TCFG_GSENSOR_IIC_CH
#define TCFG_SENSOR_INT_PIN                     TCFG_HRSENSOR_INT_PIN
#define TCFG_SENSOR_PIN_PWR                     TCFG_GSENSOR_PIN_PWR
#define TCFG_SENSOR_PWR_LEVEL                   TCFG_GSENSOR_PWR_LEVEL
#define TCFG_SENSOR_SLEEP_ENABLE                TCFG_GSENSOR_SLEEP_ENABLE
#define TCFG_SENSOR_DRIVER_TIMER_PERIOD         TCFG_GSENSOR_DRIVER_TIMER_PERIOD
#define TCFG_SPORT_HEALTH_UPDATE_PERIOD         TCFG_GSENSOR_UPDATE_PERIOD
#define TCFG_SENSOR_GSENSOR_LEVEL               TCFG_GSENSOR_CODE_LEVEL
#define TCFG_SENSOR_HR_CODE_IN_RAM              (TCFG_HRSENSOR_HR_LEVEL == 0)

/* ---------- 5. 取数位置 → sensor hub / 驱动 ---------- */
/*
 * sensor 缺省时仍保留 TCFG_SENSOR_HUB=1 / P11=1：心率/血氧/睡眠模块的 P11 分支会调用
 * sensor_driver_p11_get_data()，裁掉会链接失败；P11 分支也能避开缺失的 master 算法库。
 */
#define TCFG_SENSOR_HUB                         TCFG_SPORT_HEALTH_ENABLE
#define TCFG_SENSOR_HUB_P11 \
    (TCFG_SPORT_HEALTH_ENABLE && ((TCFG_GSENSOR_RUN_CORE == 0) || !TCFG_SPORT_HEALTH_SENSOR_EN))
#if TCFG_SPORT_HEALTH_GSENSOR_EN
#define TCFG_ACCELER_P11_ENABLE                 (TCFG_GSENSOR_RUN_CORE == 0)
#define TCFG_ACCELER_MASTER_ENABLE              (TCFG_GSENSOR_RUN_CORE == 1)
#define TCFG_SENSOR_SC7A20_ENABLE               (TCFG_GSENSOR_RUN_CORE == 1)
#else
/* Gsensor 缺省：不编译取数/算法/驱动，但保留 P11 桥的空壳 */
#define TCFG_ACCELER_P11_ENABLE                 0
#define TCFG_ACCELER_MASTER_ENABLE              0
#define TCFG_SENSOR_SC7A20_ENABLE               0
#endif
#define TCFG_SENSOR_HUB_TASK_ENABLE             TCFG_SPORT_HEALTH_ENABLE

/* 算法服务层开关（sensor_service_motion.c）：与 HAL 的 TCFG_ACCELER_MASTER_ENABLE 解耦，
 * HAL 可以只开驱动取数、不跑算法。默认关：本 SDK 未提供 r3v2 master 算法库，
 * 关闭时 sensor_service_motion.c 注册恒零 service，不引用 algo_motion_* */
#ifndef TCFG_SERIVE_ACCELER_MASTER_ENABLE
#define TCFG_SERIVE_ACCELER_MASTER_ENABLE       0
#endif

/* ---------- 6. 算法位置 → 大核/小核算法模块 ---------- */
#if TCFG_SPORT_HEALTH_GSENSOR_EN && (TCFG_GSENSOR_RUN_CORE == 1) && (TCFG_GSENSOR_ALGO_RUN_CORE == 0)
#error "sensor 在大核、算法在小核不可用：小核拿不到大核的原始数据"
#endif
/* 小核取数 + 大核算法为阶段二功能：需改 sensor_service_motion.c 并补齐 r3v2 算法库 */
#if TCFG_SPORT_HEALTH_GSENSOR_EN && (TCFG_GSENSOR_RUN_CORE == 0) && (TCFG_GSENSOR_ALGO_RUN_CORE == 1)
#error "小核取数+大核算法为阶段二功能：需改 sensor_service_motion.c 并补齐 r3v2 算法库"
#endif
#if (TCFG_GSENSOR_RUN_CORE == 1) && TCFG_SPORT_HEALTH_HR_EN && \
    (TCFG_SPORT_HEALTH_HEART_RATE || TCFG_SPORT_HEALTH_BLOOD_OXYGEN || TCFG_SPORT_HEALTH_DET_WEAR)
#error "Gsensor 跑大核时，Hrsensor 及其功能（心率/血氧/佩戴）必须关闭"
#endif
/* 大核算法库就绪标记：本工程暂缺 r3v2 版 sensor_algorithm_jl_motion.a */
#ifndef TCFG_SENSOR_MSYS_ALGO_LIB_READY
#define TCFG_SENSOR_MSYS_ALGO_LIB_READY         0
#endif
#if TCFG_SPORT_HEALTH_GSENSOR_EN && (TCFG_GSENSOR_RUN_CORE == 1) && !TCFG_SENSOR_MSYS_ALGO_LIB_READY
#error "大核算法库未就绪：补齐 sensor_algorithm_jl_motion.a(r3v2) 后再把 TCFG_SENSOR_MSYS_ALGO_LIB_READY 置 1"
#endif

/* 算法位置只看 ALGO_RUN_CORE，与取数位置解耦 */
#define TCFG_SPORT_HEALTH_ALGO_ON_PMC \
    (TCFG_SPORT_HEALTH_SENSOR_EN && (TCFG_GSENSOR_ALGO_RUN_CORE == 0))
#define TCFG_SPORT_HEALTH_ALGO_ON_MSYS \
    (TCFG_SPORT_HEALTH_SENSOR_EN && (TCFG_GSENSOR_ALGO_RUN_CORE == 1))

/* 大核算法模块（master 直连；当前算法库缺失，运动数据为 0） */
#define TCFG_SPORT_HEALTH_ALGO_GSENSOR \
    (TCFG_SPORT_HEALTH_GSENSOR_EN && TCFG_SPORT_HEALTH_ALGO_ON_MSYS && TCFG_SPORT_HEALTH_NEED_GSENSOR)

/* 小核算法模块（P11） */
#define TCFG_SPORT_HEALTH_PMC_ALGO \
    (TCFG_SPORT_HEALTH_SENSOR_EN && TCFG_SPORT_HEALTH_ALGO_ON_PMC)
#define TCFG_SPORT_HEALTH_P11_ALGO_GSENSOR \
    (TCFG_SPORT_HEALTH_PMC_ALGO && TCFG_SPORT_HEALTH_GSENSOR_EN && TCFG_SPORT_HEALTH_NEED_GSENSOR)
#define TCFG_SPORT_HEALTH_P11_ALGO_HEART_RATE \
    (TCFG_SPORT_HEALTH_PMC_ALGO && TCFG_SPORT_HEALTH_HR_EN && TCFG_SPORT_HEALTH_HEART_RATE)
#define TCFG_SPORT_HEALTH_P11_ALGO_SPO2 \
    (TCFG_SPORT_HEALTH_PMC_ALGO && TCFG_SPORT_HEALTH_HR_EN && TCFG_SPORT_HEALTH_BLOOD_OXYGEN)
#define TCFG_SPORT_HEALTH_P11_DET_WEAR \
    (TCFG_SPORT_HEALTH_PMC_ALGO && TCFG_SPORT_HEALTH_HR_EN && TCFG_SPORT_HEALTH_DET_WEAR)

/* ---------- 7. 小核侧同名宏（大核用作桥接/能力位） ---------- */
#define TCFG_SENSOR_ALGO_GSENSOR_ENABLE \
    (TCFG_SPORT_HEALTH_GSENSOR_EN && TCFG_SPORT_HEALTH_NEED_GSENSOR && TCFG_SPORT_HEALTH_ALGO_ON_PMC)
#define TCFG_SENSOR_ALGO_HEART_RATE_EN \
    (TCFG_SPORT_HEALTH_HR_EN && TCFG_SPORT_HEALTH_HEART_RATE && TCFG_SPORT_HEALTH_ALGO_ON_PMC)
#define TCFG_SENSOR_ALGO_SPO2_ENABLE \
    (TCFG_SPORT_HEALTH_HR_EN && TCFG_SPORT_HEALTH_BLOOD_OXYGEN && TCFG_SPORT_HEALTH_ALGO_ON_PMC)
#define TCFG_SENSOR_DET_WEAR_ENABLE \
    (TCFG_SPORT_HEALTH_HR_EN && TCFG_SPORT_HEALTH_DET_WEAR && TCFG_SPORT_HEALTH_ALGO_ON_PMC)
#define TCFG_SENSOR_DET_WRIST_ENABLE \
    (TCFG_SPORT_HEALTH_GSENSOR_EN && TCFG_SPORT_HEALTH_DET_WRIST && TCFG_SPORT_HEALTH_ALGO_ON_PMC)

/* 心率能力位（RCSP 用），与 sensor 状态解耦 */
#define TCFG_HR_SENSOR_ENABLE \
    (TCFG_SPORT_HEALTH_ENABLE && TCFG_SPORT_HEALTH_HEART_RATE)

/* ---------- 8. IO / 中断 / 供电 ---------- */
/* gsensor 中断位仅保留导出，不作为共享中断使用；共享中断取 Hrsensor 的 INT。 */
#define VC30FX_INT_PIN                          TCFG_SENSOR_INT_PIN
#define TCFG_HR_SENSOR_INT_PORT                 TCFG_SENSOR_INT_PIN
#define TCFG_HR_SENSOR_IO_WAKEUP_ENABLE \
    ((TCFG_SENSOR_INT_PIN != NO_CONFIG_PORT) && TCFG_SPORT_HEALTH_HEART_RATE && \
     TCFG_SPORT_HEALTH_HR_EN && TCFG_HRSENSOR_SAMPLE_BY_IO_INT)
/* gsensor 中断：IO 中断取数或静止休眠都需要 P33 转发 */
#define TCFG_GSENSOR_IO_WAKEUP_ENABLE \
    ((TCFG_GSENSOR_INT_PIN != NO_CONFIG_PORT) && TCFG_SPORT_HEALTH_GSENSOR_EN && \
     (TCFG_ACCELER_SLEEP_ENABLE || TCFG_GSENSOR_SAMPLE_BY_IO_INT))

/* ---------- 9. 节奏 / 后台采样 / 关机前保存运动健康数据 ---------- */
#define TCFG_SPORT_HEALTH_UPDATE_PERIOD_MS      TCFG_SPORT_HEALTH_UPDATE_PERIOD
#ifndef TCFG_SPORT_HEALTH_SAVE_ON_POWEROFF
#define TCFG_SPORT_HEALTH_SAVE_ON_POWEROFF      1
#endif
#ifndef TCFG_SPORT_HEALTH_PMC_SAMPLE_ENABLE
#define TCFG_SPORT_HEALTH_PMC_SAMPLE_ENABLE     0
#endif

/* ---------- 10. 其它 sensorhub 开关 ---------- */
#define TCFG_ALGO_STEP_COUNETER                 DISABLE
/* 静止休眠跟随 sdk_config 的 gsensor 睡眠开关 */
#define TCFG_ACCELER_SLEEP_ENABLE               TCFG_GSENSOR_SLEEP_ENABLE
#define TCFG_GYRO_P11_ENABLE                    DISABLE
#define TCFG_MAGNETIC_P11_ENABLE                DISABLE
#define TCFG_VCHR11_P11_ENABLE                  DISABLE
#define TCFG_HRS3602_P11_ENABLE                 DISABLE

#endif /* HEALTH_MANAGER_CONFIG_H */
