/**
 * @file net_playback.c
 * @brief 记录仪回放：文件列表获取、回放流接收显示与录像切换
 */
#include "app_config.h"

#if defined(TCFG_NET_CAMERA_REC_ENABLE) && TCFG_NET_CAMERA_REC_ENABLE

#include "system/includes.h"
#include "os/os_api.h"
#include "sock_api/sock_api.h"

#define LOG_TAG_CONST       NET_PLAYBACK
#define LOG_TAG             "[NET_PLAYER]"
#define LOG_ERROR_ENABLE
#define LOG_WARN_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_DUMP_ENABLE
#include "debug.h"


#include "server/rt_stream_pkg.h"
#include "http/http_cli.h"
#include "json_c/json.h"
#include "json_c/json_tokener.h"
#include <stdlib.h>
#include <string.h>
#include "net_ctp_api.h"
#include "net_stream_disp.h"
#include "net_playback.h"

#define NET_PLAYBACK_PORT               2223
#define NET_PLAYBACK_HTTP_PORT          8080
#define NET_PLAYBACK_MAX_FILES          64
#define NET_PLAYBACK_PATH_MAX           128
#define NET_PLAYBACK_TIME_MAX           16
#define NET_PLAYBACK_FRAME_MAX          (256 * 1024)
#define NET_PLAYBACK_BODY_SIZE          (8 * 1024)
#define NET_PLAYBACK_URL_MAX            (NET_PLAYBACK_PATH_MAX + 64)

#define NET_PLAYBACK_RECV_TIMEOUT_MS    200
#define NET_PLAYBACK_HTTP_TIMEOUT_MS    1000
#define NET_PLAYBACK_LIST_WAIT_MS       5000
#define NET_PLAYBACK_CONNECT_RETRY      10
#define NET_PLAYBACK_CONNECT_DELAY      5        /* tick, 50ms */
#define NET_PLAYBACK_CTRL_STOP          2
#define NET_PLAYBACK_CTRL_DELAY         10       /* tick, 100ms */
#define NET_PLAYBACK_DEFAULT_FPS        25
#define NET_PLAYBACK_MAX_FPS            60
#define NET_PLAYBACK_PACE_STEP_MS       10
#define NET_PLAYBACK_TICK_MS            10
#define NET_PLAYBACK_STOP_WAIT_TICKS    150      /* 1.5s */

#define NET_PLAYBACK_TASK_NAME          "net_playback"
#define NET_PLAYBACK_TASK_PRIO          16
#define NET_PLAYBACK_TASK_STACK         2048
#define NET_PLAYBACK_TASK_QUEUE         0

#define NET_PLAYBACK_LIST_REQ_JSON      "{\"op\":\"PUT\",\"param\":{\"type\":\"1\",\"num\":\"0\"}}"

enum playback_result {
    PLAYBACK_RESULT_END = 0,
    PLAYBACK_RESULT_SWITCH,
    PLAYBACK_RESULT_STOP,
};

#if TCFG_PSRAM_DEV_ENABLE
#define NET_PLAYBACK_MALLOC(s)          malloc_psram(s)
#define NET_PLAYBACK_FREE(p)            free_psram(p)
#else
#define NET_PLAYBACK_MALLOC(s)          malloc(s)
#define NET_PLAYBACK_FREE(p)            free(p)
#endif

struct playback_file {
    char path[NET_PLAYBACK_PATH_MAX];
    char time[NET_PLAYBACK_TIME_MAX];
    int duration;
};

static struct {
    OS_MUTEX mutex;
    u8 mutex_ready;
    volatile u8 running;        /* worker thread alive, cleared on exit */
    volatile u8 stop_req;
    volatile u8 has_vf_path;
    int pid;
    int pending_delta;          /* +1 next, -1 prev, consumed by worker */
    int cur_index;
    int file_count;
    int fps;
    u32 frame_cnt;
    char vf_path[NET_PLAYBACK_PATH_MAX];
    char cur_name[NET_PLAYBACK_PATH_MAX];
    struct playback_file *files;
    u8 *frame_buf;
    void *sock;
} s_pb;

static void playback_lock(void)
{
    os_mutex_pend(&s_pb.mutex, 0);
}

static void playback_unlock(void)
{
    os_mutex_post(&s_pb.mutex);
}

