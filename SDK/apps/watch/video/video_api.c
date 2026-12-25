#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".video_api.data.bss")
#pragma data_seg(".video_api.data")
#pragma const_seg(".video_api.text.const")
#pragma code_seg(".video_api.text")
#endif

#include "app_config.h"
#include "generic/includes.h"
#include "avctp_user.h"
#include "utils/sys_time.h"
#include "rtc/rtc_dev.h"
#include "btstack/le/ble_api.h"
#include "fs/fs.h"
#include "device/device.h"
#include "video_api.h"
#include "record.h"
#include "mix_record_api.h"
#include "rcsp_mix_record.h"
#if RCSP_AI_DIALOGUE_ENABLE
#include "ai_dialogue_control.h"
#endif
#if TCFG_APP_MUSIC_EN
#include "file_player.h"
#endif
#include "system/malloc.h"
#include "asm/sdmmc.h"
#if TCFG_SMART_VOICE_ENABLE
#include "asr/jl_kws.h"
#include "smart_voice/smart_voice.h"
#endif

/*============================================================================
 * UVC(USB Host 外接摄像头)接入方案选择
 *
 * 本文件原本只服务板载 DVP/SPI 摄像头。下面这组宏把 USB UVC 摄像头接到
 * 同一套 camera_api_* 接口上, 按摄像头实际输出的 UVC 格式分两套方案:
 *
 *   1 = 方案 A: H264 摄像头
 *       录像: H264 码流直通封装 MP4 -> VID_xxxx.MP4
 *       拍照: 保存原始 IDR 关键帧    -> IMG_xxxx.H26(注意: 不是 JPEG)
 *
 *   2 = 方案 B: MJPEG 摄像头
 *       录像: 原始 JPEG 帧直通封装 AVI(MJPG) -> VID_xxxx.AVI
 *       拍照: 保存原始 JPEG 帧              -> IMG_xxxx.JPG
 *
 *   0 = 不启用 UVC, 保持原有 DVP/SPI 逻辑
 *
 * 双格式摄像头(MJPEG+H264)走哪一路由 TCFG_HOST_UVC_PREFER_MJPEG
 * (apps/common/device/usb/host/usb_video.c)决定: 不定义/0 -> H264(配方案 A),
 * 1 -> MJPEG(配方案 B)。本文件在打开摄像头时还会校验实际协商出的格式,
 * 与所选方案不一致直接报错, 避免写出扩展名与内容不符的文件。
 *==========================================================================*/
/* 方案编号/开关宏定义在 video_api.h(VIDEO_API_UVC_MODE_A/B、VIDEO_API_UVC_ENABLE、
 * VIDEO_API_ENABLE 与 TCFG_VIDEO_API_UVC_MODE), 所有调用点共用同一套判断。 */
#if VIDEO_API_UVC_ENABLE
#if !defined(TCFG_VIDEO0_ENABLE) || !TCFG_VIDEO0_ENABLE || \
    !defined(TCFG_HOST_UVC_ENABLE) || !TCFG_HOST_UVC_ENABLE || \
    !defined(TCFG_USB_HOST_ENABLE) || !TCFG_USB_HOST_ENABLE
#error "TCFG_VIDEO_API_UVC_MODE 需要同时打开 TCFG_VIDEO0_ENABLE、TCFG_HOST_UVC_ENABLE 和 TCFG_USB_HOST_ENABLE"
#endif

/* UVC 直通采集尺寸/帧率, 必须在数据源打开之前协商。
 * app_camera_uvc 的帧池: VGA 4x128KB, 720p 2x384KB; 本板无 PSRAM,
 * 默认 VGA 更稳, 需要 720p 时再改这两个宏。 */
#ifndef VIDEO_API_UVC_WIDTH
#define VIDEO_API_UVC_WIDTH     640
#endif
#ifndef VIDEO_API_UVC_HEIGHT
#define VIDEO_API_UVC_HEIGHT    480
#endif
#ifndef VIDEO_API_UVC_FPS
/* 摄像头离散帧间隔为 333333(30fps)/416666(24fps)/500000(20fps)...,
 * 25fps(400000)不在列表里, commit 可能被静默改写, 因此用 30。 */
#define VIDEO_API_UVC_FPS       30
#endif
#endif /* VIDEO_API_UVC_ENABLE */

#if VIDEO_API_ENABLE

#include "app_camera_mpi.h"

#if defined(TCFG_SD0_ENABLE) && (TCFG_SD0_ENABLE == 1)
#define REC_DIR         "storage/sd0/C/video/"
#define REC_BASE_PATH   "storage/sd0/C/"
#define REC_MOUNT_PATH  "mnt/sd0"
#define REC_FOLDER      "/video"    /* 前导 '/' 不可省, 见 video_api_file_init() */
#define SD_DEV_NAME     "sd0"
#elif defined(TCFG_SD1_ENABLE) && (TCFG_SD1_ENABLE == 1)
#define REC_DIR         "storage/sd1/C/video/"
#define REC_BASE_PATH   "storage/sd1/C/"
#define REC_MOUNT_PATH  "mnt/sd1"
#define REC_FOLDER      "/video"    /* 前导 '/' 不可省, 见 video_api_file_init() */
#define SD_DEV_NAME     "sd1"
#else
#error "Please enable sd0 or sd1 !!!"
#endif

#if VIDEO_API_UVC_ENABLE && (TCFG_VIDEO_API_UVC_MODE == VIDEO_API_UVC_MODE_A)
/* 方案 A: H264 摄像头 -> 录像 MP4, 拍照保存原始 IDR(.H26, 非 JPEG) */
#define VIDEO_FILE_FMT  "VID_%04d.MP4"
#define PHOTO_FILE_FMT  "IMG_%04d.H26"
#else
/* 方案 B / 板载摄像头 -> 录像 AVI, 拍照 JPEG */
#define VIDEO_FILE_FMT  "VID_%04d.AVI"
#define PHOTO_FILE_FMT  "IMG_%04d.JPG"
#endif

