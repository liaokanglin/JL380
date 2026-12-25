#include "app_camera_mpi_priv.h"
#include "app_config.h"
#include "media/audio_def.h"
#include "fs/fs.h"
#include "mp4_muxer.h"
#include "mp4_file_io.h"

/* UVC 录像槽位数据在 PSRAM 上是 cacheable 的。录线程已绑 core1, 入队后需把
 * D-cache 回写到 PSRAM, 否则 core0 的 SD 写经 XSDC DMA 可能读到旧数据
 * (对非 PSRAM 指针 psram_flush_cache 内部自动跳过, 见 psram_cache_check)。 */
#if TCFG_PSRAM_DEV_ENABLE
#include "asm/psram_api.h"
#endif

#define LOG_TAG             "[AVI_MUX]"
#define LOG_ERROR_ENABLE
#include "debug.h"

/* BR33 单 JPEG 引擎与 LVGL C3 共用; 二值 sem 不可嵌套, 只在 bind_open/bind_close 成对持锁。 */
extern int mpi_vdec_jpeg_decode_lock(unsigned int timeout_ticks);
extern void mpi_vdec_jpeg_decode_unlock(void);
#define APP_CAMERA_REC_JPEG_LOCK_TICKS  50   /* 50 tick=500ms: 等 C3 当前一帧让出 */

#ifndef MOV_AV_FLAG_KEYFREAME
#define MOV_AV_FLAG_KEYFREAME 0x0001
#endif


#define APP_CAMERA_REC_FORMAT              MPI_PIXEL_FMT_YUV422_PACKED
#define APP_CAMERA_REC_YUV_ORDER           MPI_YUV_ORDER_YUYV
#define APP_CAMERA_REC_LINE_NUM            16u
#define APP_CAMERA_REC_DEFAULT_QUALITY     40u
#define APP_CAMERA_REC_VENC_ABR_KBPS       10000u
#define APP_CAMERA_REC_FRAME_RATE          30u
#define APP_CAMERA_REC_STREAM_BUF_SIZE     (512u * 1024u)
#define APP_CAMERA_REC_WORKER_PRIO         10
#define APP_CAMERA_REC_WORKER_STACK        2048
#define APP_CAMERA_REC_CAPTURE_WORKER_STACK 1024
#define APP_CAMERA_REC_VENC_HW_DEV         0
#define APP_CAMERA_REC_MAX_DUP_FRAMES      3u
/* 1 tick = 10ms: 等锁超过该时长则丢弃本帧, 保证预览解码不被录像拖住 */
#define APP_CAMERA_REC_UVC_MUTEX_TICK      2
/* H264 UVC 的帧间隔描述符不可靠(部分摄像头上报的数据无意义),
 * 直通录像的时间戳按固定帧率生成, 与 AI 眼镜方案的录像模式一致。 */
#define APP_CAMERA_REC_UVC_H264_FPS        30u
#define APP_CAMERA_REC_UVC_SPS_MAX         256u
#define APP_CAMERA_REC_UVC_PPS_MAX         128u
/* 分段时等应用交下一段路径的上限。DVP 是死等, 但 UVC 的 feed 线程同时
 * 还在驱动预览解码, 死等会让画面和热插拔一起卡住, 超时后直接停录。 */
#define APP_CAMERA_REC_UVC_CYC_WAIT_MS     3000u
/* 实测帧率的可采用区间: 低于 5fps 通常是拔线/异常, 高于 60 是统计错误。
 * 下限必须盖住 VGA 低端摄像头(实测 640x480 MJPEG 只有约 8fps): 旧值 10 会把
 * 8fps 判为异常而回落到声明值 30, 于是 75% 的帧是补帧复制出来的, 回放顿挫。 */
#define APP_CAMERA_REC_UVC_FPS_MIN         5u
#define APP_CAMERA_REC_UVC_FPS_MAX         60u

/* UVC 录像线程: 把 feed 线程的写卡动作搬到独立线程, 让 feed 解码完立刻还帧池。
 * 优先级低于 feed(20), 与 DVP worker(10) 一致; 2 槽队列 drop-oldest。
 * 栈只做 memcpy + AVI_write_frame, 4KB 够用: BR33 的线程栈来自一块很小的
 * vmalloc 物理页池(feed/vpss/selftest 已各占一份), 8KB 栈实测拿不到连续页,
 * heap_mmu end_page 直接 assert。 */
#define APP_CAMERA_REC_UVC_THREAD_PRIO     10
#define APP_CAMERA_REC_UVC_THREAD_STACK    1024   /* 4 字节单位 = 4KB */
#define APP_CAMERA_REC_UVC_QUEUE_NUM       2
#define APP_CAMERA_REC_UVC_SLOT_SIZE_VGA   (128u * 1024u)
#define APP_CAMERA_REC_UVC_SLOT_SIZE_HD    (384u * 1024u)
/* 录线程空转时每轮的音频排空间隔: 100ms 足够跟住 PCM(500ms/帧), 又不打满 core0 */
#define APP_CAMERA_REC_UVC_DRAIN_TICK      10

/* 录像队列槽位的分配后端: 与 UVC 帧池一致, 有 PSRAM 的方案放 PSRAM,
 * 否则退到内部 RAM。槽位只在 CPU 侧 memcpy, 不参与 DMA。 */
#if TCFG_PSRAM_DEV_ENABLE
#define APP_CAMERA_REC_UVC_SLOT_ALLOC(sz)   malloc_psram(sz)
#define APP_CAMERA_REC_UVC_SLOT_FREE(p)     free_psram(p)
#else
#define APP_CAMERA_REC_UVC_SLOT_ALLOC(sz)   malloc(sz)
#define APP_CAMERA_REC_UVC_SLOT_FREE(p)     free(p)
#endif

#ifndef APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE
#define APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE 1
#endif

#ifndef APP_CAMERA_REC_FILE_PREALLOC_ENABLE
#define APP_CAMERA_REC_FILE_PREALLOC_ENABLE 0
#endif

#define APP_CAMERA_REC_PREALLOC_JPEG_DIVISOR 12u
#define APP_CAMERA_REC_PREALLOC_EXTRA_SIZE   (2u * 1024u * 1024u)
#define APP_CAMERA_REC_PREALLOC_ALIGN_SIZE   (1024u * 1024u)
#define APP_CAMERA_REC_PREALLOC_STEP_SIZE    (1024u * 1024u)

extern uint32_t timer_get_ms(void);

static app_camera_ret_t app_camera_rec_uvc_stop(app_camera_handle_t ctx);
static void app_camera_rec_uvc_set_actual_fps(app_camera_handle_t ctx);

static uint32_t calc_online_buf_size(uint16_t width, mpi_pixel_format_t format)
{
    if (format == MPI_PIXEL_FMT_YUV422_PACKED) {
        return (uint32_t)width * APP_CAMERA_REC_LINE_NUM * 2u;
    } else if (format == MPI_PIXEL_FMT_YUV420SP) {
        return (uint32_t)width * APP_CAMERA_REC_LINE_NUM * 3u / 2u;
    } else if (format == MPI_PIXEL_FMT_YUV444_PACKED) {
        return (uint32_t)width * APP_CAMERA_REC_LINE_NUM * 3u;
    } else {
        return (uint32_t)width * APP_CAMERA_REC_LINE_NUM;
    }
}

static app_camera_ret_t app_camera_rec_post_event(app_camera_handle_t handle,
        int event)
{
    int argv[1];

    argv[0] = event;
    return app_camera_post_event(handle, ARRAY_SIZE(argv), argv);
}

static app_camera_ret_t app_camera_rec_post_event_value(app_camera_handle_t handle,
        int event,
        int value)
{
    int argv[2];

    argv[0] = event;
    argv[1] = value;
    return app_camera_post_event(handle, ARRAY_SIZE(argv), argv);
}

static app_camera_ret_t app_camera_rec_audio_open(app_camera_handle_t ctx,
        const app_camera_rec_attr_t *attr)
{
    app_video_audio_rec_attr_t audio_attr = {0};
    int ret;

    if (!attr->audio_enable) {
        return APP_CAMERA_OK;
    }

    static const u32 codec_map[] = {
        [APP_CAMERA_AUDIO_CODEC_PCM] = AUDIO_CODING_PCM,
        [APP_CAMERA_AUDIO_CODEC_MP3] = AUDIO_CODING_MP3,
    };

    audio_attr.buffer_size = attr->audio_buf_size;
    audio_attr.frame_interval_ms = attr->audio_frame_interval_ms;
    audio_attr.codec_type = codec_map[attr->audio_codec_type];
    audio_attr.bit_rate = attr->audio_bit_rate ? attr->audio_bit_rate : 64000;
    audio_attr.sample_rate = attr->audio_sample_rate;
    ret = app_video_audio_rec_open(&ctx->audio_rec, &audio_attr);
    if (ret != 0) {
        printf("failed to open record audio, ret=%d\n", ret);
        return APP_CAMERA_ERR_IO;
    }

    return APP_CAMERA_OK;
}

static app_camera_ret_t app_camera_rec_audio_start(app_camera_handle_t ctx)
{
    int ret;

    if (ctx->audio_rec == NULL) {
        return APP_CAMERA_OK;
    }

    ret = app_video_audio_rec_start(ctx->audio_rec);
    if (ret != 0) {
        printf("failed to start record audio, ret=%d\n", ret);
        return APP_CAMERA_ERR_IO;
    }

    return APP_CAMERA_OK;
}

static void app_camera_rec_audio_stop(app_camera_handle_t ctx)
{
    if (ctx->audio_rec != NULL) {
        app_video_audio_rec_stop(ctx->audio_rec);
    }
}

static void app_camera_rec_audio_close(app_camera_handle_t ctx)
{
    if (ctx->audio_rec == NULL) {
        return;
    }

    app_video_audio_rec_close(&ctx->audio_rec);
}

static uint32_t app_camera_rec_prealloc_size(const app_camera_rec_attr_t *attr)
{
    uint64_t bytes;

    if (!APP_CAMERA_REC_FILE_PREALLOC_ENABLE || attr == NULL || attr->cyc_sec == 0) {
        return 0;
    }

    bytes = (uint64_t)attr->width * attr->height * attr->fps * attr->cyc_sec /
            APP_CAMERA_REC_PREALLOC_JPEG_DIVISOR;
    bytes += APP_CAMERA_REC_PREALLOC_EXTRA_SIZE;
    bytes = (bytes + APP_CAMERA_REC_PREALLOC_ALIGN_SIZE - 1u) &
            ~((uint64_t)APP_CAMERA_REC_PREALLOC_ALIGN_SIZE - 1u);
    if (bytes > INT32_MAX) {
        bytes = INT32_MAX;
    }

    return (uint32_t)bytes;
}

static void app_camera_rec_prealloc_reset(app_camera_handle_t ctx)
{
    ctx->rec_prealloc_target = 0;
    ctx->rec_prealloc_next = 0;
    ctx->rec_prealloc_total_ms = 0;
    ctx->rec_prealloc_max_step_ms = 0;
    ctx->rec_prealloc_steps = 0;
}

static void app_camera_rec_prealloc_start(app_camera_handle_t ctx)
{
    uint32_t target = app_camera_rec_prealloc_size(&ctx->rec_attr);

    app_camera_rec_prealloc_reset(ctx);
    if (target == 0) {
        return;
    }

    ctx->rec_prealloc_target = target;
    ctx->rec_prealloc_next = target < APP_CAMERA_REC_PREALLOC_STEP_SIZE ?
                             target : APP_CAMERA_REC_PREALLOC_STEP_SIZE;
}

static void app_camera_rec_prealloc_step(app_camera_handle_t ctx)
{
    uint32_t elapsed_ms;
    uint32_t next;
    uint32_t start_ms;

    if (ctx->avi == NULL || ctx->rec_prealloc_target == 0 ||
        ctx->rec_prealloc_next == 0) {
        return;
    }

    next = ctx->rec_prealloc_next;
    start_ms = timer_get_ms();
    if (AVI_preallocate(ctx->avi, next) != 0) {
        printf("[AVI_PREALLOC] fallback to normal allocation, bytes=%u\n", next);
        app_camera_rec_prealloc_reset(ctx);
        return;
    }

    elapsed_ms = timer_get_ms() - start_ms;
    ctx->rec_prealloc_total_ms += elapsed_ms;
    if (elapsed_ms > ctx->rec_prealloc_max_step_ms) {
        ctx->rec_prealloc_max_step_ms = elapsed_ms;
    }
    ctx->rec_prealloc_steps++;

    if (next >= ctx->rec_prealloc_target) {
        printf("[AVI_PREALLOC] complete bytes=%u steps=%u total_ms=%u max_step_ms=%u\n",
               ctx->rec_prealloc_target,
               ctx->rec_prealloc_steps,
               ctx->rec_prealloc_total_ms,
               ctx->rec_prealloc_max_step_ms);
        app_camera_rec_prealloc_reset(ctx);
        return;
    }

    if (ctx->rec_prealloc_target - next <= APP_CAMERA_REC_PREALLOC_STEP_SIZE) {
        ctx->rec_prealloc_next = ctx->rec_prealloc_target;
    } else {
        ctx->rec_prealloc_next = next + APP_CAMERA_REC_PREALLOC_STEP_SIZE;
    }
}

