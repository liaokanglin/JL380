#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".video_rec_app_msg_handler.data.bss")
#pragma data_seg(".video_rec_app_msg_handler.data")
#pragma const_seg(".video_rec_app_msg_handler.text.const")
#pragma code_seg(".video_rec_app_msg_handler.text")
#endif
#include "app_main.h"
#include "system/includes.h"
#include "video_rec.h"
#include "video_rec_ui.h"
#include "app_config.h"

#if TCFG_APP_VIDEO_REC_EN

extern void video_rec_ui_sticker_next(void);
extern void video_rec_ui_update_zoom(float level);
extern float video_rec_zoom_in(void);
extern float video_rec_zoom_out(void);
extern void video_rec_storage_recalc(void);
extern void video_rec_ui_timer_sync(int new_state);
extern int video_rec_flm_rebuild_done(void);
extern void video_rec_zoom_repeat_start(int direction);
extern void video_rec_zoom_repeat_stop(void);
#if (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_CAMERA)
extern u8 kid_consume_wake_guard(void);
#endif

int video_rec_app_msg_handler(int *msg)
{
    int msg_type = msg[0];

#if (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_CAMERA)
    /* 息屏唤醒保护: 吞掉唤醒同一次按键的 app 业务消息(否则会直接返回退出) */
    if (kid_consume_wake_guard()) {
        printf("[REC_HANDLER] wake guard, ignore msg=%d", msg_type);
        return 0;
    }
#endif

    printf("[REC_HANDLER] msg_type=%d", msg_type);

    switch (msg_type) {
    case APP_MSG_VIDEO_REC_PP: {
        printf("[REC_HANDLER] toggle start/stop");
        enum video_rec_state before = video_rec_get_state();
        if (before == VIDEO_STATE_RECORDING || before == VIDEO_STATE_PAUSED) {
            video_rec_stop();
        } else {
            video_rec_start();
        }
        video_rec_ui_on_state_change(before, video_rec_get_state());
        break;
    }
    case APP_MSG_VIDEO_REC_CAM_SWITCH: {
        /* 录像/暂停态拒绝切换(见 video_rec_camera_switch) */
        if (video_rec_camera_switch() != 0) {
            printf("[REC_HANDLER] cam switch rejected(recording or open failed)\n");
        }
        break;
    }
    case APP_MSG_VIDEO_REC_PAUSE_RESUME: {
        /* IDLE 下不动作; 开始录像只能按中键 */
        printf("[REC_HANDLER] toggle pause/resume");
        enum video_rec_state before = video_rec_get_state();
        if (before == VIDEO_STATE_RECORDING) {
            video_rec_pause();
        } else if (before == VIDEO_STATE_PAUSED) {
            video_rec_resume();
        } else {
            printf("[REC_HANDLER] pause/resume ignored in IDLE\n");
        }
        video_rec_ui_on_state_change(before, video_rec_get_state());
        break;
    }
    case APP_MSG_VIDEO_REC_SCREEN_OFF_TOGGLE:
        printf("[REC_HANDLER] toggle auto screen off");
        video_rec_screen_off_toggle();
        break;
    case APP_MSG_VIDEO_REC_START: {
        /* 已在录像/暂停时 start 内部防重入返回 -1, 安全 */
        printf("[REC_HANDLER] long-press start");
        enum video_rec_state before = video_rec_get_state();
        video_rec_start();
        video_rec_ui_on_state_change(before, video_rec_get_state());
        break;
    }
    case APP_MSG_VIDEO_REC_STOP: {
        /* IDLE 时 stop 内部 no-op 返回 0, 安全 */
        printf("[REC_HANDLER] release stop");
        enum video_rec_state before = video_rec_get_state();
        video_rec_stop();
        video_rec_ui_on_state_change(before, video_rec_get_state());
        break;
    }
    case APP_MSG_EFFECT_NEXT:
        printf("[REC_HANDLER] sticker next");
        video_rec_ui_sticker_next();
        break;
    case APP_MSG_ZOOM_IN:
        printf("[REC_HANDLER] zoom in");
        video_rec_ui_update_zoom(video_rec_zoom_in());
        video_rec_zoom_repeat_start(1);
        break;
    case APP_MSG_ZOOM_OUT:
        printf("[REC_HANDLER] zoom out");
        video_rec_ui_update_zoom(video_rec_zoom_out());
        video_rec_zoom_repeat_start(-1);
        break;
    case APP_MSG_VIDEO_PHOTO_ZOOM_STOP:   /* 录像复用拍照的变焦停止消息: 松手停连续变焦 */
        printf("[REC_HANDLER] zoom stop");
        video_rec_zoom_repeat_stop();
        break;
    case APP_MSG_VIDEO_REC_MODE_NEXT: {
        /* AD1 长按(开发板 AC561N)/AD3 单击(样机板 AC5617A): 空闲态切录像档位; 录像/暂停态开发板保持原语义
         * (等同单击=停止), 样机板左键只忽略, 免得切档顺手停掉录像。 */
        enum video_rec_state before = video_rec_get_state();
        if (before == VIDEO_STATE_RECORDING || before == VIDEO_STATE_PAUSED) {
#ifdef CONFIG_BOARD_AC5617A_DEMO
            printf("[REC_HANDLER] mode next ignored while rec\n");
#else
            printf("[REC_HANDLER] long press while rec: stop (same as click)");
            video_rec_stop();
            video_rec_ui_on_state_change(before, video_rec_get_state());
#endif
            break;
        }
        printf("[REC_HANDLER] capture mode next");
        if (video_rec_capture_mode_next() == 0) {
            video_rec_ui_update_capture_mode((u8)video_rec_capture_mode_get());
            video_rec_ui_show_capture_mode_toast((u8)video_rec_capture_mode_get());
        }
        break;
    }
    case APP_MSG_VIDEO_REC_BACK:
        /* 左键返回: 必须切回 IDLE 让录像循环退出并关 camera, 否则后台循环继续跑、插卡会触发自动录像且 camera 占用致后续模式异常 */
        printf("[REC_HANDLER] -> back to home (stop rec + switch to idle)");
        {
            enum video_rec_state st = video_rec_get_state();
            if (st == VIDEO_STATE_RECORDING || st == VIDEO_STATE_PAUSED) {
                video_rec_stop();
            }
        }
        video_rec_zoom_repeat_stop();
        app_task_switch_to(APP_MODE_IDLE, 0);
        break;
    case APP_MSG_CHANGE_MODE:
        printf("[REC_HANDLER] -> goto next mode");
        {
            enum video_rec_state st = video_rec_get_state();
            if (st == VIDEO_STATE_RECORDING || st == VIDEO_STATE_PAUSED) {
                video_rec_stop();
            }
        }
        video_rec_zoom_repeat_stop();
        app_send_message(APP_MSG_GOTO_NEXT_MODE, 0);
        break;
    case APP_MSG_VIDEO_REC_RECALC_STORAGE:
        /* fget_free_space 遍历 FAT 慢, 在 app_core 线程算, 否则阻塞 LVGL 绘制致进录像屏长时间白屏 */
        video_rec_storage_recalc();
        break;
    case APP_MSG_VIDEO_REC_UI_TIMER_SYNC:
        /* UI 500ms 定时器统一在 app_core 线程启停 */
        video_rec_ui_timer_sync(msg[1]);
        break;
    case APP_MSG_FLM_DB_CHANGED:
        /* 重建完成: 补做被挂起的 SD IN 自动开录(无 pending 时 no-op) */
        printf("[REC_HANDLER] flm rebuild done");
        video_rec_flm_rebuild_done();
        break;
    default:
        printf("[REC_HANDLER] unhandled msg=%d", msg_type);
        break;
    }
    return 0;
}
#endif /* #if TCFG_APP_VIDEO_REC_EN */
