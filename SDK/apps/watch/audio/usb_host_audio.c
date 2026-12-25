/* Two independent BR33 jlstreams: ADC->USB OUT, USB IN->DAC. */
#include "app_config.h"
#include "system/includes.h"
#include "usb/usb.h"
#include "usb/host/usb_host.h"
#include "uac_host.h"
#include "usb_host_spk_player.h"
#include "usb_host_mic_recorder.h"

#if TCFG_HOST_AUDIO_ENABLE
/* 支持格式表最高 48kHz/2ch/16bit: 1ms 一包 = 48*2*2 = 192 字节。
 * 既是 buf[256] 的尺寸依据, 也用作运行中字段被踩后的兜底上限。*/
#define UAC_PACKET_BYTES_MAX    (192)
/* ADC->USB OUT 在 spk_cbuf 里保持的余量(包数, 1 包 = 1ms)。
 * USB 每 1ms 固定取走一包, 余量太小的话 worker 被抢占一下就欠载补零。*/
#define TX_FILL_PACKETS         (5)
/* 单轮最多搬运的 USB IN->DAC 包数, 防止长阻塞把 TX 水位耗空 */
#define RX_DRAIN_PACKETS        (8)

static DEFINE_SPINLOCK(host_audio_wake_lock);
static struct {
    struct usb_host_spk_player *player;
    struct usb_host_mic_recorder *recorder;
    OS_SEM wake;
    int pid;
    volatile u8 running;
    u8 sem_ready;
    u8 mic_open;
    u8 spk_open;
    u32 rx_packet_bytes;
    u32 tx_packet_bytes;
} host_audio;

static void usb_host_audio_wakeup(void *priv)
{
    spin_lock(&host_audio_wake_lock);
    if (host_audio.running && host_audio.sem_ready) {
        os_sem_post(&host_audio.wake);
    }
    spin_unlock(&host_audio_wake_lock);
}

static void usb_host_audio_worker(void *priv)
{
    u8 buf[256] __attribute__((aligned(4)));
    u8 pkt_warn = 0;
    while (host_audio.running) {
        os_sem_pend(&host_audio.wake, 1);
        /* 这里不能再 os_sem_set(0): pend 返回和清零之间的 post 会被抹掉,
         * 丢一次唤醒就是 1 tick(10ms)不补料, 直接打出十个八个欠载包 */
        if (!host_audio.running) {
            break;
        }
        uac_host_spk_tx_diag_poll();
        /* ADC->USB OUT 是每 1ms 固定取 192 字节的硬实时通路, 先把水位补够 */
        u32 tx_pkt = host_audio.tx_packet_bytes;
        if (tx_pkt > UAC_PACKET_BYTES_MAX) {
            if (!pkt_warn) {
                pkt_warn = 1;
                printf("[USB_HOST_AUDIO] tx_packet_bytes=%u invalid, clamp\n", tx_pkt);
            }
            tx_pkt = UAC_PACKET_BYTES_MAX;
        }
        for (int i = 0; i < TX_FILL_PACKETS && host_audio.running; i++) {
            if (uac_host_get_spk_cbuf_len() >= tx_pkt * TX_FILL_PACKETS) {
                break;
            }
            memset(buf, 0, tx_pkt);
            usb_host_mic_recorder_get_buf(0, buf, tx_pkt);
            if (uac_host_write_spk_cbuf(buf, tx_pkt) != tx_pkt) {
                break;
            }
        }
        /* 再做 USB IN->DAC, 单轮限量, 避免长阻塞把上面的水位耗空 */
        u32 rx_pkt = host_audio.rx_packet_bytes;
        if (rx_pkt > UAC_PACKET_BYTES_MAX) {
            if (!pkt_warn) {
                pkt_warn = 1;
                printf("[USB_HOST_AUDIO] rx_packet_bytes=%u invalid, clamp\n", rx_pkt);
            }
            rx_pkt = UAC_PACKET_BYTES_MAX;
        }
        for (int i = 0; i < RX_DRAIN_PACKETS && host_audio.running; i++) {
            u32 len = uac_host_get_mic_cbuf_len();
            if (len > rx_pkt) {
                len = rx_pkt;
            }
            if (!len || !(len = uac_host_read_mic_cbuf(buf, len))) {
                break;
            }
            usb_host_spk_player_put_buf(0, buf, len);
        }
    }
}

