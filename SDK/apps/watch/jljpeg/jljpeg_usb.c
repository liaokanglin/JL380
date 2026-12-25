#include "app_config.h"

#if TCFG_USB_JLJPEG_ENABLE
#include "system/includes.h"
#include "jljpeg_usb.h"
#include "jlstream.h"
#include "circular_buf.h"
#include "video_rx_player.h"

#define LOG_TAG_CONST       JLJPEG_USB
#define LOG_TAG             "[JLJPEG_USB]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DUMP_ENABLE     /* log_info_hexdump: 首帧头 32 字节诊断用 */

#include "debug.h"

#define USB_JLJPEG_TASK_NAME    "usb_jljpeg"
/* 池大小: 无 PSRAM 时走普通堆。2 = UI 持有一帧显示 + ISR 填一帧,
 * 即接收池的功能下限; 池安全分析见文件末 jljpeg_usb_buf_release。 */
#define USB_JLJPEG_BUF_NUM      2

/* 缓冲区分配: 有 PSRAM 用 PSRAM, 无 PSRAM(本板 ac561n)回退到普通堆。
 * 写法与 uvc_host.c:83 / mpi_jpeg_vdec.c:11 一致。 */
#if defined TCFG_PSRAM_DEV_ENABLE && TCFG_PSRAM_DEV_ENABLE
#define JLJPEG_USB_MALLOC(size)     malloc_psram(size)
#define JLJPEG_USB_FREE(p)          free_psram(p)
#else
#define JLJPEG_USB_MALLOC(size)     malloc(size)
#define JLJPEG_USB_FREE(p)          free(p)
#endif

/* resync 历史窗口: 20 字节 header + 2 字节 SOI(0xFF 0xD8) */
#define USB_JLJPEG_HIST_LEN     (JLJPEG_USB_HDR_LEN + 2)

/* 显示侧(UI app 的 custom.c)提供的整帧投递入口: 把一帧 jx 数据交给 LVGL
 * 解码显示。变参 ABI 与 dashboard custom.c:252 完全一致:
 * 先 va_arg(char*) 再 va_arg(int)。本文件只声明, 不定义(定义在 UI app,
 * intercom/dashboard 的 custom.c)。 */
extern void screen_map_post_msg_to_lvgl_ui(const char *msg, ...);

/* ISR 拼帧状态机 */
enum {
    RX_ST_HDR = 0,      /* 累积 20 字节 header */
    RX_ST_PAYLOAD,      /* 抓取 payload 到池 buffer */
    RX_ST_SKIP,         /* 精确跳过 length 字节(音频/非 jpeg) */
    RX_ST_RESYNC,       /* 扫描 SOI 重新对齐 */
};

/* 跨上下文共享的接收状态, ISR 访问时中断已关, 任务侧访问用关中断保护 */
static u8 *g_buf[USB_JLJPEG_BUF_NUM];
static u8  g_buf_busy[USB_JLJPEG_BUF_NUM];
static u8  g_buf_inited;

static OS_SEM g_rx_sem;

static volatile u8  g_running;
static int g_task_pid;

/* ISR 拼帧状态 */
static u8   g_rx_state;
static u8  *g_rx_buf;             /* 当前接收帧 buffer, NULL=丢弃中 */
static u32  g_rx_total;           /* 期望 payload 长度 */
static u32  g_rx_offset;          /* 已接收字节 */
static u32  g_rx_skip;            /* 剩余跳过字节 */
static u8   g_rx_hdr[JLJPEG_USB_HDR_LEN];
static u32  g_rx_hdr_off;

/* resync 滚动历史窗口(ISR 独占) */
static u8   g_hist[USB_JLJPEG_HIST_LEN];
static u32  g_hist_cnt;

/* 首帧诊断: ISR 不能打印, 先把收到的第一个 header 原样存下来, 由任务打印 */
static u8   g_dbg_hdr[JLJPEG_USB_HDR_LEN];
static volatile u8 g_dbg_hdr_valid;