static int playback_get_pid(void)
{
    return *(volatile int *)&s_pb.pid;
}

/* 右上方只显示文件名本身，且只保留可打印 ASCII 字符 */
static void playback_set_cur_name(const char *path)
{
    const char *base = strrchr(path, '/');
    int j = 0;

    base = base ? base + 1 : path;
    playback_lock();
    memset(s_pb.cur_name, 0, sizeof(s_pb.cur_name));
    for (int i = 0; base[i] != '\0' && j < (int)sizeof(s_pb.cur_name) - 1; i++) {
        u8 c = (u8)base[i];
        if (c >= 0x20 && c <= 0x7e) {
            s_pb.cur_name[j++] = (char)c;
        }
    }
    playback_unlock();
}

static int playback_has_delta(void)
{
    int has;

    playback_lock();
    has = (s_pb.pending_delta != 0);
    playback_unlock();
    return has;
}

static int playback_should_abort(void)
{
    if (s_pb.stop_req) {
        return 1;
    }
    if (thread_kill_req()) {
        s_pb.stop_req = 1;
        return 1;
    }
    return playback_has_delta();
}

static int playback_take_delta(void)
{
    int delta;

    playback_lock();
    delta = s_pb.pending_delta;
    s_pb.pending_delta = 0;
    playback_unlock();
    return delta;
}

static int playback_recv_result(void)
{
    if (s_pb.stop_req) {
        return PLAYBACK_RESULT_STOP;
    }
    if (playback_has_delta()) {
        return PLAYBACK_RESULT_SWITCH;
    }
    return PLAYBACK_RESULT_END;
}

static void playback_send_ctrl(int status)
{
    char content[64];

    snprintf(content, sizeof(content),
             "{\"op\":\"PUT\",\"param\":{\"status\":\"%d\"}}", status);
    if (net_ctp_send("TIME_AXIS_PLAY_CTRL", content) < 0) {
        log_error("ctrl %d fail\n", status);
    }
}

static int playback_cmp_time_asc(const void *a, const void *b)
{
    const struct playback_file *fa = (const struct playback_file *)a;
    const struct playback_file *fb = (const struct playback_file *)b;

    return strcmp(fa->time, fb->time);
}

static int playback_parse_one_file(json_object *entry, struct playback_file *out)
{
    json_object *f_obj = json_object_object_get(entry, "f");
    json_object *t_obj;
    const char *path;
    const char *str;

    /* 录像条目带 "y" 字段，照片条目没有，只回放录像 */
    if (!f_obj || !json_object_object_get(entry, "y")) {
        return -1;
    }
    path = json_object_get_string(f_obj);
    if (!path || path[0] == '\0' || strlen(path) >= NET_PLAYBACK_PATH_MAX) {
        return -1;
    }
    memset(out, 0, sizeof(*out));
    snprintf(out->path, sizeof(out->path), "%s", path);
    t_obj = json_object_object_get(entry, "t");
    str = t_obj ? json_object_get_string(t_obj) : NULL;
    if (str) {
        snprintf(out->time, sizeof(out->time), "%s", str);
    }
    t_obj = json_object_object_get(entry, "d");
    str = t_obj ? json_object_get_string(t_obj) : NULL;
    if (str) {
        out->duration = atoi(str);
    }
    return 0;
}

static int playback_parse_files(const char *json_str)
{
    json_object *root = json_tokener_parse(json_str);
    json_object *array;
    int len;
    int count = 0;

    if (!root) {
        log_error("json parse fail\n");
        return -1;
    }
    array = json_object_object_get(root, "file_list");
    if (!array) {
        json_object_put(root);
        return -1;
    }
    len = json_object_array_length(array);
    for (int i = 0; i < len && count < NET_PLAYBACK_MAX_FILES; i++) {
        json_object *entry = json_object_array_get_idx(array, i);
        if (entry && playback_parse_one_file(entry, &s_pb.files[count]) == 0) {
            count++;
        }
    }
    json_object_put(root);
    s_pb.file_count = count;
    if (count > 1) {
        qsort(s_pb.files, count, sizeof(struct playback_file),
              playback_cmp_time_asc);
    }
    log_info("video files=%d\n", count);
    for (int i = 0; i < count; i++) {
        log_info("file[%d] t=%s d=%d %s\n", i,
                 s_pb.files[i].time, s_pb.files[i].duration,
                 s_pb.files[i].path);
    }
    return count > 0 ? 0 : -1;
}

