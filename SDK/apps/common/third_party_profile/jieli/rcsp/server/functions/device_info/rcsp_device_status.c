#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".rcsp_device_status.data.bss")
#pragma data_seg(".rcsp_device_status.data")
#pragma const_seg(".rcsp_device_status.text.const")
#pragma code_seg(".rcsp_device_status.text")
#endif
#include "rcsp_device_status.h"
#include "rcsp_config.h"
#include "rcsp.h"
#include "rcsp_event.h"
#include "rcsp_device_info_func_common.h"
#include "rcsp_pc_func.h"
#include "ble_rcsp_server.h"
#include "rcsp_setting_opt.h"
#include "dev_manager.h"
#include "btstack/avctp_user.h"
#include "app_task.h"
#include "rcsp_misc_setting.h"
#include "rcsp_extra_flash_opt.h"
#include "JL_rcsp_api.h"
#include "JL_rcsp_attr.h"
#include "rcsp_functions/rcsp_config.h"
#include "rcsp_trace.h"
#include "adv_anc_voice.h"


#if RCSP_ADV_ANC_VOICE
#include "adv_anc_voice.h"
#endif

#include "adv_hearing_aid_setting.h"
#include "adv_ai_no_pick.h"
#include "adv_scene_noise_reduction.h"
#include "adv_wind_noise_detection.h"
#include "adv_voice_enhancement_mode.h"
#include "adv_1t2_setting.h"

#if RCSP_MODE && RCSP_DEVICE_STATUS_ENABLE

#if (defined(TCFG_AI_GLASSES_SPECIAL_ENABLE)) && TCFG_AI_GLASSES_SPECIAL_ENABLE
/* 智能眼镜: Bit1 音量按 3 通道(sys/media/call)独立处理 */
#include "audio_config.h"
#include "app_main.h"
#endif

#if (RCSP_MODE == RCSP_MODE_EARPHONE)
#include "event.h"
#endif

#if TCFG_APP_LINEIN_EN
#include "linein_dev.h"
#endif

#if TCFG_USER_TWS_ENABLE
#include "bt_tws.h"
#endif

#if TCFG_APP_FM_EMITTER_EN
#include "fm_emitter/fm_emitter_manage.h"
#endif

#define LOG_TAG_CONST       RCSP
#define LOG_TAG     		"[dev server]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#define ASSERT_SET_LEN(len, limit) 	\
									do{	\
										if(len >= limit){	\
										}else{				\
											return 0;   \
										}\
									}while(0);


#define ASSERT_SET_LEN_RETURN_NULL(len, limit) 	\
									do{	\
										if(len >= limit){	\
										}else{				\
											return;   \
										}\
									}while(0);

#define FUNCTION_UPDATE_MAX_LEN			(256)

#pragma pack(1)
struct _DEV_info {
    u8 status;
    u32 usb_handle;
    u32 sd0_handle;
    u32 sd1_handle;
    u32 flash_handle;
    u32 flash_handle_2;
    u32 nandflash_handle;
};
#pragma pack()
#pragma pack(1)
struct _DEV_info_sub {
    u8 status;
    u8 index;
    u32 handle;
};
struct dev_info_reuse {
    u8 type;
    u8 desc;
    u8 value;
};
#pragma pack()
#define DEV_INFO_DATA_OFF_STATUS			0
#define DEV_INFO_DATA_OFF_VERSION			1
#define DEV_INFO_DATA_OFF_LEN				2
#define DEV_INFO_DATA_OFF_STORAGE_TYPE		3
#define DEV_INFO_DATA_OFF_PAYLOAD			4
#define DEV_INFO_DATA_LEN_ONLINE		6
#define DEV_INFO_DATA_LEN_OFFLINE		2



typedef bool (*func_set)(void *priv, u8 *data, u16 len);
typedef u32(*func_get)(void *priv, u8 *buf, u16 buf_size, u32 mask);
static const func_set set_tab[FUNCTION_MASK_MAX] = {
    [BT_FUNCTION_MASK] = rcsp_bt_func_set,
#if (TCFG_APP_MUSIC_EN)
    [MUSIC_FUNCTION_MASK] = rcsp_music_func_set,
#endif
#if (TCFG_RTC_ENABLE && RCSP_APP_RTC_EN)
    [RTC_FUNCTION_MASK] = rcsp_rtc_func_set,
#endif
#if (TCFG_APP_LINEIN_EN && !SOUNDCARD_ENABLE)
    [LINEIN_FUNCTION_MASK] = rcsp_linein_func_set,
#endif
#if (TCFG_APP_FM_EN)
    [FM_FUNCTION_MASK] = rcsp_fm_func_set,
    [FMTX_FUNCTION_MASK] = NULL,
#endif
#if (TCFG_APP_PC_EN)
    [PC_FUNCTION_MASK] = rcsp_pc_func_set,
#endif
};

static const func_get get_tab[FUNCTION_MASK_MAX] = {
    [BT_FUNCTION_MASK] = rcsp_bt_func_get,
#if (TCFG_APP_MUSIC_EN)
    [MUSIC_FUNCTION_MASK] = rcsp_music_func_get,
#endif
#if (TCFG_RTC_ENABLE && RCSP_APP_RTC_EN)
    [RTC_FUNCTION_MASK] = rcsp_rtc_func_get,
#endif
#if (TCFG_APP_LINEIN_EN && !SOUNDCARD_ENABLE)
    [LINEIN_FUNCTION_MASK] = rcsp_linein_func_get,
#endif
#if (TCFG_APP_FM_EN)
    [FM_FUNCTION_MASK] = rcsp_fm_func_get,
    [FMTX_FUNCTION_MASK] = NULL,
#endif
#if (TCFG_APP_PC_EN)
    [PC_FUNCTION_MASK] = rcsp_pc_func_get,
#endif
};

static u8 _OpCode = 0;
static u8 _OpCode_SN = 0;

#if (defined(TCFG_AI_GLASSES_SPECIAL_ENABLE)) && TCFG_AI_GLASSES_SPECIAL_ENABLE
/* 智能眼镜: 三通道音量在"0x03 上报的 0~100 域(手机滑条)"与"本地节点档域
 * (Vol_SysTone/Vol_BtcCall/Vol_BtmMusic 的 cfg_level_max, 实测 16/15/100)"之间归一化。
 * 协议只向 App 提供一个最大音量(0x03, 取音乐节点=100), 无法表达三节点档位数不同,
 * 故在 RCSP 边界做换算, 让 App 始终按 0~100 交互, 到顶即本通道满档(不再"拖到 100 被夹回 15")。 */
static u8 rcsp_ai_glasses_vol_wire_to_local(u8 wire_vol, u16 local_max)
{
    u32 local;

    if (local_max == 0) {
        local_max = 1;
    }
    local = ((u32)wire_vol * local_max + 50) / 100; /* round */
    if (local > local_max) {
        local = local_max;
    }
    return (u8)local;
}

