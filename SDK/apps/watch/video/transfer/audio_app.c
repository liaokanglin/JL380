#include "system/includes.h"
#include "media/includes.h"

#include "app_config.h"
#include "app_action.h"
#include "app_main.h"
#include "audio_config.h"

#include "jlstream.h"

#include "intercom_voice_recoder.h"
#include "intercom_rx_player.h"
#include "circular_buf.h"
#include "vstream_common.h"
#include "kid_wt_app.h"
#if TCFG_VSTREAM_TRANSFER
#include "kid_settings.h"   /* 对讲音量档位 sys_volume(0..10) */
#endif

//#define LOG_TAG_CONST       KID_APP
#define LOG_TAG             "[kid_aud]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"
#include "kid_mem_dbg.h"

#if TCFG_VSTREAM_TRANSFER

#if TCFG_KWT_PTT_ENABLE
#include "key_driver.h"     /* KEY_AD_NUMx */
#include "adkey.h"          /* ad_get_key_value() */
#include "asm/charge.h"     /* get_charge_online_flag / get_ldo5v_online_hw */
#endif

/* ====== G.711 A-law 对讲参数 ======
 * 双向对讲改为 8 kHz 端到端; jlstream 内部仍用 16-bit PCM,
 * 8-bit A-law 只出现在 SPP 线上:
 *   20ms = 160 B A-law (wire) / 320 B PCM (16-bit jlstream)
 * 文件播放(语音消息)仍走 Opus, 见 KID_AUDIO_FILE_*。 */
#define KID_AUDIO_INTERCOM_CODING_TYPE  AUDIO_CODING_PCM
#define KID_AUDIO_FILE_CODING_TYPE      AUDIO_CODING_OPUS
#define KID_AUDIO_WIRE_RATE             8000
#define KID_AUDIO_WIRE_FRAME            160                 /* 20ms A-law 8-bit */
#define KID_AUDIO_PCM_FRAME             320                 /* 20ms 16-bit @8k */
#define KID_AUDIO_FILE_FRAME            40                  /* Opus 文件帧 */
#define KID_AUDIO_FRAME_MS              20

#define KID_AUDIO_BUF_LEN            ((800 / KID_AUDIO_WIRE_FRAME) * KID_AUDIO_WIRE_FRAME) /* 5 wire frames, 100ms */


/* NO_DATA 期间周期唤醒解码流, 与单帧 20ms 对齐 (参照 opus_loop_demo) */
#define KID_AUDIO_WAKE_TIMER_MS      20

extern void audio_app_volume_set(u8 state, s16 volume, u8 fade);


struct kid_audio_test {
    cbuffer_t cbuf;                       /* 解码输入缓冲 (网络收数 / 文件读取) */
    u8 data[KID_AUDIO_BUF_LEN];
    FILE *audio_file;                     /* 文件播放句柄, 非 NULL 表示文件解码模式 */
    u8 enc_opened;
    u8 dec_opened;
    struct stream_node *dec_node;         /* 解码侧 intercom_rx 节点, 供 NO_DATA 唤醒 */
    u32 wake_timer;
};

/* kid_aud: 对讲 (enc + dec); kid_audio_play: 文件播放 (dec).
 * intercom_rx_player 为单例, 同一时刻只有一个解码流, 由 g_dec_ctx 指向当前取帧上下文. */
static struct kid_audio_test *kid_aud = NULL;
static struct kid_audio_test *kid_audio_play = NULL;
static struct kid_audio_test *g_dec_ctx = NULL;

#if TCFG_KWT_PTT_ENABLE
/*
 * 上行发送许可(PTT + 充电静音)。
 *
 * 只在 kid_audio_tx_output() 里丢帧: 编码器与下行播放照常运行, 不影响对端声音。
 *  - PTT: 每帧(20ms)直接读 ADC 按键值 ad_get_key_value(), 按下/松开都无事件延迟,
 *         不依赖 LVGL 事件链(该链条收不到 DOWN, CLICK 还要再等 200ms)。
 *  - 充电: 充电中一律不发送(get_charge_online_flag 由 TCFG_CHARGE_ENABLE=1 维护,
 *         get_ldo5v_online_hw 直读 P5V 检测位, 两者任一为 1 即静音)。
 */
