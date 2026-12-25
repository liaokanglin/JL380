#include "tts_main.h"
#include "cJSON.h"
#include "circular_buf.h"
#include "stdlib.h"
#include "app_config.h"
#include "authentication.h"
#include "ifly_dec_file.h"
#include "sparkdesk_main.h"
#include "websocket_define.h"
#include "ifly_socket.h"
#include "authentication.h"
#include "stdlib.h"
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
#include "media/includes.h"
#include "audio_config.h"
#include "circular_buf.h"
#include "ui/ui_api.h"
#include "ifly_common.h"

#if TCFG_IFLYTEK_ENABLE

#define LOG_TAG_CONST       NET_IFLY
#define LOG_TAG             "[IFLY_TTS]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#define TTS_AUDIO_SAVE_TEST     0
#if TTS_AUDIO_SAVE_TEST
static FILE *save_file = NULL;
#endif

#ifdef TCFG_IFLYTEK_APP_ID
#define APP_ID       			TCFG_IFLYTEK_APP_ID
#else
#define APP_ID       			"123"
#endif

#define RECV_LAST_FRAME  		2

#define IFLY_TTS_PKG_MAX        (1024 * 10)   //经测试，最长一包下发数据的长度为8500bytes左右
#define IFLY_TTS_CBUF_LEN       (IFLY_TTS_PKG_MAX + 4096)
#define TTS_TIMEOUT_TIME  		8  //防止tts在播放过程中收不到消息而卡住，8s没接收消息，就关闭任务
#define TTS_STOP_TIMEOUT_MS     3000   // stop 等待任务退出的上限，传 (u32)-1 时也按这个值等


typedef enum {
    IFLY_TTS_STATUS_NULL = 0,
    IFLY_TTS_STATUS_START,	// 启动
    IFLY_TTS_STATUS_SEND,	// 数据已经发给socket
    IFLY_TTS_STATUS_RECV,	// 有接受到数据
    IFLY_TTS_STATUS_RECV_SEC, // 接收到第二包数据
    IFLY_TTS_STATUS_RECV_END,// 接受完成
    IFLY_TTS_STATUS_PLAY_END,// 播放完
    IFLY_TTS_STATUS_RECV_ERROR,// 接受错误
    IFLY_TTS_STATUS_EXIT,	// 已经退出
} ifly_tts_status;

struct tts_info_t {
    u8 force_stop; 			// 强制结束
    u8 recv_finish;         // 接受完毕
    u8  tts_to_cnt;			// 超时计数
    u16 tts_timer;			// 超时用的timer ID
    cbuffer_t dec_cbuf;     // 用于tts音频播放的cbuf
    char *dec_out_buf;
    ifly_tts_status status;
    ifly_tts_param *param;
};

static struct tts_info_t tts_info;
static struct ifly_websocket_struct tts_socket;
static void *ifly_tts_usr_task = "app_core";

// 统一的事件上报入口：页面退出后 param 可能已经失效，这里做保护
static void tts_evt_notify(ifly_tts_event_enum evt)
{
    if ((tts_info.param != NULL) && (tts_info.param->event_cb != NULL)) {
        tts_info.param->event_cb(evt, tts_info.param);
    }
}

extern int mbedtls_base64_encode(unsigned char *dst, size_t dlen, size_t *olen, const unsigned char *src, size_t slen);
extern int mbedtls_base64_decode(unsigned char *dst, size_t dlen, size_t *olen, const unsigned char *src, size_t slen);


#if 0
static int test_read(void *priv, void *buf, u32 len, u8 tmp_flag, int tmp_offset)
{
    int rlen = 0;

    if (tts_info.status > IFLY_TTS_STATUS_RECV_END) {
        return 0;
    }
    if (tmp_flag) {
        // 格式检查时读数，不保留读取记录
        void *rbuf = cbuf_read_alloc(&tts_info.dec_cbuf, &rlen);
        if (rlen) {
            if (rlen > len) {
                rlen = len;
            }
            memcpy(buf, rbuf, rlen);
        }
    } else {
        // 正常读数
        rlen = cbuf_read(&tts_info.dec_cbuf, buf, len);
        if (rlen != len) {
            if (tts_info.status >= IFLY_TTS_STATUS_RECV_END) {
                rlen = cbuf_get_data_len(&tts_info.dec_cbuf);
                rlen = cbuf_read(&tts_info.dec_cbuf, buf, rlen);
            }
        }
    }
    if (tts_info.status < IFLY_TTS_STATUS_RECV_END) {
        if (rlen == 0) {
            rlen = -1; // 没结束时返回-1挂起解码，不结束解码
        }
    }
    return rlen;
}
#endif

