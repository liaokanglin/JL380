#include "app_config.h"
#include "system/includes.h"
#include "rtc/rtc_dev.h"
#include "health_manager/health_manager.h"
#include "health_manager/sim/shm_sim.h"

#define LOG_TAG_CONST       SPORT_HEALTH_MANAGE
#define LOG_TAG             "[SHM-SIM]"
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

#if (TCFG_SPORT_HEALTH_ENABLE && TCFG_SPORT_HEALTH_SIM_ENABLE)

/* ------------------------------------------------------------------------------------*/
/* 运动健康模拟数据（测试用，开关：board_jl681n_demo_cfg.h 的 TCFG_SPORT_HEALTH_SIM_ENABLE）
 *
 * 无传感器/无 pmc 算法时按真实 RTC 产生数据：心率 80~90、血氧 95~99 随机；
 * 步数自当日 00:00 起 1 步/秒累计，距离 0.75 m/步，热量 0.03 kcal/步。
 * 心率/血氧文件按正常落盘格式（5 分钟一点、整点成组），只补到最近到期的整点；
 * 步数文件按协议 5.20.5 写 6 字节增量，与 shm_mod_daily_active.c 的 4 字节追加互斥。
 */
/* ------------------------------------------------------------------------------------*/

#define SHM_SIM_HR_BASE             (80)
#define SHM_SIM_HR_RANGE            (11)    /* 80~90 */
#define SHM_SIM_SPO2_BASE           (95)
#define SHM_SIM_SPO2_RANGE          (5)     /* 95~99 */

#define SHM_SIM_STRIDE_CM           (75)    /* 0.75 m/步 */
#define SHM_SIM_CALORIE_X100        (3)     /* 0.03 kcal/步 */

/* 当天首个整点落盘在 01:00，文件数据头起始整点记为 1，组 k 对应 k 点数据 */
#define SHM_SIM_FILE_START_HOUR     (1)
#define SHM_SIM_FILE_GROUPS_MAX     (24)    /* 一天最多 24 组 */
#define SHM_SIM_FILE_BUF_MAX        (sizeof(struct health_file_total_head) + \
                                     sizeof(struct health_file_data_head) + \
                                     SHM_SIM_FILE_GROUPS_MAX * SHM_SAMPLE_NUM)

/* 步数记录内容长度：步数 2B + 距离 2B（单位 10 米）+ 热量 2B（协议 5.20.5，增量） */
#define SHM_SIM_STEP_PAYLOAD        (6)

/* 实时步数累计状态：大核无 1s 节拍，改为读取时按 RTC 差值累加 */
static struct {
    u8 inited;
    struct sys_time last;               /* 上次累计时刻 */
    u32 steps;                          /* 当日 00:00 起累计步数 */
} s_sim_active;

/* 文件生成去重：同一日期同一整点只生成一次，整点通过 UPDATE_SEC 有多次调用 */
static struct {
    u8 valid;
    u16 year;
    u8 month;
    u8 day;
    u8 hour;
} s_sim_file_mark;

/* 本次开机是否已清理过非当天文件 */
static u8 s_sim_purge_done;

/* 当日 00:00 起的秒数 */
static u32 shm_sim_sec_of_day(const struct sys_time *time)
{
    return ((u32)time->hour * 60 + time->min) * 60 + time->sec;
}

/* 整文件覆盖写：当天文件已存在则从偏移 0 重写，不存在则新建（超出 max_item 时由
 * 存储层淘汰最旧文件，与正常落盘行为一致） */
static int shm_sim_replace_file(u8 type, u8 *buf, int len, const struct sys_time *time)
{
    int ret;

    void *fp = sport_health_file_open_by_time(type, time->year, time->month, time->day);
    if (!fp) {
        fp = sport_health_file_open(type, 0);
        if (!fp) {
            log_error("%s type:%d open fail", __func__, type);
            return -SHM_ERR_FILE_NOT_FIND;
        }
    }

    ret = sport_health_file_write(fp, buf, 0, len);
    sport_health_file_close(fp);
    if (ret != len) {
        log_error("%s type:%d write fail ret:%d len:%d", __func__, type, ret, len);
        return -SHM_ERR_DATA_ERR;
    }
    return SHM_ERR_OK;
}

