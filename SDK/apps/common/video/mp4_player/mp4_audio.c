/**
 * @file mp4_audio.c
 * @brief MP4 音轨播放实现：AAC 裸样本封装成 LATM AudioMuxElement、MP3 原样，
 *        经 video_rx_player（jlstream video_voice 流水线）解码到 DAC。
 *        线程模型与 AVI 回放一致。
 *
 * 为什么是 LATM 而不是 ADTS：br33 的 AAC 解码插件由 audio_config.c 的
 * AAC_DEC_MP4A_LATM_ANALYSIS=1 配置成 LATM 模式（parse/cpresent 均为 1），
 * 它把每个单元的 bit0 当 useSameStreamMux、随后按 LATM 语法取长度域，
 * 喂 ADTS 头会被解析成 255+241 的假长度而报 aac error 0x61。
 *
 * 与 AVI 回放的两点差异（都在 apps 侧闭环，不改 SDK 的 video_rx_player/decoder_node）：
 * 1) 每帧带连续 frame->fpos：解码节点按「文件位置」从帧队列取数，队列满足不了时会
 *    回退到 fops 文件读；该路径未经注入就是空指针，会直接异常复位。
 * 2) 另建一条「虚拟 ES」（LATM 单元顺序拼接，长 es_total），把它的读/定位经
 *    NODE_IOC_SET_FILE 装到解码节点，万一走到回退路径也能拿到正确码流。
 */
#include "system/includes.h"
#include "app_config.h"
#include "os/os_api.h"
#include "jlstream.h"
#include "node_uuid.h"
#include "decoder_node.h"
#include "video_rx_player.h"
#include "audio_def.h"
#include "audio_base.h"

#include "mp4_file_io.h"
#include "mp4_demux.h"
#include "mp4_aac.h"
#include "mp4_audio.h"

/* 管道缓存时长查询(jlstream.c, 未在公共头导出): 从解码节点输入口往下累计
 * 各节点还没播完的音频时长, 返回 ms。音频已播位置 = 送入位置 - 该值。 */
extern int stream_get_delay_from(struct stream_iport *iport);

#define LOG_TAG_CONST       VIDEO_MP4
#define LOG_TAG             "[MP4]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

/* 单位是 4 字节(word)：2048 → 8 KB。AVI 用 3072(12 KB) 是因为它还要在音频线程里
 * 重新解析整个 AVI 索引；本模块的 MP4 索引在视频线程打开时已建好。栈溢出时先加这里。 */
#define MP4_AUDIO_TASK_STACK        2048
#define MP4_AUDIO_TASK_PRIO         10
#define MP4_AUDIO_FRAME_DMS         200     /* jlstream 一帧时长提示，单位 0.1 ms → 20 ms */
#define MP4_AUDIO_FRAME_MIN         640     /* 小于该值也按该值取帧，贴合流水线帧池尺寸 */
#define MP4_AUDIO_FRAME_MAX         0xFFFFu
#define MP4_AUDIO_POLL_TICKS        10      /* 线程主循环 100 ms 轮询一次退出标志 */
#define MP4_AUDIO_STOP_WAIT         50      /* 最多 500 ms 等线程自己收尾，超时才强杀 */
#define MP4_AUDIO_SKIP_MAX          8       /* 单次回调最多跳过多少个坏样本 */
#define MP4_AUDIO_LOCK_WAIT         20      /* 共享文件/解复用的锁等待上限（tick） */
#define MP4_AUDIO_UNITS_PER_FRAME   32      /* 单帧最多拼多少个单元（小样本兜底） */
#define MP4_AUDIO_UNIT_MIN          8       /* 短于该值的样本不可能装下一个 AAC 访问单元 */
#define MP4_AUDIO_TEXT_PCT          60      /* 载荷可打印字节占比达该值（%）判为文本垃圾 */
#define MP4_AUDIO_HEAD_SCAN_MAX     16      /* 开播前最多体检多少个头部样本 */
#define MP4_AUDIO_PATH_LEN          256     /* 路径必须由本模块持有: 调用方栈上的
                                             * path 在 open 返回后即失效, 音频线程
                                             * 启动晚于 open 返回, 不能存裸指针 */

struct mp4_audio_ctx {
    struct mp4_demux *demux;
    char path[MP4_AUDIO_PATH_LEN];
    struct mp4_file *fp;            /* 音频线程 + 解码 fops 读共用，由 es 锁保护 */
    struct mp4_aac_cfg aac;
    volatile u8 exit;
    volatile u8 paused;
    volatile u8 running;
    u8 codec;
    u8 fallback_logged;             /* 帧池回退 640B 只告警一次 */
    u8 fops_installed;              /* 解码节点 fops 已注入 */
    u8 fops_warned;                 /* fops 注入失败只告警一次 */
    u8 starve_logged;               /* 断流保活只告警一次 */
    u8 stop_feed;                   /* 整轮取不到样本：停喂，别用保活硬撑 */
    u32 samples;
    u32 head_skip;                  /* 起播样本号：elst 延迟 + 头部非音频样本 */
    u32 head_trim;                  /* 该样本要裁掉的前缀字节（编码器标签 / 前导 FIL） */
    u32 rate;
    u32 timescale;                  /* 音频轨媒体时基：样本 pts/duration 的单位 */
    u32 clock_origin_pts;           /* 本轮首个已送入样本的 pts：音频时钟原点 */
    volatile u32 clock_ms;          /* 已送入流水线的音频媒体位置(ms)，扣掉管道缓存即已播位置 */
    volatile u8 clock_valid;        /* 1 = 本轮已有音频送入，时钟可读 */
    struct stream_iport *delay_iport; /* 解码节点输入口：查询管道内未播完音频的缓存时长 */
    u32 last_audible_ms;            /* 上次算出的已播位置：管道深度抖动时不回退 */
    u32 idx;
    u32 errors;
    u32 fed;                        /* 已成功送入流水线的帧数（重绕进度守卫） */
    u32 fed_at_rewind;
    u32 keep_idx;                   /* 最近一次成功送入的样本号（断流保活用） */
    u32 es_total;                   /* 虚拟 ES 一遍总长（封装头 + 载荷） */
    u32 es_fill;                    /* 已送入流水线的逻辑字节数 = 下一帧 fpos，单调递增 */
    u32 es_read;                    /* 虚拟 ES 读游标（模 es_total） */
    u32 locate_idx;                 /* 定位游标：es_read 所在样本号 */
    u32 locate_es;                  /* 定位游标：该样本在虚拟 ES 中的起始位置 */
    int repeat;
    int pid;
};