static void app_camera_rec_flush_wbuf(app_camera_handle_t ctx)
{
    const char *path = ctx->rec_attr.path;
    const char *volume_end;
    char volume_path[APP_CAMERA_REC_PATH_MAX];
    size_t volume_len;

    volume_end = strstr(path, "/C/");
    if (volume_end == NULL) {
        printf("failed to derive record volume for FAT flush: %s\n", path);
        return;
    }

    volume_len = (size_t)(volume_end - path) + 3u;
    if (volume_len >= sizeof(volume_path)) {
        printf("record volume path is too long for FAT flush: %s\n", path);
        return;
    }

    memcpy(volume_path, path, volume_len);
    volume_path[volume_len] = '\0';
    if (f_flush_wbuf(volume_path) != 0) {
        printf("failed to flush record volume: %s\n", volume_path);
    }
}

static app_camera_ret_t app_camera_rec_avi_open(app_camera_handle_t ctx)
{
    app_video_audio_rec_format_t audio_format;

    app_camera_rec_prealloc_reset(ctx);
#if AVI_REC_INDEX_FILE_ENABLE
    if (ctx->rec_attr.cyc_sec == 0) {
        /* 不分段: 单文件一直录, 索引必须落盘, 否则随录制时长涨爆 RAM */
        ctx->avi = AVI_open_output_file_ex(ctx->rec_attr.path, 1);
    } else {
        /* 分段: 索引条目有界, 留内存 */
        ctx->avi = AVI_open_output_file(ctx->rec_attr.path);
    }
#else
    /* 未编入落盘实现: 只支持分段, cyc_sec==0 会把索引涨爆 RAM */
    if (ctx->rec_attr.cyc_sec == 0) {
        printf("no index-file impl but cyc_sec=0\n");
    }
    ctx->avi = AVI_open_output_file(ctx->rec_attr.path);
#endif
    if (ctx->avi == NULL) {
        printf("failed to open AVI file: %s\n", ctx->rec_attr.path);
        return APP_CAMERA_ERR_IO;
    }

    /* 文件名解析已移至 AVI_close 之前（回调中处理），不再在此处获取。 */

    /* 注: 曾试 is_opendml=1 根治 idx1 索引256KB崩溃, 但本SDK avilib 读侧对 opendml 索引
     * 支持不完整, 回放读不全帧(20s视频1.4s播完), 已回退。改由音频块大小修复兜底:
     * 音频 frame_interval 100ms/块=10块/s(原800B/40块/s), 索引增长为 video30+audio10=40/s,
     * 3分钟循环段约7200条索引(~113KB, 最大单次realloc 128KB), 远不到崩溃的12289条/256KB。 */

    AVI_set_video(ctx->avi,
                  ctx->rec_attr.width,
                  ctx->rec_attr.height,
                  (double)(ctx->rec_attr.playback_fps ?
                           ctx->rec_attr.playback_fps : ctx->rec_attr.fps),
                  "MJPG");

    if (ctx->audio_rec != NULL) {
        if (app_video_audio_rec_get_format(ctx->audio_rec, &audio_format) != 0) {
            printf("failed to get record audio format\n");
            AVI_close(ctx->avi);
            ctx->avi = NULL;
            return APP_CAMERA_ERR_IO;
        }
        {
            int avi_fmt = (ctx->rec_attr.audio_codec_type == APP_CAMERA_AUDIO_CODEC_MP3) ? 0x0055 : WAVE_FORMAT_PCM;
            int mp3rate = (ctx->rec_attr.audio_codec_type == APP_CAMERA_AUDIO_CODEC_MP3)
                          ? (ctx->rec_attr.audio_bit_rate / 1000) : 0;
            AVI_set_audio(ctx->avi,
                          audio_format.channels,
                          ctx->rec_attr.audio_playback_rate ?
                          (long)ctx->rec_attr.audio_playback_rate : audio_format.sample_rate,
                          audio_format.bits_per_sample,
                          avi_fmt,
                          mp3rate);
        }
    }

    app_camera_rec_prealloc_start(ctx);

    return APP_CAMERA_OK;
}

static app_camera_ret_t app_camera_rec_audio_frame_write(app_camera_handle_t ctx,
        const app_video_audio_rec_frame_t *frame,
        uint32_t file_base_ms)
{
    if (frame == NULL || frame->len == 0) {
        return APP_CAMERA_OK;
    }

    if ((int32_t)(frame->timestamp_ms - file_base_ms) < 0) {
        return APP_CAMERA_OK;
    }

    if (AVI_write_audio(ctx->avi, (const char *)frame->data, (long)frame->len) != 0) {
        printf("failed to write AVI audio, len=%u\n", frame->len);
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        return APP_CAMERA_ERR_IO;
    }
    // printf("wrote AVI audio frame, len=%u timestamp=%u\n",
    //        frame->len,
    //        frame->timestamp_ms);

    return APP_CAMERA_OK;
}

/*
 * 排空音频队列。调用者需保证独占 ctx->audio_rec: 要么是录线程自身,
 * 要么是已 join 录线程之后的 stop 收尾。
 * 暂停或已停录时只释放帧不写文件: jlstream 的 video_voice 流水线在录像期间
 * 一直在产出, 没人消费就会在 lbuf 里积压吃物理池。
 */
static void app_camera_rec_uvc_drain_audio(app_camera_handle_t ctx)
{
    app_video_audio_rec_frame_t *frame;

    if (ctx->audio_rec == NULL) {
        return;
    }

    while (app_video_audio_rec_get_frame(ctx->audio_rec, &frame) == 0) {
        if (ctx->rec_uvc_active && !ctx->rec_paused && ctx->avi != NULL) {
            app_camera_rec_audio_frame_write(ctx, frame,
                                             ctx->rec_uvc_file_base_ms);
        }
        app_video_audio_rec_release_frame(frame);
    }
}

/*
 * UVC 录像队列槽位。沿用 cam_uvc_frame_cb 的 ready/locked 协议, 但这里
 * 生产者是 feed 线程、消费者是录线程, 二者都在线程上下文, 不像 ISR 那样
 * 要求无锁: enqueue 全程持 rec_uvc_mutex, take/locked 由录线程独占,
 * 所以只需 ready/locked 两个标志即可正确交接。
 */
struct app_camera_rec_uvc_slot {
    uint8_t *data;
    uint32_t capacity;
    volatile uint32_t len;
    volatile uint8_t ready;    /* 生产者拷完置 1, 消费者取走清 0 */
    volatile uint8_t locked;   /* 生产者拷写中 / 消费者持有, 对方跳过 */
};

#define APP_CAMERA_REC_UVC_SLOTS(ctx) \
    ((struct app_camera_rec_uvc_slot *)(ctx)->rec_uvc_frames)

static void app_camera_rec_uvc_queue_deinit(app_camera_handle_t ctx)
{
    struct app_camera_rec_uvc_slot *slots = APP_CAMERA_REC_UVC_SLOTS(ctx);
    int i;

    if (slots != NULL) {
        for (i = 0; i < ctx->rec_uvc_frame_num; i++) {
            if (slots[i].data != NULL) {
                APP_CAMERA_REC_UVC_SLOT_FREE(slots[i].data);
            }
        }
        free(slots);
        ctx->rec_uvc_frames = NULL;
    }
    ctx->rec_uvc_frame_num = 0;

    if (ctx->rec_uvc_frame_sem_ready) {
        os_sem_del(&ctx->rec_uvc_frame_sem, OS_DEL_ALWAYS);
        ctx->rec_uvc_frame_sem_ready = 0;
    }
}

static int app_camera_rec_uvc_queue_init(app_camera_handle_t ctx)
{
    struct app_camera_rec_uvc_slot *slots;
    uint32_t slot_size;
    int num = APP_CAMERA_REC_UVC_QUEUE_NUM;
    int i;

    slot_size = (ctx->uvc_width > 640u && ctx->uvc_height > 480u)
                ? APP_CAMERA_REC_UVC_SLOT_SIZE_HD
                : APP_CAMERA_REC_UVC_SLOT_SIZE_VGA;

    slots = (struct app_camera_rec_uvc_slot *)calloc(num, sizeof(*slots));
    if (slots == NULL) {
        return -1;
    }
    ctx->rec_uvc_enqueue_drop = 0;

    for (i = 0; i < num; i++) {
        slots[i].data = (uint8_t *)APP_CAMERA_REC_UVC_SLOT_ALLOC(slot_size);
        if (slots[i].data == NULL) {
            printf("UVC record slot %d alloc failed\n", i);
            ctx->rec_uvc_frame_num = i;   /* 只释放已分配的槽 */
            ctx->rec_uvc_frames = slots;
            app_camera_rec_uvc_queue_deinit(ctx);
            return -1;
        }
        slots[i].capacity = slot_size;
    }

    if (os_sem_create(&ctx->rec_uvc_frame_sem, 0) != OS_NO_ERR) {
        ctx->rec_uvc_frame_num = num;
        ctx->rec_uvc_frames = slots;
        app_camera_rec_uvc_queue_deinit(ctx);
        return -1;
    }
    ctx->rec_uvc_frame_sem_ready = 1;

    ctx->rec_uvc_frames = slots;
    ctx->rec_uvc_frame_num = num;
    return 0;
}

/*
 * feed 线程调用(持 rec_uvc_mutex): 把本帧拷进空闲槽。没有空闲槽时抢占最旧的
 * ready 槽(drop-oldest), 保证录像总是保留最新画面。拿不到锁/无槽都计 drop,
 * 绝不阻塞 feed 线程。
 */
static void app_camera_rec_uvc_enqueue(app_camera_handle_t ctx,
                                       const uint8_t *data, uint32_t len)
{
    struct app_camera_rec_uvc_slot *slots;
    struct app_camera_rec_uvc_slot *slot = NULL;
    int i;

    if (!ctx->rec_uvc_mutex_ready ||
        os_mutex_pend(&ctx->rec_uvc_mutex, APP_CAMERA_REC_UVC_MUTEX_TICK) != OS_NO_ERR) {
        ctx->rec_uvc_enqueue_drop++;
        return;
    }
    /* 暂停时不入队: 录线程暂停分支不消费信号量, 持续 post 会在恢复前累积
     * 大量计数, 恢复后无槽空转清空很长一段时间。暂停期本就该丢弃帧。 */
    if (ctx->rec_paused) {
        os_mutex_post(&ctx->rec_uvc_mutex);
        return;
    }
    slots = APP_CAMERA_REC_UVC_SLOTS(ctx);
    if (slots == NULL) {
        os_mutex_post(&ctx->rec_uvc_mutex);
        ctx->rec_uvc_enqueue_drop++;
        return;
    }

    /* 先找完全空闲的槽 */
    for (i = 0; i < ctx->rec_uvc_frame_num; i++) {
        if (slots[i].locked == 0 && slots[i].ready == 0) {
            slot = &slots[i];
            break;
        }
    }
    /* 没空闲槽: 抢占最旧的 ready 槽(录线程还没取走的) */
    if (slot == NULL) {
        for (i = 0; i < ctx->rec_uvc_frame_num; i++) {
            if (slots[i].locked == 0 && slots[i].ready != 0) {
                slot = &slots[i];
                ctx->rec_uvc_enqueue_drop++;
                break;
            }
        }
    }
    if (slot == NULL || len > slot->capacity) {
        /* 所有槽都被录线程持有(极端情况)或帧超过槽容量: 丢弃本帧 */
        ctx->rec_uvc_enqueue_drop++;
        os_mutex_post(&ctx->rec_uvc_mutex);
        return;
    }

    slot->locked = 1;
    memcpy(slot->data, data, len);
    slot->len = len;
#if TCFG_PSRAM_DEV_ENABLE
    /* 录线程已绑 core1: 若 DCU 非共享(当前实测为共享, 此调用对 PSRAM 是兜底、
     * 对非 PSRAM 是 no-op), 必须把 D-cache 回写到 PSRAM, 否则 core0 的 SD 写
     * 经 XSDC DMA 读到的可能是旧数据。见 platform.c 的 AVI_FLUSH_CACHE。 */
    psram_flush_cache(slot->data, len);
#endif
    slot->ready = 1;
    slot->locked = 0;
    os_sem_post(&ctx->rec_uvc_frame_sem);

    os_mutex_post(&ctx->rec_uvc_mutex);
}

/*
 * 录线程调用: 取一个 ready 槽并置 locked, 无则返回 NULL。
 *
 * 必须与 enqueue 的 drop-oldest 互斥: 两边都可能抢同一个 ready 槽, 若不加锁,
 * enqueue 判定的槽可能已被本函数取走, 随后 enqueue 的 memcpy 会写进正在被
 * 写卡的缓冲区, 产生撕裂帧。这里只锁「扫描 + 置标志」, 真正的 SD 写仍在锁外,
 * 因为 locked=1 已经让 enqueue 不会再碰这个槽。
 */
