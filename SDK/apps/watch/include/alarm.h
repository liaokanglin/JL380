#ifndef __ALARM_H__
#define __ALARM_H__


#define RTC_ALM_EN  1
#include "typedef.h"
#include "system/includes.h"

#pragma pack(1)
typedef struct _RTC_TIME {
    u16 dYear;		///<年份
    u8 	bMonth;		///<月份
    u8 	bDay;		///<天数
    u8 	bHour;		///<时
    u8 	bMin;		///<分
    u8 	bSec;		///<秒
    //    u8 	bWeekday;	///<星期几
} RTC_TIME;
#pragma pack()

typedef struct __ALARM__ {
    u8 index;
    u8 sw;
    u8 mode;
    struct sys_time time;
    u8 name_len;
} T_ALARM, *PT_ALARM;

typedef struct __alarm_vm__ {
    u16 head;
    T_ALARM alarm;
} T_ALARM_VM, *PT_ALARM_VM;

enum {
    E_ALARM_WRITE_VM_ERR = 0x00,
    E_ALARM_WRITE_VM_SUCC,
};

enum {
    E_ALARM_MODE_ONCE            = 0x00,
    E_ALARM_MODE_EVERY_DAY       = 0x01,
    E_ALARM_MODE_EVERY_MONDAY    = 0x02,
    E_ALARM_MODE_EVERY_TUESDAY   = 0x04,
    E_ALARM_MODE_EVERY_WEDNESDAY = 0x08,
    E_ALARM_MODE_EVERY_THURSDAY  = 0x10,
    E_ALARM_MODE_EVERY_FRIDAY    = 0x20,
    E_ALARM_MODE_EVERY_SATURDAY  = 0x40,
    E_ALARM_MODE_EVERY_SUNDAY    = 0x80,
};

enum {

    E_WEEK_MONDAY = 0x01,
    E_WEEK_TUESDAY,
    E_WEEK_WEDNESDAY,
    E_WEEK_THURSDAY,
    E_WEEK_FRIDAY,
    E_WEEK_SATURDAY,
    E_WEEK_SUNDAY,
};


typedef enum {
    TIME_MEMBER_YEAR = 0x0,
    TIME_MEMBER_MONTH,
    TIME_MEMBER_DAY,
    TIME_MEMBER_HOUR,
    TIME_MEMBER_MIN,
    TIME_MEMBER_SEC,
    TIME_MEMBER_MAX,
} TIME_MEMBER_ENUM;


enum {
    E_SUCCESS = 0x00,
    E_FAILURE,
};

/* macro */
#define M_MAX_SNOOZE_ALARM_NUM    1//目前贪睡闹钟只支持一个，该值不能修改
#define M_MAX_ALARM_NUMS          5
#define M_MAX_ALARM_NAME_LEN      32

#define M_MAX_ALARM_INDEX        (M_MAX_ALARM_NUMS-1)
#define M_MAX_ALARM_MODE         (0xFE)


void alarm_init();
u8   alarm_get_info(PT_ALARM p, u8 index);
void rtc_update_time_api(struct sys_time *time);
void alarm_ring_start();
void alarm_active_flag_set(u8 flag);
u8   alarm_active_flag_get(void);
u8   rtc_calculate_week_val(struct sys_time *data_time);
void rtc_calculate_next_few_day(struct sys_time *data_time, u8 days); //未来几天的日期
u16  month_for_day(u8 month, u16 year);
void *is_sys_time_online();
void alarm_update_info_after_isr(void);
// void alarm_event_handler(struct sys_event *event, void *priv);
u8 alarm_add(PT_ALARM p, u8 index);
void alarm_stop(u8 reason);
void alarm_delete(u8 index);
void alarm_delete_all(void);
u8 alarm_get_active_index(void);
/* 本次响铃的闹钟位图（bit = alarm_tab 表索引）；无响铃为 0。
 * 必须在 alarm_update_info_after_isr() 之前取，之后该值会变成"下一个要响的闹钟"。 */
u8 alarm_get_ringing_map(void);
u8 alarm_get_total(void);
u8 get_alarm_number2table(u8 num, u8 *table);
void alarm_print_all_info(void);
void alarm_snooze();
/* 取消贪睡闹钟：贪睡归属的那条闹钟被关掉或改了时间时调用，避免它按老时间再响。 */
void alarm_snooze_cancel(void);
/* 贪睡闹钟是否还挂着（还没响/还没被清）。 */
u8 alarm_snooze_active(void);
void alm_wakeup_isr(void);

#endif  //end of __ALARM_H__