static struct mp4_audio_ctx g_mp4_audio;

/* 解复用与文件读被三个任务共享（喂帧回调、解码 fops 读、打开期扫描），
 * 且 ctx 每次 start 都会被 memset，所以锁只能放在静态区。 */
static OS_MUTEX g_mp4_es_mutex;
static u8 g_mp4_es_mutex_ready;

static int mp4_es_lock(void)
{
    if (!g_mp4_es_mutex_ready) {
        return 0;
    }
    return (os_mutex_pend(&g_mp4_es_mutex, MP4_AUDIO_LOCK_WAIT) == 0) ? 0 : -1;
}

static void mp4_es_unlock(void)
{
    if (g_mp4_es_mutex_ready) {
        os_mutex_post(&g_mp4_es_mutex);
    }
}

/* fp 由音频线程和解码 fops 读共用：在锁内置空，关闭放到锁外，读者拿到 NULL 直接失败，
 * 避免关闭瞬间还有解码线程在 mp4_file_read_at。 */
static void mp4_audio_close_file(struct mp4_audio_ctx *a)
{
    struct mp4_file *fp;

    if (a->fp == NULL) {
        return;
    }
    if (mp4_es_lock() == 0) {
        fp = a->fp;
        a->fp = NULL;
        mp4_es_unlock();
    } else {
        fp = a->fp;
        a->fp = NULL;
    }
    mp4_file_close(fp);
}

static u32 mp4_audio_unit_len(const struct mp4_audio_ctx *a, u32 payload)
{
    return (a->codec == MP4_AUDIO_AAC) ? (payload + mp4_aac_latm_hdr_len(payload)) : payload;
}

/* 单样本载荷上限：AAC 受解码器 1535 B 判据约束，超过的样本封不了单元；
 * MP3 帧最长也在 2881 B 内。全链统一用它，es_total 才和实际拼接长度一致。 */
static u32 mp4_audio_payload_max(const struct mp4_audio_ctx *a)
{
    return (a->codec == MP4_AUDIO_AAC) ? MP4_AAC_LATM_MAX_FRAME : MP4_AUDIO_FRAME_MAX;
}

/* 载荷能否入虚拟 ES。除了长度上限，AAC 还有个下限：解码器每帧先读 20 B，
 * 再补 (载荷-20+头字节)，单元短于 20 B 时它会吞掉下一单元的前几字节而失步。 */
static int mp4_audio_unit_ok(const struct mp4_audio_ctx *a, u32 len)
{
    if (len == 0 || len > mp4_audio_payload_max(a)) {
        return 0;
    }
    if (a->codec == MP4_AUDIO_AAC && len < MP4_AAC_LATM_MIN_FRAME) {
        return 0;
    }
    return 1;
}

/* 载荷是否像文本：AAC/MP3 压缩数据字节近似随机，可打印 ASCII 约占 37%；
 * mdat 开头混进来的编码器标签（"Lavc58.35.100" 之类）能到 60% 以上。 */
static int mp4_audio_text_like(const u8 *p, u32 len)
{
    u32 i;
    u32 printable = 0;

    for (i = 0; i < len; i++) {
        if ((p[i] >= 0x20 && p[i] < 0x7F) || p[i] == '\t' || p[i] == '\r' || p[i] == '\n') {
            printable++;
        }
    }
    return (printable * 100u >= len * MP4_AUDIO_TEXT_PCT) ? 1 : 0;
}

/* 位读取：只在头部几十字节上用，越界由调用方先判定。 */
static u32 mp4_aac_bits(const u8 *p, u32 *pos, u32 n)
{
    u32 v = 0;

    while (n--) {
        v = (v << 1) | ((p[*pos >> 3] >> (7 - (*pos & 7))) & 1);
        (*pos)++;
    }
    return v;
}

/* 剥掉头部连续的非 SBR 填充元素（element type 6 = FIL），返回其后第一个元素类型，
 * *skip 为跳过的字节数；返回 -1 表示位流读不下去。
 * 前导 FIL 本身合法，但"把标签当成帧"的文件里 FIL 后面紧跟的是文本垃圾，
 * 所以要剥掉再看真正的元素类型。SBR 填充(ext 13/14)必须保留，否则 HE-AAC 少数据。 */
static int mp4_aac_lead_type(const u8 *p, u32 len, u32 *skip)
{
    u32 pos = 0;
    u32 start;
    u32 type;
    u32 cnt;
    u32 ext;

    *skip = 0;
    for (;;) {
        start = pos;
        if (pos + 3 > len * 8) {
            return -1;
        }
        type = mp4_aac_bits(p, &pos, 3);
        if (type != 6) {
            *skip = start / 8;
            return (int)type;
        }
        if (pos + 8 > len * 8) {
            return -1;
        }
        mp4_aac_bits(p, &pos, 4);               /* element_instance_tag */
        cnt = mp4_aac_bits(p, &pos, 4);
        if (cnt == 15) {
            if (pos + 8 > len * 8) {
                return -1;
            }
            cnt += mp4_aac_bits(p, &pos, 8) - 1;
        }
        if (cnt > 0) {
            if (pos + 4 > len * 8) {
                return -1;
            }
            ext = mp4_aac_bits(p, &pos, 4);
            if (ext == 13 || ext == 14) {       /* SBR 数据：这段 FIL 保留 */
                *skip = start / 8;
                return 6;
            }
            pos -= 4;                           /* 载荷从 extension_type 起算 */
        }
        if (pos + cnt * 8 > len * 8) {
            return -1;
        }
        pos = (pos + cnt * 8 + 7) & ~7u;        /* 载荷后按字节对齐 */
    }
}

