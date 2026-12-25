/*
 * PBAP 电话本访问 demo（PCE 角色）
 *
 * 演示三个协议能力：
 *   1. 只查询条目数     —— MaxListCount=0，PSE 返回 PhonebookSize 且不带 Body
 *   2. 分页读取         —— MaxListCount + ListStartOffset
 *   3. 按偏移续读       —— 上层记录已收条数，下次以该 offset 继续
 *
 * 挂接方式：
 *   - 条目数/分页结束事件：本文件通过 APP_MSG_HANDLER 注册 MSG_FROM_BT_STACK 处理；
 *   - 逐条 vCard：bt_event_func.c 的 bt_phonebook_packet_handler() 转给
 *     pbap_demo_vcard_handler()。
 *
 * 说明：本文件只做协议能力的演示，不含本地存储；落盘在 vcard 回调里自行处理。
 */

#include "app_config.h"
#include <string.h>

#include "btstack/avctp_user.h"
#include "app_msg.h"

#define LOG_TAG             "[PBAP_DEMO]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

/* 电话本类型，取值与协议栈 bredr/opp.h 的 PHONEBOOK_TYPE 一致 */
enum {
    PBAP_PB_PHONE = 0,      /* 手机电话本 pb   */
    PBAP_PB_SIM = 1,        /* SIM 卡电话本    */
    PBAP_PB_OCH = 2,        /* 已拨电话 och    */
    PBAP_PB_ICH = 3,        /* 已接来电 ich    */
    PBAP_PB_MCH = 4,        /* 未接来电 mch    */
    PBAP_PB_CCH = 5,        /* 合并通话记录 cch */
    PBAP_PB_SPD = 6,        /* 快速拨号 spd    */
    PBAP_PB_FAV = 7,        /* 收藏联系人 fav  */
};

/* vCard 回调 type 参数，0xFF 表示本次传输结束（此时 name 是结束原因字符串） */
enum {
    PBAP_CALL_TYPE_PHONEBOOK = 0,
    PBAP_CALL_TYPE_DIALED = 1,
    PBAP_CALL_TYPE_INCOME = 2,
    PBAP_CALL_TYPE_MISS = 3,
    PBAP_CALL_TYPE_CLOSE = 0xFF,
};

/* 结束原因，与协议栈 opp.h 的 PBAP_DONE_BY_xxx 一致 */
#define PBAP_DEMO_DONE_BY_DOWNLOAD      "close"
#define PBAP_DEMO_DONE_BY_SIZE_QUERY    "size_done"
#define PBAP_DEMO_DONE_BY_PAGE          "page_done"
#define PBAP_DEMO_DONE_BY_DISCONNECT    "disconn"

/* 全部电话本条目数查询结束，BT_STATUS_PBAP_PHONEBOOK_SIZE 事件的 value 取该值 */
#define PBAP_PHONEBOOK_SIZE_ALL_DONE    0xFFFFFFFF
#define PBAP_DEMO_DEFAULT_PAGE_SIZE     20
#define PBAP_DEMO_DB_ID_LEN             16

/* 对外接口（原 bt_pbap_demo.h 的内容，头文件已删除） */
u32 pbap_demo_query_size(u8 phonebook_type);
u32 pbap_demo_query_all_size(void);
u8 pbap_demo_get_size_of_type(u8 phonebook_type, u16 *out);
u32 pbap_demo_read_page(u8 phonebook_type, u16 start_offset, u16 max_count);
u32 pbap_demo_stop(void);
int pbap_demo_bt_event_handler(struct bt_event *bt);
void pbap_demo_vcard_handler(u8 type, const u8 *name, const u8 *number, const char *date);

struct pbap_demo_ctx {
    u8  running;                                /* 是否正在演示 */
    u8  phonebook_type;                         /* 当前读取的电话本类型 */
    u16 total_size;                             /* PSE 报告的总条目数 */
    u16 next_offset;                            /* 下一页起始偏移 */
    u16 page_size;                              /* 每页条数 */
    u16 received_in_page;                       /* 本页已收到条数 */
    u16 received_total;                         /* 累计收到条数 */
    u8  db_id[PBAP_DEMO_DB_ID_LEN];             /* 本次会话的 DatabaseIdentifier */
    u8  db_id_valid;                            /* db_id 是否有效 */
    u8  query_all_running;                      /* 正在执行"查询全部" */
    u8  size_of_type_valid[PBAP_PB_FAV + 1];    /* size_of_type 是否有效 */
    u16 size_of_type[PBAP_PB_FAV + 1];          /* 各类电话本条目数 */
};

