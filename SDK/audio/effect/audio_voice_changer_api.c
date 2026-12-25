#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".audio_voice_changer_api.data.bss")
#pragma data_seg(".audio_voice_changer_api.data")
#pragma const_seg(".audio_voice_changer_api.text.const")
#pragma code_seg(".audio_voice_changer_api.text")
#endif

#include "jlstream.h"
#include "app_config.h"
#include "audio_voice_changer_api.h"

#if TCFG_VOICE_CHANGER_NODE_ENABLE

/*
 * 各模式的算法参数。数值均在 u8 范围内（见 audio_voice_changer_api.h
 * 中 40~255 的说明），使用字节存储可把参数表从 240 字节
 * （VOICECHANGER_PARM 步长 20 字节/项）压缩到 36 字节，行为不变。
 */
typedef struct {
    u8 effect_v;        // EFFECT_VOICECHANGE_xxx 效果类型
    u8 shiftv;          // 音高调节：40-250
    u8 formant_shift;   // 音色调节：40-250
} voice_changer_mode_parm;

/* 下标为 VOICE_CHANGER_MODE。 */
static const voice_changer_mode_parm s_voice_changer_parm[] = {
    {EFFECT_VOICECHANGE_PITCHSHIFT,   0,   0},  // VOICE_CHANGER_NONE（旁路）
    {EFFECT_VOICECHANGE_PITCHSHIFT, 130, 100},  // VOICE_CHANGER_UNCLE
    {EFFECT_VOICECHANGE_SPECTRUM,    56,  90},  // VOICE_CHANGER_GODDESS
    {EFFECT_VOICECHANGE_PITCHSHIFT,  50, 100},  // VOICE_CHANGER_BABY
    {EFFECT_VOICECHANGE_PITCHSHIFT,  75,  80},  // VOICE_CHANGER_MAGIC
    {EFFECT_VOICECHANGE_PITCHSHIFT, 160, 100},  // VOICE_CHANGER_MONSTER
    {EFFECT_VOICECHANGE_CARTOON,     60, 170},  // VOICE_CHANGER_DONALD_DUCK
    {EFFECT_VOICECHANGE_CARTOON,     50,  60},  // VOICE_CHANGER_MINIONS
    {EFFECT_VOICECHANGE_ROBORT,      70,  80},  // VOICE_CHANGER_ROBOT
    {EFFECT_VOICECHANGE_WHISPER,     70,  80},  // VOICE_CHANGER_WHISPER
    {EFFECT_VOICECHANGE_MELODY,      70,  80},  // VOICE_CHANGER_MELODY
    {EFFECT_VOICECHANGE_FEEDBACK,   150,  80},  // VOICE_CHANGER_FEEDBACK
};

void audio_voice_changer_mode_switch(u16 uuid, char *name, VOICE_CHANGER_MODE mode)
{
    voice_changer_param_tool_set cfg = {0};

    /*
     * mode 来自按键事件/工具数据。转为无符号后再比较，避免负数
     * 下标访问到参数表之前的内存。
     */
    if ((u32)mode >= ARRAY_SIZE(s_voice_changer_parm)) {
        return;
    }

    const voice_changer_mode_parm *parm = &s_voice_changer_parm[mode];
    cfg.is_bypass = (mode == VOICE_CHANGER_NONE);
    cfg.parm.effect_v = parm->effect_v;
    cfg.parm.shiftv = parm->shiftv;
    cfg.parm.formant_shift = parm->formant_shift;
    jlstream_set_node_param(uuid, name, &cfg, sizeof(cfg));
}
#endif