#if VIDEO_API_UVC_ENABLE
/* MP4/H26 不在 "-t" 的缩写分类里, 直接扫全部再按文件名前缀匹配 */
#define VIDEO_API_SCAN_FILTER   "-tALL -sn"
#else
#define VIDEO_API_SCAN_FILTER   "-tAVIJPG -sn"
#endif

#define MAX_FILE_INDEX  9999
/* 目录扫描失败时的重试次数与间隔(os_time_dly 单位: tick) */
#define FILE_SCAN_RETRY_TIMES   3
#define FILE_SCAN_RETRY_DELAY   1
#define VIDEO_CAMERA_ID                0
#ifndef TCFG_VIDEO_SENSOR_NAME
#define TCFG_VIDEO_SENSOR_NAME         "NT99141"
#endif
#define VIDEO_SENSOR_NAME              TCFG_VIDEO_SENSOR_NAME
#define VIDEO_PHOTO_QUALITY            80
#define VIDEO_PHOTO_BUF_EXTRA          (1 * 1024)
#define VIDEO_MEM_ESTIMATE_MARGIN       (1 * 1024)

/* 拍照/录像内存预检用的 sensor 原生尺寸。
 * 打开源之前必须按 sensor 尺寸预检, 不满足就放弃本次拍照。 */
#define VIDEO_SENSOR_WIDTH              1280
#define VIDEO_SENSOR_HEIGHT             720
/* 源通路峰值: VI/IMC 行缓冲 + sensor JPEG 落点 + venc 码流池 + 段/缩略图缓冲 + 余量 */
#define VIDEO_SRC_PEAK_BYTES            (640 * 1024)
#define VIDEO_REC_CYC_SEC              30
#define VIDEO_AUDIO_BUF_SIZE           (64 * 1024)
#define VIDEO_AUDIO_FRAME_INTERVAL_MS  500
#define VIDEO_AUDIO_SAMPLE_RATE        16000
#define VIDEO_AUDIO_BIT_RATE           64000
#define VIDEO_SPACE_CHECK_INTERVAL_SEC  5
#define MIN_FREE_SPACE_KB_FOR_REC      (50 * 1024)  /* 50M，录像至少需要的空闲空间,低于这个限制不进行录像 */
#define MIN_FREE_SPACE_KB_CRITICAL     (20 * 1024)  /* 20M，录像过程中低于此值立即停止，预留空间写AVI索引 */
#define MIN_FREE_SPACE_KB_FOR_PHOTO    (2 * 1024)   /* 2M，拍照至少需要的空闲空间,低于这个限制不拍照 */

#if !VIDEO_API_UVC_ENABLE
/* 分辨率 + 录像参数 */
typedef struct {
    u16 width;
    u16 height;
    u32 fps;
    u16 abr_kbps;
    u32 stream_buf_size;
} video_res_entry_t;

/* 录像分辨率表（从高到低） */
static const video_res_entry_t video_res_table[] = {
    {1280, 720, 30, 6000, 300 * 1024},
    {864,  480, 25, 3000, 160 * 1024},
    {640,  480, 25, 2000, 100 * 1024},
    {320,  240, 15,  600,  35 * 1024},
};

/* 仅分辨率（拍照用） */
typedef struct {
    u16 width;
    u16 height;
} video_resolution_t;

/* 拍照分辨率表（从高到低） */
static const video_resolution_t photo_res_table[] = {
    {1280, 720},
    {640,  480},
    {320,  240},
};
#endif /* !VIDEO_API_UVC_ENABLE: UVC 直通模式下分辨率由摄像头协商结果决定 */

static u8 camera_status = CAMERA_STATE_IDLE;
static int rec_path_index = 0;
static int photo_path_index = 0;
static bool file_index_inited = false;
static app_camera_handle_t photo_handle;
static app_camera_handle_t rec_handle;
static u32 rec_last_space_check_sec;

u8 get_camera_status()
{
    return camera_status;
}

static void reset_camera_status()
{
    camera_status = CAMERA_STATE_IDLE;
    rec_last_space_check_sec = 0;
}

static void video_api_close_and_reset(app_camera_handle_t *handle)
{
    if (handle && *handle) {
        app_camera_close(handle);
    }
    reset_camera_status();
}

static bool video_api_is_call_active(int call_status)
{
    return call_status == BT_CALL_INCOMING ||
           call_status == BT_CALL_OUTGOING ||
           call_status == BT_CALL_ACTIVE;
}

/**
 * @brief 打开拍照/录像共用的摄像头数据源
 *
 * 板载 DVP/SPI: 按 camera_id + sensor_name 打开。
 *
 * UVC(方案 A/B): 先确认摄像头在线, 再校验它实际协商出的 UVC 格式与所选方案
 * 一致, 不一致直接返回错误(否则会出现 "MP4 里装 MJPEG" 这类坏文件)。
 * 分辨率/帧率必须在数据源打开前下发, 打开后再设置无效。
 */
static app_camera_ret_t video_api_camera_open(app_camera_handle_t *handle)
{
#if VIDEO_API_UVC_ENABLE
    app_camera_ret_t ret;

    if (!app_camera_uvc_is_online()) {
        printf("[VIDEO_API] UVC camera not online\n");
        return APP_CAMERA_ERR_IO;
    }

#if (TCFG_VIDEO_API_UVC_MODE == VIDEO_API_UVC_MODE_A)
    if (!app_camera_uvc_is_h264()) {
        printf("[VIDEO_API] UVC mode A needs H264 camera, but got MJPEG. "
               "Check TCFG_HOST_UVC_PREFER_MJPEG\n");
        return APP_CAMERA_ERR_NOT_SUPPORT;
    }
#else
    if (app_camera_uvc_is_h264()) {
        printf("[VIDEO_API] UVC mode B needs MJPEG camera, but got H264. "
               "Check TCFG_HOST_UVC_PREFER_MJPEG\n");
        return APP_CAMERA_ERR_NOT_SUPPORT;
    }
#endif

    ret = app_camera_open_uvc(handle);
    if (ret != APP_CAMERA_OK) {
        printf("[VIDEO_API] failed to open UVC camera source, ret=%d\n", ret);
        return ret;
    }

    ret = app_camera_set_uvc_resolution(*handle, VIDEO_API_UVC_WIDTH, VIDEO_API_UVC_HEIGHT);
    if (ret != APP_CAMERA_OK) {
        printf("[VIDEO_API] failed to set UVC resolution %dx%d, ret=%d\n",
               VIDEO_API_UVC_WIDTH, VIDEO_API_UVC_HEIGHT, ret);
        app_camera_close(handle);
        return ret;
    }

    ret = app_camera_set_uvc_fps(*handle, VIDEO_API_UVC_FPS);
    if (ret != APP_CAMERA_OK) {
        printf("[VIDEO_API] failed to set UVC fps %d, ret=%d\n",
               VIDEO_API_UVC_FPS, ret);
        app_camera_close(handle);
        return ret;
    }

    return APP_CAMERA_OK;
#else
    return app_camera_open(VIDEO_CAMERA_ID, VIDEO_SENSOR_NAME, handle);
#endif
}

