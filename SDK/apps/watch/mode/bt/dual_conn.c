#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".dual_conn.data.bss")
#pragma data_seg(".dual_conn.data")
#pragma const_seg(".dual_conn.text.const")
#pragma code_seg(".dual_conn.text")
#endif
#include "btstack/avctp_user.h"
#include "app_main.h"
#include "bt.h"
#include "app_config.h"
#include "user_cfg.h"
#include "bt_background.h"
#include "bt_event_func.h"
#include "dual_conn.h"
#include "system/spinlock.h"
#include "btstack/third_party/rcsp/btstack_rcsp_user.h"

#define LOG_TAG             "[DUAL_CONN]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

/*==============================================
 * fix开启蓝牙发射功能编译错误 这里对应库里面的宏定义
 *=============================================*/
#define ROLE_RECEIVER     0
#define ROLE_EMITTER      1
#define ROLE_UNACTIVE     2   // 一拖二的时候不活跃设备
/*=============================================*/

#if TCFG_APP_BT_EN
#if(TCFG_USER_TWS_ENABLE == 0)

#define MAX_PAGE_DEVICE_NUM 2

#define TIMEOUT_CONN_DEVICE_OPEN_PAGE  1 //第二台设备超时断开回连一直开启page

static void page_next_device(void *p);
extern u8 get_role_type_by_addr(u8 *addr);
extern u8 check_conn_by_addr(u8 *addr);

struct page_device_info {
    struct list_head entry;
    u32 timeout;
    u16 timer;
    u8 mac_addr[6];
};

struct dual_conn_handle {
    u16 timer;
    u16 page_scan_timer;
    u16 close_inquiry_scan_timer;
    u8 device_num_recorded;
    u8 remote_addr[3][6];
    u8 remote_type[3];
    u8 page_head_inited;
    u8 page_scan_auto_disable;
    u8 inquiry_scan_disable;
    struct list_head page_head;
};

static struct dual_conn_handle g_dual_conn;
static u8 page_mode_active = 0;
/* Only one outgoing page request may be active at a time.  In emitter mode
 * an HCI connection-complete event can arrive before the A2DP profile is up;
 * keep this guard until the profile event so UI/auto-reconnect requests do
 * not start a second page for the same device. */
static u8 page_connecting = 0;
static u8 page_connect_addr[6];

#if TCFG_USER_EMITTER_ENABLE
/* This owner survives pairing-page release and connection completion.  It is
 * separate from bt_emitter.c's temporary UI pairing target. */
static DEFINE_SPINLOCK(emitter_owner_lock);
static u8 emitter_owner_selected;
static u8 emitter_owner_valid;
static u8 emitter_owner_addr[6];
static u8 emitter_source_cache[3][6];
static u8 emitter_source_cache_count;
static u8 emitter_source_cache_next;
static u8 emitter_switch_waiting;
static u8 emitter_switch_old_addr[6];
static u8 emitter_switch_ticks;
static u8 emitter_switch_delay;
static u8 emitter_page_cancel_waiting;
static u8 emitter_page_cancel_ticks;
static u8 emitter_page_cancel_delay;
static u16 emitter_control_timer;

#define EMITTER_CONTROL_PERIOD_MS  500
#define EMITTER_CONTROL_MAX_TICKS  20
#define EMITTER_CONTROL_OK_DELAY   4
struct emitter_reject_job {
    u8 active;
    u8 ticks;
    u8 delay;
    u8 addr[6];
};
static struct emitter_reject_job emitter_reject_jobs[2];

extern u8 *get_cur_connect_emitter_mac_addr(void);
extern u8 bt_emitter_get_active_source(u8 *addr);
extern void bt_emitter_connect_fail(u8 *addr);
static void del_device_from_page_list(u8 *mac_addr);
static void emitter_reject_source(u8 *addr);
static void emitter_control_reset(void);
static void emitter_start_page_cancel(void);
static u8 emitter_release_previous_source(u8 *addr);
static u8 emitter_control_start(void);

/* Caller holds emitter_owner_lock.  Remember source roles after ACL teardown,
 * when the stack can no longer classify the peer for timeout retry. */
static void emitter_source_remember(u8 *addr)
{
    for (u8 i = 0; i < emitter_source_cache_count; i++) {
        if (!memcmp(emitter_source_cache[i], addr, 6)) {
            return;
        }
    }
    memcpy(emitter_source_cache[emitter_source_cache_next], addr, 6);
    emitter_source_cache_next = (emitter_source_cache_next + 1) % 3;
    if (emitter_source_cache_count < 3) {
        emitter_source_cache_count++;
    }
}

void dual_conn_emitter_select_device(u8 *addr)
{
    spin_lock(&emitter_owner_lock);
    emitter_owner_selected = 1;
    emitter_owner_valid = !!addr;
    if (addr) {
        memcpy(emitter_owner_addr, addr, 6);
        emitter_source_remember(addr);
    }
    spin_unlock(&emitter_owner_lock);
}

void dual_conn_emitter_forget_device(u8 *addr)
{
    spin_lock(&emitter_owner_lock);
    if (addr && emitter_owner_valid && !memcmp(emitter_owner_addr, addr, 6)) {
        emitter_owner_selected = 1;
        emitter_owner_valid = 0;
    }
    spin_unlock(&emitter_owner_lock);
}

u8 dual_conn_emitter_reconnect_allowed(u8 *addr)
{
    u8 allowed = 1;
    if (!addr) {
        return 0;
    }
    spin_lock(&emitter_owner_lock);
    if (emitter_owner_selected &&
        (!emitter_owner_valid || memcmp(emitter_owner_addr, addr, 6))) {
        for (u8 i = 0; i < emitter_source_cache_count; i++) {
            if (!memcmp(emitter_source_cache[i], addr, 6)) {
                allowed = 0;
                break;
            }
        }
    }
    spin_unlock(&emitter_owner_lock);
    return allowed;
}

