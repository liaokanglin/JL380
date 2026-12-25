#include "string.h"
#include "vad_main.h"
#include "ifly_dec_file.h"
#include "sparkdesk_main.h"
#include "authentication.h"
#include "websocket_define.h"
#include "ifly_socket.h"
#include "app_config.h"
#include "app_task.h"
#include "system/timer.h"
#include "app_main.h"
#include "init.h"
#include "key_event_deal.h"
#include "device/device.h"
#include "app_power_manage.h"
#include "btstack/avctp_user.h"
#include "asm/charge.h"
#include "cJSON.h"
#include "audio_config.h"
#include "third_party_profile/interface/app_protocol_common.h"
#include "circular_buf.h"
#include "ui/ui_api.h"
#include "ifly_common.h"

#if TCFG_IFLYTEK_ENABLE

#define LOG_TAG_CONST       NET_IFLY
#define LOG_TAG             "[IFLY_VAD]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"


#ifdef TCFG_IFLYTEK_APP_ID
#define APP_ID       				TCFG_IFLYTEK_APP_ID
#else
#define APP_ID       				"123"
#endif

// iat听写协议固定使用speex-wb编码，编码类型固定为SPEEX。
// 注意：实际录音需要使能 TCFG_ENC_SPEEX_ENABLE，否则 mic_rec_pram_init() 运行时会返回失败。
#define AI_AUDIO_CODING_TYPE    	AUDIO_CODING_SPEEX // 编码格式

#define AI_AUDIO_CODING_SR          16000 // 采样率。和audio_mic_enc_open()函数中的对应

#define PCM_OUT_BUF_LEN				(AI_AUDIO_CODING_SR*2/1000 * 30)

#define SPEEX_SIZE   				42

#define AUDIO_LEN    				168
#define BASE63_AUDIO_LEN    		256

#define STATUS_FIRST_FRAME      	0
#define STATUS_CONTINUE_FRAME   	1
#define STATUS_LAST_FRAME       	2
#define STATUS_NED_FRAME       		3

#define HEART_BEAT_REQ              "client ping"    // 服务器下发的心跳保持请求
#define HEART_BEAT_REQ_LEN          (sizeof(HEART_BEAT_REQ) - 1)

// 已经开始收到识别结果后，多久没有新数据就认为连接已死。
// 只作为连接异常的兜底(用户长时间不说话时服务器也可能不发数据)，
// 取值和 UI 的录音总时长(20s)一致，避免误杀正常录音
#define VAD_RECV_TIMEOUT_MS         20000
// 末帧已经发出去后，等服务器返回最终结果的超时。正常几秒内就会回最后一帧，
// 超时说明连接已经不可用。没有这条超时，服务器不回包时 socket 任务会永远停在
// "等数据"状态，mic/收发线程/recv_buf 全都回收不了
#define VAD_SEND_END_TIMEOUT_MS     8000
// stop 等待任务退出的上限。传 (u32)-1 时也必须退化成有限等待
#define VAD_STOP_TIMEOUT_MS         3000

extern unsigned long jiffies_msec(void);
extern int jiffies_msec2offset(unsigned long begin_msec, unsigned long end_msec);

typedef enum {
    IFLY_VAD_STATUS_NULL = 0,
    IFLY_VAD_STATUS_START,	// 启动
    IFLY_VAD_STATUS_PCM_START,	// 音频启动发数
    IFLY_VAD_STATUS_SENDING,	// 音频数据发数中
    IFLY_VAD_STATUS_SEND_END,	// 音频数据发数完毕
    IFLY_VAD_STATUS_RECV,		// 有接受到数据
    IFLY_VAD_STATUS_RECV_END,	// 接受完成
    IFLY_VAD_STATUS_RECV_ERROR,	// 接受错误
    IFLY_VAD_STATUS_EXIT,		// 已经退出
} ifly_vad_status;

struct vad_info_t {
    u8 force_stop; 			// 强制结束
    u8 recv_finish;         // 接收结束
    u8 frame_status;
    u8 log_cnt;
    char *pcm_out_buf;
    cbuffer_t pcm_cbuf;
    u32 last_recv_ms;       // 最近一次收到有效识别结果的时刻，0 表示还没收到过
    u32 last_act_ms;        // 最近一次有效活动(发出音频帧/收到结果)的时刻，用于连接超时
    ifly_vad_status status;
    ifly_vad_param *param;
};

