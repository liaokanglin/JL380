#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".video.data.bss")
#pragma data_seg(".video.data")
#pragma const_seg(".video.text.const")
#pragma code_seg(".video.text")
#endif

#include "system/includes.h"
#include "os/os_api.h"
#include "jiffies.h"
#include "app_main.h"
#include "app_msg.h"
#include "app_video.h"
#include "app_config.h"

/* 其它产品未配置手表相册时默认关闭，沿用原有内存及摄像头分支。 */
#ifndef TCFG_WATCH_ALBUM_ENABLE
#define TCFG_WATCH_ALBUM_ENABLE 0
#endif
#include "app_action.h"
#include "app_tone.h"
#include "ui/ui_api.h"
#include "ui_manage.h"
#include "video_rec.h"
#include "video_rec_internal.h"
#include "key_driver.h"
#include "video_rec_ui.h"
#include "app_power_manage.h"  /* get_vbat_percent: 低电量检测 */
#include "media_file_list.h"

#include "fs/fs.h"

/*
 * LVGL 手表相册可使用 SPI/DVP；其它产品保留原来的 DVP/UVC 选择，
 * 不引用手表的参数头文件，也不改变原 GC0308 传感器选择。
 */
#if TCFG_WATCH_ALBUM_ENABLE
#define VREC_LOCAL_CAMERA_ENABLE (TCFG_CAMERA_DVP_ENABLE || TCFG_CAMERA_SPI_ENABLE)
#define VREC_CAMERA_SENSOR_NAME WATCH_CAMERA_SENSOR_NAME
#else
#define VREC_LOCAL_CAMERA_ENABLE TCFG_CAMERA_DVP_ENABLE
#if defined(CONFIG_BOARD_AC5617A_DEMO)
#define VREC_CAMERA_SENSOR_NAME "BF20A6D"   /* 样机板模组 BF20A6, 驱动注册 logo 带 D 后缀 */
#else
#define VREC_CAMERA_SENSOR_NAME "GC0308"
#endif
#endif

/* 摄像头源二选一: 本地 DVP/SPI 传感器或 USB Host UVC 摄像头。
 * UVC 打开要求 TCFG_HOST_UVC_ENABLE 与 TCFG_USB_HOST_ENABLE 同时为 1, 缺一不可。 */
#if VREC_LOCAL_CAMERA_ENABLE
#include "app_camera_mpi.h"
#if TCFG_WATCH_ALBUM_ENABLE
#include "watch_album_camera_profile.h"
#endif
#elif (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
#include "os/os_api.h"
#include "usb_host.h"
#include "host_uvc.h"
#include "uvc_device.h"
#include "mpi_common.h"
#include "mpi_vdec.h"
#include "mpi_vpss.h"
#include "mpi_venc.h"
#include "mpi_vo.h"
#include "mpi_sys.h"
#include "fb.h"
#include "avilib.h"
#endif

/* 将 sys_timer 绑定到指定线程（如 app_core），回调在该线程 taskq 中执行 */
extern u16 sys_timer_add_2_task(void *priv, void (*func)(void *priv),
                                u32 msec, const char *task_name);

#if TCFG_APP_VIDEO_REC_EN

#define LOG_TAG             "[APP_VIDEO_REC]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

/* 弱默认函数: 当 kid_camera LVGL UI 未被编译时提供默认值 */
_WEAK_
u8 kid_settings_get_resolution(void)
{
    return 1;  /* 默认非 QVGA (VGA) */
}

_WEAK_
u8 kid_settings_get_rec_recyle_sec(void)
{
    return 0;  /* 默认使用 LOOP_TIME_DEFAULT (60s) */
}

_WEAK_
u8 kid_settings_get_time_flag(void)
{
    return 1;  /* 默认开时间水印(与 kid_settings 默认值一致) */
}

_WEAK_
void video_rec_ui_update_capture_mode(u8 mode)
{
    (void)mode;
}

_WEAK_
void video_rec_ui_show_capture_mode_toast(u8 mode)
{
    (void)mode;
}

extern u32 rtc_read_time(struct sys_time *time);
extern void fat_set_datetime_info(u16 year, u8 month, u8 day, u8 hour, u8 minute, u8 second);

/* 手表只在预览区显示，其他方案沿用 SDK 原尺寸。 */
#if TCFG_WATCH_ALBUM_ENABLE
#define VREC_PREVIEW_WIDTH WATCH_ALBUM_PREVIEW_WIDTH
#define VREC_PREVIEW_HEIGHT WATCH_ALBUM_PREVIEW_HEIGHT
#define VREC_DEFAULT_CYC_SEC WATCH_ALBUM_REC_CYC_SEC
#define VREC_TARGET_FPS WATCH_ALBUM_REC_FPS
#else
/* 未配置具体 LCD 型号时(如仅接 UVC 调试)给预览 fb 一个默认尺寸;
 * H264 直通录像不显示预览, 该尺寸只影响 JPEG 预览缩放。 */
#ifndef LCD_WIDTH
#define LCD_WIDTH  320
#define LCD_HEIGHT 240
#endif
#if TCFG_LCD_W_H_ROTATE_ENABLE
#define VREC_PREVIEW_WIDTH LCD_HEIGHT
#define VREC_PREVIEW_HEIGHT LCD_WIDTH
#else
#define VREC_PREVIEW_WIDTH LCD_WIDTH
#define VREC_PREVIEW_HEIGHT LCD_HEIGHT
#endif
#define VREC_PREVIEW_CAPTURE_WIDTH   192
#define VREC_PREVIEW_CAPTURE_HEIGHT  144
#define VREC_DEFAULT_CYC_SEC LOOP_TIME_DEFAULT
#define VREC_TARGET_FPS VIDEO_REC_FPS
#endif

/* 显示属性 (LCD preview): 预览 fb 与 LVGL 视频控件同尺寸 */
#if VREC_LOCAL_CAMERA_ENABLE
static const app_camera_display_attr_t g_rec_disp_attr = {
    .fb_name = "fb5",
    .fb_num = 2,
    .width = VREC_PREVIEW_CAPTURE_WIDTH,
    .height = VREC_PREVIEW_CAPTURE_HEIGHT,
    .fps = 15,
};
#elif (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
typedef struct {
    const char *fb_name;
    u8  fb_num;
    u16 width;
    u16 height;
} video_rec_uvc_disp_attr_t;
static const video_rec_uvc_disp_attr_t g_rec_disp_attr = {
    .fb_name = "fb5",
    .fb_num = 2,
    .width = VREC_PREVIEW_WIDTH,
    .height = VREC_PREVIEW_HEIGHT,
};
#endif

/* 录像实际文件名, AVI_close 前填, 供上层缓存/回显 */
static char g_last_video_file[128];

/*==============================================================================
 * 全局上下文
 *==============================================================================*/

video_rec_ctx_t g_rec_ctx = {0};
/* AD3: 录像中允许自动熄屏开关(默认关=保持"相机在用不熄屏"原行为) */
static volatile u8 g_rec_screen_off_en = 0;

/* SD IN 自动开录串行化: 重建进行中挂起, 等 APP_MSG_FLM_DB_CHANGED; 5s 超时兜底防重建挂死 */
#define VIDEO_REC_SD_AUTO_START_TIMEOUT_MS 5000
static u8  g_sd_auto_start_pending;
static u32 g_sd_auto_start_pending_ms;

/* GC0308 source dimensions used by the camera zoom crop. */
#define VIDEO_REC_SENSOR_WIDTH   640u
#define VIDEO_REC_SENSOR_HEIGHT   480u

/* 录像分辨率档(kid_settings.resolution 的下标, 与 enum kid_resolution 对齐)。
 * 本文件不 include kid_settings.h(通过 _WEAK_ 弱符号解耦), 故用数值常量。 */
#define VREC_RES_QVGA    0
#define VREC_RES_VGA     1
#define VREC_RES_720P    2
#define VREC_RES_1080P   3

/* Recording zoom uses the same center crop as preview and photo. */
static u8 g_rec_zoom_tenths = 10;
static int video_rec_zoom_apply(u8 zoom_tenths);
float video_rec_zoom_get(void)
{
    return g_rec_zoom_tenths / 10.0f;
}

#define VIDEO_REC_FPS_TIMELAPSE        10
/* 高分辨率档(720P/1080P, IMC 硬件放大)帧率: 1080P 10fps, 720P 20fps */
#define VIDEO_REC_FPS_1080P            10
#define VIDEO_REC_FPS_720P             20
#define VIDEO_REC_PLAYBACK_SLOWMO      (VIDEO_REC_FPS / 2)
#define VIDEO_REC_PLAYBACK_TIMELAPSE   VIDEO_REC_FPS
#define VIDEO_REC_AUDIO_RATE           16000
#define VIDEO_REC_AUDIO_RATE_SLOWMO    (VIDEO_REC_AUDIO_RATE / 2)
#define VIDEO_REC_AUDIO_RATE_TIMELAPSE (VIDEO_REC_AUDIO_RATE * 2)

static enum video_rec_capture_mode g_rec_capture_mode = VIDEO_REC_CAP_NORMAL;

/* 当前分辨率档是否走高分辨率(IMC 硬件放大)通路: 720P/1080P。
 * 该通路带宽/内存受限, 采集/编码/容器帧率按档位(1080P 10fps / 720P 20fps),
 * 不再叠加慢动作/延时变速(高分辨率下变速无意义且会超出 IMC 带宽)。 */
static int video_rec_res_is_hires(void)
{
    u8 res = kid_settings_get_resolution();
    return (res == VREC_RES_720P || res == VREC_RES_1080P);
}

/* 高分辨率档帧率: 1080P 10fps, 720P 20fps */
static u32 video_rec_hires_fps(void)
{
    return (kid_settings_get_resolution() == VREC_RES_1080P) ? VIDEO_REC_FPS_1080P : VIDEO_REC_FPS_720P;
}

/* 档位 -> 容器音轨声明采样率(0=同采集率); 回放时长=音频字节/(声明率*声道*位深/8) */
static u32 video_rec_audio_playback_rate(void)
{
    switch (g_rec_capture_mode) {
    case VIDEO_REC_CAP_SLOWMO:
        return VIDEO_REC_AUDIO_RATE_SLOWMO;
    case VIDEO_REC_CAP_TIMELAPSE:
        return VIDEO_REC_AUDIO_RATE_TIMELAPSE;
    case VIDEO_REC_CAP_NORMAL:
    default:
        return 0;
    }
}

static u32 video_rec_capture_fps(void)
{
    /* 高分辨率档: 1080P 10fps / 720P 20fps, 不叠加速率档变速 */
    if (video_rec_res_is_hires()) {
        return video_rec_hires_fps();
    }
    switch (g_rec_capture_mode) {
    case VIDEO_REC_CAP_TIMELAPSE:
        return VIDEO_REC_FPS_TIMELAPSE;
    case VIDEO_REC_CAP_SLOWMO:
    case VIDEO_REC_CAP_NORMAL:
    default:
        return VIDEO_REC_FPS;
    }
}

static u32 video_rec_playback_fps(void)
{
    if (video_rec_res_is_hires()) {
        return video_rec_hires_fps();
    }
    switch (g_rec_capture_mode) {
    case VIDEO_REC_CAP_SLOWMO:
        return VIDEO_REC_PLAYBACK_SLOWMO;
    case VIDEO_REC_CAP_TIMELAPSE:
        return VIDEO_REC_PLAYBACK_TIMELAPSE;
    case VIDEO_REC_CAP_NORMAL:
    default:
        return VIDEO_REC_FPS;
    }
}

/* VENC/JPEG 码控 fps: 延时档按容器帧率声明。低 fps 会让 ABR 把每帧目标字节算成两倍
 * (38400B vs 19200B), 帧变大后撞 512KB 输出池, 触发应急降质(q_val=0)花帧;
 * 0 = 跟随采集 fps(原有行为)。高分辨率档按档位(10/20fps)显式声明, 避免 ABR 按 20fps 算。 */
static u32 video_rec_enc_fps(void)
{
    if (video_rec_res_is_hires()) {
        return video_rec_hires_fps();
    }
    if (g_rec_capture_mode == VIDEO_REC_CAP_TIMELAPSE) {
        return VIDEO_REC_PLAYBACK_TIMELAPSE;
    }
    return 0;
}

enum video_rec_capture_mode video_rec_capture_mode_get(void)
{
    return g_rec_capture_mode;
}

const char *video_rec_capture_mode_name(enum video_rec_capture_mode mode)
{
    switch (mode) {
    case VIDEO_REC_CAP_SLOWMO:
        return "慢动作";
    case VIDEO_REC_CAP_TIMELAPSE:
        return "延时摄影";
    case VIDEO_REC_CAP_NORMAL:
    default:
        return "普通录像";
    }
}

/* UI 档位文案: 录像页 20 号字体是子集字体(34000002.bin), 中文字形不在子集内会显示成方框,
 * 故 UI 走英文; 日志仍用 video_rec_capture_mode_name() 保持中文可读。 */
const char *video_rec_capture_mode_ui_name(enum video_rec_capture_mode mode)
{
    switch (mode) {
    case VIDEO_REC_CAP_SLOWMO:
        return "slow";
    case VIDEO_REC_CAP_TIMELAPSE:
        return "lapse";
    case VIDEO_REC_CAP_NORMAL:
    default:
        return "std";
    }
}

int video_rec_capture_mode_next(void)
{
    enum video_rec_state st = video_rec_get_state();

    if (st == VIDEO_STATE_RECORDING || st == VIDEO_STATE_PAUSED) {
        log_error("[VREC] capture mode switch rejected: state=%u\n", (u32)st);
        return -1;
    }

    g_rec_capture_mode = (enum video_rec_capture_mode)
                         (((u32)g_rec_capture_mode + 1u) % (u32)VIDEO_REC_CAP_MAX);
    log_info("[VREC] capture mode -> %u(%s): capture_fps=%u playback_fps=%u\n",
             (u32)g_rec_capture_mode, video_rec_capture_mode_name(g_rec_capture_mode),
             video_rec_capture_fps(), video_rec_playback_fps());
    return 0;
}
/* 录像中定期检查剩余空间: 不足时删除最旧未加锁录像继续录, 删无可删才停止 */
#define VIDEO_REC_SPACE_CHECK_INTERVAL_MS   5000
float video_rec_zoom_in(void)
{
    if (g_rec_zoom_tenths < 40) {
        u8 zoom_tenths = g_rec_zoom_tenths + 1u;

        if (video_rec_zoom_apply(zoom_tenths) == 0) {
            g_rec_zoom_tenths = zoom_tenths;
        }
    }
    return video_rec_zoom_get();
}

float video_rec_zoom_out(void)
{
    if (g_rec_zoom_tenths > 10) {
        u8 zoom_tenths = g_rec_zoom_tenths - 1u;

        if (video_rec_zoom_apply(zoom_tenths) == 0) {
            g_rec_zoom_tenths = zoom_tenths;
        }
    }
    return video_rec_zoom_get();
}

/* 长按连续变焦: 按键表 LONG 只来一次, HOLD 上报频率不可控, 故 LONG 启动步进状态,
 * 由 100ms timer 推进, 按键 UP 发 APP_MSG_VIDEO_PHOTO_ZOOM_STOP 停止; 到 1.0x/4.0x 边界自动停。
 * VIDEO_REC_ZOOM_REPEAT_TICKS: 步进间隔(单位 100ms)。2 => 0.1x/200ms, 1.0x→4.0x 约 6s。 */
#define VIDEO_REC_ZOOM_REPEAT_TICKS   2
static int s_rec_zoom_repeat_dir   = 0;
static u32 s_rec_zoom_repeat_ticks = 0;
static u16 s_rec_zoom_timer        = 0;

extern void video_rec_ui_update_zoom(float level);
void video_rec_zoom_repeat_stop(void);

static void video_rec_zoom_repeat_tick(void *priv)
{
    u8  prev_zoom;
    float zoom;

    (void)priv;
    if (s_rec_zoom_repeat_dir == 0) {
        return;
    }
    if (++s_rec_zoom_repeat_ticks < VIDEO_REC_ZOOM_REPEAT_TICKS) {
        return;
    }
    s_rec_zoom_repeat_ticks = 0;
    prev_zoom = g_rec_zoom_tenths;
    zoom = (s_rec_zoom_repeat_dir > 0) ? video_rec_zoom_in() : video_rec_zoom_out();
    video_rec_ui_update_zoom(zoom);
    if (g_rec_zoom_tenths == prev_zoom) {    /* 到顶/到底或落地失败: 停, 防空转 */
        video_rec_zoom_repeat_stop();
    }
}

void video_rec_zoom_repeat_start(int direction)
{
    if ((direction > 0 && g_rec_zoom_tenths >= 40) ||
        (direction < 0 && g_rec_zoom_tenths <= 10) || direction == 0) {
        s_rec_zoom_repeat_dir = 0;
        return;
    }
    s_rec_zoom_repeat_dir = direction > 0 ? 1 : -1;
    s_rec_zoom_repeat_ticks = 0;
    if (!s_rec_zoom_timer) {
        s_rec_zoom_timer = sys_timer_add_2_task(NULL, video_rec_zoom_repeat_tick, 100, "app_core");
    }
}

void video_rec_zoom_repeat_stop(void)
{
    s_rec_zoom_repeat_dir = 0;
    s_rec_zoom_repeat_ticks = 0;
    if (s_rec_zoom_timer) {
        sys_timer_del(s_rec_zoom_timer);
        s_rec_zoom_timer = 0;
    }
}

/* 摄像头UI内部状态 (已从video_rec.h移入) */
#if VREC_LOCAL_CAMERA_ENABLE
static app_camera_handle_t g_camera_handle = NULL;
static volatile u8 g_camera_started = 0;
#endif
static u8  g_display_ready         = 0;
static u8  g_recording_ui_active   = 0;
static u32 g_last_ui_update_time   = 0;
static char g_rec_time_str[16]     = {0};

