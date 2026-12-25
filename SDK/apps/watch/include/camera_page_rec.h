#ifndef CAMERA_PAGE_REC_H
#define CAMERA_PAGE_REC_H

#include "app_camera_mpi.h"

enum camera_page_rec_state {
    CAMERA_PAGE_REC_DISABLED,
    CAMERA_PAGE_REC_IDLE,
    CAMERA_PAGE_REC_STARTING,
    CAMERA_PAGE_REC_RECORDING,
    CAMERA_PAGE_REC_STOPPING,
    CAMERA_PAGE_REC_ERROR,
};

enum camera_page_rec_error {
    CAMERA_PAGE_REC_NO_SD = -100,
    CAMERA_PAGE_REC_SD_FULL = -101,
    CAMERA_PAGE_REC_SD_FORMAT = -102,
    CAMERA_PAGE_REC_STORAGE_ERROR = -103,
    CAMERA_PAGE_REC_WRITE_ERROR = -104,
    CAMERA_PAGE_REC_UVC_OFFLINE = -105,
};

struct camera_page_rec_status {
    enum camera_page_rec_state state;
    unsigned int elapsed_sec;
    int error;
};

/* 调用方在 detach 成功前必须保持句柄有效。支持 DVP/AHD 与 USB UVC：
 * MJPEG 录 AVI、H264 录 MP4，UVC 仅视频无音轨。UVC 录制中掉线时 worker
 * 会自动停录保存，status.error 为 CAMERA_PAGE_REC_UVC_OFFLINE。 */
int camera_page_rec_attach(app_camera_handle_t handle);
/* 停录/保存并等 worker 退出后再由调用方关闭相机；worker 在限定时间内未退出
 * 时返回 APP_CAMERA_ERR_BUSY，调用方应稍后重试。 */
int camera_page_rec_detach(void);
/* 非阻塞；STARTING/STOPPING 期间的第二次命令会被拒绝。 */
int camera_page_rec_toggle(void);
void camera_page_rec_get_status(struct camera_page_rec_status *status);

#endif