/* 编码器标签：mdat 开头被登记成音频样本的 "DE 02 00 + Lavc/Lavf…NUL"，
 * 返回标签长度（含 NUL）；不是标签返回 0。 */
static u32 mp4_aac_tag_len(const u8 *p, u32 len)
{
    u32 i;
    u32 n = (len < 32) ? len : 32;

    if (n < 4 || p[0] != 0xDE || p[1] != 0x02 || p[2] != 0x00) {
        return 0;
    }
    for (i = 3; i + 3 <= n; i++) {
        if (p[i] == 'L' && p[i + 1] == 'a' && p[i + 2] == 'v') {
            for (; i < n; i++) {
                if (p[i] == 0) {
                    return i + 1;
                }
            }
            return 0;                           /* 没有 NUL：不按标签处理 */
        }
    }
    return 0;
}

/* 头部样本体检：*trim 返回要从样本头部裁掉的字节数。返回 1 可用、0 丢弃。
 * elst 的编码器延迟已在 find_head 之前跳过，这里只判内容：
 *   1) 裁掉编码器标签；裁完不足一个访问单元（半帧）直接丢；
 *   2) 可打印 ASCII 占比过高 → 文本垃圾；
 *   3) 剥掉前导非 SBR 的 FIL，首个真元素必须是 SCE/CPE；
 *   4) MP3 只认 11 bit 同步字。读失败一律放行，交给播放侧重试。 */
static int mp4_audio_head_ok(struct mp4_audio_ctx *a, const struct mp4_sample *s, u32 *trim)
{
    u8 p[64];
    u32 n;
    u32 off;
    u32 skip = 0;
    int type;

    *trim = 0;
    if (s->size < MP4_AUDIO_UNIT_MIN || s->size > mp4_audio_payload_max(a)) {
        return 0;
    }
    n = (s->size < sizeof(p)) ? s->size : (u32)sizeof(p);
    if (a->fp == NULL || mp4_es_lock() != 0) {
        return 1;
    }
    if (mp4_file_read_at(a->fp, s->offset, p, n) != (int)n) {
        mp4_es_unlock();
        return 1;
    }
    mp4_es_unlock();

    off = mp4_aac_tag_len(p, n);
    if (off >= s->size || s->size - off < MP4_AUDIO_UNIT_MIN) {
        return 0;                               /* 整个样本是标签，或标签后只剩半帧 */
    }
    if (a->codec == MP4_AUDIO_MP3) {
        if (p[off] != 0xFF || (off + 1 < n && (p[off + 1] & 0xE0) != 0xE0)) {
            return 0;
        }
        *trim = off;
        return 1;
    }
    if (mp4_audio_text_like(p + off, n - off)) {
        return 0;
    }
    type = mp4_aac_lead_type(p + off, n - off, &skip);
    if (type < 0 || (type != 6 && type != 0 && type != 1)) {
        return 0;                               /* 位流解析不下去，或首个元素不是 SCE/CPE */
    }
    if (s->size - off - skip < MP4_AUDIO_UNIT_MIN) {
        return 0;
    }
    if (!mp4_audio_unit_ok(a, s->size - off - skip)) {
        return 0;                               /* 裁完装不进单元（超长/过短） */
    }
    *trim = off + skip;
    return 1;
}

/* 头部样本可能带要裁掉的前缀（标签/前导 FIL）：虚拟 ES、帧长、读数据必须同一视图。 */
static void mp4_audio_view(const struct mp4_audio_ctx *a, u32 idx,
                           const struct mp4_sample *s, u32 *off, u32 *len)
{
    u32 trim = (idx == a->head_skip) ? a->head_trim : 0;

    *off = s->offset + trim;
    *len = (trim < s->size) ? (s->size - trim) : 0;
}

/* 该样本占用的虚拟 ES 长度（含封装头）；0 表示不可用。 */
static u32 mp4_audio_need(struct mp4_audio_ctx *a, u32 idx, const struct mp4_sample *s)
{
    u32 off;
    u32 len;

    mp4_audio_view(a, idx, s, &off, &len);
    if (!mp4_audio_unit_ok(a, len)) {
        return 0;
    }
    return mp4_audio_unit_len(a, len);
}

static int mp4_audio_demux(struct mp4_audio_ctx *a, u32 idx, struct mp4_sample *s)
{
    int ret;

    if (mp4_es_lock() != 0) {
        return -1;
    }
    ret = mp4_demux_audio_sample(a->demux, idx, s);
    mp4_es_unlock();
    return ret;
}

/* 从 a->head_skip（已含 elst 延迟）起做内容体检，最多再看 HEAD_SCAN_MAX 个样本。
 * 全不可信时把 head_skip 推到末尾，后续 es_total 为 0，整条音轨直接不播。 */
