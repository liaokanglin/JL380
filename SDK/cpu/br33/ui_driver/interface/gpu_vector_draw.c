#include "ui_platform.h"
#include "gpu_vector_draw.h"

/* debug 打印配置 */
#define LOG_TAG_CONST		GPU_VECTOR
#define LOG_TAG             "[GPU_VECTOR]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
/* #define LOG_DUMP_ENABLE */
#define LOG_CLI_ENABLE
#include "debug.h"

struct gpu_vec_ring_info {
    int center_x;
    int center_y;
    int inner_radius;
    int outer_radius;
    int start_angle;
    int curr_angle;
    u32 fill_color;
    /* 以下为变换扩展: 必须末尾追加, 不得插到中间, 避免与已编译的旧库错位。
     * 旧调用方按旧 sizeof 传入时 priv_len 不带这些字段, 平台层据此回落到"不变换"。 */
    struct gpu_ring_trans trans;
};

struct gpu_vector_bar_info {
    int x;
    int y;
    int width;
    int height;
    u32 color;
    int percent;
    u8 alpha;
    u8 wait_sync;
};

struct gpu_vector_line {
    int x_begin;
    int y_begin;
    int x_end;
    int y_end;
    int length;
    int angle;
    int color;
    int width;      /* 线宽(像素), <=0 时按 DRAW_LINE_DEFAULT_WIDTH 处理。末尾追加, 不得插到 color 之前 */
};


/* ------------------------------------------------------------------------------------*/
/**
 * @brief 归一化圆环的仿射/透视变换参数
 *
 * 参照 gpu_demo 的 GPU_GRAD_AFF_RATIO / GPU_GRAD_PER_* 默认值, 对未填项取默认,
 * 使调用方只需设置 mode 与关心的字段。
 *
 * @param trans [in]  调用方传入的变换参数, 可为 NULL
 * @param out   [out] 归一化后的参数, 仅当返回 true 时有效
 * @return true=需要变换; false=不变换(trans 为 NULL / mode 为 NONE)
 */
/* ------------------------------------------------------------------------------------*/
static bool gpu_ring_trans_normalize(const struct gpu_ring_trans *trans, struct gpu_ring_trans *out)
{
    if (!trans || (trans->mode == GPU_RING_TRANS_NONE)) {
        return false;
    }

    memset(out, 0, sizeof(*out));
    out->scale = (trans->scale > 0.0f) ? trans->scale : 1.0f;
    out->angle = trans->angle;

    if (trans->mode == GPU_RING_TRANS_PERSPECTIVE) {
        out->mode     = GPU_RING_TRANS_PERSPECTIVE;
        /* 默认值取自 gpu_demo 的 GPU_GRAD_PER_DISTANCE / GPU_GRAD_PER_FOVX / GPU_GRAD_PER_FOVY */
        out->distance = (trans->distance > 0.0f) ? trans->distance : 1.0f;
        out->fovx     = (trans->fovx > 0.0f) ? trans->fovx : 90.0f;
        out->fovy     = (trans->fovy > 0.0f) ? trans->fovy : 90.0f;
    } else {
        /* 其余取值一律按仿射处理, 避免非法 mode 落到"不变换但已改 trans_mode"的状态 */
        out->mode = GPU_RING_TRANS_AFFINE;
    }

    return true;
}

/* --------------- */
/* gpu_buf 索引: 同一 task 内区分不同用途的动态缓冲 */
/* --------------- */
#define GPU_BUF_IDX_GRAD_CLUT        1	// 渐变主颜色表
#define GPU_BUF_IDX_GRAD_RADIAL_CLUT 2	// 渐变径向颜色表
#define GPU_BUF_IDX_L1_CLUT          3	// L1 图片颜色表
#define GPU_BUF_IDX_GIF_CLUT         4	// GIF 颜色表
#define GPU_BUF_IDX_CACHE_CLUT       5	// flash 缓存图片的颜色表

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 按 (elm_id, task_id, index) 三元组复用 GPU 引用的动态缓冲
 *
 * 命中则直接复用已登记的 buf, 未命中才申请并登记到 gpu_buf_manager,
 * 由 jlui_close_draw_context() 中的 gpu_buf_list_free() 统一释放。
 * task_id 每帧稳定(ui_custom_draw_begin 会复位 dc->elm_index), 因此可跨帧复用,
 * 避免每帧 malloc/free 以及 lib/ui 侧不再释放 CLUT 导致的内存泄漏。
 *
 * @note 登记的内存最终由裸 free() 释放, 所以必须用 malloc/zalloc 申请,
 *       不能混用 jlui_malloc(PSRAM/gpu_cache 内存裸 free 会出错)
 *
 * @return 缓冲首地址, 失败返回 NULL
 */
/* ------------------------------------------------------------------------------------*/
static void *gpu_buf_get_or_add(int elm_id, int task_id, int index, u32 size)
{
    struct gpu_buf *gpu_buf_t = gpu_buf_search(elm_id, task_id, index);
    if (gpu_buf_t) {
        if (gpu_buf_t->size < size) {
            log_error("%s(), buf size is not enough! need: %d, have: %d\n", __func__, size, gpu_buf_t->size);
            return NULL;
        }
        return gpu_buf_t->buf;
    }

    void *buf = malloc(size);
    if (!buf) {
        log_error("%s(), malloc buf faild! size: %d\n", __func__, size);
        return NULL;
    }
    memset(buf, 0x00, size);
    if (gpu_buf_add(elm_id, task_id, index, (u8 *)buf, size)) {
        log_error("%s(), gpu_buf_add faild!\n", __func__);
        free(buf);
        return NULL;
    }
    return buf;
}