/**
 * @brief 检查 SD 卡设备是否在线
 * @return true=在线, false=不在线
 */
static bool video_api_sd_is_online(void)
{
    if (!dev_online(SD_DEV_NAME)) {
        printf("[VIDEO_API] SD card (%s) not online\n", SD_DEV_NAME);
        file_index_inited = false;
        return false;
    }
    return true;
}

/**
 * @brief 检查存储空间是否充足
 * @param need_kb 需要的空间，单位 KB
 * @return true=空间充足, false=空间不足
 */
static bool video_api_check_free_space(u32 need_kb)
{
    u32 free_kb = 0;

    if (fget_free_space(REC_BASE_PATH, &free_kb) != 0 &&
        fget_free_space(REC_MOUNT_PATH, &free_kb) != 0) {
        printf("[VIDEO_API] failed to get free space from %s/%s\n",
               REC_BASE_PATH, REC_MOUNT_PATH);
        return false;
    }

    if (free_kb < need_kb) {
        printf("[VIDEO_API] low storage: free=%u KB, need=%u KB\n", free_kb, need_kb);
        return false;
    }
    return true;
}

/**
 * @brief 从 filename 的指定偏移量解析4位十进制数字
 * @param s 指向4位数字起始位置的指针
 * @return 解析出的数字 (0~9999), 非数字字符返回 -1
 */
static int parse_four_digits(const char *s)
{
    if (s[0] < '0' || s[0] > '9') {
        return -1;
    }
    if (s[1] < '0' || s[1] > '9') {
        return -1;
    }
    if (s[2] < '0' || s[2] > '9') {
        return -1;
    }
    if (s[3] < '0' || s[3] > '9') {
        return -1;
    }
    return (s[0] - '0') * 1000 +
           (s[1] - '0') * 100 +
           (s[2] - '0') * 10 +
           (s[3] - '0');
}

static bool video_api_char_equal_nocase(char a, char b)
{
    if (a >= 'a' && a <= 'z') {
        a -= 'a' - 'A';
    }
    if (b >= 'a' && b <= 'z') {
        b -= 'a' - 'A';
    }
    return a == b;
}

static int video_api_parse_index_with_prefix(const char *name, const char *prefix)
{
    int i = 0;

    while (prefix[i] != '\0') {
        if (!video_api_char_equal_nocase(name[i], prefix[i])) {
            return -1;
        }
        i++;
    }

    if (name[i] == '\0' || name[i + 1] == '\0' ||
        name[i + 2] == '\0' || name[i + 3] == '\0') {
        return -1;
    }

    return parse_four_digits(&name[i]);
}

/**
 * @brief 判断文件是否已存在
 * @return true=已存在, false=不存在
 */
static bool video_api_file_exist(const char *path)
{
    FILE *fp = fopen(path, "r");

    if (fp == NULL) {
        return false;
    }
    fclose(fp);     /* 必须关: VFS 文件池只有 1 个槽位 */
    return true;
}

/**
 * @brief 扫描录像目录，统计 AVI/JPG 的最大编号
 * @param max_video  输出: AVI 最大编号, 无文件为 -1
 * @param max_photo  输出: JPG 最大编号, 无文件为 -1
 * @param video_cnt  输出: AVI 文件数
 * @param photo_cnt  输出: JPG 文件数
 * @return 0=成功, -1=扫描失败(fscan 返回 NULL)
 */
static int video_api_scan_index(int *max_video, int *max_photo,
                                int *video_cnt, int *photo_cnt)
{
    /* 驱动层过滤: 板载方案只扫 AVI/JPG; UVC 方案下 MP4/H26 不在缩写分类里,
     * 改为扫全部后按 VID_/IMG_ 前缀匹配。不排序, 只需要最大编号。 */
    struct vfscan *fs = fscan(REC_DIR, VIDEO_API_SCAN_FILTER, 1);

    *max_video = -1;
    *max_photo = -1;
    *video_cnt = 0;
    *photo_cnt = 0;

    if (fs == NULL) {
        return -1;
    }

    /* fscan 失败和目录为空都会走"没有文件"分支, 这里把 file_number 打出来区分 */
    printf("[VIDEO_API] scan %s: file_number=%u\n", REC_DIR, fs->file_number);

    for (u16 i = 1; i <= fs->file_number; i++) {
        FILE *fp = fselect(fs, FSEL_BY_NUMBER, (int)i);
        char name[64] = {0};
        int num;

        if (fp == NULL) {
            break;
        }

        fget_name(fp, (u8 *)name, sizeof(name));

        num = video_api_parse_index_with_prefix(name, "VID_");
        if (num >= 0) {
            if (num > *max_video) {
                *max_video = num;
            }
            (*video_cnt)++;
            fclose(fp);
            continue;
        }

        num = video_api_parse_index_with_prefix(name, "IMG_");
        if (num >= 0) {
            if (num > *max_photo) {
                *max_photo = num;
            }
            (*photo_cnt)++;
        }
        fclose(fp);
    }

    fscan_release(fs);
    return 0;
}

