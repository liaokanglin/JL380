#ifndef AUDIO_SPDIF_MASTER_H
#define AUDIO_SPDIF_MASTER_H

#include "generic/typedef.h"
#include "generic/list.h"
#include "media/audio_cfifo.h"
#include "os/os_type.h"

/*
 * SPDIF 主机（TX）中间层：通道管理 / cfifo / 音频同步。
 *
 * 本头文件不暴露任何寄存器与硬件类型，硬件能力通过
 * spdif_master.h 的函数接口访问。从机（RX）见 audio_spdif_slave.h。
 */

/*
 * 主机打开参数，由板级音频初始化流程填充。
 * 沿用原有类型名，避免改动既有跨模块接口。
 *
 * 缓冲长度由 buf_time_ms / max_sr 决定，两者属板级策略
 * （对应 TCFG_AUDIO_DAC_BUFFER_TIME_MS / AUDIO_DAC_MAX_SAMPLE_RATE），
 * 因此由调用方传入；传 0 时使用默认值。
 */
#define SPDIF_MASTER_DEFAULT_BUF_TIME_MS    50
#define SPDIF_MASTER_DEFAULT_MAX_SR         48000

/*
 * 主机输出缓冲策略。与 SPDIF_MASTER_PARM 的 buf_time_ms / max_sr 对应，
 * 供框架层在需要自行推算缓冲长度时使用（如尾包静音填充）。
 * 取值来自板级配置，仅在引用处展开。
 */
#define AUDIO_SPDIF_MAX_SAMPLE_RATE      AUDIO_DAC_MAX_SAMPLE_RATE
#define TCFG_AUDIO_SPDIF_BUFFER_TIME_MS  TCFG_AUDIO_DAC_BUFFER_TIME_MS

typedef struct _SPDIF_MASTER_PARM {
    u8 tx_io;           /* 输出 IO */
    u8 bit_width;       /* 0: 16bit, 1: 24bit */
    u16 buf_time_ms;    /* 输出缓冲时长，0 使用默认值 */
    u32 max_sr;         /* 缓冲按此采样率预留，0 使用默认值 */
} SPDIF_MASTER_PARM;

/*
 * 数据位宽。收发共用，故定义在此；从机头文件会包含本文件。
 */
typedef enum {
    SPDIF_S_DAT_24BIT = 0u,
    SPDIF_S_DAT_16BIT,
} SPDIF_DAT_MD;

/* 主机状态机 */
enum {
    SPDIF_STATE_INIT = 0,
    SPDIF_STATE_OPEN,
    SPDIF_STATE_START,
    SPDIF_STATE_PREPARE,
    SPDIF_STATE_STOP,
    SPDIF_STATE_PAUSE,
    SPDIF_STATE_POWER_OFF,
};

/* cfifo 通道状态 */
enum {
    SPDIF_CFIFO_IDLE = 0,
    SPDIF_CFIFO_INITED,
    SPDIF_CFIFO_START,
    SPDIF_CFIFO_CLOSE,
};

/* 通道属性，由框架层填充 */
struct audio_spdif_channel_attr {
    u16 delay_time;         /* 通道延时 */
    u16 protect_time;       /* 延时保护时间 */
    u16 write_mode;         /* 写入模式 */
    u8 dev_properties;      /* 关联蓝牙同步的主设备使能，只能有一个节点是主设备 */
} __attribute__((packed));

/* 同步节点 */
struct audio_spdif_sync_node {
    u8 triggered;
    u8 network;
    u32 timestamp;
    void *hdl;
    struct list_head entry;
    void *ch;
};

/* 对外通道句柄，由框架层内嵌持有 */
struct audio_spdif_channel {
    u8 state;
    struct audio_spdif_channel_attr attr;
    struct audio_spdif_hdl *hdl;
    struct audio_cfifo_channel fifo;
};

struct audio_spdif_hdl {
    void *hw;               /* 硬件层句柄，不透明 */
    u8 tx_io;               /* 主机输出 IO，硬件层每次初始化时使用 */
    u8 data_mode;           /* SPDIF_DAT_MD */
    u8 state;               /* 逻辑状态，对应 SPDIF_STATE_* */
    u8 state_start;         /* 硬件启动状态，与 state 分离以避免启动竞态 */
    u8 fifo_state;
    u8 channel;             /* 声道数 */
    u32 sample_rate;
    s16 protect_pns;
    s16 *output_buf;        /* cfifo 承载缓冲 */
    u16 output_buf_len;
    u16 unread_samples;
    struct audio_cfifo fifo;
    struct list_head sync_list;
    spinlock_t lock;
    OS_MUTEX mutex;
};

/*
 * 申请主机资源并打开设备。返回 0 成功，-ENOMEM 表示缓冲区申请失败。
 * 调用者需保证 hdl 生命周期长于设备。
 */
int audio_spdif_master_open(struct audio_spdif_hdl *hdl, SPDIF_MASTER_PARM *param);

/* 主机硬件初始化（寄存器/时钟/IO/中断），每次启动流时调用 */
int audio_spdif_master_hw_init(struct audio_spdif_hdl *hdl);

/* 主机硬件反初始化并释放资源 */
int audio_spdif_master_hw_uninit(struct audio_spdif_hdl *hdl);

/* 主机设备关闭并释放中间层资源 */
int audio_spdif_master_close(struct audio_spdif_hdl *hdl);

u8 audio_spdif_is_working(struct audio_spdif_hdl *hdl);
int audio_spdif_set_sample_rate(struct audio_spdif_hdl *hdl, int sample_rate);
int audio_spdif_get_sample_rate(struct audio_spdif_hdl *hdl);

/* 获取硬件已缓冲的样点帧数 */
int audio_spdif_get_buffered_frames(struct audio_spdif_hdl *hdl);

/* 通道管理 */
int audio_spdif_new_channel(struct audio_spdif_hdl *hdl, struct audio_spdif_channel *ch);
void audio_spdif_channel_start(void *private_data);
int audio_spdif_channel_close(void *private_data);
int audio_spdif_channel_write(void *private_data, struct audio_spdif_hdl *hdl, void *buf, int len);
int audio_spdif_fill_slience_frames(void *private_data, int frames);
int audio_spdif_data_len(void *private_data);
int audio_spdif_channel_set_attr(struct audio_spdif_channel *ch, struct audio_spdif_channel_attr *attr);

/* 音频同步 */
void audio_spdif_add_syncts_with_timestamp(struct audio_spdif_channel *ch, void *syncts, u32 timestamp);
void audio_spdif_remove_syncts_handle(struct audio_spdif_channel *ch, void *syncts);
void audio_spdif_syncts_trigger_with_timestamp(void *private_data, u32 timestamp);
void audio_spdif_force_use_syncts_frames(void *private_data, int frames, u32 timestamp);

#endif /* AUDIO_SPDIF_MASTER_H */
