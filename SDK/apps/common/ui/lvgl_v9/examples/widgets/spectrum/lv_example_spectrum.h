/**
 * @file lv_example_spectrum.h
 * @brief 音乐频谱控件（lv_spectrum）示例声明：5 种效果 + 共享的程序化模拟数据
 *
 * 与其它 LVGL 示例头一致：这里只放原型声明，不 include 头文件——由 lv_examples.h
 * 聚合时先引入 ../lvgl.h，再把本头加进来。编译开关（LV_USE_SPECTRUM && LV_BUILD_EXAMPLES）
 * 由各 .c 文件自行守卫。
 */
#ifndef LV_EXAMPLE_SPECTRUM_H
#define LV_EXAMPLE_SPECTRUM_H

#ifdef __cplusplus
extern "C" {
#endif

#if LV_USE_SPECTRUM

/*********************
 *      DEFINES
 *********************/

/* 频段数：与 lv_spectrum 控件上限一致（lvgl.h 已可见） */
#define LV_EXAMPLE_SPECTRUM_BANDS   LV_SPECTRUM_MAX_BANDS

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/*
 * 程序化模拟曲目：按 124BPM、3 分钟循环的"曲目"合成为 32 段电平（0..255）。
 * 不依赖真实音频输入，纯时间轴函数，可复现、可循环。
 * @param t_ms   曲目时间轴（毫秒），内部按 180s 循环
 * @param level  输出 32 段电平（0..255）
 */
void lv_example_spectrum_synth(int32_t t_ms, uint8_t level[LV_EXAMPLE_SPECTRUM_BANDS]);

/* 5 种效果的独立示例（各自创建对应 lv_spectrum 控件并演示一段模拟频谱） */
void lv_example_spectrum_dot(void);
void lv_example_spectrum_beam(void);
void lv_example_spectrum_ribbon(void);
void lv_example_spectrum_glow(void);
void lv_example_spectrum_wave(void);

#endif /* LV_USE_SPECTRUM */

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /* LV_EXAMPLE_SPECTRUM_H */
