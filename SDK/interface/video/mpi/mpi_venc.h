#ifndef MPI_PUBLIC_VENC_H
#define MPI_PUBLIC_VENC_H

#include "mpi_common.h"

typedef int mpi_venc_chn_t;
typedef int mpi_venc_dev_t;

typedef enum {
    MPI_VENC_TYPE_JPEG = 0,
    MPI_VENC_TYPE_JPEG_NCH = 1,
    MPI_VENC_TYPE_H264 = 2,     /* NCHENC 硬编码 H264, 枚举占位(后端待 XUE-116 硬264 封装落地) */
    MPI_VENC_TYPE_BUTT,
} mpi_venc_type_t;

/* BR33 兼容别名: 软 H264 编码沿用旧枚举名(与 DV25 的 H264 占位值相同) */
#define MPI_VENC_TYPE_SOFT_264  MPI_VENC_TYPE_H264

typedef struct {
    mpi_venc_type_t type;
    const char *name;
    uint8_t implemented;    /* 1=已实现(可 create_chn), 0=仅枚举占位 */
    uint16_t max_width;     /* 目标规格上限(产品可调), 非寄存器硬限 */
    uint16_t max_height;
    uint32_t max_fps;
    uint8_t max_chn;        /* 该类型可同时创建的通道数上限, 占位类型为 0 */
} mpi_venc_capability_t;

typedef enum {
    MPI_VENC_INPUT_OFFLINE = 0,
    MPI_VENC_INPUT_ONLINE,
} mpi_venc_input_mode_t;

typedef struct {
    mpi_venc_dev_t hw_dev;
    uint8_t type;
    uint8_t input_mode;
    uint8_t quality;
    uint16_t in_width;
    uint16_t in_height;
    mpi_pixel_format_t in_format;
    mpi_yuv_order_t in_yuv_order;
    void *buf_addr;
    uint32_t buf_size;
    uint32_t fps;
    uint32_t abr_kbps;
    uint32_t stream_buf_size;
    /* 拍照直存模式: 置 1 后编码输出不再走 get_stream, 而是由内部写线程
     * 按 path 直接落盘; 此时需用 wait_photo_done 等待写完成 */
    uint8_t photo_mode;
    const char *photo_path;
    /* 整帧编码标志(仅 photo_mode 下由上层指定):
     *   1 = 一帧必须在一个输出 buffer 内编完, buffer 不足直接报错;
     *   0 = 允许分块输出, 编码器通过 output_buf_full/output_frame_end
     *       回调分多次把位流推出, 由写线程逐块落盘 */
    uint8_t whole_frame_flag;
    /* 缩略图编码: 置 1 时本次编码的是缩略图, 不插入 APP1 头 */
    uint8_t thumbnail_create;
    /* EXIF APP1 头数据(如缩略图/元信息), 由上层提供, 编码时写入 JPEG */
    uint8_t *head_app1;
    uint32_t head_app1_len;
    /* 照片写完后回调, 用于在文件关闭前取文件名等元信息; fp 只在回调期间有效 */
    void (*photo_file_cb)(void *fp, void *priv);
    void *photo_file_cb_priv;
    /* JPEG DRI(Define Restart Interval)间隔, 单位: MCU 行数, 仅 JPEG 通道有效:
     *   0 = 不插入 DRI/重启标记(默认, 保持旧行为)
     *  >0 = 按该间隔分段, 由编码器软件写 DRI 头与 FFDx 重启标记;
     *       此时硬件 auto_dri 自动关闭(帧尾结束码改由软件写) */
    uint32_t jpeg_dri_mcu_cnt;
#if defined CONFIG_CPU_BR33
    /* BR33 兼容字段(按 CPU 保留原 ABI): 软编码参数 + 拍照到内存 */
    uint32_t gop;
    uint8_t qp_min;
    uint8_t qp_max;
    uint8_t thread_num;
    uint8_t thread_prio;
    uint8_t *photo_mem;
    uint32_t photo_mem_size;
    uint32_t *photo_mem_len;
#endif
} mpi_venc_chn_attr_t;

