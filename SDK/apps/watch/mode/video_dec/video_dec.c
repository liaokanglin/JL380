#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".video_dec.data.bss")
#pragma data_seg(".video_dec.data")
#pragma const_seg(".video_dec.text.const")
#pragma code_seg(".video_dec.text")
#endif
#include "system/includes.h"
#include "jiffies.h"
extern uint32_t timer_get_ms(void);
#include "app_main.h"
#include "app_config.h"

/* 其它产品未配置手表相册时默认关闭，沿用原有内存及摄像头分支。 */
#ifndef TCFG_WATCH_ALBUM_ENABLE
#define TCFG_WATCH_ALBUM_ENABLE 0
#endif
#include "app_action.h"
#include "key_driver.h"
#include "os/os_api.h"
#include "video_dec.h"
#include "video_dec_ui.h"
#include "app_camera_mpi.h"
#include "playback/app_playback_mpi.h"
#include "playback/app_playback_mpi_priv.h"
#include "fs/fs.h"
#include "file_lock.h"  /* br33_fs_lock/unlock/is_locked: 回放保护锁 */
#include "automute.h"
#include "audio_config.h"
#include "media_file_list.h"
#include "avilib.h"        /* AVI 首帧封面(阶段二): 读侧 API */
#if TCFG_VIDEO0_ENABLE
#include "mp4_player.h"    /* H.264/MP4 并行回放后端(与 AVI 严格串行) */
#endif
#include "lcd_conf.h"

static void vd_fb_pool_release(void);

#if (TCFG_VIDEO0_ENABLE || (TCFG_WATCH_ALBUM_ENABLE && TCFG_APP_VIDEO_DEC_EN)) && TCFG_UI_ENABLE

/* 帧队列预建入口：返回 0 表示成功；手表 PSRAM 分支失败时禁止起播。 */
extern int app_playback_demux_frame_queue_prealloc(uint32_t size);
/* 帧队列常驻块释放：回放退出时配对归还 128KB PSRAM/内部缓冲。 */
extern void app_playback_demux_frame_queue_pool_release(void);


#define LOG_TAG             "[APP_VIDEO_DEC]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"


#ifdef CONFIG_ENABLE_VLIST

/* 内存申请封装: 按"是否实际使能 PSRAM"(TCFG_PSRAM_DEV_ENABLE)选择 psram 堆。
 * 不要改用 TCFG_PSRAM_SIZE 判断: 该容量宏在未使能 PSRAM 的方案里仍 > 0,
 * 会误走 malloc_psram 去初始化 0x14000000 的未映射 PSRAM 区, 触发 hmem 写异常死机 */
#if TCFG_PSRAM_DEV_ENABLE
#define kc_malloc(sz)       malloc_psram(sz)
#define kc_realloc(p, sz)   realloc_psram(p, sz)
#define kc_free(p)          free_psram(p)
#else
#define kc_malloc(sz)       malloc(sz)
#define kc_realloc(p, sz)   realloc(p, sz)
#define kc_free(p)          free(p)
#endif
/*==============================================================================
 * Constants
 *==============================================================================*/
#define VDEC_PB_FB_NAME        "fb5"
#define VDEC_PB_FB_NUM         2
/* 手表只在预览区显示，其他方案沿用 SDK 原尺寸。 */
#if TCFG_WATCH_ALBUM_ENABLE
#define VDEC_PB_WIDTH WATCH_ALBUM_PREVIEW_WIDTH
#define VDEC_PB_HEIGHT WATCH_ALBUM_PREVIEW_HEIGHT
#else
#if TCFG_LCD_W_H_ROTATE_ENABLE
#define VDEC_PB_WIDTH LCD_HEIGHT
#define VDEC_PB_HEIGHT LCD_WIDTH
#else
#define VDEC_PB_WIDTH LCD_WIDTH
#define VDEC_PB_HEIGHT LCD_HEIGHT
#endif
#endif
#define VDEC_VIDEO_BUF_SIZE    (128u * 1024u) /* 帧池实测41KB/JPEG 33~44KB, 256KB过量挤压物理池 */
#define VDEC_AUDIO_BUF_SIZE    (16u * 1024u)
/*==============================================================================
 * Playback fb buffer pool
 *==============================================================================*/
#define VDEC_FB_POOL_SLOTS     2    /* 与 VDEC_PB_FB_NUM 一致: 双缓冲两块不能同址 */
#define VDEC_FB_POOL_ALIGN     16
/* MP4 零拷贝共享输出把 fb5 两块显存直接交给 TinyH264 当"当前帧+参考帧"：
 * 每块除 YUV420 帧本身外还要容纳帧尾 32B 越界读 + 16B 对齐/DPB 分配余量。
 * 320x240: 115200 + 48 = 115248 >= picSizeInMbs*384+47 = 115247。 */
#define VDEC_FB_POOL_EXTRA     48

/*
 * 手表回放的大块显示缓冲放到 PSRAM；原内部 RAM 分配保留供其他方案使用。
 * 原分配接口：phy_malloc(size)，原释放接口：phy_free(ptr)。
 * 两个接口必须成对切换，不能把 PSRAM 地址交给 phy_free/free。
 */
#if TCFG_WATCH_ALBUM_ENABLE && TCFG_PSRAM_DEV_ENABLE
#define VDEC_FB_POOL_MALLOC(size) malloc_psram(size)
#define VDEC_FB_POOL_FREE(ptr)    free_psram(ptr)
#else
#define VDEC_FB_POOL_MALLOC(size) malloc(size)
#define VDEC_FB_POOL_FREE(ptr)    free(ptr)
#endif

/*
 * 回放显示双缓冲池：照片/录像切换时只借出和归还，退出模式后统一释放。
 * 手表 PSRAM 分支不再占用两块 115200 字节的内部物理缓冲。
 * 池独立于 g_vd，避免模式初始化 memset 破坏仍由显示层借用的缓冲信息。
 */
static struct {
    u8    enable;                          /* 仅回放模式内置位, 其余场景不接管 */
    u8    used[VDEC_FB_POOL_SLOTS];        /* 已交给 fb 层的槽 */
    u32   size[VDEC_FB_POOL_SLOTS];        /* 实际分配大小, 复用判据 */
    void *raw[VDEC_FB_POOL_SLOTS];         /* 申请到的原始指针, 供释放 */
    void *aligned[VDEC_FB_POOL_SLOTS];     /* 16 字节对齐后交给 fb 层 */
} g_vd_fb_pool;

static void vd_fb_pool_release(void)
{
    int i;

    g_vd_fb_pool.enable = 0;
    for (i = 0; i < VDEC_FB_POOL_SLOTS; i++) {
        if (g_vd_fb_pool.raw[i]) {
            VDEC_FB_POOL_FREE(g_vd_fb_pool.raw[i]);
            g_vd_fb_pool.raw[i] = NULL;
        }
        g_vd_fb_pool.aligned[i] = NULL;
        g_vd_fb_pool.size[i] = 0;
        g_vd_fb_pool.used[i] = 0;
    }
}

/* fbvirtual.c 弱函数的强定义: 回放期复用固定缓冲, 池满/失败一律返回 NULL
 * 交回默认路径; 返回指针必须 16 字节对齐(fbvirtual.c 对用户指针不补对齐,
 * 而 MP4 零拷贝共享输出要求解码器帧缓冲 16 对齐)。 */
void *fb_virtual_user_alloc_buffer(const char *fb_name, u32 size)
{
    int i;
    void *buf;

    if (!g_vd_fb_pool.enable || !fb_name || strcmp(fb_name, VDEC_PB_FB_NAME)) {
        return NULL;
    }
    for (i = 0; i < VDEC_FB_POOL_SLOTS; i++) {
        if (!g_vd_fb_pool.used[i] && g_vd_fb_pool.size[i] >= size) {
            g_vd_fb_pool.used[i] = 1;
            return g_vd_fb_pool.aligned[i];
        }
    }
    for (i = 0; i < VDEC_FB_POOL_SLOTS; i++) {
        if (!g_vd_fb_pool.used[i]) {
            break;
        }
    }
    if (i >= VDEC_FB_POOL_SLOTS) {
        return NULL;
    }
    /* 额外留出 VDEC_FB_POOL_EXTRA：MP4 零拷贝共享输出要求每块显存 >= w*h*3/2+32
     * (解码器帧尾越界读) + DPB 分配对齐余量。AVI/照片只用前面的 w*h*3/2。 */
    buf = VDEC_FB_POOL_MALLOC(size + VDEC_FB_POOL_EXTRA + VDEC_FB_POOL_ALIGN);
    if (!buf) {
        return NULL;
    }
    if (g_vd_fb_pool.raw[i]) {
        VDEC_FB_POOL_FREE(g_vd_fb_pool.raw[i]);   /* 旧块不够大：配对释放后换块。 */
    }
    g_vd_fb_pool.raw[i] = buf;
    g_vd_fb_pool.size[i] = size + VDEC_FB_POOL_EXTRA;
    g_vd_fb_pool.aligned[i] = buf;
    if ((u32)buf % VDEC_FB_POOL_ALIGN) {
        g_vd_fb_pool.aligned[i] = (void *)(((u32)buf + VDEC_FB_POOL_ALIGN - 1) & ~(VDEC_FB_POOL_ALIGN - 1));
    }
    g_vd_fb_pool.used[i] = 1;
    return g_vd_fb_pool.aligned[i];
}

/* 命中池内缓冲返回 1(已由用户处理, fb 层不要再 free), 其余返回 0 */
int fb_virtual_user_free_buffer(const char *fb_name, void *buf)
{
    int i;

    if (!g_vd_fb_pool.enable || !buf) {
        return 0;
    }
    for (i = 0; i < VDEC_FB_POOL_SLOTS; i++) {
        if (g_vd_fb_pool.used[i] && g_vd_fb_pool.aligned[i] == buf) {
            g_vd_fb_pool.used[i] = 0;
            return 1;
        }
    }
    return 0;
}

/* 池内缓冲的实际可用字节数（含 VDEC_FB_POOL_EXTRA）。MP4 零拷贝共享输出
 * 用它确认两块 fb5 显存足以承载解码器当前帧/参考帧；非本池返回 0。 */
u32 fb_virtual_user_buffer_size(const char *fb_name, void *buf)
{
    int i;

    if (!g_vd_fb_pool.enable || !fb_name || !buf ||
        strcmp(fb_name, VDEC_PB_FB_NAME)) {
        return 0;
    }
    for (i = 0; i < VDEC_FB_POOL_SLOTS; i++) {
        if (g_vd_fb_pool.aligned[i] == buf) {
            return g_vd_fb_pool.size[i];
        }
    }
    return 0;
}

/*
 * 首播前准备显示双缓冲，照片和录像共用；手表 PSRAM 分支失败后不会强行起播。
 * 原内部 RAM 预建策略由非手表 PSRAM 分支保留，便于其他方案继续使用。
 */
static int vd_fb_pool_prime(void)
{
    int i;
    int ready = 0;
    /* fbvirtual.c 按 s_xres*s_yres*bpp/8 请求, YUV420SP bpp=12 ⇒ 320x240 = 115200。
     * 额外加 EXTRA 供 MP4 零拷贝共享输出当解码器当前帧/参考帧使用。 */
    u32 size = (u32)VDEC_PB_WIDTH * VDEC_PB_HEIGHT * 12 / 8 + VDEC_FB_POOL_EXTRA;

    for (i = 0; i < VDEC_FB_POOL_SLOTS; i++) {
        if (g_vd_fb_pool.raw[i] != NULL) {
            ready++;                /* 已在池中或已交给 fb 层 */
            continue;
        }
        g_vd_fb_pool.raw[i] = VDEC_FB_POOL_MALLOC(size + VDEC_FB_POOL_ALIGN);
        if (g_vd_fb_pool.raw[i] == NULL) {
            break;
        }
        g_vd_fb_pool.aligned[i] = g_vd_fb_pool.raw[i];
        if ((u32)g_vd_fb_pool.raw[i] % VDEC_FB_POOL_ALIGN) {
            g_vd_fb_pool.aligned[i] = (void *)(((u32)g_vd_fb_pool.raw[i] + VDEC_FB_POOL_ALIGN - 1) & ~(VDEC_FB_POOL_ALIGN - 1));
        }
        g_vd_fb_pool.size[i] = size;
        g_vd_fb_pool.used[i] = 0;
        ready++;
    }

    return ready;
}

/* 预建失败回滚: 只释放还没交给 fb 层的槽, 已占用的槽留给 fb 层正常归还 */
static void vd_fb_pool_unprime(void)
{
    int i;

    for (i = 0; i < VDEC_FB_POOL_SLOTS; i++) {
        if (g_vd_fb_pool.raw[i] && !g_vd_fb_pool.used[i]) {
            VDEC_FB_POOL_FREE(g_vd_fb_pool.raw[i]);
            g_vd_fb_pool.raw[i] = NULL;
            g_vd_fb_pool.aligned[i] = NULL;
            g_vd_fb_pool.size[i] = 0;
        }
    }
}
/*==============================================================================
 * Global context
 *==============================================================================*/
static struct {
    /* 遗留簿记, 留待未来模式内 LIST UI 使用, 当前不 prefetch */
    u8               **thumb_data;    /* 缩略图指针数组 (由 video_dec 管理) */
    int                thumb_count;   /* thumb_data 已分配条目数(flm 计数清零后仍需按此释放) */
    int                current_index;
    u32                total_sec;      /* 当前播放视频总时长(秒), OPENED事件得到 */
#if TCFG_VIDEO0_ENABLE
    u8   mp4_active;       /* 1=MP4 后端占用中(与 AVI 互斥) */
    u16  mp4_timer;        /* MP4 进度轮询定时器(app_core 500ms), 0=未创建 */
    u32  mp4_cur_sec;      /* MP4 当前播放秒数, 由定时器刷新 */
    u8   mp4_eof_pending;  /* 已投递 MP4 EOF 消息, 防定时器重复投递 */
#endif
    enum video_dec_state state;
#if TCFG_WATCH_ALBUM_ENABLE && TCFG_PSRAM_DEV_ENABLE
    u8 buffers_ready; /* 手表 PSRAM 缓冲全部就绪后才允许起播。 */
#endif
    app_playback_handle_t pb_handle;
    app_camera_handle_t   cam_handle;
    u8   video_playing;
    u8   video_paused;
    u8   photo_showing;
    u8   stopping_for_switch;
    u8   first_frame_seen;
    u16  corruption_skip_count;   /* 跳过预算: 与 file_count 同量级(实测>255), u8 会回绕 */
    // 最近一次导航方向: +1=下一个, -1=上一个(跳过失败项时按此方向走)
    s8   nav_dir;
    u32  play_gen;   /* 播放代号: 每次 video_dec_play 递增, 用于丢弃快切后过期的 SKIP/RECOVER 事件(防重入崩溃) */
    u8   muted;
    u8   mute_before_enter;
    u8   mode_running;
    /* P1: 缩略图 LRU 缓存 — thumb_lru[0] 最近使用, 队尾最久未用。
     * 缓存上限 VIDEO_DEC_THUMB_CACHE_MAX (20张 ~640KB), 超限淘汰队尾。 */
    int  thumb_lru[VIDEO_DEC_THUMB_CACHE_MAX];
    int  thumb_lru_count;
} g_vd;
/* AVI 与 MP4 两个后端任一在播: 停播/删除/拔卡路径必须都走 video_dec_stop_video() */
#if TCFG_VIDEO0_ENABLE
#define VD_VIDEO_ACTIVE()   (g_vd.video_playing || g_vd.video_paused || g_vd.mp4_active)
#else
#define VD_VIDEO_ACTIVE()   (g_vd.video_playing || g_vd.video_paused)
#endif
/*==============================================================================
 * Forward declarations
 *==============================================================================*/
/* 删除菜单状态机(app_core线程): 0=关 1=roller_1选择 2=roller_2二次确认 */
static u8 s_del_menu = 0;
static u8 s_del_sel = 0;      /* roller_1选中: 0=删除所有 1=取消 2=删除当前 */
static u8 s_del_sel2 = 0;     /* roller_2选中: 0=确认 1=取消 */
static u8 s_del_pending = 0;  /* 二次确认待删动作: 1=删当前 2=删所有 */
/* 相册列表指定起始播放文件下标: app_enter_video_dec_mode 从 arg(index+1) 解析写入,
 * video_dec_init 消费后复位(-1=不指定, 维持默认首文件) */
static int s_pending_start_index = -1;
/* 是否从相册六宫格列表进入回放: 是则 BACK 时 UI 层已把屏弹回列表,
 * app 层不再 video_dec_ui_back_to_home 二次弹屏(否则会越过列表直接回 home/聊天) */
static bool s_entered_from_grid = false;
static void vd_set_state(enum video_dec_state new_state);
static int  vd_scan_and_load(void);
static void vd_free_files(void);
static int  vd_open_playback(void);
static void vd_close_playback(void);
static void vd_playback_event_cb(void *priv, int argc, int *argv);
static void vd_dispatch_play_internal(void);
static void vd_close_photo_if_showing(void);
static int  vd_thumb_ensure(int index);  /* P1: 缩略图 LRU ensure */
static void vd_ui_refresh_grid(void);
static void vd_zoom_reset(void);
int video_dec_play(int index);
#if TCFG_APP_VIDEO_REC_EN
int video_rec_repair_avi(const char *path);
#endif
#if TCFG_VIDEO0_ENABLE
static void vd_mp4_stop(void);
#endif
/*==============================================================================
 * State machine
 *==============================================================================*/