static u8 rcsp_ai_glasses_vol_local_to_wire(u16 local_vol, u16 local_max)
{
    u32 wire;

    if (local_max == 0) {
        local_max = 1;
    }
    if (local_vol > local_max) {
        local_vol = local_max;
    }
    wire = ((u32)local_vol * 100 + local_max / 2) / local_max; /* round */
    if (wire > 100) {
        wire = 100;
    }
    return (u8)wire;
}
#endif

static void common_function_attr_vol_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
#if (defined(TCFG_AI_GLASSES_SPECIAL_ENABLE)) && TCFG_AI_GLASSES_SPECIAL_ENABLE
    /* 智能眼镜: Bit1 音量 LTV Value = [sys系统音][media音乐][call通话], 3 通道独立设置。
     * 手机滑条按 0x03 上报的 0~100 域下发, 而 tone/call 节点本地满档只有
     * cfg_level_max(16/15 等), 域不同不能直接截断, 否则 100% 只到 16 且被夹回;
     * 这里把线上 0~100 按各通道本地满档换算后再写入(media 满档=100 退化为直通)。 */
    ASSERT_SET_LEN_RETURN_NULL(len, 3);
    u16 sys_max   = app_audio_volume_max_query(SysVol_TONE);
    u16 media_max = app_audio_volume_max_query(AppVol_BT_MUSIC);
    u16 call_max  = app_audio_volume_max_query(AppVol_BT_CALL);
    u8 sys_vol   = rcsp_ai_glasses_vol_wire_to_local(data[0], sys_max);
    u8 media_vol = rcsp_ai_glasses_vol_wire_to_local(data[1], media_max);
    u8 call_vol  = rcsp_ai_glasses_vol_wire_to_local(data[2], call_max);
    app_audio_set_volume(APP_AUDIO_STATE_WTONE, sys_vol, 1);
    app_audio_set_volume(APP_AUDIO_STATE_MUSIC, media_vol, 1);
    app_audio_set_volume(APP_AUDIO_STATE_CALL, call_vol, 1);
    u32 mask = BIT(attr);
    rcsp_msg_post(USER_MSG_RCSP_SET_VOL, 2, (int)priv, mask);
#else
    if (BT_CALL_HANGUP != bt_get_call_status()) {
        rcspModel->err_code = -1;
        return;
    }
    ASSERT_SET_LEN_RETURN_NULL(len, 1);
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_VOL_SETTING);
    if (setting_opt_hdl) {
        set_rcsp_opt_setting(setting_opt_hdl, data);
        u32 mask = BIT(attr);
        rcsp_msg_post(USER_MSG_RCSP_SET_VOL, 2, (int)priv, mask);
    }
#endif
}
static void common_function_attr_eq_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_EQ_SETTING);
    if (setting_opt_hdl) {
        set_rcsp_opt_setting(setting_opt_hdl, data);
        u32 mask = BIT(attr);
        rcsp_msg_post(USER_MSG_RCSP_SET_EQ_PARAM, 2, (int)priv, mask);
    }
}
static void common_function_attr_fmtx_freq_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
#if (TCFG_APP_FM_EMITTER_EN && TCFG_FM_EMITTER_INSIDE_ENABLE)
    ASSERT_SET_LEN_RETURN_NULL(len, 2);
    u16 freq = READ_BIG_U16(data);
    rcsp_msg_post(USER_MSG_RCSP_SET_FMTX_FREQ, 2, (int)priv, (int)freq);
#endif
}
static void common_function_attr_bt_emitter_sw_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    ASSERT_SET_LEN_RETURN_NULL(len, 1);
    rcspModel->emitter_sw = data[0];
    rcsp_msg_post(USER_MSG_RCSP_SET_BT_EMITTER_SW, 1, (int)priv);
}

extern void emitter_search_stop(u8 result);
static void common_function_attr_bt_emitter_connect_state_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    ASSERT_SET_LEN_RETURN_NULL(len, 7);
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    memcpy(rcspModel->emitter_con_addr, data + 1, 6);
    /* rcsp_msg_post(USER_MSG_RCSP_SET_BT_EMITTER_CONNECT_STATES, 2, (int)priv, (int)data[0]); */
    log_info("USER_MSG_RCSP_SET_BT_EMITTER_CONNECT_STATES, state = %d\n", data[0]);
    if (data[0]) {
#if TCFG_USER_EMITTER_ENABLE
        bt_search_stop();
#endif
        log_info_hexdump(rcspModel->emitter_con_addr, 6);
        bt_cmd_prepare(USER_CTRL_START_CONNEC_VIA_ADDR, 6, rcspModel->emitter_con_addr);
    } else {
        if (bt_get_curr_channel_state() != 0) {
            bt_cmd_prepare(USER_CTRL_A2DP_CMD_CLOSE, 0, NULL);
            bt_cmd_prepare(USER_CTRL_DISCONNECTION_HCI, 6, spp_remote_addr);
        }
    }
}

static void common_function_attr_high_low_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    if (BT_CALL_HANGUP != bt_get_call_status()) {
        rcspModel->err_code = -1;
        return;
    }

    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_HIGH_LOW_VOL);
    if (!set_setting_extra_handle(setting_opt_hdl, data, NULL)) {
        set_rcsp_opt_setting(setting_opt_hdl, NULL);
    }
    u32 mask = BIT(attr);
    rcsp_msg_post(USER_MSG_RCSP_SET_HIGH_LOW_VOL_PARAM, 2, (int)priv, mask);
}

static void common_function_attr_anc_voice_info_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
#if RCSP_ADV_ANC_VOICE
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    anc_voice_info_set(data, len);
#elif (defined TCFG_CSC_BT_APP) && TCFG_CSC_BT_APP
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    anc_voice_info_set(data, len);
#endif // RCSP_ADV_ANC_VOICE
}

static void common_function_attr_hearing_aid_setting_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
#if RCSP_ADV_ASSISTED_HEARING
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    deal_hearing_aid_setting(_OpCode, _OpCode_SN, data, 0, 1);
#endif // RCSP_ADV_ASSISTED_HEARING
}

static void common_function_attr_adaptive_noise_reduction_setting_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
#if RCSP_ADV_ADAPTIVE_NOISE_REDUCTION
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    log_info("SET RCSP_DEVICE_STATUS_ATTR_TYPE_ADAPTIVE_NOISE_REDUCTION\n");
    u8 *switch_adaptive_noise_reduction = data;
    if (*switch_adaptive_noise_reduction) {
        u8 *is_adaptive_noise_reduction_check = data + 1;
        if (*is_adaptive_noise_reduction_check) {
            // 重新检测
            set_adaptive_noise_reduction_reset();
        } else {
            // 开启自适应
            set_adaptive_noise_reduction_on();
        }
    } else {
        // 关闭自适应
        set_adaptive_noise_reduction_off();
    }
#endif
}

