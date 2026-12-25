/*
 * MAP (Message Access Profile) 短信访问应用层处理
 *
 * 移植自 br28 watch_sdk/apps/watch/task_manager/bt/bt_message_access.c。
 * XML 解析使用 mxml_mini（lib_mxml.a，接口见 btstack/map_xml.h），
 * 由协议栈源码 lib/close_btstack/User/third_party_profile/mxml_mini 编译，
 * 链接时需在板级 LIBS 中加入 lib_mxml.a。
 *
 * 协议栈 lib/close_btstack/btstack/Profile/BR_EDR/map.c 中以下符号为 weak，
 * 本文件提供强符号覆盖：
 *   user_map_support_message
 *   map_event_callback
 *   map_notification_msg_handle / map_notification_msg_handle_v2
 *   map_message_packet_handle
 *   map_phone_date_and_time_feedback_v2
 */

#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".bt_message_access.data.bss")
#pragma data_seg(".bt_message_access.data")
#pragma const_seg(".bt_message_access.text.const")
#pragma code_seg(".bt_message_access.text")
#endif

#include "app_config.h"
#include "system/includes.h"
#include "btstack/avctp_user.h"
#include "btstack/map_xml.h"
#include "app_msg.h"

#include <string.h>

#define LOG_TAG             "[BT_MAP]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DUMP_ENABLE
#include "debug.h"

#if TCFG_BT_SUPPORT_MAP

/* 0: 仅用 MAP 取手机时间    1: 完整 MAP (短信通知/列表/正文) */
#define MAP_SUPPORT_MESSAGE   1

/* 协议栈侧 get_msg_handle 缓冲固定 48 字节 */
#define MAP_GET_MSG_HANDLE_SIZE     48

/* 通知 XML / 消息体累积缓冲，超长直接丢弃 */
#define MAP_NOTIF_BUF_SIZE          4096
#define MAP_MSG_BUF_SIZE            8192

/* 单次列表最多打印的条目数，防止异常 XML 长时间占用 */
#define MAP_MAX_LIST_MSG            50

/* map.c 里的 weak 变量，这里给强符号打开完整功能 */
u8 user_map_support_message = MAP_SUPPORT_MESSAGE;

/*
 * 单条 bMessage 解析结果，与协议栈 bredr/map.h 保持一致。
 * bredr/ 头文件不在应用层 include 路径内，这里按原样内联。
 */
typedef struct {
    char version[32];
    char status[32];
    char type[32];
    char folder[128];
    char vcard_name[64];
    char vcard_tel[64];
    char vcard_fn[64];
    char encoding[32];
    char charset[32];
    int  body_length;          /* BBODY LENGTH 字段值 (声明长度) */
    int  body_total_len;       /* MSG 段内正文的累计总长度 */
} bmsg_parsed_t;

/** 消息解析回调：每解析完一条 bMessage 调用一次 */
typedef void (*bmsg_on_msg)(const bmsg_parsed_t *msg, void *user_data);

/** 正文行回调：MSG 段内每行正文调用一次 (不需要时传 NULL) */
typedef void (*bmsg_on_body_line)(const char *line, int line_len, void *user_data);

extern int map_parse_bmessage(u8 *data, u16 len,
                              bmsg_on_msg on_msg,
                              bmsg_on_body_line on_body,
                              void *user_data);

extern void bt_get_time_date(void);

/* 通知 XML 累积缓冲，多留 1 字节用于补 '\0' */
static u8 s_map_notif_buf[MAP_NOTIF_BUF_SIZE + 1];
static u16 s_map_notif_len;

/* 消息体累积缓冲，多留 1 字节用于补 '\0' */
static u8 s_map_msg_buf[MAP_MSG_BUF_SIZE + 1];
static u16 s_map_msg_len;

/*
 * 解析 <MAP-msg-listing> 列表。
 * 只做日志打印，落盘/UI 展示在业务层另行处理。
 */