static void vd_close_photo_if_showing(void)
{
    // 以句柄为准关闭: 显示失败时 photo_showing 仍为 0, 但管线可能已打开
    if (g_vd.pb_handle) {
        app_playback_image_pipeline_close(g_vd.pb_handle);
        g_vd.photo_showing = 0;
    }
}
// 归一化导航方向: 非法值(memset 后的 0)按 +1 处理
static int vd_nav_dir_norm(void)
{
    if (g_vd.nav_dir != -1) {
        g_vd.nav_dir = 1;
    }
    return g_vd.nav_dir;
}
static void vd_set_state(enum video_dec_state new_state)
{
    enum video_dec_state old = g_vd.state;
    if (old == new_state) {
        return;
    }
    g_vd.state = new_state;
    video_dec_ui_on_state_change(old, new_state);
}
enum video_dec_state video_dec_get_state(void)
{
    return g_vd.state;
}
int video_dec_get_current_index(void)
{
    return g_vd.current_index;
}
int video_dec_get_file_count(void)
{
    return flm_get_count();
}
/*==============================================================================
 * UI helper
 *==============================================================================*/
static void vd_ui_refresh_grid(void)
{
    flm_file_t centry;
    const char *name = NULL;
    if (flm_get_entry(g_vd.current_index, &centry) == 0) {
        name = centry.name[0] ? centry.name : centry.path;
    }
    video_dec_ui_refresh_grid(name, flm_get_count(), g_vd.current_index);
}
/*==============================================================================
 * File scanning
 *==============================================================================*/
static int vd_scan_and_load(void)
{
    /* 模式内重扫前先停六宫格缩略图 worker(防与回放抢 VDEC/VPSS, 双保险) */
    video_dec_thumb_cancel_wait();
    vd_free_files();
    g_vd.current_index = 0;
    s_del_menu = 0;
    if (flm_sd_online() != 0) {
        log_error("vd_scan_and_load: SD not ready\n");
        vd_set_state(VIDEO_DEC_STATE_LIST);
        video_dec_ui_show_alert(1);
        video_dec_ui_refresh_grid(NULL, 0, -1);
        return 0;
    }
    vd_set_state(VIDEO_DEC_STATE_SCANNING);

    flm_scan_and_load();
    int file_count = flm_get_count();

    if (file_count == 0) {
        vd_set_state(VIDEO_DEC_STATE_LIST);
        /* 删空时隐藏 video disp img_obj, 否则残留最后一帧照片 */
        video_dec_ui_clear_video();
        video_dec_ui_refresh_grid(NULL, 0, -1);
        /* 扫描已完成但仍 0 个文件: 卡里有东西却全被过滤(全损坏)时, 与正常空卡区分,
         * 弹一次失败提示, 避免"进回放页一片空白却没有任何提示"。 */
        if (!flm_rebuild_in_progress()) {
            video_dec_ui_show_alert(2);
        }
        return 0;
    }

    /* 分配缩略图指针数组 */
    g_vd.thumb_data = (u8 **)malloc(file_count * sizeof(u8 *));   /* 堆缓冲: 与 free(arr) 配对 */
    if (g_vd.thumb_data) {
        memset(g_vd.thumb_data, 0, file_count * sizeof(u8 *));
    }
    g_vd.thumb_count = file_count;

    /* 遗留: 原 9 格页 prefetch 已删(真缩略图走六宫格页异步引擎, 不再模式内白解码) */
    vd_set_state(VIDEO_DEC_STATE_LIST);
    vd_ui_refresh_grid();
    return file_count;
}

/* 插卡后重扫并自动显示第一个 (kid_camera 应用层 SD_EVENT 调用) */
void video_dec_refresh_after_insert(void)
{
    video_dec_thumb_invalidate();   /* 同名文件内容可能已变, 旧缓存作废 */
    vd_scan_and_load();
    if (flm_get_count() > 0) {
        video_dec_play(0);
    }
}

/* 拔卡: 停播放/关照片, 清索引状态, 隐藏进度标签清显示回空列表 */
void video_dec_clear_on_card_out(void)
{
    video_dec_thumb_invalidate();   /* 拔卡: 旧 path 全部失效 */
    if (VD_VIDEO_ACTIVE()) {
        video_dec_stop_video();
    }
    vd_close_photo_if_showing();
    vd_free_files();  /* 先按旧 file_count 释放缩略图, flm_reset 会把计数清零 */
    flm_reset();
    g_vd.current_index = 0;
    s_del_menu = 0;
    vd_set_state(VIDEO_DEC_STATE_LIST);
    video_dec_ui_time_hide();
    video_dec_ui_clear_video();
    video_dec_ui_refresh_grid(NULL, 0, -1);
    video_dec_ui_show_alert(1);
}
/* 只按入参释放、不读 g_vd: 退出异步线程复用同一份释放逻辑, 入参是已摘除所有权的旧数组 */
static void vd_free_files_ptr(u8 **arr, int count)
{
    int i;

    if (!arr) {
        return;
    }
    for (i = 0; i < count; i++) {
        if (arr[i]) {
            free(arr[i]);           /* 元素是 vd_thumb_decode_tile 的 malloc tile, 必须 free */
            arr[i] = NULL;
        }
    }
    free(arr);
}
static void vd_free_files(void)
{
    /* 遗留簿记: thumb_data 仅服务未来模式内 LIST UI, 当前不再有生成方 */
    /* 按自己记录的条目数释放, 不依赖 flm 计数(删除/拔卡路径会先清零 flm, 按 flm
     * 遍历会漏掉全部缩略图条目 -> 每删一批泄漏 ~294KB) */
    vd_free_files_ptr(g_vd.thumb_data, g_vd.thumb_count);
    g_vd.thumb_data = NULL;
    g_vd.thumb_count = 0;
    g_vd.thumb_lru_count = 0;
}
/*==============================================================================
 * Playback handle management
 *==============================================================================*/
static int vd_open_playback(void)
{
    app_playback_ret_t ret;
    app_playback_display_attr_t attr = {
        .fb_name = VDEC_PB_FB_NAME,
        .fb_num  = VDEC_PB_FB_NUM,
        .width   = VDEC_PB_WIDTH,
        .height  = VDEC_PB_HEIGHT,
    };
    if (g_vd.pb_handle) {
        return 0;
    }
    ret = app_playback_open(&g_vd.pb_handle, &attr);
    if (ret != APP_PLAYBACK_OK) {
        log_error("vd_open_playback: app_playback_open failed, ret=%d\n", ret);
        g_vd.pb_handle = NULL;
        return -1;
    }
    app_playback_set_video_buffer_size(g_vd.pb_handle, VDEC_VIDEO_BUF_SIZE);
    app_playback_set_audio_buffer_size(g_vd.pb_handle, VDEC_AUDIO_BUF_SIZE);
    app_playback_register_event_handler(g_vd.pb_handle, NULL, vd_playback_event_cb);
    return 0;
}
static void vd_close_playback(void)
{
#if TCFG_VIDEO0_ENABLE
    vd_mp4_stop();      /* 防御: 先停 MP4 后端(含音频线程), 再关回放句柄 */
#endif
    if (g_vd.pb_handle) {
        if (g_vd.video_playing) {
            video_dec_stop_video();
        }
        app_playback_close(&g_vd.pb_handle);
        g_vd.pb_handle = NULL;
    }
}
/*==============================================================================
 * Playback event callback
 *==============================================================================*/
static void vd_playback_event_cb(void *priv, int argc, int *argv)
{
    if (argc < 1 || !argv) {
        return;
    }
    int event = argv[0];
    int file_count = flm_get_count();
#if TCFG_VIDEO0_ENABLE
    if (g_vd.mp4_active) {
        /* MP4 播放期间丢弃 AVI 后端残留的 FINISHED/ERROR/CUR_TIME 事件:
         * 事件任务会把 video_playing/video_paused 清零, 让 MP4 变成"孤儿"后端,
         * 后续切文件既不 close 又 open 失败(ERR_STATE), 整段相册被跳过。 */
        return;
    }
#endif
    switch (event) {
    case APP_PLAYBACK_EVENT_OPENED:
        g_vd.total_sec = (argc >= 2) ? (u32)(argv[1] / 1000) : 0;
        break;
    case APP_PLAYBACK_EVENT_STARTED:
        (void)0;
        break;
    case APP_PLAYBACK_EVENT_FIRST_FRAME:
        log_error("event FIRST_FRAME idx=%d (corruption_skip reset)\n", g_vd.current_index);
        g_vd.first_frame_seen = 1;
        g_vd.corruption_skip_count = 0;
        break;
    case APP_PLAYBACK_EVENT_CUR_TIME: {
        if (argc >= 2) {
            int pts_ms = argv[1];
            u32 cur_sec = (u32)(pts_ms / 1000);
            video_dec_ui_update_progress(cur_sec, g_vd.total_sec);
        }
        break;
    }
    case APP_PLAYBACK_EVENT_FINISHED:
        (void)0;
        if (g_vd.pb_handle) {
            app_playback_ret_t ret = app_playback_video_finish(g_vd.pb_handle);
            if (ret != APP_PLAYBACK_OK && ret != APP_PLAYBACK_ERR_NOT_READY) {
                log_error("event FINISHED: finish failed ret=%d\n", ret);
            }
        }
        g_vd.video_playing = 0;
        g_vd.video_paused = 0;
        video_dec_ui_time_hide();
        if (!g_vd.first_frame_seen && file_count > 0 &&
            g_vd.corruption_skip_count < file_count) {
            flm_file_t cur;
            if (flm_get_entry(g_vd.current_index, &cur) == 0) {
                log_error("CORRUPTED video: %s, request skip on app_core\n", cur.path);
            } else {
                log_error("CORRUPTED video: ?, request skip on app_core\n");
            }
            app_send_message(APP_MSG_VIDEO_DEC_SKIP_CORRUPT, 0);
        } else {
            g_vd.corruption_skip_count = 0;
            vd_set_state(VIDEO_DEC_STATE_VIDEO_PLAY);
            vd_ui_refresh_grid();
        }
        break;
    case APP_PLAYBACK_EVENT_STOPPED:
        (void)0;
        g_vd.stopping_for_switch = 0;
        break;
    case APP_PLAYBACK_EVENT_ERROR:
        log_error("event ERROR idx=%d first_frame_seen=%d\n",
                  g_vd.current_index, g_vd.first_frame_seen);
        /* 事件任务绝不碰 pb_handle: 坏视频解码线程已退, 再 stop 与其半死状态竞争 → MMU 崩溃 */

        g_vd.video_playing = 0;
        g_vd.video_paused = 0;
        if (!g_vd.first_frame_seen && file_count > 1 &&
            g_vd.corruption_skip_count < file_count) {
            /* 首帧就失败: 无活跃管线, 直接跳过(app_core) */
            log_error("[VDEC] corrupt(no first frame) idx=%d, skip on app_core (gen=%u)\n",
                      g_vd.current_index, g_vd.play_gen);
            app_send_message2(APP_MSG_VIDEO_DEC_SKIP_CORRUPT, (int)g_vd.play_gen, 0);
        } else {
            /* 中途损坏(管线在fault态)或跳过预算用尽: app_core 上安全停管线后恢复 */
            log_error("[VDEC] mid-stream error idx=%d, recover on app_core (gen=%u)\n",
                      g_vd.current_index, g_vd.play_gen);
            app_send_message2(APP_MSG_VIDEO_DEC_ERR_RECOVER, (int)g_vd.play_gen, 0);
        }
        break;
    }
}
/*==============================================================================
 * Play control: play / pause / resume / stop
 *
 * Design notes:
 *   - video_dec_play(index) opens file[index], photo uses one_image_path,
 *     video uses video_start
 *   - pause/resume: SDK playback has no native pause, use stop+restart
 *   - stop: close video and return to LIST state
 *==============================================================================*/
#if TCFG_VIDEO0_ENABLE
/*==============================================================================
 * H.264/MP4 并行回放(复用 apps/common/video/mp4_player)
 *
 * 与 AVI/MJPG 严格串行: fb5 只有两块池槽且 fb_draw_open 是引用计数, 起 MP4 前
 * 必须先彻底拆掉 AVI 的 VO。进度由 app_core 上 500ms 定时器轮询后端快照。
 *==============================================================================*/
static int vd_path_is_mp4(const char *path)
{
    const char *ext;
    int i;

    if (!path) {
        return 0;
    }
    ext = strrchr(path, '.');
    if (!ext) {
        return 0;
    }
    ext++;
    /* 大小写不敏感: 扫描器把 .MP4/.mp4 都入库, 播放路由必须一致, 否则
     * 混合大小写文件会被送进 AVI 管线甚至触发 video_rec_repair_avi */
    for (i = 0; i < 3; i++) {
        char c = ext[i];

        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }
        if (c != "MP4"[i]) {
            return 0;
        }
    }
    return ext[3] == '\0';
}

/* 定时器回调安全清理: 只关后端, 不删定时器 */
static void vd_mp4_finish(void)
{
    if (g_vd.mp4_active) {
        mp4_player_close();
        g_vd.mp4_active = 0;
    }
    g_vd.video_playing = 0;
    g_vd.video_paused = 0;
    g_vd.first_frame_seen = 0;
}

/* 正常上下文清理: 先删进度定时器, 再关后端 */
static void vd_mp4_stop(void)
{
    if (g_vd.mp4_timer) {
        sys_timer_del(g_vd.mp4_timer);
        g_vd.mp4_timer = 0;
    }
    g_vd.mp4_eof_pending = 0;   /* 使已投递的 EOF 消息失效 */
    vd_mp4_finish();
}

/* app_core 500ms 轮询: 刷新进度; 后端任务退出(repeat=0 EOF)则收尾 */
static void vd_mp4_tick(void *priv)
{
    u32 cur = 0;
    u32 total = 0;
    struct video_player_stats st = {0};

    (void)priv;
    if (!g_vd.mp4_active) {
        return;     /* 定时器由正常上下文统一删除, 这里只做空转 */
    }
    if (mp4_player_get_progress(&cur, &total) == 0) {
        g_vd.mp4_cur_sec = cur / 1000;
        g_vd.total_sec = total / 1000;
        video_dec_ui_update_progress(g_vd.mp4_cur_sec, g_vd.total_sec);
    }
    /* 真正解出画面后才清跳过预算(对齐 AVI 的 FIRST_FRAME 语义)。起播成功但后面
     * 才出错的文件, 不能每次 start 都重置预算, 否则一串坏 MP4 会无限互相跳过。
     * 只在后端仍在运行时清, 避免 EOF 那轮先把本轮失败的预算清零。 */
    mp4_player_get_stats(&st);
    if (mp4_player_is_running() && st.frames > 0) {
        g_vd.corruption_skip_count = 0;
    }
    if (!mp4_player_is_running()) {
        /* EOF/错误退出: 不在定时器回调里关后端(close 会阻塞 app_core, 且不能删
         * 自身定时器)。投递到 app_core 消息上下文统一收尾, pending 防重复投递。 */
        if (!g_vd.mp4_eof_pending) {
            g_vd.mp4_eof_pending = 1;
            if (app_send_message(APP_MSG_VIDEO_DEC_MP4_EOF,
                                 mp4_player_ended_with_error()) != 0) {
                g_vd.mp4_eof_pending = 0;   /* 队列满: 下一轮 500ms 再试 */
            }
        }
    }
}

static int vd_mp4_start(const char *path)
{
    int ret;
    struct mp4_player_cfg cfg;

    /* 先声明占用: AVI 事件任务与 vd_mp4_start 并发, 若等 open 完再置位,
     * 过渡窗口里的残留 ERROR/FINISHED 会带新 play_gen 触发 SKIP/RECOVER,
     * 把刚起的 MP4 拆掉。失败路径统一恢复为 0。 */
    g_vd.mp4_active = 1;
    g_vd.mp4_eof_pending = 0;
    /* 彻底拆掉 AVI 的 VO, 让出 fb5 两个池槽 */
    if (g_vd.pb_handle) {
        app_playback_video_stop(g_vd.pb_handle);
        /* finish() 只清 video_started 不拆 VO; stop() 在 video_started=0 时直接
         * 返回 NOT_READY, 必须显式关 image pipeline, 否则 VO 一直占着 fb5 池槽,
         * MP4 sink 与残留 VO 共用两块缓冲会闪烁/getmap 失败。 */
        app_playback_image_pipeline_close(g_vd.pb_handle);
        g_vd.video_playing = 0;
        g_vd.video_paused = 0;
    }
    /* KID_CAMERA 无 PSRAM: MP4 播放期间归还 AVI 的 128KB 帧队列 */
    app_playback_demux_frame_queue_pool_release();
    /* 建/复用绑定 fb5 的 LVGL 视频 img, 其 fb_data_updata 钩子自动刷帧 */
    video_dec_ui_show_video(path);
    if (!g_vd.muted) {
        app_audio_mute(AUDIO_UNMUTE_DEFAULT);
    }
    memset(&cfg, 0, sizeof(cfg));
    cfg.path    = path;
    cfg.fb_name = VDEC_PB_FB_NAME;
    /* 必须是 fb5 实际几何: fb_draw_open 引用计数不会重设已开 fb5 的尺寸,
     * 尺寸不符会越界; 不做缩放, 非 320x240 流按左上裁剪/留边 */
    cfg.width   = VDEC_PB_WIDTH;
    cfg.height  = VDEC_PB_HEIGHT;
    cfg.repeat  = 0;                       /* 播完停最后一帧 */
    cfg.audio   = g_vd.muted ? 0 : 1;
    /* 首帧软解(TinyH264 深调用链)放到 8KB 的 mp4_player 任务里做; 容器解析仍在
     * app_core, 其任务栈已从 3KB 提升到 5KB(app_main.c task_info_table)。 */
    cfg.defer_first_frame = 1;
    /* 请求零拷贝共享输出：fb5 两块显存同时当解码器当前帧+参考帧, 解码器不再
     * 单独分配 DPB 帧。几何/显存块不符时 mp4_player 自动回退拷贝路径。 */
    cfg.ext_output = 1;

    ret = mp4_player_open(&cfg);
    if (ret == VIDEO_PLAYER_ERR_STATE) {
        /* 上个后端没收干净(残留事件/异常退出): 强关一次再试, 别让整段相册被跳过 */
        log_warn("vd_mp4_start: stale backend, force close and retry\n");
        mp4_player_close();
        ret = mp4_player_open(&cfg);
    }
    if (ret != VIDEO_PLAYER_OK) {
        log_error("vd_mp4_start: open failed ret=%d path=%s\n", ret, path);
        g_vd.mp4_active = 0;
        return ret;                        /* 负值, 由调用方按坏文件跳过 */
    }
    ret = mp4_player_start();
    if (ret != VIDEO_PLAYER_OK) {
        log_error("vd_mp4_start: start failed ret=%d path=%s\n", ret, path);
        mp4_player_close();
        g_vd.mp4_active = 0;
        return ret;
    }
    g_vd.video_playing = 1;
    g_vd.video_paused = 0;
    g_vd.first_frame_seen = 1;
    g_vd.total_sec = 0;
    g_vd.mp4_cur_sec = 0;
    if (!g_vd.mp4_timer) {
        g_vd.mp4_timer = sys_timer_add_2_task(NULL, vd_mp4_tick, 500, "app_core");
        if (!g_vd.mp4_timer) {
            /* 定时器是唯一的进度/EOF 观察者, 加不上就不能让播放继续 */
            log_error("vd_mp4_start: timer add failed, abort\n");
            mp4_player_close();
            g_vd.mp4_active = 0;
            g_vd.video_playing = 0;
            g_vd.video_paused = 0;
            return -1;
        }
    }
    return 0;
}

