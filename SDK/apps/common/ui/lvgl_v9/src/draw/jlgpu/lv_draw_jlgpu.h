#ifndef LV_DRAW_JLGPU_H
#define LV_DRAW_JLGPU_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#include "../../lv_conf_internal.h"
#include "../../jieli/common/gui/dyn/gui_dyn_gpu_lifetime.h"
#include "asm/eva_sfr.h"



#define BOOL_DEFINE_CONFLICT

#include "../../display/lv_display_private.h"
#include "../lv_image_decoder_private.h"
#include "../sw/lv_draw_sw.h"
#include "../lv_draw.h"
#include "../../misc/lv_types.h"
#include "src/draw/lv_draw_buf_private.h"
#include "src/draw/lv_draw_private.h"
#include "src/draw/sw/lv_draw_sw_private.h"
/*#include "../../../libs/jl_bin/lv_jl_bin.h"*/

#include "lv_draw_jlgpu_common.h"
#include "lv_draw_jlgpu_vec.h"

/*#include "asm/gpu/jlgpu.h"*/
/*#include "asm/jlgpu_driver.h"*/

/*********************
 *      DEFINES
 *********************/
/*#define JL_GPU2D ((JLGPU_SFR_TypeDef *)EVA_GPU)*/

/*#define MATH_SINF(x) sinf(x)*/
/*#define MATH_COSF(x) cosf(x)*/
/*#define MATH_SQRTF(x) sqrtf(x)*/

#define MATH_PI  3.14159265358979323846f
#define MATH_HALF_PI 1.57079632679489661923f
#define MATH_TWO_PI 6.28318530717958647692f
#define DEG_TO_RAD 0.017453292519943295769236907684886f
#define RAD_TO_DEG 57.295779513082320876798154814105f

#define MATH_TANF(x) tanf(x)
#define MATH_SINF(x) sinf(x)
#define MATH_COSF(x) cosf(x)
#define MATH_ASINF(x) asinf(x)
#define MATH_ACOSF(x) acosf(x)
#define MATH_FABSF(x) fabsf(x)
#define MATH_SQRTF(x) sqrtf(x)
#define MATH_FLOORF(x) floorf(x)
#define MATH_CEILF(x) ceilf(x)

#define MATH_RADIANS(deg) ((deg) * DEG_TO_RAD)
#define MATH_DEGREES(rad) ((rad) * RAD_TO_DEG)

#define CLAMP_TO_ZERO(x) (((x) < 0) ? 0 : (x))

#if LV_COLOR_DEPTH == 8
#error "Can't use 2.5D GPU with LV_COLOR_DEPTH == 8"
#endif

#if LV_COLOR_DEPTH == 16
#define LV_GPU_COLOR_FORMAT JLGPU_FORMAT_RGB565
#elif LV_COLOR_DEPTH == 24
#define LV_GPU_COLOR_FORMAT JLGPU_FORMAT_RGB888
#elif LV_COLOR_DEPTH == 32
#define LV_GPU_COLOR_FORMAT JLGPU_FORMAT_ARGB8888
#else
/*Can't use GPU with other formats*/
#endif

#define LV_JL_GPU_MIN_AREA_SIZE 0    // 交付给 GPU 渲染的最小区域大小，小于这个大小则不采用 GPU，脏块太小的渲染动作反而影响整体的渲染速度

/*#define jlgpu_DRAW_FULL_FB_ENABLE 0      // 使用小窗绘制速度会更快，默认关闭这个宏*/

/**********************
 *      TYPEDEFS
 **********************/
typedef struct _lv_jlgpu_global_sfr {
    jlgpu_surface_t surface;
    jlgpu_global_matrix_t global_matrix;
    jlgpu_colorkey_t colorkey;
    jlgpu_global_path_t global_path;
    jlgpu_uv_adr_t uv_adr;
} lv_jlgpu_global_sfr_t;