static struct pbap_demo_ctx pbap_demo = {
    .page_size = PBAP_DEMO_DEFAULT_PAGE_SIZE,
};

/*
 * vCard 逐条回调：每解析出一条联系人/通话记录都会进来。
 * type == 0xFF 时 name 是结束原因字符串，不是姓名。
 */
void pbap_demo_vcard_handler(u8 type, const u8 *name, const u8 *number, const char *date)
{
    if (type == PBAP_CALL_TYPE_CLOSE) {
        log_info("pbap transfer closed: %s, total %d\n",
                 name ? (const char *)name : "(null)", pbap_demo.received_total);
        /* 链路断开或整本读取结束：本 demo 的分页不会再继续 */
        if (name && (strcmp((const char *)name, PBAP_DEMO_DONE_BY_DOWNLOAD) == 0
                     || strcmp((const char *)name, PBAP_DEMO_DONE_BY_DISCONNECT) == 0)) {
            pbap_demo.running = 0;
        }
        return;
    }

    /* 非本 demo 发起的 PBAP 传输也会走到这里，不过滤会污染本页条数统计 */
    if (!pbap_demo.running) {
        return;
    }

    pbap_demo.received_in_page++;
    pbap_demo.received_total++;

    log_info("pbap[%d] type=%d name=%s number=%s date=%s\n",
             pbap_demo.received_total, type,
             name ? (const char *)name : "(null)",
             number ? (const char *)number : "(null)",
             date ? date : "(null)");

    /* 需要落盘时在此调用自己的存储接口，注意通讯录和通话记录要分开存 */
}

/*
 * BT 状态事件：接收条目数查询结果和分页结束通知。
 */
int pbap_demo_bt_event_handler(struct bt_event *bt)
{
    u8  type;
    u16 size;
    int handled = 0;

    switch (bt->event) {
    case  BT_STATUS_RECONN_OR_CONN:
#if TCFG_BT_SUPPORT_PBAP_LIST
        log_info("USER_CTRL_PBAP_CONNECT");
        bt_cmd_prepare(USER_CTRL_PBAP_CONNECT, 0, NULL);
#endif
        break;
    case BT_STATUS_PBAP_PHONEBOOK_SIZE:
        handled = 1;
        if (bt->value == PBAP_PHONEBOOK_SIZE_ALL_DONE) {
            log_info("pbap query all size finished\n");
            pbap_demo.query_all_running = 0;
            break;
        }
        /* value = (条目数 << 8) | 电话本类型 */
        type = bt->value & 0xFF;
        size = (u16)(bt->value >> 8);
        if (type > PBAP_PB_FAV) {
            log_info("pbap phonebook size: invalid type %d, drop\n", type);
            break;
        }
        pbap_demo.size_of_type[type] = size;
        pbap_demo.size_of_type_valid[type] = 1;
        log_info("pbap phonebook size: type=%d size=%d\n", type, size);

        if (pbap_demo.query_all_running) {
            /* 全部查询由协议栈自己推进，这里只收结果 */
            break;
        }
        /* 单类型查询：拿到总量后开始分页读取 */
        pbap_demo.total_size = size;
        pbap_demo_read_page(pbap_demo.phonebook_type, 0, pbap_demo.page_size);
        break;

    case BT_STATUS_PBAP_PAGE_DONE:
        handled = 1;
        if (!pbap_demo.running) {
            log_info("pbap page done but not running, ignore\n");
            break;
        }
        /* value = 本页起始偏移 */
        log_info("pbap page done: offset=%d, got %d in this page, %d total\n",
                 (u16)bt->value, pbap_demo.received_in_page, pbap_demo.received_total);

        pbap_demo.next_offset = (u16)bt->value + pbap_demo.received_in_page;

        /* 本页为空/不足一页，或已达总量：结束 */
        if (pbap_demo.received_in_page == 0
            || pbap_demo.received_in_page < pbap_demo.page_size
            || (pbap_demo.total_size && pbap_demo.next_offset >= pbap_demo.total_size)) {
            log_info("pbap read finished, total %d\n", pbap_demo.received_total);
            pbap_demo.running = 0;
            break;
        }

        pbap_demo.received_in_page = 0;
        pbap_demo_read_page(pbap_demo.phonebook_type, pbap_demo.next_offset, pbap_demo.page_size);
        break;

    default:
        break;
    }
    return handled;
}

