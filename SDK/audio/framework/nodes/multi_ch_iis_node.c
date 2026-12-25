#include "jlstream.h"
#include "media/audio_base.h"
#include "sync/audio_syncts.h"
#include "circular_buf.h"
#include "audio_splicing.h"
#include "media/audio_iis.h"
#include "app_config.h"
#include "gpio.h"
#include "audio_cvp.h"
#include "media/audio_general.h"
#include "reference_time.h"
#include "audio_config_def.h"
#include "effects/effects_adj.h"
#include "effects/audio_fade.h"
#include "effects/convert_data.h"
#include "common/audio_general_config.h"

#if TCFG_MULTI_CH_IIS_NODE_ENABLE

#define IIS_LOG_ENABLE          1
#if IIS_LOG_ENABLE
#define LOG_TAG_CONST    ALINK
#define LOG_TAG     "[MIIS]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DUMP_ENABLE
#define LOG_DEBUG_ENABLE
#include "debug.h"
#else
#define log_info(fmt, ...)
#define log_error(fmt, ...)
#define log_debug(fmt, ...)
#endif

#define MODULE_IDX_SEL ((hdl_node(hdl)->uuid == NODE_UUID_MULTI_CH_IIS0_TX) ? 0 : 1)
extern const int config_media_tws_en;
extern const float const_out_dev_pns_time_ms;

#define HW_CH_INIT  1
#define HW_CH_START 2
#define HW_CH_STOP  3
#define HW_CH_PAUSE 4

#ifndef IIS_USE_DOUBLE_BUF_MODE_EN
#define IIS_USE_DOUBLE_BUF_MODE_EN 0
#endif


#define MASTER_IIS_DEBUG 0


struct iis_ch_hdl {
    struct stream_frame *frame;
    struct audio_iis_channel iis_ch;
    enum stream_scene scene;
    u8 ch_status;
    u8 syncts_enabled;
    u8 timestamp_ok;
    u8 reference_network;
    u8 time_out_ts_not_align;//超时的时间戳是否需要丢弃
    u8 force_write_slience_data_en;
    u8 force_write_slience_data;
    int value;
    float fade_value;
};

struct iis_node_hdl {
    char name[16];
    u8 in_bit_width;
    u8 module_idx;
    u8 params_init;
    u8 master_ch_idx;
    u8 in_ch_num;
    u8 hw_ch_num;
    u8 hw_ch_cnt;
    int sample_rate;
    struct audio_iis_channel_attr attr;
    struct iis_ch_hdl iis[4];
    struct convert_data *cvhdl[4];
    struct convert_data_out *cvout[4];

};
struct miis_gloabl_hdl {
    struct list_head head;
};
static OS_MUTEX hw_mutex[2];
static int miis_global_hdl_init()
{
    os_mutex_create(&hw_mutex[0]);
    os_mutex_create(&hw_mutex[1]);
    return 0;
}
platform_initcall(miis_global_hdl_init);



struct iis_write_cb_t {
    u8 is_after_write_over; //是否在写iis后拿数据，0：写iis前拿数据，1：写iis后拿数据
    u8 scene;
    const char *name;
    struct list_head entry;
    void (*write_callback)(void *priv, void *buf, int len);
};

struct iis_gloabl_hdl_t {
    u8 init;
    struct list_head head;
};

static struct iis_gloabl_hdl_t iis_gloabl_hdl;

static void iis_adapter_fade_in(struct iis_node_hdl *hdl, void *buf, int len, u8 ch_idx)
{
    struct iis_ch_hdl *iis = &hdl->iis[ch_idx];
    u32 out_bit_width = config_out_dev_data_convert_enable ? audio_general_out_dev_bit_width() : hdl->in_bit_width;
    if (iis->iis_ch.fade_out) {
        if (iis->value < 16384) {
            int fade_ms = 100;//ms
            int fade_step = 16384 / (fade_ms * hdl->sample_rate / 1000);
            if (fade_step < 1) {
                fade_step = 1;
            }
            if (!out_bit_width) {
                iis->value = jlstream_fade_in(iis->value, fade_step, buf, len, hdl->hw_ch_num);
            } else {
                iis->value = jlstream_fade_in_32bit(iis->value, fade_step, buf, len, hdl->hw_ch_num);
            }
        } else {
            iis->iis_ch.fade_out = 0;
        }
    }

}