static u8 s_kid_tx_muted = 1;   /* 上电默认静音, 防止未按键时漏音 */
static u32 s_ptt_down_ms = 0;   /* PTT 键按下的起始时刻(ms) */

/*
 * PTT 判定: 键持续按住 >= TCFG_KWT_PTT_HOLD_MS 才算说话。
 * 硬件只有 AD0..AD3, PTT 与 AD2 短按(画中画)共用一个键, 用按住时长区分:
 * 短按(<hold) 只做画中画, 长按才开麦; 松开立即停(下一帧就返回 0)。
 */
static u8 kid_ptt_pressed(void)
{
    u32 now;

    if (ad_get_key_value() != TCFG_KWT_PTT_KEY) {
        s_ptt_down_ms = 0;
        return 0;
    }
    now = sys_timer_get_ms();
    if (s_ptt_down_ms == 0) {
        s_ptt_down_ms = now;
        return 0;
    }
    return ((u32)(now - s_ptt_down_ms) >= TCFG_KWT_PTT_HOLD_MS) ? 1 : 0;
}

static u8 kid_tx_allowed(void)
{
#if TCFG_KWT_TX_MUTE_ON_CHARGE
    if (get_charge_online_flag() || get_ldo5v_online_hw()) {
        return 0;
    }
#endif
    return kid_ptt_pressed();
}
#endif


/* NO_DATA 期间周期唤醒解码流, 保证文件/网络数据到达后能恢复取帧 */
static void kid_audio_wake_timer(void *_p)
{
    struct kid_audio_test *t = g_dec_ctx;
    if (t && t->dec_node && (t->dec_node->state & NODE_STA_SOURCE_NO_DATA)) {
        jlstream_wakeup_thread(NULL, t->dec_node, NULL);
    }
}

/* G.711 A-law 压缩/展开 (Sun 标准实现). 16-bit linear <-> 8-bit A-law. */
static u8 kid_audio_linear2alaw(s16 pcm)
{
    int v = pcm >> 3;              /* 16-bit -> 13-bit */
    int mask;

    if (v >= 0) {
        mask = 0xD5;
    } else {
        mask = 0x55;
        v = -v - 1;
    }
    if (v > 0xFF) {
        int seg = 0;
        int t = v >> 8;
        while (t) {
            seg++;
            t >>= 1;
        }
        if (seg >= 8) {
            return (u8)(0x7F ^ mask);
        }
        u8 aval = (u8)(seg << 4);
        if (seg < 2) {
            aval |= (v >> 4) & 0x0F;
        } else {
            aval |= (v >> (seg + 3)) & 0x0F;
        }
        return (u8)(aval ^ mask);
    }
    return (u8)((v >> 4) ^ mask);
}

static s16 kid_audio_alaw2linear(u8 a)
{
    int t;
    int seg;

    a ^= 0x55;
    t = (a & 0x0F) << 4;
    seg = (a & 0x70) >> 4;
    if (seg == 0) {
        t += 8;
    } else if (seg == 1) {
        t += 0x108;
    } else {
        t += 0x108;
        t <<= seg - 1;
    }
    return (a & 0x80) ? (s16)t : (s16) - t;
}

/* 编码输出回调: intercom_tx 每编出一帧 16-bit PCM @8k 调用一次.
 * 逐样本 A-law 压缩到栈上 160B 缓冲, 立即上行, 不再保留常驻累积块.
 * 单帧 20ms (320B PCM -> 160B A-law) 对应 50 包/秒; 若回调变长
 * (如 CVP 把源节点私有点数设为 256), 按 160B 分块发送, 不溢出. */
