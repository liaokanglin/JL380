/**
 * @brief   Kids Walkie-Talkie Video/Audio Transmission Module.
 */

#include "system/includes.h"
#include "app_config.h"
#include "app_msg.h"
#include "bt.h"
#include "btstack/avctp_user.h"
#include "clock_manager/clock_manager.h"
#include "spp_transfer.h"
#include "kid_wt_app.h"
#include "btctrler/btcontroller_modules.h"
#include "vstream_common.h"
#include "generic/list.h"
#include "system/spinlock.h"
#include "ui/ui_api.h"
#include "transfer_stubs.h"
#include "kid_wt_video_common.h"
#include "vstream_cmd.h"
#include "intercom_voice_recoder.h"   /* 对讲变声档位循环(AD0 短按) */
#include "intercom_rx_player.h"       /* 对讲下行音量按档位下发 */


/* KWT 配对记录存储键 CFG_KWT_REMOTE_ADDR_INFO / CFG_KWT_MASTER_ROLE_INFO 定义在
 * user_cfg_id.h(经 app_config.h 引入)。注意不能用 SDK 保留的 105/106 —— 那是
 * VM_OLD_RTC_TIME/VM_OLD_REAL_TIME, RTC 驱动每次软关机都会用 48 字节 RTC 上下文覆写
 * VM 105, 会冲掉配对记录导致开机误判为"未配对"。 */

/* BR33 平台：clock_add_set / clock_remove_set 适配 clock_manager。
 * 频率使用 clk_get_max_frequency() 动态获取，不硬编码避免不同芯片主频差异导致的问题。 */
#define VIDEO_TRANSFER_CLK          "video_transfer"
#define clock_add_set(name)         clock_lock(name, clk_get_max_frequency())
#define clock_remove_set(name)      clock_unlock(name)
#define LOG_TAG             "[KWT_APP]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"
#include "kid_mem_dbg.h"

#if TCFG_VSTREAM_TRANSFER

#if (TCFG_USER_EMITTER_ENABLE != 1) || (TCFG_APP_BT_EN != 1)
#error "TCFG_USER_EMITTER_ENABLE TCFG_APP_BT_EN must be 1"
#endif

#define KWT_SPP_CONNECT_BY_NAME			0	//搜到蓝牙名即连接
#define KWT_SPP_CONNECT_BY_ADDR			1	//主动选择远端地址连接
#define TCFG_KWT_SPP_CONNECT_SEL 		KWT_SPP_CONNECT_BY_ADDR

extern u16 bt_get_curr_channel_state();
static u8 scan_flag;    //判断哪方发起扫描
static u8 kwt_scan_started;	//搜索是否已真正发起(供 UI 轮询, 见 kwt_is_scanning)
static u8 kwt_master_flag;		//主动发起方
static u8 kwt_pending_conn;	//用户已点"连接": 等待 INQUIRY_COMPLETE 后由 kwt_conn_handler 发起连接
static u8 kwt_inquiry_active;	//当前是否有查询(inquiry)在进行
static u16 kwt_reconn_tid;		//断线重连定时器 id
static u8 kwt_outbound_pending;	//本端已发起 outbound page, 等待 SPP connect 确认方向
/* SPP 收包生产者是否已注册: 接收端 open 失败时必须整体中止 init, 此时 deinit
 * 也不能去拆一个从未初始化过的 spp_hdl (spp_transfer.c 的 spp_protocol_deinit
 * 要求 hdl 有效). */
static u8 kwt_spp_producer_registered;
#define KWT_RECONN_INTERVAL_MS   3000    /* 回连重试间隔: 每 3s 重发一次 page, 直到连上 */
#define BT_SCAN_FILTER_RSSI_ENABLE		0
#define BT_SCAN_FILTER_RSSI_VAL			-50 //0~-128，数值越小，搜索范围越窄

static u8 connect_addr[6];
static u8 bd_name_filt[5][64] = {
    KID_WT_NAME
};
struct remote_dev_info {
    struct list_head list;
    u8 addr[6];
};
struct remote_dev_head {
    struct list_head list;
    spinlock_t lock;
    int dev_num;
    int init;
};
static struct remote_dev_head dev_list_head = {0};
u8 kwt_master_flag_set(u8 flag)
{
    u32 rets;//, reti;
    __asm__ volatile("%0 = rets":"=r"(rets));
    log_info("%s %x %d\n", __func__, rets, flag);
    kwt_master_flag = flag;
    if (flag == 0) {
        kwt_outbound_pending = 0;   /* 清除主叫标志时, 一并清除待定的 outbound 标记 */
    }
    return kwt_master_flag;
}


/* ============================================================================
 * KWT 配对/连接状态机 (POWER_ON → UNPAIRED → PAIRING → PAIRED → CONNECTED)
 *
 * 状态由本模块(app_core 上下文)独占维护; 每次变化经 walkie_talkie_state_show()
 * 通知 UI 显示文案(弱符号桩在 transfer_stubs.c, 强实现在 kid_intercom UI 模块)。
 * 转换点全部挂在既有回调上, 不新增任务:
 *   POWER_ON → UNPAIRED/PAIRED : kwt_transfer_protocol_init (有无配对记录)
 *   UNPAIRED → PAIRING         : kid_uart_tx_data / ble_start_device_search
 *   PAIRING  → PAIRED          : 配对成功(存 is_master=1 + 配对地址)
 *   PAIRING  → UNPAIRED        : 配对失败/超时
 *   PAIRED   → PAIRED          : 显示"连接中", is_master 每 3s 重连
 *   PAIRED   → CONNECTED       : SPP 连接建立 (kwt_stream_start)
 *   CONNECTED→ PAIRED          : 链路断开 (kwt_stream_stop), 拆视频
 * ============================================================================ */
static volatile kwt_state_t kwt_cur_state = KWT_ST_POWER_ON;

kwt_state_t kwt_state_get(void)
{
    return kwt_cur_state;
}

void kwt_state_set(kwt_state_t s)
{
    kwt_state_t old = kwt_cur_state;
    if (old == s) {
        return;
    }
    kwt_cur_state = s;
    log_info("%s: %d -> %d\n", __func__, old, s);
    /* 通知 UI 显示对应文案(弱符号: 未链接 UI 模块时为空实现) */
    walkie_talkie_state_show((int)s, (int)old);
}

