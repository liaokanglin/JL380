#ifndef  _NET_HTTP_H_
#define  _NET_HTTP_H_

#include "http/http_cli.h"
#include  "system/includes.h"
#include "net_includes.h"

/**
 * @brief   执行HTTP GET请求
 *
 * @param[in]   url      请求的URL地址(http:// 或 https://)
 * @param[out]  response 响应数据指针的地址, 可为NULL; 返回内容以'\0'结尾,
 *                       调用者需使用 net_interface_free() 释放
 *
 * @return  int 执行结果
 * @retval  HERROR_OK(0) 成功
 * @retval  负值         失败, 见 httpin_error
 *
 * @note    该接口为阻塞式调用(连接/收发超时 5s), 请放在独立任务中执行
 * @warning URL参数不能为NULL
*/
extern int net_http_get_request(const char *url, char **response);

/**
 * @brief   执行HTTP POST请求, 请求体按 application/json 发送
 *
 * @param[in]   url      请求的URL地址(http:// 或 https://)
 * @param[in]   data     请求体数据, 为NULL或data_len<=0时不发送请求体
 * @param[in]   data_len 请求体长度(byte)
 * @param[out]  response 响应数据指针的地址, 可为NULL; 返回内容以'\0'结尾,
 *                       调用者需使用 net_interface_free() 释放
 *
 * @return  int 执行结果
 * @retval  HERROR_OK(0) 成功
 * @retval  负值         失败, 见 httpin_error
 *
 * @note    该接口为阻塞式调用(连接/收发超时 5s), 请放在独立任务中执行
 * @warning URL参数不能为NULL
*/
extern int net_http_post_request(const char *url, const char *data, int data_len, char **response);

#endif