static int iis_adpater_detect_multi_timestamp(struct iis_node_hdl *hdl, struct stream_frame *frame, u8 ch_idx)
{
    struct iis_ch_hdl *iis = &hdl->iis[ch_idx];
    int diff = 0;
    int diff2 = 0;
    u32 current_time = 0;

    if (frame->flags & FRAME_FLAG_SYS_TIMESTAMP_ENABLE) {
        // sys timestamp
        return 0;
    }

    if (!(frame->flags & FRAME_FLAG_TIMESTAMP_ENABLE) || iis->force_write_slience_data_en) {
        if (!iis->force_write_slience_data) { //无播放同步时，强制填一段静音包
            iis->force_write_slience_data = 1;
            int slience_time_us = (hdl->attr.protect_time ? hdl->attr.protect_time : 8) * 1000;
            int slience_frames = (u64)slience_time_us * hdl->sample_rate / 1000000;
            int filled_frames[4] = {0};
            struct multi_ch ch = {0};
            for (int i = 0; i < 4; i++) {
                if (hdl->attr.ch_idx & BIT(i)) {
                    ch.ch[i] = &hdl->iis[i].iis_ch;
                }
            }
            if (slience_frames) {
                audio_iis_multi_channel_fill_slience_frames(&ch, slience_frames, filled_frames);
            }
        }
        iis->syncts_enabled = 1;
        return 0;
    }

    if (iis->syncts_enabled) {
        audio_iis_syncts_trigger_with_timestamp(&iis->iis_ch, frame->timestamp);
        return 0;
    }

    u32 local_network = 0;
    u32 reference_time = 0;
    u8 net_addr[6];
    u8 network = audio_reference_clock_network(net_addr);
#if MASTER_IIS_DEBUG
    printf("-------------iis network %s, %d, %d\n", hdl->name, network, iis->reference_network);
#endif
    if (network != ((u8) - 1)) {
        reference_time = audio_reference_clock_time();
        if (reference_time == (u32) - 1) {
            goto syncts_start;
        }
        if (network == 2) {
            current_time = reference_time * TIMESTAMP_US_DENOMINATOR + PCM_SAMPLE_TO_TIMESTAMP(audio_iis_data_len(&iis->iis_ch), hdl->sample_rate);
        } else {
            current_time = reference_time * 625 * TIMESTAMP_US_DENOMINATOR + PCM_SAMPLE_TO_TIMESTAMP(audio_iis_data_len(&iis->iis_ch), hdl->sample_rate);
        }
#if MASTER_IIS_DEBUG
        putchar('@');
#endif
    }
    if (iis->reference_network == AUDIO_NETWORK_LOCAL || (iis->reference_network == 0xff)) {
        current_time = audio_jiffies_usec() * TIMESTAMP_US_DENOMINATOR + PCM_SAMPLE_TO_TIMESTAMP(audio_iis_data_len(&iis->iis_ch), hdl->sample_rate);
        local_network = 1;
    }

    diff = frame->timestamp - current_time;
    diff /= TIMESTAMP_US_DENOMINATOR;
    if ((diff < 0) || (diff > 5000000)) {//参考时间出错，有可能导致diff > 5s,直接丢掉
        /* if (__builtin_abs(diff) <= 1000) { */
        /* goto syncts_start; */
        /* } */
        if (iis->time_out_ts_not_align) { //不做对齐
            if (local_network && !config_media_tws_en) {//本地网络时钟，不需要时间戳对齐
                iis->syncts_enabled = 1;
                audio_iis_syncts_trigger_with_timestamp(&iis->iis_ch, frame->timestamp);
                return 0;
            }
        }

        log_debug("F");
        return 2;
    }

    if (diff > 1000000) {
        printf("%s iis node timestamp error : %u, %u, %u, diff : %d\n", hdl->name, frame->timestamp, current_time, reference_time, diff);
    }
    int slience_frames = (u64)diff * hdl->sample_rate / 1000000;

    u32 out_bit_width = config_out_dev_data_convert_enable ? audio_general_out_dev_bit_width() : hdl->in_bit_width;
    u32 dma_len = audio_iis_fix_dma_len(hdl->module_idx, TCFG_AUDIO_ALINK_BUFFER_TIME_MS(hdl->module_idx), AUDIO_IIS_IRQ_POINTS, out_bit_width, hdl->hw_ch_num, hdl->sample_rate, hdl->master_ch_idx);
    int point_offset = out_bit_width ? 2 : 1;
    int max_frames = (dma_len >> point_offset) / hdl->hw_ch_num - 4;
    if (slience_frames > max_frames) {
        slience_frames = max_frames;
    }

    int filled_frames[4] = {0};
    struct multi_ch ch = {0};
    for (int i = 0; i < 4; i++) {
        if (hdl->attr.ch_idx & BIT(i)) {
            ch.ch[i] = &hdl->iis[i].iis_ch;
        }
    }
    if (slience_frames) {
        audio_iis_multi_channel_fill_slience_frames(&ch, slience_frames, filled_frames);
    }
    int ret = 0;
    for (int i = 0; i < 4; i++) {
        if (hdl->attr.ch_idx & BIT(i)) {
            log_debug("fill:iis ch[%d] filled_frames %d, slience_frames %d\n", i, filled_frames[i], slience_frames);
            if (filled_frames[i] < slience_frames) {
                ret = 1;
                continue;
            }
        }
    }
    if (ret) {
        return 1;
    }

syncts_start:

    printf("< %s, %u %u %d>-\n", hdl->name, frame->timestamp, current_time, diff);
    for (int i = 0; i < 4; i++) {
        hdl->iis[i].syncts_enabled = 1;
    }
    audio_iis_syncts_trigger_with_timestamp(&iis->iis_ch, frame->timestamp);

    return 0;
}

void muliti_ch_iis_node_write_callback_add(const char *name, u8 is_after_write_over, u8 scene, void (*cb)(void *, void *, int))
{
    if (!iis_gloabl_hdl.init) {
        iis_gloabl_hdl.init = 1;
        INIT_LIST_HEAD(&iis_gloabl_hdl.head);
    }
    struct iis_write_cb_t *bulk = zalloc(sizeof(struct iis_write_cb_t));
    bulk->name = name;
    bulk->write_callback = cb;
    bulk->scene = scene;
    bulk->is_after_write_over = is_after_write_over;
    list_add(&bulk->entry, &iis_gloabl_hdl.head);
}

void muliti_ch_iis_node_write_callback_del(const char *name)
{
    struct iis_write_cb_t *bulk;
    struct iis_write_cb_t *temp;
    list_for_each_entry_safe(bulk, temp, &iis_gloabl_hdl.head, entry) {
        if (!strcmp(bulk->name, name)) {
            list_del(&bulk->entry);
            free(bulk);
        }
    }
}