/* ============================================================================
 * 状态机事件 IPC (任意线程 -> app_core)
 *
 * UI(LVGL 线程) / 产线串口配对任务(kid_page 任务) 不直接调用本模块的 app 层接口
 * (会与 app_core 并发读写 kwt_master_flag / connect_addr / kwt_cur_state 等共享状态),
 * 而是 post 事件到 app_core 执行 —— 与 kwt_video_session_start_req 同一 Q_CALLBACK
 * IPC 模式。反方向(app_core -> UI)走 walkie_talkie_state_show() -> lvgl_rpc_post_func。
 *
 * 注: kwt_evt_peer 为跨线程交接缓冲, 调用线程内同步拷贝, app_core 侧读取。同一时刻
 * 只可能有一次配对在途(用户单次发起), 故不会并发覆盖。
 * ============================================================================ */
static void kwt_reconn_start(void);   /* 前向声明: 配对成功即装重连定时器(定义见后) */
static u8 kwt_evt_peer[6];

/* 被叫方(非发起方)配对成功: 存对端地址 + is_master=0(从设备, 不主动 page, 仅等待连入),
 * 并转入 PAIRED(UI 显示"配对成功")。与主叫一样只是 PAIRED 的入口动作, 不额外加中间状态。 */
static void kwt_slave_pair_ok(const u8 *peer)
{
    u8 old_role = kwt_master_role_info_read();

    kwt_master_flag_set(0);
    kwt_master_role_info_write(0);
    kwt_connect_addr_rec_set((u8 *)peer);
    kwt_state_set(KWT_ST_PAIRED);
    /* 运行期角色变化: 视频管线按新角色重配 (xsmt 可能已在 BT init 时按旧角色
     * 启动/跳过)。本函数在 app_core 上下文, 可安全启停线程。 */
    if (old_role != 0 && video_ops.role_changed) {
        video_ops.role_changed();
    }
}

/* 清除配对记录并重新进入配对态(按键"清除配对/重新配对" -> KWT_EVT_PAIR_RESET):
 *   1) 停重连/搜索, 清运行期主叫标志;
 *   2) 断开当前链路(若已连接);
 *   3) 擦除持久化的配对地址与主从角色, 清空运行期地址;
 *   4) 重启产线串口配对任务(任务已退出则新建, 仍在运行则原地恢复监听);
 *   5) 强制状态机进入 PAIRING, UI 显示"配对中"并等待新的配对。
 * 全程在 app_core 执行(经 kwt_fsm_post marshal), 与其它共享状态读写串行。 */
static void kwt_pair_reset_inner(void)
{
    u8 zero_addr[6] = {0};

    log_info("%s\n", __func__);

    /* 1) 停重连/搜索并清运行期主叫标志: 否则断线回调会经 kwt_reconn_start 装回
     * 重连定时器, 用刚被清掉的地址继续 page 旧对端。 */
    kwt_reconn_stop();
    kwt_master_flag_set(0);
    kwt_stop_scan();

    /* 2) 断开现有链路。断开事件异步走 kwt_stream_stop, 其 CONNECTED -> PAIRED
     * 迁移有状态守卫, 不会覆盖下面刚置的 PAIRING。 */
    if (kwt_get_spp_connect()) {
        bt_cmd_prepare(USER_CTRL_DISCONNECTION_HCI, 0, NULL);
    }

    /* 进入可被发现/可连接: 新配对的对端(主设备)配对成功后要能连入本端。 */
    bt_cmd_prepare(USER_CTRL_WRITE_CONN_ENABLE, 0, NULL);
    bt_cmd_prepare(USER_CTRL_WRITE_SCAN_ENABLE, 0, NULL);

    /* 3) 擦除配对记录: 地址写全 0(kwt_connect_addr_rec_get 读侧把全 0 判为无效),
     * 角色清零 —— 下次开机走 UNPAIRED 分支重新配对。 */
    kwt_connect_addr_rec_set(zero_addr);
    kwt_master_role_info_write(0);
    memset(connect_addr, 0, sizeof(connect_addr));

    /* 清掉上一次搜索残留的设备与查询状态 */
    kwt_dev_list_clr();

#if TCFG_KID_PAGE_BY_UART_ENABLE
    /* 4) 重启串口配对任务, 恢复"等待对端发起"的监听状态并重置 60s 超时 */
    extern void kid_uart_page_restart(void);
    kid_uart_page_restart();
#endif

    /* 5) 强制进入配对态 */
    kwt_state_set(KWT_ST_PAIRING);
}

static void kwt_fsm_event_inner(int evt)
{
    switch (evt) {
    case KWT_EVT_PAIR_START:
        kwt_state_set(KWT_ST_PAIRING);
        break;
    case KWT_EVT_PAIR_OK:
        /* 配对成功: 本端为发起方(主设备), 停搜索, 写入并持久化主叫标志 + 配对地址,
         * 再按地址发起连接(查询进行中则延迟到 INQUIRY_COMPLETE), 并装上限时重连
         * 定时器 —— PAIRED 的语义即 "连接中, 主设备每 3s 重试直到连上"。 */
        kwt_stop_scan();
        {
            u8 old_role = kwt_master_role_info_read();

            kwt_master_flag_set(1);
            kwt_master_role_info_write(1);
            /* 首次配对成 master: xsmt 在 BT init 时按旧的 role=0 跳过了编码路径,
             * 这里补启动; 若原先就是 master 则无需动作。 */
            if (old_role != 1 && video_ops.role_changed) {
                video_ops.role_changed();
            }
        }
        kwt_connect_addr_rec_set(kwt_evt_peer);
        kwt_state_set(KWT_ST_PAIRED);
        kwt_set_connet_addr_defer(kwt_evt_peer);
        kwt_reconn_start();
        break;
    case KWT_EVT_PAIR_OK_SLAVE:
        /* 被叫方配对成功(收到主叫的配对帧): 存对端地址 + is_master=0, 显示"配对成功"。 */
        kwt_slave_pair_ok(kwt_evt_peer);
        break;
    case KWT_EVT_PAIR_FAIL:
        /* 配对失败(搜索超时 / 产线串口配对超时): 仅在 PAIRING 期间生效, 避免误清
         * 已连接状态 —— 被叫端的 60s 配对超时定时器可能在通话中触发, 不能把
         * CONNECTED 打回 UNPAIRED。 */
        if (kwt_cur_state == KWT_ST_PAIRING) {
            kwt_stop_scan();
            kwt_master_flag_set(0);
            kwt_state_set(KWT_ST_UNPAIRED);
        }
        break;
    case KWT_EVT_CALL_EXIT:
        /* 用户显式退出对讲(按返回): 清运行期主叫标志, 让断线重连定时器在下次
         * 触发时自停(定时器属于 app_core, 不能从 UI 线程 sys_timer_del)。
         * 持久化角色(CFG_KWT_MASTER_ROLE_INFO)不变, 下次开机恢复。 */
        kwt_master_flag_set(0);
        break;
    case KWT_EVT_SCAN_START:
        kwt_scan_devs();
        break;
    case KWT_EVT_SCAN_STOP:
        kwt_stop_scan();
        break;
    case KWT_EVT_SCAN_CLEAR:
        kwt_dev_list_clr();
        break;
    case KWT_EVT_PAIR_RESET:
        kwt_pair_reset_inner();
        break;
    default:
        break;
    }
}