static int kid_audio_tx_output(u8 *buf, u32 len)
{
    if (!buf || !len) {
        return len;
    }
#if TCFG_KWT_PTT_ENABLE
    /* 未按 PTT 键或正在充电: 丢弃本帧 (无累积块需要清理). */
    if (!kid_tx_allowed()) {
        s_kid_tx_muted = 1;
        return len;
    }
    s_kid_tx_muted = 0;
#endif
    // putchar('C');
    if (kid_aud && kwt_get_spp_connect()) {
        u8 alaw[KID_AUDIO_WIRE_FRAME];
        u32 off = 0;

        /* buf 是 16-bit little-endian PCM; 逐样本 A-law 压缩成 8-bit. */
        while (off + 1 < len) {
            u32 n = 0;

            while (off + 1 < len && n < KID_AUDIO_WIRE_FRAME) {
                s16 sample = (s16)((u16)buf[off] | ((u16)buf[off + 1] << 8));
                alaw[n++] = kid_audio_linear2alaw(sample);
                off += 2;
            }
            /* vstream_send_frame 内部 memcpy 进 lbuf, 返回后源缓冲可复用 */
            vstream_send_frame(alaw, n, VSTREAM_PCM_TYPE_AUDIO);
        }
        if (len & 1) {
            log_error("odd PCM frame len %u\n", len);
        }
    }
    return len;
}

/* 解码取帧回调: intercom_rx 每需要一帧 OPUS 调用一次.
 * 先按当前模式补充 cbuf (文件 fread / 网络 vstream 收数), 再从 cbuf 取一整帧交解码器.
 * cbuf 不足一帧 -> 返回 NO_DATA + NULL, 解码流挂起, 由 wake_timer / tx_output 唤醒重试.
 * (参照 opus_loop_demo opus_loop_rx_input) */
static enum stream_node_state kid_audio_rx_input(void *file, struct stream_frame **pframe)
{
    struct intercom_rx_file_handle *hdl = (struct intercom_rx_file_handle *)file;
    struct kid_audio_test *t = g_dec_ctx;
    struct stream_frame *frame;

    if (!t) {
        *pframe = NULL;
        return NODE_STA_RUN | NODE_STA_SOURCE_NO_DATA;
    }
    if (!t->dec_node) {
        t->dec_node = hdl->node;
    }

    /* 补充 cbuf */
    if (t->audio_file) {
        /* 文件播放: 每次读一帧 Opus 写入 cbuf; 读不到(EOF)则不再补充. */
        u8 rbuf[KID_AUDIO_FILE_FRAME];
        int rcnt = fread(rbuf, KID_AUDIO_FILE_FRAME, 1, t->audio_file);
        if (rcnt > 0) {
            cbuf_write(&t->cbuf, rbuf, KID_AUDIO_FILE_FRAME);
        }
    } else if (kwt_get_spp_connect()) {
        /* 接收队列在 vstream_receiver_open() 已建好; 空队列的语义只有一个: NO_DATA.
         * 只要拿到了节点就必须归还 (rlen==0 的完整空帧也要 release), 否则
         * api_refs 永不归零, close 会等满超时后置 FAULT 并泄漏整个接收端. */
        u8 *rbuf = NULL;
        int rlen = 0;
        vstream_recv_acquire_frame(0, &rbuf, &rlen, AUDIO_FRAME);
        if (rbuf) {
            if (rlen > 0) {
                cbuf_write(&t->cbuf, rbuf, rlen);
            }
            video_stream_recv_release_frame(rbuf);
        }
    }