static void muliti_ch_iis_node_write_callback_deal(u8 is_after_write_over, struct iis_ch_hdl *iis, void *priv, void *data, int len)
{
    struct iis_write_cb_t *bulk;
    struct iis_write_cb_t *temp;
    if (iis_gloabl_hdl.init) {
        list_for_each_entry_safe(bulk, temp, &iis_gloabl_hdl.head, entry) {
            if (bulk->write_callback) {
                if (is_after_write_over) {
                    /*获取写iis后的数据时，里面是包含4个通道的数据*/
                    for (int i = 0; i < 4; i++) {
                        if ((bulk->scene == iis[i].scene) || (bulk->scene == 0XFF)) {
                            bulk->write_callback((void *)i, data, len);
                            break;
                        }
                    }

                } else {
                    /*获取写iis后的数据时，里面是包含4个通道的数据*/
                    if ((bulk->scene == iis->scene) || (bulk->scene == 0XFF)) {
                        if (is_after_write_over == bulk->is_after_write_over) {
                            bulk->write_callback(priv, data, len);
                        }
                    }
                }
            }
        }
    }
}


static int iis_detect_multi_timestamp(struct iis_node_hdl *hdl, struct stream_frame *frame)
{
    if (!frame) {
        return 1;
    }
    struct iis_ch_hdl *iis = &hdl->iis[hdl->master_ch_idx];
    int point_offset = hdl->in_bit_width ? 2 : 1;
    int err = iis_adpater_detect_multi_timestamp(hdl, frame, hdl->master_ch_idx);
    if (err == 1) { //需要继续填充数据至时间戳
        for (int i = 0; i < 4; i++) {
            hdl->iis[i].timestamp_ok = 0;
        }
        return 0;
    }

    if (err == 2) { //需要直接丢弃改帧数据
        audio_iis_force_use_syncts_frames(&iis->iis_ch, (frame->len >> point_offset) / hdl->in_ch_num, frame->timestamp);
        for (int i = 0 ; i < 4; i++) {
            if (hdl->iis[i].frame) {
                jlstream_free_frame(hdl->iis[i].frame);
                hdl->iis[i].frame = NULL;
                hdl->iis[i].timestamp_ok = 0;
            }
        }
        return 2;
    }
    for (int i = 0 ; i < 4; i++) { //check
        hdl->iis[i].timestamp_ok = 1;
#if !IIS_USE_DOUBLE_BUF_MODE_EN//MASTER_IIS_DEBUG
        if (hdl->attr.ch_idx & BIT(i)) {
            if (audio_iis_get_buffered_frames(hdl->iis[i].iis_ch.iis, i) < 10) {
                if (hdl->module_idx) {
                    putchar('S');
                } else {
                    putchar('s');
                }
                putchar('A' + i);
                log_debug("module[%d] iis[%d] will empty\n", hdl->module_idx, i);
            }
        }
#endif
    }

    return 1;
}

static int iis_multi_write(struct iis_node_hdl *hdl)
{
    u32 *data = zalloc(sizeof(int) * 4);
    int *remain = zalloc(sizeof(int) * 4);
    int *wlen = zalloc(sizeof(int) * 4);

    struct multi_ch mch = {0};
    for (int i = 0; i < 4; i++) {
        if (hdl->attr.ch_idx & BIT(i)) {
            mch.ch[i] = &hdl->iis[i].iis_ch;
            if (hdl->iis[i].frame) {
                if ((config_out_dev_data_convert_enable || config_out_dev_channel_convert_enable) && hdl->cvout[i]) {
                    data[i] = (u32)((u32)hdl->cvout[i]->buf + hdl->cvout[i]->offset);
                    remain[i] = hdl->cvout[i]->len - hdl->cvout[i]->offset;
                } else {
                    data[i] = (u32)(hdl->iis[i].frame->data + hdl->iis[i].frame->offset);
                    remain[i] = hdl->iis[i].frame->len - hdl->iis[i].frame->offset;
                }
                if (hdl->iis[i].frame->offset == 0) {
                    iis_adapter_fade_in(hdl, (void *)data[i], remain[i], i);
                }
            }
        }
    }
    audio_iis_multi_channel_write(&mch, (int *)data, remain, wlen);

    /*写iis后拿数据*/
    muliti_ch_iis_node_write_callback_deal(1, hdl->iis, NULL, data, (int)wlen);

    u8 num = 0;
    for (int i = 0; i < 4; i++) {
        if (hdl->iis[i].frame) {
            if ((config_out_dev_data_convert_enable || config_out_dev_channel_convert_enable) && hdl->cvout[i]) {
                hdl->cvout[i]->offset += wlen[i];
                hdl->iis[i].frame->offset += audio_convert_data_offset(hdl->cvhdl[i], wlen[i]);
            } else {
                hdl->iis[i].frame->offset += wlen[i];
            }
            if (wlen[i] < remain[i]) {
                num++;
            }
        }
    }
    free(data);
    free(remain);
    free(wlen);
    if (num == hdl->hw_ch_cnt) { //未消耗完
        return 0;
    }

    return 1;
}
static int iis_free(struct iis_node_hdl *hdl, struct stream_frame *frame, u8 ch_idx)
{
    struct iis_ch_hdl *iis = &hdl->iis[ch_idx];
    if (frame->offset == frame->len) {
        jlstream_free_frame(frame);
        iis->frame = NULL;
    }
    return 0;
}

