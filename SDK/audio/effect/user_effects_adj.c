
#include "system/includes.h"
#include "media/includes.h"
#include "app_config.h"
#include "sdk_config.h"
#include "effects/eq_config.h"
#include "effects/effects_adj.h"
#include "audio_config.h"
#include "audio_general_config.h"
#include "jlstream.h"
#include "effects/user_effects_adj.h"
#include "node_param_update.h"
#include "a2dp_player.h"
/* #include "le_audio_player.h" */
#include "audio_cvp.h"
#if USER_TOOL_EFFECT_ANC_ENABLE
#include "audio_anc_includes.h"
#endif

#define LOG_TAG_CONST EFFECTS
#define LOG_TAG     "[EFFECTS_ADJ]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DUMP_ENABLE
#define LOG_DEBUG_ENABLE
#include "debug.h"

#if TCFG_CFG_TOOL_ENABLE

#if defined(TCFG_CFG_USER_EFF_ADJUST_ENABLE)&& TCFG_CFG_USER_EFF_ADJUST_ENABLE

#if 1
#define user_eff_log printf
#else
#define user_eff_log(...)
#endif

//全局参数保存
#if USER_TOOL_EFFECT_AI_NOISE_ENABLE
u8 user_ai_noise_suppressor_param[USER_PARAM_LEN_AI_NOISE_SUPPRESSOR] = {0};
#endif
#if USER_TOOL_EFFECT_MIC_LISTEN_ENABLE
u8 user_mic_listen_param[USER_PARAM_LEN_MIC_LISTEN] = {0};
#endif
#if USER_TOOL_EFFECT_VOICE_CHANGER_ENABLE
u8 user_voice_changer_param[USER_PARAM_LEN_VOICE_CHANGER] = {0};
#endif
#if USER_TOOL_EFFECT_MUSIC_BRIGHT_ENABLE
u8 user_music_bright_param[USER_PARAM_LEN_MUSIC_BRIGHT] = {0};
#endif
#if USER_TOOL_EFFECT_VIRTUAL_BASS_ENABLE
u8 user_virtual_bass_param[USER_PARAM_LEN_VIRTUAL_BASS] = {0};
#endif
#if USER_TOOL_EFFECT_SMART_VOL_ENABLE
u8 user_smart_vol_param[USER_PARAM_LEN_SMART_VOL] = {0};
#endif
#if USER_TOOL_EFFECT_VOICE_CLEAR_ENABLE
u8 user_voice_clear_param[USER_PARAM_LEN_VOICE_CLEAR] = {0};
#endif
#if USER_TOOL_EFFECT_VIRTUAL_SURROUND_ENABLE
u8 user_virtual_surround_param[USER_PARAM_LEN_VIRTUAL_SURROUND] = {0};
#endif
#if USER_TOOL_EFFECT_EFF_MODE_ENABLE
u8 user_eff_mode_param[USER_PARAM_LEN_EFF_MODE] = {0};
#endif
#if USER_TOOL_EFFECT_ANC_ENABLE
u8 user_anc_param[USER_PARAM_LEN_ANC] = {0};
#endif

void user_eff_param_init()
{
    struct user_effects_online_adjust *p;
    list_for_user_eff_online_adjust_target(p) {
        if (p && p->eff_param_init) {
            p->eff_param_init();
        }
    }
}

u32 user_multi_param_len_get()
{
    u32 multi_param_len = 0;
    struct user_effects_online_adjust *p;
    list_for_user_eff_online_adjust_target(p) {
        if (p && p->uuid && p->param_len && p->param) {
            multi_param_len += (p->param_len + 3); //2byte uuid + 1byte len + param_len
        }
    }
    return multi_param_len;
}

void user_multi_param_packet_fill(u8 *packet)
{
    u32 i = 0;
    struct user_effects_online_adjust *p;
    list_for_user_eff_online_adjust_target(p) {
        if (p && p->uuid && p->param_len && p->param) {
            memcpy(&packet[i], &p->uuid, 2);                //2byte uuid
            memcpy(&packet[i + 2], &p->param_len, 1);       //1byte len
            memcpy(&packet[i + 3], p->param, p->param_len); //data
            i += (p->param_len + 3);
        }
    }
}

