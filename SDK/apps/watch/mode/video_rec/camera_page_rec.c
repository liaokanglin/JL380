/*
 * 摄像头页面录像控制模块。
 * 借用Video页面创建的摄像头句柄，由独立工作线程处理录像、音频和 SD1 文件保存。
 * 调用方负责摄像头、预览及 UI 对象的生命周期，仅可在 detach() 成功后释放摄像头句柄。
 */
#include "app_config.h"

#if TCFG_CAMERA_PAGE_REC_ENABLE

#include "system/includes.h"
#include "app_msg.h"
#include "sdmmc/sdmmc.h"
#include "fs/fs.h"
#include "camera_page_rec.h"
#include "app_camera_mpi_priv.h"

#define LOG_TAG_CONST       CAMERA_PAGE_REC
#define LOG_TAG             "[CAMERA_PAGE_REC]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DEBUG_ENABLE
#include "debug.h"

#define CAMERA_PAGE_REC_TASK             "camera_page_rec"
#define CAMERA_PAGE_REC_MOUNT            CONFIG_STORAGE_PATH
#define CAMERA_PAGE_REC_ROOT             CONFIG_ROOT_PATH
#define CAMERA_PAGE_REC_DIR              CAMERA_PAGE_REC_ROOT "DCIM/VIDEO/"
#define CAMERA_PAGE_REC_PATH_DVP         CAMERA_PAGE_REC_DIR "AHD_****.AVI"
#define CAMERA_PAGE_REC_PATH_UVC_MJPEG   CAMERA_PAGE_REC_DIR "UVC_****.AVI"
#define CAMERA_PAGE_REC_PATH_UVC_H264    CAMERA_PAGE_REC_DIR "UVC_****.MP4"
#define CAMERA_PAGE_REC_RESERVE_KB        (32u * 1024u)
#define CAMERA_PAGE_REC_SPACE_CHECK_MS    5000u
/* detach 等待 worker 退出的上限；超时只推迟释放，不强制 kill。 */
#define CAMERA_PAGE_REC_EXIT_WAIT_MS      2000u
/* worker 轮询周期: 10 tick = 100ms，用于 UVC 掉线检测和命令响应。 */
#define CAMERA_PAGE_REC_POLL_TICK         10
/* UVC 协商参数缺失时的回退值；fps 上限与 app_camera_uvc_src_open() 一致。 */
#define CAMERA_PAGE_REC_UVC_DEFAULT_W     1280
#define CAMERA_PAGE_REC_UVC_DEFAULT_H     720
#define CAMERA_PAGE_REC_UVC_DEFAULT_FPS   30
#define CAMERA_PAGE_REC_UVC_MAX_FPS       60
/* 码流池容量取 64 字节整数倍，预留帧块管理和短时积压空间。 */
#define CAMERA_PAGE_REC_STREAM_BUF_SIZE   (640u * 1024u)

enum {
    CAMERA_PAGE_REC_CMD_NONE,
    CAMERA_PAGE_REC_CMD_START,
    CAMERA_PAGE_REC_CMD_STOP,
};

static struct {
    OS_MUTEX mutex;
    volatile int mutex_ready;    /* published by owner task, retained across visits */
    int pid;
    app_camera_handle_t handle;
    int attached;
    int closing;
    int command;
    int pending_error;
    int recording;               /* worker-owned; inspected under mutex by caller */
    int worker_done;             /* worker 已退出标志，worker 置位、detach 读取 */
    int sd_awake;                /* worker-only SD power ownership */
    u32 generation;              /* reject callbacks queued by an older recording */
    u32 last_space_check_ms;
    char last_file[128];
    struct camera_page_rec_status status;
} s_rec;

extern u32 rtc_read_time(struct sys_time *time);
extern void fat_set_datetime_info(u16 year, u8 month, u8 day,
                                  u8 hour, u8 minute, u8 second);

/* DVP 录像参数取自 VI；UVC 用协商后的采集参数。 */
static int camera_page_rec_is_dvp(app_camera_handle_t handle)
{
    return handle != NULL && handle->src_type == APP_CAMERA_SRC_DVP;
}