static int iis_ioc_get_delay(struct iis_node_hdl *hdl, struct audio_iis_channel *ch);
__NODE_CACHE_CODE(iis)
static int iis_iport_write(struct stream_iport *iport, struct stream_note *note)
{
    struct iis_node_hdl *hdl = (struct iis_node_hdl *)iport->node->private_data;
    struct iis_ch_hdl *iis = &hdl->iis[iport->id];

    int ret = 0;
    if (!iis->frame) {
        iis->frame = jlstream_pull_frame(iport, NULL);
        if (!iis->frame) {
            return 0;
        }
        iis->frame->offset = 0;
        int port_id = iport->id;
        /*写iis前拿数据: 转换开启时在下面用转换后的数据回调，避免同一帧重复回调*/
        if (config_audio_iis_node_fade_out_en) {
            if (note->state & NODE_STA_DEC_PAUSE) {
                int fade_out_en = jlstream_event_notify(STREAM_EVENT_GET_FADE_OUT_STATE, iis->scene);
                if (fade_out_en) {
                    //iis节点对末尾一帧数据做一次淡出处理，避免某些音效处理带有缓存效果，无法淡出到0的情况
                    int per_ch_npoints = iis->frame->len / (hdl_node(hdl)->iport->prev->fmt.bit_wide ? 4 : 2) / AUDIO_CH_NUM(hdl_node(hdl)->iport->prev->fmt.channel_mode);
                    float step = 1.0f / per_ch_npoints;
                    iis->fade_value = audio_fade_out((void *)iis->frame->data, step, iis->fade_value, AUDIO_CH_NUM(hdl_node(hdl)->iport->prev->fmt.channel_mode), per_ch_npoints, hdl_node(hdl)->iport->prev->fmt.bit_wide);
                    if (config_out_dev_fade_out_enable & BIT(0)) {
                        os_mutex_pend(&hw_mutex[hdl->module_idx], 0);
                        audio_miis_out_limiter_fade_out(1, hdl->module_idx, hdl->attr.ch_idx);
                        os_mutex_post(&hw_mutex[hdl->module_idx]);
                    }
                }
            }
        }
        if ((config_out_dev_data_convert_enable || config_out_dev_channel_convert_enable)) {
            if (hdl->cvhdl[iport->id]) {
                hdl->cvout[iport->id] = audio_convert_data_run(hdl->cvhdl[iport->id], iis->frame->data, iis->frame->len);
            }
            if (hdl->cvout[iport->id]) {
                muliti_ch_iis_node_write_callback_deal(0, iis, (void *)(port_id), hdl->cvout[iport->id]->buf, hdl->cvout[iport->id]->len);
            } else {
                muliti_ch_iis_node_write_callback_deal(0, iis, (void *)(port_id), iis->frame->data, iis->frame->len);
            }
        } else {
            muliti_ch_iis_node_write_callback_deal(0, iis, (void *)(port_id), iis->frame->data, iis->frame->len);
        }
    }
    for (int i = 0; i < 4; i++) {
        if (hdl->attr.ch_idx & BIT(i)) {
            if (!hdl->iis[i].frame) {
                ret++;
            }
        }
    }

    if (ret) { //未全部拿到数据
        return 0;
    }
    //将同步时间戳的检测行为和iis写行为分开，避免多通道写的中间接入较多延时，引起通道之间的相位差
    os_mutex_pend(&hw_mutex[hdl->module_idx], 0);
    ret = iis_detect_multi_timestamp(hdl, hdl->iis[hdl->master_ch_idx].frame);
    if (ret == 2) {//有超时释放德帧，重新取数据
        os_mutex_post(&hw_mutex[hdl->module_idx]);
        return 1;
    } else if (ret == 0) {
        os_mutex_post(&hw_mutex[hdl->module_idx]);
        return 1;
    }

    //多通道写数
    ret = iis_multi_write(hdl);


    for (int i = 0; i < 4; i++) {
        if (hdl->iis[i].frame) {
            iis_free(hdl, hdl->iis[i].frame, i);
            /* printf("aft:ch[%d] delay:%d\n", i, (int)iis_ioc_get_delay(hdl, &hdl->iis[i].iis_ch)); */
        }
    }
    os_mutex_post(&hw_mutex[hdl->module_idx]);
    if (!ret) { //写不进去了
        note->state |= NODE_STA_OUTPUT_BLOCKED;
        return 0;
    }
    note->state &= ~NODE_STA_OUTPUT_BLOCKED;

    return 1;
}

static u8 scene_cfg_index_get(u8 scene)
{
    //按可视化工具中的配置项顺序排列
    switch (scene) {
    case STREAM_SCENE_A2DP:
        return 1;
    case STREAM_SCENE_LINEIN:
        return 2;
    case STREAM_SCENE_MUSIC:
        return 3;
    case STREAM_SCENE_FM:
        return 4;
    case STREAM_SCENE_SPDIF:
        return 5;
    default:
        return 0;
    }
}


