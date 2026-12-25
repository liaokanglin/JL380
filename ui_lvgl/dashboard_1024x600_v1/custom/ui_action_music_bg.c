/**
 * @file ui_action_music_bg.c
 * @brief 蓝牙 BIP 专辑图片接收与显示（无文件系统依赖）
 * @note  JPEG 数据全程在内存中操作
 */
#if !LV_USE_GUIBUILDER_SIMULATOR
#include <string.h>
#include <stdlib.h>
#include "app_config.h"
#include "btstack/avctp_user.h"
#include "mpi_common.h"
#include "mpi_vdec.h"
#include "custom.h"
#include "lvgl.h"
#include "ui.h"
#include "fs/fs.h"
#include "lv_draw_jlgpu.h"

// ======================= 配置宏 =======================
#define MAX_DISP_W              208                 // 显示最大宽度
#define MAX_DISP_H              208                 // 显示最大高度

/*
 * VDEC 与 LVGL 共用 GPU(C3)的 EVA_JPG0 引擎, 解码 JPEG 需与 JLGPU 互斥,
 * 否则会与 LVGL 的 GPU 绘制并发访问, 触发 dma_video2 MMU 异常
 * (表现为 cpu0/cpu1 读写 mmu err), 参见 ui_action_page_map.c 的同类处理。
 */
#if LV_USE_DRAW_JLGPU_LIST == 2
#define MUSIC_BG_JLGPU_LOCK()       lv_jlgpu_mutex_pend()
#define MUSIC_BG_JLGPU_UNLOCK()     lv_jlgpu_mutex_post()
#else
#define MUSIC_BG_JLGPU_LOCK()       do { } while (0)
#define MUSIC_BG_JLGPU_UNLOCK()     do { } while (0)
#endif

// ======================= 枚举定义 =======================
enum {
    BIP_DATA_STATUS_START = 0X01,   // 开始包
    BIP_DATA_STATUS_CONTINUE,       // 中间包
    BIP_DATA_STATUS_STOP,           // 结束包
    BIP_DATA_STATUS_ERR,            // 错误包
    BIP_DATA_STATUS_ERR_GET,        // 重复获取
    BIP_DATA_STATUS_GET_NULL,       // 获取无图片歌曲
};

enum {
    BIP_FILE_STATUS_ERR,            // 文件不存在/错误
    BIP_FILE_STATUS_OK,             // 数据有效
    BIP_FILE_STATUS_UPDATE,         // 更新中
};

// ======================= 内存管理结构体 =======================
struct bip_file_info {
    OS_MUTEX mutex;                 // 互斥锁
    u8 *buffer;                     // JPEG 数据缓冲区
    u32 buffer_size;                // 已分配缓冲区大小（字节）
    u32 buffer_offset;              // 实际数据长度
    u8 bt_addr[6];                  // 蓝牙地址（用于请求图片更新）
    u16 timer;                      // 延迟请求定时器
    u16 tid;					    //延时更新专辑图片
    volatile s8 file_status;        // 数据状态
    void (*callback)(void);         // 完成回调
};

static struct bip_file_info bip_file;
#define __bip_info (&bip_file)

static uint32_t music_angle_idx = 0;
static bool music_rotation_enabled = true;

// ======================= 互斥锁操作 =======================
static int bip_file_mutex_init(void)
{
    return os_mutex_create(&__bip_info->mutex);
}

static int bip_file_mutex_lock(void)
{
    return os_mutex_pend(&__bip_info->mutex, 0);
}

static int bip_file_mutex_unlock(void)
{
    return os_mutex_post(&__bip_info->mutex);
}

// ======================= 内部数据更新函数 =======================
static void bip_file_data_update(u8 *data, u32 length)
{
    if (!__bip_info->buffer) {
        return;
    }
    if (__bip_info->buffer_offset + length > __bip_info->buffer_size) {
        u32 new_size = __bip_info->buffer_size * 2;
        u8 *new_buf = (u8 *)realloc(__bip_info->buffer, new_size);
        if (!new_buf) {
            printf("realloc failed, drop data\n");
            return;
        }
        __bip_info->buffer = new_buf;
        __bip_info->buffer_size = new_size;
    }
    memcpy(__bip_info->buffer + __bip_info->buffer_offset, data, length);
    __bip_info->buffer_offset += length;
}