static struct vad_info_t vad_info;
static struct ifly_websocket_struct vad_socket;

// 统一的事件上报入口：页面退出后 param 可能已经失效，这里做保护
static void vad_evt_notify(ifly_vad_event_enum evt)
{
    if ((vad_info.param != NULL) && (vad_info.param->event_cb != NULL)) {
        vad_info.param->event_cb(evt, vad_info.param);
    }
}


#define AI_AUDIO_SAVE_TEST          0
#if AI_AUDIO_SAVE_TEST
static FILE *save_file = NULL;
#endif

extern int mbedtls_base64_encode(unsigned char *dst, size_t dlen, size_t *olen, const unsigned char *src, size_t slen);

#if !BT_MIC_EN
// 录音模块(mic_rec.c)仅在 BT_MIC_EN 使能时才会编译出实现。
// 未使能时提供空实现，保证 iflytek 模块可以正常链接；录音功能在运行时返回失败。
int ai_mic_rec_start(void)
{
    return -1;
}

int ai_mic_is_busy(void)
{
    return 0;
}

int ai_mic_rec_close(void)
{
    return 0;
}

int mic_rec_pram_init(u32 enc_type, u8 opus_type, u16(*speech_send)(u8 *buf, u16 len), u16 frame_num, u16 cbuf_size)
{
    return -1;
}
#endif

//录音编码模块
static u16 vad_audio_send_data(u8 *voice_buf, u16 voice_len)
{
#if AI_AUDIO_SAVE_TEST
    if (save_file) {
        int wlen = fwrite(voice_buf, voice_len, 1,  save_file);
        if (wlen != voice_len) {
            log_error("save file err: %d, %d\n", wlen, voice_len);
        }
    }
#endif
    //上传数据到服务器
    int wlen = cbuf_write(&vad_info.pcm_cbuf, voice_buf, voice_len);
    if (wlen != voice_len) {
        log_error("pcm out err: %d, %d\n", wlen, voice_len);
    }
    return 0;
}

static int vad_audio_stop(int cancel)
{
    if (!ai_mic_is_busy()) {
        log_error("ai_mic_is_null \n\n");
        return true;
    }
    ai_mic_rec_close();

#if AI_AUDIO_SAVE_TEST
    if (save_file) {
        fclose(save_file);
        save_file = NULL;
    }
#endif
    return true;
}

static int vad_audio_start(void)
{
    if (ai_mic_is_busy()) {
        log_error("ai_mic_is_busy \n\n");
        return false;
    }
#if AI_AUDIO_SAVE_TEST
    if (save_file) {
        fclose(save_file);
        save_file = NULL;
    }
    save_file = fopen("storage/sd0/C/sf.bin", "w+");
    if (!save_file) {
        log_error("fopen err \n\n");
    }
#endif

    mic_rec_pram_init(AI_AUDIO_CODING_TYPE, 0, vad_audio_send_data, 4, 1024);

    ai_mic_rec_start();

    return true;
}

