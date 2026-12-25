#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".music_app_msg_handler.data.bss")
#pragma data_seg(".music_app_msg_handler.data")
#pragma const_seg(".music_app_msg_handler.text.const")
#pragma code_seg(".music_app_msg_handler.text")
#endif
#include "key_driver.h"
#include "app_main.h"
#include "init.h"
#include "dev_manager.h"
#include "music/music_player.h"
#include "music/breakpoint.h"
#include "app_music.h"
#include "audio_config.h"
#include "scene_switch.h"
#include "node_param_update.h"
#include "clock_manager/clock_manager.h"
#include "video_api.h"
#include "btstack/avctp_user.h"
#include "rcsp.h"

extern struct __music music_hdl;

/* 切歌防抖窗口: 距上次解码启动/停止不足该值时, NEXT/PREV 直接丢弃。
 * 闭源 jlstream 在极短时间的 start/stop 下会反复创建/销毁 4 个解码线程,
 * 长时间反复后踩坏多区内存的堆元数据(压测已复现 multi_pmalloc 崩溃)。 */
#define MUSIC_SWITCH_DEBOUNCE_MS    1000

/* 主动推送音乐播放状态(0x09 SYS_INFO_AUTO_UPDATE 的 Bit0)。
 * APP 点播放后约 70ms 就查询, 此时音乐任务尚未切换完成, 故在真正播放后再补推一次。
 * src: 触发来源, 仅用于串口定位 */
static void music_rcsp_play_status_update(const char *src)
{
    struct file_player *file_player = get_music_file_player();
    int play_status = file_player ? music_file_get_player_status(file_player) : -1;

    printf("[MUSIC] rcsp push, src=%s play_status=%d is_play=%d\n",
           src, play_status, play_status == FILE_PLAYER_START);
    RCSP_UPDATE(MUSIC_FUNCTION_MASK, BIT(0));//Bit0: 播放状态(状态+进度+播放设备)
#if RCSP_MODE && RCSP_DEVICE_STATUS_ENABLE
    /* APP 只在收到 0x09 的 FUNCTION_MODE 推送时才重新 GetSysInfo, 音乐属性
       推送不会触发解析; 故补推一次当前模式, 驱动 APP 取到最新播放状态 */
    function_change_inform(APP_MUSIC_TASK, 0);
#endif
}

/* 儿童相机: 无设备可播退出音乐回主界面 idle; 其他产品保持原有按链表切下一模式 */
#if (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_CAMERA)
#define MUSIC_ERR_EXIT_MSG      APP_MSG_GOTO_MODE
#define MUSIC_ERR_EXIT_ARG      APP_MODE_IDLE
#else
#define MUSIC_ERR_EXIT_MSG      APP_MSG_GOTO_NEXT_MODE
#define MUSIC_ERR_EXIT_ARG      0
#endif