/* 就绪帧环: ISR 写 head, 任务读 tail, 深度 == 池大小, 保证无 buffer 指针被覆盖/丢失 */
struct jljpeg_ready_frame {
    u8 *buf;
    u32 len;
};
static struct jljpeg_ready_frame g_ready[USB_JLJPEG_BUF_NUM];
static volatile u32 g_ready_head;
static volatile u32 g_ready_tail;

/* 统计: 长度非法帧 / 池满丢帧 */
static volatile u32 g_err_cnt;

/* ===== 音频接收 =====
 * 音频 payload 经 cbuffer 交给 jlstream 播放流水线(见 jljpeg_audio_rx_func)。
 * cbuffer 由 ISR 写, 由播放流水线源线程读, 两端都关中断互斥。 */
#define USB_JLJPEG_AUDIO_BUF_LEN    (16 * 1024) /* 音频 cbuffer 容量 */
#define USB_JLJPEG_AUDIO_CHUNK      640         /* MP3/AAC 固定帧长, 与 app_playback_video.c 一致 */

static cbuffer_t g_audio_cbuf;
static u8  g_audio_cbuf_buf[USB_JLJPEG_AUDIO_BUF_LEN];

/* 首个音频 header 捕获的格式(ISR 写, 任务读; volatile 保证跨上下文可见) */
static volatile u8  g_audio_fmt_valid;  /* 已见到音频格式 */
static volatile u32 g_audio_sample_rate;
static volatile u8  g_audio_bit_depth;
static volatile u8  g_audio_nchannels;
static volatile u8  g_audio_codec;      /* 0=PCM 1=MP3 2=AAC */

/* ISR 拼帧: 当前 payload 是否为音频 */
static u8  g_rx_audio;

/* 播放器(任务上下文): 已尝试打开 / 已打开标志 + NO_DATA 唤醒所需节点。
 * g_audio_open_tried 置位后不再重试: 打开失败(如流水线不可用)只在日志里报一次,
 * 不会每个音频包都重新解析流水线。 */
static u8  g_audio_open_tried;
static volatile u8 g_audio_player_open;                 /* 任务写, rx_func 读 */
static struct stream_node *volatile g_audio_node;       /* rx_func 写, 任务读 */

extern void webusb_set_rx_hook(void *priv, void (*rx_hook)(void *priv, u8 *buf, u32 len));
extern u8 is_webusb_register(void);
extern u8 lvgl_ui_is_suspended(void);
uint32_t timer_get_ms(void);

static int usb_jljpeg_buf_init(void)
{
    if (g_buf_inited) {
        return 0;
    }

    for (int i = 0; i < USB_JLJPEG_BUF_NUM; i++) {
        g_buf[i] = JLJPEG_USB_MALLOC(JLJPEG_USB_FRAME_MAX);
        if (!g_buf[i]) {
            log_error("buf alloc failed: %d", i);
            return -1;
        }
        g_buf_busy[i] = 0;
    }

    os_sem_create(&g_rx_sem, 0);
    cbuf_init(&g_audio_cbuf, g_audio_cbuf_buf, USB_JLJPEG_AUDIO_BUF_LEN);
    g_buf_inited = 1;
    return 0;
}

/* ISR 里调用(中断已关): 分配一个空闲 buffer, 无则返回 NULL。
 * 唯一的分配路径; UI 未归还(仍 busy)时这里返回 NULL, 只丢帧不泄漏。 */
static u8 *usb_jljpeg_alloc_buf_isr(void)
{
    for (int i = 0; i < USB_JLJPEG_BUF_NUM; i++) {
        if (!g_buf_busy[i]) {
            g_buf_busy[i] = 1;
            return g_buf[i];
        }
    }
    return NULL;
}

/* 调用方需已关中断 */
static void usb_jljpeg_release_buf_locked(u8 *buf)
{
    if (!buf) {
        return;
    }

    for (int i = 0; i < USB_JLJPEG_BUF_NUM; i++) {
        if (g_buf[i] == buf) {
            g_buf_busy[i] = 0;
            break;
        }
    }
}

