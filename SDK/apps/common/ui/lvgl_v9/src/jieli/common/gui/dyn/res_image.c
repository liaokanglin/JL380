/**
 * @file res_image.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "res_font.h"
#include "res.h"
#include "../../../extra/libs/jl_bin/lv_jl_bin.h"
#include "../../../extra/libs/jl_bin/lv_jl_image_convert.h"
#include "../../../../misc/cache/instance/lv_image_cache.h"
/* flash/psram → EVA cache 地址映射。取值同 asm/eva_rocache.h ——
 * 这里内联是因为那两个头与本文件已有的 typedef 冲突，改 SDK 时注意同步。 */
#define DYN_PSRAM_EVA_ADDR(x) \
    ((uint32_t)(((uint32_t)(x) > 0x14000000u) ? ((uint32_t)(x) + 0x10000000u) : (uint32_t)(x)))
#define DYN_FLASH_EVA_ADDR(x) \
    ((uint32_t)(((uint32_t)(x) > 0x08000000u) ? ((uint32_t)(x) + 0x10000000u) : (uint32_t)(x)))

extern int psram_cache_check(void *pv);

/* dyn 图片的 GPU tex MMU 页表。
 *
 * 资源在 flash 上可能不连续（以 4K 为单位散放），GPU 无法直接偏移寻址，需要一张
 * "每 4K 页 → 该页真实地址"的表；由 lv_draw_jlgpu_img.c 读走填进
 * jlgpu_draw_img_t.tex_mmu。
 *
 * 建表基准是压缩纹理流起点而非数据起点（见 lv_jlbin_tex_stream()）；
 * 表的生命周期交给 gui_dyn_register_aux_buf() 的 GPU 引用计数管理。 */
#define RES_IMAGE_TEX_TAB_ENABLE  1

#if LV_USE_GUI_PARSE_DYN != 0

/* 判断指针是否落在 flash 上（XIP 命中的 dyn 缓冲就是这样）。
 * 声明取自 interface/system/malloc.h，这里 extern 以避免多引一层头文件。 */
extern int memory_in_flash_cache(const void *pv);
extern int memory_in_flash_nocache(const void *pv);

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

// 压缩类型
typedef enum {
    COMPRESS_NONE = 1,
    COMPRESS_ZIP = 2,
    COMPRESS_RLE = 3,
    COMPRESS_ETC2 = 4,
    COMPRESS_LZ4 = 5,
    COMPRESS_FNT = 6
} CompressType;

typedef enum {
    RLE_BLOCK_NONE = -1,
    RLE_BLOCK_64x1,
    RLE_BLOCK_8x8,
    RLE_BLOCK_256x1,
    RLE_BLOCK_16x16,
} RleBlock;

typedef enum {
    RAW_BLOCK_NONE = -1,
    RAW_BLOCK_64x1,
    RAW_BLOCK_8x8,
    RAW_BLOCK_256x1,
    RAW_BLOCK_16x16,
} RawBlock;

typedef enum {
    LUT_FORMAT_NONE = -1,
    LUT_FORMAT_ARGB8888,
    LUT_FORMAT_ARGB8565,
    LUT_FORMAT_RGB888,
    LUT_FORMAT_RGB565,
} LutFormat;