/* MP4 播放结束(app_core 消息上下文): 关后端、删进度定时器; err=1 表示异常退出,
 * 走与 AVI 相同的坏文件跳过/告警路径; 正常 EOF 停在最后一帧。 */
void video_dec_mp4_eof(int err)
{
    int file_count = flm_get_count();

    if (!g_vd.mp4_eof_pending) {
        return;     /* 已被切文件/返回/退出抢占, 丢弃过期消息 */
    }
    g_vd.mp4_eof_pending = 0;
    vd_mp4_stop();
    video_dec_ui_time_hide();
    if (err) {
        log_error("[VDEC] mp4 aborted mid-stream\n");
        /* 与 video_dec_err_recover 同语义: 预算内跳下一个, 用尽则告警回列表 */
        if (file_count > 1 && g_vd.corruption_skip_count < file_count) {
            g_vd.corruption_skip_count++;
            g_vd.current_index = (g_vd.current_index + vd_nav_dir_norm() + file_count) % file_count;
            video_dec_play(g_vd.current_index);
        } else {
            g_vd.corruption_skip_count = 0;
            video_dec_ui_show_alert(2);
            vd_set_state(VIDEO_DEC_STATE_LIST);
            vd_ui_refresh_grid();
        }
        return;
    }
    g_vd.corruption_skip_count = 0;
    vd_set_state(VIDEO_DEC_STATE_VIDEO_PLAY);
    vd_ui_refresh_grid();
}
#endif /* TCFG_VIDEO0_ENABLE */
int video_dec_play(int index)
{
    app_playback_ret_t ret;
    int file_count = flm_get_count();
#if TCFG_WATCH_ALBUM_ENABLE && TCFG_PSRAM_DEV_ENABLE
    /* 预建失败时拒绝手动起播，避免绕过自动播放保护后再次申请内部大块缓冲。 */
    if (!g_vd.buffers_ready) {
        log_error("[ALBUM_RAM] playback blocked: PSRAM buffers not ready\n");
        video_dec_ui_show_alert(0);
        return -1;
    }
#endif
    /* 新一次播放: 递增代号。此刻之前旧播放的 play_avi 线程若已 post ERROR/FINISHED,
     * 那些过期事件仍带旧 play_gen, app_core 处理 SKIP/RECOVER 时据此丢弃。 */
    g_vd.play_gen++;
    if (index < 0 || index >= file_count) {
        log_error("video_dec_play: invalid index=%d, count=%d\n",
                  index, file_count);
        return -1;
    }
    if (!g_vd.pb_handle) {
        log_error("video_dec_play: pb_handle is NULL\n");
        return -1;
    }
    if (VD_VIDEO_ACTIVE()) {
#if TCFG_VIDEO0_ENABLE
        if (g_vd.mp4_active) {
            /* MP4→任意: 关后端并删进度定时器, 不走 AVI finish */
            vd_mp4_stop();
        } else
#endif
        {
            g_vd.stopping_for_switch = 1;
            ret = app_playback_video_finish(g_vd.pb_handle);
            if (ret != APP_PLAYBACK_OK && ret != APP_PLAYBACK_ERR_NOT_READY) {
                log_error("video_dec_play: finish old video failed ret=%d\n", ret);
            }
            g_vd.video_playing = 0;
            g_vd.video_paused = 0;
        }
    }
    g_vd.current_index = index;
    vd_zoom_reset();       /* 换文件: 缩放回 1x(显示控件照片/视频共用) */
    flm_file_t entry = {0};
    int entry_ok = (flm_get_entry(index, &entry) == 0);
    // 照片解码成功: 保留现有照片管线不关
    int photo_keep = 0;
    if (entry_ok) {
    }
    if (entry_ok && entry.type == VIDEO_DEC_TYPE_PHOTO) {
        /* 坏照片(JPEG头损坏 -> one_image_path 内部 probe 失败, 日志 "failed to probe
         * VDEC pic info ret=-5")会拆掉当前画面变黑屏且不恢复。用有限循环(非递归:
         * app_core 栈仅~3KB, 禁止按坏文件数深递归)自动跳到下一张可解码照片; 若跳到
         * 视频则落入下面的视频分支; 全部损坏才告警。 */
        int photo_tries = 0;
        for (;;) {
            video_dec_ui_time_hide();  /* 视频切照片: 隐藏播放进度标签 */
            video_dec_ui_show_photo(entry.path);
            ret = app_playback_one_image_path(g_vd.pb_handle, entry.path);
            if (ret == APP_PLAYBACK_ERR_BUSY) {
                // 视频 ERROR 事件不碰 pb_handle, video_started 残留 1 会把后续照片全判 busy
                log_error("video_dec_play: photo BUSY, force stop video and retry\n");
                app_playback_video_stop(g_vd.pb_handle);
                g_vd.video_playing = 0;
                g_vd.video_paused = 0;
                ret = app_playback_one_image_path(g_vd.pb_handle, entry.path);
            }
            if (ret == APP_PLAYBACK_OK) {
                vd_set_state(VIDEO_DEC_STATE_PHOTO_VIEW);
                g_vd.photo_showing = 1;
                g_vd.corruption_skip_count = 0;
                photo_keep = 1;
                break;
            }
            if (ret == APP_PLAYBACK_ERR_BUSY) {
                log_error("video_dec_play: photo BUSY after force stop ret=%d (%s), skip\n",
                          ret, entry.path);
            } else {
                log_error("video_dec_play: one_image_path failed ret=%d (corrupt %s), skip\n",
                          ret, entry.path);
            }
            if (file_count <= 1 || ++photo_tries >= file_count) {
                video_dec_ui_show_alert(2);   /* 全部无法解码 */
                entry_ok = 0;
                break;
            }
            g_vd.current_index = (g_vd.current_index + vd_nav_dir_norm() + file_count) % file_count;
            if (flm_get_entry(g_vd.current_index, &entry) != 0) {
                log_error("video_dec_play: flm_get_entry failed idx=%d\n", g_vd.current_index);
                video_dec_ui_show_alert(2);
                entry_ok = 0;
                break;
            }
            if (entry.type != VIDEO_DEC_TYPE_PHOTO) {
                break;  /* 跳到了视频, 交给下面视频分支 */
            }
        }
    }
    // 视频目标或照片解码失败: 关照片管线; 照片→照片复用时不关(免 VO fb 反复 alloc/free)
    if (!photo_keep) {
        vd_close_photo_if_showing();
    }
    if (!entry_ok) {
        return -1;
    }
    if (entry.type != VIDEO_DEC_TYPE_PHOTO) {
        g_vd.first_frame_seen = 0;
        if (!g_vd.muted) {
            app_audio_mute(AUDIO_UNMUTE_DEFAULT);
        }
#if TCFG_VIDEO0_ENABLE
        if (vd_path_is_mp4(entry.path)) {
            /* H.264/MP4 并行回放: 与 AVI 严格串行, MP4 绝不做 AVI 修复 */
            int mret = vd_mp4_start(entry.path);
            if (mret != 0) {
                log_error("video_dec_play: mp4_start failed, ret=%d path=%s\n",
                          mret, entry.path);
                if (file_count > 1 && g_vd.corruption_skip_count < file_count) {
                    app_send_message2(APP_MSG_VIDEO_DEC_SKIP_CORRUPT, (int)g_vd.play_gen, 0);
                } else {
                    video_dec_ui_show_alert(2);
                }
                return -1;
            }
        } else
#endif
        {
            video_dec_ui_show_video(entry.path);
            /* MP4 期间归还的 AVI 128KB 帧队列在此收回(幂等); 失败不阻断, 起播时再建 */
            if (app_playback_demux_frame_queue_prealloc(VDEC_VIDEO_BUF_SIZE) != 0) {
                log_error("video_dec_play: frame queue prealloc failed, continue\n");
            }
            ret = app_playback_video_start(g_vd.pb_handle, entry.path);
            if (ret == APP_PLAYBACK_ERR_BUSY) {
                /* [FIX] 上次FINISHED/ERROR未正确清理，底层video_started仍为1，强制stop后重试 */
                log_error("video_dec_play: BUSY, force stop and retry\n");
                app_playback_video_stop(g_vd.pb_handle);
                ret = app_playback_video_start(g_vd.pb_handle, entry.path);
            }
#if TCFG_APP_VIDEO_REC_EN
            if (ret == APP_PLAYBACK_ERR_IO || ret == APP_PLAYBACK_ERR_NOT_FOUND) {
                /* 仅对打不开/解析失败的损坏 AVI 修复一次, 其他错误类型不动文件 */
                log_error("video_dec_play: video_start failed ret=%d path=%s, repairing\n",
                          ret, entry.path);
                if (video_rec_repair_avi(entry.path) == 0) {
                    ret = app_playback_video_start(g_vd.pb_handle, entry.path);
                }
            }
#endif
            if (ret != APP_PLAYBACK_OK) {
                log_error("video_dec_play: video_start failed, ret=%d path=%s\n", ret, entry.path);
                /* 单个文件起播失败: 复用跳过预算, 经消息队列静默跳下一个(不递归);
                 * 预算用尽=整段都放不了, 才提示一次 */
                if (file_count > 1 && g_vd.corruption_skip_count < file_count) {
                    app_send_message2(APP_MSG_VIDEO_DEC_SKIP_CORRUPT, (int)g_vd.play_gen, 0);
                } else {
                    video_dec_ui_show_alert(2);
                }
                return -1;
            }
        }
        g_vd.video_playing = 1;
        g_vd.video_paused = 0;
        vd_set_state(VIDEO_DEC_STATE_VIDEO_PLAY);
    }
    vd_ui_refresh_grid();
    return 0;
}
int video_dec_pause_video(void)
{
#if TCFG_VIDEO0_ENABLE
    if (g_vd.mp4_active) {
        if (!g_vd.video_playing || g_vd.video_paused) {
            return -1;
        }
        if (!mp4_player_is_running()) {
            return -1;      /* 后端已结束, 等 EOF 消息收尾, 不在这里改状态 */
        }
        if (mp4_player_pause() != VIDEO_PLAYER_OK) {
            log_error("pause_video: mp4 pause failed\n");
            return -1;
        }
        g_vd.video_paused = 1;
        g_vd.video_playing = 0;
        return 0;
    }
#endif
    if (!g_vd.video_playing || g_vd.video_paused) {
        return -1;
    }
    app_playback_ret_t ret = app_playback_video_pause(g_vd.pb_handle);
    if (ret != APP_PLAYBACK_OK) {
        log_error("pause_video: pause failed ret=%d\n", ret);
        return -1;
    }
    g_vd.video_paused = 1;
    g_vd.video_playing = 0;
    return 0;
}
int video_dec_resume_video(void)
{
#if TCFG_VIDEO0_ENABLE
    if (g_vd.mp4_active) {
        int mret = mp4_player_resume();
        if (mret != VIDEO_PLAYER_OK) {
            /* 后端已结束(repeat=0 EOF)或出错: 按播放结束处理。这里在 app_core
             * 消息上下文, 可以安全地 stop(删定时器)并做正常结束的 UI 收尾。 */
            log_error("resume_video: mp4 resume failed ret=%d\n", mret);
            vd_mp4_stop();
            video_dec_ui_time_hide();
            vd_set_state(VIDEO_DEC_STATE_VIDEO_PLAY);
            vd_ui_refresh_grid();
            return -1;
        }
        g_vd.video_paused = 0;
        g_vd.video_playing = 1;
        return 0;
    }
#endif
    if (!g_vd.video_paused) {
        return -1;
    }
    if (g_vd.current_index < 0 || g_vd.current_index >= flm_get_count()) {
        log_error("resume_video: invalid index=%d\n", g_vd.current_index);
        return -1;
    }
    app_playback_ret_t ret = app_playback_video_resume(g_vd.pb_handle);
    if (ret != APP_PLAYBACK_OK) {
        log_error("resume_video: resume failed ret=%d\n", ret);
        return -1;
    }
    g_vd.video_paused = 0;
    g_vd.video_playing = 1;
    return 0;
}
int video_dec_stop_video(void)
{
    if (!g_vd.video_playing && !g_vd.video_paused &&
#if TCFG_VIDEO0_ENABLE
        !g_vd.mp4_active &&
#endif
        g_vd.state != VIDEO_DEC_STATE_VIDEO_PLAY) {
        return -1;
    }
#if TCFG_VIDEO0_ENABLE
    if (g_vd.mp4_active) {
        vd_mp4_stop();
    } else
#endif
        if (g_vd.pb_handle) {
            app_playback_video_stop(g_vd.pb_handle);
        }
    g_vd.video_playing = 0;
    g_vd.video_paused = 0;
    video_dec_ui_time_hide();
    video_dec_ui_close_video();
    return 0;
}
int video_dec_video_progress(u32 *current_sec, u32 *total_sec)
{
    u32 cur = 0;
    u32 tot = 0;

#if TCFG_VIDEO0_ENABLE
    if (g_vd.mp4_active) {
        cur = g_vd.mp4_cur_sec;
        tot = g_vd.total_sec;
    }
#endif
    if (current_sec) {
        *current_sec = cur;
    }
    if (total_sec) {
        *total_sec = tot;
    }
    return 0;
}
/*==============================================================================
 * Mute control
 *==============================================================================*/
int video_dec_set_mute(int mute)
{
    if (mute) {
        app_audio_mute(AUDIO_MUTE_DEFAULT);
        g_vd.muted = 1;
    } else {
        app_audio_mute(AUDIO_UNMUTE_DEFAULT);
        g_vd.muted = 0;
    }
    return 0;
}
/* 只做静音恢复动作、不写 g_vd: 退出异步线程只调本函数 */
static void vd_mute_restore_apply(u8 mute_on)
{
    if (mute_on) {
        app_audio_mute(AUDIO_MUTE_DEFAULT);
    } else {
        app_audio_mute(AUDIO_UNMUTE_DEFAULT);
    }
}
void video_dec_mode_exit_mute_restore(void)
{
    vd_mute_restore_apply(g_vd.mute_before_enter);
    g_vd.muted = g_vd.mute_before_enter;
}
/*==============================================================================
 * Legacy photo/video view interfaces
 *==============================================================================*/
static int vd_find_index_by_path(const char *path, u8 type_filter, int filter_enable)
{
    int i;
    int file_count = flm_get_count();
    if (!path || !path[0]) {
        return -1;
    }
    for (i = 0; i < file_count; i++) {
        flm_file_t f;
        if (flm_get_entry(i, &f) != 0) {
            continue;
        }
        if (strcmp(f.path, path) != 0) {
            continue;
        }
        if (filter_enable && f.type != type_filter) {
            continue;
        }
        return i;
    }
    return -1;
}
int video_dec_view_photo(const char *path)
{
    int idx = vd_find_index_by_path(path, VIDEO_DEC_TYPE_PHOTO, 1);
    if (idx < 0) {
        log_error("video_dec_view_photo: not found path=%s\n", path ? path : "<null>");
        return -1;
    }
    return video_dec_play(idx);
}
int video_dec_play_video(const char *path)
{
    int idx = vd_find_index_by_path(path, VIDEO_DEC_TYPE_VIDEO, 1);
    if (idx < 0) {
        log_error("video_dec_play_video: not found path=%s\n", path ? path : "<null>");
        return -1;
    }
    return video_dec_play(idx);
}
/*==============================================================================
 * Dispatch functions (called by app_msg_handler)
 *==============================================================================*/
/* 坏视频跳过: 由 APP_MSG_VIDEO_DEC_SKIP_CORRUPT 在 app_core 触发(见事件回调注释),
 * 保证所有 pb_handle 操作都在 app_core 单线程完成。 */