/* 读出当天文件内容，返回实际读出长度（无文件返回 0） */
static int shm_sim_read_day_file(u8 type, const struct sys_time *time, u8 *buf, int buf_len)
{
    int len;

    void *fp = sport_health_file_open_by_time(type, time->year, time->month, time->day);
    if (!fp) {
        return 0;
    }

    len = sport_health_file_get_len(fp);
    if (len > buf_len) {
        len = buf_len;
    }
    if (len > 0) {
        sport_health_file_read(fp, buf, 0, len);
    }
    sport_health_file_close(fp);
    return len;
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief shm_sim_hr_like_file 生成心率/血氧当天文件
 *
 * @param type  F_TYPE_HEART / F_TYPE_BLOOD_OXYGEN
 * @param base  随机值下限
 * @param range 随机值范围
 * @param time  当前时刻
 * @note 文件 = 总头 + 单个数据头 + N 组（每组 SHM_SAMPLE_NUM 个 5 分钟采样点）。
 *       数据头 hour 固定为起始整点 1，组 k 对应 k 点；H 点落盘后文件共 H 组。
 *       已落盘的组原样保留，只补新组，避免每小时重写改掉历史随机值。
 */
/* ------------------------------------------------------------------------------------*/
static int shm_sim_hr_like_file(u8 type, u8 base, u8 range, const struct sys_time *time)
{
    struct health_file_total_head head;
    struct health_file_data_head data_head;
    u8 *old_buf = NULL;
    u8 *buf = NULL;
    int old_len = 0;
    int groups = time->hour;            /* 已到期的整点落盘次数 */
    int keep = 0;
    int data_offset = sizeof(struct health_file_total_head) + sizeof(struct health_file_data_head);
    int total;
    int ret;

    if (groups <= 0) {
        return SHM_ERR_OK;              /* 当日还没有到期整点，不建文件 */
    }
    if (groups > SHM_SIM_FILE_GROUPS_MAX) {
        groups = SHM_SIM_FILE_GROUPS_MAX;
    }

    total = data_offset + groups * SHM_SAMPLE_NUM;
    buf = zalloc(total);
    if (!buf) {
        return -SHM_ERR_MOD_ALLOC;
    }

    /* 已有当天文件：仅当是本模拟层建的（起始整点=1）才续用，保留已落盘组 */
    old_buf = zalloc(SHM_SIM_FILE_BUF_MAX);
    if (old_buf) {
        old_len = shm_sim_read_day_file(type, time, old_buf, SHM_SIM_FILE_BUF_MAX);
        if (old_len >= data_offset) {
            struct health_file_total_head *old_head = (struct health_file_total_head *)old_buf;
            struct health_file_data_head *old_data_head =
                (struct health_file_data_head *)(old_buf + sizeof(struct health_file_total_head));
            u16 old_year = old_head->year;
            u16 head_len = old_data_head->len;  /* 数据头声明的采样字节数（大端） */
            sport_health_common_swapX((u8 *)&old_year, (u8 *)&old_year, 2);
            sport_health_common_swapX((u8 *)&head_len, (u8 *)&head_len, 2);
            if (old_head->type == type &&
                old_year == time->year && old_head->month == time->month && old_head->day == time->day &&
                old_data_head->hour == SHM_SIM_FILE_START_HOUR) {
                int avail = old_len - data_offset;  /* 文件里实际可用的采样字节 */
                keep = head_len / SHM_SAMPLE_NUM;
                if (keep * SHM_SAMPLE_NUM > avail) {
                    keep = avail / SHM_SAMPLE_NUM;
                }
                if (keep > groups) {
                    keep = groups;
                }
            }
        }
    }
    if (keep > 0) {
        memcpy(buf + data_offset, old_buf + data_offset, keep * SHM_SAMPLE_NUM);
    }
    if (old_buf) {
        free(old_buf);
    }

    /* 补未落盘的组：每小时 SHM_SAMPLE_NUM 个点，值在 [base, base+range) 内随机 */
    for (int i = keep; i < groups; i++) {
        u8 *samp = buf + data_offset + i * SHM_SAMPLE_NUM;
        for (int j = 0; j < SHM_SAMPLE_NUM; j++) {
            samp[j] = base + rand32() % range;
        }
    }

    memset(&head, 0, sizeof(head));
    head.type = type;
    head.year = time->year;
    head.month = time->month;
    head.day = time->day;
    head.crc = groups * SHM_SAMPLE_NUM; /* 仅需每次不同，不做实际校验 */
    head.version = 0;
    head.interval = SHM_SAMPLE_INTERVAL_MIN;
    head.reserve = 0;
    sport_health_common_swapX((u8 *)&head.year, (u8 *)&head.year, 2);
    memcpy(buf, &head, sizeof(head));

    memset(&data_head, 0, sizeof(data_head));
    data_head.hour = SHM_SIM_FILE_START_HOUR;
    data_head.min = 0;
    data_head.len = groups * SHM_SAMPLE_NUM;
    sport_health_common_swapX((u8 *)&data_head.len, (u8 *)&data_head.len, 2);
    memcpy(buf + sizeof(head), &data_head, sizeof(data_head));

    ret = shm_sim_replace_file(type, buf, total, time);
    free(buf);
    log_info("%s type:%d hour:%d groups:%d keep:%d ret:%d", __func__, type, time->hour, groups, keep, ret);
    return ret;
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief shm_sim_step_file 生成日常活动当天文件
 *
 * @param time 当前时刻
 * @note 文件 = 总头 + N 条记录（数据头 4B + 6B 负载），协议 5.20.5，多字节字段一律大端：
 *       步数(2B) + 距离(2B，单位 10 米) + 热量(2B，单位千卡)，三条均为本小时增量。
 *       步数按 1 步/秒：整点为 3600，当前小时为已过秒数；0~当前整点各一条。
 */
/* ------------------------------------------------------------------------------------*/
static int shm_sim_step_file(const struct sys_time *time)
{
    struct health_file_total_head head;
    struct health_file_data_head data_head;
    int rec_size = sizeof(struct health_file_data_head) + SHM_SIM_STEP_PAYLOAD;
    int records = time->hour + 1;
    int total = sizeof(struct health_file_total_head) + records * rec_size;
    u8 *buf;
    u8 *p;
    int ret;

    buf = zalloc(total);
    if (!buf) {
        return -SHM_ERR_MOD_ALLOC;
    }

    memset(&head, 0, sizeof(head));
    head.type = F_TYPE_STEP;
    head.year = time->year;
    head.month = time->month;
    head.day = time->day;
    head.crc = time->hour;              /* 仅需每次不同，不做实际校验 */
    head.version = 0;
    head.interval = 0xff;
    head.reserve = 0;
    sport_health_common_swapX((u8 *)&head.year, (u8 *)&head.year, 2);
    memcpy(buf, &head, sizeof(head));

    p = buf + sizeof(head);
    for (int i = 0; i < records; i++) {
        /* 整点记录 = 完整一小时；当前小时只写已过秒数。三条字段均为本小时增量 */
        u32 inc_steps = (i < time->hour) ? 3600 : (shm_sim_sec_of_day(time) - (u32)time->hour * 3600);
        u16 step_val = (u16)inc_steps;                              /* 步数：增量，单位步 */
        u16 dist_val = inc_steps * SHM_SIM_STRIDE_CM / 100 / 10;    /* 0.75 米/步 → 米 → 10 米单位 */
        u16 cal_val = inc_steps * SHM_SIM_CALORIE_X100 / 100;       /* 0.03 千卡/步 → 千卡 */

        memset(&data_head, 0, sizeof(data_head));
        data_head.hour = i;
        data_head.min = 0;
        data_head.len = SHM_SIM_STEP_PAYLOAD;
        sport_health_common_swapX((u8 *)&data_head.len, (u8 *)&data_head.len, 2);
        memcpy(p, &data_head, sizeof(data_head));
        /* 负载转大端：APP 按大端解析，小端写入会把 270 读成 3585、108 读成 27648 */
        sport_health_common_swapX((u8 *)&step_val, p + sizeof(data_head), 2);
        sport_health_common_swapX((u8 *)&dist_val, p + sizeof(data_head) + 2, 2);
        sport_health_common_swapX((u8 *)&cal_val, p + sizeof(data_head) + 4, 2);
        p += rec_size;
    }

    ret = shm_sim_replace_file(F_TYPE_STEP, buf, total, time);
    free(buf);
    log_info("%s records:%d ret:%d", __func__, records, ret);
    return ret;
}

u8 shm_sim_heart_rate_get(void)
{
    return SHM_SIM_HR_BASE + rand32() % SHM_SIM_HR_RANGE;
}

u8 shm_sim_blood_oxygen_get(void)
{
    return SHM_SIM_SPO2_BASE + rand32() % SHM_SIM_SPO2_RANGE;
}

int shm_sim_daily_active_get(const struct daily_active *storage, struct algo_value *out)
{
    struct sys_time time;
    u32 total_steps;
    u32 total_calories;
    u32 total_distance;
    u32 base_steps = 0;
    u32 base_calories = 0;
    u32 base_distance = 0;
    s32 delta;

    if (!out) {
        return -SHM_ERR_MOD_INVALID_PARAM;
    }

    rtc_read_time(&time);

    if (!s_sim_active.inited ||
        s_sim_active.last.year != time.year ||
        s_sim_active.last.month != time.month ||
        s_sim_active.last.day != time.day) {
        /* 首次/跨天：从当日 00:00 起算，等价于整天 1 步/秒 */
        s_sim_active.steps = shm_sim_sec_of_day(&time);
        memcpy(&s_sim_active.last, &time, sizeof(time));
        s_sim_active.inited = 1;
    } else {
        delta = get_seconds_delta(&s_sim_active.last, &time);
        if (delta < 0) {
            /* 时钟被回拨：按新时刻重新起算，避免累计值倒退或暴涨 */
            s_sim_active.steps = shm_sim_sec_of_day(&time);
            memcpy(&s_sim_active.last, &time, sizeof(time));
        } else if (delta > 0) {
            s_sim_active.steps += delta;
            memcpy(&s_sim_active.last, &time, sizeof(time));
        }
    }

    total_steps = s_sim_active.steps;
    /* distance 字段按 17bit/130km 口径存米；calories 按 kcal */
    total_distance = total_steps * SHM_SIM_STRIDE_CM / 100;
    total_calories = total_steps * SHM_SIM_CALORIE_X100 / 100;

    /* 模块按 storage(已保存) + algo(增量) 累加：这里返回扣除 storage 后的增量，
     * 保证同一天重启后显示值与文件口径一致，不重复累计 */
    if (storage) {
        base_steps = storage->steps;
        base_calories = storage->calories;
        base_distance = storage->distance;
    }

    memset(out, 0, sizeof(*out));
    out->steps = (total_steps > base_steps) ? (int)(total_steps - base_steps) : 0;
    out->calories = (total_calories > base_calories) ? (int)(total_calories - base_calories) : 0;
    out->distance = (total_distance > base_distance) ? (int)(total_distance - base_distance) : 0;
    return SHM_ERR_OK;
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief shm_sim_purge_stale_files 删除非当天的健康数据文件
 *
 * @param now 当前 RTC 时刻
 * @note 旧 RTC（未校时）或旧固件落盘的文件日期与当天不符，APP 会把它们一并
 *       同步成本机记录，污染当天界面。仅模拟模式清理，正常固件保留真实历史。
 *       当天文件保留，避免同一开机内反复重建。
 */
/* ------------------------------------------------------------------------------------*/
static void shm_sim_purge_stale_files(const struct sys_time *now)
{
    static const u8 types[] = {F_TYPE_STEP, F_TYPE_HEART, F_TYPE_BLOOD_OXYGEN};
    int deleted = 0;

    for (int t = 0; t < (int)(sizeof(types) / sizeof(types[0])); t++) {
        int total = sport_health_file_get_total(types[t]);
        void *fp = sport_health_file_open(types[t], 0);

        if (!fp) {
            continue;
        }
        /* 倒序删除：删掉一项后，后面各项的索引会前移 */
        for (int i = total - 1; i >= 0; i--) {
            struct health_file_total_head head;
            u16 year;

            sport_health_file_get_id(fp, i);
            if (sport_health_file_read(fp, (u8 *)&head, 0, sizeof(head)) != (int)sizeof(head)) {
                continue;
            }
            year = head.year;
            sport_health_common_swapX((u8 *)&year, (u8 *)&year, 2);
            if (year == now->year && head.month == now->month && head.day == now->day) {
                continue;
            }
            if (sport_health_file_delete(fp)) {
                deleted++;
            }
        }
        sport_health_file_close(fp);
    }

    log_info("%s [%d-%d-%d] deleted:%d", __func__, now->year, now->month, now->day, deleted);
}

int shm_sim_sync_files(void)
{
    struct sys_time time;
    int ret = SHM_ERR_OK;
    int err;

    rtc_read_time(&time);

    /* 开机首次同步先清掉非当天文件；校时后 shm_sim_on_time_sync() 还会再清一次 */
    if (!s_sim_purge_done) {
        s_sim_purge_done = 1;
        shm_sim_purge_stale_files(&time);
    }

    if (s_sim_file_mark.valid &&
        s_sim_file_mark.year == time.year && s_sim_file_mark.month == time.month &&
        s_sim_file_mark.day == time.day && s_sim_file_mark.hour == time.hour) {
        return SHM_ERR_OK;              /* 本整点已生成 */
    }

#if TCFG_SPORT_HEALTH_DAILY_ACTIVE
    err = shm_sim_step_file(&time);
    if ((err != SHM_ERR_OK) && (ret == SHM_ERR_OK)) {
        ret = err;
    }
#endif
#if TCFG_SPORT_HEALTH_HEART_RATE
    err = shm_sim_hr_like_file(F_TYPE_HEART, SHM_SIM_HR_BASE, SHM_SIM_HR_RANGE, &time);
    if ((err != SHM_ERR_OK) && (ret == SHM_ERR_OK)) {
        ret = err;
    }
#endif
#if TCFG_SPORT_HEALTH_BLOOD_OXYGEN
    err = shm_sim_hr_like_file(F_TYPE_BLOOD_OXYGEN, SHM_SIM_SPO2_BASE, SHM_SIM_SPO2_RANGE, &time);
    if ((err != SHM_ERR_OK) && (ret == SHM_ERR_OK)) {
        ret = err;
    }
#endif

    if (ret == SHM_ERR_OK) {
        s_sim_file_mark.valid = 1;
        s_sim_file_mark.year = time.year;
        s_sim_file_mark.month = time.month;
        s_sim_file_mark.day = time.day;
        s_sim_file_mark.hour = time.hour;
    }
    return ret;
}

void shm_sim_on_time_sync(void)
{
    struct algo_value tmp;
    struct sys_time time;

    /* 校时后 RTC 才可信：先删掉日期不符的历史文件，避免 APP 同步到旧测试数据 */
    rtc_read_time(&time);
    shm_sim_purge_stale_files(&time);

    /* 再按新 RTC 重锚步数累计（时钟被拨动时重算）并补齐当日文件 */
    shm_sim_daily_active_get(NULL, &tmp);
    shm_sim_sync_files();
}

#endif /* TCFG_SPORT_HEALTH_ENABLE && TCFG_SPORT_HEALTH_SIM_ENABLE */