typedef enum {
    JLDMA2D_FORMAT_ARGB8888 = 0x00,
    JLDMA2D_FORMAT_ARGB8565 = 0x01,
    JLDMA2D_FORMAT_ARGB1555 = 0x02,
    JLDMA2D_FORMAT_ARGB4444 = 0x03,
    JLDMA2D_FORMAT_RGB888 = 0x04,
    JLDMA2D_FORMAT_RGB565 = 0x05,
    JLDMA2D_FORMAT_YUV422_BT601 = 0x06,
    JLDMA2D_FORMAT_YUV422_BT709 = 0x07,
    JLDMA2D_FORMAT_AL88 = 0x08,
    JLDMA2D_FORMAT_AL44 = 0x10,
    JLDMA2D_FORMAT_AL22 = 0x11,
    JLDMA2D_FORMAT_L8 = 0x12,
    JLDMA2D_FORMAT_L4 = 0x13,
    JLDMA2D_FORMAT_L2 = 0x14,
    JLDMA2D_FORMAT_L1 = 0x15,
    JLDMA2D_FORMAT_A8 = 0x16,
    JLDMA2D_FORMAT_A4 = 0x17,
    JLDMA2D_FORMAT_A2 = 0x18,
    JLDMA2D_FORMAT_A1 = 0x19,
    JLDMA2D_FORMAT_UNKNOWN,
} JLDma2dFormat;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static uint8_t *parse_image_data(char *buf, uint32_t *data_size, uint32_t *stride);
static uint8_t *parse_image_data_bin(char *buf, uint32_t *data_size, uint32_t *stride);
static uint8_t *parse_image_data_rle(char *buf, uint32_t *data_size, uint32_t *stride);
static uint8_t *parse_image_data_etc(char *buf, uint32_t *data_size, uint32_t *stride);

static uint32_t get_image_block(uint32_t block, uint32_t compress_type);
static uint32_t get_lut_format_byte_size(LutFormat format);
static uint32_t get_row_size(uint32_t width, uint32_t bpp);
static uint32_t get_image_storage_stride(uint32_t width, lv_color_format_t cf);
static bool is_valid_rle_cf_pair(uint16_t rle_format, lv_color_format_t cf);
static bool is_valid_etc_cf_pair(uint16_t etc_format, lv_color_format_t cf);

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

/* tex MMU 页表构建：把"每 4K 页 → 该页真实 flash 地址"的表建好挂到 user_data。
 * 建表基准是压缩流起点（见 lv_jlbin_tex_stream()），表登记进 GPU 引用计数。 */
/* 按【文件内字节偏移】查真实 flash CPU 地址：遍历分段，找到包含该偏移的那一段，
 * 返回"段起始地址 + 段内偏移"。连续时每页都落在同一段，结果即线性地址。 */
static uint32_t dyn_xip_addr_of(const gui_dyn_xip_layout_t *lay, uint32_t file_off)
{
    uint32_t acc = 0;
    uint32_t i;

    for (i = 0; i < lay->seg_cnt; i++) {
        if (file_off < acc + lay->seg[i].len) {
            return lay->seg[i].addr + (file_off - acc);
        }
        acc += lay->seg[i].len;
    }
    /* 超出范围（不该发生）：按最后一段外推，别返回 0 */
    return lay->seg[lay->seg_cnt - 1].addr + lay->seg[lay->seg_cnt - 1].len;
}