static struct app_camera_rec_uvc_slot *app_camera_rec_uvc_take(
    app_camera_handle_t ctx)
{
    struct app_camera_rec_uvc_slot *slots = APP_CAMERA_REC_UVC_SLOTS(ctx);
    struct app_camera_rec_uvc_slot *found = NULL;
    int i;

    if (slots == NULL || !ctx->rec_uvc_mutex_ready) {
        return NULL;
    }
    if (os_mutex_pend(&ctx->rec_uvc_mutex, APP_CAMERA_REC_UVC_MUTEX_TICK) != OS_NO_ERR) {
        return NULL;
    }
    for (i = 0; i < ctx->rec_uvc_frame_num; i++) {
        if (slots[i].ready != 0 && slots[i].locked == 0) {
            slots[i].locked = 1;
            slots[i].ready = 0;
            found = &slots[i];
            break;
        }
    }
    os_mutex_post(&ctx->rec_uvc_mutex);

    return found;
}

/* 录线程暂停/停录时丢弃所有待写帧, 避免恢复后写出暂停前的旧帧。 */
static void app_camera_rec_uvc_drop_pending(app_camera_handle_t ctx)
{
    struct app_camera_rec_uvc_slot *slots = APP_CAMERA_REC_UVC_SLOTS(ctx);
    int i;

    if (slots == NULL || !ctx->rec_uvc_mutex_ready) {
        return;
    }
    if (os_mutex_pend(&ctx->rec_uvc_mutex, APP_CAMERA_REC_UVC_MUTEX_TICK) != OS_NO_ERR) {
        return;
    }
    for (i = 0; i < ctx->rec_uvc_frame_num; i++) {
        if (slots[i].ready != 0 && slots[i].locked == 0) {
            slots[i].ready = 0;
        }
    }
    os_mutex_post(&ctx->rec_uvc_mutex);
}

static app_camera_ret_t app_camera_rec_count_video_frame(app_camera_handle_t ctx,
        uint32_t *last_rec_sec)
{
    uint32_t rec_ms;
    uint32_t rec_sec;

    ctx->rec_frame_count++;
    rec_ms = (uint32_t)(((uint64_t)ctx->rec_frame_count * 1000u) / ctx->rec_attr.fps);
    rec_sec = rec_ms / 1000u;
    if (rec_sec > *last_rec_sec) {
        *last_rec_sec = rec_sec;
        app_camera_rec_post_event_value(ctx, APP_CAMERA_EVENT_REC_TIME, (int)rec_ms);
    }

    return APP_CAMERA_OK;
}

static app_camera_ret_t app_camera_rec_video_dup_write(app_camera_handle_t ctx,
        uint32_t *last_rec_sec)
{
    if (ctx->rec_frame_count <= 0) {
        return APP_CAMERA_OK;
    }

#if APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE
    if (AVI_dup_frame(ctx->avi) != 0) {
#else
    if (AVI_dup_empty_frame(ctx->avi) != 0) {
#endif
        printf("failed to dup AVI video frame\n");
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        return APP_CAMERA_ERR_IO;
    }
    ctx->rec_dup_frame_count++;
    //printf("wrote AVI dup video frame, total dup frames=%d\n", ctx->rec_dup_frame_count);

    return app_camera_rec_count_video_frame(ctx, last_rec_sec);
}

static app_camera_ret_t app_camera_rec_video_write(app_camera_handle_t ctx,
        const mpi_stream_t *stream,
        uint32_t *last_rec_sec,
        uint32_t file_base_ms)
{
    int ret = 0;

    ret = AVI_write_frame(ctx->avi,
                          (const char *)stream->addr,
                          (long)stream->len,
                          1);
    if (ret != 0) {
        printf("failed to write AVI frame, len=%u ret:%d err:%s  \n\n", stream->len, ret, AVI_strerror());
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        return APP_CAMERA_ERR_IO;
    }
    app_camera_rec_count_video_frame(ctx, last_rec_sec);
    // printf("wrote AVI video frame, len=%u timestamp=%u \n",
    //        stream->len,
    //        stream->timestamp_ms);

    return APP_CAMERA_OK;
}

static app_camera_ret_t app_camera_rec_wait_next_file(app_camera_handle_t ctx,
        uint32_t *last_rec_sec,
        uint32_t cyc_count)
{
    app_camera_ret_t app_ret;
    int close_ret;

    /* 分段文件由 CYC_FILE 事件延迟入库, 这里只记段名 (AVI_close 前取) */
    if (ctx->last_video_file) {
        FILE *fp = (FILE *)(long)ctx->avi->fdes;
        fget_name(fp, (u8 *)ctx->last_video_file, 128);
    }
    close_ret = AVI_close(ctx->avi);
    app_camera_rec_flush_wbuf(ctx);
    if (close_ret != 0) {
        printf("failed to close cycle AVI file\n");
        ctx->avi = NULL;
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        return APP_CAMERA_ERR_IO;
    }
    printf("closed cycle AVI file, total frames=%d, dup frames=%d\n",
           ctx->rec_frame_count, ctx->rec_dup_frame_count);

    ctx->avi = NULL;

    ctx->rec_wait_path = 1;
    ctx->rec_path_ready = 0;
    ctx->rec_next_path[0] = '\0';
    os_sem_set(&ctx->rec_path_sem, 0);

    app_ret = app_camera_rec_post_event_value(ctx,
              APP_CAMERA_EVENT_REC_CYC_FILE,
              (int)cyc_count);
    if (app_ret != APP_CAMERA_OK) {
        ctx->rec_wait_path = 0;
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        return app_ret;
    }

    while (!ctx->rec_thread_exit_flag && !ctx->rec_path_ready) {
        os_sem_pend(&ctx->rec_path_sem, 1);
        //修复: 边界等路径窗口内音频帧照常消费(丢弃), 防 jlstream 音频流积压吃物理池
        if (ctx->audio_rec != NULL) {
            app_video_audio_rec_frame_t *af;
            while (app_video_audio_rec_get_frame(ctx->audio_rec, &af) == 0) {
                app_video_audio_rec_release_frame(af);
            }
        }
    }

    if (ctx->rec_thread_exit_flag) {
        ctx->rec_wait_path = 0;
        return APP_CAMERA_OK;
    }

    if (ctx->rec_next_path[0] == '\0') {
        printf("cycle record path is empty\n");
        ctx->rec_wait_path = 0;
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        return APP_CAMERA_ERR_INVALID_ARG;
    }

    strncpy(ctx->rec_attr.path, ctx->rec_next_path, sizeof(ctx->rec_attr.path) - 1u);
    ctx->rec_attr.path[sizeof(ctx->rec_attr.path) - 1u] = '\0';
    ctx->rec_wait_path = 0;
    ctx->rec_path_ready = 0;
    ctx->rec_next_path[0] = '\0';
    ctx->rec_frame_count = 0;
    ctx->rec_dup_frame_count = 0;
    ctx->rec_drop_frame_count = 0;
    *last_rec_sec = 0;

    app_ret = app_camera_rec_avi_open(ctx);
    if (app_ret != APP_CAMERA_OK) {
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        return app_ret;
    }

    return APP_CAMERA_OK;
}

static app_camera_ret_t app_camera_rec_check_cycle(app_camera_handle_t ctx,
        uint32_t *last_rec_sec,
        uint32_t cyc_frame,
        uint32_t *cyc_count,
        uint32_t *file_base_ms,
        uint32_t *sync_base_ms,
        uint8_t *sync_started)
{
    app_camera_ret_t app_ret;

    if (cyc_frame == 0 || ctx->rec_frame_count < cyc_frame) {
        return APP_CAMERA_OK;
    }

    app_ret = app_camera_rec_wait_next_file(ctx,
                                            last_rec_sec,
                                            ++(*cyc_count));
    {
        uint32_t now_ms = timer_get_ms();

        *file_base_ms = now_ms;
        *sync_base_ms = now_ms;
        if (sync_started != NULL) {
            *sync_started = 0;
        }
    }

    return app_ret;
}

/* ---- UVC H264 原始码流经 libmov 直通写入 MP4 ---- */

static uint32_t app_camera_rec_uvc_next_start(const uint8_t *data, uint32_t len,
        uint32_t from)
{
    uint32_t i;

    for (i = from; i + 3u < len; i++) {
        if (data[i] == 0x00 && data[i + 1u] == 0x00 && data[i + 2u] == 0x01) {
            return i;
        }
    }

    return len;
}

/* Annex-B 访问单元中是否包含 IDR 片(NAL type 5) */
static int app_camera_rec_uvc_is_idr(const uint8_t *data, uint32_t len)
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

/* 从 Annex-B 访问单元中提取 SPS(NAL 7) 和 PPS(NAL 8) */
static void app_camera_rec_uvc_extract_sps_pps(const uint8_t *data, uint32_t len,
        uint8_t *sps, uint32_t *sps_len,
        uint8_t *pps, uint32_t *pps_len)
{
    uint32_t i = 0;

    *sps_len = 0;
    *pps_len = 0;

    while (i + 4u < len) {
        uint32_t sc = app_camera_rec_uvc_next_start(data, len, i);
        uint32_t start;
        uint32_t next;
        uint32_t nal_len;
        uint8_t nal_type;

        if (sc >= len) {
            break;
        }
        start = sc + 3u;
        nal_type = data[start] & 0x1f;
        next = app_camera_rec_uvc_next_start(data, len, start);
        nal_len = next - start;
        /* 4 字节起始码多出的那个 0 会落在 NAL 尾部, 需要去掉 */
        while (nal_len != 0 && data[start + nal_len - 1u] == 0x00) {
            nal_len--;
        }

        if (nal_type == 7 && nal_len <= APP_CAMERA_REC_UVC_SPS_MAX) {
            memcpy(sps, data + start, nal_len);
            *sps_len = nal_len;
        } else if (nal_type == 8 && nal_len <= APP_CAMERA_REC_UVC_PPS_MAX) {
            memcpy(pps, data + start, nal_len);
            *pps_len = nal_len;
        }
        if (*sps_len != 0 && *pps_len != 0) {
            break;
        }
        /* 起始码后紧跟 0 值 NAL 头时 next 会指回同一位置, 必须保证前进 */
        i = (next > start) ? next : (start + 1u);
    }
}

/* 用 SPS+PPS 构造 AVCDecoderConfigurationRecord(avcC) */
static uint32_t app_camera_rec_uvc_build_avcc(uint8_t *out, const uint8_t *sps,
        uint32_t sps_len, const uint8_t *pps, uint32_t pps_len)
{
    uint8_t *p = out;

    if (sps_len < 4u || pps_len == 0) {
        return 0;
    }

    *p++ = 1;
    *p++ = sps[1];
    *p++ = sps[2];
    *p++ = sps[3];
    *p++ = 0xFF;                        /* lengthSizeMinusOne = 3, 长度字段 4 字节 */
    *p++ = 0xE1;                        /* 1 个 SPS */
    *p++ = (uint8_t)(sps_len >> 8);
    *p++ = (uint8_t)(sps_len & 0xFF);
    memcpy(p, sps, sps_len);
    p += sps_len;
    *p++ = 1;                           /* 1 个 PPS */
    *p++ = (uint8_t)(pps_len >> 8);
    *p++ = (uint8_t)(pps_len & 0xFF);
    memcpy(p, pps, pps_len);
    p += pps_len;

    return (uint32_t)(p - out);
}

/*
 * mp4_muxer_t 的首成员就是 mp4_file_io_ctx_t(见 mp4_muxer.c)。libmov 没有
 * 提供取内部文件句柄的接口, 而应用需要在关闭 muxer 之前拿到 JLFS 展开后的
 * 文件名, 因此这里沿用同样的结构布局。
 */
typedef struct {
    mp4_file_io_ctx_t file_buffer;
} app_camera_rec_mov_layout_t;

/*
 * 开始 H264 录像。libmov 不能从 GOP 中间开始, 写入端会先等待第一个 IDR,
 * 之后只写入完整访问单元, 保证参考链完整。
 */
static app_camera_ret_t app_camera_rec_uvc_mov_start(app_camera_handle_t ctx,
        const app_camera_rec_attr_t *attr)
{
    mp4_muxer_t *muxer;

    muxer = mp4_muxer_open(attr->path, 0);
    if (muxer == NULL) {
        printf("failed to open MP4 file: %s\n", attr->path);
        return APP_CAMERA_ERR_IO;
    }

    ctx->rec_uvc_mov = muxer;
    ctx->rec_uvc_mov_frames = 0;
    ctx->rec_uvc_mov_avcc_len = 0;
    ctx->rec_uvc_wait_idr = 1;

    return APP_CAMERA_OK;
}

static void app_camera_rec_uvc_mov_write(app_camera_handle_t ctx,
        const uint8_t *data, uint32_t len)
{
    mp4_muxer_t *muxer = (mp4_muxer_t *)ctx->rec_uvc_mov;
    uint32_t pts;
    int is_idr;

    if (muxer == NULL) {
        return;
    }

    is_idr = app_camera_rec_uvc_is_idr(data, len);
    if (ctx->rec_uvc_wait_idr) {
        if (!is_idr) {
            return;
        }
        ctx->rec_uvc_wait_idr = 0;
    }

    /* 用第一个待写入的访问单元延迟建立 track: 部分摄像头只在 IDR 之前
     * 以带内方式发送 SPS/PPS。 */
    if (ctx->rec_uvc_mov_avcc_len == 0) {
        uint8_t sps[APP_CAMERA_REC_UVC_SPS_MAX];
        uint8_t pps[APP_CAMERA_REC_UVC_PPS_MAX];
        uint32_t sps_len;
        uint32_t pps_len;

        app_camera_rec_uvc_extract_sps_pps(data, len, sps, &sps_len, pps, &pps_len);
        ctx->rec_uvc_mov_avcc_len = (uint16_t)app_camera_rec_uvc_build_avcc(
                                        ctx->rec_uvc_mov_avcc, sps, sps_len, pps, pps_len);

        if (mp4_muxer_add_video(muxer, MP4_MUXER_OBJECT_H264,
                                ctx->uvc_width, ctx->uvc_height,
                                ctx->rec_uvc_mov_avcc_len ? ctx->rec_uvc_mov_avcc : NULL,
                                ctx->rec_uvc_mov_avcc_len) != 0) {
            printf("failed to add UVC H264 video track\n");
            app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
            /* 不留下任何状态, 避免后续每一帧都重试(并打印) */
            mp4_muxer_close(muxer);
            ctx->rec_uvc_mov = NULL;
            return;
        }
        if (ctx->rec_uvc_mov_avcc_len == 0) {
            /* 没有带内 SPS/PPS: 保留 track, 时间戳仍然有效 */
            ctx->rec_uvc_mov_avcc_len = 1;
        }
    }

    pts = (uint32_t)(((uint64_t)ctx->rec_uvc_mov_frames * 1000u) /
                     APP_CAMERA_REC_UVC_H264_FPS);
    if (mp4_muxer_write_video(muxer, data, len, pts, pts,
                              is_idr ? MOV_AV_FLAG_KEYFREAME : 0) != 0) {
        printf("failed to write UVC MP4 frame, len=%u\n", len);
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        return;
    }

    ctx->rec_uvc_mov_frames++;
    app_camera_rec_count_video_frame(ctx, &ctx->rec_uvc_last_sec);
}

static void app_camera_rec_uvc_mov_stop(app_camera_handle_t ctx)
{
    mp4_muxer_t *muxer = (mp4_muxer_t *)ctx->rec_uvc_mov;
    app_camera_rec_mov_layout_t *layout;

    if (muxer == NULL) {
        return;
    }

    if (ctx->last_video_file != NULL) {
        layout = (app_camera_rec_mov_layout_t *)muxer;
        if (layout->file_buffer.file != NULL) {
            fget_name((FILE *)layout->file_buffer.file,
                      (u8 *)ctx->last_video_file, 128);
        }
    }
    mp4_muxer_close(muxer);
    app_camera_rec_flush_wbuf(ctx);
    ctx->rec_uvc_mov = NULL;
}

/*
 * 按墙钟补帧: 摄像头实际帧率低于 AVI 头声明的帧率时, 视频流会比音频短,
 * 播放器会看到"声音还在放, 画面已经定格"。用指向上一帧的索引补齐差额,
 * 与 DVP 的 app_camera_rec_video_dup_to_clock() 同一语义, 只是基准改成了
 * UVC 的 sync 基准(暂停恢复后重建)。只由录线程调用(独占 ctx->avi)。
 */
static void app_camera_rec_uvc_dup_to_clock(app_camera_handle_t ctx)
{
    uint32_t now_ms;
    uint32_t elapsed_ms;
    uint32_t expected_frames;
    uint32_t dup_count;

    if (ctx->rec_frame_count <= 0 || ctx->rec_attr.fps == 0) {
        return;
    }

    now_ms = timer_get_ms();
    elapsed_ms = now_ms - ctx->rec_uvc_sync_base_ms;
    expected_frames = (uint32_t)ctx->rec_uvc_sync_frame_base +
                      (uint32_t)(((uint64_t)elapsed_ms * ctx->rec_attr.fps) / 1000u);
    if (expected_frames <= (uint32_t)ctx->rec_frame_count) {
        return;
    }

    dup_count = expected_frames - (uint32_t)ctx->rec_frame_count;
    if (dup_count > APP_CAMERA_REC_MAX_DUP_FRAMES) {
        dup_count = APP_CAMERA_REC_MAX_DUP_FRAMES;
    }

    while (dup_count-- > 0) {
        if (AVI_dup_frame(ctx->avi) != 0) {
            printf("failed to dup UVC AVI frame\n");
            app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
            return;
        }
        ctx->rec_dup_frame_count++;
        app_camera_rec_count_video_frame(ctx, &ctx->rec_uvc_last_sec);
    }
}

/*
 * 切段。只由录线程调用, 录线程独占 ctx->avi 与音频状态, 因此本函数无需持
 * rec_uvc_mutex(enqueue 用那把锁只保护队列槽位)。分段的 3s 有界等待发生在
 * 录线程上, 不再卡住 feed 线程的预览解码。
 *
 * 与 DVP 的 app_camera_rec_wait_next_file() 不同, 这里等应用交路径是有界的。
 * 超时后只置 abort 标志, 由 feed 线程在锁外停录(在这里调 stop 会自锁)。
 */
static app_camera_ret_t app_camera_rec_uvc_next_file(app_camera_handle_t ctx)
{
    app_camera_ret_t app_ret;
    uint32_t waited_ms = 0;

    if (ctx->last_video_file) {
        FILE *fp = (FILE *)(long)ctx->avi->fdes;
        fget_name(fp, (u8 *)ctx->last_video_file, 128);
    }
    /* 尾巴音频归本段: AVI_close 之后就再也写不进去了 */
    app_camera_rec_uvc_drain_audio(ctx);

    /* 分段也要按本段实测帧率写头, 否则每段都按名义 fps 回放(同单文件追帧问题) */
    app_camera_rec_uvc_set_actual_fps(ctx);

    if (AVI_close(ctx->avi) != 0) {
        printf("failed to close UVC cycle AVI file\n");
        ctx->avi = NULL;
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        return APP_CAMERA_ERR_IO;
    }
    app_camera_rec_flush_wbuf(ctx);
    ctx->avi = NULL;

    ctx->rec_wait_path = 1;
    ctx->rec_path_ready = 0;
    ctx->rec_next_path[0] = '\0';
    os_sem_set(&ctx->rec_path_sem, 0);

    app_ret = app_camera_rec_post_event_value(ctx,
              APP_CAMERA_EVENT_REC_CYC_FILE,
              (int)++ctx->rec_uvc_cyc_count);
    if (app_ret != APP_CAMERA_OK) {
        ctx->rec_wait_path = 0;
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        return app_ret;
    }

    while (!ctx->rec_thread_exit_flag && !ctx->rec_uvc_abort &&
           !ctx->rec_path_ready && waited_ms < APP_CAMERA_REC_UVC_CYC_WAIT_MS) {
        os_sem_pend(&ctx->rec_path_sem, 1);
        waited_ms += 10;    /* 每次 pend 超时 1 tick = 10ms */
        /* 等待窗口内音频照常消费(丢弃), 防止 jlstream 音频流积压吃物理池 */
        if (ctx->audio_rec != NULL) {
            app_video_audio_rec_frame_t *af;

            while (app_video_audio_rec_get_frame(ctx->audio_rec, &af) == 0) {
                app_video_audio_rec_release_frame(af);
            }
        }
    }

    ctx->rec_wait_path = 0;

    if (ctx->rec_thread_exit_flag) {
        ctx->rec_path_ready = 0;
        return APP_CAMERA_OK;
    }
    if (!ctx->rec_path_ready) {
        ctx->rec_path_ready = 0;
        printf("UVC cycle record: no next path in %ums, abort\n",
               (unsigned)APP_CAMERA_REC_UVC_CYC_WAIT_MS);
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        ctx->rec_uvc_abort = 1;
        return APP_CAMERA_ERR_NOT_READY;
    }
    ctx->rec_path_ready = 0;
    if (ctx->rec_next_path[0] == '\0') {
        printf("UVC cycle record path is empty\n");
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        ctx->rec_uvc_abort = 1;
        return APP_CAMERA_ERR_INVALID_ARG;
    }

    strncpy(ctx->rec_attr.path, ctx->rec_next_path,
            sizeof(ctx->rec_attr.path) - 1u);
    ctx->rec_attr.path[sizeof(ctx->rec_attr.path) - 1u] = '\0';
    ctx->rec_next_path[0] = '\0';
    ctx->rec_frame_count = 0;
    ctx->rec_dup_frame_count = 0;
    ctx->rec_drop_frame_count = 0;
    ctx->rec_uvc_last_sec = 0;
    ctx->rec_uvc_sync_frame_base = 0;
    ctx->rec_uvc_file_base_ms = timer_get_ms();
    ctx->rec_uvc_sync_base_ms = ctx->rec_uvc_file_base_ms;

    app_ret = app_camera_rec_avi_open(ctx);
    if (app_ret != APP_CAMERA_OK) {
        app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        ctx->rec_uvc_abort = 1;
    }

    return app_ret;
}

/*
 * 停录收尾, 供 UVC 源关闭路径和 feed 线程的 abort 回调共用。
 * 不能走 app_camera_rec_stop(): 它在 src_need_stop() 为真时会回调
 * app_camera_src_close(), 而这两个调用点一个就在 src_close 内部(递归),
 * 一个跑在 feed 线程上(自己 join 自己)。源的生命周期由调用方负责。
 */
void app_camera_rec_uvc_stop_on_src_close(app_camera_handle_t ctx)
{
    if (ctx == NULL || ctx->src_type != APP_CAMERA_SRC_UVC) {
        return;
    }
    if (!ctx->vpss_venc_rec_enabled) {
        /* 状态机已不在录像, 但残留的音频 handle 仍要关, 否则
         * video_voice 流水线会一直占着 mic */
        app_camera_rec_audio_close(ctx);
        return;
    }
    app_camera_rec_uvc_stop(ctx);
    app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_STOPPED);
}

