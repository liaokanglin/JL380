#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".bt_event_func.data.bss")
#pragma data_seg(".bt_event_func.data")
#pragma const_seg(".bt_event_func.text.const")
#pragma code_seg(".bt_event_func.text")
#endif
#include "classic/hci_lmp.h"
#include "btstack/btstack_task.h"
#include "btstack/avctp_user.h"
#include "app_main.h"
#include "app_testbox.h"
#include "tone_player.h"
#include "clock_manager/clock_manager.h"
#include "audio_config.h"
#include "audio_cvp.h"
#if TCFG_AUDIO_ANC_ENABLE
#include "audio_anc.h"
#endif/*TCFG_AUDIO_ANC_ENABLE*/
#include "battery_manager.h"
#include "bt_common.h"

#if TCFG_USER_TWS_ENABLE
#include "bt_tws.h"
#endif
#include "bt_event_func.h"

#include "ui_api.h"

#if TCFG_APP_BT_EN

_WEAK_ void bt_music_post_msg_to_lvgl_ui(const char *msg, ...)
{
    //发送消息给LVGL UI更新页面
}


/*************************************************************
    此文件函数主要是蓝牙模式各种状态处理

    蓝牙播歌通话各种状态处理

 	 蓝牙协议栈事件处理
**************************************************************/

u8 get_bt_init_status()
{
    return g_bt_hdl.init_ok;
}

/*************************************************************************************************/
/*!
 *  \brief      蓝牙连接配置，提供app层用户可以输入配对鉴定key
 *
 *  \param      key :配对需要输入的数字
 *
 *  \return
 *
 *  \note       配对需要输入6位数字的时候，按照顺序从左到右一个个输入
 */
/*************************************************************************************************/
void bt_send_keypress(u8 key)
{
    printf("bt_send_keypress:%d", key);
    bt_cmd_prepare(USER_CTRL_KEYPRESS, 1, &key);
}

/*************************************************************************************************/
/*!
 *  \brief      蓝牙连接配置，提供app层用户可以输入确定或者否定
 *
 *  \param      en 0:否定   1:确定
 *
 *  \return
 *
 *  \note       在连接过程中类似手机弹出 确定和否定 按键，可以供用户界面设置
 */
/*************************************************************************************************/
void bt_send_pair(u8 en)
{
    bt_cmd_prepare(USER_CTRL_PAIR, 1, &en);
}

/*************************************************************************************************/
/*!
 *  \brief      蓝牙获取vm连接记录信息
 *
 *  \param      [in]
 *
 *  \return
 *
 *  \note
 */
/*************************************************************************************************/
void bt_init_ok_search_index(void)
{
    if (bt_get_current_poweron_memory_search_index(g_bt_hdl.auto_connection_addr)) {
        printf("bt_wait_connect_and_phone_connect_switch\n");
        bt_clear_current_poweron_memory_search_index(1);
        app_send_message(APP_MSG_BT_GET_CONNECT_ADDR, 0);
    }
}

/*************************************************************************************************/
/*!
 *  \brief      蓝牙初始化完成
 *
 *  \param      [in]
 *
 *  \return
 *
 *  \note
 */
/*************************************************************************************************/
void bt_status_init_ok(void)
{
    g_bt_hdl.init_ok = 1;

#if TCFG_NORMAL_SET_DUT_MODE
    printf("edr set dut mode\n");
    bredr_set_dut_enble(1, 1);
#if TCFG_USER_BLE_ENABLE
    printf("ble set dut mode\n");
    extern void ble_standard_dut_test_init(void);
    ble_standard_dut_test_init();
    return;
#endif
#endif

#if (TCFG_USER_BLE_ENABLE || TCFG_BT_BLE_ADV_ENABLE)
    if (BT_MODE_IS(BT_BQB)) {
        ble_bqb_test_thread_init();
    } else {
        bt_ble_init();
    }
#endif

#if (BT_AI_SEL_PROTOCOL & (RCSP_MODE_EN | GFPS_EN | MMA_EN | FMNA_EN | REALME_EN | SWIFT_PAIR_EN | DMA_EN | ONLINE_DEBUG_EN | CUSTOM_DEMO_EN | LE_AUDIO_CIS_RX_EN))
    void multi_protocol_bt_init(void);
    multi_protocol_bt_init();
#endif

    bt_init_ok_search_index();

#if ((CONFIG_BT_MODE == BT_BQB)||(CONFIG_BT_MODE == BT_PER))
    return;
#endif

#if TCFG_TWS_INIT_AFTER_POWERON_TONE_PLAY_END
    if (tone_player_runing()) {
        return;
    }
#endif
#if TCFG_USER_TWS_ENABLE
    bt_tws_poweron();
#endif
}

