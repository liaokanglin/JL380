

#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".intercom_rx_player.data.bss")
#pragma data_seg(".intercom_rx_player.data")
#pragma const_seg(".intercom_rx_player.text.const")
#pragma code_seg(".intercom_rx_player.text")
#endif
#include "jlstream.h"
#include "sdk_config.h"
#include "audio_config_def.h"
#include "intercom_rx_player.h"
#include "volume_node.h"
#include "effects/audio_gain_process.h"
#if RCSP_MODE && RCSP_ADV_TRANSLATOR
#include "rcsp_translator.h"
#endif
#include "classic/tws_api.h"

#if  TCFG_INTERCOM_RX_NODE_ENABLE

struct intercom_rx_player {
    struct jlstream *stream;
    u8 *bt_addr;
    u8 source;
    struct list_head entry;
    u8 type;
    int channel; //记录当前是tws左声道还是右声道
};

extern int CONFIG_BTCTLER_TWS_ENABLE;

static struct list_head g_intercom_rx_player_list = LIST_HEAD_INIT(g_intercom_rx_player_list);

#define list_for_each_intercom_rx_player(p) \
    list_for_each_entry(p, &g_intercom_rx_player_list, entry)

static int intercom_rx_volume_apply(struct intercom_rx_player *player);
static int intercom_rx_gain_set(struct intercom_rx_player *player);

static void intercom_rx_player_callback(void *private_data, int event)
{
    struct intercom_rx_player *player = (struct intercom_rx_player *)private_data;

    printf("intercom_rx_player_callback, event: %d\n", event);
    switch (event) {
    case STREAM_EVENT_START:
#if RCSP_MODE && RCSP_ADV_TRANSLATOR
        JL_rcsp_translator_update_play_volume((u8)player->source);
#endif
        /* 开流完成后再下发一次: 保证音量/Gain 节点已按流程配置初始化(避免与
         * NODE_IOC_START 竞争), 同时抵消开流前下发的普通音量。 */
        intercom_rx_volume_apply(player);
        intercom_rx_gain_set(player);
        break;
    }
}


int intercom_rx_player_open(u8 *bt_addr, u8 source, struct intercom_rx_player_param *param, enum stream_node_state(*rx_func)(void *file, struct stream_frame **pframe))
{
    int err;
    struct intercom_rx_player *player;
    u16 uuid = 0;
    if (!param) {
        printf("intercom_rx_player param is NULL \n");
        return -EFAULT;
    }

    u8 type = param->type;

    list_for_each_intercom_rx_player(player) {
        if (player->source == source) {
            printf("intercom_rx_player id %x is opened\n", (u32)source);
            return 0;
        }
    }

    uuid = jlstream_event_notify(STREAM_EVENT_GET_PIPELINE_UUID, (int)"intercom");
    if (uuid == 0) {
        return -EFAULT;
    }

    player = malloc(sizeof(*player));
    if (!player) {
        return -ENOMEM;
    }

    player->stream = jlstream_pipeline_parse(uuid, NODE_UUID_INTERCOM_RX);
    if (!player->stream) {
        err = -ENOMEM;
        goto __exit0;
    }

    list_add_tail(&player->entry, &g_intercom_rx_player_list);
    player->bt_addr = bt_addr;
    player->source = source;
    player->type = type;

    jlstream_set_callback(player->stream, player, intercom_rx_player_callback);
    jlstream_set_scene(player->stream, STREAM_SCENE_INTERCOM);
    jlstream_ioctl(player->stream, NODE_IOC_SET_CHANNEL, AUDIO_CH_MIX);
    jlstream_node_ioctl(player->stream, NODE_UUID_SOURCE, NODE_IOC_SET_BTADDR, (int)bt_addr);
    jlstream_node_ioctl(player->stream, NODE_UUID_SOURCE, NODE_IOC_SET_PARAM, (int)source);
    jlstream_node_ioctl(player->stream, NODE_UUID_SOURCE, NODE_IOC_SET_FMT, (int)param);
    if (rx_func) {
        jlstream_node_ioctl(player->stream, NODE_UUID_SOURCE, NODE_IOC_SET_PRIV_FMT, (int)rx_func);
    }
    err = jlstream_start(player->stream);
    if (err) {
        goto __exit1;
    }

    return 0;

__exit1:
    list_del(&player->entry);
    jlstream_release(player->stream);
__exit0:
    free(player);
    return err;
}

bool intercom_rx_player_runing(u8 source)
{
    struct intercom_rx_player *player;
    list_for_each_intercom_rx_player(player) {
        if (player->source == source) {
            return 1;
        }
    }
    return 0;
}

