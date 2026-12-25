#ifndef __USER_EFFECTS_ADJ_H_
#define __USER_EFFECTS_ADJ_H_

#define USER_TOOL_EFFECT_EQ_ENABLE                  1
#define USER_TOOL_EFFECT_AI_NOISE_ENABLE            0
#define USER_TOOL_EFFECT_MIC_LISTEN_ENABLE          0
#define USER_TOOL_EFFECT_VOICE_CHANGER_ENABLE       0
#define USER_TOOL_EFFECT_MUSIC_BRIGHT_ENABLE        0
#define USER_TOOL_EFFECT_VIRTUAL_BASS_ENABLE        1
#define USER_TOOL_EFFECT_SMART_VOL_ENABLE           0
#define USER_TOOL_EFFECT_VOICE_CLEAR_ENABLE         0
#define USER_TOOL_EFFECT_VIRTUAL_SURROUND_ENABLE    1
#define USER_TOOL_EFFECT_EFF_MODE_ENABLE            0
#define USER_TOOL_EFFECT_MULTI_PARAM_ENABLE         0
#define USER_TOOL_EFFECT_ANC_ENABLE                 0

#define USER_TOOL_EFFECTS_PARAM_GET         0x80        //游戏耳机工具下发的参数查询命令
#define USER_TOOL_EFFECTS_MUSIC             0           //music音效
#define USER_TOOL_EFFECTS_MIC               1           //mic音效

#define USER_TOOL_PARAM_UPDATE              1           //是否使能参数调节，配置为0仅打印参数不调节

#define USER_PARAM_LEN_AI_NOISE_SUPPRESSOR  1
#define USER_PARAM_LEN_MIC_LISTEN           1
#define USER_PARAM_LEN_VOICE_CHANGER        2
#define USER_PARAM_LEN_MUSIC_BRIGHT         2
#define USER_PARAM_LEN_VIRTUAL_BASS         4
#define USER_PARAM_LEN_SMART_VOL            3
#define USER_PARAM_LEN_VOICE_CLEAR          3
#define USER_PARAM_LEN_VIRTUAL_SURROUND     8
#define USER_PARAM_LEN_EFF_MODE             1
#define USER_PARAM_LEN_ANC                  2

#define USER_UUID_AI_NOISE_SUPPRESSOR       0x7001      //AI降噪
#define USER_UUID_MIC_LISTEN                0x9B11      //麦克风监听
#define USER_UUID_VOICE_CHANGER             0xB3E6      //魔幻音效
#define USER_UUID_MUSIC_BRIGHT              0x52BB      //音频明亮化
#define USER_UUID_VIRTUAL_BASS              0xECAE      //动态低频
#define USER_UUID_SMART_VOL                 0xEDA0      //智能音量
#define USER_UUID_VOICE_CLEAR               0x11EE      //人声清晰化
#define USER_UUID_VIRTUAL_SURROUND          0x1206      //虚拟环绕声
#define USER_UUID_EFF_MODE                  0x48E2      //音效模式
#define USER_UUID_MULTI_PARAM               0x836B      //多参数组合
#define USER_UUID_ANC_PARAM                 0xD1B7      //ANC

#define USER_NAME_DNS                       "ghs_dns"
#define USER_NAME_VOICE_CHANGER             "ghs_vchanger"
#define USER_NAME_MUSIC_BRIGHT_EQ           "ghs_eq"
#define USER_NAME_VBASS                     "ghs_vbass"
#define USER_NAME_SMART_VOL                 "ghs_sv"
#define USER_NAME_VIRTUAL_SURROUND_HP       "ghs_vshp"
#define USER_NAME_EFF_MODE_EQ               "ghs_eff_eq"

//虚拟环绕音jlstream breaker设置
#define VSHP_BREAKER_SOURCE_NODE_UUID       NODE_UUID_VBASS
#define VSHP_BREAKER_SOURCE_NODE_NAME       "ghs_vbass"
#define VSHP_BREAKER_TARGET_NODE_UUID       NODE_UUID_EQ
#define VSHP_BREAKER_TARGET_NODE_NAME       "MusicEqBt"

void user_eff_param_init();
u32 user_multi_param_len_get();
void user_multi_param_packet_fill(u8 *packet);
void user_multi_param_packet_read(u8 *packet);
void user_all_music_effect_update();
void user_all_mic_effect_update();
void user_virtual_surround_insert_breaker_before_start();

#endif