static void res_image_build_linear_tex_tab(jl_bin_user_data_t *user_data,
        const uint8_t *data, uint32_t size)
{
    uint32_t base, off, pages, i;

    if (user_data == NULL || data == NULL || size == 0) {
        return;
    }
    /* 只在 flash 上才需要 */
    if (!memory_in_flash_cache((const void *)data) &&
        !memory_in_flash_nocache((const void *)data)) {
        return;
    }

    base  = (uint32_t)data;
    off   = base & 4095u;
    pages = (size + 4095u + off) >> 12;
    if (pages == 0 || pages > 0x3FFFu) {        /* tab_size 是 u16，最多 16383 项 */
        return;
    }

    user_data->tab_file_info.tab = lv_malloc(pages * sizeof(uint32_t));
    if (user_data->tab_file_info.tab == NULL) {
        return;
    }

    /* 表交给 GPU 引用计数管理，不能自己 free —— GPU 任务链可能跨帧还在用它。
     * 页面侧引用由 res_image_free() 的 gui_dyn_release_aux_buf() 撤销，GPU 侧按
     * 地址自动 retain，全部归零才释放。登记失败就放弃整张表，不留 use-after-free。 */
    if (!gui_dyn_register_aux_buf(user_data->tab_file_info.tab, pages * sizeof(uint32_t))) {
        lv_free(user_data->tab_file_info.tab);
        user_data->tab_file_info.tab = NULL;
        return;
    }

    user_data->tab_file_info.tab_size = (uint16_t)(pages * sizeof(uint32_t));
    user_data->tab_file_info.offset = off;
    user_data->tab_file_info.last_tab_data_len = (pages << 12) - (off + size);

    {
        /* 优先用 XIP 布局（真实分段）建表 —— 碎片和连续都正确。
         * 没有布局（XIP 未命中 / 分段拿不到）时退回线性表：那只有在归档连续时才对。 */
        const gui_dyn_xip_layout_t *lay = gui_dyn_get_xip_layout();
        bool use_fat = false;
        uint32_t page0_file_off = 0;

        if (lay != NULL && lay->seg_cnt > 0 &&
            (uint32_t)data >= lay->cpu_base &&
            (uint32_t)data - lay->cpu_base < lay->file_len) {
            /* 页 0 对应的文件内偏移 = 数据起始的文件偏移 - 页内偏移 */
            page0_file_off = lay->file_base + ((uint32_t)data - lay->cpu_base) - off;
            use_fat = true;
        }

        for (i = 0; i < pages; i++) {
            uint32_t a = use_fat ? dyn_xip_addr_of(lay, page0_file_off + (i << 12))
                         : (base & ~4095u) + (i << 12);

            user_data->tab_file_info.tab[i] =
                psram_cache_check((void *)a) ? DYN_PSRAM_EVA_ADDR(a) : DYN_FLASH_EVA_ADDR(a);
        }
    }
}

void *res_image_parse(char *buf)
{
    Resource *resource = (Resource *)buf;
    if (resource->header.res_type != RES_TYPE_IMAGE) {
        return NULL;
    }

    lv_image_dsc_t *img_dsc = lv_malloc(sizeof(lv_image_dsc_t));
    if (img_dsc == NULL) {
        return NULL;
    }
    lv_memset(img_dsc, 0, sizeof(lv_image_dsc_t));
    // 解析图像数据
    uint32_t data_size = 0;
    uint32_t actual_stride = 0;
    uint8_t *data = parse_image_data(buf, &data_size, &actual_stride);
    if (data == NULL) {
        lv_free(img_dsc);
        return NULL;
    }

    // 设置图像描述符
    lv_image_dsc_t *src_dsc = (lv_image_dsc_t *)(buf + sizeof(ResourceDiskHeader));
    lv_memcpy(&img_dsc->header, &src_dsc->header, sizeof(lv_image_header_t));

    img_dsc->data_size = data_size;
    img_dsc->data = data;

    if (actual_stride != 0) {
        if (img_dsc->header.stride == 0) {
            LV_LOG_INFO("Dynamic image stride missing, use parsed stride: %" LV_PRIu32, actual_stride);
        } else if (img_dsc->header.stride != actual_stride) {
            LV_LOG_WARN("Dynamic image stride mismatch: resource=%" LV_PRIu32 ", parsed=%" LV_PRIu32,
                        img_dsc->header.stride, actual_stride);
        }
        img_dsc->header.stride = actual_stride;
    }

    /* 动态资源也复用仿真专用格式转换，避免与文件型 JL BIN 显示效果不一致。 */
    if (lv_jl_image_needs_convert(img_dsc->header.cf)) {
        lv_draw_buf_t *converted = lv_jl_image_convert(img_dsc);
        if (converted == NULL) {
            lv_free(img_dsc);
            return NULL;
        }

        lv_free(img_dsc);
        return converted;
    }

    uint32_t nop_raw;
    lv_memcpy(&nop_raw, buf + offsetof(ResourceDiskHeader, header) + offsetof(BinResourceHeader, nop), sizeof(nop_raw));
    uint8_t block = nop_raw & 3;
    uint8_t has_table = (nop_raw >> 2) & 1;

    jl_bin_user_data_t *user_data = lv_malloc_zeroed(sizeof(jl_bin_user_data_t));
    if (user_data) {
        user_data->compressed = img_dsc->header.res_compress;
        user_data->blocks = (block == LV_RAW_BLOCK_64x1 || block == LV_RAW_BLOCK_256x1)
                            ? LV_RAW_BLOCK_NONE : block;
        if (user_data->compressed == LV_COMPRESS_C3) {
            user_data->c3_image_info.has_table = has_table;
            user_data->c3_image_info.data_size = data_size;
            user_data->c3_image_info.type = LV_C3_TYPE_UITOOL;
        }
        img_dsc->reserved = (const void *)user_data;

        /* 建 tex MMU 页表。基准必须是压缩流起点而非数据起点 —— GPU 解压读的是压缩流，
         * 用数据起点会整体偏移一个压缩头部。口径统一走 lv_jlbin_tex_stream()。 */
#if RES_IMAGE_TEX_TAB_ENABLE
        const uint8_t *tex = lv_jlbin_tex_stream(data, (uint8_t)img_dsc->header.res_compress);
        /* 压缩头部长度必须落在数据范围内，否则资源已损坏，放弃建表
         * （addr 无符号，不会往回走，只需挡住越界向前这一种） */
        if (tex != NULL && (uint32_t)(tex - data) >= data_size) {
            tex = NULL;
        }
        /* 每张 dyn 图解析时打一次：delta = 压缩头部长度，compress = 压缩类型
         * （1 非压缩 / 3 RLE / 4 ETC2 / 7 C3）。delta 为 0 而 compress 非 1 说明压缩
         * 类型没取到，建表基准会偏。
         * 用 LV_LOG_USER：本工程 LV_LOG_LEVEL = WARN(2)，INFO(1) 会被编译掉。 */
        LV_LOG_USER("[tex_tab] raw=%p tex=%p delta=%u compress=%u size=%u",
                    (const void *)data, (const void *)tex,
                    (unsigned)((const uint8_t *)tex - data),
                    (unsigned)img_dsc->header.res_compress, (unsigned)data_size);
        res_image_build_linear_tex_tab(user_data, tex != NULL ? tex : data, data_size);
#endif
    }

    return img_dsc;
}