/*----------------------------------------------------------------------------*/
/**@brief    蓝牙获取在连接设备名字回调
   @param    status : 1：获取失败   0：获取成功
			 addr   : 配对设备地址
			 name   :配对设备名字
   @return
   @note     需要连接上设备后发起USER_CTRL_READ_REMOTE_NAME
   			 命令来
*/
/*----------------------------------------------------------------------------*/
void bt_read_remote_name(u8 status, u8 *addr, u8 *name)
{
    if (status) {
        printf("remote_name fail \n");
    } else {
        printf("remote_name : %s \n", name);
    }
    put_buf(addr, 6);
}


/*----------------------------------------------------------------------------*/
/**@brief    蓝牙歌曲信息获取回调
   @param
   @return
   @note
   const u8 more_avctp_cmd_support = 1;置上1
   需要在void bredr_handle_register()注册回调函数
   要动态获取播放时间的，可以发送USER_CTRL_AVCTP_OPID_GET_PLAY_TIME命令就可以了
   要半秒或者1秒获取就做个定时发这个命令
*/
/*----------------------------------------------------------------------------*/

static bt_lrc_cb_t lrc_cb = NULL;

static int pow(int x, int y)
{
    u8 i;
    int ret = 1;
    for (i = 0; i < y; i++) {
        ret *= x;
    }
    return ret;
}

void bt_register_lyric_callback(bt_lrc_cb_t cb)
{
    lrc_cb  = cb;
}

/* 播放时间字段最长按 9 位十进制数解析，再多会让 pow(10, cnt) 的 int 运算溢出 */
#define BT_MUSIC_TIME_DIGIT_MAX 9

static void ms_to_time(const u8 *info, u16 len)
{
    //毫秒转换成分:秒
    u32 time = 0;
    u16 cnt;

    if (len > BT_MUSIC_TIME_DIGIT_MAX) {
        len = BT_MUSIC_TIME_DIGIT_MAX;
    }
    for (cnt = 0; cnt < len; cnt ++) {
        u8 ch = info[len - 1 - cnt];
        if ((ch < '0') || (ch > '9')) {
            return;
        }
        time += (ch - '0') * pow(10, cnt);
    }
    bt_music_post_msg_to_lvgl_ui("music_tol_time: %4", time);
    printf("music_tol_time: %02d : %02d", time / 1000 / 60, (time % 60000) / 1000);
}
__attribute__((weak))
void bip_update_pic_file()
{

}
/*
 * 切歌时序:
 * 手机 App 播放时 title 等字段正常, 但封面可能不更新(部分手机走
 * type==3 专辑名回调, 也可能只走 title)。同一次 AVRCP
 * GetElementAttributes 响应的 title 与专辑名回调只隔 2ms, 若两者都直接
 * 调 bip_update_pic_file(), 会连发两次 USER_CTRL_BIP_GET_IMAGE, BIP 回包
 * 可能不是以 SOI 开头的合法 JPEG(如 0x2238 打头, 12175 字节),
 * 导致 VDEC 报 rst_marker_found err 甚至 MMU 异常。
 * 因此这里统一走一个带最小间隔的请求入口, 合并成一次请求。
 */
#define BT_ALBUM_PIC_REQ_INTERVAL_MS    1000
static void bt_music_request_album_pic(void)
{
    static u32 last_req_ms;
    static u8 inited;
    u32 now = sys_timer_get_ms();
    if (inited && (u32)(now - last_req_ms) < BT_ALBUM_PIC_REQ_INTERVAL_MS) {
        return;
    }
    inited = 1;
    last_req_ms = now;
    printf("get image");
    bip_update_pic_file();
}