/* 变焦(app_core 线程)与停/起录(worker 线程)都会操作录像通道 crop。
 * mpi_vpss_chn_set_crop 先检查 started 再取 imc_dst, 而 mpi_vpss_disable_chn 会清
 * started 并释放 imc_dst, 两者交错即 use-after-free; 这里用互斥锁串行化。
 * 只包住相机通道的起停/变焦调用, 不包维护流程里删文件等慢操作。 */
#if VREC_LOCAL_CAMERA_ENABLE
static OS_MUTEX s_rec_chn_mutex;
static volatile u8 s_rec_chn_mutex_inited = 0;

/* 模式初始化(app_core, worker 尚未创建)时预先创建; lock 内保留兜底 */
static void vrec_chn_mutex_init(void)
{
    if (!s_rec_chn_mutex_inited) {
        os_mutex_create(&s_rec_chn_mutex);
        s_rec_chn_mutex_inited = 1;
    }
}

static void vrec_chn_lock(void)
{
    vrec_chn_mutex_init();
    os_mutex_pend(&s_rec_chn_mutex, 0);
}

static void vrec_chn_unlock(void)
{
    os_mutex_post(&s_rec_chn_mutex);
}
#endif

static int video_rec_zoom_apply(u8 zoom_tenths)
{
#if VREC_LOCAL_CAMERA_ENABLE
    app_camera_zoom_param_t param;
    app_camera_ret_t ret;

    if (!g_camera_handle) {
        log_error("[VREC] camera is not ready for zoom\n");
        return -1;
    }

    /* 录像(含暂停)中同样生效: app_camera_set_digital_zoom 会同步改预览和编码通道。
     * 与 worker 线程的起停录互斥, 防止 crop 设置与通道释放交错。 */
    vrec_chn_lock();
    if (zoom_tenths == 10) {
        ret = app_camera_disable_digital_zoom(g_camera_handle);
    } else {
        param.crop_w = (VIDEO_REC_SENSOR_WIDTH * 10u / zoom_tenths) & ~3u;
        param.crop_h = (VIDEO_REC_SENSOR_HEIGHT * 10u / zoom_tenths) & ~3u;
        param.x_start = ((VIDEO_REC_SENSOR_WIDTH - param.crop_w) / 2u) & ~3u;
        param.y_start = ((VIDEO_REC_SENSOR_HEIGHT - param.crop_h) / 2u) & ~3u;
        ret = app_camera_set_digital_zoom(g_camera_handle, &param);
    }
    vrec_chn_unlock();

    if (ret != APP_CAMERA_OK) {
        log_error("[VREC] apply zoom %.1fx failed: %d\n",
                  zoom_tenths / 10.0f, ret);
        return -1;
    }

    return 0;
#else
    /* UVC 摄像头不做数字变焦 */
    (void)zoom_tenths;
    return -1;
#endif
}
/* UI 计时 500ms 定时器, 仅 RECORDING 状态下由 transition 启停 */
static u16 s_rec_ui_timer          = 0;

/* sys_timer 可能被 worker 线程和 app_core 同时 add/del（frame_timer、ui_timer），
 * SDK 定时器链表未确认多核安全，这里用互斥锁串行化本模块的定时器操作，避免链表写坏。 */
static OS_MUTEX s_vrec_timer_mutex;
static volatile u8 s_vrec_timer_mutex_inited = 0;

static void vrec_timer_lock(void)
{
    if (!s_vrec_timer_mutex_inited) {
        os_mutex_create(&s_vrec_timer_mutex);
        s_vrec_timer_mutex_inited = 1;
    }
    os_mutex_pend(&s_vrec_timer_mutex, 0);
}

static void vrec_timer_unlock(void)
{
    os_mutex_post(&s_vrec_timer_mutex);
}

static void video_rec_enable_osd(void)
{
#if VREC_LOCAL_CAMERA_ENABLE
    static const app_camera_osd_attr_t osd = {
        .x = 0,
        .y = 64,
        .text = "yyyy-nn-dd hh:mm:ss",
    };
    app_camera_ret_t ret;

    /* 时间水印由设置菜单 kid_settings.time_flag 控制 */
    if (!kid_settings_get_time_flag()) {
        app_camera_disable_record_osd(g_camera_handle);
        return;
    }
    ret = app_camera_set_record_text_osd(g_camera_handle, &osd);
    if (ret != APP_CAMERA_OK) {
        log_error("[VREC] set record OSD failed: %d\n", ret);
        return;
    }
    ret = app_camera_enable_record_osd(g_camera_handle);
    if (ret != APP_CAMERA_OK && ret != APP_CAMERA_ERR_EXIST) {
        log_error("[VREC] enable record OSD failed: %d\n", ret);
    }
#else
    /* UVC 录像不做硬件 OSD */
#endif
}

/* RTC 无效(未接入/掉电)时 rtc_read_time 全 0 文件名变 00000000, 用 jiffies 上电秒数派生 boot-time fallback 时间 */
static u8 g_rtc_available     = 0;   // 1=RTC 时间有效, 0=fallback 到 boot time
static u8 g_rtc_diag_logged   = 0;   // mode_init 自检只 log 一次

static int video_rec_check_rtc(void)
{
    struct sys_time t;
    memset(&t, 0, sizeof(t));
    rtc_read_time(&t);
    int valid = (t.year >= 2020 && t.year <= 2099
                 && t.month >= 1 && t.month <= 12
                 && t.day   >= 1 && t.day   <= 31
                 && t.hour  <= 23 && t.min   <= 59 && t.sec <= 59);
    g_rtc_available = valid ? 1 : 0;
    if (!g_rtc_diag_logged) {
        g_rtc_diag_logged = 1;
        if (valid) {
        } else {
            log_error("[VREC] RTC diag: INVALID year=%u mon=%u day=%u %02u:%02u:%02u"
                      " -> fallback to boot-time jiffies\n",
                      t.year, t.month, t.day, t.hour, t.min, t.sec);
        }
    }
    return valid;
}

/* 状态查询 */
int video_rec_is_recording(void)
{
    return g_rec_ctx.recording;
}

/* AD4 单击: 切换前后摄 —— 复用 enter 的 close+open+display_start 序列 */
#if VREC_LOCAL_CAMERA_ENABLE
static u8 g_rec_camera_id = 0;
static int video_rec_camera_start(u8 id)
{
    if (app_camera_open(id, VREC_CAMERA_SENSOR_NAME, &g_camera_handle) != APP_CAMERA_OK) {
        return -1;
    }
    if (app_camera_display_start(g_camera_handle, &g_rec_disp_attr) != APP_CAMERA_OK) {
        app_camera_close(&g_camera_handle);
        return -1;
    }
    app_camera_set_last_video_file_buffer(g_camera_handle, g_last_video_file);
    return 0;
}
#endif
int video_rec_camera_switch(void)
{
#if VREC_LOCAL_CAMERA_ENABLE
    if (video_rec_is_recording() || g_rec_ctx.paused) {
        return -1;   /* 录像/暂停中不切: 预览句柄正在写文件, 动了会坏文件 */
    }
    u8 cur = g_rec_camera_id;
    u8 next = cur ? 0 : 1;
    if (g_camera_handle) {
        app_camera_display_stop(g_camera_handle);
        app_camera_close(&g_camera_handle);
    }
    g_camera_started = 0;
    if (video_rec_camera_start(next) != 0) {
        log_error("[VREC] cam switch to %d failed (no sensor), black screen\n", next);
        video_rec_ui_video_hide();
    } else {
        g_camera_started = 1;
    }
    g_rec_camera_id = next;
    log_info("[VREC] camera switched to %d\n", next);
    return 0;
#else
    return -1;   /* 仅 DVP 双摄支持 */
#endif
}

u32 video_rec_get_elapsed_sec(void)
{
    /* 用 segment_start_time(每段重置)而非 record_start_time(全程累加): 循环录像分段后计时归零.
     * 暂停时长要扣除: 真暂停期间不写帧, 文件时长不包含暂停, UI 计时也不能包含 */
    if (!g_rec_ctx.recording) {
        return 0;
    }
    u32 eff_ms = sys_timer_get_ms() - g_rec_ctx.pause_accum_ms;
    return (eff_ms / 1000) - g_rec_ctx.segment_start_time;
}

void video_rec_build_file_path(char *out_path, int out_size);

/* 录像中巡检/边界删除在 video_rec_worker.c 实现; 头文件不改, 这里文件内声明 */
extern int video_rec_check_storage_no_delete(void);
extern int video_rec_try_delete_old(u32 *out_free_kb);
extern volatile u8 g_rec_need_delete_old;
extern volatile u8 g_rec_cyc_boundary;

/* 分段边界待维护: CYC_FILE 回调不再交下一段路径(MPI 停在 wait_next_file 等),
 * 置位后由 worker 主循环停录→删最旧→重启(重启自带新路径); 超时未服务则看门狗强制交路径 */
#define VREC_MAINT_PENDING_TIMEOUT_MS   300
static volatile u8  g_rec_maint_pending    = 0;
static volatile u32 g_rec_maint_pending_ms = 0;

/* MPI cyc_sec 驱动分段: close→reopen→post CYC_FILE, 回调 frename 占位路径为时间戳名 */
static volatile u32 g_cyc_file_count = 0;   /* CYC_FILE 事件累计次数 */
/* 本次录像会话开始前的段数基数: 维护性停录重开新段后段号继续递增(MPI cyc_count 会从 1 重数) */
static u32 g_rec_cyc_base = 0;

#if (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
/* UVC 录像管线前置声明 (video_rec_start/stop 在本文件前部, 定义在 mode_init 之前) */
static int  vrec_uvc_rec_start(const char *path, u16 w, u16 h);
static void vrec_uvc_rec_stop(void);
static u16 g_uvc_width;
static u16 g_uvc_height;
#endif

#if VREC_LOCAL_CAMERA_ENABLE
/* 帧计数定时器回调 (30fps) */
static void video_rec_frame_tick(void *priv)
{
    if (g_rec_ctx.recording && !g_rec_ctx.paused) {
        g_rec_ctx.total_frames++;
        g_rec_ctx.avi_frame_count++;
    }
}

static void video_rec_event_handler(void *priv, int argc, int *argv)
{
    (void)priv;
    if (argv == NULL || argc <= 0) {
        return;
    }

    int evt = argv[0];
    switch (evt) {
    case APP_CAMERA_EVENT_REC_STARTED:
        (void)0;
        break;
    case APP_CAMERA_EVENT_REC_TIME:
        /* argv[1] = 当前录制时长 ms (MPI cyc_sec 线程 1s 上报一次) */
        if (argc > 1) {
        }
        break;
    case APP_CAMERA_EVENT_REC_CYC_FILE: {
        /* argv[1] = cyc_count (1-based, MPI 自增) */
        int cyc_count = (argc > 1) ? argv[1] : 0;
        g_cyc_file_count++;
        /* 本回调在 MPI camera event 线程: 只置边界标志, FS 删除交给 rec_worker */
        g_rec_cyc_boundary = 1;
        /* Mode0 时间戳命名走 frename+file_index 段号; Mode1 固定 VID_****.AVI 由 JLFS 撞名自增 */
        if (VIDEO_REC_NAMING_MODE == 1) {
            /* Mode 1: 跳过 frename + 跳过 file_index, 仅刷新 ctx 字段 */
            char new_path[APP_CAMERA_REC_PATH_MAX];
            video_rec_build_file_path(new_path, sizeof(new_path));
            g_rec_ctx.total_segments = g_rec_cyc_base + (u32)cyc_count;
            snprintf(g_rec_ctx.current_file_path,
                     sizeof(g_rec_ctx.current_file_path), "%s", new_path);
            g_rec_ctx.segment_start_time = (sys_timer_get_ms() - g_rec_ctx.pause_accum_ms) / 1000;
            /* 有待删文件时不交路径: 交了 MPI 立刻开新段, 随后维护停录会掐断它留 0 帧碎片.
             * 置 pending 交 worker: 停录→删最旧→重启, 重启自带新路径解开 MPI 的等待 */
            if (g_rec_need_delete_old) {
                g_rec_maint_pending_ms = jiffies_msec();
                g_rec_maint_pending    = 1;
            } else {
                /* 必须 set_path 交下一段路径, 否则 wait_next_file 永久 pend 阻塞(VENC 缓冲不排空死循环) */
                app_camera_rec_set_path(g_camera_handle, new_path);
            }
            break;
        }

        /* Mode 0: file_index 推进到 基数+cyc_count, 用作路径中 _NNN 段序号 */
        g_rec_ctx.file_index = g_rec_cyc_base + (u32)cyc_count;

        /* 复用 build_file_path 统一命名: 之前直接 rtc_read_time, RTC 无效拼出 00000000 名与 fallback 源名不重合 → frename 失败 */
        char new_path[APP_CAMERA_REC_PATH_MAX];
        video_rec_build_file_path(new_path, sizeof(new_path));

        /* frename(FILE *file, const char *path) 需要一个 FILE*;
         * 用 fopen("r") 拿到一个句柄, 然后 frename 移走原文件. */
        FILE *fp = fopen(g_rec_ctx.current_file_path, "r");
        if (fp) {
            int ret = frename(fp, new_path);
            fclose(fp);
        } else {
            /* 文件可能因 AVI 关闭→重开顺序被截断/替换, fopen 失败正常 */
            log_error("[VREC] CYC_FILE #%d: fopen(%s) failed (cyc_sec truncate),"
                      " target=%s\n", cyc_count,
                      g_rec_ctx.current_file_path, new_path);
        }

        g_rec_ctx.total_segments = g_rec_cyc_base + (u32)cyc_count;
        snprintf(g_rec_ctx.current_file_path,
                 sizeof(g_rec_ctx.current_file_path), "%s", new_path);
        g_rec_ctx.segment_start_time = (sys_timer_get_ms() - g_rec_ctx.pause_accum_ms) / 1000;
        break;
    }
    case APP_CAMERA_EVENT_REC_STOPPED:
        (void)0;
        break;
    case APP_CAMERA_EVENT_REC_ERROR:
        log_error("[VREC] MPI event: REC_ERROR -> stop recording\n");
        /* 写入错误(如拔卡): 投递停止消息, 触发 video_rec_stop 正常结束录制 */
        app_send_message(APP_MSG_VIDEO_REC_STOP, 0);
        break;
    default:
        log_error("[VREC] MPI event: unknown %d\n", evt);
        break;
    }
}

/* 统一填充录像参数(含音频): worker 与 resume 共用, 避免重复遗漏 */
static void video_rec_fill_rec_attr(app_camera_rec_attr_t *ra)
{
    memset(ra, 0, sizeof(*ra));
    strncpy(ra->path, g_rec_ctx.current_file_path, sizeof(ra->path) - 1);
#if TCFG_WATCH_ALBUM_ENABLE
    /* 手表编码参数由 custom 统一提供，保留现有文件名和续段管理。 */
    watch_album_camera_fill_rec_attr(ra);
#else
    /* 分辨率档: QVGA/VGA 直出传感器尺寸; 720P/1080P 由 640x480 源经 VPSS/IMC
     * 硬件放大后整帧编码。高分辨率档带宽/内存受限, 按档位 1080P 10fps / 720P 20fps
     * 采集(3Mbps, 128K 池), 与 VGA 的码率/池一致。 */
    switch (kid_settings_get_resolution()) {
    case VREC_RES_QVGA:
        ra->width  = 320;
        ra->height = 240;
        break;
    case VREC_RES_720P:
        ra->width  = 1280;
        ra->height = 720;
        break;
    case VREC_RES_1080P:
        ra->width  = 1920;
        ra->height = 1080;
        break;
    case VREC_RES_VGA:
    default:
        ra->width  = VIDEO_REC_WIDTH;
        ra->height = VIDEO_REC_HEIGHT;
        break;
    }
    ra->fps             = video_rec_capture_fps();
    ra->playback_fps    = video_rec_playback_fps();
    ra->enc_fps         = (uint16_t)video_rec_enc_fps();
    ra->quality         = video_rec_res_is_hires() ? VIDEO_REC_QUALITY_HIRES : VIDEO_REC_QUALITY;
    ra->abr_kbps        = video_rec_res_is_hires() ? VIDEO_REC_VENC_ABR_KBPS_HIRES : VIDEO_REC_VENC_ABR_KBPS;
    ra->stream_buf_size = video_rec_res_is_hires() ? VIDEO_REC_STREAM_BUF_SIZE_HIRES : VIDEO_REC_STREAM_BUF_SIZE;
    /* MPI cyc_sec 写满 cyc_frame 帧自动 close+reopen 并 post CYC_FILE, 回调 frename 时间戳名 */
    ra->cyc_sec         = (u32)g_rec_ctx.loop_time_sec;
    /* 录音走 app_video_audio_rec_open, PCM 16kHz 免编码器电脑可放;
     * 变速档位采集率不变, 只把容器声明率按档位缩放(慢动作 8k=2x 慢放, 延时 32k=2x 快放, 音高随之变) */
    ra->audio_enable            = 1;
    ra->audio_codec_type        = APP_CAMERA_AUDIO_CODEC_PCM;  /* 0=PCM */
    ra->audio_sample_rate       = VIDEO_REC_AUDIO_RATE;   /* 16kHz, 优于电话8kHz, 环境音更清晰 */
    ra->audio_playback_rate     = video_rec_audio_playback_rate();
    ra->audio_buf_size          = 32 * 1024;   /* 探针实证: 32KB够用 */
    ra->audio_frame_interval_ms = 500;     /* PCM有效: 每500ms打包一个音频块写入AVI */
    ra->audio_bit_rate          = 0;       /* PCM时无效(仅MP3用) */
#endif
}

/* 维护驱动: 分段边界"停录 -> 删最旧 -> 恢复录新段".
 * 停录用 app_camera_rec_stop 只关录制通道(VO 预览通道不动), 目的是回收录像占用的
 * 连续物理页: 录像期池子被切碎, 直接 fdelete 取不到连续块会触发 P_MEM 风暴死机.
 * 在 worker 线程内联执行, 不走 video_rec_stop 的 worker 自杀路径, 也不经 app_core 投递. */