static void gpu_draw_ring_full(struct draw_context *dc,
                               int center_x, int center_y,
                               int inner_radius, int outer_radius,
                               int start_angle, int curr_angle,
                               u32 fill_color,
                               const struct gpu_ring_trans *trans)
{
    u16 id = 0;
    int elm_id = dc->elm->id;
    int task_id = GPU_TASK_ID(dc->page, id, dc->elm_index++);

    u8 a = ((fill_color >> 24) & 0xff);
    u8 r = ((fill_color >> 11) & 0x1f) << 3;
    u8 g = ((fill_color >> 5) & 0x3f) << 2;
    u8 b = (fill_color & 0x1f) << 3;

    struct gpu_ring_trans tf = {0};
    bool trans_en = gpu_ring_trans_normalize(trans, &tf);


    /* 渐变任务参数初始化 */
    jlgpu_task_gradient_param_init(task_id/* GPU_GRAD_TASK_ID */, elm_id/*GPU_GRAD_ELEMENT*/);

    /* 设置渐变任务的任务类型为径向+角度渐变 */
    jlgpu_task_gradient_set_grad_type(JLGPU_DRAW_RADIALGRAD_ANGLEGRAD);

    /* 渐变任务变换模式(在 param_init 之后首次设置, 此处等价于赋值):
     * 默认仿射(与未扩展前的行为一致), 透视时切到投影模式 */
    jlgpu_task_gradient_set_trans_mode((trans_en && (tf.mode == GPU_RING_TRANS_PERSPECTIVE))
                                       ? JLGPU_TRANS_MODE_PROJECTION
                                       : JLGPU_TRANS_MODE_AFFINE);

    jlgpu_task_gradient_set_quality(JLGPU_RENDERING_QUALITY_MSAA_8X);

    /* 计算圆环中线半径和弧段线宽 */
    float line_width = (float)(outer_radius - inner_radius);
    float half_lw = line_width / 2.0f;
    float radius  = (inner_radius + outer_radius) / 2.0f;
    float inner_r = radius - half_lw;
    float outer_r = radius + half_lw;

    /* 渐变任务颜色表 */
    /* static uint32_t clut[] = { */
    /* ARGB8888(0xff, 0xff, 0xff, 0xff), */
    /* ARGB8888(0xff, 0xff, 0xff, 0xff), */
    /* ARGB8888(0xff, 0xff, 0xff, 0xff), */
    /* }; */

    /* static uint32_t radial_clut[] = { */
    /* ARGB8888(0xff, 0xcd, 0xcd, 0xcd), */
    /* ARGB8888(0xff, 0xcd, 0xcd, 0xcd), */
    /* ARGB8888(0xff, 0xcd, 0xcd, 0xcd), */
    /* }; */

    struct rect win = {0};
    jlgpu_get_win_rect(&win);

    /* 绘制区域 (向外扩 1 像素避免浮点截边) */
    float fill_x = (float)(center_x - outer_r) - 0;
    float fill_y = (float)(center_y - outer_r) - 0;
    float fill_w = (float)(outer_r * 2) + 0;
    float fill_h = (float)(outer_r * 2) + 0;

    uint32_t *clut = (uint32_t *)gpu_buf_get_or_add(elm_id, task_id, GPU_BUF_IDX_GRAD_CLUT, sizeof(uint32_t) * 3);
    ASSERT(clut, "Error, get gradient clut buf faild!\n");
    clut[0] = 0xffffffff;
    clut[1] = 0xffffffff;
    clut[2] = 0xffffffff;

    jlgpu_task_gradient_set_clut(clut, 1, JLGPU_CLUT_FORMAT_ARGB8888);

    uint32_t *radial_clut = (uint32_t *)gpu_buf_get_or_add(elm_id, task_id, GPU_BUF_IDX_GRAD_RADIAL_CLUT, sizeof(uint32_t) * 3);
    ASSERT(radial_clut, "Error, get gradient radial clut buf faild!\n");
    radial_clut[0] = (a << 24) | (r << 16) | (g << 8) | b;
    radial_clut[1] = (a << 24) | (r << 16) | (g << 8) | b;
    radial_clut[2] = (a << 24) | (r << 16) | (g << 8) | b;
    jlgpu_task_gradient_set_radial_clut(radial_clut, 1, JLGPU_CLUT_FORMAT_ARGB8888);

    /* 设置渐变的填充默认 */
    jlgpu_task_gradient_set_spread_mode(JLGPU_COLOR_RAMP_SPREAD_FILL_ZREO);

    jlgpu_task_gradient_set_affine_translate(win.left + fill_x, win.top + fill_y);

    jlgpu_task_gradient_set_ring(win.left + center_x, win.top + center_y, inner_r, outer_r);

    /* 设置角度渐变参数 */
    jlgpu_task_gradient_set_angle(win.left + center_x, win.top + center_y, start_angle/* GPU_GRAD_S_ANGLE */, curr_angle/* GPU_GRAD_E_ANGLE */);

    /* 复合指令时，只需设置径向渐变的模式，根据径向渐变的参数设置 */
    jlgpu_task_gradient_set_grad_mode(JLGPU_GRAD_MODE_RING_GRADIENT);


    /* 配置渐变位置区域 */
    jlgpu_task_gradient_set_draw(win.left + fill_x, win.top + fill_y, fill_w, fill_h);

    /* 配置渐变的父控件区域为整个屏幕 */
    /* jlgpu_task_gradient_set_area(rect_left(screen), rect_top(screen), rect_width(screen), rect_height(screen)); */
    jlgpu_task_gradient_set_area(win.left + fill_x, win.top + fill_y, fill_w, fill_h);

    /* 缩放使能 */
    JLGPU_TASK_SCALE_CONFIG(&task_param.fill.tran);

    /* 旋转使能 */
    JLGPU_TASK_ROTATE_CONFIG(&task_param.fill.tran);

    /* 继承父控件变换 */
    JLGPU_TASK_INHERIT_PARENT(&task_param.fill.tran);

    /* 渐变任务的 draw/area/几何 均已是 GPU 绝对坐标(已含 win), 不能再被 map_707n 平移一次。
     * map_707n 末尾为 `if (!draw_en) jlgpu_shift_rect(&draw)`, 置 draw_en 跳过该次平移,
     * 否则 draw 会比几何多偏移一个 win, 与仿射 translate 的基准不一致 -> 渲染区域落在 draw 之外而不显示。 */
    task_param.draw_en = true;

    /* 707N 兼容映射: 完全参照 gpu_vector_fill_rect */
    jlgpu_task_fill_param_map_707n();

    /* 仿射/透视变换: 参照 gpu_demo 的 GPU_DEMO_RADIAL_ANGLE_GRAD_AFF / GPU_DEMO_RADIAL_ANGLE_GRAD_PER。
     * 必须放在 map_707n() 之后: 其 scale 分支会重设 affine 参数, 放前面会被覆盖。
     * 几何(set_ring/set_angle)与 draw/area 均已是 GPU 绝对坐标(win + 页面坐标), 与之保持一致。 */
    if (trans_en) {
        if (tf.mode == GPU_RING_TRANS_PERSPECTIVE) {
            jlgpu_task_gradient_set_perspective_scale(tf.scale, tf.scale, tf.scale);
            jlgpu_task_gradient_set_perspective_rotate(tf.angle, tf.angle, tf.angle);
            jlgpu_task_gradient_set_perspective_camera(tf.distance, tf.fovx, tf.fovy);
        } else {
            /* 缩放围绕 draw 中心: 旋转中心取缩放后的 draw 中心, 平移补回缩放产生的中心偏移 */
            float scale_w = fill_w * tf.scale;
            float scale_h = fill_h * tf.scale;
            float dx = (fill_w - scale_w) / 2.0f;
            float dy = (fill_h - scale_h) / 2.0f;

            jlgpu_task_gradient_set_affine_scale(tf.scale, tf.scale);
            jlgpu_task_gradient_set_affine_rotate(scale_w / 2.0f, scale_h / 2.0f, tf.angle);
            jlgpu_task_gradient_set_affine_translate((float)(win.left + fill_x) + dx,
                    (float)(win.top + fill_y) + dy);
        }
    }

    /* 创建GPU任务，并添加到head任务链中 */
    jlgpu_update_task_by_id(dc->gpu_task_head, task_param.task_id, task_param.element_id, &task_param);
}

/* GPU 圆环矢量绘制:
 * 严格参照 ui_platform.c 中 gpu_vector_fill_rect() 的任务参数设置步骤,
 * 在此基础上加入 PATH 矢量路径描述圆环弧段形状 */