static void common_function_attr_ai_no_pick_setting_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
#if RCSP_ADV_AI_NO_PICK
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    log_info("SET RCSP_DEVICE_STATUS_ATTR_TYPE_AI_NO_PICK\n");
    u8 *ai_no_pick_func = data + 1;
    u8 *ai_no_pick_val = data + 2;
    if ((*ai_no_pick_func) == 0x00) {				// 开关智能免摘
        set_ai_no_pick_switch((*ai_no_pick_val) ? true : false);
    } else if ((*ai_no_pick_func) == 0x01) {		// 设置智能免摘敏感度
        set_ai_no_pick_sensitivity((*ai_no_pick_val));
    } else if ((*ai_no_pick_func) == 0x02) {		// 设置智能免摘启动后自动关闭时间
        set_ai_no_pick_auto_close_time((*ai_no_pick_val));
    }

#endif
}

static void common_function_attr_scene_noise_reduction_setting_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
#if RCSP_ADV_SCENE_NOISE_REDUCTION
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    log_info("SET RCSP_DEVICE_STATUS_ATTR_TYPE_SCENE_NOISE_REDUCTION\n");
    u8 *scene_noise_reduction_type = data + 1;
    set_scene_noise_reduction_type((RCSP_SCENE_NOISE_REDUCTION_TYPE)(*scene_noise_reduction_type));
#endif
}

static void common_function_attr_wind_noise_detection_setting_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
#if RCSP_ADV_WIND_NOISE_DETECTION
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    log_info("SET RCSP_DEVICE_STATUS_ATTR_TYPE_WIND_NOISE_DETECTION\n");
    u8 *wind_noise_detection_switch = data + 1;
    set_wind_noise_detection_switch((*wind_noise_detection_switch) ? true : false);
#endif
}

static void common_function_attr_voice_enhancement_mode_setting_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
#if RCSP_ADV_VOICE_ENHANCEMENT_MODE
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    log_info("SET RCSP_DEVICE_STATUS_ATTR_TYPE_VOICE_ENHANCEMENT_MODE\n");
    u8 *voice_enhancement_mode_switch = data + 1;
    set_voice_enhancement_mode_switch((*voice_enhancement_mode_switch) ? true : false);
#endif
}

static void common_function_attr_1t2_info_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
#if TCFG_RCSP_DUAL_CONN_ENABLE
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
#if TCFG_USER_TWS_ENABLE
    if (!get_bt_tws_connect_status()) {
        // 如果tws没有连接，则不允许设置
        rcspModel->err_code = 1;
        return;
    }
#endif
    log_info("SET RCSP_DEVICE_STATUS_ATTR_TYPE_1T2\n");
    log_info_hexdump(data, len);
    u8 *switch_1t2 = data + 1;
    u8 mac_addr[6] = {0};
    if (len >= 8) {
        memcpy(mac_addr, data + 2, 6);
    }
    if (ble_con_handle) {
        rcsp_set_1t2_switch((*switch_1t2) ? true : false, ble_con_handle, mac_addr);
    } else {
        rcsp_set_1t2_switch((*switch_1t2) ? true : false, ble_con_handle, spp_remote_addr);
    }
#endif
}

static void common_function_attr_misc_setting_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    if (BT_CALL_HANGUP != bt_get_call_status()) {
        rcspModel->err_code = -1;
        return;
    }
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_MISC_SETTING);
    if (setting_opt_hdl) {
        if (!set_setting_extra_handle(setting_opt_hdl, data, NULL)) {
            set_rcsp_opt_setting(setting_opt_hdl, data);
        } else {
            rcspModel->err_code = -1;
        }
    }
}

static void common_function_attr_color_led_setting_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_COLOR_LED_SETTING);
    if (setting_opt_hdl) {
        set_rcsp_opt_setting(setting_opt_hdl, data);
    }
}

static void common_function_attr_karaoke_eq_setting_set(void *priv, u8 attr, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return;
    }
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_KARAOKE_EQ_SETTING);
    if (setting_opt_hdl) {
        set_rcsp_opt_setting(setting_opt_hdl, data);
        u32 mask = BIT(attr);
        rcsp_msg_post(USER_MSG_RCSP_SET_EQ_PARAM, 2, (int)priv, mask);
    }
}

static const attr_set_func common_function_set_tab[RCSP_DEVICE_STATUS_ATTR_TYPE_MAX] = {
    [RCSP_DEVICE_STATUS_ATTR_TYPE_BATTERY 				          ] = NULL,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_VOL 					          ] = common_function_attr_vol_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_DEV_INFO 			          ] = NULL,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_ERROR_STATS			          ] = NULL,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_EQ_INFO				          ] = common_function_attr_eq_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_BS_FILE_TYPE			          ] = NULL,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_FUNCTION_MODE		          ] = NULL,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_COLOR_LED_SETTING_INFO 		  ] = common_function_attr_color_led_setting_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_FMTX_FREQ			          ] = common_function_attr_fmtx_freq_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_BT_EMITTER_SW		          ] = common_function_attr_bt_emitter_sw_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_BT_EMITTER_CONNECT_STATES      ] = common_function_attr_bt_emitter_connect_state_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_HIGH_LOW_SET			          ] = common_function_attr_high_low_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_PRE_FETCH_ALL_EQ_INFO 	      ] = NULL,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_ANC_VOICE	                  ] = common_function_attr_anc_voice_info_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_FETCH_ALL_ANC_VOICE            ] = NULL,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_PHONE_SCO_STATE_INFO 	      ] = NULL,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_MISC_SETTING_INFO 	      	  ] = common_function_attr_misc_setting_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_PRE_FETCH_KARAOKE_EQ_INFO	  ] = NULL,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_KARAOKE_EQ_SETTING_INFO 		  ] = common_function_attr_karaoke_eq_setting_set,
    // 缺一个声卡功能19
    [RCSP_DEVICE_STATUS_ATTR_TYPE_ASSISTED_HEARING               ] = common_function_attr_hearing_aid_setting_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_ADAPTIVE_NOISE_REDUCTION       ] = common_function_attr_adaptive_noise_reduction_setting_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_AI_NO_PICK                     ] = common_function_attr_ai_no_pick_setting_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_SCENE_NOISE_REDUCTION          ] = common_function_attr_scene_noise_reduction_setting_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_WIND_NOISE_DETECTION           ] = common_function_attr_wind_noise_detection_setting_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_VOICE_ENHANCEMENT_MODE         ] = common_function_attr_voice_enhancement_mode_setting_set,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_1T2         					 ] = common_function_attr_1t2_info_set,
};