static int playback_fetch_file_list(const char *vf_path)
{
    char ip_str[16];
    char url[NET_PLAYBACK_URL_MAX];
    http_body_obj body;
    httpcli_ctx *ctx;
    const char *path = vf_path;
    httpin_error ret;

    if (net_ctp_get_server_ip_str(ip_str, sizeof(ip_str)) < 0) {
        return -1;
    }
    while (*path == '/') {
        path++;
    }
    snprintf(url, sizeof(url), "http://%s:%d/%s", ip_str,
             NET_PLAYBACK_HTTP_PORT, path);
    log_info("get %s\n", url);

    memset(&body, 0, sizeof(body));
    body.buf_len = NET_PLAYBACK_BODY_SIZE;
    body.buf_count = 1;
    body.p = (char *)malloc(NET_PLAYBACK_BODY_SIZE + 1);
    if (!body.p) {
        return -1;
    }
    ctx = (httpcli_ctx *)calloc(1, sizeof(httpcli_ctx));
    if (!ctx) {
        free(body.p);
        return -1;
    }
    ctx->url = url;
    ctx->priv = &body;
    ctx->connection = "close";
    ctx->timeout_millsec = NET_PLAYBACK_HTTP_TIMEOUT_MS;

    ret = httpcli_get(ctx);
    httpcli_close(ctx);
    free(ctx);
    if (ret == HERROR_OK && body.recv_len > 0) {
        ret = playback_parse_files(body.p) == 0 ? HERROR_OK : HERROR_RESPOND;
    } else {
        log_error("http fail: %d/%u\n", ret, body.recv_len);
        ret = HERROR_RESPOND;
    }
    free(body.p);
    return ret == HERROR_OK ? 0 : -1;
}

static int playback_wait_vf_path(void)
{
    int waited = 0;

    while (waited < NET_PLAYBACK_LIST_WAIT_MS && !s_pb.stop_req) {
        if (thread_kill_req()) {
            s_pb.stop_req = 1;
            break;
        }
        playback_lock();
        int ready = s_pb.has_vf_path;
        playback_unlock();
        if (ready) {
            return 0;
        }
        os_time_dly(1);
        waited += NET_PLAYBACK_TICK_MS;
    }
    return -1;
}

static int playback_load_file_list(void)
{
    char vf_path[NET_PLAYBACK_PATH_MAX];
    int ret;

    playback_lock();
    s_pb.has_vf_path = 0;
    s_pb.vf_path[0] = '\0';
    playback_unlock();

    ret = net_ctp_send("FORWARD_MEDIA_FILES_LIST", NET_PLAYBACK_LIST_REQ_JSON);
    if (ret < 0) {
        log_error("request files list fail\n");
        return -1;
    }
    if (playback_wait_vf_path() < 0) {
        log_error("wait files list timeout\n");
        return -1;
    }
    playback_lock();
    snprintf(vf_path, sizeof(vf_path), "%s", s_pb.vf_path);
    playback_unlock();
    if (vf_path[0] == '\0') {
        log_error("files list path empty\n");
        return -1;
    }
    s_pb.files = (struct playback_file *)malloc(sizeof(struct playback_file) *
                 NET_PLAYBACK_MAX_FILES);
    if (!s_pb.files) {
        return -1;
    }
    s_pb.file_count = 0;
    return playback_fetch_file_list(vf_path);
}

static int playback_read_exact(void *sock, void *buf, u32 len)
{
    u32 got = 0;

    while (got < len) {
        int ret;

        if (playback_should_abort()) {
            return -1;
        }
        ret = sock_recv(sock, (u8 *)buf + got, len - got, 0);
        if (ret > 0) {
            got += (u32)ret;
            continue;
        }
        if (ret == 0 || !sock_recv_timeout(sock)) {
            return -1;
        }
    }
    return 0;
}

static void playback_handle_media_info(const u8 *data, u32 len)
{
    struct media_info info;

    if (len < sizeof(info)) {
        return;
    }
    memcpy(&info, data, sizeof(info));
    if (info.fps >= 1 && info.fps <= NET_PLAYBACK_MAX_FPS) {
        s_pb.fps = (int)info.fps;
    }
    log_info("media %ux%u fps=%u dur=%u\n", info.length,
             info.height, (unsigned)info.fps, (unsigned)info.dur_time);
}

