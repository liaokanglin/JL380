/**
 * @file    jlgpu_filter_test.c
 * @brief   GPU 图像滤镜功能测试 (使用 Session API)
 *
 * 演示 jlgpu_image_filters.h 的 Session API 用法:
 *  init(一次) → process(每帧) → uninit(一次)
 */

#include "asm/dcache.h"
#include "jlgpu_framework.h"
#include "jlgpu_utils.h"
#include "jlgpu_image_filters.h"
#include "lv_port_disp.h"
#include "malloc.h"

#define TEST_WIDTH      640
#define TEST_HEIGHT     480
#define TEST_IN_FORMAT  JLGPU_FORMAT_YUV420_BT601
#define TEST_OUT_FORMAT JLGPU_FORMAT_YUV420_BT601

#define FILTER_SRC      "storage/sd1/C/nv12.yuv"
#define STICKER_PATH    "storage/res_nor_mode/C/lvgl/4b00001d.zip"

#define FRAME_Y_SIZE    ((u32)TEST_WIDTH * TEST_HEIGHT)
#define FRAME_SIZE      (FRAME_Y_SIZE * 3 / 2)
#define BAND_MAX_LINES  16

static uint8_t *g_src_band;
static uint8_t *g_dst_band;
static int      g_band_lines;

static int alloc_bands(int max_lines)
{
    for (int l = max_lines; l >= 2; l -= 2) {
        size_t size = (size_t)TEST_WIDTH * l * 3 / 2;
        g_src_band = (uint8_t *)malloc(size);
        g_dst_band = (uint8_t *)malloc(size);
        if (g_src_band && g_dst_band) {
            g_band_lines = l;
            printf("[harness] band_lines=%d size=%u\n", l, (unsigned)size);
            return 0;
        }
        if (g_src_band) {
            free(g_src_band);
            g_src_band = NULL;
        }
        if (g_dst_band) {
            free(g_dst_band);
            g_dst_band = NULL;
        }
    }
    return -1;
}

static void free_bands(void)
{
    free(g_src_band);
    free(g_dst_band);
    g_src_band = NULL;
    g_dst_band = NULL;
    g_band_lines = 0;
}

/* 从整帧 NV12 文件读取一批：Y 在 y0*w，UV 在 w*h + (y0/2)*w */
static int read_band(FILE *fp, int y0, int lines)
{
    size_t y_size = (size_t)TEST_WIDTH * lines;
    size_t uv_size = y_size / 2;
    u32 uv_off = FRAME_Y_SIZE + (u32)(y0 / 2) * TEST_WIDTH;

    if (fseek(fp, (u32)y0 * TEST_WIDTH, SEEK_SET) ||
        fread(g_src_band, 1, (u32)y_size, fp) != (int)y_size) {
        return -1;
    }
    if (fseek(fp, uv_off, SEEK_SET) ||
        fread(g_src_band + y_size, 1, (u32)uv_size, fp) != (int)uv_size) {
        return -1;
    }
    return 0;
}

/* 把一批 Y/UV 写回整帧 NV12 文件 */
static int write_band(FILE *fp, int y0, int lines,
                      const uint8_t *y, const uint8_t *uv)
{
    size_t y_size = (size_t)TEST_WIDTH * lines;
    size_t uv_size = y_size / 2;
    u32 uv_off = FRAME_Y_SIZE + (u32)(y0 / 2) * TEST_WIDTH;

    if (fseek(fp, (u32)y0 * TEST_WIDTH, SEEK_SET) ||
        fwrite((void *)y, 1, (u32)y_size, fp) != (int)y_size) {
        return -1;
    }
    if (fseek(fp, uv_off, SEEK_SET) ||
        fwrite((void *)uv, 1, (u32)uv_size, fp) != (int)uv_size) {
        return -1;
    }
    return 0;
}

static int stream_case(const char *name, const char *out_path,
                       jlgpu_filter_mode_t mode, jlgpu_sticker_t *st,
                       int lines, int inplace)
{
    FILE *fs = fopen(FILTER_SRC, "r");
    if (!fs) {
        printf("[%s] fopen src failed\n", name);
        return -1;
    }
    FILE *fd = fopen(out_path, "w+");
    if (!fd) {
        printf("[%s] fopen dst failed\n", name);
        fclose(fs);
        return -1;
    }

    u32 src_len = flen(fs);
    if (src_len < FRAME_SIZE) {
        printf("[%s] src too small: %u < %u\n", name, src_len, (u32)FRAME_SIZE);
        fclose(fs);
        fclose(fd);
        return -1;
    }

    jlgpu_filter_session_t *s = jlgpu_filter_session_init(TEST_WIDTH, TEST_HEIGHT,
                                TEST_IN_FORMAT, TEST_OUT_FORMAT);
    if (!s) {
        fclose(fs);
        fclose(fd);
        return -1;
    }

    int ret = jlgpu_filter_session_batch_begin(s, mode, st);
    for (int y0 = 0; y0 < TEST_HEIGHT && ret == 0; y0 += lines) {
        int n = (y0 + lines <= TEST_HEIGHT) ? lines : (TEST_HEIGHT - y0);
        size_t y_size = (size_t)TEST_WIDTH * n;
        size_t band_size = y_size * 3 / 2;
        uint8_t *sy = g_src_band;
        uint8_t *su = g_src_band + y_size;
        uint8_t *dy = inplace ? sy : g_dst_band;
        uint8_t *du = inplace ? su : g_dst_band + y_size;

        if (read_band(fs, y0, n)) {
            printf("[%s] read failed y0=%d n=%d\n", name, y0, n);
            ret = -1;
            break;
        }

        /* CPU 写入的输入 -> GPU 读前 flush */
        DcuFlushRegion((void *)sy, band_size);

        ret = jlgpu_filter_session_batch_process(s, y0, n, sy, su, dy, du);
        if (ret) {
            break;
        }

        /* GPU 写入 -> CPU 读前 invalidate；GRAY 是 CPU 写入 -> flush */
        if (mode == JLGPU_FILTER_GRAY) {
            DcuFlushRegion((void *)dy, band_size);
        } else {
            DcuInvalidRegion((unsigned int *)dy, band_size);
        }

        if (write_band(fd, y0, n, dy, du)) {
            printf("[%s] write failed y0=%d n=%d\n", name, y0, n);
            ret = -1;
            break;
        }
    }

    jlgpu_filter_session_batch_end(s);
    jlgpu_filter_session_uninit(s);
    fclose(fs);
    fclose(fd);

    printf("[%s] ret=%d -> %s\n", name, ret, out_path);
    return ret;
}