void user_multi_param_packet_read(u8 *packet)
{
    u32 i = 0;
    struct user_effects_online_adjust *p;
    list_for_user_eff_online_adjust_target(p) {
        if (p && p->uuid && p->param_len && p->param) {
            p->eff_handler(&packet[i + 3], p->param_len);
            i += (p->param_len + 3);
        }
    }
}

void user_all_music_effect_update()
{
    //所有音效的参数更新
    struct user_effects_online_adjust *p;
    list_for_user_eff_online_adjust_target(p) {
        if (p && p->uuid && p->param_len && p->param && p->mode != USER_TOOL_EFFECTS_MIC) {
            p->eff_handler(p->param, p->param_len);
        }
    }
}

void user_all_mic_effect_update()
{
    //所有音效的参数更新
    struct user_effects_online_adjust *p;
    list_for_user_eff_online_adjust_target(p) {
        if (p && p->uuid && p->param_len && p->param && p->mode == USER_TOOL_EFFECTS_MIC) {
            p->eff_handler(p->param, p->param_len);
        }
    }
}

#if USER_TOOL_EFFECT_EQ_ENABLE
void user_eq_online_update(void *par, unsigned int len)
{
    char name[16] = {0};
    memcpy(name, par, 16);
    log_debug("eq_online_name:%s\n", par);
    char *addr = (char *)par;
    int *data = (int *)&addr[16];
    if (data[0] == EQ_SPECIAL_CMD) { //type bypass global_gain  sen_num
        int is_bypass = data[1];
        float global_gain;
        memcpy(&global_gain, &data[2], 4);//总增益是浮点
        int seg_num = data[3];
        log_debug("is_bypass %d\n", is_bypass);

        //cppcheck-suppress  invalidPointerCast
        log_debug("global_gain 0x%x\n", *(int *)&global_gain);
        log_debug("seg_num %d\n", seg_num);

        u8 nsection = eq_get_table_nsection(EQ_MODE_CUSTOM);
        if (seg_num > nsection)	{
            //用户段数比默认的10段更大，需将eq_config.c文件内eq的自定义表调到对应的段数
            //(自定义表指的是：struct eq_seg_info eq_tab_custom[])
            log_error("user_eq section %d > %d error\n", seg_num, nsection);
        }
        cur_eq_set_bypass(is_bypass);

        set_global_gain(EQ_MODE_CUSTOM, global_gain);
    } else if (data[0] == EQ_SPECIAL_SEG_CMD) { //type seg[n]
        struct eq_seg_info *src_seg = (struct eq_seg_info *)&data[1];
        int tar_size = len - 16; // uuid name
        u8 nsection = eq_get_table_nsection(EQ_MODE_CUSTOM);
        for (int i = 0; i < nsection; i++) {
            if (tar_size >= sizeof(struct eq_seg_info)) {
                if (src_seg[i].index < nsection) {
                    struct eq_seg_info *seg = eq_mode_get_seg(EQ_MODE_CUSTOM, src_seg[i].index);//获取某段eq系数地址
                    memcpy(seg, &src_seg[i], sizeof(struct eq_seg_info));
                    log_debug("multi soure idx:%d, iir:%d, freq:%d, gain:0x%08x, q:0x%08x ", seg->index, seg->iir_type, seg->freq, *(int *)&seg->gain, *(int *)&seg->q);
                } else {
                    log_error("cur eq idx error %d, %d\n", src_seg[i].index, nsection);
                }

                tar_size -= sizeof(struct eq_seg_info);
            }
        }
        eq_mode_set(EQ_MODE_CUSTOM);//设置更新系数
    }
}

REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_eq) = {
    .uuid = NODE_UUID_EQ,
    .eff_handler = user_eq_online_update,
    .eff_param_init = NULL,
    .param_len = 0,
    .param = NULL,
};
#endif