static void mp4_audio_find_head(struct mp4_audio_ctx *a)
{
    struct mp4_sample s;
    u32 trim = 0;
    u32 i = a->head_skip;
    u32 scanned = 0;
    int ok = 0;

    while (i < a->samples && scanned < MP4_AUDIO_HEAD_SCAN_MAX) {
        scanned++;
        if (mp4_audio_demux(a, i, &s) != 0) {
            i++;
            continue;
        }
        if (mp4_audio_head_ok(a, &s, &trim)) {
            ok = 1;
            break;
        }
        log_warn("smp %u not audio (%u B), skip", (unsigned)i, (unsigned)s.size);
        i++;
    }
    if (!ok && i < a->samples) {
        log_error("audio head unusable (%u smp)", (unsigned)scanned);
        i = a->samples;
    }
    a->head_skip = i;
    a->head_trim = ok ? trim : 0;
}

/* 把一个样本封装成虚拟 ES 单元写进 dst（AAC 拼 LATM 头，MP3 原样），调用方持锁。
 * idx 用于取头部样本裁剪后的有效区间。返回写入字节数，<0 失败。 */
static int mp4_audio_build(struct mp4_audio_ctx *a, const struct mp4_sample *s, u32 idx, u8 *dst)
{
    u32 hdr = 0;
    u32 off;
    u32 len;
    int ret;

    mp4_audio_view(a, idx, s, &off, &len);
    if (!mp4_audio_unit_ok(a, len)) {
        return -1;
    }
    if (a->codec == MP4_AUDIO_AAC) {
        ret = mp4_aac_latm_header(&a->aac, len, dst);
        if (ret < 0) {
            return -1;
        }
        hdr = (u32)ret;
    }
    ret = mp4_file_read_at(a->fp, off, dst + hdr, len);
    if (ret != (int)len) {
        return -1;
    }
    if (hdr) {
        /* LATM 载荷不从字节边界起：整体左移 3bit 接进头的末字节 */
        mp4_aac_latm_pack(dst, hdr, len);
    }
    return (int)(len + hdr);
}

static int mp4_audio_unit(struct mp4_audio_ctx *a, const struct mp4_sample *s, u32 idx, u8 *dst)
{
    int ret;

    if (mp4_es_lock() != 0) {
        return -1;
    }
    ret = mp4_audio_build(a, s, idx, dst);
    mp4_es_unlock();
    return ret;
}

/* 一遍虚拟 ES 的长度。坏样本不进虚拟 ES，与喂帧侧的跳过保持一致。 */
static void mp4_audio_calc_es_total(struct mp4_audio_ctx *a)
{
    struct mp4_sample s;
    u32 i;
    u32 off;
    u32 len;
    u32 total = 0;

    if (mp4_es_lock() != 0) {
        return;
    }
    for (i = a->head_skip; i < a->samples; i++) {
        if (mp4_demux_audio_sample(a->demux, i, &s) != 0) {
            continue;
        }
        /* 与 mp4_audio_unit/need 的判据一致，否则 es_total 与实际拼接长度错位 */
        mp4_audio_view(a, i, &s, &off, &len);
        if (!mp4_audio_unit_ok(a, len)) {
            continue;
        }
        total += mp4_audio_unit_len(a, len);
    }
    mp4_es_unlock();
    a->es_total = total;
}

/* 虚拟 ES 读：把解码器要的 fpos 映射回循环码流（安全网，只应在回退路径被调）。
 * LATM 单元的载荷在单元内跨字节左移了 3bit，不能像 MP3 那样按文件偏移直取，
 * 只能整单元拼进静态缓冲再切片；缓冲只在持 es 锁时使用，喂帧侧走帧内缓冲。 */
static u8 g_mp4_es_unit[MP4_AAC_LATM_HDR_MAX + MP4_AAC_LATM_MAX_FRAME];

static int mp4_es_read(void *file, u8 *buf, int len)
{
    struct mp4_audio_ctx *a = (struct mp4_audio_ctx *)file;
    u32 idx;
    u32 base;
    int done = 0;

    if (a == NULL || buf == NULL || len <= 0 || a->fp == NULL || a->demux == NULL ||
        a->es_total == 0) {
        return -1;
    }
    if (mp4_es_lock() != 0) {
        return -1;
    }
    idx = a->locate_idx;
    base = a->locate_es;
    if (idx < a->head_skip) {
        idx = a->head_skip;                 /* 虚拟 ES 从体检通过的样本起算 */
        base = 0;
    }
    while (done < len && !a->exit) {
        struct mp4_sample s;
        u32 soff;
        u32 slen;
        u32 ulen;
        u32 off;
        u32 n;
        int hit = 0;

        if (a->es_read >= a->es_total) {
            a->es_read = 0;                     /* 回绕：重新从第一个单元定位 */
        }
        if (a->es_read < base || idx >= a->samples) {
            idx = a->head_skip;
            base = 0;
        }
        while (idx < a->samples) {
            if (mp4_demux_audio_sample(a->demux, idx, &s) != 0) {
                break;
            }
            mp4_audio_view(a, idx, &s, &soff, &slen);
            if (!mp4_audio_unit_ok(a, slen)) {
                idx++;                          /* 与 calc_es_total 判据一致：不入 ES */
                continue;
            }
            ulen = mp4_audio_unit_len(a, slen);
            if (a->es_read < base + ulen) {
                hit = 1;
                break;
            }
            base += ulen;
            idx++;
        }
        if (!hit) {
            break;
        }
        off = a->es_read - base;
        n = (u32)(len - done);
        if (n > ulen - off) {
            n = ulen - off;
        }
        if (a->codec == MP4_AUDIO_AAC) {
            if (mp4_audio_build(a, &s, idx, g_mp4_es_unit) != (int)ulen) {
                break;
            }
            memcpy(buf + done, g_mp4_es_unit + off, n);
        } else {
            if (mp4_file_read_at(a->fp, soff + off, buf + done, (int)n) != (int)n) {
                break;
            }
        }
        done += (int)n;
        a->es_read += n;
        a->locate_idx = idx;
        a->locate_es = base;
        log_debug("es read: req=%d got=%u idx=%u es_pos=%u off=%u", len, (unsigned)n,
                  (unsigned)idx, (unsigned)a->es_read, (unsigned)off);
    }
    mp4_es_unlock();
    return done;
}

