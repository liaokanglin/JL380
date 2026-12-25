/**
 * @file camera_rec_page_action.c
 * @brief 行车记录仪预览/录像/回放页面按键逻辑
 */
#include "app_config.h"
#include "camera_rec_page_action.h"

/* 总开关在 sdk_config_dashboard.h: TCFG_NET_CAMERA_REC_ENABLE */
#if defined(TCFG_NET_CAMERA_REC_ENABLE) && TCFG_NET_CAMERA_REC_ENABLE

#include "system/includes.h"
#include "gui_guider.h"
#include "net_ctp_api.h"
#include "net_stream_rx.h"
#include "net_stream_disp.h"
#include "net_playback.h"

#define CAMERA_REC_DOT_SIZE         18
#define CAMERA_REC_DOT_COLOR        0xFF0000
/* 录制中指示UI,1s 翻转一次 */
#define CAMERA_REC_BLINK_PERIOD_MS  1000
#define CAMERA_REC_TITLE_KEY_PREVIEW    "CAMERA_REC_PREVIEW"
#define CAMERA_REC_TITLE_KEY_PLAYBACK   "CAMERA_REC_PLAYBACK"
#define CAMERA_REC_NAME_MAX         128
#define CAMERA_REC_NAME_WIDTH       400
#define CAMERA_REC_NAME_HEIGHT      44
#define CAMERA_REC_NAME_MARGIN      20
#define CAMERA_REC_NAME_PERIOD_MS   200

static u8 s_preview_on;
static u8 s_recording;
static u8 s_playback_on;
static u8 s_rec_blink_running;
static lv_obj_t *s_rec_dot;
static lv_timer_t *s_rec_blink_timer;
static lv_obj_t *s_file_name_lbl;
static lv_timer_t *s_file_name_timer;