u8 dual_conn_emitter_accept_source(u8 *addr)
{
    u8 allowed;
    if (!addr) {
        return 0;
    }
    spin_lock(&emitter_owner_lock);
    emitter_source_remember(addr);
    if (!emitter_owner_selected) {
        /* Adopt the first power-on / incoming source only when the user has
         * not chosen a headset or explicitly disconnected one. */
        emitter_owner_selected = 1;
        emitter_owner_valid = 1;
        memcpy(emitter_owner_addr, addr, 6);
    }
    allowed = emitter_owner_valid && !memcmp(emitter_owner_addr, addr, 6);
    spin_unlock(&emitter_owner_lock);
    if (!allowed) {
        printf("[EMITTER_OWNER] reject_source ");
        put_buf(addr, 6);
        del_device_from_page_list(addr);
        /* Addressed disconnect: do not release the selected headset or phone. */
        emitter_reject_source(addr);
    }
    return allowed;
}

static u8 emitter_is_selected_device(u8 *addr)
{
    u8 selected;
    spin_lock(&emitter_owner_lock);
    selected = emitter_owner_selected && emitter_owner_valid &&
               !memcmp(emitter_owner_addr, addr, 6);
    spin_unlock(&emitter_owner_lock);
    return selected;
}
#endif

void dual_conn_page_device();

#if TCFG_USER_EMITTER_ENABLE
static void emitter_pending_fail(void)
{
    u8 addr[6];
    u8 valid;
    spin_lock(&emitter_owner_lock);
    valid = emitter_owner_valid;
    memcpy(addr, emitter_owner_addr, 6);
    spin_unlock(&emitter_owner_lock);
    if (valid) {
        del_device_from_page_list(addr);
        bt_emitter_connect_fail(addr);
    }
}

static void emitter_control_check(void *priv)
{
    emitter_control_timer = 0;
    u8 kick_page = 0;
    u8 busy = 0;
    if (emitter_switch_waiting) {
        if (!check_conn_by_addr(emitter_switch_old_addr)) {
            emitter_switch_waiting = 0;
            kick_page = 1;
        } else if (++emitter_switch_ticks >= EMITTER_CONTROL_MAX_TICKS) {
            /* Never page the new headset while the old ACL is still alive.
             * Drop the request, report failure, and allow an explicit retry. */
            emitter_switch_waiting = 0;
            printf("[EMITTER_OWNER] switch_disconnect_timeout\n");
            emitter_pending_fail();
        } else {
            if (emitter_switch_delay) {
                emitter_switch_delay--;
            }
            if (!emitter_switch_delay) {
                u32 err = bt_emitter_cmd_prepare_for_addr(emitter_switch_old_addr,
                          USER_CTRL_DISCONNECTION_HCI, 6, emitter_switch_old_addr);
                emitter_switch_delay = err == CMD_PREPARE_ERR_CODE_OK ?
                                       EMITTER_CONTROL_OK_DELAY : 1;
            }
            busy = 1;
        }
    }
    if (emitter_page_cancel_waiting &&
        emitter_page_cancel_ticks < EMITTER_CONTROL_MAX_TICKS) {
        if (++emitter_page_cancel_ticks >= EMITTER_CONTROL_MAX_TICKS) {
            /* No exported controller PAGE-idle query exists here, so the
             * cancel is retried for the whole window first.  If it still never
             * completes, release the guard instead of retaining it: the stack
             * may report the cancellation without the peer MAC, and a retained
             * page_connecting would stall the page queue permanently. */
            printf("[EMITTER_OWNER] page_cancel_timeout (guard released)\n");
            emitter_page_cancel_waiting = 0;
            page_connecting = 0;
            memset(page_connect_addr, 0, sizeof(page_connect_addr));
            emitter_pending_fail();
            kick_page = 1;
        } else {
            if (emitter_page_cancel_delay) {
                emitter_page_cancel_delay--;
            }
            if (!emitter_page_cancel_delay) {
                u32 err = bt_cmd_prepare(USER_CTRL_PAGE_CANCEL, 0, NULL);
                emitter_page_cancel_delay = err == CMD_PREPARE_ERR_CODE_OK ?
                                            EMITTER_CONTROL_OK_DELAY : 1;
            }
            busy = 1;
        }
    }
    for (u8 i = 0; i < ARRAY_SIZE(emitter_reject_jobs); i++) {
        struct emitter_reject_job *job = &emitter_reject_jobs[i];
        if (!job->active) {
            continue;
        }
        if (dual_conn_emitter_reconnect_allowed(job->addr) ||
            !check_conn_by_addr(job->addr)) {
            job->active = 0;
            continue;
        }
        if (++job->ticks >= EMITTER_CONTROL_MAX_TICKS) {
            job->active = 0;
            printf("[EMITTER_OWNER] reject_disconnect_timeout\n");
            put_buf(job->addr, 6);
            continue;
        }
        if (job->delay) {
            job->delay--;
        }
        if (!job->delay && !(emitter_switch_waiting &&
                             !memcmp(job->addr, emitter_switch_old_addr, 6))) {
            u32 err = bt_emitter_cmd_prepare_for_addr(job->addr,
                      USER_CTRL_DISCONNECTION_HCI, 6, job->addr);
            job->delay = err == CMD_PREPARE_ERR_CODE_OK ?
                         EMITTER_CONTROL_OK_DELAY : 1;
        }
        busy = 1;
    }
    if (busy && !emitter_control_start()) {
        emitter_switch_waiting = 0;
        emitter_page_cancel_ticks = EMITTER_CONTROL_MAX_TICKS;
        memset(emitter_reject_jobs, 0, sizeof(emitter_reject_jobs));
        emitter_pending_fail();
        kick_page = 0;
    }
    if (kick_page && !page_connecting) {
        dual_conn_page_device();
    }
}

static u8 emitter_control_start(void)
{
    if (!emitter_control_timer) {
        /* Always run retries with HCI/stack handlers, not in the UI task that
         * happened to initiate the switch. */
        emitter_control_timer = sys_timeout_add_2_task(NULL, emitter_control_check,
                                EMITTER_CONTROL_PERIOD_MS, "app_core");
    }
    if (!emitter_control_timer) {
        printf("[EMITTER_OWNER] control_timer_failed\n");
        return 0;
    }
    return 1;
}

static void emitter_control_reset(void)
{
    if (emitter_control_timer) {
        sys_timeout_del(emitter_control_timer);
        emitter_control_timer = 0;
    }
    emitter_switch_waiting = 0;
    emitter_page_cancel_waiting = 0;
    memset(emitter_reject_jobs, 0, sizeof(emitter_reject_jobs));
}

