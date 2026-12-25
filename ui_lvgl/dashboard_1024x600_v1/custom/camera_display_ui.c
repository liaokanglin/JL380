/**
 * @file camera_display_ui.c
 * @brief 摄像头推屏到LVGL的实现
 *
 * 参考 mpi_camera_demo.c 和 video_rec_ui.c，提供:
 * - camera_display_ui_init():  初始化摄像头推屏, LVGL线程安全
 * - camera_display_ui_deinit(): 卸载摄像头推屏, 释放所有资源
 *
 * 数据流: UVC摄像头 -> VDEC --\
 *           XS9950 -> VI ------> VPSS -> VO -> fb5 -> LVGL视频控件 -> JSTC合成 -> LCD
 *         优先 USB UVC 摄像头, 无则回退本地 DVP sensor
 */
#if !LV_USE_GUIBUILDER_SIMULATOR
#include "app_config.h"
#include "camera_display_ui.h"
#include "system/includes.h"
#include "fs/fs.h"

#if defined CONFIG_CPU_BR33 && defined CONFIG_LVGL_UI_ENABLE && CONFIG_LVGL_UI_ENABLE
#include "lvgl.h"
#include "lvgl_video_init.h"
#endif
#include "app_camera_mpi.h"

/* ---- 默认配置 ---- */
#define CAM_DISP_SENSOR    "XS9950"
#define CAM_DISP_FB_NAME   "fb5"
#define CAM_DISP_FB_NUM    2

/*
 * UVC 通路验证自测: 进入视频页后自动拍照 + 录像各一次, 不需要按键。
 * 验证完成后置 0; 正式控制逻辑由应用层通过 camera_display_ui_get_handle()
 * 调用 app_camera_take_photo()/app_camera_rec_start() 实现。
 * 改 UVC_SELFTEST_W/H 即可在 VGA(640x480) 与 720p(1280x720) 之间切换,
 * 每次只验证一种采集分辨率, 改完重新编译烧录。
 * MJPEG 摄像头产物为 .JPG/.AVI, H264 摄像头自动换成 .H26/.MP4。
 */
#define CAM_DISP_UVC_SELFTEST                0
/* 本次测试摄像头只协商到 VGA/MJPEG(见 [USB][UVC] MJPEG selected 640x480),
 * 自测请求也改成 640x480, 避免 set_uvc_resolution 因不支持 720p 而失败。 */
#define CAM_DISP_UVC_SELFTEST_W              640
#define CAM_DISP_UVC_SELFTEST_H              480
#define CAM_DISP_UVC_SELFTEST_FPS            30   /* 0 = 摄像头默认帧率 */
#define CAM_DISP_UVC_SELFTEST_DELAY_SEC      3    /* 等预览稳定 */
#define CAM_DISP_UVC_SELFTEST_REC_SEC        10   /* 录像时长 */
#define CAM_DISP_UVC_TEST_BASE               "storage/sd1/C/"
#define CAM_DISP_UVC_TEST_DIR                "storage/sd1/C/video/"
#define CAM_DISP_UVC_TEST_WAIT_CNT           500  /* 卸载时等待自测线程退出, 单位tick */

/* ---- 静态状态 ---- */
static app_camera_handle_t g_cam_handle      = NULL;
static int                 g_cam_active       = 0;
static int                 g_cam_using_uvc    = 0;

static int g_cam_w = 0;
static int g_cam_h = 0;
static int g_cam_x = 0;
static int g_cam_y = 0;

static void *g_cam_video_handle = NULL;

#if CAM_DISP_UVC_SELFTEST
static int          g_cam_uvc_width  = 0;
static int          g_cam_uvc_height = 0;
static volatile int g_cam_test_running = 0;
static volatile int g_cam_test_abort   = 0;
static int          g_cam_test_pid     = 0;
#endif

