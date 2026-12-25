/**
 * @file gui_stub.h
 * @brief 思澈 GUI 框架 → 杰理平台桩函数
 *
 * 思澈平台的 gui_app_fwk.h / custom_trans_anim.h 在杰理平台不存在，
 * 此处提供桩函数使编译通过。实际 GUI 功能需根据杰理 UI 框架重新实现。
 */

#ifndef __GUI_STUB_H__
#define __GUI_STUB_H__

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- gui_app_fwk 桩 ---- */
typedef enum {
    GUI_APP_MSG_ONSTART,
    GUI_APP_MSG_ONRESUME,
    GUI_APP_MSG_ONPAUSE,
    GUI_APP_MSG_ONSTOP,
} gui_app_msg_type_t;

typedef void (*gui_app_msg_handler_t)(gui_app_msg_type_t msg, void *param);

static inline void gui_app_regist_msg_handler(const char *app_id, gui_app_msg_handler_t handler)
{
    printf("gui_stub: regist_msg_handler(%s)\n", app_id);
}
static inline void gui_app_create_page(const char *name, gui_app_msg_handler_t handler)
{
    printf("gui_stub: create_page(%s)\n", name);
}
static inline int  gui_app_is_page_present(const char *name)
{
    printf("gui_stub: is_page_present(%s)\n", name);
    return 0;
}
static inline void gui_app_goback(void)
{
    printf("gui_stub: goback\n");
}
static inline void gui_app_goback_to_page(const char *name)
{
    printf("gui_stub: goback_to_page(%s)\n", name);
}

/* ---- custom_trans_anim 桩 ---- */
#define GUI_APP_TRANS_ANIM_NONE  0

typedef struct {
    int type;
} gui_app_trans_anim_t;

static inline void gui_app_trans_anim_init_cfg(gui_app_trans_anim_t *cfg, int type)
{
    if (cfg) {
        cfg->type = type;
    }
}
static inline void gui_app_set_enter_trans_anim(gui_app_trans_anim_t *cfg)
{
    printf("gui_stub: set_enter_trans_anim\n");
}
static inline void gui_app_set_exit_trans_anim(gui_app_trans_anim_t *cfg)
{
    printf("gui_stub: set_exit_trans_anim\n");
}
static inline void gui_app_set_trans_anim_prio(int prio1, int prio2)
{
    printf("gui_stub: set_trans_anim_prio\n");
}

/* ---- 资源管理桩 ---- */
#define LV_EXT_IMG_GET(name)  NULL
#define LV_EXT_STR_ID(name)   NULL

/* ---- 内存桩 ---- */
#define app_canvas_mem_alloc(sz)  malloc(sz)
#define app_canvas_mem_free(ptr)  free(ptr)

/* ---- 思澈特有桩 ---- */
static inline int  elm_init(void)
{
    return 0;
}
static inline void register_nand_device(uint32_t a, uint32_t b, uint32_t c, char *n) {}
static inline int  dfs_file_open(void *fd, const char *path, int flags)
{
    return -1;
}

#ifdef __cplusplus
}
#endif

#endif /* __GUI_STUB_H__ */