static void gpu_draw_ring_arc(struct draw_context *dc,
                              int center_x, int center_y,
                              int inner_radius, int outer_radius,
                              int start_angle, int curr_angle,
                              u32 fill_color,
                              const struct gpu_ring_trans *trans)
{
    /* task_id / element_id: 完全参照 gpu_vector_fill_rect */
    /* int elm_id  = dc->elm->id; */
    /* u16 id_hash = CRC16(&fill_color, 4); */
    /* int task_id = ((dc->page << 26) | (0 << 24) | (id_hash << 8) | dc->elm_index++); */

    u16 id = 0;
    int elm_id = dc->elm->id;
    int task_id = GPU_TASK_ID(dc->page, id, dc->elm_index++);

    struct gpu_ring_trans tf = {0};
    bool trans_en = gpu_ring_trans_normalize(trans, &tf);

    /* ARGB 分量: 完全参照 gpu_vector_fill_rect 的位操作方式 */
    u8 a = ((fill_color >> 24) & 0xff);
    u8 r = ((fill_color >> 11) & 0x1f) << 3;
    u8 g = ((fill_color >> 5) & 0x3f) << 2;
    u8 b = (fill_color & 0x1f) << 3;

    jlgpu_task_fill_param_init(task_id, elm_id, a, r, g, b);

    jlgpu_task_gradient_set_quality(JLGPU_RENDERING_QUALITY_MSAA_8X);

    if (COLOR_VALID(fill_color)) {
        log_debug("%s(), fill task is visible, color: 0x%x\n", __func__, fill_color);
        task_param.invisible = false;
    } else {
        task_param.invisible = dc->elm->css.invisible;
    }

    /* 计算圆环中线半径和弧段线宽 */
    float line_width = (float)(outer_radius - inner_radius);
    float half_lw = line_width / 2.0f;
    float radius  = (inner_radius + outer_radius) / 2.0f;
    float inner_r = radius - half_lw;
    float outer_r = radius + half_lw;

    /* 绘制区域 (向外扩 1 像素避免浮点截边) */
    float fill_x = (float)(center_x - outer_r) - 1;
    float fill_y = (float)(center_y - outer_r) - 1;
    float fill_w = (float)(outer_r * 2) + 2;
    float fill_h = (float)(outer_r * 2) + 2;

    jlgpu_task_fill_set_draw(fill_x, fill_y, fill_w, fill_h);
    jlgpu_task_fill_set_area(fill_x, fill_y, fill_w, fill_h);

    /* draw / area / priority: 完全参照 gpu_vector_fill_rect */
    task_param.draw.left   = fill_x;
    task_param.draw.top    = fill_y;
    task_param.draw.width  = fill_w;
    task_param.draw.height = fill_h;
    /* memcpy(&task_param.area, &task_param.draw, sizeof(struct rect)); */
    /* jlgpu_shift_rect(&task_param.area); */
    task_param.priority = dc->elm->prior;

    /* task_type / global_alpha: 完全参照 gpu_vector_fill_rect */
    task_param.task_type = GPU_TASK_FILL;
    /* int global_alpha = dc->elm->css.alpha * 128 / 100; */
    /* task_param.global_alpha = global_alpha; */

    /* 计算弧段端点坐标 */
    float start_cx = center_x + radius * _trigo_cos(start_angle) * 1.0f / 32768;
    float start_cy = center_y + radius * _trigo_sin(start_angle) * 1.0f / 32768;
    float end_cx   = center_x + radius * _trigo_cos(curr_angle)  * 1.0f / 32768;
    float end_cy   = center_y + radius * _trigo_sin(curr_angle)  * 1.0f / 32768;

    float out_sx = center_x + outer_r * _trigo_cos(start_angle) * 1.0f / 32768;
    float out_sy = center_y + outer_r * _trigo_sin(start_angle) * 1.0f / 32768;
    float out_ex = center_x + outer_r * _trigo_cos(curr_angle)  * 1.0f / 32768;
    float out_ey = center_y + outer_r * _trigo_sin(curr_angle)  * 1.0f / 32768;

    float in_sx  = center_x + inner_r * _trigo_cos(start_angle) * 1.0f / 32768;
    float in_sy  = center_y + inner_r * _trigo_sin(start_angle) * 1.0f / 32768;
    float in_ex  = center_x + inner_r * _trigo_cos(curr_angle)  * 1.0f / 32768;
    float in_ey  = center_y + inner_r * _trigo_sin(curr_angle)  * 1.0f / 32768;

    struct rect win;
    jlgpu_get_win_rect(&win);

    /* path 几何的坐标系:
     *  - 不变换: 用 GPU 绝对坐标(加 win), 与原实现完全一致
     *  - 有变换: 用相对 draw 左上角的局部坐标, 由变换矩阵负责平移到 draw 位置。
     *    参照 gpu_demo 的 GPU_DEMO_FILL_PATH_AFFINE / ..._PERSPECTIVE: path 从 (0,0) 生成,
     *    注释原话"使用变换时，路径path需从0坐标开始生成，GPU会根据矩阵平移参数控制渲染位置"。
     *    透视尤其必须如此 —— 它没有 translate 参数, 只能靠矩阵平移, 用绝对坐标会被二次投影而跑飞。 */
    float path_ox = trans_en ? (0.0f - fill_x) : (float)win.left;
    float path_oy = trans_en ? (0.0f - fill_y) : (float)win.top;

    /* 构建圆环弧段矢量路径 */
    jl_path_t *path = jl_path_create();
    jl_path_move_to(path, path_ox + in_sx, path_oy + in_sy);
    jl_path_line_to(path, path_ox + out_sx, path_oy + out_sy);
    jl_path_append_arc(path, path_ox + center_x, path_oy + center_y, outer_r,
                       (float)start_angle, (float)(curr_angle - start_angle), 0);
    jl_path_line_to(path, path_ox + in_ex, path_oy + in_ey);
    jl_path_append_arc(path, path_ox + center_x, path_oy + center_y, inner_r,
                       (float)curr_angle, (float)(start_angle - curr_angle), 0);
    jl_path_append_circle(path, path_ox + start_cx, path_oy + start_cy, half_lw, half_lw);
    jl_path_append_circle(path, path_ox + end_cx, path_oy + end_cy, half_lw, half_lw);
    /* jl_path_dump(path); */
    jl_path_end(path);

    jlgpu_task_path_set_enable();
    jlgpu_task_path_set_path(path);

    /* path 几何独立于 fill 的画笔变换, 变换必须两侧同时设置, 否则裁剪区域与填充区域错位
     * (参照 gpu_demo 的 GPU_DEMO_FILL_PATH_AFFINE / GPU_DEMO_FILL_PATH_PERSPECTIVE,
     *  两者对 fill 与 path 施加的是同一组变换参数) */
    if (trans_en) {
        if (tf.mode == GPU_RING_TRANS_PERSPECTIVE) {
            jlgpu_task_path_set_trans_mode(JLGPU_TRANS_MODE_PROJECTION);
            jlgpu_task_path_set_perspective_scale(tf.scale, tf.scale, tf.scale);
            jlgpu_task_path_set_perspective_rotate(tf.angle, tf.angle, tf.angle);
            jlgpu_task_path_set_perspective_camera(tf.distance, tf.fovx, tf.fovy);
        } else {
            float scale_w = fill_w * tf.scale;
            float scale_h = fill_h * tf.scale;
            float dx = (fill_w - scale_w) / 2.0f;
            float dy = (fill_h - scale_h) / 2.0f;

            jlgpu_task_path_set_trans_mode(JLGPU_TRANS_MODE_AFFINE);
            jlgpu_task_path_set_affine_scale(tf.scale, tf.scale);
            jlgpu_task_path_set_affine_rotate(scale_w / 2.0f, scale_h / 2.0f, tf.angle);
            /* path 几何为 GPU 绝对坐标(已加 win, 见上方 jl_path_* 调用), 平移量必须与之同坐标系。
             * 参照 gpu_demo: path 与 fill 的 translate 取同一个值(x + dx)。 */
            jlgpu_task_path_set_affine_translate((float)(win.left + fill_x) + dx,
                                                 (float)(win.top + fill_y) + dy);
        }
    }

    /* 缩放使能 */
    JLGPU_TASK_SCALE_CONFIG(&task_param.fill.tran);

    /* 旋转使能 */
    JLGPU_TASK_ROTATE_CONFIG(&task_param.fill.tran);

    /* 继承父控件变换 */
    JLGPU_TASK_INHERIT_PARENT(&task_param.fill.tran);

    /* 707N 兼容映射: 完全参照 gpu_vector_fill_rect */
    jlgpu_task_fill_param_map_707n();

    /* fill 画笔的仿射/透视变换: 与上面 path 的变换保持同一组参数。
     * 必须放在 map_707n() 之后: 其 scale 分支会重设 affine 参数, 放前面会被覆盖;
     * map_707n() 的平移分支只在 scale_en/rotate_en 使能时触发, 此处走 else 分支, 不会重复平移。 */
    if (trans_en) {
        if (tf.mode == GPU_RING_TRANS_PERSPECTIVE) {
            jlgpu_task_fill_set_trans_mode(JLGPU_TRANS_MODE_PROJECTION);
            jlgpu_task_fill_set_perspective_scale(tf.scale, tf.scale, tf.scale);
            jlgpu_task_fill_set_perspective_rotate(tf.angle, tf.angle, tf.angle);
            jlgpu_task_fill_set_perspective_camera(tf.distance, tf.fovx, tf.fovy);
        } else {
            float scale_w = fill_w * tf.scale;
            float scale_h = fill_h * tf.scale;
            float dx = (fill_w - scale_w) / 2.0f;
            float dy = (fill_h - scale_h) / 2.0f;

            jlgpu_task_fill_set_trans_mode(JLGPU_TRANS_MODE_AFFINE);
            jlgpu_task_fill_set_affine_scale(tf.scale, tf.scale);
            jlgpu_task_fill_set_affine_rotate(scale_w / 2.0f, scale_h / 2.0f, tf.angle);
            /* task_param.draw 此处已是 GPU 绝对坐标(map_707n 已平移), 与之保持一致 */
            jlgpu_task_fill_set_affine_translate((float)task_param.draw.left + dx,
                                                 (float)task_param.draw.top + dy);
        }
    }

    /* log_print("%s(), draw[%d, %d, %d, %d]\n", __func__, */
    /* task_param.draw.left, task_param.draw.top, task_param.draw.width, task_param.draw.height); */

    /* log_print("%s(), area [%d, %d, %d, %d]\n", __func__, */
    /* task_param.area.left, task_param.area.top, task_param.area.width, task_param.area.height); */

    /* 提交任务: 完全参照 gpu_vector_fill_rect */
    jlgpu_update_task_by_id(dc->gpu_task_head, task_param.task_id, task_param.element_id, &task_param);
}