static void test_batch_io(void)
{
    FILE *ft = fopen(FILTER_SRC, "r");
    if (!ft) {
        printf("[harness] src open failed: %s\n", FILTER_SRC);
    } else {
        printf("[harness] src=%s size=%u expect=%u\n", FILTER_SRC, flen(ft), (u32)FRAME_SIZE);
        fclose(ft);
    }

    if (alloc_bands(BAND_MAX_LINES)) {
        printf("[harness] band alloc failed\n");
        return;
    }

    int lines = g_band_lines;
    jlgpu_sticker_t st;

    st = (jlgpu_sticker_t) {
        .path = STICKER_PATH, .x = 10, .y = 10,
                                       .dst_w = 64, .dst_h = 64, .angle = 0.0f
    };
    stream_case("sticker_scale", "storage/sd1/C/out_sticker_scale.yuv",
                JLGPU_FILTER_STICKER, &st, lines, 0);

    st = (jlgpu_sticker_t) {
        .path = STICKER_PATH, .x = 20, .y = 30,
                                       .dst_w = 64, .dst_h = 64, .angle = 30.0f
    };
    stream_case("sticker_rot", "storage/sd1/C/out_sticker_rot.yuv",
                JLGPU_FILTER_STICKER, &st, lines, 0);

    st = (jlgpu_sticker_t) {
        .path = STICKER_PATH, .x = 10, .y = 0,
                                       .dst_w = 0, .dst_h = 0, .angle = 0.0f
    };
    stream_case("sticker_plain", "storage/sd1/C/out_sticker_plain.yuv",
                JLGPU_FILTER_STICKER, &st, lines, 0);

    stream_case("red", "storage/sd1/C/out_red.yuv",
                JLGPU_FILTER_RED, NULL, lines, 0);
    stream_case("green", "storage/sd1/C/out_green.yuv",
                JLGPU_FILTER_GREEN, NULL, lines, 0);
    stream_case("yellow", "storage/sd1/C/out_yellow.yuv",
                JLGPU_FILTER_YELLOW, NULL, lines, 0);
    stream_case("sepia", "storage/sd1/C/out_sepia.yuv",
                JLGPU_FILTER_SEPIA, NULL, lines, 0);
    stream_case("negative", "storage/sd1/C/out_negative.yuv",
                JLGPU_FILTER_NEGATIVE, NULL, lines, 0);
    stream_case("gray", "storage/sd1/C/out_gray.yuv",
                JLGPU_FILTER_GRAY, NULL, lines, 0);

    /* 原地处理 */
    stream_case("inplace_red", "storage/sd1/C/out_inplace_red.yuv",
                JLGPU_FILTER_RED, NULL, lines, 1);

    /* 非整除: band 足够大时再跑一次 64/64/64/48 */
    if (lines >= 64) {
        st = (jlgpu_sticker_t) {
            .path = STICKER_PATH, .x = 10, .y = 10,
                                           .dst_w = 64, .dst_h = 64, .angle = 0.0f
        };
        stream_case("sticker_240_64", "storage/sd1/C/out_sticker_240_64.yuv",
                    JLGPU_FILTER_STICKER, &st, 64, 0);
    }

    free_bands();
}

static void test_color_filter_task(void)
{
    printf("test_batch_io start\n");
    os_time_dly(500);

    /* 停 UI 刷屏: disp_flush 会直接 flush_ready, 不启动 GPU/TOP 渲染 */
    lv_display_t *disp = lv_display_get_default();
    lv_timer_t *refr = disp ? lv_display_get_refr_timer(disp) : NULL;
    if (refr) {
        lv_timer_pause(refr);
    }

    disp_disable_update();
    /* 等在飞的异步渲染线程(jlgpu_run_disp_task)排空, 再独占 GPU */
    lv_jlgpu_run_disp_drain();

    test_batch_io();

    disp_enable_update();
    if (refr) {
        lv_timer_resume(refr);
    }
    printf("test_batch_io done\n");
}

static int test_color_filter_init(void)
{
    thread_fork("test_color_filter", 10, 4096, 0, 0,
                (void (*)(void *))test_color_filter_task, NULL);
    return 0;
}

/* 仅用于板端验证: 发布前必须置 0 */
#define JLGPU_FILTER_SELFTEST 0
#if JLGPU_FILTER_SELFTEST
late_initcall(test_color_filter_init);
#endif
