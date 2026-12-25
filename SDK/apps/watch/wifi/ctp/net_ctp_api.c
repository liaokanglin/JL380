/**
 * @file net_ctp_api.c
 * @brief JL380N 作为 CTP Client 连接记录仪 CTP Server 的命令通道
 */
#include "app_config.h"

#if defined(TCFG_NET_CAMERA_REC_ENABLE) && TCFG_NET_CAMERA_REC_ENABLE

#include "system/includes.h"
#include "os/os_api.h"
#include "ctp/ctp.h"
#include "sock_api/sock_api.h"
#include <string.h>
#include "net_ctp_api.h"
#include "net_stream_rx.h"
#include "net_stream_disp.h"
#include "net_playback.h"

#define LOG_TAG_CONST       NET_CTP_API
#define LOG_TAG             "[NET_CTP]"
#define LOG_ERROR_ENABLE
#define LOG_WARN_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_DUMP_ENABLE
#include "debug.h"

#ifndef TCFG_NET_CTP_SERVER_IP
#define TCFG_NET_CTP_SERVER_IP      "192.168.49.2"
#endif

#ifndef TCFG_NET_CTP_SERVER_PORT
#define TCFG_NET_CTP_SERVER_PORT    3333
#endif

#define NET_CTP_KEEP_ALIVE_MS       5000

#define NET_CTP_APP_ACCESS_JSON     "{\"op\":\"PUT\",\"param\":{\"type\":\"0\",\"ver\":\"1.0\"}}"

static void *s_net_ctp_hdl;
static u8 s_net_ctp_inited;

static void net_ctp_notify(const char *topic, const char *content)
{
    if (!strcmp(topic, CTP_KEEP_ALIVE_TOPIC)) {
        return;
    }

    log_info("%s: %s\n", topic, content ? content : "");
    /* 仪表业务按 topic 分发，例如 OPEN_RT_STREAM/VIDEO_PARAM/SD_STATUS */
    net_playback_on_ctp_notify(topic, content);
}

static int net_ctp_cb(void *hdl, enum ctp_cli_msg_type type,
                      const char *topic, const char *content, void *priv)
{
    (void)priv;

    switch (type) {
    case CTP_CLI_CONNECT_SUCC:
        s_net_ctp_hdl = hdl;
        log_info("connect %s:%d ok\n",
                 TCFG_NET_CTP_SERVER_IP, TCFG_NET_CTP_SERVER_PORT);
        /* 服务端收到 APP_ACCESS 后会一次性推送所有设备状态 */
        net_ctp_send("APP_ACCESS", NET_CTP_APP_ACCESS_JSON);
        break;
    case CTP_CLI_RECV_MSG:
        net_ctp_notify(topic, content);
        break;
    case CTP_CLI_DISCONNECT:
    case CTP_CLI_CONNECT_FAIL:
        log_info("disconnect\n");
        net_playback_on_ctp_disconnect();
        net_stream_disp_stop();
        if (s_net_ctp_hdl == hdl) {
            s_net_ctp_hdl = NULL;
        }
        break;
    default:
        break;
    }

    return 0;
}

static void net_ctp_task(void *priv)
{
    struct sockaddr_in addr;

    (void)priv;

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr(TCFG_NET_CTP_SERVER_IP);
    addr.sin_port = htons(TCFG_NET_CTP_SERVER_PORT);

    ctp_cli_init();

    while (1) {
        if (!s_net_ctp_hdl) {
            s_net_ctp_hdl = ctp_cli_reg(1, &addr, net_ctp_cb, NULL);
            if (!s_net_ctp_hdl) {
                log_info("%s:%d not ready, retry\n",
                         TCFG_NET_CTP_SERVER_IP, TCFG_NET_CTP_SERVER_PORT);
            }
        } else if (ctp_cli_send(s_net_ctp_hdl, CTP_KEEP_ALIVE_TOPIC, NULL) < 0) {
            /* 服务端默认 15s 无保活断开，这里 5s 一次并顺带检测链路 */
            log_warn("keepalive failed, reconnect\n");
            ctp_cli_unreg(s_net_ctp_hdl);
            s_net_ctp_hdl = NULL;
        }
        os_time_dly(NET_CTP_KEEP_ALIVE_MS / 10);
    }
}

int net_ctp_init(void)
{
    int pid = 0;
    int ret;

    if (s_net_ctp_inited) {
        return 0;
    }

    if (net_stream_rx_init() < 0) {
        log_error("stream rx init fail\n");
    }

    ret = thread_fork("net_ctp_cli", 15, 1024, 0, &pid, net_ctp_task, NULL);
    if (ret) {
        log_error("thread_fork fail: %d\n", ret);
        return -1;
    }

    s_net_ctp_inited = 1;
    return 0;
}

int net_ctp_send(const char *topic, const char *content)
{
    if (!s_net_ctp_hdl || !topic) {
        return -1;
    }

    return ctp_cli_send(s_net_ctp_hdl, topic, content);
}

int net_ctp_is_connected(void)
{
    return s_net_ctp_hdl != NULL;
}

unsigned int net_ctp_get_server_ip(void)
{
    struct sockaddr_in *addr;
    void *hdl = s_net_ctp_hdl;

    if (!hdl) {
        return 0;
    }
    addr = ctp_cli_get_hdl_addr(hdl);
    if (!addr) {
        return 0;
    }
    return addr->sin_addr.s_addr;
}

int net_ctp_get_server_ip_str(char *buf, int len)
{
    unsigned int ip = net_ctp_get_server_ip();
    const u8 *bytes = (const u8 *)&ip;

    if (!ip || !buf || len <= 0) {
        return -1;
    }
    snprintf(buf, (size_t)len, "%u.%u.%u.%u",
             bytes[0], bytes[1], bytes[2], bytes[3]);
    return 0;
}

#endif
