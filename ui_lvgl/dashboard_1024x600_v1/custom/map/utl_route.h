/*********************************************************************
*
*   MODULE NAME:
*       utl_route.h - [File Declaration]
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

#ifndef __UTL_ROUTE_H__
#define __UTL_ROUTE_H__

#ifdef __cplusplus
extern "C" {
#endif

/*--------------------------------------------------------------------
                             INCLUDES
--------------------------------------------------------------------*/
#include "utl_list.h"
// #include "mlpfile.h"
// #include <stdio.h>
// #include <stdlib.h>
// #include <math.h>
// #include <string.h>
// #include <stdbool.h>
#include "mlpfile.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

/*--------------------------------------------------------------------
                          LITERAL CONSTANTS
--------------------------------------------------------------------*/

/*--------------------------------------------------------------------
                               TYPES
--------------------------------------------------------------------*/
typedef struct route_node {
    utl_list_t          *plist;
    struct route_node   *prev;
    struct route_node   *next;
} route_node_t;

/// @brief 双向链表定义
typedef struct {
    route_node_t        *head;  // 链表头
    route_node_t        *tail;  // 链表尾
    uint32_t            size;   // 链表大小
} utl_route_t;

// #define map_malloc      rt_malloc
// #define map_free        rt_free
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
utl_route_t *utl_route_create(void);

/**
 * @brief 链表销毁
 */
void utl_route_destory(utl_route_t*proute);

/**
 * @brief 链表尾部增加数据
 */
bool utl_route_push_back(utl_route_t *proute, utl_list_t *plist);

/**
 * @brief 链表头部增加数据
 */
bool utl_route_push_front(utl_route_t *proute, utl_list_t *plist);

/**
 * @brief 删除尾数据
 */
bool utl_route_pop_back(utl_route_t *proute);

/**
 * @brief 删除头数据
 */
bool utl_route_pop_front(utl_route_t *proute);

/**
 * @brief 链表反转
 */
void utl_route_reserve(utl_route_t *proute);

/**
 * @brief 根据索引获取node数据
 */
route_node_t *utl_route_get_data(utl_route_t* proute, int index);

/**
 * @brief 根据索引删除node数据
 */
bool utl_route_del_data(utl_route_t* proute, int index);

/**
 * @brief 调试使用
 */
void show_route(utl_route_t* proute);

#ifdef __cplusplus
}
#endif

#endif /* __UTL_ROUTE_H__ */
