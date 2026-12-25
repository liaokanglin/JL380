#ifndef __GPU_VECTOR_DRAW_H__
#define __GPU_VECTOR_DRAW_H__

#include "ui_core.h"
#include "ui_draw/ui_ring.h"
#include "ui_draw/ui_bar.h"
#include "ui_draw/ui_linemeter.h"
#include "ui_draw/ui_arbirect.h"
#include "ui_draw/ui_line.h"
#include "ui_draw/ui_poly.h"
#include "ui_draw/ui_figure.h"
#include "gpu_buf_manager.h"
#include "gpu.h"
#include "ui_color.h"

/* 线宽默认值: GPU 矢量绘制下 1px 细线会发虚, 默认给 2px */
#define DRAW_LINE_DEFAULT_WIDTH  2

/* 圆环仿射/透视变换模式 */
enum {
    GPU_RING_TRANS_NONE        = 0, /**< 不变换(默认, 与未扩展前的行为一致) */
    GPU_RING_TRANS_AFFINE      = 1, /**< 仿射变换(缩放+旋转) */
    GPU_RING_TRANS_PERSPECTIVE = 2, /**< 透视变换(缩放+旋转+摄像机) */
};

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 圆环变换参数
 *
 * 参照 gpu_demo 的 GPU_DEMO_RADIAL_ANGLE_GRAD_AFF / GPU_DEMO_FILL_PATH_AFFINE(仿射) 与
 * GPU_DEMO_RADIAL_ANGLE_GRAD_PER   / GPU_DEMO_FILL_PATH_PERSPECTIVE(透视) 实现。
 * 变换以绘制区域(draw)为中心: 缩放围绕 draw 中心, 旋转中心取缩放后的 draw 中心。
 */
/* ------------------------------------------------------------------------------------*/
struct gpu_ring_trans {
    u32   mode;     /**< 变换模式, 取值见 GPU_RING_TRANS_xxx */
    float scale;    /**< 缩放倍率(仿射/透视共用), <=0 时按 1.0 处理 */
    float angle;    /**< 旋转角度, 单位度(仿射/透视共用) */
    float distance; /**< 透视视距(仅透视有效), <=0 时取默认 1.0 */
    float fovx;     /**< 透视 X 视场角(仅透视有效), <=0 时取默认 90 */
    float fovy;     /**< 透视 Y 视场角(仅透视有效), <=0 时取默认 90 */
};


/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw GPU 矢量绘制统一入口
 *
 * 按 id 将 priv 解释为对应的图形参数结构体, 转换为 GPU 任务提交。
 * 所有 gpu_vector_* 接口最终都汇聚到此函数。
 *
 * 注意:
 * - buf 与 cb 当前未使用(保留以对齐 ui_draw 的调用形式), 传 NULL 即可
 * - x/y/width/height 仅部分分支使用(如 FILL_RECT), 其余分支使用 priv 内的坐标
 * - priv_len 用于判定 priv 的实际长度: 对含末尾追加字段的结构体(如 gpu_vec_ring_info
 *   的 trans), 长度不足时按旧版本处理, 保证新旧调用方兼容
 *
 * @param dc 绘制上下文
 * @param buf 屏显 buffer(未使用, 传 NULL)
 * @param x 绘制区域左上角X坐标
 * @param y 绘制区域左上角Y坐标
 * @param width 绘制区域宽度
 * @param height 绘制区域高度
 * @param cb 自定义绘制回调(未使用, 传 NULL)
 * @param priv 图形参数, 具体类型由 id 决定
 * @param priv_len priv 的字节长度, 通常传 sizeof(对应结构体)
 * @param id 绘制类型, 见 ui_figure.h 的 DRAW_xxx
 * @return 0
 */
