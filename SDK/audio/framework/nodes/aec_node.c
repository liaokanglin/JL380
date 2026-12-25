#include "jlstream.h"
#include "media/audio_base.h"
#include "media/audio_dac.h"
#include "media_memory.h"
#include "app_config.h"
#include "effects/effects_adj.h"
#include "aec_core.h"
#include "aec_node.h"
#include "overlay_code.h"

#if TCFG_AEC_NODE_ENABLE

#define LOG_TAG_CONST       AEC_USER
#define LOG_TAG             "[AEC_NODE]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

#ifdef SUPPORT_MS_EXTENSIONS
#pragma  code_seg(".aec_node.text")
#pragma  data_seg(".aec_node.data")
#pragma  const_seg(".aec_node.text.const")
#pragma  bss_seg(".aec_node.data.bss")
#endif

_WEAK_ void aec_code_movable_load(void)
{
}

_WEAK_ void aec_code_movable_unload(void)
{
}

struct aec_node_hdl {
#if CONFIG_JLSTREAM_VERSION == 1
    char name[16];
#endif
    struct aec_node_cfg cfg;
    struct aec_ref_param ref_param;
    struct aec_core *core;
    u8  in_ch_num;
    u8  is_started;
    u8  cfg_ok;                 /* 节点参数读取是否成功 */
    u8  code_loaded;            /* overlay/movable 已加载 */
    u16 frame_len;              /* 一个算法帧的字节数(输入通道) */
    u16 remain_len;             /* remain_buf 中已缓存的字节数 */
    u8 *remain_buf;             /* 不足一帧的交错残留数据 */
    aec_probe_get_cfg_t probe;
    void *probe_priv;
};

static struct aec_node_hdl *g_aec_node;

void *aec_node_probe(u8 ch, u8 module, void *priv)
{
    return NULL;
}

static void aec_node_handle_frame(struct stream_iport *iport, struct stream_note *note);

static void aec_node_dump_cfg(const struct aec_node_cfg *cfg)
{
    int i;
    log_info("cfg: bypass %u, ch %u, fs_frame %u, min_suppress %d/1000",
             cfg->bypass, cfg->ch, cfg->fs_frame,
             (int)(cfg->global_min_suppress * 1000));
    for (i = 0; i < AEC_NODE_MAX_CHANNELS; i++) {
        log_info("ch%d aec: en %u, max %d, min %d, af %d",
                 i, cfg->ch_cfg[i].aec.en, cfg->ch_cfg[i].aec.process_max_freq,
                 cfg->ch_cfg[i].aec.process_min_freq, cfg->ch_cfg[i].aec.af_length);
        log_info("ch%d nlp: en %u, max %d, min %d, overdrive %d/1000",
                 i, cfg->ch_cfg[i].nlp.en, cfg->ch_cfg[i].nlp.process_max_freq,
                 cfg->ch_cfg[i].nlp.process_min_freq,
                 (int)(cfg->ch_cfg[i].nlp.overdrive * 1000));
    }
}

static int aec_node_read_cfg(struct stream_node *node)
{
    struct aec_node_hdl *aec_hdl = (struct aec_node_hdl *)node->private_data;
    struct aec_node_cfg config = {0};
    struct cfg_info info = {0};
    int ret;
#if CONFIG_JLSTREAM_VERSION == 1
    char *name = aec_hdl->name;
#else
    char name[16] = {0};
#endif
    if (!jlstream_read_node_info_data(NODE_UUID_AEC_NODE, node->subid, name, &info)) {
        log_error("read cfg info err");
        return -1;
    }
    ret = jlstream_read_node_config(NODE_UUID_AEC_NODE, node->subid,
                                    &config, sizeof(config), name);
    if (ret != sizeof(config)) {
        log_error("read cfg err: ret %d size %d", ret, (int)sizeof(config));
        return -1;
    }
    aec_hdl->cfg = config;
    aec_node_dump_cfg(&config);
    return 0;
}

static int aec_node_bind(struct stream_node *node, u16 uuid)
{
    struct aec_node_hdl *aec_hdl = (struct aec_node_hdl *)node->private_data;

    memset(aec_hdl, 0, sizeof(*aec_hdl));
    aec_hdl->cfg_ok = (aec_node_read_cfg(node) == 0);
    aec_hdl->probe = aec_node_probe;
    aec_hdl->probe_priv = NULL;
    g_aec_node = aec_hdl;
    return 0;
}