/* 任务/任意上下文释放: 归还 buffer */
static void usb_jljpeg_release_buf(u8 *buf)
{
    OS_ENTER_CRITICAL();
    usb_jljpeg_release_buf_locked(buf);
    OS_EXIT_CRITICAL();
}

/* 滚动历史: 保留最近 USB_JLJPEG_HIST_LEN 字节(连续), 供 resync 回溯 */
static void hist_feed(const u8 *p, u32 n)
{
    if (n == 0) {
        return;
    }
    if (n >= USB_JLJPEG_HIST_LEN) {
        memcpy(g_hist, p + (n - USB_JLJPEG_HIST_LEN), USB_JLJPEG_HIST_LEN);
        g_hist_cnt = USB_JLJPEG_HIST_LEN;
        return;
    }
    if (g_hist_cnt + n > USB_JLJPEG_HIST_LEN) {
        u32 drop = g_hist_cnt + n - USB_JLJPEG_HIST_LEN;
        memmove(g_hist, g_hist + drop, g_hist_cnt - drop);
        g_hist_cnt -= drop;
    }
    memcpy(g_hist + g_hist_cnt, p, n);
    g_hist_cnt += n;
}

static void hist_push(u8 b)
{
    hist_feed(&b, 1);
}

/* ISR 完成一帧: 压入就绪环并 post 计数信号量 */
static void ready_push(u8 *buf, u32 len)
{
    u32 next = (g_ready_head + 1) % USB_JLJPEG_BUF_NUM;

    if (next == g_ready_tail) {
        /* 理论不可达: 环深 == 池大小, alloc 已限流; 保守释放并计数 */
        usb_jljpeg_release_buf_locked(buf);
        g_err_cnt++;
        return;
    }

    g_ready[g_ready_head].buf = buf;
    g_ready[g_ready_head].len = len;
    g_ready_head = next;
    os_sem_post(&g_rx_sem);
}

/* 解析 20 字节 header, 决定抓取/跳过/resync */
static void jljpeg_parse_header(void)
{
    u32 type, length;
    u16 width, height;
    u8  frame_type;

    memcpy(&type, g_rx_hdr + 0, 4);

    /* 首帧诊断用(见 usb_jljpeg_task): 只抓视频 header。音频 header 的
     * 12..19 是另一套 union, 按 w/h 打印会误导。 */
    if (!g_dbg_hdr_valid && type == 0) {
        memcpy(g_dbg_hdr, g_rx_hdr, JLJPEG_USB_HDR_LEN);
        g_dbg_hdr_valid = 1;
    }

    memcpy(&length, g_rx_hdr + 4, 4);
    memcpy(&width, g_rx_hdr + 12, 2);
    memcpy(&height, g_rx_hdr + 14, 2);
    frame_type = g_rx_hdr[16];
    /* header 的 width/height 仅用于诊断; 实际尺寸由 UI 侧解码时从 jx 载荷解析 */
    (void)width;
    (void)height;

    if (type == 1) {
        /* 音频包: 抓取 payload 到音频 cbuffer(不占用视频池 buffer)。
         * 12..19 与视频共用 union: sampling_rate u32@12, bit_depth u8@16,
         * nchannels u8@17, codec u8@18。格式只取首个音频包。 */
        if (length == 0 || length > JLJPEG_USB_FRAME_MAX) {
            /* 长度非法: 丢弃该包头回 HDR(音频无 SOI, 不重扫) */
            g_rx_state = RX_ST_HDR;
            return;
        }
        if (!g_audio_fmt_valid) {
            u32 sr = 0;
            memcpy(&sr, g_rx_hdr + 12, 4);  /* 小端采样率 */
            g_audio_sample_rate = sr;
            g_audio_bit_depth = g_rx_hdr[16];
            g_audio_nchannels = g_rx_hdr[17];
            g_audio_codec     = g_rx_hdr[18];
            g_audio_fmt_valid = 1;
        }
        g_rx_total = length;
        g_rx_offset = 0;
        g_rx_audio = 1;
        g_rx_buf = NULL;
        g_rx_state = RX_ST_PAYLOAD;
        return;
    }

    if (length == 0 || length > JLJPEG_USB_FRAME_MAX) {
        /* 长度不可信 -> 进入 resync 扫描 SOI */
        g_rx_state = RX_ST_RESYNC;
        return;
    }

    if (type == 0 && frame_type == 0) {
        /* 视频 JPEG 帧: 抓取 payload */
        g_rx_total = length;
        g_rx_offset = 0;
        g_rx_audio = 0;     /* 明确本帧走视频池, 不走音频 cbuffer */
        g_rx_buf = usb_jljpeg_alloc_buf_isr();
        if (!g_rx_buf) {
            g_err_cnt++;    /* 池满丢帧, 仍按长度推进保持对齐 */
        }
        g_rx_state = RX_ST_PAYLOAD;
    } else {
        /* 其它 type 或 frame_type!=0: 精确跳过 length 字节, 绝不重扫 */
        g_rx_skip = length;
        g_rx_state = RX_ST_SKIP;
    }
}