typedef struct _lv_jlgpu_ctx_t {
    void *ctx;
    uint8_t *ctx_buf;
    void *task_base;//gpu任务基地址
    void *cur_task;//gpu任务基地址
    jlgpu_ops_t jlgpu_ops;
    uint8_t jlgpu_task_num;      //GPU任务链节点数
    /*每个节点收集时的(混合模式, 全局透明度)快照, 页面特效做页级调光后按它精确还原。
     * 收集期各绘制源按元素自身参数写这两个字段(文字恒 SRC_OVER/128, 图片按 dsc->blend_mode,
     * 透明度取 dsc->opa/2), 各不相同; 页级特效只能整链覆盖式改写, 没有快照就还原不回去。
     * 每项 1 个 uint16_t: bit0..3 = blend_mode, bit8..15 = global_alpha。
     * 生命周期与任务链一致: 由 lv_jlgpu_task_list_snapshot() 分配, 随任务链/ctx 一起释放。*/
    uint16_t *node_snap;
    uint8_t node_snap_num;       //快照覆盖的节点数
#if GUI_DYN_GPU_LIFETIME_ACTIVE
    gui_dyn_gpu_refs_t dyn_refs; /* 本任务链持有的 dyn 引用；跨帧特效重放期间持续保留。 */
#endif
    /*lv_jlgpu_global_sfr_t global_sfr;*/
} lv_jlgpu_ctx_t;

#if LV_USE_DRAW_JLGPU_LIST
//用于管理串链表后的附加buf
typedef struct jlgpu_attach_buf jlgpu_attach_buf_t;
struct jlgpu_attach_buf {
    jlgpu_attach_buf_t *next;  // 指向下一个节点
    uint8_t *data;      // 分配的内存
};
#endif


typedef struct _lv_draw_jlgpu_unit_t {
    lv_draw_unit_t base_unit;
    lv_draw_task_t *task_act;
    //lv_draw_sw_thread_dsc_t thread_dscs[LV_DRAW_SW_DRAW_UNIT_CNT];
#if LV_USE_OS
    lv_thread_sync_t sync;
    lv_thread_t thread;
    volatile bool inited;
    volatile bool exit_status;
#endif

    //全局path内存
    jlgpu_vec_t *global_path;

//gpu链表参数
#if LV_USE_DRAW_JLGPU_LIST
    //gpu链表参数融入到unit中
    lv_jlgpu_ctx_t *jlgpu_ctx;
    jlgpu_attach_buf_t *jlgpu_attach_buf_head;
    uint32_t attach_buf_bytes;      // 分配的内存大小

    //gpu链表内存池
    uint8_t *pool_buf;
    uint16_t pool_size;
    uint16_t pool_pos;
#endif

    /* Set when a C3 image was added to this unit's task list and cleared when
     * the list has run.  Used to take/release the shared JPEG-engine lock once
     * per in-flight unit (LIST==2 pipelines two units). */
    uint8_t c3_task;

} lv_draw_jlgpu_unit_t;

/**********************
 *  页面切换特效全局状态（多unit共享，避免swap导致的标志混乱）
 **********************/
typedef struct _lv_page_effect_state_t {
    //特效时序
    uint8_t effect_enter;
    uint8_t effect_exit;
    uint8_t effect_busy;

    //特效模式
    lv_screen_load_anim_t page_mode;

    int start_x;//触摸按下后的第一个位置
    int touch_x;//当前触摸位置
    int x_offset;

    int start_y;//触摸按下后的第一个位置(y)
    int touch_y;//当前触摸位置(y)
    int y_offset;
    int finger_y;//水波纹浪尖的y坐标(实时跟随手指, -1=未触摸取屏幕中心)
    int ripple_dir;//水波纹浪尖凸出方向: +1=右, -1=左, 跟随分界线当前水平移动方向
    int32_t ripple_amp;//水波纹浪尖当前振幅(px), 分界线移动升起/停下衰减拉平
    int32_t ripple_prev_div;//上一帧分界线位置(px), 用于按分界线速度驱动振幅, -1=未初始化
    uint8_t ripple_flatten;//1=动画结束分界线到边界后, 正在等待波纹回直再收尾

    //切换页面obj
    lv_obj_t *act_scr;
    lv_obj_t *new_scr;

    //页面切换动画控制
    lv_anim_t *a_old;
    lv_anim_t *a_new;

    //多页面链表管理
    lv_jlgpu_ctx_t *jlgpu_ctx_list[16];
    jlgpu_global_matrix_t *global_matrix[16];
    lv_area_t *draw_area[16];
    uint8_t draw_order[16];
    uint8_t end_page_index_id;
    uint8_t swipe_left;     //0=右滑(旧页在右), 1=左滑(旧页在左)
    uint8_t swipe_ready;    //0=未检测方向, 1=已检测, 防止首帧闪烁

} lv_page_effect_state_t;

