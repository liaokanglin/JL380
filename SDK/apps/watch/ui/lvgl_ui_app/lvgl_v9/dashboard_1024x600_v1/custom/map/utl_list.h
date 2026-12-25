/*********************************************************************
*
*   MODULE NAME:
*       utl_list.h - [File Declaration]
*
*   DESCRIPTION:
*       [File Description]
*
*   PUBLIC PROCEDURES:
*       Name                    Title
*       ----------------------- --------------------------------------
*
*   PRIVATE PROCEDURES:
*       Name                    Title
*       ----------------------- --------------------------------------
*
*   LOCAL PROCEDURES:
*       Name                    Title
*       ----------------------- --------------------------------------
*
* Copyright 2025 by SmallKun <284145919@qq.com>
*********************************************************************/

#ifndef __UTL_LIST_H__
#define __UTL_LIST_H__

#ifdef __cplusplus
extern "C" {
#endif

/*--------------------------------------------------------------------
                             INCLUDES
--------------------------------------------------------------------*/
#include <stdint.h>
#include <stdbool.h>
// #include <stdbool.h>
#include "mlpfile.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>
// #include <stdbool.h>

// #define map_malloc      rt_malloc
// #define map_free        rt_free

/*--------------------------------------------------------------------
                          LITERAL CONSTANTS
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                               TYPES
--------------------------------------------------------------------*/
typedef struct {
    int16_t x;      // x 坐标
    int16_t y;      // y 坐标
} list_data_t;

typedef struct list_node {
    int16_t             x;
    int16_t             y;
    struct list_node    *prev;
    struct list_node    *next;
} list_node_t;

/// @brief 双向链表定义
typedef struct {
    list_node_t         *head;  // 链表头
    list_node_t         *tail;  // 链表尾
    uint32_t            size;   // 链表大小
} utl_list_t;

/*--------------------------------------------------------------------
                          MEMORY CONSTANTS
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                              MACROS
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                            PROCEDURES
--------------------------------------------------------------------*/

/**
 * @brief 创建链表
 */
utl_list_t *utl_list_create(void);

/**
 * @brief 链表销毁
 */
void utl_list_destory(utl_list_t*plist);

/**
 * @brief 链表尾部增加数据
 */
bool utl_list_push_back(utl_list_t *plist, int16_t x, int16_t y);

/**
 * @brief 链表头部增加数据
 */
bool utl_list_push_front(utl_list_t *plist, int16_t x, int16_t y);

/**
 * @brief 删除尾数据
 */
bool utl_list_pop_back(utl_list_t *plist);

/**
 * @brief 删除头数据
 */
bool utl_list_pop_front(utl_list_t *plist);

/**
 * @brief 链表反转
 */
void utl_list_reserve(utl_list_t *plist);

/**
 * @brief 获取链表节点
 */
list_node_t *utl_list_get_data(utl_list_t* plist, int index);

/**
 * @brief 调试使用
 */
void show_list(utl_list_t* plist);
#ifdef __cplusplus
}
#endif

#endif /* __UTL_LIST_H__ */