static u32 common_function_attr_battery_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    extern u8 get_vbat_percent(void);
    u8 vbat = get_vbat_percent();
    rlen = add_one_attr(buf, buf_size, offset, attr, &vbat, sizeof(vbat));
    return rlen;
}
static u32 common_function_attr_vol_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if (defined(TCFG_AI_GLASSES_SPECIAL_ENABLE)) && TCFG_AI_GLASSES_SPECIAL_ENABLE
    /* 智能眼镜: Bit1 音量 LTV Value = [sys系统音][media音乐][call通话], 3 字节一次上报。
     * app_var 里存的是本地档域(媒体 0~100, tone/call 0~cfg_level_max), 需按各通道
     * 本地满档换算回 0x03 上报的 0~100 域, App 才与滑条位置一致(media 退化为直通)。 */
    u8 vol_buf[3];
    u16 sys_max   = app_audio_volume_max_query(SysVol_TONE);
    u16 media_max = app_audio_volume_max_query(AppVol_BT_MUSIC);
    u16 call_max  = app_audio_volume_max_query(AppVol_BT_CALL);
    vol_buf[0] = rcsp_ai_glasses_vol_local_to_wire(app_var.wtone_volume, sys_max);    /* 系统提示音音量 */
    vol_buf[1] = rcsp_ai_glasses_vol_local_to_wire(app_var.music_volume, media_max);  /* 媒体(A2DP)音乐音量 */
    vol_buf[2] = rcsp_ai_glasses_vol_local_to_wire(app_var.call_volume, call_max);    /* HFP 通话音量 */
    rlen = add_one_attr(buf, buf_size, offset, attr, vol_buf, sizeof(vol_buf));
#else
    if (BT_CALL_HANGUP != bt_get_call_status()) {
        return 0;
    }
    u8 cur_vol;
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_VOL_SETTING);
    if (setting_opt_hdl) {
        get_rcsp_opt_setting(setting_opt_hdl, (u8 *)&cur_vol);
        rlen = add_one_attr(buf, buf_size, offset, attr, &cur_vol, sizeof(cur_vol));
    }
#endif
    return rlen;
}
static u32 common_function_attr_dev_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    struct RcspModel *rcspModel = (struct RcspModel *) priv;
#if RCSP_MODE != RCSP_MODE_EARPHONE
#if !TCFG_NANDFLASH_DEV_ENABLE//norflash 使用旧协议

    struct _DEV_info dev_info = {0};
    if (dev_manager_get_root_path_by_logo("udisk0")) {
        log_info("dev [udisk0] online\n");
        dev_info.status |= BIT(RCSPDevMapUDISK);
        dev_info.usb_handle |= app_htonl((u32)RCSPDevMapUDISK);
    }

    if (dev_manager_get_root_path_by_logo("sd0")) {
        log_info("dev [sd0] online\n");
        dev_info.status |= BIT(RCSPDevMapSD0);
        dev_info.sd0_handle |= app_htonl((u32)RCSPDevMapSD0);
    }

    if (dev_manager_get_root_path_by_logo("sd1")) {
        log_info("dev [sd1] online\n");
        dev_info.status |= BIT(RCSPDevMapSD1);
        dev_info.sd1_handle = app_htonl((u32)RCSPDevMapSD1);
    }

    if (rcspModel->file_transfer_mode && dev_manager_get_root_path_by_logo("virfat_flash")) {
        log_info("dev [virfat_flash] online\n");
        dev_info.status |= BIT(RCSPDevMapFLASH);
        dev_info.flash_handle = app_htonl((u32)RCSPDevMapFLASH);
    }
#if (defined  TCFG_NANDFLASH_UI_FAT_ENABLE&&TCFG_NANDFLASH_UI_FAT_ENABLE )
    if (rcspModel->file_transfer_mode && dev_manager_get_root_path_by_logo(TCFG_NANDFLASH_UI_FAT_LOGO)) {
        log_info("dev [ui_fat] online\n");
        dev_info.status |= BIT(RCSPDevMapFLASH);
        dev_info.flash_handle = app_htonl((u32)RCSPDevMapFLASH);
    }
#endif
#if (defined TCFG_NANDFLASH_FAT_ENABLE && TCFG_NANDFLASH_FAT_ENABLE)
    if (rcspModel->file_transfer_mode && dev_manager_get_root_path_by_logo(TCFG_NANDFLASH_FAT_ROOT)) {
        printf("dev [fat_nand] online\n");
        dev_info.status |= BIT(RCSPDevMapNANDFLASH);
        dev_info.nandflash_handle = app_htonl((u32)RCSPDevMapNANDFLASH);
    }
#endif

    if (rcspModel->file_trans_nor_fat && dev_manager_get_root_path_by_logo("fat_nor")) {
        printf("dev [fat_nor] online\n");
        dev_info.status |= BIT(RCSPDevMapFLASH_2);
        dev_info.flash_handle_2 = app_htonl((u32)RCSPDevMapFLASH_2);
    }

#if TCFG_APP_LINEIN_EN
    if (linein_is_online()) {
        dev_info.status |= BIT(RCSPDevMapAUX);
    }
#endif
    rlen = add_one_attr(buf, buf_size, offset, attr, (u8 *)&dev_info, sizeof(dev_info));
#else//nandflash 使用新协议

    u8 data_buf[4 + 7 * 6 + 3]; //head(4)+max_device_num(7)*device_info(6)+end(3);
    data_buf[DEV_INFO_DATA_OFF_STATUS] = 0xff;		//标识
    data_buf[DEV_INFO_DATA_OFF_VERSION] = 0x0;		//当前版本
    data_buf[DEV_INFO_DATA_OFF_STORAGE_TYPE] = 1;	//type1 - 设备信息
    int data_off = DEV_INFO_DATA_OFF_PAYLOAD;
    struct _DEV_info_sub dev_info = {0};
    if (dev_manager_get_root_path_by_logo("udisk0")) {
        printf("dev [udisk0] online\n");
        dev_info.status = 1;
        dev_info.index = RCSPDevMapUDISK;
        dev_info.handle = app_htonl((u32)RCSPDevMapUDISK);
        memcpy(data_buf + data_off, & dev_info, DEV_INFO_DATA_LEN_ONLINE);
        data_off += DEV_INFO_DATA_LEN_ONLINE;
    } else {
        //不在线设备信息可以缺省
        /* dev_info.status = 0; */
        /* dev_info.index = RCSPDevMapUDISK; */
        /* memcpy(data_buf + data_off, & dev_info,DEV_INFO_DATA_LEN_OFFLINE); */
        /* data_off += DEV_INFO_DATA_LEN_OFFLINE; */
    }
    if (dev_manager_get_root_path_by_logo("sd0")) {
        printf("dev [sd0] online\n");
        dev_info.status = 1;
        dev_info.index = RCSPDevMapSD0;
        dev_info.handle = app_htonl((u32)RCSPDevMapSD0);
        memcpy(data_buf + data_off, & dev_info, DEV_INFO_DATA_LEN_ONLINE);
        data_off += DEV_INFO_DATA_LEN_ONLINE;
    }

    if (dev_manager_get_root_path_by_logo("sd1")) {
        printf("dev [sd1] online\n");
        dev_info.status = 1;
        dev_info.index = RCSPDevMapSD1;
        dev_info.handle = app_htonl((u32)RCSPDevMapSD1);
        memcpy(data_buf + data_off, & dev_info, DEV_INFO_DATA_LEN_ONLINE);
        data_off += DEV_INFO_DATA_LEN_ONLINE;
    }

    if (rcspModel->file_transfer_mode && dev_manager_get_root_path_by_logo("virfat_flash")) {
        printf("dev [virfat_flash] online\n");
        dev_info.status = 1;
        dev_info.index = RCSPDevMapFLASH;
        dev_info.handle = app_htonl((u32)RCSPDevMapFLASH);
        memcpy(data_buf + data_off, & dev_info, DEV_INFO_DATA_LEN_ONLINE);
        data_off += DEV_INFO_DATA_LEN_ONLINE;
    }