static int camera_page_rec_is_uvc(app_camera_handle_t handle)
{
    return handle != NULL && handle->src_type == APP_CAMERA_SRC_UVC;
}

static int camera_page_rec_src_supported(app_camera_handle_t handle)
{
    return camera_page_rec_is_dvp(handle) || camera_page_rec_is_uvc(handle);
}

/* UVC feed 线程退出后 uvc_running 清零；与 host 在线状态结合判断当前源是否可用。 */
static int camera_page_rec_uvc_is_live(app_camera_handle_t handle)
{
    return camera_page_rec_is_uvc(handle) &&
           app_camera_uvc_is_online() && handle->uvc_running;
}

static int camera_page_rec_get_geometry(app_camera_handle_t handle,
                                        app_camera_rec_attr_t *attr)
{
    if (camera_page_rec_is_uvc(handle)) {
        if (handle->uvc_width) {
            attr->width = handle->uvc_width;
        } else if (handle->uvc_req_width) {
            attr->width = handle->uvc_req_width;
        } else {
            attr->width = CAMERA_PAGE_REC_UVC_DEFAULT_W;
        }
        if (handle->uvc_height) {
            attr->height = handle->uvc_height;
        } else if (handle->uvc_req_height) {
            attr->height = handle->uvc_req_height;
        } else {
            attr->height = CAMERA_PAGE_REC_UVC_DEFAULT_H;
        }
        if (handle->uvc_fps) {
            attr->fps = handle->uvc_fps;
        } else if (handle->uvc_req_fps) {
            attr->fps = handle->uvc_req_fps;
        } else {
            attr->fps = CAMERA_PAGE_REC_UVC_DEFAULT_FPS;
        }
        if (attr->fps > CAMERA_PAGE_REC_UVC_MAX_FPS) {
            attr->fps = CAMERA_PAGE_REC_UVC_DEFAULT_FPS;
        }
        return (attr->width && attr->height) ?
               APP_CAMERA_OK : APP_CAMERA_ERR_NOT_READY;
    }
    return app_camera_get_video_info(handle, &attr->width, &attr->height,
                                     &attr->fps);
}

static void camera_page_rec_status(enum camera_page_rec_state state, int error)
{
    os_mutex_pend(&s_rec.mutex, 0);
    s_rec.status.state = state;
    s_rec.status.error = error;
    os_mutex_post(&s_rec.mutex);
}

static void camera_page_rec_wake(void)
{
    /* A full queue already wakes the worker; pending flags remain authoritative. */
    os_taskq_post_msg(CAMERA_PAGE_REC_TASK, 1, 0);
}

static void camera_page_rec_report_error(int error)
{
    if (!s_rec.mutex_ready) {
        return;
    }
    os_mutex_pend(&s_rec.mutex, 0);
    if (s_rec.attached && !s_rec.closing) {
        s_rec.pending_error = error;
        camera_page_rec_wake();
    }
    os_mutex_post(&s_rec.mutex);
}

static int camera_page_rec_device_event(int *msg)
{
    if (msg[0] == DRIVER_EVENT_FROM_SD1 && msg[1] == DEVICE_EVENT_OUT) {
        camera_page_rec_report_error(CAMERA_PAGE_REC_NO_SD);
    }
    return 0;                   /* device manager still needs the original event */
}

APP_MSG_PROB_HANDLER(camera_page_rec_device_handler) = {
    .owner = 0,
    .from = MSG_FROM_DEVICE,
    .handler = camera_page_rec_device_event,
};

static void camera_page_rec_camera_event(void *priv, int argc, int *argv)
{
    u32 generation = (u32)priv;

    if (argc < 1 || !argv) {
        return;
    }
    os_mutex_pend(&s_rec.mutex, 0);
    if (!s_rec.attached || s_rec.closing || generation != s_rec.generation) {
        os_mutex_post(&s_rec.mutex);
        return;
    }
    if (argv[0] == APP_CAMERA_EVENT_REC_ERROR) {
        s_rec.pending_error = CAMERA_PAGE_REC_WRITE_ERROR;
        camera_page_rec_wake();
    } else if (argv[0] == APP_CAMERA_EVENT_REC_TIME && argc > 1 &&
               s_rec.status.state == CAMERA_PAGE_REC_RECORDING) {
        s_rec.status.elapsed_sec = (u32)argv[1] / 1000u;
    }
    os_mutex_post(&s_rec.mutex);
}