/* 音乐信息字符串最长截取长度，留 1 字节给结束符 */
#define BT_MUSIC_INFO_STR_MAX   128

/* 一次 GetPlayStatus 响应的两次 type=0 回调背靠背到达，用这个时间窗配对 */
#define BT_MUSIC_INFO_PAIR_WINDOW_MS    100

void user_get_bt_music_info(u8 type, u32 time, u8 *info, u16 len)
{
    //profile define type:
    //1-title 2-artist name 3-album names 4-track number
    //5-total number of tracks 6-genre  7-playing time
    //JL define 0x10-total time , 0x11 current play position
    u8  min, sec;
    u8  str[BT_MUSIC_INFO_STR_MAX];
    u16 copy_len = 0;
    static u32 last_type0_tick;     /* 上一次 type=0 回调的时间戳，用于配对 */

    /* 协议栈回调上来的 info 只是 len 字节的裸数据，不保证以 '\0' 结尾，
     * 直接丢给 printf("%s") 会一路读到缓冲区外触发 mmu 异常，
     * 这里统一截断到本地缓冲区并补结束符后再使用 */
    str[0] = '\0';
    if ((info != NULL) && (len != 0)) {
        copy_len = (len < (sizeof(str) - 1)) ? len : (sizeof(str) - 1);
        memcpy(str, info, copy_len);
        str[copy_len] = '\0';
    }

    //printf("type %d\n", type );
    if ((copy_len != 0) && (type != 7)) {
        printf(" %s \n", str);
    }
    if (type == 1) {
        printf("title: %s", str);
        bt_music_post_msg_to_lvgl_ui("music_lyrics", str);
    } else if (type == 2) {
        printf("artist: %s", str);
        bt_music_post_msg_to_lvgl_ui("music_artist", str);
    }
    if (type == 7) {
        ms_to_time(str, copy_len);
    }
#if TCFG_BT_SUPPORT_BIP == 1
    /*
         * 手机 App 播放时 title 正常但封面不更新, 怀疑原逻辑依赖 type==3
         * (专辑名回调) 而部分场景 bip_handler = 0x4 不走该分支;
         * 因此改为 title 或专辑名任一变化都请求封面。
         */
    if (type == 1) {
        static u8 music_id_1[255] = { 0 };
        static u16 music_id_1_len;
        if ((info != NULL) && (len != 0) && (len <= sizeof(music_id_1))) {
            /* 需同时比较长度和内容, 否则 "Best" -> "Best Hits" 这类前缀相同的会漏更新 */
            if ((len != music_id_1_len) || (memcmp(music_id_1, info, len) != 0)) {
                bt_music_request_album_pic();
            }
            memcpy(music_id_1, info, len);
            music_id_1_len = len;
        }
    }
    if (type == 3) {
        static u8 music_id_3[255] = { 0 };
        static u16 music_id_3_len;
        /* 收到乱码或超长数据(len 超缓冲)会越界触发 mmu 异常,
         * 这里统一限制长度, memcmp / memcpy 都在范围内操作 */
        if ((info != NULL) && (len != 0) && (len <= sizeof(music_id_3))) {
            /* 需同时比较长度和内容, 否则 "Best" -> "Best Hits" 这类前缀相同的会漏更新 */
            if ((len != music_id_3_len) || (memcmp(music_id_3, info, len) != 0)) {
                bt_music_request_album_pic();
            }
            memcpy(music_id_3, info, len);
            music_id_3_len = len;
        }
    }
#endif

    /*
     * 同一次 AVRCP GetPlayStatus 响应会连续回调两次 type=0：
     * 先歌曲总时长、后当前播放位置（两次 info 都是 NULL，见
     * avrcp_get_play_status_rsp）。两次背靠背到达，间隔远小于 100ms，
     * 这里先判定本次是不是"同一次响应里的第二次"，只有第二次才是
     * 当前位置；总时长那次要过滤掉，否则当前时间会先跳到总时长、
     * 进度条先冲到 100% 再跳回实际值。
     * 其它带 time 的类型（如 JL 扩展的 0x10/0x11）仍按当前位置处理。
     * 注意：time 为 0 的回调也要更新时间戳，否则下一次位置会被误判成总时长。
     */
    u8 is_position = 1;
    if (type == 0) {
        u32 now = sys_timer_get_ms();

        is_position = ((u32)(now - last_type0_tick) < BT_MUSIC_INFO_PAIR_WINDOW_MS) ? 1 : 0;
        last_type0_tick = now;
    }

    if ((time != 0) && is_position) {
        min = time / 1000 / 60;
        sec = time / 1000 - (min * 60);
        bt_music_post_msg_to_lvgl_ui("music_cur_time %4", time);
        printf("cur time %02d : %02d\n ", min, sec);
    }

    if (lrc_cb) {
        lrc_cb(type, time, info, len);
    }

}

