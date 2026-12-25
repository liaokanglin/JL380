#ifndef __UI_PLATFORM_H__
#define __UI_PLATFORM_H__

#include "control.h"

/* GPU task id 产生 */
#define GPU_TASK_ID(page, id, index)	((page << 26) | (0 << 24) | (id << 8) | index)

#define PRINTF_RECT(s,r)	{printf("[]%s %d %s(%d %d %d %d)",__func__,__LINE__,s,r->left,r->top,r->width,r->height);}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief JLGPU_TASK_ROTATE_CONFIG 配置GPU任务的旋转参数
 */
/* ------------------------------------------------------------------------------------*/
#define JLGPU_TASK_ROTATE_CONFIG(tran) \
{ \
	task_param.rotate_en = dc->elm->rotate_en; \
	if (task_param.rotate_en && dc->elm->css.part) { \
		(tran)->rotate_cx = dc->elm->css.part->rotate.cent_x; \
		(tran)->rotate_cy = dc->elm->css.part->rotate.cent_y; \
		(tran)->rotate_dx = dc->elm->css.part->rotate.dx; \
		(tran)->rotate_dy = dc->elm->css.part->rotate.dy; \
		(tran)->rotate_angle = dc->elm->css.part->rotate.angle; \
		log_debug("%s(), rotate_en: %d, cx:%d, cy:%d, dx:%d, dy:%d, angle:%f\n", __func__, \
				task_param.rotate_en, (tran)->rotate_cx, (tran)->rotate_cy, \
				(tran)->rotate_dx, (tran)->rotate_dy, (tran)->rotate_angle); \
	} \
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief JLGPU_TASK_SCALE_CONFIG 配置GPU任务的缩放参数
 */
/* ------------------------------------------------------------------------------------*/
#define JLGPU_TASK_SCALE_CONFIG(tran) \
{ \
	task_param.scale_en = dc->elm->ratio_en; \
	if (task_param.scale_en && dc->elm->css.part) { \
		(tran)->ratio_w = dc->elm->css.part->ratio.ratio_w; \
		(tran)->ratio_h = dc->elm->css.part->ratio.ratio_h; \
		log_debug("%s(), scale_en: %d, ratio_w: %f, ratio_h: %f\n", __func__, \
				task_param.scale_en, (tran)->ratio_w, (tran)->ratio_h); \
	} \
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief INHERIT_PARENT_AFFINE 继承父控件的变换矩阵
 */
/* ------------------------------------------------------------------------------------*/
#define INHERIT_PARENT_AFFINE(tran) \
{ \
	for (; elm; elm = elm->parent) { \
		pJLGPUTaskUnit_t task_parent = jlgpu_get_task_by_id(dc->gpu_task_head, JLGPU_ID_NONE, elm->id); \
		if (task_parent && task_parent->info.matrix) { \
			log_info("%s(), get parent affine! parent elm_id: 0x%x\n", __func__, elm->id); \
			task_param.matrix = task_parent->info.matrix; \
			struct rect parent_rect = {0}; \
			ui_core_get_element_rect_relative_screen(elm, &parent_rect); \
			/* ui_core_get_element_rect_relative_parent(elm, &parent_rect); */ \
			/* DUMP_RECT(__func__, __LINE__, "parent", &parent_rect); */ \
			task_param.draw.left -= (/* parent_rect.left < 0 ? 0 : */ parent_rect.left); \
			task_param.draw.top -= (/* parent_rect.top < 0 ? 0 : */ parent_rect.top); \
			if (task_param.draw.height <= 0 || task_param.draw.width <= 0) { \
				task_param.invisible = true; \
			} \
			if (task_param.rotate_en) { \
				(tran)->rotate_dx -= parent_rect.left; \
				(tran)->rotate_dy -= parent_rect.top; \
			} \
		} \
	} \
}


/* ------------------------------------------------------------------------------------*/
/**
 * @brief JLGPU_TASK_INHERIT_PARENT 继承父控件的GPU参数
 *
 * 注意：这里可能会修改task_param的draw参数，应放到draw参数赋值之后
 */
/* ------------------------------------------------------------------------------------*/
#define JLGPU_TASK_INHERIT_PARENT(tran) \
{ \
	if (dc->elm && dc->elm->parent) { \
		log_debug("%s(), get parent info!:%x\n", __func__,dc->elm->id); \
		struct element *elm = dc->elm->parent; \
		struct element *par = elm->parent; \
		if ((par) && (ui_id2type(par->id) == CTRL_TYPE_GRID)) { \
			elm = par; \
		} \
		u8 is_overstepping_parent; \
		pJLGPUTaskUnit_t task_parent = jlgpu_get_task_by_id(dc->gpu_task_head, JLGPU_ID_NONE, elm->id); \
		if (task_parent) { \
			is_overstepping_parent = false; \
            struct element *elm = ui_core_get_element_by_id(task_parent->info.element_id); \
            if (elm) { \
                ui_core_get_element_rect_relative_screen(elm, &task_param.area); \
                jlgpu_shift_rect(&task_param.area); \
            } else { \
			    jlgpu_get_task_rect(task_parent, &task_param.area); \
            } \
		} else { \
			is_overstepping_parent = true; \
			/* ui_core_get_element_abs_rect(elm, &task_param.area); */ \
			ui_core_get_element_rect_relative_screen(elm, &task_param.area); \
		} \
		log_info("%s(), parent area[%d, %d, %d, %d]\n", __func__, \
				task_param.area.left, task_param.area.top, task_param.area.width, task_param.area.height); \
		INHERIT_PARENT_AFFINE(tran); \
		if (task_param.matrix && is_overstepping_parent) { \
			gpu_boundbox_t parent_area; \
			parent_area.minx = task_param.area.left; \
			parent_area.maxx = task_param.area.width + parent_area.minx; \
			parent_area.miny = task_param.area.top; \
			parent_area.maxy = task_param.area.height + parent_area.miny; \
			gpu_matrix_get_boundbox(task_param.matrix, &parent_area, &parent_area); \
			task_param.area.left = parent_area.minx; \
			task_param.area.width = parent_area.maxx - parent_area.minx; \
			task_param.area.top = parent_area.miny; \
			task_param.area.height = parent_area.maxy - parent_area.miny; \
		} else if (is_overstepping_parent) { \
			jlgpu_shift_rect(&task_param.area); \
			/* struct lcd_info *lcd_info = &(((struct ui_priv *)__this)->info); */ \
			/* task_param.area.left += ((GPU_BOUND_BOX_MAX - lcd_info->width) / 2); */ \
			/* task_param.area.top += ((GPU_BOUND_BOX_MAX - lcd_info->height) / 2); */ \
		} \
	} \
}

#endif