/* ------------------------------------------------------------------------------------*/
int gpu_vector_draw(struct draw_context *dc, u8 *buf, int x, int y, int width, int height, void *cb, void *priv, int priv_len, int id);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_line 绘制直线(默认线宽)
 *
 * 线宽固定为 DRAW_LINE_DEFAULT_WIDTH(2px), 需要指定线宽请用 gpu_vector_draw_line_width。
 * 颜色按不透明处理(alpha = 0xff)。
 *
 * @param _dc 显示上下文
 * @param x0 直线起点X坐标
 * @param y0 直线起点Y坐标
 * @param x1 直线终点X坐标
 * @param y1 直线终点Y坐标
 * @param color 直线颜色(RGB565)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_line(void *_dc, int x0, int y0, int x1, int y1, int color);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_line_width 绘制指定线宽的直线
 *
 * @param _dc 显示上下文
 * @param x0 直线起点X坐标
 * @param y0 直线起点Y坐标
 * @param x1 直线终点X坐标
 * @param y1 直线终点Y坐标
 * @param line_width 线宽(像素), <=0 时按默认线宽处理
 * @param color 直线颜色(RGB565)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_line_width(void *_dc, int x0, int y0, int x1, int y1, int line_width, int color);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_line_by_angle 绘制带角度的直线
 *
 * 以 (x, y) 为起点, 沿 angle 方向延伸 length 长度。
 * 线宽固定为 DRAW_LINE_DEFAULT_WIDTH。
 *
 * @param _dc 显示上下文
 * @param x 起点X坐标
 * @param y 起点Y坐标
 * @param length 直线长度(像素), <=0 时不绘制
 * @param angle 直线角度(度)
 * @param color 直线颜色(RGB565)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_line_by_angle(void *_dc, int x, int y, int length, int angle, int color);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_rect 绘制矩形边框(非填充)
 *
 * 仅绘制边框, 不填充内部。填充矩形请用 gpu_vector_fill_rect(支持透明度);
 * 圆角矩形或指定边框宽度请用 gpu_vector_draw_airrect_border。
 *
 * @param _dc 显示上下文
 * @param x 矩形左上角X坐标
 * @param y 矩形左上角Y坐标
 * @param width 矩形宽度
 * @param height 矩形高度
 * @param color 边框颜色(RGB565)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_rect(void *_dc, int x, int y, int width, int height, int color);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_alpha_ring 绘制带透明度的圆环
 *
 * @param _dc 显示上下文
 * @param x 圆心X坐标
 * @param y 圆心Y坐标
 * @param radius_big 圆形外径
 * @param radius_small 圆形内径
 * @param color 圆环颜色(RGB565)
 * @param alpha 透明度(0-255, 0 全透明 / 255 不透明)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_alpha_ring(void *_dc, int x, int y, int radius_big, int radius_small, int color, u8 alpha);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_ring 绘制圆环/圆弧(不变换)
 *
 * 在 [angle_begin, angle_end] 角度范围内, 按 percent 百分比绘制圆弧;
 * 当 angle_end - angle_begin 为 360 且 percent 为 100 时绘制整圆。
 * 需要仿射/透视变换请用 gpu_vector_draw_ring_trans。
 *
 * 约束: radius_small <= radius_big, angle_begin <= angle_end, 不满足时触发 ASSERT;
 * percent 超出 [0, 100] 时直接返回, 不做绘制。
 *
 * @param _dc 显示上下文
 * @param x 圆心X坐标
 * @param y 圆心Y坐标
 * @param radius_big 外半径
 * @param radius_small 内半径
 * @param angle_begin 起始角度(度)
 * @param angle_end 结束角度(度)
 * @param color 圆环颜色(RGB565)
 * @param percent 绘制百分比(0-100)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_ring(void *_dc, int x, int y, int radius_big, int radius_small, int angle_begin, int angle_end, int color, int percent);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_ring_trans 绘制带仿射/透视变换的圆环
 *
 * 在 ui_draw_ring 的基础上增加仿射(缩放+旋转)/透视(缩放+旋转+摄像机)变换。
 * 变换以绘制区域(draw)为中心: 缩放围绕 draw 中心, 旋转中心取缩放后的 draw 中心。
 * trans->mode == GPU_RING_TRANS_NONE 时与 ui_draw_ring 完全一致。
 *
 * @param _dc 显示上下文
 * @param x 圆心X坐标
 * @param y 圆心Y坐标
 * @param radius_big 圆形外径
 * @param radius_small 圆形内径
 * @param angle_begin 起始角度(度)
 * @param angle_end 结束角度(度)
 * @param color 圆环颜色(RGB565)
 * @param percent 绘制百分比(0-100)
 * @param trans 变换参数, 见 struct gpu_ring_trans; 传 NULL 表示不变换
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_ring_trans(void *_dc, int x, int y, int radius_big, int radius_small,
                                int angle_begin, int angle_end, int color, int percent,
                                const struct gpu_ring_trans *trans);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_bar 绘制进度条
 *
 * 颜色按 ARGB8565 解析(高 8 位为透明度, 低 16 位为 RGB565)。
 * 需要以独立参数传入透明度请用 gpu_vector_draw_alpha_bar。
 *
 * @param _dc 显示上下文
 * @param x 进度条左上角X坐标
 * @param y 进度条左上角Y坐标
 * @param width 进度条宽度
 * @param height 进度条高度
 * @param color 前景色(ARGB8565, 高 8 位为透明度)
 * @param percent 进度百分比(0-100)
 * @param wait_sync 保留参数, 当前 GPU 矢量实现未使用(对齐旧 draw_bar 接口)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_bar(void *_dc, int x, int y, int width, int height, int color, int percent, int wait_sync);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_airrect 绘制圆角填充矩形
 *
 * 只填充内部, 不画边框。需要边框请用 gpu_vector_draw_airrect_border。
 *
 * @param _dc 显示上下文
 * @param x 矩形左上角X坐标
 * @param y 矩形左上角Y坐标
 * @param width 矩形宽度
 * @param height 矩形高度
 * @param color 填充颜色(RGB565)
 * @param radius 圆角半径
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_airrect(void *_dc, int x, int y, int width, int height, int color, int radius);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_airrect_border 绘制圆角矩形边框
 *
 * 只画边框, 不填充内部。
 *
 * @param _dc 显示上下文
 * @param x 矩形左上角X坐标
 * @param y 矩形左上角Y坐标
 * @param width 矩形宽度
 * @param height 矩形高度
 * @param color 边框颜色(RGB565)
 * @param radius 圆角半径
 * @param border_width 边框宽度(像素)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_airrect_border(void *_dc, int x, int y, int width, int height, int color, int radius, int border_width);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_alpha_bar 绘制带透明度的进度条
 *
 * 与 gpu_vector_draw_bar 的区别是颜色带 alpha 通道(ARGB8565, 高 8 位为透明度)。
 *
 * @param _dc 显示上下文
 * @param x 进度条左上角X坐标
 * @param y 进度条左上角Y坐标
 * @param width 进度条宽度
 * @param height 进度条高度
 * @param color 前景色(RGB565)
 * @param percent 进度百分比(0-100)
 * @param alpha 透明度(0-255, 0 全透明 / 255 不透明)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_alpha_bar(void *_dc, int x, int y, int width, int height, int color, int percent, int alpha);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_linemeter 绘制表盘刻度尺(激活角度范围环带, GPU 直绘)
 *
 * @param _dc 显示上下文
 * @param info 表盘参数(见 linemeter_info_t), 含 coords_rect/style/min/max/cur_value/scale_angle 等
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_linemeter(void *_dc, const linemeter_info_t *info);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_circle 绘制实心圆
 *
 * @param _dc 显示上下文
 * @param x 圆心X坐标
 * @param y 圆心Y坐标
 * @param radius 圆半径
 * @param color 填充颜色(RGB565)
 * @param alpha 透明度(0-255, 0 全透明 / 255 不透明)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_circle(void *_dc, int x, int y, int radius, int color, u8 alpha);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_curve_grad 绘制平滑曲线渐变图(GPU 矢量绘制版本)
 *
 * 与纹理版 ui_draw_curve_grad 参数完全一致, 区别是直接用矢量 path + 线性渐变任务渲染,
 * 放大不失真, 且无需每帧生成 A8 位图缓存; 渐变方向为整体竖直渐变(非逐列跟随曲线)。
 *
 * @param _dc 显示上下文
 * @param x 绘制x坐标
 * @param y 绘制y坐标
 * @param width 绘制宽度
 * @param height 绘制高度
 * @param points 离散点坐标列表(相对图形左上, x 必须递增)
 * @param points_num 离散点坐标数量
 * @param line_width 曲线描边宽度(<=0 时不描边)
 * @param color 绘制颜色(RGB565)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_curve_grad(void *_dc, int x, int y, int width, int height, struct cg_point *points, int points_num, int line_width, u32 color);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_poly_line 绘制平滑折线
 *
 * 按 points 顶点序列绘制首尾相接的折线, 拐角做平滑处理。
 * 与 gpu_vector_draw_curve_grad 的区别: 本接口只描边, 不做曲线下方的渐变填充。
 *
 * @param _dc 显示上下文
 * @param x 绘制区域左上角X坐标
 * @param y 绘制区域左上角Y坐标
 * @param width 绘制区域宽度
 * @param height 绘制区域高度
 * @param points 顶点坐标数组
 * @param points_num 顶点数量
 * @param line_width 线宽(像素)
 * @param color 线颜色(RGB565)
 */