static void emitter_reject_source(u8 *addr)
{
    struct emitter_reject_job *job = NULL;
    /* A newer UI selection may already have made this peer the owner. */
    if (dual_conn_emitter_reconnect_allowed(addr)) {
        return;
    }
    /* Do not let a refused Source keep streaming while ACL teardown retries.
     * This is per-peer; the selected headset and phone remain untouched. */
    bt_emitter_send_media_toggle(addr, 0);
    for (u8 i = 0; i < ARRAY_SIZE(emitter_reject_jobs); i++) {
        if (emitter_reject_jobs[i].active &&
            !memcmp(emitter_reject_jobs[i].addr, addr, 6)) {
            return;
        }
        if (!job && !emitter_reject_jobs[i].active) {
            job = &emitter_reject_jobs[i];
        }
    }
    /* The emitter HCI dispatcher reads the target from the 6-byte command
     * payload, not just the for_addr argument; an empty payload drops every
     * Source/AG ACL.  Keep both address arguments populated. */
    u32 err = bt_emitter_cmd_prepare_for_addr(addr,
              USER_CTRL_DISCONNECTION_HCI, 6, addr);
    if (!job) {
        printf("[EMITTER_OWNER] reject_retry_slots_full err=%u\n", err);
        return;
    }
    memcpy(job->addr, addr, 6);
    job->active = 1;
    job->ticks = 0;
    job->delay = err == CMD_PREPARE_ERR_CODE_OK ? EMITTER_CONTROL_OK_DELAY : 1;
    if (!emitter_control_start()) {
        job->active = 0;
    }
}

static void emitter_start_page_cancel(void)
{
    emitter_page_cancel_waiting = 1;
    emitter_page_cancel_ticks = 0;
    u32 err = bt_cmd_prepare(USER_CTRL_PAGE_CANCEL, 0, NULL);
    emitter_page_cancel_delay = err == CMD_PREPARE_ERR_CODE_OK ?
                                EMITTER_CONTROL_OK_DELAY : 1;
    if (!emitter_control_start()) {
        emitter_page_cancel_ticks = EMITTER_CONTROL_MAX_TICKS;
        emitter_pending_fail();
    }
}
#endif

static bool page_list_empty()
{
    return list_empty(&g_dual_conn.page_head);
}

static void auto_close_page_scan(void *p)
{
    puts("auto_close_page_scan\n");
    g_dual_conn.page_scan_timer = 0;
    g_dual_conn.page_scan_auto_disable = 1;
    lmp_hci_write_scan_enable((0 << 1) | 0);
}

static void write_scan_conn_enable(bool scan_enable, bool conn_enable)
{
    if (g_dual_conn.page_scan_auto_disable) {
        if (!scan_enable && conn_enable) {
            return;
        }
    }

    lmp_hci_write_scan_enable((conn_enable << 1) | scan_enable);

    if ((scan_enable || conn_enable) && page_list_empty()) {
        int connect_device = bt_get_total_connect_dev();
        app_send_message(APP_MSG_BT_IN_PAIRING_MODE, connect_device);
    }

#if TCFG_DUAL_CONN_PAGE_SCAN_TIME
    if (conn_enable && !scan_enable) {
        if (g_dual_conn.page_scan_timer) {
            sys_timer_modify(g_dual_conn.page_scan_timer,
                             TCFG_DUAL_CONN_PAGE_SCAN_TIME * 1000);
        } else {
            g_dual_conn.page_scan_timer = sys_timeout_add(NULL, auto_close_page_scan,
                                          TCFG_DUAL_CONN_PAGE_SCAN_TIME * 1000);
        }
    } else {
        if (g_dual_conn.page_scan_timer) {
            sys_timeout_del(g_dual_conn.page_scan_timer);
            g_dual_conn.page_scan_timer = 0;
        }
    }
#endif
}

static void close_inquiry_scan(void *p)
{
    g_dual_conn.inquiry_scan_disable = 1;
    if (g_dual_conn.device_num_recorded == 1 && bt_get_total_connect_dev() == 1) {
        write_scan_conn_enable(0, 0);
    }
    g_dual_conn.close_inquiry_scan_timer = 0;
}

static int dual_conn_try_open_inquiry_scan()
{
#if TCFG_DUAL_CONN_INQUIRY_SCAN_TIME
    if (g_dual_conn.inquiry_scan_disable) {
        return 0;
    }
    write_scan_conn_enable(1, 1);
#endif
    return 1;
}

static int add_device_2_page_list(u8 *mac_addr, u32 timeout)
{
    struct page_device_info *info;

#if TCFG_USER_EMITTER_ENABLE
    if (!dual_conn_emitter_reconnect_allowed(mac_addr)) {
        printf("[EMITTER_OWNER] drop_reconnect ");
        put_buf(mac_addr, 6);
        return 1;
    }
#endif

    printf("add_device_2_page_list: %d\n", timeout);
    put_buf(mac_addr, 6);

    if (!g_dual_conn.page_head_inited) {
        return 0;
    }

    list_for_each_entry(info, &g_dual_conn.page_head, entry) {
        if (memcmp(info->mac_addr, mac_addr, 6) == 0) {
            if (info->timer) {
                sys_timeout_del(info->timer);
                info->timer = 0;
            }
            info->timeout = jiffies + msecs_to_jiffies(timeout);

            __list_del_entry(&info->entry);
            list_add_tail(&info->entry, &g_dual_conn.page_head);
            return 1;
        }
    }

    info = malloc(sizeof(*info));
    ASSERT(info);
    info->timer = 0;
    info->timeout = jiffies + msecs_to_jiffies(timeout);
    memcpy(info->mac_addr, mac_addr, 6);
    list_add_tail(&info->entry, &g_dual_conn.page_head);
    return 0;
}

static void del_device_from_page_list(u8 *mac_addr)
{
    struct page_device_info *info;

    if (!g_dual_conn.page_head_inited) {
        return;
    }

    list_for_each_entry(info, &g_dual_conn.page_head, entry) {
        if (memcmp(info->mac_addr, mac_addr, 6) == 0) {
            puts("del_device\n");
            put_buf(mac_addr, 6);
            __list_del_entry(&info->entry);
            if (info->timer) {
                sys_timeout_del(info->timer);
            }
            free(info);
            return;
        }
    }

}

void clr_device_in_page_list()
{
    struct page_device_info *info, *n;

    if (!g_dual_conn.page_head_inited) {
        return;
    }

    list_for_each_entry_safe(info, n, &g_dual_conn.page_head, entry) {
        __list_del_entry(&info->entry);
        if (info->timer) {
            sys_timeout_del(info->timer);
        }
        free(info);
    }
}