void app_camera_rec_uvc_handle_abort(app_camera_handle_t ctx)
{
    if (ctx == NULL || !ctx->rec_uvc_abort) {
        return;
    }
    ctx->rec_uvc_abort = 0;
    app_camera_rec_uvc_stop_on_src_close(ctx);
}

void app_camera_rec_uvc_write(app_camera_handle_t ctx, const uint8_t *data,
                              uint32_t len)
{
    if (ctx == NULL || data == NULL || len == 0 || !ctx->rec_uvc_active) {
        return;
    }

    /* H264 直写 MP4 仍留在 feed 线程: 该通路不参与预览解码, 且帧率低。 */
    if (ctx->uvc_is_h264) {
        if (!ctx->rec_uvc_mutex_ready ||
            os_mutex_pend(&ctx->rec_uvc_mutex, APP_CAMERA_REC_UVC_MUTEX_TICK) != OS_NO_ERR) {
            return;
        }
        if (ctx->rec_uvc_active && !ctx->rec_paused) {
            app_camera_rec_uvc_mov_write(ctx, data, len);
        }
        os_mutex_post(&ctx->rec_uvc_mutex);
        return;
    }

    /* MJPEG: 只入队, 写卡与音频由录线程异步完成, feed 线程立即返回去还帧池。 */
    app_camera_rec_uvc_enqueue(ctx, data, len);
}

/*
 * UVC MJPEG 录像线程。从队列取帧写 AVI, 并排空音频队列。
 *
 * 录线程独占 ctx->avi 与音频状态(不持 rec_uvc_mutex, 那把锁只保护队列槽位),
 * 因此可与 feed 线程的解码真正并行——stop 收尾前会先 join 本线程再拆 AVI。
 * 优先级低于 feed, SD 写让出 CPU 给解码。
 */
static void app_camera_rec_uvc_thread(void *parm)
{
    app_camera_handle_t ctx = (app_camera_handle_t)parm;
    struct app_camera_rec_uvc_slot *slot;

    while (!ctx->rec_thread_exit_flag) {
        /* 每轮先排空音频: 暂停/停录时 drain 内部只释放不写, 防止 lbuf 积压。 */
        app_camera_rec_uvc_drain_audio(ctx);

        if (!ctx->rec_uvc_active || ctx->rec_paused || ctx->avi == NULL) {
            app_camera_rec_uvc_drop_pending(ctx);
            os_sem_pend(&ctx->rec_uvc_frame_sem, APP_CAMERA_REC_UVC_DRAIN_TICK);
            continue;
        }

        /* 等一帧或 100ms 超时(超时只为下一轮排音频, 帧到达时 enqueue 会
         * post 立即唤醒)。pend 与 enqueue 的 post 基本一一配对, 饱和度下降
         * 后残留计数只会造成几次无槽空转即清空, 不会无限累积。 */
        os_sem_pend(&ctx->rec_uvc_frame_sem, APP_CAMERA_REC_UVC_DRAIN_TICK);

        slot = app_camera_rec_uvc_take(ctx);
        if (slot == NULL) {
            continue;
        }

        /* 补重复帧只为对齐音轨时间线(无音频时视频时长/帧率都该取实测值)。
         * 一旦补帧, rec_frame_count 会被垫回名义 fps, 收尾的实测帧率就失真
         * —— 15fps 的 720p MJPEG 被当成 27~30fps 写进头, 回放 1.8 倍速。 */
        if (ctx->rec_uvc_audio_on) {
            app_camera_rec_uvc_dup_to_clock(ctx);
        }

        if (AVI_write_frame(ctx->avi, (const char *)slot->data,
                            (long)slot->len, 1) != 0) {
            printf("failed to write UVC AVI frame, len=%u\n", slot->len);
            app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
        } else {
            app_camera_rec_count_video_frame(ctx, &ctx->rec_uvc_last_sec);
        }

        slot->locked = 0;

        if (ctx->rec_thread_exit_flag) {
            break;
        }
        if (ctx->rec_uvc_cyc_frame > 0 &&
            (uint32_t)ctx->rec_frame_count >= ctx->rec_uvc_cyc_frame) {
            app_camera_rec_uvc_next_file(ctx);
        }
    }

    ctx->rec_uvc_thread_pid = 0;
    return;
}

