/*
 * RCSP 0x37 流媒体专用 SPP 通道
 *
 * - 独立 SDP 服务(FE020001-.../RFCOMM ch11), 只承载 0x37 流数据;
 * - 发送采用单包在途流控, 等 stack 的 send-ok 回调后才复用缓冲;
 * - 接收按字节流重组, 凑齐一个完整 JLSTM 报文后再交给 jlstm_rx_push_stream_data()。
 */

#include "system/includes.h"
#include <string.h>
#include "app_config.h"
#include "app_ble_spp_api.h"
#include "stream_media.h"
#include "jlstm_spp.h"

#define LOG_TAG_CONST       BT_BLE
#define LOG_TAG             "[JLSTM_SPP]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#ifndef JLSTM_SPP_DATA_LOG_EN
#define JLSTM_SPP_DATA_LOG_EN   0       // 1=打印收发数据(调试), 0=关闭
#endif

#if JLSTM_SPP_CHANNEL_EN

/* SDP 服务记录: record handle + ServiceClassID(FE020001) + RFCOMM ch0x0B + 服务名 JL_STM */
static const u8 jlstm_spp_service_data[96] = {
    0x36, 0x00, 0x5b, 0x09, 0x00, 0x00, 0x0a, 0x00, 0x01, 0x00, 0x42, 0x09, 0x00, 0x01, 0x36, 0x00,
    0x11, 0x1c, 0xfe, 0x02, 0x00, 0x01, 0x12, 0x34, 0x56, 0x78, 0xab, 0xcd, 0x00, 0x80, 0x5f, 0x9b,
    0x34, 0xfb, 0x09, 0x00, 0x04, 0x36, 0x00, 0x0e, 0x36, 0x00, 0x03, 0x19, 0x01, 0x00, 0x36, 0x00,
    0x05, 0x19, 0x00, 0x03, 0x08, 0x0b, 0x09, 0x00, 0x09, 0x36, 0x00, 0x17, 0x36, 0x00, 0x14, 0x1c,
    0xfe, 0x02, 0x00, 0x01, 0x12, 0x34, 0x56, 0x78, 0xab, 0xcd, 0x00, 0x80, 0x5f, 0x9b, 0x34, 0xfb,
    0x09, 0x01, 0x00, 0x09, 0x01, 0x00, 0x25, 0x06, 0x4a, 0x4c, 0x5f, 0x53, 0x54, 0x4d, 0x00, 0x00,
};

typedef struct {
    void *offset_item;
    u32 service_record_handle;
    u8 *service_record;
} jlstm_spp_sdp_item_t;

#define JLSTM_SPP_SDP_RECORD_REGISTER(handler) \
    const jlstm_spp_sdp_item_t handler sec(.sdp_record_item)

JLSTM_SPP_SDP_RECORD_REGISTER(jlstm_spp_sdp_record_item) = {
    .service_record = (u8 *)jlstm_spp_service_data,
    .service_record_handle = JLSTM_SPP_RECORD_HANDLE,
};

static void *jlstm_spp_hdl = NULL;
static volatile u8 jlstm_spp_connected = 0;
static OS_SEM jlstm_spp_tx_sem;
static u8 jlstm_spp_tx_sem_inited = 0;

/* 接收重组: 保存尚未收全的尾包 */
static u8 jlstm_spp_rx_buf[JLSTM_SPP_RX_BUF_SIZE];
static u16 jlstm_spp_rx_len = 0;
/* Start/Stop 命令可能不在 BT 任务里执行, 清缓冲请求延迟到收包回调里处理,
 * 避免与重组流程并发修改 jlstm_spp_rx_len。 */
static volatile u8 jlstm_spp_rx_reset_req = 0;

enum {
    JLSTM_SPP_PKT_INVALID = 0,
    JLSTM_SPP_PKT_MORE,         /* 数据不足, 需等下一段 */
    JLSTM_SPP_PKT_COMPLETE,     /* 已收全一个报文, total 返回总长 */
};

/**
 * @brief 解析一个 JLSTM 报文的长度信息
 *
 * @param buf   报文起始地址
 * @param len   当前可读长度
 * @param total 输出: 完整报文的总长度
 * @return JLSTM_SPP_PKT_INVALID/MORE/COMPLETE
 */