static int mp4_es_seek(void *file, u32 fpos)
{
    struct mp4_audio_ctx *a = (struct mp4_audio_ctx *)file;

    if (a == NULL || a->es_total == 0) {
        return -1;
    }
    if (mp4_es_lock() != 0) {
        return -1;
    }
    a->es_read = fpos % a->es_total;
    a->locate_idx = a->head_skip;
    a->locate_es = 0;
    mp4_es_unlock();
    return 0;
}

/* 一轮放完：按 repeat 语义决定重绕或结束（与 ani_player_handle_eof 一致）。 */
static int mp4_audio_rewind(void)
{
    struct mp4_audio_ctx *a = &g_mp4_audio;

    if (a->repeat == 0) {
        return 0;
    }
    /* 整轮没有成功送出一帧 → 流不可用，再重绕只会空转。 */
    if (a->fed == a->fed_at_rewind) {
        log_error("no audio frame in a full pass, stop");
        a->stop_feed = 1;           /* 同时禁掉断流保活，否则会一直重送同一帧 */
        return 0;
    }
    a->fed_at_rewind = a->fed;
    if (a->repeat > 0) {
        a->repeat--;
    }
    a->idx = a->head_skip;
    /* 新一轮从首样本 pts 重新起算音频时钟；视频端检测到时钟回跳会重新对齐。 */
    a->clock_ms = 0;
    a->last_audible_ms = 0;
    a->clock_valid = 0;
    return 1;
}

/* 取下一个可播样本：1 成功；0 本样本不可用（已前移计数，可重试）；-1 流结束。 */
static int mp4_audio_next_sample(struct mp4_audio_ctx *a, struct mp4_sample *s)
{
    if (a->idx >= a->samples) {
        if (!mp4_audio_rewind()) {
            return -1;
        }
    }
    if (mp4_audio_demux(a, a->idx, s) != 0) {
        a->idx++;
        a->errors++;
        return 0;
    }
    return 1;
}

/* 帧池容量对上层不可见（同 AVI 回放）：按声明长度取失败时回退 640B 再取一次。
 * need 超过 640 时放不下，置 *drop 由调用方丢弃本样本，避免越界或永久卡住。 */
static struct stream_frame *mp4_audio_get_frame(struct stream_node *node, u32 need, int *drop)
{
    u32 req = (need < MP4_AUDIO_FRAME_MIN) ? MP4_AUDIO_FRAME_MIN : need;
    struct stream_frame *frame;

    *drop = 0;
    frame = jlstream_get_frame(node->oport, (u16)req);
    if (frame == NULL && req > MP4_AUDIO_FRAME_MIN) {
        frame = jlstream_get_frame(node->oport, MP4_AUDIO_FRAME_MIN);
        if (frame == NULL) {
            return NULL;
        }
        if (need > MP4_AUDIO_FRAME_MIN) {
            jlstream_free_frame(frame);
            *drop = 1;
            return NULL;
        }
        if (!g_mp4_audio.fallback_logged) {
            g_mp4_audio.fallback_logged = 1;
            log_warn("frame pool < %u, fallback %u", (unsigned)req, MP4_AUDIO_FRAME_MIN);
        }
    }
    return frame;
}

/* 给解码节点装虚拟 ES 的 fops：解码节点按 fpos 从帧队列取不到数据时会回退到
 * fops 文件读（decoder_plug_read_data 无空指针保护），不注入就会跳 0 复位。
 * hdl 是源节点自己 zalloc 的句柄，不在 stream_snode 里，不能用 hdl_snode()；
 * 用公共接口 jlstream_for_node() 从源节点回溯出 stream，再按 uuid 找解码节点。
 * 只在取帧回调首次调用时执行：必须早于第一帧入队，解码线程一收到帧就可能回退读。 */
static void mp4_audio_install_fops(struct video_rx_file_handle *hdl)
{
    struct mp4_audio_ctx *a = &g_mp4_audio;
    struct decoder_file_ops fops;
    struct jlstream *stream;

    if (hdl == NULL || hdl->node == NULL || a->es_total == 0) {
        return;
    }
    /* 源节点输出口的下游就是解码节点输入口：从这里往下的缓存时长就是
     * "已送入但还没播出去"的音频时长，音频时钟用它把送入位置换算成已播位置。 */
    if (hdl->node->oport != NULL) {
        a->delay_iport = hdl->node->oport->next;
    }
    stream = jlstream_for_node(hdl->node);
    if (stream == NULL) {
        if (!a->fops_warned) {
            a->fops_warned = 1;
            log_warn("dec fops: stream not found");
        }
        return;
    }
    fops.file = a;
    fops.fread = mp4_es_read;
    fops.fseek = mp4_es_seek;
    if (jlstream_node_ioctl(stream, NODE_UUID_DECODER, NODE_IOC_SET_FILE,
                            (int)(unsigned long)&fops) != 0) {
        if (!a->fops_warned) {
            a->fops_warned = 1;
            log_warn("dec fops: no decoder node");
        }
        return;
    }
    a->fops_installed = 1;
    log_info("dec fops on (es=%u)", (unsigned)a->es_total);
}