void kwt_fsm_post(kwt_evt_t evt, const u8 *peer_addr)
{
    if (peer_addr != NULL) {
        memcpy(kwt_evt_peer, peer_addr, 6);   /* 同步拷贝: 调用者缓冲无需长期有效 */
    }
    int msg[4] = { (int)kwt_fsm_event_inner, 1, (int)evt };
    if (os_taskq_post_type("app_core", Q_CALLBACK, 3, msg)) {
        log_error("%s: post app_core failed\n", __func__);
    }
}

/**
 * @brief 读取KWT主设备角色(CFG_KWT_MASTER_ROLE_INFO): 1=主设备(配对发起方), 0=从设备
 */
u8 kwt_master_role_info_read(void)
{
    u8 flag = 0;
    syscfg_read(CFG_KWT_MASTER_ROLE_INFO, &flag, 1);
    return (flag == 1) ? 1 : 0;
}

/**
 * @brief 写入KWT主设备角色: 配对成功时由发起方写入 is_master=1, 供开机回连判断。
 */
void kwt_master_role_info_write(u8 flag)
{
    printf("kwt_master_role_info_write : %d\n", flag);
    syscfg_write(CFG_KWT_MASTER_ROLE_INFO, &flag, 1);
}

int kwt_dev_list_init()
{
    if (!dev_list_head.init) {
        INIT_LIST_HEAD(&dev_list_head.list);
        spin_lock_init(&dev_list_head.lock);
        dev_list_head.init = 1;
    }
    return 0;
}
int kwt_dev_list_add(u8 *addr)
{
    if (!dev_list_head.init) {
        kwt_dev_list_init();
    }
    struct  remote_dev_info *dev = (struct remote_dev_info *)KWT_MALLOC(sizeof(struct remote_dev_info));
    if (!dev) {
        return -1;
    }
    memcpy(dev->addr, addr, 6);
    spin_lock(&dev_list_head.lock);
    list_add_tail(&dev->list, &dev_list_head.list);
    dev_list_head.dev_num++;
    spin_unlock(&dev_list_head.lock);
    UI_MSG_POST("scan_update:event=%4", 1);
    return 0;
}
int kwt_dev_list_clr()
{
    if (!dev_list_head.init) {
        return -1;
    }
    struct  remote_dev_info *p, *n;
    spin_lock(&dev_list_head.lock);
    list_for_each_entry_safe(p, n, &dev_list_head.list, list) {
        list_del(&p->list);
        KWT_FREE(p);
    }
    dev_list_head.dev_num = 0;
    spin_unlock(&dev_list_head.lock);
    return 0;
}
int kwt_dev_list_get_addr_by_index(int index, u8 *addr)
{
    if (!dev_list_head.init) {
        return -1;
    }
    if (index >= dev_list_head.dev_num) {
        return -1;
    }

    struct remote_dev_info *p;
    int list_idx = 0;
    int ret = -2;
    spin_lock(&dev_list_head.lock);
    list_for_each_entry(p, &dev_list_head.list, list) {
        if (list_idx == index) {
            memcpy(addr, p->addr, 6);
            ret = 0;
            break;
        }
        list_idx++;
    }
    spin_unlock(&dev_list_head.lock);
    return ret;
}
int kwt_dev_list_get_num()
{
    return dev_list_head.dev_num;
}

int kwt_connect_addr_rec_set(u8 *addr)
{
    printf("%s :", __func__);
    put_buf(addr, 6);
    return syscfg_write(CFG_KWT_REMOTE_ADDR_INFO, addr, 6);
}
int kwt_connect_addr_rec_get(u8 *addr)
{
    int ret = syscfg_read(CFG_KWT_REMOTE_ADDR_INFO, addr, 6);
    if (ret == 6) {
        //无效数据
        int sum  = 0;
        for (int i = 0; i < 6; i++) {
            sum += addr[i];
        }
        if (sum == 0) {
            return 0;
        }
        printf("%s :", __func__);
        put_buf(addr, 6);
    }
    return ret;
}

static int is_addr_valid(void)
{
    for (int i = 0; i < ARRAY_SIZE(connect_addr); ++i) {
        if (connect_addr[i] != 0) {
            return 1;
        }
    }
    return 0;
}

u8 *kwt_get_connect_addr(void)
{
    return connect_addr;
}

static int edr_scan(void)
{
    if (kwt_get_spp_connect()) {
        log_info("%s SPP is connected!", __func__);
        return FALSE;
    }
    /* 扫描真正发起的条件: 协议栈已开始初始化(init_start) 且 发射模式就绪
     * (emitter_or_receiver == BT_EMITTER_EN, 在 BT_STATUS_INIT_OK 时才置位)。
     * init_start 在初始化开始即置 1, 若只判它, 在 init_start=1 与
     * BT_STATUS_INIT_OK 之间的窗口内 bt_emitter_start_search_device() 会静默
     * 返回而不发起查询, 却误报扫描成功(scan_flag=1), 导致上层不再重试。 */
    extern int bt_emitter_is_search_ready(void);
    if (!bt_emitter_is_search_ready()) {
        log_info("%s BT not ready, skip scan", __func__);
        return FALSE;
    }
    bt_emitter_start_search_device();
    return TRUE;
}

static void edr_stop_scan(void)
{
    bt_search_stop();
}