/* resync: 历史窗口尾部出现 SOI(0xFF 0xD8) 且回溯 20 字节 header 合法则对齐 */
static void jljpeg_resync_check(void)
{
    u32 type, length;
    u8  frame_type;

    if (g_hist_cnt < USB_JLJPEG_HIST_LEN) {
        return;
    }
    if (g_hist[USB_JLJPEG_HIST_LEN - 2] != 0xFF ||
        g_hist[USB_JLJPEG_HIST_LEN - 1] != 0xD8) {
        return;
    }

    memcpy(&type, g_hist + 0, 4);
    memcpy(&length, g_hist + 4, 4);
    frame_type = g_hist[16];
    if (type != 0 || frame_type != 0 ||
        length < 2 || length > JLJPEG_USB_FRAME_MAX) {
        return;     /* 回溯 header 非法, 继续扫描 */
    }

    /* 对齐成功: SOI 即 payload 前 2 字节 */
    g_rx_total = length;
    g_rx_offset = 0;
    g_rx_buf = usb_jljpeg_alloc_buf_isr();
    if (!g_rx_buf) {
        g_err_cnt++;
    }
    if (g_rx_buf) {
        g_rx_buf[0] = 0xFF;
        g_rx_buf[1] = 0xD8;
    }
    g_rx_offset = 2;
    g_rx_state = RX_ST_PAYLOAD;
}

/*
 * webusb bulk OUT 接收回调(ISR 上下文):
 * 只做 memcpy 拼帧 + 帧完成后 post 信号量, 不阻塞, 不打印任何日志。
 * 每次进入最多处理一个包(len<=64), resync 扫描也仅随包内字节推进。
 */
static void jljpeg_usb_rx(void *priv, u8 *data, u32 len)
{
    u32 i = 0;

    (void)priv;

    while (i < len) {
        switch (g_rx_state) {
        case RX_ST_HDR: {
            /* 逐字节累积 header, 同时喂历史窗口 */
            u8 b = data[i++];
            g_rx_hdr[g_rx_hdr_off++] = b;
            hist_push(b);
            if (g_rx_hdr_off == JLJPEG_USB_HDR_LEN) {
                g_rx_hdr_off = 0;
                jljpeg_parse_header();
            }
            break;
        }
        case RX_ST_PAYLOAD: {
            u32 need = g_rx_total - g_rx_offset;
            u32 n = len - i;
            if (n > need) {
                n = need;
            }
            if (g_rx_audio) {
                /* 音频: 写入 cbuffer(有界; cbuf 满时整段丢弃, 不写部分, 但
                 * g_rx_offset 仍按 n 推进, 保持与 length 对齐)。
                 * ISR 写 / 流水线线程读, 两端关中断互斥。 */
                OS_ENTER_CRITICAL();
                cbuf_write(&g_audio_cbuf, data + i, n);
                OS_EXIT_CRITICAL();
            } else if (g_rx_buf) {
                memcpy(g_rx_buf + g_rx_offset, data + i, n);
            }
            hist_feed(data + i, n);
            g_rx_offset += n;
            i += n;

            if (g_rx_offset >= g_rx_total) {
                if (g_rx_audio) {
                    /* 音频包完成: 唤醒任务(首次用于打开播放器) */
                    g_rx_audio = 0;
                    os_sem_post(&g_rx_sem);
                } else if (g_rx_buf) {
                    ready_push(g_rx_buf, g_rx_total);
                }
                g_rx_buf = NULL;
                g_rx_total = 0;
                g_rx_offset = 0;
                g_rx_state = RX_ST_HDR;
            }
            break;
        }
        case RX_ST_SKIP: {
            u32 n = len - i;
            if (n > g_rx_skip) {
                n = g_rx_skip;
            }
            hist_feed(data + i, n);
            i += n;
            g_rx_skip -= n;
            if (g_rx_skip == 0) {
                g_rx_state = RX_ST_HDR;
            }
            break;
        }
        case RX_ST_RESYNC:
        default: {
            u8 b = data[i++];
            hist_push(b);
            jljpeg_resync_check();
            break;
        }
        }
    }
}

