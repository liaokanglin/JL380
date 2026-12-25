#ifndef __VIDEO_1_DECODE_API__
#define  __VIDEO_1_DECODE_API__



struct video_1_output {
    u8 *frame_buf;
    u8 type;
    int width;          /* coded width, MB aligned (picWidthInMbs * 16) */
    int height;         /* coded height, MB aligned (picHeightInMbs * 16) */
    int timescale;      /* VUI time_scale, 0 when VUI absent */
    int numunits;       /* VUI num_units_in_tick, 0 when VUI absent */
    /* 追加在末尾, 既有字段偏移不变 */
    int disp_width;     /* display width after SPS crop; == width when no crop */
    int disp_height;    /* display height after SPS crop; == height when no crop */
};

enum {
    video_1_DEC_RDY,
    video_1_DEC_PIC_RDY,
    video_1_DEC_HDRS_RDY,
    video_1_DEC_ERROR,
    video_1_DEC_PARAM_SET_ERROR,
    video_1_DEC_MEMALLOC_ERROR
};

/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_alloc申请解码句柄
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
void *video_1_alloc();
/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_free 释放解码句柄
 *
 * @param st
 */
/* ------------------------------------------------------------------------------------*/
void video_1_free(void *st);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_init 初始化句柄
 *
 * @param st
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
u32 video_1_init(void *st);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_deinit 逆初始化句柄
 *
 * @param st
 */
/* ------------------------------------------------------------------------------------*/
void video_1_deinit(void *st);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_decode 启动解码
 *
 * @param st
 * @param byteStrm
 * @param len
 * @param readBytes
 * @param dev
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
u32 video_1_decode(void *st, u8 *byteStrm, u32 len,	u32 *readBytes, void *dev);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_decode_output 获取解码输出
 *
 * 只填 frame_buf/type/width/height/timescale/numunits；
 * disp_width/disp_height 不填（调用方需先清零），需要时改用 video_1_decode_get_picture()
 *
 * @param st
 * @param out
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
u32 video_1_decode_output(void *st, struct video_1_output *out);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_set_output_buffer 注册外部"当前重建帧"缓冲区
 *
 * 解码器把当前帧直接重建到 buf(省掉一帧内部内存)。必须在 video_1_init()
 * 之后、第一次 video_1_decode() 之前调用; buf 需 16 字节对齐, 大小
 * >= picSizeInMbs*384+32 (即 width*height*3/2 + 32), 且到
 * video_1_deinit() 返回前保持有效。重复注册同一指针是幂等的。
 * 未注册/注册失败/缓冲区不足时解码器回退到内部帧(行为与旧版一致)。
 *
 * @return 0: 成功; 非 0: 未对齐/时机不对/已开始解码后试图换缓冲
 */
/* ------------------------------------------------------------------------------------*/
u32 video_1_set_output_buffer(void *st, u8 *buf, u32 size);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_get_output_buffer_size 当前 SPS 需要的外部缓冲区大小
 *
 * @return 需要的字节数; 尚未解析到 SPS 时返回 0
 */
/* ------------------------------------------------------------------------------------*/
u32 video_1_get_output_buffer_size(void *st);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_flush_dpb 刷出 DPB 中残留图像(结束会话前调用)
 *
 * 调用后再用 video_1_decode_get_picture() 排空, 否则最后一帧不会输出。
 */
/* ------------------------------------------------------------------------------------*/
void video_1_flush_dpb(void *st);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_decode_get_picture 从 DPB 安全取出一帧（判空，建议替代 decode_output）
 *
 * 填写 frame_buf/width/height/disp_width/disp_height；timescale/numunits 不填，
 * 需要时调用 video_1_decode_get_timing()。
 *
 * @return 1=取到画面, 0=当前无画面（DPB 空/参数未就绪）
 */
/* ------------------------------------------------------------------------------------*/
u32 video_1_decode_get_picture(void *st, struct video_1_output *out);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_decode_get_timing 读取当前 SPS VUI 帧率信息
 *
 * @param st        解码句柄
 * @param timescale 输出 time_scale
 * @param numunits  输出 num_units_in_tick
 *
 * @return 1=有效, 0=无 VUI/字段无效（调用方应回退默认帧间隔）
 */
/* ------------------------------------------------------------------------------------*/
u32 video_1_decode_get_timing(void *st, u32 *timescale, u32 *numunits);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief video_1_register_alloc 注册内存管理
 *
 * @param malloc
 * @param free
 */
/* ------------------------------------------------------------------------------------*/
void video_1_register_alloc(void *(*malloc)(int size, u32 ram_type, u32 module_type), void (*free)(void *buf, u32 ram_type, u32 module_type));
#endif