static void ifly_vad_recv_cb(u8 *j_str, u32 len, u8 type)
{
    // websocket 层在 recv_len == buf_len 时不补 '\0'，读 j_str 必须按 len 限界
    log_info("recv:%.*s\n", (int)len, j_str);

    if (vad_info.force_stop) {
        return;
    }
    if (vad_info.status >= IFLY_VAD_STATUS_RECV_END) {
        return;
    }
    if ((vad_info.param == NULL) || (vad_info.param->vad_res == NULL) || (vad_info.param->vad_res_len == 0)) {
        return;
    }
    // 心跳请求不解析。用 memcmp 限定长度，避免 strcmp 越界读
    if ((len >= HEART_BEAT_REQ_LEN) && (memcmp(j_str, HEART_BEAT_REQ, HEART_BEAT_REQ_LEN) == 0)) {
        return;
    }
    cJSON *cjson_root = cJSON_ParseWithLength((char *)j_str, len);  //json解析错误
    if (cjson_root == NULL) {
        log_error("cjson error...\r\n");
        if (vad_info.status <= IFLY_VAD_STATUS_RECV_END) {
            vad_info.status = IFLY_VAD_STATUS_RECV_ERROR;
        }
        vad_evt_notify(IFLY_VAD_EVT_NETWORK_RECV_ERROR);
        return;
    }
    vad_info.status = IFLY_VAD_STATUS_RECV;

    cJSON *cjson_code = cJSON_GetObjectItem(cjson_root, "code");
    if (cjson_code && cjson_code->valueint != 0) {
        log_error("code error...%d\n", cjson_code->valueint);
        if (vad_info.status <= IFLY_VAD_STATUS_RECV_END) {
            vad_info.status = IFLY_VAD_STATUS_RECV_ERROR;
        }
        vad_evt_notify(IFLY_VAD_EVT_NETWORK_RECV_ERROR);
        cJSON_Delete(cjson_root);
        return;
    }

    cJSON *cjson_data = cJSON_GetObjectItem(cjson_root, "data");
    cJSON *cjson_status = cJSON_GetObjectItem(cjson_data, "status");
    cJSON *cjson_result = cJSON_GetObjectItem(cjson_data, "result");
    cJSON *cjson_ws = cJSON_GetObjectItem(cjson_result, "ws");

    // ws 节点缺失(心跳/结束帧)时不能解引用，否则读地址 0x8 触发 read hmem exception
    if (cjson_ws == NULL) {
        log_error("no ws node\n");
        cJSON_Delete(cjson_root);
        return;
    }

    u32 vad_res_len = strlen(vad_info.param->vad_res);
    // 直接遍历链表，不依赖 arr_size，避免长度与实际节点数不一致时解引用到非法节点
    for (cJSON *arr_item = cjson_ws->child; arr_item != NULL; arr_item = arr_item->next) {
        cJSON *cjson_cw = cJSON_GetObjectItem(arr_item, "cw");
        if (cjson_cw == NULL) {
            continue;
        }
        for (cJSON *arr_item_cw = cjson_cw->child; arr_item_cw != NULL; arr_item_cw = arr_item_cw->next) {
            cJSON *cjson_w = cJSON_GetObjectItem(arr_item_cw, "w");
            if (cjson_w == NULL) {
                continue;
            }
            char *cjson_str = cJSON_Print(cjson_w);
            // 打印失败会返回 NULL，strlen(NULL) 会读地址 0
            if (cjson_str == NULL) {
                log_error("cjson print error\n");
                continue;
            }
            u32 json_len = strlen(cjson_str);
            if ((vad_res_len + json_len + 1) > vad_info.param->vad_res_len) {
                log_error("len error\n");
            } else {
                memcpy(&vad_info.param->vad_res[vad_res_len], cjson_str, json_len + 1);
                vad_res_len += json_len;
            }
            cJSON_free(cjson_str);
        }
    }

    int res_len = strlen(vad_info.param->vad_res);

    str_remove_quote(vad_info.param->vad_res, res_len);

    vad_info.last_recv_ms = (u32)jiffies_msec();
    vad_info.last_act_ms = vad_info.last_recv_ms;

    // 每帧都打印完整内容会刷满串口，只按一定间隔打印
    if ((vad_info.log_cnt++ % 8) == 0) {
        log_info("vad res[%d]:%s\n", res_len, vad_info.param->vad_res);
    }

    if (cjson_status && cjson_status->valueint == STATUS_LAST_FRAME) {
        vad_info.status = IFLY_VAD_STATUS_RECV_END;
        vad_info.recv_finish = 1;
        vad_evt_notify(IFLY_VAD_EVT_RECV_OK);
    }

    cJSON_Delete(cjson_root);
}


