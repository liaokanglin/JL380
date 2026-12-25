/*
 * app_camera 媒体层的 UVC(USB host 摄像头)数据源。
 *
 * MJPEG 摄像头数据流:
 *   UVC MJPEG --ISR 帧回调--> 帧池 --feed 线程-->
 *   mpi_vdec_send_stream(JPEG, 行模式) --bind--> VPSS 组
 *
 * H264 摄像头数据流:
 *   UVC Annex-B --ISR 帧回调--> 帧池 --feed 线程--> MP4 直通(录像)/
 *   原始 IDR(拍照)。H264 预览需要软解, 默认关闭, 见 CAM_UVC_H264_PREVIEW_ENABLE。
 *
 * ctx->vpss_grp 是显示、网络等"需要解码帧"的通路的交接点, 各通路把自己的
 * 通道挂到该组上。UVC H264 直通的录像/拍照直接消费摄像头原始码流,
 * 不解码也不依赖该组。
 */

#include "app_config.h"
#include "system/includes.h"

#if (TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE)

#include "app_camera_mpi_priv.h"
#include "host_uvc.h"
#include "cam_uvc_jpeg_check.h"
#include "fs/fs.h"

extern uint32_t timer_get_ms(void);

/* 采集帧池的 MJPEG 帧尺寸上限。VGA 帧通常为 30~85KB(手持+灯光测试场景
 * 实测 64~84.5KB), 720p 帧为 100~300KB。帧池放在 PSRAM: dashboard 的 SRAM
 * 池约 530KB, 连一个 384KB 的槽位都放不下。
 *
 * VGA 按 30fps 运行时 feed 线程每帧只有 33ms。SD 卡写入(FAT 元数据)可能
 * 卡顿 100~150ms, 会占满 4 个 VGA 槽位(512KB, 约 136ms)并丢掉几帧;
 * 加深帧池可以避免但会占用更多 PSRAM, 本产品接受偶发丢帧。720p 码流为
 * 10fps, 每个槽位 384KB, 两个槽位即可。 */
#define CAM_UVC_FRAME_SIZE_VGA      (128 * 1024)
#define CAM_UVC_FRAME_SIZE_HD       (384 * 1024)
#define CAM_UVC_FRAME_NUM_VGA       4
#define CAM_UVC_FRAME_NUM_HD        2
#define CAM_UVC_FRAME_BUF_EXTRA     1024    /* 分块环之外的 JPEG 解码暂存 */
/* JPEG 解码器一次只处理一个水平分块; 缓冲放两个分块,
 * 一个供解码器填充, 另一个供绑定的 VPSS 取走。 */
#define CAM_UVC_VDEC_LINE_CNT       16
#define CAM_UVC_VDEC_CACHE_LINES    (CAM_UVC_VDEC_LINE_CNT * 2)
#define CAM_UVC_POOL_WAIT_MS        500
#define CAM_UVC_PROBE_WAIT_MS       3000
#define CAM_UVC_PROBE_SLICE_MS      100     /* 拔线在一个时间片内可被发现 */
#define CAM_UVC_PROBE_RETRY         5       /* 开流后的前几帧可能不完整 */
#define CAM_UVC_READY_POLL_TICK     1       /* 系统 tick, 10ms */
#define CAM_UVC_READY_WAIT_CNT      500     /* feed 线程就绪最多等待约 5s */
#define CAM_UVC_CLOSE_WAIT_CNT      100     /* feed 线程自行退出最多等待约 1s */
#define CAM_UVC_SINK_POLL_TICK      1       /* 系统 tick, 10ms */
#define CAM_UVC_SINK_WAIT_CNT       200     /* 等下游通道启动, 约 2s */
#define CAM_UVC_DEFAULT_WIDTH       1280
#define CAM_UVC_DEFAULT_HEIGHT      720
#define CAM_UVC_FEED_THREAD_PRIO    20
/* 任务栈从共享的 256KB 栈堆(TCFG_TOTAL_STACK_HEAP_SIZE)中分配,
 * 因此 MJPEG 直通线程只申请写 VENC 所需的栈; H264 需要给 libmov 的
 * MP4 muxer 留出更大的栈。单位为 4 字节。 */
#define CAM_UVC_FEED_THREAD_STACK_MJPEG  4096   /* 16KB */
#define CAM_UVC_FEED_THREAD_STACK_H264   8192   /* 32KB */
#define CAM_UVC_FEED_THREAD_QUEUE   20
#define CAM_UVC_PHOTO_TIMEOUT_MS    8000
#define CAM_UVC_RESTART_GAP_MS      3000
#define CAM_UVC_PHOTO_NAME_MAX      128
#define CAM_UVC_PHOTO_WARMUP_MS     2500
#define CAM_UVC_PHOTO_BAD_MAX       3
#ifndef CAM_UVC_H264_PREVIEW_ENABLE
#define CAM_UVC_H264_PREVIEW_ENABLE 0
#endif
#define CAM_UVC_H264_STREAM_BUF     (64 * 1024)   /* 未完整的访问单元尾部余量 */
#define CAM_UVC_H264_FRAME_EXTRA    (64 * 1024)   /* 在一帧 NV12 输出之上的额外余量 */

/* 帧池在 PSRAM 上是 cacheable 的: CPU memcpy 进槽位只更新 D-cache。写 SD
 * 走 FAT 的 XSDC DMA, DMA 绕过 D-cache 直接读 PSRAM, 不先回写就会把旧数
 * 据写进卡里。AVI 录像由 plat_write() 内的 AVI_FLUSH_CACHE 兜底, 拍照是
 * 直写文件, 必须自己 flush, 否则 JPEG 中段花屏(实测 62% 字节与真实帧不符)。 */
#if TCFG_PSRAM_DEV_ENABLE
#include "asm/psram_api.h"
#define CAM_UVC_FLUSH_CACHE(p, n)   psram_flush_cache((void *)(p), (u32)(n))
#else
#define CAM_UVC_FLUSH_CACHE(p, n)   do { } while (0)
#endif

static void *cam_uvc_frame_alloc(uint32_t size)
{
#if TCFG_PSRAM_DEV_ENABLE
    return malloc_psram(size);
#else
    return malloc(size);
#endif
}

static void cam_uvc_frame_free(void *ptr)
{
#if TCFG_PSRAM_DEV_ENABLE
    free_psram(ptr);
#else
    free(ptr);
#endif
}

static int cam_uvc_frame_is_hd(uint16_t width, uint16_t height)
{
    return (uint32_t)width * height > 640u * 480u;
}

static uint32_t cam_uvc_frame_slot_size(uint16_t width, uint16_t height)
{
    return cam_uvc_frame_is_hd(width, height) ? CAM_UVC_FRAME_SIZE_HD
           : CAM_UVC_FRAME_SIZE_VGA;
}

static int cam_uvc_frame_count(uint16_t width, uint16_t height)
{
    return cam_uvc_frame_is_hd(width, height) ? CAM_UVC_FRAME_NUM_HD
           : CAM_UVC_FRAME_NUM_VGA;
}