int iflytek_tts_cbuf_data_len()
{
    int rlen = cbuf_get_data_len(&tts_info.dec_cbuf);
    return rlen;
}

int iflytek_tts_cbuf_read_data(u8 *data, int size)
{
    int rlen = cbuf_read(&tts_info.dec_cbuf, data, size);
    return rlen;
}

// 只读取不消费, 用于起播前探测mp3帧头
int iflytek_tts_cbuf_peek_data(u8 *data, int size)
{
    int rlen = cbuf_read_alloc_len(&tts_info.dec_cbuf, data, size);
    cbuf_read_alloc_len_updata(&tts_info.dec_cbuf, 0);
    return rlen;
}

static void ifly_net_tts_stop(u32 dat)
{
    int to = dat;

    while (!tts_info.force_stop && (to >= 10) &&
           (tts_info.dec_out_buf != NULL) &&
           (iflytek_tts_cbuf_data_len() > 0) && ifly_net_tts_dec_check_run()) {
        os_time_dly(1);
        to -= 10;
    }
    if (tts_info.status < IFLY_TTS_STATUS_PLAY_END) {
        tts_info.status = IFLY_TTS_STATUS_PLAY_END;
    }
    extern void iflytek_tts_audio_stop(void *arg);
    iflytek_tts_audio_stop(NULL);
}

static void ifly_net_tts_start(u32 dat)
{

    if (tts_info.force_stop || (tts_info.status >= IFLY_TTS_STATUS_PLAY_END) ||
        (tts_info.dec_out_buf == NULL)) {
        log_info("tts start ignored, session stopped\n");
        return;
    }
    log_info("ifly_net_tts_start");

    // 开启ai_rx节点
    extern void iflytek_tts_audio_play();
    iflytek_tts_audio_play();
}

static void ifly_tts_dec_func(void(*func)(u32 dat), int to)
{
    int argv[3];
    argv[0] = (int)func;
    argv[1] = 1;
    argv[2] = to;
    int ret = os_taskq_post_type(ifly_tts_usr_task, Q_CALLBACK, 3, argv);
    if ((ret == OS_ERR_POST_NULL_PTR) || (ret == OS_TASK_NOT_EXIST)) {
        os_taskq_post_type("app_core", Q_CALLBACK, 3, argv);
    }
}

//tts数据模块
char *ifly_tts_format_text_data(void)
{
    char *data_str = NULL;
    int out_len = 0;
    cJSON *cjson_test = NULL;
    cJSON *cjson_common = NULL;
    cJSON *cjson_business = NULL;
    cJSON *cjson_data = NULL;

    char *buf = net_iflytek_malloc(MAX_SPARKDESK_LEN * 4);   // 因base64编码比字符串要大，根据需要加大buf
    if (buf == NULL) {
        log_error("malloc fail!!\n");
        return NULL;
    }
    mbedtls_base64_encode((unsigned char *)buf, MAX_SPARKDESK_LEN * 4, (size_t *)&out_len, (unsigned char *)tts_info.param->text_res, strlen(tts_info.param->text_res) + 1);
//定义最长回答

    cjson_test = cJSON_CreateObject();
    cjson_common = cJSON_CreateObject();
    cjson_business = cJSON_CreateObject();
    cjson_data = cJSON_CreateObject();

    cJSON_AddStringToObject(cjson_common, "app_id", APP_ID);
    cJSON_AddItemToObject(cjson_test, "common", cjson_common);

#if IFLY_TTS_USE_PCM
    cJSON_AddStringToObject(cjson_business, "aue", "raw");
#else
    cJSON_AddStringToObject(cjson_business, "aue", "lame");
#endif
    cJSON_AddNumberToObject(cjson_business, "sfl", 1);
    cJSON_AddStringToObject(cjson_business, "auf", "audio/L16;rate=16000");
    cJSON_AddStringToObject(cjson_business, "vcn", "xiaoyan");
    cJSON_AddStringToObject(cjson_business, "tte", "UTF8");
    cJSON_AddItemToObject(cjson_test, "business", cjson_business);

    cJSON_AddNumberToObject(cjson_data, "status", 2);
    cJSON_AddStringToObject(cjson_data, "text", buf);
    cJSON_AddItemToObject(cjson_test, "data", cjson_data);

    data_str = cJSON_Print(cjson_test);
    net_iflytek_free(buf);

    cJSON_Delete(cjson_test);

    log_info("tts content:%s\n", data_str);

    return data_str;
}

