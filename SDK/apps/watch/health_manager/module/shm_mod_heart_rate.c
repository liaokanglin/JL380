#include "app_config.h"
#include "app_task.h"
#include "system/timer.h"
#include "app_main.h"
#include "system/includes.h"
#include "key_event_deal.h"

#include "health_manager/health_manager.h"
#include "rtc/rtc_dev.h"
#include "sensor_hub.h"
#if TCFG_SPORT_HEALTH_SIM_ENABLE
#include "health_manager/sim/shm_sim.h"
#endif


#define LOG_TAG_CONST       SPORT_HEALTH_MANAGE
#define LOG_TAG     		"[SHM_HR]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".health_manager.data.bss")
#pragma data_seg(".health_manager.data")
#pragma const_seg(".health_manager.text.const")
#pragma code_seg(".health_manager.text")
#endif
#if (TCFG_SPORT_HEALTH_ENABLE&&TCFG_SPORT_HEALTH_HEART_RATE)

#define HEALTH_RATE_DATA_TEST 		0				//使用模拟数据测试（默认关闭，走 pmc 小核真实数据）
#define HEALTH_FILE_TYPE			F_TYPE_HEART
/* 采样间隔(分钟)：由可视化 TCFG_SENSOR_SAMPLE_INTERVAL_MIN 导出，未导出时缺省 5；
 * 须整除 60 且 60/间隔 <= 16（pmc 环形缓存 16 格），否则后台采样落盘格式会错位。 */
#ifndef TCFG_SENSOR_SAMPLE_INTERVAL_MIN
#define TCFG_SENSOR_SAMPLE_INTERVAL_MIN	5
#endif
#define HEALTH_FILE_INVERVAL		TCFG_SENSOR_SAMPLE_INTERVAL_MIN	//采样间隔(分钟)：整点对齐，每小时 60/间隔 点
#define HEALTH_FILE_STORE_INTERVAL	(60)			//存储间隔(分钟)：满一小时整点落盘一次
#define HEALTH_FILE_VERSION			(0)				//文件格式版本（与日常活动同口径）
/* 总头保留位高字节的格式标记：低字节按协议留给静息心率，高字节标识 data 头 hour 为起始整点。
 * 无此标记的文件是旧格式（hour 存的是最后落盘整点，起点无法还原），落盘时删除重建。 */
#define HEALTH_FILE_RESERVE_MAGIC	(0x0000)
#define HEALTH_SAMPLE_ENABLE		(1)				//硬件采样使能（默认开：后台独立采样，不进页面也采）
#define HEALTH_SAMPLE_DURATION_SEC	(30)			//单次采样时长(秒)
#define HEALTH_SAMPLE_NUM			(HEALTH_FILE_STORE_INTERVAL / HEALTH_FILE_INVERVAL)	//每小时采样点数(12)
#define HEALTH_SAMPLE_RING_LEN		(16)			//环形采样缓存长度(2 的幂，取模用掩码)
#if (TCFG_SENSOR_SAMPLE_INTERVAL_MIN <= 0) || \
    ((60 % TCFG_SENSOR_SAMPLE_INTERVAL_MIN) != 0) || \
    ((60 / TCFG_SENSOR_SAMPLE_INTERVAL_MIN) > HEALTH_SAMPLE_RING_LEN)
#error "TCFG_SENSOR_SAMPLE_INTERVAL_MIN 必须整除 60，且 60/间隔 <= HEALTH_SAMPLE_RING_LEN(16)"
#endif
#define HEALTH_FILE_TEST			0
/* 采样执行方：1=采样窗在 pmc 小核完成，大核整点拉取整包后落盘（必须 P11 双核）；
 * 0=大核本地采样（单核/非 P11 平台回退）。本地采样代码整块保留，切宏即可回退比对。 */
#if TCFG_SENSOR_HUB_P11
#define HEALTH_SAMPLE_SRC_PMC		(1)
#else
#define HEALTH_SAMPLE_SRC_PMC		(0)
#endif
/* pmc 采样总开关：1=大核整点向 pmc 拉取采样整包落盘（须 P11 双核，且小核同侧
 * TCFG_SENSOR_HR_SAMPLE_ENABLE 也打开）；0=不拉取，大核不做后台周期采样。
 * 由可视化 TCFG_SPORT_HEALTH_PMC_SAMPLE_ENABLE 导出；未导出时缺省关闭（与 board cfg 一致）。
 * 两侧开关须同时打开，只开单侧时另一侧的请求只会换来错误回码。 */
