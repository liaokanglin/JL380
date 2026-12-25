/*
 * RCSP 0x37 流媒体专用 SPP 通道
 *
 * 在 RCSP 默认 SPP(0x1101/ch1) 之外再注册一条独立 UUID 的 SPP 服务，
 * 只承载 0x37 流数据，避免与 0x1101 上的命令/应答/用户自定义数据混用。
 * 本模块只负责通道收发与 JLSTM 报文重组，不解析业务数据。
 */
#ifndef JLSTM_SPP_H
#define JLSTM_SPP_H

#include "system/includes.h"
#include "app_config.h"
#include "stream_media.h"   /* TCFG_RCSP_STREAM_MEDIA_EN */

/* 流媒体专用 SPP 通道子开关: 默认开; 流媒体功能或 SPP 未使能时强制关。
 * 关闭时编译期排除 SDP 记录和收发代码, 不创建 RFCOMM 通道。 */
#ifndef JLSTM_SPP_CHANNEL_EN
#define JLSTM_SPP_CHANNEL_EN        1
#endif
#if !TCFG_RCSP_STREAM_MEDIA_EN || !TCFG_BT_SUPPORT_SPP
#undef  JLSTM_SPP_CHANNEL_EN
#define JLSTM_SPP_CHANNEL_EN        0
#endif

/* 通道参数, 需与 App 侧保持一致 */
#define JLSTM_SPP_LOCAL_ID          0x0B        // app_spp local_id, 对应扩展通道 B(=11)
#define JLSTM_SPP_RFCOMM_CHANNEL    0x0B        // SDP 中声明的 RFCOMM server channel
#define JLSTM_SPP_RECORD_HANDLE     0x00010042  // SDP record handle, 全局唯一

/* 接收重组缓冲: 单个报文最长 JLSTM_SPP_MAX_MTU, 留 32 字节余量。
 * SPP 回调按底层帧边界交付, 与协商 MTU 无对应关系, 因此按字节流重组。 */
#define JLSTM_SPP_RX_BUF_SIZE       (JLSTM_SPP_MAX_MTU + 32)

/* 单包等待 send-ok 的超时时间(ticks, 1 tick = 10ms) */
#define JLSTM_SPP_PKT_WAIT_TICKS    20

/* app_spp_data_send 返回忙时的有限重试次数(每次 1 tick) */
#define JLSTM_SPP_BUSY_RETRY_MAX    5

int jlstm_spp_init(void);
int jlstm_spp_exit(void);

/* 专用通道是否已连接(1: 已连接, 0: 未连接) */
u8 jlstm_spp_is_connected(void);

/* 发送一个完整的 JLSTM 报文, 返回 0 成功, 负数失败 */
int jlstm_spp_send(u8 *buf, u16 len);

/* 清空接收重组缓冲(停止推流时调用) */
void jlstm_spp_rx_reset(void);

#endif /* JLSTM_SPP_H */