struct cam_uvc_frame {
    uint8_t *data;
    uint32_t capacity;
    volatile uint32_t len;
    volatile uint8_t ready;   /* ISR 回调置位, 消费端清除 */
    volatile uint8_t locked;  /* 消费端持有, ISR 不会访问 */
};

/* UVC 源模块级状态。UVC 驱动只提供不带私有参数的全局帧回调, 因此在这里
 * 记录所属上下文; 同时只支持一路摄像头。 */
static struct {
    app_camera_handle_t ctx;    /* 当前打开的相机上下文, 未打开为 NULL */
    /* 上一次 STREAMOFF 的时刻, 用于保证两次起流之间有足够的静默时间
     * (见 CAM_UVC_RESTART_GAP_MS)。 */
    uint32_t last_stop_ms;
} s_uvc;

/* 热插拔监听。回调运行在 USB 设备管理任务中,
 * 只能把事件转交给拥有预览状态的任务。 */
static OS_MUTEX s_cam_uvc_plug_mutex;
static app_camera_uvc_plug_cb_t s_cam_uvc_plug_cb;

static int cam_uvc_plug_mutex_init(void)
{
    os_mutex_create(&s_cam_uvc_plug_mutex);
    return 0;
}
late_initcall(cam_uvc_plug_mutex_init);

/* 调试: 帧回调漏斗统计, 打开失败时打印, 用于确认帧是没到回调还是被回调
 * 丢弃(类型不匹配/无空闲槽位/超容量)。 */
static struct {
    u32 enter;
    u32 bad;            /* 上下文/数据为空或码流类型不匹配 */
    u32 noframes;       /* 帧池尚未分配 */
    u32 noslot;         /* 没有空闲槽位 */
    u32 toobig;         /* 超过槽位容量 */
    u32 ok;
} g_camcb_stat;

static void cam_uvc_frame_cb_dump(void)
{
    printf("[CAMCB] enter=%u bad=%u noframes=%u noslot=%u toobig=%u ok=%u\n",
           (unsigned)g_camcb_stat.enter, (unsigned)g_camcb_stat.bad,
           (unsigned)g_camcb_stat.noframes, (unsigned)g_camcb_stat.noslot,
           (unsigned)g_camcb_stat.toobig, (unsigned)g_camcb_stat.ok);
    memset(&g_camcb_stat, 0, sizeof(g_camcb_stat));
}

/*
 * 帧回调, 在 USB 接收上下文(中断)中调用。
 *
 * 不能分配内存或阻塞: 槽位都是预分配的, 放不下的帧(或所有槽位都忙时的帧)
 * 直接丢弃。截断超长帧会破坏 JPEG 数据, 因此整帧丢弃。
 */
static void cam_uvc_frame_cb(const u8 *data, u32 len, u8 is_h264)
{
    app_camera_handle_t ctx = s_uvc.ctx;
    struct cam_uvc_frame *frames;
    struct cam_uvc_frame *slot = NULL;
    int i;

    g_camcb_stat.enter++;

    /* 帧池只按一种码流类型分配; 会话中切换类型的摄像头会送来
     * 消费端无法正确解释的帧, 直接丢弃。 */
    if (ctx == NULL || data == NULL || len == 0 ||
        is_h264 != (ctx->uvc_is_h264 ? 1u : 0u)) {
        g_camcb_stat.bad++;
        return;
    }

    frames = (struct cam_uvc_frame *)ctx->uvc_frames;
    if (frames == NULL) {
        g_camcb_stat.noframes++;
        return;
    }

    /* 正在被消费的槽位 locked 为 1 而 ready 为 0, 不会被这里占用;
     * 已有待处理帧的槽位会被 ready 检查跳过。 */
    for (i = 0; i < ctx->uvc_frame_num; i++) {
        if (frames[i].locked == 0 && frames[i].ready == 0) {
            slot = &frames[i];
            break;
        }
    }
    if (slot == NULL) {
        g_camcb_stat.noslot++;
        return;
    }
    if (len > slot->capacity) {
        g_camcb_stat.toobig++;
        return;
    }

    memcpy(slot->data, data, len);
    slot->len = len;
    slot->ready = 1;
    g_camcb_stat.ok++;
    os_sem_post(&ctx->uvc_frame_sem);
}

/*
 * 分配帧池并注册帧回调。注册放在这里, 由 cam_uvc_pool_deinit() 对称注销。
 */
static int cam_uvc_pool_init(app_camera_handle_t ctx)
{
    struct cam_uvc_frame *frames;
    uint32_t slot_size;
    int frame_num;
    int i;

    slot_size = cam_uvc_frame_slot_size(ctx->uvc_width, ctx->uvc_height);
    frame_num = cam_uvc_frame_count(ctx->uvc_width, ctx->uvc_height);

    frames = (struct cam_uvc_frame *)calloc(frame_num, sizeof(*frames));
    if (frames == NULL) {
        return -1;
    }

    for (i = 0; i < frame_num; i++) {
        frames[i].data = (uint8_t *)cam_uvc_frame_alloc(slot_size);
        if (frames[i].data == NULL) {
            printf("cam_uvc: frame slot %d alloc failed\n", i);
            goto err_free;
        }
        frames[i].capacity = slot_size;
    }

    ctx->uvc_frames = frames;
    ctx->uvc_frame_num = frame_num;

    uvc_host_frame_cb_register(cam_uvc_frame_cb);

    return 0;

err_free:
    for (i = 0; i < frame_num; i++) {
        if (frames[i].data != NULL) {
            cam_uvc_frame_free(frames[i].data);
        }
    }
    free(frames);

    return -1;
}

static void cam_uvc_pool_deinit(app_camera_handle_t ctx)
{
    struct cam_uvc_frame *frames = (struct cam_uvc_frame *)ctx->uvc_frames;
    int i;

    if (frames == NULL) {
        return;
    }

    /* 先停帧源: 回调仍可能运行时释放槽位会造成 use-after-free */
    uvc_host_frame_cb_register(NULL);

    for (i = 0; i < ctx->uvc_frame_num; i++) {
        if (frames[i].data != NULL) {
            cam_uvc_frame_free(frames[i].data);
        }
    }
    free(frames);

    ctx->uvc_frames = NULL;
    ctx->uvc_frame_num = 0;
}

static int cam_uvc_pool_get(app_camera_handle_t ctx, uint8_t **data, uint32_t *len,
                            int timeout_ms)
{
    struct cam_uvc_frame *frames = (struct cam_uvc_frame *)ctx->uvc_frames;
    int ticks;
    int i;

    /* os_sem_pend() 的单位是 10ms tick 而不是毫秒,
     * 直接传毫秒值会让 feed 线程等待十倍时长。 */
    ticks = (timeout_ms + 9) / 10;
    if (ticks <= 0) {
        ticks = 1;
    }
    if (os_sem_pend(&ctx->uvc_frame_sem, ticks) != 0) {
        return -1;
    }

    for (i = 0; i < ctx->uvc_frame_num; i++) {
        if (frames[i].ready != 0 && frames[i].locked == 0) {
            frames[i].locked = 1;
            frames[i].ready = 0;
            *data = frames[i].data;
            *len = frames[i].len;
            return 0;
        }
    }

    return -1;
}