void res_image_free(void *buf)
{
    if (buf == NULL) {
        return;
    }

    // lv_image_cache_drop(buf);

    lv_image_dsc_t *img = (lv_image_dsc_t *)buf;
    if (img->header.flags & LV_IMAGE_FLAGS_ALLOCATED) {
        lv_draw_buf_destroy((lv_draw_buf_t *)buf);
        return;
    }
    if (img->reserved != NULL) {
        /* 只撤销页面侧引用，不直接 free —— 表登记在 GPU 引用计数里，
         * GPU 任务链还在用就由它继续持有（见 res_image_build_linear_tex_tab） */
        jl_bin_user_data_t *ud = (jl_bin_user_data_t *)img->reserved;
        if (ud->tab_file_info.tab != NULL) {
            gui_dyn_release_aux_buf(ud->tab_file_info.tab);
            ud->tab_file_info.tab = NULL;
        }
        lv_free((void *)img->reserved);
        img->reserved = NULL;
    }
    if (img->data != NULL) {
        img->data = NULL;
    }
    lv_free(img);
}

/**********************
 *   STATIC FUNCTIONS
 ***********************/


static uint8_t *parse_image_data(char *buf, uint32_t *data_size, uint32_t *stride)
{
    (void)stride;
    lv_image_dsc_t *src_dsc = (lv_image_dsc_t *)(buf + sizeof(JLBinResource));
    *data_size = src_dsc->data_size;
    uint8_t *data = (uint8_t *)(buf + sizeof(JLBinResource) + sizeof(lv_image_dsc_t));
    return data;
#if 0
    Resource *resource = (Resource *)buf;
    switch (resource->header.res_compress) {
    case COMPRESS_NONE:
        return parse_image_data_bin(buf, data_size, stride);
    case COMPRESS_RLE:
        return parse_image_data_rle(buf, data_size, stride);
    case COMPRESS_ETC2:
        return parse_image_data_etc(buf, data_size, stride);
    default:
        return NULL;
    }
#endif
}
#if 0
static uint8_t *parse_image_data_bin(char *buf, uint32_t *data_size, uint32_t *stride)
{
    Resource *resource = (Resource *)buf;
    lv_image_dsc_t *src_dsc = (lv_image_dsc_t *)(buf + sizeof(ResourceDiskHeader));
    uint8_t *src_data = (uint8_t *)(buf + sizeof(ResourceDiskHeader) + sizeof(lv_image_dsc_t));

    uint8_t *data = NULL;
    uint32_t block = get_image_block(resource->header.nop.image.block, resource->header.res_compress);
    if (block == ENCODE_RAW_BLOCK_8x8 || block == ENCODE_RAW_BLOCK_16x16) {
        uint32 lut_len = 0; //颜色表大小
        if (src_dsc->header.cf == LV_COLOR_FORMAT_I1 ||
            src_dsc->header.cf == LV_COLOR_FORMAT_I2 ||
            src_dsc->header.cf == LV_COLOR_FORMAT_I4 ||
            src_dsc->header.cf == LV_COLOR_FORMAT_I8) {
            lut_len = (1 << lv_color_format_get_bpp(src_dsc->header.cf)) * 4; //bin-Lx 的颜色表一个颜色4字节ARGB8888
        }
        if (src_dsc->data_size < lut_len) {
            return NULL;
        }

        uint32_t bpp = lv_color_format_get_bpp(src_dsc->header.cf); //bpp
        uint8_t *src_img_data = (uint8_t *)src_data + lut_len;  //解压的图片数据是颜色表后面的数据
        int out_size = get_row_size(src_dsc->header.w, bpp) * src_dsc->header.h; //图片数据大小
        data = lv_malloc(out_size + lut_len);
        if (data == NULL) {
            return NULL;
        }

        //复制颜色表
        lv_memcpy(data, src_data, lut_len);

        //解压
        int ret = image_rle_decode(src_dsc->header.w, src_dsc->header.h,
                                   bpp, block,
                                   src_img_data, src_dsc->data_size - lut_len,
                                   data + lut_len, out_size);

        if (ret < 0) {
            lv_free(data);
            return NULL;
        }

        *data_size = out_size + lut_len;
        *stride = get_image_storage_stride(src_dsc->header.w, src_dsc->header.cf);
        return data;
    } else {
        /* 64x1/256x1 的 RAW block 在文件里仍是行优先布局，直接复制即可。 */
        data = lv_malloc(src_dsc->data_size);
        if (data == NULL) {
            return NULL;
        }
        lv_memcpy(data, src_data, src_dsc->data_size);
        *data_size = src_dsc->data_size;
        *stride = src_dsc->header.stride;
        return data;
    }
}