static void video_rec_maint_pause_delete_resume(void)
{
    if (!g_rec_ctx.recording || g_rec_ctx.paused || g_camera_handle == NULL) {
        g_rec_cyc_boundary = 0;
        g_rec_maint_pending = 0;
        return;
    }

    vrec_chn_lock();
    app_camera_ret_t stop_ret = app_camera_rec_stop(g_camera_handle);
    vrec_chn_unlock();
    if (stop_ret != APP_CAMERA_OK) {
        log_error("[VREC] maint: pause rec failed\n");
        g_rec_cyc_boundary = 0;
        g_rec_maint_pending = 0;
        return;
    }
    u32 free_kb = 0;
    int deleted = video_rec_try_delete_old(&free_kb);

    /* 维护窗口内 app_core 已请求停止: 不恢复, 剩余清理交给 worker 退出路径 */
    if (g_rec_ctx.worker_stop) {
        g_rec_maint_pending = 0;
        return;
    }

    if (deleted < 0) {
        log_error("[VREC] maint: no file to delete\n");
        video_rec_ui_show_alert((deleted == -2) ? 1 : 0);
        app_send_message(APP_MSG_VIDEO_REC_STOP, 0);
        g_rec_ctx.worker_stop = 1;
        g_rec_maint_pending = 0;
        return;
    }

    /* 恢复: 新起一段(段号在 g_rec_cyc_base 上继续), 预览通道全程未动 */
    video_rec_build_file_path(g_rec_ctx.current_file_path, sizeof(g_rec_ctx.current_file_path));
    video_rec_enable_osd();
    app_camera_rec_attr_t ra;
    video_rec_fill_rec_attr(&ra);
    vrec_chn_lock();
    app_camera_ret_t start_ret = app_camera_rec_start(g_camera_handle, &ra);
    vrec_chn_unlock();
    if (start_ret != APP_CAMERA_OK) {
        log_error("[VREC] maint: resume failed\n");
        video_rec_ui_show_alert(2);
        app_send_message(APP_MSG_VIDEO_REC_STOP, 0);
        g_rec_ctx.worker_stop = 1;
        g_rec_maint_pending = 0;
        return;
    }

    g_rec_cyc_base = g_rec_ctx.total_segments;
    if (VIDEO_REC_NAMING_MODE == 0) {
        g_rec_ctx.file_index++;
    }
    g_rec_ctx.total_segments++;
    g_rec_ctx.segment_start_time = (jiffies_msec() - g_rec_ctx.pause_accum_ms) / 1000;
    g_rec_maint_pending = 0;
}

/* 录制工作者线程 */
static void video_rec_worker(void *arg)
{
    (void)arg;

    app_camera_rec_attr_t ra;
    video_rec_fill_rec_attr(&ra);
    video_rec_enable_osd();
    vrec_chn_lock();
    app_camera_ret_t ret = app_camera_rec_start(g_camera_handle, &ra);
    vrec_chn_unlock();
    if (ret != APP_CAMERA_OK) {
        log_error("[VREC] worker: rec_start failed: %d\n", ret);
        g_rec_ctx.recording = 0;
        if (video_rec_check_storage() == -2) {
            log_error("[VREC] rec_start failed but SD not online -> alert type=1\n");
            video_rec_ui_show_alert(1);  /* 请插入SD卡 */
        } else {
            video_rec_ui_show_alert(2);  /* 系统错误 */
        }
        return;
    }
    g_rec_ctx.record_start_time = sys_timer_get_ms() / 1000;
    /* frame_timer 统一由 app_core 在 video_rec_start() 创建，worker 不再 add */
    /* Mode0 _NNN 由 file_index 派生(启动+1 首段 001); Mode1 不写入路径 */
    if (VIDEO_REC_NAMING_MODE == 0) {
        g_rec_ctx.file_index++;
    }
    g_rec_ctx.total_segments++;

    /* 必须先置 record_start_time 再 transition, UI 回调 elapsed 才正确 */
    video_rec_transition_to(VIDEO_STATE_RECORDING);


    /* 段计时与存储检查基线；不保留仅用于帧率打印的统计。 */
    u32 seg_start_ms   = jiffies_msec();
    u32 last_storage_check_ms = seg_start_ms;
    g_rec_ctx.segment_start_time = seg_start_ms / 1000;

    while (!g_rec_ctx.worker_stop) {
        /* worker 常驻; 暂停由 app_camera_rec 层丢帧实现, 本循环不参与, 退出条件只有 stop */
        u32 now_ms = jiffies_msec();

        /* 分段边界待维护: 回调没交下一段路径(MPI 停在 wait_next_file), 这里停录→删最旧→重启.
         * 服务条件不满足时不消费 pending(否则早退清标志, 看门狗永远等不到) */
        if (g_rec_maint_pending) {
            if ((u32)jiffies_msec2offset(g_rec_maint_pending_ms, now_ms) >=
                VREC_MAINT_PENDING_TIMEOUT_MS) {
                /* 看门狗: worker 迟迟没服务, MPI 会永久 pend(VENC 缓冲不排空).
                 * 宁可留一个碎片段, 也不能让录像卡死 */
                char wd_path[APP_CAMERA_REC_PATH_MAX];
                video_rec_build_file_path(wd_path, sizeof(wd_path));
                log_error("[VREC] maint watchdog: force set_path\n");
                app_camera_rec_set_path(g_camera_handle, wd_path);
                g_rec_maint_pending = 0;
            } else if (g_rec_ctx.recording && !g_rec_ctx.paused && g_camera_handle != NULL) {
                video_rec_maint_pause_delete_resume();
            }
        }

        /* 录像中定期检查剩余空间: 只置待删标志, 不在录像满负荷时做 FS 删除
         *   (此时物理池近枯竭, fdelete 取不到物理页会打死系统); 删无可删/拔卡才停录 */
        if (g_rec_ctx.recording &&
            (u32)jiffies_msec2offset(last_storage_check_ms, now_ms) >= VIDEO_REC_SPACE_CHECK_INTERVAL_MS) {
            last_storage_check_ms = now_ms;
            int stor_ret = video_rec_check_storage_no_delete();
            if (stor_ret == -2) {
                log_error("[VREC] SD offline during recording, stopping\n");
                video_rec_ui_show_alert(1);
                app_send_message(APP_MSG_VIDEO_REC_STOP, 0);
                g_rec_ctx.worker_stop = 1;
                break;
            } else if (stor_ret != 0) {
                log_error("[VREC] free space below danger line, stopping\n");
                video_rec_ui_show_alert(0);
                app_send_message(APP_MSG_VIDEO_REC_STOP, 0);
                g_rec_ctx.worker_stop = 1;
                break;
            }
        }

        /* 分段边界维护已上移到循环开头: 判据由"段内时间余量"改为回调置的 g_rec_maint_pending,
         * 边界一到即停录删最旧(那时下一段还没建, 不会掐断它), 每段都是完整 cyc_sec */

        /* ③ MPI cyc_sec 驱动的自动分段: 由 app_camera_rec_thread 内部
         *   完成 close+reopen, 然后 post APP_CAMERA_EVENT_REC_CYC_FILE.
         *   video_rec_event_handler() 收到事件后做 frename, 同步
         *   g_rec_ctx.total_segments / segment_start_time.
         *   worker 主循环不参与 stop+start 轮转, 仅打印日志. */

        /* 排空 taskq: frame_tick/ui_tick 等 sys_timer 到期事件与 jlstream
         * 音频回调都投递到本线程 taskq (timer.h: 在哪个线程 add 事件投给
         * 哪个线程), 不取则回调永不执行 (时间卡 0000), 退出时遗留触发
         * "timer func no del" assert. */
        int tq[8];
        os_taskq_accept(8, tq);
        os_time_dly(10);
    }



    /* frame_timer 由 app_core 在 video_rec_stop() 中统一删除，worker 不再删除 */
    /* 录制中或暂停中都要停 camera (真暂停时 AVI 仍打开, 不能漏关) */
    if (g_camera_handle != NULL && (g_rec_ctx.recording || g_rec_ctx.paused)) {
        vrec_chn_lock();
        app_camera_rec_stop(g_camera_handle);
        vrec_chn_unlock();
    }
    //停止后重建媒体索引: 目录 diff 全量入库, app_camera_rec_stop 已同步关 AVI(管线完全停止)
    flm_rebuild_async();
    g_rec_ctx.recording = 0;
    g_rec_ctx.worker_stop = 0;

    /* 500ms UI 定时器由 worker 线程内 transition(RECORDING) 添加, 回调投递到
     * worker 线程 taskq。必须在 worker 线程退出前删除, 否则线程销毁时残留 timer
     * 触发 "timer func no del" assert (timer.c:681)。stop/pause 里的 transition
     * 只负责切换状态, 不再重复删除 (此时 s_rec_ui_timer 已清零)。 */
    if (s_rec_ui_timer) {
        sys_timer_del(s_rec_ui_timer);
        s_rec_ui_timer = 0;
    }

    /* 最终状态(停止→IDLE / 暂停→PAUSED)由调用方 stop()/pause() 在 thread_kill
     * 返回后通过 transition 决定, worker 退出路径只做底层清理, 不再自行切状态。 */

    /* 停止录像不再弹"保存完成"提示(用户要求静默停止)。AVI 文件已由
     * app_camera_rec_stop() 关闭保存, 无需 UI 打扰。 */



    /* 退出前排空 taskq, 防遗留事件触发 assert */
    {
        int drain[8];
        int n = 0;
        while (os_taskq_accept(8, drain) == OS_TASKQ && n++ < 64) {
        }
    }
}
#endif /* VREC_LOCAL_CAMERA_ENABLE */

#if (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
/* tentative definition: 下方 UVC 块内有初始化定义(=0)。这里前置声明供本文件前部的
 * video_rec_build_file_path() 按 H264/JPEG 区分录像文件后缀(.MP4/.AVI)。 */
static u8 g_uvc_is_h264;
#endif

/* 生成录像文件名: Mode0=RTC/boot-time 时间+file_index 段号, Mode1=固定 VID_****.AVI */
void video_rec_build_file_path(char *out_path, int out_size)
{

    struct sys_time t;
    u32 fy = 2025, fm = 1, fd = 1, fh = 0, fmn = 0, fs = 0;
    u32 boot_sec = jiffies_msec() / 1000u;
    u32 yy, mo, dd, hh, mm, ss;

    if (g_rtc_available) {
        rtc_read_time(&t);
        yy = t.year;
        mo = t.month;
        dd = t.day;
        hh = t.hour;
        mm = t.min;
        ss = t.sec;
    } else {
        yy = fy;
        mo = fm;
        dd = fd;
        hh = (boot_sec / 3600u) % 24u;
        mm = (boot_sec / 60u)   % 60u;
        ss =  boot_sec          % 60u;
    }

    if (VIDEO_REC_NAMING_MODE == 1) {
        /* H264 直通录像封装成 MP4, 固定名后缀用 .MP4; JPEG/DVP 用 .AVI */
        const char *fixed_name = VIDEO_REC_FIXED_NAME_FMT;
#if (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
        if (g_uvc_is_h264) {
            fixed_name = "VID_****.MP4";
        }
#endif
        snprintf(out_path, out_size, "%s%s", CONFIG_REC_PATH, fixed_name);
        g_rec_ctx.current_file_create_time = jiffies_msec() / 1000u;
    } else {
        const char *ext = VIDEO_REC_FILE_EXT;
#if (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
        if (g_uvc_is_h264) {
            ext = ".MP4";
        }
#endif
        snprintf(out_path, out_size,
                 CONFIG_REC_PATH VIDEO_REC_FILE_PREFIX "%04d%02d%02d_%02d%02d%02d_%03d%s",
                 (int)yy, (int)mo, (int)dd, (int)hh, (int)mm, (int)ss,
                 g_rec_ctx.file_index % 1000, ext);
        g_rec_ctx.current_file_create_time = hh * 3600 + mm * 60 + ss;
    }

    /* FILE_TIME_USER_DEFINE_ENABLE=1 时, f_GetTimeDate() 从 datetime_info 取值.
     * 每次创建新文件前更新 datetime_info, 使 FAT 目录项时间戳与当前时间一致. */
    fat_set_datetime_info((u16)yy, (u8)mo, (u8)dd, (u8)hh, (u8)mm, (u8)ss);
}

#if VREC_LOCAL_CAMERA_ENABLE
/* 提取 worker 启动: 注册分段事件回调 + fork rec_worker (start 与 resume 共用) */
static int video_rec_launch_worker(void)
{
    app_camera_ret_t ehr;

    /* 分段回调须先于 app_camera_rec_start 注册, 防首段 CYC_FILE 丢失 */
    ehr = app_camera_register_event_handler(g_camera_handle, NULL, video_rec_event_handler);
    if (ehr != APP_CAMERA_OK) {
        log_error("[VREC] register event handler failed: %d (continue, cyc may not work)\n", ehr);
    } else {
    }

    g_rec_ctx.worker_stop = 0;
    g_rec_ctx.worker_pid = 0;
    /* 新一次录像: 清上次会话残留的待删标志与边界标志; 段号基数=已有段数, 段号跨维护/重开继续 */
    g_rec_need_delete_old = 0;
    g_rec_cyc_boundary = 0;
    g_rec_maint_pending = 0;
    g_rec_cyc_base = g_rec_ctx.total_segments;


    int err = thread_fork("rec_worker",
                          VIDEO_REC_WORKER_PRIO,
                          VIDEO_REC_WORKER_STACK,
                          64,
                          &g_rec_ctx.worker_pid,
                          video_rec_worker,
                          NULL);
    if (err != 0) {
        log_error("[VREC] failed to create worker thread: %d\n", err);
        g_rec_ctx.worker_pid = 0;  /* thread_fork 失败时不写 pid, 这里兜底 */
        return -1;
    }

    os_time_dly(20);

    return 0;
}
#endif /* VREC_LOCAL_CAMERA_ENABLE */

int video_rec_start(void)
{
    g_sd_auto_start_pending = 0;  /* 任意路径开录: 清 pending 防 DONE 重触自动开录 */
    g_rec_ctx.low_bat_alert_shown = 0;  /* 新录像: 复位低电量弹窗标志 */
    /* 新一段录像必须清累计暂停时长, 否则 elapsed 计算会减出负值 -> UI 时间溢出 */
    g_rec_ctx.pause_start_ms = 0;
    g_rec_ctx.pause_accum_ms = 0;

    if (g_rec_ctx.recording || g_rec_ctx.paused) {
        log_error("[VREC] already recording/paused\n");
        video_rec_ui_show_alert(2);
        return -1;
    }
#if VREC_LOCAL_CAMERA_ENABLE
    if (!g_camera_handle) {
        log_error("[VREC] camera not ready\n");
        video_rec_ui_show_alert(2);
        return -1;
    }
#endif

    if (g_rec_ctx.loop_time_sec == 0) {
        g_rec_ctx.loop_time_sec = VREC_DEFAULT_CYC_SEC;
    }

    /* 停录触发的媒体库重建未完成时拒绝开录: 重建线程占 ~104KB 临时内存
     * (names 86KB + 索引 ~18KB), 与码流池(128KB)/JPEG 输出(153.6KB)并发会在
     * 808KB 物理池上 OOM。重建完成由 FLM_DB_CHANGED 通知。 */
    if (flm_rebuild_in_progress()) {
        log_error("[VREC] media rebuild in progress, start deferred\n");
        video_rec_ui_show_alert(4);
        return -1;
    }

    int stor_ret = video_rec_check_storage();
    if (stor_ret == -2) {
        log_error("[VREC] SD card not online\n");
        video_rec_ui_show_alert(1);
        return -1;
    }
    if (stor_ret != 0) {
        log_error("[VREC] storage full\n");
        video_rec_ui_show_alert(0);
        return -1;
    }


    /* Phase 1: 文件数量限制 (循环覆盖) */
    if (video_rec_check_file_count() != 0) {
        log_error("[VREC] file count limit reached, cannot start\n");
        video_rec_ui_show_alert(0);
        return -1;
    }

    video_rec_build_file_path(g_rec_ctx.current_file_path,
                              sizeof(g_rec_ctx.current_file_path));

#if VREC_LOCAL_CAMERA_ENABLE
    if (video_rec_launch_worker() != 0) {
        video_rec_ui_show_alert(2);
        return -1;
    }

    /* frame_timer 统一挂在 app_core，回调在 app_core 执行，避免 worker/app_core 跨线程操作定时器链表 */
    vrec_timer_lock();
    if (g_rec_ctx.frame_timer == 0) {
        g_rec_ctx.frame_timer = sys_timer_add_2_task(NULL, video_rec_frame_tick,
                                1000 / video_rec_capture_fps(), "app_core");
    }
    vrec_timer_unlock();

    return 0;
#elif (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
    /* UVC 直通录像: 直接用摄像头实际分辨率封装原始 JPEG 帧, 忽略菜单档位。
     * 原始 JPEG 帧就是摄像头输出的尺寸, AVI 头必须与帧数据一致。 */
    u16 rec_w = g_uvc_width;
    u16 rec_h = g_uvc_height;
    if (vrec_uvc_rec_start(g_rec_ctx.current_file_path, rec_w, rec_h) != 0) {
        log_error("[VREC] uvc rec start failed\n");
        video_rec_ui_show_alert(2);
        return -1;
    }
    g_rec_ctx.record_start_time = sys_timer_get_ms() / 1000;
    g_rec_ctx.total_segments++;
    video_rec_transition_to(VIDEO_STATE_RECORDING);
    return 0;
#endif
}