static void cam_uvc_pool_put(app_camera_handle_t ctx, const uint8_t *data)
{
    struct cam_uvc_frame *frames = (struct cam_uvc_frame *)ctx->uvc_frames;
    int i;

    for (i = 0; i < ctx->uvc_frame_num; i++) {
        if (frames[i].data == data) {
            frames[i].locked = 0;
            return;
        }
    }
}

/* 带在线检测的 cam_uvc_pool_get(): 摄像头拔出后不再 post 信号量,
 * 普通等待会一直等到超时; 这里按短时间片轮询, 一旦离线立即返回。
 * 拔线瞬间收到的帧会归还帧池。 */
static int cam_uvc_pool_get_live(app_camera_handle_t ctx, uint8_t **data,
                                 uint32_t *len, int timeout_ms)
{
    int waited = 0;

    while (waited < timeout_ms) {
        int slice = timeout_ms - waited;

        if (slice > CAM_UVC_PROBE_SLICE_MS) {
            slice = CAM_UVC_PROBE_SLICE_MS;
        }
        if (cam_uvc_pool_get(ctx, data, len, slice) == 0) {
            if (uvc_host_online() >= 0) {
                return 0;
            }
            cam_uvc_pool_put(ctx, *data);
            *data = NULL;
            return -1;
        }
        if (uvc_host_online() < 0 || ctx->uvc_feed_thread_exit_flag) {
            return -1;
        }
        waited += slice;
    }

    return -1;
}

/* feed 线程是否需要为显示通路解码。H264 直通(仅录像/拍照)完全不需要解码器。 */
static int cam_uvc_preview_active(app_camera_handle_t ctx)
{
    return !ctx->uvc_is_h264 || CAM_UVC_H264_PREVIEW_ENABLE;
}

/* BR33 的 IMC 源 UB 共 320 个单位, 每个单位放 4 个 YUV 像素, 即 VPSS 源宽
 * 上限 1280。超过该宽度的源(如 1080p MJPEG)建组会触发
 * MPI_IMC_UB_MAX_OFFSET 断言, 只能跳过解码通路, 仅保留原始拍照/录像。 */
#if defined CONFIG_CPU_BR33
#define CAM_UVC_VPSS_MAX_SRC_WIDTH  1280
#endif

static int cam_uvc_vpss_src_supported(app_camera_handle_t ctx,
                                      const mpi_vdec_probe_info_t *probe)
{
#if defined CONFIG_CPU_BR33
    uint16_t src_width = ctx->uvc_is_h264 ? probe->width : probe->align_width;

    return src_width <= CAM_UVC_VPSS_MAX_SRC_WIDTH;
#else
    (void)ctx;
    (void)probe;

    return 1;
#endif
}

/* Annex-B 访问单元中是否包含 IDR 片(NAL type 5)。IDR 是解码器唯一可以
 * (重新)开始的点, 也是唯一能安全保存为 H264 照片的帧。 */
static int cam_uvc_is_idr(const uint8_t *data, uint32_t len)
{
    uint32_t i;

    for (i = 0; i + 4u < len; i++) {
        if (data[i] == 0x00 && data[i + 1u] == 0x00 && data[i + 2u] == 0x01 &&
            (data[i + 3u] & 0x1f) == 5) {
            return 1;
        }
    }

    return 0;
}

/*
 * 拍照帧是否可用于保存(MJPEG)。USB 侧偶发丢/多 512B 数据块, 熵编码数据
 * 错位后帧尾(M-CU 行)花屏, 只看标记位发现不了; 这里按 Huffman 表把整帧
 * 扫一遍, 结构不完整就丢弃等下一帧。H264 由 IDR 检查负责, 不走这里。
 */
static int cam_uvc_photo_frame_ok(app_camera_handle_t ctx,
                                  const uint8_t *data, uint32_t len)
{
    struct cam_uvc_jpeg_info info;
    int ret = cam_uvc_jpeg_check(data, len, &info);

    if (ret == CAM_UVC_JPEG_OK) {
        return 1;
    }

    ctx->uvc_photo_bad_cnt++;
    printf("cam_uvc: drop bad photo frame %u/%u ret=%d mcu=%u/%u\n",
           (unsigned int)ctx->uvc_photo_bad_cnt,
           (unsigned int)CAM_UVC_PHOTO_BAD_MAX, ret,
           (unsigned int)info.mcus_done, (unsigned int)info.mcus_total);
    if (ctx->uvc_photo_bad_cnt >= CAM_UVC_PHOTO_BAD_MAX) {
        printf("cam_uvc: too many bad frames, save anyway\n");
        return 1;
    }

    return 0;
}

/*
 * 原样保存摄像头帧。UVC MJPEG 帧本身就是完整的 JPEG, H264 IDR 是自包含的
 * 关键帧, 因此拍照完全不需要编码器, 唯一的 JPEG 编解码器可以留给预览解码。
 * 属性中的 width/height/quality 不生效: 文件分辨率就是摄像头的原始采集
 * 分辨率。扩展名由调用方决定(见 app_camera_uvc_is_h264())。
 */
static int cam_uvc_photo_save(app_camera_handle_t ctx, const uint8_t *data,
                              uint32_t len)
{
    FILE *fp;
    size_t written;

    if (len == 0) {
        return APP_CAMERA_ERR_IO;
    }

    if (ctx->uvc_photo_buf != NULL) {
        if (len > ctx->uvc_photo_buf_size) {
            printf("cam_uvc: photo %u exceeds buf %u\n", (unsigned int)len,
                   (unsigned int)ctx->uvc_photo_buf_size);
            return APP_CAMERA_ERR_IO;
        }
        memcpy(ctx->uvc_photo_buf, data, len);
        ctx->uvc_photo_len = len;
        return APP_CAMERA_OK;
    }

    /* 本 FS 上 fopen(path, "w+") 不能可靠地覆盖已有文件: 同名文件的尾部
     * 残留旧数据, 表现为 JPEG 下半部分损坏。因此总是先删除再新建;
     * 路径本来不存在时删除只是一次失败的查找。 */
    (void)fdelete_by_name(ctx->uvc_photo_path);

    fp = fopen(ctx->uvc_photo_path, "w+");
    if (fp == NULL) {
        printf("cam_uvc: open photo %s failed\n", ctx->uvc_photo_path);
        return APP_CAMERA_ERR_IO;
    }
    /* 帧数据来自 PSRAM 帧池, CPU 写入只在 D-cache 里; fwrite 交给 SD 的 DMA
     * 直接读 PSRAM, 不先回写会把旧内容写进文件(中段花屏)。 */
    CAM_UVC_FLUSH_CACHE(data, len);
    written = fwrite((void *)data, 1, len, fp);
    if (written == len) {
        if (ctx->last_photo_file != NULL) {
            fget_name(fp, (u8 *)ctx->last_photo_file, CAM_UVC_PHOTO_NAME_MAX);
        }
        if (ctx->file_done_cb != NULL) {
            ctx->file_done_cb(fp, ctx->file_dir_path, ctx->file_done_priv);
        }
    }
    fclose(fp);
    if (written != len) {
        printf("cam_uvc: write photo %s failed (%u/%u)\n", ctx->uvc_photo_path,
               (unsigned int)written, (unsigned int)len);
        return APP_CAMERA_ERR_IO;
    }

    ctx->uvc_photo_len = len;
    return APP_CAMERA_OK;
}

