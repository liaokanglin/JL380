#ifndef APP_CAMERA_MPI_PRIV_H
#define APP_CAMERA_MPI_PRIV_H

#include "system/includes.h"
#include "app_camera_mpi.h"
#include "app_camera_osd.h"
#include "mpi_common.h"
#include "mpi_sys.h"
#include "mpi_vi.h"
#include "mpi_vdec.h"
#include "mpi_vpss.h"
#include "mpi_vo.h"
#include "mpi_venc.h"
#include "avilib.h"
#include "app_video_audio_rec.h"

/* 由摄像头 SPS/PPS 构造的 AVCDecoderConfigurationRecord:
 * 5 字节头 + 1 字节 SPS 长度域 + 2 字节 SPS + 1 字节 PPS 长度域 + 2 字节 PPS */
#define APP_CAMERA_UVC_AVCC_MAX       400

#define APP_CAMERA_EVENT_TASK_NAME    "mpi_camera_event_task"
#define APP_CAMERA_EVENT_TASK_PRIO    10
#define APP_CAMERA_EVENT_TASK_STACK   1024
#define APP_CAMERA_EVENT_TASK_Q_SIZE  1024

struct app_camera_ctx {
    /* sensor */
    uint8_t camera_id;
    char sensor_name[10];

    /* 数据源选择: app_camera_src_type_t (DVP sensor 或 USB UVC) */
    uint8_t src_type;

    /* pipeline */
    /* vi src */
    mpi_vi_dev_t vi_dev;
    mpi_vpss_grp_t vpss_grp;

    /* UVC 源(app_camera_uvc.c): MJPEG -> VDEC(JPEG) -> VPSS 组;
     * H264 -> 原始码流直出 MP4/IDR(可选软解预览) */
    mpi_vdec_chn_t vdec_chn;
    uint8_t vdec_chn_created;
    uint8_t vdec_chn_started;
    uint8_t vdec_vpss_bound;       /* VDEC 通道已绑定到 ctx->vpss_grp */
    uint8_t uvc_vpss_grp_created;  /* ctx->vpss_grp 由 UVC 源创建 */
    uint8_t uvc_vpss_grp_started;
    uint16_t uvc_req_width;        /* 请求的 UVC 采集尺寸, 0 = 默认 */
    uint16_t uvc_req_height;
    uint16_t uvc_req_fps;          /* 请求的 UVC 帧率, 0 = 摄像头默认 */
    uint16_t uvc_width;            /* 与摄像头协商后的实际分辨率 */
    uint16_t uvc_height;
    uint8_t uvc_online;
    volatile uint8_t uvc_running;  /* feed 线程已进入主循环 */
    void *uvc_frames;              /* struct cam_uvc_frame[] 帧池 */
    int uvc_frame_num;
    OS_SEM uvc_frame_sem;
    uint8_t uvc_frame_sem_ready;
    char uvc_feed_thread_name[16];
    int uvc_feed_thread_pid;
    volatile int uvc_feed_thread_exit_flag;
    uint16_t uvc_fps;              /* 协商后的采集帧率 */
    uint8_t uvc_is_h264;           /* 摄像头输出 H264: 不做 JPEG 编码, 直通 MP4 */
    uint32_t uvc_stream_start_ms;  /* 首帧到达时刻(timer_get_ms), 0=未收到帧; AE/AWB 收敛计时起点 */
    /* 原始 JPEG 拍照: feed 线程保存下一帧摄像头数据, 无需 JPEG 编码器,
     * 也不需要暂停解码。 */
    volatile uint8_t uvc_photo_state;  /* 0 空闲, 1 已请求, 2 抓取中 */
    OS_SEM uvc_photo_sem;
    uint8_t uvc_photo_sem_ready;
    char uvc_photo_path[APP_CAMERA_REC_PATH_MAX];
    uint8_t *uvc_photo_buf;
    uint32_t uvc_photo_buf_size;
    uint32_t uvc_photo_len;
    int uvc_photo_ret;
    uint16_t uvc_photo_bad_cnt;    /* 拍照窗口内因 JPEG 结构损坏被丢弃的帧数 */

    /* display */
    mpi_vpss_chn_t vpss_chn_display;
    mpi_vo_chn_t vo_chn;