/* 断流保活：重送最近一次成功的样本（内容合法），不给解码器回退的机会。 */
static int mp4_audio_replay_keep(struct video_rx_file_handle *hdl, struct stream_frame **pframe)
{
    struct mp4_audio_ctx *a = &g_mp4_audio;
    struct mp4_sample s;
    struct stream_frame *frame;
    u32 need;
    int drop = 0;

    if (a->fed == 0 || mp4_audio_demux(a, a->keep_idx, &s) != 0) {
        return -1;
    }
    need = mp4_audio_need(a, a->keep_idx, &s);
    if (need == 0) {
        return -1;
    }
    frame = mp4_audio_get_frame(hdl->node, need, &drop);
    if (frame == NULL) {
        return -1;
    }
    if (a->exit || mp4_audio_unit(a, &s, a->keep_idx, frame->data) != (int)need) {
        jlstream_free_frame(frame);
        return -1;
    }
    frame->len = (u16)need;
    frame->fpos = a->es_fill;
    a->es_fill += need;
    if (!a->starve_logged) {
        a->starve_logged = 1;
        log_warn("audio starve, replay smp=%u", (unsigned)a->keep_idx);
    }
    *pframe = frame;
    return 0;
}

/* 一个音频样本占的媒体时长(ms)。duration 缺失时按 20ms(时基单位)兜底。 */
static u32 mp4_audio_sample_ms(const struct mp4_audio_ctx *a, const struct mp4_sample *s)
{
    u32 dur = s->duration;

    if (a->timescale == 0) {
        return 0;
    }
    if (dur == 0) {
        dur = a->timescale / 50u;
    }
    return (u32)(((u64)dur * 1000u) / a->timescale);
}

/* 音频节拍时钟：记录本次送入流水线的单元结束时的媒体位置。
 * 位置取样本 pts（而不是累加时长），跳过坏样本/裁头后仍能与媒体时间轴对齐。
 * 送到流水线的位置还要扣掉管道内尚未播出的缓存，才是"已播位置"(见 get_clock)。 */
static void mp4_audio_clock_advance(struct mp4_audio_ctx *a, const struct mp4_sample *s)
{
    u32 dur = s->duration;

    if (a->timescale == 0) {
        return;
    }
    if (dur == 0) {
        dur = a->timescale / 50u;
    }
    if (!a->clock_valid) {
        a->clock_origin_pts = s->pts;
    }
    a->clock_ms = (u32)(((u64)(s->pts + dur - a->clock_origin_pts) * 1000u) / a->timescale);
    a->clock_valid = 1;
}

/* jlstream 取帧回调：把连续多个样本（AAC 封装成 LATM 单元）拼进一帧再交给流水线。
 * 解码节点一次可能读 400+ 字节，帧里的 fpos 区间越连续，走到回退路径的次数越少。 */
static enum stream_node_state mp4_audio_rx(void *file, struct stream_frame **pframe)
{
    struct video_rx_file_handle *hdl = (struct video_rx_file_handle *)file;
    struct mp4_audio_ctx *a = &g_mp4_audio;
    struct mp4_sample s;
    struct stream_frame *frame = NULL;
    u32 need;
    u32 fill = 0;
    u32 units = 0;
    u32 media_ms = 0;               /* 本帧装入的音频媒体时长: 交给解码节点当缓存延时 */
    u32 skip = 0;
    int drop = 0;
    int ret;

    *pframe = NULL;
    if (a->exit || a->fp == NULL || a->demux == NULL || hdl == NULL || hdl->node == NULL) {
        return NODE_STA_RUN;
    }
    if (a->paused) {
        return NODE_STA_RUN;        /* 暂停: 不喂帧, 与 AVI 的 g_audio_paused 一致 */
    }
    /* 首帧入队之前就把 fops 装上，解码节点一旦回退读文件不再是空指针 */
    if (!a->fops_installed) {
        mp4_audio_install_fops(hdl);
    }

    for (;;) {
        if (skip >= MP4_AUDIO_SKIP_MAX) {
            break;                      /* 坏样本连续出现：别在这一帧里死磕 */
        }
        ret = mp4_audio_next_sample(a, &s);
        if (ret < 0) {
            break;                      /* 流结束 */
        }
        if (ret == 0) {
            skip++;
            continue;                   /* 本样本坏，换下一个 */
        }
        need = mp4_audio_need(a, a->idx, &s);
        if (need == 0) {
            log_debug("sample %u unusable (size=%u)", (unsigned)a->idx, (unsigned)s.size);
            a->idx++;
            a->errors++;
            skip++;
            continue;
        }
        if (frame == NULL) {
            frame = mp4_audio_get_frame(hdl->node, need, &drop);
            if (frame == NULL) {
                if (drop) {
                    a->idx++;
                    a->errors++;
                    skip++;
                    continue;
                }
                return NODE_STA_RUN;    /* 帧池满：等流水线消化，下轮再取 */
            }
        } else if (fill + need > frame->size || units >= MP4_AUDIO_UNITS_PER_FRAME) {
            break;                      /* 本帧装不下：样本未消费，下次回调接着拼 */
        }
        ret = mp4_audio_unit(a, &s, a->idx, frame->data + fill);
        if (ret != (int)need) {
            a->idx++;
            a->errors++;
            skip++;
            continue;
        }
        fill += need;
        units++;
        media_ms += mp4_audio_sample_ms(a, &s);
        a->keep_idx = a->idx;
        mp4_audio_clock_advance(a, &s);
        a->idx++;
        a->fed++;
        if (fill >= frame->size || units >= MP4_AUDIO_UNITS_PER_FRAME) {
            break;
        }
    }

    if (frame != NULL && fill == 0) {
        jlstream_free_frame(frame);     /* len==0 会被解码节点当文件结束，不能交出去 */
        frame = NULL;
    }
    if (frame != NULL) {
        frame->len = (u16)fill;
        frame->fpos = a->es_fill;
        /* 压缩帧也要上报自身媒体时长(0.1ms): 解码节点还没消耗完时, 这一段音频
         * 仍算在管道缓存里, 音频已播位置要扣掉它。 */
        frame->delay = (media_ms * 10u > 0xFFFFu) ? 0xFFFFu : (u16)(media_ms * 10u);
        a->es_fill += fill;
        log_debug("rx: units=%u len=%u fpos=%u idx=%u skip=%u fed=%u",
                  (unsigned)units, (unsigned)fill, (unsigned)frame->fpos,
                  (unsigned)a->idx, (unsigned)skip, (unsigned)a->fed);
        *pframe = frame;
        return NODE_STA_RUN;
    }