/* ===== 音频播放(镜像 app_playback_video.c 的音频通路) =====
 * video_rx_player 把 cbuffer 里的音频接入 jlstream 流水线(PCM 透传/MP3 解码 ->
 * SRC -> 混音 -> DAC)。rx_func 在流水线源线程执行, 取帧不足时返回 NO_DATA 挂起,
 * 由接收任务在收到新音频包(os_sem_post 唤醒任务)时调用 jlstream_wakeup_thread 重试。 */

/* 取一帧字节数: PCM 按 ~20ms 计算; MP3/AAC 用固定帧长(同 app_playback_video.c)。
 * 结果夹到 cbuffer 容量内, 保证 cbuf_read 不越界。 */
static u32 jljpeg_audio_chunk_size(void)
{
    u32 chunk;

    if (g_audio_codec == 0) {   /* PCM */
        chunk = g_audio_sample_rate * g_audio_nchannels * (g_audio_bit_depth / 8) * 20 / 1000;
    } else {
        chunk = USB_JLJPEG_AUDIO_CHUNK;
    }
    if (chunk == 0) {
        chunk = USB_JLJPEG_AUDIO_CHUNK;
    }
    if (chunk > USB_JLJPEG_AUDIO_BUF_LEN) {
        chunk = USB_JLJPEG_AUDIO_BUF_LEN;
    }
    return chunk;
}

/* 播放流水线源回调(流水线线程上下文): 从音频 cbuffer 取一帧交解码/输出 */
static enum stream_node_state jljpeg_audio_rx_func(void *file, struct stream_frame **pframe)
{
    struct video_rx_file_handle *hdl = (struct video_rx_file_handle *)file;
    struct stream_frame *frame;
    u32 n;
    u32 avail;

    g_audio_node = hdl->node;   /* NO_DATA 唤醒用 */

    if (!g_audio_player_open) {
        *pframe = NULL;
        return NODE_STA_RUN;
    }

    n = jljpeg_audio_chunk_size();
    /* cbuf 数据量在临界区内读取, 与 ISR 写端互斥(cbuf_get_data_size 自身不加锁) */
    OS_ENTER_CRITICAL();
    avail = cbuf_get_data_size(&g_audio_cbuf);
    OS_EXIT_CRITICAL();
    if (avail < n) {
        /* 不足一帧 -> 挂起, 由接收任务在收到新音频包时唤醒重试 */
        *pframe = NULL;
        return NODE_STA_RUN | NODE_STA_SOURCE_NO_DATA;
    }

    frame = jlstream_get_frame(hdl->node->oport, n);
    if (!frame) {
        *pframe = NULL;
        return NODE_STA_RUN;
    }

    OS_ENTER_CRITICAL();
    cbuf_read(&g_audio_cbuf, frame->data, n);
    OS_EXIT_CRITICAL();
    frame->len = n;
    *pframe = frame;
    return NODE_STA_RUN;
}