// 对外接口：获取数据指针和大小
u8 *bip_file_data_get(void)
{
    return __bip_info->buffer;
}

u32 bip_file_data_size(void)
{
    return __bip_info->buffer_offset;
}

// ======================= BIP 回调处理（内存版本） =======================
void bip_rx_data_handle(u8 *packet, u16 body_len, u32 length, u8 bip_data_status)
{
    printf("[BIP] status=%d, len=%d\n", bip_data_status, body_len);

    switch (bip_data_status) {
    case BIP_DATA_STATUS_START:
        printf("BIP_START\n");
        bip_file_mutex_lock();

        // 释放旧数据
        if (__bip_info->buffer) {
            free(__bip_info->buffer);
            __bip_info->buffer = NULL;
        }
        // 初始分配 50KB，若 length 有效则按 length 分配
        __bip_info->buffer_size = (length > 0 && length < 2 * 1024 * 1024) ? length : 50 * 1024;
        __bip_info->buffer = (u8 *)malloc(__bip_info->buffer_size);
        if (__bip_info->buffer) {
            __bip_info->file_status = BIP_FILE_STATUS_UPDATE;
            __bip_info->buffer_offset = 0;
            memcpy(__bip_info->buffer, packet, body_len);
            __bip_info->buffer_offset = body_len;
        } else {
            __bip_info->file_status = BIP_FILE_STATUS_ERR;
            printf("malloc failed\n");
        }
        bip_file_mutex_unlock();
        break;

    case BIP_DATA_STATUS_CONTINUE:
        if (__bip_info->file_status == BIP_FILE_STATUS_UPDATE && __bip_info->buffer) {
            bip_file_mutex_lock();
            bip_file_data_update(packet, body_len);
            bip_file_mutex_unlock();
        }
        break;

    case BIP_DATA_STATUS_STOP:
        printf("BIP_STOP\n");
        bip_file_mutex_lock();
        if (__bip_info->buffer) {
            if (body_len > 0) {
                bip_file_data_update(packet, body_len);
            }
            __bip_info->file_status = BIP_FILE_STATUS_OK;
            printf("Image received, total size = %u bytes\n", __bip_info->buffer_offset);
        } else {
            __bip_info->file_status = BIP_FILE_STATUS_ERR;
        }
        bip_file_mutex_unlock();

        // 通知 UI 线程更新图片
        bt_music_post_msg_to_lvgl_ui("music_album_pic");
        if (__bip_info->callback) {
            __bip_info->callback();
        }
        break;

    case BIP_DATA_STATUS_ERR:
        printf("BIP_ERR\n");
        bip_file_mutex_lock();
        if (__bip_info->buffer) {
            free(__bip_info->buffer);
            __bip_info->buffer = NULL;
        }
        __bip_info->file_status = BIP_FILE_STATUS_ERR;
        bip_file_mutex_unlock();
        break;

    default:
        break;
    }
}

// ======================= 状态和回调设置 =======================
u8 bip_file_status_get(void)
{
    return __bip_info->file_status;
}

void bip_file_set_callback(void (*callback)(void))
{
    __bip_info->callback = callback;
}

// ======================= 图像解码与显示 =======================
/* MPI 像素格式的字符串描述, 仅用于日志 */
static const char *music_bg_vdec_fmt_str(mpi_pixel_format_t fmt)
{
    switch (fmt) {
    case MPI_PIXEL_FMT_YUV420SP:
        return "YUV420SP(NV12)";
    case MPI_PIXEL_FMT_YUV422_PACKED:
        return "YUV422PACK";
    case MPI_PIXEL_FMT_YUV444_PACKED:
        return "YUV444PACK";
    default:
        return "unknown";
    }
}

/*
 * 按 VDEC 输出格式取一个像素的 YUV 分量:
 *   420SP: Y 连续存放, UV 在独立平面(NV12)
 *   422PACK(YUYV): 单块内存 [Y0 U Y1 V], 两个像素一组 4 字节, c_addr 为 NULL
 *   444PACK: 单块内存 [Y U V], c_addr 为 NULL
 * JPEG 的采样格式决定 VDEC 输出格式, 不假定是 420SP。
 */
