#ifndef CONFIG_APP_MUSIC_H
#define CONFIG_APP_MUSIC_H

#include "system/includes.h"
#include "app_main.h"
#include "music/breakpoint.h"
#include "effect/effects_default_param.h"

#if (TCFG_USB_DM_MULTIPLEX_WITH_SD_DAT0)
#define MUSIC_DEV_ONLINE_START_AFTER_MOUNT_EN			0//如果是u盘和SD卡复用， 这里必须为0， 保证usb枚举的时候解码是停止的
#else
#define MUSIC_DEV_ONLINE_START_AFTER_MOUNT_EN			1
#endif

///模式参数结构体
struct __music_task_parm {
    u8 type;
    int val;
};

///music模式控制结构体
struct __music {
    struct __music_task_parm task_parm;
    u16 file_err_counter;//错误文件统计
    u8 file_play_direct;//0:下一曲， 1：上一曲
    u8 scandisk_break;//扫描设备打断标志
    char device_tone_dev[16];
    struct __breakpoint *breakpoint;
    struct music_player *player_hd;
    enum _speed_level speed_mode;
    enum _pitch_level pitch_mode;
    u8 music_busy;
    u8 scandisk_mark;//扫描设备标志
    u8 err_skip_pending;//解码失败触发的"跳下一曲"(绕过起播防抖, 否则坏文件必卡死)
    u16 timer;
    u8  auto_play: 1;
    u8  start_from_head: 1;/* 按断点起播时只沿用曲目(sclust), 从这首开头播, 不续进度 */
};
enum {
    MUSIC_TASK_START_BY_NORMAL = 0x0,
    MUSIC_TASK_START_BY_BREAKPOINT,
    MUSIC_TASK_START_BY_SCLUST,
    MUSIC_TASK_START_BY_NUMBER,
    MUSIC_TASK_START_BY_PATH,
};

void music_task_dev_online_start(char *in_logo);
void music_task_set_parm(u8 type, int val);
/* 进模式按断点起播时, 只沿用断点里的曲目、从头播放(不续上次退出的进度)。
 * on=0 恢复默认的断点续播行为。 */
void music_set_start_from_head(u8 on);
void music_player_err_deal(int err);
//获取music app当前播放的设备
char *music_app_get_dev_cur(void);

/*获取music app当前的断点地址*/
struct audio_dec_breakpoint *music_app_get_dbp_addr(void);

int music_app_msg_handler(int *msg);
struct app_mode *app_enter_music_mode(int arg);
struct music_player *music_app_get_cur_hdl(void);


int music_device_msg_handler(int *msg);

#endif