static void bt_music_player_time_deal(void *priv)
{
    if (BT_STATUS_PLAYING_MUSIC == bt_get_connect_status()) {
        bt_cmd_prepare(USER_CTRL_AVCTP_OPID_GET_PLAY_TIME, 0, NULL);
    }
}
//播歌时配置为1
void bt_music_player_time_timer_deal(u8 en)
{
#if TCFG_BT_MUSIC_INFO_ENABLE
    if (en) {
        if (g_bt_hdl.get_music_player_timer == 0) {
            g_bt_hdl.get_music_player_timer  = sys_timer_add(NULL, bt_music_player_time_deal, 800);
        }
    } else {
        if (g_bt_hdl.get_music_player_timer) {
            sys_timer_del(g_bt_hdl.get_music_player_timer);
            g_bt_hdl.get_music_player_timer = 0;
        }
    }
#endif
}

/*----------------------------------------------------------------------------*/
/**@brief    蓝牙spp 协议数据 回调
   @param    packet_type:数据类型
  			 ch         :区分spp链路的连接号
			 packet     :数据缓存
			size        ：数据长度
   @return
   @note
*/
/*----------------------------------------------------------------------------*/
void spp_data_handler(u8 packet_type, u16 ch, u8 *packet, u16 size)
{
    switch (packet_type) {
    case 1:
        printf("---spp connect:%x\n", ch);
        break;
    case 2:
        printf("---spp disconnect:%x\n", ch);
        break;
    case 7:
        //puts("spp_rx:");
        //put_buf(packet,size);
#if AEC_DEBUG_ONLINE
        aec_debug_online(packet, size);
#endif

#if TCFG_USER_RSSI_TEST_EN
        int spp_get_rssi_handler(u8 * packet, u16 size);
        spp_get_rssi_handler(packet, size);
#endif
        break;
    }
}

/*----------------------------------------------------------------------------*/
/**@brief    蓝牙获取样机当前电量
   @param
   @return
   @note
*/
/*----------------------------------------------------------------------------*/
int bt_get_battery_value()
{
    //取消默认蓝牙定时发送电量给手机，需要更新电量给手机使用USER_CTRL_HFP_CMD_UPDATE_BATTARY命令
    /*电量协议的是0-9个等级，请比例换算*/
    return get_cur_battery_level();
}

/*----------------------------------------------------------------------------*/
/**@brief    蓝牙快速测试
   @param
   @return
   @note     样机和蓝牙测试盒链接开启快速测试，开启mic扩音功能，
   			 按键就播放按键音来检测硬件是否焊接正常
*/
/*----------------------------------------------------------------------------*/
void bt_fast_test_api(void)
{
    /*
     * 进入快速测试模式，用户根据此标志判断测试，
     * 如测试按键-开按键音  、测试mic-开扩音 、
     * 根据fast_test_mode根据改变led闪烁方式、关闭可发现可连接
     */
    puts("------------bt_fast_test_api---------\n");
    if (g_bt_hdl.fast_test_mode == 0) {
        g_bt_hdl.fast_test_mode = 1;
        audio_fast_mode_test();
    }
}