#if TCFG_USER_EMITTER_ENABLE
static void emitter_replace_pending_target(u8 *addr)
{
    struct page_device_info *info;
    u8 keep_addr[MAX_PAGE_DEVICE_NUM][6];
    u32 keep_timeout[MAX_PAGE_DEVICE_NUM];
    u8 keep_count = 0;
    if (!g_dual_conn.page_head_inited) {
        return;
    }
    list_for_each_entry(info, &g_dual_conn.page_head, entry) {
        u8 is_source = 0;
        if (!memcmp(info->mac_addr, addr, 6)) {
            continue;
        }
        spin_lock(&emitter_owner_lock);
        for (u8 i = 0; i < emitter_source_cache_count; i++) {
            if (!memcmp(emitter_source_cache[i], info->mac_addr, 6)) {
                is_source = 1;
                break;
            }
        }
        spin_unlock(&emitter_owner_lock);
        /* Only discard known headset targets.  A queued phone reconnect (or
         * unclassified peer) keeps its original retry deadline. */
        if (!is_source && keep_count < MAX_PAGE_DEVICE_NUM) {
            memcpy(keep_addr[keep_count], info->mac_addr, 6);
            keep_timeout[keep_count++] = info->timeout;
        }
    }
    clr_device_in_page_list();
    add_device_2_page_list(addr, 0);
    for (u8 i = 0; i < keep_count; i++) {
        add_device_2_page_list(keep_addr[i], 0);
        list_for_each_entry(info, &g_dual_conn.page_head, entry) {
            if (!memcmp(info->mac_addr, keep_addr[i], 6)) {
                info->timeout = keep_timeout[i];
                break;
            }
        }
    }
}
#endif

static u8 *get_device_addr_in_page_list()
{
    struct page_device_info *info, *n;
    list_for_each_entry_safe(info, n, &g_dual_conn.page_head, entry) {
        return info->mac_addr;
    }
    return NULL;
}

static void dual_conn_state_handler()
{
    int connect_device      = bt_get_total_connect_dev();
    int have_page_device    = page_list_empty() ? false : true;
    printf("page_state: %d, %d\n", connect_device, have_page_device);
    if (g_dual_conn.timer) {
        sys_timeout_del(g_dual_conn.timer);
        g_dual_conn.timer = 0;
    }
    if (connect_device == 0) {
#if TCFG_EDR_SCAN_CONN_CTRL
        u8 bredr_state = is_bredr_close();
        printf("%s is_bredr_close:%d", __func__, is_bredr_close());
        if (is_bredr_close() == 0) {
            write_scan_conn_enable(0, 1);
        }
#else
        write_scan_conn_enable(1, 1);
#endif
    } else if (connect_device == 1) {
#if TCFG_BT_DUAL_CONN_ENABLE
        if (g_dual_conn.device_num_recorded > 1) {
            write_scan_conn_enable(0, 1);
        }
#endif
#if TCFG_USER_EMITTER_ENABLE
        if (bt_emitter_get_curr_channel_state()) {
            write_scan_conn_enable(0, 1);
        }
#endif
    }
}

static void dual_conn_page_device_timeout(void *p)
{
    struct page_device_info *info;
#if TCFG_USER_EMITTER_ENABLE
    u8 emitter_timeout = emitter_is_selected_device(page_connect_addr) ||
                         emitter_page_cancel_waiting;
#endif

    if (!g_dual_conn.page_head_inited) {
        return;
    }

    /* 参数有效性检查 */
    list_for_each_entry(info, &g_dual_conn.page_head, entry) {
        if (info == p) {
            printf("page_device_timeout: %lu, %d\n", jiffies, info->timeout);
            if (page_connecting && !memcmp(page_connect_addr, info->mac_addr, 6)) {
#if TCFG_USER_EMITTER_ENABLE
                if (!emitter_timeout) {
#endif
                    page_connecting = 0;
                    memset(page_connect_addr, 0, sizeof(page_connect_addr));
#if TCFG_USER_EMITTER_ENABLE
                }
#endif
            }
            info->timer = 0;
            list_del(&info->entry);
            if (time_after(jiffies, info->timeout)) {
                del_device_from_page_list(info->mac_addr);
                free(info);
            } else {
                list_add_tail(&info->entry, &g_dual_conn.page_head);
            }
#if TCFG_USER_EMITTER_ENABLE
            if (emitter_timeout) {
                emitter_start_page_cancel();
                return;
            }
#endif
            bt_cmd_prepare(USER_CTRL_PAGE_CANCEL, 0, NULL);
            if (!page_list_empty()) {
                if (g_dual_conn.timer) {
                    sys_timeout_del(g_dual_conn.timer);
                    g_dual_conn.timer = 0;
                }
                g_dual_conn.timer = sys_timeout_add(NULL, page_next_device, 2000);
#if TCFG_EDR_SCAN_CONN_CTRL
                bt_discovery_and_connectable_using_loca_mac_addr(0, 1);
#else
                //增加2s可发现可连接
                bt_discovery_and_connectable_using_loca_mac_addr(1, 1);
#endif
                return;
            }
            page_mode_active = 0;
            page_connecting = 0;
            memset(page_connect_addr, 0, sizeof(page_connect_addr));
            dual_conn_state_handler();
            break;
        }
    }
}