static int camera_page_rec_check_storage(void)
{
    struct vfs_partition *part;
    u32 free_kb = 0;
    int ret;

    /* File I/O uses the mounted VFS, independently of dev_manager's device list. */
    part = fget_partition(CAMERA_PAGE_REC_ROOT);
    if (!part) {
        part = fget_partition(CAMERA_PAGE_REC_MOUNT);
    }
    if (!part) {
        log_error("SD1 partition unavailable: %s / %s\n",
                  CAMERA_PAGE_REC_ROOT, CAMERA_PAGE_REC_MOUNT);
        return CAMERA_PAGE_REC_NO_SD;
    }
    if (part->fs_type == 4) {
        log_error("SD1 uses unsupported exFAT\n");
        return CAMERA_PAGE_REC_SD_FORMAT;
    }
    /* JLFS 以 KB 返回剩余空间；预留 AVI 索引 / MP4 moov 的收尾空间。 */
    ret = fget_free_space(CAMERA_PAGE_REC_ROOT, &free_kb);
    if (ret != 0) {
        int mount_ret = fget_free_space(CAMERA_PAGE_REC_MOUNT, &free_kb);
        if (mount_ret != 0) {
            log_error("SD1 free-space query failed: root=%d mount=%d\n",
                      ret, mount_ret);
            return CAMERA_PAGE_REC_STORAGE_ERROR;
        }
    }
    if (free_kb < CAMERA_PAGE_REC_RESERVE_KB) {
        log_info("SD1 space low: free=%uKB reserve=%uKB\n",
                 free_kb, CAMERA_PAGE_REC_RESERVE_KB);
        return CAMERA_PAGE_REC_SD_FULL;
    }
    return 0;
}

static int camera_page_rec_ensure_dir(const char *path, char *folder)
{
    struct vfscan *scan = fscan(path, "-tALL -sn", 1);

    if (scan) {
        fscan_release(scan);
        return 0;
    }
    /* Leading '/' resets JLFS to the partition root. */
    if (fmk_dir(CAMERA_PAGE_REC_ROOT, folder, 0) != 0) {
        return CAMERA_PAGE_REC_STORAGE_ERROR;
    }
    return 0;
}

static void camera_page_rec_sd_release(void)
{
    if (s_rec.sd_awake) {
        sdmmc_dev_lowpower_disable(SDX_DEV, 0);
        s_rec.sd_awake = 0;
    }
}