    /* record */
    mpi_vpss_chn_t vpss_chn_rec;
    mpi_venc_dev_t venc_dev_rec;
    mpi_venc_chn_t venc_chn_rec;
    avi_t *avi;
    app_camera_rec_attr_t rec_attr;
    int rec_frame_count;
    int rec_dup_frame_count;
    uint32_t rec_drop_frame_count;
    char rec_thread_name[16];
    int rec_thread_pid;
    char rec_capture_thread_name[16];
    int rec_capture_thread_pid;
    int rec_thread_exit_flag;
    uint8_t rec_paused;     /* 录像暂停: 保留 AVI/编码链路, 丢弃暂停期帧, 恢复后同文件续写 */
    OS_SEM rec_path_sem;
    OS_MUTEX rec_stream_mutex;
    mpi_stream_t rec_latest_stream;
    uint8_t rec_stream_ready;
    uint8_t rec_stream_mutex_ready;
    uint8_t rec_wait_path;
    uint8_t rec_path_ready;
    char rec_next_path[APP_CAMERA_REC_PATH_MAX];
    uint32_t rec_prealloc_target;
    uint32_t rec_prealloc_next;
    uint32_t rec_prealloc_total_ms;
    uint32_t rec_prealloc_max_step_ms;
    uint32_t rec_prealloc_steps;
    app_video_audio_rec_t audio_rec;
    /* UVC 原始 JPEG 直通: UVC feed 线程直接写 ctx->avi, 不创建 VENC 通道,
     * JPEG 编码器保持空闲。 */
    volatile uint8_t rec_uvc_active;
    OS_MUTEX rec_uvc_mutex;
    uint8_t rec_uvc_mutex_ready;
    uint32_t rec_uvc_last_sec;
    uint32_t rec_uvc_start_ms;     /* 录像开始时刻, 用于计算实际帧率 */
    /* UVC 录像的音频/分段状态。
     * file_base_ms 之前的音频帧不属于本段, 直接丢弃(与 DVP 的 file_base_ms 同义);
     * sync_base_ms 是补帧对时的墙钟基准, 暂停恢复后重建, 这样被摄像头拖慢的帧率
     * 会被 AVI_dup_frame 补回真实时长, 播放时才不会比音频短。 */
    uint32_t rec_uvc_file_base_ms;
    uint32_t rec_uvc_sync_base_ms;
    int rec_uvc_sync_frame_base;
    uint32_t rec_uvc_paused_ms;    /* 累计暂停时长, 收尾算实测帧率时扣除 */
    uint32_t rec_uvc_pause_start_ms;
    uint32_t rec_uvc_cyc_count;    /* 已切段次数, 1-based 随 CYC_FILE 事件上报 */
    uint32_t rec_uvc_cyc_frame;    /* 每段帧数 = cyc_sec * fps, 0 表示不分段 */
    volatile uint8_t rec_uvc_abort;    /* 分段等路径超时, 请求 feed 线程自行停录 */
    uint8_t rec_uvc_audio_on;      /* 本次录像是否带音轨 */
    /* UVC MJPEG 录像队列: feed 线程解码后把帧拷一份入队, 由独立录线程写 AVI。
     * 目的是让 feed 线程解码完立即还帧池, 不把 40ms 的 SD 写算进帧池槽位占用。
     * 槽位结构在 app_camera_rec.c (struct app_camera_rec_uvc_slot)。 */
    void *rec_uvc_frames;          /* 槽位数组 @PSRAM */
    int rec_uvc_frame_num;
    OS_SEM rec_uvc_frame_sem;
    uint8_t rec_uvc_frame_sem_ready;
    int rec_uvc_thread_pid;        /* thread_fork 要求 int *pid, 不能用 volatile */
    char rec_uvc_thread_name[16];
    uint32_t rec_uvc_enqueue_drop; /* 队列满/未就绪丢弃的入队帧数 */
    /* feed 线程的实测帧率: UVC 描述符上报的帧率经常是理想值,
     * 720p MJPEG 实际往往只有 15fps, 录像开头直接用它写 AVI 头。 */
    uint32_t uvc_meas_fps;
    uint32_t uvc_meas_frames;
    uint32_t uvc_meas_ms;
    /* H264 直通: 原始 Annex-B 访问单元经 libmov 写入 MP4。
     * libmov 不能从 GOP 中间开始, 因此首次写入(以及暂停后的首次写入)
     * 需要等待 IDR 帧。 */
    void *rec_uvc_mov;             /* mp4_muxer_t * */
    uint32_t rec_uvc_mov_frames;
    uint8_t rec_uvc_mov_avcc[APP_CAMERA_UVC_AVCC_MAX];
    uint16_t rec_uvc_mov_avcc_len;
    uint8_t rec_uvc_wait_idr;

    /* photo */
    mpi_vpss_chn_t vpss_chn_photo;
    mpi_vpss_grp_t vpss_grp_photo;
    mpi_vpss_chn_t vpss_chn_photo_large;
    mpi_venc_dev_t venc_dev_photo;
    mpi_venc_chn_t venc_chn_photo;
    uint8_t *photo_thumb_buf;
    uint8_t *photo_app1_buf;
    uint32_t photo_app1_len;    /* photo_app1_buf 中 APP1 段的实际长度(缩略图备好后填) */
    /* pipeline */

