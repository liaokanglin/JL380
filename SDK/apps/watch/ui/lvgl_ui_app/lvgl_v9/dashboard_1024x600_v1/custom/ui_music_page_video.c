#if !LV_USE_GUIBUILDER_SIMULATOR
#include "app_msg.h"
#include "lv_ui.h"
#include "app_config.h"
#include "fs/fs.h"
#include "avctp_user.h"
#include "custom.h"
#include "camera_display_ui.h"

#if TCFG_CAMERA_PAGE_REC_ENABLE
#include "camera_page_rec.h"
#endif

/* 视频页在 DVP sensor 或 USB UVC 摄像头任一可用时都要编译进来 */
#define UI_PAGE_VIDEO_ENABLE \
    (TCFG_VIDEO0_ENABLE && (TCFG_CAMERA_DVP_ENABLE || TCFG_HOST_UVC_ENABLE))

#if UI_PAGE_VIDEO_ENABLE
#define CAM_PAGE_SCR_W          1024
#define CAM_PAGE_SCR_H          600
#define CAM_PAGE_RECONCILE_MS   500 /* 兜底被 UI 挂起期间丢弃的插拔 RPC */

/* 只在 LVGL "ui" 任务中读写; loaded 还被 USB 设备任务读取 */
static volatile int g_cam_page_loaded;
static int g_cam_last_online;
static lv_timer_t *g_cam_reconcile_timer;
#if TCFG_CAMERA_PAGE_REC_ENABLE
static lv_timer_t *g_cam_release_retry_timer;
#endif

/* 先停录像 worker 再释放预览；detach 超时时 worker 仍持有句柄，不能 deinit。 */
static int cam_page_release_camera(void)
{
#if TCFG_CAMERA_PAGE_REC_ENABLE
    if (camera_page_rec_detach() != 0) {
        printf("[CAMERA_PAGE_REC] detach failed, postpone camera close\n");
        return -1;
    }
#endif
    if (camera_display_ui_is_active()) {
        camera_display_ui_deinit();
    }
    return 0;
}

#if TCFG_CAMERA_PAGE_REC_ENABLE
static void cam_page_release_retry_start(void);

static void cam_page_release_retry_cb(lv_timer_t *timer)
{
    (void)timer;
    /* 单次定时器，执行后自动删除；页面已重新加载则不再释放。 */
    g_cam_release_retry_timer = NULL;
    if (g_cam_page_loaded) {
        return;
    }
    if (cam_page_release_camera() != 0) {
        cam_page_release_retry_start();
    }
}

static void cam_page_release_retry_start(void)
{
    if (g_cam_release_retry_timer == NULL) {
        g_cam_release_retry_timer = lv_timer_create(cam_page_release_retry_cb,
                                    CAM_PAGE_RECONCILE_MS, NULL);
        if (g_cam_release_retry_timer == NULL) {
            printf("[CAMERA_PAGE_REC] retry timer create failed\n");
        } else {
            lv_timer_set_repeat_count(g_cam_release_retry_timer, 1);
        }
    }
}
#endif

/*
 * 按 @online 重建预览源。运行在 LVGL 任务中: 这里要创建/销毁视频控件和
 * fb5 缓冲, 不能从 USB 设备管理任务直接调用。
 *
 * 切换数据源必须完整 deinit/init 一次: 旧源占用的 VPSS/VO/fb5 资源
 * 必须先释放, 新源才能打开。
 */
static void cam_uvc_apply_online(int online)
{
    gui_scr_t *act;

    if (!g_cam_page_loaded) {
        return;
    }
    act = gui_scr_get_act();
    if (act == NULL || gui_scr_get_id(act) != GUI_SCREEN_PAGE_VIDEO) {
        return;
    }
    if (camera_display_ui_is_active() &&
        camera_display_ui_is_uvc() == online) {
        /* 当前预览源已经正确, 无需重建 */
        return;
    }
#if TCFG_CAMERA_PAGE_REC_ENABLE
    if (camera_page_rec_detach() != 0) {
        printf("[CAMERA_PAGE_REC] detach failed, postpone source switch\n");
        return;
    }
#endif
    if (camera_display_ui_is_active()) {
        camera_display_ui_deinit();
    }
    if (camera_display_ui_init(CAM_PAGE_SCR_W, CAM_PAGE_SCR_H, 0, 0) != 0) {
        printf("[CAM_DISP] source switch init failed\n");
        return;
    }
#if TCFG_CAMERA_PAGE_REC_ENABLE
    /* DVP/UVC 句柄都接受；UVC 录像仅视频、无音轨。 */
    int ret = camera_page_rec_attach(camera_display_ui_get_handle());
    printf("[CAMERA_PAGE_REC] source attach: %d\n", ret);
#endif
}