    if (t->audio_file) {
        /* 文件播放: Opus 帧原样交给解码器. */
        if (cbuf_get_data_size(&t->cbuf) < KID_AUDIO_FILE_FRAME) {
            *pframe = NULL;
            return NODE_STA_RUN | NODE_STA_SOURCE_NO_DATA;
        }
        frame = jlstream_get_frame(hdl->node->oport, KID_AUDIO_FILE_FRAME);
        if (!frame) {
            *pframe = NULL;
            return NODE_STA_RUN;
        }
        cbuf_read(&t->cbuf, frame->data, KID_AUDIO_FILE_FRAME);
        frame->len = KID_AUDIO_FILE_FRAME;
    } else {
        /* 对讲: cbuf 里是 8-bit A-law, 展开成 16-bit PCM 后交给 jlstream.
         * jlstream 不依赖 8-bit 位宽, 始终是 16-bit 容器. */
        u8 wire[KID_AUDIO_WIRE_FRAME];
        u32 i;

        if (cbuf_get_data_size(&t->cbuf) < KID_AUDIO_WIRE_FRAME) {
            *pframe = NULL;
            return NODE_STA_RUN | NODE_STA_SOURCE_NO_DATA;
        }
        frame = jlstream_get_frame(hdl->node->oport, KID_AUDIO_PCM_FRAME);
        if (!frame) {
            *pframe = NULL;
            return NODE_STA_RUN;
        }
        cbuf_read(&t->cbuf, wire, KID_AUDIO_WIRE_FRAME);
        for (i = 0; i < KID_AUDIO_WIRE_FRAME; i++) {
            s16 pcm = kid_audio_alaw2linear(wire[i]);
            frame->data[2 * i]     = (u8)(pcm & 0xff);
            frame->data[2 * i + 1] = (u8)((u16)pcm >> 8);
        }
        frame->len = KID_AUDIO_PCM_FRAME;
    }
    *pframe = frame;
    return NODE_STA_RUN;
}

/* ====== 内部: 编/解码开关 ====== */
static int kid_audio_enc_open_internal(void)
{
    int err;
    if (kid_aud && kid_aud->enc_opened) {
        return 0;
    }
    err = intercom_voice_recoder_open(KID_AUDIO_INTERCOM_CODING_TYPE, 0);
    if (err) {
        log_error("recorder open fail %d\n", err);
        return err;
    }
    if (kid_aud) {
        kid_aud->enc_opened = 1;
    }
    /* 编码输出回调须在 recoder open 之后注册 */
    intercom_voice_recoder_set_intercom_tx_node_func(kid_audio_tx_output);
    return 0;
}

static void kid_audio_enc_close_internal(void)
{
    intercom_voice_recoder_close();
    if (kid_aud) {
        kid_aud->enc_opened = 0;
    }
}

static void kid_audio_dec_close_internal(struct kid_audio_test *t)
{
    if (!t) {
        return;
    }
    if (t->wake_timer) {
        sys_hi_timer_del(t->wake_timer);
        t->wake_timer = 0;
    }
    t->dec_node = NULL;
    if (t->dec_opened) {
        intercom_rx_player_close(0);
        t->dec_opened = 0;
    }
    if (t->audio_file) {
        fclose(t->audio_file);
        t->audio_file = NULL;
    }
    if (g_dec_ctx == t) {
        g_dec_ctx = NULL;
    }
}

/* intercom_rx_player 单例: 开新解码流前先关掉旧的 (对讲/文件互斥) */
static int kid_audio_dec_open_internal(struct kid_audio_test *t)
{
    struct intercom_rx_player_param param = {0};
    int err;
    int is_file = (t->audio_file != NULL);

    kid_audio_dec_close_internal(kid_aud);
    kid_audio_dec_close_internal(kid_audio_play);

    g_dec_ctx = t;
    t->dec_opened = 1; /* 即便 open 失败, close 也安全 */

    param.coding_type  = is_file ? KID_AUDIO_FILE_CODING_TYPE
                         : KID_AUDIO_INTERCOM_CODING_TYPE;
    param.channel_mode = AUDIO_CH_MIX;
    param.sample_rate  = is_file ? 16000 : KID_AUDIO_WIRE_RATE;
    param.bit_rate     = is_file ? 16000 : 64000;
    param.type         = INTERCOM_SERVICE_VOICE;
    param.frame_dms    = 200;                  /* 20ms */
    param.format_mode  = 0;
    param.packet_len   = is_file ? KID_AUDIO_FILE_FRAME : KID_AUDIO_WIRE_FRAME;

    err = intercom_rx_player_open(NULL, 0, &param, kid_audio_rx_input);
    if (err) {
        log_error("player open fail %d\n", err);
        t->dec_opened = 0;
        g_dec_ctx = NULL;
        return err;
    }

    if (!t->wake_timer) {
        t->wake_timer = sys_hi_timer_add(NULL, kid_audio_wake_timer, KID_AUDIO_WAKE_TIMER_MS);
    }
    return 0;
}