static int camera_page_rec_start(void)
{
    app_camera_rec_attr_t attr = {0};
    struct sys_time time = {0};
    app_camera_ret_t ret;
    int error;
    int is_uvc;
    int is_h264;
    const char *path = NULL;

    /* attach 接受 DVP/UVC，这里兜底防止 attach 后换源。 */
    if (!camera_page_rec_src_supported(s_rec.handle)) {
        error = APP_CAMERA_ERR_NOT_SUPPORT;
        goto fail;
    }
    is_uvc = camera_page_rec_is_uvc(s_rec.handle);
    is_h264 = is_uvc && s_rec.handle->uvc_is_h264;
    if (is_uvc && !app_camera_uvc_is_online()) {
        error = CAMERA_PAGE_REC_UVC_OFFLINE;
        goto fail;
    }
    if (is_uvc && !s_rec.handle->uvc_running) {
        error = APP_CAMERA_ERR_NOT_READY;
        goto fail;
    }
    sdmmc_dev_lowpower_disable(SDX_DEV, 1);
    s_rec.sd_awake = 1;
    error = camera_page_rec_check_storage();
    if (error) {
        goto fail;
    }
    error = camera_page_rec_ensure_dir(CAMERA_PAGE_REC_ROOT "DCIM/", "/DCIM");
    if (!error) {
        error = camera_page_rec_ensure_dir(CAMERA_PAGE_REC_DIR, "/DCIM/VIDEO");
    }
    if (error) {
        goto fail;
    }

    ret = camera_page_rec_get_geometry(s_rec.handle, &attr);
    if (ret != APP_CAMERA_OK || !attr.width || !attr.height || !attr.fps) {
        error = ret == APP_CAMERA_OK ? APP_CAMERA_ERR_NOT_READY : ret;
        goto fail;
    }
    if (!is_uvc) {
        path = CAMERA_PAGE_REC_PATH_DVP;
    } else if (is_h264) {
        path = CAMERA_PAGE_REC_PATH_UVC_H264;
    } else {
        path = CAMERA_PAGE_REC_PATH_UVC_MJPEG;
    }
    snprintf(attr.path, sizeof(attr.path), "%s", path);
    attr.quality = 40;
    attr.abr_kbps = 6000;
    attr.stream_buf_size = CAMERA_PAGE_REC_STREAM_BUF_SIZE;
    /* 一次按键一个文件：cyc_sec=0 时索引落盘，不随录制时长涨内存。
     * 改非 0 前必须先处理 REC_CYC_FILE，否则分段处等不到 set_path 会卡住。 */
    attr.cyc_sec = 0;
    if (is_uvc) {
        attr.audio_enable = 0;   /* UVC 直通录像仅视频 */
    } else {
        attr.audio_enable = 1;
        attr.audio_codec_type = APP_CAMERA_AUDIO_CODEC_PCM;
        attr.audio_sample_rate = 16000;
        attr.audio_buf_size = 32u * 1024u;
        attr.audio_frame_interval_ms = 100;
    }

    rtc_read_time(&time);
    if (time.year >= 2020 && time.year <= 2099 && time.month >= 1 &&
        time.month <= 12 && time.day >= 1 && time.day <= 31) {
        fat_set_datetime_info(time.year, time.month, time.day,
                              time.hour, time.min, time.sec);
    }

    os_mutex_pend(&s_rec.mutex, 0);
    if (s_rec.closing || s_rec.pending_error) {
        error = s_rec.pending_error ? s_rec.pending_error : APP_CAMERA_ERR_BUSY;
        os_mutex_post(&s_rec.mutex);
        goto fail;
    }
    s_rec.generation++;
    s_rec.status.elapsed_sec = 0;
    s_rec.last_file[0] = '\0';
    u32 generation = s_rec.generation;
    os_mutex_post(&s_rec.mutex);

    app_camera_set_last_video_file_buffer(s_rec.handle, s_rec.last_file);
    /* 注意：app_camera 每个句柄只有一个事件回调，此处会覆盖预览模块的回调 */
    ret = app_camera_register_event_handler(s_rec.handle, (void *)generation,
                                            camera_page_rec_camera_event);
    if (ret != APP_CAMERA_OK) {
        error = ret;
        goto fail;
    }
    ret = app_camera_rec_start(s_rec.handle, &attr);
    if (ret != APP_CAMERA_OK) {
        error = ret;
        goto fail;
    }
    os_mutex_pend(&s_rec.mutex, 0);
    s_rec.recording = 1;
    s_rec.last_space_check_ms = sys_timer_get_ms();
    s_rec.status.state = CAMERA_PAGE_REC_RECORDING;
    s_rec.status.error = 0;
    os_mutex_post(&s_rec.mutex);
    if (is_uvc) {
        log_info("start %s: %ux%u@%u, UVC %s video-only\n",
                 attr.path, attr.width, attr.height, attr.fps,
                 is_h264 ? "H264/MP4" : "MJPEG/AVI");
    } else {
        log_info("start %s: %ux%u@%u, PCM 16000Hz mono/16bit\n",
                 attr.path, attr.width, attr.height, attr.fps);
    }
    return 0;

fail:
    camera_page_rec_sd_release();
    camera_page_rec_status(CAMERA_PAGE_REC_ERROR, error);
    log_error("start failed: %d\n", error);
    return error;
}