mpi_ret_t mpi_venc_find_free_chn(mpi_venc_chn_t *chn);
mpi_ret_t mpi_venc_create_chn(mpi_venc_chn_t chn, const mpi_venc_chn_attr_t *attr);
mpi_ret_t mpi_venc_destroy_chn(mpi_venc_chn_t chn);
mpi_ret_t mpi_venc_start_chn(mpi_venc_chn_t chn);
mpi_ret_t mpi_venc_stop_chn(mpi_venc_chn_t chn);
mpi_ret_t mpi_venc_set_chn_attr(mpi_venc_chn_t chn, const mpi_venc_chn_attr_t *attr);
mpi_ret_t mpi_venc_get_stream(mpi_venc_chn_t chn, mpi_stream_t *stream, int milli_sec);
mpi_ret_t mpi_venc_release_stream(mpi_venc_chn_t chn, const mpi_stream_t *stream);
mpi_ret_t mpi_venc_send_frame(mpi_venc_chn_t chn, const mpi_video_frame_info_t *frame);
/* 等待一帧拍照数据写完(仅 photo_mode 通道有效); milli_sec<0 表示永久等待 */
mpi_ret_t mpi_venc_wait_photo_done(mpi_venc_chn_t chn, int milli_sec);
/* 运行期调整 JPEG 码率 */
mpi_ret_t mpi_venc_reset_bits_rate(mpi_venc_chn_t chn, uint32_t bits_rate);
/* 让 SOFT_264 把下一个编码帧编成 KEY (SPS+PPS+IDR)。多次请求在下一帧前合并为
 * 一次。可在任意任务上下文调用, 只置一个 sticky 标志; JPEG/NCH 通道返回
 * MPI_ERR_NOT_SUPPORT。 */
mpi_ret_t mpi_venc_request_keyframe(mpi_venc_chn_t chn);
/* 读取 JPEG 编码器当前实际量化表索引(0..19, 越大越细)。
 * 与建通道时的 attr.quality 不同: 开 ABR(kbps!=0) 后编码器每帧都会按码率偏差
 * 上下调整 q(jpeg_abr.c: jpeg_abr_update), 只有本接口能拿到运行期真值。
 * 仅 JPEG/JPEG_NCH 通道有效。 */
mpi_ret_t mpi_venc_get_jpeg_quality(mpi_venc_chn_t chn, uint8_t *quality);

/* 能力查询: 单类型查询; type 不在枚举内返回 MPI_ERR_NOT_SUPPORT */
mpi_ret_t mpi_venc_query_capability(mpi_venc_type_t type, mpi_venc_capability_t *cap);
/* 能力查询: 枚举全部类型; caps==NULL 时仅回填 out_count */
mpi_ret_t mpi_venc_query_capabilities(mpi_venc_capability_t *caps,
                                      uint32_t max_count,
                                      uint32_t *out_count);

/* 码流池状态快照(诊断用, 主要给写卡背压摸底):
 *   - used 持续上涨 = 下游写卡消费跟不上编码输出
 *   - max_contig 逼近单帧大小 = 整帧编码随时会因取不到连续块而报 NO_BUFF
 * held_count 是队列深度(已分配未释放的码流块数)。 */
typedef struct {
    uint32_t pool_size;     /* 池总大小 */
    uint32_t free_bytes;    /* 空闲总量(含块头) */
    uint32_t max_contig;    /* 最大连续可分配字节(已扣块头) */
    uint32_t free_blocks;   /* 空闲块数 */
    uint32_t held_count;    /* 队列深度 */
} mpi_venc_stream_buf_stat_t;

mpi_ret_t mpi_venc_get_stream_buf_stat(mpi_venc_chn_t chn,
                                       mpi_venc_stream_buf_stat_t *stat);

#endif /* MPI_PUBLIC_VENC_H */