static void parse_msg_xml(u8 *data, u16 len, u8 op_type)
{
    mxml_node_t *tree;
    mxml_node_t *node;
    const char *val;
    char *xml_buf = (char *)data;       /* 调用方已补 '\0' */
    int idx = 0;

    log_info("MAP XML parse(%d) op=%d", len, op_type);

    tree = mxmlLoadString(NULL, NULL, xml_buf);
    if (!tree) {
        /* 常见失败原因：body 末尾有垃圾字节，截断到 </MAP-msg-listing> 后重试 */
        char *end_tag = strstr(xml_buf, "</MAP-msg-listing>");
        if (end_tag) {
            char *cut = end_tag + strlen("</MAP-msg-listing>");
            if (*cut == '\n') {
                cut++;      /* 保留末尾换行 */
            }
            *cut = '\0';
            log_info("MAP XML retry with truncated buf (%d -> %d)",
                     len, (int)(cut - xml_buf));
            tree = mxmlLoadString(NULL, NULL, xml_buf);
        }
        if (!tree) {
            log_info("MAP XML parse failed");
            return;
        }
    }

    /* 遍历全部 <msg .../> 子节点 */
    node = mxmlFindElement(tree, tree, "msg", NULL, NULL, MXML_DESCEND_ALL);
    while (node && idx < MAP_MAX_LIST_MSG) {
        log_info("--- msg[%d] ---", idx);

        val = mxmlElementGetAttr(node, "handle");
        log_info("  handle           : %s", val ? val : "");

        val = mxmlElementGetAttr(node, "subject");
        if (val) {
            /* mxml 解析属性时已解码 &lt; 等转义，这里直接打印 */
            log_info("  subject          : %s", val);
        }

        val = mxmlElementGetAttr(node, "datetime");
        if (val) {
            log_info("  datetime         : %s", val);
        }

        val = mxmlElementGetAttr(node, "sender_name");
        if (val) {
            log_info("  sender_name      : %s", val);
        }

        val = mxmlElementGetAttr(node, "sender_addressing");
        if (val) {
            log_info("  sender_addressing: %s", val);
        }

        val = mxmlElementGetAttr(node, "recipient_name");
        if (val && val[0]) {
            log_info("  recipient_name   : %s", val);
        }

        val = mxmlElementGetAttr(node, "type");
        if (val) {
            log_info("  type             : %s", val);
        }

        val = mxmlElementGetAttr(node, "size");
        if (val) {
            log_info("  size             : %s", val);
        }

        val = mxmlElementGetAttr(node, "reception_status");
        if (val) {
            log_info("  reception_status : %s", val);
        }

        val = mxmlElementGetAttr(node, "text");
        if (val) {
            log_info("  text             : %s", val);
        }

        val = mxmlElementGetAttr(node, "read");
        if (val) {
            log_info("  read             : %s", val);
        }

        idx++;
        node = mxmlFindElement(node, tree, "msg", NULL, NULL, MXML_DESCEND_ALL);
    }

    if (!idx) {
        log_info("MAP XML: no messages");
    }
    log_info("MAP XML: %d messages", idx);
    mxmlDelete(tree);
}

/* bMessage 解析回调：每解析完一条调用一次 */
static void bmsg_on_msg_cb(const bmsg_parsed_t *msg, void *user_data)
{
    int *p_idx = (int *)user_data;

    log_info("--- bMessage[%d] ---", *p_idx);
    log_info("  version     : %s", msg->version);
    log_info("  status      : %s", msg->status);
    log_info("  type        : %s", msg->type);
    log_info("  folder      : %s", msg->folder);
    log_info("  vcard_name  : %s", msg->vcard_name);
    log_info("  vcard_tel   : %s", msg->vcard_tel);
    log_info("  vcard_fn    : %s", msg->vcard_fn);
    log_info("  encoding    : %s", msg->encoding);
    log_info("  charset     : %s", msg->charset);
    log_info("  body_length : %d", msg->body_length);
    log_info("  body_total_len: %d", msg->body_total_len);

    (*p_idx)++;
}

static void bmsg_on_body_cb(const char *line, int line_len, void *user_data)
{
    log_info("  body(%d): %s", line_len, line);
}

/*
 * map_message_packet_handle
 *
 * status=1: 不完整数据，累积到静态 RAM 缓冲，不写 flash；
 * status=0: 拼上最后一段，按首字符区分 XML 列表 / bMessage 单条。
 * 返回 0 让协议栈自动回复获取下一包命令。
 */