extern lv_page_effect_state_t g_page_effect_state;

/**********************
 * GLOBAL PROTOTYPES
 **********************/

#if LV_USE_DRAW_JLGPU

void lv_draw_jlgpu_init(void);

void lv_draw_jlgpu_deinit(void);

void _jlgpu_buf_invalidate_cache_cb(const lv_draw_buf_t *draw_buf, const lv_area_t *area);

#if (LV_USE_DRAW_JLGPU_FILL_ENABLE == 1)
void lv_draw_jlgpu_fill(lv_draw_task_t *t, const lv_draw_fill_dsc_t *dsc, const lv_area_t *coords);
#endif

#if (LV_USE_DRAW_JLGPU_IMG_ENABLE == 1)
void lv_draw_jlgpu_img(lv_draw_task_t *t, const lv_draw_image_dsc_t *dsc, const lv_area_t *coords);
#endif

#if (LV_USE_DRAW_JLGPU_LABEL_ENABLE == 1)
void lv_draw_jlgpu_label(lv_draw_task_t *t, const lv_draw_label_dsc_t *dsc, const lv_area_t *coords);
void lv_draw_jlgpu_label_init(lv_draw_jlgpu_unit_t *u);
#endif

#if (LV_USE_DRAW_JLGPU_ARC_ENABLE == 1)
void lv_draw_jlgpu_arc(lv_draw_task_t *t, const lv_draw_arc_dsc_t *dsc, const lv_area_t *coords);
#endif

#if (LV_USE_DRAW_JLGPU_BORDER_ENABLE == 1)
void lv_draw_jlgpu_border(lv_draw_task_t *t, const lv_draw_border_dsc_t *dsc, const lv_area_t *coords);
#endif

#if (LV_USE_DRAW_JLGPU_MASK_RECTANGLE_ENABLE == 1)
void lv_draw_jlgpu_mask_rect(lv_draw_task_t *t, const lv_draw_mask_rect_dsc_t *dsc, const lv_area_t *coords);
#endif

#if (LV_USE_DRAW_JLGPU_TRIANGLE_ENABLE == 1)
void lv_draw_jlgpu_triangle(lv_draw_task_t *t, const lv_draw_triangle_dsc_t *dsc);
#endif

#if (LV_USE_DRAW_JLGPU_LINE_ENABLE == 1)
void lv_draw_jlgpu_line(lv_draw_task_t *t, const lv_draw_line_dsc_t *dsc);
#endif

#if (LV_USE_DRAW_JLGPU_BOX_SHADOW_ENABLE == 1)
void lv_draw_jlgpu_box_shadow(lv_draw_task_t *t, const lv_draw_box_shadow_dsc_t *dsc, const lv_area_t *coords);
#endif

#if (LV_USE_DRAW_JLGPU_VECTOR_ENABLE == 1)
void lv_draw_jlgpu_vector(lv_draw_task_t *t, const lv_draw_vector_dsc_t *dsc, const lv_area_t *coords);
#endif


lv_jlgpu_ctx_t *lv_get_base_jlgpu_ctx(void);
void lv_jlgpu_ctx_init(lv_jlgpu_ctx_t *jlgpu_ctx);
void lv_jlgpu_ctx_uninit(lv_jlgpu_ctx_t *jlgpu_ctx);
void lv_jlgpu_reset_ctx_buf(lv_jlgpu_ctx_t *jlgpu_ctx);
void jlgpu_ctx_buffer_init(lv_jlgpu_ctx_t *jlgpu_ctx);