/* ---- 摄像头事件回调 ---- */
static void _cam_event_handler(void *priv, int argc, int *argv)
{
    (void)priv;
    if (argv == NULL || argc <= 0) {
        return;
    }
    switch (argv[0]) {
    case APP_CAMERA_EVENT_REC_STARTED:
        printf("[CAM_DISP] rec started\n");
        break;
    case APP_CAMERA_EVENT_REC_STOPPED:
        printf("[CAM_DISP] rec stopped\n");
        break;
    case APP_CAMERA_EVENT_REC_CYC_FILE:
        /* argv[1] 为 1-based 段号。MPI 在切段处等应用交下一段路径,
         * 超时(3s)会报 REC_ERROR 并停录, 所以这里必须应答。
         * 路径落在自测目录, 正式 UI 接管后应换成自己的命名规则。 */
        if (argc > 1) {
            char next_path[APP_CAMERA_REC_PATH_MAX];
            int seg = argv[1];

            snprintf(next_path, sizeof(next_path), "%sUVC_SEG_%02d.%s",
                     CAM_DISP_UVC_TEST_DIR, seg & 0xff,
                     app_camera_uvc_is_h264() ? "MP4" : "AVI");
            printf("[CAM_DISP] rec cycle %d, next path %s\n", seg, next_path);
            app_camera_rec_set_path(g_cam_handle, next_path);
        }
        break;
    case APP_CAMERA_EVENT_REC_ERROR:
        printf("[CAM_DISP] rec error\n");
        break;
    default:
        break;
    }
}

#if CAM_DISP_UVC_SELFTEST
static int cam_disp_selftest_prepare_dir(void)
{
    struct vfscan *fs;

    fs = fscan(CAM_DISP_UVC_TEST_DIR, "-tALL -sn", 1);
    if (fs != NULL) {
        fscan_release(fs);
        return 0;
    }

    printf("[CAM_TEST] create dir %s\n", CAM_DISP_UVC_TEST_DIR);
    /* 前导 '/' 不可省: FAT 层只在 path[0]=='/' 时把目录对象重置到分区根 */
    if (fmk_dir(CAM_DISP_UVC_TEST_BASE, "/video", 0) != 0) {
        return -1;
    }

    fs = fscan(CAM_DISP_UVC_TEST_DIR, "-tALL -sn", 1);
    if (fs == NULL) {
        return -1;
    }
    fscan_release(fs);
    return 0;
}

/* 分段等待, 便于页面卸载时尽快退出; 返回 -1 表示被要求中止。
 *
 * 必须服务本任务的 taskq: app_camera_rec_start() 启动的 video_voice 音频管线
 * 把 jlstream 流事件回调投递到【调用本线程】的任务队列, 本任务若不排空,
 * 投递失败(OS_TASK_NOT_EXIST)、音频源帧无人消费, 在 iport 堆积
 * (log 里的 "source node have too much frame")直到吃光物理池,
 * 触发 PMALLOC 风暴 + 看门狗复位。
 *
 * 但不能用 os_taskq_pend_timeout 做"睡眠": 实测录像期间队列长期非空,
 * 它处理完一个回调立刻取下一个、长时间不返回, 循环体里的墙钟判断根本
 * 轮不到执行, 于是 10 秒截止永远到不了(实测一路录到 5 分钟, 靠切页面
 * 才停)。改为【非阻塞排空 + 固定 10ms 睡眠】: 每轮都回到顶部检查墙钟,
 * 同时把 taskq 里的回调都执行掉。 */
static int cam_disp_selftest_wait(int seconds)
{
    int msg[8];
    u32 start = sys_timer_get_ms();
    u32 deadline = start + (u32)seconds * 1000u;

    while ((s32)(sys_timer_get_ms() - deadline) < 0) {
        if (g_cam_test_abort) {
            return -1;
        }
        /* 非阻塞排空: OS_TASKQ 表示还有积压就继续取, 取空后睡 10ms 放 CPU */
        while (os_taskq_accept(ARRAY_SIZE(msg), msg) == OS_TASKQ) {
        }
        os_time_dly(1);
    }
    return 0;
}