static void aec_node_open_iport(struct stream_iport *iport)
{
#if CONFIG_JLSTREAM_VERSION == 1
    iport->handle_frame = aec_node_handle_frame;
#endif
}

static int aec_node_negotiate_format(struct stream_iport *iport)
{
    struct stream_oport *oport = iport->node->oport;
    struct stream_fmt *in_fmt = &iport->prev->fmt;
    struct aec_node_hdl *aec_hdl = (struct aec_node_hdl *)iport->node->private_data;
    u32 want_sr;
    u8 in_ch;
    int ret = NEGO_STA_ACCPTED;

    want_sr = aec_core_get_sample_rate(aec_hdl->cfg.fs_frame);
    if (want_sr && in_fmt->sample_rate != want_sr) {
        in_fmt->sample_rate = want_sr;
        oport->fmt.sample_rate = want_sr;
        ret = NEGO_STA_CONTINUE | NEGO_STA_SAMPLE_RATE_LOCK;
    }
    if (in_fmt->bit_wide != DATA_BIT_WIDE_16BIT) {
        in_fmt->bit_wide = DATA_BIT_WIDE_16BIT;
        in_fmt->Qval = AUDIO_QVAL_16BIT;
        oport->fmt.bit_wide = in_fmt->bit_wide;
        oport->fmt.Qval = in_fmt->Qval;
        ret |= NEGO_STA_CONTINUE;
    }
    in_ch = AUDIO_CH_NUM(in_fmt->channel_mode);
    if (in_ch == 0 || in_ch > AEC_NODE_MAX_CHANNELS) {
        log_error("unsupported in_ch %u", in_ch);
        return NEGO_STA_ABORT;
    }
    aec_hdl->in_ch_num = in_ch;
    /* 节点仅支持输入输出同声道数 */
    log_info("negotiate: sr %u, in_ch %u, bitw %u",
             in_fmt->sample_rate, aec_hdl->in_ch_num, in_fmt->bit_wide);
    return ret;
}

static u8 aec_node_cfg_enable_algo(const struct aec_node_cfg *cfg, u8 in_ch)
{
    u8 cfg_ch = cfg->ch ? cfg->ch : AEC_NODE_MAX_CHANNELS;
    u8 i;
    if (cfg->bypass) {
        return 0;
    }
    for (i = 0; i < in_ch; i++) {
        u8 idx = (i < cfg_ch) ? i : (cfg_ch - 1);
        if (cfg->ch_cfg[idx].aec.en || cfg->ch_cfg[idx].nlp.en) {
            return 1;
        }
    }
    return 0;
}

static void aec_node_init(struct aec_node_hdl *aec_hdl)
{
    if (aec_hdl->core) {
        return;
    }
    if (!aec_hdl->cfg_ok) {
        /* 节点配置读取失败: 不启动算法, 按直通处理 */
        aec_hdl->is_started = 0;
        log_error("no valid cfg, bypass");
        return;
    }
    if (!aec_node_cfg_enable_algo(&aec_hdl->cfg, aec_hdl->in_ch_num)) {
        aec_hdl->is_started = 0;
        log_info("no algo enabled");
        return;
    }

    overlay_load_code(OVERLAY_AEC);
    aec_code_movable_load();
    aec_hdl->code_loaded = 1;

    aec_hdl->ref_param.ref_channel = (AEC_NODE_REF_CHANNEL == 2) ? 2 : 1;
    aec_hdl->ref_param.ref_bit_width = (dac_hdl.pd && dac_hdl.pd->bit_width) ? 1 : 0;
    aec_hdl->ref_param.ref_sr = audio_dac_get_sample_rate(&dac_hdl);
    if (!aec_hdl->ref_param.ref_sr) {
        aec_hdl->ref_param.ref_sr = aec_core_get_sample_rate(aec_hdl->cfg.fs_frame);
    }
    aec_hdl->ref_param.delay_offset = audio_dac_hw_delay_query(aec_hdl->ref_param.ref_sr);
    log_info("ref param: delay %d, ch %u, bit %u, sr %u",
             aec_hdl->ref_param.delay_offset, aec_hdl->ref_param.ref_channel,
             aec_hdl->ref_param.ref_bit_width, aec_hdl->ref_param.ref_sr);

    aec_hdl->core = aec_core_init(&aec_hdl->cfg,
                                  &aec_hdl->ref_param,
                                  aec_hdl->probe,
                                  aec_hdl->probe_priv,
                                  aec_hdl->in_ch_num);
    if (!aec_hdl->core) {
        log_error("aec_core_init failed");
        aec_code_movable_unload();
        aec_hdl->code_loaded = 0;
        return;
    }
    audio_dac_read_init();
    audio_dac_read_reset();
    aec_core_flush_ref_data(aec_hdl->core);
    aec_hdl->frame_len = aec_core_get_frame_len(aec_hdl->core);
    aec_hdl->remain_buf = media_malloc(AUD_MODULE_CVP_1MIC_TMP, aec_hdl->frame_len);
    if (!aec_hdl->remain_buf) {
        log_error("alloc remain buf failed");
        audio_dac_read_exit();
        aec_core_deinit(aec_hdl->core);
        aec_hdl->core = NULL;
        aec_code_movable_unload();
        aec_hdl->code_loaded = 0;
        return;
    }
    aec_hdl->remain_len = 0;
    aec_hdl->is_started = 1;
    log_info("init ok: in %u, frame_len %u",
             aec_hdl->in_ch_num, aec_hdl->frame_len);
}