void video_dec_skip_corrupt(u32 gen)
{
    int file_count = flm_get_count();

    if (gen != g_vd.play_gen) {
        /* 过期事件: 快切后当前已是别的播放, 丢弃防止重入 video_dec_play。 */
        log_error("skip_corrupt: stale gen=%u cur=%u, drop\n", gen, g_vd.play_gen);
        return;
    }
    if (file_count <= 0) {
        return;
    }
    g_vd.corruption_skip_count++;
    g_vd.current_index = (g_vd.current_index + vd_nav_dir_norm() + file_count) % file_count;
    log_error("skip_corrupt: -> idx=%d (skip_cnt=%d)\n",
              g_vd.current_index, g_vd.corruption_skip_count);
    video_dec_play(g_vd.current_index);
}
/* 坏视频中途损坏错误恢复: 由 APP_MSG_VIDEO_DEC_ERR_RECOVER 在 app_core 触发。所有
 * pb_handle 拆除都在 app_core 单线程(事件任务里停半死管线会崩)。先安全停, 再过滤跳
 * 下一个可播文件; 预算用尽则回列表告警。 */
void video_dec_err_recover(u32 gen)
{
    int file_count = flm_get_count();

    if (gen != g_vd.play_gen) {
        /* 过期事件: 快切后当前已是别的播放, 丢弃防止重入。 */
        return;
    }
    if (g_vd.pb_handle) {
        /* 用 finish 不用 stop: stop 会 app_playback_image_pipeline_close 拆刚才还在流式
         * 解码的活跃 VDEC/VPSS/VO 管线(拆除顺序VO->VPSS->VDEC, VDEC最后停, worker/DSP还
         * 有活时先拆下游 -> MMU/DSP崩溃)。finish 只拆 play_avi/demux 线程, 不关管线, 留给
         * 下一个同分辨率文件(全640x480)复用(与正常切换视频同一条不崩的路径)。 */
        app_playback_video_finish(g_vd.pb_handle);
    }
    g_vd.video_playing = 0;
    g_vd.video_paused = 0;
    video_dec_ui_close_video();
    if (file_count > 1 && g_vd.corruption_skip_count < file_count) {
        g_vd.corruption_skip_count++;
        g_vd.current_index = (g_vd.current_index + vd_nav_dir_norm() + file_count) % file_count;
        video_dec_play(g_vd.current_index);
    } else {
        g_vd.corruption_skip_count = 0;
        video_dec_ui_show_alert(2);
        vd_set_state(VIDEO_DEC_STATE_LIST);
        vd_ui_refresh_grid();
    }
}
/* 长按OK: 弹出/收起删除菜单(roller_1)。视频播放中不弹, 防误删正在播放的文件。 */
void video_dec_dispatch_show_del_menu(void)
{
    if (s_del_menu) {
        s_del_menu = 0;
        s_del_pending = 0;
        video_dec_ui_del_menu_hide();
        return;
    }
    if (flm_get_count() <= 0) {
        return;
    }
    s_del_menu = 1;
    s_del_sel = 2;  /* 默认停"删除当前"(最常用) */
    s_del_sel2 = 0; /* 二次确认默认停"确认" */
    video_dec_ui_del_menu_show(s_del_sel);
}
/* 删除菜单按键导航(UI 侧主调, 见 APP_MSG_VIDEO_DEC_DEL_MENU_NAV):
 * level 1=roller_1(删除所有/取消/删除当前 三项), 2=roller_2(确认/取消 两项);
 * dir +1=下一个 / -1=上一个。
 *
 * 以屏上 roller 可见为准同步 s_del_menu: 模式内重扫(vd_scan_and_load)/拔卡会把
 * s_del_menu 清 0, 但 roller 仍在屏上; 若不重新同步, 之后的 AD0/AD2 会按
 * "菜单已关"处理成翻文件, 表现为 roller 怎么按都不动。 */
void video_dec_del_menu_nav(int level, int dir)
{
    if (level == 2) {
        s_del_menu = 2;
        s_del_sel2 ^= 1;                      /* 两项, 下一个/上一个都是切换 */
        video_dec_ui_del_menu_set_sel2(s_del_sel2);
        return;
    }
    s_del_menu = 1;
    s_del_sel = (u8)((s_del_sel + (dir > 0 ? 1 : 2)) % 3);
    video_dec_ui_del_menu_set_sel(s_del_sel);
}
void video_dec_dispatch_play(void)
{
    int file_count = flm_get_count();
    if (s_del_menu == 1) {
        if (s_del_sel == 0) {          /* 删除所有 -> 二次确认 */
            s_del_pending = 2;
            s_del_menu = 2;
            s_del_sel2 = 0;
            video_dec_ui_del_menu_confirm();
        } else if (s_del_sel == 2) {   /* 删除当前 -> 二次确认 */
            s_del_pending = 1;
            s_del_menu = 2;
            s_del_sel2 = 0;
            video_dec_ui_del_menu_confirm();
        } else {                       /* 取消 */
            s_del_menu = 0;
            video_dec_ui_del_menu_hide();
        }
        return;
    }
    if (s_del_menu == 2) {
        if (s_del_sel2 == 1) {         /* roller_2 选"取消": 收起菜单, 不删 */
            s_del_pending = 0;
            s_del_menu = 0;
            video_dec_ui_del_menu_hide();
            return;
        }
        if (s_del_pending == 1) {
            video_dec_delete_selected();
        } else if (s_del_pending == 2) {
            video_dec_delete_all();
        }
        s_del_pending = 0;
        s_del_menu = 0;
        video_dec_ui_del_menu_hide();
        return;
    }
    flm_file_t centry;
    const char *log_path = "<none>";
    if (file_count > 0 && g_vd.current_index >= 0 &&
        g_vd.current_index < file_count &&
        flm_get_entry(g_vd.current_index, &centry) == 0) {
        log_path = centry.path;
    }

    switch (g_vd.state) {
    case VIDEO_DEC_STATE_LIST:
        (void)0;
        vd_dispatch_play_internal();
        break;
    case VIDEO_DEC_STATE_PHOTO_VIEW:
        if (file_count > 0) {
            g_vd.current_index++;
            if (g_vd.current_index >= file_count) {
                g_vd.current_index = 0;
            }
            g_vd.nav_dir = 1;   // OK 键语义 = 下一张
            video_dec_play(g_vd.current_index);
        }
        break;
    case VIDEO_DEC_STATE_VIDEO_PLAY:
        if (g_vd.video_paused) {
            video_dec_resume_video();
        } else if (g_vd.video_playing) {
            video_dec_pause_video();
        } else {
            video_dec_play(g_vd.current_index);
        }
        break;
    default:
        (void)0;
        break;
    }
}
static void vd_dispatch_play_internal(void)
{
    if (flm_get_count() <= 0 || g_vd.current_index < 0) {
        return;
    }
    video_dec_play(g_vd.current_index);
}
void video_dec_dispatch_next(void)
{
    int file_count = flm_get_count();
    if (s_del_menu == 1) {
        s_del_sel = (u8)((s_del_sel + 1) % 3);
        video_dec_ui_del_menu_set_sel(s_del_sel);
        return;
    }
    if (s_del_menu == 2) {
        return;
    }
    flm_file_t centry;
    const char *log_path = "<none>";
    if (file_count > 0 && g_vd.current_index >= 0 &&
        g_vd.current_index < file_count &&
        flm_get_entry(g_vd.current_index, &centry) == 0) {
        log_path = centry.path;
    }

    switch (g_vd.state) {
    case VIDEO_DEC_STATE_LIST:
        if (file_count > 0) {
            g_vd.current_index++;
            if (g_vd.current_index >= file_count) {
                g_vd.current_index = 0;
            }
            /* 遗留: 原 9 格页 prefetch 已删(缩略图由六宫格页引擎负责) */
            vd_ui_refresh_grid();
        }
        break;
    case VIDEO_DEC_STATE_PHOTO_VIEW:
    case VIDEO_DEC_STATE_VIDEO_PLAY:
        if (file_count > 0) {
            g_vd.current_index++;
            if (g_vd.current_index >= file_count) {
                g_vd.current_index = 0;
            }
            g_vd.nav_dir = 1;
            video_dec_play(g_vd.current_index);
        }
        break;
    default:
        break;
    }
}
void video_dec_dispatch_prev(void)
{
    int file_count = flm_get_count();
    if (s_del_menu == 1) {
        s_del_sel = (u8)((s_del_sel + 2) % 3);
        video_dec_ui_del_menu_set_sel(s_del_sel);
        return;
    }
    if (s_del_menu == 2) {
        return;
    }
    flm_file_t centry;
    const char *log_path = "<none>";
    if (file_count > 0 && g_vd.current_index >= 0 &&
        g_vd.current_index < file_count &&
        flm_get_entry(g_vd.current_index, &centry) == 0) {
        log_path = centry.path;
    }

    switch (g_vd.state) {
    case VIDEO_DEC_STATE_LIST:
        if (file_count > 0) {
            g_vd.current_index--;
            if (g_vd.current_index < 0) {
                g_vd.current_index = file_count - 1;
            }
            /* 遗留: 原 9 格页 prefetch 已删(缩略图由六宫格页引擎负责) */
            vd_ui_refresh_grid();
        }
        break;
    case VIDEO_DEC_STATE_PHOTO_VIEW:
    case VIDEO_DEC_STATE_VIDEO_PLAY:
        if (file_count > 0) {
            g_vd.current_index--;
            if (g_vd.current_index < 0) {
                g_vd.current_index = file_count - 1;
            }
            g_vd.nav_dir = -1;
            video_dec_play(g_vd.current_index);
        }
        break;
    default:
        break;
    }
}

/* 松手检测必须在 UI 内做: 端口层只把长按后 UP 转给 app, 按住 >=8s 的 UP 被改写成 HOLD_8SEC 吞掉;
 * 时序: 上一步切换完成才挂 200ms 单次 timeout(app_core 任务执行), 不堆积切文件请求、不在 play 未返回时重入 */
#define VIDEO_DEC_NAV_REPEAT_MS   200
static s8  s_nav_repeat_dir;         /* 0=未启动, ±1=方向 */
static u16 s_nav_repeat_gen;         /* 代际号: 丢弃 stop 之后仍在途的旧 timeout */
static u16 s_nav_repeat_timer;       /* sys_timeout_add_2_task 返回的 id, 0=无 */
static int s_nav_repeat_left;        /* 本次长按还剩多少步(按文件数封顶一圈) */

static void video_dec_nav_repeat_schedule(void);

void video_dec_nav_repeat_stop(void)
{
    s_nav_repeat_dir = 0;
    s_nav_repeat_left = 0;
    s_nav_repeat_gen++;
    if (s_nav_repeat_timer) {
        sys_timeout_del(s_nav_repeat_timer);
        s_nav_repeat_timer = 0;
    }
}

static void video_dec_nav_repeat_step(void)
{
    if (s_nav_repeat_dir > 0) {
        video_dec_dispatch_next();
    } else {
        video_dec_dispatch_prev();
    }
}

static void video_dec_nav_repeat_tick(void *priv)
{
    u16 gen = (u16)(u32)priv;
    int file_count = flm_get_count();

    if (!s_nav_repeat_dir || gen != s_nav_repeat_gen) {
        return;     /* 已停止/已换代: 在途的旧 timeout 直接丢弃 */
    }
    s_nav_repeat_timer = 0;
    if ((g_vd.state != VIDEO_DEC_STATE_PHOTO_VIEW &&
         g_vd.state != VIDEO_DEC_STATE_VIDEO_PLAY) ||
        s_del_menu || file_count <= 1 || s_nav_repeat_left <= 0) {
        video_dec_nav_repeat_stop();
        return;
    }
    s_nav_repeat_left--;
    video_dec_nav_repeat_step();
    if (s_nav_repeat_dir && s_nav_repeat_left > 0) {
        video_dec_nav_repeat_schedule();
    } else {
        video_dec_nav_repeat_stop();
    }
}

static void video_dec_nav_repeat_schedule(void)
{
    s_nav_repeat_timer = sys_timeout_add_2_task((void *)(u32)s_nav_repeat_gen,
                         video_dec_nav_repeat_tick,
                         VIDEO_DEC_NAV_REPEAT_MS, "app_core");
    if (!s_nav_repeat_timer) {
        video_dec_nav_repeat_stop();
    }
}

void video_dec_nav_repeat_start(int dir)
{
    int file_count = flm_get_count();

    video_dec_nav_repeat_stop();
    if ((dir != 1 && dir != -1) || file_count <= 1) {
        return;
    }
    if ((g_vd.state != VIDEO_DEC_STATE_PHOTO_VIEW &&
         g_vd.state != VIDEO_DEC_STATE_VIDEO_PLAY) || s_del_menu) {
        return;
    }
    s_nav_repeat_dir = (s8)dir;
    s_nav_repeat_left = file_count;      /* 一圈: 走满文件数步正好回到起点 */
    s_nav_repeat_gen++;
    s_nav_repeat_left--;
    video_dec_nav_repeat_step();
    if (s_nav_repeat_dir && s_nav_repeat_left > 0) {
        video_dec_nav_repeat_schedule();
    } else {
        video_dec_nav_repeat_stop();
    }
}
void video_dec_dispatch_back(void)
{
    video_dec_nav_repeat_stop();
    if (s_del_menu == 2) {
        s_del_menu = 1;
        s_del_pending = 0;
        video_dec_ui_del_menu_show(s_del_sel);
        return;
    }
    if (s_del_menu == 1) {
        s_del_menu = 0;
        video_dec_ui_del_menu_hide();
        return;
    }
    switch (g_vd.state) {
    case VIDEO_DEC_STATE_PHOTO_VIEW:
        /* 回放为纯全屏浏览(LIST无缩略图渲染=白屏), 看图时BACK直接回主页不落空列表 */
        vd_close_photo_if_showing();
        video_dec_ui_time_hide();
        vd_set_state(VIDEO_DEC_STATE_LIST);
        if (!s_entered_from_grid) {
            video_dec_ui_back_to_home();
        }
        break;
    case VIDEO_DEC_STATE_VIDEO_PLAY:
        video_dec_stop_video();
        vd_set_state(VIDEO_DEC_STATE_LIST);
        if (!s_entered_from_grid) {
            video_dec_ui_back_to_home();
        }
        break;
    case VIDEO_DEC_STATE_LIST:
    default:
        if (!s_entered_from_grid) {
            video_dec_ui_back_to_home();
        }
        break;
    }
}
/*==============================================================================
 * P2: Volume control (仅 VIDEO_PLAY 状态有效)
 * 显式操作 APP_AUDIO_STATE_MUSIC 通道 (视频回放音量), 不依赖"当前通道"。
 *==============================================================================*/
#define VDEC_VOL_STEP       1
int video_dec_volume_up(void)
{
    if (g_vd.state != VIDEO_DEC_STATE_VIDEO_PLAY) {
        return -1;
    }
    s16 vol = app_audio_get_volume(APP_AUDIO_STATE_MUSIC);
    app_audio_set_volume(APP_AUDIO_STATE_MUSIC, vol + VDEC_VOL_STEP, 1);
    return 0;
}
int video_dec_volume_down(void)
{
    if (g_vd.state != VIDEO_DEC_STATE_VIDEO_PLAY) {
        return -1;
    }
    s16 vol = app_audio_get_volume(APP_AUDIO_STATE_MUSIC);
    if (vol > 0) {
        app_audio_set_volume(APP_AUDIO_STATE_MUSIC, vol - VDEC_VOL_STEP, 1);
    }
    return 0;
}
int video_dec_volume_get(void)
{
    return (int)app_audio_get_volume(APP_AUDIO_STATE_MUSIC);
}

/*==============================================================================
 * 照片数字缩放 (AD2 长按循环: 1x -> 1.5x -> 2x -> 3x -> 1x)
 *  - 只对"照片浏览态"生效; 视频播放中/删除菜单弹出时直接忽略(视频不做缩放)
 *  - 实际缩放由 video_dec_ui_set_zoom() 投 RPC 到 LVGL 线程应用
 *==============================================================================*/
static const u32 s_vd_zoom_scales[] = { 256, 384, 512, 768 };   /* LVGL: 256 = 1x */
static u8 s_vd_zoom_idx = 0;

static int vd_zoom_can(void)
{
    flm_file_t fe;

    if (g_vd.state != VIDEO_DEC_STATE_PHOTO_VIEW || g_vd.video_playing || s_del_menu) {
        return 0;
    }
    if (flm_get_entry(g_vd.current_index, &fe) != 0) {
        return 0;
    }
    return fe.type == 0;    /* 0 = PHOTO */
}

/* 换文件/退出回放: 缩放回 1x(照片与视频共用同一个 fb5 显示控件) */
static void vd_zoom_reset(void)
{
    s_vd_zoom_idx = 0;
    video_dec_ui_set_zoom(s_vd_zoom_scales[0]);
}

int video_dec_zoom_cycle(void)
{
    if (!vd_zoom_can()) {
        return -1;
    }
    /* 最后一档再按键回到 1x, 一个键完成放大与缩小 */
    s_vd_zoom_idx = (u8)((s_vd_zoom_idx + 1) % ARRAY_SIZE(s_vd_zoom_scales));
    video_dec_ui_set_zoom(s_vd_zoom_scales[s_vd_zoom_idx]);
    log_info("zoom cycle: %d/256\n", (int)s_vd_zoom_scales[s_vd_zoom_idx]);
    return 0;
}

/*==============================================================================
 * P2: 批量删除 / 一键清空
 *  - 加锁(保护)文件跳过 (video_dec_delete_file 返回 -2)
 *  - 删除后重新扫描刷新列表与缩略图 LRU
 *==============================================================================*/