/* 对讲下行额外增益(dB), 加在流程的 Gain 节点上(浮点 dB, 节点内部限幅
 * ±32dB)。0dB 仍偏小时往上加: 6=约2倍, 12=约4倍, 18=约8倍。
 * 注意不能通过 volume 节点加正 dB: 它的增益是 Q14(s16) 定点,
 * 超过约 +6dB(16384*2.0=32768)会溢出成负增益。 */
#ifndef INTERCOM_RX_VOICE_GAIN_DB
#define INTERCOM_RX_VOICE_GAIN_DB    12
#endif

/* volume 节点(Q14 定点)能安全表达的最大正增益: +6dB(约2倍)。
 * 再大的增益只能靠流程里的 Gain 节点。 */
#define INTERCOM_RX_VOLUME_MAX_DB    6

/*
 * 对讲下行音量(0..10 档), 由 kid_settings 的音量键下发, 开流时按最近档位重发。
 *
 * app 音量(audio_app_volume_set)只按名字更新 "Music" 这个 volume 节点
 * (audio_volume_mixer.c 的 dvol_type), 对讲流程(0x26)的下行音量节点
 * "Vol_InteMusic" 收不到。这里用 jlstream_node_ioctl 在本流里按 UUID
 * (NODE_UUID_VOLUME_CTRLER) 找它(不依赖节点名), 用 SET_VOL 命令下发 ——
 * 该分支不受 online_update_disable(节点名含 '1'/'2') 限制。
 * 同时把该节点的最大 dB 提到 +6dB(volume 节点的安全上限)。
 * 额外增益见 intercom_rx_gain_set()(只作用于下行流里的 Gain 节点)。
 */
static u8 s_intercom_rx_vol_10 = 10;

static int intercom_rx_volume_apply(struct intercom_rx_player *player)
{
    struct volume_cfg cfg;
    struct volume_cfg set = {0};
    int cur;
    int ret;

    ret = jlstream_node_ioctl(player->stream, NODE_UUID_VOLUME_CTRLER,
                              NODE_IOC_GET_PARAM, (int)&cfg);
    if (ret <= 0 || cfg.cfg_level_max == 0) {
        printf("[KID_VOL] rx volume node not found (%d)\n", ret);
        return -EINVAL;
    }
    cur = ((int)s_intercom_rx_vol_10 * cfg.cfg_level_max + 5) / 10;
    if (cur > cfg.cfg_level_max) {
        cur = cfg.cfg_level_max;
    }

    /* 把 "Vol_InteMusic" 的最大 dB 提到 +6dB(Q14 定点的安全上限)。
     * 节点 online_update_disable 时这条会被忽略, 但 SET_VOL 仍然生效。 */
    if (cfg.cfg_vol_max < INTERCOM_RX_VOLUME_MAX_DB) {
        set = cfg;
        set.cfg_vol_max = INTERCOM_RX_VOLUME_MAX_DB;
        set.cur_vol = (s16)cur;
        jlstream_node_ioctl(player->stream, NODE_UUID_VOLUME_CTRLER,
                            NODE_IOC_SET_PARAM, (int)&set);
        cfg.cfg_vol_max = INTERCOM_RX_VOLUME_MAX_DB;
    }

    set.bypass = VOLUME_NODE_CMD_SET_VOL;   /* 高 4bit = 命令 */
    set.cfg_level_max = 0;
    set.cfg_vol_min = 0;
    set.cfg_vol_max = 0;
    set.vol_table_custom = 0;
    set.cur_vol = (s16)cur;
    ret = jlstream_node_ioctl(player->stream, NODE_UUID_VOLUME_CTRLER,
                              NODE_IOC_SET_PARAM, (int)&set);
    if (ret < 0) {
        printf("[KID_VOL] rx volume set failed (%d)\n", ret);
        return -EIO;
    }
    if (ret == 0) {
        printf("[KID_VOL] rx volume node not started\n");
        return -EIO;
    }
    printf("[KID_VOL] Vol_InteMusic %d/10 -> level %d/%d, max_db %d\n",
           s_intercom_rx_vol_10, cur, cfg.cfg_level_max, (int)cfg.cfg_vol_max);
    return 0;
}