#if (defined  TCFG_NANDFLASH_UI_FAT_ENABLE&&TCFG_NANDFLASH_UI_FAT_ENABLE )
    if (rcspModel->file_transfer_mode && dev_manager_get_root_path_by_logo(TCFG_NANDFLASH_UI_FAT_LOGO)) {
        printf("dev [ui_fat] online\n");
        dev_info.status = 1;
        dev_info.index = RCSPDevMapFLASH;
        dev_info.handle = app_htonl((u32)RCSPDevMapFLASH);
        memcpy(data_buf + data_off, & dev_info, DEV_INFO_DATA_LEN_ONLINE);
        data_off += DEV_INFO_DATA_LEN_ONLINE;
    }
#endif
#if (defined TCFG_NANDFLASH_FAT_ENABLE && TCFG_NANDFLASH_FAT_ENABLE)
    if (rcspModel->file_transfer_mode && dev_manager_get_root_path_by_logo(TCFG_NANDFLASH_FAT_ROOT)) {
        printf("dev [fat_nand] online\n");
        dev_info.status = 1;
        dev_info.index = RCSPDevMapNANDFLASH;
        dev_info.handle = app_htonl((u32)RCSPDevMapNANDFLASH);
        memcpy(data_buf + data_off, & dev_info, DEV_INFO_DATA_LEN_ONLINE);
        data_off += DEV_INFO_DATA_LEN_ONLINE;
    }
#endif
    struct dev_info_reuse reuse = {
        .type = 2, //type 2 -- 复用信息
        .desc = 2,
        .value = 0,
    };
    memcpy(data_buf + data_off, &reuse, sizeof(struct dev_info_reuse));
    data_off += sizeof(struct dev_info_reuse);
    data_buf[DEV_INFO_DATA_OFF_LEN] = data_off - DEV_INFO_DATA_OFF_STORAGE_TYPE - sizeof(struct dev_info_reuse);
    /* printf("%s %d ",__func__,data_off); */
    /* put_buf(data_buf,data_off); */
    rlen = add_one_attr(buf, buf_size, offset, attr, (u8 *)data_buf, data_off);
#endif
#endif
    return rlen;
}
static u32 common_function_attr_error_states_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    return rlen;
}

static u32 common_function_attr_pre_fetch_all_eq_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    /*彩屏仓不需要回复这个eq信息*/
#if (defined TCFG_CSC_BT_APP) && (!TCFG_CSC_BT_APP)
    u8 eq_pre_fetch_info[1  +  20  + (1 + 10) * 10] = {0}; // num + freq + all_gain_of_eq [max]
    u16 eq_per_fetch_size = sizeof(eq_pre_fetch_info);
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_EQ_SETTING);
    if (setting_opt_hdl) {
        eq_per_fetch_size = get_setting_extra_handle(setting_opt_hdl, eq_pre_fetch_info, &eq_per_fetch_size);
        if (eq_per_fetch_size) {
            rlen = add_one_attr(buf, buf_size, offset, attr, eq_pre_fetch_info, eq_per_fetch_size);
        }
    }
#endif
    return rlen;
}

static u32 common_function_attr_anc_voice_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if RCSP_ADV_ANC_VOICE
    u8 anc_info[9] = {0};
    anc_voice_info_get(anc_info, sizeof(anc_info));
    rlen = add_one_attr(buf, buf_size, offset, attr, anc_info, sizeof(anc_info));
#elif (defined TCFG_CSC_BT_APP) && TCFG_CSC_BT_APP
    u8 anc_info[9] = {0};
    anc_voice_info_get(anc_info, sizeof(anc_info));
    rlen = add_one_attr(buf, buf_size, offset, attr, anc_info, sizeof(anc_info));
#endif // RCSP_ADV_ANC_VOICE
    return rlen;
}

static u32 common_function_attr_anc_voice_info_fetch_all_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if RCSP_ADV_ANC_VOICE
    u8 anc_fetch_all_info[28] = {0};
    anc_voice_info_fetch_all_get(anc_fetch_all_info, sizeof(anc_fetch_all_info));
    rlen = add_one_attr(buf, buf_size, offset, attr, anc_fetch_all_info,  sizeof(anc_fetch_all_info));
#elif (defined TCFG_CSC_BT_APP) && TCFG_CSC_BT_APP
    u8 anc_fetch_all_info[28] = {0};
    anc_voice_info_fetch_all_get(anc_fetch_all_info, sizeof(anc_fetch_all_info));
    rlen = add_one_attr(buf, buf_size, offset, attr, anc_fetch_all_info,  sizeof(anc_fetch_all_info));
#endif // RCSP_ADV_ANC_VOICE
    return rlen;
}

static u32 common_function_attr_phone_sco_state_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    u8 phone_state = 0;
    if (BT_CALL_HANGUP != bt_get_call_status()) {
        phone_state = 1;
    }
    rlen = add_one_attr(buf, buf_size, offset, attr, &phone_state, sizeof(phone_state));
    return rlen;
}

static u32 common_function_attr_eq_param_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    u8 eq_info[11] = {0};
    u16 eq_info_size = sizeof(eq_info);
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_EQ_SETTING);
    if (setting_opt_hdl) {
        eq_info_size = get_setting_extra_handle(setting_opt_hdl, eq_info, &eq_info_size);
        if (eq_info_size) {
            rlen = add_one_attr(buf, buf_size, offset, attr, eq_info, eq_info_size);
        }
    }
    return rlen;
}

static u32 common_function_attr_bs_file_type(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if RCSP_FILE_OPT
    /* log_info("%s\n", rcsp_browser_file_ext()); */
    rlen = add_one_attr(buf, buf_size, offset, attr, (u8 *)rcsp_browser_file_ext(), rcsp_browser_file_ext_size());
#endif
    return rlen;
}
static u32 common_function_attr_function_mode_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    struct RcspModel *rcspModel = (struct RcspModel *) priv;
    rlen = add_one_attr(buf, buf_size, offset, attr, &rcspModel->cur_app_mode, sizeof(rcspModel->cur_app_mode));
    return rlen;
}
static u32 common_function_attr_fmtx_freq_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if (TCFG_APP_FM_EMITTER_EN && TCFG_FM_EMITTER_INSIDE_ENABLE)
    u16 freq = fm_emitter_manage_get_fre();
    log_info("freq %d\n", freq);
    freq = app_htons(freq);
    rlen = add_one_attr(buf, buf_size, offset, attr, (u8 *)&freq, sizeof(freq));
