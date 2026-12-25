#ifndef KID_WT_APP_H
#define KID_WT_APP_H

#include "system/includes.h"

#define KID_WT_NAME "KID_WT"    //要去匹配的设备的名字

#define KID_WT_FPS_TEST 0       //帧率检测
#define KID_WT_VSTREAM_START_ON_CONNECT 1  //连接成功后建立对讲会话(页面跳转/聊天); 实时媒体(双向语音+视频)由 VIDEO_INTERCOM 页面启停(kwt_video_session_start/stop_req)



/* ------------------------------------------------------------------------------------*/
/**
 * @brief 初始化spp协议和视频传输协议
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
void kwt_transfer_protocol_init(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 关闭spp协议和视频传输协议
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
void kwt_transfer_protocol_deinit(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 开启扫描
 *
 * @return 0 扫描已发起; -1 未发起(BT 未初始化或已连接)
 */
/* ------------------------------------------------------------------------------------*/
int kwt_scan_devs(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 关闭扫描
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
void kwt_stop_scan(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 扫描完成处理
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
void kwt_conn_handler(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 断开处理
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
void kwt_disconn_handler(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 设置远端设备的地址
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
void kwt_set_connet_addr(u8 *addr);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 设置远端设备的地址并立即发起连接 (kwt_set_connet_addr + edr_connect)
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
void kwt_set_connet_addr_with_conn(u8 *addr);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief "连接"按钮专用: 设置远端地址, 查询进行中则延迟到 INQUIRY_COMPLETE 后连接,
 *        否则立即连接。避免 INQUIRY_CANCEL 的 PAGE_CANCEL 取消刚发起的 page。
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
void kwt_set_connet_addr_defer(u8 *addr);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 获取设备spp连接状态
 *
 * @return 1:连接 0:未连接
 */
/* ------------------------------------------------------------------------------------*/
int kwt_get_spp_connect(void);

/* 无效 RSSI 标记: 未连接 / 地址无效时 kwt_get_rssi() 返回该值 */
#define KWT_RSSI_INVALID    ((s8)127)

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 获取当前 SPP ACL 的连接 RSSI
 *
 * @return dBm(-127..0 量级), 或 KWT_RSSI_INVALID(127)表示无连接
 */
/* ------------------------------------------------------------------------------------*/
s8 kwt_get_rssi(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 获取远端设备的地址
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
u8 *kwt_get_connect_addr(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief kwt_dev_list_get_addr_by_index 获取mac地址
 *
 * @param index	索引
 * @param addr	地址
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
int kwt_dev_list_get_addr_by_index(int index, u8 *addr);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief kwt_dev_list_get_num 获取链表数量
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
int kwt_dev_list_get_num();

/* ------------------------------------------------------------------------------------*/
/**
 * @brief kwt_connect_addr_rec_set 保存配对的mac地址
 *
 * @param addr
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
int kwt_connect_addr_rec_set(u8 *addr);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief kwt_connect_addr_rec_get 获取保存的mac地址
 *
 * @param addr
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
int kwt_connect_addr_rec_get(u8 *addr);
/* ------------------------------------------------------------------------------------*/
/**
 * @brief kwt_dev_list_clr 清空扫描信息
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
int kwt_dev_list_clr();


u8 kwt_master_flag_set(u8 flag);
u8 kwt_master_role_info_read(void);
void kwt_master_role_info_write(u8 flag);
u8 kid_bt_search_bd_name_filt(char *name_data, u8 name_len, u8 *addr, int rssi);
void kwt_stream_start(void);
void kwt_stream_stop(void);
void kwt_reconn_stop(void);

/* ============================================================================
 * KWT 配对/连接状态机: POWER_ON → UNPAIRED → PAIRING → PAIRED → CONNECTED
 *
 * 状态由本模块(app_core 上下文)独占维护, UI 只读并显示。转换点全部挂在既有
 * 回调上, 不新增任务:
 *   POWER_ON  : kwt_transfer_protocol_init() 启动
 *   UNPAIRED  : 无配对记录 / 配对失败
 *   PAIRING   : 用户发起配对(kid_uart_tx_data / ble_start_device_search)
 *   PAIRED    : 配对成功(存 is_master=1 + 配对地址) / 链路断开
 *   CONNECTED : SPP 连接建立(kwt_stream_start); 断开回到 PAIRED
 * 每次状态变化经 walkie_talkie_state_show() 通知 UI(弱符号桩见 transfer_stubs.c)。
 * ============================================================================ */
typedef enum {
    KWT_ST_POWER_ON = 0,   /* 开机 / 退出 BT 模式 */
    KWT_ST_UNPAIRED,       /* 未配对   显示"未配对" */
    KWT_ST_PAIRING,        /* 配对中   显示"配对中" */
    KWT_ST_PAIRED,         /* 已配对, 连接中   显示"连接中" */
    KWT_ST_CONNECTED,      /* 已连接, 视频已建立 */
} kwt_state_t;

kwt_state_t kwt_state_get(void);
void kwt_state_set(kwt_state_t s);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 状态机事件: 供 UI(LVGL 线程) / 产线串口配对任务(kid_page 任务)发起。
 *
 *        事件不在调用线程执行 —— 内部 marshal 到 app_core(与
 *        kwt_video_session_start_req 同一 Q_CALLBACK IPC 模式)执行, 保证 app 层
 *        共享状态(kwt_master_flag / connect_addr / kwt_cur_state / 重连定时器)只在
 *        app_core 上下文读写, 避免与其它线程并发。反方向(app_core -> UI 显示)走
 *        walkie_talkie_state_show() -> lvgl_rpc_post_func。
 *
 * @param peer_addr 仅 KWT_EVT_PAIR_OK 使用(6 字节对端 MAC); 其余事件传 NULL。
 *                  地址在调用线程内同步拷贝, 调用者的缓冲无需长期有效。
 */
/* ------------------------------------------------------------------------------------*/
typedef enum {
    KWT_EVT_PAIR_START = 0,   /* 发起配对: UNPAIRED -> PAIRING (显示"配对中") */
    KWT_EVT_PAIR_OK,          /* 配对成功(主叫/发起方): PAIRING -> PAIRED(存 is_master=1 + 地址, 发起连接) */
    KWT_EVT_PAIR_OK_SLAVE,    /* 配对成功(被叫方): PAIRING -> PAIRED(存 is_master=0 + 对端地址, 不主动连接) */
    KWT_EVT_PAIR_FAIL,        /* 配对失败/超时: -> UNPAIRED (显示"配对失败") */
    KWT_EVT_CALL_EXIT,        /* 用户显式退出对讲: 清运行期主叫标志(停止断线重连) */
    KWT_EVT_SCAN_START,       /* 发起设备搜索 */
    KWT_EVT_SCAN_STOP,        /* 停止设备搜索 */
    KWT_EVT_SCAN_CLEAR,       /* 清空已扫描设备列表 */
    KWT_EVT_PAIR_RESET,       /* 清除配对记录(地址+角色), 重启配对任务并强制进入 PAIRING */
} kwt_evt_t;

void kwt_fsm_post(kwt_evt_t evt, const u8 *peer_addr);

/* 只读: 搜索是否已真正发起(供 UI 轮询, 替代 kwt_scan_devs 的同步返回值)。 */
u8 kwt_is_scanning(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 请求开启/关闭远端解码显示(recv)会话。
 *
 *        由 UI 层调用(VIDEO_INTERCOM 页面 LOAD/UNLOAD, 或断线重连停留在视频页时)。
 *        CHAT 页(纯聊天)不调用, 因此聊天期间不占 SPP/相机。
 *        内部会 marshal 到 app_core 线程执行(video_ops.recv.start/stop), 不能在
 *        btstack 线程直接调用。接口自带幂等守卫, 重复请求安全; 媒体只在 SPP 连接
 *        期间允许启动(内部有连接守卫)。本地 PIP 编码(xsmt)不在此启停, 见 .c 注释。
 *
 * @return
 */
/* ------------------------------------------------------------------------------------*/
void kwt_video_session_start_req(void);
void kwt_video_session_stop_req(void);

/* ------------------------------------------------------------------------------------*/
/**
 * @brief 循环切换显示布局(KEY 4)。
 *
 *        0: 远端全屏(fb5) + 本地相机 PIP(fb6) [默认];
 *        1: 本地相机全屏(fb5) + 远端 PIP(fb6);
 *        2: 仅远端全屏(fb5), PIP 控件隐藏。
 *        内部 marshal 到 app_core 执行(video_ops.display_swap_toggle)。
 *        两种实现都只翻转布局标志, 不重建任何线程或通道: 远端仍解码进 fb5,
 *        布局 1 以 fb5 为暂存, 抽帧到 fb6 PIP 后在同一个 ui 所有权窗口内用
 *        本地帧覆盖 fb5, 不额外分配缓冲; vstream 发送/接收队列保持运行。
 *        UI 任意线程可直接调用, 重复/快速按键按顺序各切换一次。
 */
/* ------------------------------------------------------------------------------------*/
void kwt_video_display_swap_req(void);

#if TCFG_VSTREAM_TRANSFER && TCFG_VOICE_CHANGER_NODE_ENABLE
/* ------------------------------------------------------------------------------------*/
/**
 * @brief 请求循环切换到下一档对讲变声预设(第 0 档为原声)。
 *
 *        只给对讲页按键(AD0 短按)使用。内部 marshal 到 app_core 执行
 *        intercom_voice_recoder_voice_change_next(): recoder 的 open/close 也在
 *        app_core, 档位读写与媒体启停必须同任务串行(voice_change.md §6)。
 *        未开流时只记录档位, STREAM_EVENT_START 时自动下发; UI 线程可直接调用,
 *        调用方无需等待结果(失败只打印 [KWT_VC] 日志)。
 */
/* ------------------------------------------------------------------------------------*/
void kwt_voice_change_next_req(void);
#endif

#if TCFG_VSTREAM_TRANSFER
/* 对讲下行音量(0..10)下发: UI/按键线程可调用, 内部 marshal 到 app_core 执行
 * intercom_rx_player_volume_set_level()。对讲流程(0x26)的 volume 节点不在
 * app 音量使用的 "Music" 名字下, 必须单独按 UUID 下发, 否则 UI 变了声音不变。 */
void kwt_rx_volume_set_req(u8 vol_0_10);
#endif



#endif /* KID_WT_APP_H */