static int iis_ioc_get_delay(struct iis_node_hdl *hdl, struct audio_iis_channel *ch);
__NODE_CACHE_CODE(iis)
static void iis_handle_frame(struct stream_iport *iport, struct stream_note *note)
{
    struct iis_node_hdl *hdl = (struct iis_node_hdl *)iport->node->private_data;
    struct stream_node *node = iport->node;
    struct stream_iport *_iport = iport;
    struct iis_ch_hdl *iis = &hdl->iis[iport->id];

    os_mutex_pend(&hw_mutex[hdl->module_idx], 0);
    if (iis->ch_status == HW_CH_INIT) {
        struct multi_ch mch = {0};
        for (int i = 0; i < 4; i++) {
            if (hdl->attr.ch_idx & BIT(i)) {
                mch.ch[i] = &hdl->iis[i].iis_ch;
            }
        }
        audio_iis_multi_channel_start(&mch);

        for (int i = 0 ; i < 4; i++) {
            if (hdl->attr.ch_idx & BIT(i)) {
                iis = &hdl->iis[i];
                iis->ch_status = HW_CH_START;
                if (!audio_iis_ch_alive(iis_hdl[hdl->module_idx], i)) {
                    hdl->params_init = 0;
                    log_error("iis mode_index %d, cur ch %d is not init\n", hdl->module_idx, i);
                    continue;
                }
            }
        }
    }
    os_mutex_post(&hw_mutex[hdl->module_idx]);


    int ret = 0;
    /*
     * 遍历iport
     */
    _iport = iport;

    do {
        ret = 0;
        do {
            ret += iis_iport_write(_iport, note);
            _iport = _iport->sibling;
            if (!_iport) {
                _iport = hdl_node(hdl)->iport;
            }
        } while (_iport != iport);
    } while (ret);


}

static int iis_ioc_get_delay(struct iis_node_hdl *hdl, struct audio_iis_channel *ch)
{
    int len = audio_iis_data_len(ch);
    if (len == 0) {
        return 0;
    }
    int rate = audio_iis_get_sample_rate(iis_hdl[hdl->module_idx]);
    ASSERT(rate != 0);

    return (len * 10000) / rate;
}

static int iis_ioc_negotiate(struct stream_iport *iport, int nego_state)
{
    int ret = NEGO_STA_ACCPTED;
    struct stream_fmt *in_fmt = &iport->prev->fmt;
    struct iis_node_hdl *hdl = (struct iis_node_hdl *)iport->node->private_data;
    struct iis_ch_hdl *iis = &hdl->iis[iport->id];
    u32 sample_rate = 0;

    struct audio_general_params *params = audio_general_get_param();
    if (!config_out_dev_data_convert_enable) {
        int bit_width = MODULE_IDX_SEL ? ALINK1_BIT_WIDTH : ALINK0_BIT_WIDTH;
        u8 tar_bit_width;
        if (bit_width < 0) {
            tar_bit_width = audio_general_out_dev_bit_width();
        } else {
            tar_bit_width = bit_width;
        }

        if (tar_bit_width) {
            if (in_fmt->bit_wide != DATA_BIT_WIDE_24BIT) {
                in_fmt->bit_wide = DATA_BIT_WIDE_24BIT;
                ret = NEGO_STA_CONTINUE;
            }
        } else {
            if (in_fmt->bit_wide != DATA_BIT_WIDE_16BIT) {
                in_fmt->bit_wide = DATA_BIT_WIDE_16BIT;
                ret = NEGO_STA_CONTINUE;
            }
        }
    }

    if (!config_out_dev_channel_convert_enable) {
        if (hdl->hw_ch_num == 2) {
            if (in_fmt->channel_mode != AUDIO_CH_LR) {
                in_fmt->channel_mode = AUDIO_CH_LR;
                ret = NEGO_STA_CONTINUE;
            }
        }
#if ((ALINK0_WORK_MODE >= DSP0_SHORT) || (ALINK1_WORK_MODE >= DSP0_SHORT))
        if (hdl->hw_ch_num == 1) {
            if (in_fmt->channel_mode != AUDIO_CH_MIX) {
                in_fmt->channel_mode = AUDIO_CH_MIX;
                ret = NEGO_STA_CONTINUE;
            }
        }

        if (hdl->hw_ch_num == 3) {
            if (in_fmt->channel_mode != AUDIO_CH_TRIPLE) {
                in_fmt->channel_mode = AUDIO_CH_TRIPLE;
                ret = NEGO_STA_CONTINUE;
            }
        }

        if (hdl->hw_ch_num == 4) {
            if (in_fmt->channel_mode != AUDIO_CH_QUAD) {
                in_fmt->channel_mode = AUDIO_CH_QUAD;
                ret = NEGO_STA_CONTINUE;
            }
        }
        if (hdl->hw_ch_num == 5) {
            if (in_fmt->channel_mode != AUDIO_CH_FIVE) {
                in_fmt->channel_mode = AUDIO_CH_FIVE;
                ret = NEGO_STA_CONTINUE;
            }
        }
        if (hdl->hw_ch_num == 6) {
            if (in_fmt->channel_mode != AUDIO_CH_SIX) {
                in_fmt->channel_mode = AUDIO_CH_SIX;
                ret = NEGO_STA_CONTINUE;
            }
        }
        if (hdl->hw_ch_num == 7) {
            if (in_fmt->channel_mode != AUDIO_CH_SEVEN) {
                in_fmt->channel_mode = AUDIO_CH_SEVEN;
                ret = NEGO_STA_CONTINUE;
            }
        }

        if (hdl->hw_ch_num == 8) {
            if (in_fmt->channel_mode != AUDIO_CH_EIGHT) {
                in_fmt->channel_mode = AUDIO_CH_EIGHT;
                ret = NEGO_STA_CONTINUE;
            }
        }
#endif

    }
    hdl->module_idx = MODULE_IDX_SEL;
    hdl->in_ch_num = AUDIO_CH_NUM(in_fmt->channel_mode);

    if (iis->ch_status || audio_iis_is_working(iis_hdl[hdl->module_idx])) {
        sample_rate = audio_iis_get_sample_rate(iis_hdl[hdl->module_idx]);
        if (in_fmt->sample_rate != sample_rate) {
            if (in_fmt->sample_rate > sample_rate && sample_rate < 44100) {
                if (params->sample_rate == 0 && !(iis->scene & STREAM_SCENE_TONE)) {
                    return NEGO_STA_SUSPEND;
                }
            }
            if (nego_state & NEGO_STA_SAMPLE_RATE_LOCK) {
                return NEGO_STA_SUSPEND;
            }
            in_fmt->sample_rate = sample_rate;
            ret = NEGO_STA_CONTINUE;
        }
    } else {
        if (hdl->sample_rate) {
            sample_rate = hdl->sample_rate;
        } else {
            int alink_sr = MODULE_IDX_SEL ? ALINK1_SAMPLE_RATE : ALINK0_SAMPLE_RATE;
            int tar_alink_sr = 0;
            if (alink_sr) {
                tar_alink_sr = alink_sr;
            } else {
                tar_alink_sr = params->sample_rate;
            }
            if (tar_alink_sr) {
                sample_rate = tar_alink_sr;
            } else {
                sample_rate = in_fmt->sample_rate;
            }
        }
        if (in_fmt->sample_rate != sample_rate) {
            if (!(nego_state & NEGO_STA_SAMPLE_RATE_LOCK)) {
                in_fmt->sample_rate = sample_rate;
                ret = NEGO_STA_CONTINUE;
            }
        }
    }

    hdl->sample_rate = in_fmt->sample_rate;

    //log_debug("iis out ch_num %d, sr %d, %d\n", hdl->nch, hdl->sample_rate, params->sample_rate);

    return ret;
}