static int pbap_demo_msg_handler(int *msg)
{
    return pbap_demo_bt_event_handler((struct bt_event *)msg);
}

APP_MSG_HANDLER(bt_pbap_msg_handler_stub) = {
    .owner      = 0xff,
    .from       = MSG_FROM_BT_STACK,
    .handler    = pbap_demo_msg_handler,
};

u32 pbap_demo_query_size(u8 phonebook_type)
{
    u8 param = phonebook_type;
    u32 ret;

    log_info("pbap query size, type=%d\n", phonebook_type);
    pbap_demo.phonebook_type = phonebook_type;
    pbap_demo.total_size = 0;
    pbap_demo.received_total = 0;
    pbap_demo.received_in_page = 0;
    pbap_demo.query_all_running = 0;

    ret = bt_cmd_prepare(USER_CTRL_PBAP_QUERY_SIZE, 1, &param);
    if (ret != CMD_PREPARE_ERR_CODE_OK) {
        log_info("pbap query size send failed %d\n", ret);
    }
    return ret;
}

u32 pbap_demo_query_all_size(void)
{
    u32 ret;

    log_info("pbap query all size\n");
    memset(pbap_demo.size_of_type, 0, sizeof(pbap_demo.size_of_type));
    memset(pbap_demo.size_of_type_valid, 0, sizeof(pbap_demo.size_of_type_valid));
    pbap_demo.received_total = 0;
    pbap_demo.received_in_page = 0;

    ret = bt_cmd_prepare(USER_CTRL_PBAP_QUERY_ALL_SIZE, 0, NULL);
    if (ret != CMD_PREPARE_ERR_CODE_OK) {
        log_info("pbap query all send failed %d\n", ret);
        return ret;
    }
    pbap_demo.query_all_running = 1;
    return ret;
}

/*
 * 取某类电话本的条目数。返回 1 有效，0 未查询或查询失败。
 */
u8 pbap_demo_get_size_of_type(u8 phonebook_type, u16 *out)
{
    if (out == NULL
        || phonebook_type > PBAP_PB_FAV
        || !pbap_demo.size_of_type_valid[phonebook_type]) {
        return 0;
    }
    *out = pbap_demo.size_of_type[phonebook_type];
    return 1;
}

u32 pbap_demo_read_page(u8 phonebook_type, u16 start_offset, u16 max_count)
{
    /* param: u8[5] = {type, offset_l, offset_h, count_l, count_h} */
    u8 param[5];
    u32 ret;

    param[0] = phonebook_type;
    param[1] = start_offset & 0xFF;
    param[2] = (start_offset >> 8) & 0xFF;
    param[3] = max_count & 0xFF;
    param[4] = (max_count >> 8) & 0xFF;

    log_info("pbap read page: type=%d offset=%d count=%d\n",
             phonebook_type, start_offset, max_count);

    ret = bt_cmd_prepare(USER_CTRL_PBAP_READ_PAGE, 5, param);
    if (ret != CMD_PREPARE_ERR_CODE_OK) {
        log_info("pbap read page send failed %d\n", ret);
        return ret;
    }
    if (pbap_demo.running == 0) {
        pbap_demo.received_total = 0;
    }
    pbap_demo.phonebook_type = phonebook_type;
    pbap_demo.running = 1;
    pbap_demo.received_in_page = 0;
    return ret;
}

u32 pbap_demo_stop(void)
{
    pbap_demo.running = 0;
    return bt_cmd_prepare(USER_CTRL_PBAP_STOP_READING, 0, NULL);
}