//语音听写数据模块
char *ifly_vad_format_audio_data(void)
{
    char *data_str = NULL;
    cJSON *cjson_test = NULL;
    cJSON *cjson_common = NULL;
    cJSON *cjson_business = NULL;
    cJSON *cjson_data = NULL;

    int out_len = 0;
    char *buf = net_iflytek_malloc(BASE63_AUDIO_LEN);
    char *audio_data = net_iflytek_malloc(AUDIO_LEN);
    ASSERT(buf);
    ASSERT(audio_data);

    int rlen = cbuf_read(&vad_info.pcm_cbuf, audio_data, AUDIO_LEN);
    if (rlen != AUDIO_LEN) {
        /*
         * 末帧允许没有音频数据：用户按一下就松开、或者录音超时一直没说话时，
         * cbuf 里凑不满一帧。以前这里直接返回 NULL，get_send 就永远发不出末帧，
         * socket 任务停在"等数据"状态，mic 也不会关，整条会话都收不回来。
         */
        if (vad_info.frame_status != STATUS_LAST_FRAME) {
            net_iflytek_free(buf);
            net_iflytek_free(audio_data);
            return NULL;
        }
        if (rlen < 0) {
            rlen = 0;
        }
    }

    // 末帧可能只有部分数据甚至没有数据，按实际读到的长度编码
    if (rlen > 0) {
        mbedtls_base64_encode((unsigned char *)buf, BASE63_AUDIO_LEN,
                              (size_t *)&out_len, (unsigned char *)audio_data, rlen);
    } else {
        buf[0] = '\0';
    }

    if (vad_info.frame_status == STATUS_FIRST_FRAME) {

        //编码第一帧
        cjson_test = cJSON_CreateObject();
        cjson_common = cJSON_CreateObject();
        cjson_business = cJSON_CreateObject();
        cjson_data = cJSON_CreateObject();

        cJSON_AddStringToObject(cjson_common, "app_id", APP_ID);
        cJSON_AddItemToObject(cjson_test, "common", cjson_common);

        cJSON_AddStringToObject(cjson_business, "language", "zh_cn");
        cJSON_AddStringToObject(cjson_business, "domain", "iat");
        cJSON_AddStringToObject(cjson_business, "accent", "mandarin");
        cJSON_AddNumberToObject(cjson_business, "speex_size", SPEEX_SIZE);
        cJSON_AddItemToObject(cjson_test, "business", cjson_business);

        cJSON_AddNumberToObject(cjson_data, "status", 0);
        cJSON_AddStringToObject(cjson_data, "format", "audio/L16;rate=16000");
        cJSON_AddStringToObject(cjson_data, "encoding", "speex-wb");
        cJSON_AddStringToObject(cjson_data, "audio", buf);
        cJSON_AddItemToObject(cjson_test, "data", cjson_data);

        data_str = cJSON_Print(cjson_test);

        cJSON_Delete(cjson_test);

        vad_info.frame_status = STATUS_CONTINUE_FRAME;

    } else if (vad_info.frame_status == STATUS_CONTINUE_FRAME) {

        //编码
        cjson_test = cJSON_CreateObject();
        cjson_data = cJSON_CreateObject();

        cJSON_AddNumberToObject(cjson_data, "status", 1);
        cJSON_AddStringToObject(cjson_data, "format", "audio/L16;rate=16000");
        cJSON_AddStringToObject(cjson_data, "encoding", "speex-wb");
        cJSON_AddStringToObject(cjson_data, "audio", buf);
        cJSON_AddItemToObject(cjson_test, "data", cjson_data);

        data_str = cJSON_Print(cjson_test);

        cJSON_Delete(cjson_test);

    } else if (vad_info.frame_status == STATUS_LAST_FRAME) {
        //编码最后一帧
        cjson_test = cJSON_CreateObject();
        cjson_data = cJSON_CreateObject();

        cJSON_AddNumberToObject(cjson_data, "status", 2);
        cJSON_AddStringToObject(cjson_data, "format", "audio/L16;rate=16000");
        cJSON_AddStringToObject(cjson_data, "encoding", "speex-wb");
        cJSON_AddStringToObject(cjson_data, "audio", buf);
        cJSON_AddItemToObject(cjson_test, "data", cjson_data);

        data_str = cJSON_Print(cjson_test);

        cJSON_Delete(cjson_test);

        if (vad_info.status < IFLY_VAD_STATUS_SEND_END) {
            vad_info.status = IFLY_VAD_STATUS_SEND_END;
            vad_audio_stop(1);
            cbuf_clear(&vad_info.pcm_cbuf);
        }
        // 末帧只发一次，避免 get_send 反复发同一个末帧
        vad_info.frame_status = STATUS_NED_FRAME;
    } else {
        // 末帧已经发过，没有新数据可发
        net_iflytek_free(buf);
        net_iflytek_free(audio_data);
        return NULL;
    }

    net_iflytek_free(buf);
    net_iflytek_free(audio_data);

    return data_str;
}