#if USER_TOOL_EFFECT_AI_NOISE_ENABLE
static void user_ai_noise_suppressor_online_update(void *par, unsigned int len)
{
    //参数长度检查
    ASSERT(len == USER_PARAM_LEN_AI_NOISE_SUPPRESSOR);
    memcpy(&user_ai_noise_suppressor_param, par, len);
    u8 *data = (u8 *)user_ai_noise_suppressor_param;
    u8 on = data[0];
    user_eff_log("user_ai_noise_suppressor on/off: %d\n", on);
#if USER_TOOL_PARAM_UPDATE
    //单mic dns开关
    audio_cvp_ioctl(CVP_NS_SWITCH, on, NULL);
#endif
}
static void user_ai_noise_suppressor_param_init()
{
    u8 is_bypass = 1;

    user_ai_noise_suppressor_param[0] = !is_bypass;
}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_ai_noise_suppressor) = {
    .mode = USER_TOOL_EFFECTS_MIC,
    .uuid = USER_UUID_AI_NOISE_SUPPRESSOR,
    .eff_handler = user_ai_noise_suppressor_online_update,
    .eff_param_init = user_ai_noise_suppressor_param_init,
    .param_len = USER_PARAM_LEN_AI_NOISE_SUPPRESSOR,
    .param = user_ai_noise_suppressor_param,
};
#endif

#if USER_TOOL_EFFECT_MIC_LISTEN_ENABLE
static void user_mic_listen_online_update(void *par, unsigned int len)
{
    ASSERT(len == USER_PARAM_LEN_MIC_LISTEN);
    memcpy(&user_mic_listen_param, par, len);
    u8 *data = (u8 *)user_mic_listen_param;
    u8 on = data[0];
    user_eff_log("user_mic_listen on/off: %d\n", on);
}
static void user_mic_listen_param_init()
{
    u8 is_bypass = 1;

    user_mic_listen_param[0] = !is_bypass;
}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_mic_listen) = {
    .mode = USER_TOOL_EFFECTS_MIC,
    .uuid = USER_UUID_MIC_LISTEN,
    .eff_handler = user_mic_listen_online_update,
    .eff_param_init = user_mic_listen_param_init,
    .param_len = USER_PARAM_LEN_MIC_LISTEN,
    .param = user_mic_listen_param,
};
#endif

#if USER_TOOL_EFFECT_VOICE_CHANGER_ENABLE
static void user_voice_changer_online_update(void *par, unsigned int len)
{
    ASSERT(len == USER_PARAM_LEN_VOICE_CHANGER);
    memcpy(&user_voice_changer_param, par, len);
    u8 *data = (u8 *)user_voice_changer_param;
    u8 on = data[0];
    u8 mode = data[1];
    user_eff_log("user_voice_changer on/off: %d, mode: %d\n", on, mode);
#if USER_TOOL_PARAM_UPDATE
    //不同模式的变声使用不同的cfg_index实现
    u8 cfg_index = 0;
    switch (mode) {
    case 5: //魔兽
        cfg_index = 0;
        break;
    case 6: //卡通
        cfg_index = 1;
        break;
    case 1: //男声
        cfg_index = 2;
        break;
    case 2: //女声
        cfg_index = 3;
        break;
    }
    int ret = voice_changer_update_parm_base(0, USER_NAME_VOICE_CHANGER, cfg_index, !on);
    user_eff_log("user_voice_changer_online_update %d\n", ret);
#endif
}
static void user_voice_changer_param_init()
{
    u8 is_bypass = 1;
    u8 mode = 0;

    user_voice_changer_param[0] = !is_bypass;
    user_voice_changer_param[1] = mode;
}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_voice_changer) = {
    .mode = USER_TOOL_EFFECTS_MIC,
    .uuid = USER_UUID_VOICE_CHANGER,
    .eff_handler = user_voice_changer_online_update,
    .eff_param_init = user_voice_changer_param_init,
    .param_len = USER_PARAM_LEN_VOICE_CHANGER,
    .param = user_voice_changer_param,
};
#endif