static void edr_connect(void)
{
    // BY_ADDR 模式：扫描完成(kwt_conn_handler)时若用户尚未选择设备,
    // connect_addr 为全 0, 不能发起连接。必须有有效地址才连接。
    if (is_addr_valid() == 1) {
        log_debug("%s connect_addr:\n", __func__);
        log_debug_hexdump(kwt_get_connect_addr(), 6);
        /* 本端主动 page(outbound): 置 outbound 标记供 kwt_stream_start 方向仲裁
         * (inbound 连入方会被判为非主叫并清主叫标志)。
         * 注意: 主叫标志(kwt_master_flag)不在这里设置 —— 它只在配对成功时写入
         * (见 kid_uart_pairing_task / ble_btn_3_connect_handler), 开机时按持久化的
         * 角色恢复(kwt_transfer_protocol_init)。避免每次 page 都把自己当主叫,
         * 导致双方同时重连。 */
        kwt_outbound_pending = 1;
        bt_cmd_prepare(USER_CTRL_START_CONNEC_SPP_VIA_ADDR, 6, kwt_get_connect_addr());
    }
}

void kwt_set_connet_addr(u8 *addr)
{
    log_info("%s", __func__);
    log_info_hexdump(addr, 6);
    memcpy(connect_addr, addr, 6);
}
void kwt_set_connet_addr_with_conn(u8 *addr)
{
    log_info("%s", __func__);
    log_info_hexdump(addr, 6);
    memcpy(connect_addr, addr, 6);
    edr_connect();
}

/* "连接"按钮专用: 设置远端地址并决定立即连接还是延迟到 INQUIRY_COMPLETE 后再连接。
 * 若查询仍在进行, 立即发 START_CONNEC_SPP_VIA_ADDR 会被随后
 * emitter_search_stop_handle() 的 USER_CTRL_PAGE_CANCEL 取消, 导致一次点击连不上;
 * 改为置 kwt_pending_conn, 由 kwt_conn_handler() 在 INQUIRY_COMPLETE(且已发出
 * PAGE_CANCEL)之后发起连接。若查询已结束, 则直接连接。 */
void kwt_set_connet_addr_defer(u8 *addr)
{
    log_info("%s", __func__);
    log_info_hexdump(addr, 6);
    memcpy(connect_addr, addr, 6);
    if (kwt_inquiry_active) {
        kwt_pending_conn = 1;
    } else {
        edr_connect();
    }
}

int kwt_get_spp_connect(void)
{
    /* BTSTACK 库更新后 bt_get_curr_channel_state() & SPP_CH 失效, 改用 SPP 状态
     * 回调(spp_transfer.c spp_state_callback)维护的 kwt_spp_connected。 */
    extern u8 kwt_spp_connected;
    return kwt_spp_connected;
}

/*
 * 读取当前 SPP ACL 的连接 RSSI(dBm)。
 * 返回值 127 表示"无连接/地址无效", 调用方不得把它当作可用电平。
 *
 * bredr_get_rssi_for_address() 由链接的 btctrler 库导出
 * (interface/btctrler/btcontroller_modules.h:262), 头文件已在全局 -I 路径。
 * 该接口只读取已连接链路的 rssi, 不会发起新的连接流程。
 */
s8 kwt_get_rssi(void)
{
    u8 *addr;

    if (!kwt_get_spp_connect()) {
        return KWT_RSSI_INVALID;
    }
    addr = kwt_spp_get_remote_addr();
    if (addr == NULL) {
        addr = connect_addr;
    }
    if (addr == NULL || !is_addr_valid()) {
        return KWT_RSSI_INVALID;
    }
    return bredr_get_rssi_for_address(addr);
}

/* 断线重连定时器(前向声明, 定义见 kwt_conn_handler 之后) */
void kwt_reconn_stop(void);
static void kwt_reconn_start(void);

void kwt_stream_start(void)
{
    KWT_MEM_STATS("stream.start enter");
    /* 连接方向仲裁: outbound(本端主动 page)保持主叫标志; inbound(对端连入)则清除
     * 主叫标志(本端为被叫方)。否则角色反转时双方都会 master=1, 下次断线双方同时
     * page 导致"连上即断"。 */
    if (kwt_outbound_pending) {
        kwt_outbound_pending = 0;
    } else {
        /* inbound(对端连入): 本端为被叫方, 清主叫标志。若本端尚无配对记录
         * (被对方 page 配对, 未经本端发起的配对流程), 用当前连接的对端地址补存
         * 记录 + is_master=0 —— 保证被叫端下次开机按配对记录进入 PAIRED(显示
         * "连接中")而非"未配对"。 */
        kwt_master_flag_set(0);
        u8 saved[6];
        if (kwt_connect_addr_rec_get(saved) != 6) {
            /* 被叫方首次连入(未经本端发起的配对流程, 如 BLE 被叫): 存对端地址 +
             * is_master=0, 转 PAIRED(显示"配对成功")。 */
            u8 *peer = kwt_spp_get_remote_addr();
            if (peer != NULL) {
                kwt_slave_pair_ok(peer);
            }
        }
    }

    /* 状态机: PAIRED -> CONNECTED (SPP 连接建立, 准备建视频) */
    kwt_state_set(KWT_ST_CONNECTED);

    /* NTP-style clock sync per session (RTT-compensated, four timestamps),
     * exchanged on every SPP connect (independent of KID_WT_VSTREAM_START_ON_CONNECT). */
    vstream_time_sync_start();

#if KID_WT_VSTREAM_START_ON_CONNECT
    /* 重连成功: 停止断线重连定时器。远端(fb5)画面控件由
     * walkie_talkie_unblank_remote 重建(断线时被 recv_stop 拆除)。 */
    kwt_reconn_stop();

    /* 复位 vstream 发送端序号, 使重连后与首次上电一致(避免断线期间残留的
     * 序号状态)。SPP TX 缓冲是 btctrler 全局, 应用层无法 flush(见 workflow 结论),
     * 发送卡死的实际缓解是 spp_send 里的有界等待(背压)。 */
    vstream_sender_reset();

    /* 连接建立: 会话状态复位 + 跳页, 实时媒体在跳页之后启动(见下)。 */
    KWT_MEM_STATS("stream.start connect done");

    /* 连接建立后主叫/被叫双方都进入视频通话页。此前只有主叫(ble_search_poll_cb)
     * 跳转, 被叫只启动媒体不跳页, 画面不显示(WT-009/WT-004 被动侧)。统一由
     * SPP 连接事件驱动跳转, 两侧一致。 */
    walkie_talkie_video_enter();
    /* 断线时 recv_stop 拆除了远端(fb5)画面控件, 这里重建(重建幂等)。
     * 原白屏 overlay 已移除: 断线期间本地 PIP 由 kwt_stream_stop 一并停止,
     * 画面保持黑底, 无需置白。 */
    walkie_talkie_unblank_remote();

    /* 实时媒体(远端解码显示 recv + 双向语音)由 VIDEO_INTERCOM 页面启动, 不在这里启:
     * walkie_talkie_video_enter 只是 post 一个 LVGL RPC(异步, 见
     * ui_action_video_intercom.c walkie_talkie_video_enter/wt_video_enter_rpc), 在它
     * 之后同步调 video_ops.recv.start 并不能保证"页面已 LOAD、fb5/fb6 控件已创建",
     * 反而会让媒体先于页面起来(连接建立时用户可能并不在视频页)。
     *
     * 启动点都在 UI 侧, 共两处:
     *   1) 页面 LOAD 发 start_req(ui_action_video_intercom.c GUI_SCREEN_ACTION_LOAD);
     *   2) 重连时该页不卸载、LOAD 不再触发, 由 wt_video_enter_rpc 的"已在目标页"
     *      分支补发 start_req。
     * 拆除侧则必须留在这里(kwt_stream_stop): 断线时页面同样不卸载, 页面 UNLOAD
     * 不会触发, 只能由 SPP 断线事件拆。 */
#endif
}