#ifndef TCFG_SPORT_HEALTH_PMC_SAMPLE_ENABLE
#define TCFG_SPORT_HEALTH_PMC_SAMPLE_ENABLE	0
#endif
#define HEALTH_PMC_SAMPLE_ENABLE	TCFG_SPORT_HEALTH_PMC_SAMPLE_ENABLE
/* 实际是否走 pmc 采样链路：架构支持且总开关打开。下面一律用本宏做条件编译 */
#define HEALTH_USE_PMC_SAMPLE		(HEALTH_SAMPLE_SRC_PMC && HEALTH_PMC_SAMPLE_ENABLE)
/* 整点落盘允许偏差(分钟)：1 分钟以内视为节拍正常抖动，超过即认定整点已不可信，
 * 本段采样整段丢弃。与 common/health_manager.c 的同名宏保持一致。 */
#define SHM_HOUR_DRIFT_TOLERATE_MIN	(1)
/* 文件布局：总头 + 单个数据头 + 数据区（自起始整点起每整点一组，每组 HEALTH_SAMPLE_NUM 字节） */

/* 采样状态：采样点写进环形缓存，整点在环内取「最近 HEALTH_SAMPLE_NUM 个刻度」落盘；
 * 环内旧点由新点自然覆盖，取数永远是最新的。 */
struct hr_sample_data {
    u8 buf[HEALTH_SAMPLE_RING_LEN];	//环形采样缓存（连续 HEALTH_SAMPLE_NUM 格 = 最近 HEALTH_SAMPLE_NUM 个刻度）
    u8 wr;							//写指针：下一个采样点的落位
    u8 cnt;							//环内已写入点数（饱和到 RING_LEN）
    u8 slot;						//上次启动采样的刻度号(0xff=本小时尚未启动)
    u8 running;						//采样进行中
    u8 tick;						//本次采样已持续秒数
    u8 algo_on;						//算法当前是否由本模块开启
    u8 user_enable;					//页面/上层使能（算法需常开）
#if HEALTH_USE_PMC_SAMPLE
    u8 ready;						//pmc 采样包已到，待 health_manager 任务落盘
#endif
};

struct heart_rate_data {
    u8 status;
    u8 hr_cur;
    u8 hr_max;
    u8 hr_min;
    u8 hr_avg;
    u16 avg_cnt;
    struct hr_sample_data sample;	//后台硬件采样状态
};

#define HR_MAX_DEFAULT  (0x0)
#define HR_MIN_DEFAULT  (0xff)
#define HR_CUR_DEFAULT  (0x0)

static struct heart_rate_data __info = {0};

/* 采样点入环：写指针环形前进，最旧的点被自然覆盖 */
#if (!HEALTH_SAMPLE_SRC_PMC || HEALTH_USE_PMC_SAMPLE)/* 至少一条后台采样链路启用时才需要 */
static void hr_mod_ring_push(u8 val)
{
    __info.sample.buf[__info.sample.wr] = val;
    __info.sample.wr = (__info.sample.wr + 1) & (HEALTH_SAMPLE_RING_LEN - 1);
    if (__info.sample.cnt < HEALTH_SAMPLE_RING_LEN) {
        __info.sample.cnt++;
    }
}
#endif

/* 取环内最新 n 个点，按「旧→新」右对齐写入 out 尾部，返回实际取到的点数（0=环内尚空）。
 * 环内不足 n 个点时补 0 落在前部，最新点始终对齐槽位最后一格，读侧展开时间轴才不整体前移。 */
static u8 hr_mod_ring_take(u8 *out, u8 n)
{
    u8 i, start, take = n;

    if (take > HEALTH_SAMPLE_RING_LEN) {
        take = HEALTH_SAMPLE_RING_LEN;
    }
    if (take > __info.sample.cnt) {
        take = __info.sample.cnt;	/* 环内还不足 n 个点时，只取已有的 */
    }
    start = (__info.sample.wr - take) & (HEALTH_SAMPLE_RING_LEN - 1);
    for (i = 0; i < take; i++) {
        out[n - take + i] = __info.sample.buf[(start + i) & (HEALTH_SAMPLE_RING_LEN - 1)];
    }
    return take;
}