static void gpu_draw_bar(struct draw_context *dc, int x, int y, int width, int height, u32 fill_color, u8 percent)
{
    u16 id = 0;
    int elm_id = dc->elm->id;
    int task_id = GPU_TASK_ID(dc->page, id, dc->elm_index++);

    u8 a = fill_color >> 24;
    u16 rgb565 = fill_color & 0xffff;
    u8 r = ((rgb565 >> 11) & 0x1f) << 3;
    u8 g = ((rgb565 >> 5) & 0x3f) << 2;
    u8 b = ((rgb565 >> 0) & 0x1f) << 3;

    jlgpu_task_fill_param_init(task_id, elm_id, a, r, g, b);

    jlgpu_task_gradient_set_quality(JLGPU_RENDERING_QUALITY_MSAA_8X);


    /* 配置填充位置区域 */
    jlgpu_task_fill_set_draw(x, y, width + 1, height + 1);

    /*
       设置填充任务的限制区域，一般等于父控件区域。
       填充实际渲染区域为jlgpu_task_fill_set_draw、jlgpu_task_fill_set_area与path区域的交集。
     */
    jlgpu_task_fill_set_area(x, y, width + 1, height + 1);

    struct rect win;
    jlgpu_get_win_rect(&win);

    jl_path_t *path = jl_path_create();
    jl_path_append_rect(path, win.left + x, win.top + y, width, height, height);
    jl_path_end(path);

    /* jl_path_dump(path); */
    /* 使能矢量任务 */
    jlgpu_task_path_set_enable();
    /* 配置矢量路径 */
    jlgpu_task_path_set_path(path);
    /* =================================<< PATH配置结束 >>================================= */

    /* 缩放使能 */
    JLGPU_TASK_SCALE_CONFIG(&task_param.fill.tran);

    /* 旋转使能 */
    JLGPU_TASK_ROTATE_CONFIG(&task_param.fill.tran);

    /* 继承父控件变换 */
    JLGPU_TASK_INHERIT_PARENT(&task_param.fill.tran);

    /* 707N 兼容映射: 完全参照 gpu_vector_fill_rect */
    jlgpu_task_fill_param_map_707n();

    /* 创建GPU任务，并添加到head任务链中 */
    jlgpu_update_task_by_id(dc->gpu_task_head, task_param.task_id, task_param.element_id, &task_param);
}

/* ====================================================================================*/
/*  GPU 矢量图元直绘: line / line_by_angle / rect边框 / circle / airrect / polyline   */
/*  / linemeter / poly                                                                  */
/*  统一范式(参照 gpu_draw_bar / gpu_draw_ring_arc):                                    */
/*  - fill 任务 draw/area 填页面坐标(不加 win); path 几何显式加 win.left/top            */
/*  - 颜色统一 ARGB8565: (alpha<<24)|(rgb565&0xffff)                                    */
/*  - task_id 用 CRC16(&fill_color,4) 稳定标识同色图层                                   */
/* ====================================================================================*/

/* 拆 ARGB8565 -> a/r/g/b */
static inline void gpu_color_argb8565(u32 c, u8 *a, u8 *r, u8 *g, u8 *b)
{
    u16 rgb = c & 0xffff;
    *a = (c >> 24) & 0xff;
    *r = ((rgb >> 11) & 0x1f) << 3;
    *g = ((rgb >> 5) & 0x3f) << 2;
    *b = (rgb & 0x1f) << 3;
}

/* 提交一条 fill + vector path 任务
 * path 需已 jl_path_end; draw/area = 页面坐标(x,y,w,h) */
static void gpu_commit_fill_path(struct draw_context *dc, jl_path_t *path,
                                 int x, int y, int w, int h, u32 fill_color)
{
    u16 id = CRC16(&fill_color, 4);
    int elm_id = dc->elm->id;
    int task_id = GPU_TASK_ID(dc->page, id, dc->elm_index++);

    u8 a, r, g, b;
    gpu_color_argb8565(fill_color, &a, &r, &g, &b);

    jlgpu_task_fill_param_init(task_id, elm_id, a, r, g, b);

    jlgpu_task_gradient_set_quality(JLGPU_RENDERING_QUALITY_MSAA_8X);

    task_param.priority = dc->elm->prior;
    if (COLOR_VALID(fill_color)) {
        task_param.invisible = false;
    } else {
        task_param.invisible = dc->elm->css.invisible;
    }

    /* draw/area 页面坐标(与 bar 一致); 几何抗锯齿向外扩一点防截边 */
    jlgpu_task_fill_set_draw(x, y, w, h);
    jlgpu_task_fill_set_area(x, y, w, h);

    /* 矢量 path */
    jlgpu_task_path_set_enable();
    jlgpu_task_path_set_path(path);

    /* 缩放 / 旋转 / 父控件变换(参照 bar/ring) */
    JLGPU_TASK_SCALE_CONFIG(&task_param.fill.tran);
    JLGPU_TASK_ROTATE_CONFIG(&task_param.fill.tran);
    JLGPU_TASK_INHERIT_PARENT(&task_param.fill.tran);

    jlgpu_task_fill_param_map_707n();
    jlgpu_update_task_by_id(dc->gpu_task_head, task_param.task_id, task_param.element_id, &task_param);
}

/* 往 path 追加一段"圆头线刷"(中心线两端各延伸 half_w 的法向平行四边形 + 两端圆帽)
 * 坐标必须已叠加 win 偏移, 用于模拟有宽度线/折线 */
static void gpu_path_line_seg(jl_path_t *path, float x0, float y0, float x1, float y1, float half_w)
{
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = (float)sqrtf(dx * dx + dy * dy);
    if (len < 0.01f) {              /* 点退化, 只画一个圆点 */
        jl_path_append_circle(path, x0, y0, half_w, half_w);
        return;
    }
    float nx = -dy / len * half_w;  /* 单位法向 */
    float ny = dx / len * half_w;
    jl_path_move_to(path, x0 + nx, y0 + ny);
    jl_path_line_to(path, x1 + nx, y1 + ny);
    jl_path_line_to(path, x1 - nx, y1 - ny);
    jl_path_line_to(path, x0 - nx, y0 - ny);
    /* 回到起点闭合: jl_path_close 为空实现(not support), 必须显式回起点才会被填充 */
    jl_path_line_to(path, x0 + nx, y0 + ny);
    /* 圆头帽 */
    jl_path_append_circle(path, x0, y0, half_w, half_w);
    jl_path_append_circle(path, x1, y1, half_w, half_w);
}

/* 画线段, x/y 为页面坐标, width 为线宽(像素) */
static void gpu_draw_line(struct draw_context *dc, int x0, int y0, int x1, int y1, int width, u32 fill_color)
{
    if ((x0 == x1) && (y0 == y1)) {
        return;
    }
    if (width < 1) {
        width = 1;
    }
    float half = width * 0.5f;
    int pad = width / 2 + 1;
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);

    struct rect win;
    jlgpu_get_win_rect(&win);

    jl_path_t *path = jl_path_create();
    if (y0 == y1) {                 /* 水平线: 用圆角矩形(圆角=半宽 -> 胶囊), 最稳定 */
        jl_path_append_rect(path, win.left + MIN(x0, x1), win.top + y0 - half, dx, width, half);
    } else if (x0 == x1) {          /* 垂直线 */
        jl_path_append_rect(path, win.left + x0 - half, win.top + MIN(y0, y1), width, dy, half);
    } else {                        /* 斜线: 线刷四边形 + 两端圆帽 */
        gpu_path_line_seg(path, win.left + x0, win.top + y0, win.left + x1, win.top + y1, half);
    }
    jl_path_end(path);

    gpu_commit_fill_path(dc, path,
                         MIN(x0, x1) - pad, MIN(y0, y1) - pad,
                         dx + pad * 2, dy + pad * 2, fill_color);
}

