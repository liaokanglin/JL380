#include "system/includes.h"
#include "app_config.h"

#if TCFG_WIFI_NET_ENABLE

#if (defined TCFG_CAMERA_DVP_ENABLE) && (TCFG_CAMERA_DVP_ENABLE == 1)

/* ============================================================================
 * DVP Camera 路径: 使用 app_camera_* API (VI -> VPSS -> VENC -> UDP 推流)
 * ============================================================================ */

#include "camera/app_camera_mpi.h"


static app_camera_handle_t g_camera_hdl = NULL;
static int g_stream_status = 0;

/* cached params from last open, for VIDEO_CTRL reuse */
static char g_last_path[APP_CAMERA_REC_PATH_MAX];
static int g_last_width = 640;
static int g_last_height = 480;
static int g_last_fps = 25;
static int g_last_abr = 2000;

#ifndef TCFG_VIDEO_SENSOR_NAME
#define TCFG_VIDEO_SENSOR_NAME         "GC0308"
#endif



int mpi_video_net_open_stream(const char *path, int w, int h, int fps, int abr)
{
    app_camera_ret_t ret;
    app_camera_net_stream_attr_t attr;

    if (g_stream_status) {
        printf("mpi_video_net: stream already opened\n");
        return g_stream_status;
    }

    /* open camera on first use */
    if (g_camera_hdl == NULL) {
        ret = app_camera_open(0, TCFG_VIDEO_SENSOR_NAME, &g_camera_hdl);
        if (ret != APP_CAMERA_OK) {
            printf("mpi_video_net: failed to open camera, ret=%d\n", ret);
            return -1;
        }
        printf("mpi_video_net: camera opened\n");
    }

    /* cache params for VIDEO_CTRL */
    if (path && path[0]) {
        strncpy(g_last_path, path, sizeof(g_last_path) - 1);
        g_last_path[sizeof(g_last_path) - 1] = '\0';
    }
    g_last_width = w;
    g_last_height = h;
    g_last_fps = fps;
    g_last_abr = abr;

    /* build attr and start stream */
    memset(&attr, 0, sizeof(attr));
    strncpy(attr.path, path, sizeof(attr.path) - 1);
    attr.width = (uint16_t)w;
    attr.height = (uint16_t)h;
    attr.fps = (uint32_t)fps;
    attr.abr_kbps = (uint16_t)abr;
    attr.stream_buf_size = 200 * 1024;
    attr.audio_enable = 0;

    ret = app_camera_net_stream_start(g_camera_hdl, &attr);
    if (ret != APP_CAMERA_OK) {
        printf("mpi_video_net: failed to start net stream, ret=%d\n", ret);
        return -1;
    }

    g_stream_status = 1;
    printf("mpi_video_net: stream started, path=%s, %dx%d@%d, abr=%dkbps\n",
           path, w, h, fps, abr);
    return 0;
}

int mpi_video_net_close_stream(void)
{
    app_camera_ret_t ret;

    if (!g_stream_status) {
        printf("mpi_video_net: stream not opened\n");
        return 0;
    }

    ret = app_camera_net_stream_stop(g_camera_hdl);
    if (ret != APP_CAMERA_OK) {
        printf("mpi_video_net: failed to stop net stream, ret=%d\n", ret);
        return -1;
    }

    g_stream_status = 0;
    printf("mpi_video_net: stream stopped\n");
    return 0;
}

int mpi_video_net_get_status(void)
{
    return g_stream_status;
}

const char *mpi_video_net_get_last_path(void)
{
    return g_last_path;
}

int mpi_video_net_get_last_params(int *w, int *h, int *fps, int *abr)
{
    if (w) {
        *w = g_last_width;
    }
    if (h) {
        *h = g_last_height;
    }
    if (fps) {
        *fps = g_last_fps;
    }
    if (abr) {
        *abr = g_last_abr;
    }
    return 0;
}

/* recording: under DVP, rec == stream (use cached params) */
int mpi_video_net_start_rec(const char *path)
{
    (void)path;
    if (g_stream_status) {
        return 0;
    }
    return mpi_video_net_open_stream(g_last_path, g_last_width,
                                     g_last_height, g_last_fps, g_last_abr);
}

void mpi_video_net_stop_rec(void)
{
    mpi_video_net_close_stream();
}

int mpi_video_net_get_rec_status(void)
{
    return g_stream_status;
}

/* DVP 模式下无 UVC host，分辨率查询接口返回空列表/默认分辨率 */
int mpi_video_net_get_uvc_resolution(int *w, int *h)
{
    if (w) {
        *w = g_last_width;
    }
    if (h) {
        *h = g_last_height;
    }
    return -1;
}

int mpi_video_net_get_reso_count(void)
{
    return 0;
}

int mpi_video_net_get_reso_by_index(int index, int *w, int *h)
{
    (void)index;
    if (w) {
        *w = 0;
    }
    if (h) {
        *h = 0;
    }
    return -1;
}

#elif (defined TCFG_HOST_UVC_ENABLE) && (TCFG_HOST_UVC_ENABLE == 1)

/* ============================================================================
 * UVC Camera 路径:
 *
 *   CONFIG_NET_JPEG  → UVC JPEG → VDEC → VPSS → VENC → {AVI, UDP推流}
 *   !CONFIG_NET_JPEG → UVC H264 → passthrough → {libmov MOV, UDP推流}
 *
 * 双帧缓冲池:
 *   - 2个128KB缓冲区, UVC回调写入非锁定的buf
 *   - Pipeline线程取出, JPEG走编解码流水线, H264直通
 * ============================================================================ */

#include "fs/fs.h"
#include "avilib.h"
#include "mp4_muxer.h"
#include "sock_api/sock_api.h"
#include "lwip/sockets.h"
#include "os/os_api.h"
#include "generic/lbuf.h"
#include "system/spinlock.h"
#include "rt_stream_pkg.h"
#include "usb_host.h"
#include "host_uvc.h"
#include "uvc_device.h"
#include "mpi_common.h"
#include "mpi_vdec.h"
#include "mpi_vpss.h"
#include "mpi_venc.h"
#include "system/timer.h"
#include "rtc/rtc_dev.h"
#include "sys_time.h"
#include "app_camera_osd.h"
#include "mpi_video_net.h"
#include "jiffies.h"
#include "mpeg4-avc.h"
#include "mpeg4-aac.h"
#include "audio_def.h"
#include "app_video_audio_rec.h"
#include "libmov_alloc.h"

/* libmov keyframe flag (from mov-format.h) */
#ifndef MOV_AV_FLAG_KEYFRAME
#define MOV_AV_FLAG_KEYFRAME  0x0001
#endif

#define UVC_JPEG_WIDTH                  640
#define UVC_JPEG_HEIGHT                 480
#define UVC_JPEG_FPS                    25
#define UVC_BUF_SIZE                    (128 * 1024)
#define UVC_BUF_POOL_COUNT              2
/* 录像音频(板载 mic): H264 -> AAC-LC(ADTS) -> MP4; JPEG -> PCM -> AVI */
#define NET_REC_AUDIO_SAMPLE_RATE       16000
#define NET_REC_AUDIO_BIT_RATE          32000
#define NET_REC_AUDIO_BUF_SIZE          (32 * 1024)
#define NET_REC_PCM_FRAME_MS            500
/* 每次补重复帧上限, 防止摄像头长时间无帧时灌入大量索引 */
#define NET_REC_AVI_DUP_MAX             3
#define VDEC_FRAME_BUF_SIZE             (640 * 480 * 2)
#define VDEC_TIMEOUT_MS                 5000
#define VPSS_TIMEOUT_MS                 5000
#define VENC_QUALITY                    50
#define VENC_BUF_SIZE                   (128 * 1024)
#define VENC_STREAM_BUF_SIZE            (200 * 1024)
#define VENC_TIMEOUT_MS                 5000
#define VO_AVI_MAX_FRAMES               1000
#define VO_UDP_PORT                     2224
#define UDP_SEND_BUF_SIZE               (4 * 1460)
#define MAX_PAYLOAD                     (1460 - sizeof(struct frm_head))
#define NET_LBUF_COUNT                  3

#define TAG  "[UVC_NET]"

