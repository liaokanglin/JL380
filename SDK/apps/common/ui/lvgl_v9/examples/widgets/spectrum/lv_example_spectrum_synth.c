/**
 * @file lv_example_spectrum_synth.c
 * @brief 程序化音乐频谱数据合成器（5 种 lv_spectrum 示例共用）
 *
 * 不是录音，而是按 124BPM 合成的 3 分钟"曲目"：
 *   - 底鼓（低频段）/ 军鼓（中频段）/ 踩镲（高频段）/ 五声音阶旋律（滑动频段）；
 *   - 8 个段落控制各声部开关与整体能量；
 *   - 全部由时间轴纯函数计算，同一时刻结果恒定，不占数据存储、可无限循环。
 */
#include "../../lv_examples.h"
#include "lv_example_spectrum.h"
#if LV_USE_SPECTRUM && LV_BUILD_EXAMPLES

/*********************
 *      DEFINES
 *********************/

#define SPEC_BANDS           LV_EXAMPLE_SPECTRUM_BANDS
#define SPEC_LEVEL_MAX       255

/* 曲目时长：3 分钟循环 */
#define SPEC_TRACK_MS        180000U
/* 124 BPM：一拍 484ms，八分音符 242ms */
#define SPEC_BEAT_MS         484U
#define SPEC_EIGHTH_MS       242U

/* 各声部满幅增益（电平 0~255，包络 0~1） */
#define SPEC_GAIN_KICK       320.0f
#define SPEC_GAIN_SNARE      300.0f
#define SPEC_GAIN_HAT        270.0f
#define SPEC_GAIN_MELODY     260.0f
#define SPEC_GAIN_AIR        40.0f     /* 宽频铺底：压低让谷更深、峰谷落差更大 */
#define SPEC_AIR_RAND_MIN    0.25f     /* 铺底随机起伏下限：谷底也保留一点空气感 */
#define SPEC_GAIN_SPARK      70.0f     /* 随机频段火花：偶发尖峰，打破"一片平均值"的观感 */

/* 底噪与抖动：柱高错落 */
#define SPEC_FLOOR_BASE      10.0f
#define SPEC_FLOOR_RAND      40.0f
#define SPEC_WOBBLE_BASE     0.62f
#define SPEC_WOBBLE_RAND     0.38f
#define SPEC_SPARK_PERIOD_MS 120U      /* 火花换批周期（与底噪同步） */

/* hash 混淆常数（splitmix32 变体），确定性伪随机 */
#define SPEC_HASH_MUL1       0x7feb352dU
#define SPEC_HASH_MUL2       0x846ca68bU
#define SPEC_BAND_HASH_STRIDE 2654435761U

/**********************
 *  STATIC DATA
 **********************/

typedef struct {
    uint16_t start_s;
    uint16_t end_s;
    uint8_t gain;         /* 段落整体能量（百分比） */
    uint8_t kick_beats;   /* 底鼓间隔拍数：1=每拍 2=隔拍 */
    uint8_t hat_en;       /* 是否开踩镲 */
    uint8_t melody_beats; /* 旋律音符间隔拍数 */
} spec_section_t;

/* 3 分钟 8 段式编曲：开头(0s)即满能量副歌，页面一进来就是大幅频谱。 */
static const spec_section_t SPEC_SECTIONS[] = {
    {   0,  16, 100, 1, 1, 1 },   /* 副歌：最满，开场即高潮 */
    {  16,  36,  92, 1, 1, 1 },
    {  36,  56,  70, 1, 1, 2 },
    {  56,  68,  45, 2, 1, 1 },   /* 短暂低谷 */
    {  68,  96,  85, 1, 1, 1 },
    {  96, 132, 100, 1, 1, 1 },
    { 132, 156,  60, 2, 1, 2 },
    { 156, 180,  90, 1, 1, 1 },
};
#define SPEC_SECTION_NUM  ((uint8_t)(sizeof(SPEC_SECTIONS) / sizeof(SPEC_SECTIONS[0])))

/* 底鼓能量分布：集中在 0~6 段（40~150Hz） */
static const uint8_t SPEC_KICK_PROFILE[SPEC_BANDS] = {
    100, 100, 95, 80, 60, 42, 28, 18,
    11, 7, 4, 2, 1, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
};

/* 军鼓能量分布：鼓腔 200~500Hz + 噪声 1~3kHz，峰值在 8~20 段 */
static const uint8_t SPEC_SNARE_PROFILE[SPEC_BANDS] = {
    0, 0, 0, 0, 0, 0, 8, 20,
    35, 50, 62, 72, 80, 86, 90, 92,
    90, 86, 80, 72, 62, 50, 38, 26,
    16, 10, 6, 4, 2, 1, 1, 0,
};

/* 踩镲能量分布：6~16kHz，即 21~31 段 */
static const uint8_t SPEC_HAT_PROFILE[SPEC_BANDS] = {
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 4, 8, 12,
    18, 26, 40, 55, 70, 82, 92, 100,
};