/* ============================================================================
 * 远端解码显示(recv)会话启停请求(供 UI 层调用)。
 *
 * recv 的 start/stop 涉及 thread_fork/KILL_WAIT、fb 拆除, 以及接收端的
 * vstream_recv_subscribe/unsubscribe (生产者确认式的停流: 退订返回即证明接收
 * 队列不再入帧, 之后才 join 解码线程); 这些只能在 app_core 上下文执行(不能跑在
 * btstack 线程, 见 spp_transfer.c spp_state_callback 注释); 页面 LOAD/UNLOAD
 * 回调跑在 LVGL "ui" 线程。故这里只负责把请求 marshal 到 app_core, UI 任意
 * 线程直接调用即可。
 * recv 自带幂等守卫(重复 start/未 start 就 stop 都是 no-op), post 顺序即执行顺序,
 * 页面反复进出安全; 只在 SPP 连接期间允许启动(内部有连接守卫, kwt_stream_stop 兜底)。
 *
 * 本地 PIP 编码(xsmt)不在此启停 —— 它在 kwt_transfer_protocol_init 启动并常驻,
 * 拆点在 kwt_transfer_protocol_deinit。双向语音(audio_app)与本会话同生命周期:
 * 随页面 LOAD/UNLOAD 在此成对启停, 并由 kwt_stream_stop 在 SPP 断线时兜底拆除
 * (断线时页面不卸载, UNLOAD 不会触发)。
 * ============================================================================ */
static void kwt_video_session_start_inner(void)
{
    if (!kwt_get_spp_connect()) {
        log_info("%s: spp not connected, skip media start\n", __func__);
        return;
    }
    /* 本地 PIP(xsmt): 相机->VI/VPSS->VENC->fb6, 由 kwt_transfer_protocol_init 启动
     * 并常驻, 不随会话启停(其拆除点是 kwt_transfer_protocol_deinit)。
     * 这里启动远端解码显示(recv) + 双向语音(audio_app): 两者都只在视频页期间占用
     * 相机/麦克风/SPP, 生命周期一致, 故在同一处成对启停。 */
    KWT_MEM_STATS(__func__);
    video_ops.recv.start();
    extern void audio_app_open(void);
    audio_app_open();
}

static void kwt_video_session_stop_inner(void)
{
    /* 与 start 对称: 停 recv + 双向语音; xsmt 常驻, 其拆除点是 kwt_transfer_protocol_deinit。 */
    video_ops.recv.stop();
    extern void audio_app_stop(void);
    audio_app_stop();
}

void kwt_video_session_start_req(void)
{
    int msg[3] = {0};
    msg[0] = (int)kwt_video_session_start_inner;
    if (os_taskq_post_type("app_core", Q_CALLBACK, 3, msg)) {
        log_error("%s: post app_core failed\n", __func__);
    }
}

void kwt_video_session_stop_req(void)
{
    int msg[3] = {0};
    msg[0] = (int)kwt_video_session_stop_inner;
    if (os_taskq_post_type("app_core", Q_CALLBACK, 3, msg)) {
        log_error("%s: post app_core failed\n", __func__);
    }
}

/* ============================================================================
 * 本地 PIP / 远端画面互换(KEY 4)。
 *
 * 与 recv 启停同样的 Q_CALLBACK IPC: UI(LVGL 线程)只投递请求, 由 app_core 执行
 * video_ops.display_swap_toggle()。两种实现都只翻转一个 ui-owned 布局标志,
 * 不重建线程/通道/fb 生产者(JPEG 的旧重建路径会与在飞的 ui 解码回调竞态,
 * KEY-4 立即死机):
 *   0 远端全屏(fb5) + 本地 PIP(fb6)
 *   1 本地全屏(fb5) + 远端 PIP(fb6); 远端先解码到 fb5 暂存, 软抽到 fb6,
 *     再用借来的本地帧覆盖 fb5 —— 不额外分配 320x240 缓冲
 *   2 远端全屏(fb5), fb6 PIP 控件隐藏
 * 两者都不 deinit/init vstream 队列与其任务。
 * ============================================================================ */
static void kwt_video_display_swap_inner(void)
{
    int layout;

    if (video_ops.display_swap_toggle == NULL) {
        return;
    }
    layout = video_ops.display_swap_toggle();
    log_info("%s: layout=%d (0 remote full / 1 local full / 2 remote only)\n",
             __func__, layout);
}

void kwt_video_display_swap_req(void)
{
    int msg[3] = {0};
    msg[0] = (int)kwt_video_display_swap_inner;
    if (os_taskq_post_type("app_core", Q_CALLBACK, 3, msg)) {
        log_error("%s: post app_core failed\n", __func__);
    }
}

#if TCFG_VSTREAM_TRANSFER && TCFG_VOICE_CHANGER_NODE_ENABLE
/* ============================================================================
 * 对讲变声档位循环(AD0 短按)。
 *
 * 与 PIP 互换同样的 Q_CALLBACK IPC: UI(LVGL 线程)只投递请求, 由 app_core 执行。
 * intercom_voice_recoder 的 open/close 也在 app_core(见 kwt_video_session_*_inner),
 * 因此档位读写与媒体启停天然串行, 不需要额外加锁; 在 UI 线程直接调会在对端断线
 * 拆除 recoder 时并发访问已释放的 stream(voice_change.md §6)。
 * 未开流时接口只记录档位, 建立通话(STREAM_EVENT_START)时自动下发。
 * ============================================================================ */