u8 map_message_packet_handle(u8 *data, u16 len, u8 op_type, u8 status)
{
    u16 total;
    int idx = 0;

    if (!data || len == 0) {
        return 0;
    }

    if (status == 1) {
        if ((u32)s_map_msg_len + len > MAP_MSG_BUF_SIZE) {
            log_error("MAP msg overflow: %d+%d>%d",
                      s_map_msg_len, len, MAP_MSG_BUF_SIZE);
            s_map_msg_len = 0;
            return 0;
        }
        memcpy(s_map_msg_buf + s_map_msg_len, data, len);
        s_map_msg_len += len;
        log_info("MAP msg append: %d, total=%d", len, s_map_msg_len);
        return 0;
    }

    if ((u32)s_map_msg_len + len > MAP_MSG_BUF_SIZE) {
        log_error("MAP msg final overflow: %d+%d>%d",
                  s_map_msg_len, len, MAP_MSG_BUF_SIZE);
        s_map_msg_len = 0;
        return 0;
    }
    total = (u16)((u32)s_map_msg_len + len);
    memcpy(s_map_msg_buf + s_map_msg_len, data, len);
    s_map_msg_buf[total] = '\0';

    log_info("MAP message complete(%d)", total);

    /* 自动识别格式：
     *   '<'        -> XML (GetMessagesListing / GetFolderListing)
     *   BEGIN:BMSG -> bMessage (GetMessage 返回的消息体)
     */
    if (s_map_msg_buf[0] == '<') {
        parse_msg_xml(s_map_msg_buf, total, op_type);
    } else if (memcmp(s_map_msg_buf, "BEGIN:BMSG", 10) == 0) {
        log_info("MAP bMessage parse(%d) op=%d", total, op_type);
        idx = map_parse_bmessage(s_map_msg_buf, total,
                                 bmsg_on_msg_cb, bmsg_on_body_cb, &idx);
        log_info("MAP bMessage: %d messages", idx);
    } else {
        log_info("MAP unknown format, head: %02X %02X %02X %02X",
                 s_map_msg_buf[0], s_map_msg_buf[1],
                 s_map_msg_buf[2], s_map_msg_buf[3]);
        parse_msg_xml(s_map_msg_buf, total, op_type);
    }

    s_map_msg_len = 0;
    return 0;
}

/*
 * map_notification_msg_handle_v2
 *
 * status=1 累积分包，status=0 解析 <MAP-event-report> 中的 <event .../>，
 * 把 handle 属性拷给协议栈并发起 GetMessage。
 * 返回 handle 字符串长度，0 表示不取消息。
 */
uint16_t map_notification_msg_handle_v2(u8 *data, u16 len, u8 status, u8 *msg_handle)
{
    mxml_node_t *tree;
    mxml_node_t *event_node;
    const char *val;
    u16 total;

    if (status == 1) {
        if (!data || len == 0) {
            return 0;
        }
        if ((u32)s_map_notif_len + len > MAP_NOTIF_BUF_SIZE) {
            log_error("MAP notif overflow: %d+%d>%d",
                      s_map_notif_len, len, MAP_NOTIF_BUF_SIZE);
            s_map_notif_len = 0;
            return 0;
        }
        memcpy(s_map_notif_buf + s_map_notif_len, data, len);
        s_map_notif_len += len;
        log_info("MAP notif append: %d, total=%d", len, s_map_notif_len);
        return 0;
    }

    if (!msg_handle) {
        s_map_notif_len = 0;
        return 0;
    }

    if ((u32)s_map_notif_len + len > MAP_NOTIF_BUF_SIZE) {
        log_error("MAP notif final overflow: %d+%d>%d",
                  s_map_notif_len, len, MAP_NOTIF_BUF_SIZE);
        s_map_notif_len = 0;
        return 0;
    }
    total = (u16)((u32)s_map_notif_len + len);
    if (len > 0) {
        memcpy(s_map_notif_buf + s_map_notif_len, data, len);
    }
    s_map_notif_buf[total] = '\0';
    s_map_notif_len = 0;

    log_info("MAP notification XML(%d): %s", total, s_map_notif_buf);

    tree = mxmlLoadString(NULL, NULL, (const char *)s_map_notif_buf);
    if (!tree) {
        log_info("MAP: XML parse failed");
        return 0;
    }

    /* 查找 <event .../> 节点 */
    event_node = mxmlFindElement(tree, tree, "event", NULL, NULL, MXML_DESCEND_ALL);
    if (!event_node) {
        log_info("MAP: no <event> element found");
        mxmlDelete(tree);
        return 0;
    }

    val = mxmlElementGetAttr(event_node, "type");
    log_info("MAP event type    : %s", val ? val : "(null)");
    val = mxmlElementGetAttr(event_node, "folder");
    log_info("MAP event folder  : %s", val ? val : "(null)");
    val = mxmlElementGetAttr(event_node, "msg_type");
    log_info("MAP event msg_type: %s", val ? val : "(null)");
    val = mxmlElementGetAttr(event_node, "datetime");
    log_info("MAP event datetime: %s", val ? val : "(null)");
    val = mxmlElementGetAttr(event_node, "subject");
    log_info("MAP event subject : %s", val ? val : "(null)");
    val = mxmlElementGetAttr(event_node, "sender_name");
    log_info("MAP event sender  : %s", val ? val : "(null)");

    val = mxmlElementGetAttr(event_node, "handle");
    if (!val || val[0] == '\0') {
        log_info("MAP event handle  : (null)");
        mxmlDelete(tree);
        return 0;
    }
    log_info("MAP event handle  : %s", val);

    /* 协议栈 handle 缓冲固定 48 字节，超长直接丢弃避免越界 */
    if (strlen(val) + 1 > MAP_GET_MSG_HANDLE_SIZE) {
        log_error("MAP handle too long: %d", (int)strlen(val) + 1);
        mxmlDelete(tree);
        return 0;
    }
    memcpy(msg_handle, val, strlen(val) + 1);
    mxmlDelete(tree);
    return (u16)strlen(val);
}

