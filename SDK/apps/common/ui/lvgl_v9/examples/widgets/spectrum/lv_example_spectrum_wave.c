/**
 * @file lv_example_spectrum_wave.c
 * @brief 音频波形示例：单条极细暗灰蓝示波器折线，带高频毛刺与偶发尖峰
 */
#include "../../lv_examples.h"
#include "lv_example_spectrum.h"
#if LV_USE_SPECTRUM && LV_BUILD_EXAMPLES

#define REFRESH_MS   50

static lv_obj_t *spectrum;
static int32_t track_ms;

static void timer_cb(lv_timer_t *timer)
{
    uint8_t level[LV_EXAMPLE_SPECTRUM_BANDS];

    LV_UNUSED(timer);
    if (!lv_obj_is_valid(spectrum)) {   /* 控件可能已被删除，防野指针 */
        return;
    }
    track_ms += REFRESH_MS;
    lv_example_spectrum_synth(track_ms, level);
    lv_spectrum_set_data(spectrum, level, LV_EXAMPLE_SPECTRUM_BANDS);
}

void lv_example_spectrum_wave(void)
{
    spectrum = lv_spectrum_create(lv_screen_active(), LV_SPECTRUM_STYLE_WAVE);
    lv_obj_set_size(spectrum, lv_pct(90), lv_pct(60));
    lv_obj_center(spectrum);
    lv_timer_create(timer_cb, REFRESH_MS, NULL);
}

#endif