/**
 * @brief 判断录像/拍照目录是否真实存在
 * @return true=目录存在, false=目录不存在(或设备未就绪)
 */
static bool video_api_dir_exist(void)
{
    struct vfscan *fs = fscan(REC_DIR, VIDEO_API_SCAN_FILTER, 1);

    if (fs == NULL) {
        return false;
    }

    fscan_release(fs);
    return true;
}

/**
 * @brief 初始化文件索引
 * @return 0=成功, -1=失败
 */
static int video_api_file_init(void)
{
    int ret;

    if (file_index_inited) {
        return 0;
    }

    /* 1. 检查并创建目录 */
    if (!video_api_dir_exist()) {
        printf("[VIDEO_API] directory not exist, creating: %s\n", REC_DIR);
        ret = fmk_dir(REC_BASE_PATH, REC_FOLDER, 0);
        if (ret != 0) {
            printf("[VIDEO_API] failed to create directory: %s, ret=%d\n", REC_DIR, ret);
            return -1;
        }
        /* fmk_dir 返回 0 不代表真的建成了, 再确认一次, 避免后续白扫 3 次 */
        if (!video_api_dir_exist()) {
            printf("[VIDEO_API] directory still missing after mkdir: %s\n", REC_DIR);
            return -1;
        }
        /* 新目录，索引从 0 开始 */
        rec_path_index = 0;
        photo_path_index = 0;
        file_index_inited = true;
        printf("[VIDEO_API] new directory created, indices start from 0\n");
        return 0;
    }

    /* 2. 扫描目录，统计 AVI/JPG 的最大编号 */
    {
        int max_video = -1;
        int max_photo = -1;
        int video_cnt = 0;
        int photo_cnt = 0;
        int scan_ok = 0;

        for (int i = 0; i < FILE_SCAN_RETRY_TIMES; i++) {
            if (video_api_scan_index(&max_video, &max_photo,
                                     &video_cnt, &photo_cnt) == 0) {
                scan_ok = 1;
                break;
            }
            printf("[VIDEO_API] fscan %s failed, retry %d/%d\n",
                   REC_DIR, i + 1, FILE_SCAN_RETRY_TIMES);
            os_time_dly(FILE_SCAN_RETRY_DELAY);
        }

        if (!scan_ok) {
            printf("[VIDEO_API] cannot scan %s, refuse to record/photo\n", REC_DIR);
            return -1;
        }

        /* 设置视频文件索引 */
        if (max_video >= 0) {
            rec_path_index = max_video + 1;
            if (rec_path_index > MAX_FILE_INDEX) {
                rec_path_index = 0;  /* 索引溢出，从头循环 */
            }
            printf("[VIDEO_API] found %d existing video files, last=%d, next_index=%d\n",
                   video_cnt, max_video, rec_path_index);
        } else {
            rec_path_index = 0;
            printf("[VIDEO_API] no existing video files, video index start from 0\n");
        }

        /* 设置照片文件索引 */
        if (max_photo >= 0) {
            photo_path_index = max_photo + 1;
            if (photo_path_index > MAX_FILE_INDEX) {
                photo_path_index = 0;
            }
            printf("[VIDEO_API] found %d existing photo files, last=%d, next_index=%d\n",
                   photo_cnt, max_photo, photo_path_index);
        } else {
            photo_path_index = 0;
            printf("[VIDEO_API] no existing photo files, photo index start from 0\n");
        }
    }

    file_index_inited = true;
    return 0;
}

static int video_api_format_media_path(char *path,
                                       size_t path_size,
                                       const char *fmt,
                                       int index,
                                       const char *tag)
{
    int written = snprintf(path, path_size, fmt, index);

    if (written < 0 || (size_t)written >= path_size) {
        printf("[VIDEO_API] %s path truncated! need=%d, buf=%zu\n",
               tag, written, path_size);
        return -1;
    }
    return 0;
}

/**
 * @brief 生成下一个视频文件的完整路径
 * @param path      输出缓冲区
 * @param path_size 缓冲区大小
 * @return 0=成功, -1=找不到空闲文件名, -2=路径过长
 */
static int video_api_get_video_path(char *path, size_t path_size)
{
    for (int tries = 0; tries <= MAX_FILE_INDEX; tries++) {
        if (rec_path_index > MAX_FILE_INDEX) {
            rec_path_index = 0;
        }

        if (video_api_format_media_path(path, path_size,
                                        REC_DIR VIDEO_FILE_FMT,
                                        rec_path_index, "video") != 0) {
            return -2;
        }

        rec_path_index++;

        if (!video_api_file_exist(path)) {
            return 0;
        }
        printf("[VIDEO_API] %s already exists, skip\n", path);
    }

    printf("[VIDEO_API] no free video file name in %s\n", REC_DIR);
    return -1;
}

/**
 * @brief 生成下一个照片文件的完整路径
 * @param path      输出缓冲区
 * @param path_size 缓冲区大小
 * @return 0=成功, -1=找不到空闲文件名, -2=路径过长
 */
static int video_api_get_photo_path(char *path, size_t path_size)
{
    for (int tries = 0; tries <= MAX_FILE_INDEX; tries++) {
        if (photo_path_index > MAX_FILE_INDEX) {
            photo_path_index = 0;
        }

        if (video_api_format_media_path(path, path_size,
                                        REC_DIR PHOTO_FILE_FMT,
                                        photo_path_index, "photo") != 0) {
            return -2;
        }

        photo_path_index++;

        if (!video_api_file_exist(path)) {
            return 0;
        }
        printf("[VIDEO_API] %s already exists, skip\n", path);
    }

    printf("[VIDEO_API] no free photo file name in %s\n", REC_DIR);
    return -1;
}

/**
 * @brief 获取当前录像文件的序号(用于循环录像回调中的路径设置)
 * @param path      输出缓冲区
 * @param path_size 缓冲区大小
 * @return 0=成功, 非0=失败
 */