void dual_conn_page_device()
{
    struct page_device_info *info, *n;

#if TCFG_USER_EMITTER_ENABLE
    if (emitter_switch_waiting) {
        return;
    }
#endif

    if (!g_dual_conn.page_head_inited) {
        return;
    }

    list_for_each_entry_safe(info, n, &g_dual_conn.page_head, entry) {
#if TCFG_USER_EMITTER_ENABLE
        if (!dual_conn_emitter_reconnect_allowed(info->mac_addr)) {
            del_device_from_page_list(info->mac_addr);
            continue;
        }
#endif
        if (info->timer) {
            return;
        }
        printf("start_page_device: %lu, %d\n", jiffies, info->timeout);
        put_buf(info->mac_addr, 6);
        if (page_connecting) {
            return;
        }
#if TCFG_USER_EMITTER_ENABLE
        if (emitter_is_selected_device(info->mac_addr) &&
            emitter_release_previous_source(info->mac_addr)) {
            return;
        }
#endif
        info->timer = sys_timeout_add(info, dual_conn_page_device_timeout,
                                      TCFG_BT_PAGE_TIMEOUT * 1000);
#if TCFG_USER_EMITTER_ENABLE
        if (!info->timer && emitter_is_selected_device(info->mac_addr)) {
            emitter_pending_fail();
            return;
        }
#endif
#if TCFG_VSTREAM_TRANSFER
        u32 err = bt_cmd_prepare(USER_CTRL_START_CONNEC_SPP_VIA_ADDR, 6, info->mac_addr);
#else
        u32 err = bt_cmd_prepare(USER_CTRL_START_CONNEC_VIA_ADDR, 6, info->mac_addr);
#endif
#if TCFG_USER_EMITTER_ENABLE
        if (err != CMD_PREPARE_ERR_CODE_OK &&
            emitter_is_selected_device(info->mac_addr)) {
            u8 addr[6];
            memcpy(addr, info->mac_addr, 6);
            del_device_from_page_list(addr);
            bt_emitter_connect_fail(addr);
            printf("[EMITTER_OWNER] page_start_failed=%u\n", err);
            return;
        }
#endif

        page_mode_active = 1;
        page_connecting = 1;
        memcpy(page_connect_addr, info->mac_addr, sizeof(page_connect_addr));
        return;
    }

    dual_conn_state_handler();
}


static void dual_conn_page_devices_init()
{
    u8 mac_addr[6];

    INIT_LIST_HEAD(&g_dual_conn.page_head);
    g_dual_conn.page_head_inited = 1;
    page_connecting = 0;
    memset(page_connect_addr, 0, sizeof(page_connect_addr));
    g_dual_conn.page_scan_auto_disable = 0;

#if TCFG_USER_EMITTER_ENABLE
    spin_lock(&emitter_owner_lock);
    emitter_owner_selected = 0;
    emitter_owner_valid = 0;
    emitter_source_cache_count = 0;
    emitter_source_cache_next = 0;
    spin_unlock(&emitter_owner_lock);
    emitter_control_reset();
#endif

    int num = btstack_get_num_of_remote_device_recorded();
    /* One Source owner is NOT one total ACL: preserve phone + headset and
     * the original receiver-side power-on reconnect capacity. */
    int max_page_devices = MAX_PAGE_DEVICE_NUM;
    for (int i = num - 1; i >= 0 && i + max_page_devices >= num ; i--) {
        btstack_get_remote_addr(mac_addr, i);
        add_device_2_page_list(mac_addr, TCFG_BT_POWERON_PAGE_TIME * 1000);
    }
    g_dual_conn.device_num_recorded = (num > max_page_devices) ? max_page_devices : num;
    if (g_dual_conn.device_num_recorded == 1) {
        memcpy(g_dual_conn.remote_addr[2], mac_addr, 6);
    }

#if TCFG_DUAL_CONN_INQUIRY_SCAN_TIME
    g_dual_conn.inquiry_scan_disable = 0;
    g_dual_conn.close_inquiry_scan_timer = sys_timeout_add(NULL, close_inquiry_scan, TCFG_DUAL_CONN_INQUIRY_SCAN_TIME * 1000);
#else
    g_dual_conn.inquiry_scan_disable = 1;
#endif

#if (TCFG_LP_NFC_TAG_ENABLE && TCFG_LP_NFC_TAG_TYPE == JL_BT_TAG)
    static u8 nfc_wakeup_disable_page = 1;
    if ((is_reset_source(MSYS_P2M_RST)) && (is_wakeup_source(PWR_WK_REASON_LPNFC)) && nfc_wakeup_disable_page) {
        nfc_wakeup_disable_page = 0;
        write_scan_conn_enable(1, 1);
    } else {            //非nfc唤醒
        dual_conn_page_device();
    }
#else
    dual_conn_page_device();
#endif
}

static void page_next_device(void *p)
{
    g_dual_conn.timer = 0;
    dual_conn_page_device();
}

#if TCFG_USER_EMITTER_ENABLE
static u8 emitter_release_previous_source(u8 *addr)
{
    u8 active_addr[6];
    u8 *source_addr = bt_emitter_get_active_source(active_addr) ?
                      active_addr : get_cur_connect_emitter_mac_addr();
    if (emitter_switch_waiting) {
        return 1;
    }
    if (!source_addr || !check_conn_by_addr(source_addr) ||
        !memcmp(source_addr, addr, 6)) {
        return 0;
    }
    memcpy(emitter_switch_old_addr, source_addr, 6);
    emitter_switch_waiting = 1;
    emitter_switch_ticks = 0;
    u32 err = bt_emitter_cmd_prepare_for_addr(emitter_switch_old_addr,
              USER_CTRL_DISCONNECTION_HCI, 6, emitter_switch_old_addr);
    emitter_switch_delay = err == CMD_PREPARE_ERR_CODE_OK ? EMITTER_CONTROL_OK_DELAY : 1;
    if (!emitter_control_start()) {
        emitter_switch_waiting = 0;
        emitter_pending_fail();
    }
    return 1;
}
#endif

