#ifndef __AEC_CORE_H__
#define __AEC_CORE_H__

#include "generic/typedef.h"
#include "generic/list.h"
#include "system/spinlock.h"
#include "media/audio_dac.h"
#include "Resample_api.h"

#define AEC_NODE_MAX_CHANNELS   4

#define AEC_CORE_REF_BULK_MAX   3

/* 参考数据通道数默认值：1=单声道参考，2=立体声参考（可由 aec_ref_param 覆盖） */
#define AEC_NODE_REF_CHANNEL    1

#define AEC_PROBE_MODULE_TDE    0
#define AEC_PROBE_MODULE_AEC    1
#define AEC_PROBE_MODULE_NLP    2

struct aec_aec_cfg {
    u8  len;
    u8  en;
    int process_max_freq;
    int process_min_freq;
    int af_length;
} __attribute__((packed));

struct aec_nlp_cfg {
    u8  len;
    u8  en;
    int process_max_freq;
    int process_min_freq;
    float overdrive;
} __attribute__((packed));

struct aec_ch_cfg {
    struct aec_aec_cfg aec;
    struct aec_nlp_cfg nlp;
} __attribute__((packed));

struct aec_node_cfg {
    u8  bypass;
    u8  ch;
    u8  fs_frame;
    float global_min_suppress;
    struct aec_ch_cfg ch_cfg[AEC_NODE_MAX_CHANNELS];
} __attribute__((packed));

struct aec_ref_param {
    s16 delay_offset;   /* 起始读取偏移 */
    u8  ref_channel;    /* DAC 参考声道数：1=单声道，2=立体声 */
    u8  ref_bit_width;  /* DAC 参考位宽：1=24bit（32bit容器），0=16bit */
    u32 ref_sr;         /* DAC 参考采样率，0 表示按输入采样率处理 */
    struct dac_read_handle *dac_read_hdl; /* NULL=默认句柄(单hdl模式)；非空=独立句柄(多hdl模式) */
};

u32 aec_core_get_sample_rate(u8 frame_type);
typedef void (*aec_core_ch_cb_t)(u8 ch, s16 *data, u16 points, void *priv);
typedef void *(*aec_probe_get_cfg_t)(u8 ch, u8 module, void *priv);

struct aec_ref_bulk {
    struct list_head entry;
    s16 *addr;
    u16 len;
    u8 used;
};

struct aec_ch_ctx {
    void *algo_run_buf;
    void *algo_tmp_buf;
    int algo_delay_idx;
    u8 algo_enabled;
    s16 *ref_buf;               /* 每通道一帧参考缓存（单声道 16bit） */
    aec_core_ch_cb_t output_cb;
    void *output_cb_priv;
};

struct aec_core {
    struct aec_node_cfg cfg;
    struct aec_ref_param ref_param;
    aec_probe_get_cfg_t probe;
    void *probe_priv;
    u8  in_ch_num;
    u8  algo_ch_num;            /* 实际启用算法的通道数 */
    u32 sample_rate;
    u16 frame_points;           /* 每通道一个算法帧的点数 */
    u16 mini_frame;             /* 算法最小帧长（点），Batch = frame_points / mini_frame */
    u16 frame_len;              /* 一个算法帧的字节数 */
    u8  ref_channels;           /* DAC 参考读取声道数：1=单声道，2=立体声 */
    u8  ref_bit_width;          /* DAC 参考位宽：1=24bit，0=16bit */
    u16 ref_points;             /* 一个算法帧对应的 DAC 参考点数 */
    u16 dac_delay_offset;
    u32 ref_sr;                 /* DAC 参考采样率 */
    u32 ref_bytes_per_frame;    /* 算法参考帧字节数（单声道 16bit） */
    u32 ref_read_bytes;         /* ref_read_buf 字节数 */
    s16 *ref_read_buf;
    RS_STUCT_API *ref_src;      /* DAC 与算法采样率不同时的软件 SRC */
    unsigned int *ref_src_buf;
    s16 *ref_src_out_buf;
    struct aec_ref_bulk ref_bulk[AEC_CORE_REF_BULK_MAX];
    struct list_head ref_head;
    spinlock_t ref_lock;
    s16 *ref_bulk_buf;          /* bulk 数据区，每帧 ref_read_bytes */
    s16 *ref_conv_buf;          /* 转换后的单声道 16bit 参考帧 */
    struct aec_ch_ctx ch[AEC_NODE_MAX_CHANNELS];
    s16 *near_pcm_buf[AEC_NODE_MAX_CHANNELS];  /* 分离后的近端数据 */
    s16 *algo_out_buf[AEC_NODE_MAX_CHANNELS];  /* 算法输出 */
};

struct aec_core *aec_core_init(struct aec_node_cfg *cfg,
                               struct aec_ref_param *ref_param,
                               aec_probe_get_cfg_t probe,
                               void *probe_priv,
                               u8 in_ch_num);
void aec_core_deinit(struct aec_core *core);
u16 aec_core_get_frame_len(const struct aec_core *core);
void aec_core_flush_ref_data(struct aec_core *core);
void aec_core_process_frame(struct aec_core *core,
                            const s16 *indata,
                            s16 *outdata);
int  aec_core_register_ch_callback(struct aec_core *core, u8 ch,
                                   aec_core_ch_cb_t cb, void *priv);
void aec_core_unregister_ch_callback(struct aec_core *core, u8 ch);

#endif /* __AEC_CORE_H__ */