#endif
    return rlen;
}
static u32 common_function_attr_bt_emitter_sw_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return 0;
    }
    u32 rlen = 0;
    u8 sw = rcspModel->emitter_sw;
    rlen = add_one_attr(buf, buf_size, offset,  attr, &sw, 1);
    return rlen;
}
static u32 common_function_attr_bt_emitter_connect_state_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return 0;
    }

    u32 rlen = 0;
    u8 send_buf[7] = {0};
    /* if(rcspModel->emitter_sw) */
    {
        send_buf[0] = rcspModel->emitter_bt_state;
        memcpy(send_buf + 1, rcspModel->emitter_con_addr, 6);
    }
    log_info("stata = %d\n", send_buf[0]);
    log_info_hexdump(send_buf + 1, 6);
    rlen = add_one_attr(buf, buf_size, offset,  attr, send_buf, sizeof(send_buf));
    return rlen;
}
static u32 common_function_attr_high_low_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    u8 data[8] = {0};
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_HIGH_LOW_VOL);
    if (setting_opt_hdl) {
        u8 size = get_setting_extra_handle(setting_opt_hdl, data, NULL);
        if (size) {
            rlen = add_one_attr(buf, buf_size, offset, attr, data, size);
        }
    }

    return rlen;
}

static u32 common_function_attr_misc_setting_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    u32 data_len = rcsp_get_misc_setting_data_len();
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_MISC_SETTING);
    if (data_len && setting_opt_hdl) {
        u8 *misc_data = zalloc(data_len);
        data_len = get_rcsp_opt_setting(setting_opt_hdl, misc_data);
        rlen = add_one_attr(buf, buf_size, offset, attr, misc_data, data_len);
        if (misc_data) {
            free(misc_data);
        }
    }
    return rlen;
}

static u32 common_function_attr_color_led_setting_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if (RCSP_ADV_COLOR_LED_SET_ENABLE)
    u32 data_len = rcsp_get_color_led_setting_data_len();
    u8 color_led_data[data_len];

    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_COLOR_LED_SETTING);
    if (setting_opt_hdl) {
        get_rcsp_opt_setting(setting_opt_hdl, color_led_data);
        rlen = add_one_attr(buf, buf_size, offset, attr, color_led_data, data_len);
    }
#endif
    return rlen;
}

static u32 common_function_attr_karaoke_eq_setting_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    u8 karaoke_eq_info[9] = {0};
    u16 karaoke_eq_size = sizeof(karaoke_eq_info);
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_KARAOKE_EQ_SETTING);
    if (setting_opt_hdl) {
        karaoke_eq_size = get_setting_extra_handle(setting_opt_hdl, karaoke_eq_info, &karaoke_eq_size);
        if (karaoke_eq_size) {
            rlen = add_one_attr(buf, buf_size, offset, attr, karaoke_eq_info, karaoke_eq_size);
        }
    }
    return rlen;
}

static u32 common_function_attr_dha_fitting_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if (RCSP_ADV_ASSISTED_HEARING)
    u8 dha_fitting_data[3 + 2 + 2 * DHA_FITTING_CHANNEL_MAX] = {0};
    get_dha_fitting_info(dha_fitting_data);
    rlen += add_one_attr(buf, buf_size, offset, attr, dha_fitting_data, sizeof(dha_fitting_data));
#endif
    return rlen;
}

static u32 common_function_attr_adaptive_noise_reduction_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if RCSP_ADV_ADAPTIVE_NOISE_REDUCTION
    u8 adaptive_noise_reduction_info[3] = {0};
    // 获取自适应降噪开关
    if (get_adaptive_noise_reduction_switch() != 0) {
        // 开启
        adaptive_noise_reduction_info[0] = 0x01;
    }
    // 获取设置自适应降噪状态
    if (get_adaptive_noise_reduction_reset_status() != 0) {
        // 设置中
        adaptive_noise_reduction_info[1] = 0x01;
    }
    // 获取设置自适应降噪结果
    if (get_adaptive_noise_reduction_reset_result() != 0) {
        // 设置中
        adaptive_noise_reduction_info[2] = 0x01;
    }
    rlen += add_one_attr(buf, buf_size, offset, attr, adaptive_noise_reduction_info, sizeof(adaptive_noise_reduction_info));
#endif
    return rlen;
}

static u32 common_function_attr_ai_no_pick_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if RCSP_ADV_AI_NO_PICK
    u8 ai_no_pick_info[5] = {0};
    ai_no_pick_info[1] = 0xff;	// 获取智能免摘全部数据
    ai_no_pick_info[2] = get_ai_no_pick_switch() ? 0x01 : 0x00;
    ai_no_pick_info[3] = get_ai_no_pick_sensitivity();
    ai_no_pick_info[4] = get_ai_no_pick_auto_close_time();
    rlen += add_one_attr(buf, buf_size, offset, attr, ai_no_pick_info, sizeof(ai_no_pick_info));
#endif
    return rlen;
}

static u32 common_function_attr_scene_noise_reduction_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if RCSP_ADV_SCENE_NOISE_REDUCTION
    u8 scene_noise_reduction_info[2] = {0};
    scene_noise_reduction_info[1] = get_scene_noise_reduction_type();
    rlen += add_one_attr(buf, buf_size, offset, attr, scene_noise_reduction_info, sizeof(scene_noise_reduction_info));
#endif
    return rlen;
}

static u32 common_function_attr_wind_noise_detection_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if RCSP_ADV_WIND_NOISE_DETECTION
    u8 wind_noise_detection_info[2] = {0};
    wind_noise_detection_info[1] = get_wind_noise_detection_switch() ? 0x01 : 0x00;
    rlen += add_one_attr(buf, buf_size, offset, attr, wind_noise_detection_info, sizeof(wind_noise_detection_info));
#endif
    return rlen;
}

static u32 common_function_attr_voice_enhancement_mode_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if RCSP_ADV_VOICE_ENHANCEMENT_MODE
    u8 voice_enhancement_mode_info[2] = {0};
    voice_enhancement_mode_info[1] = get_voice_enhancement_mode_switch() ? 0x01 : 0x00;
    rlen += add_one_attr(buf, buf_size, offset, attr, voice_enhancement_mode_info, sizeof(voice_enhancement_mode_info));
#endif
    return rlen;
}

static u32 common_function_attr_1t2_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
#if TCFG_RCSP_DUAL_CONN_ENABLE
    u8 info_1t2[2] = {0};
    info_1t2[1] = rcsp_get_1t2_switch() ? 0x01 : 0x00;
    rlen += add_one_attr(buf, buf_size, offset, attr, info_1t2, sizeof(info_1t2));
#endif
    return rlen;
}

static u32 common_function_attr_karaoke_pre_fetch_eq_setting_info_get(void *priv, u8 attr, u8 *buf, u16 buf_size, u32 offset)
{
    u32 rlen = 0;
    u8 karaoke_eq_pre_fetch_info[1 + 8 * 2] = {0}; // num + freq * 2
    u16 karaoke_eq_pre_fetch_size = sizeof(karaoke_eq_pre_fetch_info);
    RCSP_SETTING_OPT *setting_opt_hdl = get_rcsp_setting_opt_hdl(ATTR_TYPE_KARAOKE_EQ_SETTING);
    if (setting_opt_hdl) {
        karaoke_eq_pre_fetch_size = get_setting_extra_handle(setting_opt_hdl, karaoke_eq_pre_fetch_info, &karaoke_eq_pre_fetch_size);
        if (karaoke_eq_pre_fetch_size) {
            rlen = add_one_attr(buf, buf_size, offset, attr, karaoke_eq_pre_fetch_info, karaoke_eq_pre_fetch_size);
        }
    }
    return rlen;
}