void dual_conn_user_bt_connect(u8 *addr)
{
    if (!addr) {
        return;
    }
#if TCFG_USER_EMITTER_ENABLE
    if (!dual_conn_emitter_reconnect_allowed(addr)) {
        return;
    }
    if (emitter_is_selected_device(addr)) {
        for (u8 i = 0; i < ARRAY_SIZE(emitter_reject_jobs); i++) {
            if (emitter_reject_jobs[i].active &&
                !memcmp(emitter_reject_jobs[i].addr, addr, 6)) {
                /* A queued reject command cannot be withdrawn.  Finish that
                 * detach and reconnect A, instead of assuming A will stay up. */
                emitter_reject_jobs[i].active = 0;
                if (!emitter_switch_waiting) {
                    memcpy(emitter_switch_old_addr, addr, 6);
                    emitter_switch_waiting = 1;
                    emitter_switch_ticks = 0;
                    emitter_switch_delay = 1;
                }
                break;
            }
        }
    }
    if (emitter_is_selected_device(addr) && emitter_switch_waiting) {
        /* A -> B -> A: A can still be connected while its disconnect command
         * is pending.  Queue the LAST selection before the connected check. */
        emitter_replace_pending_target(addr);
        if (!emitter_control_start()) {
            emitter_switch_waiting = 0;
            emitter_pending_fail();
        }
        return;
    }
    if (emitter_is_selected_device(addr) && page_connecting &&
        emitter_page_cancel_waiting && !memcmp(page_connect_addr, addr, 6)) {
        /* Also preserve A when the previous operation was cancellation of
         * A's half-open PAGE rather than teardown of an established source. */
        emitter_replace_pending_target(addr);
        if (emitter_page_cancel_ticks >= EMITTER_CONTROL_MAX_TICKS) {
            emitter_start_page_cancel();
        }
        return;
    }
#endif
    if (check_conn_by_addr(addr)) {
        return;
    }
    if (page_connecting) {
#if TCFG_USER_EMITTER_ENABLE
        if (emitter_is_selected_device(addr) &&
            memcmp(page_connect_addr, addr, sizeof(page_connect_addr))) {
            /* Keep the PAGE guard until its cancellation completion.  Queue
             * the new selection instead of losing this UI request. */
            emitter_replace_pending_target(addr);
            emitter_start_page_cancel();
            emitter_release_previous_source(addr);
            return;
        }
        if (is_bredr_close() &&
            !memcmp(page_connect_addr, addr, sizeof(page_connect_addr))) {
            /* The power-on reconnect queue can mark PAGE active while BR/EDR
             * is still closed.  Let an explicit UI connect take ownership of
             * the same target instead of waiting for the stale PAGE timeout. */
            del_device_from_page_list(addr);
            if (g_dual_conn.timer) {
                sys_timeout_del(g_dual_conn.timer);
                g_dual_conn.timer = 0;
            }
            page_mode_active = 1;
            page_connecting = 1;
            emitter_page_cancel_waiting = 0;
            memcpy(page_connect_addr, addr, sizeof(page_connect_addr));
            bredr_conn_dev(addr);
        }
        if (emitter_page_cancel_waiting &&
            emitter_page_cancel_ticks >= EMITTER_CONTROL_MAX_TICKS) {
            /* Explicit retry restarts cancellation, not a second PAGE. */
            emitter_start_page_cancel();
        }
#endif
        /* A manual selection must not overlap the automatic page request.
         * The failed request will either complete its profile or be retried
         * from the HCI disconnect path below. */
        return;
    }
#if TCFG_USER_EMITTER_ENABLE
    if (is_bredr_close()) {
        /* bredr_conn_dev() sends USER_CTRL_START_CONNEC_VIA_ADDR directly, so
         * record the request here before opening BR/EDR.  Keep the guard until
         * BT_STATUS_*_CONNECTED: HCI success alone only means that ACL is up. */
        page_mode_active = 1;
        page_connecting = 1;
        memcpy(page_connect_addr, addr, sizeof(page_connect_addr));
        bredr_conn_dev(addr);
        return;
    }
#endif
#if TCFG_USER_EMITTER_ENABLE
    if (emitter_is_selected_device(addr)) {
        /* Prioritize the selected headset without deleting phone retries. */
        emitter_replace_pending_target(addr);
    } else
#endif
        add_device_2_page_list(addr, 0);
    if (g_dual_conn.timer) {
        sys_timeout_del(g_dual_conn.timer);
        g_dual_conn.timer = 0;
    }
#if TCFG_USER_EMITTER_ENABLE
    if (emitter_is_selected_device(addr) && emitter_release_previous_source(addr)) {
        /* Switching source devices is serialized: queue the target, release
         * the current A2DP link, then page the queued target on disconnect. */
        return;
    }
#endif
    dual_conn_page_device();
}

static void dual_conn_bt_connect_timeout(struct bt_event *bt)
{
#if TCFG_USER_EMITTER_ENABLE
    if (!dual_conn_emitter_reconnect_allowed(bt->args)) {
        printf("[EMITTER_OWNER] skip_timeout_retry ");
        put_buf(bt->args, 6);
        del_device_from_page_list(bt->args);
        return;
    }
#endif
    add_device_2_page_list(bt->args, TCFG_BT_TIMEOUT_PAGE_TIME * 1000);

    if (g_dual_conn.timer) {
        sys_timeout_del(g_dual_conn.timer);
        g_dual_conn.timer = 0;
    }
    dual_conn_page_device();
}