static void camera_rec_update_title(lv_ui_camera_rec_page *p)
{
    const char *key;
    const lv_font_t *font;

    if (!p || !p->camera_rec_page_lbl_1 ||
        !lv_obj_is_valid(p->camera_rec_page_lbl_1)) {
        return;
    }
    key = s_playback_on ? CAMERA_REC_TITLE_KEY_PLAYBACK :
          CAMERA_REC_TITLE_KEY_PREVIEW;
    lv_label_set_text(p->camera_rec_page_lbl_1, _(key));
    font = _font(key);
    if (font) {
        lv_obj_set_style_text_font(p->camera_rec_page_lbl_1, font,
                                   LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void camera_rec_update_file_name(lv_ui_camera_rec_page *p)
{
    char name[CAMERA_REC_NAME_MAX];

    if (!p || !p->camera_rec_page) {
        return;
    }
    if (!s_file_name_lbl || !lv_obj_is_valid(s_file_name_lbl) ||
        lv_obj_get_parent(s_file_name_lbl) != p->camera_rec_page) {
        if (!s_playback_on) {
            return;
        }
        s_file_name_lbl = lv_label_create(p->camera_rec_page);
        if (!s_file_name_lbl) {
            return;
        }
        lv_label_set_text(s_file_name_lbl, "");
        lv_label_set_long_mode(s_file_name_lbl, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_size(s_file_name_lbl, CAMERA_REC_NAME_WIDTH,
                        CAMERA_REC_NAME_HEIGHT);
        lv_obj_align(s_file_name_lbl, LV_ALIGN_TOP_RIGHT,
                     -CAMERA_REC_NAME_MARGIN, CAMERA_REC_NAME_MARGIN);
        lv_obj_set_scrollbar_mode(s_file_name_lbl, LV_SCROLLBAR_MODE_OFF);
        ui_style_set(s_file_name_lbl, GUI_CTRL_LABEL);
        lv_obj_set_style_text_font(s_file_name_lbl, &lv_font_fangsong_30,
                                   LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(s_file_name_lbl, LV_TEXT_ALIGN_RIGHT,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(s_file_name_lbl, LV_OBJ_FLAG_HIDDEN);
    }

    if (s_playback_on &&
        net_playback_get_current_name(name, sizeof(name)) == 0) {
        lv_label_set_text(s_file_name_lbl, name);
        lv_obj_clear_flag(s_file_name_lbl, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_label_set_text(s_file_name_lbl, "");
        lv_obj_add_flag(s_file_name_lbl, LV_OBJ_FLAG_HIDDEN);
    }
}

static void camera_rec_file_name_timer_cb(lv_timer_t *timer)
{
    lv_ui_camera_rec_page *p;

    (void)timer;
    p = ui_get_scr_ptr(&guider_ui, GUI_SCREEN_CAMERA_REC_PAGE);
    if (p) {
        camera_rec_update_file_name(p);
    }
}

static void camera_rec_blink_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    if (!s_recording || !s_rec_dot || !lv_obj_is_valid(s_rec_dot)) {
        return;
    }
    if (lv_obj_has_flag(s_rec_dot, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_clear_flag(s_rec_dot, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_rec_dot, LV_OBJ_FLAG_HIDDEN);
    }
}

static void camera_rec_update_rec_dot(lv_ui_camera_rec_page *p)
{
    u8 created = 0;

    if (!p || !p->camera_rec_page) {
        return;
    }
    /* 页面重建后旧对象失效，重新创建录制小红点 */
    if (!s_rec_dot || !lv_obj_is_valid(s_rec_dot) ||
        lv_obj_get_parent(s_rec_dot) != p->camera_rec_page) {
        s_rec_dot = lv_obj_create(p->camera_rec_page);
        if (!s_rec_dot) {
            return;
        }
        lv_obj_set_size(s_rec_dot, CAMERA_REC_DOT_SIZE, CAMERA_REC_DOT_SIZE);
        lv_obj_align_to(s_rec_dot, p->camera_rec_page_imgbtn_4,
                        LV_ALIGN_BOTTOM_RIGHT, 0, 0);
        lv_obj_set_style_radius(s_rec_dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(s_rec_dot, lv_color_hex(CAMERA_REC_DOT_COLOR), 0);
        lv_obj_set_style_bg_opa(s_rec_dot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(s_rec_dot, 0, 0);
        lv_obj_clear_flag(s_rec_dot, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(s_rec_dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(s_rec_dot, LV_OBJ_FLAG_HIDDEN);
        created = 1;
    }
    if (!s_rec_blink_timer) {
        s_rec_blink_timer = lv_timer_create(camera_rec_blink_timer_cb,
                                            CAMERA_REC_BLINK_PERIOD_MS, NULL);
        if (s_rec_blink_timer) {
            lv_timer_set_repeat_count(s_rec_blink_timer, -1);
            lv_timer_pause(s_rec_blink_timer);
        }
    }

    if (s_recording) {
        if (created || !s_rec_blink_running) {
            lv_obj_clear_flag(s_rec_dot, LV_OBJ_FLAG_HIDDEN);
        }
        if (!s_rec_blink_running && s_rec_blink_timer) {
            lv_timer_reset(s_rec_blink_timer);
            lv_timer_resume(s_rec_blink_timer);
        }
        s_rec_blink_running = 1;
    } else {
        lv_obj_add_flag(s_rec_dot, LV_OBJ_FLAG_HIDDEN);
        if (s_rec_blink_running && s_rec_blink_timer) {
            lv_timer_pause(s_rec_blink_timer);
        }
        s_rec_blink_running = 0;
    }
}

static void camera_rec_update_ui(lv_ui *ui)
{
    lv_ui_camera_rec_page *p = ui_get_scr_ptr(ui, GUI_SCREEN_CAMERA_REC_PAGE);

    if (!p) {
        return;
    }

    /* 回放时隐藏中间预览启停按钮，只显示左右切换箭头 */
    if (s_playback_on) {
        lv_obj_add_flag(p->camera_rec_page_imgbtn_1, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(p->camera_rec_page_img_4, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(p->camera_rec_page_img_5, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_state(p->camera_rec_page_imgbtn_2, LV_STATE_CHECKED);
    } else {
        lv_obj_clear_flag(p->camera_rec_page_imgbtn_1, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(p->camera_rec_page_img_4, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(p->camera_rec_page_img_5, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_state(p->camera_rec_page_imgbtn_2, LV_STATE_CHECKED);
    }

    if (s_preview_on) {
        lv_obj_add_state(p->camera_rec_page_imgbtn_1, LV_STATE_CHECKED);
    } else {
        lv_obj_clear_state(p->camera_rec_page_imgbtn_1, LV_STATE_CHECKED);
    }

    if (s_recording) {
        lv_obj_add_state(p->camera_rec_page_imgbtn_4, LV_STATE_CHECKED);
    } else {
        lv_obj_clear_state(p->camera_rec_page_imgbtn_4, LV_STATE_CHECKED);
    }

    camera_rec_update_title(p);
    camera_rec_update_rec_dot(p);
    if (s_playback_on) {
        if (!s_file_name_timer) {
            s_file_name_timer = lv_timer_create(camera_rec_file_name_timer_cb,
                                                CAMERA_REC_NAME_PERIOD_MS, NULL);
            if (s_file_name_timer) {
                lv_timer_set_repeat_count(s_file_name_timer, -1);
            }
        }
    } else if (s_file_name_timer) {
        lv_timer_delete(s_file_name_timer);
        s_file_name_timer = NULL;
    }
    camera_rec_update_file_name(p);
}

static void camera_rec_stop_playback(void)
{
    if (!s_playback_on) {
        return;
    }
    net_playback_stop();
    s_playback_on = 0;
    printf("[CAMERA_REC] playback stop\n");
}

void camera_rec_page_enter(lv_ui *ui)
{
    /* 页面重新进入时先确保上一次预览流和本地显示已释放 */
    if (s_playback_on) {
        camera_rec_stop_playback();
    }
    if (s_preview_on) {
        net_stream_rx_close();
        s_preview_on = 0;
    } else {
        net_stream_disp_stop();
    }

    printf("[CAMERA_REC] enter, record=%d\n", s_recording);
    camera_rec_update_ui(ui);
}

void camera_rec_page_leave(lv_ui *ui)
{
    if (s_playback_on) {
        camera_rec_stop_playback();
    }
    if (s_preview_on) {
        net_stream_rx_close();
        s_preview_on = 0;
    } else {
        net_stream_disp_stop();
    }

    printf("[CAMERA_REC] leave, record=%d\n", s_recording);
    camera_rec_update_ui(ui);
}

void camera_rec_page_preview_toggle(lv_ui *ui)
{
    if (s_playback_on) {
        camera_rec_stop_playback();
    }

    if (s_preview_on) {
        net_stream_rx_close();
        s_preview_on = 0;
        printf("[CAMERA_REC] preview stop\n");
    } else {
        if (net_stream_disp_start() != 0) {
            printf("[CAMERA_REC] preview disp start fail\n");
            camera_rec_update_ui(ui);
            return;
        }

        if (net_stream_rx_open() < 0) {
            printf("[CAMERA_REC] preview open fail\n");
            net_stream_disp_stop();
            s_preview_on = 0;
        } else {
            s_preview_on = 1;
            printf("[CAMERA_REC] preview start\n");
        }
    }

    camera_rec_update_ui(ui);
}

void camera_rec_page_record_toggle(lv_ui *ui)
{
    const char *content;

    if (s_recording) {
        content = "{\"op\":\"PUT\",\"param\":{\"status\":\"0\"}}";
    } else {
        content = "{\"op\":\"PUT\",\"param\":{\"status\":\"1\"}}";
    }

    if (net_ctp_send("VIDEO_CTRL", content) < 0) {
        printf("[CAMERA_REC] video ctrl fail\n");
        camera_rec_update_ui(ui);
        return;
    }

    s_recording = !s_recording;
    printf("[CAMERA_REC] record %s\n", s_recording ? "start" : "stop");
    camera_rec_update_ui(ui);
}

void camera_rec_page_playback_open(lv_ui *ui)
{
    if (s_playback_on) {
        camera_rec_stop_playback();
        camera_rec_update_ui(ui);
        return;
    }

    /* 回放与实时预览共用显示层，先停止预览流 */
    if (s_preview_on) {
        net_stream_rx_close();
        s_preview_on = 0;
    } else {
        net_stream_disp_stop();
    }

    if (net_playback_start() != 0) {
        printf("[CAMERA_REC] playback start fail\n");
        camera_rec_update_ui(ui);
        return;
    }
    s_playback_on = 1;
    printf("[CAMERA_REC] playback start\n");
    camera_rec_update_ui(ui);
}

void camera_rec_page_playback_prev(lv_ui *ui)
{
    (void)ui;
    if (!s_playback_on) {
        return;
    }
    if (net_playback_prev() == 0) {
        printf("[CAMERA_REC] playback prev\n");
    }
}

void camera_rec_page_playback_next(lv_ui *ui)
{
    (void)ui;
    if (!s_playback_on) {
        return;
    }
    if (net_playback_next() == 0) {
        printf("[CAMERA_REC] playback next\n");
    }
}

#else

void camera_rec_page_enter(lv_ui *ui)
{
    (void)ui;
}

void camera_rec_page_leave(lv_ui *ui)
{
    (void)ui;
}

void camera_rec_page_preview_toggle(lv_ui *ui)
{
    (void)ui;
}

void camera_rec_page_record_toggle(lv_ui *ui)
{
    (void)ui;
}

void camera_rec_page_playback_open(lv_ui *ui)
{
    (void)ui;
}

void camera_rec_page_playback_prev(lv_ui *ui)
{
    (void)ui;
}

void camera_rec_page_playback_next(lv_ui *ui)
{
    (void)ui;
}

#endif