#if USER_TOOL_EFFECT_MUSIC_BRIGHT_ENABLE
static void user_music_bright_online_update(void *par, unsigned int len)
{
    ASSERT(len == USER_PARAM_LEN_MUSIC_BRIGHT);
    memcpy(&user_music_bright_param, par, len);
    u8 *data = (u8 *)user_music_bright_param;
    u8 strength = data[1];
    u8 on = data[0];
    user_eff_log("user_music_bright on/off: %d, strength: %d\n", on, strength);
#if USER_TOOL_PARAM_UPDATE
    //不同强度使用不同的EQ cfg_index实现
    eq_update_tab_base(0, USER_NAME_MUSIC_BRIGHT_EQ, strength, !on);
#endif
}
static void user_music_bright_param_init()
{
    u8 is_bypass = 1;
    u8 strength = 3;

    user_music_bright_param[0] = !is_bypass;
    user_music_bright_param[1] = strength;
}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_music_bright) = {
    .uuid = USER_UUID_MUSIC_BRIGHT,
    .eff_handler = user_music_bright_online_update,
    .eff_param_init = user_music_bright_param_init,
    .param_len = USER_PARAM_LEN_MUSIC_BRIGHT,
    .param = user_music_bright_param,
};
#endif

#if USER_TOOL_EFFECT_VIRTUAL_BASS_ENABLE
static void user_virtual_bass_online_update(void *par, unsigned int len)
{
    ASSERT(len == USER_PARAM_LEN_VIRTUAL_BASS);
    memcpy(&user_virtual_bass_param, par, len);
    u8 *data = (u8 *)user_virtual_bass_param;
    u8 on = data[0];
    u8 strength = data[1];
    u16 freq = (data[3] << 8) | data[2]; //小端
    user_eff_log("user_virtual_bass on/off: %d, strength: %d, freq: %d\n", on, strength, freq);
#if USER_TOOL_PARAM_UPDATE
    //直接对参数进行更新，[0,10]映射vbass参数的[0,100]，音效调试时具体确认
    virtual_bass_update_parm_base(0, USER_NAME_VBASS, 0, !on, strength * 10, freq);
#endif
}
static void user_virtual_bass_param_init()
{
    u8 is_bypass = 1;
    u8 strength = 2;
    u16 freq = 300;

    user_virtual_bass_param[0] = !is_bypass;
    user_virtual_bass_param[1] = strength;
    user_virtual_bass_param[2] = freq & 0xFF; //小端
    user_virtual_bass_param[3] = (freq >> 8) & 0xFF;
}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_virtual_bass) = {
    .uuid = USER_UUID_VIRTUAL_BASS,
    .eff_handler = user_virtual_bass_online_update,
    .eff_param_init = user_virtual_bass_param_init,
    .param_len = USER_PARAM_LEN_VIRTUAL_BASS,
    .param = user_virtual_bass_param,
};
#endif

#if USER_TOOL_EFFECT_SMART_VOL_ENABLE
static void user_smart_vol_online_update(void *par, unsigned int len)
{
    ASSERT(len == USER_PARAM_LEN_SMART_VOL);
    memcpy(&user_smart_vol_param, par, len);
    u8 *data = (u8 *)user_smart_vol_param;
    u8 on = data[0];
    u8 strength = data[1];
    u8 mode = data[2];
    user_eff_log("user_smart_vol on/off: %d, strength: %d, mode %d\n", on, strength, mode);
#if USER_TOOL_PARAM_UPDATE
    //直接对参数进行更新，智能音量需要放在音量控制器节点之前
    smart_vol_update_parm_base(0, USER_NAME_SMART_VOL, 0, !on, strength, mode);
#endif
}
static void user_smart_vol_param_init()
{
    u8 is_bypass = 1;
    u8 strength = 50;
    u8 mode = 0;

    user_smart_vol_param[0] = !is_bypass;
    user_smart_vol_param[1] = strength;
    user_smart_vol_param[2] = mode;
}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_smart_vol) = {
    .uuid = USER_UUID_SMART_VOL,
    .eff_handler = user_smart_vol_online_update,
    .eff_param_init = user_smart_vol_param_init,
    .param_len = USER_PARAM_LEN_SMART_VOL,
    .param = user_smart_vol_param,
};
#endif