static void camera_page_rec_stop(int error)
{
    int ret = 0;

    camera_page_rec_status(CAMERA_PAGE_REC_STOPPING, 0);
    if (s_rec.recording) {
        ret = app_camera_rec_stop(s_rec.handle);
        log_info("stop %s%s: ret=%d\n", CAMERA_PAGE_REC_DIR, s_rec.last_file, ret);
    }
    camera_page_rec_sd_release();
    os_mutex_pend(&s_rec.mutex, 0);
    s_rec.recording = 0;
    s_rec.generation++;           /* invalidate callbacks queued before stop completed */
    s_rec.status.error = error ? error : ret;
    s_rec.status.state = s_rec.status.error ? CAMERA_PAGE_REC_ERROR : CAMERA_PAGE_REC_IDLE;
    os_mutex_post(&s_rec.mutex);
}

static void camera_page_rec_worker(void *arg)
{
    int msg[8];

    (void)arg;
    while (1) {
        int closing, command, error;

        os_mutex_pend(&s_rec.mutex, 0);
        closing = s_rec.closing;
        command = s_rec.command;
        error = s_rec.pending_error;
        s_rec.command = CAMERA_PAGE_REC_CMD_NONE;
        s_rec.pending_error = 0;
        os_mutex_post(&s_rec.mutex);

        if (closing) {
            break;
        }
        if (error) {
            camera_page_rec_stop(error);
        } else if (command == CAMERA_PAGE_REC_CMD_START) {
            camera_page_rec_start();
        } else if (command == CAMERA_PAGE_REC_CMD_STOP) {
            camera_page_rec_stop(0);
        }
        if (s_rec.recording && camera_page_rec_is_uvc(s_rec.handle) &&
            !camera_page_rec_uvc_is_live(s_rec.handle)) {
            log_error("UVC offline while recording, stop and save\n");
            camera_page_rec_stop(CAMERA_PAGE_REC_UVC_OFFLINE);
        }
        if (s_rec.recording &&
            (u32)(sys_timer_get_ms() - s_rec.last_space_check_ms) >= CAMERA_PAGE_REC_SPACE_CHECK_MS) {
            s_rec.last_space_check_ms = sys_timer_get_ms();
            error = camera_page_rec_check_storage();
            if (error) {
                camera_page_rec_stop(error);
            }
        }
        /* Servicing taskq also executes audio/stream callbacks assigned to this
         * task. Caller and camera-event tasks only post commands; neither waits here. */
        os_taskq_pend_timeout(NULL, msg, ARRAY_SIZE(msg),
                              CAMERA_PAGE_REC_POLL_TICK);
    }
    if (s_rec.recording) {
        camera_page_rec_stop(0);
    }
    camera_page_rec_sd_release();
    os_mutex_pend(&s_rec.mutex, 0);
    s_rec.attached = 0;
    s_rec.generation++;
    s_rec.worker_done = 1;        /* detach 据此确认停录/保存完成 */
    s_rec.status.state = CAMERA_PAGE_REC_DISABLED;
    os_mutex_post(&s_rec.mutex);
}

int camera_page_rec_attach(app_camera_handle_t handle)
{
    int ret;

    if (!handle || s_rec.pid) {
        return APP_CAMERA_ERR_BUSY;
    }
    if (!camera_page_rec_src_supported(handle)) {
        log_info("attach rejected: unsupported source type %u\n",
                 handle ? (unsigned)handle->src_type : 0xFFu);
        return APP_CAMERA_ERR_NOT_SUPPORT;
    }
    if (!s_rec.mutex_ready) {
        ret = os_mutex_create(&s_rec.mutex);
        if (ret != OS_NO_ERR) {
            return APP_CAMERA_ERR_NOMEM;
        }
        s_rec.mutex_ready = 1;
    }
    os_mutex_pend(&s_rec.mutex, 0);
    s_rec.handle = handle;
    s_rec.attached = 1;
    s_rec.closing = 0;
    s_rec.command = CAMERA_PAGE_REC_CMD_NONE;
    s_rec.pending_error = 0;
    s_rec.recording = 0;
    s_rec.worker_done = 0;
    s_rec.generation++;
    memset(&s_rec.status, 0, sizeof(s_rec.status));
    s_rec.status.state = CAMERA_PAGE_REC_IDLE;
    os_mutex_post(&s_rec.mutex);

    ret = thread_fork(CAMERA_PAGE_REC_TASK, 20, 2048, 64, &s_rec.pid, camera_page_rec_worker, NULL);
    if (ret) {
        os_mutex_pend(&s_rec.mutex, 0);
        s_rec.attached = 0;
        s_rec.handle = NULL;
        s_rec.pid = 0;
        s_rec.status.state = CAMERA_PAGE_REC_ERROR;
        s_rec.status.error = APP_CAMERA_ERR_NOMEM;
        os_mutex_post(&s_rec.mutex);
    }
    return ret;
}

