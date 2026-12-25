/**
 * @file net_stream_disp.c
 * @brief 记录仪实时流 JPEG 解码显示（独立 app_playback + fb5 视频层）
 */
#include "app_config.h"

#if defined(TCFG_NET_CAMERA_REC_ENABLE) && TCFG_NET_CAMERA_REC_ENABLE

#include "system/includes.h"
#include "lvgl.h"
#include "playback/app_playback_mpi.h"
#include "lv_port_video_disp.h"
#include "lvgl_video_init.h"
#include "lcd_conf.h"
#include "net_stream_disp.h"

#define LOG_TAG_CONST       NET_STREAM_DISP
#define LOG_TAG             "[STREAM_DISP]"
#define LOG_ERROR_ENABLE
#define LOG_WARN_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_DUMP_ENABLE
#include "debug.h"

#define NET_STREAM_DISP_FB          "fb5"
#define NET_STREAM_DISP_FB_NUM      2
#define __ALIGN_16(a)               (((a) + 15) / 16 * 16)

int lvgl_rpc_post_func(void (*rpc_func)(void *, ...), int argc, ...);

#if defined(LV_USE_VIDEO_DISP) && LV_USE_VIDEO_DISP

static app_playback_handle_t s_pb;
static lv_video_disp_handle_t *s_disp;
static OS_MUTEX s_mutex;
static u8 s_mutex_ready;
static u8 s_started;
static volatile u8 s_stop_request;
static volatile u8 s_disp_wanted;   /* 预览期间才解码显示 */
static volatile u8 s_playback_mode; /* 0: 实时预览流, 1: 回放流 */
static u32 s_err_cnt;

static void net_stream_disp_create_rpc(int32_t width, int32_t height, int32_t x, int32_t y)
{
    if (s_stop_request) {
        return;
    }

    s_disp = lv_port_video_disp_create(lv_screen_active(), width, height, x, y,
                                       LV_COLOR_FORMAT_NV12, NET_STREAM_DISP_FB);
    if (!s_disp) {
        log_error("create video disp fail\n");
        return;
    }

    /* 视频层置于页面控件底层，按键/文字浮在画面上 */
    lv_obj_move_background(lv_port_video_disp_get_img_obj(s_disp));
    log_info("video disp ready\n");
}

static int net_stream_disp_start_ex(u8 playback)
{
    app_playback_display_attr_t attr = {0};
    app_playback_ret_t ret;
    int width;
    int height;

    if (!s_mutex_ready) {
        os_mutex_create(&s_mutex);
        s_mutex_ready = 1;
    }

    os_mutex_pend(&s_mutex, 0);
    s_disp_wanted = 1;
    s_playback_mode = playback;
    if (s_started) {
        os_mutex_post(&s_mutex);
        return 0;
    }

    s_stop_request = 0;
    width = __ALIGN_16(LCD_WIDTH);
    height = __ALIGN_16(LCD_HEIGHT);

    attr.fb_name = NET_STREAM_DISP_FB;
    attr.fb_num = NET_STREAM_DISP_FB_NUM;
    attr.width = (u16)width;
    attr.height = (u16)height;

    ret = app_playback_open(&s_pb, &attr);
    if (ret != APP_PLAYBACK_OK) {
        log_error("app_playback_open fail: %d\n", ret);
        s_pb = NULL;
        s_disp_wanted = 0;
        os_mutex_post(&s_mutex);
        return -1;
    }

    s_started = 1;
    os_mutex_post(&s_mutex);

    lvgl_rpc_post_func((void *)net_stream_disp_create_rpc, 4, width, height, 0, 0);
    log_info("start %dx%d\n", width, height);
    return 0;
}

int net_stream_disp_start(void)
{
    return net_stream_disp_start_ex(0);
}

int net_stream_disp_playback_start(void)
{
    return net_stream_disp_start_ex(1);
}

static int net_stream_disp_decode(const u8 *data, u32 len, u8 playback)
{
    app_playback_ret_t ret;

    if (!data || len < 2 || data[0] != 0xFF || data[1] != 0xD8) {
        return -1;
    }

    if (!s_mutex_ready) {
        return -1;
    }

    os_mutex_pend(&s_mutex, 0);
    /* 停止后飞来的帧直接丢弃，不能在这里重启 app_playback，否则最后一帧会卡在屏幕上 */
    if (!s_started || !s_disp_wanted || s_playback_mode != playback) {
        os_mutex_post(&s_mutex);
        return -1;
    }

    ret = app_playback_one_image_data(s_pb, data, len);
    if (ret != APP_PLAYBACK_OK) {
        if ((s_err_cnt++ % 25) == 0) {
            log_warn("decode fail: %d\n", ret);
        }
    }

    os_mutex_post(&s_mutex);
    return ret;
}

int net_stream_disp_frame(const u8 *data, u32 len)
{
    return net_stream_disp_decode(data, len, 0);
}

int net_stream_disp_playback_frame(const u8 *data, u32 len)
{
    return net_stream_disp_decode(data, len, 1);
}

void net_stream_disp_stop(void)
{
    if (!s_mutex_ready) {
        return;
    }

    os_mutex_pend(&s_mutex, 0);
    s_disp_wanted = 0;
    s_stop_request = 1;

    if (s_disp) {
        lvgl_video_exit_drain(s_disp);
        s_disp = NULL;
    }

    if (s_pb) {
        app_playback_close(&s_pb);
        s_pb = NULL;
    }

    s_started = 0;
    os_mutex_post(&s_mutex);
    log_info("stop\n");
}

void net_stream_rx_video_frame(const u8 *data, u32 len, u32 seq)
{
    (void)seq;
    net_stream_disp_frame(data, len);
}

#else

int net_stream_disp_start(void)
{
    return -1;
}

int net_stream_disp_frame(const u8 *data, u32 len)
{
    (void)data;
    (void)len;
    return -1;
}

int net_stream_disp_playback_start(void)
{
    return -1;
}

int net_stream_disp_playback_frame(const u8 *data, u32 len)
{
    (void)data;
    (void)len;
    return -1;
}

void net_stream_disp_stop(void)
{
}

#endif

#endif