static int video_api_get_cycle_video_path(char *path, size_t path_size)
{
    /* 同 video_api_get_video_path(): 循环录像换段同样不能撞已有文件 */
    for (int tries = 0; tries <= MAX_FILE_INDEX; tries++) {
        if (rec_path_index > MAX_FILE_INDEX) {
            rec_path_index = 0;
        }

        if (video_api_format_media_path(path, path_size,
                                        REC_DIR VIDEO_FILE_FMT,
                                        rec_path_index, "cycle") != 0) {
            return -1;
        }

        rec_path_index++;

        if (!video_api_file_exist(path)) {
            return 0;
        }
        printf("[VIDEO_API] %s already exists, skip\n", path);
    }

    printf("[VIDEO_API] no free video file name for cycle in %s\n", REC_DIR);
    return -1;
}

/*============================================================================*/
/*  内存估算 & 分辨率选择                                                     */
/*============================================================================*/

#if !VIDEO_API_UVC_ENABLE
/**
 * @brief 估算录像所需内存
 * @param res 分辨率+编码参数
 * @param audio_buf_size 音频缓冲区大小
 * @return 估算的内存需求（字节）
 *
 * 视频管线内部分配: YUV 帧缓冲 + 音频缓冲 + 1k安全边界
 */
static u32 video_api_estimate_video_mem(const video_res_entry_t *res, u32 audio_buf_size)
{
    return (u32)res->width * res->height * 3 / 2 + audio_buf_size + VIDEO_MEM_ESTIMATE_MARGIN;
}

/**
 * @brief 估算拍照所需内存
 * @param res 目标 JPEG 分辨率
 * @return 估算的内存需求（字节）
 * */
static u32 video_api_estimate_photo_mem(const video_resolution_t *res)
{
    u32 target_need = (u32)res->width * res->height * 3;

    return target_need > VIDEO_SRC_PEAK_BYTES ? target_need : VIDEO_SRC_PEAK_BYTES;
}
#endif /* !VIDEO_API_UVC_ENABLE */

/**
 * @brief 查询相机管线可用的物理内存
 * @return ram0 剩余字节数
 *
 */
static u32 video_api_free_ram(void)
{
    return (u32)memory_get_size(P_MEMORY_UNUSED);
}

#if !VIDEO_API_UVC_ENABLE
/**
 * @brief 探测 PSRAM 是否有足够剩余空间
 * @param size 需要的字节数
 * @return true=足够, false=不足或 PSRAM 未启用
 *
 * SDK 没有直接查询 PSRAM 剩余量的 API，通过分配+释放来探测
 */
static bool video_api_psram_has_enough(u32 size)
{
#if TCFG_PSRAM_DEV_ENABLE
    void *p = malloc_psram(size);
    if (p) {
        free_psram(p);
        return true;
    }
    return false;
#else
    return false;
#endif
}

/**
 * @brief 检查 RAM 是否有足够剩余空间
 * @param size 需要的字节数
 * @return true=足够, false=不足
 */
static bool video_api_ram_has_enough(u32 size)
{
    return memory_get_size(P_MEMORY_UNUSED) >= size;
}

/**
 * @brief 选择最佳录像分辨率
 * @return 选中的分辨率参数（永不为 NULL）
 */
static const video_res_entry_t *video_api_select_video_res(void)
{
    const u32 audio_buf_size = VIDEO_AUDIO_BUF_SIZE;
    const int count = ARRAY_SIZE(video_res_table);

    for (int i = 0; i < count; i++) {
        u32 need = video_api_estimate_video_mem(&video_res_table[i], audio_buf_size);

#if TCFG_PSRAM_DEV_ENABLE
        if (video_api_psram_has_enough(need)) {
            printf("[VIDEO_API] vid: PSRAM ok  %dx%d  need=%u\n",
                   video_res_table[i].width, video_res_table[i].height, need);
            return &video_res_table[i];
        }
        printf("[VIDEO_API] vid: PSRAM fail %dx%d  need=%u\n",
               video_res_table[i].width, video_res_table[i].height, need);
#else
        if (video_api_ram_has_enough(need)) {
            printf("[VIDEO_API] vid: RAM ok   %dx%d  need=%u free=%d\n",
                   video_res_table[i].width, video_res_table[i].height,
                   need, (int)memory_get_size(P_MEMORY_UNUSED));
            return &video_res_table[i];
        }
        printf("[VIDEO_API] vid: RAM fail %dx%d  need=%u free=%d\n",
               video_res_table[i].width, video_res_table[i].height,
               need, (int)memory_get_size(P_MEMORY_UNUSED));
#endif
    }

    /* 所有分辨率都不满足，降级到最低 */
    printf("[VIDEO_API] vid: fallback to %dx%d\n",
           video_res_table[count - 1].width, video_res_table[count - 1].height);
    return &video_res_table[count - 1];
}

/**
 * @brief 选择最佳拍照分辨率
 *
 * 逻辑同 video_api_select_video_res()，遍历 photo_res_table
 *
 * @return 选中的分辨率（永不为 NULL）
 */
static const video_resolution_t *video_api_select_photo_res(void)
{
    const int count = ARRAY_SIZE(photo_res_table);

    for (int i = 0; i < count; i++) {
        u32 need = video_api_estimate_photo_mem(&photo_res_table[i]);

#if TCFG_PSRAM_DEV_ENABLE
        if (video_api_psram_has_enough(need)) {
            printf("[VIDEO_API] photo: PSRAM ok  %dx%d  need=%u\n",
                   photo_res_table[i].width, photo_res_table[i].height, need);
            return &photo_res_table[i];
        }
        printf("[VIDEO_API] photo: PSRAM fail %dx%d  need=%u\n",
               photo_res_table[i].width, photo_res_table[i].height, need);
#else
        if (video_api_ram_has_enough(need)) {
            printf("[VIDEO_API] photo: RAM ok   %dx%d  need=%u  free=%d\n",
                   photo_res_table[i].width, photo_res_table[i].height,
                   need, (int)memory_get_size(P_MEMORY_UNUSED));
            return &photo_res_table[i];
        }
        printf("[VIDEO_API] photo: RAM fail %dx%d  need=%u  free=%d\n",
               photo_res_table[i].width, photo_res_table[i].height,
               need, (int)memory_get_size(P_MEMORY_UNUSED));
#endif
    }

    printf("[VIDEO_API] photo: fallback to %dx%d\n",
           photo_res_table[count - 1].width, photo_res_table[count - 1].height);
    return &photo_res_table[count - 1];
}
#endif /* !VIDEO_API_UVC_ENABLE */

