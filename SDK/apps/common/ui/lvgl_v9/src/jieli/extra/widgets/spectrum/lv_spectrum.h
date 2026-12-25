/**
 * @file lv_spectrum.h
 * @brief 音乐频谱可视化控件：点阵 / 声浪光柱 / 流光声带 / 底部辉光 / 音频波形。
 *
 * 5 种风格均以 32 段电平数组为输入，组件只负责绘制、不持有定时器也不生成数据，
 * 由调用方周期性 set_data() 驱动刷新。
 */
#ifndef LV_SPECTRUM_H
#define LV_SPECTRUM_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../../../../../src/lv_conf_internal.h"

#if LV_USE_SPECTRUM

#include "../../../../../src/core/lv_obj.h"

/**********************
 *      DEFINES
 **********************/

/* 频段上限，set_data 的 n 不得超过此值 */
#define LV_SPECTRUM_MAX_BANDS  32

/**********************
 *      TYPEDEFS
 **********************/

/* 频谱风格，自带默认配色与形态，应用层无需设颜色 */
typedef enum {
    LV_SPECTRUM_STYLE_DOT = 0,    /**< 点阵频谱 */
    LV_SPECTRUM_STYLE_BEAM,       /**< 声浪光柱（150 根胶囊柱绕中线不对称生长 + 贯穿脊柱亮线） */
    LV_SPECTRUM_STYLE_RIBBON,     /**< 流光声带（6 条 S 形丝线，左红→右紫） */
    LV_SPECTRUM_STYLE_GLOW,       /**< 底部辉光（品红→紫渐变柱） */
    LV_SPECTRUM_STYLE_WAVE,       /**< 音频波形（示波器线） */
    LV_SPECTRUM_STYLE_NUM
} lv_spectrum_style_t;

/* 5 种效果的控件类（结构体定义在 private 头里） */
LV_ATTRIBUTE_EXTERN_DATA extern const lv_obj_class_t lv_spectrum_dot_class;
LV_ATTRIBUTE_EXTERN_DATA extern const lv_obj_class_t lv_spectrum_beam_class;
LV_ATTRIBUTE_EXTERN_DATA extern const lv_obj_class_t lv_spectrum_ribbon_class;
LV_ATTRIBUTE_EXTERN_DATA extern const lv_obj_class_t lv_spectrum_glow_class;
LV_ATTRIBUTE_EXTERN_DATA extern const lv_obj_class_t lv_spectrum_wave_class;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/* 按风格创建频谱控件（推荐入口）。越界按 DOT 处理。 */
lv_obj_t *lv_spectrum_create(lv_obj_t *parent, lv_spectrum_style_t style);

/* 取风格名称（如 "DOT"/"BEAM"），越界返回 "?"。 */
const char *lv_spectrum_style_name(lv_spectrum_style_t style);

/* 分风格直连入口，等价于 lv_spectrum_create(parent, 对应 STYLE)。 */
lv_obj_t *lv_spectrum_dot_create(lv_obj_t *parent);     /**< 点阵频谱 */
lv_obj_t *lv_spectrum_beam_create(lv_obj_t *parent);    /**< 声浪光柱 */
lv_obj_t *lv_spectrum_ribbon_create(lv_obj_t *parent);  /**< 流光声带 */
lv_obj_t *lv_spectrum_glow_create(lv_obj_t *parent);    /**< 底部辉光 */
lv_obj_t *lv_spectrum_wave_create(lv_obj_t *parent);    /**< 音频波形 */

/* 喂入频段电平（0~255），n 为频段数（1 ~ LV_SPECTRUM_MAX_BANDS）。 */
void lv_spectrum_set_data(lv_obj_t *obj, const uint8_t *levels, uint32_t n);

/* 光晕强度 0~255（0=最弱，255=最强；默认 230 ≈ 规格 0.9）。
 * 影响 DOT/BEAM/GLOW 的阴影与环境光、RIBBON 的丝线光晕；WAVE 忽略。 */
void lv_spectrum_set_glow(lv_obj_t *obj, uint8_t glow);

/* 静音/暂停：DOT/BEAM/GLOW 只保留状态线；RIBBON/WAVE 无此分支、照常绘制。 */
void lv_spectrum_set_silent(lv_obj_t *obj, bool silent);

/* 设置主题色（保留接口，当前各风格使用内置默认配色）。 */
void lv_spectrum_set_accent(lv_obj_t *obj, lv_color_t color);

#ifdef __cplusplus
}
#endif

#endif /* LV_USE_SPECTRUM */

#endif /* LV_SPECTRUM_H */