static void tts_recv_timeout_timer(void *priv)
{
    if (tts_info.tts_to_cnt < TTS_TIMEOUT_TIME) {
        tts_info.tts_to_cnt++;
        if (tts_info.tts_to_cnt == TTS_TIMEOUT_TIME) {
            log_info("tts timeout!");
            if (tts_info.status < IFLY_TTS_STATUS_RECV_ERROR) {
                tts_info.status = IFLY_TTS_STATUS_RECV_ERROR;
            }
        }
    }
}

//tts解析播放模块
static void ifly_tts_recv_cb(u8 *j_str, u32 len, u8 type)
{
    tts_info.tts_to_cnt = 0;   //收到数据重置定时器

    if (tts_info.force_stop) {
        return;
    }
    if (tts_info.status >= IFLY_TTS_STATUS_RECV_END) {
        return;
    }

    // websocket 层在 recv_len == buf_len 时不补 '\0'，必须按长度解析，否则 strlen 会越界读
    cJSON *cjson_root = cJSON_ParseWithLength((char *)j_str, len);
    char *audio = NULL;
    char *res_tts = NULL;
    if (cjson_root == NULL) {
        log_error("cjson error...\r\n");
        if (tts_info.status <= IFLY_TTS_STATUS_RECV_END) {
            tts_info.status = IFLY_TTS_STATUS_RECV_ERROR;
        }
        return;
    }

    cJSON *cjson_data = cJSON_GetObjectItem(cjson_root, "data");
    cJSON *cjson_status = cJSON_GetObjectItem(cjson_data, "status");
    cJSON *cjson_audio = cJSON_GetObjectItem(cjson_data, "audio");

    // status 节点缺失时既不能解引用，也无法判断是否为最后一帧。
    // 若放任继续，TTS 永远等不到 RECV_END，按错误处理
    if (cjson_status == NULL) {
        log_error("no status node\n");
        tts_info.status = IFLY_TTS_STATUS_RECV_ERROR;
        goto cleanup;
    }

    audio = cJSON_Print(cjson_audio);
    if (!audio) {
        log_error("audio is null!!\n");
        tts_info.status = IFLY_TTS_STATUS_RECV_ERROR;
        goto cleanup;
    }

    str_remove_quote(audio, strlen(audio));

    res_tts = net_iflytek_malloc(IFLY_TTS_PKG_MAX);
    if (!res_tts) {
        log_error("malloc fail!!\n");
        tts_info.status = IFLY_TTS_STATUS_RECV_ERROR;
        goto cleanup;
    }
    int olen = 0;
    int ret = mbedtls_base64_decode((unsigned char *)res_tts, IFLY_TTS_PKG_MAX, (size_t *)&olen, (unsigned char *)audio, strlen(audio));
    if (ret || (olen > IFLY_TTS_PKG_MAX)) {
        log_error("mbedtls_base64_decode fail!!\n");
        tts_info.status = IFLY_TTS_STATUS_RECV_ERROR;
        goto cleanup;
    }


#if TTS_AUDIO_SAVE_TEST
    if (save_file) {
        int wlen = fwrite(res_tts, olen, 1, save_file);
        if (wlen != olen) {
            log_error("save file err: %d, %d\n", wlen, olen);
        }
    }
#endif


    //若cbuf满了，需要先while住，等待播放
    int to = 1500;
    while (!cbuf_write(&tts_info.dec_cbuf, res_tts, olen)) {
        if (tts_info.force_stop) {
            break;
        }
        os_time_dly(1);
        if (to < 10) {
            log_info(">>>>>>>>>>>>>>>>>>>>>>>cbuf full");
            break;
        }
        to -= 10;
    }

    bool is_last_frame = (cjson_status->valueint == RECV_LAST_FRAME);

    if (tts_info.status == IFLY_TTS_STATUS_RECV) {
        tts_info.status = IFLY_TTS_STATUS_RECV_SEC;    // 如果有多帧语音数据，第二帧才开始播放，避免mp3_dec获取不到数据提前结束解码
        log_info("tts start play!\n");
        ifly_tts_dec_func(ifly_net_tts_start, 0);
        tts_evt_notify(IFLY_TTS_EVT_PLAY_START);
    }
    if (tts_info.status < IFLY_TTS_STATUS_RECV) {
        tts_info.status = IFLY_TTS_STATUS_RECV;
        if (is_last_frame) {   // 如果只有一帧语音数据，直接播放
            log_info("tts start play!\n");
            ifly_tts_dec_func(ifly_net_tts_start, 0);
            tts_evt_notify(IFLY_TTS_EVT_PLAY_START);
        }
    }
    if (is_last_frame) {
        log_info("tts last frame!\n");
        tts_info.status = IFLY_TTS_STATUS_RECV_END;
        tts_info.recv_finish = 1;

        ifly_tts_dec_func(ifly_net_tts_stop, 3000);
        tts_evt_notify(IFLY_TTS_EVT_PLAY_STOP);
    }

cleanup:
    if (audio != NULL) {
        cJSON_free(audio);
    }
    cJSON_Delete(cjson_root);
    if (res_tts != NULL) {
        net_iflytek_free(res_tts);
    }

    /* ifly_net_tts_dec_resume(NULL); */

}