/* ------------------------------------------------------------------------------------*/
/**
 * @brief hr_mod_value_clr 重置统计数据
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
static int hr_mod_value_clr()
{
    /* if(__info.status == SHM_MOD_STA_ENABLE){ */
    /* return -SHM_ERR_MOD_STA_ERR; */
    /* } */
    __info.hr_cur = HR_CUR_DEFAULT;
    __info.hr_min = HR_MIN_DEFAULT;
    __info.hr_max = HR_MAX_DEFAULT;
    __info.hr_avg = HR_CUR_DEFAULT;
    __info.avg_cnt = 0;
    return  SHM_ERR_OK;
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief hr_mod_algo_switch 统一算法开关
 *
 * @param on 本次请求（0=请求关闭，1=请求打开）
 * @note 页面使能与后台采样两条路径共用：只要任一方需要，算法保持打开，
 *       避免两条路径互相覆盖对方的开关状态。
 */
/* ------------------------------------------------------------------------------------*/
static void hr_mod_algo_switch(int on)
{
    int want = (on || __info.sample.user_enable) ? 1 : 0;

    if (want == __info.sample.algo_on) {
        return;
    }
    __info.sample.algo_on = want;
    __info.status = want ? SHM_MOD_STA_ENABLE : SHM_MOD_STA_DISABLE;
    sport_health_manager_msg_post_self(SHM_MOD_HEART_RATE_ALGO,
                                       want ? SHM_CMD_ENABLE : SHM_CMD_DISBALE, NULL);
    log_info("%s on:%d", __func__, want);
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief hr_mode_file_read 读取文件记录
 *
 * @param p
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
static int hr_mode_file_read(struct health_file_data_info *p)
{
    struct sys_time time;
#if 0//只读当天
    rtc_read_time(&time);
#else//由句柄指定日期
    memcpy(&time, &p->file_time, sizeof(struct sys_time));
#endif
    void *fp  = sport_health_file_open_by_time(HEALTH_FILE_TYPE, time.year, time.month, time.day);
    if (!fp) {
        return -SHM_ERR_FILE_NOT_FIND;
    }
    int file_len = sport_health_file_get_len(fp);
    int data_offset = sizeof(struct health_file_total_head) + sizeof(struct health_file_data_head);

    /* 采样间隔（相邻采样点间隔分钟数），供上层换算时间轴 */
    p->interval = HEALTH_FILE_INVERVAL;
    p->rlen = file_len - data_offset;
    p->rbuf = zalloc(p->rlen);
    sport_health_file_read(fp, p->rbuf, data_offset, p->rlen);
    return SHM_ERR_OK;
}

/* 续写：把 samp 落到本整点对应的组。中间跳过的整点补 0 组，使读侧按
 * 「起始整点 + 组序号」还原的时间轴保持连续。返回写入后文件长度，负值为错误码。 */
static int hr_file_append_record(void *fp, const u8 *samp, const struct sys_time *cur_time,
                                 struct health_file_total_head *file_head)
{
    struct health_file_data_head data_head = {0};
    sport_health_file_read(fp, (u8 *) &data_head, sizeof(struct health_file_total_head),
                           sizeof(struct health_file_data_head));
    sport_health_common_swapX((u8 *) &data_head.len, (u8 *) &data_head.len, 2);
    /* slot 为本整点在文件内的组序号；小于已落盘组数说明该整点已写过，跳过（幂等） */
    int slot = (int) cur_time->hour - (int) data_head.hour;
    int stored = data_head.len / HEALTH_SAMPLE_NUM;
    if (slot < stored) {
        if (slot < 0) {
            log_info("%s rtc back, hour:%d start:%d drop", __func__, cur_time->hour, data_head.hour);
        }
        return 0;
    }
    int base = sizeof(struct health_file_total_head) + sizeof(struct health_file_data_head);
    u8 zero[HEALTH_SAMPLE_NUM] = {0};
    for (int i = stored; i < slot; i++) {
        int wr = sport_health_file_write(fp, zero, base + i * HEALTH_SAMPLE_NUM, HEALTH_SAMPLE_NUM);
        if (wr != base + i * HEALTH_SAMPLE_NUM + HEALTH_SAMPLE_NUM) {
            log_error("%s fill zero fail slot:%d ret:%d", __func__, i, wr);
            return -SHM_ERR_DATA_ERR;
        }
    }
    int data_offset = base + slot * HEALTH_SAMPLE_NUM;
    int file_len = sport_health_file_write(fp, (u8 *) samp, data_offset, HEALTH_SAMPLE_NUM);
    if (file_len != data_offset + HEALTH_SAMPLE_NUM) {
        log_error("%s write fail offset:%d len:%d", __func__, data_offset, file_len);
        return -SHM_ERR_DATA_ERR;
    }
    //更新校验值//只需要crc不同，即可，不做实际校验。
    file_head->crc = (slot + 1) * HEALTH_SAMPLE_NUM;
    sport_health_common_swapX((u8 *) &file_head->year, (u8 *) &file_head->year, 2);
    sport_health_file_update(fp, (u8 *) file_head, 0, sizeof(struct health_file_total_head));
    /* 数据头原地更新（len = 已落盘组数 * 每组字节数），hour 保持起始整点不变 */
    data_head.len = (slot + 1) * HEALTH_SAMPLE_NUM;
    sport_health_common_swapX((u8 *) &data_head.len, (u8 *) &data_head.len, 2);
    sport_health_file_update(fp, (u8 *) &data_head, sizeof(struct health_file_total_head),
                             sizeof(struct health_file_data_head));
    return file_len;
}

/* 新建当天文件：依次写总头、数据头、首组采样。返回写入后文件长度，负值为错误码。 */
static int hr_file_create_file(void *fp, const u8 *samp, const struct sys_time *cur_time,
                               struct health_file_total_head *file_head)
{
    /* 数据头只有一个：hour 为本文件数据的起始整点（min 恒为 0），len 为已落盘字节数。
     * 数据区自起始整点起按整点顺序排列，第 k 组对应起始整点 + k 小时。 */
    struct health_file_data_head data_head = {
        .hour = cur_time->hour,
        .min = 0,
        .len = HEALTH_SAMPLE_NUM,
    };
    sport_health_common_swapX((u8 *) &file_head->year, (u8 *) &file_head->year, 2);
    int file_len = sport_health_file_write(fp, (u8 *) file_head, 0, sizeof(struct health_file_total_head));
    if (file_len != sizeof(struct health_file_total_head)) {
        log_error("%s write total head fail len:%d", __func__, file_len);
        return -SHM_ERR_DATA_ERR;
    }

    sport_health_common_swapX((u8 *) &data_head.len, (u8 *) &data_head.len, 2);
    file_len = sport_health_file_write(fp, (u8 *) &data_head, file_len, sizeof(struct health_file_data_head));

    /* 首组采样值紧接数据头 */
    int data_offset = sizeof(struct health_file_total_head) + sizeof(struct health_file_data_head);
    file_len = sport_health_file_write(fp, (u8 *) samp, data_offset, HEALTH_SAMPLE_NUM);
    if (file_len != data_offset + HEALTH_SAMPLE_NUM) {
        log_error("%s write data fail offset:%d len:%d", __func__, data_offset, file_len);
        return -SHM_ERR_DATA_ERR;
    }

    /* 更新校验值：只需 crc 不同即可，不做实际校验 */
    file_head->crc = HEALTH_SAMPLE_NUM;
    sport_health_file_update(fp, (u8 *) file_head, 0, sizeof(struct health_file_total_head));
    return file_len;
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief hr_mode_file_save 保存数据到文件
 *
 * @param p_time 落盘时刻（NULL=取当前 RTC）
 * @note 数据头只有一个：hour 为本文件数据的起始整点，数据区自起始整点起每整点一组。
 *       缓存不足时补 0，保持组定长便于读侧解析。
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/

static int hr_mode_file_save(struct sys_time *p_time)
{
    int ret = SHM_ERR_OK;
    struct sys_time time;
    u8 samp[HEALTH_SAMPLE_NUM] = {0};	/* 环内最新 HEALTH_SAMPLE_NUM 格（不足补 0，保持组定长） */

    if (p_time) {
        memcpy(&time, p_time, sizeof(struct sys_time));
    } else {
        rtc_read_time(&time);
    }

    /* 取环内最新 HEALTH_SAMPLE_NUM 个点落盘；环内不足则补 0，保持组定长便于读侧解析 */
    hr_mod_ring_take(samp, HEALTH_SAMPLE_NUM);
    log_info("%s save hour:%d min:%d ring_cnt:%d", __func__, time.hour, time.min, __info.sample.cnt);
    struct health_file_total_head file_head = {
        .type = HEALTH_FILE_TYPE,
        .year = time.year,
        .month = time.month,
        .day  = time.day,
        .crc  = 0xffff,
        .version = HEALTH_FILE_VERSION,
        .reserve = HEALTH_FILE_RESERVE_MAGIC,
        .interval = HEALTH_FILE_INVERVAL,
    };

    void *fp = sport_health_file_open_by_time(HEALTH_FILE_TYPE, time.year, time.month, time.day);
    if (fp) {
        struct health_file_total_head old_head = {0};
        sport_health_file_read(fp, (u8 *) &old_head, 0, sizeof(struct health_file_total_head));
        if ((old_head.reserve & 0xFF00) != HEALTH_FILE_RESERVE_MAGIC) {
            /* 旧格式文件无此标记，其 hour 存的是最后落盘整点，起点无法还原，删掉按新格式重建 */
            log_info("%s rebuild file, old reserve:%04x", __func__, old_head.reserve);
            sport_health_file_delete(fp);
            sport_health_file_close(fp);
            fp = NULL;
        } else {
            /* 低字节按协议留给静息心率，续写时保留原值，仅维护高字节格式标记 */
            file_head.reserve = (old_head.reserve & 0x00FF) | HEALTH_FILE_RESERVE_MAGIC;
        }
    }
    if (!fp) {
        fp = sport_health_file_open(HEALTH_FILE_TYPE, 0);
        if (!fp) {
            log_error("%s file open fail", __func__);
            return -SHM_ERR_FILE_NOT_FIND;
        }
        ret = hr_file_create_file(fp, samp, &time, &file_head);
    } else {
        ret = hr_file_append_record(fp, samp, &time, &file_head);
    }
    sport_health_file_close(fp);
    /* 内部写入函数以文件长度表示成功，此处统一转为模块约定的错误码 */
    return (ret < 0) ? ret : SHM_ERR_OK;
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief hr_mode_update_sec_deal 测量时更新数据
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
static int hr_mode_update_sec_deal()
{
    u8 heart_rate = 0;
    int ret = SHM_ERR_OK;
#if TCFG_SPORT_HEALTH_SIM_ENABLE
    /* 模拟模式：不依赖 pmc 心率算法，直接给 80~90 随机值 */
    heart_rate = shm_sim_heart_rate_get();
#else
    ret = sport_health_manager_value_get(SHM_MOD_HEART_RATE_ALGO, SHM_GET_TYPE_REAL_VALUE, &heart_rate);
#if HEALTH_RATE_DATA_TEST
    heart_rate = 80 + rand32() % 30;
#endif//HEALTH_RATE_DATA_TEST
#endif
    if (heart_rate) {
        __info.hr_cur = heart_rate;
        __info.hr_max = (__info.hr_cur > __info.hr_max) ? __info.hr_cur : __info.hr_max;
        __info.hr_min = (__info.hr_cur < __info.hr_min) ? __info.hr_cur : __info.hr_min;
        if (__info.avg_cnt) {
            u32 hr_sum  = __info.hr_avg * __info.avg_cnt + __info.hr_cur;
            __info.avg_cnt ++;
            __info.hr_avg = hr_sum / __info.avg_cnt;
        } else {
            __info.avg_cnt ++;
            __info.hr_avg = __info.hr_cur;
        }

        __info.status = SHM_MOD_STA_DATA_UPDATE_SUCC;
    }
    log_debug("%s hr:%d hr_cur:%d min:%d max:%d avg:%d", __func__, heart_rate, __info.hr_cur, __info.hr_min, __info.hr_max, __info.hr_avg);
    return  ret;
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief hr_mod_sample_deal 后台硬件采样（由 UPDATE_SEC 每秒驱动）
 *
 * @param time 当前时刻
 * @note 采样刻度整点对齐：每小时第 0/5/10…/55 分钟各启动一次采样，持续
 *       HEALTH_SAMPLE_DURATION_SEC 秒后把结果存入缓存，满一小时后整点整组落盘。
 * @note 仅 HEALTH_SAMPLE_SRC_PMC=0（大核本地采样）时编译。
 */
/* ------------------------------------------------------------------------------------*/
#if !HEALTH_SAMPLE_SRC_PMC
static void hr_mod_sample_deal(struct sys_time *time)
{
    u8 slot = time->min / HEALTH_FILE_INVERVAL;

    if (__info.sample.running) {
        /* 采样中：计时到点则收尾存缓存 */
        if (__info.sample.tick < HEALTH_SAMPLE_DURATION_SEC) {
            __info.sample.tick++;
            return;
        }
        __info.sample.running = 0;
        __info.sample.tick = 0;
        /* 顺序入环：环内始终保留最近若干次采样，落盘时取最新 HEALTH_SAMPLE_NUM 个；
         * slot 仅作去重用途——非整点开机时前面几个刻度本就采不到。 */
        hr_mod_ring_push(__info.hr_cur);
        hr_mod_algo_switch(0);/* 页面未使能时归还算法 */
        log_info("%s done ring_cnt:%d hr:%d", __func__, __info.sample.cnt, __info.hr_cur);
        return;
    }

    /* 未到采样刻度不启动 */
    if ((time->min % HEALTH_FILE_INVERVAL) || (slot == __info.sample.slot)) {
        return;
    }
    __info.sample.slot = slot;
    __info.sample.running = 1;
    __info.sample.tick = 0;
    hr_mod_algo_switch(1);
    log_info("%s start slot:%d", __func__, slot);
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief hr_mod_hour_file_check 整点落盘检查（由 UPDATE_SEC 驱动，仅 0 分执行）
 *
 * @param time 当前时刻（与采样共用同一次读时，避免跨秒不一致）
 *
 * @return
 * @note 与日常活动（shm_daily_active_hour_file）同规则：整点写一笔，槽位号 = 小时。
 * @note 仅 HEALTH_SAMPLE_SRC_PMC=0（大核本地采样）时编译。
 */
/* ------------------------------------------------------------------------------------*/
static int hr_mod_hour_file_check(struct sys_time *time)
{
    static u8 last_hour = 0xff;/* 去重：整点这一分钟内只落盘一次 */
    static u8 last_day  = 0xff;

    if (time->min != 0) {
        return SHM_ERR_OK;/* 仅整点（0 分）执行 */
    }
    if ((time->hour == last_hour) && (time->day == last_day)) {
        return SHM_ERR_OK;/* 该整点已落盘 */
    }

    int ret = hr_mode_file_save(time);
    if (ret == SHM_ERR_OK) {
        /* 仅落盘成功才记去重标记：失败时本分钟内会继续重试 */
        last_hour = time->hour;
        last_day  = time->day;
        /* 本小时采样已落盘。环不清空：后续新点会自然覆盖旧点，取数始终是最新的；
         * 本小时没采到的位置由落盘时的补 0 承担。 */
        __info.sample.slot = 0xff;
    }
    return ret;
}
#endif

#if HEALTH_USE_PMC_SAMPLE
/* ------------------------------------------------------------------------------------*/
/**
 * @brief hr_mod_pmc_sample_deal PMC 采样模式：整点拉取 + 回传落盘
 *
 * @param time 当前时刻
 * @note 采样窗在小核完成，大核不碰器件。整点发一次跨核拉取，小核回传后由
 *       sensor_driver_p11 转投 SHM_CMD_UPDATE_SAMPLE_P11 置 ready，
 *       真正落盘留在这里（health_manager 任务的 1s 节拍）——回传回调跑在
 *       pmc 消息线程，不能在那里做 flash 写。
 */
/* ------------------------------------------------------------------------------------*/
static void hr_mod_pmc_sample_deal(struct sys_time *time)
{
    static u8 last_req_hour = 0xff;/* 去重：一个整点只发起一次拉取 */
    static u8 last_req_day  = 0xff;

    if (__info.sample.ready) {
        /* 整点校验：数据由整点拉取而来，只有落在整点窗口内才承认其时间归属。
         * 1s 节拍会漂、时钟可能被调整，拖到窗口外才落盘则整点已不确定，整段抛弃。 */
        if (time->min > SHM_HOUR_DRIFT_TOLERATE_MIN) {
            log_error("%s drop sample: min %d > %d, ring_cnt:%d", __func__,
                      time->min, SHM_HOUR_DRIFT_TOLERATE_MIN, __info.sample.cnt);
            /* 只丢弃本次回传：环内已有数据由后续新点覆盖，不需要额外清空 */
            __info.sample.ready = 0;
            return;
        }
        /* 回传已到：立即落盘，槽位号取落盘时刻的小时。以落盘时刻为唯一时间锚点，
         * 回传延迟、重试、时钟调整都不会把数据挂到错误的槽位。 */
        struct sys_time save_time = *time;
        save_time.min  = 0;
        save_time.sec  = 0;
        __info.sample.ready = 0;
        /* 落盘后不清环：取数始终取最新，旧点由后续入环的新点自然覆盖 */
        if (hr_mode_file_save(&save_time) != SHM_ERR_OK) {
            log_error("%s save fail hour:%d", __func__, save_time.hour);
        } else {
            /* 落盘完成即以当前 RTC 重排下一次整点唤醒（与开机、调时同一入口） */
            shm_hour_wake_timer_resync();
        }
    }

    if (time->min != 0) {
        return;/* 仅整点发起拉取 */
    }
    if ((time->hour == last_req_hour) && (time->day == last_req_day)) {
        return;/* 本整点已发起，等回传，不重复请求 */
    }
    last_req_hour = time->hour;
    last_req_day  = time->day;
    sensor_driver_p11_get_data(SHM_MOD_HEART_RATE_ALGO, SHM_GET_TYPE_SAMPLE_BUF);
    log_info("%s req pmc sample hour:%d", __func__, time->hour);
}
#endif

static int hr_mod_io_ctrl(int cmd, void *priv)
{
    int ret = SHM_ERR_OK;
    switch (cmd) {
    case SHM_CMD_INIT:
        /* 采样状态随 __info 一起复位；slot 用 0xff 表示"本小时尚未启动采样" */
        memset(&__info.sample, 0, sizeof(__info.sample));
        __info.sample.slot = 0xff;
        hr_mod_value_clr();
        break;
    case SHM_CMD_ENABLE:
        __info.sample.user_enable = 1;
        hr_mod_algo_switch(1);
        break;
    case SHM_CMD_DISBALE:
        __info.sample.user_enable = 0;
        hr_mod_algo_switch(0);
        break;
    case SHM_CMD_UPDATE:
    case SHM_CMD_UPDATE_SEC: {
        struct sys_time time;
        rtc_read_time(&time);
        if (__info.status == SHM_MOD_STA_ENABLE || (__info.status == SHM_MOD_STA_DATA_UPDATE_SUCC) || (__info.status == SHM_MOD_STA_DATA_UPDATE_NULL)) {
            hr_mode_update_sec_deal();
        }
#if TCFG_SPORT_HEALTH_SIM_ENABLE
        /* 模拟模式：按 RTC 补齐当日模拟数据并落盘，不拉取 pmc 采样 */
        shm_sim_sync_files();
#elif HEALTH_USE_PMC_SAMPLE
        hr_mod_pmc_sample_deal(&time);/* pmc 采样模式：整点拉取 + 回传落盘 */
#elif !HEALTH_SAMPLE_SRC_PMC
        hr_mod_hour_file_check(&time);/* 整点（0 分）落盘整组采样 */
#if HEALTH_SAMPLE_ENABLE
        hr_mod_sample_deal(&time);/* 采样刻度启动/收尾后台采样 */
#endif
#endif
    }
    break;
#if HEALTH_USE_PMC_SAMPLE
    case SHM_CMD_UPDATE_SAMPLE_P11: {
        /* 小核整点回传的采样整包：此处只暂存，落盘留到下一个 1s 节拍
         * （本回调跑在 pmc 消息线程上下文，不能在这里写 flash） */
        struct shm_sample_pack *pack = (struct shm_sample_pack *)priv;
        u8 i;
        if (pack == NULL) {
            ret = -SHM_ERR_MOD_INVALID_PARAM;
            break;
        }
        if (pack->sample_int != HEALTH_FILE_INVERVAL) {
            log_error("%s sample_int mismatch:%d expect:%d", __func__, pack->sample_int, HEALTH_FILE_INVERVAL);
        }
        /* 顺序入环：小核某轮回传不足整包时环内旧点自然补齐，落盘取到的是完整窗口
         * 而非半包数据后接 0。data_size==0 时本次不入环，环内容保持不动。 */
        for (i = 0; i < pack->data_size && i < SHM_SAMPLE_DATA_LEN; i++) {
            hr_mod_ring_push(pack->data[i]);
        }
        __info.sample.ready = 1;
        log_info("%s pack size:%d ring_cnt:%d", __func__, pack->data_size, __info.sample.cnt);
        /* 立即投递落盘消息：本回调跑在 pmc 消息线程不能写 flash，投给 health_manager
         * 任务后本秒内落盘。若等到下一个整点，落盘与拉取交替会退化成两小时才落一次。 */
        sport_health_manager_msg_post(SHM_MOD_HEART_RATE, SHM_CMD_UPDATE_SEC, NULL, 0);
    }
    break;
#endif
    case SHM_CMD_SAVE_SINGLE:
    case SHM_CMD_SAVE_CONTINUE:
#if TCFG_SPORT_HEALTH_SIM_ENABLE
        /* 模拟模式：整点数据已按 RTC 落盘，这里只补一次（未到整点时为幂等空操作），
         * 不写采样环（环内无真实采样点） */
        shm_sim_sync_files();
#elif HEALTH_FILE_INVERVAL
        /* 关机/主动保存：不受整点门控限制，按当前时刻覆盖本小时槽位 */
        hr_mode_file_save(NULL);
#endif
        break;
    case SHM_CMD_CLEAR_VALUE:
        __info.status = SHM_MOD_STA_DATA_UPDATE_NULL;
        hr_mod_value_clr();
        /* 级联清 ALGO 层缓存：只清本层会被 L2 旧值在下次取值时重新灌回 */
        sport_health_manager_msg_post_self(SHM_MOD_HEART_RATE_ALGO, SHM_CMD_CLEAR_VALUE, NULL);
        break;
    default:
        break;
    }
    return ret;
}

static int hr_mod_get_value(int type, void *priv)
{
    int ret = SHM_ERR_OK;

    /* 大核已取消每秒节拍（见 sport_health_manager_init），改由读取方按需触发跨核拉取：
     * 否则 status 停在 ENABLE，UI/APP 每次取数都拿到 DATA_ERR。复用 update_sec_deal
     * 同步维护 max/min/avg，统计口径与整点 UPDATE_ALL 一致。 */
    if (type == SHM_GET_TYPE_REAL_VALUE
        || __info.status != SHM_MOD_STA_DATA_UPDATE_SUCC) {
        hr_mode_update_sec_deal();
    }
    switch (type) {
    case SHM_GET_TYPE_REAL_VALUE:
        if (__info.status ==  SHM_MOD_STA_DATA_UPDATE_SUCC) {
            memcpy(priv, &__info.hr_cur, 1);
        } else {
            ret = SHM_ERR_DATA_ERR;
        }
        break;
    case SHM_GET_TYPE_MAX_VALUE:
        if (__info.status ==  SHM_MOD_STA_DATA_UPDATE_SUCC) {
            memcpy(priv, &__info.hr_max, 1);
        } else {
            ret = SHM_ERR_DATA_ERR;
        }
        break;
    case SHM_GET_TYPE_MIN_VALUE:
        if (__info.status ==  SHM_MOD_STA_DATA_UPDATE_SUCC) {
            memcpy(priv, &__info.hr_min, 1);
        } else {
            ret = SHM_ERR_DATA_ERR;
        }
        break;
    case SHM_GET_TYPE_AVG_VALUE:
        if (__info.status ==  SHM_MOD_STA_DATA_UPDATE_SUCC) {
            memcpy(priv, &__info.hr_avg, 1);
        } else {
            ret = SHM_ERR_DATA_ERR;
        }
        break;
    case SHM_GET_TYPE_REC_VALUE: {
        ret = hr_mode_file_read((struct health_file_data_info *)priv);
    }
    break;
    default:
        ret = -SHM_ERR_MOD_NO_THIS_TYPE;
        break;
    }
    return ret;
}

REGISTER_SPORT_HEALTH_MODULE(heart_rate)
{
    .module = SHM_MOD_HEART_RATE,
    .io_ctrl = hr_mod_io_ctrl,
    .get_value = hr_mod_get_value,
};
#endif