static char g_last_path[96];
static int  g_last_width  = 640;
static int  g_last_height = 480;
static int  g_last_fps    = 25;
static int  g_last_abr    = 2000;

/* ============================================================================
 * Layer 1: 双帧缓冲池
 * ============================================================================ */

typedef struct {
    u8              *data;
    volatile u32    len;
    volatile u32    ts_ms;      /* 帧到达时间(jiffies_msec), 用于真实 PTS */
    u32             capacity;
    volatile u8     locked;
    volatile u8     ready;
    volatile u8     is_h264;
} frame_buf_t;

typedef struct {
    frame_buf_t     bufs[UVC_BUF_POOL_COUNT];
    OS_SEM          frame_sem;
    volatile u32    frame_cnt;
    volatile u32    drop_cnt;
    volatile u32    write_cnt;
} buf_pool_t;

static buf_pool_t *g_pool = NULL;
static volatile u32 g_cb_cnt = 0;

static void uvc_jpeg_frame_cb(const u8 *data, u32 len, u8 is_h264)
{
    buf_pool_t *p = g_pool;
    g_cb_cnt++;
    if (!p || len == 0) {
        return;
    }
    p->frame_cnt++;

    frame_buf_t *t = NULL;
    int i;
    for (i = 0; i < UVC_BUF_POOL_COUNT; i++) {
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
    p->write_cnt++;
    os_sem_post(&p->frame_sem);
}

static int buf_pool_get_frame(buf_pool_t *p, u8 **data, u32 *len, u8 *is_h264,
                              u32 *ts_ms, int to_ms)
{
    int i;
    if (os_sem_pend(&p->frame_sem, to_ms) != 0) {
        return -1;
    }
    for (i = 0; i < UVC_BUF_POOL_COUNT; i++) {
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

static void buf_pool_unlock(buf_pool_t *p, u8 *data)
{
    int i;
    for (i = 0; i < UVC_BUF_POOL_COUNT; i++)
        if (p->bufs[i].data == data) {
            p->bufs[i].locked = 0;
            return;
        }
}

static int buf_pool_init(buf_pool_t **pp)
{
    buf_pool_t *p = calloc(1, sizeof(buf_pool_t));
    int i;
    if (!p) {
        return -1;
    }
    os_sem_create(&p->frame_sem, 0);
    for (i = 0; i < UVC_BUF_POOL_COUNT; i++) {
        p->bufs[i].data = malloc(UVC_BUF_SIZE);
        if (!p->bufs[i].data) {
            goto err;
        }
        p->bufs[i].capacity = UVC_BUF_SIZE;
    }
    g_pool = p;
    *pp = p;
    uvc_host_frame_cb_register(uvc_jpeg_frame_cb);
    printf(TAG " [BUF] pool: %d x %d bytes\n", UVC_BUF_POOL_COUNT, UVC_BUF_SIZE);
    return 0;
err:
    for (i = 0; i < UVC_BUF_POOL_COUNT; i++) if (p->bufs[i].data) {
            free(p->bufs[i].data);
        }
    os_sem_del(&p->frame_sem, OS_DEL_ALWAYS);
    free(p);
    return -1;
}

static void buf_pool_deinit(buf_pool_t *p)
{
    int i;
    if (!p) {
        return;
    }
    uvc_host_frame_cb_register(NULL);
    os_sem_del(&p->frame_sem, OS_DEL_ALWAYS);
    for (i = 0; i < UVC_BUF_POOL_COUNT; i++) if (p->bufs[i].data) {
            free(p->bufs[i].data);
        }
    printf(TAG " [BUF] deinit: cb=%u writes=%u drops=%u\n",
           p->frame_cnt, p->write_cnt, p->drop_cnt);
    free(p);
    g_pool = NULL;
}

/* ============================================================================
 * Layer 2: VDEC — JPEG 解码 (OFFLINE, 非阻塞)
 * ============================================================================ */

typedef struct {
    mpi_vdec_chn_t  chn;
    uint8_t         created, started;
    OS_SEM          sem;
    volatile int    done;
} vdec_t;

static void vdec_notify(void *priv, const mpi_stream_t *s, mpi_ret_t ret)
{
    vdec_t *c = (vdec_t *)priv;
    c->done = (ret == MPI_SUCCESS) ? 1 : -1;
    os_sem_post(&c->sem);
}

static int vdec_create(vdec_t *c, u32 frame_buf_size)
{
    mpi_ret_t r;
    mpi_vdec_chn_attr_t a;
    os_sem_create(&c->sem, 0);
    c->done = 0;
    r = mpi_vdec_find_free_chn(&c->chn);
    if (r) {
        return -1;
    }
    memset(&a, 0, sizeof(a));
    a.hw_dev = 0;
    a.type = MPI_VDEC_TYPE_JPEG;
    a.out_yuv_order = MPI_YUV_ORDER_YUYV;
    a.output_mode = MPI_VDEC_OUTPUT_FRAME;
    a.frame_buf_size = frame_buf_size + 1024;
    r = mpi_vdec_create_chn(c->chn, &a);
    if (r) {
        return -1;
    }
    c->created = 1;
    mpi_vdec_set_block_mode(c->chn, 0, vdec_notify, c);
    r = mpi_vdec_start_chn(c->chn);
    if (r) {
        return -1;
    }
    c->started = 1;
    printf(TAG " [VDEC] chn=%d OFFLINE\n", c->chn);
    return 0;
}

static int vdec_decode(vdec_t *c, u8 *data, u32 len, mpi_video_frame_info_t *f, int to_ms)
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
        printf(TAG " [VDEC] send: %d\n", ret);
        return -1;
    }
    ret = os_sem_pend(&c->sem, to_ms);
    if (ret || c->done <= 0) {
        printf(TAG " [VDEC] timeout\n");
        return -1;
    }
    memset(f, 0, sizeof(*f));
    ret = mpi_vdec_get_frame(c->chn, f, VDEC_TIMEOUT_MS);
    if (ret) {
        printf(TAG " [VDEC] get_frame: %d\n", ret);
        return -1;
    }
    return 0;
}

static void vdec_destroy(vdec_t *c)
{
    if (c->started) {
        mpi_vdec_stop_chn(c->chn);
    }
    if (c->created) {
        mpi_vdec_destroy_chn(c->chn);
    }
    os_sem_del(&c->sem, OS_DEL_ALWAYS);
}

/* ============================================================================
 * Layer 3: VPSS — OFFLINE 输出
 * ============================================================================ */

typedef struct {
    mpi_vpss_grp_t  grp;
    mpi_vpss_chn_t  chn;
    uint8_t         created, started, chn_enabled;
} vpss_t;

static u32 vpss_buf_sz(u16 w, u16 h, mpi_pixel_format_t fmt)
{
    if (fmt == MPI_PIXEL_FMT_YUV420SP)      {
        return (u32)w * h * 3u / 2u * 2u + 1024u;
    }
    if (fmt == MPI_PIXEL_FMT_YUV422_PACKED) {
        return (u32)w * h * 2u * 2u + 1024u;
    }
    return (u32)w * h * 2u + 1024u;
}

static int vpss_create(vpss_t *c, u16 w, u16 h, u32 fps)
{
    mpi_ret_t r;
    mpi_vpss_grp_attr_t ga;
    mpi_vpss_chn_attr_t ca;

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
    ga.src_fps = (u16)fps;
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

    r = mpi_vpss_find_free_chn(c->grp, &c->chn);
    if (r) {
        return -1;
    }
    memset(&ca, 0, sizeof(ca));
    ca.width = w;
    ca.height = h;
    ca.format = MPI_PIXEL_FMT_YUV422_PACKED;
    ca.yuv_order = MPI_YUV_ORDER_YUYV;
    ca.output_mode = MPI_VPSS_OUTPUT_OFFLINE;
    ca.hw_id = MPI_VPSS_HW_IMC_DST0;
    ca.buf_size = vpss_buf_sz(w, h, ca.format);

    r = mpi_vpss_create_chn(c->grp, c->chn, &ca);
    if (r) {
        return -1;
    }
    r = mpi_vpss_enable_chn(c->grp, c->chn);
    if (r) {
        return -1;
    }
    c->chn_enabled = 1;
    printf(TAG " [VPSS] grp=%d chn=%d OFFLINE %dx%d@%d\n", c->grp, c->chn, w, h, fps);
    return 0;
}

static int vpss_send(vpss_t *c, const mpi_video_frame_info_t *f, int to_ms)
{
    return mpi_vpss_send_frame(c->grp, f, to_ms);
}

static int vpss_get_frame(vpss_t *c, mpi_video_frame_info_t *f, int to_ms)
{
    memset(f, 0, sizeof(*f));
    return mpi_vpss_get_chn_frame(c->grp, c->chn, f, to_ms);
}

static int vpss_release_frame(vpss_t *c, const mpi_video_frame_info_t *f)
{
    return mpi_vpss_release_chn_frame(c->grp, c->chn, f);
}

static void vpss_destroy(vpss_t *c)
{
    if (c->chn_enabled) {
        mpi_vpss_disable_chn(c->grp, c->chn);
    }
    mpi_vpss_destroy_chn(c->grp, c->chn);
    if (c->started) {
        mpi_vpss_stop_grp(c->grp);
    }
    if (c->created) {
        mpi_vpss_destroy_grp(c->grp);
    }
}

/* ============================================================================
 * Layer 4: VENC — JPEG 编码 (OFFLINE 输入)
 * ============================================================================ */

typedef struct {
    mpi_venc_chn_t  chn;
    mpi_venc_dev_t  hw_dev;
    uint8_t         created, started;
} venc_t;

static int venc_create(venc_t *c, u16 w, u16 h, u32 fps)
{
    mpi_ret_t r;
    mpi_venc_chn_attr_t a;
    r = mpi_venc_find_free_chn(&c->chn);
    if (r) {
        return -1;
    }
    c->hw_dev = 0;

    memset(&a, 0, sizeof(a));
    a.hw_dev = c->hw_dev;
    a.type = MPI_VENC_TYPE_JPEG;
    a.input_mode = MPI_VENC_INPUT_OFFLINE;
    a.quality = VENC_QUALITY;
    a.in_width = w;
    a.in_height = h;
    a.in_format = MPI_PIXEL_FMT_YUV422_PACKED;
    a.in_yuv_order = MPI_YUV_ORDER_YUYV;
    a.buf_size = VENC_BUF_SIZE;
    a.fps = fps;
    a.stream_buf_size = VENC_STREAM_BUF_SIZE;

    r = mpi_venc_create_chn(c->chn, &a);
    if (r) {
        return -1;
    }
    c->created = 1;
    r = mpi_venc_start_chn(c->chn);
    if (r) {
        return -1;
    }
    c->started = 1;
    printf(TAG " [VENC] chn=%d OFFLINE %dx%d@%d q=%d\n", c->chn, w, h, fps, VENC_QUALITY);
    return 0;
}

static int venc_encode(venc_t *c, const mpi_video_frame_info_t *f, mpi_stream_t *out, int to_ms)
{
    int r = mpi_venc_send_frame(c->chn, f);
    if (r) {
        printf(TAG " [VENC] send_frame: %d\n", r);
        return -1;
    }
    memset(out, 0, sizeof(*out));
    r = mpi_venc_get_stream(c->chn, out, to_ms);
    if (r) {
        printf(TAG " [VENC] get_stream: %d\n", r);
        return -1;
    }
    return 0;
}

static void venc_destroy(venc_t *c)
{
    if (c->started) {
        mpi_venc_stop_chn(c->chn);
    }
    if (c->created) {
        mpi_venc_destroy_chn(c->chn);
    }
}

/* ============================================================================
 * Layer 5: Pipeline 状态 + AVI/NET 输出
 * ============================================================================ */

static volatile int g_rec_active    = 0;
static volatile int g_stream_active = 0;
static volatile int g_pipeline_exit = 0;
static int          g_pipeline_pid  = 0;

struct avi_file_s {
    char path[96];
    avi_t *avi;
    u16 w, h;
    u32 fps, frames, bytes, max;
};
typedef struct avi_file_s  avi_file_t;

struct lbuf_data_head {
    int len;
    u8 type;
    u8 data[0];
};

typedef struct {
    void *fd;
    struct sockaddr_in addr;
    u8 task_exit;
    char task_name[32];
    int task_pid;
    u8 *video_lbuf_ptr;
    struct lbuff_head *video_lbuf_handle;
    u8 *udp_send_buf;
    u32 seq, frames, bytes, err, drop;
} net_t;

static avi_file_t g_avi = {{0}};
static net_t     *g_net = NULL;

/* ---- 录像容器互斥锁: pipeline 写帧 vs 控制线程 start/stop 开关容器 ---- */
static OS_MUTEX g_mux_mutex;
static volatile u8 g_mux_ready = 0;

static void mux_lock(void)
{
    if (g_mux_ready) {
        os_mutex_pend(&g_mux_mutex, 0);
    }
}

static void mux_unlock(void)
{
    if (g_mux_ready) {
        os_mutex_post(&g_mux_mutex);
    }
}

/* ---- libmov MP4 muxer (H264 path) ---- */
static mp4_muxer_t *g_mov_muxer = NULL;
static u32 g_mov_frames  = 0;
static u32 g_mov_base_ts = 0;       /* 首个写入帧的到达时间, PTS 基准 */
static u32 g_mov_last_ts = 0;       /* 上一帧 PTS, 保证单调递增 */
static u16 g_mov_w = 640, g_mov_h = 480;
static u8  g_mov_avcc[256 + 128 + 16];  /* SPS+PPS concatenated for avcC */
static u32 g_mov_avcc_len = 0;
static u8  *g_mov_out = NULL;       /* Annex-B -> AVCC 转换输出缓冲 */
static u32 g_mov_out_size = 0;

/* ---- 录像音频: H264 -> AAC-LC(ADTS) -> MP4; JPEG -> PCM -> AVI ---- */
static app_video_audio_rec_t g_rec_audio = NULL;
static u8  g_audio_track_added = 0;
static u8  g_audio_delta_valid = 0;
static s32 g_audio_ts_delta = 0;    /* 音频时钟(timer_get_ms) -> 视频时钟(jiffies_msec) */
static u32 g_audio_last_ts  = 0;    /* 上一音频样本 PTS, 保证单调递增 */
static u32 g_audio_frames   = 0;
static u32 g_audio_drops    = 0;

/* ---- JPEG->AVI 时长对齐: 丢帧时按墙钟补重复帧(只加索引项) ---- */
static u16 g_avi_hdr_fps   = 0;
static u32 g_avi_tl_frames = 0;     /* 时间线帧数(含补帧) */
static u32 g_avi_base_ts   = 0;     /* 本次录像首帧到达时间 */

/* ---- 实测摄像头帧率: 描述符帧率不可靠, AVI 头必须按实测值写 ---- */
static u32 g_meas_fps = 0;
static u32 g_meas_cnt = 0;
static u32 g_meas_ts  = 0;

/* 打开并启动录音(调用时须持有容器锁). 失败仅降级为无声录像. */
static void rec_audio_start_locked(void)
{
    app_video_audio_rec_attr_t attr;

    if (g_rec_audio) {
        return;
    }
    memset(&attr, 0, sizeof(attr));
    attr.buffer_size = NET_REC_AUDIO_BUF_SIZE;
    attr.sample_rate = NET_REC_AUDIO_SAMPLE_RATE;
#ifdef CONFIG_NET_JPEG
    attr.frame_interval_ms = NET_REC_PCM_FRAME_MS;
    attr.codec_type = AUDIO_CODING_PCM;
#else
    attr.codec_type = AUDIO_CODING_AAC;
    attr.bit_rate = NET_REC_AUDIO_BIT_RATE;
#endif
    if (app_video_audio_rec_open(&g_rec_audio, &attr) != 0 || !g_rec_audio) {
        g_rec_audio = NULL;
        printf(TAG " [AUDIO] open fail\n");
        return;
    }
#ifdef CONFIG_NET_JPEG
    {
        app_video_audio_rec_format_t fmt;

        /* AVI 的 auds 流格式必须在写第一块音频前写进文件头 */
        if (g_avi.avi && app_video_audio_rec_get_format(g_rec_audio, &fmt) == 0) {
            AVI_set_audio(g_avi.avi, fmt.channels, fmt.sample_rate,
                          fmt.bits_per_sample, WAVE_FORMAT_PCM, 0);
        }
    }
#endif
    if (app_video_audio_rec_start(g_rec_audio) != 0) {
        app_video_audio_rec_close(&g_rec_audio);
        printf(TAG " [AUDIO] start fail\n");
        return;
    }
#ifdef CONFIG_NET_JPEG
    printf(TAG " [AUDIO] started: PCM %d Hz\n", NET_REC_AUDIO_SAMPLE_RATE);
#else
    printf(TAG " [AUDIO] started: AAC %d Hz\n", NET_REC_AUDIO_SAMPLE_RATE);
#endif
}

/* 停止采集: PCM 尾巴会作为最后一帧入队, 供随后 flush 写进容器 */
static void rec_audio_stop_feed(void)
{
    if (g_rec_audio) {
        app_video_audio_rec_stop(g_rec_audio);
    }
}

/* 释放音频句柄(调用时须持有容器锁) */
static void rec_audio_close_locked(void)
{
    if (g_rec_audio) {
        app_video_audio_rec_close(&g_rec_audio);
    }
}

#ifdef CONFIG_NET_JPEG
/* JPEG->AVI: PCM 块直接追加到 auds 流 */
static void rec_audio_write_avi_locked(const app_video_audio_rec_frame_t *af)
{
    if (!g_rec_active || !g_avi.avi || af->len == 0) {
        return;
    }
    if (AVI_write_audio(g_avi.avi, (const char *)af->data, (long)af->len) != 0) {
        g_audio_drops++;
        return;
    }
    g_audio_frames++;
}
#else
/* H264->MP4: 去掉 ADTS 头, 首帧用 ASC 建音轨 */
static void rec_audio_write_mp4_locked(const app_video_audio_rec_frame_t *af)
{
    struct mpeg4_aac_t aac;
    u8 asc[8];
    int hdr, asc_len, off_ms;
    u32 ts;

    if (!g_rec_active || !g_mov_muxer || g_mov_frames == 0 ||
        af->len < 8 || af->data[0] != 0xFF || (af->data[1] & 0xF0) != 0xF0) {
        return;
    }

    /* 编码器每次回调输出一整帧 ADTS, 帧长直接用回调长度(该编码器的
     * aac_frame_length 字段不含 7 字节头), 去掉头就是裸 AAC 负载 */
    hdr = mpeg4_aac_adts_load(af->data, af->len, &aac);
    if (hdr <= 0 || (u32)hdr >= af->len) {
        g_audio_drops++;
        return;
    }
    if (!g_audio_track_added) {
        asc_len = mpeg4_aac_audio_specific_config_save(&aac, asc, sizeof(asc));
        if (asc_len <= 0 ||
            mp4_muxer_add_audio(g_mov_muxer, MP4_MUXER_OBJECT_AAC,
                                aac.channels, 16, aac.sampling_frequency,
                                asc, (size_t)asc_len) != 0) {
            g_audio_drops++;
            return;
        }
        g_audio_track_added = 1;
        printf(TAG " [AUDIO] track: %d Hz %d ch asc=%d\n",
               aac.sampling_frequency, aac.channels, asc_len);
    }

    /* 音频时间戳(timer_get_ms)统一到视频时间基(jiffies_msec) */
    if (!g_audio_delta_valid) {
        g_audio_ts_delta = (s32)(jiffies_msec() - af->timestamp_ms);
        g_audio_delta_valid = 1;
    }
    off_ms = jiffies_msec2offset(g_mov_base_ts,
                                 af->timestamp_ms + (u32)g_audio_ts_delta);
    if (off_ms < 0) {
        g_audio_drops++;    /* 视频首帧之前的音频, 丢弃 */
        return;
    }
    ts = (u32)off_ms;
    if (ts <= g_audio_last_ts) {
        ts = g_audio_last_ts + 1;
    }
    if (mp4_muxer_write_audio(g_mov_muxer, af->data + hdr, af->len - (u32)hdr,
                              ts, ts, 0) != 0) {
        g_audio_drops++;
        return;
    }
    g_audio_last_ts = ts;
    g_audio_frames++;
}
#endif

/* pipeline 每轮排空录音队列. 未在录像时直接释放, 防止 lbuf 积压. */
static void rec_audio_flush(void)
{
    app_video_audio_rec_frame_t *af = NULL;

    if (!g_rec_audio) {
        return;
    }
    mux_lock();
    while (g_rec_audio && app_video_audio_rec_get_frame(g_rec_audio, &af) == 0 && af) {
#ifdef CONFIG_NET_JPEG
        rec_audio_write_avi_locked(af);
#else
        rec_audio_write_mp4_locked(af);
#endif
        app_video_audio_rec_release_frame(af);
        af = NULL;
    }
    mux_unlock();
}

/* 每 1s 用帧回调计数折算实际到达帧率(含被帧池丢弃的帧) */
static void update_meas_fps(void)
{
    u32 now, frames;
    s32 dt;

    if (!g_pool) {
        return;
    }
    now = jiffies_msec();
    if (g_meas_ts == 0) {
        g_meas_ts = now ? now : 1;
        g_meas_cnt = g_pool->frame_cnt;
        return;
    }
    dt = jiffies_msec2offset(g_meas_ts, now);
    if (dt < 1000) {
        return;
    }
    frames = g_pool->frame_cnt - g_meas_cnt;
    if (dt > 0) {
        g_meas_fps = (frames * 1000u + (u32)dt / 2u) / (u32)dt;
    }
    g_meas_ts = now;
    g_meas_cnt = g_pool->frame_cnt;
}

/* 摄像头丢帧时视频时长会短于 PCM 音频, 按墙钟补重复帧(只加索引项) */
static void avi_dup_to_clock(avi_file_t *c, u32 now_ms)
{
    s32 dt;
    u32 expect, dup;

    if (g_avi_tl_frames == 0 || g_avi_hdr_fps == 0) {
        return;
    }
    dt = jiffies_msec2offset(g_avi_base_ts, now_ms);
    if (dt <= 0) {
        return;
    }
    expect = (u32)(((u64)(u32)dt * g_avi_hdr_fps) / 1000u);
    if (expect <= g_avi_tl_frames + 1) {
        return;     /* 差值 1 帧内是计时取整误差, 不补 */
    }
    dup = expect - g_avi_tl_frames;
    if (dup > NET_REC_AVI_DUP_MAX) {
        dup = NET_REC_AVI_DUP_MAX;
    }
    while (dup--) {
        if (AVI_dup_frame(c->avi) != 0) {
            break;
        }
        g_avi_tl_frames++;
    }
}

/* ---- OSD 时间水印 (双缓冲, 避免硬件读脏数据) ---- */
#define OSD_TIME_FMT     "%04d-%02d-%02d %02d:%02d:%02d"
#define OSD_BUF_COUNT    2

static app_camera_osd_bitmap_t g_osd_bmp[OSD_BUF_COUNT];
static volatile int            g_osd_bmp_idx = 0;   /* 当前硬件正在读的 buf index */
static uint16_t                g_osd_timer = 0;
static mpi_vpss_grp_t          g_osd_grp = -1;
static mpi_vpss_chn_t          g_osd_chn = -1;

static void osd_apply(mpi_vpss_grp_t grp, mpi_vpss_chn_t chn,
                      app_camera_osd_bitmap_t *bmp, int update)
{
    mpi_vpss_osd_attr_t attr = {0};
    attr.mode      = MPI_VPSS_OSD_MODE_2BIT;
    attr.width     = bmp->width;
    attr.height    = bmp->height;
    attr.color[0]  = 0x057d88u;
    attr.color[1]  = 0xe20095u;
    attr.color[2]  = 0xe20095u;
    attr.color[3]  = 0xe20095u;
    attr.buf_addr  = bmp->buf;
    attr.buf_size  = bmp->buf_size;

    if (update) {
        mpi_vpss_update_chn_osd_attr(grp, chn, &attr);
    } else {
        mpi_vpss_set_chn_osd_attr(grp, chn, &attr);
    }
}

static void osd_timer_cb(void *priv)
{
    struct sys_time time;
    char buf[32];
    int next = g_osd_bmp_idx ^ 1;   /* 渲染到另一个 buf */
    (void)priv;

    rtc_read_time(&time);
    snprintf(buf, sizeof(buf), OSD_TIME_FMT,
             time.year, time.month, time.day, time.hour, time.min, time.sec);

    /* 释放备用的旧位图, 重新渲染 */
    app_camera_osd_bitmap_free(&g_osd_bmp[next]);
    if (app_camera_osd_text_parse(buf, &g_osd_bmp[next]) != APP_CAMERA_OK) {
        return;
    }

    osd_apply(g_osd_grp, g_osd_chn, &g_osd_bmp[next], 1);
    g_osd_bmp_idx = next;   /* 更新完成后, 硬件下一帧切到新 buf */
}

static int osd_start(mpi_vpss_grp_t grp, mpi_vpss_chn_t chn)
{
    struct sys_time time;
    char buf[32];

    if (g_osd_timer) {
        return 0;
    }

    g_osd_grp = grp;
    g_osd_chn = chn;

    rtc_read_time(&time);
    snprintf(buf, sizeof(buf), OSD_TIME_FMT,
             time.year, time.month, time.day, time.hour, time.min, time.sec);

    if (app_camera_osd_text_parse(buf, &g_osd_bmp[0]) != APP_CAMERA_OK) {
        printf(TAG " OSD text parse fail\n");
        return -1;
    }

    osd_apply(grp, chn, &g_osd_bmp[0], 0);
    mpi_vpss_enable_chn_osd(grp, chn);

    g_osd_bmp_idx = 0;
    g_osd_timer = sys_timer_add(NULL, osd_timer_cb, 1000);
    printf(TAG " [OSD] start: %s\n", buf);
    return 0;
}

static void osd_stop(void)
{
    int i;
    if (g_osd_timer) {
        sys_timer_del(g_osd_timer);
        g_osd_timer = 0;
    }
    if (g_osd_grp != (mpi_vpss_grp_t) - 1) {
        mpi_vpss_disable_chn_osd(g_osd_grp, g_osd_chn);
    }
    for (i = 0; i < OSD_BUF_COUNT; i++) {
        app_camera_osd_bitmap_free(&g_osd_bmp[i]);
    }
    printf(TAG " [OSD] stop\n");
}
/* ---- OSD end ---- */

/* ---- NET ---- */

static int net_path_analyze(net_t *c, const char *path)
{
    char *t = strstr(path, "udp://"), ip[16] = {0};
    u16 port;
    if (!t) {
        return -1;
    }
    t += 6;
    char *c2 = strchr(t, ':');
    if (!c2) {
        return -1;
    }
    strncpy(ip, t, c2 - t);
    port = (u16)atoi(c2 + 1);
    c->addr.sin_family = AF_INET;
    c->addr.sin_addr.s_addr = inet_addr(ip);
    c->addr.sin_port = htons(port);
    return 0;
}

static int net_write_data(net_t *c, u8 *buf, size_t len, u8 type)
{
    struct frm_head frame_head = {0};
    u16 payload_len = 0;
    u32 total_udp_send = 0;
    int ret;

    frame_head.offset = 0;
    frame_head.frm_sz = len;
    frame_head.type &= ~LAST_FREG_MAKER;
    frame_head.type |= type;
    frame_head.timestamp = 0;
    frame_head.seq = c->seq++;

    u32 remain_len = len;
    while (remain_len) {
        if (remain_len < MAX_PAYLOAD) {
            payload_len = remain_len;
            frame_head.type |= LAST_FREG_MAKER;
        } else {
            payload_len = MAX_PAYLOAD;
        }

        frame_head.payload_size = payload_len;
        memcpy(c->udp_send_buf + total_udp_send, &frame_head, sizeof(struct frm_head));
        total_udp_send += sizeof(struct frm_head);

        memcpy(c->udp_send_buf + total_udp_send, buf + frame_head.offset, payload_len);
        total_udp_send += payload_len;

        if (total_udp_send == UDP_SEND_BUF_SIZE || payload_len < MAX_PAYLOAD) {
            ret = sock_sendto(c->fd, c->udp_send_buf, total_udp_send, 0,
                              (struct sockaddr *)&c->addr, sizeof(struct sockaddr_in));
            if (ret != (int)total_udp_send) {
                puts("net_stream_send error!\n");
                c->err++;
                return -1;
            }
            total_udp_send = 0;
        }

        remain_len -= payload_len;
        frame_head.offset += payload_len;
    }

    c->frames++;
    c->bytes += len;
    return (int)len;
}

static int net_rt_send_frame(net_t *c, u8 *buf, size_t len, u8 type)
{
    if (!c) {
        return 0;
    }

    struct lbuf_data_head *lbuf_data = lbuf_alloc(c->video_lbuf_handle, len);
    if (lbuf_data) {
        lbuf_data->len = len;
        lbuf_data->type = type;
        memcpy(lbuf_data->data, buf, len);
        lbuf_push(lbuf_data, BIT(0));
    } else {
        c->drop++;
    }
    return (int)len;
}

static void net_pkg_send_task(void *priv)
{
    net_t *c = (net_t *)priv;
    while (!c->task_exit) {
        struct lbuf_data_head *lbuf_data = lbuf_pop(c->video_lbuf_handle, BIT(0));
        if (lbuf_data) {
            net_write_data(c, lbuf_data->data, lbuf_data->len, lbuf_data->type);
            lbuf_free(lbuf_data);
        } else {
            os_time_dly(2);
        }
    }
}

static int sock_cb_func(enum sock_api_msg_type type, void *priv)
{
    net_t *c = (net_t *)priv;
    if (c->task_exit) {
        return -1;
    }
    return 0;
}

static net_t *net_open(const char *path, u32 abr, u32 fps)
{
    net_t *c = calloc(1, sizeof(net_t));
    int sz;
    if (!c) {
        return NULL;
    }

    if (net_path_analyze(c, path)) {
        goto err;
    }

    c->fd = sock_reg(AF_INET, SOCK_DGRAM, 0, sock_cb_func, c);
    if (!c->fd) {
        goto err;
    }

    if (!abr) {
        abr = 4000;
    }
    if (!fps) {
        fps = UVC_JPEG_FPS;
    }
    sz = (int)(abr * 1024 / fps / 8 * NET_LBUF_COUNT);
    if (sz < 65536) {
        sz = 65536;
    }

    c->video_lbuf_ptr = malloc(sz);
    if (!c->video_lbuf_ptr) {
        goto err;
    }
    c->video_lbuf_handle = lbuf_init(c->video_lbuf_ptr, sz, 4, sizeof(struct lbuf_data_head));

    c->udp_send_buf = malloc(UDP_SEND_BUF_SIZE);
    if (!c->udp_send_buf) {
        goto err;
    }

    snprintf(c->task_name, sizeof(c->task_name), "net_pkg_send");
    if (thread_fork(c->task_name, 15, 2048, 2048,
                    &c->task_pid, net_pkg_send_task, c)) {
        goto err;
    }

    return c;

err:
    if (c->udp_send_buf) {
        free(c->udp_send_buf);
    }
    if (c->video_lbuf_ptr) {
        free(c->video_lbuf_ptr);
    }
    if (c->fd) {
        sock_unreg(c->fd);
    }
    free(c);
    return NULL;
}

static void net_close(net_t *c)
{
    if (!c) {
        return;
    }
    if (c->task_pid) {
        c->task_exit = 1;
        thread_kill(&c->task_pid, KILL_WAIT);
    }
    if (c->fd) {
        sock_unreg(c->fd);
    }
    if (c->video_lbuf_ptr) {
        free(c->video_lbuf_ptr);
    }
    if (c->udp_send_buf) {
        free(c->udp_send_buf);
    }
    printf(TAG " [NET] close: f=%u b=%u e=%u d=%u\n", c->frames, c->bytes, c->err, c->drop);
    free(c);
}

/* ---- AVI ---- */

/* ---- forward declarations (libmov MOV muxer) ---- */
void mov_rec_init(const char *path, u16 w, u16 h, u32 fps);
int  mov_rec_write(const u8 *data, u32 len, u32 ts_ms);
void mov_rec_finish(void);

static int avi_open(avi_file_t *c, const char *path, u16 w, u16 h, u32 fps)
{
    FILE *fp;
    memset(c, 0, sizeof(*c));
    strncpy(c->path, path, 95);
    c->w = w;
    c->h = h;
    c->fps = fps;
    fp = fopen(path, "wb");
    if (fp) {
        fclose(fp);
    }
    c->avi = AVI_open_output_file(path);
    if (!c->avi) {
        printf(TAG " [AVI] open fail\n");
        return -1;
    }
    g_avi_hdr_fps   = (u16)fps;
    g_avi_tl_frames = 0;
    g_avi_base_ts   = 0;
    AVI_set_video(c->avi, w, h, (double)fps, "MJPG");
    return 0;
}

static int avi_write(avi_file_t *c, const u8 *d, u32 len, u32 ts_ms)
{
    if (!c || !c->avi || !d || !len) {
        return -1;
    }
    if (g_avi_tl_frames == 0) {
        g_avi_base_ts = ts_ms;      /* 首帧到达时间作为墙钟基准 */
    } else {
        avi_dup_to_clock(c, ts_ms);
    }
    if (AVI_write_frame(c->avi, (const char *)d, (long)len, 1)) {
        return -1;
    }
    c->frames++;
    g_avi_tl_frames++;
    c->bytes += len;
    return 0;
}

static void avi_close(avi_file_t *c)
{
    if (!c || !c->avi) {
        return;
    }
    AVI_close(c->avi);
    c->avi = NULL;
    printf(TAG " [AVI] close: %u f %u b\n", c->frames, c->bytes);
}

/* ============================================================================
 * Pipeline 线程
 * ============================================================================ */

#ifndef CONFIG_NET_JPEG
/* Annex-B 访问单元里是否包含 IDR 片(NAL type 5) */
static int is_h264_idr(const u8 *data, u32 len)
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
#endif

static void uvc_pipeline_thread(void *arg)
{
    int ret;
    buf_pool_t *pool = NULL;
#ifdef CONFIG_NET_JPEG
    vdec_t vdec = {0};
    vpss_t vpss = {0};
    venc_t venc = {0};
    mpi_video_frame_info_t vdec_yuv = {0};
    mpi_video_frame_info_t vpss_yuv = {0};
    mpi_stream_t           enc_jpeg = {0};
#endif
    u8  *raw = NULL;
    u32 raw_len = 0;
    u32 raw_ts = 0;
    u8  is_h264 = 0;

    (void)arg;

#ifdef CONFIG_NET_JPEG
    printf(TAG " === UVC JPEG Pipeline: VDEC->VPSS->VENC->{AVI,STREAM} ===\n");
#else
    printf(TAG " === UVC H264 Pipeline: passthrough -> {MOV,STREAM} ===\n");
#endif

    ret = buf_pool_init(&pool);
    if (ret) {
        return;
    }

#if 0
    /* 动态获取摄像头实际分辨率 */
    int rw = UVC_JPEG_WIDTH, rh = UVC_JPEG_HEIGHT;
    uvc_host_get_cur_resolution(&rw, &rh);
    g_last_width  = rw;
    g_last_height = rh;
    printf(TAG "resolution=%dx%d\n", rw, rh);
#endif

#ifdef CONFIG_NET_JPEG
    ret = vdec_create(&vdec, (u32)g_last_width * g_last_height * 2);
    if (ret) {
        goto e1;
    }
    ret = vpss_create(&vpss, (u16)g_last_width, (u16)g_last_height, UVC_JPEG_FPS);
    if (ret) {
        goto e2;
    }
    ret = venc_create(&venc, (u16)g_last_width, (u16)g_last_height, UVC_JPEG_FPS);
    if (ret) {
        goto e3;
    }

    osd_start(vpss.grp, vpss.chn);
#endif

    /* 摄像头开始收数据 */
    extern void uvc_host_set_target_reso(u16 width, u16 height);
    uvc_host_set_target_reso(g_last_width, g_last_height);
    uvc_host_start_camera();
    printf(TAG " === Pipeline running ===\n");

    while (!g_pipeline_exit) {
        /* 音频帧比视频帧产出快(500ms 块 vs 33ms 帧), 每轮先排空;
         * 同时统计实际帧率(预览/推流期间也统计, 开录时给 AVI 头用) */
        rec_audio_flush();
        update_meas_fps();

        if (!g_rec_active && !g_stream_active) {
            os_time_dly(100);
            continue;
        }

        if (buf_pool_get_frame(pool, &raw, &raw_len, &is_h264, &raw_ts, 500)) {
            os_time_dly(1);
            continue;
        }

#ifdef CONFIG_NET_JPEG
        if (vdec_decode(&vdec, raw, raw_len, &vdec_yuv, VDEC_TIMEOUT_MS)) {
            buf_pool_unlock(pool, raw);
            continue;
        }
        buf_pool_unlock(pool, raw);

        ret = vpss_send(&vpss, &vdec_yuv, VPSS_TIMEOUT_MS);
        mpi_vdec_release_frame(vdec.chn, &vdec_yuv);
        if (ret) {
            continue;
        }

        ret = vpss_get_frame(&vpss, &vpss_yuv, VPSS_TIMEOUT_MS);
        if (ret) {
            continue;
        }

        ret = venc_encode(&venc, &vpss_yuv, &enc_jpeg, VENC_TIMEOUT_MS);
        vpss_release_frame(&vpss, &vpss_yuv);
        if (ret) {
            continue;
        }

        if (g_rec_active && g_avi.avi) {
            mux_lock();
            if (g_rec_active && g_avi.avi) {
                avi_write(&g_avi, (const u8 *)enc_jpeg.addr, enc_jpeg.len, raw_ts);
            }
            mux_unlock();
        }
        if (g_stream_active && g_net) {
            net_rt_send_frame(g_net, (u8 *)enc_jpeg.addr, enc_jpeg.len, JPEG_TYPE_VIDEO);
        }
        mpi_venc_release_stream(venc.chn, &enc_jpeg);
#else
        /* H264 path: passthrough to net + libmov MOV recording */
        {
            static u8 h264_rec_wait_idr;

            /* 开录后等带 SPS/PPS 的 IDR, 写成功后才进入 writing 状态 */
            if (!g_rec_active) {
                h264_rec_wait_idr = 0;
            } else if (h264_rec_wait_idr == 0) {
                h264_rec_wait_idr = 1;
            }

            if (g_rec_active && h264_rec_wait_idr == 1) {
                if (is_h264_idr(raw, raw_len) &&
                    mov_rec_write(raw, raw_len, raw_ts) == 0) {
                    h264_rec_wait_idr = 2;
                    /* 视频首帧写入后再启动音频, 音画从同一起点开始 */
                    mux_lock();
                    if (g_rec_active) {
                        rec_audio_start_locked();
                    }
                    mux_unlock();
                }
            } else if (g_rec_active && h264_rec_wait_idr == 2) {
                mov_rec_write(raw, raw_len, raw_ts);
            }
        }
        if (g_stream_active && g_net) {
            net_rt_send_frame(g_net, raw, raw_len, H264_TYPE_VIDEO);
        }
        buf_pool_unlock(pool, raw);
#endif
    }

    /* 管线退出时若还在录像, 正常收尾, 避免容器/音频句柄泄漏 */
    if (g_rec_active) {
        mpi_video_net_stop_rec();
    }

    printf(TAG " === Pipeline exit: AVI=%u/%ub NET: f=%u b=%u cb=%u drop=%u ===\n",
           g_avi.frames, g_avi.bytes,
           g_net ? g_net->frames : 0, g_net ? g_net->bytes : 0,
           g_cb_cnt, pool->drop_cnt);

#ifdef CONFIG_NET_JPEG
    osd_stop();
    venc_destroy(&venc);
e3:
    vpss_destroy(&vpss);
e2:
    vdec_destroy(&vdec);
e1:
#endif
    buf_pool_deinit(pool);
    printf(TAG " === Pipeline thread exit ===\n");
}

/* ---- Internal helpers ---- */

static int pipeline_start(void)
{
    if (g_pipeline_pid) {
        return 0;
    }
    if (!g_mux_ready) {
        os_mutex_create(&g_mux_mutex);
        g_mux_ready = 1;
    }
    g_pipeline_exit = 0;
    if (thread_fork("uvc_jpeg_pipe", 20, 8192, 20,
                    &g_pipeline_pid, uvc_pipeline_thread, NULL)) {
        printf(TAG " pipeline thread fork fail\n");
        if (g_mux_ready) {
            os_mutex_del(&g_mux_mutex, OS_DEL_ALWAYS);
            g_mux_ready = 0;
        }
        return -1;
    }
    return 0;
}

static void pipeline_stop(void)
{
    if (!g_pipeline_pid) {
        return;
    }
    if (g_rec_active) {
        mpi_video_net_stop_rec();   /* 先正常收尾容器/音频再杀线程 */
    }
    g_stream_active = 0;
    g_pipeline_exit = 1;
    thread_kill(&g_pipeline_pid, KILL_WAIT);
    g_pipeline_pid = 0;
    if (g_mux_ready) {
        os_mutex_del(&g_mux_mutex, OS_DEL_ALWAYS);
        g_mux_ready = 0;
    }
}

static int stream_start(const char *udp_path, u32 abr, u32 fps)
{
    if (g_stream_active) {
        return 0;
    }
    if (!g_pipeline_pid && pipeline_start()) {
        return -1;
    }
    g_net = net_open(udp_path, abr, fps);
    if (!g_net) {
        return -1;
    }
    g_stream_active = 1;
    printf(TAG " [STREAM] start: %s abr=%u fps=%u\n", udp_path, abr, fps);
    return 0;
}

static void stream_stop(void)
{
    if (!g_stream_active) {
        return;
    }
    g_stream_active = 0;
    net_close(g_net);
    g_net = NULL;
    printf(TAG " [STREAM] stop\n");
}

/* ============================================================================
 * 对外 API
 * ============================================================================ */

int mpi_video_net_open_stream(const char *path, int w, int h, int fps, int abr)
{
    /* cache params */
    if (path && path[0]) {
        strncpy(g_last_path, path, sizeof(g_last_path) - 1);
        g_last_path[sizeof(g_last_path) - 1] = '\0';
    }
    g_last_width = w;
    g_last_height = h;
    g_last_fps = fps;
    g_last_abr = abr;

    return stream_start(path, (u32)abr, (u32)fps);
}

int mpi_video_net_close_stream(void)
{
    stream_stop();
    return 0;
}

int mpi_video_net_get_status(void)
{
    return g_stream_active;
}

const char *mpi_video_net_get_last_path(void)
{
    return g_last_path;
}

int mpi_video_net_get_last_params(int *w, int *h, int *fps, int *abr)
{
    if (w)  {
        *w   = g_last_width;
    }
    if (h)  {
        *h   = g_last_height;
    }
    if (fps) {
        *fps = g_last_fps;
    }
    if (abr) {
        *abr = g_last_abr;
    }
    return 0;
}

/* ---- UVC camera info queries ---- */

int mpi_video_net_get_uvc_resolution(int *w, int *h)
{
    int ret = uvc_host_get_cur_resolution(w, h);
    if (ret < 0) {
        if (w) {
            *w = g_last_width;
        }
        if (h) {
            *h = g_last_height;
        }
    }
    return ret;
}

int mpi_video_net_get_reso_count(void)
{
    return uvc_host_get_reso_count();
}

int mpi_video_net_get_reso_by_index(int index, int *w, int *h)
{
    u16 width = 0, height = 0;
    int ret = uvc_host_get_reso_by_index(index, &width, &height);
    if (ret == 0) {
        if (w) {
            *w = width;
        }
        if (h) {
            *h = height;
        }
    }
    return ret;
}

/* ---- file naming: DCIM/2/VID_0001.ext, auto-increment ---- */
#define REC_BASE_DIR   CONFIG_STORAGE_PATH"/C/"CONFIG_REC_DIR_1  /* DCIM/2 */

static int rec_file_next_index(const char *ext)
{
    int max_idx = 0;
    /* fscan pattern: "-tAVI" or "-tMP4" */
    char pattern[8];
    int plen = 0;
    pattern[plen++] = '-';
    pattern[plen++] = 't';
    {
        const char *e = ext;
        while (*e) {
            pattern[plen++] = *e++;
        }
    }
    pattern[plen] = '\0';

    struct vfscan *fs = fscan(REC_BASE_DIR, pattern, 1);
    if (fs) {
        FILE *fp;
        while ((fp = fselect(fs, FSEL_NEXT_FILE, 0)) != NULL) {
            char name[64] = {0};
            fget_name(fp, (u8 *)name, sizeof(name));
            if (strncmp(name, "VID_", 4) == 0) {
                int idx = atoi(name + 4);
                if (idx > max_idx) {
                    max_idx = idx;
                }
            }
            fclose(fp);
        }
        fscan_release(fs);
    }
    return max_idx + 1;
}

static void rec_file_build_path(char *out, int out_size, const char *ext)
{
    int idx = rec_file_next_index(ext);
    snprintf(out, out_size, REC_BASE_DIR"/VID_%04d.%s", idx, ext);
}

/* recording: JPEG→AVI(MJPG), H264→MOV via libmov */
int mpi_video_net_start_rec(const char *path)
{
    int fps;

    if (g_rec_active) {
        return 0;
    }
    if (!g_pipeline_pid && pipeline_start()) {
        return -1;
    }

    /* auto-generate filename: DCIM/2/VID_0001.avi or .mp4 */
    (void)path;
#ifdef CONFIG_NET_JPEG
    rec_file_build_path(g_last_path, sizeof(g_last_path), "avi");
#else
    rec_file_build_path(g_last_path, sizeof(g_last_path), "mp4");
#endif

    /* AVI 按"帧数/帧率"推算播放时长, 帧率用实测摄像头帧率;
     * 没有实测值(刚进模块就开录)才退回请求帧率 */
    fps = (int)g_meas_fps;
    if (fps < 10 || fps > 60) {
        fps = (g_last_fps >= 10 && g_last_fps <= 60) ? g_last_fps : UVC_JPEG_FPS;
    }

    mux_lock();
    g_audio_track_added = 0;
    g_audio_delta_valid = 0;
    g_audio_last_ts = 0;
    g_audio_frames = 0;
    g_audio_drops = 0;
#ifdef CONFIG_NET_JPEG
    if (avi_open(&g_avi, g_last_path, (u16)g_last_width, (u16)g_last_height,
                 (u32)fps) != 0) {
        mux_unlock();
        return -1;
    }
    g_rec_active = 1;
    /* JPEG 帧随时到达, 建完 AVI 头就启动 PCM 音频 */
    rec_audio_start_locked();
#else
    mov_rec_init(g_last_path, (u16)g_last_width, (u16)g_last_height, (u32)fps);
    if (!g_mov_muxer) {
        mux_unlock();
        return -1;
    }
    g_rec_active = 1;
    /* AAC 音频在 pipeline 写入首个 IDR 后再启动, 避免白录等 IDR 的音频 */
#endif
    mux_unlock();

    printf(TAG " [REC] start: %s %dx%d@%d\n", g_last_path, g_last_width, g_last_height, fps);
    return 0;
}

void mpi_video_net_stop_rec(void)
{
    if (!g_rec_active) {
        return;
    }

    /* 先停采集(PCM 尾巴入队), 再排空队列写进容器, 最后关文件 */
    mux_lock();
    rec_audio_stop_feed();
    mux_unlock();
    rec_audio_flush();

    g_rec_active = 0;

    mux_lock();
    rec_audio_close_locked();
#ifdef CONFIG_NET_JPEG
    avi_close(&g_avi);
#else
    mov_rec_finish();
#endif
    mux_unlock();

    printf(TAG " [REC] stop: audio f=%u d=%u\n",
           (unsigned)g_audio_frames, (unsigned)g_audio_drops);
}

int mpi_video_net_get_rec_status(void)
{
    return g_rec_active;
}

/* ---- libmov MP4 muxer (H264 path) ---- */

void mov_rec_init(const char *path, u16 w, u16 h, u32 fps)
{
    if (g_mov_muxer) {
        return;
    }
    g_mov_frames   = 0;
    g_mov_base_ts  = 0;
    g_mov_last_ts  = 0;
    g_mov_w        = w;
    g_mov_h        = h;
    g_mov_avcc_len = 0;

    /* 从路径提取 sd 设备名，永久禁用低功耗 */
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

    g_mov_muxer = mp4_muxer_open(path, 0);
    if (g_mov_muxer) {
        printf(TAG " [MOV] opened %s %dx%d@%d\n", path, w, h, fps);
    } else {
        printf(TAG " [MOV] open failed\n");
    }
}

/* Annex-B -> AVCC 转换上下文: 缓存 SPS/PPS 用于建 avcC,
 * 同时把每个 NAL 改写成 4 字节大端长度前缀写进 out. */
typedef struct {
    u8  *out;
    u32 out_len;
    u32 out_size;
    u8  sps[256];
    u32 sps_len;
    u8  pps[128];
    u32 pps_len;
    u8  vcl;
    u8  overflow;
} net_avcc_ctx_t;

static void net_avcc_nalu_cb(void *param, const u8 *nalu, size_t bytes)
{
    net_avcc_ctx_t *ctx = (net_avcc_ctx_t *)param;
    u8 type;

    if (!ctx || !nalu || bytes < 1) {
        return;
    }
    type = nalu[0] & 0x1F;
    if (type == 7) {
        if (bytes <= sizeof(ctx->sps)) {
            memcpy(ctx->sps, nalu, bytes);
            ctx->sps_len = (u32)bytes;
        }
    } else if (type == 8) {
        if (bytes <= sizeof(ctx->pps)) {
            memcpy(ctx->pps, nalu, bytes);
            ctx->pps_len = (u32)bytes;
        }
    } else if (type != 1 && type != 5) {
        return;     /* AUD/SEI 等非 VCL NAL 丢弃 */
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
        ctx->vcl = 1;   /* 关键帧标志由实际 NAL 类型决定 */
    }
}

/* build avcC extra_data from SPS+PPS */
static u32 mov_build_avcc(u8 *out, const u8 *sps, u32 sps_len, const u8 *pps, u32 pps_len)
{
    u8 *p = out;
    *p++ = 1;                                         /* configurationVersion */
    *p++ = sps_len >= 4 ? sps[1] : 66;                /* AVCProfileIndication */
    *p++ = sps_len >= 4 ? sps[2] : 0;                 /* profile_compatibility */
    *p++ = sps_len >= 4 ? sps[3] : 30;                /* AVCLevelIndication */
    *p++ = 0xFF;                                      /* 6 bits reserved + lengthSizeMinusOne=3 */
    *p++ = 0xE1;                                      /* 3 bits reserved + numOfSequenceParameterSets=1 */
    *p++ = (u8)(sps_len >> 8);                        /* SPS length */
    *p++ = (u8)(sps_len & 0xFF);
    memcpy(p, sps, sps_len);
    p += sps_len;
    *p++ = 1;                                         /* numOfPictureParameterSets=1 */
    *p++ = (u8)(pps_len >> 8);                        /* PPS length */
    *p++ = (u8)(pps_len & 0xFF);
    memcpy(p, pps, pps_len);
    p += pps_len;
    return (u32)(p - out);
}

int mov_rec_write(const u8 *data, u32 len, u32 ts_ms)
{
    net_avcc_ctx_t ctx;
    u32 need, ts;
    int ret = -1;

    if (!g_mov_muxer || !data || !len) {
        return -1;
    }

    mux_lock();
    if (!g_mov_muxer) {     /* 等锁期间 stop 可能已关掉 muxer */
        goto out;
    }

    /* 3 字节起始码换成 4 字节长度前缀时最多多 1 字节/NAL, 预留余量 */
    need = len + 256;
    if (g_mov_out_size < need) {
        u8 *out = (u8 *)libmov_realloc(g_mov_out, need);
        if (!out) {
            printf(TAG " [MOV] out buf alloc %u fail\n", (unsigned)need);
            goto out;
        }
        g_mov_out = out;
        g_mov_out_size = need;
    }

    memset(&ctx, 0, sizeof(ctx));
    ctx.out      = g_mov_out;
    ctx.out_size = g_mov_out_size;
    mpeg4_h264_annexb_nalu(data, len, net_avcc_nalu_cb, &ctx);

    if (ctx.overflow) {
        printf(TAG " [MOV] avcc overflow, len=%u\n", (unsigned)len);
        goto out;
    }
    if (ctx.out_len == 0) {
        goto out;       /* 本帧没有 VCL NAL */
    }

    /* lazy init: 首帧必须带 SPS/PPS 才能建 avcC; 没有就丢弃, 等下一帧 */
    if (g_mov_avcc_len == 0) {
        if (ctx.sps_len == 0 || ctx.pps_len == 0) {
            goto out;
        }
        g_mov_avcc_len = mov_build_avcc(g_mov_avcc, ctx.sps, ctx.sps_len,
                                        ctx.pps, ctx.pps_len);
        if (mp4_muxer_add_video(g_mov_muxer, MP4_MUXER_OBJECT_H264,
                                g_mov_w, g_mov_h, g_mov_avcc, g_mov_avcc_len) != 0) {
            g_mov_avcc_len = 0;
            goto out;
        }
    }

    /* 真实时间戳: 以首个写入帧为 0 点, 后续帧按到达时间差生成 PTS,
     * 录下的时长/帧率才与摄像头实际输出一致 */
    if (g_mov_frames == 0) {
        g_mov_base_ts = ts_ms;
        g_mov_last_ts = 0;
    }
    {
        int off_ms = jiffies_msec2offset(g_mov_base_ts, ts_ms);

        ts = (off_ms > 0) ? (u32)off_ms : 0;
    }
    if (ts <= g_mov_last_ts) {
        ts = g_mov_last_ts + 1;     /* 同一毫秒两帧: 保证单调递增 */
    }
    g_mov_last_ts = ts;
    if (mp4_muxer_write_video(g_mov_muxer, g_mov_out, ctx.out_len, ts, ts,
                              ctx.vcl == 1 ? MOV_AV_FLAG_KEYFRAME : 0) != 0) {
        goto out;
    }
    g_mov_frames++;
    ret = 0;
out:
    mux_unlock();
    return ret;
}

void mov_rec_finish(void)
{
    if (!g_mov_muxer) {
        return;
    }
    mp4_muxer_close(g_mov_muxer);
    g_mov_muxer = NULL;
    if (g_mov_out) {
        libmov_free(g_mov_out);
        g_mov_out = NULL;
        g_mov_out_size = 0;
    }
    printf(TAG " [MOV] done: %u frames\n", g_mov_frames);
}

#else
/* no camera defined */

int mpi_video_net_open_stream(const char *path, int w, int h, int fps, int abr)
{
    (void)path;
    (void)w;
    (void)h;
    (void)fps;
    (void)abr;
    return -1;
}

int mpi_video_net_close_stream(void)
{
    return -1;
}
int mpi_video_net_get_status(void)
{
    return 0;
}
const char *mpi_video_net_get_last_path(void)
{
    return "";
}
int mpi_video_net_get_last_params(int *w, int *h, int *fps, int *abr)
{
    if (w) {
        *w = 640;
    }
    if (h) {
        *h = 480;
    }
    if (fps) {
        *fps = 25;
    }
    if (abr) {
        *abr = 2000;
    }
    return 0;
}

int  mpi_video_net_start_rec(const char *path)
{
    (void)path;
    return -1;
}
void mpi_video_net_stop_rec(void) {}
int  mpi_video_net_get_rec_status(void)
{
    return 0;
}

int mpi_video_net_get_uvc_resolution(int *w, int *h)
{
    if (w) {
        *w = 640;
    }
    if (h) {
        *h = 480;
    }
    return -1;
}

int mpi_video_net_get_reso_count(void)
{
    return 0;
}

int mpi_video_net_get_reso_by_index(int index, int *w, int *h)
{
    (void)index;
    if (w) {
        *w = 0;
    }
    if (h) {
        *h = 0;
    }
    return -1;
}

#endif /* TCFG_CAMERA_DVP_ENABLE / TCFG_HOST_UVC_ENABLE */

#endif /* TCFG_WIFI_NET_ENABLE */