static bool ifly_vad_get_send(u8 **buf, u32 *len)
{
    if (vad_info.force_stop) {
        log_info("vad task kill!\n");
        return false;
    }
    if (vad_info.status >= IFLY_VAD_STATUS_RECV_END) {
        log_info("recv end vad task kill!\n");
        return false;
    }

    /*
     * 连接超时兜底：
     * - 录音过程中：收到过识别结果后才开始计时，避免用户长时间不说话被误杀；
     * - 末帧发出后：必须尽快拿到最终结果，超时说明连接已死。
     * 只按 last_recv_ms 判断的话，"服务器一个包都不回"的会话永远超不了时。
     */
    if (vad_info.last_act_ms &&
        ((vad_info.status >= IFLY_VAD_STATUS_SEND_END) || vad_info.last_recv_ms)) {
        u32 to_ms = (vad_info.status >= IFLY_VAD_STATUS_SEND_END) ?
                    VAD_SEND_END_TIMEOUT_MS : VAD_RECV_TIMEOUT_MS;
        if (jiffies_msec2offset(vad_info.last_act_ms, jiffies_msec()) > to_ms) {
            log_error("vad recv timeout(%dms), kill task\n", to_ms);
            if (vad_info.status < IFLY_VAD_STATUS_RECV_ERROR) {
                vad_info.status = IFLY_VAD_STATUS_RECV_ERROR;
            }
            if (!vad_info.recv_finish) {
                vad_info.recv_finish = 1;	// 只上报一次
                vad_evt_notify(IFLY_VAD_EVT_NETWORK_FAIL);
            }
            return false;
        }
    }

    if (vad_info.status < IFLY_VAD_STATUS_PCM_START) {
        vad_info.status = IFLY_VAD_STATUS_PCM_START;
        vad_info.last_act_ms = (u32)jiffies_msec();
        // 用户按一下就松开时不用再开 mic，直接发个空末帧把会话结束掉
        if (vad_info.frame_status != STATUS_LAST_FRAME) {
            vad_audio_start();
        }
        vad_evt_notify(IFLY_VAD_EVT_AUDIO_START);
    }
    // 停止录音后即使 cbuf 里不够一帧也要发末帧，否则本次会话永远结束不了
    if ((cbuf_get_data_len(&vad_info.pcm_cbuf) >= AUDIO_LEN) ||
        (vad_info.frame_status == STATUS_LAST_FRAME)) {
        char *input_src_json = ifly_vad_format_audio_data();
        if (input_src_json == NULL) {
            log_error("get json err \n");
            return false;
        }
        vad_info.last_act_ms = (u32)jiffies_msec();
        *buf = (u8 *)input_src_json;
        *len = strlen(input_src_json);
        return true;
    }
    os_time_dly(2);
    return true;
}

static int ifly_vad_event_cb(ifly_socket_event_enum evt, void *param)
{
    switch (evt) {
    case IFLY_SOCKET_EVT_SEND_OK:
        cJSON_free(param);
        break;
    case IFLY_SOCKET_EVT_SEND_ERROR:
        cJSON_free(param);
        break;
    case IFLY_SOCKET_EVT_INIT_OK:
        break;
    case IFLY_SOCKET_EVT_INIT_ERROR:
    case IFLY_SOCKET_EVT_HANSHACK_ERROR:
    case IFLY_SOCKET_EVT_ACCIDENT_END:
    case IFLY_SOCKET_EVT_END:
    case IFLY_SOCKET_EVT_FORCE_END:
        vad_audio_stop(1);
        if ((evt != IFLY_SOCKET_EVT_END) && (evt != IFLY_SOCKET_EVT_FORCE_END)) {
            if (!vad_info.recv_finish) {
                vad_evt_notify(IFLY_VAD_EVT_NETWORK_FAIL);
            }
        }
        break;
    case IFLY_SOCKET_EVT_EXIT:
        // 先通知、再置 EXIT：is_work() 一旦变 false，页面侧就可能回收 param，
        // 而通知里还要用 param->event_cb，顺序反了会有极短的 UAF 窗口
        vad_evt_notify(IFLY_VAD_EVT_EXIT);
        vad_info.status = IFLY_VAD_STATUS_EXIT;
        if (vad_socket.auth) {
            net_iflytek_free(vad_socket.auth);
            vad_socket.auth = NULL;
        }
        if (vad_info.pcm_out_buf) {
            net_iflytek_free(vad_info.pcm_out_buf);
            vad_info.pcm_out_buf = NULL;
        }
        break;
    default:
        break;
    }
    return 0;
}