static void iis_adapter_open_iport(struct stream_iport *iport)
{
#if CONFIG_JLSTREAM_VERSION == 1
    iport->handle_frame = iis_handle_frame;
#endif
}

static void iis_ioc_start(struct iis_node_hdl *hdl, struct stream_iport *iport)
{
    struct iis_ch_hdl *iis = &hdl->iis[iport->id];
    u8 ch_idx = iport->id;
    hdl->in_bit_width = hdl_node(hdl)->iport->prev->fmt.bit_wide;

    if (hdl->params_init == 0) {
        struct audio_iis_node_param *iis_cfg = zalloc(sizeof(struct audio_iis_node_param));
        int ret = 0;
        if (!iis_cfg) {
            log_error("iis node param alloc err\n");
        } else {
            ret = jlstream_read_node_config(hdl_node(hdl)->uuid, hdl_node(hdl)->subid, (void *)iis_cfg, sizeof(struct audio_iis_node_param), hdl->name);
            if (ret) {
                memcpy(&hdl->attr, &iis_cfg->attr, sizeof(hdl->attr));
                os_mutex_pend(&hw_mutex[hdl->module_idx], 0);
                audio_miis_out_limiter_update_param(&iis_cfg->limiter_cfg, hdl->module_idx, hdl->attr.ch_idx);
                audio_miis_out_wdrc_advance_update_param(&iis_cfg->wdrc_advance_cfg, hdl->module_idx, hdl->attr.ch_idx);
                os_mutex_post(&hw_mutex[hdl->module_idx]);
            }
            free(iis_cfg);
        }
        if (!ret) {
            hdl->attr.ch_idx = BIT(0);
            hdl->attr.delay_time = 50;
            hdl->attr.protect_time = 8;
            hdl->attr.write_mode = WRITE_MODE_BLOCK;
            log_error("iis node param read err, set default\n");
        }
        if (TCFG_AUDIO_ALINK_BUFFER_TIME_MS(hdl->module_idx)) {
            hdl->attr.delay_time = TCFG_AUDIO_ALINK_BUFFER_TIME_MS(hdl->module_idx);
        }
        int delay_time = jlstream_event_notify(STREAM_EVENT_GET_OUTPUT_NODE_DELAY, iis->scene);
        if (delay_time) {
            hdl->attr.delay_time = delay_time;
        }

        u8 select_idx = 0xff;
        hdl->hw_ch_cnt = 0;
        for (int i = 0; i < 4; i++) {
            if (hdl->attr.ch_idx & BIT(i)) {
                if (select_idx == 0xff) {
                    select_idx = i;//选择找到的第一个做同步
                }
                hdl->hw_ch_cnt++;
            }
        }
        hdl->master_ch_idx = select_idx;
        if (select_idx == 0xff) {
            log_error("multi ch iis node cfg err\n");
            return;
        }

        hdl->params_init = 1;
    }
    int out_bit_width;
    int bit_width = MODULE_IDX_SEL ? ALINK1_BIT_WIDTH : ALINK0_BIT_WIDTH;
    if (bit_width < 0) {
        out_bit_width = config_out_dev_data_convert_enable ? audio_general_out_dev_bit_width() : hdl->in_bit_width;
    } else {
        out_bit_width =  bit_width;
    }

    if (!iis_hdl[hdl->module_idx]) {
        struct alink_param params = {0};
        params.module_idx = hdl->module_idx;
        for (int i = 0; i < ALINK_CH_NUM_MAX; i++) {
            params.dma_size[i]   = audio_iis_fix_dma_len(hdl->module_idx, TCFG_AUDIO_ALINK_BUFFER_TIME_MS(params.module_idx), AUDIO_IIS_IRQ_POINTS, out_bit_width, hdl->hw_ch_num, hdl->sample_rate, i);
        }
        params.sr         = hdl->sample_rate;
        params.bit_width  = out_bit_width;
        params.fixed_pns  = const_out_dev_pns_time_ms;

        params.ch_num = MODULE_IDX_SEL ? ALINK1_CH_NUM : ALINK0_CH_NUM;
        params.alink_work_mode = MODULE_IDX_SEL ? ALINK1_WORK_MODE : ALINK0_WORK_MODE;
        params.clk_mode = MODULE_IDX_SEL ? ALINK1_CLK_MODE : ALINK0_CLK_MODE;
        params.io_drive_strength_mode = MODULE_IDX_SEL ? ALINK1_IO_DRIVE_STRENGTH_MODE : ALINK0_IO_DRIVE_STRENGTH_MODE;
        params.alink_close_en = TCFG_AUDIO_IIS_CLOSE_EN;
        params.clk_close = TCFG_AUDIO_IIS_CLOCK_CLOSE;
        iis_hdl[hdl->module_idx] = audio_iis_init(params);
    }

    if (!iis_hdl[hdl->module_idx]) {
        hdl->params_init = 0;
        log_error("iis out init err\n");
        return;
    }

    u8 select = 0;
    for (int i = 0; i < 4; i++) {
        if (hdl->attr.ch_idx & BIT(i)) {
            if (ch_idx == i) {
                select = 1;
                break;
            }
        }
    }

    if (!select) {
        log_error("please select iis[%d]ch[%d]\n", hdl->module_idx, ch_idx);
        return;
    }
    log_debug(">>>>>module_idx[%d] iis ch[%d] channel fifo init<<<<<<<\n", hdl->module_idx, ch_idx);
    audio_iis_new_channel(iis_hdl[hdl->module_idx], (void *)&iis->iis_ch);
    struct audio_iis_channel_attr attr = {0};
    memcpy(&attr, &hdl->attr, sizeof(attr));
    attr.ch_idx = ch_idx;//界面参数的ch_idx内存储多个通道的选配信息，此处需要做个转换后，再更新给对应通道
    audio_iis_channel_set_attr(&iis->iis_ch, &attr);
    iis->ch_status = HW_CH_INIT;

    if ((config_out_dev_data_convert_enable || config_out_dev_channel_convert_enable)) {
        if (!hdl->cvhdl[ch_idx]) {
            struct convert_data_param param = {0};
            param.in_bit_width  = hdl_node(hdl)->iport->prev->fmt.bit_wide;
            param.out_bit_width = out_bit_width;
            param.qval          = hdl_node(hdl)->iport->prev->fmt.Qval;
            param.in_ch_num       = hdl->in_ch_num;
            param.out_ch_num       = hdl->hw_ch_num;
            hdl->cvhdl[ch_idx] = audio_convert_data_open(&param);
        }
    }
    audio_iis_check_hw_cfg_status(hdl->module_idx, ch_idx, ALINK_DIR_TX);

}