    /* 还该继续播（repeat 非 0）却取不到样本：保活，别让解码器断流回退 */
    if (!a->exit && !a->stop_feed && a->repeat != 0) {
        mp4_audio_replay_keep(hdl, pframe);
    }
    return NODE_STA_RUN;
}

static void mp4_audio_task(void *priv)
{
    struct mp4_audio_ctx *a = &g_mp4_audio;
    struct video_rx_player_param param;
    int ferr = VIDEO_PLAYER_OK;
    int err;

    a->fp = mp4_file_open(a->path, MP4_FILE_CACHE_SIZE, &ferr);
    if (a->fp == NULL) {
        log_error("open fail %s(%d)", video_player_err_str(ferr), ferr);
        goto out;
    }
    mp4_audio_find_head(a);
    a->idx = a->head_skip;
    mp4_audio_calc_es_total(a);
    if (a->es_total == 0) {
        /* 没有可用 ES 就没有可注入的 fops，解码节点回退读必空指针，直接不开流水线 */
        log_error("no audio es, skip (head=%u)", (unsigned)a->head_skip);
        goto out;
    }

    memset(&param, 0, sizeof(param));
    /* MP3 必须走 AUDIO_CODING_MP3：同名的 AUDIO_CODING_STREAM_MP3 虽然也在插件表里，
     * 但它的 open 在预编译库里是 return 0 的空壳，协商必然 decoder_nego_abort。 */
    param.coding_type = (a->codec == MP4_AUDIO_AAC) ? AUDIO_CODING_AAC : AUDIO_CODING_MP3;
    /* 手表单声道喇叭：统一混成单声道，与 AVI 回放一致（双声道源由解码器下混）。 */
    param.channel_mode = AUDIO_CH_MIX;
    param.sample_rate = a->rate;
    param.bit_rate = a->rate * 2;       /* 16-bit mono，仅作流水线缓冲估算 */
    param.type = VIDEO_SERVICE_VOICE;
    param.frame_dms = MP4_AUDIO_FRAME_DMS;

    log_debug("pipeline: coding=%u rate=%u ch_mode=%u es_total=%u head_skip=%u",
              (unsigned)param.coding_type, (unsigned)param.sample_rate,
              (unsigned)param.channel_mode, (unsigned)a->es_total,
              (unsigned)a->head_skip);

    err = video_rx_player_open(0, &param, mp4_audio_rx);
    if (err) {
        log_error("pipeline open fail %d", err);
        goto out;
    }
    log_info("audio start: codec=%s rate=%u aot=%u sidx=%u ch=%u es=%u",
             (a->codec == MP4_AUDIO_AAC) ? "aac" : "mp3",
             (unsigned)a->rate, (unsigned)a->aac.object_type,
             (unsigned)a->aac.sample_index, (unsigned)a->aac.channels,
             (unsigned)a->es_total);

    while (!a->exit) {
        /* 外层 thread_kill(KILL_REQ/WAIT) 时也能尽快走到 close */
        if (thread_kill_req()) {
            a->exit = 1;
            break;
        }
        os_time_dly(MP4_AUDIO_POLL_TICKS);
    }

    /* 拆管道前先让视频端停止读时钟, 避免它走进即将销毁的节点链。 */
    a->clock_valid = 0;
    a->delay_iport = NULL;
    video_rx_player_close(0);

out:
    mp4_audio_close_file(a);
    log_info("audio stop: fed=%u err=%u", (unsigned)a->fed, (unsigned)a->errors);
    a->running = 0;
    /* thread_fork 线程必须直接返回：thread_fork_kill 负责清 pid、删任务、释放栈。
     * 这里不能 os_task_del_res(SELF)，否则线程永久挂起，下次 thread_fork 返回 TASK_EXIST。 */
}