/* 画带角度线段: 端点换算与 CPU draw_line_by_angle(get_arc_point)一致 */
static void gpu_draw_line_by_angle(struct draw_context *dc, int x, int y, int length, int angle, int width, u32 fill_color)
{
    if (length <= 0) {
        return;
    }
    int xe = x + ((length * _trigo_sin(angle)) >> TRIGO_SHIFT);
    int ye = y - ((length * _trigo_cos(angle)) >> TRIGO_SHIFT);
    gpu_draw_line(dc, x, y, xe, ye, width, fill_color);
}

/* 画矩形边框(1px, 参照 CPU draw_rect 四边语义), 圆角 0 */
static void gpu_draw_rect_border(struct draw_context *dc, int x, int y, int w, int h, u32 fill_color)
{
    if ((w <= 0) || (h <= 0)) {
        return;
    }
    struct rect win;
    jlgpu_get_win_rect(&win);
    float wx = win.left + x;
    float wy = win.top + y;

    jl_path_t *path = jl_path_create();
    if ((w <= 2) || (h <= 2)) {     /* 太窄直接实心 */
        jl_path_append_rect(path, wx, wy, w, h, 0);
    } else {
        /* 外框 - 内框挖空 = 1px 边框 */
        jl_path_set_fill_rule(path, JLGPU_EVEN_ODD);
        jl_path_append_rect(path, wx, wy, w, h, 0);
        jl_path_append_rect(path, wx + 1, wy + 1, w - 2, h - 2, 0);
    }
    jl_path_end(path);
    gpu_commit_fill_path(dc, path, x, y, w, h, fill_color);
}

/* 画实心圆, cx/cy 页面坐标 */
static void gpu_draw_circle(struct draw_context *dc, int cx, int cy, int radius, u32 fill_color)
{
    if (radius <= 0) {
        return;
    }
    struct rect win;
    jlgpu_get_win_rect(&win);
    int pad = 1;
    jl_path_t *path = jl_path_create();
    jl_path_append_circle(path, win.left + cx, win.top + cy, radius, radius);
    jl_path_end(path);
    gpu_commit_fill_path(dc, path, cx - radius - pad, cy - radius - pad,
                         radius * 2 + pad * 2, radius * 2 + pad * 2, fill_color);
}

/* 画圆角矩形(bg 填充或 border 边框), coords_rect 为页面坐标 */
static void gpu_draw_airrect(struct draw_context *dc, const arbirect_info_t *info)
{
    struct rect *rc = (struct rect *)&info->coords_rect;
    int x = rc->left;
    int y = rc->top;
    int w = rc->width;
    int h = rc->height;
    if ((w <= 0) || (h <= 0)) {
        return;
    }
    struct rect win;
    jlgpu_get_win_rect(&win);
    float wx = win.left + x;
    float wy = win.top + y;
    int radius = info->radius;
    if (radius < 0) {
        radius = 0;
    }

    jl_path_t *path = jl_path_create();
    if (info->border_en) {
        int bw = info->border_width;
        if (bw < 1) {
            bw = 1;
        }
        u32 fc = (0xffu << 24) | (info->border_color.full & 0xffff);
        if ((w <= bw * 2) || (h <= bw * 2)) {
            jl_path_append_rect(path, wx, wy, w, h, radius);
        } else {
            int r2 = radius - bw;
            if (r2 < 0) {
                r2 = 0;
            }
            jl_path_set_fill_rule(path, JLGPU_EVEN_ODD);
            jl_path_append_rect(path, wx, wy, w, h, radius);
            jl_path_append_rect(path, wx + bw, wy + bw, w - bw * 2, h - bw * 2, r2);
        }
        jl_path_end(path);
        gpu_commit_fill_path(dc, path, x, y, w, h, fc);
    } else if (info->bg_en) {
        u32 fc = (0xffu << 24) | (info->bg_color.full & 0xffff);
        jl_path_append_rect(path, wx, wy, w, h, radius);
        jl_path_end(path);
        gpu_commit_fill_path(dc, path, x, y, w, h, fc);
    } else {
        jl_path_destroy(path);
    }
}

/* 画多段线(smooth 与 newline 共用: GPU 下统一圆头/圆角连接, 2px 起画刷) */
static void gpu_draw_polyline(struct draw_context *dc, const newline_info_t *info)
{
    const ui_point_t *pts = info->point_array;
    int n = info->point_num;
    if ((!pts) || (n < 2)) {
        return;
    }
    struct rect *rc = (struct rect *)&info->coords_rect;
    struct rect win;
    jlgpu_get_win_rect(&win);

    int lw = info->style.line_width;
    if (lw < 2) {
        lw = 2;
    }
    float half = lw * 0.5f;
    int ox = rc->left;
    int oy = rc->top;

    jl_path_t *path = jl_path_create();
    for (int i = 0; i + 1 < n; i++) {
        gpu_path_line_seg(path,
                          win.left + ox + pts[i].x, win.top + oy + pts[i].y,
                          win.left + ox + pts[i + 1].x, win.top + oy + pts[i + 1].y,
                          half);
    }
    jl_path_end(path);
    gpu_commit_fill_path(dc, path, ox, oy, rc->width, rc->height,
                         (0xffu << 24) | (info->style.line_color.full & 0xffff));
}

/* 画凸多边形填充, 顶点坐标相对 coords_rect, 要求顺时针凸(与 CPU draw_poly 相同) */
static void gpu_draw_poly(struct draw_context *dc, const poly_info_t *info)
{
    const ui_point_t *pts = info->pntarray;
    int n = info->cnt;
    if ((!pts) || (n < 3)) {
        return;
    }
    struct rect *rc = (struct rect *)&info->coords_rect;
    struct rect win;
    jlgpu_get_win_rect(&win);
    int ox = rc->left;
    int oy = rc->top;

    int minx = 0x7fffffff, miny = 0x7fffffff;
    int maxx = -1, maxy = -1;
    for (int i = 0; i < n; i++) {
        int px = ox + pts[i].x;
        int py = oy + pts[i].y;
        if (px < minx) {
            minx = px;
        }
        if (px > maxx) {
            maxx = px;
        }
        if (py < miny) {
            miny = py;
        }
        if (py > maxy) {
            maxy = py;
        }
    }
    if ((maxx < minx) || (maxy < miny)) {
        return;
    }

    jl_path_t *path = jl_path_create();
    jl_path_move_to(path, win.left + ox + pts[0].x, win.top + oy + pts[0].y);
    for (int i = 1; i < n; i++) {
        jl_path_line_to(path, win.left + ox + pts[i].x, win.top + oy + pts[i].y);
    }
    /* 回到起点闭合: jl_path_close 为空实现(not support), 必须显式回起点才会被填充 */
    jl_path_line_to(path, win.left + ox + pts[0].x, win.top + oy + pts[0].y);
    jl_path_end(path);

    u32 fc = ((u32)info->opa << 24) | (info->bg_color.full & 0xffff);
    gpu_commit_fill_path(dc, path, minx, miny, maxx - minx + 1, maxy - miny + 1, fc);
}

/* 画 linemeter 刻度尺(GPU 矢量版): 逐根刻度用每个刻度一个 fill+path 任务
 * 与 ui_draw_bar / gpu_vector_fill_rect 同构(已验证可显示的组合: fill 任务 + vector path)
 * - 只画激活刻度(与 CPU ui_linemeter_draw_scale 一致: 非激活刻度只赋色不画线)
 * - 每根刻度颜色用 ui_color_mix 逐根计算, 与 CPU 同源 */