static app_camera_ret_t app_camera_rec_video_dup_to_clock(app_camera_handle_t ctx,
        uint32_t *last_rec_sec,
        uint32_t cyc_frame,
        uint32_t *cyc_count,
        uint32_t *file_base_ms,
        uint32_t *sync_base_ms,
        uint8_t *sync_started,
        uint8_t *did_dup)
{
    uint32_t now_ms;
    uint32_t elapsed_ms;
    uint32_t expected_frames;
    uint32_t dup_count;
    app_camera_ret_t app_ret;

    if (did_dup != NULL) {
        *did_dup = 0;
    }

    if (ctx->rec_frame_count <= 0) {
        return APP_CAMERA_OK;
    }

    now_ms = timer_get_ms();
    elapsed_ms = now_ms - *sync_base_ms;
    expected_frames = (uint32_t)(((uint64_t)elapsed_ms * ctx->rec_attr.fps) / 1000u);
    if (expected_frames <= (uint32_t)ctx->rec_frame_count) {
        return APP_CAMERA_OK;
    }

    dup_count = expected_frames - (uint32_t)ctx->rec_frame_count;
    if (dup_count > APP_CAMERA_REC_MAX_DUP_FRAMES) {
        dup_count = APP_CAMERA_REC_MAX_DUP_FRAMES;
    }

    while (dup_count-- > 0 && !ctx->rec_thread_exit_flag) {
        app_ret = app_camera_rec_video_dup_write(ctx, last_rec_sec);
        if (app_ret != APP_CAMERA_OK) {
            return app_ret;
        }
        if (did_dup != NULL) {
            *did_dup = 1;
        }

        app_ret = app_camera_rec_check_cycle(ctx,
                                             last_rec_sec,
                                             cyc_frame,
                                             cyc_count,
                                             file_base_ms,
                                             sync_base_ms,
                                             sync_started);
        if (app_ret != APP_CAMERA_OK || ctx->rec_thread_exit_flag) {
            return app_ret;
        }

        if (ctx->rec_frame_count <= 0) {
            break;
        }
    }

    return APP_CAMERA_OK;
}

static mpi_ret_t app_camera_rec_release_stream(app_camera_handle_t ctx,
        const mpi_stream_t *stream)
{
    mpi_ret_t ret;

    if (ctx->rec_stream_mutex_ready) {
        os_mutex_pend(&ctx->rec_stream_mutex, 0);
        ret = mpi_venc_release_stream(ctx->venc_chn_rec, stream);
        os_mutex_post(&ctx->rec_stream_mutex);
        return ret;
    }

    return mpi_venc_release_stream(ctx->venc_chn_rec, stream);
}

#if APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE
static int app_camera_rec_stream_take(app_camera_handle_t ctx, mpi_stream_t *stream)
{
    int ready = 0;

    os_mutex_pend(&ctx->rec_stream_mutex, 0);
    if (ctx->rec_stream_ready) {
        *stream = ctx->rec_latest_stream;
        ctx->rec_stream_ready = 0;
        ready = 1;
    }
    os_mutex_post(&ctx->rec_stream_mutex);

    return ready;
}

static void app_camera_rec_capture_thread(void *parm)
{
    app_camera_handle_t ctx = (app_camera_handle_t)parm;

    while (!ctx->rec_thread_exit_flag) {
        mpi_stream_t stream = {0};
        mpi_stream_t stale_stream = {0};
        mpi_ret_t ret;
        int has_stale = 0;

        ret = mpi_venc_get_stream(ctx->venc_chn_rec, &stream, 10);
        if (ret == MPI_ERR_EMPTY || ret == MPI_ERR_NOT_READY) {
            continue;
        }
        if (ret != MPI_SUCCESS) {
            if (!ctx->rec_thread_exit_flag) {
                printf("failed to capture VENC stream, ret=%d\n", ret);
                ctx->rec_thread_exit_flag = 1;
                app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
            }
            break;
        }
        if (stream.addr == NULL || stream.len == 0) {
            if (app_camera_rec_release_stream(ctx, &stream) != MPI_SUCCESS) {
                printf("failed to release empty captured VENC stream\n");
                ctx->rec_thread_exit_flag = 1;
                app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
                break;
            }
            continue;
        }

        os_mutex_pend(&ctx->rec_stream_mutex, 0);
        if (ctx->rec_stream_ready) {
            stale_stream = ctx->rec_latest_stream;
            has_stale = 1;
        }
        ctx->rec_latest_stream = stream;
        ctx->rec_stream_ready = 1;
        os_mutex_post(&ctx->rec_stream_mutex);


        if (has_stale) {
            ctx->rec_drop_frame_count++;
        }

        if (has_stale &&
            app_camera_rec_release_stream(ctx, &stale_stream) != MPI_SUCCESS) {
            printf("failed to release replaced VENC stream\n");
            ctx->rec_thread_exit_flag = 1;
            app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
            break;
        }
    }
}

static void app_camera_rec_capture_release_pending(app_camera_handle_t ctx)
{
    mpi_stream_t stream = {0};

    if (!ctx->rec_stream_mutex_ready ||
        !app_camera_rec_stream_take(ctx, &stream)) {
        return;
    }
    if (app_camera_rec_release_stream(ctx, &stream) != MPI_SUCCESS) {
        printf("failed to release pending VENC stream\n");
    }
}
#endif

static void app_camera_rec_thread(void *parm)
{
    app_camera_handle_t ctx = (app_camera_handle_t)parm;
    uint32_t cyc_frame = 0;
    uint32_t cyc_count = 0;
    uint32_t last_rec_sec = 0;
    uint32_t file_base_ms = timer_get_ms();
    uint32_t sync_base_ms = file_base_ms;
    uint8_t sync_started = 0;

    if (ctx->rec_attr.cyc_sec > 0) {
        cyc_frame = ctx->rec_attr.cyc_sec * ctx->rec_attr.fps;
    }

    while (!ctx->rec_thread_exit_flag) {
        mpi_stream_t video_stream = {0};
        app_video_audio_rec_frame_t *audio_frame = NULL;
        mpi_ret_t ret;
        int got_video = 0;
        int wrote = 0;

#if APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE
        got_video = app_camera_rec_stream_take(ctx, &video_stream);
#else
        ret = mpi_venc_get_stream(ctx->venc_chn_rec,
                                  &video_stream,
                                  0);
        if (ret == MPI_SUCCESS) {
            if (video_stream.addr != NULL && video_stream.len > 0) {
                got_video = 1;
            } else if (app_camera_rec_release_stream(ctx, &video_stream) != MPI_SUCCESS) {
                printf("failed to release empty VENC stream\n");
                app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
                break;
            }
        } else if (ret != MPI_ERR_EMPTY && ret != MPI_ERR_NOT_READY) {
            printf("failed to get VENC stream, ret=%d\n", ret);
            app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
            break;
        }
#endif

        /* 暂停: 编码链路与 AVI 文件保持打开, 丢弃暂停期间的音视频帧, 恢复后同一文件续写 */
        if (ctx->rec_paused) {
            if (got_video) {
                mpi_ret_t rel = app_camera_rec_release_stream(ctx, &video_stream);
                if (rel != MPI_SUCCESS) {
                    printf("failed to release paused VENC stream, ret=%d\n", rel);
                    app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
                    break;
                }
            }
            if (ctx->audio_rec != NULL) {
                while (app_video_audio_rec_get_frame(ctx->audio_rec, &audio_frame) == 0) {
                    app_video_audio_rec_release_frame(audio_frame);
                }
            }
            sync_started = 0;  /* 恢复后重立时间基线, 防止补帧补偿暂停时长 */
            os_time_dly(1);
            continue;
        }

#if !APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE
        if (ctx->audio_rec != NULL) {
            while (1) {
                int audio_ret = app_video_audio_rec_get_frame(ctx->audio_rec, &audio_frame);

                if (audio_ret == 0) {
                    app_camera_ret_t app_ret = app_camera_rec_audio_frame_write(ctx,
                                               audio_frame,
                                               file_base_ms);

                    app_video_audio_rec_release_frame(audio_frame);
                    wrote = 1;
                } else {
                    break;
                }
            }
        }
#endif

        if (got_video) {
            app_camera_ret_t app_ret;

            app_ret = app_camera_rec_video_write(ctx,
                                                 &video_stream,
                                                 &last_rec_sec,
                                                 file_base_ms);
            ret = app_camera_rec_release_stream(ctx, &video_stream);
            if (app_ret != APP_CAMERA_OK) {
                break;
            }
            if (ret != MPI_SUCCESS) {
                printf("failed to release VENC stream, ret=%d\n", ret);
                app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_ERROR);
                break;
            }
        }

#if APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE
        if (ctx->audio_rec != NULL) {
            int audio_ret;
            int audio_err = 0;

            /* 必须排空: MP3@16k 每秒产出 27.78 帧, 主循环速率可能低于它,
             * 每轮只取 1 帧会让音频积压, AVI_close 时尾部整段丢失 */
            while ((audio_ret = app_video_audio_rec_get_frame(ctx->audio_rec,
                                &audio_frame)) == 0) {
                if (app_camera_rec_audio_frame_write(ctx, audio_frame,
                                                     file_base_ms) != APP_CAMERA_OK) {
                    audio_err = 1;
                }
                app_video_audio_rec_release_frame(audio_frame);
                wrote = 1;
                if (audio_err) {
                    break;
                }
            }
            if (audio_err) {
                break;      /* 与原逻辑一致: 写失败退出录制线程 */
            }
        }
#endif

        if (got_video) {
            app_camera_ret_t app_ret;

            if (!sync_started) {
                uint32_t now_ms = timer_get_ms();

                file_base_ms = now_ms;
                sync_base_ms = now_ms;
                sync_started = 1;
            }
            wrote = 1;

            app_ret = app_camera_rec_check_cycle(ctx,
                                                 &last_rec_sec,
                                                 cyc_frame,
                                                 &cyc_count,
                                                 &file_base_ms,
                                                 &sync_base_ms,
                                                 &sync_started);
            if (app_ret != APP_CAMERA_OK || ctx->rec_thread_exit_flag) {
                break;
            }
        }

        if (!ctx->rec_thread_exit_flag && sync_started) {
            app_camera_ret_t app_ret;
            uint8_t did_dup = 0;

            app_ret = app_camera_rec_video_dup_to_clock(ctx,
                      &last_rec_sec,
                      cyc_frame,
                      &cyc_count,
                      &file_base_ms,
                      &sync_base_ms,
                      &sync_started,
                      &did_dup);
            if (app_ret != APP_CAMERA_OK || ctx->rec_thread_exit_flag) {
                break;
            }
            if (did_dup) {
                wrote = 1;
            }
        }

        if (wrote && !ctx->rec_thread_exit_flag) {
            app_camera_rec_prealloc_step(ctx);
        }

        if (!wrote) {
            os_time_dly(1);
        }
    }
}

static int app_camera_rec_jpeg_hw_lock(void)
{
    if (mpi_vdec_jpeg_decode_lock(APP_CAMERA_REC_JPEG_LOCK_TICKS) == 0) {
        return 1;
    }
    printf("record: jpeg hw lock timeout, proceed unprotected\n");
    return 0;
}

static void app_camera_rec_jpeg_hw_unlock(int locked)
{
    if (locked) {
        mpi_vdec_jpeg_decode_unlock();
    }
}