int video_rec_stop(void)
{

    /* frame_timer 统一在 app_core 删除；即使状态已因异常提前置 IDLE，也确保不泄漏 */
    if (g_rec_ctx.frame_timer) {
        vrec_timer_lock();
        sys_timer_del(g_rec_ctx.frame_timer);
        g_rec_ctx.frame_timer = 0;
        vrec_timer_unlock();
    }

    if (!g_rec_ctx.recording && !g_rec_ctx.paused) {
        return 0;
    }

#if VREC_LOCAL_CAMERA_ENABLE
    g_rec_ctx.worker_stop = 1;

    if (g_rec_ctx.worker_pid) {
        thread_kill(&g_rec_ctx.worker_pid, KILL_WAIT);
        if (g_rec_ctx.worker_pid) {
            log_error("[VREC] video_rec_stop: worker kill timeout, pid=%d kept for retry, state kept\n",
                      g_rec_ctx.worker_pid);
            return -1;
        }
        /* thread_kill 成功回收后会把 pid 清零; 兜底再清一次. */
        g_rec_ctx.worker_pid = 0;
    } else {
        /* 异常分支: recording/paused=1 但 worker_pid=0, 说明上一次清理未完成
         * 或从未成功 start. 不调 thread_kill (pid=0 传给 OS 会出问题), 直接
         * 进入 IDLE 状态机恢复. */
        log_error("[VREC] video_rec_stop: worker_pid=0 (orphaned), skip thread_kill\n");
    }

    /* 清零 worker_stop (worker 自己也会清，这里做兜底) */
    g_rec_ctx.worker_stop = 0;
#elif (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
    vrec_uvc_rec_stop();
    //停止后重建媒体索引: 目录 diff 全量入库, vrec_uvc_rec_stop 已同步 AVI_close(管线完全停止)
    flm_rebuild_async();
#endif

    video_rec_transition_to(VIDEO_STATE_IDLE);
    return 0;
}

int video_rec_pause(void)
{
#if VREC_LOCAL_CAMERA_ENABLE
    if (!g_rec_ctx.recording) {
        log_error("[VREC] pause: not recording\n");
        return -1;
    }
    if (g_rec_ctx.paused) {
        return 0;
    }
    if (!g_camera_handle) {
        log_error("[VREC] pause: camera not ready\n");
        return -1;
    }
    /* 真暂停: 编码链路与 AVI 文件保持打开, 只丢弃暂停期帧; 恢复后同一文件续写 */
    if (app_camera_rec_pause(g_camera_handle) != APP_CAMERA_OK) {
        log_error("[VREC] pause: app_camera_rec_pause failed\n");
        video_rec_ui_show_alert(2);
        return -1;
    }
    g_rec_ctx.pause_start_ms = sys_timer_get_ms();

    if (g_rec_ctx.frame_timer) {
        vrec_timer_lock();
        sys_timer_del(g_rec_ctx.frame_timer);
        g_rec_ctx.frame_timer = 0;
        vrec_timer_unlock();
    }
    g_rec_ctx.worker_stop = 0;

    video_rec_transition_to(VIDEO_STATE_PAUSED);

    return 0;
#else
    /* UVC 基本录像不支持暂停 */
    log_error("[VREC] pause not supported\n");
    return -1;
#endif
}

int video_rec_resume(void)
{
#if VREC_LOCAL_CAMERA_ENABLE
    if (g_rec_ctx.recording) {
        return 0;
    }
    if (!g_rec_ctx.paused) {
        log_error("[VREC] resume: not paused\n");
        return -1;
    }
    if (!g_camera_handle) {
        log_error("[VREC] resume: camera not ready\n");
        return -1;
    }
    /* 同一文件续录: AVI 从未关闭, 这里只恢复写帧, 不重开编码链路 */
    if (app_camera_rec_resume(g_camera_handle) != APP_CAMERA_OK) {
        log_error("[VREC] resume: app_camera_rec_resume failed\n");
        video_rec_ui_show_alert(2);
        return -1;
    }

    /* 累计暂停时长: UI 计时扣除, 恢复后时间从暂停处继续, 不跳变 */
    g_rec_ctx.pause_accum_ms += sys_timer_get_ms() - g_rec_ctx.pause_start_ms;

    vrec_timer_lock();
    g_rec_ctx.frame_timer = sys_timer_add_2_task(NULL, video_rec_frame_tick,
                            1000 / video_rec_capture_fps(), "app_core");
    vrec_timer_unlock();

    video_rec_transition_to(VIDEO_STATE_RECORDING);

    /* 恢复后立即把计时刷新到暂停前位置, 避免 500ms 首跳后才更新 */
    video_rec_ui_update_timer(video_rec_get_elapsed_sec());

    return 0;
#else
    log_error("[VREC] resume not supported\n");
    return -1;
#endif
}

enum video_rec_state video_rec_get_state(void)
{
    if (g_rec_ctx.current_state != 0) {
        return (enum video_rec_state)g_rec_ctx.current_state;
    }
    if (g_rec_ctx.paused) {
        return VIDEO_STATE_PAUSED;
    }
    if (g_rec_ctx.recording) {
        return VIDEO_STATE_RECORDING;
    }
    return VIDEO_STATE_IDLE;
}

u32 video_rec_get_total_frames(void)
{
    return g_rec_ctx.total_frames;
}

u32 video_rec_get_total_segments(void)
{
    return g_rec_ctx.total_segments;
}

/* 状态切换统一走 video_rec_transition_to(), 防分散赋值漏 UI 更新/计时器启停 */

static u32 g_rec_screen_off_last_ms = 0;
void video_rec_screen_off_toggle(void)
{
    u32 now = sys_timer_get_ms();
    if (g_rec_screen_off_last_ms && (now - g_rec_screen_off_last_ms) < 300) {
        return;
    }
    g_rec_screen_off_last_ms = now;
    g_rec_screen_off_en = g_rec_screen_off_en ? 0 : 1;
    log_info("[VREC] auto screen off %s\n", g_rec_screen_off_en ? "ON" : "OFF");
}

u8 video_rec_screen_off_enabled(void)
{
    return g_rec_screen_off_en;
}

void video_rec_screen_off_clear(void)
{
    g_rec_screen_off_en = 0;
}

/* 500ms 周期回调 - 仅在 RECORDING 状态下被 sys_timer 调度 */
void video_rec_ui_tick_500ms(void *priv)
{
    (void)priv;
    /* 防御性检查：若 state 在 timer 触发前已切走 (race window)，
     * 不再推送 elapsed_sec 给 UI。 */
    if ((enum video_rec_state)g_rec_ctx.current_state == VIDEO_STATE_RECORDING) {
        u32 elapsed = video_rec_get_elapsed_sec();
        video_rec_ui_update_timer(elapsed);

        /* 电量<10% 自动停录+弹窗, 复用 500ms timer, low_bat_alert_shown 防重复 */
#if 0
        if (!g_rec_ctx.low_bat_alert_shown && get_vbat_percent() < VIDEO_REC_LOW_BAT_PERCENT) {
            log_error("[VREC] low battery %d%% < %d%%, auto stop\n",
                      get_vbat_percent(), VIDEO_REC_LOW_BAT_PERCENT);
            g_rec_ctx.low_bat_alert_shown = 1;
            video_rec_stop();
            video_rec_transition_to(VIDEO_STATE_ERROR);
            video_rec_ui_show_alert(2);  /* type=2: 电量低于10% */
        }
#endif
    }

}

void video_rec_transition_to(enum video_rec_state new_state)
{
    enum video_rec_state old_state =
        (g_rec_ctx.current_state != 0)
        ? (enum video_rec_state)g_rec_ctx.current_state
        : VIDEO_STATE_IDLE;

    if (new_state == old_state) {
        return;  /* 同一状态无需切换，幂等 */
    }

    /* 1. 原子地更新权威字段 */
    g_rec_ctx.current_state = (u32)new_state;

    /* 2. 同步 recording/paused 位 (旧代码读这两个位仍可工作) */
    switch (new_state) {
    case VIDEO_STATE_IDLE:
        g_rec_ctx.recording = 0;
        g_rec_ctx.paused    = 0;
        break;
    case VIDEO_STATE_RECORDING:
        g_rec_ctx.recording = 1;
        g_rec_ctx.paused    = 0;
        break;
    case VIDEO_STATE_PAUSED:
        g_rec_ctx.recording = 0;
        g_rec_ctx.paused    = 1;
        break;
    case VIDEO_STATE_SAVING:
    case VIDEO_STATE_ERROR:
    default:
        g_rec_ctx.recording = 0;
        g_rec_ctx.paused    = 0;
        break;
    }


    /* 3. 通知 UI 层 */
    video_rec_ui_on_state_change(old_state, new_state);

    /* 4. 启停 500ms 计时器 - 统一投递到 app_core 执行，确保 timer 只挂在 app_core */
    app_send_message(APP_MSG_VIDEO_REC_UI_TIMER_SYNC, new_state);
}

/* app_core 线程执行：录像 UI 500ms 定时器启停 */
void video_rec_ui_timer_sync(int new_state)
{
    vrec_timer_lock();
    if (new_state == VIDEO_STATE_RECORDING) {
        if (s_rec_ui_timer == 0) {
            s_rec_ui_timer = sys_timer_add_2_task(NULL, video_rec_ui_tick_500ms, 500, "app_core");
        }
    } else {
        if (s_rec_ui_timer) {
            sys_timer_del(s_rec_ui_timer);
            s_rec_ui_timer = 0;
        }
    }
    vrec_timer_unlock();
}

/*==============================================================================
 * 消息处理
 *==============================================================================
 */
static void video_app_msg_handler(int *msg)
{
    int evt = msg[0];
    int arg = msg[1];

    /* SD0 插卡(空闲)自动开始录像, 拔卡停录+ERROR 等待态.
     * 必须确认录像模式仍是当前 app 模式: 左键返回后 UI 已弹回主页,
     * 若模式切换消息尚未处理完, 本循环还可能短暂收到 SD 事件, 不能在此自动录像 */
    if (evt == APP_MSG_SD_EVENT) {
        if (!app_in_mode(APP_MODE_VIDEO_REC)) {
            return;
        }
        enum video_rec_state st = video_rec_get_state();
        if (arg == DEVICE_EVENT_IN) {
            if (st == VIDEO_STATE_ERROR) {
                /* 拔卡等待态: 重插卡回 IDLE, 与空闲插卡同路径 */
                video_rec_transition_to(VIDEO_STATE_IDLE);
                st = VIDEO_STATE_IDLE;
            }
            if (st == VIDEO_STATE_IDLE) {
#if (TCFG_SUB_CASE_TYPE != SUB_CASE_TYPE_KID_CAMERA)
                /* 拔卡抖动会来假 IN, 查卡在线才 auto start */
                if (flm_sd_online() != 0) {
                    log_error("[VREC] SD IN but card not ready, skip auto start\n");
                } else if (flm_rebuild_in_progress()) {
                    /* 重建进行中: 挂起自动开录, 等 APP_MSG_FLM_DB_CHANGED, 防并发抢 SD 读与内存 */
                    g_sd_auto_start_pending = 1;
                    g_sd_auto_start_pending_ms = sys_timer_get_ms();
                } else {
                    video_rec_start();
                }
#endif
            } else {
            }
        } else if (arg == DEVICE_EVENT_OUT) {
            log_error("[VREC] SD OUT -> stop + ERROR + alert\n");
            g_sd_auto_start_pending = 0;  /* 拔卡: 清 pending 防后续 DONE 误触开录 */
            if (g_rec_ctx.recording || g_rec_ctx.paused) {
                video_rec_stop();
            }
            flm_reset();   /* 拔卡: 清媒体索引与名字缓存, 防残留旧文件列表 */
            /* 等待态: ERROR. 不再 auto-start, 直到 SD 重新插入触发 DEVICE_EVENT_IN. */
            video_rec_transition_to(VIDEO_STATE_ERROR);
            /* 弹窗: type=1 = "请插入SD卡" */
            video_rec_ui_show_alert(1);
        } else {
            log_error("[VREC] SD_EVENT: unknown arg=%d\n", arg);
        }
        return;
    }
}

/* SD IN 自动开录统一出口: 清 pending 并复检模式/卡在线/状态后才开录 */
static void video_rec_sd_auto_start_flush(void)
{
    g_sd_auto_start_pending = 0;
    if (!app_in_mode(APP_MODE_VIDEO_REC)) {
        return;
    }
    if (flm_sd_online() != 0) {
        log_error("[VREC] SD gone before auto start, cancel pending\n");
        return;
    }
    if (video_rec_get_state() != VIDEO_STATE_IDLE) {
        return;
    }
    video_rec_start();
}

/* APP_MSG_FLM_DB_CHANGED 补开录: 仅 pending 时生效, 停录触发的重建 DONE 不误触 */
int video_rec_flm_rebuild_done(void)
{
    if (!g_sd_auto_start_pending) {
        return 0;
    }
    video_rec_sd_auto_start_flush();
    return 0;
}

/*==============================================================================
 * UVC Camera 路径 (USB Host 外接摄像头) — JPEG 录像
 *
 *   帧回调 -> 双帧缓冲池 -> pipeline 线程:
 *     VDEC(JPEG) 解码 -> VPSS(display chn 预览 + rec chn 录像) -> VENC(JPEG) -> AVI
 *   参考 apps/watch/wifi/stream/mpi_video_net.c 的 JPEG 录像 + DVP 录像的
 *   VPSS rec chn(ONLINE) bind VENC(ONLINE) 做法。
 * ============================================================================ */
#if (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)

#include "mp4_muxer.h"
#include "mp4_file_io.h"
#include "libmov_alloc.h"
#include "mpeg4-avc.h"
#include "mpeg4-aac.h"
#include "audio_def.h"
#include "app_video_audio_rec.h"

/* libmov flags (from mov-format.h) */
#ifndef MOV_AV_FLAG_KEYFRAME
#define MOV_AV_FLAG_KEYFRAME    0x0001
#endif
#ifndef MOV_FLAG_FASTSTART
#define MOV_FLAG_FASTSTART      0x00000001
#endif

#define VREC_UVC_BUF_SIZE        (128 * 1024)
#define VREC_UVC_BUF_POOL_COUNT  2

/* UVC 录像音频(板载 mic): H264 -> AAC-LC(ADTS) -> MP4;
 * JPEG -> PCM(16kHz/16bit/单声道) -> AVI auds 流 */
#define VREC_UVC_AUDIO_SAMPLE_RATE  16000
#define VREC_UVC_AUDIO_BIT_RATE     32000
#define VREC_UVC_AUDIO_BUF_SIZE     (32 * 1024)
/* PCM 打包间隔: 500ms 一块(16KB), 2 块/秒, 与 DVP 录像参数一致,
 * 块越小 AVI 索引条目增长越快, 500ms 兼顾同步粒度和索引开销 */
#define VREC_UVC_PCM_FRAME_MS       500
/* 每次补重复帧的上限, 防止摄像头长时间无帧时一次性灌入大量索引 */
#define VREC_UVC_AVI_DUP_MAX        3

/* 音频录制开关: 0=只录视频, 用于 A/B 验证音频负载是否影响摄像头丢帧 */
#ifndef VREC_UVC_AUDIO_ENABLE
#define VREC_UVC_AUDIO_ENABLE       1
#endif

/* 调试用: 强制 UVC 录像分辨率(0 表示使用摄像头当前分辨率).
 * 1080p 花屏定位时改成 640/480 或 1280/720 对比即可。 */
#ifndef VREC_UVC_TARGET_W
#define VREC_UVC_TARGET_W        0
#endif
#ifndef VREC_UVC_TARGET_H
#define VREC_UVC_TARGET_H        0
#endif
#define VREC_UVC_VDEC_TIMEOUT_MS 5000
#define VREC_UVC_VPSS_TIMEOUT_MS 5000

extern u8   uvc_host_is_h264_format(void);
extern void uvc_host_set_target_reso(u16 width, u16 height);

/* ---- 双帧缓冲池 ---- */
typedef struct {
    u8              *data;
    volatile u32    len;
    volatile u32    ts_ms;      /* 帧到达时间(ms), 用于 MP4 真实时间戳 */
    u32             capacity;
    volatile u8     locked;
    volatile u8     ready;
    volatile u8     is_h264;
} vrec_uvc_frame_buf_t;

typedef struct {
    vrec_uvc_frame_buf_t bufs[VREC_UVC_BUF_POOL_COUNT];
    OS_SEM          frame_sem;
    volatile u32    frame_cnt;
    volatile u32    drop_cnt;
} vrec_uvc_buf_pool_t;

/* ---- VDEC ---- */
typedef struct {
    mpi_vdec_chn_t  chn;
    u8              created, started;
    OS_SEM          sem;
    volatile int    done;
} vrec_uvc_vdec_t;

/* ---- VPSS(display chn bind VO) ---- */
typedef struct {
    mpi_vpss_grp_t  grp;
    mpi_vpss_chn_t  disp_chn;
    mpi_vo_chn_t    vo_chn;
    u8              created;        /* VPSS group 已创建 */
    u8              started;        /* VPSS group 已启动 */
    u8              chn_created;    /* display chn 已创建 */
    u8              chn_enabled;    /* display chn 已使能 */
    u8              vo_created;     /* VO chn 已创建 */
    u8              vo_started;     /* VO chn 已启动 */
    u8              bound;          /* VPSS display chn 已绑定到 VO */
} vrec_uvc_vpss_t;

static vrec_uvc_buf_pool_t *g_uvc_pool = NULL;
static vrec_uvc_vdec_t      g_uvc_vdec;
static vrec_uvc_vpss_t      g_uvc_vpss;
static avi_t               *g_uvc_avi = NULL;
static int    g_uvc_pipeline_pid = 0;
static volatile u8 g_uvc_exit       = 0;
static volatile u8 g_uvc_running    = 0;
static volatile u8 g_uvc_rec_active = 0;
static u16   g_uvc_rec_w  = 640;
static u16   g_uvc_rec_h  = 480;