/* 删除当前选中文件; 返回 0=成功, -2=加锁跳过, -1=失败。 */
int video_dec_delete_selected(void)
{
    int file_count = flm_get_count();
    if (g_vd.current_index < 0 || g_vd.current_index >= file_count) {
        log_error("delete_selected: invalid index=%d\n", g_vd.current_index);
        return -1;
    }
    /* 删除前先关闭当前显示管线(照片/视频), 否则管线仍持有已删文件的解码资源且残留
     * 在屏上(对抗审查确认的 PHOTO_VIEW 删除残留 bug)。 */
    if (g_vd.photo_showing) {
        vd_close_photo_if_showing();
    }
    if (VD_VIDEO_ACTIVE()) {
        video_dec_stop_video();
    }
    flm_file_t f;
    if (flm_get_entry(g_vd.current_index, &f) != 0) {
        return -1;
    }
    /* 删后停在原位: 同 index 即原下一张, 删最后一张落到新最后一张 */
    int next_index = g_vd.current_index;
    int ret = video_dec_delete_file(f.path);
    if (ret == 0) {
        video_dec_thumb_invalidate();   /* 删除后 flm 索引前移, path 键缓存作废 */
        vd_scan_and_load();
        if (flm_get_count() > 0) {
            if (next_index >= flm_get_count()) {
                next_index = flm_get_count() - 1;
            }
            video_dec_play(next_index);  /* 停在原位, 不留黑屏 */
        } else {
            video_dec_ui_refresh_grid(NULL, 0, -1);
        }
    }
    return ret;
}
/* 一键清空: 删除全部非加锁文件, 返回成功删除数。 */
int video_dec_delete_all(void)
{
    /* 删除前关闭当前显示管线(见 delete_selected 注释) */
    if (g_vd.photo_showing) {
        vd_close_photo_if_showing();
    }
    if (VD_VIDEO_ACTIVE()) {
        video_dec_stop_video();
    }
    /* 逐个删 index 0 因 B+ 树遍历顺序错乱不可靠, 改用 flm_free_all 物理删除全部(写保护跳过) */
    int deleted = flm_free_all();
    video_dec_thumb_invalidate();   /* 全删: path 键缓存作废 */
    vd_scan_and_load();
    if (flm_get_count() > 0) {
        video_dec_play(g_vd.current_index);  /* 仍有(加锁)文件则显示首个, 不留黑屏 */
    } else {
        video_dec_ui_refresh_grid(NULL, 0, -1);
    }
    return deleted;
}

/*==============================================================================
 * File operations
 *==============================================================================*/
int video_dec_scan_files(video_dec_file_t **list, int *count)
{
    if (list) {
        *list = NULL;
    }
    if (count) {
        *count = flm_get_count();
    }
    return 0;
}
void video_dec_free_file_list(video_dec_file_t *list, int count)
{
    (void)list;
    (void)count;
}
/*==============================================================================
 * 缩略图 LRU 缓存管理 (P1)
 *
 * 缩略图每张 128x128x2 = 32KB。无淘汰时浏览多页累积撑爆内存。
 * LRU 上限 VIDEO_DEC_THUMB_CACHE_MAX(20), 淘汰最久未用。
 *==============================================================================*/
/* 遗留簿记, 留待未来模式内 LIST UI 使用, 当前不 prefetch */
/* 将 index 移到 LRU 队首 (最近使用); 若已在队列先移除再入首。 */
static void vd_thumb_lru_touch(int index)
{
    int i, j;
    int file_count = flm_get_count();
    if (index < 0 || index >= file_count) {
        return;
    }
    /* 已在队列: 移到队首 */
    for (i = 0; i < g_vd.thumb_lru_count; i++) {
        if (g_vd.thumb_lru[i] == index) {
            for (j = i; j > 0; j--) {
                g_vd.thumb_lru[j] = g_vd.thumb_lru[j - 1];
            }
            g_vd.thumb_lru[0] = index;
            return;
        }
    }
    /* 不在队列: 若满, 淘汰队尾(最久未用)的缩略图 */
    if (g_vd.thumb_lru_count >= VIDEO_DEC_THUMB_CACHE_MAX) {
        int victim = g_vd.thumb_lru[VIDEO_DEC_THUMB_CACHE_MAX - 1];
        if (victim >= 0 && victim < file_count && g_vd.thumb_data && g_vd.thumb_data[victim]) {
            free(g_vd.thumb_data[victim]);  /* tile 是 malloc, 必须 free */
            g_vd.thumb_data[victim] = NULL;
        }
        g_vd.thumb_lru_count = VIDEO_DEC_THUMB_CACHE_MAX - 1;
    }
    /* 入首: 整体后移 */
    for (j = g_vd.thumb_lru_count; j > 0; j--) {
        g_vd.thumb_lru[j] = g_vd.thumb_lru[j - 1];
    }
    g_vd.thumb_lru[0] = index;
    g_vd.thumb_lru_count++;
}

/* 遗留簿记, 留待未来模式内 LIST UI 使用, 当前不 prefetch */
/* 确保 index 的缩略图已缓存 (生成 + LRU touch + 淘汰)。替代裸 generate_thumbnail。 */
static int vd_thumb_ensure(int index)
{
    int file_count = flm_get_count();
    if (index < 0 || index >= file_count) {
        return -1;
    }
    if (!g_vd.thumb_data || !g_vd.thumb_data[index]) {
        flm_file_t f;
        if (flm_get_entry(index, &f) != 0) {
            return -1;
        }
        if (video_dec_generate_thumbnail(&f) != 0) {
            return -1;
        }
        if (g_vd.thumb_data) {
            g_vd.thumb_data[index] = f.thumbnail;
        }
    }
    vd_thumb_lru_touch(index);
    return 0;
}

/*==============================================================================
 * 照片缩略图解码核心 + 异步引擎 (六宫格页, JPG 真缩略图)
 *
 * 线程归属: request/peek/set_ready_cb/cancel_wait/invalidate/release_all 供 UI
 * (LVGL)线程调用; 解码落在专用低优先级 worker(4KB 栈), 完成经 ready_cb 通知 UI
 * (UI 侧只拷 path/gidx 后 lvgl_rpc 归队, 不得带 tile 指针跨线程)。
 * 生命周期: 页面 LOAD 注册+请求, UNLOAD release_all 全释放(无全局常驻缓存);
 * 模式侧只留 cancel/invalidate 挂点作双保险。
 * 显示安全: LRU<=6=一页请求数; 请求批次内新页 tile 不会被同批次淘汰(UI 先
 * rebuild 清理旧格再 request, 命中/attach 时 re-peek), 淘汰只淘汰已离页 tile。
 * 内存纪律: JPG 整读<=128KB + VDEC LINE<=43KB + VPSS<=29KB + tile 12KB, 中间
 * 缓冲解完即放; 解码前按空闲内存与维数核算预算, 不足直接降级不试。
 *==============================================================================*/
#define VTHUMB_VDEC_LINE_CNT      16
#define VTHUMB_VDEC_CACHE_LINES   32
#define VTHUMB_VDEC_FRAME_EXTRA   1024
#define VTHUMB_LINE_BUF_MAX       (128u * 1024u)  /* LINE 缓冲维数门槛(1920 宽 422 = 123904B 放行) */
#define VTHUMB_PRESCALE_MAX_WIDTH 640
#define VTHUMB_PRESCALE_BASE_WIDTH 1280
#define VTHUMB_PRESCALE_MAX_HEIGHT 720
#define VTHUMB_VPSS_BUF_EXTRA     1024
#define VTHUMB_EXTRA_BUDGET       (92u * 1024u)   /* LINE+VPSS+tile+余量(整读 128KB 时峰值约 210KB) */
#define VTHUMB_GET_FRAME_TIMEOUT  2000            /* 单张离线下帧超时(ms), 决定 cancel 等待上界 */
#define VTHUMB_AVI_MAX_CHUNK      (128u * 1024u)  /* AVI 单帧(JPEG)防护: MJPG 640x480 帧 30-60KB */
#define VTHUMB_SLOT_EMPTY         0
#define VTHUMB_SLOT_WAIT          1
#define VTHUMB_SLOT_SKIP          2               /* 未知类型: 不参与解码 */
#define VTHUMB_SLOT_WORK          3               /* worker 解码中 */
#define VTHUMB_TILE_BG_R          0x2E             /* 留边底色=现照片占位 0x2E3A55 同系 */
#define VTHUMB_TILE_BG_G          0x3A
#define VTHUMB_TILE_BG_B          0x55

typedef struct {
    char path[128];
    int  gidx;
    u16  gen;
    u8   state;
    u8   type;                       /* VIDEO_DEC_TYPE_PHOTO / VIDEO(AVI) */
} vd_thumb_slot_t;

typedef struct {
    char path[128];
    u8  *tile;                       /* kc_malloc 12288B */
} vd_thumb_lru_t;

static struct {
    OS_MUTEX lock;
    OS_SEM   wake;                   /* worker 唤醒 */
    OS_SEM   done;                   /* worker 完成/ack 通知(cancel_wait 轮询) */
    u8   init;
    vd_thumb_slot_t slot[VIDEO_DEC_THUMB_SLOT_MAX];
    vd_thumb_lru_t  lru[VIDEO_DEC_THUMB_LRU_MAX];
    int  lru_count;
    u16  gen;
    u8   cancel;
    u8   busy;
    u8   exit;
    int  worker_pid;
    video_dec_thumb_ready_cb_t ready_cb;
    void *ready_priv;
} g_thumb;

static void vd_thumb_engine_init(void)
{
    if (g_thumb.init) {
        return;
    }
    os_mutex_create(&g_thumb.lock);
    os_sem_create(&g_thumb.wake, 0);
    os_sem_create(&g_thumb.done, 0);
    g_thumb.init = 1;
}

static void vd_thumb_slot_clear_locked(void)
{
    int i;
    for (i = 0; i < VIDEO_DEC_THUMB_SLOT_MAX; i++) {
        g_thumb.slot[i].state = VTHUMB_SLOT_EMPTY;
        g_thumb.slot[i].path[0] = '\0';
        g_thumb.slot[i].gidx = -1;
    }
}

/* 以下 LRU 操作调用方需已持锁; lru[0] 最近使用, 队尾最久未用 */
static int vd_thumb_lru_find_locked(const char *path)
{
    int i;
    for (i = 0; i < g_thumb.lru_count; i++) {
        if (!strcmp(g_thumb.lru[i].path, path)) {
            return i;
        }
    }
    return -1;
}

static u8 *vd_thumb_lru_touch_locked(const char *path)
{
    int i;
    vd_thumb_lru_t tmp;

    i = vd_thumb_lru_find_locked(path);
    if (i < 0) {
        return NULL;
    }
    if (i > 0) {
        tmp = g_thumb.lru[i];
        for (; i > 0; i--) {
            g_thumb.lru[i] = g_thumb.lru[i - 1];
        }
        g_thumb.lru[0] = tmp;
    }
    return g_thumb.lru[0].tile;
}

static void vd_thumb_lru_insert_locked(const char *path, u8 *tile)
{
    int i;

    if (g_thumb.lru_count >= VIDEO_DEC_THUMB_LRU_MAX) {
        i = g_thumb.lru_count - 1;               /* 淘汰队尾并立即释放 tile */
        if (g_thumb.lru[i].tile) {
            free(g_thumb.lru[i].tile);
            g_thumb.lru[i].tile = NULL;
        }
        g_thumb.lru_count--;
    }
    for (i = g_thumb.lru_count; i > 0; i--) {
        g_thumb.lru[i] = g_thumb.lru[i - 1];
    }
    snprintf(g_thumb.lru[0].path, sizeof(g_thumb.lru[0].path), "%s", path);
    g_thumb.lru[0].tile = tile;
    g_thumb.lru_count++;
}

static u32 vd_thumb_frame_size(u16 width, u16 height, mpi_pixel_format_t format)
{
    switch (format) {
    case MPI_PIXEL_FMT_YUV420SP:
        return (u32)width * height * 3u / 2u;
    case MPI_PIXEL_FMT_YUV444_PACKED:
        return (u32)width * height * 3u;
    case MPI_PIXEL_FMT_YUV422_PACKED:
    default:
        return (u32)width * height * 2u;
    }
}

/* VPSS 输出档: 按源宽高比取 <=160x120 的偶数适配尺寸(4:3 源即 160x120 本档) */
static int vd_thumb_calc_vpss_size(u16 src_w, u16 src_h, u16 *out_w, u16 *out_h)
{
    u32 tw;
    u32 th;

    if (src_w < 2 || src_h < 2) {
        return -1;
    }
    if ((u32)src_w * VIDEO_DEC_THUMB_VPSS_H_MAX <=
        (u32)src_h * VIDEO_DEC_THUMB_VPSS_W_MAX) {
        th = VIDEO_DEC_THUMB_VPSS_H_MAX;           /* 高度受限 */
        tw = (u32)src_w * VIDEO_DEC_THUMB_VPSS_H_MAX / src_h;
    } else {
        tw = VIDEO_DEC_THUMB_VPSS_W_MAX;           /* 宽度受限 */
        th = (u32)src_h * VIDEO_DEC_THUMB_VPSS_W_MAX / src_w;
    }
    if (tw < 2) {
        tw = 2;
    }
    if (th < 2) {
        th = 2;
    }
    *out_w = (u16)(tw & ~1u);
    *out_h = (u16)(th & ~1u);
    return (*out_w >= 2 && *out_h >= 2) ? 0 : -1;
}

static u8 vd_thumb_pick_factor(u16 value, u16 limit)
{
    u8 factor;

    if (value <= limit) {
        return 0;
    }
    for (factor = 2; factor <= 15; factor++) {
        if ((value % factor) == 0 && (value / factor) <= limit) {
            return factor;
        }
    }
    return 0xff;
}

static u16 vd_thumb_vdec_line_cnt(mpi_pixel_format_t format)
{
    if (format == MPI_PIXEL_FMT_YUV420SP) {
        return VTHUMB_VDEC_LINE_CNT;
    }
    return 8;
}

static int vd_thumb_calc_prescale(u16 align_w, u16 align_h,
                                  u8 *enable, u8 *width_factor, u8 *height_factor)
{
    u8 wf;
    u8 hf;
    u8 better;

    *enable = 0;
    *width_factor = 0;
    *height_factor = 0;
    if (align_w <= VTHUMB_PRESCALE_BASE_WIDTH && align_h <= VTHUMB_PRESCALE_MAX_HEIGHT) {
        return 0;
    }
    wf = vd_thumb_pick_factor(align_w, VTHUMB_PRESCALE_BASE_WIDTH);
    if (wf == 0xff) {
        return -1;
    }
    if (wf != 0 && (align_w / wf) > VTHUMB_PRESCALE_MAX_WIDTH) {
        better = vd_thumb_pick_factor(align_w, VTHUMB_PRESCALE_MAX_WIDTH);
        if (better != 0xff) {
            wf = better;
        }
    }
    hf = vd_thumb_pick_factor(align_h, VTHUMB_PRESCALE_MAX_HEIGHT);
    if (hf != 2 && hf != 4) {
        hf = 0;
    }
    if (wf == 0 && hf == 0) {
        return 0;
    }
    *enable = 1;
    *width_factor = wf;
    *height_factor = hf;
    return 0;
}

#if !VIDEO_DEC_TILE_NV12_TEST
/* YUV420SP -> 96x64 RGB565 最近邻采样: 整图 min-fit, 留边填占位底色 */
static void vd_thumb_yuv420sp_to_rgb565(const mpi_video_frame_info_t *frame, u8 *tile)
{
    const u8 *y;
    const u8 *uv;
    u32 stride;
    u32 out_w;
    u32 out_h;
    u32 dw;
    u32 dh;
    u32 ox;
    u32 oy;
    u32 ty;
    u32 tx;
    u16 bg;
    u16 *dst = (u16 *)tile;
    int u_first;

    if (!frame || !tile) {
        return;
    }
    y = frame->y_addr;
    uv = frame->c_addr;
    out_w = frame->width;
    out_h = frame->height;
    stride = frame->stride ? frame->stride : out_w;
    u_first = (frame->yuv_order != MPI_YUV_ORDER_YVYU) ? 1 : 0;
    bg = (u16)(((VTHUMB_TILE_BG_R >> 3) << 11) | ((VTHUMB_TILE_BG_G >> 2) << 5) |
               (VTHUMB_TILE_BG_B >> 3));
    if (!y || !uv || out_w < 2 || out_h < 2) {
        for (ty = 0; ty < VIDEO_DEC_THUMB_TILE_H; ty++) {
            for (tx = 0; tx < VIDEO_DEC_THUMB_TILE_W; tx++) {
                dst[ty * VIDEO_DEC_THUMB_TILE_W + tx] = bg;
            }
        }
        return;
    }
    /* 4:3 整图适配: min-fit 到 96x64 */
    if ((u32)out_w * VIDEO_DEC_THUMB_TILE_H <= (u32)out_h * VIDEO_DEC_THUMB_TILE_W) {
        dh = VIDEO_DEC_THUMB_TILE_H;
        dw = (u32)out_w * VIDEO_DEC_THUMB_TILE_H / out_h;
    } else {
        dw = VIDEO_DEC_THUMB_TILE_W;
        dh = (u32)out_h * VIDEO_DEC_THUMB_TILE_W / out_w;
    }
    ox = ((u32)VIDEO_DEC_THUMB_TILE_W - dw) / 2;
    oy = ((u32)VIDEO_DEC_THUMB_TILE_H - dh) / 2;
    for (ty = 0; ty < VIDEO_DEC_THUMB_TILE_H; ty++) {
        for (tx = 0; tx < VIDEO_DEC_THUMB_TILE_W; tx++) {
            u16 px = bg;
            if (tx >= ox && tx < ox + dw && ty >= oy && ty < oy + dh) {
                u32 sx = (tx - ox) * out_w / dw;
                u32 sy = (ty - oy) * out_h / dh;
                u32 uv_off = (sy >> 1) * stride + ((sx >> 1) << 1);
                int C = (int)y[sy * stride + sx] - 16;
                int D = (int)uv[uv_off + (u_first ? 0 : 1)] - 128;
                int E = (int)uv[uv_off + (u_first ? 1 : 0)] - 128;
                int R = (298 * C + 409 * E + 128) >> 8;
                int G = (298 * C - 100 * D - 208 * E + 128) >> 8;
                int B = (298 * C + 516 * D + 128) >> 8;
                if (R < 0) {
                    R = 0;
                } else if (R > 255) {
                    R = 255;
                }
                if (G < 0) {
                    G = 0;
                } else if (G > 255) {
                    G = 255;
                }
                if (B < 0) {
                    B = 0;
                } else if (B > 255) {
                    B = 255;
                }
                px = (u16)(((R & 0xF8) << 8) | ((G & 0xFC) << 3) | (B >> 3));
            }
            dst[ty * VIDEO_DEC_THUMB_TILE_W + tx] = px;
        }
    }
}
#endif /* !VIDEO_DEC_TILE_NV12_TEST: RGB565 现网路径 */

