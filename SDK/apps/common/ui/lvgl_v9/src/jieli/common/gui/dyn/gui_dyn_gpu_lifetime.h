/**
 * @file gui_dyn_gpu_lifetime.h
 * @brief 管理 RAM 中 dyn 缓冲区与 GPU 任务链之间的引用关系。
 *
 * 页面释放自身引用后，缓冲区须保留到所有 GPU 引用均撤销。
 * 按缓冲区地址管理，不限制文件名称；Flash 直接映射资源不登记。
 */
#ifndef GUI_DYN_GPU_LIFETIME_H
#define GUI_DYN_GPU_LIFETIME_H
#include "../../../../lv_conf_internal.h"
#include <stdint.h>
/* 通用修复开关：1 启用引用保护，0 恢复原有缓冲区释放方式。 */
#ifndef LV_DYN_GPU_LIFETIME_ENABLE
#define LV_DYN_GPU_LIFETIME_ENABLE 1
#endif
#if LV_DYN_GPU_LIFETIME_ENABLE && LV_USE_GUI_PARSE_DYN && LV_USE_DRAW_JLGPU && LV_USE_DRAW_JLGPU_LIST
#define GUI_DYN_GPU_LIFETIME_ACTIVE 1
#else
#define GUI_DYN_GPU_LIFETIME_ACTIVE 0
#endif
#if GUI_DYN_GPU_LIFETIME_ACTIVE
/* 前 4 个不同缓冲区使用固定槽，常见绘制路径无需额外分配。
 * 更多缓冲区使用扩展链表；分配失败时拒绝提交对应任务。 */
#define GUI_DYN_GPU_REFS_CAPACITY 4
typedef struct gui_dyn_gpu_owner gui_dyn_gpu_owner_t;
typedef struct gui_dyn_gpu_ref gui_dyn_gpu_ref_t;
typedef struct {
    gui_dyn_gpu_owner_t *owner[GUI_DYN_GPU_REFS_CAPACITY]; /* 固定引用槽，同一缓冲区去重。 */
    gui_dyn_gpu_ref_t *overflow;                         /* 超出固定槽的引用，随任务链清理。 */
} gui_dyn_gpu_refs_t;
#ifdef __cplusplus
extern "C" {
#endif
/**
 * @brief 保持 data 所属 RAM dyn 缓冲区的引用。
 * @param refs 当前 GPU context 的引用集合，首次使用前须清零。
 * @param data GPU 任务将使用的资源地址，可指向缓冲区内部。
 * @return 1 表示可继续提交任务；0 表示保持引用失败，调用方须放弃提交。
 * @note 未登记的地址无需保持引用；同一任务链重复引用同一缓冲区仅计数一次。
 */
int gui_dyn_gpu_retain(gui_dyn_gpu_refs_t *refs, const void *data);
/**
 * @brief 任务链清理或 context 销毁时，撤销全部固定槽与扩展链表引用。
 * @param refs 待清理的引用集合；清理完成后可复用。
 * @note 调用方须保证该任务链已不再执行，且同一 context 的提交与清理已串行化。
 */
void gui_dyn_gpu_release_refs(gui_dyn_gpu_refs_t *refs);
#ifdef __cplusplus
}
#endif
#else
#define gui_dyn_gpu_retain(...) 1
#define gui_dyn_gpu_release_refs(...) ((void)0)
#endif
#endif
