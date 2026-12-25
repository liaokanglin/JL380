/**
 * @file lv_example_spectrum_beam.c
 * @brief 声浪光柱示例：冰青细光纤纺锤 + 上下镜像 + 中心亮轴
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

void lv_example_spectrum_beam(void)
{
    spectrum = lv_spectrum_create(lv_screen_active(), LV_SPECTRUM_STYLE_BEAM);
    lv_obj_set_size(spectrum, lv_pct(90), lv_pct(60));
    lv_obj_center(spectrum);
    lv_timer_create(timer_cb, REFRESH_MS, NULL);
}

#endif
