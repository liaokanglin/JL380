/**
 * @file xml_lib.h
 * @brief XML解析库桩文件（思澈平台 → 杰理平台）
 *
 * 思澈平台的 xml_lib 在杰理平台不存在，此处提供桩函数。
 * 实际 GPX/XML 解析功能需根据杰理平台重新实现或移植。
 */

#ifndef __XML_LIB_H__
#define __XML_LIB_H__

#include "mlp_tree.h"  /* file_t */

#ifdef __cplusplus
extern "C" {
#endif

/* XML解析桩 */
static inline int xml_lib_parse(file_t fd)
{
    printf("xml_lib_stub: parse(%d)\n", (int)fd);
    return 0; /* 失败 */
}

static inline int xml_lib_open_document_by_name(char *file_name)
{
    printf("xml_lib_stub: open_document(%s)\n", file_name);
    return 0; /* 失败 */
}

#ifdef __cplusplus
}
#endif

#endif /* __XML_LIB_H__ */