static void aec_node_deinit(struct aec_node_hdl *aec_hdl)
{
    struct aec_core *core = aec_hdl->core;
    aec_hdl->is_started = 0;
    aec_hdl->core = NULL;
    if (core) {
        aec_core_flush_ref_data(core);
        audio_dac_read_exit();
        aec_core_deinit(core);
    }
    if (aec_hdl->remain_buf) {
        media_free(aec_hdl->remain_buf);
        aec_hdl->remain_buf = NULL;
    }
    if (aec_hdl->code_loaded) {
        aec_code_movable_unload();
        aec_hdl->code_loaded = 0;
    }
    aec_hdl->remain_len = 0;
}

static void aec_node_run_frame(struct aec_node_hdl *aec_hdl, const s16 *in, s16 *out)
{
    aec_core_process_frame(aec_hdl->core, in, out);
}

static void aec_node_handle_frame(struct stream_iport *iport, struct stream_note *note)
{
    struct aec_node_hdl *aec_hdl = (struct aec_node_hdl *)iport->node->private_data;
    struct stream_node *node = iport->node;
    struct stream_frame *frame;
    struct stream_frame *out_frame;
    u32 total_len;
    u16 pack_frame_num;
    u16 pack_frame_len;
    u16 out_frame_len;
    u16 out_offset;

    frame = jlstream_pull_frame(iport, note);
    if (!frame) {
        return;
    }
    if (!aec_hdl->is_started || aec_hdl->cfg.bypass) {
        jlstream_push_frame(node->oport, frame);
        return;
    }
    total_len = aec_hdl->remain_len + frame->len;
    pack_frame_num = total_len / aec_hdl->frame_len;
    pack_frame_len = pack_frame_num * aec_hdl->frame_len;
    out_frame_len = pack_frame_len;
    if (pack_frame_num) {
        out_frame = jlstream_get_frame(node->oport, out_frame_len);
        if (!out_frame) {
            jlstream_return_frame(iport, frame);
            return;
        }
        out_offset = 0;
        if (aec_hdl->remain_len) {
            u16 need_size = aec_hdl->frame_len - aec_hdl->remain_len;

            memcpy(aec_hdl->remain_buf + aec_hdl->remain_len, frame->data, need_size);
            aec_node_run_frame(aec_hdl,
                               (const s16 *)aec_hdl->remain_buf,
                               (s16 *)(out_frame->data + out_offset));
            aec_hdl->remain_len = 0;
            frame->offset += need_size;
            out_offset += aec_hdl->frame_len;
            pack_frame_num--;
        }
        while (pack_frame_num--) {
            aec_node_run_frame(aec_hdl,
                               (const s16 *)(frame->data + frame->offset),
                               (s16 *)(out_frame->data + out_offset));
            frame->offset += aec_hdl->frame_len;
            out_offset += aec_hdl->frame_len;
        }

        if (frame->offset < frame->len) {
            memcpy(aec_hdl->remain_buf, frame->data + frame->offset,
                   frame->len - frame->offset);
            aec_hdl->remain_len = frame->len - frame->offset;
        }

        out_frame->len = out_frame_len;
        jlstream_push_frame(node->oport, out_frame);
        jlstream_free_frame(frame);
    } else {
        memcpy(aec_hdl->remain_buf + aec_hdl->remain_len, frame->data, frame->len);
        aec_hdl->remain_len += frame->len;
        jlstream_free_frame(frame);
    }
}