/* NV12 直显测试(VIDEO_DEC_TILE_NV12_TEST=1): jlgpu 渲染侧滞留物理池问题复现 */
#if VIDEO_DEC_TILE_NV12_TEST
/* tile 组装: VPSS 帧(YUV420SP 160x120) 最近邻缩到 96x64 NV12(Y+UV 连续, U 先) */
static void vd_thumb_frame_to_nv12_tile(const mpi_video_frame_info_t *frame, u8 *tile)
{
    const u8 *y;
    const u8 *uv;
    u32 stride;
    u32 out_w;
    u32 out_h;
    u32 dw;
    u32 dh;
    u32 ox;
    u32 oy;
    u32 ty;
    u32 tx;
    int u_first;
    u8 *y_dst = tile;
    u8 *uv_dst = tile + VIDEO_DEC_THUMB_TILE_W * VIDEO_DEC_THUMB_TILE_H;

    if (!frame || !tile) {
        return;
    }
    y = frame->y_addr;
    uv = frame->c_addr;
    out_w = frame->width;
    out_h = frame->height;
    stride = frame->stride ? frame->stride : out_w;
    u_first = (frame->yuv_order != MPI_YUV_ORDER_YVYU) ? 1 : 0;
    if (!y || !uv || out_w < 2 || out_h < 2) {
        memset(tile, 65, VIDEO_DEC_THUMB_TILE_BYTES);   /* 占位底色(Y≈65) */
        return;
    }
    /* 4:3 整图适配: min-fit 到 96x64, 留边填底色(0x2E3A55 -> BT601 Y=65 U=141 V=120) */
    if ((u32)out_w * VIDEO_DEC_THUMB_TILE_H <= (u32)out_h * VIDEO_DEC_THUMB_TILE_W) {
        dh = VIDEO_DEC_THUMB_TILE_H;
        dw = (u32)out_w * VIDEO_DEC_THUMB_TILE_H / out_h;
    } else {
        dw = VIDEO_DEC_THUMB_TILE_W;
        dh = (u32)out_h * VIDEO_DEC_THUMB_TILE_W / out_w;
    }
    ox = ((u32)VIDEO_DEC_THUMB_TILE_W - dw) / 2;
    oy = ((u32)VIDEO_DEC_THUMB_TILE_H - dh) / 2;
    for (ty = 0; ty < VIDEO_DEC_THUMB_TILE_H; ty++) {
        for (tx = 0; tx < VIDEO_DEC_THUMB_TILE_W; tx++) {
            u32 yv = 65;
            u32 uv_u = 141;
            u32 uv_v = 120;
            if (tx >= ox && tx < ox + dw && ty >= oy && ty < oy + dh) {
                u32 sx = (tx - ox) * out_w / dw;
                u32 sy = (ty - oy) * out_h / dh;
                yv = y[sy * stride + sx];
                if ((tx & 1) == 0 && (ty & 1) == 0) {
                    u32 uv_off = (sy >> 1) * stride + (sx & ~1u);
                    u32 c0 = uv[uv_off];
                    u32 c1 = uv[uv_off + 1];
                    uv_u = u_first ? c0 : c1;   /* NV12 要求 U 在前 */
                    uv_v = u_first ? c1 : c0;
                }
            }
            y_dst[ty * VIDEO_DEC_THUMB_TILE_W + tx] = (u8)yv;
            if ((tx & 1) == 0 && (ty & 1) == 0) {
                u32 uv_idx = ((ty >> 1) * (VIDEO_DEC_THUMB_TILE_W >> 1) + (tx >> 1)) << 1;
                uv_dst[uv_idx] = (u8)uv_u;
                uv_dst[uv_idx + 1] = (u8)uv_v;
            }
        }
    }
}
#endif /* VIDEO_DEC_TILE_NV12_TEST: NV12 直显测试路径 */

static void vd_thumb_fill_chn(int mod_id, int dev_id, int chn_id, mpi_chn_t *chn)
{
    chn->mod_id = mod_id;
    chn->dev_id = dev_id;
    chn->chn_id = chn_id;
}

/* 解码 path 照片 -> kc_malloc 的 96x64 RGB565 tile; 失败返回 NULL 且不残留任何分配。
 * 任一步失败/超预算均完整清理后返回 NULL(UI 侧保持现占位, 不崩不黑)。 */
/* AVI(MJPG) 首有效帧 JPEG 提取(阶段二封面): avilib 顺序跳过 0 长帧,
 * 取首个有效视频帧字节。返回 kc 缓冲归调用方 kc_free。超防护/失败返回非 0。 */
static int vd_thumb_avi_first_jpg(const char *path, u8 **jpg_out, u32 *len_out)
{
    avi_t *avi;
    const char *comp;
    long frames;
    long need;
    u8 *buf = NULL;

    if (!path || !path[0]) {
        return -1;
    }
    avi = AVI_open_input_file(path, 0);   /* getIndex=0: 首帧顺序扫描, 不付整份文件索引 */
    if (!avi) {
        log_error("vd_thumb: AVI open fail: %s\n", path);
        return -1;
    }
    comp = AVI_video_compressor(avi);
    if (!comp || strncmp(comp, "MJPG", 4) != 0) {
        log_error("vd_thumb: AVI not MJPG (%s): %s\n", comp ? comp : "?", path);
        AVI_close(avi);
        return -1;
    }
    frames = AVI_video_frames(avi);
    if (frames <= 0) {
        log_error("vd_thumb: AVI no frames: %s\n", path);
        AVI_close(avi);
        return -1;
    }
    need = AVI_read_first_frame(avi, NULL, 0);   /* 第一遍: 只探首帧长度(不依赖索引) */
    if (need <= 0 || need > VTHUMB_AVI_MAX_CHUNK) {
        log_error("vd_thumb: AVI first frame over budget %ld: %s\n", need, path);
        AVI_close(avi);
        return -1;
    }
    buf = (u8 *)malloc((u32)need);   /* 第二遍: 按实际帧长分配, 替代恒定 128KB */
    if (!buf) {
        AVI_close(avi);
        return -1;
    }
    if (AVI_read_first_frame(avi, buf, need) != need) {
        free(buf);
        AVI_close(avi);
        return -1;
    }
    *jpg_out = buf;
    *len_out = (u32)need;
    AVI_close(avi);
    return 0;
}

/* 缩略图解码全局门控: 回放模式(mode_running)占用 VDEC 期间禁止;
 * IDLE/拍照/录像主界面等宿主(六宫格入口)允许——相册切录像时的 pmm 峰值叠加
 * 由请求串行与 cancel 兜底, 禁止模式过严会导致主页直进六宫格永不补图。 */
/* 回放退出后缩略图解码冷却截止时刻(ms): 等 VPSS/VDEC 硬件与队列释放收尾 */
static u32 g_thumb_guard_until_ms = 0;

static int vd_thumb_decode_allowed(void)
{
    u8 cur = app_get_current_mode_name();
    int allow = !g_vd.mode_running &&
                /* try_exit 会提前清 mode_running/state, 但回放管线还占着 VDEC;
                 * 等 pb_handle 真正关闭后再允许补图 */
                !g_vd.pb_handle &&
                (!g_thumb_guard_until_ms ||
                 (int32_t)(timer_get_ms() - g_thumb_guard_until_ms) >= 0) &&
                (g_vd.state == VIDEO_DEC_STATE_IDLE || g_vd.state == VIDEO_DEC_STATE_LIST) &&
                (cur == 0 || cur == APP_MODE_IDLE || cur == APP_MODE_PHOTO ||
                 cur == APP_MODE_VIDEO_REC);
    return allow;
}

static u8 *vd_thumb_decode_tile(const char *path, u8 type)
{
    FILE *fp = NULL;
    u8 *jpg = NULL;
    u8 *tile = NULL;
    u8 jpg_exif = 0;
    u32 jpg_len = 0;
    u32 free_base;
    u32 vdec_buf;
    u32 vpss_buf;
    long fsize;
    app_playback_ret_t pr;
    mpi_ret_t ret;
    mpi_stream_t stream;
    mpi_vdec_probe_info_t pic;
    mpi_vdec_chn_attr_t vdec_attr;
    mpi_vpss_grp_attr_t grp_attr;
    mpi_vpss_chn_attr_t chn_attr;
    mpi_vdec_chn_t vdec_chn = -1;
    mpi_vpss_grp_t vpss_grp = -1;
    mpi_vpss_chn_t vpss_chn = -1;
    mpi_chn_t vdec_src;
    mpi_chn_t vpss_dst;
    mpi_video_frame_info_t frame;
    u16 tw = 0;
    u16 th = 0;
    u8 pre_scale_enable = 0;
    u8 width_factor = 0;
    u8 height_factor = 0;
    int i;
    int h_vdec = 0;
    int h_grp = 0;
    int h_chn = 0;
    int h_chn_en = 0;
    int h_vdec_start = 0;
    int h_bound = 0;

    if (!path || !path[0]) {
        return NULL;
    }
    if (!vd_thumb_decode_allowed()) {
        /* 非 IDLE 模式(录像/拍照/全屏回放)或 video_dec 模式占用期禁止缩略图解码:
         * 防双路 VDEC/VPSS/pmm 叠加 */
        return NULL;
    }
    free_base = (u32)memory_get_size(P_MEMORY_UNUSED) +
                (u32)memory_get_size(P_VLT_MEMORY_UNUSED);
    if (free_base < VIDEO_DEC_THUMB_FULL_READ_MAX + VTHUMB_EXTRA_BUDGET) {
        /* 修订5: 解码前 probe 空闲预算, 不足直接降级(整读最坏情况都放不下) */
        log_error("vd_thumb: low free mem, degrade: %s free=%u\n", path, free_base);
        return NULL;
    }

    memset(&frame, 0, sizeof(frame));
    if (type == VIDEO_DEC_TYPE_VIDEO) {
        /* AVI(MJPG) 首帧封面(阶段二): 取首个有效视频帧的 JPEG 字节 */
        if (vd_thumb_avi_first_jpg(path, &jpg, &jpg_len) != 0) {
            return NULL;                         /* 打不开/非MJPG/超限: 保持占位 */
        }
    } else {
        /* 照片: EXIF 内嵌缩略图优先(接口契约为 malloc 缓冲, 固定用 free 释放) */
        pr = app_playback_read_embedded_thumb(path, &jpg, &jpg_len);
        if (pr == APP_PLAYBACK_OK) {
            jpg_exif = 1;
        } else if (pr == APP_PLAYBACK_ERR_NOT_FOUND) {
            /* 无内嵌缩略图: fopen/flen 顺序整读(参照 app_playback_image.c 整读范式) */
            fp = fopen(path, "r");
            if (!fp) {
                log_error("vd_thumb: open fail: %s\n", path);
                return NULL;
            }
            fsize = flen(fp);
            if (fsize <= 0 || (u32)fsize < 8) {
                fclose(fp);
                return NULL;
            }
            /* 修订3: 整读硬顶 128KB, 不按 1/4 空闲上浮; 超限直接降级 */
            if ((u32)fsize > VIDEO_DEC_THUMB_FULL_READ_MAX) {
                log_error("vd_thumb: jpg too large reject: %s len=%ld\n", path, fsize);
                fclose(fp);
                return NULL;
            }
            jpg = (u8 *)malloc((u32)fsize);   // 必须走物理池: 大图(1.3~1.6MB)走堆会把池擦掉
            if (!jpg) {
                fclose(fp);
                return NULL;
            }
            if (fread(jpg, 1, (u32)fsize, fp) != (u32)fsize) {
                free(jpg);
                fclose(fp);
                return NULL;
            }
            fclose(fp);
            fp = NULL;
            jpg_len = (u32)fsize;
        } else {
            log_error("vd_thumb: read embedded thumb ret=%d: %s\n", (int)pr, path);
            return NULL;
        }
    }
    if (jpg_len < 8 || jpg_len > VIDEO_DEC_THUMB_FULL_READ_MAX) {
        goto out;
    }

    memset(&stream, 0, sizeof(stream));
    stream.addr = jpg;
    stream.len = jpg_len;
    memset(&pic, 0, sizeof(pic));
    ret = mpi_vdec_probe_pic_info(&stream, &pic);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: probe fail ret=%d: %s\n", ret, path);
        goto out;
    }
    if (!pic.align_width || !pic.align_height || pic.width < 2 || pic.height < 2 ||
        pic.align_width > 4096 || pic.align_height > 4096) {
        log_error("vd_thumb: bad dims %dx%d: %s\n", (int)pic.width, (int)pic.height, path);
        goto out;
    }
    /* VDEC LINE 缓冲按维数核算(align_w x 32 行 + 1024, 同 playback 公式) */
    vdec_buf = vd_thumb_frame_size(pic.align_width, VTHUMB_VDEC_CACHE_LINES,
                                   pic.format) + VTHUMB_VDEC_FRAME_EXTRA;
    if (vdec_buf > VTHUMB_LINE_BUF_MAX) {
        /* 超 640 宽源图(如 720P 照片)LINE 缓冲超预算: 拒绝解码降级, 不挤内存 */
        log_error("vd_thumb: line buf over budget reject: %s %dx%d buf=%u\n",
                  path, (int)pic.align_width, (int)pic.align_height, vdec_buf);
        goto out;
    }
    if (vd_thumb_calc_vpss_size(pic.width, pic.height, &tw, &th) != 0) {
        goto out;
    }
    vpss_buf = vd_thumb_frame_size(tw, th, MPI_PIXEL_FMT_YUV420SP) +
               VTHUMB_VPSS_BUF_EXTRA;
    if (vd_thumb_calc_prescale(pic.align_width, pic.align_height,
                               &pre_scale_enable, &width_factor, &height_factor) != 0) {
        log_error("vd_thumb: prescale unsupported %dx%d: %s\n",
                  (int)pic.align_width, (int)pic.align_height, path);
        goto out;
    }

    ret = mpi_vdec_find_free_chn(&vdec_chn);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: no free VDEC chn: %s\n", path);
        goto out;
    }
    memset(&vdec_attr, 0, sizeof(vdec_attr));
    vdec_attr.hw_dev = VIDEO_DEC_VDEC_DEV;
    vdec_attr.type = MPI_VDEC_TYPE_JPEG;
    vdec_attr.out_yuv_order = MPI_YUV_ORDER_YUYV;
    vdec_attr.output_mode = MPI_VDEC_OUTPUT_LINE;
    vdec_attr.line_cnt = vd_thumb_vdec_line_cnt(pic.format);
    vdec_attr.frame_buf_size = vdec_buf;
    ret = mpi_vdec_create_chn(vdec_chn, &vdec_attr);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: create VDEC chn fail ret=%d\n", ret);
        goto out;
    }
    h_vdec = 1;

    ret = mpi_vpss_find_free_grp(&vpss_grp);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: no free VPSS grp: %s\n", path);
        goto teardown;
    }
    if (pre_scale_enable && vpss_grp != 0) {
        log_error("vd_thumb: pre_scale needs grp0, got grp=%d: %s\n", (int)vpss_grp, path);
        goto teardown;
    }
    memset(&grp_attr, 0, sizeof(grp_attr));
    grp_attr.src_width = pic.align_width;
    grp_attr.src_height = pic.align_height;
    grp_attr.src_format = MPI_VPSS_SRC_FMT_YUV;
    grp_attr.src_pixel_format = pic.format;
    grp_attr.src_yuv_order = MPI_YUV_ORDER_YUYV;
    grp_attr.pre_scale_enable = pre_scale_enable;
    grp_attr.width_scale_factor = width_factor;
    grp_attr.height_scale_factor = height_factor;
    ret = mpi_vpss_create_grp(vpss_grp, &grp_attr);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: create VPSS grp fail ret=%d\n", ret);
        goto teardown;
    }
    h_grp = 1;

    ret = mpi_vpss_start_grp(vpss_grp);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: start VPSS grp fail ret=%d\n", ret);
        goto teardown;
    }
    ret = mpi_vpss_find_free_chn(vpss_grp, &vpss_chn);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: no free VPSS chn\n");
        goto teardown;
    }
    memset(&chn_attr, 0, sizeof(chn_attr));
    chn_attr.width = tw;
    chn_attr.height = th;
    chn_attr.format = MPI_PIXEL_FMT_YUV420SP;
    chn_attr.output_mode = MPI_VPSS_OUTPUT_OFFLINE;
    chn_attr.buf_size = vpss_buf;                 /* 离线单帧队列(不建 VO) */
    ret = mpi_vpss_create_chn(vpss_grp, vpss_chn, &chn_attr);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: create VPSS chn fail ret=%d\n", ret);
        goto teardown;
    }
    h_chn = 1;
    ret = mpi_vpss_enable_chn(vpss_grp, vpss_chn);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: enable VPSS chn fail ret=%d\n", ret);
        goto teardown;
    }
    h_chn_en = 1;

    ret = mpi_vdec_start_chn(vdec_chn);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: start VDEC chn fail ret=%d\n", ret);
        goto teardown;
    }
    h_vdec_start = 1;

    vd_thumb_fill_chn(MPI_MOD_ID_VDEC, vdec_attr.hw_dev, vdec_chn, &vdec_src);
    vd_thumb_fill_chn(MPI_MOD_ID_VPSS, vpss_grp, 0, &vpss_dst);
    ret = mpi_sys_bind(&vdec_src, &vpss_dst);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: bind VDEC->VPSS fail ret=%d\n", ret);
        goto teardown;
    }
    h_bound = 1;

    ret = mpi_vdec_send_stream(vdec_chn, &stream);
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: send stream fail ret=%d\n", ret);
        goto teardown;
    }

    /* 离线下帧: 短超时轮询(500ms x4), 每轮查取消——即使驱动忽略超时参数,
     * 取消/异常也能在 2s 内退出, 保证 worker 线程可停(线程内部不可中断阻塞的根治) */
    ret = -1;    /* 非 MPI_SUCCESS 即失败; 用 -1 兜底(MPI 无通用 FAILED 码) */
    for (i = 0; i < 4; i++) {
        u8 cancelled;
        os_mutex_pend(&g_thumb.lock, 0);
        cancelled = g_thumb.cancel;
        os_mutex_post(&g_thumb.lock);
        if (cancelled) {
            goto teardown;
        }
        ret = mpi_vpss_get_chn_frame(vpss_grp, vpss_chn, &frame, 500);
        if (ret == MPI_SUCCESS) {
            break;
        }
    }
    if (ret != MPI_SUCCESS) {
        log_error("vd_thumb: get VPSS frame fail ret=%d: %s\n", ret, path);
        goto teardown;
    }
    tile = (u8 *)malloc(VIDEO_DEC_THUMB_TILE_BYTES);   // 必须走物理池: 改用堆会擦掉物理池
    if (!tile) {
        log_error("vd_thumb: tile malloc fail: %s\n", path);
        (void)mpi_vpss_release_chn_frame(vpss_grp, vpss_chn, &frame);
        goto teardown;
    }