static const attr_get_func target_common_function_get_tab[RCSP_DEVICE_STATUS_ATTR_TYPE_MAX] = {
    [RCSP_DEVICE_STATUS_ATTR_TYPE_BATTERY 				          ] = common_function_attr_battery_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_VOL 					          ] = common_function_attr_vol_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_DEV_INFO 			          ] = common_function_attr_dev_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_ERROR_STATS			          ] = NULL,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_EQ_INFO				          ] = common_function_attr_eq_param_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_BS_FILE_TYPE			          ] = common_function_attr_bs_file_type,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_FUNCTION_MODE		          ] = common_function_attr_function_mode_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_COLOR_LED_SETTING_INFO 		  ] = common_function_attr_color_led_setting_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_FMTX_FREQ			          ] = common_function_attr_fmtx_freq_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_BT_EMITTER_SW		          ] = common_function_attr_bt_emitter_sw_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_BT_EMITTER_CONNECT_STATES      ] = common_function_attr_bt_emitter_connect_state_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_HIGH_LOW_SET			          ] = common_function_attr_high_low_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_PRE_FETCH_ALL_EQ_INFO 	      ] = common_function_attr_pre_fetch_all_eq_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_ANC_VOICE                      ] = common_function_attr_anc_voice_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_FETCH_ALL_ANC_VOICE            ] = common_function_attr_anc_voice_info_fetch_all_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_PHONE_SCO_STATE_INFO 	      ] = common_function_attr_phone_sco_state_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_MISC_SETTING_INFO 	      	  ] = common_function_attr_misc_setting_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_PRE_FETCH_KARAOKE_EQ_INFO	  ] = common_function_attr_karaoke_pre_fetch_eq_setting_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_KARAOKE_EQ_SETTING_INFO 		  ] = common_function_attr_karaoke_eq_setting_info_get,
    // 缺一个声卡功能19
    [RCSP_DEVICE_STATUS_ATTR_TYPE_ASSISTED_HEARING               ] = common_function_attr_dha_fitting_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_ADAPTIVE_NOISE_REDUCTION       ] = common_function_attr_adaptive_noise_reduction_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_AI_NO_PICK                     ] = common_function_attr_ai_no_pick_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_SCENE_NOISE_REDUCTION          ] = common_function_attr_scene_noise_reduction_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_WIND_NOISE_DETECTION           ] = common_function_attr_wind_noise_detection_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_VOICE_ENHANCEMENT_MODE         ] = common_function_attr_voice_enhancement_mode_info_get,
    [RCSP_DEVICE_STATUS_ATTR_TYPE_1T2         					 ] = common_function_attr_1t2_info_get,
};



static bool rcsp_common_function_set(void *priv, u8 OpCode, u8 OpCode_SN, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    log_info("rcsp_common_function_set\n");
    struct RcspModel *rcspModel = (struct RcspModel *)priv;
    if (rcspModel == NULL) {
        return false;
    }
    _OpCode = OpCode;
    _OpCode_SN = OpCode_SN;
    log_info_hexdump(data, len);
    attr_set(priv, data, len, common_function_set_tab, RCSP_DEVICE_STATUS_ATTR_TYPE_MAX, ble_con_handle, spp_remote_addr);
    if (rcspModel->err_code) {
        rcspModel->err_code = 0;
        return false;
    }
    return true;
}

static u32 rcsp_common_function_get(void *priv, u8 *buf, u16 buf_size, u32 mask)
{
    log_info("rcsp_common_function_get, mask = %x\n", mask);
    return attr_get(priv, buf, buf_size, target_common_function_get_tab, RCSP_DEVICE_STATUS_ATTR_TYPE_MAX, mask);
}

// 设备状态更改
bool rcsp_device_status_set(void *priv, u8 OpCode, u8 OpCode_SN, u8 function, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    if (function >= FUNCTION_MASK_MAX) {
        if (function == COMMON_FUNCTION) {
            return rcsp_common_function_set(priv, OpCode, OpCode_SN, data, len, ble_con_handle, spp_remote_addr);
        } else {
            return false;
        }
    }

    func_set func = set_tab[function];
    if (func) {
        return func(priv, data, len);
    }

    return false;
}

// 获取设备状态
u32 rcsp_device_status_get(void *priv, u8 function, u8 *data, u16 len, u8 *buf, u16 buf_size)
{
    ASSERT_SET_LEN(len, 4);
    u32 mask = READ_BIG_U32(data);
    if (function >= FUNCTION_MASK_MAX) {
        if (function == COMMON_FUNCTION) {
            return rcsp_common_function_get(priv, buf, buf_size, mask);
        } else {
            return 0;
        }
    }

    func_get func = get_tab[function];
    if (func) {
        return func(priv, buf, buf_size, mask);
    }
    return 0;
}

// 设备状态更改
bool rcsp_device_status_cmd_set(void *priv, u8 OpCode, u8 OpCode_SN, u8 function, u8 *data, u16 len, u16 ble_con_handle, u8 *spp_remote_addr)
{
    if (COMMON_FUNCTION == function) {
        // 模式切换
        rcsp_msg_post(USER_MSG_RCSP_MODE_SWITCH, 2, (int)priv, (int)data[0]);
        return true;
    }
    return rcsp_device_status_set(priv, OpCode, OpCode_SN, function, data, len, ble_con_handle, spp_remote_addr);
}

// 设备状态更改
void rcsp_device_status_update(u8 function, u32 mask)
{
    struct RcspModel *rcspModel = rcsp_handle_get();
    if (rcspModel == NULL || 0 == JL_rcsp_get_auth_flag()) {
        return;
    }
    u32 rlen = 0;
    u8 *buf = zalloc(FUNCTION_UPDATE_MAX_LEN);
    if (buf == NULL) {
        log_error("no ram err!!\n");
        return;
    }
    buf[0] = function;
    if (function >= FUNCTION_MASK_MAX) {
        if (function == COMMON_FUNCTION) {
            rlen = attr_get((void *)rcspModel, buf + 1, FUNCTION_UPDATE_MAX_LEN - 1, target_common_function_get_tab, RCSP_DEVICE_STATUS_ATTR_TYPE_MAX, mask);
        }
    } else {
        func_get func = get_tab[function];
        if (func) {
            rlen = func(rcspModel, buf + 1, FUNCTION_UPDATE_MAX_LEN - 1, mask);
        }
    }
    if (rlen) {
        /* 定位"推送是否发出、推的是哪个功能/属性": App 侧收到但未消费时, 用于区分发送端与接收端 */
        printf("[RCSP] push function=0x%02x mask=0x%08x len=%u\n",
               function, (unsigned int)mask, (unsigned int)(rlen + 1));
#if RCSP_CMD_TRACE_EN
        /* 抓包: 设备主动 0x09 自动上报(音量/电量等状态变化)。buf[0]=function, 其后为各 attr LTV */
        rcsp_trace_frame("-->", "TX SYSINFO_PUSH", JL_OPCODE_SYS_INFO_AUTO_UPDATE, 0, 0, buf, rlen + 1);
#endif
        JL_CMD_send(JL_OPCODE_SYS_INFO_AUTO_UPDATE, buf, rlen + 1, JL_NOT_NEED_RESPOND, 0, NULL);
    } else {
        /* attr_get 未产出任何属性: 常见于非音乐任务或 mask 未命中, 空包不会发到对端 */
        printf("[RCSP] push empty function=0x%02x mask=0x%08x\n",
               function, (unsigned int)mask);
    }
    free(buf);
}