static void playback_pace(u32 *last_frame_ms)
{
    int fps = s_pb.fps > 0 ? s_pb.fps : NET_PLAYBACK_DEFAULT_FPS;
    u32 interval = 1000u / (u32)fps;
    u32 now = sys_timer_get_ms();
    u32 elapsed;
    u32 remain;

    if (*last_frame_ms == 0) {
        *last_frame_ms = now;
        return;
    }
    elapsed = now - *last_frame_ms;
    if (elapsed < interval) {
        remain = interval - elapsed;
        while (remain > 0 && !playback_should_abort()) {
            u32 step = remain > NET_PLAYBACK_PACE_STEP_MS ?
                       NET_PLAYBACK_PACE_STEP_MS : remain;
            os_time_dly((step + NET_PLAYBACK_TICK_MS - 1) / NET_PLAYBACK_TICK_MS);
            remain = remain > step ? remain - step : 0;
        }
    }
    *last_frame_ms = sys_timer_get_ms();
}

static int playback_handle_frame(const struct frm_head *head, u32 *last_frame_ms)
{
    u8 type = head->type & ~(LAST_FREG_MAKER | FAST_PLAY_MAKER);

    switch (type) {
    case MEDIA_INFO_TYPE:
        playback_handle_media_info(s_pb.frame_buf, head->frm_sz);
        *last_frame_ms = 0;
        break;
    case JPEG_TYPE_VIDEO:
        s_pb.frame_cnt++;
        net_stream_disp_playback_frame(s_pb.frame_buf, head->frm_sz);
        playback_pace(last_frame_ms);
        break;
    case PLAY_OVER_TYPE:
        log_info("play over type=0x%02x seq=%u\n",
                 head->type, (unsigned)head->seq);
        return 1;
    default:
        break;
    }
    return 0;
}

static int playback_stream_loop(void)
{
    struct frm_head head;
    u32 last_frame_ms = 0;

    while (1) {
        int ret = playback_read_exact(s_pb.sock, &head, sizeof(head));
        if (ret < 0) {
            return playback_recv_result();
        }
        if (head.frm_sz > NET_PLAYBACK_FRAME_MAX) {
            log_error("frame too large: %u\n", (unsigned)head.frm_sz);
            return PLAYBACK_RESULT_END;
        }
        if (head.frm_sz > 0) {
            ret = playback_read_exact(s_pb.sock, s_pb.frame_buf, head.frm_sz);
            if (ret < 0) {
                return playback_recv_result();
            }
        }
        if (playback_handle_frame(&head, &last_frame_ms)) {
            return PLAYBACK_RESULT_END;
        }
    }
}

static void *playback_connect(unsigned int ip)
{
    void *sock;
    struct sockaddr_in dest;

    sock = sock_reg(AF_INET, SOCK_STREAM, 0, NULL, NULL);
    if (!sock) {
        return NULL;
    }
    memset(&dest, 0, sizeof(dest));
    dest.sin_family = AF_INET;
    dest.sin_addr.s_addr = ip;
    dest.sin_port = htons(NET_PLAYBACK_PORT);
    if (sock_connect(sock, (struct sockaddr *)&dest, sizeof(dest)) != 0) {
        sock_unreg(sock);
        return NULL;
    }
    return sock;
}

static int playback_open_stream(const char *path)
{
    char content[NET_PLAYBACK_PATH_MAX + 64];
    unsigned int ip = net_ctp_get_server_ip();
    int retry;

    if (!ip) {
        return -1;
    }
    snprintf(content, sizeof(content),
             "{\"op\":\"PUT\",\"param\":{\"path\":\"%s\",\"offset\":\"0\"}}",
             path);
    if (net_ctp_send("TIME_AXIS_PLAY", content) < 0) {
        log_error("send TIME_AXIS_PLAY fail\n");
        return -1;
    }
    for (retry = 0; retry < NET_PLAYBACK_CONNECT_RETRY; retry++) {
        s_pb.sock = playback_connect(ip);
        if (s_pb.sock) {
            sock_set_recv_timeout(s_pb.sock, NET_PLAYBACK_RECV_TIMEOUT_MS);
            return 0;
        }
        os_time_dly(NET_PLAYBACK_CONNECT_DELAY);
    }
    log_error("connect %d fail\n", NET_PLAYBACK_PORT);
    return -1;
}

