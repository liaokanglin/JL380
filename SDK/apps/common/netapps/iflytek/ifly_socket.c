#include "websocket_api.h"
#include "os/os_compat.h"
#ifdef WEBSOCKET_MEMHEAP_DEBUG
#include "mem_leak_test.h"
#endif
#include "ifly_socket.h"
#include "ui/ui_api.h"
#include "cJSON.h"
#include "app_config.h"
#include "system/malloc.h"

#if TCFG_IFLYTEK_ENABLE


#define LOG_TAG_CONST       NET_IFLY
#define LOG_TAG             "[IFLY_SOCKET]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#define IFLY_SOCKET_KILL_TASK_NAME        "ifly_socket_kill"

// 等待收发线程退出、等待任务释放句柄的上限。
// 没有上限时，一旦收发线程卡在 socket 读写里，socket 任务就永远退不出去，
#define IFLY_THREAD_EXIT_TIMEOUT_MS       3000
#define IFLY_SOCKET_RELEASE_TIMEOUT_MS    3000

struct ifly_socket_info {
    struct websocket_struct socket_info;
    u8 force_stop; // 强制结束
};

extern int task_kill(const char *name);
extern void websockets_sleep(unsigned int ms);
extern void sock_set_quit(void *sock_hdl);
extern void mbedtls_net_free(mbedtls_net_context *ctx);

static void task_kill_callback(char *buf)
{
    log_info("[msg]>>>>>>>>>>>*buf=%s", buf);
    task_kill(buf);
}

static void ifly_socket_kill_task_main(void *priv)
{
    int msg[16];
    while (1) {
        os_taskq_pend(NULL, msg, ARRAY_SIZE(msg));
    }
}

int ifly_socket_kill_task_create(void)
{
    int err = os_task_create(ifly_socket_kill_task_main,
                             NULL,
                             5,
                             256,
                             256,
                             IFLY_SOCKET_KILL_TASK_NAME);
    return err;
}

void ifly_socket_kill_task_release(void)
{
    if (!strcmp(os_current_task(), IFLY_SOCKET_KILL_TASK_NAME)) {
        task_kill(IFLY_SOCKET_KILL_TASK_NAME);
        return ;
    }
    int msg[4];
    msg[0] = (int)task_kill_callback;
    msg[1] = 1;
    msg[2] = (int)IFLY_SOCKET_KILL_TASK_NAME;
    os_taskq_post_type("app_core", Q_CALLBACK, 3, msg);
}


static void websockets_client_reg(struct websocket_struct *websockets_info, ifly_socket_param *ifly_socket)
{
    memset(websockets_info, 0, sizeof(struct websocket_struct));
    websockets_info->_init           = websockets_client_socket_init;
    websockets_info->_exit           = websockets_client_socket_exit;
    websockets_info->_handshack      = webcockets_client_socket_handshack;
    websockets_info->_send           = websockets_client_socket_send;
    websockets_info->_recv_thread    = websockets_client_socket_recv_thread;
    websockets_info->_heart_thread   = websockets_client_socket_heart_thread;
    websockets_info->_recv_cb        = ifly_socket->recv_cb;
    websockets_info->_recv           = NULL;

    websockets_info->websocket_mode  = ifly_socket->socket_mode;
    websockets_info->kill_task       = IFLY_SOCKET_KILL_TASK_NAME;
}


static int websockets_client_init(struct websocket_struct *websockets_info, u8 *url, const char *origin_str, const char *user_agent_str)
{
    websockets_info->ip_or_url = url;
    websockets_info->origin_str = origin_str;
    websockets_info->user_agent_str = user_agent_str;
    websockets_info->recv_time_out = 1000;

    //应用层和库的版本检测，结构体不一样则返回出错
    int err = websockets_struct_check(sizeof(struct websocket_struct));
    if (err == FALSE) {
        return err;
    }
    return websockets_info->_init(websockets_info);
}

static int websockets_client_handshack(struct websocket_struct *websockets_info)
{
    return websockets_info->_handshack(websockets_info);
}

static int websockets_client_send(struct websocket_struct *websockets_info, u8 *buf, int len, char type)
{
    //SSL加密时一次发送数据不能超过16K，用户需要自己分包
    return websockets_info->_send(websockets_info, buf, len, type);
}

static void websockets_client_exit(struct websocket_struct *websockets_info)
{
    websockets_info->_exit(websockets_info);
}

// 唤醒阻塞在 socket 读写里的收发线程。
// recv 线程平时阻塞在 mbedtls_net_recv_timeout -> sock_select 里等数据，只置
// recv_kill_flag 要等它自己超时返回才能看到标志。sock_set_quit() 会把底层
// sock_hdl 的 quit 置 1，sock_select 每轮循环都会检查并返回 -1，线程立刻就能
// 退出。不主动唤醒的话线程退出要等 3s 超时，超时后句柄无法释放(见 exit_ws)
static bool ifly_socket_wakeup_threads(struct websocket_struct *websockets_info)
{
    bool wakeup = false;

    if (websockets_info->websocket_mode == WEBSOCKETS_MODE) {
        void *hdl = websockets_info->websockets_mbtls_info.server_fd.hdl;
        if (hdl) {
            sock_set_quit(hdl);
            wakeup = true;
        }
    } else if (websockets_info->sk_fd) {
        sock_set_quit(websockets_info->sk_fd);
        wakeup = true;
    }

    return wakeup;
}