/*
 * 协议栈同时调用 v1/v2 两个通知回调，v1 的 weak 实现会把整包 put_buf 出来，
 * 这里用空实现屏蔽，避免和 v2 重复刷日志。
 */
void map_notification_msg_handle(u8 *data, u16 len, u8 status)
{
    (void)data;
    (void)len;
    (void)status;
}

/*
 * MAP 连接状态变化回调。
 * connected: 0 断开，1 OBEX CONNECT 成功，2 手机不支持 MAP。
 */
void map_event_callback(u8 connected, u8 *addr, u8 op_type)
{
    switch (connected) {
    case 0:
        log_info("MAP disconnected");
        break;
    case 1:
        log_info("MAP connected (%02X:%02X:%02X:%02X:%02X:%02X) op_type=%d",
                 addr[0], addr[1], addr[2], addr[3], addr[4], addr[5], op_type);
        break;
    case 2:
        log_info("MAP not supported by remote device");
        break;
    default:
        log_info("MAP event unknown: %d", connected);
        break;
    }
}

/* sys_timeout_add 的回调原型是 void (*)(void *)，这里包一层适配 */
static void map_get_time_by_hfp(void *priv)
{
    (void)priv;
    bt_get_time_date();
}

/*
 * MAP 取手机时间反馈。len 为 0 表示取失败，退回 HFP 取时间。
 */
void map_phone_date_and_time_feedback_v2(u8 op_type, u8 *data, u16 len)
{
    (void)op_type;

    if (len && data) {
        log_info("map time: %s", data);
    } else {
        log_info("map get time fail, use hfp");
        sys_timeout_add(NULL, map_get_time_by_hfp, 100);
    }
}

/*
 * 回连后发起 MAP：完整功能时订阅通知，否则只取时间。
 */
static void map_send_connect_cmd(void)
{
#if MAP_SUPPORT_MESSAGE
    u32 ret = bt_cmd_prepare(USER_CTRL_MAP_SET_NOTIFICATION, 0, NULL);
#else
    u32 ret = bt_cmd_prepare(USER_CTRL_MAP_READ_TIME, 0, NULL);
#endif

    if (ret != CMD_PREPARE_ERR_CODE_OK) {
        log_info("map connect cmd send failed %d", ret);
    }
}

/* BT 状态事件：回连成功后拉起 MAP 会话 */
static int map_msg_handler(int *msg)
{
    struct bt_event *bt = (struct bt_event *)msg;

    switch (bt->event) {
    case BT_STATUS_RECONN_OR_CONN:
        map_send_connect_cmd();
        break;
    default:
        break;
    }
    return 0;
}

APP_MSG_HANDLER(bt_map_msg_handler_stub) = {
    .owner      = 0xff,
    .from       = MSG_FROM_BT_STACK,
    .handler    = map_msg_handler,
};

#endif /* TCFG_BT_SUPPORT_MAP */