static uint8_t *parse_image_data_rle(char *buf, uint32_t *data_size, uint32_t *stride)
{
    Resource *resource = (Resource *)buf;
    lv_image_dsc_t *src_dsc = (lv_image_dsc_t *)(buf + sizeof(ResourceDiskHeader));
    rle_info_t *rle_info = (rle_info_t *)((uint8_t *)src_dsc + sizeof(lv_image_dsc_t));
    lv_color_format_t cf = src_dsc->header.cf;

    if (src_dsc->data_size < sizeof(rle_info_t)) {
        return NULL;
    }

    if (!is_valid_rle_cf_pair(rle_info->format, cf)) {
        LV_LOG_WARN("Unsupported RLE format/cf pair: format=%u, cf=%u", rle_info->format, cf);
        return NULL;
    }

    uint32_t bpp = lv_color_format_get_bpp(cf);
    if (bpp < 8) {
        return NULL; //颜色位深小于8不支持
    }

    uint32_t block = get_image_block(rle_info->block, resource->header.res_compress);
    uint32_t src_lut_len = 0;
    uint32_t lut_len = 0;
    if (src_dsc->header.cf == LV_COLOR_FORMAT_I8) {
        src_lut_len = (1 << bpp) * get_lut_format_byte_size(rle_info->lut_format); //颜色表大小
        lut_len = (1 << bpp) * 4; //bin-Lx 的颜色表一个颜色4字节
    } else if (src_dsc->header.cf == LV_COLOR_FORMAT_A8) {
        src_lut_len = get_lut_format_byte_size(rle_info->lut_format);
    }

    if (rle_info->lut_addr > src_dsc->data_size ||
        rle_info->addr > src_dsc->data_size ||
        rle_info->lut_addr + src_lut_len > src_dsc->data_size ||
        rle_info->addr + rle_info->len > src_dsc->data_size) {
        LV_LOG_WARN("Invalid RLE payload layout: size=%" LV_PRIu32 ", lut_addr=%" LV_PRIu32 ", lut_len=%" LV_PRIu32
                    ", addr=%" LV_PRIu32 ", len=%" LV_PRIu32,
                    src_dsc->data_size, rle_info->lut_addr, src_lut_len, rle_info->addr, rle_info->len);
        return NULL;
    }

    const uint8_t *lut_data = (const uint8_t *)rle_info + rle_info->lut_addr;
    uint8_t *img_data = (uint8_t *)rle_info + rle_info->addr;
    uint32_t img_data_len = rle_info->len;

    int out_size = get_row_size(src_dsc->header.w, bpp) * src_dsc->header.h; //图片数据大小
    uint8_t *data = lv_malloc(out_size + lut_len);  //颜色表+图片数据
    if (data == NULL) {
        return NULL;
    }

    // 赋值颜色表，根据lut_format将颜色表转为ARGB8888
    if (lut_len > 0) {
        uint32_t lut_cnt = (1 << bpp);
        if (rle_info->lut_format == LUT_FORMAT_ARGB8888) {
            // ARGB8888格式,直接复制
            lv_memcpy(data, lut_data, lut_cnt * 4);
        } else if (rle_info->lut_format == LUT_FORMAT_ARGB8565) {
            // ARGB8565格式转ARGB8888
            for (uint32_t i = 0; i < lut_cnt; i++) {
                // 从RGB565转换到RGB888
                uint16_t rgb = (lut_data[i * 3 + 1] << 8) | lut_data[i * 3];
                data[i * 4] = (rgb & 0x1F) << 3;              // B
                data[i * 4 + 1] = ((rgb >> 5) & 0x3F) << 2;   // G
                data[i * 4 + 2] = ((rgb >> 11) & 0x1F) << 3;  // R
                data[i * 4 + 3] = lut_data[i * 3 + 2];        // A
            }
        } else if (rle_info->lut_format == LUT_FORMAT_RGB888) {
            // RGB888格式转ARGB8888
            for (uint32_t i = 0; i < lut_cnt; i++) {
                data[i * 4] = lut_data[i * 3];          // B
                data[i * 4 + 1] = lut_data[i * 3 + 1];  // G
                data[i * 4 + 2] = lut_data[i * 3 + 2];  // R
                data[i * 4 + 3] = 0xFF;                 // A
            }
        } else if (rle_info->lut_format == LUT_FORMAT_RGB565) {
            // RGB565格式转ARGB8888
            for (uint32_t i = 0; i < lut_cnt; i++) {
                uint16_t rgb = (lut_data[i * 2 + 1] << 8) | lut_data[i * 2];
                data[i * 4 + 0] = (rgb & 0x1F) << 3;          // B
                data[i * 4 + 1] = ((rgb >> 5) & 0x3F) << 2;   // G
                data[i * 4 + 2] = ((rgb >> 11) & 0x1F) << 3;  // R
                data[i * 4 + 3] = 0xFF;                       // A
            }
        }
    }

    int ret = image_rle_decode(src_dsc->header.w, src_dsc->header.h,
                               bpp, block,
                               img_data, img_data_len,
                               data + lut_len, out_size);

    if (ret < 0) {
        lv_free(data);
        return NULL;
    }

    *data_size = out_size + lut_len;
    *stride = get_image_storage_stride(src_dsc->header.w, src_dsc->header.cf);
    return data;
}

