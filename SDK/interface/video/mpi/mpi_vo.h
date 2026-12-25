#ifndef MPI_PUBLIC_VO_H
#define MPI_PUBLIC_VO_H

#include "mpi_common.h"

typedef int mpi_vo_chn_t;

typedef struct {
    char fb_name[10];
    uint8_t fb_num;
    uint16_t fb_width;
    uint16_t fb_height;
    uint16_t window_width;
    uint16_t window_height;
    uint16_t left;
    uint16_t top;
    uint8_t fb_format;
    uint8_t rotate;
    uint8_t mirror;
    uint8_t combine;

    int (*fb_draw_end_callback)(void *priv);//fb绘制完回调
} mpi_vo_chn_attr_t;

mpi_ret_t mpi_vo_find_free_chn(mpi_vo_chn_t *chn);
mpi_ret_t mpi_vo_create_chn(mpi_vo_chn_t chn, const mpi_vo_chn_attr_t *attr);
mpi_ret_t mpi_vo_destroy_chn(mpi_vo_chn_t chn);
mpi_ret_t mpi_vo_set_chn_attr(mpi_vo_chn_t chn, const mpi_vo_chn_attr_t *attr);
mpi_ret_t mpi_vo_start_chn(mpi_vo_chn_t chn);
mpi_ret_t mpi_vo_stop_chn(mpi_vo_chn_t chn);

/**
 * @brief 阻塞获取该 VO 通道最新帧（仅 combine=FB_DRAW_COMBINE_EXPORT 软实例导出层可读）
 * @param chn        VO 通道号
 * @param frame      输出：最新完整帧（y_addr/c_addr/y_len/c_len/width/height/stride/format）
 * @param timeout_ms 等待新帧的超时时间(ms)，0 表示无限等待
 * @return MPI_SUCCESS 成功；MPI_ERR_INVALID_ARG / MPI_ERR_STATE(未创建/未启动) /
 *         MPI_ERR_NOT_SUPPORT(非导出层或格式不支持) / MPI_ERR_BUSY(上一帧未 release) /
 *         MPI_ERR_NOT_READY(超时未等到新帧)
 * @note 取得帧后必须调用 mpi_vo_release_frame() 归还，期间该通道仅此一路借用
 */
mpi_ret_t mpi_vo_acquire_frame(mpi_vo_chn_t chn, mpi_video_frame_info_t *frame, uint32_t timeout_ms);

/**
 * @brief 释放 mpi_vo_acquire_frame() 借用的帧（未持有时调用为空操作）
 * @param chn VO 通道号
 * @return MPI_SUCCESS 成功；MPI_ERR_INVALID_ARG / MPI_ERR_STATE(未创建/未启动)
 */
mpi_ret_t mpi_vo_release_frame(mpi_vo_chn_t chn);

#endif /* MPI_PUBLIC_VO_H */