int camera_page_rec_detach(void)
{
    int waited;
    int done = 0;

    if (!s_rec.mutex_ready) {
        return 0;
    }
    os_mutex_pend(&s_rec.mutex, 0);
    s_rec.closing = 1;
    s_rec.command = CAMERA_PAGE_REC_CMD_NONE;
    os_mutex_post(&s_rec.mutex);

    if (s_rec.pid) {
        /* worker 退出路径负责停录/保存/释放 SD，完成后置 worker_done；
         * 超时只推迟释放，不强制 kill 正在 AVI close/MPI 调用中的线程。 */
        camera_page_rec_wake();
        for (waited = 0; waited < (int)(CAMERA_PAGE_REC_EXIT_WAIT_MS / 10u); waited++) {
            os_mutex_pend(&s_rec.mutex, 0);
            done = s_rec.worker_done;
            os_mutex_post(&s_rec.mutex);
            if (done) {
                break;
            }
            os_time_dly(1);
        }
        if (!done) {
            log_error("worker exit timeout, postpone release\n");
            return APP_CAMERA_ERR_BUSY;
        }
        /* worker 已返回，这里只回收 TCB；pid 已被系统清理则跳过。 */
        if (s_rec.pid) {
            thread_kill(&s_rec.pid, KILL_WAIT);
        }
        if (s_rec.pid) {
            log_error("worker kill timeout, postpone release\n");
            return APP_CAMERA_ERR_BUSY;
        }
    }

    os_mutex_pend(&s_rec.mutex, 0);
    s_rec.attached = 0;
    s_rec.handle = NULL;
    s_rec.worker_done = 0;
    s_rec.status.state = CAMERA_PAGE_REC_DISABLED;
    os_mutex_post(&s_rec.mutex);
    return 0;
}

int camera_page_rec_toggle(void)
{
    int ret;
    enum camera_page_rec_state previous;

    if (!s_rec.mutex_ready) {
        return APP_CAMERA_ERR_NOT_READY;
    }
    os_mutex_pend(&s_rec.mutex, 0);
    if (!s_rec.attached || s_rec.closing || !s_rec.pid) {
        os_mutex_post(&s_rec.mutex);
        return APP_CAMERA_ERR_NOT_READY;
    }
    previous = s_rec.status.state;
    if (previous == CAMERA_PAGE_REC_STARTING || previous == CAMERA_PAGE_REC_STOPPING) {
        os_mutex_post(&s_rec.mutex);
        return APP_CAMERA_ERR_BUSY;
    }
    s_rec.command = s_rec.recording ? CAMERA_PAGE_REC_CMD_STOP : CAMERA_PAGE_REC_CMD_START;
    s_rec.status.state = s_rec.recording ? CAMERA_PAGE_REC_STOPPING : CAMERA_PAGE_REC_STARTING;
    s_rec.status.error = 0;
    ret = os_taskq_post_msg(CAMERA_PAGE_REC_TASK, 1, 0);
    if (ret != OS_NO_ERR) {
        s_rec.command = CAMERA_PAGE_REC_CMD_NONE;
        s_rec.status.state = previous;
    }
    os_mutex_post(&s_rec.mutex);
    return ret == OS_NO_ERR ? 0 : APP_CAMERA_ERR_BUSY;
}

void camera_page_rec_get_status(struct camera_page_rec_status *status)
{
    if (!status) {
        return;
    }
    memset(status, 0, sizeof(*status));
    if (s_rec.mutex_ready) {
        os_mutex_pend(&s_rec.mutex, 0);
        *status = s_rec.status;
        os_mutex_post(&s_rec.mutex);
    }
}

#endif /* TCFG_CAMERA_PAGE_REC_ENABLE */
