#ifndef APP_CAMERA_OSD_H
#define APP_CAMERA_OSD_H

#include "app_camera_mpi.h"
#include "mpi_vpss.h"
#include "sys_time.h"

#define APP_CAMERA_OSD_COLOR0           0x057d88u
#define APP_CAMERA_OSD_COLOR_TEXT       0xe20095u
#define APP_CAMERA_OSD_BUF_COUNT        2u

typedef struct {
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
    uint16_t stride;
    uint8_t bpp;            /* 1 或 2, 与 attr->mode 一致 */
    uint8_t *buf;
    uint8_t *buf_base;
    uint32_t buf_size;
} app_camera_osd_bitmap_t;

typedef struct {
    uint8_t enable;
    uint8_t has_time;
    uint8_t no_refresh;     /* 单帧水印(拍照): 只渲染一次, 不起 1Hz 刷新定时器 */
    uint8_t buf_index;
    uint8_t scale;          /* 字形整数放大倍数, 1 = 原始 16x32 */
    uint8_t scale_half;     /* 1 = 0.5 倍字号(8x16), 仅与 scale=1 搭配 */
    uint8_t one_bit;        /* 1 = 1bit 图层(宽度上限 4kp), 0 = 2bit(上限 2kp) */
    uint16_t timer;
    app_camera_handle_t owner;
    mpi_vpss_grp_t vpss_grp;
    mpi_vpss_chn_t vpss_chn;
    uint16_t x;
    uint16_t y;
    char text[256];
    app_camera_osd_bitmap_t bitmap[APP_CAMERA_OSD_BUF_COUNT];
} app_camera_text_osd_t;

uint8_t app_camera_osd_has_time(const char *text);
/* 按当前时间模板渲染后量出的水印幅面(已按硬件要求对齐), 供调用方判断是否落在画幅内 */
app_camera_ret_t app_camera_osd_text_size(app_camera_text_osd_t *text_osd,
        uint16_t *width, uint16_t *height);
app_camera_ret_t app_camera_osd_text_format(app_camera_text_osd_t *text_osd,
        const char *text);
app_camera_ret_t app_camera_osd_set_text(app_camera_text_osd_t *text_osd,
        const app_camera_osd_attr_t *attr);
/* vpss_grp 由调用方显式给出: 大图/软解拍照的通道建在临时的 photo group 上,
 * 不是 handle 里常驻预览用的那个 group。 */
app_camera_ret_t app_camera_osd_enable(app_camera_handle_t ctx,
                                       mpi_vpss_grp_t vpss_grp,
                                       app_camera_text_osd_t *text_osd,
                                       mpi_vpss_chn_t vpss_chn,
                                       uint8_t vpss_started);
app_camera_ret_t app_camera_osd_apply(app_camera_handle_t ctx,
                                      mpi_vpss_grp_t vpss_grp,
                                      app_camera_text_osd_t *text_osd,
                                      mpi_vpss_chn_t vpss_chn);
app_camera_ret_t app_camera_osd_disable(app_camera_handle_t ctx,
                                        mpi_vpss_grp_t vpss_grp,
                                        app_camera_text_osd_t *text_osd,
                                        mpi_vpss_chn_t vpss_chn);
void app_camera_osd_stop_timer(app_camera_text_osd_t *text_osd);
app_camera_ret_t app_camera_osd_create_bitmap(app_camera_text_osd_t *text_osd);
void app_camera_osd_free_bitmap(app_camera_text_osd_t *text_osd);
app_camera_ret_t app_camera_osd_update_bitmap(app_camera_text_osd_t *text_osd,
        app_camera_osd_bitmap_t **bitmap);
app_camera_ret_t app_camera_osd_text_parse(const char *text,
        app_camera_osd_bitmap_t *bitmap);
void app_camera_osd_bitmap_free(app_camera_osd_bitmap_t *bitmap);

#endif /* APP_CAMERA_OSD_H */