#if USER_TOOL_EFFECT_VOICE_CLEAR_ENABLE
static void user_voice_clear_online_update(void *par, unsigned int len)
{
    ASSERT(len == USER_PARAM_LEN_VOICE_CLEAR);
    memcpy(&user_voice_clear_param, par, len);
    u8 *data = (u8 *)user_voice_clear_param;
    u8 on = data[0];
    u8 strength = data[1];
    u8 suppression = data[2];
    user_eff_log("user_voice_clear on/off: %d, strength: %d, suppression %d\n", on, strength, suppression);
#if USER_TOOL_PARAM_UPDATE
#endif
}
static void user_voice_clear_param_init()
{
    u8 is_bypass = 1;
    u8 strength = 5;
    u8 suppression = 10;

    user_voice_clear_param[0] = !is_bypass;
    user_voice_clear_param[1] = strength;
    user_voice_clear_param[2] = suppression;
}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_voice_clear) = {
    .uuid = USER_UUID_VOICE_CLEAR,
    .eff_handler = user_voice_clear_online_update,
    .eff_param_init = user_voice_clear_param_init,
    .param_len = USER_PARAM_LEN_VOICE_CLEAR,
    .param = user_voice_clear_param,
};
#endif

#if USER_TOOL_EFFECT_VIRTUAL_SURROUND_ENABLE
//判断是否在jlstream_start之前插入breaker
void user_virtual_surround_insert_breaker_before_start()
{
    u8 *data = (u8 *)user_virtual_surround_param;
    if (a2dp_player_runing()) {
        a2dp_player_breaker_mode(data[0],
                                 VSHP_BREAKER_SOURCE_NODE_UUID, VSHP_BREAKER_SOURCE_NODE_NAME,
                                 VSHP_BREAKER_TARGET_NODE_UUID, VSHP_BREAKER_TARGET_NODE_NAME);
    } else if (le_audio_player_runing()) {
        le_audio_player_breaker_mode(data[0],
                                     VSHP_BREAKER_SOURCE_NODE_UUID, VSHP_BREAKER_SOURCE_NODE_NAME,
                                     VSHP_BREAKER_TARGET_NODE_UUID, VSHP_BREAKER_TARGET_NODE_NAME);
    }
}

static void user_virtual_surround_online_update(void *par, unsigned int len)
{
    ASSERT(len == USER_PARAM_LEN_VIRTUAL_SURROUND);
    memcpy(&user_virtual_surround_param, par, len);
    u8 *data = (u8 *)user_virtual_surround_param;
    u8 on = data[0];
    u8 mode = data[1];
    u8 space = data[2];
    u8 test_mode = data[3];
    u32 source_location = (data[7] << 24) | (data[6] << 16) | (data[5] << 8) | data[4]; //小端
    user_eff_log("user_virtual_surround on/off: %d, mode: %d, space %d, test_state: %d, source_location: 0x%x\n",
                 on, mode, space, test_mode, source_location);
#if USER_TOOL_PARAM_UPDATE
    //该音效由多模块组成，通过jlstream_breaker进行开关切换
    if (a2dp_player_runing()) {
        a2dp_player_breaker_mode(on,
                                 VSHP_BREAKER_SOURCE_NODE_UUID, VSHP_BREAKER_SOURCE_NODE_NAME,
                                 VSHP_BREAKER_TARGET_NODE_UUID, VSHP_BREAKER_TARGET_NODE_NAME);
    } else if (le_audio_player_runing()) {
        le_audio_player_breaker_mode(on,
                                     VSHP_BREAKER_SOURCE_NODE_UUID, VSHP_BREAKER_SOURCE_NODE_NAME,
                                     VSHP_BREAKER_TARGET_NODE_UUID, VSHP_BREAKER_TARGET_NODE_NAME);
    }
#endif
}
static void user_virtual_surround_param_init()
{
    u8 is_bypass = 1;
    u8 mode = 0;
    u8 space = 0;
    u8 test_state = 0;
    u32 source_location = 0;

    user_virtual_surround_param[0] = !is_bypass;
    user_virtual_surround_param[1] = mode;
    user_virtual_surround_param[2] = space;
    user_virtual_surround_param[3] = test_state;
    user_virtual_surround_param[4] = source_location & 0xFF;
    user_virtual_surround_param[5] = (source_location >> 8) & 0xFF;
    user_virtual_surround_param[6] = (source_location >> 16) & 0xFF;
    user_virtual_surround_param[7] = (source_location >> 24) & 0xFF;

}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_virtual_surround) = {
    .uuid = USER_UUID_VIRTUAL_SURROUND,
    .eff_handler = user_virtual_surround_online_update,
    .eff_param_init = user_virtual_surround_param_init,
    .param_len = USER_PARAM_LEN_VIRTUAL_SURROUND,
    .param = user_virtual_surround_param,
};
#endif