/* 宽频空气/泛音铺底，高频略高 */
static const uint8_t SPEC_AIR_PROFILE[SPEC_BANDS] = {
    30, 34, 38, 42, 46, 50, 54, 58,
    62, 66, 70, 73, 76, 79, 82, 85,
    87, 89, 91, 92, 93, 94, 95, 96,
    96, 95, 94, 92, 90, 88, 86, 82,
};

/* 每频段的固定"房间/乐器共振轮廓"（百分比，最低 48 不留死谷）：
 * 铺底和底噪都乘它 → 即使声部全静音，频谱也不平坦，峰谷一眼可见 */
static const uint8_t SPEC_BAND_SHAPE[SPEC_BANDS] = {
    80, 100, 60, 92, 48, 72, 98, 52,
    66, 94, 55, 78, 58, 88, 62, 100,
    50, 70, 95, 54, 84, 58, 97, 52,
    74, 56, 90, 60, 99, 54, 68, 86,
};

/* 旋律（A 小调五声音阶）音符所在频段，-1 为休止；32 步循环 */
static const int8_t SPEC_NOTE_BAND[32] = {
    13, -1, 15, 13, 18, -1, 17, 15,
    13, 11, 8, -1, 11, 13, 15, -1,
    17, 18, 20, 18, 15, -1, 13, 11,
    13, -1, 15, 17, -1, 20, 22, -1,
};
#define SPEC_NOTE_NUM  ((uint8_t)(sizeof(SPEC_NOTE_BAND) / sizeof(SPEC_NOTE_BAND[0])))

/* 单个音符在相邻频段上的扩散权重（以音符频段为中心，左右各 3 段） */
#define SPEC_NOTE_SPREAD   3
static const uint8_t SPEC_NOTE_SPREAD_W[2 * SPEC_NOTE_SPREAD + 1] = {
    6, 24, 72, 100, 72, 24, 6,
};

/* 32 点正弦表（Q15），用于慢速整体抖动 */
static const int16_t SPEC_SIN_TAB[32] = {
    0, 6393, 12540, 18205, 23170, 27245, 30274, 32138,
    32767, 32138, 30274, 27245, 23170, 18205, 12540, 6393,
    0, -6393, -12540, -18205, -23170, -27245, -30274, -32138,
    -32767, -32138, -30274, -27245, -23170, -18205, -12540, -6393,
};

/**********************
 *  STATIC FUNCTIONS
 **********************/

static uint32_t spec_hash32(uint32_t x)
{
    x ^= x >> 16;
    x *= SPEC_HASH_MUL1;
    x ^= x >> 15;
    x *= SPEC_HASH_MUL2;
    x ^= x >> 16;
    return x;
}

/* phase 为 Q16（0~65535 表示 0~360°），返回 Q15 正弦值 */
static int32_t spec_sine_q15(uint32_t phase)
{
    uint32_t idx = (phase >> 11) & 0x1f;
    int32_t frac = (int32_t)((phase >> 5) & 0x3f);   /* 6 bit 小数 */
    int32_t s0 = SPEC_SIN_TAB[idx];
    int32_t s1 = SPEC_SIN_TAB[(idx + 1) & 0x1f];

    return s0 + ((s1 - s0) * frac) / 64;
}

static const spec_section_t *spec_section_at(uint32_t t_ms)
{
    uint32_t sec = t_ms / 1000U;

    for (uint8_t i = 0; i < SPEC_SECTION_NUM; i++) {
        if (sec >= SPEC_SECTIONS[i].start_s && sec < SPEC_SECTIONS[i].end_s) {
            return &SPEC_SECTIONS[i];
        }
    }
    return &SPEC_SECTIONS[SPEC_SECTION_NUM - 1];
}

/* 底鼓包络：拍点触发，0.5 拍内二次衰减 */
static float spec_kick_env(const spec_section_t *sec, uint32_t t_ms)
{
    uint32_t beat = t_ms / SPEC_BEAT_MS;
    float x = (float)(t_ms % SPEC_BEAT_MS) / (float)SPEC_BEAT_MS;

    if (sec->kick_beats == 2 && (beat & 1U)) {
        return 0.0f;
    }
    if (x >= 0.5f) {
        return 0.0f;
    }
    return (1.0f - 2.0f * x) * (1.0f - 2.0f * x);
}

/* 军鼓包络：每小节第 2、4 拍触发，衰减比底鼓略长 */
static float spec_snare_env(uint32_t t_ms)
{
    uint32_t beat = t_ms / SPEC_BEAT_MS;
    float x = (float)(t_ms % SPEC_BEAT_MS) / (float)SPEC_BEAT_MS;

    if ((beat & 3U) != 1U && (beat & 3U) != 3U) {
        return 0.0f;
    }
    if (x >= 0.6f) {
        return 0.0f;
    }
    return (1.0f - x / 0.6f) * (1.0f - x / 0.6f);
}