static int intercom_rx_gain_set(struct intercom_rx_player *player)
{
    gain_param_tool_set cfg = {0};
    int ret;

    cfg.is_bypass = 0;
    cfg.parm.revere_phase = 0;
    cfg.parm.gain = (float)INTERCOM_RX_VOICE_GAIN_DB;   /* dB, 节点内部限幅 */
    ret = jlstream_node_ioctl(player->stream, NODE_UUID_GAIN,
                              NODE_IOC_SET_PARAM, (int)&cfg);
    if (ret < 0) {
        /* 下行流(RX)里没有 Gain 节点: 额外增益只能靠 vol_InteMusic 的 +6dB 上限;
         * 要更大必须在流程图的下行链路里加 Gain 节点。上行(TX)的 Gain 不在这里。 */
        printf("[KID_VOL] downstream gain node not found (%d)\n", ret);
        return ret;
    }
    printf("[KID_VOL] downstream gain +%d dB\n", INTERCOM_RX_VOICE_GAIN_DB);
    return 0;
}

int intercom_rx_player_volume_set_level(u8 source, u8 vol_0_10)
{
    struct intercom_rx_player *player;

    if (vol_0_10 > 10) {
        vol_0_10 = 10;
    }
    s_intercom_rx_vol_10 = vol_0_10;
    list_for_each_intercom_rx_player(player) {
        if (player->source == source) {
            return intercom_rx_volume_apply(player);
        }
    }
    return -ENOENT;
}


void intercom_rx_player_close(u8 source)
{
    struct intercom_rx_player *player;
    u8 found = 0;
    const char *pipeline;

    list_for_each_intercom_rx_player(player) {
        if (player->source == source) {
            found = 1;
            break;
        }
    }
    if (!found) {
        return;
    }
    pipeline = "intercom";
    jlstream_stop(player->stream, 0);
    jlstream_release(player->stream);

    list_del(&player->entry);
    free(player);

    jlstream_event_notify(STREAM_EVENT_CLOSE_PLAYER, (int)pipeline);
}
/************************测试代码******************************/
#if 0
#include "system/includes.h"
#define SD_ROOT_PATH "storage/sd0/C/"
/* #define FILE_NAME SD_ROOT_PATH"zt.bin" */
/* #define FILE_NAME SD_ROOT_PATH"bd.amr" */
#define FILE_NAME SD_ROOT_PATH"opus.ogg"

FILE *opus_debug = NULL;

FILE *intercom_get_file()
{
    opus_debug = fopen(FILE_NAME, "r");
    if (opus_debug == NULL) {
        ASSERT(0, "opus_debug %p ", opus_debug);
    }
    return opus_debug;
}

static enum stream_node_state net_get_frame(void *file, struct stream_frame **pframe)
{
    struct intercom_rx_file_handle *hdl = (struct intercom_rx_file_handle *)file;
    struct stream_frame *frame;
    u16 fram_len = 0;
    /* 外部注册了 rx_func 则直接替代本函数的取帧流程 */


    fram_len = 80;
    frame = jlstream_get_frame(hdl->node->oport, fram_len);
    if (frame == NULL) {
        *pframe = NULL;
        return NODE_STA_RUN;
    }
    int rlen = fread(frame->data, fram_len, 1, opus_debug);
    frame->len = rlen;
    *pframe = frame;
    return NODE_STA_RUN;

}
void intercom_rx_debug()
{
    intercom_get_file();
#if 1
    struct intercom_rx_player_param param = {0};
    /* param.coding_type = AUDIO_CODING_AMR; */
    param.coding_type = AUDIO_CODING_OPUS;
    param.channel_mode =  AUDIO_CH_MIX;
    param.sample_rate = 16000;
    param.bit_rate = 16000;
    param.type = INTERCOM_SERVICE_VOICE;
    param.frame_dms = 200;  //20ms一帧
    extern FILE *intercom_get_file();
    intercom_rx_player_open(NULL, 0, &param, net_get_frame);

    extern void audio_app_volume_set(u8 state, s16 volume, u8 fade);
    audio_app_volume_set(APP_AUDIO_STATE_MUSIC, 100, 1);
#else

    struct intercom_rx_player_param param = {0};
    param.coding_type = AUDIO_CODING_STREAM_MP3;
    param.sample_rate = 16000;
    param.channel_mode = AUDIO_CH_MIX;
    param.type = INTERCOM_SERVICE_VOICE;
    intercom_rx_player_open(NULL, 0, &param, net_get_frame);
    extern void audio_app_volume_set(u8 state, s16 volume, u8 fade);
    audio_app_volume_set(1, 100, 1);
#endif

}


void intercom_rx_close()
{
    intercom_rx_player_close(0);
    fclose(opus_debug);
}
#endif

#endif /*TCFG_INTERCOM_RX_NODE_ENABLE*/