void jlgpu_hw_set_sfr_top(JLGPU_TOP_INFO_TypeDef *sfr_top);

bool lv_is_draw_buf(uint8_t *buf);
jlgpu_vec_t *lv_jlgpu_path_get(lv_draw_jlgpu_unit_t *unit);
lv_draw_jlgpu_unit_t *lv_get_draw_jlgpu_unit(void);
void lv_jlgpu_draw_buf_copy(lv_draw_buf_t *dest, const lv_area_t *dest_area, const lv_draw_buf_t *src, const lv_area_t *src_area, int use_gpu_list);
void lv_jlgpu_draw_buf_clear(lv_draw_buf_t *draw_buf, const lv_area_t *a);
void lv_jlgpu_clean_buf(lv_draw_jlgpu_unit_t *unit, uint8_t *draw_buf, uint8_t buf_format, const lv_area_t *a);
int lv_page_effect_manager(lv_display_t *disp_drv, lv_draw_jlgpu_unit_t *unit, const lv_area_t *screen_area, uint8_t *px_map);
void lv_page_effect_set_page_index(lv_screen_load_anim_t page_mode, uint32_t page_id, uint32_t page_index);
/* 注册 sticky 特效(按面旋转那四个: CUBE / HEXAGON / HEXAGON_REFLECTION / LRB_MIRROR)
 * 旋转时露出来的背景。obj 为 NULL = 回落原来的纯黑底。
 * obj 会被整屏收集进一个 ctx, 固定不动、不跟多面体旋转。
 * 每次 effect_enter 都会重新收集, 所以中途换图(lv_image_set_src)立即生效, 不必重注册。
 * 不要传页面自己的子控件(会被当页面内容一起收进页面 ctx, 造成重复绘制);
 * 也不要给 obj 加透明度/transform/圆角裁剪(会走离屏 layer 路径, 链上引用会被释放的临时 buf),建议挂在lv_layer_bottom()。
 * manager 只存裸指针不持有对象: 销毁 obj 前必须先本函数传 NULL。 */
void lv_page_effect_set_bg_obj(lv_obj_t *obj);

uint8_t lv_jlgpu_get_gxdma_bpp(uint8_t out_format);
/* 把两条任务节点串成一条链。用于"立即绘制"路径自建一条本地任务链,
 * 与显示侧那条 lv_jlgpu_add_task_node() 维护的链互不影响。 */
void lv_jlgpu_task_chain_link(void *prev_task, void *next_task);
/* 取任务链上的下一个节点, 到链尾返回 NULL */
void *lv_jlgpu_task_chain_next(void *task);
#if LV_USE_DRAW_JLGPU_LIST
void lv_jlgpu_add_task_node(lv_draw_jlgpu_unit_t *unit, void *new_task);
void lv_jlgpu_insert_task_head(lv_draw_jlgpu_unit_t *unit, void *new_task);
/* 链表节点数(当帧)。链表的顺序就是绘制顺序: 下标 0 最先画 = 最底层 */
uint16_t lv_jlgpu_task_list_count(lv_draw_jlgpu_unit_t *unit);
/* 按层号取节点, 越界返回 NULL。拿到的指针只在当帧有效, 不要跨帧保存 */
void *lv_jlgpu_task_list_get(lv_draw_jlgpu_unit_t *unit, uint16_t layer);
/* 在 anchor_task 之前/之后插入。anchor_task 为 NULL 时分别表示"追加到尾部"/"插到头部",
 * anchor_task 不在链表上时不动(防接坏链表) */