#if VIDEO_DEC_TILE_NV12_TEST
    vd_thumb_frame_to_nv12_tile(&frame, tile);
#else
    vd_thumb_yuv420sp_to_rgb565(&frame, tile);
#endif
    (void)mpi_vpss_release_chn_frame(vpss_grp, vpss_chn, &frame);

teardown:
    /* 拆链按下游->上游全量执行(与 mpi_vdec_vpss.c 同序), 未创建项跳过 */
    if (h_bound) {
        (void)mpi_sys_unbind(&vdec_src, &vpss_dst);
    }
    if (h_vdec_start) {
        (void)mpi_vdec_stop_chn(vdec_chn);
    }
    if (h_chn_en) {
        (void)mpi_vpss_disable_chn(vpss_grp, vpss_chn);
    }
    if (h_chn) {
        (void)mpi_vpss_destroy_chn(vpss_grp, vpss_chn);
    }
    if (h_grp) {
        (void)mpi_vpss_stop_grp(vpss_grp);
        (void)mpi_vpss_destroy_grp(vpss_grp);
    }
    if (h_vdec) {
        (void)mpi_vdec_destroy_chn(vdec_chn);
    }
out:
    if (jpg) {
        if (jpg_exif) {
            free(jpg);          /* EXIF 接口契约: 调用方 free() */
        } else {
            free(jpg);
        }
        jpg = NULL;
    }
    return tile;
}

/* worker 主循环: 取 WAIT 槽 -> 解码 -> 入 LRU -> ready_cb; 无活时挂起等唤醒 */
static void vd_thumb_worker(void *priv)
{
    (void)priv;

    for (;;) {
        char path[128];
        int gidx = -1;
        u8 ftype = VIDEO_DEC_TYPE_PHOTO;
        u8 *tile = NULL;
        int run = 0;
        int mode_wait = 0;
        video_dec_thumb_ready_cb_t cb = NULL;
        void *cb_priv = NULL;

        os_mutex_pend(&g_thumb.lock, 0);
        if (g_thumb.exit) {
            g_thumb.worker_pid = 0;      /* 自清理: 允许下次请求再起 worker */
            g_thumb.busy = 0;
            os_mutex_post(&g_thumb.lock);
            break;
        }
        if (g_thumb.cancel) {
            g_thumb.cancel = 0;                    /* ack: 本批次不再取槽 */
            os_mutex_post(&g_thumb.lock);
            os_sem_post(&g_thumb.done);
            continue;
        }
        if (!g_thumb.busy) {
            int i;
            for (i = 0; i < VIDEO_DEC_THUMB_SLOT_MAX; i++) {
                vd_thumb_slot_t *s = &g_thumb.slot[i];
                if (s->state == VTHUMB_SLOT_WAIT && s->gen == g_thumb.gen) {
                    if (!vd_thumb_decode_allowed()) {
                        /* 非 IDLE/模式占用期: 槽保留 WAIT 稍后重试——返回六宫格时
                         * 屏 LOAD 先于模式退出, 直接拒会永久空白(真机实况)。 */
                        mode_wait = 1;
                        break;
                    }
                    memcpy(path, s->path, sizeof(path));
                    gidx = s->gidx;
                    ftype = s->type;
                    s->state = VTHUMB_SLOT_WORK;
                    g_thumb.busy = 1;
                    run = 1;
                    break;
                }
            }
        }
        os_mutex_post(&g_thumb.lock);

        if (mode_wait) {
            static u16 mw_cnt = 0;
            if ((mw_cnt++ % 20) == 0) {
            }
            int wait_ticks = 200;
            /* 只剩退出冷却时按剩余时间等待, 避免白等 2s;
             * 0 在 os_sem_pend 里表示永久等待, 至少 1 tick */
            if (!g_vd.mode_running && !g_vd.pb_handle && g_thumb_guard_until_ms) {
                int32_t left_ms = (int32_t)(g_thumb_guard_until_ms - timer_get_ms());
                if (left_ms > 0 && left_ms < wait_ticks * 10) {
                    wait_ticks = left_ms / 10 + 1;
                }
            }
            (void)os_sem_pend(&g_thumb.wake, wait_ticks); /* 定时重查, 等模式退出后解码 */
            continue;
        }

        if (run) {
            tile = vd_thumb_decode_tile(path, ftype);
            os_mutex_pend(&g_thumb.lock, 0);
            g_thumb.busy = 0;
            if (tile) {
                int i;
                int matched = -1;
                for (i = 0; i < VIDEO_DEC_THUMB_SLOT_MAX; i++) {
                    vd_thumb_slot_t *s = &g_thumb.slot[i];
                    if (s->state == VTHUMB_SLOT_WORK && s->gen == g_thumb.gen &&
                        s->gidx == gidx && !strcmp(s->path, path)) {
                        matched = i;
                        break;
                    }
                }
                if (matched >= 0 && !g_thumb.cancel) {
                    vd_thumb_lru_insert_locked(path, tile);
                    g_thumb.slot[matched].state = VTHUMB_SLOT_EMPTY;
                    cb = g_thumb.ready_cb;
                    cb_priv = g_thumb.ready_priv;
                    tile = NULL;                 /* 已入 LRU, 归引擎所有 */
                } else if (matched >= 0) {
                    /* 取消/失效窗口内完成的解码: 释放结果 */
                    g_thumb.slot[matched].state = VTHUMB_SLOT_EMPTY;
                    free(tile);
                } else {
                    /* 槽已被新批次替换(翻页/重请求): 释放过期结果 */
                    free(tile);
                }
            } else {
                int i;
                for (i = 0; i < VIDEO_DEC_THUMB_SLOT_MAX; i++) {
                    vd_thumb_slot_t *s = &g_thumb.slot[i];
                    if (s->state == VTHUMB_SLOT_WORK && s->gidx == gidx &&
                        !strcmp(s->path, path)) {
                        s->state = VTHUMB_SLOT_EMPTY;  /* 失败: UI 保持现占位 */
                        break;
                    }
                }
            }
            os_mutex_post(&g_thumb.lock);
            os_sem_post(&g_thumb.done);
            if (cb) {
                cb(cb_priv, path, gidx);
            }
            continue;
        }
        (void)os_sem_pend(&g_thumb.wake, 0);      /* 空快照: 等 request/唤醒 */
    }
}

/* 页请求: UI 线程调用; 快照 [base, base+n) 照片槽(flm 取条目只拷 path/type) */
int video_dec_thumb_request(int base, int n)
{
    int i;
    int pid = 0;

    vd_thumb_engine_init();
    if (base < 0 || n <= 0) {
        return -1;
    }
    if (n > VIDEO_DEC_THUMB_SLOT_MAX) {
        n = VIDEO_DEC_THUMB_SLOT_MAX;
    }

    os_mutex_pend(&g_thumb.lock, 0);
    if (!g_thumb.worker_pid) {
        os_mutex_post(&g_thumb.lock);
        if (thread_fork("vd_thumb_worker", VIDEO_DEC_THUMB_WORKER_PRIO,
                        VIDEO_DEC_THUMB_WORKER_STACK, 0, &pid,
                        vd_thumb_worker, NULL) != OS_NO_ERR) {
            log_error("vd_thumb: worker fork fail\n");
            return -1;
        }
        os_mutex_pend(&g_thumb.lock, 0);
        g_thumb.worker_pid = pid;
    }
    vd_thumb_slot_clear_locked();                /* 新批次作废旧快照(含在飞 WORK 槽) */
    for (i = 0; i < n; i++) {
        flm_file_t fe;
        int gidx = base + i;
        vd_thumb_slot_t *s = &g_thumb.slot[i];

        if (flm_get_entry(gidx, &fe) != 0) {
            continue;                            /* 越界/刚删除: 留 EMPTY */
        }
        s->gidx = gidx;
        s->gen = g_thumb.gen;
        s->type = fe.type;
        if (fe.type == VIDEO_DEC_TYPE_PHOTO || fe.type == VIDEO_DEC_TYPE_VIDEO) {
            /* 照片整读解码 / AVI 首帧封面(阶段二) 都走 WAIT; LRU 命中跳过 */
            if (vd_thumb_lru_find_locked(fe.path) < 0) {
                snprintf(s->path, sizeof(s->path), "%s", fe.path);
                s->state = VTHUMB_SLOT_WAIT;
            }
            /* 已缓存: 不重复解码(rebuild 的 peek 已挂图) */
        } else {
            s->state = VTHUMB_SLOT_SKIP;         /* 未知类型: 占位 */
        }
    }
    os_mutex_post(&g_thumb.lock);
    os_sem_post(&g_thumb.wake);
    return 0;
}

/* LRU 命中返回 tile(96x64 RGB565)并 touch 队首; 未命中返回 NULL */
const void *video_dec_thumb_peek(const char *path)
{
    u8 *tile;

    vd_thumb_engine_init();
    if (!path || !path[0]) {
        return NULL;
    }
    os_mutex_pend(&g_thumb.lock, 0);
    tile = vd_thumb_lru_touch_locked(path);
    os_mutex_post(&g_thumb.lock);
    return tile;
}

void video_dec_thumb_set_ready_cb(video_dec_thumb_ready_cb_t cb, void *priv)
{
    vd_thumb_engine_init();
    os_mutex_pend(&g_thumb.lock, 0);
    g_thumb.ready_cb = cb;
    g_thumb.ready_priv = priv;
    os_mutex_post(&g_thumb.lock);
}

/* 异步取消: UI 线程路径用(点格/全屏 LOAD)——置取消+清 WAIT 槽+唤醒即返回, 不等待;
 * worker 解完当前张或空闲时自行 ack; VDEC 互斥由 mode 侧开回放前的同步等待保证。 */
void video_dec_thumb_cancel_async(void)
{
    int i;

    vd_thumb_engine_init();
    os_mutex_pend(&g_thumb.lock, 0);
    g_thumb.cancel = 1;
    for (i = 0; i < VIDEO_DEC_THUMB_SLOT_MAX; i++) {
        if (g_thumb.slot[i].state == VTHUMB_SLOT_WAIT) {
            g_thumb.slot[i].state = VTHUMB_SLOT_EMPTY;
        }
    }
    os_mutex_post(&g_thumb.lock);
    os_sem_post(&g_thumb.wake);
}

/* 置取消并等当前张解码结束(单张有界); 未处理快照作废, 之后需重新 request */
static int vd_thumb_cancel_wait_ex(int iters)
{
    int i;

    vd_thumb_engine_init();
    os_mutex_pend(&g_thumb.lock, 0);
    if (!g_thumb.worker_pid && !g_thumb.busy) {
        /* worker 未起/无在飞: 清残留快照即可 */
        vd_thumb_slot_clear_locked();
        g_thumb.cancel = 0;
        os_mutex_post(&g_thumb.lock);
        return 0;
    }
    g_thumb.cancel = 1;
    for (i = 0; i < VIDEO_DEC_THUMB_SLOT_MAX; i++) {
        if (g_thumb.slot[i].state == VTHUMB_SLOT_WAIT) {
            g_thumb.slot[i].state = VTHUMB_SLOT_EMPTY;
        }
    }
    os_mutex_post(&g_thumb.lock);
    os_sem_post(&g_thumb.wake);                  /* 唤醒 idle worker 处理 ack */
    for (i = 0; i < iters; i++) {
        u8 idle;
        os_mutex_pend(&g_thumb.lock, 0);
        idle = (g_thumb.cancel == 0) && (g_thumb.busy == 0);
        os_mutex_post(&g_thumb.lock);
        if (idle) {
            break;
        }
        (void)os_sem_pend(&g_thumb.done, 50);
    }
    os_mutex_pend(&g_thumb.lock, 0);
    if (g_thumb.cancel || g_thumb.busy) {
        /* 超时兜底: 保留 worker_pid——旧线程仍在跑, 清 pid 会让下次 request 重复 fork,
         * 同优先级创建失败且把好线程一起废掉; 代际号作废其在飞结果即可 */
        log_error("vd_thumb: cancel_wait timeout iters=%d busy=%d pid=%d (keep worker)\n",
                  iters, g_thumb.busy, g_thumb.worker_pid);
        g_thumb.gen++;
        g_thumb.cancel = 0;
    }
    g_thumb.cancel = 0;
    vd_thumb_slot_clear_locked();
    os_mutex_post(&g_thumb.lock);
    return 0;
}

int video_dec_thumb_cancel_wait(void)
{
    return vd_thumb_cancel_wait_ex(40);          /* 上界约 2s: 单张解码有界(取帧带超时) */
}

/* 失效: 代际号++ + 清快照 + LRU 全部释放归零(删除确认/拔卡/DB_CHANGED/重进页) */
void video_dec_thumb_invalidate(void)
{
    int i;

    vd_thumb_engine_init();
    os_mutex_pend(&g_thumb.lock, 0);
    g_thumb.gen++;                               /* 在飞解码结果按代际作废 */
    vd_thumb_slot_clear_locked();
    for (i = 0; i < g_thumb.lru_count; i++) {
        if (g_thumb.lru[i].tile) {
            free(g_thumb.lru[i].tile);
            g_thumb.lru[i].tile = NULL;
        }
        g_thumb.lru[i].path[0] = '\0';
    }
    g_thumb.lru_count = 0;
    os_mutex_post(&g_thumb.lock);
}

/* 全屏回放模式是否激活(激活期缩略图解码被禁); UI 侧补发请求前查询 */
int video_dec_thumb_mode_active(void)
{
    return g_vd.mode_running ? 1 : 0;
}

/* 离开六宫格页全释放: 停 worker + 清 LRU/快照/回调, 无全局常驻 */
void video_dec_thumb_release_all(void)
{
    int i;

    /* 无等待离开页(真机修复): 不等 worker、不 thread_kill——KILL_WAIT 语义
     * 闭源不可控, worker 卡 mpi 调用时会永久阻塞调用方(UI 冻结在页面的根因候选)。
     * 屏已切走不可见: 置 cancel+清 WAIT 槽+gen 作废+释放 LRU tile(内存立还);
     * 在飞解码结果由 worker 按 cancel/代际自释放, worker 空闲睡 wake 待下次复用。 */
    vd_thumb_engine_init();
    os_mutex_pend(&g_thumb.lock, 0);
    g_thumb.cancel = 1;
    vd_thumb_slot_clear_locked();
    g_thumb.gen++;
    for (i = 0; i < g_thumb.lru_count; i++) {
        if (g_thumb.lru[i].tile) {
            free(g_thumb.lru[i].tile);
            g_thumb.lru[i].tile = NULL;
        }
        g_thumb.lru[i].path[0] = '\0';
    }
    g_thumb.lru_count = 0;
    g_thumb.ready_cb = NULL;
    g_thumb.ready_priv = NULL;
    os_mutex_post(&g_thumb.lock);
    os_sem_post(&g_thumb.wake);    /* 唤醒睡中的 worker 让它 ack cancel(空转无害) */
}

int video_dec_generate_thumbnail(video_dec_file_t *file)
{
    /* 同步解码入口(保留供模式内 LIST UI/未来调用方): 照片整读 / AVI(MJPG)首帧;
     * 任何失败: 不分配直接返回非 0, 调用方保持占位。 */
    if (!file || (file->type != VIDEO_DEC_TYPE_PHOTO && file->type != VIDEO_DEC_TYPE_VIDEO)) {
        return -1;
    }
    file->thumbnail = vd_thumb_decode_tile(file->path, file->type);
    return file->thumbnail ? 0 : -1;
}
int video_dec_delete_file(const char *path)
{
    return flm_delete_file(path);
}
int video_dec_lock_file(const char *path)
{
    return flm_lock_file(path);
}
int video_dec_unlock_file(const char *path)
{
    return flm_unlock_file(path);
}
int video_dec_is_locked(const char *path)
{
    return flm_is_locked(path);
}
/*==============================================================================
 * Mode init / exit
 *==============================================================================*/