static void playback_close_stream(u8 send_stop)
{
    if (!s_pb.sock) {
        return;
    }
    sock_unreg(s_pb.sock);
    s_pb.sock = NULL;
    if (!send_stop) {
        return;
    }
    playback_send_ctrl(NET_PLAYBACK_CTRL_STOP);
    os_time_dly(NET_PLAYBACK_CTRL_DELAY);
}

static int playback_play_current(void)
{
    int result;

    if (s_pb.cur_index < 0 || s_pb.cur_index >= s_pb.file_count) {
        return PLAYBACK_RESULT_END;
    }
    playback_set_cur_name(s_pb.files[s_pb.cur_index].path);
    if (playback_open_stream(s_pb.files[s_pb.cur_index].path) < 0) {
        return playback_recv_result();
    }
    log_info("play %d/%d: %s\n", s_pb.cur_index + 1,
             s_pb.file_count, s_pb.files[s_pb.cur_index].path);
    s_pb.frame_cnt = 0;
    result = playback_stream_loop();
    log_info("stream end result=%d frames=%u\n",
             result, (unsigned)s_pb.frame_cnt);
    /* 正常播完(PLAY_OVER/对端关闭)时记录仪已释放会话, 不再发 STOP 控制 */
    playback_close_stream(result != PLAYBACK_RESULT_END);
    return result;
}

static void playback_apply_delta(void)
{
    int delta = playback_take_delta();
    int count = s_pb.file_count;

    if (!delta || count <= 0) {
        return;
    }
    delta %= count;
    s_pb.cur_index = (s_pb.cur_index + delta + count) % count;
}

static void playback_wait_command(void)
{
    while (!s_pb.stop_req && !playback_has_delta()) {
        if (thread_kill_req()) {
            s_pb.stop_req = 1;
            break;
        }
        os_time_dly(2);
    }
}

static void playback_loop(void)
{
    u8 play_started = 0;

    while (!s_pb.stop_req) {
        int result;

        /* 进入回放后保持黑屏, 等用户点左/右切换键再开始取流显示 */
        if (!play_started) {
            playback_wait_command();
            if (s_pb.stop_req) {
                break;
            }
            play_started = 1;
        }
        playback_apply_delta();
        result = playback_play_current();
        if (result == PLAYBACK_RESULT_STOP) {
            break;
        }
        if (result == PLAYBACK_RESULT_SWITCH) {
            continue;
        }
        if (s_pb.cur_index + 1 < s_pb.file_count) {
            s_pb.cur_index++;
            continue;
        }
        playback_wait_command();
    }
}

static void playback_cleanup(void)
{
    playback_close_stream(1);
    playback_lock();
    s_pb.cur_name[0] = '\0';
    playback_unlock();
    if (s_pb.files) {
        free(s_pb.files);
        s_pb.files = NULL;
    }
    if (s_pb.frame_buf) {
        NET_PLAYBACK_FREE(s_pb.frame_buf);
        s_pb.frame_buf = NULL;
    }
    s_pb.file_count = 0;
}

static void playback_task(void *priv)
{
    int done = 0;

    (void)priv;
    s_pb.frame_buf = (u8 *)NET_PLAYBACK_MALLOC(NET_PLAYBACK_FRAME_MAX);
    if (!s_pb.frame_buf) {
        log_error("no mem for frame buf\n");
        done = 1;
    }
    if (!done && playback_load_file_list() < 0) {
        done = 1;
    }
    if (!done && net_stream_disp_playback_start() < 0) {
        log_error("disp start fail\n");
        done = 1;
    }
    if (!done) {
        s_pb.cur_index = s_pb.file_count - 1;  /* 默认从最新录像开始 */
        playback_loop();
    }
    playback_cleanup();
    playback_lock();
    s_pb.running = 0;
    playback_unlock();
}