#if (defined(TCFG_AI_GLASSES_SPECIAL_ENABLE)) && TCFG_AI_GLASSES_SPECIAL_ENABLE
// 智能眼镜: 设备本地音量变化(按键/AVRCP/HFP VGS)后, 主动 0x09 上报 3 通道音量
void rcsp_ai_glasses_vol_update(void)
{
    rcsp_device_status_update(COMMON_FUNCTION, BIT(RCSP_DEVICE_STATUS_ATTR_TYPE_VOL));
}
#endif

// PC从机模式在线状态推送(3.3.1.8 Bit2): 进入/退出 PC 模式时上报
void rcsp_pc_online_status_update(void)
{
    rcsp_device_status_update(PC_FUNCTION_MASK, BIT(PC_INFO_ATTR_ONLINE_STATUS));
}

void rcsp_update_bt_emitter_connect_state(u8 state, u8 *addr)
{
    struct RcspModel *rcspModel = rcsp_handle_get();
    if (rcspModel == NULL) {
        return;
    }
    rcspModel->emitter_bt_state = state;
    memcpy(rcspModel->emitter_con_addr, addr, 6);
    rcsp_device_status_update(COMMON_FUNCTION, BIT(RCSP_DEVICE_STATUS_ATTR_TYPE_BT_EMITTER_CONNECT_STATES));
}

void rcsp_update_dev_state(u32 event, void *param)
{
#if JL_RCSP_EXTRA_FLASH_OPT
    if (rcsp_exflash_flash_opt_check(param)) {
        return;
    }
#endif
    switch (event) {
#if (TCFG_RTC_ENABLE && RCSP_APP_RTC_EN)
    case DEVICE_EVENT_FROM_ALM:
        log_info("DEVICE_EVENT_FROM_ALM\n");
        rcsp_rtc_msg_deal(-1);
        break;
#endif
    case DEVICE_EVENT_FROM_LINEIN:
        rcsp_device_status_update(COMMON_FUNCTION, BIT(RCSP_DEVICE_STATUS_ATTR_TYPE_DEV_INFO));
        break;
    }
}

// 获取当前模式
u8 rcsp_get_cur_mode(u8 app_mode)
{
    u8 current_mode;
    switch (app_mode) {
    case APP_MUSIC_TASK:
        current_mode = MUSIC_FUNCTION;
        break;
    case APP_RTC_TASK:
        current_mode = RTC_FUNCTION;
        break;
    case APP_LINEIN_TASK:
        current_mode = LINEIN_FUNCTION;
        break;
    case APP_FM_TASK:
        current_mode = FM_FUNCTION;
        break;
#if (TCFG_APP_PC_EN)
    case APP_PC_TASK:
        current_mode = PC_FUNCTION;
        break;
#endif
    case APP_BT_TASK:
    default:
        current_mode = BT_FUNCTION;
        break;
    }
    return current_mode;
}

void function_change_inform(u8 app_mode, u8 ret)
{
    struct RcspModel *rcspModel = rcsp_handle_get();
    if (rcspModel == NULL) {
        return;
    }
    if (LINEIN_FUNCTION == rcspModel->cur_app_mode) {
        rcsp_device_status_update(COMMON_FUNCTION, BIT(RCSP_DEVICE_STATUS_ATTR_TYPE_DEV_INFO));
    }
    rcspModel->cur_app_mode = rcsp_get_cur_mode(app_mode);
    rcsp_device_status_update(COMMON_FUNCTION, BIT(RCSP_DEVICE_STATUS_ATTR_TYPE_FUNCTION_MODE));
}

/* 模式切换完成(app_core 已设置新模式)后主动 0x09 上报 FUNCTION_MODE。
 * mode 切换命令是异步投递的, rcsp_event 里调 function_change_inform 时仍是旧模式,
 * 且旧代码只在切换失败时上报, 导致 App 的 curFunction 一直收不到变化。 */
void rcsp_mode_switch_notify(u8 app_mode)
{
    struct RcspModel *rcspModel = rcsp_handle_get();
    u8 new_mode;

    if (rcspModel == NULL) {
        return;
    }
    new_mode = rcsp_get_cur_mode(app_mode);
    if (new_mode == rcspModel->cur_app_mode) {
        printf("[RCSP] mode notify skip, app_mode=%d cur_mode=%d\n",
               app_mode, rcspModel->cur_app_mode);
        return;
    }
    printf("[RCSP] mode notify, app_mode=%d cur_mode=%d -> %d\n",
           app_mode, rcspModel->cur_app_mode, new_mode);
    function_change_inform(app_mode, 0);
}

// rcsp功能设置关闭
void rcsp_device_status_setting_stop(void)
{
    struct RcspModel *rcsp_model = rcsp_handle_get();
    if (rcsp_model == NULL) {
        return ;
    }
    switch (rcsp_model->cur_app_mode) {
    case BT_FUNCTION:
        log_info("BT_FUNCTION STOP\n");
        break;
    case MUSIC_FUNCTION:
        log_info("MUSIC_FUNCTION STOP\n");
#if TCFG_APP_MUSIC_EN
        // 音乐模式是否播放
        rcsp_music_func_stop();
#endif
        break;
    case RTC_FUNCTION:
        log_info("RTC_FUNCTION STOP\n");
#if TCFG_APP_RTC_EN
        // RTC模式是否播放
        /* rtc_func_stop(); */
#endif
        break;
    case LINEIN_FUNCTION:
        log_info("LINEIN_FUNCTION STOP\n");
#if (TCFG_APP_LINEIN_EN && !SOUNDCARD_ENABLE)
        rcsp_linein_func_stop();
#endif
        break;
    case FM_FUNCTION:
        log_info("FM_FUNCTION STOP\n");
        break;
    case FMTX_FUNCTION:
        log_info("FMTX_FUNCTION STOP\n");
        break;
    case PC_FUNCTION:
        log_info("PC_FUNCTION STOP\n");
        break;
    }
    // 调用各种设置的release函数
    rcsp_opt_release();
}

#else

void rcsp_device_status_update(u8 function, u32 mask)
{
}

void rcsp_pc_online_status_update(void)
{
}

void rcsp_mode_switch_notify(u8 app_mode)
{
}

#endif