int video_dec_open(void)
{
    return vd_open_playback();
}
/*
 * 首播前准备 fb5 显示双缓冲和 128KB 码流队列，只入池、不创建解码通道。
 * 手表 PSRAM 分支仅在两个池全部就绪后允许起播，避免大块内存申请失败后继续播放。
 * 任一步失败时回滚未借出的显示槽；退出回放模式后统一释放缓存池。
 */
static int vd_prebuild_pipeline(void)
{
    int vo_ready = vd_fb_pool_prime();
    int fq_ok = 0;

    if (vo_ready == VDEC_FB_POOL_SLOTS) {
        fq_ok = (app_playback_demux_frame_queue_prealloc(VDEC_VIDEO_BUF_SIZE) == 0);
    }
    if (vo_ready != VDEC_FB_POOL_SLOTS || !fq_ok) {
        vd_fb_pool_unprime();
        log_error("[VDEC] prebuild pipeline: fail (fq=%d vo=%d)\n", fq_ok, vo_ready);
        return -1;
    }

#if !(TCFG_WATCH_ALBUM_ENABLE && TCFG_PSRAM_DEV_ENABLE)
    /* 其他方案保留原堆预暖；手表 AVI 索引已改用 PSRAM，无需这笔预暖申请。 */
    {
        void *warm = kc_malloc(200u * 1024u);
        if (warm != NULL) {
            kc_free(warm);
        }
    }
#endif
    return 0;
}
/*==============================================================================
 * Exit async release (app_core 栈外执行退出尾部两步)
 *==============================================================================*/
/* video_dec_exit 尾部的静音恢复与文件释放不改变退出链顺序语义, 但会叠加调用深度;
 * 移交短命线程执行, 退出路径不再吃 app_core 栈。所有权在 start 里同步摘除,
 * worker 只碰摘下来的旧指针, 不读不写 g_vd; 下次 video_dec_init 前 wait 保证完成 */
static struct {
    OS_MUTEX lock;
    OS_SEM   done;                   /* worker 完成通知 */
    u8   init;
    u8   busy;                       /* worker 在飞 */
    u8   waiting;                    /* app_core 正在等 worker 完成 */
    u8 **files;                      /* 已从 g_vd 摘除的 thumb_data */
    int  files_count;
    u8   mute_on;
    int  pid;
} g_vd_exit_async;

static void vd_exit_async_init(void)
{
    if (g_vd_exit_async.init) {
        return;
    }
    os_mutex_create(&g_vd_exit_async.lock);
    os_sem_create(&g_vd_exit_async.done, 0);
    g_vd_exit_async.init = 1;
}

static void vd_exit_async_worker(void *arg)
{
    u8 **files;
    int count;
    u8 mute_on;

    (void)arg;
    os_mutex_pend(&g_vd_exit_async.lock, 0);
    files = g_vd_exit_async.files;
    count = g_vd_exit_async.files_count;
    mute_on = g_vd_exit_async.mute_on;
    g_vd_exit_async.files = NULL;
    g_vd_exit_async.files_count = 0;
    os_mutex_post(&g_vd_exit_async.lock);

    vd_mute_restore_apply(mute_on);
    vd_free_files_ptr(files, count);

    os_mutex_pend(&g_vd_exit_async.lock, 0);
    g_vd_exit_async.busy = 0;
    g_vd_exit_async.pid = 0;
    if (g_vd_exit_async.waiting) {
        g_vd_exit_async.waiting = 0;
        os_sem_post(&g_vd_exit_async.done);
    }
    os_mutex_post(&g_vd_exit_async.lock);
}

/* 等上一次退出的异步释放完成(单轮上限 2s); 超时只留痕不阻塞: 旧数组所有权已摘除,
 * 与下一次进模式重新分配的数组无别名, 内存安全不依赖等待成功 */
static void vd_exit_async_wait(void)
{
    if (!g_vd_exit_async.init) {
        return;
    }
    for (;;) {
        os_mutex_pend(&g_vd_exit_async.lock, 0);
        if (!g_vd_exit_async.busy) {
            os_mutex_post(&g_vd_exit_async.lock);
            return;
        }
        g_vd_exit_async.waiting = 1;
        os_mutex_post(&g_vd_exit_async.lock);
        if (os_sem_pend(&g_vd_exit_async.done, 200) != OS_NO_ERR) {
            log_error("[VDEC] exit async: wait timeout\n");
            return;
        }
        /* 上一轮超时遗留的 post 会立即唤醒: 循环复查 busy, 未完成则继续等 */
    }
}

static void vd_exit_async_start(void)
{
    u8 **files;
    int count;
    u8 mute_on;
    int pid = 0;

    vd_exit_async_init();
    vd_exit_async_wait();            /* 上一轮未完成则先等, 防同名线程并发 */
    mute_on = g_vd.mute_before_enter;
    os_mutex_pend(&g_vd_exit_async.lock, 0);
    files = g_vd.thumb_data;         /* 所有权移交: 摘除后 g_vd 不再引用 */
    count = g_vd.thumb_count;
    g_vd.thumb_data = NULL;
    g_vd.thumb_count = 0;
    g_vd.thumb_lru_count = 0;
    g_vd.muted = mute_on;
    if (g_vd_exit_async.busy) {      /* 上一次仍未被调度: 本轮回落同步, 不并发 */
        os_mutex_post(&g_vd_exit_async.lock);
        vd_mute_restore_apply(mute_on);
        vd_free_files_ptr(files, count);
        return;
    }
    g_vd_exit_async.files = files;
    g_vd_exit_async.files_count = count;
    g_vd_exit_async.mute_on = mute_on;
    g_vd_exit_async.busy = 1;
    os_mutex_post(&g_vd_exit_async.lock);

    if (thread_fork("vd_exit_async", VIDEO_DEC_THUMB_WORKER_PRIO, 2048, 0, &pid,
                    vd_exit_async_worker, NULL) != OS_NO_ERR) {
        os_mutex_pend(&g_vd_exit_async.lock, 0);
        files = g_vd_exit_async.files;
        count = g_vd_exit_async.files_count;
        g_vd_exit_async.files = NULL;
        g_vd_exit_async.files_count = 0;
        g_vd_exit_async.busy = 0;
        os_mutex_post(&g_vd_exit_async.lock);
        vd_mute_restore_apply(mute_on);
        vd_free_files_ptr(files, count);
        return;
    }
    g_vd_exit_async.pid = pid;
}
static volatile int g_autoplay_pending;

/* 禁止内联: 本函数含 FAT 遍历与回放初始化两条深调用链, 内联进 app_enter_video_dec_mode
 * 后 &g_vd 会在寄存器里跨整段调用保活, 一旦栈被写坏就会用 NULL 基址写 g_vd(hmem 写异常)。 */
__attribute__((noinline))
int video_dec_init(void)
{
    vd_exit_async_wait();            /* 上次退出的异步释放须先完成 */
    /* 进全屏回放前等缩略图解码真正结束(最长约 5s): 封面没解码完就进全屏时,
     * 2s 超时兜底会把还占着 VDEC/管线资源的 worker 放着不管, 后续回放与之冲突 */
    vd_thumb_cancel_wait_ex(100);
    g_vd.mode_running = 1;           /* 提前置位: init 起即禁缩略图解码(VDEC 占用期) */
    memset(&g_vd, 0, sizeof(g_vd));
    g_vd.mode_running = 1;           /* memset 复位后重置 */
    g_vd.nav_dir = 1;                /* 默认方向: 下一个 */
    g_vd.mute_before_enter = app_audio_get_dac_digital_mute();
    g_vd_fb_pool.enable = 1;         /* fb5 在 video_dec_ui_init 创建, 置位须在它之前 */
    if (vd_open_playback() != 0) {
        log_error("video_dec_init: vd_open_playback failed\n");
        g_vd.mode_running = 0;       /* 失败回滚: 允许缩略图继续(六宫格场景) */
        vd_fb_pool_release();        /* 失败回滚: 清标志并释放池 */
        return -1;
    }
    video_dec_ui_init(VDEC_PB_WIDTH, VDEC_PB_HEIGHT);
    /* 碎片整理: 实测出现"池子 808KB 空闲却拿不到 128KB 连续块"(physics memory size 828160
     * 而 prebuild fail fq=0) => 只分配了 ~30KB 却把 808KB 戳碎, 唯一解释是堆(malloc 按单页
     * 增长)的页零散散布在池里。memory_defrag() 正是搬 vmem/堆页的整理器(全树此前零调用),
     * 故在预建前调一次, 把堆页收拢, 让连续块重新可用。 */
    (void)memory_defrag(); /* 保留原整理调用，移除仅用于耗时诊断的变量。 */
    /* 缩略图缓冲已释放，先准备回放大缓冲；预建失败时不安排自动播放。 */
    int prebuild_ok = (vd_prebuild_pipeline() == 0);
#if TCFG_WATCH_ALBUM_ENABLE && TCFG_PSRAM_DEV_ENABLE
    g_vd.buffers_ready = prebuild_ok;
#endif
#if TCFG_WATCH_ALBUM_ENABLE && TCFG_PSRAM_DEV_ENABLE
    if (!prebuild_ok) {
        video_dec_ui_show_alert(0);
    }
#endif
    /* 建全库名字缓存(87.8KB): 必须在预建【之后】(放前面会挤掉预建 => prebuild_ok=0 => 不自动播)。
     * 无缓存时 lru_miss 会走全库遍历的慢路径(long 名目录项逐条 zalloc), 卡在 FAT 上会导致
     * 看门狗超时死机; 开着缓存则回放全程不遍历, P_MEM=0。
     * 代价: 建立时的一次遍历把最大连续块从 196608 压到 65536 —— 实测可接受, 优先保不死机。 */
    flm_names_cache_prepare();
    vd_scan_and_load();
    /* 进回放模式自动解码显示第一个文件(用户无需按OK)。LIST态只有文件名文本无
     * 缩略图渲染, 停在LIST=白屏; 有文件则直接全屏解码取首张(照片/视频)。
     * 相册列表点了具体某格进来时, 用 s_pending_start_index 指定起始文件。 */
    int start = 0;
    if (s_pending_start_index >= 0) {
        start = s_pending_start_index;
        s_pending_start_index = -1;
    }
    if (start < 0 || start >= flm_get_count()) {
        start = 0;
    }
    /* 无论是否自动起播，都保留列表选中的文件，不能失败后退回默认第 0 项。 */
#if TCFG_WATCH_ALBUM_ENABLE
    g_vd.current_index = start;
#endif
    g_autoplay_pending = (prebuild_ok && flm_get_count() > 0) ? 1 : 0;
    if (g_autoplay_pending) {
        video_dec_play(start);
    }
    return 0;
}
/* 模式退出专用清理(真机): 释放 LRU tile 内存, 但保留 WAIT 请求槽与代际——
 * 返回六宫格时屏 LOAD 先于模式退出, 请求不能被退出流程作废(cancel_wait/invalidate
 * 都会清槽, 是"返回后永不补图"的根因); worker 在 mode_running=0 后自动取槽解码。 */
static void video_dec_thumb_mode_exit_clean(void)
{
    int i;

    vd_thumb_engine_init();
    os_mutex_pend(&g_thumb.lock, 0);
    for (i = 0; i < g_thumb.lru_count; i++) {
        if (g_thumb.lru[i].tile) {
            free(g_thumb.lru[i].tile);
            g_thumb.lru[i].tile = NULL;
        }
        g_thumb.lru[i].path[0] = '\0';
    }
    g_thumb.lru_count = 0;
    os_mutex_post(&g_thumb.lock);
}

void video_dec_exit(void)
{
    video_dec_nav_repeat_stop();
#if TCFG_VIDEO0_ENABLE
    /* 先停 MP4 后端(含音频线程), 保证拆通路期间没有任务再写 fb5 */
    vd_mp4_stop();
#endif
    /* 先等在飞的缩略图解码结束: mode_running 只拦新请求, 已经在解码的 worker
     * 会与下面的释放并发操作同一分配器, 必须等它完成再拆 */
    vd_thumb_cancel_wait_ex(40);
    /* 只清 LRU、保留等待槽(见 video_dec_thumb_mode_exit_clean 注释) */
    video_dec_thumb_mode_exit_clean();
    /* 先撤 LVGL 视频 img 并排空异步渲染(dev_close fb5), 再停 VO/回放通路。
     * 对齐 photo_exit 顺序(photo_ui_deinit 先于 app_camera_display_stop):
     * fb5 由回放 VO(写)与 LVGL 视频 img(读)共享, 先撤 LVGL 侧、排空在飞的
     * LIST==2 异步渲染, 再停 VO 拆通路, 避免 VO 停时 fb5 buffer 归还/释放与
     * 异步渲染竞态(快速退出再进入时 "no available buffer" / dma_video0 mmu 异常)。 */
    video_dec_ui_deinit();

    if (g_vd.pb_handle) {
        app_playback_video_stop(g_vd.pb_handle);
    }
    g_vd.video_playing = 0;
    g_vd.video_paused = 0;
    video_dec_ui_close_video();
    vd_close_photo_if_showing();
    video_dec_ui_time_hide();
    vd_close_playback();
    vd_fb_pool_release();            /* fb5 已关闭，配对释放 PSRAM/内部显示缓冲。 */
    app_playback_demux_frame_queue_pool_release();
#if TCFG_WATCH_ALBUM_ENABLE && TCFG_PSRAM_DEV_ENABLE
    g_vd.buffers_ready = 0;
#endif
    /* 注意: 这里【不】释放全库名字缓存(87.8KB)。它跨"多宫格 ↔ 全屏"保持, 避免每次从多宫格
     * 点开一个文件都重建(实测重建 2.3s = FS 缓存冷填充 365 扇区)。释放点改在
     * app_enter_video_rec_mode()(进录像等吃内存模式时还), 保证不影响其他模式。 */
    /* 静音恢复+文件释放移交短命线程(顺序语义不变, 只是移出 app_core 栈);
     * 线程创建失败或上轮未完成则内部回落同步执行 */
    vd_exit_async_start();
    g_vd.mode_running = 0;
    g_thumb_guard_until_ms = timer_get_ms() + 300;
    g_vd.state = VIDEO_DEC_STATE_IDLE;
    /* 回放管线已关闭, 立即唤醒 mode_wait 的 worker 重查 */
    os_sem_post(&g_thumb.wake);
}
#endif // CONFIG_ENABLE_VLIST

/*==============================================================================
 * Mode entry function
 *==============================================================================*/

struct app_mode *app_enter_video_dec_mode(int arg)
{
    int msg[16];
    struct app_mode *next_mode = NULL;  /* 防 while 提前终止时返回野指针(基线同款缺陷) */

#ifdef CONFIG_ENABLE_VLIST
    {
        u8 _mode = APP_MODE_VIDEO_DEC;
        syscfg_write(VM_ID_MODE_MEMORY, &_mode, sizeof(_mode));
    }
    /* arg=index+1 (相册列表指定起始文件, 0=不指定) -> 供 video_dec_init 起始播放 */
    s_pending_start_index = (arg >= 1) ? (arg - 1) : -1;
    s_entered_from_grid = (arg >= 1);
    if (video_dec_init() != 0) {
        log_error("app_enter_video_dec_mode: init failed\n");
        app_task_switch_to(APP_MODE_VIDEO_REC, 0);
        return NULL;
    }

    g_vd.mode_running = 1;
    while (g_vd.mode_running) {
        if (!app_get_message(msg, ARRAY_SIZE(msg), video_dec_mode_key_table)) {
            os_time_dly(1);
            continue;
        }
        next_mode = app_mode_switch_handler(msg);
        if (next_mode) {
            break;
        }
        switch (msg[0]) {
        case MSG_FROM_APP:
            video_dec_app_msg_handler(msg + 1);
            break;
        default:
            break;
        }
        app_default_msg_handler(msg);
    }
    video_dec_ui_on_state_change(g_vd.state, VIDEO_DEC_STATE_IDLE);
    video_dec_exit();
    return next_mode;

#else
    log_error("app_enter_video_dec_mode: failed: CONFIG_ENABLE_VLIST is not defined\n");
    app_task_switch_to(APP_MODE_VIDEO_REC, 0);
    return NULL;

#endif // CONFIG_ENABLE_VLIST

}
/*==============================================================================
 * Mode registration
 *==============================================================================*/
static int video_dec_mode_try_enter(int arg)
{
    return 0;
}
static int video_dec_mode_try_exit(void)
{
    /* 模式任务收不到切换消息时会漏跑 video_dec_exit: 清标志解除缩略图门控,
     * 补一条空消息唤醒它跑完退出清理。 */
    g_vd.mode_running = 0;
    g_vd.state = VIDEO_DEC_STATE_IDLE;
    app_send_message2(APP_MSG_NULL, 0, 0);
    return 0;
}
static const struct app_mode_ops video_dec_mode_ops = {
    .try_enter  = video_dec_mode_try_enter,
    .try_exit   = video_dec_mode_try_exit,
};
REGISTER_APP_MODE(video_dec_mode) = {
    .name   = APP_MODE_VIDEO_DEC,
    .index  = APP_MODE_VIDEO_DEC_INDEX,
    .ops    = &video_dec_mode_ops,
};
struct app_mode __video_dec_mode;

#endif /* #if TCFG_VIDEO0_ENABLE */