static void kwt_voice_change_next_inner(void)
{
    int err = intercom_voice_recoder_voice_change_next();

    if (err == 0) {
        log_info("[KWT_VC] voice change -> %u/%d\n",
                 intercom_voice_recoder_voice_change_get_index(),
                 intercom_voice_recoder_voice_change_get_count());
    } else {
        log_error("[KWT_VC] voice change failed: %d\n", err);
    }
}

void kwt_voice_change_next_req(void)
{
    int msg[3] = {0};
    msg[0] = (int)kwt_voice_change_next_inner;
    if (os_taskq_post_type("app_core", Q_CALLBACK, 3, msg)) {
        log_error("%s: post app_core failed\n", __func__);
    }
}
#endif

#if TCFG_VSTREAM_TRANSFER
/* ============================================================================
 * 对讲下行音量(0..10)下发。
 *
 * UI/按键线程只记录并投递, 由 app_core 执行 intercom_rx_player_volume_set_level():
 * 对讲流程(0x26)的 volume 节点不在 app 音量使用的 "Music" 名字下, 必须按 UUID
 * 单独下发; 同时与 recoder/player 的 open/close 在同一任务里串行。
 * ============================================================================ */
static u8 s_kwt_rx_vol_10 = 10;

static void kwt_rx_volume_apply_inner(void)
{
    intercom_rx_player_volume_set_level(0, s_kwt_rx_vol_10);
}

void kwt_rx_volume_set_req(u8 vol_0_10)
{
    int msg[3] = {0};
    s_kwt_rx_vol_10 = (vol_0_10 > 10) ? 10 : vol_0_10;
    msg[0] = (int)kwt_rx_volume_apply_inner;
    if (os_taskq_post_type("app_core", Q_CALLBACK, 3, msg)) {
        log_error("%s: post app_core failed\n", __func__);
    }
}
#endif

void kwt_stream_stop(void)
{
    KWT_MEM_STATS("stream.stop enter");
    /* 状态机: CONNECTED -> PAIRED (链路断开, 拆除视频, 回到"连接中")。
     * 仅在确实处于 CONNECTED 时迁移: kwt_transfer_protocol_deinit 会先置 POWER_ON,
     * 其 spp_protocol_deinit() 触发的 SPP_USER_ST_DISCONN 会异步走到本函数, 若无条件
     * 置 PAIRED 会把刚置的 POWER_ON 覆盖掉。 */
    if (kwt_cur_state == KWT_ST_CONNECTED) {
        kwt_state_set(KWT_ST_PAIRED);
    }
    vstream_time_sync_reset();
    /* Disconnect (对端意外掉线/断电/超距): 不再跳回配对页, 而是
     * (1) 隐藏语音 overlay(停留在对讲页);
     * (2) 进入可被发现/可连接状态, 接受对端回连;
     * (3) 主叫方启动定时重连, 被叫方仅等待接受(仲裁, 避免双方同时 page)。
     * 三者都经异步接口立即返回, 再做可能阻塞的媒体拆除。
     * 注意: 本页不卸载, 所以 VIDEO_INTERCOM 的 UNLOAD 不会触发, 媒体拆除必须
     * 在这里显式做(与 kwt_video_session_stop_inner 同一组调用, 不能只依赖它)。 */
    walkie_talkie_talk_voice_pic_hide();

    /* 断线后进入可被发现+可连接状态(接受对端按正常流程回连)。
     * 用 bt_cmd_prepare 排队命令(不直接写控制器, 可从 app_core 安全调用),
     * 避免 bt_discovery_and_connectable_using_loca_mac_addr 里的
     * lmp_hci_write_local_address 在 app_core 线程直接写控制器。 */
    bt_cmd_prepare(USER_CTRL_WRITE_CONN_ENABLE, 0, NULL);
    bt_cmd_prepare(USER_CTRL_WRITE_SCAN_ENABLE, 0, NULL);

    /* 主叫方定时重连 */
    kwt_reconn_start();

#if KID_WT_VSTREAM_START_ON_CONNECT
    /* 断线: 拆除远端解码显示(recv)。视频页在断线时并不卸载, 所以这里不能只依赖
     * 页面 UNLOAD 的 kwt_video_session_stop_req —— 必须与 kwt_video_session_stop_inner
     * 保持同一组调用。本地 PIP 编码(xsmt)常驻, 拆点在 kwt_transfer_protocol_deinit,
     * 这里不动。这里仍在 app_core 上下文(spp_state_callback -> app_core taskq)。 */
    video_ops.recv.stop();
    extern void audio_app_stop(void);
    audio_app_stop();
    KWT_MEM_STATS("stream.stop media done");
#endif
}

void kwt_conn_handler(void)
{
    log_debug("%s channel state:0x%x scan_flag:%d master_flag:%x \n", __func__, bt_get_curr_channel_state(), scan_flag, kwt_master_flag);
    kwt_inquiry_active = 0;   /* 查询(inquiry)已结束 */
    /* 与 kwt_get_spp_connect() 同理: BTSTACK 库更新后 bt_get_curr_channel_state()&SPP_CH
     * 失效(库行为变化, 非本应用代码问题), 改用 SPP 状态回调维护的 kwt_spp_connected
     * 标志判断链路是否已连上。 */
    if (kwt_get_spp_connect()) {
        kwt_pending_conn = 0;
        return;
    }
    if (kwt_pending_conn) {
        /* 用户已点"连接": 此处运行在 HCI_EVENT_INQUIRY_COMPLETE 回调里,
         * 且位于 emitter_search_stop_handle() 之后(其已发出 USER_CTRL_PAGE_CANCEL),
         * 此时再发起 START_CONNEC_SPP_VIA_ADDR 不会被 PAGE_CANCEL 取消, 一次点击即可连上。 */
        kwt_pending_conn = 0;
        edr_connect();
    }
    scan_flag = 0;
}

/* 回连重试: 主叫方(kwt_master_flag==1)每 KWT_RECONN_INTERVAL_MS 重发一次 page,
 * 直到连上为止 —— 不设次数上限, 上电自动回连与断线重连走同一条路径。
 * 被叫方不重连, 仅接受连接, 以此仲裁避免双方同时 page 导致"连上即断"。 */
void kwt_reconn_stop(void)
{
    if (kwt_reconn_tid) {
        sys_timer_del(kwt_reconn_tid);
        kwt_reconn_tid = 0;
    }
}