#if USER_TOOL_EFFECT_EFF_MODE_ENABLE
static void user_eff_mode_online_update(void *par, unsigned int len)
{
    ASSERT(len == USER_PARAM_LEN_EFF_MODE);
    memcpy(&user_eff_mode_param, par, len);
    u8 *data = (u8 *)user_eff_mode_param;
    u8 mode = data[0];
    user_eff_log("user_eff_mode: %d\n", mode);
#if USER_TOOL_PARAM_UPDATE
    eq_update_tab_base(0, USER_NAME_EFF_MODE_EQ, mode, 0);
#endif
}
static void user_eff_mode_param_init()
{
    u8 mode = 0;

    user_eff_mode_param[0] = mode;
}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_eff_mode) = {
    .uuid = USER_UUID_EFF_MODE,
    .eff_handler = user_eff_mode_online_update,
    .eff_param_init = user_eff_mode_param_init,
    .param_len = USER_PARAM_LEN_EFF_MODE,
    .param = user_eff_mode_param,
};
#endif

#if USER_TOOL_EFFECT_MULTI_PARAM_ENABLE
static void user_multi_param_online_update(void *par, unsigned int len)
{
}
static void user_multi_param_param_init()
{
}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(user_multi_param) = {
    .uuid = USER_UUID_MULTI_PARAM,
    .eff_handler = user_multi_param_online_update,
    .eff_param_init = user_multi_param_param_init,
    .param_len = 0,
    .param = NULL,
};
#endif

#if USER_TOOL_EFFECT_ANC_ENABLE
static void user_anc_online_update(void *par, unsigned int len)
{
    ASSERT(len == USER_PARAM_LEN_ANC);
    memcpy(&user_anc_param, par, len);
    u8 *data = (u8 *)user_anc_param;
    u8 anc_mode = data[0]; //降噪关(1)，降噪开(2)，通透(3)
    u8 anc_type = data[1]; //环境自适应(1)，降噪浅(2)，降噪中(3)，降噪深(4)
    user_eff_log("user_anc mode: %d, type: %d\n", anc_mode, anc_type);
#if USER_TOOL_PARAM_UPDATE
    anc_mode_switch(anc_mode, 0);
    if (anc_mode == ANC_ON) {
        if (anc_type == 1) {
            audio_anc_env_adaptive_gain_open();
        } else if (anc_type == 2) {
            audio_anc_env_adaptive_gain_close();
            audio_anc_fade_ctr_set(ANC_FADE_MODE_USER, AUDIO_ANC_FDAE_CH_ALL, 4096); //具体降噪浅/中/深对应的ANC增益可自行配置[0,16384]
        } else if (anc_type == 3) {
            audio_anc_env_adaptive_gain_close();
            audio_anc_fade_ctr_set(ANC_FADE_MODE_USER, AUDIO_ANC_FDAE_CH_ALL, 8192);
        } else if (anc_type == 4) {
            audio_anc_env_adaptive_gain_close();
            audio_anc_fade_ctr_set(ANC_FADE_MODE_USER, AUDIO_ANC_FDAE_CH_ALL, 16384);
        }
    } else if (anc_mode == ANC_TRANSPARENCY) {
        audio_anc_env_adaptive_gain_close();
        audio_anc_fade_ctr_set(ANC_FADE_MODE_USER, AUDIO_ANC_FDAE_CH_ALL, 16384);
    }
#endif
}
static void user_anc_param_init()
{
    u8 anc_mode = 1; //降噪关(1)，降噪开(2)，通透(3)
    u8 anc_type = 4; //环境自适应(1)，降噪浅(2)，降噪中(3)，降噪深(4)
    user_anc_param[0] = anc_mode;
    user_anc_param[1] = anc_type;
}
REGISTER_USER_EFF_ONLINE_ADJUST_TARGET(anc_param) = {
    .uuid = USER_UUID_ANC_PARAM,
    .eff_handler = user_anc_online_update,
    .eff_param_init = user_anc_param_init,
    .param_len = USER_PARAM_LEN_ANC,
    .param = user_anc_param,
};
#endif

#endif
#endif
