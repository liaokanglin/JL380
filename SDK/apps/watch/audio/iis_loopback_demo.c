#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".iis_loopback_demo.data.bss")
#pragma data_seg(".iis_loopback_demo.data")
#pragma const_seg(".iis_loopback_demo.text.const")
#pragma code_seg(".iis_loopback_demo.text")
#endif

#include "app_config.h"
#include "jlstream.h"
#include "audio_config_def.h"
#include "iis_loopback_demo.h"
#include "audio_path_volume.h"
#include "volume_node.h"
#include "gpio.h"
#include "gpio_config.h"
#include "effects/effects_adj.h"
#include "effects/audio_gain_process.h"

/*
 * IIS 物理回环与三路混音测试：
 * Mic/ADC -> IIS1_TX -> 跳线回环 -> IIS0_RX -> MIXER -> DAC。
 * 蓝牙音乐、系统提示音通过 Source/Sink 标签接入同一 MIXER。
 *
 * IIS1 为主机 TX，IIS0 为从机 RX；均使用 CH0、16kHz、双声道、16bit I2S。
 *
 * 参考接线（IIS1 -> IIS0）：
 * MCLK : PA9  -> PG1
 * BCLK : PA10 -> PG2
 * LRCLK: PA11 -> PA8
 * DATA0: PA12 -> PG3
 *
 * 上述引脚仅为本例参考，实际 IO 以可视化工具中
 * ALINK0 / ALINK1 的 IO 配置为准。
 * 在合适位置调用iis_loopback_demo_toggle启用
 */

/* Listening test: add 6 dB to the exported TX gain, with fixed IIS volume.
 * Set the boost to 0 for the original mixing test.
 */
#define IIS_LOOPBACK_TX_GAIN_NAME             "Gain2"
#define IIS_LOOPBACK_TX_GAIN_BOOST_DB         6.0f

#if TCFG_ADC_NODE_ENABLE && TCFG_DAC_NODE_ENABLE && \
    TCFG_IIS_NODE_ENABLE && TCFG_IIS_RX_NODE_ENABLE

struct iis_loopback_player {
    struct jlstream *tx_stream;
    struct jlstream *rx_stream;
    u8 tx_start_called;
    u8 rx_start_called;
};

static struct iis_loopback_player *g_iis_loopback;

static int iis_loopback_apply_tx_gain(void)
{
    gain_param_tool_set cfg = {0};
    int ret = jlstream_read_form_data(0, IIS_LOOPBACK_TX_GAIN_NAME, 0, &cfg);
    if (ret != sizeof(cfg)) {
        printf("[IIS-GAIN-TEST] config read failed: %d\n", ret);
        return -EFAULT;
    }
    int base_db = (int)cfg.parm.gain;
    cfg.parm.gain += IIS_LOOPBACK_TX_GAIN_BOOST_DB;
    if (cfg.parm.gain > 90.3f) {
        return -EINVAL;
    }
    cfg.is_bypass = 0;
    ret = jlstream_set_node_param(NODE_UUID_GAIN, IIS_LOOPBACK_TX_GAIN_NAME,
                                  &cfg, sizeof(cfg));
    printf("[IIS-GAIN-TEST] %s base=%ddB, boost=%ddB, applied=%ddB, node_ret=%d\n",
           IIS_LOOPBACK_TX_GAIN_NAME, base_db, (int)IIS_LOOPBACK_TX_GAIN_BOOST_DB,
           (int)cfg.parm.gain, ret);
    return ret == 1 ? 0 : (ret < 0 ? ret : -EFAULT);
}

static void iis_loopback_callback(void *priv, int event)
{
    if (event == STREAM_EVENT_START) {
        printf("[IIS-LOOP] %s started\n", (const char *)priv);
    }
}

static void iis_loopback_release(struct iis_loopback_player *player, u16 fade_ms)
{
    /* Keep the master's clocks alive until the slave RX has stopped. */
    if (player->rx_stream) {
        if (player->rx_start_called) {
            jlstream_stop(player->rx_stream, fade_ms);
        }
        jlstream_release(player->rx_stream);
    }
    if (player->tx_stream) {
        if (player->tx_start_called) {
            jlstream_stop(player->tx_stream, 0);
        }
        jlstream_release(player->tx_stream);
    }
    free(player);
    jlstream_event_notify(STREAM_EVENT_CLOSE_PLAYER, (int)"iis_loopback");
}