/* ====== 对外 API (签名与 br28 一致) ====== */
void audio_app_open(void)
{
    if (kid_aud) {
        return;
    }
    log_info("%s \n", __func__);

    kid_aud = KWT_ZALLOC(sizeof(struct kid_audio_test));
    if (!kid_aud) {
        KWT_MEM_STATS("audio.open zalloc fail");
    }
    ASSERT(kid_aud);
    cbuf_init(&kid_aud->cbuf, kid_aud->data, KID_AUDIO_BUF_LEN);

    if (kid_audio_enc_open_internal()) {
        log_error("enc open fail\n");
        KWT_FREE(kid_aud);
        kid_aud = NULL;
        return;
    }

    vstream_sender_queue_init(VSTREAM_QUEUE_AUDIO);

    os_time_dly(10); /* 等编码流水线启动 */

    /* jlstream intercom_rx 节点就是 AUDIO 的消费者: 节点建好之后才订阅,
     * 建立失败则不能把 AUDIO 帧放进队列. */
    if (kid_audio_dec_open_internal(kid_aud) == 0) {
        if (vstream_recv_subscribe(VSTREAM_RX_MASK_AUDIO)) {
            log_error("vstream subscribe AUDIO failed\n");
        }
    } else {
        log_error("dec open fail, AUDIO not subscribed\n");
    }

#if TCFG_VSTREAM_TRANSFER
    {
        /* 对讲音量按 kid_settings 保存的档位(0..10)生效, 不再固定拉满 100。
         * 对讲页 AD1/AD3 音量键改的也是这份 sys_volume, 重新进页时保持一致。 */
        const kid_settings_t *ks = kid_settings_get();
        u8 v10 = ks ? ks->sys_volume : 0;
        s16 maxv = app_audio_get_max_volume();
        s16 raw;

        if (maxv <= 0) {
            maxv = 16;  /* 兜底 */
        }
        raw = (s16)((int)v10 * maxv / 10);
        audio_app_volume_set(APP_AUDIO_STATE_MUSIC, raw, 1);
        printf("[KID_VOL] apply %d/10 -> raw %d (max %d)\n", v10, raw, maxv);

        /* 对讲下行按同一档位下发: app 音量只更新名为 "Music" 的 volume 节点,
         * 对讲流程(0x26)里的音量节点若不同名, 上面的音量设置对它无效(UI 变了
         * 但声音不变)。必须在音量下发之后调用。 */
        intercom_rx_player_volume_set_level(0, v10);
    }
#else
    audio_app_volume_set(APP_AUDIO_STATE_MUSIC, 100, 1);
#endif
    KWT_MEM_STATS("audio.open done");
}

