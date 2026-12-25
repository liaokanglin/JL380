/**
 * @file jpg_gxdec.h
 * @brief JLJPEG 资源与 JPG/GXDEC 硬件的公共支持层（jpg_gxdec 层），不依赖 LVGL
 *
 * 本层不实现解码，只负责 JLJPEG 资源校验、量化表装载与共享 JPG/GXDEC 硬件守护。
 *
 * 供 JLUI 等上层框架直接使用：应用层把 JLJPEG 数据交给驱动层，
 * 由 GPU 的 GXDEC 扩展任务触发硬件解码，纹理从固定窗口 0x50000000 读取。
 */

#ifndef __JPG_GXDEC_H__
#define __JPG_GXDEC_H__

#include "typedef.h"
#include "gxdec.h"

/* JLUI 资源 compress 字段：10/11 表示 JLJPEG（打包工具代号 C3），对应 resfile.c 中的
 * ENCODE_JLJPEG_BLOCK_32X16 / ENCODE_JLJPEG_BLOCK_32X32。 */
#define JPG_GXDEC_COMPRESS_BLOCK_32X16     10
#define JPG_GXDEC_COMPRESS_BLOCK_32X32     11

/* 量化表加载策略 */
#define JPG_GXDEC_QTAB_LOAD_ONCE       0   /* 质量未变化时不重复加载 */
#define JPG_GXDEC_QTAB_LOAD_ALWAYS     1   /* 每次都重新加载 */

/* JLJPEG 文件头，与 lvgl_v9 jl_c3.h 保持一致 */
typedef struct jpg_gxdec_blob_head {
    u32 width_diff      : 4;
    u32 height_diff     : 4;
    u32 has_rgb_qtab    : 1;
    u32 has_alpha_qtab  : 1;
    u32 rgb_quality     : 7;
    u32 alpha_quality   : 7;
    u32 reserved        : 8;
    u32 reorder_len;
} jpg_gxdec_blob_head_t;

/* jpg_gxdec_blob_info_t 与 gxdec_config_table_t 布局一致，直接复用避免两份定义走样 */
typedef gxdec_config_table_t jpg_gxdec_blob_info_t;

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_init 注册 GXDEC 缓存，不立即打开硬件
 *
 * @param yuv_cache  yuv 缓存起始地址，由 jpg_gxdec_hw_get_cache_size() 计算
 * @param a_cache    alpha 缓存起始地址
 * @param cache_num  缓存块个数，必须为 2/4/8/16
 * @param qtab_mode  JPG_GXDEC_QTAB_LOAD_ONCE 或 JPG_GXDEC_QTAB_LOAD_ALWAYS
 *
 * @return 0 成功，-1 参数无效
 */
/* ------------------------------------------------------------------------------------*/
int jpg_gxdec_init(u8 *yuv_cache, u8 *a_cache, u8 cache_num, u8 qtab_mode);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_deinit 关闭硬件并清空状态，缓存由调用方释放
 */
/* ------------------------------------------------------------------------------------*/
int jpg_gxdec_deinit(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_blob_check 校验 JLJPEG 数据布局是否合法
 *
 * @param blob JLJPEG 数据起始地址（jpg_gxdec_blob_head_t 起始）
 * @param size 数据总长度
 *
 * @return 0 合法，-1 非法
 */
/* ------------------------------------------------------------------------------------*/
int jpg_gxdec_blob_check(const u8 *blob, u32 size);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_check 判断 compress 字段是否为 JLJPEG 资源
 *
 * @param compress 资源描述中的 compress 字段
 *
 * @return 1 是 JLJPEG，0 不是
 */
/* ------------------------------------------------------------------------------------*/
int jpg_gxdec_check(u8 compress);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_blob_info 获取解码配置表地址（blob + sizeof(jpg_gxdec_blob_head_t)）
 */
/* ------------------------------------------------------------------------------------*/
jpg_gxdec_blob_info_t *jpg_gxdec_blob_info(const u32 *tab, u32 offset);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_hw_ensure 惰性打开 GXDEC/JPG 硬件并做寄存器守护
 *
 * @return 0 就绪，-1 未注册缓存或初始化失败
 */
/* ------------------------------------------------------------------------------------*/
int jpg_gxdec_hw_ensure(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_hw_check_reinit 检查寄存器是否被其他模块改写，被改写则重新初始化
 *
 * @return 0 无需重初始化，1 已重初始化，-1 未初始化
 */
/* ------------------------------------------------------------------------------------*/
int jpg_gxdec_hw_check_reinit(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_load_qtab 解析 JLJPEG 头部并加载 Huffman/量化表到 JPG 硬件
 *
 * 内部完成加锁与硬件守护，调用方无需再调用 jpg_gxdec_hw_lock()。
 *
 * @param blob  JLJPEG 数据起始地址
 * @param size  数据总长度
 * @param force 非 0 时忽略质量缓存强制加载
 *
 * @return 0 成功，-1 失败
 */
/* ------------------------------------------------------------------------------------*/
int jpg_gxdec_load_qtab(const u8 *blob, u32 size, u8 force);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_cache_clear 清空 GXDEC 输出缓存（A/YUV 平面）
 *
 * 0x50000000 是 GPU 内部固定窗口，CPU 无法直接写；这里清零 GXDEC 实际写入的
 * A_BASE/YUV_BASE 缓存，使 GPU 再次采样固定窗口时读到全 0（透明），
 * 避免上一次解码的图片残留在屏幕上。
 *
 * @note 1. 调用前应确保 GPU 空闲（如 jlgpu_scheduler_wait_sync()），否则可能
 *          与正在进行的解码冲突；
 *       2. 缓存位于 PSRAM cache 段时，调用方还需 psram_flush_cache()；
 *       3. 正常情况下扩展任务与纹理任务配对正确即可，无需主动清空，本接口用于
 *          页面切换/退出等兜底场景。
 *
 * @return 0 成功，-1 缓存未注册
 */
/* ------------------------------------------------------------------------------------*/
int jpg_gxdec_cache_clear(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_hw_lock/jpg_gxdec_hw_unlock 跨模块硬件互斥
 *
 * 约定：任何改 JPG/GXDEC 寄存器的模块先加锁，改完调用 jpg_gxdec_hw_mark_dirty()
 * 再解锁，使 JLJPEG 下次绘制时强制重初始化。
 */
/* ------------------------------------------------------------------------------------*/
void jpg_gxdec_hw_lock(void);
void jpg_gxdec_hw_unlock(void);
void jpg_gxdec_hw_mark_dirty(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief jpg_gxdec_blob_dump 打印 JLJPEG 头部与配置表（调试用）
 */
/* ------------------------------------------------------------------------------------*/
void jpg_gxdec_blob_dump(const u8 *blob);

#endif /* __JPG_GXDEC_H__ */