static void aec_node_start(struct aec_node_hdl *aec_hdl)
{
    aec_node_init(aec_hdl);
}

static void aec_node_stop(struct aec_node_hdl *aec_hdl)
{
    aec_node_deinit(aec_hdl);
}

static int aec_node_ioc_set_config(struct aec_node_hdl *aec_hdl, int arg)
{
    (void)aec_hdl;
    (void)arg;
    return 0;
}

static int aec_node_ioc_get_config(struct aec_node_hdl *aec_hdl, int arg)
{
    if (!arg) {
        return 0;
    }

    memcpy((void *)arg, &aec_hdl->cfg, sizeof(aec_hdl->cfg));
    return 1;
}

static int aec_node_ioctl(struct stream_iport *iport, int cmd, int arg)
{
    struct aec_node_hdl *aec_hdl = (struct aec_node_hdl *)iport->node->private_data;
    int ret = 0;

    switch (cmd) {
    case NODE_IOC_OPEN_IPORT:
        aec_node_open_iport(iport);
        break;
    case NODE_IOC_OPEN_OPORT:
    case NODE_IOC_CLOSE_IPORT:
    case NODE_IOC_SET_SCENE:
        break;
    case NODE_IOC_NEGOTIATE:
        *(int *)arg |= aec_node_negotiate_format(iport);
        break;
    case NODE_IOC_START:
        aec_node_start(aec_hdl);
        break;
    case NODE_IOC_SUSPEND:
    case NODE_IOC_STOP:
        aec_node_stop(aec_hdl);
        break;
#if CONFIG_JLSTREAM_VERSION == 1
    case NODE_IOC_NAME_MATCH:
        if (!strcmp((const char *)arg, aec_hdl->name)) {
            ret = 1;
        }
        break;
#endif
    case NODE_IOC_SET_PARAM:
        ret = aec_node_ioc_set_config(aec_hdl, arg);
        break;
    case NODE_IOC_GET_PARAM:
        ret = aec_node_ioc_get_config(aec_hdl, arg);
        break;
    default:
        break;
    }

    return ret;
}

static void aec_node_release(struct stream_node *node)
{
    struct aec_node_hdl *aec_hdl = (struct aec_node_hdl *)node->private_data;

    aec_node_stop(aec_hdl);
    if (g_aec_node == aec_hdl) {
        g_aec_node = NULL;
    }
}

int aec_node_update_config(const struct aec_node_cfg *cfg)
{
    if (!g_aec_node || !cfg) {
        return -1;
    }
    g_aec_node->cfg = *cfg;
    if (g_aec_node->cfg.ch > AEC_NODE_MAX_CHANNELS) {
        g_aec_node->cfg.ch = AEC_NODE_MAX_CHANNELS;
    }
    g_aec_node->cfg_ok = 1;
    log_info("cfg saved, apply on next start");
    return 0;
}

int aec_node_register_ch_callback(u8 ch, aec_node_ch_cb_t cb, void *priv)
{
    if (!g_aec_node || !g_aec_node->core) {
        return -1;
    }
    return aec_core_register_ch_callback(g_aec_node->core, ch,
                                         (aec_core_ch_cb_t)cb, priv);
}

void aec_node_unregister_ch_callback(u8 ch)
{
    if (!g_aec_node || !g_aec_node->core) {
        return;
    }
    aec_core_unregister_ch_callback(g_aec_node->core, ch);
}

REGISTER_STREAM_NODE_ADAPTER(aec_node_adapter) = {
#if CONFIG_JLSTREAM_VERSION == 1
    .name       = "aec",
#endif
    .uuid       = NODE_UUID_AEC_NODE,
    .bind       = aec_node_bind,
    .ioctl      = aec_node_ioctl,
    .release    = aec_node_release,
#if CONFIG_JLSTREAM_VERSION > 1
    .handle_frame = aec_node_handle_frame,
#endif
    .hdl_size   = sizeof(struct aec_node_hdl),
    .ability_channel_in  = 1 | 2 | 3 | 4,
    .ability_channel_out = 1 | 2 | 3 | 4,
    .ability_channel_convert = 0,
    .ability_bit_wide = 1,
};

REGISTER_ONLINE_ADJUST_TARGET(aec) = {
    .uuid = NODE_UUID_AEC_NODE,
};
#endif /* TCFG_AEC_NODE_ENABLE */