static void gpu_draw_linemeter(struct draw_context *dc, const linemeter_info_t *info)
{
    struct rect *rc = (struct rect *)&info->coords_rect;
    int r_out = rc->width / 2;
    int line_cnt = info->line_cnt;
    if ((r_out <= 0) || (line_cnt < 2)) {
        return;
    }
    int r_in = r_out - info->style.scale_width;
    if (r_in < 1) {
        r_in = 1;
    }
    if (r_in >= r_out) {
        return;
    }

    int32_t span = info->max_value - info->min_value;
    if (span <= 0) {
        return;
    }
    int32_t cur = info->cur_value - info->min_value;
    if (cur <= 0) {                 /* CPU: cur_value == min_value 时不画任何刻度 */
        return;
    }
    if (cur > span) {
        cur = span;
    }
    /* 激活到第几根刻度: level = (cur-min)*(line_cnt-1)/(max-min), 与 CPU 一致 */
    int level = (int)(((long long)cur * (line_cnt - 1)) / span);
    if (level > line_cnt - 1) {
        level = line_cnt - 1;
    }

    int cx = rc->left + r_out;
    int cy = rc->top + r_out;
    /* 第 0 根刻度角度: CPU angle_ofs + 90 + (360 - scale_angle)/2, 0 度 = 3 点钟顺时针 */
    int sa = info->angle_ofs + 90 + (360 - info->scale_angle) / 2;

    int lw = info->style.line_width;
    if (lw < 1) {
        lw = 1;
    }
    float half = lw * 0.5f;

    struct rect win;
    jlgpu_get_win_rect(&win);

    /* 调试打印: 确认函数被调用及关键参数 */
    printf("%s() - %d, rc[%d, %d, %d, %d], win[%d, %d], r_out: %d, r_in: %d, "
           "cur: %d, level: %d, sa: %d, lw: %d\n",
           __func__, __LINE__, rc->left, rc->top, rc->width, rc->height,
           win.left, win.top, r_out, r_in, (int)info->cur_value, level, sa, lw);

    for (int i = 0; i <= level; i++) {
        /* 第 i 根刻度角(与 CPU 同式) */
        int a = sa + (info->scale_angle * i) / (line_cnt - 1);
        float cos_a = _trigo_cos(a) / 32768.0f;
        float sin_a = _trigo_sin(a) / 32768.0f;
        /* 刻度两端: 内半径 r_in -> 外半径 r_out (页面坐标) */
        float px0 = cx + r_in * cos_a;
        float py0 = cy + r_in * sin_a;
        float px1 = cx + r_out * cos_a;
        float py1 = cy + r_out * sin_a;

        float dx = px1 - px0;
        float dy = py1 - py0;
        float len = (float)sqrtf(dx * dx + dy * dy);
        if (len < 0.01f) {
            continue;
        }
        float nx = -dy / len * half;    /* 单位法向半宽 */
        float ny = dx / len * half;

        /* 方头细四边形(path 几何加 win, 与 bar 一致), 显式回起点闭合 */
        jl_path_t *path = jl_path_create();
        jl_path_move_to(path, win.left + px0 + nx, win.top + py0 + ny);
        jl_path_line_to(path, win.left + px1 + nx, win.top + py1 + ny);
        jl_path_line_to(path, win.left + px1 - nx, win.top + py1 - ny);
        jl_path_line_to(path, win.left + px0 - nx, win.top + py0 - ny);
        jl_path_line_to(path, win.left + px0 + nx, win.top + py0 + ny);
        jl_path_end(path);

        /* 该根刻度颜色: 与 CPU ui_color_mix(grad_color, main_color, 255*i/line_cnt) 同源 */
        ui_color_t c = ui_color_mix(info->style.scale_grad_color, info->style.line_color,
                                    (u8)(255 * i / line_cnt));
        u32 fc = (0xffu << 24) | (c.full & 0xffff);

        /* draw/area 用页面坐标(不加 win), 与 bar 一致 */
        int minx = (int)MIN(px0, px1) - lw;
        int miny = (int)MIN(py0, py1) - lw;
        int maxx = (int)MAX(px0, px1) + lw;
        int maxy = (int)MAX(py0, py1) + lw;

        gpu_commit_fill_path(dc, path, minx, miny, maxx - minx + 1, maxy - miny + 1, fc);
    }
}

/* 曲线描边(GPU 矢量版): 把平滑曲线用圆头线刷描一遍, 复用 fill+path 范式 */
static void gpu_draw_curve_grad_vec_line(struct draw_context *dc, const struct curve_grad_info *info,
        const int *curve, int x_max)
{
    int lw = info->line_width;
    if (lw < 0) {
        lw = -lw;
    }
    if (lw < 1) {
        lw = 1;
    }
    float half = lw * 0.5f;

    struct rect win;
    jlgpu_get_win_rect(&win);
    float wx = win.left + info->x;
    float wy = win.top + info->y;

    jl_path_t *path = jl_path_create();
    for (int i = 0; i < x_max; i++) {
        gpu_path_line_seg(path, wx + i, wy + curve[i], wx + i + 1, wy + curve[i + 1], half);
    }
    jl_path_end(path);

    u32 fc = (0xffu << 24) | (info->color & 0xffff);
    gpu_commit_fill_path(dc, path, info->x, info->y, info->width, info->height, fc);
}

/* 曲线渐变图(GPU 矢量版): 曲线下方面积 path + 线性渐变任务
 * 参照 gpu_demo 的 draw_cubic_bezier_curve_by_path_with_linear_gradient() 的配置序列,
 * 注意两点与 fill 任务不同: ① 要设 set_quality(MSAA_8X); ② 不调用 map_707n(fill 专属映射) */
static void gpu_draw_curve_grad_vec(struct draw_context *dc, const struct curve_grad_info *info)
{
    if ((!info->points) || (info->points_num < 2)) {
        return;
    }
    int w = info->width;
    int h = info->height;
    if ((w <= 0) || (h <= 0)) {
        return;
    }
    int x_max = info->points[info->points_num - 1].x;
    if (x_max > w) {
        x_max = w;
    }
    if (x_max < 1) {
        return;
    }

    /* 平滑曲线: 每个 x 对应的 y(与 A8 版共用同一算法) */
    int *curve = compute_smooth_curve(info->points, info->points_num, x_max, h);
    if (!curve) {
        return;
    }

    struct rect win;
    jlgpu_get_win_rect(&win);
    /* 参照 demo: 渐变任务的 draw/几何与 path 用同一坐标系(GPU 绝对坐标 = 页面 + win) */
    int gx = win.left + info->x;
    int gy = win.top + info->y;

    /* 图表坐标约定: points 的 y 从底部基线量起(图表习惯, 原点在左下角),
     * 屏幕原点在左上角, 故曲线 y 需做一次上下翻转: 屏幕 y = h - curve[i] */
    int cy0 = h - curve[0];
    if (cy0 < 0) {
        cy0 = 0;
    } else if (cy0 > h) {
        cy0 = h;
    }

    /* 曲线与基线之间的面积: 沿曲线走一遍 -> 右下(基线) -> 左下 -> 回到起点 */
    jl_path_t *path = jl_path_create();
    jl_path_move_to(path, gx, gy + cy0);
    for (int i = 1; i <= x_max; i++) {
        int cy = h - curve[i];
        if (cy < 0) {
            cy = 0;
        } else if (cy > h) {
            cy = h;
        }
        jl_path_line_to(path, gx + i, gy + cy);
    }
    jl_path_line_to(path, gx + x_max, gy + h);
    jl_path_line_to(path, gx, gy + h);
    /* jl_path_close 为空实现(not support), 必须显式回起点才会被填充 */
    jl_path_line_to(path, gx, gy + cy0);
    jl_path_end(path);

    u16 id = 0;
    int elm_id = dc->elm->id;
    int task_id = GPU_TASK_ID(dc->page, id, dc->elm_index++);

    u8 r = RGB565_R(info->color);
    u8 g = RGB565_G(info->color);
    u8 b = RGB565_B(info->color);

    jlgpu_task_gradient_param_init(task_id, elm_id);
    /* 参照 demo: 渐变任务需设置抗锯齿质量 */
    jlgpu_task_gradient_set_quality(JLGPU_RENDERING_QUALITY_MSAA_8X);
    /* 渐变必须使能变换 */
    jlgpu_task_gradient_set_trans_mode(JLGPU_TRANS_MODE_AFFINE);
    task_param.priority = dc->elm->prior;

    /* 颜色表: 顶部(曲线侧)浓 -> 底部(基线)渐隐, alpha 峰值与原 A8 版一致(200) */
    /* uint32_t *clut = (uint32_t *)malloc(sizeof(uint32_t) * 3); */
    /* extern int gpu_buf_add(u8 * buf, u32 size); */
    /* gpu_buf_add((u8 *)clut, sizeof(uint32_t) * 3); */

    uint32_t *clut = (uint32_t *)gpu_buf_get_or_add(elm_id, task_id, GPU_BUF_IDX_GRAD_CLUT, sizeof(uint32_t) * 3);
    ASSERT(clut, "Error, get gradient clut buf faild!\n");
    clut[0] = (0xffu << 24) | (r << 16) | (g << 8) | b;
    clut[1] = (0xffu << 24) | ((r>>1) << 16) | ((g>>1) << 8) | (b >> 1);
    clut[2] = (0xffu << 24) | ((r>>3) << 16) | ((g>>3) << 8) | (b >> 3);

    /* static uint32_t clut[] = { */
    /* ARGB8888(0xff, 242, 66, 51), */
    /* ARGB8888(0xff, 246, 101, 89), */
    /* ARGB8888(0xff, 252, 231, 229), */
    /* }; */
    jlgpu_task_gradient_set_clut(clut, 1, JLGPU_CLUT_FORMAT_ARGB8888);
    jlgpu_task_gradient_set_spread_mode(JLGPU_COLOR_RAMP_SPREAD_PAD);

    jlgpu_task_gradient_set_affine_translate(gx, gy);
    jlgpu_task_gradient_set_draw(gx, gy, w, h);
    /* 竖直方向的线性渐变(与曲线一起上下翻转后: 顶部 -> 底部) */
    jlgpu_task_gradient_set_linear(gx, gy, gx, gy + h);
    jlgpu_task_gradient_set_grad_mode(JLGPU_GRAD_MODE_LINEAR_GRADIENT);
    /* 限制区域取整个 GPU 窗口(参照 demo) */
    jlgpu_task_gradient_set_area(win.left, win.top, win.width, win.height);

    /* 矢量 path 作为裁剪区域 */
    jlgpu_task_path_set_enable();
    jlgpu_task_path_set_path(path);

    /* 参照 demo: 渐变任务不调用 jlgpu_task_fill_param_map_707n()(那是 fill 专属映射,
     * 会把 draw 再平移一次并做 fill 颜色处理, 会导致渐变异常) */
    jlgpu_update_task_by_id(dc->gpu_task_head, task_param.task_id, task_param.element_id, &task_param);

    /* 可选: 曲线描边(与原 A8 版一致, line_width 非 0 时描边) */
    if (info->line_width != 0) {
        gpu_draw_curve_grad_vec_line(dc, info, curve, x_max);
    }

    free(curve);
}