static void music_bg_get_yuv_pixel(const mpi_video_frame_info_t *frame,
                                   uint32_t x, uint32_t y,
                                   uint8_t *p_y, uint8_t *p_u, uint8_t *p_v)
{
    const uint8_t *row = frame->y_addr + y * frame->stride;

    switch (frame->format) {
    case MPI_PIXEL_FMT_YUV420SP:
        *p_y = row[x];
        *p_u = frame->c_addr[(y / 2) * frame->stride + (x / 2) * 2];
        *p_v = frame->c_addr[(y / 2) * frame->stride + (x / 2) * 2 + 1];
        break;
    case MPI_PIXEL_FMT_YUV422_PACKED: {
        //YUYV: 每两个像素一组 [Y0 U Y1 V], Y 不能直接按 x 取址
        uint32_t pair = (x & ~1u) * 2;
        *p_y = row[pair + ((x & 1u) ? 2 : 0)];
        *p_u = row[pair + 1];
        *p_v = row[pair + 3];
        break;
    }
    case MPI_PIXEL_FMT_YUV444_PACKED:
        *p_y = row[x * 3];
        *p_u = row[x * 3 + 1];
        *p_v = row[x * 3 + 2];
        break;
    default:
        *p_y = row[x];
        *p_u = 128;
        *p_v = 128;
        break;
    }
}

/* BT.601 limited range YUV -> RGB888 */
static rgb_color_t music_bg_yuv_to_rgb(uint8_t y_val, uint8_t u_val, uint8_t v_val)
{
    int16_t c = y_val - 16;
    int16_t d = u_val - 128;
    int16_t e = v_val - 128;
    int16_t r = (298 * c + 409 * e + 128) >> 8;
    int16_t g = (298 * c - 100 * d - 208 * e + 128) >> 8;
    int16_t b = (298 * c + 516 * d + 128) >> 8;
    rgb_color_t rgb = { 0x80, 0x80, 0x80 };

    rgb.r = (r < 0) ? 0 : (r > 255 ? 255 : (uint8_t)r);
    rgb.g = (g < 0) ? 0 : (g > 255 ? 255 : (uint8_t)g);
    rgb.b = (b < 0) ? 0 : (b > 255 ? 255 : (uint8_t)b);

    return rgb;
}

static uint16_t music_bg_rgb_to_rgb565(const rgb_color_t *rgb)
{
    return ((rgb->r & 0xF8) << 8) | ((rgb->g & 0xFC) << 3) | (rgb->b >> 3);
}

/* 抽样少量像素算平均色, 仅用于页面背景, 不生成整帧 RGB */
static rgb_color_t music_bg_avg_color(const mpi_video_frame_info_t *frame,
                                      uint32_t sample_step)
{
    uint32_t r_sum = 0;
    uint32_t g_sum = 0;
    uint32_t b_sum = 0;
    uint32_t sample_cnt = 0;
    rgb_color_t avg = { 0x80, 0x80, 0x80 };

    if (sample_step < 1) {
        sample_step = 8;
    }

    for (uint32_t y = 0; y < frame->height; y += sample_step) {
        for (uint32_t x = 0; x < frame->width; x += sample_step) {
            uint8_t y_val = 0;
            uint8_t u_val = 0;
            uint8_t v_val = 0;
            rgb_color_t rgb;

            music_bg_get_yuv_pixel(frame, x, y, &y_val, &u_val, &v_val);
            rgb = music_bg_yuv_to_rgb(y_val, u_val, v_val);
            r_sum += rgb.r;
            g_sum += rgb.g;
            b_sum += rgb.b;
            sample_cnt++;
        }
    }

    if (sample_cnt > 0) {
        avg.r = r_sum / sample_cnt;
        avg.g = g_sum / sample_cnt;
        avg.b = b_sum / sample_cnt;
    }

    return avg;
}