static uint8_t *parse_image_data_etc(char *buf, uint32_t *data_size, uint32_t *stride)
{
    lv_image_dsc_t *src_dsc = (lv_image_dsc_t *)(buf + sizeof(ResourceDiskHeader));
    c2_info_t *etc_info = (c2_info_t *)((uint8_t *)src_dsc + sizeof(lv_image_dsc_t));
    lv_color_format_t cf = src_dsc->header.cf;

    // 检查支持的格式
    if (etc_info->format != JLDMA2D_FORMAT_ARGB8888 &&
        etc_info->format != JLDMA2D_FORMAT_RGB888 &&
        etc_info->format != JLDMA2D_FORMAT_A8) {
        return NULL;
    }

    if (!is_valid_etc_cf_pair(etc_info->format, cf)) {
        LV_LOG_WARN("Unsupported ETC2 format/cf pair: format=%u, cf=%u", etc_info->format, cf);
        return NULL;
    }

    uint32_t bpp = lv_color_format_get_bpp(cf);
    if (bpp == 0 || (LV_COLOR_DEPTH < 16 && bpp > 8)) {
        return NULL;
    }

    uint32_t width = etc_info->width;
    uint32_t height = etc_info->height;
    uint32_t in_size = 0;
    uint32_t out_size = 0;
    uint8_t *img = NULL;
    uint8_t *alpha = NULL;
    uint8_t *data = NULL;
    int32_t etc2_format = ETC2PACKAGE_RGBA_NO_MIPMAPS;

    // 根据格式分配内存和设置参数
    if (etc_info->format == JLDMA2D_FORMAT_ARGB8888) {
        etc2_format = ETC2PACKAGE_RGBA_NO_MIPMAPS;
        in_size = etc_info->img_width * etc_info->img_height * 4;
        out_size = width * height * 4;
        img = lv_malloc(out_size);
        alpha = lv_malloc(out_size);
        if (!img || !alpha) {
            goto error_handler;
        }
    } else if (etc_info->format == JLDMA2D_FORMAT_RGB888) {
        etc2_format = ETC2PACKAGE_RGB_NO_MIPMAPS;
        in_size = etc_info->img_width * etc_info->img_height * 3;
        out_size = width * height * 3;
        img = lv_malloc(out_size);
        if (!img) {
            goto error_handler;
        }
    } else if (etc_info->format == JLDMA2D_FORMAT_A8) {
        etc2_format = ETC2PACKAGE_A8_NO_MIPMAPS;
        in_size = etc_info->img_width * etc_info->img_height;
        out_size = width * height;
        alpha = lv_malloc(out_size);
        if (!alpha) {
            goto error_handler;
        }
    }

    // 解压缩ETC2数据
    uint8_t *etc_data = (uint8_t *)etc_info + sizeof(c2_info_t);
    int32_t ret = ETC2UnCompressRawData(etc_data, in_size, width, height, etc2_format, img, alpha);
    if (ret < 0) {
        goto error_handler;
    }

    // 根据lvgl的format，重新构建data
    if (etc_info->format == JLDMA2D_FORMAT_ARGB8888) {
        uint32_t data_size_bytes = width * height * 4;
        data = lv_malloc(data_size_bytes);
        if (!data) {
            goto error_handler;
        }

        for (uint32_t i = 0; i < width * height; i++) {
            data[i * 4] = img[i * 3 + 2];        // B
            data[i * 4 + 1] = img[i * 3 + 1];    // G
            data[i * 4 + 2] = img[i * 3];        // R
            data[i * 4 + 3] = alpha[i];          // A
        }
        *data_size = data_size_bytes;
    } else if (etc_info->format == JLDMA2D_FORMAT_RGB888) {
        uint32_t data_size_bytes = width * height * 3;
        data = lv_malloc(data_size_bytes);
        if (!data) {
            goto error_handler;
        }

        for (uint32_t i = 0; i < width * height; i++) {
            data[i * 3] = img[i * 3 + 2];        // B
            data[i * 3 + 1] = img[i * 3 + 1];    // G
            data[i * 3 + 2] = img[i * 3];        // R
        }
        *data_size = data_size_bytes;
    } else if (etc_info->format == JLDMA2D_FORMAT_A8) {
        data = alpha;
        *data_size = out_size;
        alpha = NULL; // 防止被释放
    }

    *stride = get_image_storage_stride(width, cf);

    lv_free(img);
    lv_free(alpha);
    return data;

error_handler:
    lv_free(img);
    lv_free(alpha);
    lv_free(data);
    return NULL;
}