static int jlstm_spp_pkt_parse(const u8 *buf, u16 len, u16 *total)
{
    u16 payload_len;
    u16 hdr_len;
    u32 offset;
    u32 pkt_len;

    if (len < JLSTM_HEADER_BASE_LEN) {
        return JLSTM_SPP_PKT_MORE;
    }

    /* opcode 为大端 0x0037, 线上字节为 00 37 */
    if (buf[0] != (u8)(JLSTM_OPCODE >> 8) || buf[1] != (u8)(JLSTM_OPCODE & 0xff)) {
        return JLSTM_SPP_PKT_INVALID;
    }

    payload_len = ((u16)buf[4] << 8) | buf[5];
    offset = ((u32)buf[8] << 24) | ((u32)buf[9] << 16) | ((u32)buf[10] << 8) | buf[11];
    hdr_len = (offset == 0) ? JLSTM_HEADER_FIRST_LEN : JLSTM_HEADER_BASE_LEN;
    pkt_len = (u32)hdr_len + payload_len;

    if (pkt_len > JLSTM_SPP_RX_BUF_SIZE) {
        return JLSTM_SPP_PKT_INVALID;
    }
    if (len < hdr_len) {
        return JLSTM_SPP_PKT_MORE;      /* 首包的扩展头未收全 */
    }

    *total = (u16)pkt_len;
    return JLSTM_SPP_PKT_COMPLETE;
}

static void jlstm_spp_recieve_callback(void *hdl, void *remote_addr, u8 *buf, u16 len)
{
    u16 total = 0;
    int ret;

    if (!buf || len == 0) {
        return;
    }

    /* 处理其他任务提交的清缓冲请求(Start/Stop) */
    if (jlstm_spp_rx_reset_req) {
        jlstm_spp_rx_reset_req = 0;
        jlstm_spp_rx_len = 0;
    }
#if JLSTM_SPP_DATA_LOG_EN
    log_info("rx len=%d", len);
    put_buf(buf, len);
#endif

    while (len > 0) {
        /* 1. 先补齐缓存中的尾包 */
        if (jlstm_spp_rx_len > 0) {
            u16 space = JLSTM_SPP_RX_BUF_SIZE - jlstm_spp_rx_len;
            u16 copy = (len < space) ? len : space;

            memcpy(jlstm_spp_rx_buf + jlstm_spp_rx_len, buf, copy);
            jlstm_spp_rx_len += copy;
            buf += copy;
            len -= copy;

            ret = jlstm_spp_pkt_parse(jlstm_spp_rx_buf, jlstm_spp_rx_len, &total);
            if (ret == JLSTM_SPP_PKT_INVALID) {
                log_warn("rx invalid packet, drop tail %d", jlstm_spp_rx_len);
                jlstm_spp_rx_len = 0;
                continue;
            }
            if (ret == JLSTM_SPP_PKT_MORE) {
                if (jlstm_spp_rx_len >= JLSTM_SPP_RX_BUF_SIZE) {
                    log_warn("rx buffer full, drop tail");
                    jlstm_spp_rx_len = 0;
                }
                continue;
            }
            if (jlstm_spp_rx_len < total) {
                continue;
            }

            jlstm_rx_push_stream_data(jlstm_spp_rx_buf, total);

            jlstm_spp_rx_len -= total;
            if (jlstm_spp_rx_len > 0) {
                memmove(jlstm_spp_rx_buf, jlstm_spp_rx_buf + total, jlstm_spp_rx_len);
            }
            continue;
        }

        /* 2. 缓存为空, 直接解析本次回调数据 */
        ret = jlstm_spp_pkt_parse(buf, len, &total);
        if (ret == JLSTM_SPP_PKT_INVALID) {
            /* 重同步: 逐字节跳过非报文头, 直到重新对齐 00 37 */
            buf++;
            len--;
            continue;
        }
        if (ret == JLSTM_SPP_PKT_MORE) {
            memcpy(jlstm_spp_rx_buf, buf, len);
            jlstm_spp_rx_len = len;
            break;
        }
        if (len < total) {
            memcpy(jlstm_spp_rx_buf, buf, len);
            jlstm_spp_rx_len = len;
            break;
        }

        jlstm_rx_push_stream_data(buf, total);
        buf += total;
        len -= total;
    }
}