void lv_jlgpu_insert_task_before(lv_draw_jlgpu_unit_t *unit, void *anchor_task, void *new_task);
void lv_jlgpu_insert_task_after(lv_draw_jlgpu_unit_t *unit, void *anchor_task, void *new_task);
/* 按层号插入: layer=0 插到最底层, layer 超出节点数则追加到最上层 */
void lv_jlgpu_insert_task_at(lv_draw_jlgpu_unit_t *unit, uint16_t layer, void *new_task);
uint8_t *lv_jlgpu_attach_buf_list_add(lv_draw_jlgpu_unit_t *unit, uint8_t *src_buf, uint32_t buf_size);
void lv_jlgpu_attach_buf_list_free(lv_draw_jlgpu_unit_t *unit);
void lv_jlgpu_task_list_free(lv_draw_jlgpu_unit_t *unit);
/*void lv_jlgpu_list_init(lv_draw_jlgpu_unit_t *unit, lv_area_t *window, uint8_t *out_buf,uint8_t out_format);*/
void lv_jlgpu_sfr_set(lv_draw_jlgpu_unit_t *unit, lv_area_t *window, uint32_t bg_width, uint8_t *out_buf, uint8_t out_format);
void lv_jlgpu_sfr_set_surface(lv_draw_jlgpu_unit_t *unit, lv_area_t *window, uint8_t *out_buf, uint8_t out_format);
void lv_jlgpu_sfr_top_set(lv_draw_jlgpu_unit_t *unit, lv_area_t *window, uint16_t pingpong_buf_w, uint16_t pingpong_buf_h, uint8_t *pingpong_buf0, uint8_t *pingpong_buf1);
void lv_jlgpu_task_list_run(lv_draw_jlgpu_unit_t *unit);

/* C3/GXDEC engine lock.  jpeg_hw_c3_lock() is called from the C3 draw before
 * the JPEG registers are configured; jpeg_hw_c3_unlock() is called after the
 * unit's GPU run.  Reference counted per unit across pipelined units.
 * Returns 0 on success; nonzero means the wait timed out and this C3 image
 * should be skipped for the current frame. */
int jpeg_hw_c3_lock(lv_draw_jlgpu_unit_t *unit);
void jpeg_hw_c3_unlock(lv_draw_jlgpu_unit_t *unit);
/*设置GPU任务链上所有节点的全局透明度(0~128, 128 为不透明)*/
void lv_jlgpu_task_list_set_global_alpha(lv_jlgpu_ctx_t *jlgpu_ctx, uint8_t alpha);
/*设置GPU任务链上所有节点的混合模式(取值见 jlgpu_blendmode_t), 用完需恢复收集时的模式*/
void lv_jlgpu_task_list_set_blend_mode(lv_jlgpu_ctx_t *jlgpu_ctx, jlgpu_blendmode_t blend_mode);
/* 记下任务链上每个节点当前的(混合模式, 全局透明度), 供 lv_jlgpu_task_list_restore() 精确还原。
 * 整链覆盖式改写是不可逆的: 链上各节点的值本来互不相同(文字 SRC_OVER/128、图片按 dsc->blend_mode、
 * 透明度取 dsc->opa/2), 一旦被页级特效统一覆盖就再也恢复不出来。
 * 必须在 lv_obj_redraw 收集完成后、任何页级改写之前调用; 重复调用只在首次生效。 */
void lv_jlgpu_task_list_snapshot(lv_jlgpu_ctx_t *jlgpu_ctx);
/* 按 lv_jlgpu_task_list_snapshot() 记下的原值逐节点还原; 无快照时不做任何事 */
void lv_jlgpu_task_list_restore(lv_jlgpu_ctx_t *jlgpu_ctx);
/* 与页级透明度相乘: 节点最终 alpha = 收集时的 alpha * scale / 128。
 * 比 lv_jlgpu_task_list_set_global_alpha() 多保留一层元素自身的 dsc->opa, 页级特效应当用它。 */
void lv_jlgpu_task_list_scale_global_alpha(lv_jlgpu_ctx_t *jlgpu_ctx, uint8_t scale);
/* 只把收集时混合模式为 JLGPU_BLEND_SRC(直接覆盖, 即不参与混合)的节点改成 SRC_OVER, 其余保持原样。
 * 页级交叉淡入淡出要的是"半透明地叠在底图上", 而填充类节点收集时写死 SRC, 不改就看不到渐变;
 * 但文字(SRC_OVER)和按 dsc->blend_mode 走的图片节点必须原样保留。 */