void audio_app_stop(void)
{
    if (!kid_aud) {
        return;
    }
    log_info("%s \n", __func__);

    /* 生产者先于消费者: 先让接收端停流(退订返回即证明 AUDIO 队列入帧已停),
     * 再关编码器/解码流, 最后才拆 sender 的 AUDIO 队列.
     * 退订失败时生产者可能仍在入队, 不能释放 kid_aud/g_dec_ctx: 保留现场,
     * 由下一次 audio_app_stop (页面 UNLOAD / 断线 / 退出 BT 模式) 重试. */
    if (vstream_recv_unsubscribe(VSTREAM_RX_MASK_AUDIO) != 0) {
        log_error("%s: unsubscribe AUDIO failed, keep audio consumer\n", __func__);
        /* 接收侧消费者(AUDIO 解码节点 + kid_aud/g_dec_ctx)必须保留, 否则生产者
         * 仍可能入队/回调。但上行编码器与接收端无关, 必须照常停掉: 退出 BT 模式
         * 时本函数之后就会 vstream_sender_close(), 不能让编码器在 sender 释放
         * stream_info 之后继续调用 vstream_send_frame。 */
        kid_audio_enc_close_internal();
        return;
    }

    kid_audio_enc_close_internal();
    kid_audio_dec_close_internal(kid_aud);

    vstream_sender_queue_deinit(VSTREAM_QUEUE_AUDIO);

    KWT_FREE(kid_aud);
    kid_aud = NULL;
    KWT_MEM_STATS("audio.stop done");
}

void audio_app_rec_init(void)
{
    if (kid_aud) {
        return;
    }
    log_info("%s \n", __func__);

    kid_aud = KWT_ZALLOC(sizeof(struct kid_audio_test));
    ASSERT(kid_aud);

    if (kid_audio_enc_open_internal()) {
        log_error("rec_init enc open fail\n");
        KWT_FREE(kid_aud);
        kid_aud = NULL;
        return;
    }

    vstream_sender_queue_init(VSTREAM_QUEUE_AUDIO);
}

void audio_app_rec_stop(void)
{
    if (!kid_aud) {
        return;
    }
    log_info("%s \n", __func__);

    kid_audio_enc_close_internal();

    vstream_sender_queue_deinit(VSTREAM_QUEUE_AUDIO);

    KWT_FREE(kid_aud);
    kid_aud = NULL;
}

void audio_app_play_init(u8 *path)
{
    if (kid_audio_play) {
        return;
    }

    kid_audio_play = KWT_ZALLOC(sizeof(struct kid_audio_test));
    ASSERT(kid_audio_play);
    kid_audio_play->audio_file = fopen((char *)path, "r");
    if (!kid_audio_play->audio_file) {
        KWT_FREE(kid_audio_play);
        kid_audio_play = NULL;
        return;
    }
    cbuf_init(&kid_audio_play->cbuf, kid_audio_play->data, KID_AUDIO_BUF_LEN);

    kid_audio_dec_open_internal(kid_audio_play);
}

void audio_app_play_stop(void)
{
    if (!kid_audio_play) {
        return;
    }
    log_info("%s \n", __func__);

    kid_audio_dec_close_internal(kid_audio_play);

    KWT_FREE(kid_audio_play);
    kid_audio_play = NULL;
}

int audio_app_play_status()
{
    return !!kid_audio_play;
}

void audio_app_suspend()
{
    if (!kid_aud) {
        return;
    }
    log_info("%s \n", __func__);
    /* BR33 编解码器无 suspend/resume, 用 close 代替; kid_aud 保留 */
    kid_audio_enc_close_internal();
}

void audio_app_resume()
{
    if (!kid_aud) {
        printf("%s kid_aud err\n", __func__);
        return;
    }
    log_info("%s \n", __func__);
    if (kid_audio_enc_open_internal()) {
        log_error("resume enc open fail\n");
    }
}

/* 外部获取编码输出音频数据: 已废弃. 发送改由 kid_audio_tx_output 每个
 * 回调压缩后直接上行, 不再保留可任意读取的字节流缓冲. */


/* ====== transport weak 桩 (BR33 暂未适配 vstream/SPP) ======
 * 真实实现接入后, 强符号自动覆盖以下弱定义, 无需修改本文件. */


#endif /* TCFG_KID_AUDIO_APP_ENABLE */