static int dual_conn_btstack_event_handler(int *_event)
{
    struct bt_event *event = (struct bt_event *)_event;

#if TCFG_USER_EMITTER_ENABLE
    if ((event->event == BT_STATUS_FIRST_CONNECTED ||
         event->event == BT_STATUS_SECOND_CONNECTED) &&
        (get_role_type_by_addr(event->args) == ROLE_EMITTER ||
         (bt_get_curr_channel_state_for_addr(event->args) & (A2DP_SRC_CH | HFP_AG_CH)))) {
        if (!dual_conn_emitter_accept_source(event->args)) {
            return 0;
        }
    }
#endif

    switch (event->event) {
    case BT_STATUS_INIT_OK:
        puts("dual_conn BT_STATUS_INIT_OK");
        dual_conn_page_devices_init();
#if (TCFG_BT_BACKGROUND_ENABLE)
        bt_background_switch_mode_after_initializes();
#endif
        return 0;
    case BT_STATUS_FIRST_CONNECTED:
        puts("dual_conn BT_STATUS_FIRST_CONNECTED");
        if (page_connecting && !memcmp(page_connect_addr, event->args, 6)) {
            page_connecting = 0;
#if TCFG_USER_EMITTER_ENABLE
            emitter_page_cancel_waiting = 0;
#endif
            memset(page_connect_addr, 0, sizeof(page_connect_addr));
        }
        if (g_dual_conn.timer) {
            sys_timeout_del(g_dual_conn.timer);
            g_dual_conn.timer = 0;
        }
        del_device_from_page_list(event->args);
        memcpy(g_dual_conn.remote_addr[0], event->args, 6);
        if (!check_conn_by_addr(g_dual_conn.remote_addr[0])) {
            printf("no conn!");
            break;
        }

        g_dual_conn.remote_type[0] = get_role_type_by_addr(g_dual_conn.remote_addr[0]);
        if (!page_list_empty()) {
            g_dual_conn.timer = sys_timeout_add(NULL, page_next_device, 500);
            return 0;
        }

        page_mode_active = 0;
        if (g_dual_conn.device_num_recorded == 0) {
            g_dual_conn.device_num_recorded++;
            memcpy(g_dual_conn.remote_addr[2], event->args, 6);
            break;
        }
        if (g_dual_conn.device_num_recorded == 1) {
            if (memcmp(event->args, g_dual_conn.remote_addr[2], 6) == 0) {
                break;
            }
            g_dual_conn.device_num_recorded++;
        }
#if TCFG_BT_DUAL_CONN_ENABLE
        write_scan_conn_enable(0, 1);
#else
#if !TCFG_USER_BLE_CTRL_BREDR_EN && TCFG_USER_EMITTER_ENABLE
        if (get_role_type_by_addr(g_dual_conn.remote_addr[0]) == ROLE_EMITTER) {
            write_scan_conn_enable(1, 1);
        } else {
            write_scan_conn_enable(0, 1);
        }
#else
        write_scan_conn_enable(0, 0);
#endif
#endif
        break;
    case BT_STATUS_SECOND_CONNECTED:
        puts("dual_conn BT_STATUS_SECOND_CONNECTED");
        if (page_connecting && !memcmp(page_connect_addr, event->args, 6)) {
            page_connecting = 0;
#if TCFG_USER_EMITTER_ENABLE
            emitter_page_cancel_waiting = 0;
#endif
            memset(page_connect_addr, 0, sizeof(page_connect_addr));
        }
        if (g_dual_conn.device_num_recorded == 1) {
            g_dual_conn.device_num_recorded++;
        }
        if (g_dual_conn.timer) {
            sys_timeout_del(g_dual_conn.timer);
            g_dual_conn.timer = 0;
        }
#if TCFG_USER_EMITTER_ENABLE
        /* A phone's SECOND_CONNECTED must not erase the queued headset. */
        del_device_from_page_list(event->args);
        if (!page_list_empty()) {
            g_dual_conn.timer = sys_timeout_add(NULL, page_next_device, 500);
        }
#else
        clr_device_in_page_list();
#endif
        memcpy(g_dual_conn.remote_addr[1], event->args, 6);
        if (!check_conn_by_addr(g_dual_conn.remote_addr[1])) {
            printf("no conn!");
            break;
        }
        g_dual_conn.remote_type[1] = get_role_type_by_addr(g_dual_conn.remote_addr[1]);
        break;
    }

    return 0;
}

APP_MSG_HANDLER(dual_conn_stack_msg_entry) = {
    .owner      = 0xff,
    .from       = MSG_FROM_BT_STACK,
    .handler    = dual_conn_btstack_event_handler,
};


static int dual_conn_hci_event_handler(int *_event)
{
    struct bt_event *event = (struct bt_event *)_event;

    log_info("-----------bt_hci_event_handler reason %x %x", event->event, event->value);

    if (app_var.goto_poweroff_flag) {
        return 0;
    }
    int is_remote_test = bt_get_remote_test_flag();
    u8 page_req_failed = 0;
#if TCFG_USER_EMITTER_ENABLE
    u8 source_switch_complete = 0;
#endif

    switch (event->event) {
    case HCI_EVENT_VENDOR_NO_RECONN_ADDR:
        break;
    case HCI_EVENT_DISCONNECTION_COMPLETE :
#if TCFG_USER_EMITTER_ENABLE
        for (u8 i = 0; i < ARRAY_SIZE(emitter_reject_jobs); i++) {
            if (!memcmp(emitter_reject_jobs[i].addr, event->args, 6)) {
                emitter_reject_jobs[i].active = 0;
            }
        }
        if (emitter_switch_waiting &&
            !memcmp(emitter_switch_old_addr, event->args, 6)) {
            emitter_switch_waiting = 0;
            source_switch_complete = 1;
        }
#endif
        if (page_connecting && !memcmp(page_connect_addr, event->args, 6)) {
            page_req_failed = 1;
            page_connecting = 0;
#if TCFG_USER_EMITTER_ENABLE
            emitter_page_cancel_waiting = 0;
#endif
            memset(page_connect_addr, 0, sizeof(page_connect_addr));
        }
        if (event->value == ERROR_CODE_CONNECTION_TIMEOUT) {
            printf("dual_conn ERROR_CODE_CONNECTION_TIMEOUT");
            put_buf(event->args, 7);
            if (is_remote_test == 0) {
                dual_conn_bt_connect_timeout(event);
            }
        } else if (page_req_failed && is_remote_test == 0 &&
                   event->value != ERROR_CODE_CONNECTION_TERMINATED_BY_LOCAL_HOST) {
            /* HCI success may precede profile setup.  If that half-open link
             * is then released, put the target back in the normal page queue
             * so a second UI click is not required. */
            dual_conn_bt_connect_timeout(event);
        }
        break;
    case HCI_EVENT_CONNECTION_COMPLETE:
        if (event->value != ERROR_CODE_SUCCESS && page_connecting &&
            !memcmp(page_connect_addr, event->args, 6)) {
            page_req_failed = 1;
            page_connecting = 0;
#if TCFG_USER_EMITTER_ENABLE
            emitter_page_cancel_waiting = 0;
#endif
            memset(page_connect_addr, 0, sizeof(page_connect_addr));
        }
        switch (event->value) {
        case ERROR_CODE_SUCCESS :
#if TCFG_USER_EMITTER_ENABLE
            if (!dual_conn_emitter_reconnect_allowed(event->args)) {
                /* A remembered, non-selected headset can be rejected already
                 * at ACL completion.  Unknown peers are classified later by
                 * source/AG role, so incoming phone connections remain valid. */
                printf("[EMITTER_OWNER] reject_incoming_acl ");
                put_buf(event->args, 6);
                emitter_reject_source(event->args);
            }
#endif
            if (g_dual_conn.timer) {
                sys_timeout_del(g_dual_conn.timer);
                g_dual_conn.timer = 0;
            }
            del_device_from_page_list(event->args);

#if TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_INTERCOM
            //开启可发现可连接时间点和连接成功时间点，间隔太短。
            //底层自动关闭可发现可连接错过了，这里连接成功手动关闭。
            extern u8 *kwt_get_connect_addr(void);
            if (memcmp(event->args, kwt_get_connect_addr(), 6) == 0) {
                write_scan_conn_enable(0, 0);
            }
#endif
            return 0;
        case ERROR_CODE_CONNECTION_REJECTED_DUE_TO_UNACCEPTABLE_BD_ADDR:
        case ERROR_CODE_CONNECTION_ACCEPT_TIMEOUT_EXCEEDED:
        case ERROR_CODE_CONNECTION_REJECTED_DUE_TO_LIMITED_RESOURCES:
            if (!list_empty(&g_dual_conn.page_head)) {
                struct page_device_info *info;
                info = list_first_entry(&g_dual_conn.page_head,
                                        struct page_device_info, entry);
                list_del(&info->entry);
                list_add_tail(&info->entry, &g_dual_conn.page_head);
            }
            if (page_req_failed && is_remote_test == 0) {
                dual_conn_bt_connect_timeout(event);
            }
            break;
        case ERROR_CODE_PIN_OR_KEY_MISSING:
        case ERROR_CODE_SYNCHRONOUS_CONNECTION_LIMIT_TO_A_DEVICE_EXCEEDED :
        case ERROR_CODE_REMOTE_USER_TERMINATED_CONNECTION:
        case ERROR_CODE_CONNECTION_TERMINATED_BY_LOCAL_HOST :
        case ERROR_CODE_AUTHENTICATION_FAILURE :
        case CUSTOM_BB_AUTO_CANCEL_PAGE:
        case BB_CANCEL_PAGE:
            break;
        case ERROR_CODE_PAGE_TIMEOUT:
            if (page_req_failed && is_remote_test == 0) {
                dual_conn_bt_connect_timeout(event);
            }
            break;
        case ERROR_CODE_CONNECTION_TIMEOUT:
            printf("dual_conn ERROR_CODE_CONNECTION_TIMEOUT 2");
            put_buf(event->args, 7);
            dual_conn_bt_connect_timeout(event);
            break;
        case ERROR_CODE_ACL_CONNECTION_ALREADY_EXISTS  :
            if (is_remote_test == 0) {
                add_device_2_page_list(event->args, TCFG_BT_TIMEOUT_PAGE_TIME * 1000);
                if (g_dual_conn.timer) {
                    sys_timeout_del(g_dual_conn.timer);
                    g_dual_conn.timer = 0;
                }
                dual_conn_page_device();
            }
            break;
        default:
            return 0;
        }
        break;
    default:
        return 0;
    }
    if (
#if TCFG_USER_EMITTER_ENABLE
        (source_switch_complete || page_req_failed ||
         (event->event == HCI_EVENT_DISCONNECTION_COMPLETE && bt_get_total_connect_dev() == 0)) &&
#else
        event->event == HCI_EVENT_DISCONNECTION_COMPLETE && bt_get_total_connect_dev() == 0 &&
#endif
        !page_list_empty() &&
        !page_connecting) {
        /* A queued emitter target is allowed to start only after the old
         * source ACL is gone.  This serializes source switching and prevents
         * both earbuds from receiving the same TX stream. */
        dual_conn_page_device();
    }
    g_dual_conn.page_scan_auto_disable = 0;
    for (int i = 0; i < 2; i++) {
        if (memcmp(event->args, g_dual_conn.remote_addr[i], 6) == 0) {
            memset(g_dual_conn.remote_addr[i], 0xff, 6);
            g_dual_conn.remote_type[i] = 0;
        }
    }

    dual_conn_state_handler();

    return 0;
}
APP_MSG_HANDLER(dual_conn_hci_msg_entry) = {
    .owner      = 0xff,
    .from       = MSG_FROM_BT_HCI,
    .handler    = dual_conn_hci_event_handler,
};

