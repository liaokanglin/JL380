#ifndef SPP_TRANSFER_H
#define SPP_TRANSFER_H

#include "btstack/btstack_typedef.h"

#define SPP_TX_MIN_RAM_LIMIT      (4 * 1024)
#define SPP_TX_WAIT_TIMEOUT_TICKS (10)  /* TX 缓冲不足时有界等待排空的超时(OS tick, 1 tick=10ms → ~100ms) */
#define SPP_TX_BUSY_STALL_MS      (1000) /* spp_busy_state 连续置位超过此值: send-ok 已丢失(链路已死) */

int spp_protocol_init(void);
void spp_protocol_deinit(void);
int spp_send(u8 *data, u32 len);
/** 链路已断(对端掉电/监督超时): 复位 kwt_spp_connected 与一次性 TX busy 标志。 */
void spp_link_lost_reset(void);
int user_spp_data_packet_total_get(void);
int user_spp_data_packet_count_get(bd_addr_t addr);

#define DATA_TRANSFER_TEST  0      //直接spp传输数据测试
#define PACKET_TRANS_TEST   0      //分包传输测试

#define PACKAGE_SIZE        (650)  //目前spp最大有效数据量 byte
#define PACKET_PERIOD       10       //spp发送最短间隔

/** 当前 SPP 连接的对端 MAC(6 字节), 未连接返回 NULL。供被叫端在连入时持久化配对地址。 */
u8 *kwt_spp_get_remote_addr(void);
#endif