/*----------------------------------------------------------------------------*/
/**@brief    蓝牙模式样机被测试仪链接上的回调函数，把其他状态关闭
   @param
   @return
   @note
*/
/*----------------------------------------------------------------------------*/
void bt_dut_api(u8 param)
{
    printf("bt in dut \n");
    sys_auto_shut_down_disable();
#if TCFG_USER_TWS_ENABLE
    tws_cancle_all_noconn() ;
#endif

    if (g_bt_hdl.auto_connection_timer) {
        sys_timeout_del(g_bt_hdl.auto_connection_timer);
        g_bt_hdl.auto_connection_timer = 0;
    }

#if TCFG_BT_BLE_ADV_ENABLE
#if (CONFIG_BT_MODE == BT_NORMAL)
    bt_ble_adv_enable(0);
#endif
#endif
}

/*----------------------------------------------------------------------------*/
/**@brief    蓝牙模式进入定频状态
   @param
   @return
   @note     量产的时候可以通过按键等来触发进入定频状态，这时候蓝牙会在一个通道里
   			 发送信号,可以通过设置下面变量来设置定频的频点
		  	const int config_bredr_fcc_fix_fre = 0;
*/
/*----------------------------------------------------------------------------*/
void bt_fix_fre_api(u8 fre)
{
    bt_dut_api(0);
    bredr_fcc_init(BT_FRE, fre);
}


/*----------------------------------------------------------------------------*/
/**@brief    蓝牙模式进入定频测试接收发射
   @param      mode ：0 测试发射    1：测试接收
   			  mac_addr:测试设置的地址
			  fre：定频的频点   0=2402  1=2403
			  packet_type：数据包类型

				#define DH1_1        0
				#define DH3_1        1
				#define DH5_1        2
				#define DH1_2        3
				#define DH3_2        4
				#define DH5_2        5

			  payload：数据包内容  0x0000  0x0055 0x00aa 0x00ff
						0xffff:prbs9
			 payload_len：数据包长度，不可以超过包类型最大长度，0：底层按照最大包发送
			 pwr： 发送功率
   @return
   @note     量产的时候通过串口，发送设置的参数，设置发送接收的参数

   关闭定频接收发射测试
	void link_fix_txrx_disable();

	更新接收结果
	void bt_updata_fix_rx_result()

struct link_fix_rx_result {
    u32 rx_err_b;  //接收到err bit
    u32 rx_sum_b;  //接收到正确bit
    u32 rx_perr_p;  //接收到crc 错误 包数
    u32 rx_herr_p;  //接收到crc 以外其他错误包数
    u32 rx_invail_p; //接收到crc错误bit太多的包数，丢弃不统计到err bit中
};*/
/*----------------------------------------------------------------------------*/
void bt_fix_txrx_api(u8 mode, u8 *mac_addr, u8 fre, u8 packet_type, u16 payload)
{
    bt_dut_api(0);
    local_irq_disable();
    link_fix_txrx_disable();
    if (mode) {
        link_fix_rx_enable(mac_addr, fre, packet_type, 0xffff, 0, 9);
    } else {
        link_fix_tx_enable(mac_addr, fre, packet_type, 0xffff, 0, 9);
    }
    local_irq_enable();
}

void bt_updata_fix_rx_result()
{
    struct link_fix_rx_result fix_rx_result;
    link_fix_rx_update_result(&fix_rx_result);
    printf("err_b:%d sum_b:%d perr:%d herr_b:%d invaile:%d  \n",
           fix_rx_result.rx_err_b,
           fix_rx_result.rx_sum_b,
           fix_rx_result.rx_perr_p,
           fix_rx_result.rx_herr_p,
           fix_rx_result.rx_invail_p
          );
}

/*----------------------------------------------------------------------------*/
/**@brief  蓝牙event   退出dut模式
   @param
   @return
   @note
*/
/*----------------------------------------------------------------------------*/
void bt_bredr_exit_dut_mode()
{
    bredr_set_dut_enble(0, 1);
    clock_free("DUT");
}