static app_camera_ret_t app_camera_vpss_venc_bind_open_inner(app_camera_handle_t ctx,
        const app_camera_rec_attr_t *attr)
{
    mpi_ret_t ret;
    app_camera_ret_t app_ret;
    mpi_vpss_chn_attr_t chn_attr = {0};
    mpi_venc_chn_attr_t venc_attr = {0};
    mpi_chn_t vpss_chn_src;
    mpi_chn_t venc_chn_dst;

    if (ctx->vpss_venc_rec_enabled) {
        printf("record is already started\n");
        return APP_CAMERA_ERR_STATE;
    }

    ret = mpi_vpss_find_free_chn(ctx->vpss_grp, &ctx->vpss_chn_rec);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VPSS record channel\n");
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    chn_attr.width = attr->width;
    chn_attr.height = attr->height;
    chn_attr.format = APP_CAMERA_REC_FORMAT;
    chn_attr.yuv_order = APP_CAMERA_REC_YUV_ORDER;
    chn_attr.mirror = 0;
    chn_attr.output_mode = MPI_VPSS_OUTPUT_ONLINE;
#if defined CONFIG_CPU_BR33
    chn_attr.hw_id = ctx->record_osd.enable ? MPI_VPSS_HW_IMC_DST0 : MPI_VPSS_HW_AUTO;
#else
    chn_attr.hw_id = MPI_VPSS_HW_AUTO;
#endif
    chn_attr.buf_addr = NULL;
    chn_attr.buf_size = calc_online_buf_size(chn_attr.width, chn_attr.format);
    chn_attr.dst_fps  = (u16)attr->fps;
    ret = mpi_vpss_create_chn(ctx->vpss_grp, ctx->vpss_chn_rec, &chn_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to set VPSS record channel attributes\n");
        return APP_CAMERA_ERR_NOT_FOUND;
    }

    ret = mpi_vpss_enable_chn(ctx->vpss_grp, ctx->vpss_chn_rec);
    if (ret != MPI_SUCCESS) {
        printf("failed to enable VPSS record channel\n");
        goto err_destroy_vpss_chn;
    }

    //TODO
    ctx->venc_dev_rec = APP_CAMERA_REC_VENC_HW_DEV;

    ret = mpi_venc_find_free_chn(&ctx->venc_chn_rec);
    if (ret != MPI_SUCCESS) {
        printf("failed to find free VENC channel\n");
        goto err_disable_vpss_chn;
    }

    venc_attr.hw_dev = ctx->venc_dev_rec;
    venc_attr.type = MPI_VENC_TYPE_JPEG;
    venc_attr.input_mode = MPI_VENC_INPUT_ONLINE;
    venc_attr.quality = attr->quality ? attr->quality : APP_CAMERA_REC_DEFAULT_QUALITY;
    venc_attr.abr_kbps = attr->abr_kbps ? attr->abr_kbps : APP_CAMERA_REC_VENC_ABR_KBPS;
    venc_attr.fps = attr->enc_fps ? attr->enc_fps : (attr->fps ? attr->fps : APP_CAMERA_REC_FRAME_RATE);
    venc_attr.stream_buf_size = attr->stream_buf_size ? attr->stream_buf_size : APP_CAMERA_REC_STREAM_BUF_SIZE;
    venc_attr.in_width = attr->width;
    venc_attr.in_height = attr->height;
    venc_attr.in_format = chn_attr.format;
    venc_attr.in_yuv_order = chn_attr.yuv_order;

    ret = mpi_venc_create_chn(ctx->venc_chn_rec, &venc_attr);
    if (ret != MPI_SUCCESS) {
        printf("failed to create VENC channel\n");
        goto err_disable_vpss_chn;
    }

    ret = mpi_venc_start_chn(ctx->venc_chn_rec);
    if (ret != MPI_SUCCESS) {
        printf("failed to start VENC channel\n");
        goto err_destroy_venc_chn;
    }

    app_ret = app_camera_osd_apply(ctx, ctx->vpss_grp, &ctx->record_osd, ctx->vpss_chn_rec);
    if (app_ret != APP_CAMERA_OK) {
        printf("failed to apply record OSD, keep record running ret=%d\n", app_ret);
    }

    vpss_chn_src.mod_id = MPI_MOD_ID_VPSS;
    vpss_chn_src.dev_id = ctx->vpss_grp;
    vpss_chn_src.chn_id = ctx->vpss_chn_rec;

    venc_chn_dst.mod_id = MPI_MOD_ID_VENC;
    venc_chn_dst.dev_id = ctx->venc_dev_rec;
    venc_chn_dst.chn_id = ctx->venc_chn_rec;

    ret = mpi_sys_bind(&vpss_chn_src, &venc_chn_dst);
    if (ret != MPI_SUCCESS) {
        printf("failed to bind VPSS channel and VENC channel\n");
        goto err_disable_osd;
    }

    ctx->vpss_venc_rec_enabled = 1;

    return APP_CAMERA_OK;

err_disable_osd:
    app_camera_osd_disable(ctx, ctx->vpss_grp, &ctx->record_osd, ctx->vpss_chn_rec);
    mpi_venc_stop_chn(ctx->venc_chn_rec);
err_destroy_venc_chn:
    mpi_venc_destroy_chn(ctx->venc_chn_rec);
err_disable_vpss_chn:
    mpi_vpss_disable_chn(ctx->vpss_grp, ctx->vpss_chn_rec);
err_destroy_vpss_chn:
    mpi_vpss_destroy_chn(ctx->vpss_grp, ctx->vpss_chn_rec);
    return APP_CAMERA_ERR_IO;
}

static app_camera_ret_t app_camera_vpss_venc_bind_open(app_camera_handle_t ctx,
        const app_camera_rec_attr_t *attr)
{
    int locked = app_camera_rec_jpeg_hw_lock();
    app_camera_ret_t ret = app_camera_vpss_venc_bind_open_inner(ctx, attr);

    app_camera_rec_jpeg_hw_unlock(locked);
    return ret;
}

static app_camera_ret_t app_camera_rec_avi_start(app_camera_handle_t ctx,
        const app_camera_rec_attr_t *attr)
{
    app_camera_ret_t app_ret;

    memcpy(&ctx->rec_attr, attr, sizeof(app_camera_rec_attr_t));
    ctx->rec_frame_count = 0;
    ctx->rec_dup_frame_count = 0;
    ctx->rec_drop_frame_count = 0;
    ctx->rec_paused = 0;  /* 新一段录像必须清暂停标志, 否则 pause→stop→start 后一直丢帧 */
    ctx->rec_wait_path = 0;
    ctx->rec_path_ready = 0;
    ctx->rec_next_path[0] = '\0';
    os_sem_create(&ctx->rec_path_sem, 0);

    app_ret = app_camera_rec_avi_open(ctx);
    if (app_ret != APP_CAMERA_OK) {
        os_sem_del(&ctx->rec_path_sem, OS_DEL_ALWAYS);
    }

    return app_ret;
}

static app_camera_ret_t app_camera_rec_worker_start(app_camera_handle_t ctx)
{
    ctx->rec_thread_exit_flag = 0;
    ctx->rec_capture_thread_pid = 0;
    ctx->rec_thread_pid = 0;
#if APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE
    ctx->rec_stream_ready = 0;
    memset(&ctx->rec_latest_stream, 0, sizeof(ctx->rec_latest_stream));
    if (os_mutex_create(&ctx->rec_stream_mutex) != OS_NO_ERR) {
        printf("failed to create record stream mutex\n");
        return APP_CAMERA_ERR_IO;
    }
    ctx->rec_stream_mutex_ready = 1;
    snprintf(ctx->rec_capture_thread_name,
             sizeof(ctx->rec_capture_thread_name),
             "rec_cap_%d", ctx->camera_id);
    if (thread_fork(ctx->rec_capture_thread_name,
                    APP_CAMERA_REC_WORKER_PRIO,
                    APP_CAMERA_REC_CAPTURE_WORKER_STACK,
                    0,
                    &ctx->rec_capture_thread_pid,
                    app_camera_rec_capture_thread,
                    (void *)ctx) != 0) {
        printf("failed to create record capture thread :%s \n",
               ctx->rec_capture_thread_name);
        os_mutex_del(&ctx->rec_stream_mutex, OS_DEL_ALWAYS);
        ctx->rec_stream_mutex_ready = 0;
        return APP_CAMERA_ERR_IO;
    }
#endif
    snprintf(ctx->rec_thread_name, sizeof(ctx->rec_thread_name), "rec_avi_%d", ctx->camera_id);
    if (thread_fork(ctx->rec_thread_name,
                    APP_CAMERA_REC_WORKER_PRIO,
                    APP_CAMERA_REC_WORKER_STACK,
                    0,
                    &ctx->rec_thread_pid,
                    app_camera_rec_thread,
                    (void *)ctx) != 0) {
        printf("failed to create record thread :%s \n", ctx->rec_thread_name);
#if APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE
        ctx->rec_thread_exit_flag = 1;
        thread_kill(&ctx->rec_capture_thread_pid, KILL_WAIT);
        ctx->rec_capture_thread_pid = 0;
        app_camera_rec_capture_release_pending(ctx);
        os_mutex_del(&ctx->rec_stream_mutex, OS_DEL_ALWAYS);
        ctx->rec_stream_mutex_ready = 0;
#endif
        return APP_CAMERA_ERR_IO;
    }

    return APP_CAMERA_OK;
}

static app_camera_ret_t app_camera_rec_avi_stop(app_camera_handle_t ctx)
{
    app_camera_ret_t app_ret = APP_CAMERA_OK;

    if (ctx->rec_thread_pid || ctx->rec_capture_thread_pid) {
        ctx->rec_thread_exit_flag = 1;
        os_sem_post(&ctx->rec_path_sem);
#if APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE
        if (ctx->rec_capture_thread_pid) {
            thread_kill(&ctx->rec_capture_thread_pid, KILL_WAIT);
            ctx->rec_capture_thread_pid = 0;
        }
#endif
    }
    if (ctx->rec_thread_pid) {
        thread_kill(&ctx->rec_thread_pid, KILL_WAIT);
        ctx->rec_thread_pid = 0;
    }
    /* kill 后线程已退: 补排空 audio_stop 压入的 PCM 尾巴, 不会与本处并发消费同一 lbuf。 */
    if (ctx->audio_rec != NULL && ctx->avi != NULL) {
        app_video_audio_rec_frame_t *af = NULL;

        while (app_video_audio_rec_get_frame(ctx->audio_rec, &af) == 0) {
            int wr = app_camera_rec_audio_frame_write(ctx, af, 0);

            app_video_audio_rec_release_frame(af);
            if (wr != APP_CAMERA_OK) {
                break;
            }
        }
    }
#if APP_CAMERA_REC_DROP_OLD_FRAMES_ENABLE
    if (ctx->rec_stream_mutex_ready) {
        app_camera_rec_capture_release_pending(ctx);
        os_mutex_del(&ctx->rec_stream_mutex, OS_DEL_ALWAYS);
        ctx->rec_stream_mutex_ready = 0;
    }
#endif
    printf("record stop frame count: %d\n", ctx->rec_frame_count);
    if (ctx->avi) {
        /* 收尾对账: 视频时长 vs 音频时长, diff_ms 应该接近 0 */
        {
            long nv = AVI_video_frames(ctx->avi);
            long ab = AVI_audio_bytes(ctx->avi);
            /* vfps 用收尾校准后的真实帧率, 与写进文件头的一致 */
            uint32_t vfps = (ctx->avi->fps > 0.5) ?
                            (uint32_t)(ctx->avi->fps + 0.5) :
                            (ctx->rec_attr.playback_fps ?
                             ctx->rec_attr.playback_fps : ctx->rec_attr.fps);
            uint32_t v_ms = vfps ?
                            (uint32_t)((uint64_t)nv * 1000u / vfps) : 0;
            uint32_t a_rate = (uint32_t)AVI_audio_rate(ctx->avi);
            uint32_t a_ms = 0;

            if (AVI_audio_format(ctx->avi) == 0x55) {           /* MP3: 按压缩码率算 */
                long kbps = AVI_audio_mp3rate(ctx->avi);

                if (kbps > 0) {
                    a_ms = (uint32_t)((uint64_t)ab * 8u / (uint32_t)kbps);
                }
            } else {                                            /* PCM */
                uint32_t bps = a_rate *
                               (uint32_t)AVI_audio_channels(ctx->avi) *
                               ((uint32_t)AVI_audio_bits(ctx->avi) / 8u);

                if (bps > 0) {
                    a_ms = (uint32_t)((uint64_t)ab * 1000u / bps);
                }
            }
            printf("[VREC] stop: frames=%ld cap_fps=%u play_fps=%u a_rate=%u drop=%u dup=%d video_ms=%u audio_ms=%u diff_ms=%d\n",
                   nv, ctx->rec_attr.fps, vfps, a_rate, ctx->rec_drop_frame_count, ctx->rec_dup_frame_count,
                   v_ms, a_ms, (int)v_ms - (int)a_ms);
            {
                int32_t diff_ms = (int32_t)v_ms - (int32_t)a_ms;
                uint32_t block_ms = ctx->rec_attr.audio_frame_interval_ms ?
                                    ctx->rec_attr.audio_frame_interval_ms : 500u;
                uint32_t cap_fps = ctx->rec_attr.fps ? ctx->rec_attr.fps : vfps;
                uint32_t tol_ms = 0;

                if (vfps && cap_fps) {
                    tol_ms = (uint32_t)((uint64_t)block_ms * cap_fps / vfps) + (1000u / vfps);
                }
                if (tol_ms < 100u) {
                    tol_ms = 100u;
                }

                if (a_ms && (diff_ms > (int32_t)tol_ms || diff_ms < -(int32_t)tol_ms)) {
                    log_error("[AVI_MUX] A/V declared duration mismatch: video_ms=%u audio_ms=%u diff=%d tol=%u (playback_fps=%u audio_rate=%u)\n",
                              v_ms, a_ms, (int)diff_ms, tol_ms, vfps, a_rate);
                }
            }
        }

        /* 记实际文件名, 入库由应用层延迟 (AVI_close 后立即重开读破坏 JLFS 缓冲) */
        if (ctx->last_video_file) {
            FILE *fp = (FILE *)(long)ctx->avi->fdes;
            fget_name(fp, (u8 *)ctx->last_video_file, 128);
        }
        int ret = AVI_close(ctx->avi);
        app_camera_rec_flush_wbuf(ctx);
        if (ret != 0 && ctx->rec_frame_count > 0) {
            printf("failed to close AVI file, ret=%d\n", ret);
            app_ret = APP_CAMERA_ERR_IO;
        }
        ctx->avi = NULL;
        //录像整体停止: 释放跨段复用缓存的 idx 池(64KB), 下次录像 start 再分配
        AVI_release_idx_pool();
    }
    ctx->rec_wait_path = 0;
    ctx->rec_path_ready = 0;
    ctx->rec_next_path[0] = '\0';
    os_sem_del(&ctx->rec_path_sem, OS_DEL_ALWAYS);

    return app_ret;
}


