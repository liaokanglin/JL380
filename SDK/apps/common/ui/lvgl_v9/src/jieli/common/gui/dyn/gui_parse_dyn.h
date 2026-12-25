/**
 * @file gui_parse_dyn.h
 *
 */

#ifndef GUI_PARSE_DYN_H
#define GUI_PARSE_DYN_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "../../../../lvgl.h"

#if LV_USE_GUI_PARSE_DYN != 0

#include "dyn_protocol.h"
#include "../gui_common.h"
#include "../scr/gui_scr.h"

/*********************
 *      DEFINES
 *********************/

#define LV_OBJ_SET_STYLE_LINE_ROUNDED_ID 0x00100031
#define LV_OBJ_SET_STYLE_LENGTH_ID       0x00100032

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    int32_t id;  // 资源ID
    int8_t type; // 资源类型
    int8_t nop1;
    int8_t nop2;
    int8_t nop3;
    void *data;  //从dyn资源中处理转换后的资源
} LvPageRes;

typedef struct {
    int32_t id;  // 页面ID
    lv_ll_t res_ll; // 资源列表
} LvPageResList; //页面资源列表

typedef lv_event_cb_t (*gui_get_event_cb_t)(int32_t id);

typedef int32_t (*gui_bind_send_cb_t)(int32_t msg_id, void *value, int32_t len);
typedef void *(*gui_bind_get_cb_t)(int32_t msg_id);
typedef lv_subject_t *(*gui_bind_get_subject_cb_t)(int32_t id);
typedef void *(*gui_bind_get_data_cb_t)();

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * @brief Initialize the dyn data
 */
void gui_dyn_init();

/**
 * @brief Deinitialize the dyn data (释放资源缓存与路径映射链表)
 * @note 仅供 LVGL 整体卸载前调用，与 gui_dyn_init 成对
 */
void gui_dyn_deinit(void);

/**
 * @brief Parse the dyn data to object
 * @param path dyn file path
 * @param parent parent object
 * @return lv_obj_t* object
 */
lv_obj_t *gui_dyn_parse_obj(const char *path, lv_obj_t *parent);

/**
 * @brief Parse the dyn data to screen
 * @param path dyn file path
 * @return gui_scr_t* screen
 */
gui_scr_t *gui_dyn_parse_scr(const char *path);

/**
 * @brief Set the event get cb
 * @param cb
 */
void gui_dyn_set_event_get_cb(gui_get_event_cb_t cb);

/**
 * @brief Set the bind send cb
 * @param cb
 */
void gui_dyn_set_bind_send_cb(gui_bind_send_cb_t cb);

/**
 * @brief Set the bind get cb
 * @param cb
 */
void gui_dyn_set_bind_get_cb(gui_bind_get_cb_t cb);

/**
 * @brief Set the bind get subject cb
 * @param cb
 */
void gui_dyn_set_bind_get_subject_cb(gui_bind_get_subject_cb_t cb);

/**
 * @brief Set the bind get data cb
 * @param cb
 */
void gui_dyn_set_bind_get_data_cb(gui_bind_get_data_cb_t cb);

/**
 * @brief 外部 dyn 数据读取器
 *
 * 用于普通 fopen 打不开的路径（如 packres 归档内的表盘：
 * storage/virfat_flash/C/watch1/watch1.dyn）。两段式调用：
 *   buf == NULL ：返回所需字节数（>0），失败返回 -1；
 *   buf != NULL ：写入最多 buf_size 字节并回填 *out_size，成功返回 0。
 * 缓冲区由 gui_parse_dyn 用 lv_malloc 分配，读取器只负责填数据。
 */
typedef int32_t (*gui_dyn_ext_reader_t)(const char *path, void *buf, int32_t buf_size, int32_t *out_size);

/**
 * @brief 注册外部 dyn 数据读取器（未注册时行为与不带该功能时完全一致）
 * @param reader 读取器，传 NULL 取消注册
 */
void gui_dyn_set_ext_reader(gui_dyn_ext_reader_t reader);