static void cam_disp_uvc_selftest_thread(void *arg)
{
    app_camera_handle_t handle = (app_camera_handle_t)arg;
    app_camera_photo_attr_t photo_attr = {0};
    app_camera_rec_attr_t rec_attr = {0};
    app_camera_ret_t ret;
    int is_h264 = app_camera_uvc_is_h264();
    int w = g_cam_uvc_width;
    int h = g_cam_uvc_height;

    printf("[CAM_TEST] start, uvc %dx%d %s\n", w, h, is_h264 ? "h264" : "mjpeg");

    if (cam_disp_selftest_wait(CAM_DISP_UVC_SELFTEST_DELAY_SEC) != 0 ||
        !g_cam_active || handle != g_cam_handle) {
        goto out;
    }
    if (cam_disp_selftest_prepare_dir() != 0) {
        printf("[CAM_TEST] prepare %s failed, check SD card\n", CAM_DISP_UVC_TEST_DIR);
        goto out;
    }

    /* ---- 1. 拍照 (同步接口, 本函数已运行在工作线程) ---- */
    photo_attr.width = (uint16_t)w;
    photo_attr.height = (uint16_t)h;
    photo_attr.quality = 80;
    photo_attr.stream_buf_size = 500 * 1024;
    /* H264 拍照存原始 IDR 关键帧 (.H26), 录像存 MP4 直通; MJPEG 仍是 JPG/AVI */
    snprintf(photo_attr.path, sizeof(photo_attr.path), "%sUVC_%dx%d.%s",
             CAM_DISP_UVC_TEST_DIR, w, h, is_h264 ? "H26" : "JPG");

    ret = app_camera_take_photo(handle, &photo_attr);
    printf("[CAM_TEST] photo %s ret=%d\n", photo_attr.path, ret);

    if (g_cam_test_abort) {
        goto out;
    }

    /* ---- 2. 录像 ---- */
    rec_attr.width = (uint16_t)w;
    rec_attr.height = (uint16_t)h;
    rec_attr.fps = 30;
    rec_attr.quality = 80;
    rec_attr.abr_kbps = 6000;
    rec_attr.stream_buf_size = 300 * 1024;
    /* UVC MJPEG 直通也支持音轨和分段(与 DVP 对齐); H264 的 MP4 仍是
     * 强制无音频、不分段, MPI 内部会忽略这两个字段。 */
    rec_attr.audio_enable = 1;
    rec_attr.audio_codec_type = APP_CAMERA_AUDIO_CODEC_PCM;
    rec_attr.audio_sample_rate = 16000;
    rec_attr.audio_frame_interval_ms = 500;
    rec_attr.audio_buf_size = 32 * 1024;
    rec_attr.cyc_sec = 5;    /* 自测窗口 10s, 可看到一次切段 */
    snprintf(rec_attr.path, sizeof(rec_attr.path), "%sUVC_%dx%d.%s",
             CAM_DISP_UVC_TEST_DIR, w, h, is_h264 ? "MP4" : "AVI");

    ret = app_camera_rec_start(handle, &rec_attr);
    printf("[CAM_TEST] rec start %s ret=%d\n", rec_attr.path, ret);
    if (ret == APP_CAMERA_OK) {
        u32 rec_ms = sys_timer_get_ms();

        (void)cam_disp_selftest_wait(CAM_DISP_UVC_SELFTEST_REC_SEC);
        printf("[CAM_TEST] rec waited %ums, stopping\n",
               (unsigned)(sys_timer_get_ms() - rec_ms));
        ret = app_camera_rec_stop(handle);
        printf("[CAM_TEST] rec stop ret=%d\n", ret);
        if (!is_h264) {
            /* 最后一段是切段后的路径, 与首段文件名不同, 这里只提示 */
            printf("[CAM_TEST] last segment: %sUVC_SEG_*.%s\n",
                   CAM_DISP_UVC_TEST_DIR, "AVI");
        }
    }

out:
    printf("[CAM_TEST] done\n");
    g_cam_test_running = 0;
}
#endif /* CAM_DISP_UVC_SELFTEST */

/* ============ 公开接口 ============ */

