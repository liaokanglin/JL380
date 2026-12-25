#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".usb_host_mic_recorder.data.bss")
#pragma data_seg(".usb_host_mic_recorder.data")
#pragma const_seg(".usb_host_mic_recorder.text.const")
#pragma code_seg(".usb_host_mic_recorder.text")
#endif
#include "usb_host_mic_recorder.h"
#include "audio_config_def.h"
#include "volume_node.h"
#include "audio_cvp.h"
/* #include "pc_spk_player.h" */
#include "usb_host_spk_player.h"
#include "app_config.h"


#if (TCFG_HOST_AUDIO_ENABLE)

#define LOG_TAG             "[USB_HOST_MIC]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
/* #define LOG_DUMP_ENABLE */
#define LOG_CLI_ENABLE
#include "debug.h"

static struct list_head head = LIST_HEAD_INIT(head);

static u8 usb_host_pcm_mic_recorder_check = 0;

void usb_host_pcm_mic_recorder_dump(struct usb_host_mic_recorder *recorder, int force_dump)
{
    if (recorder && recorder->stream) {
        jlstream_node_ioctl(recorder->stream, NODE_UUID_SOURCE, NODE_IOC_FORCE_DUMP_PACKET, force_dump);
    }
}

static void usb_host_mic_recorder_callback(void *private_data, int event)
{
    struct usb_host_mic_recorder *recorder = (struct usb_host_mic_recorder *)private_data;
    struct usb_host_mic_recorder *p, *n;
    u8 find = 0;

    switch (event) {
    case STREAM_EVENT_START:
        list_for_each_entry_safe(p, n, &head, entry) {
            if (p == recorder) {
                find = 1;
                break;
            }
        }
        if (!find) {
            break;
        }
        /* Keep the volume configured in the flow; there is no PC volume event. */
#if TCFG_AUDIO_CVP_OUTPUT_WAY_IIS_ENABLE && TCFG_IIS_NODE_ENABLE
        /*打开usb_host mic，没有开skp，忽略外部参考数据*/
        if (!usb_host_spk_player_runing() || usb_host_spk_player_mute_status()) {
            log_info("CVP_OUTWAY_REF_IGNORE");
            audio_cvp_ioctl(CVP_OUTWAY_REF_IGNORE, 1, NULL);
        }
#endif
        break;
    }
}

struct usb_host_mic_recorder *usb_host_mic_recorder_open(struct stream_fmt *fmt)
{
    u8 listed = 0;

    u16 uuid = jlstream_event_notify(STREAM_EVENT_GET_PIPELINE_UUID, (int)"usb_host_mic");
    if (uuid == 0) {
        return NULL;
    }

    struct usb_host_mic_recorder *recorder = zalloc(sizeof(*recorder));
    if (!recorder) {
        jlstream_event_notify(STREAM_EVENT_CLOSE_RECODER, (int)"usb_host_mic");
        return NULL;
    }

    recorder->stream = jlstream_pipeline_parse_by_node_name(uuid, "USB_HOST_ADC");

    if (!recorder->stream) {
        goto __exit0;
    }

    jlstream_node_ioctl(recorder->stream, NODE_UUID_USB_HOST_MIC, NODE_IOC_SET_FMT, (int)fmt);

    //设置ADC的中断点数
    int err = jlstream_node_ioctl(recorder->stream, NODE_UUID_SOURCE, NODE_IOC_SET_PRIV_FMT, AUDIO_ADC_IRQ_POINTS_MUSIC_MODE);
    if (err) {
        goto __exit1;
    }

    /* Raw ADC metrics path: no CVP or DAC-reference configuration. */

    jlstream_set_callback(recorder->stream, recorder, usb_host_mic_recorder_callback);
    jlstream_set_scene(recorder->stream, STREAM_SCENE_PC_MIC);

    list_add_tail(&recorder->entry, &head);
    listed = 1;

    jlstream_add_thread(recorder->stream, NULL);

    err = jlstream_start(recorder->stream);
    if (err) {
        goto __exit1;
    }

    usb_host_pcm_mic_recorder_dump(recorder, usb_host_pcm_mic_recorder_check);

    return recorder;

__exit1:
    jlstream_stop(recorder->stream, 0);
    if (listed) {
        list_del(&recorder->entry);
    }
    jlstream_release(recorder->stream);
__exit0:
    set_usb_host_mic_recorder_tx_handler(0, NULL, NULL);
    jlstream_event_notify(STREAM_EVENT_CLOSE_RECODER, (int)"usb_host_mic");
    free(recorder);

    return NULL;
}

static void *usb_host_tx_priv[USB_MAX_HW_NUM];
static int (*usb_host_tx_handler[USB_MAX_HW_NUM])(void *, void *, int);

void set_usb_host_mic_recorder_tx_handler(const usb_dev usb_id, void *priv, int (*tx_handler)(void *, void *, int))
{
    if (usb_id >= USB_MAX_HW_NUM) {
        return;
    }
    usb_host_tx_priv[usb_id] = priv;
    usb_host_tx_handler[usb_id] = tx_handler;
}

int usb_host_mic_recorder_get_buf(const usb_dev usb_id, void *buf, u32 len)
{
    memset(buf, 0, len);
    if (usb_id >= USB_MAX_HW_NUM) {
        return 0;
    }
    if (usb_host_tx_handler[usb_id]) {
        return usb_host_tx_handler[usb_id](usb_host_tx_priv[usb_id], buf, len);
    }
    memset(buf, 0, len);
    return 0;
}

void usb_host_mic_recorder_close(struct usb_host_mic_recorder *recorder)
{
    if (!recorder) {
        return;
    }

    list_del(&recorder->entry);

    if (recorder->stream) {
        jlstream_stop(recorder->stream, 0);
        jlstream_release(recorder->stream);
    }

    free(recorder);

    jlstream_event_notify(STREAM_EVENT_CLOSE_RECODER, (int)"usb_host_mic");
}

bool usb_host_mic_recorder_runing(void)
{
    if (list_empty(&head)) {
        return FALSE;
    }

    return 1;
}

#endif