/*----------------------------------------------------------------------------*/
/**@brief  蓝牙event   搜索结束
   @param
   @return
   @note
*/
/*----------------------------------------------------------------------------*/
void bt_hci_event_inquiry(struct bt_event *bt)
{
#if TCFG_USER_EMITTER_ENABLE
    /* if (g_bt_hdl.emitter_or_receiver == BT_EMITTER_EN) { */
    //以后扩展，暂时注释
    //emitter_search_stop();
    /* } */
#endif
}


void bt_discovery_and_connectable_using_loca_mac_addr(u8 inquiry_scan_en, u8 page_scan_en)
{
    u8 local_addr[6];

    bt_get_vm_mac_addr(local_addr);
    lmp_hci_write_local_address(local_addr);
    if (page_scan_en) {
        bt_cmd_prepare(USER_CTRL_WRITE_CONN_ENABLE, 0, NULL);
    }
    if (inquiry_scan_en) {
        bt_cmd_prepare(USER_CTRL_WRITE_SCAN_ENABLE, 0, NULL);
    }
}

/*----------------------------------------------------------------------------*/
/**@brief  蓝牙event链接断开,实际流程处理位于dual_conn.c中，此处预留做状态更新
   @param
   @return
   @note
*/
/*----------------------------------------------------------------------------*/
void bt_hci_event_disconnect(struct bt_event *bt)
{
    if (app_var.goto_poweroff_flag) {
        return;
    }

    printf("<<<<<<<<<<<<<<total_dev: %d>>>>>>>>>>>>>\n", bt_get_total_connect_dev());

#if TCFG_TEST_BOX_ENABLE
    if (testbox_get_ex_enter_dut_flag()) {
        bt_discovery_and_connectable_using_loca_mac_addr(1, 1);
        return;
    }

    if (testbox_get_status()) {
        bt_discovery_and_connectable_using_loca_mac_addr(0, 1);
        return;
    }
#endif
}

/*----------------------------------------------------------------------------*/
/**@brief  蓝牙event   链接超时
   @param
   @return
   @note    回链超时内没有连接上设备
*/
/*----------------------------------------------------------------------------*/
void bt_hci_event_connection_timeout(struct bt_event *bt)
{
#if TCFG_TEST_BOX_ENABLE
    if (testbox_get_ex_enter_dut_flag()) {
        bt_discovery_and_connectable_using_loca_mac_addr(1, 1);
        return;
    }
#endif
}


/*----------------------------------------------------------------------------*/
/**@brief  蓝牙event   获取sco状态
   @param
   @return
   @note
*/
/*----------------------------------------------------------------------------*/
u8 bt_sco_state(void)
{
    return g_bt_hdl.phone_call_dec_begin;
}

/*----------------------------------------------------------------------------*/
/**@brief  蓝牙weak函数重新定义，蓝牙获取到的电话本信息反馈给用户层
   @param
   @return
   @note
*/
/*----------------------------------------------------------------------------*/
void bt_phonebook_packet_handler(u8 type, const u8 *name, const u8 *number, const u8 *date)
{
    static u16 number_cnt = 0;
    printf("NO.%d:", number_cnt);
    number_cnt++;
    printf("type:%d ", type);
    if (type == 0xff) {
        number_cnt = 0;
    }
    if (name) {
        printf(" NAME:%s  ", name);
    }
    if (number) {
        printf("number:%s  ", number);
    }
    if (date) {
        printf("date:%s ", date);
    }
}

#if TCFG_BT_SUPPORT_BIP == 1&& 0//屏蔽掉功能转到UI内部处理
/*************************************************************************/
//			avrcp传输音乐图片
/*************************************************************************/
//配置
/* #define BIP_FILE_PATH  	"storage/sd0/C/musicbgp.jpg"//存储到sd卡 */
/* #define BIP_FILE_PATH  			"storage/virfat_flash/C/musicbgp.jpg"//存储到flash的ui资源区 */
/* #define BIP_FILE_PATH_TMP		"storage/virfat_flash/C/mbgtmp.jpg" */
#define BIP_FILE_PATH  			"storage/UI_FAT/C/musicbgp.jpg"//存储到flash的ui资源区
#define BIP_FILE_PATH_TMP		"storage/UI_FAT/C/mbgtmp.jpg"

