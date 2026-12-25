/**
 * @file ani_sink.h
 * @brief 显示 sink：消费 TinyH264 的 I420，写成 FB_COLOR_FORMAT_YUV420P 要的
 *        NV12（Y + 打包 UV），1:1 裁剪不缩放。
 */
#ifndef __ANI_SINK_H__
#define __ANI_SINK_H__

#include "system/includes.h"

#ifndef ANI_SINK_FB_NAME_DEFAULT
#define ANI_SINK_FB_NAME_DEFAULT    "fb5"
#endif
#ifndef ANI_SINK_FB_NUM
#define ANI_SINK_FB_NUM             2       /* double buffering */
#endif
/* NV12 ring depth used by ANI_SINK_MODE_CALLBACK (2 = double buffer). */
#ifndef ANI_SINK_CB_BUF_NUM
#define ANI_SINK_CB_BUF_NUM         2
#endif
#define ANI_SINK_CB_BUF_MAX         3
enum ani_sink_mode {
    /* Copy the effective picture 1:1 into a screen framebuffer, cropped to the
     * target rect (no scaling).  Fastest path, used to validate the decoder. */
    ANI_SINK_MODE_FB_DIRECT = 0,
    /* Decode-only: drop every picture.  No fb / UI dependency, used to validate
     * the container and the H.264 decoder on a board without a display path. */
    ANI_SINK_MODE_NULL,
    /* Callback: convert to NV12 in this sink's own double buffer and hand the
     * plane addresses to the caller.  Used by the LVGL player adapter, which
     * samples the buffer with the GPU; no fb / UI dependency.
     * width/height may be 0: the first frame's disp size is used. */
    ANI_SINK_MODE_CALLBACK,
};

/* One published NV12 frame.  Valid only inside the callback; the buffer is
 * recycled (buf_num frames later) once the sink advances. */
struct ani_sink_frame {
    const u8 *y;
    const u8 *uv;
    u32 width;      /* disp width */
    u32 height;     /* disp height */
    u32 y_stride;   /* bytes per Y row, == width */
    u32 uv_stride;  /* bytes per UV row, == width */
    u32 seq;        /* increasing frame number */
};

typedef void (*ani_sink_frame_cb_t)(void *user, const struct ani_sink_frame *f);

struct ani_sink_cfg {
    u8 mode;            /* enum ani_sink_mode */
    s16 x;              /* target rect on screen */
    s16 y;
    u16 width;          /* target rect size */
    u16 height;
    const char *fb_name;    /* NULL -> ANI_SINK_FB_NAME_DEFAULT */
    /* 1 = 允许 MP4 零拷贝共享输出：fb 的两块双缓冲显存分别充当解码器的
     * "当前帧"和"第一张参考帧"（numRefFrames>1 的额外参考帧仍走堆）。默认 0，
     * ANI/旧路径保持原双缓冲拷贝行为。是否真正启用由 ani_sink_ext_setup()
     * 的运行时检查决定（显存块必须足够大且 16 对齐）。 */
    u8 ext_output;
    /* ANI_SINK_MODE_CALLBACK only; ignored by the other modes. */
    ani_sink_frame_cb_t frame_cb;
    void *user;
    u8 buf_num;         /* callback ring depth, 0 -> ANI_SINK_CB_BUF_NUM */
};

struct ani_frame {
    const u8 *yuv;      /* I420: Y plane, then U, then V; stride == coded_w */
    u32 coded_w;        /* MB-aligned coded size (video_1_output.width) */
    u32 coded_h;
    u32 disp_w;         /* effective size, SPS crop applied (video_1_output.disp_*) */
    u32 disp_h;
};

struct ani_sink {
    u8 mode;
    void *ctx;          /* backend private state */
};

/* 诊断用: 最近一次 ani_sink_push() 里纯 blit(I420->NV12 落目标缓冲)的耗时,
 * 由后端写入, 播放器统计窗口读取, 用于把 sink 拆成 blit / flush / putmap。 */
extern u32 ani_sink_last_blit_us;

int ani_sink_create(struct ani_sink *s, const struct ani_sink_cfg *cfg);
int ani_sink_push(struct ani_sink *s, const struct ani_frame *f);
void ani_sink_close(struct ani_sink *s);

/* ------------------------- 外部共享输出（MP4 零拷贝） -------------------------
 * 与 kid_wt_video_h264.c 的 fb5 方案同构：两块 fb 显存分别作为解码器的
 * "当前帧(buffer[dpbSize], 直接重建, 输出/显示)" 和 "第一张内部参考帧
 * (由应用分配器交给解码器)"。Baseline/单参考流下解码器自身不再申请帧缓冲；
 * numRefFrames>1 时额外的参考帧仍由解码器内部堆分配。
 *
 * 调用约束（全部在运行 LVGL 的 "ui" 任务上，且与解码串行）：
 *   setup() 在 video_1_init 之后、第一次 video_1_decode 之前调用；成功后应把
 *   *curr 通过 video_1_set_output_buffer() 注册，并把 *ref 交给解码器分配器；
 *   publish() 每解出一张图调用一次；reset() 在 video_1_deinit 之后调用。
 * 任何一步不满足都返回失败，调用方回退到普通 ani_sink_push() 拷贝路径。 */
int ani_sink_ext_setup(struct ani_sink *s, u32 need, u8 **curr, u8 **ref,
                       u32 *slot_size);
int ani_sink_ext_publish(struct ani_sink *s, const struct ani_frame *f);
void ani_sink_ext_reset(struct ani_sink *s);

/* Backend (internal, called through the factory only). */
void *ani_sink_fb_open(const struct ani_sink_cfg *cfg);
int ani_sink_fb_push(void *ctx, const struct ani_frame *f);
void ani_sink_fb_close(void *ctx);
int ani_sink_fb_ext_setup(void *ctx, u32 need, u8 **curr, u8 **ref, u32 *slot_size);
int ani_sink_fb_ext_publish(void *ctx, const struct ani_frame *f);
void ani_sink_fb_ext_reset(void *ctx);

/* Shared helpers (implemented in ani_sink.c). */

/* Write an I420 picture 1:1 into an NV12 area at the top-left corner, clipped
 * to dst_w x dst_h; the margins it does not cover are filled with video black. */
void ani_nv12_put_i420(u8 *dst_y, u8 *dst_uv, u32 dst_w, u32 dst_h,
                       const struct ani_frame *f);

#endif /* __ANI_SINK_H__ */