static void iis_ioc_stop(struct stream_iport *iport)
{
    struct iis_node_hdl *hdl = (struct iis_node_hdl *)iport->node->private_data;

    os_mutex_pend(&hw_mutex[hdl->module_idx], 0);
    struct iis_ch_hdl *iis = &hdl->iis[iport->id];
    if (iis->frame) {
        jlstream_free_frame(iis->frame);
        iis->frame = NULL;
    }

    if (iis->ch_status && iis_hdl[hdl->module_idx]) {
        audio_iis_channel_close((void *)&iis->iis_ch);
        int ret = audio_iis_uninit(iis_hdl[hdl->module_idx]);
        if (ret) {
            iis_hdl[hdl->module_idx] = NULL;
            log_debug("hw[%d] iis hdl:%x", hdl->module_idx, (int)iis_hdl[hdl->module_idx]);
            log_debug(">>>>>>>>>>>>>>>>>>>>>>>>tx uninit <<<<<<<<<<<<<<<<<<<<<<<<<<<<<<\n");
        }
    }
    if ((config_out_dev_data_convert_enable || config_out_dev_channel_convert_enable)) {
        if (hdl->cvhdl[iport->id]) {
            audio_convert_data_close(hdl->cvhdl[iport->id]);
            hdl->cvhdl[iport->id] = NULL;
        }
    }


    iis->ch_status = 0;
    iis->value = 0;
    iis->syncts_enabled = 0;
    iis->force_write_slience_data = 0;
    os_mutex_post(&hw_mutex[hdl->module_idx]);
}

static int iis_adapter_syncts_ioctl(struct stream_iport *iport, struct audio_syncts_ioc_params *params)
{

    struct iis_node_hdl *hdl = (struct iis_node_hdl *)iport->node->private_data;
    struct iis_ch_hdl *iis = &hdl->iis[iport->id];
    if (!params) {
        return 0;
    }
    switch (params->cmd) {
    case AUDIO_SYNCTS_MOUNT_ON_SNDPCM:
        log_debug("=====iis node name: %s, ch[%d]\n", hdl->name, iport->id);
        os_mutex_pend(&hw_mutex[hdl->module_idx], 0);
        audio_iis_add_syncts_with_timestamp(&iis->iis_ch, (void *)params->data[0], params->data[1]);
        os_mutex_post(&hw_mutex[hdl->module_idx]);
        if (iis->reference_network == 0xff) {
            iis->reference_network = params->data[2];
        }

        break;
    case AUDIO_SYNCTS_UMOUNT_ON_SNDPCM:
        os_mutex_pend(&hw_mutex[hdl->module_idx], 0);
        audio_iis_remove_syncts_handle(&iis->iis_ch, (void *)params->data[0]);
        os_mutex_post(&hw_mutex[hdl->module_idx]);
        break;
    }
    return 0;
}