/* 踩镲包络：八分音符触发，三次方快速衰减；正拍重、反拍轻 */
static float spec_hat_env(uint32_t t_ms)
{
    uint32_t eighth = t_ms / SPEC_EIGHTH_MS;
    float x = (float)(t_ms % SPEC_EIGHTH_MS) / (float)SPEC_EIGHTH_MS;
    float accent;

    if (x >= 0.5f) {
        return 0.0f;
    }
    accent = (eighth & 1U) ? 0.6f : 1.0f;
    x = 1.0f - 2.0f * x;
    return accent * x * x * x;
}

/* 旋律包络与当前音符频段：音符间隔由段落决定，-1 表示休止 */
static float spec_melody_env(const spec_section_t *sec, uint32_t t_ms, int32_t *out_band)
{
    uint32_t step_ms = (uint32_t)sec->melody_beats * SPEC_BEAT_MS;
    uint32_t step = t_ms / step_ms;
    float x = (float)(t_ms % step_ms) / (float)step_ms;
    float q;

    *out_band = SPEC_NOTE_BAND[step % SPEC_NOTE_NUM];
    if (*out_band < 0) {
        return 0.0f;
    }
    if (x < 0.12f) {
        return x / 0.12f;       /* 0~0.12 起音 */
    }
    q = 1.0f - (x - 0.12f) / 0.88f;
    return q * q;
}

static float spec_clampf(float v, float lo, float hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_example_spectrum_synth(int32_t t_ms, uint8_t level[LV_EXAMPLE_SPECTRUM_BANDS])
{
    uint32_t t = (uint32_t)t_ms % SPEC_TRACK_MS;
    const spec_section_t *sec = spec_section_at(t);
    float kick = spec_kick_env(sec, t);
    float snare = spec_snare_env(t);
    float hat = sec->hat_en ? spec_hat_env(t) : 0.0f;
    int32_t note_band = -1;
    float melody = spec_melody_env(sec, t, &note_band);
    float sec_gain = (float)sec->gain / 100.0f;
    uint32_t noise_seed = t / SPEC_SPARK_PERIOD_MS;
    /* 5 秒周期抖动相位（先乘再除，避免阶跃） */
    uint32_t wobble_phase = (uint32_t)(((uint64_t)t << 16) / 5000U);

    for (uint32_t b = 0; b < SPEC_BANDS; b++) {
        float shape = (float)SPEC_BAND_SHAPE[b] / 100.0f;   /* 固定峰谷轮廓 */
        float v = SPEC_FLOOR_BASE * shape;
        float wobble;
        int32_t band_ofs = (int32_t)b - note_band;

        /* 每频段独立随机底：相邻频段错落，柱高差别大（像真实频谱的杂乱谷）。
         * 噪声与铺底都乘 shape → 深坑频段始终压得低，高台频段始终跳出来。 */
        {
            uint32_t h1 = spec_hash32(b * SPEC_BAND_HASH_STRIDE + noise_seed);
            uint32_t h2 = spec_hash32(b * 40503U + noise_seed);
            uint32_t h3 = spec_hash32(b * 2246822519U + noise_seed / 2U);   /* 慢一拍的火花种子 */

            v += (float)(h1 % 1000U) * 0.001f * SPEC_FLOOR_RAND * shape;
            v += SPEC_GAIN_AIR * ((float)SPEC_AIR_PROFILE[b] / 100.0f) * shape *
                 (SPEC_AIR_RAND_MIN + (1.0f - SPEC_AIR_RAND_MIN) * ((float)(h2 % 1000U) * 0.001f));

            /* 随机火花：约 1/4 频段拿到一记较高中频能量，随 h3 在高/低之间跳 → 峰谷强烈交替 */
            if ((h3 & 3U) == 0U) {
                v += SPEC_GAIN_SPARK * ((float)((h3 >> 8) & 0xFFU) / 255.0f) * shape;
            }
        }
        v += kick * sec_gain * SPEC_GAIN_KICK * ((float)SPEC_KICK_PROFILE[b] / 100.0f);
        v += snare * sec_gain * SPEC_GAIN_SNARE * ((float)SPEC_SNARE_PROFILE[b] / 100.0f);
        v += hat * sec_gain * SPEC_GAIN_HAT * ((float)SPEC_HAT_PROFILE[b] / 100.0f);
        if (note_band >= 0 && band_ofs >= -SPEC_NOTE_SPREAD && band_ofs <= SPEC_NOTE_SPREAD) {
            v += melody * sec_gain * SPEC_GAIN_MELODY *
                 ((float)SPEC_NOTE_SPREAD_W[band_ofs + SPEC_NOTE_SPREAD] / 100.0f);
        }

        wobble = SPEC_WOBBLE_BASE + SPEC_WOBBLE_RAND *
                 ((float)spec_sine_q15(wobble_phase + b * 2048U) / 32768.0f);
        level[b] = (uint8_t)spec_clampf(v * wobble, 0.0f, (float)SPEC_LEVEL_MAX);
    }
}

#endif /* LV_USE_SPECTRUM && LV_BUILD_EXAMPLES */