static app_camera_ret_t app_camera_vpss_venc_bind_close_inner(app_camera_handle_t ctx)
{
    mpi_ret_t ret;
    mpi_chn_t vpss_chn_src = {.mod_id = MPI_MOD_ID_VPSS, .dev_id = ctx->vpss_grp, .chn_id = ctx->vpss_chn_rec};
    mpi_chn_t venc_chn_dst = {.mod_id = MPI_MOD_ID_VENC, .dev_id = ctx->venc_dev_rec, .chn_id = ctx->venc_chn_rec};

    if (!ctx->vpss_venc_rec_enabled) {
        printf("record not started\n");
        return APP_CAMERA_ERR_NOT_READY;
    }

    if (app_camera_osd_disable(ctx, ctx->vpss_grp, &ctx->record_osd,
                               ctx->vpss_chn_rec) != APP_CAMERA_OK) {
        printf("failed to disable record OSD\n");
    }

    ret = mpi_sys_unbind(&vpss_chn_src, &venc_chn_dst);
    if (ret != MPI_SUCCESS) {
        printf("failed to unbind VPSS and VENC\n");
    }

    ret = mpi_venc_stop_chn(ctx->venc_chn_rec);
    if (ret != MPI_SUCCESS) {
        printf("failed to stop VENC channel\n");

    }

    ret = mpi_venc_destroy_chn(ctx->venc_chn_rec);
    if (ret != MPI_SUCCESS) {
        printf("failed to destroy VENC channel\n");
    }

    ret = mpi_vpss_disable_chn(ctx->vpss_grp, ctx->vpss_chn_rec);
    if (ret != MPI_SUCCESS) {
        printf("failed to disable VPSS record channel\n");
    }
    ret = mpi_vpss_destroy_chn(ctx->vpss_grp, ctx->vpss_chn_rec);
    if (ret != MPI_SUCCESS) {
        printf("failed to destroy VPSS record channel\n");
    }

    ctx->vpss_venc_rec_enabled = 0;

    return APP_CAMERA_OK;
}

static app_camera_ret_t app_camera_vpss_venc_bind_close(app_camera_handle_t ctx)
{
    int locked = app_camera_rec_jpeg_hw_lock();
    app_camera_ret_t ret = app_camera_vpss_venc_bind_close_inner(ctx);

    app_camera_rec_jpeg_hw_unlock(locked);
    return ret;
}

/*
 * UVC 录像启动: 与 DVP 通路不同, 这里没有 VPSS 录像通道、VENC 实例或
 * 工作线程。UVC feed 线程自己写原始帧(app_camera_rec_uvc_write):
 * MJPEG 写入 AVI, H264 写入 MP4, 从而让唯一的共享 JPEG 编解码器保持空闲。
 * vpss_venc_rec_enabled 仅复用为对外 API 可见的 "录像中" 状态。
 *
 * MJPEG 分支与 DVP 对齐: 有音轨、支持 cyc_sec 分段。分段时等应用交路径
 * 是有界的(见 app_camera_rec_uvc_next_file), 不会卡死 feed 线程。
 * H264 分支保持原样: MP4 muxer 这版没有 AAC 的 ASC 通道, 只能无音频。
 */
static app_camera_ret_t app_camera_rec_uvc_start(app_camera_handle_t ctx,
        const app_camera_rec_attr_t *attr)
{
    app_camera_ret_t app_ret;
    app_camera_rec_attr_t uvc_attr;
    uint16_t width;
    uint16_t height;
    uint16_t fps;

    width = ctx->uvc_width ? ctx->uvc_width : attr->width;
    height = ctx->uvc_height ? ctx->uvc_height : attr->height;
    if (ctx->uvc_is_h264) {
        /* MP4 时间戳按固定帧率生成, 见宏定义 */
        fps = APP_CAMERA_REC_UVC_H264_FPS;
    } else if (ctx->uvc_meas_fps >= APP_CAMERA_REC_UVC_FPS_MIN &&
               ctx->uvc_meas_fps <= APP_CAMERA_REC_UVC_FPS_MAX) {
        /* 实测帧率优先: 描述符写的 30fps 在 720p MJPEG 上经常只有一半 */
        fps = (uint16_t)ctx->uvc_meas_fps;
    } else {
        fps = ctx->uvc_fps ? ctx->uvc_fps : attr->fps;
    }

    /* 容器头必须与直通帧的实际尺寸一致, 否则回放会异常 */
    memcpy(&uvc_attr, attr, sizeof(uvc_attr));
    uvc_attr.width = width;
    uvc_attr.height = height;
    uvc_attr.fps = fps;
    if (ctx->uvc_is_h264) {
        uvc_attr.cyc_sec = 0;
        uvc_attr.audio_enable = 0;
    }

    if (ctx->uvc_is_h264) {
        /* app_camera_rec_avi_start() 也会复位每次录像相关的状态 */
        memcpy(&ctx->rec_attr, &uvc_attr, sizeof(ctx->rec_attr));
        ctx->rec_frame_count = 0;
        ctx->rec_paused = 0;
        app_ret = app_camera_rec_uvc_mov_start(ctx, &uvc_attr);
        if (app_ret != APP_CAMERA_OK) {
            return app_ret;
        }
    } else {
        /* 先开音频: app_camera_rec_avi_open() 靠 ctx->audio_rec 判断是否
         * 声明音轨, 顺序不能反。audio_enable 为 0 时 open 内部直接返回。 */
        app_ret = app_camera_rec_audio_open(ctx, &uvc_attr);
        if (app_ret != APP_CAMERA_OK) {
            return app_ret;
        }
        app_ret = app_camera_rec_avi_start(ctx, &uvc_attr);
        if (app_ret != APP_CAMERA_OK) {
            app_camera_rec_audio_close(ctx);
            return app_ret;
        }
    }

    /*
     * 锁的生存期跟随 UVC 源而不是单次录像: feed 线程在停录后仍在运行,
     * 若在 stop 里销毁, 恰好越过 active 检查的写入会 pend 到已释放的锁。
     * 由 app_camera_uvc_src_close() 在 feed 线程退出后统一销毁。
     */
    if (!ctx->rec_uvc_mutex_ready) {
        if (os_mutex_create(&ctx->rec_uvc_mutex) != OS_NO_ERR) {
            printf("failed to create UVC record mutex\n");
            goto err_stop_video;
        }
        ctx->rec_uvc_mutex_ready = 1;
    }
    if (!ctx->uvc_is_h264) {
        app_ret = app_camera_rec_audio_start(ctx);
        if (app_ret != APP_CAMERA_OK) {
            app_camera_rec_audio_close(ctx);
            goto err_stop_video;
        }
    }

    ctx->rec_uvc_last_sec = 0;
    ctx->rec_uvc_start_ms = timer_get_ms();
    ctx->rec_uvc_file_base_ms = ctx->rec_uvc_start_ms;
    ctx->rec_uvc_sync_base_ms = ctx->rec_uvc_start_ms;
    ctx->rec_uvc_sync_frame_base = 0;
    ctx->rec_uvc_paused_ms = 0;
    ctx->rec_uvc_pause_start_ms = 0;
    ctx->rec_uvc_cyc_count = 0;
    ctx->rec_uvc_cyc_frame = ctx->uvc_is_h264 ? 0u
                             : (uint32_t)uvc_attr.cyc_sec * uvc_attr.fps;
    ctx->rec_uvc_abort = 0;
    ctx->rec_uvc_audio_on = ctx->uvc_is_h264 ? 0u : uvc_attr.audio_enable;
    ctx->rec_thread_exit_flag = 0;
    ctx->rec_paused = 0;
    ctx->rec_uvc_active = 1;
    ctx->vpss_venc_rec_enabled = 1;

    /* MJPEG: 建录像队列 + 独立录线程, 把写卡从 feed 线程摘出去。
     * H264 不需要队列, 仍由 feed 线程直写 MP4。 */
    if (!ctx->uvc_is_h264) {
        if (app_camera_rec_uvc_queue_init(ctx) != 0) {
            printf("failed to init UVC record queue\n");
            goto err_stop_video;
        }
        snprintf(ctx->rec_uvc_thread_name, sizeof(ctx->rec_uvc_thread_name),
                 "cam_uvc_rec");
        ctx->rec_uvc_thread_pid = 0;
        if (thread_fork(ctx->rec_uvc_thread_name,
                        APP_CAMERA_REC_UVC_THREAD_PRIO,
                        APP_CAMERA_REC_UVC_THREAD_STACK,
                        0,
                        &ctx->rec_uvc_thread_pid,
                        app_camera_rec_uvc_thread,
                        ctx) != 0) {
            printf("failed to create UVC record thread\n");
            app_camera_rec_uvc_queue_deinit(ctx);
            goto err_stop_video;
        }
    }

    app_camera_rec_post_event(ctx, APP_CAMERA_EVENT_REC_STARTED);

    return APP_CAMERA_OK;

err_stop_video:
    /* 队列/线程创建失败也走到这里: 先把状态复位, 避免 feed 线程继续入队
     * 到一个已释放的队列。queue 已在失败点 deinit, 这里只需清标志。 */
    ctx->rec_uvc_active = 0;
    ctx->rec_thread_exit_flag = 1;
    if (ctx->uvc_is_h264) {
        app_camera_rec_uvc_mov_stop(ctx);
    } else {
        app_camera_rec_avi_stop(ctx);
        app_camera_rec_audio_close(ctx);
    }
    return APP_CAMERA_ERR_IO;
}

/*
 * 摄像头不一定能维持 probe 时协商的帧率: 1280x720 MJPEG 常只有约 15fps,
 * 尽管描述符写着 30。AVI 头只能描述一个恒定帧率, 因此按实测平均帧率
 * 写文件头, 否则 15fps 的码流会被 2 倍速回放。
 *
 * 带音轨时优先用音频时长反推帧率: 音频字节数是硬事实(采样率固定),
 * 视频侧因为补帧/丢帧只能近似, 以音频为准能让音视频时长严格对齐。
 * 无音频时 rec_frame_count 就是真实写出的帧数(录线程已不补帧),
 * 直接除以墙钟时长即可。
 * playback_fps 是应用层显式指定的回放帧率(如慢动作), 此时不许覆盖。
 */
#define APP_CAMERA_REC_UVC_FPS_MIN_MS  500u

static void app_camera_rec_uvc_set_actual_fps(app_camera_handle_t ctx)
{
    uint32_t elapsed_ms;
    uint32_t paused_ms;
    double actual_fps;

    if (ctx->avi == NULL || ctx->rec_frame_count <= 0) {
        return;
    }
    if (ctx->rec_attr.playback_fps) {
        return;
    }
    elapsed_ms = timer_get_ms() - ctx->rec_uvc_file_base_ms;
    if (elapsed_ms < APP_CAMERA_REC_UVC_FPS_MIN_MS) {
        return;
    }

    if (ctx->rec_uvc_audio_on && ctx->audio_rec != NULL) {
        app_video_audio_rec_format_t fmt;
        long audio_bytes;
        uint32_t bytes_per_sec;

        if (app_video_audio_rec_get_format(ctx->audio_rec, &fmt) == 0 &&
            fmt.sample_rate > 0) {
            audio_bytes = AVI_audio_bytes(ctx->avi);
            bytes_per_sec = fmt.sample_rate * fmt.channels * fmt.bits_per_sample / 8;
            if (audio_bytes > 0 && bytes_per_sec > 0) {
                actual_fps = (double)ctx->rec_frame_count * (double)bytes_per_sec /
                             (double)audio_bytes;
                if (actual_fps >= APP_CAMERA_REC_UVC_FPS_MIN &&
                    actual_fps <= APP_CAMERA_REC_UVC_FPS_MAX) {
                    ctx->avi->fps = actual_fps;
                    return;
                }
            }
        }
    }

    paused_ms = ctx->rec_uvc_paused_ms;
    if (ctx->rec_uvc_pause_start_ms != 0) {
        paused_ms += timer_get_ms() - ctx->rec_uvc_pause_start_ms;
    }
    if (elapsed_ms <= paused_ms) {
        return;
    }
    actual_fps = (double)ctx->rec_frame_count * 1000.0 /
                 (double)(elapsed_ms - paused_ms);
    ctx->avi->fps = actual_fps;
}