static void jlstm_spp_state_callback(void *hdl, void *remote_addr, u8 state)
{
    switch (state) {
    case SPP_USER_ST_CONNECT:
        app_spp_set_filter_remote_addr(hdl, remote_addr);
        jlstm_spp_rx_len = 0;
        jlstm_spp_rx_reset_req = 0;
        jlstm_spp_connected = 1;
        log_info("connect");
        break;
    case SPP_USER_ST_DISCONN:
        jlstm_spp_connected = 0;
        jlstm_spp_rx_len = 0;
        jlstm_spp_rx_reset_req = 0;
        if (jlstm_spp_tx_sem_inited) {
            os_sem_post(&jlstm_spp_tx_sem);     /* 唤醒等待 send-ok 的发送方 */
        }
        log_info("disconnect");
        break;
    default:
        break;
    }
}

static void jlstm_spp_wakeup_callback(void *hdl)
{
    /* stack 每成功交出一包发送缓冲回调一次 */
    if (jlstm_spp_tx_sem_inited) {
        os_sem_post(&jlstm_spp_tx_sem);
    }
}

int jlstm_spp_init(void)
{
    if (jlstm_spp_hdl != NULL) {
        return 0;
    }

    if (!jlstm_spp_tx_sem_inited) {
        os_sem_create(&jlstm_spp_tx_sem, 0);
        jlstm_spp_tx_sem_inited = 1;
    }

    jlstm_spp_hdl = app_spp_hdl_alloc(JLSTM_SPP_LOCAL_ID);
    if (jlstm_spp_hdl == NULL) {
        log_error("hdl alloc failed");
        return -1;
    }

    app_spp_recieve_callback_register(jlstm_spp_hdl, jlstm_spp_recieve_callback);
    app_spp_state_callback_register(jlstm_spp_hdl, jlstm_spp_state_callback);
    app_spp_wakeup_callback_register(jlstm_spp_hdl, jlstm_spp_wakeup_callback);

    return 0;
}

int jlstm_spp_exit(void)
{
    jlstm_spp_connected = 0;
    jlstm_spp_rx_len = 0;
    jlstm_spp_rx_reset_req = 0;
    if (jlstm_spp_tx_sem_inited) {
        os_sem_post(&jlstm_spp_tx_sem);         /* 唤醒可能阻塞的发送方 */
    }

    if (jlstm_spp_hdl != NULL) {
        if (app_spp_get_hdl_remote_addr(jlstm_spp_hdl) != NULL) {
            app_spp_disconnect(jlstm_spp_hdl);
        }
        app_spp_hdl_free(jlstm_spp_hdl);
        jlstm_spp_hdl = NULL;
    }

    return 0;
}

u8 jlstm_spp_is_connected(void)
{
    return jlstm_spp_connected;
}

void jlstm_spp_rx_reset(void)
{
    /* 由收包回调统一清理, 避免跨任务并发改写重组状态 */
    jlstm_spp_rx_reset_req = 1;
}

int jlstm_spp_send(u8 *buf, u16 len)
{
    int ret;
    u8 retry = 0;

    if (buf == NULL || len == 0) {
        return -1;
    }
    if (jlstm_spp_hdl == NULL || !jlstm_spp_connected || !jlstm_spp_tx_sem_inited) {
        return -1;
    }
#if JLSTM_SPP_DATA_LOG_EN
    log_info("tx len=%d", len);
    put_buf(buf, len);
#endif

    /* 单包在途: 入队成功后等 stack 把这一包真正交出去 */
    while (1) {
        os_sem_set(&jlstm_spp_tx_sem, 0);
        ret = app_spp_data_send(jlstm_spp_hdl, buf, len);
        if (ret == 0) {
            break;
        }
        if (++retry > JLSTM_SPP_BUSY_RETRY_MAX) {
            log_error("send busy, ret=%d", ret);
            return -2;
        }
        if (!jlstm_spp_connected) {
            return -1;
        }
        os_time_dly(1);
    }

    if (os_sem_pend(&jlstm_spp_tx_sem, JLSTM_SPP_PKT_WAIT_TICKS) != 0) {
        log_warn("wait send-ok timeout, len=%d", len);
        return -3;
    }

    return jlstm_spp_connected ? 0 : -1;
}

#else /* JLSTM_SPP_CHANNEL_EN */

int jlstm_spp_init(void)
{
    return 0;
}

int jlstm_spp_exit(void)
{
    return 0;
}

u8 jlstm_spp_is_connected(void)
{
    return 0;
}

void jlstm_spp_rx_reset(void)
{
}

int jlstm_spp_send(u8 *buf, u16 len)
{
    (void)buf;
    (void)len;
    return -1;
}

#endif /* JLSTM_SPP_CHANNEL_EN */