// 根据block和压缩类型，获取image_rle_decode的block参数
static uint32_t get_image_block(uint32_t block, uint32_t compress_type)
{
    if (compress_type == COMPRESS_RLE) {
        if (block == RLE_BLOCK_8x8) {
            return ENCODE_RLE_BLOCK_8x8;

        } else if (block == RLE_BLOCK_16x16) {
            return ENCODE_RLE_BLOCK_16x16;
        } else if (block == RLE_BLOCK_64x1) {
            return ENCODE_RLE_BLOCK_64x1;
        } else if (block == RLE_BLOCK_256x1) {
            return ENCODE_RLE_BLOCK_256x1;
        }
    } else if (compress_type == COMPRESS_NONE) {
        if (block == RAW_BLOCK_8x8) {
            return ENCODE_RAW_BLOCK_8x8;
        } else if (block == RAW_BLOCK_16x16) {
            return ENCODE_RAW_BLOCK_16x16;
        } else if (block == RAW_BLOCK_64x1) {
            return ENCODE_RAW_BLOCK_64x1;
        } else if (block == RAW_BLOCK_256x1) {
            return ENCODE_RAW_BLOCK_256x1;
        }
    }
    return block;
}

// 获取不同颜色格式占用的字节数
static uint32_t get_lut_format_byte_size(LutFormat format)
{
    switch (format) {
    case LUT_FORMAT_ARGB8888:
        return 4;
    case LUT_FORMAT_ARGB8565:
    case LUT_FORMAT_RGB888:
        return 3;
    case LUT_FORMAT_RGB565:
        return 2;
    default:
        return 0;
    }
}