void usb_host_audio_stop(u8 usb_id)
{
    if (usb_id != 0) {
        return;
    }
    spin_lock(&host_audio_wake_lock);
    host_audio.running = 0;
    spin_unlock(&host_audio_wake_lock);
    uac_host_set_mic_hanlder(NULL, NULL);
    uac_host_set_spk_hanlder(NULL, NULL);
    if (host_audio.mic_open) {
        uac_host_close_mic(0);
        host_audio.mic_open = 0;
    }
    if (host_audio.spk_open) {
        uac_host_close_spk(0);
        host_audio.spk_open = 0;
    }
    if (host_audio.pid) {
        os_sem_post(&host_audio.wake);
        thread_kill(&host_audio.pid, KILL_WAIT);
    }
    if (host_audio.recorder) {
        usb_host_mic_recorder_close(host_audio.recorder);
        host_audio.recorder = NULL;
    }
    if (host_audio.player) {
        usb_host_spk_player_close(host_audio.player);
        host_audio.player = NULL;
    }
    set_usb_host_speaker_rx_handler(0, NULL, NULL);
    set_usb_host_mic_recorder_tx_handler(0, NULL, NULL);
    if (host_audio.sem_ready) {
        os_sem_del(&host_audio.wake, OS_DEL_ALWAYS);
        host_audio.sem_ready = 0;
    }
}

int usb_host_audio_start(u8 usb_id)
{
    struct uac_host_pcm_fmt rx, tx;
    struct stream_fmt fmt = {0};
    if (usb_id != 0) {
        return -EINVAL;
    }
    usb_host_audio_stop(0);
    if (uac_host_duplex_format(0, &rx, &tx)) {
        printf("[USB_HOST_AUDIO] duplex requires supported 16-bit mic and speaker formats\n");
        return -EINVAL;
    }
    host_audio.rx_packet_bytes = (rx.sample_rate / 1000) * rx.channels * 2;
    host_audio.tx_packet_bytes = (tx.sample_rate / 1000) * tx.channels * 2;
    if (host_audio.rx_packet_bytes > UAC_PACKET_BYTES_MAX ||
        host_audio.tx_packet_bytes > UAC_PACKET_BYTES_MAX) {
        printf("[USB_HOST_AUDIO] packet size out of range: rx=%u tx=%u\n",
               host_audio.rx_packet_bytes, host_audio.tx_packet_bytes);
        return -EINVAL;
    }
    if (os_sem_create(&host_audio.wake, 0)) {
        return -EINVAL;
    }
    host_audio.sem_ready = 1;
    fmt.bit_wide = DATA_BIT_WIDE_16BIT;
    fmt.sample_rate = rx.sample_rate;
    fmt.channel_mode = rx.channels == 2 ? AUDIO_CH_LR : AUDIO_CH_L;
    host_audio.player = usb_host_spk_player_open(&fmt);
    if (!host_audio.player) {
        printf("[USB_HOST_AUDIO] USB IN->DAC flow missing/invalid; export USB Host duplex test\n");
        goto fail;
    }
    fmt.sample_rate = tx.sample_rate;
    fmt.channel_mode = tx.channels == 2 ? AUDIO_CH_LR : AUDIO_CH_L;
    host_audio.recorder = usb_host_mic_recorder_open(&fmt);
    if (!host_audio.recorder) {
        printf("[USB_HOST_AUDIO] ADC->USB OUT flow missing/invalid (USB_HOST_ADC)\n");
        goto fail;
    }
    uac_host_set_mic_hanlder(usb_host_audio_wakeup, NULL);
    uac_host_set_spk_hanlder(usb_host_audio_wakeup, NULL);
    if (uac_host_open_spk(0, tx.channels, tx.sample_rate, 16)) {
        uac_host_close_spk(0);
        goto fail;
    }
    host_audio.spk_open = 1;
    if (uac_host_open_mic(0, rx.channels, rx.sample_rate, 16)) {
        uac_host_close_mic(0);
        goto fail;
    }
    host_audio.mic_open = 1;
    spin_lock(&host_audio_wake_lock);
    host_audio.running = 1;
    spin_unlock(&host_audio_wake_lock);
    /* 本 SDK 任务优先级是数字越大越高(os_cfg.h: IDLE=0)。
     * 20 恰好是 app_core 的优先级, 同优先级共用一个 ready 链表, 轮转片长
     * 10 tick(100ms), app_core 不阻塞时 worker 最长被压 100ms, 5 包余量
     * 直接耗尽。这里放到 29: 高于 app_core(20)/ui(23)/jlstream(26)/gpu(28),
     * worker 每轮只搬几包 192 字节就 pend, 不会饿到显示和解码。*/
    if (thread_fork("usb_host_audio", 29, 1024, 0, &host_audio.pid,
                    usb_host_audio_worker, NULL)) {
        goto fail;
    }
    printf("[USB_HOST_AUDIO] duplex: USB IN->DAC %u Hz/%u ch; ADC->USB OUT %u Hz/%u ch; 16 bit; pkt rx=%u tx=%u\n",
           rx.sample_rate, rx.channels, tx.sample_rate, tx.channels,
           host_audio.rx_packet_bytes, host_audio.tx_packet_bytes);
    return 0;
fail:
    usb_host_audio_stop(0);
    return -EINVAL;
}
#endif