void lv_jlgpu_task_list_set_blend_src_over(lv_jlgpu_ctx_t *jlgpu_ctx);
/* 释放快照(不碰任务链), 与任务链释放路径配对 */
void lv_jlgpu_task_list_snapshot_free(lv_jlgpu_ctx_t *jlgpu_ctx);
/* frame_area: 输出步长按整帧算而不是按 window 算(窗口只是整帧里的一块),
 * 传 NULL 表示 window 就是整帧。 */
void lv_jlgpu_gxdma_sfr_set(lv_draw_jlgpu_unit_t *unit, lv_area_t *window, uint16_t in_stride, uint8_t *out_buf, uint8_t in_format, uint8_t out_format, uint8_t out_jstc_en, uint8_t out_rotate, const lv_area_t *frame_area);
void lv_jlgpu_list_uninit(lv_draw_jlgpu_unit_t *unit, lv_area_t *window, uint8_t *out_buf, uint8_t out_format);
void lv_jlgpu_mem_pool_init(lv_draw_jlgpu_unit_t *unit, uint8_t *pool_buf, uint16_t buf_size);
void lv_jlgpu_mem_pool_uninit(lv_draw_jlgpu_unit_t *unit);
uint8_t *lv_jlgpu_mem_pool_get_buf(lv_draw_jlgpu_unit_t *unit, uint8_t *src_buf, uint16_t buf_size);
void lv_jlgpu_mem_pool_clean(lv_draw_jlgpu_unit_t *unit);
void refr_area_test(const lv_area_t *area_p, int32_t y_offset);
void lv_jlgpu_global_path_init(void);
void lv_jlgpu_global_path_uninit(void);
void lv_jlgpu_global_path_reset(void);

/*void lv_jlgpu_set_global_trans_param(lv_area_t *screen_window, uint32_t touch_x ,uint8_t right_left,lv_page_move_mode_t page_mode);*/
void lv_jlgpu_reset_global_trans_param(void);

void jlgpu_hw_sfr_register_dump(void);
#endif

int lv_jlgpu_pnd_sem_clr(void);
void lv_jlgpu_mutex_pend(void);
void lv_jlgpu_mutex_post(void);

/* 推屏期 GPU 独占门(见 lv_draw_jlgpu.c 里的说明)
 * jlgpu_gpu_gate_*   : 渲染侧"立即绘制"段,内部已由 lv_jlgpu_ctx_init/uninit 调用
 * jlgpu_push_gate_*  : 推屏侧,在 lcd->draw 两侧调用 */
void jlgpu_gpu_gate_enter(void);
void jlgpu_gpu_gate_leave(void);
void jlgpu_push_gate_enter(void);
void jlgpu_push_gate_leave(void);

#if LV_USE_DRAW_JLGPU_LIST == 2
void lv_draw_jlgpu_unit_swap(void);
#endif

/* 页面特效状态机的低功耗接口(定义在 lv_draw_jlgpu_page_effect_manager.c)
 * force_reset    : 把特效状态机强行拉回干净态, 没有特效在跑时是空操作
 * snapshot_save  : 挂起前把"正在跑的转场"记下来(必须在 force_reset 之前调)
 * snapshot_replay: 唤醒后按快照把同一次转场重播一遍, 只生效一次
 * snapshot_clear : 丢弃快照
 * 非链表构建下没有这套状态机, 直接编成空操作 */
#if LV_USE_DRAW_JLGPU_LIST
void lv_page_effect_force_reset(const char *tag);
void lv_page_effect_snapshot_save(const char *tag);
void lv_page_effect_snapshot_replay(const char *tag);
void lv_page_effect_snapshot_clear(void);
#else
#define lv_page_effect_force_reset(tag)    do {} while (0)
#define lv_page_effect_snapshot_save(tag)  do {} while (0)
#define lv_page_effect_snapshot_replay(tag) do {} while (0)
#define lv_page_effect_snapshot_clear()    do {} while (0)
#endif

/**********************
 *      MACROS
 **********************/
#endif /*LV_USE_DRAW_JLGPU*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_DRAW_JLGPU_H*/