/* CPU 缩放到 out_w/out_h 并转 RGB565, 支持 420SP/422PACK/444PACK */
static void music_bg_yuv_to_rgb565_scaled(const mpi_video_frame_info_t *frame,
        uint32_t out_w, uint32_t out_h, uint16_t *rgb)
{
    for (uint32_t out_y = 0; out_y < out_h; out_y++) {
        uint32_t src_y = (out_y * frame->height) / out_h;
        for (uint32_t out_x = 0; out_x < out_w; out_x++) {
            uint32_t src_x = (out_x * frame->width) / out_w;
            uint8_t y_val = 0;
            uint8_t u_val = 0;
            uint8_t v_val = 0;
            rgb_color_t color;

            music_bg_get_yuv_pixel(frame, src_x, src_y, &y_val, &u_val, &v_val);
            color = music_bg_yuv_to_rgb(y_val, u_val, v_val);
            rgb[out_y * out_w + out_x] = music_bg_rgb_to_rgb565(&color);
        }
    }
}

static void set_dynamic_background_color(lv_obj_t *bg_obj, const rgb_color_t *avg_color)
{
    if (!bg_obj || !lv_obj_is_valid(bg_obj)) {
        return;
    }

    lv_color_t bg_color = lv_color_make(avg_color->r, avg_color->g, avg_color->b);
    lv_obj_set_style_bg_color(bg_obj, bg_color, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(bg_obj, LV_OPA_COVER, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(bg_obj, LV_GRAD_DIR_NONE, LV_STATE_DEFAULT);
}

// ======================= 封面 RGB 显示缓冲 =======================
/* 音乐页与应用选择页共用的 RGB565 缓冲, 离开这两个页面时释放,
 * 其他页面不使用专辑图片, 不常驻占用内存 */
static void *s_rgb_buf = NULL;
static uint32_t s_rgb_size = 0;

void music_album_rgb_buf_release(void)
{
    // 先摘掉两个页面上图像控件对缓冲的引用, 避免释放后 LVGL 仍按旧指针取图
    lv_ui_page_music *music_scr = ui_get_scr_ptr(&guider_ui, GUI_SCREEN_PAGE_MUSIC);
    if (music_scr && music_scr->page_music_img_3 &&
        lv_obj_is_valid(music_scr->page_music_img_3)) {
        lv_image_set_src(music_scr->page_music_img_3, NULL);
    }
    lv_ui_page_app_select *app_scr = ui_get_scr_ptr(&guider_ui, GUI_SCREEN_PAGE_APP_SELECT);
    if (app_scr && app_scr->page_app_select_img_3 &&
        lv_obj_is_valid(app_scr->page_app_select_img_3)) {
        lv_image_set_src(app_scr->page_app_select_img_3, NULL);
    }

    if (s_rgb_buf) {
#if defined TCFG_PSRAM_DEV_ENABLE && TCFG_PSRAM_DEV_ENABLE
        free_psram(s_rgb_buf);
#else
        free(s_rgb_buf);
#endif
        s_rgb_buf = NULL;
    }
    s_rgb_size = 0;
}

/* 释放 BIP 接收的专辑 JPEG 原图缓存。页面重新进入时会再次请求 BIP 图片,
 * 不需要这块缓存常驻; 传输中释放则把状态置为 ERR, 让后续分包直接丢弃,
 * 避免写已释放的缓冲 */
void music_album_jpeg_buf_release(void)
{
    bip_file_mutex_lock();
    if (__bip_info->buffer) {
        free(__bip_info->buffer);
        __bip_info->buffer = NULL;
        __bip_info->buffer_offset = 0;
        __bip_info->buffer_size = 0;
        __bip_info->file_status = BIP_FILE_STATUS_ERR;
    }
    bip_file_mutex_unlock();
}

/**
 * @brief 从内存缓冲区解码并显示专辑图片
 * @note  由 UI 消息 "music_album_pic" 触发调用
 */
void ui_music_album_pic_handler(void)
{
    // 获取当前活动屏幕ID
    lv_obj_t *bg_obj = NULL;
    lv_obj_t *img_obj = NULL;
    int32_t current_screen_id = gui_scr_get_id(gui_scr_get_act()); // 假设有该函数

    if (current_screen_id == GUI_SCREEN_PAGE_MUSIC) {
        lv_ui_page_music *ui_scr = ui_get_scr_ptr(&guider_ui, GUI_SCREEN_PAGE_MUSIC);
        if (!ui_scr) {
            return;
        }
        bg_obj = ui_scr->page_music;
        img_obj = ui_scr->page_music_img_3;
        music_rotation_enabled = false;
        page_music_reset_rotation();
    } else if (current_screen_id == GUI_SCREEN_PAGE_APP_SELECT) {
        lv_ui_page_app_select *ui_scr = ui_get_scr_ptr(&guider_ui, GUI_SCREEN_PAGE_APP_SELECT);
        if (!ui_scr) {
            return;
        }
        bg_obj = NULL;
        img_obj = ui_scr->page_app_select_img_3;
    } else {
        // 不是目标页面，不解码不显示，直接返回
        return;
    }

    // 确保图像控件有效
    if (!img_obj || !lv_obj_is_valid(img_obj)) {
        return;
    }

    mpi_ret_t ret;
    mpi_vdec_chn_t chn = 0;
    mpi_vdec_chn_attr_t attr = {
        .hw_dev = 0,
        .type = MPI_VDEC_TYPE_JPEG,
        .output_mode = MPI_VDEC_OUTPUT_FRAME,
        /* YUV422 打包按 YUYV, 该配置只对YUV422生效 */
        .out_yuv_order = MPI_YUV_ORDER_YUYV,
        .frame_buf_size = 1 * 1024 * 1024,
        .auto_dri = MPI_VDEC_AUTO_DRI_MANUAL,
    };
    mpi_vdec_pic_info_t pic_info = {0};
    mpi_vdec_probe_info_t probe_info = {0};
    mpi_stream_t stream = {0};
    mpi_video_frame_info_t frame = {0};
    uint8_t *jpeg_buf = NULL;
    uint32_t jpeg_len = 0;
    bool chn_created = false;

    // 从全局内存中获取JPEG数据
    bip_file_mutex_lock();
    if (__bip_info->buffer == NULL || __bip_info->file_status != BIP_FILE_STATUS_OK) {
        bip_file_mutex_unlock();
        printf("No valid BIP image in memory\n");
        return;
    }
    jpeg_len = __bip_info->buffer_offset;
    jpeg_buf = (uint8_t *)malloc(jpeg_len);
    if (!jpeg_buf) {
        bip_file_mutex_unlock();
        printf("malloc jpeg buffer failed\n");
        return;
    }
    memcpy(jpeg_buf, __bip_info->buffer, jpeg_len);
    bip_file_mutex_unlock();
    /* 数据校验: BIP 偶发收到非 JPEG 数据(非 SOI/EOI 头尾, 如 12175 字节
     * 但以 0x2238 打头), 交给 VDEC 会报 JPEG 解码 rst_marker_found err,
     * 随后 MMU 异常; 头尾不符直接丢弃, 不送解码 */
    if ((jpeg_len < 4) ||
        (jpeg_buf[0] != 0xFF) || (jpeg_buf[1] != 0xD8) ||
        (jpeg_buf[jpeg_len - 2] != 0xFF) || (jpeg_buf[jpeg_len - 1] != 0xD9)) {
        printf("album jpeg invalid: len %u head %02x %02x tail %02x %02x\n",
               jpeg_len,
               (jpeg_len > 0) ? jpeg_buf[0] : 0,
               (jpeg_len > 1) ? jpeg_buf[1] : 0,
               (jpeg_len > 1) ? jpeg_buf[jpeg_len - 2] : 0,
               (jpeg_len > 0) ? jpeg_buf[jpeg_len - 1] : 0);
        free(jpeg_buf);
        return;
    }
    stream.addr = jpeg_buf;
    stream.len = jpeg_len;
    /* 解码期间持有 JLGPU 锁, 覆盖 probe/create/get_pic_info/
     * start/send/get_frame/release/stop/destroy 全程 VDEC 操作 */
    MUSIC_BG_JLGPU_LOCK();

    /* 解码前先探测 JPEG 头: 这里的 format 就是图片本身的采样格式,
     * 也是 VDEC 决定输出 YUV 布局的依据 (0=422PACK 1=444PACK 2=420SP) */
    ret = mpi_vdec_probe_pic_info(&stream, &probe_info);
    if (ret != MPI_SUCCESS) {
        /* 探测失败说明不是可解码的 JPEG, 释放缓冲并解锁后返回 */
        printf("album jpeg probe failed: %d\n", ret);
        MUSIC_BG_JLGPU_UNLOCK();
        free(jpeg_buf);
        return;
    }
    printf("album jpeg probe: %ux%u align %ux%u fmt %d(%s)\n",
           probe_info.width, probe_info.height,
           probe_info.align_width, probe_info.align_height,
           probe_info.format, music_bg_vdec_fmt_str(probe_info.format));


    ret = mpi_vdec_create_chn(chn, &attr);
    if (ret != MPI_SUCCESS) {
        printf("vdec create failed: %d\n", ret);
        goto error;
    }
    chn_created = true;

    ret = mpi_vdec_get_pic_info(chn, &stream, &pic_info);
    if (ret != MPI_SUCCESS) {
        printf("get pic info failed: %d\n", ret);
        goto error;
    }
    printf("album jpeg vdec: %ux%u align %ux%u fmt %d(%s) stride %u line %u y_len %u c_len %u\n",
           pic_info.width, pic_info.height, pic_info.align_width, pic_info.align_height,
           pic_info.format, music_bg_vdec_fmt_str(pic_info.format),
           pic_info.stride, pic_info.line_cnt, pic_info.y_len, pic_info.c_len);

    ret = mpi_vdec_start_chn(chn);
    if (ret != MPI_SUCCESS) {
        printf("vdec start failed: %d\n", ret);
        goto error;
    }

    ret = mpi_vdec_send_stream(chn, &stream);
    if (ret != MPI_SUCCESS) {
        printf("send stream failed: %d\n", ret);
        goto error;
    }

    memset(&frame, 0, sizeof(frame));
    ret = mpi_vdec_get_frame(chn, &frame, 5000);
    if (ret != MPI_SUCCESS || frame.y_addr == NULL || frame.width == 0 || frame.height == 0 ||
        (frame.format == MPI_PIXEL_FMT_YUV420SP && frame.c_addr == NULL)) {
        printf("get frame failed: %d, fmt %d\n", ret, frame.format);
        goto error;
    }
    printf("album jpeg frame: %ux%u stride %u fmt %d(%s) order %d y %p c %p y_len %u c_len %u\n",
           frame.width, frame.height, frame.stride, frame.format,
           music_bg_vdec_fmt_str(frame.format), frame.yuv_order,
           frame.y_addr, frame.c_addr, frame.y_len, frame.c_len);

    // 计算平均颜色并设置背景
    rgb_color_t avg = music_bg_avg_color(&frame, 8);
    set_dynamic_background_color(bg_obj, &avg);   // bg_obj 可能为 NULL，函数内部会判断

    // 音乐页封面按控件尺寸拉伸填满; 应用页保持缩略图逻辑(源图不超过 MAX_DISP)
    uint32_t disp_w;
    uint32_t disp_h;

    if (current_screen_id == GUI_SCREEN_PAGE_MUSIC) {
        disp_w = lv_obj_get_width(img_obj);
        disp_h = lv_obj_get_height(img_obj);
        if (disp_w == 0 || disp_h == 0) {
            disp_w = frame.width;
            disp_h = frame.height;
        }
    } else {
        disp_w = frame.width;
        disp_h = frame.height;
        if (disp_w > MAX_DISP_W) {
            disp_w = MAX_DISP_W;
        }
        if (disp_h > MAX_DISP_H) {
            disp_h = MAX_DISP_H;
        }
    }

    if (frame.format != MPI_PIXEL_FMT_YUV420SP &&
        frame.format != MPI_PIXEL_FMT_YUV422_PACKED &&
        frame.format != MPI_PIXEL_FMT_YUV444_PACKED) {
        printf("unsupported frame format %d\n", frame.format);
        goto error;
    }

    uint32_t rgb_size = disp_w * disp_h * 2;

    if (s_rgb_buf == NULL || s_rgb_size < rgb_size) {
        music_album_rgb_buf_release();      // 尺寸不够, 先释放旧缓冲

#if defined TCFG_PSRAM_DEV_ENABLE && TCFG_PSRAM_DEV_ENABLE
        s_rgb_buf = malloc_psram(rgb_size);
#else
        s_rgb_buf = malloc(rgb_size);
#endif
        if (!s_rgb_buf) {
            printf("rgb buffer alloc failed: %u\n", rgb_size);
            goto error;
        }
        s_rgb_size = rgb_size;
    }

    music_bg_yuv_to_rgb565_scaled(&frame, disp_w, disp_h, (uint16_t *)s_rgb_buf);

    // 更新已有图像控件的图片源
    static lv_image_dsc_t img_dsc;
    memset(&img_dsc, 0, sizeof(img_dsc));
    img_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    img_dsc.header.cf = LV_COLOR_FORMAT_NATIVE;
    img_dsc.header.w = disp_w;
    img_dsc.header.h = disp_h;
    img_dsc.header.stride = disp_w * 2;
    img_dsc.data_size = rgb_size;
    img_dsc.data = (const uint8_t *)s_rgb_buf;

    lv_image_set_src(img_obj, &img_dsc);
    music_rotation_enabled = false;  //默认不启用图片旋转
    lv_obj_invalidate(img_obj);
    printf("Updated image on screen %d, size %ux%u fmt %d(%s)\n",
           current_screen_id, disp_w, disp_h, frame.format,
           music_bg_vdec_fmt_str(frame.format));

    mpi_vdec_release_frame(chn, &frame);
    mpi_vdec_stop_chn(chn);
    mpi_vdec_destroy_chn(chn);
    free(jpeg_buf);
    MUSIC_BG_JLGPU_UNLOCK();
    return;  // 正常退出

error:
    if (frame.y_addr) {
        mpi_vdec_release_frame(chn, &frame);
    }
    if (chn_created) {
        mpi_vdec_stop_chn(chn);
        mpi_vdec_destroy_chn(chn);
    }
    if (jpeg_buf) {
        free(jpeg_buf);
    }
    MUSIC_BG_JLGPU_UNLOCK();
    return;
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief bip_update_pic_file 获取文件
 */
/* ------------------------------------------------------------------------------------*/
void bip_update_pic_file()
{
    bt_cmd_prepare(USER_CTRL_BIP_GET_IMAGE, 0, NULL);
}


// ======================= 初始化函数（放在系统启动时调用） =======================
void bip_mem_init(void)
{
    bip_file_mutex_init();
}

void page_music_reset_rotation(void)
{
    music_angle_idx = 0;
    lv_ui_page_music *ui_scr = ui_get_scr_ptr(&guider_ui, GUI_SCREEN_PAGE_MUSIC);
    if (ui_scr) {
        lv_img_set_angle(ui_scr->page_music_img_1, 0);
        lv_img_set_angle(ui_scr->page_music_img_3, 0);
        lv_obj_invalidate(ui_scr->page_music_img_1);
        lv_obj_invalidate(ui_scr->page_music_img_3);
    }
}

void page_music_rotate_timer_cb(lv_timer_t *src)
{
    if (!music_rotation_enabled) {
        return;
    }

    lv_ui_page_music *ui_scr = ui_get_scr_ptr(&guider_ui, GUI_SCREEN_PAGE_MUSIC);
    if (!ui_scr) {
        return;
    }

    // 动态设置旋转中心
    lv_coord_t w1 = lv_obj_get_width(ui_scr->page_music_img_1);
    lv_coord_t h1 = lv_obj_get_height(ui_scr->page_music_img_1);
    lv_img_set_pivot(ui_scr->page_music_img_1, w1 / 2, h1 / 2);
    lv_img_set_angle(ui_scr->page_music_img_1, music_angle_idx);

    lv_coord_t w3 = lv_obj_get_width(ui_scr->page_music_img_3);
    lv_coord_t h3 = lv_obj_get_height(ui_scr->page_music_img_3);
    lv_img_set_pivot(ui_scr->page_music_img_3, w3 / 2, h3 / 2);
    lv_img_set_angle(ui_scr->page_music_img_3, music_angle_idx);

    music_angle_idx += 10;
    if (music_angle_idx >= 3600) {
        music_angle_idx = 0;
    }
}
#endif