app_camera_ret_t app_camera_uvc_take_photo(app_camera_handle_t ctx,
        const app_camera_photo_attr_t *attr)
{
    int ticks;

    if (ctx == NULL || attr == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (!ctx->uvc_online || !ctx->uvc_running) {
        printf("cam_uvc: source is not running\n");
        return APP_CAMERA_ERR_NOT_READY;
    }
    if (!ctx->uvc_photo_sem_ready) {
        return APP_CAMERA_ERR_NOT_READY;
    }
    if (attr->effect != 0 || attr->sticker_path != NULL ||
        attr->thumbnail_enable) {
        printf("cam_uvc: effects/thumbnail need JPEG encode, not supported\n");
        return APP_CAMERA_ERR_NOT_SUPPORT;
    }
    if (attr->jpeg_buf != NULL) {
        if (attr->jpeg_buf_size == 0 || attr->jpeg_size == NULL) {
            return APP_CAMERA_ERR_INVALID_ARG;
        }
    } else if (attr->path[0] == '\0') {
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (ctx->uvc_photo_state != 0) {
        printf("cam_uvc: photo is busy\n");
        return APP_CAMERA_ERR_BUSY;
    }

    strncpy(ctx->uvc_photo_path, attr->path, sizeof(ctx->uvc_photo_path) - 1u);
    ctx->uvc_photo_path[sizeof(ctx->uvc_photo_path) - 1u] = '\0';
    ctx->uvc_photo_buf = attr->jpeg_buf;
    ctx->uvc_photo_buf_size = attr->jpeg_buf_size;
    ctx->uvc_photo_len = 0;
    ctx->uvc_photo_ret = APP_CAMERA_ERR_IO;
    ctx->uvc_photo_bad_cnt = 0;

    os_sem_set(&ctx->uvc_photo_sem, 0);
    ctx->uvc_photo_state = 1;

    ticks = (CAM_UVC_PHOTO_TIMEOUT_MS + 9) / 10;
    if (os_sem_pend(&ctx->uvc_photo_sem, ticks) != 0) {
        if (ctx->uvc_photo_state == 1) {
            ctx->uvc_photo_state = 0;
        }
        printf("cam_uvc: photo timeout\n");
        return APP_CAMERA_ERR_IO;
    }

    if (attr->jpeg_size != NULL) {
        *attr->jpeg_size = ctx->uvc_photo_len;
    }

    return (app_camera_ret_t)ctx->uvc_photo_ret;
}

/* 解码后格式下一行图像占用的字节数 */
static uint32_t cam_uvc_line_bytes(const mpi_vdec_probe_info_t *probe)
{
    switch (probe->format) {
    case MPI_PIXEL_FMT_YUV420SP:
        return (uint32_t)probe->align_width * 3u / 2u;
    case MPI_PIXEL_FMT_YUV444_PACKED:
        return (uint32_t)probe->align_width * 3u;
    default:                    /* YUV422 packed */
        return (uint32_t)probe->align_width * 2u;
    }
}

static int cam_uvc_vdec_create(app_camera_handle_t ctx,
                               const mpi_vdec_probe_info_t *probe)
{
    mpi_vdec_chn_attr_t attr;
    mpi_ret_t ret;

    ret = mpi_vdec_find_free_chn(&ctx->vdec_chn);
    if (ret != MPI_SUCCESS) {
        printf("cam_uvc: no free vdec channel\n");
        return -1;
    }

    memset(&attr, 0, sizeof(attr));
    attr.hw_dev = 0;

    if (ctx->uvc_is_h264) {
        /* 软解 H264 只支持帧模式且固定输出 NV12。帧缓冲必须能放下一整帧
         * 解码图像; 解码器会阻塞到绑定的 VPSS 组释放该帧, 因此一帧即可。 */
        attr.type = MPI_VDEC_TYPE_SOFT_H264;
        attr.output_mode = MPI_VDEC_OUTPUT_FRAME;
        attr.out_yuv_order = 0;
        attr.stream_buf_size = CAM_UVC_H264_STREAM_BUF;
        attr.frame_buf_size = (uint32_t)probe->align_width * probe->align_height * 3u / 2u +
                              CAM_UVC_H264_FRAME_EXTRA;

        ret = mpi_vdec_create_chn(ctx->vdec_chn, &attr);
        if (ret != MPI_SUCCESS) {
            printf("cam_uvc: create soft h264 vdec failed: %d\n", ret);
            return -1;
        }
        ctx->vdec_chn_created = 1;

        return 0;
    }

    /*
     * 行模式: 解码器每次写 CAM_UVC_VDEC_LINE_CNT 行, 由绑定的 VPSS 组拼接。
     * 整帧缓冲在 VGA 下需要 615KB, 720p 下需要 1.8MB; 分块环只需
     * 约 41KB / 83KB。
     */
    attr.type = MPI_VDEC_TYPE_JPEG;
    attr.out_yuv_order = MPI_YUV_ORDER_YUYV;
    attr.output_mode = MPI_VDEC_OUTPUT_LINE;
    attr.line_cnt = CAM_UVC_VDEC_LINE_CNT;
    attr.frame_buf_size = cam_uvc_line_bytes(probe) * CAM_UVC_VDEC_CACHE_LINES +
                          CAM_UVC_FRAME_BUF_EXTRA;

    /* 默认阻塞模式: send_stream 内联解码, 整个解码步骤都在 feed 线程中完成,
     * 不需要额外的工作线程/通知。 */
    ret = mpi_vdec_create_chn(ctx->vdec_chn, &attr);
    if (ret != MPI_SUCCESS) {
        printf("cam_uvc: create vdec channel failed: %d\n", ret);
        return -1;
    }
    ctx->vdec_chn_created = 1;

    return 0;
}

static int cam_uvc_vdec_start(app_camera_handle_t ctx)
{
    mpi_ret_t ret = mpi_vdec_start_chn(ctx->vdec_chn);

    if (ret != MPI_SUCCESS) {
        printf("cam_uvc: start vdec channel failed: %d\n", ret);
        return -1;
    }
    ctx->vdec_chn_started = 1;

    return 0;
}

static void cam_uvc_vdec_destroy(app_camera_handle_t ctx)
{
    if (ctx->vdec_chn_started) {
        mpi_vdec_stop_chn(ctx->vdec_chn);
        ctx->vdec_chn_started = 0;
    }
    if (ctx->vdec_chn_created) {
        mpi_vdec_destroy_chn(ctx->vdec_chn);
        ctx->vdec_chn_created = 0;
    }
}

static void cam_uvc_make_chn(int mod_id, int dev_id, int chn_id,
                             mpi_chn_t *chn)
{
    chn->mod_id = mod_id;
    chn->dev_id = dev_id;
    chn->chn_id = chn_id;
}

static int cam_uvc_vdec_vpss_bind(app_camera_handle_t ctx)
{
    mpi_chn_t src;
    mpi_chn_t dst;
    mpi_ret_t ret;

    cam_uvc_make_chn(MPI_MOD_ID_VDEC, 0, ctx->vdec_chn, &src);
    cam_uvc_make_chn(MPI_MOD_ID_VPSS, ctx->vpss_grp, 0, &dst);

    ret = mpi_sys_bind(&src, &dst);
    if (ret != MPI_SUCCESS) {
        printf("cam_uvc: bind vdec -> vpss failed: %d\n", ret);
        return -1;
    }
    ctx->vdec_vpss_bound = 1;

    return 0;
}

static void cam_uvc_vdec_vpss_unbind(app_camera_handle_t ctx)
{
    mpi_chn_t src;
    mpi_chn_t dst;

    if (!ctx->vdec_vpss_bound) {
        return;
    }

    cam_uvc_make_chn(MPI_MOD_ID_VDEC, 0, ctx->vdec_chn, &src);
    cam_uvc_make_chn(MPI_MOD_ID_VPSS, ctx->vpss_grp, 0, &dst);
    mpi_sys_unbind(&src, &dst);
    ctx->vdec_vpss_bound = 0;
}

static int cam_uvc_vpss_create(app_camera_handle_t ctx,
                               const mpi_vdec_probe_info_t *probe)
{
    mpi_vpss_grp_attr_t attr;
    mpi_ret_t ret;

    ret = mpi_vpss_find_free_grp(&ctx->vpss_grp);
    if (ret != MPI_SUCCESS) {
        printf("cam_uvc: no free vpss group\n");
        return -1;
    }

    /* VPSS 组的输入必须与解码器输出一致: 使用探测到的对齐尺寸和像素格式
     * (MJPEG 可能解成 4:2:2 或 4:2:0, 软解 H264 固定输出 NV12, yuv_order 为 0)。 */
    memset(&attr, 0, sizeof(attr));
    if (ctx->uvc_is_h264) {
        attr.src_width = probe->width;
        attr.src_height = probe->height;
        attr.src_pixel_format = MPI_PIXEL_FMT_YUV420SP;
        attr.src_yuv_order = 0;
    } else {
        attr.src_width = probe->align_width;
        attr.src_height = probe->align_height;
        attr.src_pixel_format = probe->format;
        attr.src_yuv_order = MPI_YUV_ORDER_YUYV;
    }
    attr.src_format = MPI_VPSS_SRC_FMT_YUV;
    attr.src_fps = ctx->uvc_fps;

    ret = mpi_vpss_create_grp(ctx->vpss_grp, &attr);
    if (ret != MPI_SUCCESS) {
        printf("cam_uvc: create vpss group failed: %d\n", ret);
        return -1;
    }
    ctx->uvc_vpss_grp_created = 1;

    ret = mpi_vpss_start_grp(ctx->vpss_grp);
    if (ret != MPI_SUCCESS) {
        printf("cam_uvc: start vpss group failed: %d\n", ret);
        return -1;
    }
    ctx->uvc_vpss_grp_started = 1;

    return 0;
}

static void cam_uvc_vpss_destroy(app_camera_handle_t ctx)
{
    if (ctx->uvc_vpss_grp_started) {
        mpi_vpss_stop_grp(ctx->vpss_grp);
        ctx->uvc_vpss_grp_started = 0;
    }
    if (ctx->uvc_vpss_grp_created) {
        mpi_vpss_destroy_grp(ctx->vpss_grp);
        ctx->uvc_vpss_grp_created = 0;
    }
}

static void cam_uvc_pipeline_teardown(app_camera_handle_t ctx)
{
    /* 按创建的反序销毁。先解绑, 让 VPSS 工作线程在通道消失前停止取解码帧。 */
    cam_uvc_vdec_vpss_unbind(ctx);
    cam_uvc_vpss_destroy(ctx);
    cam_uvc_vdec_destroy(ctx);
    cam_uvc_pool_deinit(ctx);
}

/* 解码一帧; 绑定的 VPSS 组会自动取走图像 */
static int cam_uvc_send_stream(app_camera_handle_t ctx, const uint8_t *data,
                               uint32_t len)
{
    mpi_stream_t stream;

    memset(&stream, 0, sizeof(stream));
    stream.addr = (uint8_t *)data;
    stream.len = len;
    stream.type = ctx->uvc_is_h264 ? MPI_STREAM_TYPE_H264 : MPI_STREAM_TYPE_JPEG;

    return (mpi_vdec_send_stream(ctx->vdec_chn, &stream) == MPI_SUCCESS) ? 0 : -1;
}

/*
 * 通道配置必须等到真实帧头: 对齐方式和色度格式由摄像头决定, 而 VPSS 输入
 * 必须与解码器输出完全一致。启动码流后的前几帧可能是截断的, 因此会多探测
 * 几次再放弃。
 *
 * H264 直通(录像/拍照)直接消费摄像头原始帧, 不需要解码, 也不需要 VPSS 组。
 * 解码通路还受 BR33 IMC 源 UB 限制: 源宽超过 1280(例如 1080p MJPEG)时
 * 建组会触发 MPI_IMC_UB_MAX_OFFSET 断言, 因此同样跳过解码通路,
 * 拍照(保存原始 JPEG)和原始录像不受影响。
 * 第一个访问单元没有 SPS 时退回协商分辨率, 保证录像/拍照仍可用,
 * 而不是让整个源打开失败。
 */
static int cam_uvc_pipeline_setup(app_camera_handle_t ctx, uint8_t **first_data,
                                  uint32_t *first_len)
{
    mpi_vdec_probe_info_t probe;
    mpi_stream_t stream;
    uint8_t *data = NULL;
    uint32_t len = 0;
    int have_frame = 0;
    int probed = 0;
    int tries;

    if (cam_uvc_pool_init(ctx) != 0) {
        printf("cam_uvc: frame pool init failed\n");
        return -1;
    }

    for (tries = 0; tries < CAM_UVC_PROBE_RETRY; tries++) {
        if (ctx->uvc_feed_thread_exit_flag) {
            printf("cam_uvc: feed abort requested, stop probing\n");
            return -1;
        }
        if (uvc_host_online() < 0) {
            printf("cam_uvc: camera offline, stop probing\n");
            return -1;
        }
        if (cam_uvc_pool_get_live(ctx, &data, &len, CAM_UVC_PROBE_WAIT_MS) != 0) {
            data = NULL;
            continue;
        }
        have_frame = 1;
        printf("cam_uvc: probe try %d got %u bytes %02x%02x%02x%02x\n",
               tries, (unsigned)len, data[0], data[1], data[2], data[3]);

        memset(&stream, 0, sizeof(stream));
        stream.addr = data;
        stream.len = len;
        stream.type = ctx->uvc_is_h264 ? MPI_STREAM_TYPE_H264 : MPI_STREAM_TYPE_JPEG;
        if (mpi_vdec_probe_pic_info(&stream, &probe) == MPI_SUCCESS) {
            probed = 1;
            break;
        }
        printf("cam_uvc: probe try %d decode info failed\n", tries);

        cam_uvc_pool_put(ctx, data);
        data = NULL;
    }

    if (uvc_host_online() < 0 || ctx->uvc_feed_thread_exit_flag) {
        printf("cam_uvc: camera offline during probe\n");
        return -1;
    }

    if (!probed) {
        if (!ctx->uvc_is_h264) {
            printf("cam_uvc: no decodable frame in %d tries\n", CAM_UVC_PROBE_RETRY);
            return -1;
        }

        memset(&probe, 0, sizeof(probe));
        probe.width = ctx->uvc_width;
        probe.height = ctx->uvc_height;
        probe.align_width = ctx->uvc_width;
        probe.align_height = ctx->uvc_height;
        probe.format = MPI_PIXEL_FMT_YUV420SP;
        printf("cam_uvc: h264 probe failed, fall back to %ux%u (frame=%d)\n",
               probe.width, probe.height, have_frame);
    } else {
        printf("cam_uvc: probe %ux%u align %ux%u fmt=%u, %s %u bytes\n",
               probe.width, probe.height, probe.align_width, probe.align_height,
               probe.format, ctx->uvc_is_h264 ? "h264" : "jpeg",
               (unsigned int)len);
    }

    if (cam_uvc_preview_active(ctx)) {
        if (!cam_uvc_vpss_src_supported(ctx, &probe)) {
            printf("cam_uvc: %ux%u exceeds vpss imc limit, skip decode pipeline\n",
                   probe.align_width, probe.align_height);
        } else {
            if (cam_uvc_vdec_create(ctx, &probe) != 0) {
                goto err_put;
            }
            if (cam_uvc_vpss_create(ctx, &probe) != 0) {
                goto err_put;
            }
            if (cam_uvc_vdec_start(ctx) != 0) {
                goto err_put;
            }
            if (cam_uvc_vdec_vpss_bind(ctx) != 0) {
                goto err_put;
            }
        }
    }

    *first_data = data;
    *first_len = len;

    return 0;

err_put:
    if (data != NULL) {
        cam_uvc_pool_put(ctx, data);
    }

    return -1;
}

/* 是否有下游通道在消费 VPSS 组。UVC 原始录像不算:
 * 录像不创建 VPSS 通道, 帧直接写入 AVI。 */
static int cam_uvc_needs_vpss(app_camera_handle_t ctx)
{
    return ctx->vpss_vo_enabled || ctx->vpss_venc_net_enabled ||
           (ctx->vpss_venc_rec_enabled && !ctx->rec_uvc_active);
}

/*
 * VDEC->VPSS 通路通过 replay DMA 向 VPSS 组送帧, 该 DMA 的 IMC 目的端只在
 * 组的某个通道使能后才存在。在此之前启动 replay 会卡住: VDEC 等不到环形
 * 缓冲块而超时, JPEG 解码器在帧中间停止, 后续所有分块都失败。
 * 数据源在显示通道创建之前就已打开, 因此这里先扣住前几帧, 等消费端就绪
 * 再送入(2s 足够; 超时后照常送入, 保证仅录像/拍照的会话也能工作)。
 */
static void cam_uvc_wait_sink_ready(app_camera_handle_t ctx)
{
    int i;

    /* H264 直通不解码, 以及源过宽没有建组时都没有 replay DMA 需要启动,
     * 无需延迟首帧。 */
    if (!cam_uvc_preview_active(ctx) || !ctx->uvc_vpss_grp_created) {
        return;
    }

    for (i = 0; i < CAM_UVC_SINK_WAIT_CNT; i++) {
        /* 拍照请求在等帧: 纯拍照场景不会有人来打开显示/录像通道, 这里白等
         * 2s 只会让成片是起流时的旧帧(以及 AE/AWB 未收敛的首帧), 立即返回
         * 进入取帧流程。预览场景此时 photo_state 为 0, 行为不变。 */
        if (ctx->uvc_photo_state != 0) {
            return;
        }
        if (cam_uvc_needs_vpss(ctx) || ctx->rec_uvc_active) {
            return;
        }
        if (uvc_host_online() < 0 || ctx->uvc_feed_thread_exit_flag) {
            return;
        }
        os_time_dly(CAM_UVC_SINK_POLL_TICK);
    }

}

/* 实测帧率: 描述符上报的帧率经常是理想值, 720p MJPEG 实际常只有一半。
 * 1s 窗口统计到达帧数, 录像启动时用它写 AVI 头。 */
#define CAM_UVC_MEAS_FPS_WINDOW_MS   1000u

static void cam_uvc_update_meas_fps(app_camera_handle_t ctx)
{
    uint32_t now_ms = timer_get_ms();
    uint32_t dt;

    if (ctx->uvc_meas_ms == 0) {
        ctx->uvc_meas_ms = now_ms;
        ctx->uvc_meas_frames = 0;
        return;
    }

    ctx->uvc_meas_frames++;
    dt = now_ms - ctx->uvc_meas_ms;
    if (dt < CAM_UVC_MEAS_FPS_WINDOW_MS) {
        return;
    }

    ctx->uvc_meas_fps = (ctx->uvc_meas_frames * 1000u + dt / 2u) / dt;
    ctx->uvc_meas_ms = now_ms;
    ctx->uvc_meas_frames = 0;
}

static void cam_uvc_feed_thread(void *arg)
{
    app_camera_handle_t ctx = (app_camera_handle_t)arg;
    uint8_t *data = NULL;
    uint32_t len = 0;

    if (cam_uvc_pipeline_setup(ctx, &data, &len) != 0) {
        printf("cam_uvc: pipeline setup failed\n");
        goto out;
    }

    ctx->uvc_running = 1;

    cam_uvc_wait_sink_ready(ctx);

    while (ctx->uvc_feed_thread_exit_flag == 0 && uvc_host_online() >= 0) {
        int wait_ms = CAM_UVC_POOL_WAIT_MS;

        if (data == NULL) {
            if (cam_uvc_pool_get_live(ctx, &data, &len, wait_ms) != 0) {
                continue;
            }
        }

        if (ctx->uvc_stream_start_ms == 0) {
            ctx->uvc_stream_start_ms = timer_get_ms();
        }

        if (ctx->uvc_photo_state == 1 &&
            ctx->uvc_stream_start_ms != 0 &&
            (uint32_t)(timer_get_ms() - ctx->uvc_stream_start_ms) >=
            CAM_UVC_PHOTO_WARMUP_MS &&
            (!ctx->uvc_is_h264 || cam_uvc_is_idr(data, len)) &&
            (ctx->uvc_is_h264 || cam_uvc_photo_frame_ok(ctx, data, len))) {
            ctx->uvc_photo_state = 2;
            ctx->uvc_photo_ret = cam_uvc_photo_save(ctx, data, len);
            ctx->uvc_photo_state = 0;
            os_sem_post(&ctx->uvc_photo_sem);
        }

        /* H264 直通以及没有下游消费时跳过解码器: 通道未使能就给 replay
         * 引擎送数据会卡住 JPEG 解码器。 */
        if (cam_uvc_preview_active(ctx) && cam_uvc_needs_vpss(ctx)) {
            /* 解码失败的帧(USB 侧残帧)直接跳过, 继续处理下一帧 */
            (void)cam_uvc_send_stream(ctx, data, len);
        }

        /* 原始录像: MJPEG 写入 AVI, H264 写入 MP4, 不经过 VENC。 */
        app_camera_rec_uvc_write(ctx, data, len);
        /* 分段等路径超时后, 在这里(锁外)把录像收尾 */
        app_camera_rec_uvc_handle_abort(ctx);

        cam_uvc_pool_put(ctx, data);
        data = NULL;

        cam_uvc_update_meas_fps(ctx);
    }

    ctx->uvc_running = 0;

out:
    /* 这里故意不拆管线: 由所有者(src_close 或 src_open 的失败路径)在本线程
     * 退出后再拆。若在此调用 mpi_vpss_destroy_grp(), 会与 UI 任务的
     * display_stop() 争用同一个组。 */
    ctx->uvc_running = 0;
    ctx->uvc_feed_thread_pid = 0;
}

app_camera_ret_t app_camera_uvc_src_open(app_camera_handle_t ctx)
{
    char uvc_name[8];
    int width = ctx->uvc_req_width ? ctx->uvc_req_width : CAM_UVC_DEFAULT_WIDTH;
    int height = ctx->uvc_req_height ? ctx->uvc_req_height : CAM_UVC_DEFAULT_HEIGHT;
    int wait;
    int ret;

    if (!app_camera_uvc_is_online()) {
        printf("cam_uvc: no uvc camera online\n");
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    ctx->uvc_is_h264 = uvc_host_is_h264_format() ? 1 : 0;

    /* H264 直通可在不经过解码器的前提下按 720p 录像, 但软解预览超过 VGA
     * 就跟不上, 因此只在编译了预览通路时限制请求尺寸。 */
    if (ctx->uvc_is_h264 && CAM_UVC_H264_PREVIEW_ENABLE &&
        (uint32_t)width * height > 640u * 480u) {
        width = 640;
        height = 480;
    }

    /* 选择最接近请求的帧(精确匹配优先, 其次取不超过请求的最大帧)。
     * commit 控制请求使用 cur_frame, 因此必须在启动码流之前完成。 */
    if (uvc_host_select_frame((u16)width, (u16)height) != 0) {
        printf("cam_uvc: select frame %dx%d failed, keep current\n", width, height);
    }
    if (uvc_host_get_cur_resolution(&width, &height) != 0 || width <= 0 || height <= 0) {
        printf("cam_uvc: get resolution failed, fall back to %dx%d\n",
               CAM_UVC_DEFAULT_WIDTH, CAM_UVC_DEFAULT_HEIGHT);
        width = CAM_UVC_DEFAULT_WIDTH;
        height = CAM_UVC_DEFAULT_HEIGHT;
    }
    ctx->uvc_width = (uint16_t)width;
    ctx->uvc_height = (uint16_t)height;
    ctx->uvc_fps = ctx->uvc_req_fps ? ctx->uvc_req_fps :
                   (uint16_t)uvc_host_get_fps_val();
    /* 部分 H264 摄像头的描述符会上报无意义的帧间隔 */
    if (ctx->uvc_fps == 0 || ctx->uvc_fps > 60) {
        ctx->uvc_fps = 30;
    }
    if (os_sem_create(&ctx->uvc_frame_sem, 0) != 0) {
        printf("cam_uvc: create frame sem failed\n");
        return APP_CAMERA_ERR_NOMEM;
    }
    ctx->uvc_frame_sem_ready = 1;
    if (os_sem_create(&ctx->uvc_photo_sem, 0) != 0) {
        printf("cam_uvc: create photo sem failed\n");
        goto err_sem;
    }
    ctx->uvc_photo_sem_ready = 1;
    ctx->uvc_photo_state = 0;

    ctx->uvc_online = 1;
    ctx->uvc_running = 0;
    ctx->uvc_feed_thread_exit_flag = 0;
    s_uvc.ctx = ctx;

    snprintf(ctx->uvc_feed_thread_name, sizeof(ctx->uvc_feed_thread_name), "cam_uvc_feed");
    if (thread_fork(ctx->uvc_feed_thread_name, CAM_UVC_FEED_THREAD_PRIO,
                    ctx->uvc_is_h264 ? CAM_UVC_FEED_THREAD_STACK_H264 :
                    CAM_UVC_FEED_THREAD_STACK_MJPEG, CAM_UVC_FEED_THREAD_QUEUE,
                    &ctx->uvc_feed_thread_pid, cam_uvc_feed_thread, ctx) != 0) {
        printf("cam_uvc: fork feed thread failed\n");
        goto err_sem;
    }

    /* feed 线程负责注册帧回调、创建解码器和 VPSS 组, 之后置位 uvc_running;
     * 码流在这之后才启动。 */
    snprintf(uvc_name, sizeof(uvc_name), "uvc%d", uvc_host_online());
    /* uvc_host_open() 会下发 Probe/Commit, 因此帧率必须先设置。 */
    uvc_host_set_target_fps(ctx->uvc_req_fps);
    ret = uvc_dev_notify_online(uvc_name);
    if (ret != 0) {
        printf("cam_uvc: open uvc host failed\n");
        goto err_thread;
    }

    uvc_host_set_target_reso((u16)width, (u16)height);
    if (s_uvc.last_stop_ms) {
        uint32_t gap = (uint32_t)(timer_get_ms() - s_uvc.last_stop_ms);

        if (gap < CAM_UVC_RESTART_GAP_MS) {
            uint32_t wait_ms = CAM_UVC_RESTART_GAP_MS - gap;

            printf("cam_uvc: %u ms since last streamoff, wait before restart\n",
                   (unsigned int)gap);
            os_time_dly((int)((wait_ms + 9) / 10));
        }
    }
    ctx->uvc_stream_start_ms = 0;
    uvc_host_start_camera();

    for (wait = 0; wait < CAM_UVC_READY_WAIT_CNT && ctx->uvc_running == 0; wait++) {
        if (uvc_host_online() < 0) {
            printf("cam_uvc: camera unplugged while opening\n");
            goto err_thread;
        }
        os_time_dly(CAM_UVC_READY_POLL_TICK);
    }
    if (ctx->uvc_running == 0) {
        printf("cam_uvc: feed thread not ready\n");
        /* 调试: 帧回调漏斗(帧是否到过回调/被谁丢弃) */
        cam_uvc_frame_cb_dump();
        goto err_thread;
    }

    /* 摄像头可能把请求帧率限制到某个离散值 */
    if (ctx->uvc_req_fps) {
        int actual_fps = uvc_host_get_fps_val();

        if (actual_fps > 0 && actual_fps <= 60 && actual_fps != ctx->uvc_fps) {
            ctx->uvc_fps = (uint16_t)actual_fps;
        }
    }

    return APP_CAMERA_OK;

err_thread:
    uvc_host_stop_camera();
    s_uvc.last_stop_ms = timer_get_ms();
    ctx->uvc_feed_thread_exit_flag = 1;
    if (ctx->uvc_feed_thread_pid != 0) {
        thread_kill(&ctx->uvc_feed_thread_pid, KILL_WAIT);
        ctx->uvc_feed_thread_pid = 0;
    }
    cam_uvc_pipeline_teardown(ctx);
err_sem:
    s_uvc.ctx = NULL;
    ctx->uvc_online = 0;
    ctx->uvc_running = 0;
    if (ctx->uvc_photo_sem_ready) {
        os_sem_del(&ctx->uvc_photo_sem, OS_DEL_ALWAYS);
        ctx->uvc_photo_sem_ready = 0;
    }
    if (ctx->uvc_frame_sem_ready) {
        os_sem_del(&ctx->uvc_frame_sem, OS_DEL_ALWAYS);
        ctx->uvc_frame_sem_ready = 0;
    }

    return APP_CAMERA_ERR_IO;
}

app_camera_ret_t app_camera_uvc_src_close(app_camera_handle_t ctx)
{
    int wait;

    if (!ctx->uvc_online) {
        printf("cam_uvc: source is not open\n");
        return APP_CAMERA_ERR_STATE;
    }

    ctx->uvc_feed_thread_exit_flag = 1;
    /* 先停 URB, 保证注销并释放帧池时没有在途的帧回调 */
    uvc_host_stop_camera();
    s_uvc.last_stop_ms = timer_get_ms();
    /* feed 线程会自行发现退出标志并结束, 先等一会儿,
     * 正常路径不需要强制 kill。 */
    for (wait = 0; wait < CAM_UVC_CLOSE_WAIT_CNT && ctx->uvc_feed_thread_pid != 0; wait++) {
        os_time_dly(CAM_UVC_READY_POLL_TICK);
    }
    if (ctx->uvc_feed_thread_pid != 0) {
        thread_kill(&ctx->uvc_feed_thread_pid, KILL_WAIT);
        ctx->uvc_feed_thread_pid = 0;
    }
    /* 录像中热拔: feed 线程已退出, 由这里收尾。
     * 不能走 app_camera_rec_stop() —— 它在 src_need_stop() 为真时会
     * 再次进入本函数。 */
    app_camera_rec_uvc_stop_on_src_close(ctx);
    /* 线程自身从不拆管线(会与 UI 任务的 display_stop() 竞争),
     * 因此必须由本路径或 src_open 的失败路径完成; 拆卸是幂等的。 */
    cam_uvc_pipeline_teardown(ctx);

    s_uvc.ctx = NULL;
    ctx->uvc_online = 0;
    ctx->uvc_running = 0;
    ctx->uvc_photo_state = 0;
    if (ctx->uvc_photo_sem_ready) {
        os_sem_del(&ctx->uvc_photo_sem, OS_DEL_ALWAYS);
        ctx->uvc_photo_sem_ready = 0;
    }
    if (ctx->uvc_frame_sem_ready) {
        os_sem_del(&ctx->uvc_frame_sem, OS_DEL_ALWAYS);
        ctx->uvc_frame_sem_ready = 0;
    }
    /* feed 线程已退出, 这里是录像写锁的唯一安全释放点 */
    if (ctx->rec_uvc_mutex_ready) {
        os_mutex_del(&ctx->rec_uvc_mutex, OS_DEL_ALWAYS);
        ctx->rec_uvc_mutex_ready = 0;
    }

    return APP_CAMERA_OK;
}

int app_camera_uvc_is_h264(void)
{
    if (uvc_host_online() < 0) {
        return 0;
    }

    return uvc_host_is_h264_format() ? 1 : 0;
}

int app_camera_uvc_is_online(void)
{
    return (uvc_host_online() >= 0) ? 1 : 0;
}

void app_camera_uvc_set_plug_cb(app_camera_uvc_plug_cb_t cb)
{
    os_mutex_pend(&s_cam_uvc_plug_mutex, 0);
    s_cam_uvc_plug_cb = cb;
    os_mutex_post(&s_cam_uvc_plug_mutex);
}

void app_camera_uvc_notify_usb_event(int online)
{
    app_camera_uvc_plug_cb_t cb;

    os_mutex_pend(&s_cam_uvc_plug_mutex, 0);
    cb = s_cam_uvc_plug_cb;
    os_mutex_post(&s_cam_uvc_plug_mutex);

    /* 在锁外调用: 回调只向 UI 任务投递工作,
     * 同时避免与 set_plug_cb() 互相死锁。 */
    if (cb != NULL) {
        cb(online);
    }
}

#else /* !(TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE) */

#include "app_camera_mpi_priv.h"

int app_camera_uvc_is_online(void)
{
    return 0;
}

int app_camera_uvc_is_h264(void)
{
    return 0;
}

void app_camera_uvc_set_plug_cb(app_camera_uvc_plug_cb_t cb)
{
    (void)cb;
}

void app_camera_uvc_notify_usb_event(int online)
{
    (void)online;
}

app_camera_ret_t app_camera_uvc_src_open(app_camera_handle_t ctx)
{
    (void)ctx;
    printf("cam_uvc: TCFG_HOST_UVC_ENABLE is off\n");
    return APP_CAMERA_ERR_NOT_SUPPORT;
}

app_camera_ret_t app_camera_uvc_src_close(app_camera_handle_t ctx)
{
    (void)ctx;
    return APP_CAMERA_ERR_NOT_SUPPORT;
}

app_camera_ret_t app_camera_uvc_take_photo(app_camera_handle_t ctx,
        const app_camera_photo_attr_t *attr)
{
    (void)ctx;
    (void)attr;
    return APP_CAMERA_ERR_NOT_SUPPORT;
}

#endif /* TCFG_HOST_UVC_ENABLE && TCFG_USB_HOST_ENABLE */