int camera_display_ui_init_ex(int width, int height, int x, int y,
                              int uvc_w, int uvc_h)
{
    app_camera_ret_t ret;
    int using_uvc = 0;

    /* 入口确认自测配置已编进来: 没看到这行就是固件不对或根本没进视频页。 */
    printf("[CAM_DISP] init_ex enter: scr %dx%d, selftest=%d, uvc_online=%d, req %dx%d\n",
           width, height, CAM_DISP_UVC_SELFTEST, app_camera_uvc_is_online(),
           uvc_w, uvc_h);

    if (g_cam_active) {
        printf("[CAM_DISP] already active, skip\n");
        return 0;
    }

    /* ---- 1. 打开摄像头: 优先 USB UVC 摄像头, 无则回退本地 DVP sensor ---- */
    if (app_camera_uvc_is_online()) {
        ret = app_camera_open_uvc(&g_cam_handle);
        using_uvc = 1;
    } else {
        ret = app_camera_open(0, CAM_DISP_SENSOR, &g_cam_handle);
    }
    if (ret != APP_CAMERA_OK) {
        printf("[CAM_DISP] open camera failed, ret=%d\n", ret);
        return -3;
    }

    /* ---- 1.5 UVC 采集分辨率: 必须在本函数内、源打开(display_start)之前设定 ----
     * 源一旦打开就无法再改, 所以分辨率只能随 init 传入。源打开时按最接近的
     * UVC 帧格式协商, 不支持精确分辨率时由驱动自动降级。 */
    if (using_uvc && uvc_w > 0 && uvc_h > 0) {
        ret = app_camera_set_uvc_resolution(g_cam_handle,
                                            (uint16_t)uvc_w, (uint16_t)uvc_h);
        if (ret != APP_CAMERA_OK) {
            printf("[CAM_DISP] set uvc resolution %dx%d failed, ret=%d\n",
                   uvc_w, uvc_h, ret);
            app_camera_close(&g_cam_handle);
            g_cam_handle = NULL;
            return -5;
        }
        printf("[CAM_DISP] set uvc resolution %dx%d ok\n", uvc_w, uvc_h);
#if CAM_DISP_UVC_SELFTEST && CAM_DISP_UVC_SELFTEST_FPS
        ret = app_camera_set_uvc_fps(g_cam_handle, CAM_DISP_UVC_SELFTEST_FPS);
        if (ret != APP_CAMERA_OK) {
            printf("[CAM_TEST] set uvc fps %d failed, ret=%d\n",
                   CAM_DISP_UVC_SELFTEST_FPS, ret);
        }
#endif
    }

#if CAM_DISP_UVC_SELFTEST
    g_cam_uvc_width  = using_uvc ? uvc_w : 0;
    g_cam_uvc_height = using_uvc ? uvc_h : 0;
#endif

    app_camera_register_event_handler(g_cam_handle,
                                      g_cam_handle,
                                      _cam_event_handler);

    g_cam_w = width;
    g_cam_h = height;
    g_cam_x = x;
    g_cam_y = y;

    /* ---- 2. 启动摄像头推屏 (VI -> VPSS -> VO -> fb5) ----
     * 必须先建好 fb5 缓冲区, 后续 LVGL 视频控件才能读到有效帧 */
    app_camera_display_attr_t disp_attr = {
        .fb_name = CAM_DISP_FB_NAME,
        .fb_num  = CAM_DISP_FB_NUM,
        .width   = (uint16_t)g_cam_w,
        .height  = (uint16_t)g_cam_h,
        .left    = (uint16_t)g_cam_x,
        .top     = (uint16_t)g_cam_y,
    };
    ret = app_camera_display_start(g_cam_handle, &disp_attr);
    if (ret != APP_CAMERA_OK) {
        printf("[CAM_DISP] display start failed, ret=%d\n", ret);
        app_camera_close(&g_cam_handle);
        g_cam_handle = NULL;
        return -4;
    }

    /* ---- 3. 创建 LVGL 视频控件 (读 fb5 上屏) ----
     * 必须在 app_camera_display_start 之后创建, 否则 fb5 尚无 buffer 读不到帧 */
    g_cam_video_handle = lvgl_video_init(g_cam_w, g_cam_h, g_cam_x, g_cam_y, CAM_DISP_FB_NAME);

    g_cam_active = 1;
    g_cam_using_uvc = using_uvc;
    printf("[CAM_DISP] init ok: %dx%d at (%d,%d), src=%s\n", g_cam_w, g_cam_h,
           g_cam_x, g_cam_y, using_uvc ? "UVC" : "DVP");
    os_time_dly(8); //加延时是为了防止摄像头未出数据LVGL就渲染第一帧导致黑屏(25fps x 2)

#if CAM_DISP_UVC_SELFTEST
    if (using_uvc && g_cam_uvc_width > 0 && g_cam_uvc_height > 0) {
        g_cam_test_abort = 0;
        g_cam_test_running = 1;
        /*
         * 1024 words = 4KB: 线程栈来自 BR33 一块很小的 vmalloc 物理页池
         * (feed/vpss 已各占一份), 8KB 栈再加上录像线程会拿不到连续页,
         * heap_mmu end_page 直接 assert(实测录像启动即死机)。本线程只调
         * 公开的拍照/录像接口并同步等待, 4KB 够用。
         * q_size 必须 >0: video_voice 音频管线把回调投递到本任务,
         * 无 taskq 会导致投递失败、音频帧堆积吃光物理池(见 wait 函数注释)。
         */
        if (thread_fork("cam_disp_test", 20, 1024, 64,
                        &g_cam_test_pid, cam_disp_uvc_selftest_thread,
                        g_cam_handle) != 0) {
            g_cam_test_running = 0;
            printf("[CAM_TEST] fork test thread failed\n");
        } else {
            printf("[CAM_TEST] fork test thread ok, %dx%d\n",
                   g_cam_uvc_width, g_cam_uvc_height);
        }
    } else {
        printf("[CAM_TEST] skip: uvc=%d, %dx%d\n", using_uvc,
               g_cam_uvc_width, g_cam_uvc_height);
    }
#endif
    return 0;
}