int net_playback_start(void)
{
    int waited;
    int ret;

    if (!s_pb.mutex_ready) {
        if (os_mutex_create(&s_pb.mutex) != OS_NO_ERR) {
            return -1;
        }
        s_pb.mutex_ready = 1;
    }
    playback_lock();
    if (s_pb.running) {
        playback_unlock();
        return 0;
    }
    playback_unlock();
    /* 等上一次线程由 thread_fork_kill 回收，避免 TCB/pid 指针竞态 */
    for (waited = 0; waited < 50 && playback_get_pid(); waited++) {
        os_time_dly(1);
    }
    if (playback_get_pid()) {
        log_error("old worker pid busy: 0x%x\n",
                  (unsigned)playback_get_pid());
        return -1;
    }
    playback_lock();
    s_pb.stop_req = 0;
    s_pb.pending_delta = 0;
    s_pb.has_vf_path = 0;
    s_pb.vf_path[0] = '\0';
    s_pb.cur_name[0] = '\0';
    s_pb.fps = NET_PLAYBACK_DEFAULT_FPS;
    s_pb.running = 1;
    playback_unlock();

    s_pb.pid = 0;
    ret = thread_fork(NET_PLAYBACK_TASK_NAME, NET_PLAYBACK_TASK_PRIO,
                      NET_PLAYBACK_TASK_STACK, NET_PLAYBACK_TASK_QUEUE,
                      &s_pb.pid, playback_task, NULL);
    if (ret) {
        playback_lock();
        s_pb.running = 0;
        playback_unlock();
        s_pb.pid = 0;
        log_error("thread fork fail: %d\n", ret);
        return -1;
    }
    return 0;
}

void net_playback_stop(void)
{
    int waited;

    if (!s_pb.mutex_ready) {
        return;
    }
    playback_lock();
    s_pb.stop_req = 1;
    playback_unlock();

    /* worker 置 running=0 后直接返回，由 thread_fork_kill 异步清 pid */
    for (waited = 0; waited < NET_PLAYBACK_STOP_WAIT_TICKS; waited++) {
        if (!s_pb.running && !playback_get_pid()) {
            break;
        }
        os_time_dly(1);
    }
    if (s_pb.running || playback_get_pid()) {
        log_error("worker stop timeout running=%u pid=0x%x\n",
                  s_pb.running, (unsigned)playback_get_pid());
        if (playback_get_pid()) {
            thread_kill(&s_pb.pid, KILL_FORCE);
            s_pb.pid = 0;
        }
    }
    playback_cleanup();
    s_pb.running = 0;
    net_stream_disp_stop();
}

static int playback_queue_delta(int delta)
{
    int ret = -1;

    if (!s_pb.mutex_ready) {
        return -1;
    }
    playback_lock();
    if (s_pb.running) {
        s_pb.pending_delta += delta;
        ret = 0;
    }
    playback_unlock();
    return ret;
}

int net_playback_prev(void)
{
    return playback_queue_delta(-1);
}

int net_playback_next(void)
{
    return playback_queue_delta(1);
}

int net_playback_get_current_name(char *buf, int len)
{
    if (!buf || len <= 0) {
        return -1;
    }
    buf[0] = '\0';
    if (!s_pb.mutex_ready) {
        return -1;
    }
    playback_lock();
    if (s_pb.cur_name[0]) {
        snprintf(buf, (size_t)len, "%s", s_pb.cur_name);
    }
    playback_unlock();
    return buf[0] ? 0 : -1;
}

void net_playback_on_ctp_notify(const char *topic, const char *content)
{
    char path[NET_PLAYBACK_PATH_MAX] = { 0 };
    json_object *root;
    json_object *param;
    json_object *path_obj;
    const char *str;

    if (!topic || !content || !s_pb.mutex_ready) {
        return;
    }
    if (strcmp(topic, "FORWARD_MEDIA_FILES_LIST") != 0) {
        return;
    }
    root = json_tokener_parse(content);
    if (root) {
        param = json_object_object_get(root, "param");
        path_obj = param ? json_object_object_get(param, "path") : NULL;
        str = path_obj ? json_object_get_string(path_obj) : NULL;
        if (str) {
            snprintf(path, sizeof(path), "%s", str);
        }
        json_object_put(root);
    } else {
        log_error("notify parse fail\n");
    }
    playback_lock();
    snprintf(s_pb.vf_path, sizeof(s_pb.vf_path), "%s", path);
    s_pb.has_vf_path = 1;
    playback_unlock();
}

void net_playback_on_ctp_disconnect(void)
{
    if (!s_pb.mutex_ready) {
        return;
    }
    playback_lock();
    s_pb.stop_req = 1;
    playback_unlock();
}

#endif