/* H264 直通状态 (UVC H264 输入源时: 不显示, 录像直通 MP4, 拍照软解码转 JPEG) */
static u8    g_uvc_is_h264 = 0;
static mp4_muxer_t *g_uvc_mov  = NULL;
static u32   g_uvc_mov_frames  = 0;
static u32   g_uvc_mov_base_ts = 0;     /* 首个写入帧的到达时间, PTS 基准 */
static u32   g_uvc_mov_last_ts = 0;     /* 上一帧 PTS, 保证单调递增 */
static u8    g_uvc_mov_avcc[256 + 128 + 16];  /* SPS+PPS concatenated for avcC */
static u32   g_uvc_mov_avcc_len = 0;
static u8    g_uvc_mov_sps[256];        /* 当前帧解析出的 SPS (NAL 7) */
static u8    g_uvc_mov_pps[128];        /* 当前帧解析出的 PPS (NAL 8) */
static u8   *g_uvc_mov_out      = NULL; /* Annex-B -> AVCC 转换输出缓冲 */
static u32   g_uvc_mov_out_size = 0;
static u8    g_uvc_h264_wait_idr = 0;   /* 0=idle, 1=waiting IDR, 2=writing */
/* 本次录像期间帧计数/丢帧统计: 用于判断花屏是否由丢帧(参考帧缺失)引起 */
static u32   g_uvc_rec_frames_base = 0;
static u32   g_uvc_rec_drops_base  = 0;
/* 主机侧统计基线: UVC 传输错误丢帧与应用层帧池丢帧分开统计 */
static u32   g_uvc_host_frames_base = 0;
static u32   g_uvc_host_drops_base  = 0;
static u32   g_uvc_host_errs_base   = 0;

/* ---- UVC 录像音频(板载 mic) ---- */
static app_video_audio_rec_t g_uvc_audio = NULL;
static u8    g_uvc_audio_track_added = 0;
static u8    g_uvc_audio_delta_valid = 0;
static s32   g_uvc_audio_ts_delta    = 0;   /* 音频时钟(timer_get_ms) -> 视频时钟(jiffies_msec) */
static u32   g_uvc_audio_last_ts     = 0;   /* 上一个音频样本 PTS, 保证单调递增 */
static u32   g_uvc_audio_frames      = 0;
static u32   g_uvc_audio_drops       = 0;

/* JPEG->AVI 视频时长对齐: AVI 按"帧数/帧率"推算视频时长, 摄像头丢帧
 * 会让视频比 PCM 音频短, 播放到后面音画不同步. 用重复帧(只加索引项,
 * 不写数据)按墙钟补齐帧数, 使视频时长跟实时时间一致。 */
static u16   g_uvc_avi_fps    = 0;      /* AVI 头里写的帧率 */
static u32   g_uvc_avi_frames = 0;      /* 已写入(含补帧)的视频帧数 */
static u32   g_uvc_avi_base_ts = 0;     /* 本次录像首帧到达时间(墙钟基准) */

/* 实测摄像头帧率: 摄像头实际输出可能低于描述符标称值(低照度自动降帧/
 * USB 带宽不足会丢 ISO 帧), AVI 头帧率必须按实测值写, 否则视频时长和
 * 实时录下的 PCM 音频对不上(标称 25 实际 20 时, 20s 录像视频只有 16s)。
 * 用帧回调计数每秒折算, 包含被帧池丢掉的帧, 不受消费速度影响。 */
static u32   g_uvc_meas_fps    = 0;
static u32   g_uvc_meas_cnt    = 0;
static u32   g_uvc_meas_ts     = 0;

/* H264 参考帧连续性检查:
 * 摄像头/编码器丢帧时 frame_num 会跳号, 而 max_num_ref_frames=1 时
 * 后续 P 帧参考缺失, 解码会一直花到下一个 IDR. 检测到跳号后丢弃当前
 * GOP 剩余帧, 播放器保持上一帧直到下个 IDR, 用短暂冻结代替花屏.
 * 注意: 部分摄像头在 GOP 边界会固定跳号(帧并未丢), 所以还要看到达
 * 间隔: 间隔正常说明参考链没断, 不能误丢 GOP. */
static u8    g_uvc_h264_log2_fn  = 0;   /* SPS 里的 log2_max_frame_num, 0=未知 */
static int   g_uvc_h264_last_fn  = -1;  /* 上一个成功帧的 frame_num */
static u8    g_uvc_h264_skip_gop = 0;   /* 1=当前 GOP 已损坏, 等下一个 IDR */
static u32   g_uvc_h264_gap_cnt  = 0;   /* 真丢帧次数(到达间隔异常) */
static u32   g_uvc_h264_last_arr_ts = 0;/* 上一帧到达时间(jiffies_msec) */
static u32   g_uvc_h264_dt_avg      = 0;/* 实测平均帧间隔(ms) */
static u32   g_uvc_h264_dt_expect   = 33;/* 正常帧间隔(ms), 由 UVC fps 初始化 */

/* 容器读写锁: pipeline 线程写帧, app_core 线程 start/stop 开关容器;
 * 不加锁时 stop 可能在 pipeline 正在写 MP4/AVI 时关闭文件, 产生损坏文件。 */
static OS_MUTEX g_uvc_mux_mutex;
static volatile u8 g_uvc_mux_mutex_ready = 0;

static void vrec_uvc_mux_lock(void)
{
    if (g_uvc_mux_mutex_ready) {
        os_mutex_pend(&g_uvc_mux_mutex, 0);
    }
}

static void vrec_uvc_mux_unlock(void)
{
    if (g_uvc_mux_mutex_ready) {
        os_mutex_post(&g_uvc_mux_mutex);
    }
}

/* ---- UVC 录像音频: 板载 mic ----
 * H264 -> AAC-LC(ADTS) -> MP4 的 mp4a 音轨;
 * JPEG -> PCM(16kHz/16bit/单声道) -> AVI 的 auds 流。
 * 复用 DVP 录像的 app_video_audio_rec 接口: 打开录音流 -> 编码器按
 * AAC-LC 输出 ADTS 帧(或 PCM 按块输出) -> pipeline 线程排空后分别写进
 * MP4/AVI。音频与视频共用同一块 SD 卡和同一把容器锁。 */

/* 打开并启动音频录制(调用时须持有容器锁). 失败仅降级为无声录像. */
static void vrec_uvc_audio_start_locked(void)
{
#if !VREC_UVC_AUDIO_ENABLE
    /* A/B 测试: 只录视频, 不启动音频链路 */
    printf("[VREC_UVC] audio disabled (A/B test)\n");
#else
    app_video_audio_rec_attr_t attr;
    app_video_audio_rec_format_t fmt;

    if (g_uvc_audio) {
        return;
    }

    memset(&attr, 0, sizeof(attr));
    attr.buffer_size = VREC_UVC_AUDIO_BUF_SIZE;
    attr.sample_rate = VREC_UVC_AUDIO_SAMPLE_RATE;
    if (g_uvc_is_h264) {
        attr.frame_interval_ms = 0;     /* 非 PCM 编码器按帧输出, 该参数不生效 */
        attr.codec_type = AUDIO_CODING_AAC;
        attr.bit_rate = VREC_UVC_AUDIO_BIT_RATE;
    } else {
        attr.frame_interval_ms = VREC_UVC_PCM_FRAME_MS;
        attr.codec_type = AUDIO_CODING_PCM;
    }
    if (app_video_audio_rec_open(&g_uvc_audio, &attr) != 0 || !g_uvc_audio) {
        printf("[VREC_UVC] audio open failed\n");
        g_uvc_audio = NULL;
        return;
    }
    /* AVI 的 auds 流格式必须在写第一块音频前写进文件头. 此时还没写任何
     * 音视频数据, 头回写(AVI_set_audio 内部)不影响已写内容。 */
    if (!g_uvc_is_h264 && g_uvc_avi &&
        app_video_audio_rec_get_format(g_uvc_audio, &fmt) == 0) {
        AVI_set_audio(g_uvc_avi, fmt.channels, fmt.sample_rate,
                      fmt.bits_per_sample, WAVE_FORMAT_PCM, 0);
    }
    if (app_video_audio_rec_start(g_uvc_audio) != 0) {
        printf("[VREC_UVC] audio start failed\n");
        app_video_audio_rec_close(&g_uvc_audio);
        return;
    }
    printf("[VREC_UVC] audio started: %s %d Hz\n",
           g_uvc_is_h264 ? "AAC" : "PCM", VREC_UVC_AUDIO_SAMPLE_RATE);
#endif
}

/* 停止采集: PCM 不足一个打包块的尾巴会作为一帧进入队列, 供随后 flush
 * 写进容器. 不释放句柄, 调用方 flush 完再 close. */
static void vrec_uvc_audio_stop_feed(void)
{
    if (g_uvc_audio) {
        app_video_audio_rec_stop(g_uvc_audio);
    }
}

/* 释放音频句柄(调用时须持有容器锁) */
static void vrec_uvc_audio_close_locked(void)
{
    if (g_uvc_audio) {
        app_video_audio_rec_close(&g_uvc_audio);
    }
}

/* 写一帧 AAC: 去掉 ADTS 头, 首帧用 ASC 建音轨.
 * 调用时须持有容器锁; g_uvc_mov 相关字段由调用方保证有效。 */
static void vrec_uvc_audio_write_locked(const app_video_audio_rec_frame_t *af)
{
    struct mpeg4_aac_t aac;
    u8 asc[8];
    int hdr, asc_len, off_ms;
    u32 ts;

    if (!g_uvc_rec_active || !g_uvc_mov || g_uvc_mov_frames == 0 ||
        af->len < 8 || af->data[0] != 0xFF || (af->data[1] & 0xF0) != 0xF0) {
        return;
    }

    /* 编码器每次回调输出一整帧 ADTS. 其 aac_frame_length 字段不含
     * 7 字节 ADTS 头(实测输出长度 = 字段值 + 7), 所以帧长直接用回调
     * 长度, 去掉头就是裸 AAC 负载, 不能按字段值截断, 否则每帧丢尾. */
    hdr = mpeg4_aac_adts_load(af->data, af->len, &aac);
    if (hdr <= 0 || (u32)hdr >= af->len) {
        g_uvc_audio_drops++;
        return;
    }

    /* MP4 的 mp4a 音轨需要 AudioSpecificConfig(ASC):
     * 从首个 ADTS 头解析出 profile/采样率/声道后序列化。 */
    if (!g_uvc_audio_track_added) {
        asc_len = mpeg4_aac_audio_specific_config_save(&aac, asc, sizeof(asc));
        if (asc_len <= 0 ||
            mp4_muxer_add_audio(g_uvc_mov, MP4_MUXER_OBJECT_AAC,
                                aac.channels, 16, aac.sampling_frequency,
                                asc, (size_t)asc_len) != 0) {
            g_uvc_audio_drops++;
            return;
        }
        g_uvc_audio_track_added = 1;
        printf("[VREC_UVC][AAC] track: %d Hz %d ch asc=%d\n",
               aac.sampling_frequency, aac.channels, asc_len);
    }

    /* 音频帧时间戳来自 app_video_audio_rec(timer_get_ms), 视频 PTS 用
     * jiffies_msec; 首帧估算一次固定偏差即可统一到视频时间基。 */
    if (!g_uvc_audio_delta_valid) {
        g_uvc_audio_ts_delta = (s32)(jiffies_msec() - af->timestamp_ms);
        g_uvc_audio_delta_valid = 1;
    }
    off_ms = jiffies_msec2offset(g_uvc_mov_base_ts,
                                 af->timestamp_ms + (u32)g_uvc_audio_ts_delta);
    if (off_ms < 0) {
        /* 视频首个 IDR 之前的音频, 丢弃, 保证音画从同一起点开始 */
        g_uvc_audio_drops++;
        return;
    }
    ts = (u32)off_ms;
    if (ts <= g_uvc_audio_last_ts) {
        ts = g_uvc_audio_last_ts + 1;   /* 同一毫秒两帧: 保证单调 */
    }
    if (mp4_muxer_write_audio(g_uvc_mov, af->data + hdr, af->len - (u32)hdr,
                              ts, ts, 0) != 0) {
        g_uvc_audio_drops++;
        return;
    }
    g_uvc_audio_last_ts = ts;
    g_uvc_audio_frames++;
}

/* JPEG->AVI: PCM 块直接追加到 auds 流. AVI 没有逐块时间戳, 播放器按
 * 采样率从音频字节数推算时间, 所以必须按实时节奏持续写入(每轮排空)。 */
static void vrec_uvc_avi_audio_write_locked(const app_video_audio_rec_frame_t *af)
{
    if (!g_uvc_rec_active || !g_uvc_avi || af->len == 0) {
        return;
    }
    if (AVI_write_audio(g_uvc_avi, (const char *)af->data, (long)af->len) != 0) {
        g_uvc_audio_drops++;
        return;
    }
    g_uvc_audio_frames++;
}

/* 摄像头丢帧时实际写入的视频帧数少于墙钟应出的帧数, 而 AVI 播放时长
 * = 帧数/帧率, 视频会比 PCM 音频短. 用重复帧(只加索引项, 不写数据)补齐
 * 帧数, 保证视频时长大致等于音频时长。 */
static void vrec_uvc_avi_dup_to_clock_locked(u32 now_ms)
{
    s32 dt;
    u32 expect, dup;

    if (g_uvc_avi_frames == 0 || g_uvc_avi_fps == 0) {
        return;
    }
    dt = jiffies_msec2offset(g_uvc_avi_base_ts, now_ms);
    if (dt <= 0) {
        return;
    }
    expect = (u32)(((u64)(u32)dt * g_uvc_avi_fps) / 1000u);
    if (expect <= g_uvc_avi_frames + 1) {
        return;     /* 差值 1 帧内是计时取整误差, 不补 */
    }
    dup = expect - g_uvc_avi_frames;
    if (dup > VREC_UVC_AVI_DUP_MAX) {
        dup = VREC_UVC_AVI_DUP_MAX;
    }
    while (dup--) {
        if (AVI_dup_frame(g_uvc_avi) != 0) {
            break;
        }
        g_uvc_avi_frames++;
    }
}

/* 每 1s 用帧回调计数折算一次实际到达帧率.
 * 计数取 g_uvc_pool->frame_cnt(所有到达帧, 含随后被帧池丢弃的帧),
 * 所以不受 pipeline 消费速度影响, 反映摄像头真实输出速率。 */
static void vrec_uvc_update_meas_fps(void)
{
    u32 now, frames;
    s32 dt;

    if (!g_uvc_pool) {
        return;
    }
    now = jiffies_msec();
    if (g_uvc_meas_ts == 0) {
        g_uvc_meas_ts  = now ? now : 1;
        g_uvc_meas_cnt = g_uvc_pool->frame_cnt;
        return;
    }
    dt = jiffies_msec2offset(g_uvc_meas_ts, now);
    if (dt < 1000) {
        return;
    }
    frames = g_uvc_pool->frame_cnt - g_uvc_meas_cnt;
    if (dt > 0) {
        g_uvc_meas_fps = (frames * 1000u + (u32)dt / 2u) / (u32)dt;
    }
    g_uvc_meas_ts  = now;
    g_uvc_meas_cnt = g_uvc_pool->frame_cnt;
}

/* pipeline 线程每轮排空音频帧. 未在录像时直接释放, 防止 lbuf 积压. */
static void vrec_uvc_audio_flush(void)
{
    app_video_audio_rec_frame_t *af = NULL;

    if (!g_uvc_audio) {
        return;
    }
    vrec_uvc_mux_lock();
    while (g_uvc_audio && app_video_audio_rec_get_frame(g_uvc_audio, &af) == 0 && af) {
        if (g_uvc_is_h264) {
            vrec_uvc_audio_write_locked(af);
        } else {
            vrec_uvc_avi_audio_write_locked(af);
        }
        app_video_audio_rec_release_frame(af);
        af = NULL;
    }
    vrec_uvc_mux_unlock();
}

/* ---- 帧回调 (UVC ISO 接收线程上下文) ---- */
static void vrec_uvc_frame_cb(const u8 *data, u32 len, u8 is_h264)
{
    vrec_uvc_buf_pool_t *p = g_uvc_pool;
    vrec_uvc_frame_buf_t *t = NULL;
    int i;

    if (!p || len == 0) {
        return;
    }
    p->frame_cnt++;

    for (i = 0; i < VREC_UVC_BUF_POOL_COUNT; i++) {
        if (!p->bufs[i].locked) {
            t = &p->bufs[i];
            break;
        }
    }
    if (!t) {
        p->drop_cnt++;
        return;
    }
    if (len > t->capacity) {
        u8 *n = (u8 *)realloc(t->data, len);
        if (!n) {
            p->drop_cnt++;
            return;
        }
        t->data = n;
        t->capacity = len;
    }
    memcpy(t->data, data, len);
    t->len = len;
    t->ts_ms = jiffies_msec();
    t->is_h264 = is_h264;
    t->ready = 1;
    os_sem_post(&p->frame_sem);
}

static int vrec_uvc_buf_pool_init(vrec_uvc_buf_pool_t **pp)
{
    vrec_uvc_buf_pool_t *p = (vrec_uvc_buf_pool_t *)calloc(1, sizeof(*p));
    int i;

    if (!p) {
        return -1;
    }
    os_sem_create(&p->frame_sem, 0);
    for (i = 0; i < VREC_UVC_BUF_POOL_COUNT; i++) {
        p->bufs[i].data = (u8 *)malloc(VREC_UVC_BUF_SIZE);
        if (!p->bufs[i].data) {
            goto err;
        }
        p->bufs[i].capacity = VREC_UVC_BUF_SIZE;
    }
    g_uvc_pool = p;
    *pp = p;
    uvc_host_frame_cb_register(vrec_uvc_frame_cb);
    return 0;
err:
    for (i = 0; i < VREC_UVC_BUF_POOL_COUNT; i++) if (p->bufs[i].data) {
            free(p->bufs[i].data);
        }
    os_sem_del(&p->frame_sem, OS_DEL_ALWAYS);
    free(p);
    return -1;
}