int mp4_audio_start(const struct mp4_audio_cfg *cfg)
{
    struct mp4_audio_ctx *a = &g_mp4_audio;
    struct mp4_demux_info info;
    const uint8_t *asc;
    uint32_t asc_len = 0;
    int ret;

    if (cfg == NULL || cfg->demux == NULL || cfg->path == NULL) {
        return VIDEO_PLAYER_ERR_PARAM;
    }
    if (a->running || a->pid) {
        return VIDEO_PLAYER_ERR_STATE;
    }

    mp4_demux_get_info(cfg->demux, &info);
    if (info.audio_track == MP4_DEMUX_TRACK_NONE || info.audio_samples == 0 ||
        info.audio_max_sample == 0) {
        return VIDEO_PLAYER_ERR_STATE;       /* 无音轨：不是错误 */
    }

    /* 静态锁跨多轮复用，只在首次创建；ctx 会被下面 memset 清掉，锁不能放 ctx 里 */
    if (!g_mp4_es_mutex_ready) {
        ret = os_mutex_create(&g_mp4_es_mutex);
        if (ret == 0) {
            g_mp4_es_mutex_ready = 1;
        } else {
            log_error("es mutex create fail %d", ret);
        }
    }

    memset(a, 0, sizeof(*a));
    a->demux = cfg->demux;
    snprintf(a->path, sizeof(a->path), "%s", cfg->path);
    a->codec = info.audio_codec;
    a->samples = info.audio_samples;
    a->timescale = info.audio_timescale ? info.audio_timescale :
                   (info.audio_sample_rate ? info.audio_sample_rate : 1000u);
    /* 编码器延迟：elst 声明的起始跳过（常见一帧）。表异常时退回从头体检。 */
    if (info.audio_skip_samples > 0 && info.audio_skip_samples < info.audio_samples) {
        a->head_skip = info.audio_skip_samples;
        log_info("edit list skip %u smp", (unsigned)a->head_skip);
    }
    a->repeat = cfg->repeat;

    if (info.audio_codec == MP4_AUDIO_AAC) {
        asc = mp4_demux_asc(cfg->demux, &asc_len);
        if (asc && asc_len) {
            ret = mp4_aac_parse_asc(asc, asc_len, (uint8_t)info.audio_channels, &a->aac);
        } else {
            log_warn("no ASC in esds, use sample description");
            ret = mp4_aac_default_cfg(info.audio_sample_rate, info.audio_channels, &a->aac);
        }
        if (ret != MP4_AAC_OK) {
            log_error("ASC invalid %d", ret);
            return VIDEO_PLAYER_ERR_CODEC;
        }
        a->rate = a->aac.sample_rate;
        /* LATM 头里写死 LC；索引 12(7350)/15(显式) 解码器 ASC 解析会拒，降成 11(8000) */
        if (a->aac.object_type != 2 || a->aac.sample_index > 11) {
            log_warn("aac aot=%u sidx=%u clamped to LC/%u",
                     (unsigned)a->aac.object_type, (unsigned)a->aac.sample_index, 11u);
        }
    } else {
        a->rate = info.audio_sample_rate;
        if (a->rate == 0) {
            log_error("mp3 rate unknown");
            return VIDEO_PLAYER_ERR_CODEC;
        }
    }

    a->running = 1;
    ret = thread_fork("mp4_audio", MP4_AUDIO_TASK_PRIO, MP4_AUDIO_TASK_STACK, 0,
                      &a->pid, mp4_audio_task, NULL);
    if (ret) {
        log_error("thread_fork fail %d", ret);
        a->running = 0;
        a->pid = 0;
        return VIDEO_PLAYER_ERR_TASK;
    }
    return VIDEO_PLAYER_OK;
}

void mp4_audio_stop(void)
{
    struct mp4_audio_ctx *a = &g_mp4_audio;
    int i;

    if (!a->running && !a->pid) {
        return;
    }

    a->exit = 1;
    /* 先给线程时间跑完 video_rx_player_close 再自删；thread_kill(KILL_WAIT) 会
     * 无上限地等，这里超时后直接强杀，避免关页面卡死 ui 任务。 */
    for (i = 0; i < MP4_AUDIO_STOP_WAIT && a->pid; i++) {
        os_time_dly(1);
    }
    if (a->pid) {
        log_warn("audio task busy, force kill");
        thread_kill(&a->pid, KILL_FORCE);
        a->pid = 0;
        mp4_audio_close_file(a);
        /* 锁不在这里重建：强制删除可能让正 pend 在该锁上的解码线程等待对象悬空。
         * 临界区是微秒级，真停在里面也由 MP4_AUDIO_LOCK_WAIT 超时兜住。 */
    }

    a->running = 0;
    a->exit = 0;
    a->paused = 0;
    a->clock_valid = 0;         /* 停播后时钟不可读，视频端退回墙钟 */
    a->delay_iport = NULL;
    a->demux = NULL;
    a->path[0] = '\0';
}

void mp4_audio_set_paused(int on)
{
    g_mp4_audio.paused = on ? 1 : 0;
}

/* 每次打开播放前清掉上一轮的错误计数（统计接口会读取）。 */
void mp4_audio_reset(void)
{
    if (g_mp4_audio.running || g_mp4_audio.pid) {
        return;
    }
    g_mp4_audio.errors = 0;
    g_mp4_audio.fed = 0;
    g_mp4_audio.fed_at_rewind = 0;
    g_mp4_audio.keep_idx = 0;
    g_mp4_audio.head_skip = 0;
    g_mp4_audio.head_trim = 0;
    g_mp4_audio.es_fill = 0;
    g_mp4_audio.es_read = 0;
    g_mp4_audio.locate_idx = 0;
    g_mp4_audio.locate_es = 0;
    g_mp4_audio.fallback_logged = 0;
    g_mp4_audio.fops_installed = 0;
    g_mp4_audio.fops_warned = 0;
    g_mp4_audio.starve_logged = 0;
    g_mp4_audio.stop_feed = 0;
    g_mp4_audio.clock_valid = 0;
    g_mp4_audio.clock_ms = 0;
    g_mp4_audio.last_audible_ms = 0;
    g_mp4_audio.delay_iport = NULL;
}

int mp4_audio_is_running(void)
{
    return g_mp4_audio.running;
}

/* 音频播放时钟：已经播出去的音频媒体位置(ms) = 已送入位置 - 管道内还没播完的缓存。
 * 用真实缓存而不是墙钟外推: 相位与 DAC 实际播放对齐，也不受系统 tick 与音频时钟
 * 微小频差影响。缓存深度抖动导致读数回退时钳住不动，避免视频时间轴倒退。
 * 返回 0 成功；-1 无音频/尚未起播/已停。 */
int mp4_audio_get_clock_ms(uint32_t *out_ms)
{
    struct mp4_audio_ctx *a = &g_mp4_audio;
    u32 fed;
    u32 delay;
    u32 pos;

    if (out_ms == NULL || !a->clock_valid || a->exit || a->delay_iport == NULL) {
        return -1;
    }
    fed = a->clock_ms;
    delay = (u32)stream_get_delay_from(a->delay_iport);
    if (delay > fed) {
        delay = fed;
    }
    pos = fed - delay;
    if ((int32_t)(pos - a->last_audible_ms) < 0) {
        pos = a->last_audible_ms;       /* 缓存深度抖动: 已播位置不回退 */
    } else {
        a->last_audible_ms = pos;
    }
    *out_ms = pos;
    return 0;
}

uint32_t mp4_audio_errors(void)
{
    return g_mp4_audio.errors;
}