int iis_loopback_demo_open(void)
{
    int err;
    struct iis_loopback_player *player;

    if (g_iis_loopback) {
        return 0;
    }
    player = zalloc(sizeof(*player));
    if (!player) {
        return -ENOMEM;
    }

    u16 uuid = jlstream_event_notify(STREAM_EVENT_GET_PIPELINE_UUID,
                                     (int)"iis_loopback");
    if (!uuid) {
        free(player);
        return -EFAULT;
    }


    /* The PA9/PA10/PA11/PA12 TX pins are in the 3.3 V domain.
     * Match PG1/PG2/PG3 RX levels for the on-board physical loopback.
     */
    /* err = gpio_hw_set_ddr(PORTG, PORT_PIN_1 | PORT_PIN_2 | PORT_PIN_3, 0); */

    /* Two independent source nodes in the same exported pipeline. */
    player->tx_stream = jlstream_pipeline_parse(uuid, NODE_UUID_ADC);
    if (!player->tx_stream) {
        printf("[IIS-LOOP] parse ADC -> IIS1_TX failed, uuid=%04x\n", uuid);
        err = -EFAULT;
        goto fail;
    }
    player->rx_stream = jlstream_pipeline_parse(uuid, NODE_UUID_IIS0_RX);
    if (!player->rx_stream) {
        printf("[IIS-LOOP] parse IIS0_RX -> DAC failed, uuid=%04x\n", uuid);
        err = -EFAULT;
        goto fail;
    }

    jlstream_set_scene(player->tx_stream, STREAM_SCENE_IIS);
    jlstream_set_scene(player->rx_stream, STREAM_SCENE_IIS);
    jlstream_set_callback(player->tx_stream, (void *)"ADC -> IIS1_TX",
                          iis_loopback_callback);
    jlstream_set_callback(player->rx_stream, (void *)"IIS0_RX -> DAC",
                          iis_loopback_callback);
    jlstream_node_ioctl(player->tx_stream, NODE_UUID_SOURCE,
                        NODE_IOC_SET_PRIV_FMT, AUDIO_ADC_IRQ_POINTS);
    jlstream_node_ioctl(player->rx_stream, NODE_UUID_SOURCE,
                        NODE_IOC_SET_PRIV_FMT, AUDIO_IIS_IRQ_POINTS);

    /* Same prefill setup as adda_loop_player, for a flow without PLAY_SYNC. */
    jlstream_node_ioctl(player->tx_stream, NODE_UUID_IIS1_TX,
                        NODE_IOC_SET_PRIV_FMT, 1);
    jlstream_node_ioctl(player->rx_stream, NODE_UUID_DAC,
                        NODE_IOC_SET_PRIV_FMT, 1);

    /* IIS0 is a slave: start IIS1 first so LRCLK capture has a clock source. */
    player->tx_start_called = 1;
    printf("[IIS-LOOP] TX start enter\n");
    err = jlstream_start(player->tx_stream);
    printf("[IIS-LOOP] TX start return: %d\n", err);
    if (err) {
        printf("[IIS-LOOP] TX start failed: %d\n", err);
        goto fail;
    }
    err = iis_loopback_apply_tx_gain();
    if (err) {
        printf("[IIS-LOOP] TX gain setup failed: %d\n", err);
        goto fail;
    }
    player->rx_start_called = 1;
    printf("[IIS-LOOP] RX start enter\n");
    err = jlstream_start(player->rx_stream);
    printf("[IIS-LOOP] RX start return: %d\n", err);
    if (err) {
        printf("[IIS-LOOP] RX start failed: %d\n", err);
        goto fail;
    }

    /* Apply the exported IIS level after its volume node has started. */
    struct volume_cfg volume_cfg = {0};
    err = volume_ioc_get_cfg(AUDIO_PATH_VOLUME_IIS, &volume_cfg);
    if (!err) {
        u16 start_volume = volume_cfg.cfg_level_max < IIS_LOOPBACK_START_VOLUME ?
                           volume_cfg.cfg_level_max : IIS_LOOPBACK_START_VOLUME;
        err = set_iis_volume(start_volume);
        printf("[IIS-GAIN-TEST] fixed IIS volume=%u/%u\n",
               start_volume, volume_cfg.cfg_level_max);
    }
    if (err) {
        printf("[IIS-LOOP] RX volume setup failed: %d\n", err);
    }

    g_iis_loopback = player;
    printf("[IIS-LOOP] open ok, uuid=%04x, TX=IIS1/ch0, RX=IIS0/ch0\n", uuid);
    return 0;

fail:
    /* start() may have partially opened nodes before reporting failure. */
    iis_loopback_release(player, 0);
    return err;
}

void iis_loopback_demo_close(void)
{
    struct iis_loopback_player *player = g_iis_loopback;

    if (!player) {
        return;
    }
    g_iis_loopback = NULL;
    iis_loopback_release(player, 50);
    printf("[IIS-LOOP] closed\n");
}

bool iis_loopback_demo_is_running(void)
{
    return g_iis_loopback != NULL;
}

#else

int iis_loopback_demo_open(void)
{
    printf("[IIS-LOOP] export the ADC/DAC/IIS TX/RX nodes before testing\n");
    return -EINVAL;
}

void iis_loopback_demo_close(void)
{
}

bool iis_loopback_demo_is_running(void)
{
    return false;
}

#endif

static void iis_loopback_open_task(int arg)
{
    int err = iis_loopback_demo_open();
    if (err) {
        printf("[IIS-LOOP] open failed: %d\n", err);
    }
}

static void iis_loopback_close_task(int arg)
{
    iis_loopback_demo_close();
}

static void iis_loopback_toggle_task(int arg)
{
    if (iis_loopback_demo_is_running()) {
        iis_loopback_demo_close();
    } else {
        iis_loopback_open_task(arg);
    }
}

int iis_loopback_demo_start(void)
{
    int msg[2] = { (int)iis_loopback_open_task, 0 };
    return os_taskq_post_type("app_core", Q_CALLBACK, 2, msg);
}

int iis_loopback_demo_stop(void)
{
    int msg[2] = { (int)iis_loopback_close_task, 0 };
    return os_taskq_post_type("app_core", Q_CALLBACK, 2, msg);
}

int iis_loopback_demo_toggle(void)
{
    int msg[2] = { (int)iis_loopback_toggle_task, 0 };
    return os_taskq_post_type("app_core", Q_CALLBACK, 2, msg);
}