static void vrec_uvc_buf_pool_deinit(vrec_uvc_buf_pool_t *p)
{
    int i;
    if (!p) {
        return;
    }
    uvc_host_frame_cb_register(NULL);
    os_sem_del(&p->frame_sem, OS_DEL_ALWAYS);
    for (i = 0; i < VREC_UVC_BUF_POOL_COUNT; i++) if (p->bufs[i].data) {
            free(p->bufs[i].data);
        }
    free(p);
    g_uvc_pool = NULL;
}

static int vrec_uvc_buf_pool_get(vrec_uvc_buf_pool_t *p, u8 **data, u32 *len,
                                 u8 *is_h264, u32 *ts_ms, int to_ms)
{
    int i;
    if (os_sem_pend(&p->frame_sem, to_ms) != 0) {
        return -1;
    }
    for (i = 0; i < VREC_UVC_BUF_POOL_COUNT; i++) {
        if (p->bufs[i].ready && !p->bufs[i].locked) {
            p->bufs[i].locked = 1;
            p->bufs[i].ready = 0;
            *data = p->bufs[i].data;
            *len = p->bufs[i].len;
            if (is_h264) {
                *is_h264 = p->bufs[i].is_h264;
            }
            if (ts_ms) {
                *ts_ms = p->bufs[i].ts_ms;
            }
            return 0;
        }
    }
    return -1;
}

static void vrec_uvc_buf_pool_unlock(vrec_uvc_buf_pool_t *p, u8 *data)
{
    int i;
    for (i = 0; i < VREC_UVC_BUF_POOL_COUNT; i++)
        if (p->bufs[i].data == data) {
            p->bufs[i].locked = 0;
            return;
        }
}

/* ---- VDEC (JPEG, OFFLINE 非阻塞) ---- */
static void vrec_uvc_vdec_notify(void *priv, const mpi_stream_t *s, mpi_ret_t ret)
{
    vrec_uvc_vdec_t *c = (vrec_uvc_vdec_t *)priv;
    (void)s;
    c->done = (ret == MPI_SUCCESS) ? 1 : -1;
    os_sem_post(&c->sem);
}

static int vrec_uvc_vdec_create(vrec_uvc_vdec_t *c)
{
    mpi_ret_t r;
    mpi_vdec_chn_attr_t a;

    memset(c, 0, sizeof(*c));
    os_sem_create(&c->sem, 0);
    r = mpi_vdec_find_free_chn(&c->chn);
    if (r) {
        return -1;
    }
    memset(&a, 0, sizeof(a));
    a.hw_dev = 0;
    a.type = MPI_VDEC_TYPE_JPEG;
    a.out_yuv_order = MPI_YUV_ORDER_YUYV;
    a.output_mode = MPI_VDEC_OUTPUT_FRAME;
    a.frame_buf_size = (u32)g_uvc_width * g_uvc_height * 2 + 1024;
    r = mpi_vdec_create_chn(c->chn, &a);
    if (r) {
        return -1;
    }
    c->created = 1;
    mpi_vdec_set_block_mode(c->chn, 0, vrec_uvc_vdec_notify, c);
    r = mpi_vdec_start_chn(c->chn);
    if (r) {
        return -1;
    }
    c->started = 1;
    return 0;
}

static int vrec_uvc_vdec_decode(vrec_uvc_vdec_t *c, u8 *data, u32 len,
                                mpi_video_frame_info_t *f, int to_ms)
{
    mpi_stream_t s;
    int ret;

    c->done = 0;
    os_sem_set(&c->sem, 0);
    memset(&s, 0, sizeof(s));
    s.addr = data;
    s.len = len;
    s.type = MPI_STREAM_TYPE_JPEG;
    ret = mpi_vdec_send_stream(c->chn, &s);
    if (ret) {
        return -1;
    }
    ret = os_sem_pend(&c->sem, to_ms);
    if (ret || c->done <= 0) {
        return -1;
    }
    memset(f, 0, sizeof(*f));
    ret = mpi_vdec_get_frame(c->chn, f, VREC_UVC_VDEC_TIMEOUT_MS);
    if (ret) {
        return -1;
    }
    return 0;
}

static void vrec_uvc_vdec_destroy(vrec_uvc_vdec_t *c)
{
    if (c->started) {
        mpi_vdec_stop_chn(c->chn);
    }
    if (c->created) {
        mpi_vdec_destroy_chn(c->chn);
    }
    os_sem_del(&c->sem, OS_DEL_ALWAYS);
    memset(c, 0, sizeof(*c));
}

/* ---- VPSS(display chn bind VO) + VO ---- */
static int vrec_uvc_vpss_create(vrec_uvc_vpss_t *c, u16 w, u16 h, u16 disp_w, u16 disp_h)
{
    mpi_ret_t r;
    mpi_vpss_grp_attr_t ga;
    mpi_vpss_chn_attr_t ca;
    mpi_vo_chn_attr_t vo_attr;
    mpi_chn_t vpss_src, vo_dst;

    memset(c, 0, sizeof(*c));
    c->grp = -1;
    c->disp_chn = -1;

    r = mpi_vpss_find_free_grp(&c->grp);
    if (r) {
        return -1;
    }
    memset(&ga, 0, sizeof(ga));
    ga.src_width = w;
    ga.src_height = h;
    ga.src_format = MPI_VPSS_SRC_FMT_YUV;
    ga.src_pixel_format = MPI_PIXEL_FMT_YUV422_PACKED;
    ga.src_yuv_order = MPI_YUV_ORDER_YUYV;
    r = mpi_vpss_create_grp(c->grp, &ga);
    if (r) {
        return -1;
    }
    c->created = 1;
    r = mpi_vpss_start_grp(c->grp);
    if (r) {
        return -1;
    }
    c->started = 1;

    /* display chn -> VO -> fb5 */
    r = mpi_vpss_find_free_chn(c->grp, &c->disp_chn);
    if (r) {
        return -1;
    }
    memset(&ca, 0, sizeof(ca));
    ca.width = disp_w;
    ca.height = disp_h;
    ca.format = MPI_PIXEL_FMT_YUV420SP;
    ca.output_mode = MPI_VPSS_OUTPUT_OFFLINE;
    ca.hw_id = MPI_VPSS_HW_IMC_DST1;
    r = mpi_vpss_create_chn(c->grp, c->disp_chn, &ca);
    if (r) {
        return -1;
    }
    c->chn_created = 1;
    r = mpi_vpss_enable_chn(c->grp, c->disp_chn);
    if (r) {
        return -1;
    }
    c->chn_enabled = 1;

    r = mpi_vo_find_free_chn(&c->vo_chn);
    if (r) {
        return -1;
    }
    memset(&vo_attr, 0, sizeof(vo_attr));
    strncpy(vo_attr.fb_name, "fb5", sizeof(vo_attr.fb_name) - 1);
    vo_attr.fb_num = 2;
    vo_attr.fb_width = disp_w;
    vo_attr.fb_height = disp_h;
    vo_attr.window_width = disp_w;
    vo_attr.window_height = disp_h;
    vo_attr.fb_format = FB_COLOR_FORMAT_YUV420P;
    vo_attr.combine = 1;
    r = mpi_vo_create_chn(c->vo_chn, &vo_attr);
    if (r) {
        return -1;
    }
    c->vo_created = 1;
    r = mpi_vo_start_chn(c->vo_chn);
    if (r) {
        return -1;
    }
    c->vo_started = 1;
    vpss_src.mod_id = MPI_MOD_ID_VPSS;
    vpss_src.dev_id = c->grp;
    vpss_src.chn_id = c->disp_chn;
    vo_dst.mod_id = MPI_MOD_ID_VO;
    vo_dst.dev_id = 0;
    vo_dst.chn_id = c->vo_chn;
    r = mpi_sys_bind(&vpss_src, &vo_dst);
    if (r) {
        return -1;
    }
    c->bound = 1;

    return 0;
}

/* 按创建顺序逆序回收; 各步骤有独立标志, create 中途失败也能安全销毁. */
static void vrec_uvc_vpss_destroy(vrec_uvc_vpss_t *c)
{
    mpi_chn_t vpss_src, vo_dst;

    if (c->bound) {
        vpss_src.mod_id = MPI_MOD_ID_VPSS;
        vpss_src.dev_id = c->grp;
        vpss_src.chn_id = c->disp_chn;
        vo_dst.mod_id = MPI_MOD_ID_VO;
        vo_dst.dev_id = 0;
        vo_dst.chn_id = c->vo_chn;
        mpi_sys_unbind(&vpss_src, &vo_dst);
    }
    if (c->vo_started) {
        mpi_vo_stop_chn(c->vo_chn);
    }
    if (c->vo_created) {
        mpi_vo_destroy_chn(c->vo_chn);
    }
    if (c->chn_enabled) {
        mpi_vpss_disable_chn(c->grp, c->disp_chn);
    }
    if (c->chn_created) {
        mpi_vpss_destroy_chn(c->grp, c->disp_chn);
    }
    if (c->started) {
        mpi_vpss_stop_grp(c->grp);
    }
    if (c->created) {
        mpi_vpss_destroy_grp(c->grp);
    }
    memset(c, 0, sizeof(*c));
}

/* ---- libmov MP4 muxer (UVC H264 直通) ---- */

/* mp4_muxer_t 首个字段是 mp4_file_io_ctx_t file_buffer (见 mp4_muxer.c 的 struct 定义),
 * 用于 mp4_muxer_close 前取 JLFS 占位符解析后的实际文件名入库。 */
typedef struct {
    mp4_file_io_ctx_t file_buffer;
} vrec_mov_muxer_layout_t;

static void mov_rec_init(const char *path)
{
    if (g_uvc_mov) {
        return;
    }
    g_uvc_mov_frames  = 0;
    g_uvc_mov_avcc_len = 0;
    g_uvc_h264_wait_idr = 0;
    g_uvc_mov_base_ts = 0;
    g_uvc_mov_last_ts = 0;
    g_uvc_h264_log2_fn = 0;
    g_uvc_h264_last_fn = -1;
    g_uvc_h264_skip_gop = 0;
    g_uvc_h264_gap_cnt = 0;
    g_uvc_h264_last_arr_ts = 0;
    g_uvc_h264_dt_avg = 0;
    {
        int fps = uvc_host_get_fps_val();

        g_uvc_h264_dt_expect = (fps > 0 && fps <= 120) ? (u32)(1000 / fps) : 33u;
    }

    /* 禁用 SD 低功耗: 否则写帧间隙 SD 会进低功耗, 下次写要唤醒, 造成丢帧(花屏)
     * 和数据不落盘。对齐 mpi_video_net.c 的做法 */
    {
        char sd_dev[4] = {0};
        const char *sd = strstr(path, "storage/");
        if (sd) {
            sd += 8;
            const char *end = strchr(sd, '/');
            int len = end ? (int)(end - sd) : (int)strlen(sd);
            if (len > 0 && len < 4) {
                memcpy(sd_dev, sd, len);
            }
        }
        if (sd_dev[0]) {
            extern void sdmmc_dev_lowpower_disable(char *sdx, u32 disable);
            sdmmc_dev_lowpower_disable(sd_dev, 1);
        }
    }

    /* 时间戳改用每帧真实到达时间(见 mov_rec_write), 不再按固定 fps 合成:
     * UVC 摄像头实际输出 ~30fps, 而 VIDEO_REC_FPS=20, 固定合成会把 20s 录像
     * 写成 30s, 播放慢放且总时长不对。 */

    /* 不使用 MOV_FLAG_FASTSTART: Windows 播放器不要求 moov 前置, 而 faststart
     * 在 close 时需要把整个 mdat 原地搬移一遍, 一方面停录很慢, 另一方面写文件
     * 过程中的搬移会放大 SD 读写异常导致的画面花屏风险。 */
    g_uvc_mov = mp4_muxer_open(path, 0);
    if (g_uvc_mov) {
    } else {
        printf("[VREC_UVC][MOV] open failed: %s\n", path);
    }
}

/* Annex-B -> AVCC 转换上下文:
 * ISO/IEC 14496-15 要求 avc1 样本为 AVCC 格式(4 字节大端长度前缀 + NAL),
 * 不能直接写摄像头输出的 Annex-B(start code) 流, 否则 Windows Media Foundation
 * 按 avcC 的 nal_length_size 解析样本会直接拒绝播放。 */
typedef struct {
    u8  *out;
    u32  out_size;
    u32  out_len;
    u32  ts_ms;     /* 本帧到达时间, 用于区分真丢帧与摄像头帧号跳变 */
    u8  *sps;
    u32  sps_len;
    u8  *pps;
    u32  pps_len;
    int  vcl;       /* 1=本帧含 IDR(NAL 5), 2=仅普通 VCL, 0=无 VCL */
    int  vcl_seen;  /* 本帧是否已处理过 VCL NAL(多 slice 时只检查第一个) */
    int  drop;      /* 1=参考帧不连续, 整帧丢弃 */
    int  overflow;
} mov_avcc_ctx_t;

/* AVCC 样本内是否保留 SPS/PPS(in-band):
 * 1 = 保留. 旧代码写 Annex-B 时摄像头每帧都带 SPS/PPS, ffmpeg remux 默认也保留;
 *     部分 Windows 硬件解码器对"只靠 avcC、样本里没有参数集"的流兼容性差, 会花屏.
 * 0 = 只放在 avcC(ISO 14496-15 允许, 但实测兼容性待验证). */
#ifndef VREC_UVC_AVCC_KEEP_PS
#define VREC_UVC_AVCC_KEEP_PS    1
#endif

/* 帧号跳变时的处理:
 * 1 = 丢弃当前 GOP 直到下一个 IDR (防参考帧缺失导致的花屏)
 * 0 = 只记录日志, 帧照常写入 (用于验证摄像头 GOP 边界的帧号跳变是否真丢帧) */
#ifndef VREC_UVC_GAP_SKIP_GOP
#define VREC_UVC_GAP_SKIP_GOP    1
#endif

/* ---- 最小 H.264 语法解析: SPS 的 log2_max_frame_num + slice 的 frame_num ---- */
typedef struct {
    const u8 *data;
    u32 bits;
    u32 pos;
} h264_bits_t;

static u32 h264_bits_get(h264_bits_t *b, u32 n)
{
    u32 v = 0;

    while (n--) {
        if (b->pos >= b->bits) {
            return 0;
        }
        v = (v << 1) | ((b->data[b->pos >> 3] >> (7 - (b->pos & 7))) & 1);
        b->pos++;
    }
    return v;
}

static u32 h264_bits_ue(h264_bits_t *b)
{
    u32 zeros = 0;

    while (b->pos < b->bits && h264_bits_get(b, 1) == 0) {
        if (++zeros > 31) {
            return 0;
        }
    }
    return ((1u << zeros) - 1) + (zeros ? h264_bits_get(b, zeros) : 0);
}

static s32 h264_bits_se(h264_bits_t *b)
{
    u32 v = h264_bits_ue(b);

    return (v & 1) ? (s32)((v + 1) >> 1) : -(s32)(v >> 1);
}

/* 从 SPS(NAL 7, 含 NAL header)解析 log2_max_frame_num; 失败返回 0 */
static u32 h264_sps_log2_frame_num(const u8 *nalu, u32 bytes)
{
    h264_bits_t b;
    u32 profile;

    if (bytes < 5) {
        return 0;
    }
    b.data = nalu + 1;      /* 跳过 NAL header */
    b.bits = (bytes - 1) * 8;
    b.pos  = 0;
    profile = h264_bits_get(&b, 8);
    h264_bits_get(&b, 8);   /* constraint flags */
    h264_bits_get(&b, 8);   /* level_idc */
    h264_bits_ue(&b);       /* seq_parameter_set_id */
    if (profile == 100 || profile == 110 || profile == 122 || profile == 244 ||
        profile == 44 || profile == 83 || profile == 86 || profile == 118 ||
        profile == 128 || profile == 138 || profile == 139 || profile == 134 ||
        profile == 135) {
        u32 chroma = h264_bits_ue(&b);

        if (chroma == 3) {
            h264_bits_get(&b, 1);
        }
        h264_bits_ue(&b);   /* bit_depth_luma_minus8 */
        h264_bits_ue(&b);   /* bit_depth_chroma_minus8 */
        h264_bits_get(&b, 1);   /* qpprime_y_zero_transform_bypass_flag */
        if (h264_bits_get(&b, 1)) {   /* seq_scaling_matrix_present_flag */
            int cnt = (chroma != 3) ? 8 : 12;
            int i, j;

            for (i = 0; i < cnt; i++) {
                if (h264_bits_get(&b, 1)) {
                    int size = (i < 6) ? 16 : 64;
                    int last = 8, next = 8;

                    for (j = 0; j < size; j++) {
                        if (next != 0) {
                            next = (last + h264_bits_se(&b) + 256) % 256;
                        }
                        last = (next != 0) ? next : last;
                    }
                }
            }
        }
    }
    return h264_bits_ue(&b) + 4;
}

/* 从 slice NAL(1/5, 含 NAL header)取 frame_num; 失败返回 -1 */
static int h264_slice_frame_num(const u8 *nalu, u32 bytes, u32 log2_fn)
{
    h264_bits_t b;

    if (bytes < 2 || log2_fn < 4 || log2_fn > 16) {
        return -1;
    }
    b.data = nalu + 1;
    b.bits = (bytes - 1) * 8;
    b.pos  = 0;
    h264_bits_ue(&b);   /* first_mb_in_slice */
    h264_bits_ue(&b);   /* slice_type */
    h264_bits_ue(&b);   /* pic_parameter_set_id */
    return (int)h264_bits_get(&b, log2_fn);
}