/**
 * @brief 外部 dyn 数据的 XIP 地址提供者
 *
 * 给"数据本来就在 flash 上连续存放"的路径用（如 virfat 归档里的表盘）。
 * 返回非 NULL 时，gui_parse_dyn 直接拿这个指针当 dyn 数据用，不再 lv_malloc，
 * 也不会去 free 它（与 flash 直读分支同一套约定）。
 *
 * @param path     dyn 路径
 * @param out_size 回填数据长度
 * @return CPU 可访问地址；不可用时返回 NULL（自动退回 ext reader / fread 路径）
 */
typedef void *(*gui_dyn_ext_xip_t)(const char *path, int32_t *out_size);

/**
 * @brief 注册 XIP 地址提供者（未注册时行为与不带该功能时完全一致）
 * @param xip 提供者，传 NULL 取消注册
 */
void gui_dyn_set_ext_xip(gui_dyn_ext_xip_t xip);

/**
 * @brief 登记一个"附属缓冲"（如 tex MMU 页表），纳入与 dyn 缓冲同一套 GPU 引用计数
 *
 * 附属缓冲若自己 lv_free()，而 GPU 任务链跨帧还在用它，就是 use-after-free。
 * 登记之后：页面侧引用由 gui_dyn_release_aux_buf() 撤销，GPU 任务链各自通过
 * gui_dyn_gpu_retain() 持有引用（按地址范围自动匹配），全部归零才真正 lv_free。
 *
 * @param buf   缓冲地址（须是 lv_malloc 出来的 —— owner 释放时用 lv_free）
 * @param bytes 缓冲长度
 * @return true 登记成功，缓冲交给引用计数管理（调用方不要再 free）
 *         false 未启用引用保护或登记失败，调用方自行负责释放
 */
bool gui_dyn_register_aux_buf(void *buf, uint32_t bytes);

/**
 * @brief 撤销附属缓冲的页面侧引用；未登记过则直接释放
 * @param buf 缓冲地址
 */
void gui_dyn_release_aux_buf(void *buf);

/* ============================================================================
 * XIP 缓冲的真实分段布局（供 dyn 图片建碎片安全的 tex MMU 页表）
 *
 * 归档在 flash 上不连续时（app 下发的资源以 4K 为单位散放），线性页表就是错的，
 * 必须按真实分段建表。分段信息由 XIP 提供者在打开归档文件时取得
 * （fstore_clust_rang + fget_fat_outflash_addr），换算成 CPU 地址后交给这里。
 * ==========================================================================*/
#define GUI_DYN_XIP_MAX_SEG  20

typedef struct {
    uint32_t cpu_base;      /* .dyn 的 flash CPU 地址（XIP 返回的那个指针） */
    uint32_t file_base;     /* .dyn 在归档文件内的字节偏移 */
    uint32_t file_len;      /* .dyn 长度 */
    uint32_t seg_cnt;       /* 分段数，0 表示布局不可用 */
    struct {
        uint32_t addr;      /* 该段起始的 flash CPU 地址 */
        uint32_t len;       /* 该段长度（字节） */
    } seg[GUI_DYN_XIP_MAX_SEG];
} gui_dyn_xip_layout_t;

/**
 * @brief 登记当前 XIP 缓冲的真实分段布局（传 NULL 或 seg_cnt==0 表示清除）
 * @note 必须在 gui_dyn_parse_scr() 解析对应 dyn 之前调用
 */
void gui_dyn_set_xip_layout(const gui_dyn_xip_layout_t *layout);

/**
 * @brief 取当前 XIP 布局；不可用时返回 NULL（调用方退回线性建表）
 */
const gui_dyn_xip_layout_t *gui_dyn_get_xip_layout(void);

/**
 * @brief Get the preview image
 * @param path dyn file path
 * @return The preview image
 */
lv_image_dsc_t *gui_dyn_get_preview(const char *path);

#endif /*LV_USE_GUI_PARSE_DYN*/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*GUI_PARSE_DYN_H*/