static int limiter_ioc_update_parm(struct iis_node_hdl *hdl, int parm)
{
    struct audio_iis_node_param *cfg = (struct audio_iis_node_param *)parm;
    if (hdl) {
        os_mutex_pend(&hw_mutex[hdl->module_idx], 0);
        audio_miis_out_limiter_update_param(&cfg->limiter_cfg, hdl->module_idx, hdl->attr.ch_idx);
        audio_miis_out_wdrc_advance_update_param(&cfg->wdrc_advance_cfg, hdl->module_idx, hdl->attr.ch_idx);
        os_mutex_post(&hw_mutex[hdl->module_idx]);
    }

    return true;
}
static int iis_adapter_ioctl(struct stream_iport *iport, int cmd, int arg)
{
    int ret = 0;
    struct iis_node_hdl *hdl = (struct iis_node_hdl *)iport->node->private_data;
    struct iis_ch_hdl *iis = &hdl->iis[iport->id];

    switch (cmd) {
    case NODE_IOC_OPEN_IPORT:
        iis_adapter_open_iport(iport);
        break;
    case NODE_IOC_NEGOTIATE:
        *(int *)arg |= iis_ioc_negotiate(iport, *(int *)arg);
        break;
    case NODE_IOC_SET_SCENE:
        iis->scene = arg;
        break;
    case NODE_IOC_GET_DELAY:
        int self_delay = iis_ioc_get_delay(hdl, &iis->iis_ch);
        return self_delay;
    case NODE_IOC_START:
        iis->fade_value = 1.0f;
        iis_ioc_start(hdl, iport);
        break;
    case NODE_IOC_SUSPEND:
        do {
            if (iis->frame) {
                jlstream_free_frame(iis->frame);
                iis->frame = NULL;
            }
            iis->frame = jlstream_pull_frame(iport, NULL);
        } while (iis->frame);
    case NODE_IOC_STOP:
        iis->fade_value = 1.0f;
        iis_ioc_stop(iport);
        break;
    case NODE_IOC_SYNCTS:
        iis_adapter_syncts_ioctl(iport, (struct audio_syncts_ioc_params *)arg);
        break;
    case NODE_IOC_GET_ODEV_CACHE:
        return audio_iis_data_len(&iis->iis_ch);
    case NODE_IOC_SET_PARAM:
        ret = limiter_ioc_update_parm(hdl, arg);
        break;
    case NODE_IOC_SET_TS_PARM:
        iis->time_out_ts_not_align = arg;
        break;
    case NODE_IOC_SET_FMT:
        struct stream_fmt *fmt = (struct stream_fmt *)arg;
        hdl->sample_rate = fmt->sample_rate;
        break;
    case NODE_IOC_SET_PRIV_FMT: //手动控制是否预填静音包
        iis->force_write_slience_data_en = arg;
        break;

#if CONFIG_JLSTREAM_VERSION ==1
    case NODE_IOC_NAME_MATCH:
        if (!strcmp((const char *)arg, hdl->name)) {
            ret = 1;
        }
        break;
#endif
    default:
        break;
    }

    return ret;
}


static int iis_adapter_bind(struct stream_node *node, u16 uuid)
{
    struct iis_node_hdl *hdl = (struct iis_node_hdl *)node->private_data;

    hdl->iis[0].reference_network = 0xff;
    hdl->iis[1].reference_network = 0xff;
    hdl->iis[2].reference_network = 0xff;
    hdl->iis[3].reference_network = 0xff;
    hdl->hw_ch_num = MODULE_IDX_SEL ? ALINK1_CH_NUM : ALINK0_CH_NUM;
    audio_iis_out_limiter_parm_init();
    audio_iis_out_wdrc_advance_parm_init();
    return 0;
}


static void iis_adapter_release(struct stream_node *node)
{
}

REGISTER_STREAM_NODE_ADAPTER(multi_ch_iis0_node_adapter) = {
#if CONFIG_JLSTREAM_VERSION == 1
    .name       = "multi_ch_iis0",
#endif
    .uuid       = NODE_UUID_MULTI_CH_IIS0_TX,
    .bind       = iis_adapter_bind,
    .ioctl      = iis_adapter_ioctl,
    .release    = iis_adapter_release,
#if CONFIG_JLSTREAM_VERSION > 1
    .handle_frame = iis_handle_frame,
#endif
    .hdl_size   = sizeof(struct iis_node_hdl),
};

REGISTER_ONLINE_ADJUST_TARGET(miis0_node) = {
    .uuid = NODE_UUID_MULTI_CH_IIS0_TX,
};
REGISTER_STREAM_NODE_ADAPTER(multi_ch_iis1_node_adapter) = {
#if CONFIG_JLSTREAM_VERSION == 1
    .name       = "multi_ch_iis1",
#endif
    .uuid       = NODE_UUID_MULTI_CH_IIS1_TX,
    .bind       = iis_adapter_bind,
    .ioctl      = iis_adapter_ioctl,
    .release    = iis_adapter_release,
#if CONFIG_JLSTREAM_VERSION > 1
    .handle_frame = iis_handle_frame,
#endif
    .hdl_size   = sizeof(struct iis_node_hdl),
};

REGISTER_ONLINE_ADJUST_TARGET(miis1_node) = {
    .uuid = NODE_UUID_MULTI_CH_IIS1_TX,
};
#endif