static void mov_avcc_nalu_cb(void *param, const u8 *nalu, size_t bytes)
{
    mov_avcc_ctx_t *ctx = (mov_avcc_ctx_t *)param;
    u8 type;

    if (!ctx || !nalu || bytes < 1) {
        return;
    }
    type = nalu[0] & 0x1F;

    /* SPS/PPS: 缓存起来建 avcC; 按 VREC_UVC_AVCC_KEEP_PS 决定是否同时写进样本 */
    if (type == 7) {
        if (ctx->sps && bytes <= 256) {
            memcpy(ctx->sps, nalu, bytes);
            ctx->sps_len = (u32)bytes;
        }
        {
            u32 log2_fn = h264_sps_log2_frame_num(nalu, (u32)bytes);
            if (log2_fn >= 4 && log2_fn <= 16) {
                g_uvc_h264_log2_fn = (u8)log2_fn;
            }
        }
        if (!VREC_UVC_AVCC_KEEP_PS) {
            return;
        }
    } else if (type == 8) {
        if (ctx->pps && bytes <= 128) {
            memcpy(ctx->pps, nalu, bytes);
            ctx->pps_len = (u32)bytes;
        }
        if (!VREC_UVC_AVCC_KEEP_PS) {
            return;
        }
    } else if (type != 1 && type != 5) {
        /* AUD/SEI 等非 VCL NAL 丢弃 */
        return;
    }

    /* 参考帧连续性: 每帧只看第一个 VCL NAL */
    if ((type == 1 || type == 5) && !ctx->vcl_seen) {
        ctx->vcl_seen = 1;
        if (g_uvc_h264_log2_fn) {
            int fn = h264_slice_frame_num(nalu, (u32)bytes, g_uvc_h264_log2_fn);

            if (fn >= 0) {
                /* 与上一帧的到达间隔: 部分摄像头在 GOP 边界会固定跳号但
                 * 帧并没有丢, 间隔正常(<=1.5倍)时不能误丢整个 GOP */
                int dt = g_uvc_h264_last_arr_ts ?
                         jiffies_msec2offset(g_uvc_h264_last_arr_ts, ctx->ts_ms) : 0;
                u32 normal_dt = g_uvc_h264_dt_avg ? g_uvc_h264_dt_avg
                                : g_uvc_h264_dt_expect;
                int real_gap = 0;

                if (type == 5) {
                    g_uvc_h264_last_fn  = fn;
                    g_uvc_h264_skip_gop = 0;
                } else {
                    u32 mask = (1u << g_uvc_h264_log2_fn) - 1;

                    if (g_uvc_h264_skip_gop) {
                        ctx->drop = 1;
                    } else if (g_uvc_h264_last_fn >= 0 &&
                               (u32)fn != (((u32)g_uvc_h264_last_fn + 1) & mask)) {
                        if (dt > 0 && dt <= (int)(normal_dt + normal_dt / 2)) {
                            /* 帧号跳变但帧间隔正常: 参考链没有断, 接受该帧 */
                            g_uvc_h264_last_fn = fn;
                        } else {
                            /* 距离上一帧明显超时: 疑似丢参考帧 */
                            g_uvc_h264_gap_cnt++;
                            real_gap = 1;
                            if (VREC_UVC_GAP_SKIP_GOP) {
                                g_uvc_h264_skip_gop = 1;
                                ctx->drop = 1;
                                printf("[VREC_UVC] frame gap: last=%d now=%d dt=%dms, skip GOP\n",
                                       g_uvc_h264_last_fn, fn, dt);
                            } else {
                                /* 对照实验: 不丢帧, 验证该跳号是否真的会花屏 */
                                printf("[VREC_UVC] frame gap: last=%d now=%d dt=%dms, keep\n",
                                       g_uvc_h264_last_fn, fn, dt);
                                g_uvc_h264_last_fn = fn;
                            }
                        }
                    } else {
                        g_uvc_h264_last_fn = fn;
                    }
                }

                /* 只用正常帧间隔更新平均值, 避免把丢帧的大间隔算进去 */
                if (!real_gap && dt > 0 && dt < (int)(normal_dt * 2)) {
                    g_uvc_h264_dt_avg = g_uvc_h264_dt_avg ?
                                        (g_uvc_h264_dt_avg * 7 + (u32)dt) / 8 : (u32)dt;
                }
                g_uvc_h264_last_arr_ts = ctx->ts_ms;
            }
        }
    }
    if (ctx->drop) {
        return;
    }

    if (ctx->out_len + 4 + (u32)bytes > ctx->out_size) {
        ctx->overflow = 1;
        return;
    }

    ctx->out[ctx->out_len + 0] = (u8)(((u32)bytes >> 24) & 0xFF);
    ctx->out[ctx->out_len + 1] = (u8)(((u32)bytes >> 16) & 0xFF);
    ctx->out[ctx->out_len + 2] = (u8)(((u32)bytes >> 8) & 0xFF);
    ctx->out[ctx->out_len + 3] = (u8)((u32)bytes & 0xFF);
    memcpy(ctx->out + ctx->out_len + 4, nalu, bytes);
    ctx->out_len += 4 + (u32)bytes;

    if (type == 5) {
        ctx->vcl = 1;
    } else if (type == 1 && ctx->vcl == 0) {
        ctx->vcl = 2;
    }
}

/* 由 SPS+PPS 构建 avcC extra_data */
static u32 mov_build_avcc(u8 *out, const u8 *sps, u32 sps_len, const u8 *pps, u32 pps_len)
{
    u8 *p = out;
    *p++ = 1;
    *p++ = sps_len >= 4 ? sps[1] : 66;
    *p++ = sps_len >= 4 ? sps[2] : 0;
    *p++ = sps_len >= 4 ? sps[3] : 30;
    *p++ = 0xFF;
    *p++ = 0xE1;
    *p++ = (u8)(sps_len >> 8);
    *p++ = (u8)(sps_len & 0xFF);
    memcpy(p, sps, sps_len);
    p += sps_len;
    *p++ = 1;
    *p++ = (u8)(pps_len >> 8);
    *p++ = (u8)(pps_len & 0xFF);
    memcpy(p, pps, pps_len);
    p += pps_len;
    return (u32)(p - out);
}

/* 写一帧: 把 Annex-B 转成 AVCC 后写入 mdat。
 * ts_ms: 该帧到达时间(jiffies_msec), 用真实时间生成 PTS, 保证时长/帧率正确。
 * 返回 0=已写入, -1=未写入(首帧还没拿到 SPS/PPS, 或转换/写文件失败)。 */
static int mov_rec_write(const u8 *data, u32 len, u32 ts_ms)
{
    mov_avcc_ctx_t ctx;
    u32 need, ts;
    int ret = -1;

    if (!g_uvc_mov || !data || !len) {
        return -1;
    }

    vrec_uvc_mux_lock();
    if (!g_uvc_mov) {   /* 等锁期间 stop 可能已关闭 muxer */
        goto out;
    }

    /* 输出缓冲: 每个 NAL 由 3/4 字节 start code 换成 4 字节长度前缀,
     * 3 字节 start code 时最多比输入多 1 字节/NAL, 预留 256 字节余量 */
    need = len + 256;
    if (g_uvc_mov_out_size < need) {
        u8 *out = (u8 *)libmov_realloc(g_uvc_mov_out, need);
        if (!out) {
            printf("[VREC_UVC][MOV] out buf alloc %u failed\n", (unsigned)need);
            goto out;
        }
        g_uvc_mov_out = out;
        g_uvc_mov_out_size = need;
    }

    memset(&ctx, 0, sizeof(ctx));
    ctx.out      = g_uvc_mov_out;
    ctx.out_size = g_uvc_mov_out_size;
    ctx.ts_ms    = ts_ms;
    ctx.sps      = g_uvc_mov_sps;
    ctx.pps      = g_uvc_mov_pps;

    mpeg4_h264_annexb_nalu(data, len, mov_avcc_nalu_cb, &ctx);

    if (ctx.drop) {
        /* 参考帧不连续: 整帧丢弃, 等下一个 IDR 恢复 */
        goto out;
    }
    if (ctx.overflow) {
        printf("[VREC_UVC][MOV] avcc overflow, len=%u\n", (unsigned)len);
        goto out;
    }
    if (ctx.out_len == 0) {
        goto out;    /* 本帧没有 VCL NAL */
    }

    /* lazy init: 首帧必须带 SPS/PPS 才能建 avcC; 没有就丢弃, 等下一帧 */
    if (g_uvc_mov_avcc_len == 0) {
        if (ctx.sps_len == 0 || ctx.pps_len == 0) {
            goto out;
        }
        g_uvc_mov_avcc_len = mov_build_avcc(g_uvc_mov_avcc,
                                            g_uvc_mov_sps, ctx.sps_len,
                                            g_uvc_mov_pps, ctx.pps_len);
        if (mp4_muxer_add_video(g_uvc_mov, MP4_MUXER_OBJECT_H264,
                                g_uvc_rec_w, g_uvc_rec_h,
                                g_uvc_mov_avcc, g_uvc_mov_avcc_len) != 0) {
            g_uvc_mov_avcc_len = 0;
            goto out;
        }
    }

    /* 真实时间戳: 以首个写入帧为 0 点, 后续帧按到达时间差生成 PTS。
     * 丢帧时时间差自然变大, 播放器会保持该帧更久; 不再按固定 20fps 合成,
     * 否则 ~30fps 的摄像头会把 20s 录像写成 30s, 播放慢放且时长不对。 */
    if (g_uvc_mov_frames == 0) {
        g_uvc_mov_base_ts = ts_ms;
        g_uvc_mov_last_ts = 0;
    }
    {
        int off_ms = jiffies_msec2offset(g_uvc_mov_base_ts, ts_ms);

        ts = (off_ms > 0) ? (u32)off_ms : 0;
    }
    if (ts <= g_uvc_mov_last_ts) {
        ts = g_uvc_mov_last_ts + 1;   /* 同一毫秒两帧/计数回绕: 保证单调递增 */
    }
    g_uvc_mov_last_ts = ts;
    /* 关键帧标志由实际 NAL 类型决定, 保证 stss 与样本内容一致 */
    if (mp4_muxer_write_video(g_uvc_mov, g_uvc_mov_out, ctx.out_len, ts, ts,
                              ctx.vcl == 1 ? MOV_AV_FLAG_KEYFRAME : 0) != 0) {
        goto out;
    }
    g_uvc_mov_frames++;
    ret = 0;
out:
    vrec_uvc_mux_unlock();
    return ret;
}

static void mov_rec_finish(void)
{
    if (!g_uvc_mov) {
        return;
    }
    FILE *fp = (FILE *)((vrec_mov_muxer_layout_t *)g_uvc_mov)->file_buffer.file;
    if (fp) {
        fget_name(fp, (u8 *)g_last_video_file, sizeof(g_last_video_file));
    }
    mp4_muxer_close(g_uvc_mov);
    g_uvc_mov = NULL;

    if (g_uvc_mov_out) {
        libmov_free(g_uvc_mov_out);
        g_uvc_mov_out = NULL;
        g_uvc_mov_out_size = 0;
    }
}

/* ---- 录像 chn(ONLINE) + VENC(JPEG) + AVI ---- */
/* 直通录像: JPEG 时只开 AVI 文件(MJPG), H264 时只开 MP4 muxer。均不解码不编码。 */
static int vrec_uvc_rec_start(const char *path, u16 w, u16 h)
{
    int ret = 0;

    /* 摄像头管线没起来(打不开/已退出)时不开文件、不起音频, 避免产出空 AVI */
    if (!g_uvc_running) {
        printf("[VREC_UVC] rec start: pipeline not ready\n");
        return -1;
    }

    g_uvc_rec_w = w;
    g_uvc_rec_h = h;

    vrec_uvc_mux_lock();
    if (g_uvc_is_h264) {
        /* 后缀已由 build_file_path 按 H264 生成 .MP4, 这里直接用 path.
         * 音频不在这里启动: 等第一帧视频写入后再起(见 pipeline 线程),
         * 否则摄像头等首个 IDR 的 1~2 秒会白录一段音频再丢掉, 导致开头无声. */
        mov_rec_init(path);
        if (!g_uvc_mov) {
            ret = -1;
        } else {
            /* 本次录像的音频统计清零; 音频流等首帧视频写入后再启动 */
            g_uvc_audio_track_added = 0;
            g_uvc_audio_delta_valid = 0;
            g_uvc_audio_last_ts = 0;
            g_uvc_audio_frames = 0;
            g_uvc_audio_drops = 0;
        }
    } else {
        int fps = (int)g_uvc_meas_fps;
        int desc_fps = uvc_host_get_fps_val();

        /* AVI 按"帧数/帧率"推算播放时长, 头里的帧率必须是摄像头真实
         * 输出帧率, 否则视频时长和实时录下的 PCM 音频对不上(标称 25
         * 实际 20 时, 20s 录像视频只有 16s, 最后几秒卡住且音画不同步)。
         * 优先用预览期间实测的帧率; 还没测够(刚进模式就开录)才退回
         * 描述符帧率, 描述符也无效再按 30。 */
        if (fps < 10 || fps > 60) {
            fps = (desc_fps >= 10 && desc_fps <= 60) ? desc_fps : 30;
        }
        printf("[VREC_UVC] AVI %ux%u fps=%d (desc=%d, meas=%u)\n",
               w, h, fps, desc_fps, (unsigned)g_uvc_meas_fps);
        g_uvc_avi = AVI_open_output_file(path);
        if (!g_uvc_avi) {
            printf("[VREC_UVC] AVI open fail: %s\n", path);
            ret = -1;
        } else {
            g_uvc_avi_fps    = (u16)fps;
            g_uvc_avi_frames = 0;
            g_uvc_avi_base_ts = 0;
            g_uvc_audio_frames = 0;
            g_uvc_audio_drops  = 0;
            AVI_set_video(g_uvc_avi, w, h, (double)fps, "MJPG");
            /* JPEG 帧随时到达, 不需要等 IDR: 建完 AVI 头就启动 PCM 音频 */
            vrec_uvc_audio_start_locked();
        }
    }
    if (ret == 0) {
        g_uvc_rec_active = 1;
        if (g_uvc_pool) {
            g_uvc_rec_frames_base = g_uvc_pool->frame_cnt;
            g_uvc_rec_drops_base  = g_uvc_pool->drop_cnt;
        }
        g_uvc_host_frames_base = g_uvc_h264_frame_cnt;
        g_uvc_host_drops_base  = g_uvc_h264_drop_cnt;
        g_uvc_host_errs_base   = g_uvc_h264_err_cnt;
    }
    vrec_uvc_mux_unlock();
    return ret;
}

static void vrec_uvc_rec_stop(void)
{
    /* 先停采集: app_video_audio_rec_stop 会把不足一个打包块的 PCM 尾巴
     * 作为短帧放入队列(见 app_video_audio_rec.c), 再排空队列写进容器,
     * 避免停录丢掉最多 500ms 音频、A/V 总时长对不上。
     * 停采集放在容器锁内执行: 与容器写串行化, 也防止 rec_stop 被重复
     * 调用时两次进入 stop 把音频硬件引用计数多减一次。 */
    vrec_uvc_mux_lock();
    vrec_uvc_audio_stop_feed();
    vrec_uvc_mux_unlock();
    vrec_uvc_audio_flush();

    g_uvc_rec_active = 0;

    /* 丢帧统计: 应用层帧池丢帧 vs UVC 传输错误丢帧, 用于定位花屏来源 */
    if (g_uvc_pool) {
        printf("[VREC_UVC] rec frames=%u drops=%u gaps=%u | host frames=%u drops=%u errs=%u | audio frames=%u drops=%u\n",
               (unsigned)(g_uvc_pool->frame_cnt - g_uvc_rec_frames_base),
               (unsigned)(g_uvc_pool->drop_cnt - g_uvc_rec_drops_base),
               (unsigned)g_uvc_h264_gap_cnt,
               (unsigned)(g_uvc_h264_frame_cnt - g_uvc_host_frames_base),
               (unsigned)(g_uvc_h264_drop_cnt - g_uvc_host_drops_base),
               (unsigned)(g_uvc_h264_err_cnt - g_uvc_host_errs_base),
               (unsigned)g_uvc_audio_frames,
               (unsigned)g_uvc_audio_drops);
    }

    /* 等 pipeline 线程当前帧写完再关容器, 防止关闭时正在写导致文件损坏 */
    vrec_uvc_mux_lock();
    if (g_uvc_is_h264) {
        /* 采集已停, 这里只释放句柄, 避免关闭 muxer 后仍有音频帧写入 */
        vrec_uvc_audio_close_locked();
        mov_rec_finish();
    } else {
        /* 采集已停, 这里只释放句柄, 避免关闭 AVI 后仍有音频帧写入 */
        vrec_uvc_audio_close_locked();
        if (g_uvc_avi) {
            FILE *fp = (FILE *)(long)g_uvc_avi->fdes;
            fget_name(fp, (u8 *)g_last_video_file, sizeof(g_last_video_file));
            AVI_close(g_uvc_avi);
            g_uvc_avi = NULL;
        }
    }
    vrec_uvc_mux_unlock();

}

/* ---- pipeline 线程 ---- */

/* H264 Annex-B 流里检测 IDR 帧 (NAL type 5) */
static int vrec_uvc_is_idr(const u8 *data, u32 len)
{
    u32 off = 0;
    while (off + 4 < len) {
        u8 sl;
        if (data[off] == 0 && data[off + 1] == 0 && data[off + 2] == 0 && data[off + 3] == 1) {
            sl = 4;
        } else if (data[off] == 0 && data[off + 1] == 0 && data[off + 2] == 1) {
            sl = 3;
        } else {
            off++;
            continue;
        }
        if ((data[off + sl] & 0x1f) == 5) {
            return 1;
        }
        off += sl + 1;
    }
    return 0;
}

