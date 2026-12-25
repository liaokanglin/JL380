#ifndef MPI_PUBLIC_VDEC_H
#define MPI_PUBLIC_VDEC_H

#include "mpi_common.h"

typedef int mpi_vdec_chn_t;
typedef int mpi_vdec_dev_t;

typedef enum {
    MPI_VDEC_TYPE_JPEG = 0,
    MPI_VDEC_TYPE_SOFT_H264,
    MPI_VDEC_TYPE_H264,         /* MCV 硬解码 H264, 枚举占位(后端待 XUE-116 硬264 封装落地) */
    MPI_VDEC_TYPE_BUTT,
} mpi_vdec_type_t;

typedef struct {
    mpi_vdec_type_t type;
    const char *name;
    uint8_t implemented;    /* 1=已实现(可 create_chn), 0=仅枚举占位 */
    uint16_t max_width;     /* 目标规格上限(产品可调), 非寄存器硬限 */
    uint16_t max_height;
    uint32_t max_fps;
    uint8_t max_chn;        /* 该类型可同时创建的通道数上限, 占位类型为 0 */
} mpi_vdec_capability_t;

typedef enum {
    MPI_VDEC_OUTPUT_FRAME = 0,
    MPI_VDEC_OUTPUT_LINE,
} mpi_vdec_output_mode_t;

typedef void (*mpi_vdec_stream_notify_fn)(void *priv,
        const mpi_stream_t *stream,
        mpi_ret_t ret);

/*
 * 直接输出回调: 由用户提供每一块的 YUV 目标缓冲区, 解码器直接写入,
 * 不经 frame pool / 队列 / bind。get() 必须填写 y_addr, 非连续 YUV420
 * 还需填写 uv_addr; 回调必须有界。put() 可选, 但禁止在回调内重入
 * LVGL/C3 或另一路 VDEC 解码 (共享 JPEG 引擎锁仍被持有)。
 */
typedef struct {
    uint8_t *y_addr;      /* out: destination Y (or packed) plane */
    uint8_t *uv_addr;     /* out: UV plane; NULL => contiguous after Y */
    uint32_t y_len;       /* in: Y bytes for this block */
    uint32_t c_len;       /* in: UV bytes, 0 for packed formats */
    uint16_t width;       /* in: real image width */
    uint16_t height;      /* in: real image height (FRAME) or block rows (LINE) */
    uint16_t stride;      /* in: pixels per row (aligned width) */
    uint16_t line_cnt;    /* in: rows decoded in this block */
    mpi_pixel_format_t format;
    uint32_t seq;
    uint32_t blk_index;
    uint32_t blk_count;
} mpi_vdec_out_frame_t;

typedef mpi_ret_t (*mpi_vdec_get_out_frame_fn)(void *priv, mpi_vdec_chn_t chn,
        mpi_vdec_out_frame_t *frame);
typedef void (*mpi_vdec_put_out_frame_fn)(void *priv, mpi_vdec_chn_t chn,
        const mpi_vdec_out_frame_t *frame,
        mpi_ret_t result);
/*
 * Opt-in per-block direct output (JPEG only). Pass get == NULL to disable.
 * Call after create and before start. Callback channels cannot bind, and
 * mpi_vdec_get_frame()/mpi_vdec_release_frame() are rejected for them.
 */
mpi_ret_t mpi_vdec_set_out_frame_cb(mpi_vdec_chn_t chn,
                                    mpi_vdec_get_out_frame_fn get,
                                    mpi_vdec_put_out_frame_fn put,
                                    void *priv);

/* JPEG DRI(restart interval)处理方式 */
typedef enum {
    MPI_VDEC_AUTO_DRI_AUTO = 0,   /* 硬件自动处理 DRI(默认,兼容原有行为) */
    MPI_VDEC_AUTO_DRI_MANUAL = 1, /* 软件手动处理 DRI */
} mpi_vdec_auto_dri_t;

typedef struct {
    mpi_vdec_dev_t hw_dev;
    mpi_vdec_type_t type;
    mpi_yuv_order_t out_yuv_order;
    mpi_vdec_output_mode_t output_mode;
    uint16_t line_cnt;
    void *frame_buf_addr;
    uint32_t frame_buf_size;
    uint32_t stream_buf_size; /* Soft-H264 unresolved tail cache size. */
    mpi_vdec_auto_dri_t auto_dri; /* 仅 JPEG 有效: DRI 处理方式 */
} mpi_vdec_chn_attr_t;

/* 码流探测结果: 无需创建通道即可得到基本图像信息 */
typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t align_width;
    uint16_t align_height;
    mpi_pixel_format_t format;
} mpi_vdec_probe_info_t;

typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t align_width;
    uint16_t align_height;
    uint16_t line_cnt;
    uint16_t stride;
    mpi_pixel_format_t format;
    mpi_yuv_order_t yuv_order;
    mpi_vdec_output_mode_t output_mode;
    uint32_t y_len;
    uint32_t c_len;
    uint32_t block_count;
    uint32_t seq;
} mpi_vdec_pic_info_t;

mpi_ret_t mpi_vdec_find_free_chn(mpi_vdec_chn_t *chn);
mpi_ret_t mpi_vdec_create_chn(mpi_vdec_chn_t chn, const mpi_vdec_chn_attr_t *attr);
mpi_ret_t mpi_vdec_destroy_chn(mpi_vdec_chn_t chn);
mpi_ret_t mpi_vdec_start_chn(mpi_vdec_chn_t chn);
mpi_ret_t mpi_vdec_stop_chn(mpi_vdec_chn_t chn);
mpi_ret_t mpi_vdec_set_chn_attr(mpi_vdec_chn_t chn, const mpi_vdec_chn_attr_t *attr);
/* Default mode is blocking. Call after create and before start to switch mode. */
mpi_ret_t mpi_vdec_set_block_mode(mpi_vdec_chn_t chn,
                                  uint8_t blocking,
                                  mpi_vdec_stream_notify_fn notify,
                                  void *notify_priv);
/* Soft-H264 may modify stream->addr in place before return or notify callback. */
mpi_ret_t mpi_vdec_send_stream(mpi_vdec_chn_t chn, const mpi_stream_t *stream);
mpi_ret_t mpi_vdec_flush_stream(mpi_vdec_chn_t chn);
/* 不创建通道, 直接探测码流的基本图像信息; 依次尝试各解码后端 */
mpi_ret_t mpi_vdec_probe_pic_info(const mpi_stream_t *stream,
                                  mpi_vdec_probe_info_t *info);
mpi_ret_t mpi_vdec_get_pic_info(mpi_vdec_chn_t chn, const mpi_stream_t *stream, mpi_vdec_pic_info_t *info);
mpi_ret_t mpi_vdec_get_frame(mpi_vdec_chn_t chn, mpi_video_frame_info_t *frame, int milli_sec);
mpi_ret_t mpi_vdec_release_frame(mpi_vdec_chn_t chn, const mpi_video_frame_info_t *frame);

/* 能力查询: 单类型查询; type 不在枚举内返回 MPI_ERR_NOT_SUPPORT */
mpi_ret_t mpi_vdec_query_capability(mpi_vdec_type_t type, mpi_vdec_capability_t *cap);
/* 能力查询: 枚举全部类型; caps==NULL 时仅回填 out_count */
mpi_ret_t mpi_vdec_query_capabilities(mpi_vdec_capability_t *caps,
                                      uint32_t max_count,
                                      uint32_t *out_count);

#endif /* MPI_PUBLIC_VDEC_H */