//*----------------------------------------------------------------------------*/
/**@brief    music 模式解码错误处理
   @param    err:错误码，详细错误码描述请看MUSIC_PLAYER错误码表枚举
   @return
   @note
*/
/*----------------------------------------------------------------------------*/
void music_player_err_deal(int err)
{
    u16 msg = APP_MSG_NULL;
    u16 msg_arg = 0;    /* 无设备可播退出参数: 儿童相机回 idle, 其他产品 0(走模式链表) */
    char *logo = NULL;
    if (err != MUSIC_PLAYER_ERR_NULL && err != MUSIC_PLAYER_ERR_DECODE_FAIL) {
        music_hdl.file_err_counter = 0;///清除错误文件累计
    }

    if (err != MUSIC_PLAYER_ERR_NULL && err != MUSIC_PLAYER_SUCC) {
        log_e("music player err = %d\n", err);
    }

    switch (err) {
    case MUSIC_PLAYER_SUCC:
        music_hdl.file_err_counter = 0;
        /* 播放真正开始(含切歌), 主动同步给 APP */
        music_rcsp_play_status_update("player_succ");
        break;
    case MUSIC_PLAYER_ERR_NULL:
        break;
    case MUSIC_PLAYER_ERR_POINT:
    /* fall-through */
    case MUSIC_PLAYER_ERR_NO_RAM:
        msg = MUSIC_ERR_EXIT_MSG;
        msg_arg = MUSIC_ERR_EXIT_ARG;
        break;
    case MUSIC_PLAYER_ERR_DECODE_FAIL:
        if (music_hdl.file_err_counter >= music_hdl.player_hd->fsn->file_number) {
            music_hdl.file_err_counter = 0;
            dev_manager_set_valid_by_logo(dev_manager_get_logo(music_hdl.player_hd->dev), 0);///将设备设置为无效设备
            if (dev_manager_get_total(1) == 0) {//参数为1 ：获取所有有效设备  参数0：获取所有设备
                msg = MUSIC_ERR_EXIT_MSG;
                msg_arg = MUSIC_ERR_EXIT_ARG;
            } else {
                msg = APP_MSG_MUSIC_AUTO_NEXT_DEV;///所有文件都是错误的， 切换到下一个设备
            }
        } else {
            music_hdl.file_err_counter ++;
            /* 解码失败触发的"跳下一曲"必须绕过起播防抖: 坏文件往往刚起播(1s 内)就
             * format_check 失败, 若被 op_is_recent 防抖丢弃, 就再也没有后续重试, 卡在
             * 无在播状态。置 err_skip_pending, 由 APP_MSG_MUSIC_NEXT/PREV 消费。 */
            music_hdl.err_skip_pending = 1;
            if (music_hdl.file_play_direct == 0) {
                msg = APP_MSG_MUSIC_NEXT;//播放下一曲
            } else {
                msg = APP_MSG_MUSIC_PREV;//播放上一曲
            }
        }
        break;
    case MUSIC_PLAYER_ERR_DEV_NOFOUND:
        log_e("MUSIC_PLAYER_ERR_DEV_NOFOUND \n");
        if (dev_manager_get_total(1) == 0) {//参数为1 ：获取所有有效设备  参数0：获取所有设备
            msg = MUSIC_ERR_EXIT_MSG;
            msg_arg = MUSIC_ERR_EXIT_ARG;
        } else {
            msg = APP_MSG_MUSIC_PLAY_FIRST;///没有找到指定设备， 播放之前的活动设备
        }
        break;

    case MUSIC_PLAYER_ERR_FSCAN:
        ///需要结合music_player_scandisk_break中处理的标志位处理
        if (music_hdl.scandisk_break) {
            music_hdl.scandisk_break = 0;
            ///此处不做任何处理， 打断的事件已经重发， 由重发事件执行后续处理
            break;
        }
    case MUSIC_PLAYER_ERR_DEV_READ:
        log_e("MUSIC_PLAYER_ERR_DEV_READ \n");
    /* fall-through */
    case MUSIC_PLAYER_ERR_DEV_OFFLINE:
        log_e("MUSIC_PLAYER_ERR_DEV_OFFLINE \n");
        logo = dev_manager_get_logo(music_hdl.player_hd->dev);
        if (dev_manager_online_check_by_logo(logo, 1)) {
            ///如果错误失败在线， 并且是播放过程中产生的，先记录下断点
            if (music_player_get_playing_breakpoint(music_hdl.player_hd, music_hdl.breakpoint, 1) == true) {
                music_player_stop(music_hdl.player_hd, 0);//先停止，防止下一步操作VM卡顿
                breakpoint_vm_write(music_hdl.breakpoint, logo);
            }
            if (err == MUSIC_PLAYER_ERR_FSCAN) {
                dev_manager_set_valid_by_logo(logo, 0);///将设备设置为无效设备
            } else {
                //针对读错误， 因为时间推到应用层有延时导致下一个模式判断不正常， 此处需要将设备卸载
                dev_manager_unmount(logo);
            }
        }
        if (dev_manager_get_total(1) == 0) {
            /* app_status_handler(APP_STATUS_MUSIC_QUIT); */
            msg = MUSIC_ERR_EXIT_MSG;
            msg_arg = MUSIC_ERR_EXIT_ARG;
        } else {
            msg = APP_MSG_MUSIC_AUTO_NEXT_DEV;///切换设备
        }
        break;
    case MUSIC_PLAYER_ERR_FILE_NOFOUND:
        ///查找文件有扫盘的可能，也需要结合music_player_scandisk_break中处理的标志位处理
        if (music_hdl.scandisk_break) {
            music_hdl.scandisk_break = 0;
            ///此处不做任何处理， 打断的事件已经重发， 由重发事件执行后续处理
            break;
        }
    case MUSIC_PLAYER_ERR_PARM:
        logo = dev_manager_get_logo(music_hdl.player_hd->dev);
        if (dev_manager_online_check_by_logo(logo, 1)) {
            if (music_hdl.player_hd->fsn->file_number) {
                msg = APP_MSG_MUSIC_PLAY_FIRST;///有文件,播放第一个文件
                break;
            }
        }

        if (dev_manager_get_total(1) == 0) {
            msg = MUSIC_ERR_EXIT_MSG;
            msg_arg = MUSIC_ERR_EXIT_ARG;
        } else {
            msg = APP_MSG_MUSIC_AUTO_NEXT_DEV;
        }
        break;
    case MUSIC_PLAYER_ERR_FILE_READ://文件读错误
        msg = APP_MSG_MUSIC_NEXT;//播放下一曲
        break;
    }
    if (msg != APP_MSG_NULL) {
        if (msg == APP_MSG_GOTO_MODE) {
            app_send_message2(msg, msg_arg, 0);
        } else {
            app_send_message(msg, 0);
        }
    }
}

