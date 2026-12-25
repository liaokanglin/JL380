#ifndef MSYS_SDK_CONFIG_H
#define MSYS_SDK_CONFIG_H

#define SUB_CASE_TYPE_WATCH                 0                // 手表
#define SUB_CASE_TYPE_AI_GLASSES            1                // AI眼镜
#define SUB_CASE_TYPE_DASHBOARD             2                // 仪表盘
#define SUB_CASE_TYPE_KID_CAMERA            3                // 儿童相机
#define SUB_CASE_TYPE_KID_INTERCOM 			4                // 儿童对讲机

#define TCFG_SUB_CASE_TYPE                        SUB_CASE_TYPE_DASHBOARD // 子项目

#define TCFG_IIC_OFFSET_SOFT                      16               // 软件IIC偏移
#define TCFG_IIC_OFFSET_PMC                       6                // PMC IIC偏移
#define TCFG_IIC_OFFSET_HW                        0                // 硬件IIC偏移
#define TCFG_HW_PMC_I2C0_CLK_PORT                 IO_PORTD_10      // PMC iic-0 CLK脚
#define TCFG_HW_PMC_I2C0_DAT_PORT                 IO_PORTD_09      // PMC iic-0 DATA脚
#define TCFG_HW_PMC_I2C0_CLK                      400000           // PMC iic-0波特率
#define TCFG_HW_PMC_I2C1_CLK_PORT                 NO_CONFIG_PORT   // PMC iic-1 CLK脚
#define TCFG_HW_PMC_I2C1_DAT_PORT                 NO_CONFIG_PORT   // PMC iic-1 DATA脚
#define TCFG_HW_PMC_I2C1_CLK                      400000           // PMC iic-1波特率
#define TCFG_LPTOUCH_ENABLE                       0                // 触摸按键配置

#define TCFG_SPORT_HEALTH_MANAGER_ENABLE          0                // 运动健康总开关

#define TCFG_GSENSOR_CONFIG_ENABLE                0                // 传感器使能
#define TCFG_GSENSOR_RUN_CORE                     0                // 驱动运行位置
#define TCFG_GSENSOR_ALGO_RUN_CORE                0                // 算法运行位置
#define TCFG_GSENSOR_IIC_CH                       6                // 传感器i2c组别
#define TCFG_GSENSOR_INT_PIN                      NO_CONFIG_PORT   // 传感器io中断
#define TCFG_GSENSOR_PIN_PWR                      NO_CONFIG_PORT   // 传感器供电IO
#define TCFG_GSENSOR_PWR_LEVEL                    1                // 供电有效电平
#define TCFG_GSENSOR_SLEEP_ENABLE                 0                // 传感器睡眠
#define TCFG_GSENSOR_SAMPLE_BY_IO_INT             0                // 取数方式(0=定时器 1=IO中断)
#define TCFG_GSENSOR_CODE_LEVEL                   2                // 代码段位置
#define TCFG_GSENSOR_DRIVER_TIMER_PERIOD          200              // 驱动取数周期(ms)
#define TCFG_GSENSOR_UPDATE_PERIOD                1000             // 算法更新周期(ms)

#define TCFG_HRSENSOR_CONFIG_ENABLE               0                // 传感器使能
#define TCFG_HRSENSOR_RUN_CORE                    0                // 驱动运行位置
#define TCFG_HRSENSOR_ALGO_RUN_CORE               0                // 算法运行位置
#define TCFG_HRSENSOR_IIC_CH                      6                // 传感器i2c组别
#define TCFG_HRSENSOR_INT_PIN                     NO_CONFIG_PORT   // 传感器io中断
#define TCFG_HRSENSOR_PIN_PWR                     NO_CONFIG_PORT   // 传感器供电IO
#define TCFG_HRSENSOR_PWR_LEVEL                   1                // 供电有效电平
#define TCFG_HRSENSOR_SLEEP_ENABLE                0                // 传感器睡眠
#define TCFG_HRSENSOR_SAMPLE_BY_IO_INT            0                // 取数方式(0=定时器 1=IO中断)
#define TCFG_HRSENSOR_HR_LEVEL                    3                // 代码段位置
#define TCFG_HRSENSOR_DRIVER_TIMER_PERIOD         200              // 驱动取数周期(ms)
#define TCFG_HRSENSOR_UPDATE_PERIOD               1000             // 算法更新周期(ms)

#define TCFG_SENSOR_HR_SAMPLE_ENABLE              0                // 心率后台采样
#define TCFG_SENSOR_SPO2_SAMPLE_ENABLE            0                // 血氧后台采样
#define TCFG_SENSOR_SAMPLE_INTERVAL_MIN           5                // 采样间隔(分钟)
#define TCFG_SPORT_HEALTH_PMC_SAMPLE_ENABLE       0                // 整点数据同步
#define TCFG_SPORT_HEALTH_SAVE_ON_POWEROFF        0                // 关机落盘

#define TCFG_SPORT_HEALTH_SPORT                   0                // 运动
#define TCFG_SPORT_HEALTH_DAILY_ACTIVE            0                // 日常活动
#define TCFG_SPORT_HEALTH_SLEEP                   0                // 睡眠
#define TCFG_SPORT_HEALTH_HEART_RATE              0                // 心率
#define TCFG_SPORT_HEALTH_BLOOD_OXYGEN            0                // 血氧
#define TCFG_SPORT_HEALTH_DET_MENSE               0                // 女性健康
#define TCFG_SPORT_HEALTH_DET_WEAR                0                // 佩戴检测
#define TCFG_SPORT_HEALTH_DET_WRIST               0                // 抬腕亮屏

#define TCFG_BLE_MASTER_MAX_CONN   0     /*BLE最大主机数量*/
#define TCFG_BLE_SLAVE_MAX_CONN    1     /*BLE最大从机数量*/

#define TCFG_BLE_AUDIO_EN          0     /*LE AUDIO*/


#endif