static void kwt_reconn_timer_cb(void *p)
{
    (void)p;
    if (!kwt_master_flag) {
        kwt_reconn_stop();   /* 主叫标志已清(如用户显式退出), 停止重连 */
        return;
    }
    if (kwt_get_spp_connect()) {
        kwt_reconn_stop();   /* 已重连 */
        return;
    }
    /* 不设次数上限: 每 KWT_RECONN_INTERVAL_MS(3s) 重发一次 page, 直到连上(上面的
     * kwt_get_spp_connect 分支自停)、主叫标志被清(用户显式退出)或退出 BT 模式
     * (kwt_transfer_protocol_deinit 停表)。对端未开机/不在范围内时 page 超时不会有
     * 任何事件回到本模块, 只能靠本定时器反复重试。 */
    u8 remote_addr[6];
    if (kwt_connect_addr_rec_get(remote_addr) == 6) {
        kwt_set_connet_addr(remote_addr);
        edr_connect();
    } else {
        kwt_reconn_stop();   /* 无配对地址, 无法重连 */
    }
}

static void kwt_reconn_start(void)
{
    if (!kwt_master_flag) {
        return;   /* 仅主叫方主动重连 */
    }
    kwt_reconn_stop();
    kwt_reconn_tid = sys_timer_add(NULL, kwt_reconn_timer_cb, KWT_RECONN_INTERVAL_MS);
}

void kwt_disconn_handler(void)
{
    log_info("%s channel:0x%x scan_flag:%d\n", __func__,
             bt_get_curr_channel_state(), scan_flag);

    /* HCI link dropped. 正常路径由 spp_state_callback (SPP_USER_ST_DISCONN) 拆会话;
     * 但监督超时只拆 ACL、不回调 SPP 状态, 此时 kwt_spp_connected 与 spp_send 的
     * 一次性 busy 标志都会保持, 视频再也回不来。这里兜底复位 TX 状态, 并在 SPP
     * 层仍认为已连接时异步拆会话(幂等), 让重连流程重新建立链路。 */
    if (kwt_get_spp_connect()) {
        spp_link_lost_reset();
        {
            int msg[3] = {0};
            msg[0] = (int)kwt_stream_stop;
            os_taskq_post_type("app_core", Q_CALLBACK, 3, msg);
        }
    }

    /* HCI link dropped — link-level reset. Media teardown is normally handled by
     * spp_state_callback (spp_transfer.c) -> kwt_stream_stop(); the branch above
     * covers the supervision-timeout case where that callback never arrives.
     * Protocol deinit stays session-level (multi_protocol_main.c, BT-mode exit). */
    scan_flag = 0;          /* else stale flag re-triggers edr_connect() on
                             * next INQUIRY_COMPLETE (kwt_conn_handler) */
    kwt_outbound_pending = 0; /* 链路断开, 清除待定的 outbound 标记 */
    kwt_stop_scan();        /* stop any in-flight inquiry */

#if TCFG_KWT_SPP_CONNECT_SEL == KWT_SPP_CONNECT_BY_ADDR
    kwt_dev_list_clr();     /* free scanned-device list (kid_bt_search_bd_name_filt) */
#endif

    /* Reset in-call command status so a stale flag can't block the next call
     * (vstream_cmd_ask_video_start ignores calls while video_status is set). */
    vstream_cmd_video_status_set(0);
    vstream_cmd_video_break_set(0);
    vstream_cmd_voice_status_set(0);
}

int kwt_scan_devs(void)
{
    int flag;
    flag = edr_scan();

    if (flag == TRUE) {
        log_info("%s begin!", __func__);
        scan_flag = 1;
        kwt_inquiry_active = 1;
        kwt_scan_started = 1;
        return 0;
    } else {
        log_info("%s error!", __func__);
        scan_flag = 0;
        return -1;
    }
}

void kwt_stop_scan(void)
{
    log_info("%s", __func__);
#if (TCFG_KWT_SPP_CONNECT_SEL == KWT_SPP_CONNECT_BY_ADDR)
    /* BY_ADDR 模式: 连接由用户点击 "连接" 显式发起(kwt_set_connet_addr_defer),
     * 停止扫描后若 scan_flag 仍为 1, INQUIRY_CANCEL 触发的 HCI_EVENT_INQUIRY_COMPLETE
     * 会进入 kwt_conn_handler() 再次 edr_connect(), 造成重复连接。故停止扫描即清
     * scan_flag。BY_NAME 模式(编译未启用)依赖 scan_flag 在 stop->connect 间保持,
     * 所以仅 BY_ADDR 分支清除。 */
    scan_flag = 0;
#endif
    kwt_scan_started = 0;
    edr_stop_scan();
}

u8 kwt_is_scanning(void)
{
    return kwt_scan_started;
}

