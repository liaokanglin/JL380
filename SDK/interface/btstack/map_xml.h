#ifndef _MAP_XML_H_
#define _MAP_XML_H_

#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================
 * MAP XML 解析接口 (mxml_mini 包装)
 *
 * 只暴露 MAP 应用层用到的 4 个接口，外部包含本头文件即可。
 * mxml_mini 源码位于 lib/close_btstack/User/third_party_profile/mxml_mini，
 * 单独编译为 lib_mxml.a，链接时需在 LIBS 中加入该库。
 *
 * 注意：下面的类型与 mxml_mini.h 中的定义重复，同一编译单元内
 * 不要再直接 include "mxml_mini.h"。
 * ============================================================ */

/* --- 数据类型 --- */

#ifndef MXML_NODE_T_DEFINED
#define MXML_NODE_T_DEFINED
typedef struct _mxml_node_s mxml_node_t;    // XML 节点
#endif

#ifndef MXML_OPTIONS_T_DEFINED
#define MXML_OPTIONS_T_DEFINED
typedef struct _mxml_options_s mxml_options_t;  // 解析选项，通常传 NULL
#endif

#ifndef MXML_DESCEND_T_DEFINED
#define MXML_DESCEND_T_DEFINED
typedef enum mxml_descend_e {
    MXML_DESCEND_FIRST = -1,                // 只查第一个
    MXML_DESCEND_NONE  = 0,                 // 不下沉
    MXML_DESCEND_ALL   = 1                  // 递归遍历所有子节点
} mxml_descend_t;
#endif

/* --- 加载 --- */

/**
 * @brief   从字符串解析 XML
 * @param   top      - 顶层节点（通常传 NULL）
 * @param   options  - 解析选项（通常传 NULL）
 * @param   s        - null-terminated XML 字符串
 * @return  根节点树指针，失败返回 NULL
 */
extern mxml_node_t *mxmlLoadString(mxml_node_t *top, mxml_options_t *options, const char *s);

/* --- 查找 --- */

/**
 * @brief   在节点树中查找符合条件的元素
 * @param   node     - 起始节点
 * @param   top      - 搜索范围顶层（传 tree 根节点）
 * @param   element  - 元素标签名（如 "msg"、"event"）
 * @param   attr     - 属性名过滤（传 NULL 表示不过滤）
 * @param   value    - 属性值过滤（传 NULL 表示不过滤）
 * @param   descend  - MXML_DESCEND_ALL 递归所有层级
 * @return  找到的第一个匹配节点，无匹配返回 NULL
 */
extern mxml_node_t *mxmlFindElement(mxml_node_t *node, mxml_node_t *top,
                                    const char *element, const char *attr,
                                    const char *value, mxml_descend_t descend);

/* --- 属性获取 --- */

/**
 * @brief   获取元素的属性值
 * @param   node - 元素节点
 * @param   name - 属性名（如 "handle"、"subject"）
 * @return  属性值字符串指针（节点生命周期管理），不存在返回 NULL
 */
extern const char *mxmlElementGetAttr(mxml_node_t *node, const char *name);

/* --- 销毁 --- */

/**
 * @brief   释放整个 XML 节点树的内存
 * @param   node - 根节点
 */
extern void mxmlDelete(mxml_node_t *node);

#ifdef __cplusplus
}
#endif

#endif /* _MAP_XML_H_ */