#define BIP_FILE_NAME			"musicbgp.jpg"
enum {
    BIP_DATA_STATUS_START = 0X01,	//开始包
    BIP_DATA_STATUS_CONTINUE,		//继续包(中间包)
    BIP_DATA_STATUS_STOP,			//结束包
    BIP_DATA_STATUS_ERR,			//错误包，可能是不支持，或者音乐软件未打开
    BIP_DATA_STATUS_ERR_GET,			//重复获取
    BIP_DATA_STATUS_GET_NULL,			//上一个获取中，获取无图片歌曲
};
enum {
    BIP_FILE_STATUS_ERR,			//文件不存在
    BIP_FILE_STATUS_OK,				//文件存在
    BIP_FILE_STATUS_UPDATE,			//文件更新中
};
struct bip_file_info {
    FILE *fp; 						//文件句柄
    /* u8 en;							//是否使能 */
    volatile s8 file_status;		//文件状态
    void(*callback)(void);			//回调
};
volatile struct bip_file_info bip_file;
#define __bip_info (&bip_file)
u8 *bip_file_path_get()
{
    return (u8 *)BIP_FILE_PATH;
}
u8 *bip_file_tmp_path_get()
{
    return (u8 *)BIP_FILE_PATH_TMP;
}
u8 *bip_file_name_get()
{
    return (u8 *)BIP_FILE_NAME;
}
u8 bip_file_status_get()
{
    return __bip_info->file_status;
}
void bip_file_set_callback(void (*callback)(void))
{
    __bip_info->callback = callback;
}

/* ------------------------------------------------------------------------------------*/
/**
 * @brief bip_rx_data_handle	音乐图片数据回调
 *
 * @param packet	数据包内容
 * @param body_len	数据包长度
 * @param length	整个图片大小,只有ios支持在第一包返回
 * @param bip_data_status	数据状态
 */
/* ------------------------------------------------------------------------------------*/
void bip_rx_data_handle(u8 *packet, u16 body_len, u32 length, u8 bip_data_status)
{
    printf("<%s>status:%d\n", __func__, bip_data_status);
    switch (bip_data_status) {
    case BIP_DATA_STATUS_START: //收到第一包数据
        u8 *bit_file_path  = bip_file_tmp_path_get();
        printf("bip_file_path: %s\n", bit_file_path);
        //删除旧文件
        __bip_info->fp = fopen((const char *)bit_file_path, "r");
        if (__bip_info->fp) {
            __bip_info->file_status = BIP_FILE_STATUS_ERR;
            fdelete(__bip_info->fp);
            __bip_info->fp = NULL;
        }
        //新增文件
        __bip_info->fp = fopen((const char *)bit_file_path, "w+");
        if (__bip_info->fp) {
            __bip_info->file_status = BIP_FILE_STATUS_UPDATE;
            fwrite(packet, body_len, 1, __bip_info->fp);
        } else {
            printf("bip file open err\n");
        }
        break;
    case BIP_DATA_STATUS_CONTINUE: //收到文件数据
        if (__bip_info->fp) {
            fwrite(packet, body_len, 1, __bip_info->fp);
        } else {
            printf("bip file open err\n");
        }
        break;
    case BIP_DATA_STATUS_STOP: //收到结束命令
        if (__bip_info->fp) {
            fwrite(packet, body_len, 1, __bip_info->fp);
            fclose(__bip_info->fp);
            __bip_info->fp = NULL;
            __bip_info->file_status = BIP_FILE_STATUS_OK;
        } else {
            printf("bip file open err\n");
        }
        if (__bip_info->callback) {
            __bip_info->callback();
        }
        break;
    case BIP_DATA_STATUS_ERR:
        printf("BIP_DATA_STATUS_ERR");
        break;
    }
}
#endif

#endif /* #if TCFG_APP_BT_EN */