int gpu_vector_draw(struct draw_context *dc, u8 *buf, int x, int y, int width, int height, void *cb, void *priv, int priv_len, int id)
{
    if (id == DRAW_RING) {
        struct gpu_vec_ring_info *info = (struct gpu_vec_ring_info *)priv;
        /* trans 为末尾追加字段: 旧调用方按旧 sizeof 传入时不读, 回落到"不变换" */
        const struct gpu_ring_trans *trans = (priv_len >= (int)sizeof(struct gpu_vec_ring_info)) ? &info->trans : NULL;
        if ((info->curr_angle - info->start_angle) == 360) {
            gpu_draw_ring_full(dc, info->center_x, info->center_y, info->inner_radius, info->outer_radius, info->start_angle, info->curr_angle, info->fill_color, trans);
        } else {
            gpu_draw_ring_arc(dc, info->center_x, info->center_y, info->inner_radius, info->outer_radius, info->start_angle, info->curr_angle, info->fill_color, trans);
        }
    } else if (id == DRAW_BAR) {
        struct gpu_vector_bar_info *info = (struct gpu_vector_bar_info *)priv;
        gpu_draw_bar(dc, info->x, info->y, info->width, info->height, info->color, info->percent);
    } else if ((id == FILL_RECT) || (id == DRAW_RECT)) {
        struct _rect *info = (struct _rect *)priv;
        u32 fc = (0xffu << 24) | (info->color & 0xffff);
        if (id == FILL_RECT) {
            gpu_vector_fill_rect(dc, x, y, width, height, fc);
        } else {
            gpu_draw_rect_border(dc, info->rectangle.left, info->rectangle.top,
                                 info->rectangle.width, info->rectangle.height, fc);
        }
    } else if ((id == DRAW_LINE) || (id == DRAW_LINE_BY_ANGLE)) {
        struct gpu_vector_line *info = (struct gpu_vector_line *)priv;
        u32 fc = (0xffu << 24) | (info->color & 0xffff);
        int lw = (info->width > 0) ? info->width : DRAW_LINE_DEFAULT_WIDTH;
        if (id == DRAW_LINE) {
            gpu_draw_line(dc, info->x_begin, info->y_begin, info->x_end, info->y_end, lw, fc);
        } else {
            gpu_draw_line_by_angle(dc, info->x_begin, info->y_begin, info->length, info->angle, lw, fc);
        }
    } else if (id == DRAW_CIRCLE) {
        struct circle_info *info = (struct circle_info *)priv;
        u32 fc = ((u32)info->alpha << 24) | (info->color & 0xffff);
        gpu_draw_circle(dc, info->center_x, info->center_y, info->radius, fc);
    } else if (id == DRAW_AIRECT) {
        gpu_draw_airrect(dc, (arbirect_info_t *)priv);
    } else if ((id == DRAW_NEWLINE) || (id == DRAW_SMOOTH_LINE)) {
        gpu_draw_polyline(dc, (newline_info_t *)priv);
    } else if (id == DRAW_POLY) {
        gpu_draw_poly(dc, (poly_info_t *)priv);
    } else if (id == DRAW_LINEMETER) {
        gpu_draw_linemeter(dc, (linemeter_info_t *)priv);
    } else if (id == DRAW_CURVE_GRAD) {
        gpu_draw_curve_grad_vec(dc, (const struct curve_grad_info *)priv);
    }
    return 0;
}


void gpu_vector_draw_line(void *_dc, int x0, int y0, int x1, int y1, int color)
{
    struct gpu_vector_line line_info;
    line_info.x_begin = x0;
    line_info.y_begin = y0;
    line_info.x_end = x1;
    line_info.y_end = y1;
    line_info.width = DRAW_LINE_DEFAULT_WIDTH;
    line_info.color = color;
    gpu_vector_draw(_dc, NULL, x0, y0, x1 - x0 + 1, y1 - y0 + 1, NULL, &line_info, sizeof(struct gpu_vector_line), DRAW_LINE);
}

void gpu_vector_draw_line_width(void *_dc, int x0, int y0, int x1, int y1, int line_width, int color)
{
    struct gpu_vector_line line_info;
    line_info.x_begin = x0;
    line_info.y_begin = y0;
    line_info.x_end = x1;
    line_info.y_end = y1;
    line_info.width = line_width;
    line_info.color = color;

    gpu_vector_draw(_dc, NULL, x0, y0, x1 - x0 + 1, y1 - y0 + 1, NULL, &line_info, sizeof(struct gpu_vector_line), DRAW_LINE);
}

void gpu_vector_draw_line_by_angle(void *_dc, int x, int y, int length, int angle, int color)
{
    struct gpu_vector_line line_info;
    line_info.x_begin = x;
    line_info.y_begin = y;
    line_info.color = color;
    line_info.length = length;
    line_info.angle = angle;
    line_info.width = DRAW_LINE_DEFAULT_WIDTH;
    gpu_vector_draw(_dc, NULL, 0, 0, 240, 240, NULL, &line_info, sizeof(struct gpu_vector_line), DRAW_LINE_BY_ANGLE);
}


void gpu_vector_draw_rect(void *_dc, int x, int y, int width, int height, int color)
{
    struct _rect rect;
    rect.rectangle.left = x;
    rect.rectangle.top = y;
    rect.rectangle.width = width;
    rect.rectangle.height = height;
    rect.color = color;
    gpu_vector_draw(_dc, NULL, x, y, width, height, NULL, &rect, sizeof(struct _rect), DRAW_RECT);
}

void gpu_vector_draw_alpha_ring(void *_dc, int x, int y, int radius_big, int radius_small, int color, u8 alpha)
{
    struct gpu_vec_ring_info info = {0};
    info.center_x = x;
    info.center_y = y;
    info.inner_radius = radius_small;
    info.outer_radius = radius_big;
    info.start_angle = 0;
    info.curr_angle = 360;
    info.fill_color = ((u32)(alpha & 0xff) << 24) | (color & 0xffff);

    gpu_vector_draw(_dc, NULL, x - radius_big, y - radius_big, x + radius_big, y + radius_big, NULL, &info, sizeof(struct gpu_vec_ring_info), DRAW_RING);
}