bool ifly_vad_start(ifly_vad_param *param)
{
    if (ifly_vad_is_work() || vad_socket.auth || vad_socket.socket_hdl) {
        log_error("vad busy, start refused\n");
        if ((param != NULL) && (param->event_cb != NULL)) {
            param->event_cb(IFLY_VAD_EVT_NETWORK_FAIL, param);
        }
        return false;
    }

    memset(&vad_info, 0, sizeof(struct vad_info_t));
    memset(&vad_socket, 0, sizeof(struct ifly_websocket_struct));

#if TCFG_IFLYTEK_USE_PSRAM
    cJSON_Hooks hooks;
    hooks.malloc_fn = net_iflytek_malloc;
    hooks.free_fn = net_iflytek_free;
    cJSON_InitHooks(&hooks);
#endif

    vad_info.pcm_out_buf = net_iflytek_malloc(PCM_OUT_BUF_LEN);
    ASSERT(vad_info.pcm_out_buf);
    cbuf_init(&vad_info.pcm_cbuf, vad_info.pcm_out_buf, PCM_OUT_BUF_LEN);

    vad_info.param = param;
    vad_socket.auth = (u8 *)ifly_authentication("wss://iat-api.xfyun.cn/v2/iat",
                      "iat-api.xfyun.cn",
                      "GET /v2/iat HTTP/1.1", 20);
    if (!vad_socket.auth) {
        net_iflytek_free(vad_info.pcm_out_buf);
        vad_info.pcm_out_buf = NULL;
        vad_evt_notify(IFLY_VAD_EVT_NETWORK_FAIL);
        return false;
    }
    vad_socket.task_name = "ifly_vad";
    vad_socket.socket_mode = WEBSOCKET_MODE;
    vad_socket.recv_cb = ifly_vad_recv_cb;
    vad_socket.get_send = ifly_vad_get_send;
    vad_socket.event_cb = ifly_vad_event_cb;

    vad_info.status = IFLY_VAD_STATUS_START;

    //创建链接
    bool ret = ifly_websocket_client_create(&vad_socket);
    if (ret == false) {
        vad_info.status = IFLY_VAD_STATUS_NULL;
        net_iflytek_free(vad_socket.auth);
        vad_socket.auth = NULL;
        net_iflytek_free(vad_info.pcm_out_buf);
        vad_info.pcm_out_buf = NULL;
    }
    return ret;
}

void ifly_vad_stop(u8 force_stop, u32 to_ms)
{
    ifly_vad_audio_stop();	// 先停止发送语音(非阻塞)

    // (u32)-1 之类的非法超时统一收敛到上限，避免调用任务被永久挂住
    if (to_ms > VAD_STOP_TIMEOUT_MS) {	// (u32)-1 等非法超时按上限处理；0 表示不等待
        to_ms = VAD_STOP_TIMEOUT_MS;
    }
    log_info("vad stop! to:%d\n", to_ms);

    if (!strcmp(os_current_task(), "ifly_vad")) {
        // 在 socket 任务自己的回调里调用(RECV_OK/网络错误)，不能等自己退出
        vad_info.force_stop = 1;
        return;
    }

    vad_info.force_stop = force_stop;

    u32 wait_ms = 0;
    while (vad_socket.auth && (wait_ms < to_ms)) { // 结束时auth会自动释放
        os_time_dly(1);
        wait_ms += 10;
    }
    if (vad_socket.auth) {
        log_error("vad stop timeout(%dms), force release\n", wait_ms);
    }

    vad_info.force_stop = 1;
    ifly_websocket_client_release(&vad_socket, ((to_ms == 0) ? 0 : ((to_ms > wait_ms) ? (to_ms - wait_ms) : 1000)));
}

void ifly_vad_audio_stop(void)
{
    // 末帧已经构建/发出去后不要再标一次，否则会重复发 status=2 的末帧
    if (vad_info.status < IFLY_VAD_STATUS_SEND_END) {
        vad_info.frame_status = STATUS_LAST_FRAME; // 停止语音发送
    }
}

bool ifly_vad_is_work()
{
    if ((vad_info.status != IFLY_VAD_STATUS_NULL) && (vad_info.status != IFLY_VAD_STATUS_EXIT)) {
        return true;
    }
    return false;
}
#endif