static void vrec_uvc_pipeline_thread(void *arg)
{
    vrec_uvc_buf_pool_t *pool = NULL;
    mpi_video_frame_info_t yuv = {0};
    u8  *raw = NULL;
    u32 raw_len = 0;
    u32 raw_ts = 0;
    u8  preview_ok = 0;
    int ret;

    (void)arg;

    ret = vrec_uvc_buf_pool_init(&pool);
    if (ret) {
        printf("[VREC_UVC] buf pool init failed\n");
        goto out;
    }

    if (!g_uvc_is_h264) {
        /* 预览 = VDEC 解码 + VPSS 显示, 只是辅助功能: 板级没注册 fb5
         * (如 TCFG_UI_ENABLE=0)或显示资源不足时创建失败, 不能拖垮录像。
         * MJPEG 录像直接写摄像头原始 JPEG, 不依赖解码/显示通路。 */
        if (vrec_uvc_vdec_create(&g_uvc_vdec)) {
            printf("[VREC_UVC] vdec create failed, preview disabled\n");
        } else if (vrec_uvc_vpss_create(&g_uvc_vpss, g_uvc_width, g_uvc_height,
                                        g_rec_disp_attr.width, g_rec_disp_attr.height)) {
            printf("[VREC_UVC] display unavailable, preview disabled (record only)\n");
            vrec_uvc_vpss_destroy(&g_uvc_vpss);   /* 回收部分创建的资源 */
        } else {
            preview_ok = 1;
        }
    }

    g_uvc_meas_fps = 0;
    g_uvc_meas_cnt = 0;
    g_uvc_meas_ts  = 0;

    g_uvc_running = 1;

    while (!g_uvc_exit) {
        /* 音频帧通常比视频帧短(64ms vs 33ms), 每轮先排空, 避免 lbuf 积压 */
        vrec_uvc_audio_flush();
        /* 预览期间也持续统计实际帧率, 开录时给 AVI 头用 */
        vrec_uvc_update_meas_fps();

        if (vrec_uvc_buf_pool_get(pool, &raw, &raw_len, NULL, &raw_ts, 500)) {
            os_time_dly(1);
            continue;
        }

        if (g_uvc_is_h264) {
            /* H264 直通: 等 IDR 后写 MP4 (同 mpi_video_net.c) */
            if (g_uvc_rec_active && g_uvc_h264_wait_idr == 0) {
                g_uvc_h264_wait_idr = 1;
            }
            if (!g_uvc_rec_active) {
                g_uvc_h264_wait_idr = 0;
            }

            if (g_uvc_rec_active && g_uvc_h264_wait_idr == 1) {
                /* 首帧必须是带 SPS/PPS 的 IDR, 写成功后才进入 writing 状态 */
                if (vrec_uvc_is_idr(raw, raw_len) && mov_rec_write(raw, raw_len, raw_ts) == 0) {
                    g_uvc_h264_wait_idr = 2;
                    /* 视频真正开始后(容器已建且首帧已写入)再启动音频,
                     * 音视频从同一时间点起步, 避免开头 1~2 秒无声 */
                    vrec_uvc_mux_lock();
                    if (g_uvc_rec_active) {
                        vrec_uvc_audio_start_locked();
                    }
                    vrec_uvc_mux_unlock();
                }
            } else if (g_uvc_rec_active && g_uvc_h264_wait_idr == 2) {
                mov_rec_write(raw, raw_len, raw_ts);
            }
        } else {
            /* JPEG: 预览(有显示时) + 直通 MJPG AVI */
            if (preview_ok &&
                vrec_uvc_vdec_decode(&g_uvc_vdec, raw, raw_len, &yuv,
                                     VREC_UVC_VDEC_TIMEOUT_MS) == 0) {
                mpi_vpss_send_frame(g_uvc_vpss.grp, &yuv, VREC_UVC_VPSS_TIMEOUT_MS);
                mpi_vdec_release_frame(g_uvc_vdec.chn, &yuv);
            }
            if (g_uvc_rec_active && g_uvc_avi && raw_len > 0) {
                vrec_uvc_mux_lock();
                if (g_uvc_rec_active && g_uvc_avi) {
                    if (g_uvc_avi_frames == 0) {
                        /* 首帧到达时间作为补帧计时的墙钟基准 */
                        g_uvc_avi_base_ts = raw_ts;
                    } else {
                        vrec_uvc_avi_dup_to_clock_locked(raw_ts);
                    }
                    if (AVI_write_frame(g_uvc_avi, (const char *)raw, (long)raw_len, 1) == 0) {
                        g_uvc_avi_frames++;
                    }
                }
                vrec_uvc_mux_unlock();
            }
        }

        vrec_uvc_buf_pool_unlock(pool, raw);
    }


    if (g_uvc_rec_active) {
        vrec_uvc_rec_stop();
    }
    if (!g_uvc_is_h264) {
        vrec_uvc_vpss_destroy(&g_uvc_vpss);
        vrec_uvc_vdec_destroy(&g_uvc_vdec);
    }
out_pool:
    vrec_uvc_buf_pool_deinit(pool);
out:
    g_uvc_running = 0;
    g_uvc_pipeline_pid = 0;
}

/* ---- 打开 / 关闭 ---- */

#if VREC_UVC_TARGET_W && VREC_UVC_TARGET_H
/* 打印摄像头当前格式支持的分辨率表, 并检查是否精确支持指定尺寸.
 * 注意 uvc_host_select_frame() 找不到精确尺寸时会回退到最大帧但返回成功,
 * 所以必须先用这张表确认, 否则会出现"日志写 720p、实际还是 1080p"。 */
static int vrec_uvc_reso_exact_match(u16 width, u16 height)
{
    int count = uvc_host_get_reso_count();
    int found = 0;
    int i;

    printf("[VREC_UVC] reso table(%d):", count);
    for (i = 0; i < count; i++) {
        u16 rw = 0, rh = 0;

        if (uvc_host_get_reso_by_index(i, &rw, &rh) != 0) {
            continue;
        }
        printf(" %ux%u", rw, rh);
        if (rw == width && rh == height) {
            found = 1;
        }
    }
    printf("\n");
    return found;
}
#endif

static int vrec_uvc_open(void)
{
    int rw = 640, rh = 480;

    g_uvc_is_h264 = uvc_host_is_h264_format() ? 1 : 0;
    uvc_host_get_cur_resolution(&rw, &rh);
    if (rw > 0 && rh > 0) {
        g_uvc_width = (u16)rw;
        g_uvc_height = (u16)rh;
    }
#if VREC_UVC_TARGET_W && VREC_UVC_TARGET_H
    /* 调试: 强制指定录像分辨率, 用于花屏/丢帧对比测试 */
    if (vrec_uvc_reso_exact_match(VREC_UVC_TARGET_W, VREC_UVC_TARGET_H)) {
        if (uvc_host_select_frame(VREC_UVC_TARGET_W, VREC_UVC_TARGET_H) == 0) {
            g_uvc_width  = VREC_UVC_TARGET_W;
            g_uvc_height = VREC_UVC_TARGET_H;
        }
    } else {
        printf("[VREC_UVC] %dx%d not supported, keep %ux%u\n",
               VREC_UVC_TARGET_W, VREC_UVC_TARGET_H, g_uvc_width, g_uvc_height);
    }
#endif
    printf("[VREC_UVC] fmt=%s %ux%u uvc_fps=%d\n", g_uvc_is_h264 ? "H264" : "MJPEG",
           g_uvc_width, g_uvc_height, uvc_host_get_fps_val());

    /* H264 单帧累积缓冲必须在起流前(任务上下文)分配, 避免 USB ISO ISR 里
     * malloc 大块内存; 无 PSRAM 的板子按 128KB SRAM 版本分配。 */
    if (g_uvc_is_h264) {
        uvc_h264_accum_prealloc();
    }

    if (!g_uvc_mux_mutex_ready) {
        os_mutex_create(&g_uvc_mux_mutex);
        g_uvc_mux_mutex_ready = 1;
    }

    g_uvc_exit = 0;
    if (thread_fork("vrec_uvc_pipe", 20, 8192, 20,
                    &g_uvc_pipeline_pid, vrec_uvc_pipeline_thread, NULL)) {
        printf("[VREC_UVC] pipeline fork fail\n");
        return -1;
    }

    uvc_host_set_target_reso(g_uvc_width, g_uvc_height);
    uvc_host_start_camera();

    {
        int wait = 0;
        while (!g_uvc_running && wait++ < 500) {
            os_time_dly(1);
        }
    }
    if (!g_uvc_running) {
        printf("[VREC_UVC] pipeline not ready\n");
        return -1;
    }

    return 0;
}

static void vrec_uvc_close(void)
{
    g_uvc_exit = 1;
    if (g_uvc_pipeline_pid) {
        thread_kill(&g_uvc_pipeline_pid, KILL_WAIT);
        g_uvc_pipeline_pid = 0;
    }
    g_uvc_running = 0;
    g_uvc_rec_active = 0;

    if (g_uvc_mux_mutex_ready) {
        os_mutex_del(&g_uvc_mux_mutex, OS_DEL_ALWAYS);
        g_uvc_mux_mutex_ready = 0;
    }
}

#endif /* TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE */

/*==============================================================================
 * 模式入口/退出
 *==============================================================================
 */
static int video_rec_mode_init(int param)
{
    putchar('6');

    video_rec_check_rtc();

    memset(&g_rec_ctx, 0, sizeof(g_rec_ctx));
    g_rec_zoom_tenths = 10;   /* 进入录像: 数字变焦复位 1.0x(与 photo_init 一致, 防上次残留) */
#if VREC_LOCAL_CAMERA_ENABLE
    /* 变焦锁在 worker 创建前、单线程上下文里建好, 避免首次并发懒创建 */
    vrec_chn_mutex_init();
#endif
#if (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
    /* H264 检测提前到 UI init 之前: H264 不显示预览, 不创建 fb5 视频显示对象 */
    g_uvc_is_h264 = uvc_host_is_h264_format() ? 1 : 0;
#endif
    int show_video = 1;
#if (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
    show_video = g_uvc_is_h264 ? 0 : 1;
#endif
    video_rec_ui_init(g_rec_disp_attr.width, g_rec_disp_attr.height, show_video);
    {
#if TCFG_WATCH_ALBUM_ENABLE
        /* 与 custom 的 MPI 分段参数一致，避免应用计时与底层切段不匹配。 */
        g_rec_ctx.loop_time_sec = VREC_DEFAULT_CYC_SEC;
#else
        u8 recyle = kid_settings_get_rec_recyle_sec();  /* 菜单循环录像秒 30/60/90 */
        g_rec_ctx.loop_time_sec = recyle ? recyle : LOOP_TIME_DEFAULT;  /* 0退化默认60秒 */
#endif
    }
    g_cyc_file_count = 0;

    /* 打开后摄并启动 LCD 预览; 后摄未接时保持黑屏, 切换键可换到另一路 */
#if VREC_LOCAL_CAMERA_ENABLE
    if (!g_camera_handle) {
        if (app_camera_open(0, VREC_CAMERA_SENSOR_NAME, &g_camera_handle) != APP_CAMERA_OK) {
            log_error("[VREC] camera open failed (no back camera)\n");
            g_camera_handle = NULL;
#ifndef CONFIG_BOARD_AC5617A_DEMO
            video_rec_ui_show_alert(1);
            return -1;
#endif
        }
    }
    if (g_camera_handle && !g_camera_started) {
        if (app_camera_display_start(g_camera_handle, &g_rec_disp_attr) != APP_CAMERA_OK) {
            log_error("[VREC] display_start failed\n");
            app_camera_close(&g_camera_handle);
            g_camera_handle = NULL;
#ifndef CONFIG_BOARD_AC5617A_DEMO
            video_rec_ui_show_alert(2);
            return -1;
#endif
        } else {
            g_camera_started = 1;
        }
    }
    if (g_camera_started) {
        app_camera_set_last_video_file_buffer(g_camera_handle, g_last_video_file);
    } else {
        log_info("[VREC] no back camera, black preview\n");
    }
#elif (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
    if (vrec_uvc_open() != 0) {
        log_error("[VREC] uvc open failed\n");
        video_rec_ui_show_alert(1);
    }
#endif

    app_send_message(APP_MSG_ENTER_MODE, APP_MODE_VIDEO_REC);

    return 0;
}

void video_rec_mode_exit(void)
{
    video_rec_zoom_repeat_stop();   /* 退出模式: 停变焦步进 timer, 防残留回调 */
    g_rec_zoom_tenths = 10;   /* 退出录像: 变焦状态复位 1.0x */
    g_rec_capture_mode = VIDEO_REC_CAP_NORMAL;
    g_sd_auto_start_pending = 0;  /* 退出模式: 清 pending 防退出后 DONE 误触开录 */
    /* 先停录再拆 UI: stop 会触发 state->IDLE 的 UI 回调, 必须在 UI 仍存活时执行 */
    if (g_rec_ctx.recording || g_rec_ctx.paused) {
        video_rec_stop();
    }
    video_rec_ui_deinit();

    /* 关闭摄像头预览 */
#if VREC_LOCAL_CAMERA_ENABLE
    if (g_camera_handle) {
        app_camera_display_stop(g_camera_handle);
        app_camera_close(&g_camera_handle);
        g_camera_started = 0;
    }
#elif (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)
    vrec_uvc_close();
#endif

    app_send_message(APP_MSG_EXIT_MODE, APP_MODE_VIDEO_REC);
}

/* 进入页面前预启动摄像头: 只 open+display_start(写 fb5), 不建 LVGL 视频对象;
 * 页面 LOAD 后 video_rec_init 跳过摄像头启动, 只建 fb5 对象, 首帧即有数据 */
int video_rec_camera_prestart(void)
{
#if VREC_LOCAL_CAMERA_ENABLE
    if (g_camera_started) {
        return 0;
    }
    if (!g_camera_handle) {
        if (app_camera_open(0, VREC_CAMERA_SENSOR_NAME, &g_camera_handle) != APP_CAMERA_OK) {
            return -1;
        }
    }
    if (app_camera_display_start(g_camera_handle, &g_rec_disp_attr) != APP_CAMERA_OK) {
        app_camera_close(&g_camera_handle);
        return -1;
    }
    g_camera_started = 1;
#endif
    return 0;
}
/*==============================================================================
 * 模式入口函数
 *==============================================================================
 */
extern void app_playback_demux_frame_queue_pool_release(void);

struct app_mode *app_enter_video_rec_mode(int arg)
{
    int msg[16];
    struct app_mode *next_mode;
    enum video_rec_state prev_state = VIDEO_STATE_IDLE, curr_state;

    /* 进录像(内存吃紧模式)前释放回放遗留的全库名字缓存(87.8KB): 该缓存跨"多宫格↔全屏"
     * 保持是为了避免每次进回放重建(实测重建 2.3s, 是 FS 缓存冷填充 365 扇区所致),
     * 但不能带进录像/拍照这类吃内存的模式。 */
    flm_names_cache_release();
    app_playback_demux_frame_queue_pool_release();

    {
        u8 _mode = APP_MODE_VIDEO_REC;
        syscfg_write(VM_ID_MODE_MEMORY, &_mode, sizeof(_mode));
    }

    if (video_rec_mode_init(arg) != 0) {
        log_error("app_enter_video_rec_mode: init failed, back to idle\n");
        video_rec_mode_exit();
        app_task_switch_to(APP_MODE_IDLE, 0);
        return NULL;
    }

    while (1) {
        if (!app_get_message(msg, ARRAY_SIZE(msg), video_rec_mode_key_table)) {
            os_time_dly(1);
            /* 状态变化 -> UI 通知 (兜底刷新, 处理后台线程改变 recording 位) */
            curr_state = video_rec_get_state();
            if (curr_state != prev_state) {
                video_rec_ui_on_state_change(prev_state, curr_state);
                prev_state = curr_state;
            }
            /* SD IN 自动开录超时兜底: 重建异常挂死也不能永不开录 */
            if (g_sd_auto_start_pending &&
                (u32)(sys_timer_get_ms() - g_sd_auto_start_pending_ms) >= VIDEO_REC_SD_AUTO_START_TIMEOUT_MS) {
                log_error("[VREC] SD IN -> rebuild wait timeout(5s), auto start anyway\n");
                video_rec_sd_auto_start_flush();
            }
            continue;
        }
        next_mode = app_mode_switch_handler(msg);
        if (next_mode) {
            break;
        }

        switch (msg[0]) {
        case MSG_FROM_APP:
            video_rec_app_msg_handler(msg + 1);
            video_app_msg_handler(msg + 1);
            break;
        case MSG_FROM_DEVICE: {
            /* MSG_FROM_DEVICE: 0xF3=MODE_SWITCH 直接处理, 其他(SD/USB)走 app_default_msg_handler */
            u16 dev_evt = (u16)msg[1];
            if (dev_evt == 0xF3) {
                if (g_rec_ctx.recording || g_rec_ctx.paused) {
                    video_rec_stop();
                }
                app_task_switch_to(APP_MODE_PHOTO, 0);
            }
            break;
        }
        }

        app_default_msg_handler(msg);
    }

    /* 退出前通知 UI 进入 IDLE */
    video_rec_ui_on_state_change(video_rec_get_state(), VIDEO_STATE_IDLE);
    video_rec_mode_exit();

    return next_mode;
}


/*==============================================================================
 * 兼容性别名
 *==============================================================================
 */
int video_rec_init(int param)
{
    return video_rec_mode_init(param);
}

void video_rec_exit(void)
{
    video_rec_mode_exit();
}

/*==============================================================================
 * 模式try_enter/try_exit
 *==============================================================================
 */
static int video_rec_mode_try_enter(int arg)
{
    return 0;
}

static int video_rec_mode_try_exit(void)
{
    return 0;
}

static const struct app_mode_ops video_rec_mode_ops = {
    .try_enter  = video_rec_mode_try_enter,
    .try_exit   = video_rec_mode_try_exit,
};

REGISTER_APP_MODE(video_rec_mode) = {
    .name   = APP_MODE_VIDEO_REC,
    .index = APP_MODE_VIDEO_REC_INDEX,
    .ops    = &video_rec_mode_ops,
};

#endif /* #if TCFG_APP_VIDEO_REC_EN */