/* 任务上下文打开音频播放器(ISR 不能开) */
static void jljpeg_audio_player_open(void)
{
    struct video_rx_player_param param = {0};
    u32 sr = g_audio_sample_rate ? g_audio_sample_rate : 16000;
    int err;

    switch (g_audio_codec) {
    case 1:
        param.coding_type = AUDIO_CODING_STREAM_MP3;
        break;
    case 2:
        param.coding_type = AUDIO_CODING_AAC;
        break;
    case 0:
    default:
        param.coding_type = AUDIO_CODING_PCM;
        break;
    }
    /* 单声道用 AUDIO_CH_MIX(与 app_playback_video.c / audio_app.c 一致), 立体声用 LR */
    param.channel_mode = (g_audio_nchannels >= 2) ? AUDIO_CH_LR : AUDIO_CH_MIX;
    param.sample_rate  = sr;
    param.bit_rate     = sr * (g_audio_bit_depth / 8) * g_audio_nchannels;
    param.type         = VIDEO_SERVICE_VOICE;
    param.frame_dms    = 200;   /* 20ms, 单位 deci-ms(ms/10) */

    err = video_rx_player_open(0, &param, jljpeg_audio_rx_func);
    if (err) {
        log_error("audio player open fail: %d", err);
        return;
    }
    g_audio_player_open = 1;
    log_info("audio player open: codec=%u sr=%u bit=%u ch=%u",
             g_audio_codec, g_audio_sample_rate, g_audio_bit_depth, g_audio_nchannels);
}