void gpu_vector_draw_ring(void *_dc, int x, int y, int radius_big, int radius_small, int angle_begin, int angle_end, int color, int percent)
{
    ASSERT(radius_small <= radius_big);
    ASSERT(angle_begin <= angle_end);
    if ((percent < 0) || (percent > 100)) {   /* 与 CPU draw_ring 一致 */
        return;
    }
    int curr_angle = angle_begin + (angle_end - angle_begin) * percent / 100;

    struct gpu_vec_ring_info info = {0};
    info.center_x = x;
    info.center_y = y;
    info.inner_radius = radius_small;
    info.outer_radius = radius_big;
    info.start_angle = angle_begin;
    info.curr_angle = curr_angle;
    info.fill_color = (0xffu << 24) | (color & 0xffff);

    gpu_vector_draw(_dc, NULL, x - radius_big, y - radius_big, x + radius_big, y + radius_big, NULL, &info, sizeof(struct gpu_vec_ring_info), DRAW_RING);
}


void gpu_vector_draw_ring_trans(void *_dc, int x, int y, int radius_big, int radius_small,
                                int angle_begin, int angle_end, int color, int percent,
                                const struct gpu_ring_trans *trans)
{
    ASSERT(radius_small <= radius_big);
    ASSERT(angle_begin <= angle_end);

    if ((percent < 0) || (percent > 100)) {   /* 与 CPU draw_ring 一致 */
        return;
    }
    int curr_angle = angle_begin + (angle_end - angle_begin) * percent / 100;

    struct gpu_vec_ring_info info = {0};
    info.center_x = x;
    info.center_y = y;
    info.inner_radius = radius_small;
    info.outer_radius = radius_big;
    info.start_angle = angle_begin;
    info.curr_angle = curr_angle;
    info.fill_color = (0xffu << 24) | (color & 0xffff);
    if (trans) {
        info.trans = *trans;
    }

    gpu_vector_draw(_dc, NULL, x - radius_big, y - radius_big, x + radius_big, y + radius_big, NULL, &info, sizeof(struct gpu_vec_ring_info), DRAW_RING);
}


void gpu_vector_draw_bar(void *_dc, int x, int y, int width, int height, int color, int percent, int wait_sync)
{
    struct gpu_vector_bar_info info = {0};
    info.x = x;
    info.y = y;
    info.width = width;
    info.height = height;
    info.color = color;
    info.percent = percent;
    info.alpha = 0xff;
    info.wait_sync = wait_sync;
    gpu_vector_draw(_dc, NULL, x, y, width, height, NULL, &info, sizeof(struct gpu_vector_bar_info), DRAW_BAR);
}


void gpu_vector_draw_airrect(void *_dc, int x, int y, int width, int height, int color, int radius)
{
    arbirect_info_t info = {0};
    info.coords_rect.left = x;
    info.coords_rect.top = y;
    info.coords_rect.width = width;
    info.coords_rect.height = height;
    info.radius = radius;

    //设置矩形颜色填充
    info.bg_en = 1;
    info.bg_color.full = color;
    info.bg_limit_rect = NULL;

    //设置矩形边框
    info.border_en = 0;
    gpu_vector_draw(_dc, NULL, x, y, width, height, NULL, &info, sizeof(arbirect_info_t), DRAW_AIRECT);
}


void gpu_vector_draw_airrect_border(void *_dc, int x, int y, int width, int height, int color, int radius, int border_width)
{
    arbirect_info_t info = {0};
    info.coords_rect.left = x;
    info.coords_rect.top = y;
    info.coords_rect.width = width;
    info.coords_rect.height = height;
    info.radius = radius;

    //设置矩形颜色填充
    info.bg_en = 0;
    /* info.bg_color.full = color; */
    /* info.bg_limit_rect = NULL; */

    //设置矩形边框
    info.border_en = 1;
    info.border_color.full = color;
    info.border_width = border_width;
    gpu_vector_draw(_dc, NULL, x, y, width, height, NULL, &info, sizeof(arbirect_info_t), DRAW_AIRECT);
}


void gpu_vector_draw_alpha_bar(void *_dc, int x, int y, int width, int height, int color, int percent, int alpha)
{
    struct gpu_vector_bar_info info = {0};
    info.x = x;
    info.y = y;
    info.width = width;
    info.height = height;
    info.color = ((u32)(alpha & 0xff) << 24) | (color & 0xffff);
    info.percent = percent;
    info.alpha = alpha;

    gpu_vector_draw(_dc, NULL, x, y, width, height, NULL, &info, sizeof(struct gpu_vector_bar_info), DRAW_BAR);
}

void gpu_vector_draw_linemeter(void *_dc, const linemeter_info_t *info)
{
    gpu_vector_draw(_dc, NULL, info->coords_rect.left, info->coords_rect.top,
                    info->coords_rect.width, info->coords_rect.height,
                    NULL, (void *)info, sizeof(linemeter_info_t), DRAW_LINEMETER);
}

void gpu_vector_draw_circle(void *_dc, int x, int y, int radius, int color, u8 alpha)
{
    struct circle_info info = {0};
    info.center_x = x;
    info.center_y = y;
    info.radius = radius;
    info.color = color & 0xffff;
    info.alpha = alpha;
    info.dont_output = 0;
    gpu_vector_draw(_dc, NULL, x - radius, y - radius, x + radius, y + radius, NULL, &info, sizeof(struct circle_info), DRAW_CIRCLE);
}


void gpu_vector_draw_curve_grad(void *_dc, int x, int y, int width, int height, struct cg_point *points, int points_num, int line_width, u32 color)
{
    struct curve_grad_info info = {0};
    info.x = x;
    info.y = y;
    info.width = width;
    info.height = height;
    info.points = points;
    info.points_num = points_num;
    info.line_width = line_width;
    info.color = color;
    gpu_vector_draw(_dc, NULL, x, y, width, height, NULL, &info, sizeof(struct curve_grad_info), DRAW_CURVE_GRAD);
}


void gpu_vector_draw_poly_line(void *_dc, int x, int y, int width, int height, ui_point_t *points, int points_num, int line_width, u32 color)
{
    newline_info_t info = {0};
    info.coords_rect.left = x;
    info.coords_rect.top = y;
    info.coords_rect.width = width;
    info.coords_rect.height = height;
    info.style.line_width = line_width;
    info.style.line_color.full = color;
    info.point_array = points;
    info.point_num = points_num;
    gpu_vector_draw(_dc, NULL, x, y, width, height, NULL, &info, sizeof(newline_info_t), DRAW_SMOOTH_LINE);
}


int gpu_vector_draw_slidebar(struct draw_context *dc, u32 fg_color, u32 bg_color, int percent, int x, int y, int width, int height, SLIDEBAR_STYLE style)
{
    int fg_x, fg_y, fg_width, fg_height;
    switch (style) {
    case DRAW_SLIDEBAR_HORIZONTAL_LEFT:
        ASSERT(width > height);
        fg_width = (width - height) * percent / 100 + height;
        fg_height = height;
        fg_x = x;
        fg_y = y;
        break;
    case DRAW_SLIDEBAR_HORIZONTAL_RIGHT:
        ASSERT(width > height);
        fg_width = (width - height) * percent / 100 + height;
        fg_height = height;
        fg_x = x + width - fg_width;
        fg_y = y;
        break;
    case DRAW_SLIDEBAR_VERTICAL_TOP:
        ASSERT(height < width);
        fg_width = width;
        fg_height = (height - width) * percent / 100 + width;
        fg_x = x;
        fg_y = y;
        break;
    case DRAW_SLIDEBAR_VERTICAL_BTM:
        ASSERT(height < width);
        fg_width = width;
        fg_height = (height - width) * percent / 100 + width;
        fg_x = x;
        fg_y = y + height - fg_height;
        break;
    }
    //bg
    gpu_vector_draw_bar(dc, x, y, width, height, bg_color, 100, 0);
    //fg
    gpu_vector_draw_bar(dc, fg_x, fg_y, fg_width, fg_height, fg_color, 100, 0);
    return 0;
}