/* ------------------------------------------------------------------------------------*/
void gpu_vector_draw_poly_line(void *_dc, int x, int y, int width, int height, ui_point_t *points, int points_num, int line_width, u32 color);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_draw_slidebar 绘制滑块条
 *
 * 先铺满背景条, 再按 percent 绘制前景条, 方向由 style 决定;
 * 内部调用 gpu_vector_draw_bar 两次(背景与前景的 percent 均传 100)。
 *
 * 约束: 水平方向需 width > height, 垂直方向需 height > width, 不满足时触发 ASSERT。
 *
 * @param dc 绘制上下文
 * @param fg_color 前景色(ARGB8565, 高 8 位为透明度)
 * @param bg_color 背景色(ARGB8565, 高 8 位为透明度)
 * @param percent 进度百分比(0-100)
 * @param x 左上角X坐标
 * @param y 左上角Y坐标
 * @param width 宽度
 * @param height 高度
 * @param style 方向样式, 见 SLIDEBAR_STYLE
 * @return 0
 */
/* ------------------------------------------------------------------------------------*/
int gpu_vector_draw_slidebar(struct draw_context *dc, u32 fg_color, u32 bg_color, int percent, int x, int y, int width, int height, SLIDEBAR_STYLE style);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief gpu_vector_fill_rect 直接提交矩形填充 GPU 任务
 *
 * 矩形填充的**唯一入口**。绕过 gpu_vector_draw 的分发, 直接构造并提交 GPU 任务
 * (实现在 ui_platform.c), 应用层与平台层均直接调用本接口。
 * 注意: 颜色为 ARGB8565, 需要不透明请传 (0xff << 24) | rgb565。
 * 任务类型随 dc->gpu_task_mode 选择: 透视模式提交投影变换任务, 否则提交普通填充任务。
 *
 * @param dc 绘制上下文
 * @param left 矩形左上角X坐标
 * @param top 矩形左上角Y坐标
 * @param width 矩形宽度
 * @param height 矩形高度
 * @param acolor 填充颜色(ARGB8565, 高 8 位为透明度)
 * @return 0
 */
/* ------------------------------------------------------------------------------------*/
int gpu_vector_fill_rect(struct draw_context *dc, int left, int top, int width, int height, u32 acolor);

#endif