static app_camera_ret_t app_camera_rec_uvc_stop(app_camera_handle_t ctx)
{
    app_camera_ret_t app_ret;
    int wait_cnt;

    ctx->rec_paused = 0;
    ctx->rec_thread_exit_flag = 1;
    ctx->rec_uvc_active = 0;

    if (ctx->uvc_is_h264) {
        /* H264: 直写仍在 feed 线程, 持锁让在途写入完成后再关 MP4。 */
        if (ctx->rec_uvc_mutex_ready) {
            os_mutex_pend(&ctx->rec_uvc_mutex, 0);
        }
        app_camera_rec_uvc_mov_stop(ctx);
        if (ctx->rec_uvc_mutex_ready) {
            os_mutex_post(&ctx->rec_uvc_mutex);
        }
        app_ret = APP_CAMERA_OK;
    } else {
        /* MJPEG: 先唤醒并 join 录线程, 再拆 AVI。录线程独占 AVI/音频状态,
         * join 之后 stop 才能安全地做收尾(尾部排空、fps 校准、关闭)。 */
        if (ctx->rec_uvc_frame_sem_ready) {
            os_sem_post(&ctx->rec_uvc_frame_sem);
        }
        wait_cnt = 0;
        while (ctx->rec_uvc_thread_pid != 0 && wait_cnt < 50) {   /* 最多 ~500ms */
            os_time_dly(1);
            wait_cnt++;
        }
        if (ctx->rec_uvc_thread_pid != 0) {
            thread_kill(&ctx->rec_uvc_thread_pid, KILL_WAIT);
            ctx->rec_uvc_thread_pid = 0;
        }

        /* 收尾顺序: 先把队列里剩下的音频写进本段, 再关麦克风流水线,
         * 然后再排一次(stop 不会清 lbuf); fps 校准要在 audio_close 之前——
         * 它靠 ctx->audio_rec 读音频格式反推帧率, 关掉后那段逻辑就不会生效。 */
        app_camera_rec_uvc_drain_audio(ctx);
        app_camera_rec_audio_stop(ctx);
        app_camera_rec_uvc_drain_audio(ctx);
        app_camera_rec_uvc_set_actual_fps(ctx);
        app_camera_rec_audio_close(ctx);
        app_ret = app_camera_rec_avi_stop(ctx);
        if (app_ret != APP_CAMERA_OK) {
            printf("failed to stop UVC AVI recording\n");
        }
        ctx->rec_uvc_audio_on = 0;

        /* 释放录像队列。持 rec_uvc_mutex 与 feed 线程可能在途的 enqueue 互斥
         * (队列字段置空后 enqueue 会自行丢弃)。 */
        if (ctx->rec_uvc_mutex_ready) {
            os_mutex_pend(&ctx->rec_uvc_mutex, 0);
        }
        app_camera_rec_uvc_queue_deinit(ctx);
        if (ctx->rec_uvc_mutex_ready) {
            os_mutex_post(&ctx->rec_uvc_mutex);
        }
    }
    ctx->vpss_venc_rec_enabled = 0;
    ctx->rec_uvc_cyc_frame = 0;

    return app_ret;
}

app_camera_ret_t app_camera_rec_start(app_camera_handle_t handle,
                                      const app_camera_rec_attr_t *attr)
{
    app_camera_ret_t app_ret;
    int once_open_src = 0;

    if (handle == NULL || attr == NULL) {
        printf("handle or record attr is NULL\n");
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (attr->width == 0 || attr->height == 0 || attr->fps == 0) {
        printf("invalid record size or fps\n");
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (handle->vpss_venc_rec_enabled) {
        printf("record already started\n");
        return APP_CAMERA_ERR_EXIST;
    }

    if (!app_camera_src_is_opened(handle)) {
        printf("camera source is not opened, open it first\n");
        app_ret = app_camera_src_open(handle);
        if (app_ret != APP_CAMERA_OK) {
            printf("failed to open camera source\n");
            return app_ret;
        }
        once_open_src = 1;
    }

    if (handle->src_type == APP_CAMERA_SRC_UVC) {
        app_ret = app_camera_rec_uvc_start(handle, attr);
        if (app_ret != APP_CAMERA_OK && once_open_src) {
            app_camera_src_close(handle);
        }
        return app_ret;
    }

    app_ret = app_camera_rec_audio_open(handle, attr);
    if (app_ret != APP_CAMERA_OK) {
        goto err_out1;
    }

    app_ret = app_camera_rec_avi_start(handle, attr);
    if (app_ret != APP_CAMERA_OK) {
        printf("failed to start AVI recording\n");
        goto err_close_audio;
    }

    app_ret = app_camera_vpss_venc_bind_open(handle, attr);
    if (app_ret != APP_CAMERA_OK) {
        printf("failed to start record\n");
        goto err_stop_avi;
    }

    if (handle->digital_zoom_enabled) {
        mpi_vpss_crop_param_t crop_param = {0};
        mpi_ret_t r;

        crop_param.x_start = handle->digital_zoom_param.x_start;
        crop_param.y_start = handle->digital_zoom_param.y_start;
        crop_param.crop_w  = handle->digital_zoom_param.crop_w;
        crop_param.crop_h  = handle->digital_zoom_param.crop_h;

        r = mpi_vpss_chn_set_crop(handle->vpss_grp,
                                  handle->vpss_chn_rec,
                                  &crop_param);
        if (r != MPI_SUCCESS) {
            printf("failed to apply digital zoom to encode: %d\n", r);
            goto err_close_venc;
        }
        printf("digital zoom applied to encode\n");
    }

    app_ret = app_camera_rec_audio_start(handle);
    if (app_ret != APP_CAMERA_OK) {
        goto err_close_venc;
    }

    app_ret = app_camera_rec_worker_start(handle);
    if (app_ret != APP_CAMERA_OK) {
        goto err_stop_audio;
    }

    app_camera_rec_post_event(handle, APP_CAMERA_EVENT_REC_STARTED);

    return APP_CAMERA_OK;

err_stop_audio:
    app_camera_rec_audio_stop(handle);
err_close_venc:
    app_camera_vpss_venc_bind_close(handle);
err_stop_avi:
    app_camera_rec_avi_stop(handle);
err_close_audio:
    app_camera_rec_audio_close(handle);
err_out1:
    if (once_open_src) {
        app_camera_src_close(handle);
    }
    return app_ret;
}

app_camera_ret_t app_camera_rec_stop(app_camera_handle_t handle)
{
    app_camera_ret_t app_ret;
    app_camera_ret_t src_ret;

    if (handle == NULL) {
        printf("handle is NULL\n");
        return APP_CAMERA_ERR_INVALID_ARG;
    }

    if (!handle->vpss_venc_rec_enabled) {
        printf("record not started\n");
        return APP_CAMERA_ERR_NOT_READY;
    }

    handle->rec_paused = 0;  /* stop 总是结束暂停态, 防止下一次 start 继承 paused 丢帧 */

    if (handle->src_type == APP_CAMERA_SRC_UVC && handle->rec_uvc_active) {
        app_ret = app_camera_rec_uvc_stop(handle);
        if (app_camera_src_need_stop(handle)) {
            src_ret = app_camera_src_close(handle);
            if (src_ret != APP_CAMERA_OK) {
                printf("failed to close camera source\n");
                if (app_ret == APP_CAMERA_OK) {
                    app_ret = src_ret;
                }
            }
        }
        if (app_ret == APP_CAMERA_OK) {
            app_camera_rec_post_event(handle, APP_CAMERA_EVENT_REC_STOPPED);
        }
        return app_ret;
    }

    /* 停录窗口整体持锁到 bind_close_inner 拆链完成; 二值 sem 不可嵌套, 故直接调 inner。 */
    {
        int locked = app_camera_rec_jpeg_hw_lock();

        app_camera_rec_audio_stop(handle);
        app_ret = app_camera_rec_avi_stop(handle);
        if (app_ret != APP_CAMERA_OK) {
            printf("failed to stop AVI recording\n");
        }
        app_camera_rec_audio_close(handle);

        src_ret = app_camera_vpss_venc_bind_close_inner(handle);
        if (src_ret != APP_CAMERA_OK) {
            printf("failed to stop record\n");
            if (app_ret == APP_CAMERA_OK) {
                app_ret = src_ret;
            }
        }

        app_camera_rec_jpeg_hw_unlock(locked);
    }

    if (app_camera_src_need_stop(handle)) {
        printf("camera source is no longer needed, stopping it\n");
        src_ret = app_camera_src_close(handle);
        if (src_ret != APP_CAMERA_OK) {
            printf("failed to close camera source\n");
            if (app_ret == APP_CAMERA_OK) {
                app_ret = src_ret;
            }
        }
    }

    if (app_ret == APP_CAMERA_OK) {
        app_camera_rec_post_event(handle, APP_CAMERA_EVENT_REC_STOPPED);
    }

    return app_ret;
}

app_camera_ret_t app_camera_rec_set_path(app_camera_handle_t handle,
        const char *path)
{
    if (handle == NULL || path == NULL || path[0] == '\0') {
        return APP_CAMERA_ERR_INVALID_ARG;
    }

    if (!handle->rec_wait_path) {
        return APP_CAMERA_ERR_NOT_READY;
    }

    strncpy(handle->rec_next_path, path, sizeof(handle->rec_next_path) - 1u);
    handle->rec_next_path[sizeof(handle->rec_next_path) - 1u] = '\0';
    handle->rec_path_ready = 1;
    os_sem_post(&handle->rec_path_sem);

    return APP_CAMERA_OK;
}

app_camera_ret_t app_camera_rec_pause(app_camera_handle_t handle)
{
    if (handle == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (!handle->vpss_venc_rec_enabled) {
        printf("record not started, cannot pause\n");
        return APP_CAMERA_ERR_NOT_READY;
    }
    if (handle->rec_paused) {
        printf("record already paused\n");
        return APP_CAMERA_OK;
    }
    handle->rec_paused = 1;
    /* 暂停期间丢帧会破坏 H264 参考链, 恢复时必须从 IDR 开始,
     * 保证后续 GOP 可解码。 */
    if (handle->uvc_is_h264 && handle->rec_uvc_active) {
        handle->rec_uvc_wait_idr = 1;
    }
    /* MJPEG 直通: 记下暂停起点, 收尾算实测帧率时要扣掉这段时间 */
    if (!handle->uvc_is_h264 && handle->rec_uvc_active) {
        handle->rec_uvc_pause_start_ms = timer_get_ms();
    }
    printf("record paused\n");
    return APP_CAMERA_OK;
}

app_camera_ret_t app_camera_rec_resume(app_camera_handle_t handle)
{
    if (handle == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (!handle->vpss_venc_rec_enabled) {
        printf("record not started, cannot resume\n");
        return APP_CAMERA_ERR_NOT_READY;
    }
    if (!handle->rec_paused) {
        printf("record not paused\n");
        return APP_CAMERA_OK;
    }
    handle->rec_paused = 0;
    /* MJPEG 直通: 累计暂停时长, 并重建补帧基准, 否则恢复后第一帧会把
     * 整段暂停时长算成"缺帧"一次补齐(又被上限截断, 最终文件偏短)。 */
    if (!handle->uvc_is_h264 && handle->rec_uvc_active &&
        handle->rec_uvc_pause_start_ms != 0) {
        handle->rec_uvc_paused_ms += timer_get_ms() - handle->rec_uvc_pause_start_ms;
        handle->rec_uvc_pause_start_ms = 0;
        handle->rec_uvc_sync_base_ms = timer_get_ms();
        handle->rec_uvc_sync_frame_base = handle->rec_frame_count;
    }
    printf("record resumed\n");
    return APP_CAMERA_OK;
}

app_camera_ret_t app_camera_set_record_text_osd(app_camera_handle_t handle,
        const app_camera_osd_attr_t *attr)
{
    if (handle == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    return app_camera_osd_set_text(&handle->record_osd, attr);
}

app_camera_ret_t app_camera_enable_record_osd(app_camera_handle_t handle)
{
    if (handle == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (handle->src_type == APP_CAMERA_SRC_UVC) {
        /* 原始 MJPEG 直通没有 VPSS 录像通道, 无法叠加 OSD */
        return APP_CAMERA_ERR_NOT_SUPPORT;
    }
    return app_camera_osd_enable(handle,
                                 handle->vpss_grp,
                                 &handle->record_osd,
                                 handle->vpss_chn_rec,
                                 handle->vpss_venc_rec_enabled);
}

app_camera_ret_t app_camera_disable_record_osd(app_camera_handle_t handle)
{
    if (handle == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }
    if (handle->src_type == APP_CAMERA_SRC_UVC) {
        return APP_CAMERA_ERR_NOT_SUPPORT;
    }
    return app_camera_osd_disable(handle,
                                  handle->vpss_grp,
                                  &handle->record_osd,
                                  handle->vpss_chn_rec);
}

int app_camera_rec_is_started(app_camera_handle_t handle)
{
    if (handle == NULL) {
        printf("handle is NULL\n");
        return 0;
    }
    return handle->vpss_venc_rec_enabled;
}