int camera_display_ui_init(int width, int height, int x, int y)
{
#if CAM_DISP_UVC_SELFTEST
    return camera_display_ui_init_ex(width, height, x, y,
                                     CAM_DISP_UVC_SELFTEST_W,
                                     CAM_DISP_UVC_SELFTEST_H);
#else
    return camera_display_ui_init_ex(width, height, x, y, 0, 0);
#endif
}

void camera_display_ui_deinit(void)
{
    if (!g_cam_active) {
        return;
    }

#if CAM_DISP_UVC_SELFTEST
    /* 自测线程持有 handle 并可能正在调用 rec_stop, 先让它退出再释放句柄 */
    if (g_cam_test_running) {
        int i;

        g_cam_test_abort = 1;
        for (i = 0; i < CAM_DISP_UVC_TEST_WAIT_CNT && g_cam_test_running; i++) {
            os_time_dly(1);
        }
        if (g_cam_test_running) {
            printf("[CAM_TEST] thread still running\n");
        }
    }
#endif

    /*
     * 先销毁 LVGL 视频控件 (清掉 JLGPU 绘制任务及 attach_buf 对 fb5 的引用),
     * 再停止摄像头管道释放 fb5 大块缓冲区。
     *
     * 若反过来(先释放 fb5、后销毁控件), 控件销毁时清 attach_buf 会 free
     * 已随 fb5 一起失效的帧指针, 导致 free 野指针崩溃 (vPortFree)。
     *
     * 注意: 本函数在 LVGL 线程 (lv_timer 回调) 中被调用,
     * 必须用同步版本 lvgl_video_exit_sync() 而非 RPC 版本的 lvgl_video_exit()。
     */
#if defined CONFIG_CPU_BR33 && defined CONFIG_LVGL_UI_ENABLE && CONFIG_LVGL_UI_ENABLE
    lvgl_video_exit_sync(g_cam_video_handle);
    g_cam_video_handle = NULL;
#endif

    app_camera_display_stop(g_cam_handle);
    app_camera_close(&g_cam_handle);
    g_cam_handle = NULL;

    g_cam_active = 0;
    g_cam_using_uvc = 0;
    printf("[CAM_DISP] deinit ok\n");
}

int camera_display_ui_is_active(void)
{
    return g_cam_active;
}

int camera_display_ui_is_uvc(void)
{
    return (g_cam_active && g_cam_using_uvc) ? 1 : 0;
}

app_camera_handle_t camera_display_ui_get_handle(void)
{
    return g_cam_handle;
}
#endif