static void page_device_msg_handler()
{
    u8 mac_addr[6];
    struct page_device_info *info;
    int device_num = bt_get_total_connect_dev();

    if (!g_dual_conn.page_head_inited) {
        return;
    }

    list_for_each_entry(info, &g_dual_conn.page_head, entry) {
        device_num++;
    }
    int max_device_num = MAX_PAGE_DEVICE_NUM;
    if (device_num >= max_device_num) {
        return;
    }

    int num = btstack_get_num_of_remote_device_recorded();
    for (int i = num - 1; i >= 0; i--) {
        btstack_get_remote_addr(mac_addr, i);
        if (memcmp(mac_addr, g_dual_conn.remote_addr[0], 6) == 0) {
            continue;
        }
        if (memcmp(mac_addr, g_dual_conn.remote_addr[1], 6) == 0) {
            continue;
        }
        int ret = add_device_2_page_list(mac_addr, TCFG_BT_POWERON_PAGE_TIME * 1000);
        if (ret == 0) {
            if (++device_num >= max_device_num) {
                break;
            }
        }
    }
    if (g_dual_conn.timer) {
        sys_timeout_del(g_dual_conn.timer);
        g_dual_conn.timer = 0;
    }
    write_scan_conn_enable(0, 0);
    dual_conn_page_device();
}



static int dual_conn_app_event_handler(int *msg)
{
    switch (msg[0]) {
    case APP_MSG_BT_PAGE_DEVICE:
        page_device_msg_handler();
        break;
    }

    return 0;
}

APP_MSG_HANDLER(dual_conn_app_msg_entry) = {
    .owner      = 0xff,
    .from       = MSG_FROM_APP,
    .handler    = dual_conn_app_event_handler,
};


void dual_conn_close()
{
#if TCFG_USER_EMITTER_ENABLE
    emitter_control_reset();
    memset(emitter_switch_old_addr, 0, sizeof(emitter_switch_old_addr));
#endif
    page_connecting = 0;
    memset(page_connect_addr, 0, sizeof(page_connect_addr));
    if (g_dual_conn.timer) {
        sys_timeout_del(g_dual_conn.timer);
        g_dual_conn.timer = 0;
    }
#if TCFG_DUAL_CONN_INQUIRY_SCAN_TIME
    if (g_dual_conn.close_inquiry_scan_timer) {
        sys_timeout_del(g_dual_conn.close_inquiry_scan_timer);
        g_dual_conn.close_inquiry_scan_timer = 0;
    }
#endif
    clr_device_in_page_list();
    write_scan_conn_enable(0, 0);
    bt_cmd_prepare(USER_CTRL_PAGE_CANCEL, 0, NULL);
}

bool check_page_mode_active(void)
{
    return (page_mode_active) ? TRUE : FALSE;
}
#endif
#endif /* #if TCFG_APP_BT_EN */