static void usb_jljpeg_task(void *priv)
{
    u32 rx_frames = 0;      /* 本地收到帧计数(无 seq, 仅统计) */
    u32 fps_cnt = 0;
    u32 fps_time = 0;
    u32 last_err = 0;

    (void)priv;

    log_info("usb jljpeg task start, wait webusb ready...");

    /* 等 webusb 枚举注册完成再挂 rx_hook.
     * 注意: 切页面时 USB 可能还没插, webusb_handle 尚未分配, 直接 set_rx_hook 会静默失败。
     * 拔插导致的重枚举不会丢 hook: webusb_register() 里会回填上一次注册的回调。 */
    while (g_running && !is_webusb_register()) {
        os_time_dly(5);
    }
    if (!g_running) {
        return;
    }

    webusb_set_rx_hook(NULL, jljpeg_usb_rx);
    log_info("webusb ready, rx hook registered, wait frame...");

    while (g_running) {
        os_sem_pend(&g_rx_sem, 0);
        if (!g_running) {
            break;
        }

        /* 收到首个音频格式后在任务上下文打开播放器(ISR 不能开); 只尝试一次 */
        if (g_audio_fmt_valid && !g_audio_open_tried) {
            g_audio_open_tried = 1;
            jljpeg_audio_player_open();
        }

        /* 播放流水线因 cbuffer 空而挂起时, 每次任务被唤醒(新音频包 os_sem_post)
         * 都主动唤醒一次, 使其在到数后立即恢复取帧(替代周期定时器)。 */
        if (g_audio_player_open && g_audio_node &&
            (g_audio_node->state & NODE_STA_SOURCE_NO_DATA)) {
            jlstream_wakeup_thread(NULL, g_audio_node, NULL);
        }

        OS_ENTER_CRITICAL();
        u8 *buf = NULL;
        u32 len = 0;
        if (g_ready_tail != g_ready_head) {
            buf = g_ready[g_ready_tail].buf;
            len = g_ready[g_ready_tail].len;
            /* 清槽: 该帧所有权已转交 UI, 不能残留在环里。否则 start/stop 的
             * usb_jljpeg_drain_locked() 会把它当作待释放 buffer 归还, 与 UI 争用
             * 同一 buffer(撕裂帧/二次释放)。 */
            g_ready[g_ready_tail].buf = NULL;
            g_ready[g_ready_tail].len = 0;
            g_ready_tail = (g_ready_tail + 1) % USB_JLJPEG_BUF_NUM;
        }
        OS_EXIT_CRITICAL();

        if (!buf || !len) {
            continue;
        }

        /* 首帧诊断: 打印 host 的 20 字节 header(解析出的字段) + 载荷头 32 字节。
         * 载荷不是 JPEG(无 SOI), 而是 C3/jx 容器(见 jljpeg_usb.h); 若此处
         * len/w/h 与 host 预期不符, 说明 header 解析或拼帧偏移有问题。 */
        if (rx_frames == 0 && g_dbg_hdr_valid) {
            u32 d_type = 0, d_len = 0;
            u16 d_w = 0, d_h = 0;

            memcpy(&d_type, g_dbg_hdr + 0, 4);
            memcpy(&d_len,  g_dbg_hdr + 4, 4);
            memcpy(&d_w,    g_dbg_hdr + 12, 2);
            memcpy(&d_h,    g_dbg_hdr + 14, 2);
            log_info("first frame: hdr type=%u len=%u w=%u h=%u frame_type=%u, payload=%u",
                     d_type, d_len, d_w, d_h, g_dbg_hdr[16], (u32)len);
            log_info_hexdump(g_dbg_hdr, JLJPEG_USB_HDR_LEN);
            log_info("payload head 32:");
            log_info_hexdump(buf, len < 32 ? (u32)len : 32);
        }

        /* 本文件不做解码: 帧为 jx 格式(见 jljpeg_usb.h), 直接整帧交给 LVGL UI
         * 侧解码显示(与 screen_mirror 的 jx 通路共用 "screen_map_jljpg_update")。
         * buffer 所有权转移给 UI: 由 UI 收到新帧/清理时经 jljpeg_usb_buf_release()
         * 归还, 本任务此处不释放。 */
        screen_map_post_msg_to_lvgl_ui("screen_map_jljpg_update", (char *)buf, (int)len);

        /* 调试: 前 3 帧逐帧打印, 之后每 30 帧一次, 避免刷屏。
         * 与 UI 侧 "[JLJPEG_UI]" 打印对照, 可定位帧卡在哪一段:
         * 有 post 无 UI 打印 -> 消息/RPC 没到; 有 UI update 无 set_src -> 父对象为空。 */
        if (rx_frames < 3 || (rx_frames % 30) == 0) {
            log_info("post frame %u: buf=%p len=%u err=%u",
                     rx_frames + 1, buf, (u32)len, g_err_cnt);
        }

        rx_frames++;
        fps_cnt++;
        if (!fps_time) {
            fps_time = timer_get_ms();
        } else if (timer_get_ms() - fps_time >= 1000) {
            log_info("usb jljpeg fps: %d, frames: %d, err: %d",
                     fps_cnt, rx_frames, g_err_cnt - last_err);
            last_err = g_err_cnt;
            fps_cnt = 0;
            fps_time = timer_get_ms();
        }
    }

    webusb_set_rx_hook(NULL, NULL);
    log_info("usb jljpeg task stop");
}

/* 关中断下清空就绪环并释放所有 pending buffer */
static void usb_jljpeg_drain_locked(void)
{
    for (int i = 0; i < USB_JLJPEG_BUF_NUM; i++) {
        usb_jljpeg_release_buf_locked(g_ready[i].buf);
        g_ready[i].buf = NULL;
        g_ready[i].len = 0;
    }
    usb_jljpeg_release_buf_locked(g_rx_buf);

    g_ready_head = 0;
    g_ready_tail = 0;

    g_rx_state = RX_ST_HDR;
    g_rx_buf = NULL;
    g_rx_total = 0;
    g_rx_offset = 0;
    g_rx_skip = 0;
    g_rx_hdr_off = 0;
    g_hist_cnt = 0;
    g_rx_audio = 0;
}