static void cam_uvc_plug_rpc(void *arg, ...)
{
    int online = (int)(intptr_t)arg;

    /*
     * 即使重建失败也要记录上报的状态, 否则对账定时器会每 500ms
     * 重试同一次失败的 init。
     */
    g_cam_last_online = online;
    cam_uvc_apply_online(online);
}

static void cam_uvc_reconcile_cb(lv_timer_t *timer)
{
    int online;

    (void)timer;
    if (!g_cam_page_loaded) {
        return;
    }
    online = app_camera_uvc_is_online();
    if (online == g_cam_last_online) {
        return;
    }
    g_cam_last_online = online;
    cam_uvc_apply_online(online);
}

/* USB 设备管理任务: 只把事件转交给 UI 任务 */
static void cam_uvc_plug_cb(int online)
{
    if (!g_cam_page_loaded) {
        return;
    }
    lvgl_rpc_post_func(cam_uvc_plug_rpc, 1, online);
}
#endif /* UI_PAGE_VIDEO_ENABLE */

//注册页面加载卸载回调
static int gui_src_action_page_video(int action)
{
    printf("--->%s()----->%d, action: %d\n", __func__, __LINE__, action);

    switch (action) {
    case GUI_SCREEN_ACTION_LOAD:
#if UI_PAGE_VIDEO_ENABLE
        g_cam_page_loaded = 1;
#if TCFG_CAMERA_PAGE_REC_ENABLE
        /* 上次卸载被推迟时，进页前先完成释放，避免 attach 因旧 worker 失败。 */
        if (g_cam_release_retry_timer != NULL) {
            lv_timer_delete(g_cam_release_retry_timer);
            g_cam_release_retry_timer = NULL;
            (void)cam_page_release_camera();
        }
#endif
        app_camera_uvc_set_plug_cb(cam_uvc_plug_cb);
        /* UVC 优先, 无 UVC 时回退 DVP sensor */
        if (camera_display_ui_init(CAM_PAGE_SCR_W, CAM_PAGE_SCR_H, 0, 0) == 0) {
#if TCFG_CAMERA_PAGE_REC_ENABLE
            int ret = camera_page_rec_attach(camera_display_ui_get_handle());
            printf("[CAMERA_PAGE_REC] page attach: %d\n", ret);
#endif
        }
        g_cam_last_online = app_camera_uvc_is_online();
        if (g_cam_reconcile_timer == NULL) {
            g_cam_reconcile_timer = lv_timer_create(cam_uvc_reconcile_cb,
                                                    CAM_PAGE_RECONCILE_MS, NULL);
        }
        break;
#else
        break;
#endif
    case GUI_SCREEN_ACTION_UNLOAD:
#if UI_PAGE_VIDEO_ENABLE
        g_cam_page_loaded = 0;
        app_camera_uvc_set_plug_cb(NULL);
        if (g_cam_reconcile_timer != NULL) {
            lv_timer_delete(g_cam_reconcile_timer);
            g_cam_reconcile_timer = NULL;
        }
        if (cam_page_release_camera() != 0) {
#if TCFG_CAMERA_PAGE_REC_ENABLE
            cam_page_release_retry_start();
#endif
            break;
        }
        break;
#else
        break;
#endif
    }
    return 0;
}
REGISTER_UI_SCREEN_ACTION_HANDLER(GUI_SCREEN_PAGE_VIDEO)
.onchange = gui_src_action_page_video,
};
#endif