static void camera_stop_record_video(void);

/*
 * 内部拍照实现。done_cb 为 NULL 表示普通拍照（调用方不关心结果）；
 * 非 NULL 时在拍照结束（成功或失败）后回调，供 AI 识图流程决定后续回报。
 * result: 0 成功，-1 失败；成功时 path 为落盘路径，失败时为 NULL。
 */
static void camera_take_photo_internal(void (*done_cb)(int result, const char *path))
{
    app_camera_ret_t ret;

    camera_status = CAMERA_STATE_PHOTO;

    /* 先检查 SD 卡状态，避免离线时触发目录扫描/创建 */
    if (!video_api_sd_is_online()) {
        printf("[VIDEO_API] SD card not ready, cannot take photo\n");
        reset_camera_status();
        if (done_cb) {
            done_cb(-1, NULL);
        }
        return;
    }

    /* 确保文件索引已初始化 */
    if (video_api_file_init() != 0) {
        printf("[VIDEO_API] file init failed, cannot take photo\n");
        reset_camera_status();
        if (done_cb) {
            done_cb(-1, NULL);
        }
        return;
    }

    /* 检查剩余空间, 空间不足不拍照 */
    if (!video_api_check_free_space(MIN_FREE_SPACE_KB_FOR_PHOTO)) {
        printf("[VIDEO_API] insufficient storage, cannot take photo\n");
        reset_camera_status();
        if (done_cb) {
            done_cb(-1, NULL);
        }
        return;
    }

    if (video_api_free_ram() < VIDEO_SRC_PEAK_BYTES) {
        printf("[VIDEO_API] RAM too low for camera: need=%u free=%u, skip photo\n",
               (u32)VIDEO_SRC_PEAK_BYTES, video_api_free_ram());
        reset_camera_status();
        if (done_cb) {
            done_cb(-1, NULL);
        }
        return;
    }

    ret = video_api_camera_open(&photo_handle);
    if (ret != APP_CAMERA_OK) {
        printf("[VIDEO_API] failed to open camera for photo, ret=%d\n", ret);
        reset_camera_status();
        if (done_cb) {
            done_cb(-1, NULL);
        }
        return;
    }

#if VIDEO_API_UVC_ENABLE
    /* UVC: 保存一帧原始数据 ——
     *   方案 A(H264): 等下一个 IDR, 原样落盘为 .H26(非 JPEG, 不带缩略图)
     *   方案 B(MJPEG): 原始 JPEG 帧直接落盘为 .JPG
     * 该路径下 width/height/quality/stream_buf_size 均不生效。 */
    const u16 width = VIDEO_API_UVC_WIDTH, height = VIDEO_API_UVC_HEIGHT;
    const u8 quality = VIDEO_PHOTO_QUALITY;

    app_camera_photo_attr_t photo_attr = {
        .width = width,
        .height = height,
        .quality = quality,
        .stream_buf_size = 0,
        .thumbnail_enable = 0,  /* UVC 路径不支持缩略图/特效 */
    };
#else
    const video_resolution_t *res = video_api_select_photo_res();
    u16 width = res->width, height = res->height;
    const u8 quality = VIDEO_PHOTO_QUALITY;

    app_camera_photo_attr_t photo_attr = {
        .width = width,
        .height = height,
        .quality = quality,
        .stream_buf_size = (uint32_t)width * height * quality / 100 + VIDEO_PHOTO_BUF_EXTRA,		//加1k的安全边界
        .thumbnail_enable = (width > 640 || height > 480) ? 1 : 0,
    };
#endif

    /* 生成照片文件路径 */
    if (video_api_get_photo_path(photo_attr.path, sizeof(photo_attr.path)) != 0) {
        printf("[VIDEO_API] failed to generate photo path\n");
        video_api_close_and_reset(&photo_handle);
        if (done_cb) {
            done_cb(-1, NULL);
        }
        return;
    }

    printf("[VIDEO_API] taking photo: %s\n", photo_attr.path);
    ret = app_camera_take_photo(photo_handle, &photo_attr);
    if (ret != APP_CAMERA_OK) {
        printf("[VIDEO_API] take photo failed, ret=%d\n", ret);
    } else {
        /* UVC 直存路径内部没有成功打印, 这里补一条并带上实际落盘大小,
         * 否则串口上只能靠"没有失败打印"反推拍照成功。 */
        struct vfs_attr fattr;
        u32 fsize = 0;
        FILE *fp = fopen(photo_attr.path, "r");

        if (fp != NULL) {
            if (fget_attrs(fp, &fattr) == 0) {
                fsize = fattr.fsize;
            }
            fclose(fp);     /* 必须关: VFS 文件池只有 1 个槽位 */
        }
        printf("[VIDEO_API] photo saved: %s (%u bytes)\n",
               photo_attr.path, (unsigned int)fsize);
    }
    video_api_close_and_reset(&photo_handle);

    if (done_cb) {
        /* 拍照文件已完整落盘并关闭，此时才通知调用者 */
        done_cb(ret == APP_CAMERA_OK ? 0 : -1,
                ret == APP_CAMERA_OK ? photo_attr.path : NULL);
    }
}

static void camera_take_photo(void)
{
    camera_take_photo_internal(NULL);
}

/* AI 识图专用入口：只负责拍照落盘，完成后回调通知 AI 对话流程 */
void camera_api_take_photo_ai(void (*on_done)(int result, const char *path))
{
    if (get_camera_status() != CAMERA_STATE_IDLE) {
        printf("[VIDEO_API] camera busy, cannot take AI photo\n");
        if (on_done) {
            on_done(-1, NULL);
        }
        return;
    }
    camera_take_photo_internal(on_done);
}