static bool ifly_tts_get_send(u8 **buf, u32 *len)
{
    if (tts_info.force_stop) {
        log_info("tts task kill!\n");
        return false;
    }
    if (tts_info.status >= IFLY_TTS_STATUS_PLAY_END) {
        log_info("tts task kill!\n");
        return false;
    }
    if (tts_info.status < IFLY_TTS_STATUS_SEND) {
        tts_info.status = IFLY_TTS_STATUS_SEND;
        char *input_src_json = ifly_tts_format_text_data();
        if (input_src_json == NULL) {
            log_error("get json err \n");
            return false;
        }
        *buf = (u8 *)input_src_json;
        *len = strlen(input_src_json);
        return true;
    }
    os_time_dly(2);
    return true;
}

static int ifly_tts_event_cb(ifly_socket_event_enum evt, void *param)
{
    switch (evt) {
    case IFLY_SOCKET_EVT_SEND_OK:
        if (!tts_info.tts_timer) {
            tts_info.tts_timer = sys_timer_add(NULL, tts_recv_timeout_timer, 1000);
        }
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
        if (ifly_net_tts_dec_check_run()) { // 正常结束会自动关闭，这里为异常或者强制关闭处理
            int to = 10;
            if (evt == IFLY_SOCKET_EVT_ACCIDENT_END) {     //如果是意外退出，先播放完cbuf的内容
                to = 300;
            } else {
                if (tts_info.status < IFLY_TTS_STATUS_RECV_ERROR) {
                    tts_info.status = IFLY_TTS_STATUS_RECV_ERROR;
                }
            }
            ifly_tts_dec_func(ifly_net_tts_stop, to * 10);
            while (ifly_net_tts_dec_check_run()) {
                os_time_dly(1);
                to -= 1;
                if (to <= 0) {
                    break;
                }
                if (tts_info.force_stop) {
                    tts_info.status = IFLY_TTS_STATUS_RECV_ERROR;
                    break;
                }
            }
        }
        if ((evt != IFLY_SOCKET_EVT_END) && (evt != IFLY_SOCKET_EVT_FORCE_END)) {
            if (!tts_info.recv_finish) {
                tts_evt_notify(IFLY_TTS_EVT_PLAY_FAIL_STOP);
            }
        }
        break;
    case IFLY_SOCKET_EVT_EXIT:
        // 先通知、再置 EXIT：is_work() 一旦变 false，页面侧就可能回收 param，
        // 而通知里还要用 param->event_cb，顺序反了会有极短的 UAF 窗口
        tts_evt_notify(IFLY_TTS_EVT_EXIT);
        tts_info.status = IFLY_TTS_STATUS_EXIT;
        if (tts_socket.auth) {
            net_iflytek_free(tts_socket.auth);
            tts_socket.auth = NULL;
        }
        if (tts_info.tts_timer) {
            sys_timer_del(tts_info.tts_timer);
            tts_info.tts_timer = 0;
        }
        if (tts_info.dec_out_buf) {
            net_iflytek_free(tts_info.dec_out_buf);
            tts_info.dec_out_buf = NULL;;
        }
        break;
    default:
        break;
    }
    return 0;
}