void kwt_transfer_protocol_init(void)
{
    log_info("%s", __func__);
    KWT_MEM_STATS("transfer_protocol_init enter");

    /* 创建顺序 = 生产者最后装: 接收端(含 recv 任务与 CMD/FILE 订阅位)先建好,
     * 再开 sender, 最后才注册 SPP 收包回调. 这样任何一包都不会看到尚未创建的
     * 接收端, 也就不存在"先收包后补建"的窗口.
     * 接收端创建失败 (分配失败 / CLOSING / FAULT) 必须中止整个 init: 否则
     * armed==0 会让每一包在 vstream_spp_rx_handler 里被静默丢弃, 且
     * subscribe 永远失败, 聊天/文件/音视频全部失效却没有任何错误上报. */
    if (vstream_receiver_open() != 0) {
        log_error("%s: receiver open failed, abort protocol init\n", __func__);
        return;
    }

    struct vstream_info s_info = {0};
    s_info.abr_kbps = KWT_CAMERA_ABR_KBPS;
    s_info.fps = KWT_CAMERA_FPS;

    vstream_sender_open(&s_info);
    KWT_MEM_STATS("vstream_sender_open done");

    if (spp_protocol_init() == 0) {
        kwt_spp_producer_registered = 1;
    } else {
        log_error("%s: spp_protocol_init failed, SPP producer not registered\n", __func__);
    }

    clock_add_set(VIDEO_TRANSFER_CLK);

    video_ops.xsmt.start();
    KWT_MEM_STATS("xsmt start done");

#if TCFG_KID_PAGE_BY_UART_ENABLE
    /* 状态机 POWER_ON 分支: 有配对记录 -> PAIRED(显示"连接中"并回连);
     * 无记录 -> UNPAIRED(显示"未配对", 进入产线串口配对)。
     * kwt_connect_addr_rec_get 会过滤全 0 的无效记录, 返回 6 才是真地址。 */
    u8 saved_addr[6];
    if (kwt_connect_addr_rec_get(saved_addr) == 6) {
        log_info("%s: paired addr found\n", __func__);
        kwt_state_set(KWT_ST_PAIRED);
        /* 恢复主从角色: 配对成功时已持久化(CFG_KWT_MASTER_ROLE_INFO, 发起方=1 /
         * 被叫方=0)。主设备负责主动 page 与断线重连; 被叫方仅等待连入。 */
        u8 master = kwt_master_role_info_read();
        kwt_master_flag_set(master);
        if (master) {
            /* 上电回连不能只 page 一次: SPP 状态回调只上报 CONNECT/DISCONN, 对端未开机
             * 或不在范围内时 page 超时不会有任何事件回到本模块(spp_transfer.c
             * spp_state_callback), 单次发起失败后本次回连就此结束, 之后再也不会发起。
             * 这里复用断线重连的同一条路径: 发起后立刻装上重连定时器, 由它每
             * KWT_RECONN_INTERVAL_MS 重发一次 page, 直到连上(kwt_stream_start ->
             * kwt_reconn_stop)或退出 BT 模式(kwt_transfer_protocol_deinit)。
             * kwt_reconn_start() 有 `if (!kwt_master_flag) return;` 守卫: 仅主设备装表。 */
            kwt_set_connet_addr_with_conn(saved_addr);
            kwt_reconn_start();
        } else {
            /* 被叫方: 不主动 page, 置为可被发现/可连接, 等待主设备连入。 */
            bt_cmd_prepare(USER_CTRL_WRITE_CONN_ENABLE, 0, NULL);
            bt_cmd_prepare(USER_CTRL_WRITE_SCAN_ENABLE, 0, NULL);
        }
    } else {
        /* 无配对记录: 显示"未配对"并进入产线串口配对流程。 */
        kwt_state_set(KWT_ST_UNPAIRED);
        extern void kid_uart_page_start(void);
        kid_uart_page_start();
    }
    /* 对讲页只在儿童对讲机形态(kid_intercom_240x320_v1)存在, 相机形态无此符号 */
#if (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_INTERCOM)
    extern void kid_page_start_intercom(void);
    kid_page_start_intercom();
#endif
#endif

}

void kwt_transfer_protocol_deinit(void)
{
    log_info("%s", __func__);

    /* 退出 BT 模式: 状态机回到 POWER_ON(下次进入重新决定 UNPAIRED/PAIRED)。 */
    kwt_state_set(KWT_ST_POWER_ON);

    /* 退出 BT 模式必须先停回连定时器并清主叫标志:
     *  - 已装上的定时器若留着, BT 栈拆除后回调仍会 edr_connect() -> bt_cmd_prepare,
     *    打到已销毁的栈上;
     *  - 清主叫标志还挡住下面 spp_protocol_deinit() 触发的 SPP_USER_ST_DISCONN ->
     *    kwt_stream_stop() -> kwt_reconn_start() 把刚停掉的表重新装上
     *    (kwt_reconn_start 有 `if (!kwt_master_flag) return;` 守卫)。
     * 本函数与定时器回调同在 app_core 上下文, 停表与回调不会并发。 */
    kwt_master_flag_set(0);
    kwt_reconn_stop();

    /* 会话级消费者(远端解码线程 + 双向语音)先拆: 覆盖"页面未卸载就退出 BT 模式"
     * 的路径(此时页面 UNLOAD 不会触发), 同时保证 audio_app_stop 在
     * vstream_sender_close 之前停掉上行编码器(否则它会在 sender 释放
     * stream_info/队列之后继续调用 vstream_send_frame -> UAF). 本函数与
     * kwt_video_session_stop_inner 同一组调用, 两者均幂等. */
    kwt_video_session_stop_inner();

    /* 本地 PIP 编码(xsmt)的拆除点: xsmt 常驻(kwt_transfer_protocol_init 启动),
     * 这里是唯一的正常拆除点。
     * 顺序要求: 必须先停 xsmt 再关 sender —— xsmt_stop 会杀掉相机编码生产者线程
     * (kwt_video_cap), 否则它在 vstream_sender_close() free 掉 stream_info/video
     * lbuf 之后仍写入(UAF)。xsmt_stop 幂等(cam_handle==NULL 即返回)。 */
    video_ops.xsmt.stop();

    /* 拆除顺序与创建严格相反: 本地 TX -> 外部 SPP 生产/回调 -> 接收端.
     * vstream_receiver_close 必须在 spp_protocol_deinit 之后: 先撤掉 SPP 收包
     * 回调, 再停 recv 任务/释放队列, 否则回调会打到已释放的接收端. */
    vstream_sender_close();

    /* 只有真正注册过 SPP 收包回调才需要拆; 接收端 open 失败的 init 中止路径
     * 从未调用过 spp_protocol_init, 这里必须跳过 (spp_hdl 未初始化). */
    if (kwt_spp_producer_registered) {
        spp_protocol_deinit();
        kwt_spp_producer_registered = 0;
    }

    vstream_receiver_close();

    clock_remove_set(VIDEO_TRANSFER_CLK);
}

u8 kid_bt_search_bd_name_filt(char *name_data, u8 name_len, u8 *addr, int rssi)
{
    char bd_name[64] = {0};
    int i;
    if ((name_len > ARRAY_SIZE(bd_name_filt[0])) || (name_len == 0)) {
        log_error("bd_name_len error:%d\n", name_len);
        return FALSE;
    }
#if BT_SCAN_FILTER_RSSI_ENABLE
    if (rssi < BT_SCAN_FILTER_RSSI_VAL) {
        return FALSE;
    }
#endif
    for (i = 0; i < (sizeof(bd_name_filt) / sizeof(bd_name_filt[0])); i++) {
        if (memcmp(name_data, bd_name_filt[i], name_len) == 0) {
#if (TCFG_KWT_SPP_CONNECT_SEL == KWT_SPP_CONNECT_BY_NAME)
            puts("\n*****find dev ok******\n");
            printf("%s add_name:%s rssi:%d", __func__, name_data, rssi);
            put_buf(addr, 6);
            kwt_stop_scan();
            kwt_set_connet_addr(addr);
#else
            printf("%s add_name:%s rssi:%d", __func__, name_data, rssi);
            kwt_dev_list_add(addr);
#endif
            return TRUE;
        }
    }
    return FALSE;

}

#endif /*#if TCFG_VSTREAM_TRANSFER*/