static void ifly_socket_task_main(void *priv)
{
    int err;
    ifly_socket_event_enum ifly_evt = IFLY_SOCKET_EVT_END;
    ifly_socket_param *ifly_socket = (ifly_socket_param *)priv;
    struct ifly_socket_info *info = (struct ifly_socket_info *)ifly_socket->socket_hdl;
    const char *origin_str = "http://coolaf.com";

    log_info(" . ----------------- Client Websocket ------------------\r\n");

    /* 0 . malloc buffer */
    struct websocket_struct *websockets_info = &info->socket_info;
    /* 1 . register */
    websockets_client_reg(websockets_info, ifly_socket);

    /* 2 . init */
    err = websockets_client_init(websockets_info, ifly_socket->auth, origin_str, NULL);
    if (FALSE == err) {
        log_error("  . ! Cilent websocket init error !!!\r\n");
        ifly_evt = IFLY_SOCKET_EVT_INIT_ERROR;
        goto exit_ws;
    }

    /* 3 . hanshack */
    err = websockets_client_handshack(websockets_info);
    if (FALSE == err) {
        log_error("  . ! Handshake error !!!\r\n");
        ifly_evt = IFLY_SOCKET_EVT_HANSHACK_ERROR;
        goto exit_ws;
    }
    log_info(" . Handshake success \r\n");

    /* 4 . CreateThread */
    err = os_task_create(websockets_info->_heart_thread,
                         websockets_info,
                         3,
                         1024,
                         0,
                         "websocket_client_heart");
    if (err == 0) {
        websockets_info->ping_thread_id = 1;
    } else {
        websockets_info->ping_thread_id = 0;
    }
    err = os_task_create(websockets_info->_recv_thread,
                         websockets_info,
                         2,
                         1024,
                         0,
                         "websocket_client_recv");
    if (err == 0) {
        websockets_info->recv_thread_id = 1;
    } else {
        websockets_info->recv_thread_id = 0;
    }

    ifly_socket->event_cb(IFLY_SOCKET_EVT_INIT_OK, ifly_socket);

    /* 5 . recv or send data */
    while (1) {
        u8 *send_buf = NULL;
        u32 send_len = 0;
        if (websockets_info->websocket_valid == INVALID_ESTABLISHED) {
            //websocket底层断开连接
            ifly_evt = IFLY_SOCKET_EVT_ACCIDENT_END;
            goto exit_ws;
        }
        if (info->force_stop) {
            ifly_evt = IFLY_SOCKET_EVT_FORCE_END;
            goto exit_ws;
        }
        err = ifly_socket->get_send(&send_buf, &send_len);
        if (err == false) {
            // 获取不到数据，正常退出
            goto exit_ws;
        }
        if ((send_buf == NULL) || (send_len == 0)) {
            continue;
        }
        err = websockets_client_send(websockets_info, send_buf, send_len, WCT_TXTDATA);
        if (FALSE == err) {
            log_error("  . ! send err !!!\r\n");
            ifly_socket->event_cb(IFLY_SOCKET_EVT_SEND_ERROR, send_buf);
            goto exit_ws;
        }
        ifly_socket->event_cb(IFLY_SOCKET_EVT_SEND_OK, send_buf);
    }

exit_ws:
    /* 6 . exit */
    ifly_socket->event_cb(ifly_evt, ifly_socket);

    if (websockets_info->ping_thread_id) {
        websockets_info->ping_kill_flag = 1;
    }
    if (websockets_info->recv_thread_id) {
        websockets_info->recv_kill_flag = 1;
    }

    // 主动唤醒阻塞在 socket 读里的收发线程。只置 kill 标志的话，recv 线程要等到
    // 本次 socket 超时返回后才能看到标志，实际日志里就是 3s 等不到线程退出
    ifly_socket_wakeup_threads(websockets_info);

    // 收发线程退出时库内 task_kill_callback() 会清掉对应的 kill 标志，这里以
    // 标志为准等待。不能用 recv_thread_id 判断：库里两个分支都只清 ping_thread_id，
    // recv_thread_id 永远不为 0，按它等必然等满超时(每次退出多花 3s)
    // 线程若在本函数置标志前就已退出并清过标志，标志会残留为 1，此时由下面的
    // 超时 + task_kill 兜底(线程实际已退出，task_kill 返回错误码，无副作用)
    u32 wait_ms = 0;
    while ((websockets_info->recv_kill_flag || websockets_info->ping_kill_flag) &&
           (wait_ms < IFLY_THREAD_EXIT_TIMEOUT_MS)) {
        os_time_dly(1);
        wait_ms += 10;
    }

    // 兜底：kill 标志没清掉说明线程还没退，直接 task_kill。线程退出前会往
    // ifly_socket_kill 投递回调(task_kill + 清标志)，杀完再等一小会儿把残留
    // 回调消化掉，避免下面 free 之后回调踩到已释放内存
    if (websockets_info->recv_kill_flag || websockets_info->ping_kill_flag) {
        log_error("thread not acked kill in %dms! recv:%d ping:%d, force kill\n",
                  wait_ms, websockets_info->recv_thread_id, websockets_info->ping_thread_id);
        if (websockets_info->recv_kill_flag) {
            task_kill("websocket_client_recv");
            websockets_info->recv_thread_id = 0;
            websockets_info->recv_kill_flag = 0;
        }
        if (websockets_info->ping_kill_flag) {
            task_kill("websocket_client_heart");
            websockets_info->ping_thread_id = 0;
            websockets_info->ping_kill_flag = 0;
        }
        os_time_dly(20);
    }

    // ssl_fd 只有握手成功才会置位，握手失败时库里的 _exit 不会释放 net 上下文，
    // 这里补一次，避免 socket 句柄泄漏(hdl 为空时 mbedtls_net_free 直接返回)
    if ((websockets_info->websocket_mode == WEBSOCKETS_MODE) &&
        (websockets_info->websockets_mbtls_info.ssl_fd != TRUE)) {
        mbedtls_net_free(&websockets_info->websockets_mbtls_info.server_fd);
    }

    // 收发线程都已退出，这时释放 recv_buf / mbedtls 资源、关闭 socket 才是安全的。
    // 旧代码在线程还活着时就调用它，超时后又为了防 uaf 不释放 socket_hdl，
    // 每断一次网络就永久泄漏 3.5KB(websocket_struct) + 23KB(recv_buf)
    websockets_client_exit(websockets_info);

    ifly_socket->event_cb(IFLY_SOCKET_EVT_EXIT, ifly_socket);

    // 调用方可能在别的上下文改过 socket_hdl(比如 start 时 memset)，只在仍然
    // 指向本结构体时才清空；本结构体无论如何都要释放，不能再泄漏
    if (ifly_socket->socket_hdl == info) {
        ifly_socket->socket_hdl = NULL;
    }
    free(info);

    log_info("socket task exit: %s, evt:%d\n", os_current_task(), ifly_evt);

    int msg[5];
    msg[0] = (int)task_kill_callback;
    msg[1] = 1;
    msg[2] = (int)os_current_task();
    err = os_taskq_post_type("app_core", Q_CALLBACK, 3, msg);

    os_time_dly(-1);
}