bool ifly_tts_start(ifly_tts_param *param)
{
    if (ifly_tts_is_work() || tts_socket.auth || tts_socket.socket_hdl) {
        log_error("tts busy, start refused\n");
        if ((param != NULL) && (param->event_cb != NULL)) {
            param->event_cb(IFLY_TTS_EVT_PLAY_FAIL_STOP, param);
        }
        return false;
    }

    memset(&tts_info, 0, sizeof(tts_info));
    memset(&tts_socket, 0, sizeof(struct ifly_websocket_struct));

#if TCFG_IFLYTEK_USE_PSRAM
    cJSON_Hooks hooks;
    hooks.malloc_fn = net_iflytek_malloc;
    hooks.free_fn = net_iflytek_free;
    cJSON_InitHooks(&hooks);
#endif

    tts_info.param = param;

    tts_info.dec_out_buf = net_iflytek_malloc(sizeof(char) * IFLY_TTS_CBUF_LEN);
    if (tts_info.dec_out_buf == NULL) {
        log_error("tts dec buf malloc fail!!\n");
        tts_info.status = IFLY_TTS_STATUS_NULL;
        tts_evt_notify(IFLY_TTS_EVT_PLAY_FAIL_STOP);
        return false;
    }
    cbuf_init(&tts_info.dec_cbuf, tts_info.dec_out_buf, IFLY_TTS_CBUF_LEN);

    tts_socket.auth = (u8 *)ifly_authentication("wss://tts-api.xfyun.cn/v2/tts",
                      "tts-api.xfyun.cn",
                      "GET /v2/tts HTTP/1.1", 20);
    if (!tts_socket.auth) {
        net_iflytek_free(tts_info.dec_out_buf);
        tts_info.dec_out_buf = NULL;;
        tts_evt_notify(IFLY_TTS_EVT_PLAY_FAIL_STOP);
        return false;
    }
    tts_socket.task_name = "ifly_tts";
    tts_socket.socket_mode = WEBSOCKET_MODE;
    tts_socket.recv_cb = ifly_tts_recv_cb;
    tts_socket.get_send = ifly_tts_get_send;
    tts_socket.event_cb = ifly_tts_event_cb;

    tts_info.status = IFLY_TTS_STATUS_START;

    //创建链接
    bool ret = ifly_websocket_client_create(&tts_socket);
    if (ret == false) {
        tts_info.status = IFLY_TTS_STATUS_NULL;
        net_iflytek_free(tts_socket.auth);
        tts_socket.auth = NULL;
        net_iflytek_free(tts_info.dec_out_buf);
        tts_info.dec_out_buf = NULL;;
    }

#if TTS_AUDIO_SAVE_TEST
    if (save_file) {
        fclose(save_file);
        save_file = NULL;
    }
    save_file = fopen("storage/sd0/C/sf.mp3", "w+");
    if (!save_file) {
        log_error("fopen err \n\n");
    }
#endif

    return ret;
}


void ifly_tts_stop(u8 force_stop, u32 to_ms)
{
    // (u32)-1 之类的非法超时统一收敛到上限，避免调用任务被永久挂住
    if (to_ms > TTS_STOP_TIMEOUT_MS) {	// (u32)-1 等非法超时按上限处理；0 表示不等待
        to_ms = TTS_STOP_TIMEOUT_MS;
    }
    log_info("tts close! to:%d\n", to_ms);

    if (!strcmp(os_current_task(), "ifly_tts")) {
        // 在 socket 任务自己的回调里调用，不能等自己退出
        tts_info.force_stop = 1;
        return;
    }

    tts_info.force_stop = force_stop;

    u32 wait_ms = 0;
    while (tts_socket.auth && (wait_ms < to_ms)) { // 结束时auth会自动释放
        os_time_dly(1);
        wait_ms += 10;
    }
    if (tts_socket.auth) {
        log_error("tts stop timeout(%dms), force release\n", wait_ms);
    }

    tts_info.force_stop = 1;
    ifly_websocket_client_release(&tts_socket, ((to_ms == 0) ? 0 : ((to_ms > wait_ms) ? (to_ms - wait_ms) : 1000)));


#if TTS_AUDIO_SAVE_TEST
    if (save_file) {
        fclose(save_file);
        save_file = NULL;
    }
#endif
}

bool ifly_tts_is_work()
{
    if ((tts_info.status != IFLY_TTS_STATUS_NULL) && (tts_info.status != IFLY_TTS_STATUS_EXIT)) {
        return true;
    }
    return false;
}
#endif