static void app_camera_test_event_handler(void *priv, int argc, int *argv)
{
    app_camera_handle_t handle = (app_camera_handle_t)priv;

    if (argv == NULL || argc <= 0) {
        return;
    }

    switch (argv[0]) {
    case APP_CAMERA_EVENT_REC_STARTED:
        printf("[VIDEO_API] camera record started\n");
        break;

    case APP_CAMERA_EVENT_REC_TIME:
        if (argc > 1) {
            printf("[VIDEO_API] camera record time: %d ms\n", argv[1]);
        }

        /* 检测到来电/去电/通话中，立即停止录像，避免音频通路切换(SCO)导致 CVP 帧大小不匹配死机 */
        {
            int call_status = bt_get_call_status();
            if (video_api_is_call_active(call_status)) {
                printf("[VIDEO_API] call detected (status=%d), stopping record\n", call_status);
                camera_stop_record_video();
                break;
            }
        }

        /* 每5秒检查一次剩余空间，低于临界值立即停止录像 */
        {
            u32 current_sec = (argc > 1) ? (u32)argv[1] / 1000 : 0;

            if (current_sec - rec_last_space_check_sec >= VIDEO_SPACE_CHECK_INTERVAL_SEC) {
                rec_last_space_check_sec = current_sec;
                if (!video_api_check_free_space(MIN_FREE_SPACE_KB_CRITICAL)) {
                    printf("[VIDEO_API] critically low storage, stopping record\n");
                    camera_stop_record_video();
                }
            }
        }
        break;

    case APP_CAMERA_EVENT_REC_CYC_FILE:
        if (argc > 1) {
            /* 切换循环文件前检查剩余空间，不足则停止录像（当前文件已正常关闭不会损坏） */
            if (!video_api_check_free_space(MIN_FREE_SPACE_KB_CRITICAL)) {
                printf("[VIDEO_API] critically low storage at cycle, stopping record\n");
                camera_stop_record_video();
                break;
            }
            {
                char path[APP_CAMERA_REC_PATH_MAX];
                if (video_api_get_cycle_video_path(path, sizeof(path)) == 0) {
                    printf("[VIDEO_API] record cycle file, cyc_count=%d, next_path=%s\n",
                           argv[1], path);
                    app_camera_rec_set_path(handle, path);
                } else {
                    printf("[VIDEO_API] failed to generate cycle file path\n");
                }
            }
        }
        break;

    case APP_CAMERA_EVENT_REC_STOPPED:
        printf("[VIDEO_API] camera record stopped\n");
        break;

    case APP_CAMERA_EVENT_REC_ERROR:
        /* SD卡写满或I/O错误时，立即停止录像清理管线，避免死机和文件损坏 */
        printf("[VIDEO_API] camera record error, stopping\n");
        camera_stop_record_video();
#if (defined(TCFG_SD0_ENABLE) && (TCFG_SD0_ENABLE))
        sdmmc_dev_enter_lowpower("sd0");
#endif
#if (defined(TCFG_SD1_ENABLE) && (TCFG_SD1_ENABLE))
        sdmmc_dev_enter_lowpower("sd1");
#endif
        break;

    default:
        break;
    }
}

/**
 * @brief 启动录像前，先停止并保存正在进行的录音
 */
static void video_api_stop_active_record(void)
{
#if TCFG_APP_RECORD_EN
    if (is_recorder_runing()) {
        printf("[VIDEO_API] recorder active, stopping\n");
        app_recorder_stop_public();
    }
#endif
#if TCFG_MIX_RECORD_ENABLE
    if (get_mix_recorder_status()) {
        printf("[VIDEO_API] mix recorder active, stopping\n");
        mix_recorder_stop();
    }
    if (rcsp_mix_recorder_get_status()) {
        printf("[VIDEO_API] rcsp mix recorder active, stopping\n");
        rcsp_mix_recorder_stop();
    }
#endif
}

#if TCFG_SMART_VOICE_ENABLE
static u8 video_api_shutdown_pending = 0;
#endif

/*
 * 通知 video_api 系统即将复位/关机。
 */
void video_api_notify_shutdown(void)
{
#if TCFG_SMART_VOICE_ENABLE
    video_api_shutdown_pending = 1;
#endif
}

#if TCFG_SMART_VOICE_ENABLE
/**
 * @brief 录像停止后重新拉起离线语音识别(唤醒词)
 *
 */
static void video_api_restore_smart_voice(void)
{
#if !TCFG_AUDIO_ASR_DEVELOP
    u8 call_status;

    if (video_api_shutdown_pending) {
        return;
    }

    /* 枚举里 BT_SIRI_STATE/BT_CALL_VOL_CHANGED 排在通话状态之后, 不能直接用
     * >= BT_CALL_INCOMING 判断, 必须逐个状态精确匹配 */
    call_status = bt_get_call_status();
    if (call_status == BT_CALL_INCOMING || call_status == BT_CALL_OUTGOING
        || call_status == BT_CALL_ACTIVE || call_status == BT_CALL_ALERT) {
        /* 来电/去电/通话中: 由通话关键词识别接管, 勿覆盖成命令词模型 */
        printf("[VIDEO_API] restore smart voice for call\n");
        audio_phone_call_kws_start();
        return;
    }
    printf("[VIDEO_API] restore smart voice\n");
    audio_smart_voice_detect_close();
    audio_smart_voice_detect_open(JL_KWS_COMMAND_KEYWORD);
#endif
}
#endif /* #if TCFG_SMART_VOICE_ENABLE */

