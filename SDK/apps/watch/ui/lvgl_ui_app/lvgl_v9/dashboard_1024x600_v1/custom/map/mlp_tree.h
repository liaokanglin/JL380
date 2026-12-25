/**
 * @file mlp_tree.h
 * @brief 该头文件定义了与 MLP 树相关的常量、类型和函数原型，用于实现 MLP 树的创建、操作和搜索等功能。
 *
 * @author
 * @copyright
 */

#ifndef __MLP_TREE_H__
#define __MLP_TREE_H__

#ifdef __cplusplus
extern "C" {
#endif

/*--------------------------------------------------------------------
 *                            INCLUDES
 *--------------------------------------------------------------------*/
#include <stdint.h>
#include <stddef.h>   /* NULL —— MAP_FILE_INVALID 要用 */
#include <float.h>
#include <stdbool.h>
#include "src/misc/lv_color.h"
//#include <stdio.h>
//#include <fs/fs.h>
//#include <app_ui.h>
//#include "yzl_file.h"
#include "fs/fs.h"

/*--------------------------------------------------------------------
 *                      LITERAL CONSTANTS
 *--------------------------------------------------------------------*/
// 定义最大整数值
#ifndef INT_MAX_1
#define INT_MAX_1       2147483647
#endif

// 页面大小
#define PAGE_SIZE   512
// 维度数量
#define DIMS_NUM    2
// 边的数量
#define SIDES_NUM   (DIMS_NUM * 2)
// 最大分支数量
#define CARD_MAX    (int)( ( PAGE_SIZE - (2 * sizeof(uint32_t)) ) / sizeof(tree_branch_t) )

// 节点和叶子节点的最大分支数量
#define NODECARD    CARD_MAX
#define LEAFCARD    CARD_MAX

// 节点和叶子节点的最小填充数量
#define MinNodeFill (NODECARD / 2)
#define MinLeafFill (LEAFCARD / 2)

/*--------------------------------------------------------------------
 *                             TYPES
 *--------------------------------------------------------------------*/
// 矩形元素类型
typedef float rect_element_t;

// 矩形结构体
typedef struct {
    rect_element_t box[SIDES_NUM]; /* xmin,ymin,...,xmax,ymax,... */
} tree_rect_t;

// 树节点前向声明
struct tree_node;

// 树分支结构体
typedef struct {
    tree_rect_t        rect;
    uint32_t            code;
    uint32_t            addr;
    struct tree_node  *child;
} tree_branch_t;

// 树节点结构体
typedef struct tree_node {
    uint32_t count;
    int32_t  level;
    tree_branch_t branch[CARD_MAX];
} tree_node_t;

// 搜索回调函数类型
// typedef int (*search_callback_t)(uint32_t id, uint32_t code, uint32_t addr, void* arg);
typedef int (*search_callback_t)(uint32_t id, uint32_t code, uint32_t addr, void* arg, tree_rect_t* rect1, tree_rect_t* rect2);


// TODO: porting
typedef FILE *file_t;

/* 无效句柄字面量。
 *
 * 杰理 3806 的 map_yzl_open() 失败时返回 -1（见 yzl_file.c），所以无效值就是
 * (file_t)-1，而不是 NULL。.mhp 引擎（mhp_reader.c / mhp_boundary.c）里
 * 一律写 MAP_FILE_INVALID，换平台只改这一行映射。
 *
 * ⚠ 老代码里那套 `fh > 0` / `fh < 0` 在指针上 "<0 恒假、>0 对 -1 也成立"，
 *   属于历史遗留（老路径碰巧靠 NULL 判空）。新代码不要照抄。
 *   对照：韦世通 CCM4211 的 file_t 是 FIL*，无效值是 NULL。 */
#define MAP_FILE_INVALID   ((file_t)(intptr_t)-1)

/*--------------------------------------------------------------------
 *                      MEMORY CONSTANTS
 *--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
 *                          MACROS
 *--------------------------------------------------------------------*/
// 获取节点的最大子节点数量
#define MAXKIDS(n) ((n)->level > 0 ? NODECARD : LEAFCARD)
// 获取节点的最小填充数量
#define MINFILL(n) ((n)->level > 0 ? MinNodeFill : MinLeafFill)

/*--------------------------------------------------------------------
 *                        PROCEDURES
 *--------------------------------------------------------------------*/
/*****************************************************************
 *
 *  Function: mlp_tree_rect_init
 *
 *  Description: 初始化矩形。
 *
 *  Parameters:
 *      - rect: 要初始化的矩形指针。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_tree_rect_init(tree_rect_t* rect);

/*****************************************************************
 *
 *  Function: mlp_tree_rect_volume
 *
 *  Description: 计算矩形的体积。
 *
 *  Parameters:
 *      - rect: 矩形指针。
 *
 *  Return:
 *      - rect_element_t: 矩形的体积。
 *
 *****************************************************************/
rect_element_t mlp_tree_rect_volume(tree_rect_t* rect);

/*****************************************************************
 *
 *  Function: mlp_tree_rect_spherical_volume
 *
 *  Description: 计算矩形的球形体积。
 *
 *  Parameters:
 *      - rect: 矩形指针。
 *
 *  Return:
 *      - rect_element_t: 矩形的球形体积。
 *
 *****************************************************************/
rect_element_t mlp_tree_rect_spherical_volume(tree_rect_t* rect);

/*****************************************************************
 *
 *  Function: mlp_tree_rect_surface_area
 *
 *  Description: 计算矩形的表面积。
 *
 *  Parameters:
 *      - rect: 矩形指针。
 *
 *  Return:
 *      - rect_element_t: 矩形的表面积。
 *
 *****************************************************************/
rect_element_t mlp_tree_rect_surface_area(tree_rect_t* rect);

/*****************************************************************
 *
 *  Function: mlp_tree_combine_rect
 *
 *  Description: 合并两个矩形。
 *
 *  Parameters:
 *      - rect1: 第一个矩形指针。
 *      - rect2: 第二个矩形指针。
 *
 *  Return:
 *      - tree_rect_t: 合并后的矩形。
 *
 *****************************************************************/
tree_rect_t mlp_tree_combine_rect(tree_rect_t* rect1, tree_rect_t* rect2);

/*****************************************************************
 *
 *  Function: mlp_tree_overlap
 *
 *  Description: 判断两个矩形是否重叠。
 *
 *  Parameters:
 *      - rect1: 第一个矩形指针。
 *      - rect2: 第二个矩形指针。
 *
 *  Return:
 *      - bool: 重叠返回 true，否则返回 false。
 *
 *****************************************************************/
bool mlp_tree_overlap(tree_rect_t* rect1, tree_rect_t* rect2);

/*****************************************************************
 *
 *  Function: mlp_tree_contained
 *
 *  Description: 判断一个矩形是否包含在另一个矩形内。
 *
 *  Parameters:
 *      - rect1: 可能被包含的矩形指针。
 *      - rect2: 可能包含的矩形指针。
 *
 *  Return:
 *      - bool: 包含返回 true，否则返回 false。
 *
 *****************************************************************/
bool mlp_tree_contained(tree_rect_t* rect1, tree_rect_t* rect2);

/*****************************************************************
 *
 *  Function: mlp_tree_node_init
 *
 *  Description: 初始化树节点。
 *
 *  Parameters:
 *      - node: 要初始化的树节点指针。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_tree_node_init(tree_node_t* node);

/*****************************************************************
 *
 *  Function: mlp_tree_node_new
 *
 *  Description: 创建一个新的树节点。
 *
 *  Parameters: None
 *
 *  Return:
 *      - tree_node_t*: 新创建的树节点指针。
 *
 *****************************************************************/
tree_node_t *mlp_tree_node_new(void);

/*****************************************************************
 *
 *  Function: mlp_tree_node_free
 *
 *  Description: 释放一个树节点。
 *
 *  Parameters:
 *      - node: 要释放的树节点指针。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_tree_node_free(tree_node_t* node);

/*****************************************************************
 *
 *  Function: mlp_tree_node_cover
 *
 *  Description: 计算树节点的覆盖矩形。
 *
 *  Parameters:
 *      - node: 树节点指针。
 *
 *  Return:
 *      - tree_rect_t: 树节点的覆盖矩形。
 *
 *****************************************************************/
tree_rect_t mlp_tree_node_cover(tree_node_t* node);

/*****************************************************************
 *
 *  Function: mlp_tree_pick_branch
 *
 *  Description: 选择一个分支。
 *
 *  Parameters:
 *      - r: 矩形指针。
 *      - n: 树节点指针。
 *
 *  Return:
 *      - int: 选择的分支索引。
 *
 *****************************************************************/
int mlp_tree_pick_branch(tree_rect_t* r, tree_node_t* n);

/*****************************************************************
 *
 *  Function: mlp_tree_add_branch
 *
 *  Description: 向树节点添加一个分支。
 *
 *  Parameters:
 *      - b: 要添加的分支指针。
 *      - n: 树节点指针。
 *      - new_node: 新节点指针的指针，用于处理分裂情况。
 *
 *  Return:
 *      - int: 操作结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int mlp_tree_add_branch(tree_branch_t* b, tree_node_t* n, tree_node_t** new_node);

/*****************************************************************
 *
 *  Function: mlp_tree_split_node
 *
 *  Description: 分裂一个树节点。
 *
 *  Parameters:
 *      - n: 要分裂的树节点指针。
 *      - b: 要添加的分支指针。
 *      - nn: 新节点指针的指针。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_tree_split_node(tree_node_t* n, tree_branch_t* b, tree_node_t** nn);

/*****************************************************************
 *
 *  Function: mlp_tree_create
 *
 *  Description: 创建一个 MLP 树。
 *
 *  Parameters: None
 *
 *  Return:
 *      - tree_node_t*: 新创建的 MLP 树的根节点指针。
 *
 *****************************************************************/
tree_node_t *mlp_tree_create(void);

/*****************************************************************
 *
 *  Function: mlp_tree_disconnect_branch
 *
 *  Description: 断开树节点的一个分支。
 *
 *  Parameters:
 *      - n: 树节点指针。
 *      - i: 要断开的分支索引。
 *
 *  Return: None
 *
 *****************************************************************/
void mlp_tree_disconnect_branch(tree_node_t* n, int i);

/*****************************************************************
 *
 *  Function: mlp_tree_insert_rect
 *
 *  Description: 向 MLP 树中插入一个矩形。
 *
 *  Parameters:
 *      - R: 要插入的矩形指针。
 *      - Tid: 矩形的 ID。
 *      - code: 代码。
 *      - addr: 地址。
 *      - Root: 树的根节点指针的指针。
 *      - Level: 插入的层级。
 *
 *  Return:
 *      - int: 操作结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int mlp_tree_insert_rect(tree_rect_t* R, int Tid, uint32_t code, uint32_t addr, tree_node_t** Root, int Level);

/*****************************************************************
 *
 *  Function: mlp_tree_search
 *
 *  Description: 在 MLP 树中搜索与指定矩形重叠的元素。
 *
 *  Parameters:
 *      - N: 树节点指针。
 *      - R: 搜索矩形指针。
 *      - shcb: 搜索回调函数。
 *      - cbarg: 回调函数的参数。
 *
 *  Return:
 *      - int: 搜索结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int mlp_tree_search(tree_node_t* N, tree_rect_t* R, search_callback_t shcb, void* cbarg);

/*****************************************************************
 *
 *  Function: mlp_tree_write
 *
 *  Description: 将 MLP 树写入文件。
 *
 *  Parameters:
 *      - N: 树节点指针。
 *      - filename: 文件名。
 *
 *  Return:
 *      - int: 操作结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int mlp_tree_write(tree_node_t* N, const char* filename);

/*****************************************************************
 *
 *  Function: mlp_tree_search_disk_ex
 *
 *  Description: 在磁盘文件中搜索与指定矩形重叠的元素（扩展版本）。
 *
 *  Parameters:
 *      - fp: 文件句柄。
 *      - R: 搜索矩形指针。
 *      - shcb: 搜索回调函数。
 *      - cbarg: 回调函数的参数。
 *
 *  Return:
 *      - int: 搜索结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int mlp_tree_search_disk_ex(file_t fp, tree_rect_t* R, search_callback_t shcb, void* cbarg);

/*****************************************************************
 *
 *  Function: mlp_tree_search_disk
 *
 *  Description: 在磁盘文件中搜索与指定矩形重叠的元素。
 *
 *  Parameters:
 *      - fp: 文件句柄。
 *      - R: 搜索矩形指针。
 *      - shcb: 搜索回调函数。
 *      - cbarg: 回调函数的参数。
 *
 *  Return:
 *      - int: 搜索结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int mlp_tree_search_disk(file_t fp, tree_rect_t* R, search_callback_t shcb, void* cbarg);

/*****************************************************************
 *
 *  Function: mlp_tree_search_disk_node
 *
 *  Description: 在磁盘文件的节点中搜索与指定矩形重叠的元素。
 *
 *  Parameters:
 *      - fp: 文件句柄。
 *      - R: 搜索矩形指针。
 *      - bNeedSwap: 是否需要交换字节序。
 *      - shcb: 搜索回调函数。
 *      - cbarg: 回调函数的参数。
 *
 *  Return:
 *      - int: 搜索结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int mlp_tree_search_disk_node(file_t fp, tree_rect_t* R, int bNeedSwap, search_callback_t shcb, void* cbarg);

/*****************************************************************
 *
 *  Function: mlp_search_in_file
 *
 *  Description: 在文件中搜索与指定矩形重叠的元素。
 *
 *  Parameters:
 *      - fp: 文件句柄。
 *      - R: 搜索矩形指针。
 *      - shcb: 搜索回调函数。
 *      - cbarg: 回调函数的参数。
 *
 *  Return:
 *      - int: 搜索结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int mlp_search_in_file(file_t fp, tree_rect_t* R, search_callback_t shcb, void* cbarg);

/*****************************************************************
 *
 *  Function: mlp_search_in_file_node
 *
 *  Description: 在文件的节点中搜索与指定矩形重叠的元素。
 *
 *  Parameters:
 *      - fp: 文件句柄。
 *      - R: 搜索矩形指针。
 *      - bNeedSwap: 是否需要交换字节序。
 *      - shcb: 搜索回调函数。
 *      - cbarg: 回调函数的参数。
 *
 *  Return:
 *      - int: 搜索结果，成功返回非负整数，失败返回负数。
 *
 *****************************************************************/
int mlp_search_in_file_node(file_t fp, tree_rect_t* R, int bNeedSwap, search_callback_t shcb, void* cbarg);

/*****************************************************************
 *
 *  Function: new_file_seek
 *
 *  Description: 根据当前比例尺计算 idx 文件的偏移量。
 *
 *  Parameters:
 *      - fp: 文件句柄。
 *
 *  Return:
 *      - int: 计算得到的偏移量。
 *
 *****************************************************************/
int new_file_seek(file_t fp);

#ifdef __cplusplus
}
#endif

#endif /* __MLP_TREE_H__ */