    /* status */
    uint8_t opened;
    uint8_t vi_vpss_src_enabled;
    uint8_t vpss_vo_enabled;
    uint8_t vpss_venc_rec_enabled;
    uint8_t vpss_venc_net_enabled;
    uint8_t photo_busy;

    /* net stream */
    mpi_vpss_chn_t vpss_chn_net;
    mpi_venc_dev_t venc_dev_net;
    mpi_venc_chn_t venc_chn_net;
    char net_thread_name[20];
    int net_thread_pid;
    int net_thread_exit_flag;
    void *net_stream_priv;   /* struct stream_info * */

    /* stream media (RCSP 0x37 等实时出流) */
    mpi_vpss_chn_t vpss_chn_jpeg;
    mpi_venc_dev_t venc_dev_jpeg;
    mpi_venc_chn_t venc_chn_jpeg;
    char stream_media_thread_name[20];
    int stream_media_thread_pid;
    int stream_media_thread_exit_flag;
    app_camera_stream_media_frame_cb_t stream_media_cb;
    void *stream_media_priv;
    uint32_t stream_media_fps;      /* 实际生效帧率(已按 sensor 上限收敛) */
    uint8_t vpss_venc_stream_media_enabled;
    uint8_t stream_media_owns_src;

    /* event */
    app_camera_event_handler_t event_handler;
    void *event_priv;
    const char *event_owner;

    /* osd */
    app_camera_text_osd_t display_osd;
    app_camera_text_osd_t record_osd;
    /* 成片水印: 每次拍照临时叠加, 不常驻、不跑刷新定时器(no_refresh=1) */
    app_camera_text_osd_t photo_osd;

    uint8_t digital_zoom_enabled;
    app_camera_zoom_param_t digital_zoom_param;

    app_camera_display_attr_t display_attr;
    app_camera_file_done_cb file_done_cb;
    void                   *file_done_priv;
    char                    file_dir_path[128];
    char                   *last_video_file;   /* 指向应用层 buffer, 记录刚创建的实际文件名 */
    char                   *last_photo_file;   /* 同上, 照片版 (通配符路径展开后的实际名) */
};

app_camera_ret_t app_camera_src_open(app_camera_handle_t ctx);
app_camera_ret_t app_camera_src_close(app_camera_handle_t ctx);
/* UVC 源实现, 由 app_camera_src_open/close 分发调用 */
app_camera_ret_t app_camera_uvc_src_open(app_camera_handle_t ctx);
app_camera_ret_t app_camera_uvc_src_close(app_camera_handle_t ctx);
/* 原始 JPEG 拍照/录像辅助接口, 由 app_camera_uvc.c 实现,
 * 在 src_type == UVC 时由 app_camera_photo.c / app_camera_rec.c 调用。 */
app_camera_ret_t app_camera_uvc_take_photo(app_camera_handle_t ctx,
        const app_camera_photo_attr_t *attr);
/* MJPEG 时把帧拷入录像队列由独立录线程写 AVI; H264 仍在 feed 线程直写 MP4。
 * 录线程负责排空音频队列, 因此不再提供 poll_audio 接口。 */
void app_camera_rec_uvc_write(app_camera_handle_t ctx, const uint8_t *data,
                              uint32_t len);
/* 分段等路径超时后由 feed 线程在锁外调用, 收尾并停止录像 */
void app_camera_rec_uvc_handle_abort(app_camera_handle_t ctx);
/* UVC 源关闭路径调用(热拔兜底): 停录并释放音频 handle, 不回调 src_close */
void app_camera_rec_uvc_stop_on_src_close(app_camera_handle_t ctx);
int app_camera_src_is_opened(app_camera_handle_t ctx);
int app_camera_src_need_stop(app_camera_handle_t ctx);
int app_camera_display_is_started(app_camera_handle_t ctx);
mpi_ret_t app_camera_display_pause(app_camera_handle_t ctx);
mpi_ret_t app_camera_display_resume(app_camera_handle_t ctx);
int app_camera_rec_is_started(app_camera_handle_t ctx);
int app_camera_net_stream_is_started(app_camera_handle_t ctx);
int app_camera_stream_media_is_started(app_camera_handle_t ctx);
app_camera_ret_t app_camera_vpss_vo_bind_close(app_camera_handle_t ctx);
app_camera_ret_t app_camera_vpss_vo_bind_open(app_camera_handle_t ctx,
        const app_camera_display_attr_t *attr);
app_camera_ret_t app_camera_post_event(app_camera_handle_t handle,
                                       int argc,
                                       int *argv);

#endif /* APP_CAMERA_MPI_PRIV_H */