/* UI 侧解码/显示完成后归还一帧 buffer 到 USB 接收池。
 * 契约: UI 的 ui_jljpg_update_handler(换新帧时释放旧帧) 与
 * ui_jljpg_clear_handler(清理时释放当前帧) 调用本函数; 不能用
 * screen_map_jpeg_buf_release(那是 screen_mirror 的池)。
 *
 * 池安全: 分配路径唯一(usb_jljpeg_alloc_buf_isr), 归还走这里。
 * 若 UI 持有一帧迟迟不归还, 分配侧只会返回 NULL 并累加 g_err_cnt ->
 * 表现为丢帧, 不会泄漏也不会崩溃。UI 在每次收到新帧时会立刻释放上一帧,
 * 故池能自我恢复, 不会永久饥饿。 */
void jljpeg_usb_buf_release(void *buf)
{
    usb_jljpeg_release_buf((u8 *)buf);
    /* 调试: UI 侧每显示一帧/清理时都会走到这里, 是"UI 确实跑到了"的直接证据。
     * 若只有 post 打印而没有本打印, 说明 UI 侧 handler 从未执行。 */
    log_info("buf released: buf=%p", buf);
}

void jljpeg_usb_start(void)
{
    int ret;
    int wait_ms = 0;

    if (g_running) {
        log_info("usb jljpeg already running");
        return;
    }

    if (usb_jljpeg_buf_init()) {
        log_error("usb jljpeg buf init failed");
        return;
    }

    /* 等 LVGL 就绪(有界超时), 否则 RPC 投递的帧会在 UI 未就绪时丢失 */
    while (lvgl_ui_is_suspended()) {
        os_time_dly(1);
        wait_ms += 10;
        if (wait_ms >= 3000) {
            log_error("lvgl ui not ready, skip");
            return;
        }
    }

    /* 复位接收状态并释放残留 buffer(不 shrink 池) */
    OS_ENTER_CRITICAL();
    usb_jljpeg_drain_locked();
    OS_EXIT_CRITICAL();
    os_sem_set(&g_rx_sem, 0);
    g_err_cnt = 0;

    g_running = 1;

    /* 栈 3072 字: 任务里会调 jlstream_pipeline_parse/jlstream_start 开音频流水线,
     * 与 app_playback_video.c 的音频线程同量级(那里明确记录过 1024 栈会溢出)。 */
    ret = thread_fork(USB_JLJPEG_TASK_NAME, 22, 3072, 0, &g_task_pid, usb_jljpeg_task, NULL);
    if (ret != OS_NO_ERR) {
        log_error("task fork fail: %d", ret);
        g_running = 0;
        return;
    }

    log_info("usb jljpeg start, wait webusb...");
}

void jljpeg_usb_stop(void)
{
    if (!g_running) {
        return;
    }

    g_running = 0;
    webusb_set_rx_hook(NULL, NULL);
    os_sem_post(&g_rx_sem);

    if (g_task_pid) {
        thread_kill(&g_task_pid, KILL_WAIT);
        g_task_pid = 0;
    }

    /* 关闭音频播放器并复位音频接收状态(重启可复用)。
     * video_rx_player_close 幂等: 未打开时直接返回, 已打开则关闭。这里无条件调用,
     * 以覆盖"任务正卡在 video_rx_player_open 内部时被 kill"的窗口(此时
     * g_audio_player_open 尚未置位, 但播放器已在全局链表里, 必须关掉)。 */
    video_rx_player_close(0);
    g_audio_player_open = 0;
    g_audio_open_tried = 0;
    g_audio_node = NULL;
    g_audio_fmt_valid = 0;
    cbuf_clear(&g_audio_cbuf);

    /* 通知 UI 丢弃 lv_img 并归还其当前持有的一帧 buffer(任务已停, 不再发新帧) */
    screen_map_post_msg_to_lvgl_ui("screen_map_jljpg_clear");

    /* 释放任务停止后仍留在就绪环/接收中的 buffer */
    OS_ENTER_CRITICAL();
    usb_jljpeg_drain_locked();
    OS_EXIT_CRITICAL();
    os_sem_set(&g_rx_sem, 0);

    log_info("usb jljpeg stop");
}

#endif /* TCFG_USB_JLJPEG_ENABLE */