// 获取每行字节数
static uint32_t get_row_size(uint32_t width, uint32_t bpp)
{
    return ((width * bpp) + 7) / 8;
}

static uint32_t get_image_storage_stride(uint32_t width, lv_color_format_t cf)
{
    if (cf == LV_COLOR_FORMAT_RGB565A8) {
        return width * 2;
    }

    return get_row_size(width, lv_color_format_get_bpp(cf));
}

static bool is_valid_rle_cf_pair(uint16_t rle_format, lv_color_format_t cf)
{
    switch (rle_format) {
    case JLDMA2D_FORMAT_ARGB8888:
        return cf == LV_COLOR_FORMAT_ARGB8888;
    case JLDMA2D_FORMAT_ARGB8565:
        return cf == LV_COLOR_FORMAT_ARGB8565;
    case JLDMA2D_FORMAT_RGB888:
        return cf == LV_COLOR_FORMAT_RGB888;
    case JLDMA2D_FORMAT_RGB565:
        return cf == LV_COLOR_FORMAT_RGB565;
    case JLDMA2D_FORMAT_L8:
        return cf == LV_COLOR_FORMAT_I8;
    case JLDMA2D_FORMAT_A8:
        return cf == LV_COLOR_FORMAT_A8;
    default:
        return false;
    }
}

static bool is_valid_etc_cf_pair(uint16_t etc_format, lv_color_format_t cf)
{
    switch (etc_format) {
    case JLDMA2D_FORMAT_ARGB8888:
        return cf == LV_COLOR_FORMAT_ARGB8888;
    case JLDMA2D_FORMAT_RGB888:
        return cf == LV_COLOR_FORMAT_RGB888;
    case JLDMA2D_FORMAT_A8:
        return cf == LV_COLOR_FORMAT_A8;
    default:
        return false;
    }
}
#endif //0

#endif /*LV_USE_GUI_PARSE_DYN*/