void camera_api_record_video()
{
    app_camera_ret_t ret;

    /* 状态检查 */
    if (get_camera_status() == CAMERA_STATE_VIDEO) {
        printf("[VIDEO_API] already recording, skip\n");
        return;
    }
    if (BT_STATUS_TAKEING_PHONE == bt_get_connect_status()) {
        printf("[VIDEO_API] phone calling, cannot record\n");
        return;
    }
    {
        int call_status = bt_get_call_status();
        if (video_api_is_call_active(call_status)) {
            printf("[VIDEO_API] call active, cannot record\n");
            return;
        }
    }

#if TCFG_BT_SUPPORT_MAP
    bt_cmd_prepare(USER_CTRL_MAP_READ_TIME, 0, NULL);
#endif

#if TCFG_APP_RTC_EN
    {
        struct sys_time time;
        rtc_read_time(&time);
        /* printf("%s year %d month %d day %d hour %d min %d sec %d \n",
                  __FUNCTION__, time.year, time.month, time.day,
                  time.hour, time.min, time.sec); */
    }
#endif

    /* 先停止正在进行的录音，避免与录像抢占 mic 通路 */
    video_api_stop_active_record();

#if RCSP_AI_DIALOGUE_ENABLE
    /* 录像与 AI 对话共用 mic: 启动录像前先查状态, 忙则关闭(停录音并复位会话) */
    if (rcsp_ai_dialogue_is_busy()) {
        printf("[VIDEO_API] AI dialogue busy, close before record\n");
        rcsp_ai_dialogue_disconnect();
    }
#endif

    /* 先检查 SD 卡状态，避免离线时触发目录扫描/创建 */
    if (!video_api_sd_is_online()) {
        printf("[VIDEO_API] SD card not ready, cannot record\n");
        return;
    }

    /* 确保文件索引已初始化 */
    if (video_api_file_init() != 0) {
        printf("[VIDEO_API] file init failed, cannot record\n");
        return;
    }

    /* 检查剩余空间 */
    if (!video_api_check_free_space(MIN_FREE_SPACE_KB_FOR_REC)) {
        printf("[VIDEO_API] insufficient storage, cannot record\n");
        return;
    }

    camera_status = CAMERA_STATE_VIDEO;

    ret = video_api_camera_open(&rec_handle);
    if (ret != APP_CAMERA_OK) {
        printf("[VIDEO_API] failed to open camera for record, ret=%d\n", ret);
        reset_camera_status();
        return;
    }

    ret = app_camera_register_event_handler(rec_handle,
                                            rec_handle,
                                            app_camera_test_event_handler);
    if (ret != APP_CAMERA_OK) {
        printf("[VIDEO_API] failed to register event handler, ret=%d\n", ret);
        video_api_close_and_reset(&rec_handle);
        return;
    }

#if VIDEO_API_UVC_ENABLE
    /* UVC: 码流直通封装, 不做二次编码。
     *   方案 A(H264) -> MP4(mp4_muxer), 方案 B(MJPEG) -> AVI(MJPG),
     *   由 app_camera_rec_uvc_start() 按摄像头实际格式自动选择。
     * UVC 录像没有音频轨道, 也不做循环分段(cyc_sec 必须为 0),
     * 这三项后端会强制覆盖, 这里显式写 0 表明意图。 */
    app_camera_rec_attr_t rec_attr = {
        .width = VIDEO_API_UVC_WIDTH,
        .height = VIDEO_API_UVC_HEIGHT,
        .fps = VIDEO_API_UVC_FPS,
        .abr_kbps = 0,
        .cyc_sec = 0,
        .stream_buf_size = 0,
        .audio_enable = 0,
    };
#else
    const video_res_entry_t *res = video_api_select_video_res();

    app_camera_rec_attr_t rec_attr = {
        .width = res->width,
        .height = res->height,
        .fps = res->fps,
        .abr_kbps = res->abr_kbps,
        .cyc_sec = VIDEO_REC_CYC_SEC,
        .stream_buf_size = res->stream_buf_size,
        .audio_enable = 1,
        .audio_buf_size = VIDEO_AUDIO_BUF_SIZE,
        .audio_frame_interval_ms = VIDEO_AUDIO_FRAME_INTERVAL_MS,
        .audio_codec_type = APP_CAMERA_AUDIO_CODEC_MP3,
        .audio_sample_rate = VIDEO_AUDIO_SAMPLE_RATE,
        .audio_bit_rate = VIDEO_AUDIO_BIT_RATE,
    };
#endif

    /* 生成录像文件路径 */
    if (video_api_get_video_path(rec_attr.path, sizeof(rec_attr.path)) != 0) {
        printf("[VIDEO_API] failed to generate record path\n");
        video_api_close_and_reset(&rec_handle);
        return;
    }

    printf("[VIDEO_API] starting record: %s\n", rec_attr.path);

#if TCFG_APP_MUSIC_EN
    /* 正在播放本地音乐时先暂停，避免录像抢占音频通路后音乐无法暂停 */
    {
        struct file_player *file_player = get_music_file_player();
        if (file_player && music_file_get_player_status(file_player) == FILE_PLAYER_START) {
            printf("[VIDEO_API] local music playing, pause before record\n");
            music_file_player_pp(file_player);
        }
    }
#endif

    ret = app_camera_rec_start(rec_handle, &rec_attr);
    if (ret != APP_CAMERA_OK) {
        printf("[VIDEO_API] rec_start failed, ret=%d\n", ret);
        video_api_close_and_reset(&rec_handle);
    }
}

static void camera_stop_record_video()
{
    printf("[VIDEO_API] stopping record\n");
    video_api_close_and_reset(&rec_handle);
#if TCFG_SMART_VOICE_ENABLE
    video_api_restore_smart_voice();
#endif
}

void camera_api_take_photo_or_stop_rec()
{
    if (get_camera_status() == CAMERA_STATE_VIDEO) {
        camera_stop_record_video();
    } else {
        camera_take_photo();
    }
}

void camera_api_stop_rec_photo()
{
    if (get_camera_status() == CAMERA_STATE_VIDEO) {
        /* 来电/去电、切模式、关机复位、按键停录都走这个入口, 必须和
         * camera_stop_record_video() 一样把被录像音频挂起的语音识别拉回来 */
        camera_stop_record_video();
    } else if (get_camera_status() == CAMERA_STATE_PHOTO) {
        video_api_close_and_reset(&photo_handle);
    } else {
        reset_camera_status();
    }
#if TCFG_SMART_VOICE_ENABLE
    video_api_shutdown_pending = 0;
#endif
}

#endif