int music_app_msg_handler(int *msg)
{
    int err = MUSIC_PLAYER_ERR_NULL;
    char *logo = NULL;
    if (false == app_in_mode(APP_MODE_MUSIC)) {
        return 0;
    }
    u8 auto_next_dev;
    struct file_player *file_player = get_music_file_player();


    switch (msg[0]) {
    case APP_MSG_CHANGE_MODE:
        printf("app msg key change mode\n");
        app_send_message(APP_MSG_GOTO_NEXT_MODE, 0);
        break;
    case APP_MSG_MUSIC_PP:
#if VIDEO_API_ENABLE
        if (get_camera_status() == CAMERA_STATE_VIDEO) {
            printf("[MUSIC] video recording, skip music pp\n");
            break;
        }
#endif
        printf("app msg music pp\n");
#if TCFG_APP_BT_EN
        /* 本地已暂停且已连接经典蓝牙时，播放键改为控制手机播放(AVRCP)，而非断点续播本地 */
        if (bt_get_curr_channel_state() != 0) {
            printf("[MUSIC] local paused & bt connected, send avrcp play\n");
            bt_cmd_prepare(USER_CTRL_AVCTP_OPID_PLAY, 0, NULL);
            break;
        }
#endif
        music_file_player_pp(file_player);
        app_send_message(APP_MSG_MUSIC_PLAY_STATUS, music_file_get_player_status(file_player));
        /* 播放/暂停状态变化, 主动同步给 APP */
        music_rcsp_play_status_update("key_pp");
        break;
    case APP_MSG_MUSIC_PP_RCSP:
        /* APP 的暂停/播放: 只控制本地文件播放, 不走上面按键的 AVRCP 特判 */
        if (music_file_player_pp(file_player) == 0) {
            app_send_message(APP_MSG_MUSIC_PLAY_STATUS, music_file_get_player_status(file_player));
            music_rcsp_play_status_update("rcsp_pp");
        }
        break;
    case APP_MSG_MUSIC_SPEED_UP:
        printf("app msg music speed up\n");
        music_hdl.speed_mode = music_file_speed_up(file_player);
        clock_refurbish();
        break;
    case APP_MSG_MUSIC_SPEED_DOWN:
        printf("app msg music speed down\n");
        music_hdl.speed_mode = music_file_speed_down(file_player);
        clock_refurbish();
        break;
    case APP_MSG_PITCH_UP:
        printf("app msg music pitch up\n");
        music_hdl.pitch_mode = music_file_pitch_up(file_player);
        break;
    case APP_MSG_PITCH_DOWN:
        printf("app msg music pitch down\n");
        music_hdl.pitch_mode = music_file_pitch_down(file_player);
        break;
    case APP_MSG_MUSIC_CHANGE_REPEAT:
        music_player_change_repeat_mode(music_hdl.player_hd);
        app_send_message(APP_MSG_REPEAT_MODE_CHANGED, music_player_get_repeat_mode());
        break;
    case APP_MSG_MUSIC_PLAYER_AB_REPEAT_SWITCH:
        printf("app msg music ab repeat switch\n");
#if FILE_DEC_AB_REPEAT_EN
        music_file_ab_repeat_switch(file_player);
#endif
        break;
    case APP_MSG_MUSIC_PLAY_FIRST:
        printf("music_player_play_first_file\n");
        err = music_player_play_first_file(music_hdl.player_hd, NULL);
        break;
    case APP_MSG_MUSIC_NEXT:
        /* 退出优先: 页面正在退出时丢弃排队中的切歌, 避免和退出流程同时停解码 */
        if (music_player_is_exiting()) {
            break;
        }
        /* 解码失败触发的跳歌绕过防抖(否则坏文件刚起播就失败会被防抖吞掉而卡死);
         * 用户主动切歌仍走防抖, 防止闭源 jlstream 反复秒建秒拆线程。 */
        if (!music_hdl.err_skip_pending &&
            music_player_op_is_recent(MUSIC_SWITCH_DEBOUNCE_MS)) {
            break;
        }
        music_hdl.err_skip_pending = 0;
#if VIDEO_API_ENABLE
        if (get_camera_status() == CAMERA_STATE_VIDEO) {
            printf("[MUSIC] video recording, skip music next\n");
            break;
        }
#endif
        printf("app msg music next\n");

        mem_stats();
        /* app_status_handler(APP_STATUS_MUSIC_FFR); */
        music_hdl.file_play_direct = 0;
        err = music_player_play_next(music_hdl.player_hd);
        break;
    case APP_MSG_MUSIC_PREV:
        if (music_player_is_exiting()) {
            break;
        }
        if (!music_hdl.err_skip_pending &&
            music_player_op_is_recent(MUSIC_SWITCH_DEBOUNCE_MS)) {
            break;
        }
        music_hdl.err_skip_pending = 0;
#if VIDEO_API_ENABLE
        if (get_camera_status() == CAMERA_STATE_VIDEO) {
            printf("[MUSIC] video recording, skip music prev\n");
            break;
        }
#endif
        printf("app msg music prev\n");
        mem_stats();
        /* app_status_handler(APP_STATUS_MUSIC_FFR); */
        music_hdl.file_play_direct = 1;
        err = music_player_play_prev(music_hdl.player_hd);
        break;

    case APP_MSG_MUSIC_PLAYE_PREV_FOLDER:
        err = music_player_play_folder_prev(music_hdl.player_hd);
        break;
    case APP_MSG_MUSIC_PLAYE_NEXT_FOLDER:
        err = music_player_play_folder_next(music_hdl.player_hd);
        break;
    case APP_MSG_MUSIC_AUTO_NEXT_DEV:
    /* fall-through */
    case APP_MSG_MUSIC_CHANGE_DEV:
        log_i("KEY_MUSIC_CHANGE_DEV\n");
        auto_next_dev = ((msg[0] == APP_MSG_MUSIC_AUTO_NEXT_DEV) ? 1 : 0);
        logo = music_player_get_dev_next(music_hdl.player_hd, auto_next_dev);
        if (logo == NULL) { ///找不到下一个设备，不响应设备切换
            break;
        }
        printf("next dev = %s\n", logo);
        ///切换设备前先保存一下上一个设备的断点信息,包括文件和解码信息
        if (music_player_get_playing_breakpoint(music_hdl.player_hd, music_hdl.breakpoint, 1) == true) {
            music_player_stop(music_hdl.player_hd, 0); //先停止，防止下一步操作VM卡顿
            breakpoint_vm_write(music_hdl.breakpoint, dev_manager_get_logo(music_hdl.player_hd->dev));
        }
#if (MUSIC_DEVICE_TONE_EN)
        if (music_device_tone_play(logo) == true) {
            break;
        }
#endif
        if (true == breakpoint_vm_read(music_hdl.breakpoint, logo)) {
            err = music_player_play_by_breakpoint(music_hdl.player_hd, logo, music_hdl.breakpoint);
        } else {
            err = music_player_play_first_file(music_hdl.player_hd, logo);
        }
        break;

    case  APP_MSG_MUSIC_PLAY_REC_FOLDER_SWITCH:
        log_i("KEY_MUSIC_PLAYE_REC_FOLDER_SWITCH\n");
#if (TCFG_RECORD_FOLDER_DEV_ENABLE)
        ///尝试保存断点
        if (music_player_get_playing_breakpoint(music_hdl.player_hd, breakpoint, 1) == true) {
            breakpoint_vm_write(breakpoint, dev_manager_get_logo(music_hdl.player_hd->dev));
        }
        if (true == breakpoint_vm_read(breakpoint, music_player_get_cur_music_dev())) {
            err = music_player_play_record_folder(music_hdl.player_hd, NULL, breakpoint);
        } else {
            err = music_player_play_record_folder(music_hdl.player_hd, NULL, NULL);
        }
#endif//TCFG_RECORD_FOLDER_DEV_ENABLE
        break;
    case APP_MSG_MUSIC_PLAY_START_BY_DEV:
#if (MUSIC_DEVICE_TONE_EN)
        logo = (char *)msg[1];
        log_i("KEY_MUSIC_DEVICE_TONE_END %s\n", logo);
        if (logo) {
            if (true == breakpoint_vm_read(music_hdl.breakpoint, logo)) {
                err = music_player_play_by_breakpoint(music_hdl.player_hd, logo, music_hdl.breakpoint);
            } else {
                err = music_player_play_first_file(music_hdl.player_hd, logo);
            }
        }
        break;
#endif
    case APP_MSG_MUSIC_MOUNT_PLAY_START:
        logo = (char *)msg[1];
        log_i("APP_MSG_MUSIC_MOUNT_PLAY_START %s\n", logo);
        dev_manager_set_active_by_logo(logo);
    /* fall-through */
    case APP_MSG_MUSIC_PLAY_START:
        log_i("APP_MSG_MUSIC_PLAY_START !!\n");
#if 1
        /* app_status_handler(APP_STATUS_MUSIC_PLAY); */
        ///断点播放活动设备
        logo = dev_manager_get_logo(dev_manager_find_active(1));
        if (music_player_runing()) {
            if (dev_manager_get_logo(music_hdl.player_hd->dev) && logo) {///播放的设备跟当前活动的设备是同一个设备，不处理
                if (0 == strcmp(logo, dev_manager_get_logo(music_hdl.player_hd->dev))) {
                    log_w("the same dev!!\n");
                    break;
                }
            }
        }
#if (MUSIC_DEVICE_TONE_EN)
        if (music_device_tone_play(logo) == true) {
            break;
        }
#endif
        log_i("APP_MSG_MUSIC_PLAY_START %s\n", logo);
        if (true == breakpoint_vm_read(music_hdl.breakpoint, logo)) {
            /* start_from_head(kid_camera 音乐页要求): 断点里只取"上次播的是哪一首"
             * (sclust), 从这首开头重新解码, 不续上次退出的播放进度。 */
            if (music_hdl.start_from_head && music_hdl.breakpoint->sclust) {
                err = music_player_play_by_sclust(music_hdl.player_hd, logo,
                                                  music_hdl.breakpoint->sclust);
            } else {
                err = music_player_play_by_breakpoint(music_hdl.player_hd, logo, music_hdl.breakpoint);
            }
        } else {
            err = music_player_play_first_file(music_hdl.player_hd, logo);
        }
#endif
        break;
    case APP_MSG_MUSIC_PLAY_START_BY_SCLUST:
        log_i("KEY_MUSIC_PLAYE_BY_DEV_SCLUST\n");
        logo = dev_manager_get_logo(dev_manager_find_active(1));
        err = music_player_play_by_sclust(music_hdl.player_hd, logo, msg[1]);
        break;
    case APP_MSG_MUSIC_PLAY_START_BY_PATH:
        log_i("APP_MSG_MUSIC_PLAY_START_BY_PATH\n");
        logo = dev_manager_get_logo(dev_manager_find_active(1));
        err = music_player_play_by_path(music_hdl.player_hd, logo, (char *)msg[1]);
        /* path 由 jerry_music_play_by_path malloc, 消费完即释放 */
        free((void *)msg[1]);
        break;
    case APP_MSG_MUSIC_FR:
        printf("app msg music fr \n");
        music_file_player_fr(3, file_player);
        break;
    case APP_MSG_MUSIC_FF:
        printf("app msg music ff\n");
        music_file_player_ff(3, file_player);
        break;
    case APP_MSG_MUSIC_PLAYER_END:
        err = music_player_end_deal(music_hdl.player_hd, msg[1]);
        break;
    case APP_MSG_MUSIC_DEC_ERR:
        err = music_player_decode_err_deal(music_hdl.player_hd, msg[1]);
        break;
    case APP_MSG_MUSIC_PLAY_BY_NUM:
        printf("APP_MSG_MUSIC_PLAY_BY_NUM:%d\n", msg[1]);
        logo = dev_manager_get_logo(dev_manager_find_active(1));
        err = music_player_play_by_number(music_hdl.player_hd, logo, msg[1]);
        break;
    case APP_MSG_MUSIC_PLAY_START_AT_DEST_TIME:
#if FILE_DEC_DEST_PLAY
        if (music_player_runing()) {
            //for test 测试MP3定点播放功能
            puts("\n play start at 5s \n");
            file_dec_set_start_play(5000, AUDIO_CODING_MP3);
        }
#endif
        break;
    case APP_MSG_MUSIC_VOL_STEP_UP:
    case APP_MSG_MUSIC_VOL_STEP_DOWN: {
        /* 音乐页音量键: 一次动 0~10 刻度的一格。
         * 原生 APP_MSG_VOL_UP/DOWN 是 app_audio_volume_up/down(1) —— 只加 1 个
         * 原始音量档, 满量程常在 30 档以上, 按一下界面数字不变, 手感很差。 */
        s16 maxv = app_audio_get_max_volume();
        s16 vol = app_audio_get_volume(APP_AUDIO_STATE_MUSIC);

        if (maxv > 0 && vol >= 0) {
            int lvl = ((int)vol * 10 + maxv / 2) / maxv;   /* 当前 0~10 档 */
            s16 target;

            lvl += (msg[0] == APP_MSG_MUSIC_VOL_STEP_UP) ? 1 : -1;
            if (lvl < 0) {
                lvl = 0;
            } else if (lvl > 10) {
                lvl = 10;
            }
            target = (s16)(lvl * maxv / 10);
            /* 与原生音量键一致: 用户调过音量后不再用工具配置的默认音量
             * (否则下次起音频流会被重置回默认值) */
            app_audio_set_volume_def_state(0);
            app_audio_set_volume(APP_AUDIO_STATE_MUSIC, target, 0);
            /* 与音量键同一条通知, 上层/UI 订阅者能同步 */
            app_send_message(APP_MSG_VOL_CHANGED, target);
        }
        break;
    }
    default:
        app_common_key_msg_handler(msg);
        break;
    }
    music_player_err_deal(err);
    return 0;
}