bool ifly_websocket_client_create(ifly_socket_param *ifly_socket)
{
    // 上一路会话还没退完(调用方 stop 超时后马上 start)时，再分配一个新句柄会
    // 把旧指针覆盖掉，旧结构体就永远收不回来了，这里直接拒绝
    if (ifly_socket->socket_hdl != NULL) {
        log_error("  . ! create %s err : socket_hdl busy!!!\r\n", ifly_socket->task_name);
        return false;
    }

    // 长时间跑下来页池里的页会变得零散，先整理一次，尽量让后面这笔连续分配
    // (websocket_struct 3.5K + recv_buf 23K)拿到连续的物理页
    (void)memory_defrag();

    ifly_socket->socket_hdl = zalloc(sizeof(struct ifly_socket_info));
    if (ifly_socket->socket_hdl == NULL) {
        return false;
    }

    int err = os_task_create(ifly_socket_task_main,
                             ifly_socket,
                             3,
                             2048,
                             32,
                             ifly_socket->task_name);
    if (err != 0) {
        // 任务没起来就不会有人释放 socket_hdl，这里直接回收，避免句柄泄漏
        log_error("  . ! create task %s err : %d !!!\r\n", ifly_socket->task_name, err);
        free(ifly_socket->socket_hdl);
        ifly_socket->socket_hdl = NULL;
        return false;
    }

    return true;
}

void ifly_websocket_client_release(ifly_socket_param *ifly_socket, u32 to_ms)
{
    if ((ifly_socket == NULL) || (ifly_socket->socket_hdl == NULL)) {
        return;
    }

    struct ifly_socket_info *info = (struct ifly_socket_info *)ifly_socket->socket_hdl;
    info->force_stop = 1;

    if ((ifly_socket->task_name != NULL) && !strcmp(os_current_task(), ifly_socket->task_name)) {
        // 任务内部调用，不能等自己退出
        return ;
    }

    // to_ms == 0 表示不等待
    if (to_ms > IFLY_SOCKET_RELEASE_TIMEOUT_MS) {
        to_ms = IFLY_SOCKET_RELEASE_TIMEOUT_MS;
    }

    u32 wait_ms = 0;
    while (ifly_socket->socket_hdl && (wait_ms < to_ms)) {
        os_time_dly(1);
        wait_ms += 10;
    }

    if (ifly_socket->socket_hdl) {
        log_error("release %s timeout(%dms), task still alive\n", ifly_socket->task_name, wait_ms);
    }
}

#endif

