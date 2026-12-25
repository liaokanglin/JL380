#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".lib_video_config.data.bss")
#pragma data_seg(".lib_video_config.data")
#pragma const_seg(".lib_video_config.text.const")
#pragma code_seg(".lib_video_config.text")
#endif

#include "system/includes.h"
#include "app_config.h"

#define LOG_TAG_CONST     CONFIG
#define LOG_TAG     "[LIB_CONFIG]"
#include "debug.h"

#if (TCFG_DVDD_POWER_MODE == CLOCK_DVDD_POWER_SELF)
#if (TCFG_SUB_CASE_TYPE != SUB_CASE_TYPE_DASHBOARD)
int vdo_eva_clock = 192 * MHz;
#endif
#endif

//================================================//
//        		  ISC 模块 变量控制				  //
//================================================//
const u8 g_isc_keep_open = 1;   //isc摄像头保持打开变量
const u8 config_isc_frame_st_ie = 0;
const u8 config_isc_frame_ed_ie = 0;
const u8 config_isc_line_st_ie = 0;
const u8 config_isc_line_ed_ie = 0;

//================================================//
//        		  IMC 模块 变量控制				  //
//================================================//
const u8 config_imc_line_dst_ie = 0;
const u8 config_imc_frame_dst_ie = 1;

//================================================//
//        		  JPG 模块 变量控制				  //
//================================================//
const u8 g_dynamic_huffman_en = 0;  //使能动态huffman编码功能
const u8 g_jpg_abr_en = 1;  //使能动态码流

//============================================================//
//          VIDEO驱动 内存是否使用psram
//============================================================//
#if TCFG_PSRAM_DEV_ENABLE
const int config_video_malloc_use_psram = 1;
#else
const int config_video_malloc_use_psram = 0;
#endif

/*
 * Dashboard: MPI 的大块缓冲(离线 YUV 帧、VENC 码流池、编码缓冲)走 PSRAM 堆。
 * 该方案 1MB 的 SRAM 物理池基本被 1024x600 UI 占满, 单个 512KB 录像码流池
 * 无法在 SRAM 中放下; 本产品没有注册自定义 OUTSIDE 分配器, 若保持为 1
 * 会退化为 malloc()(SRAM)。
 */
#if (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_DASHBOARD)
const int config_video_malloc_use_outside = 0;
#else
const int config_video_malloc_use_outside = 1;
#endif


//               verb   debug   info  warn  error char
//================================================//
//        		  JPG 模块打印				      //
//================================================//
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, JPEG)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, JPEG_HAL)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, JPEG_ENCODE)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, JPEG_DECODE)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, JPEG_GXDEC)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, JPEG_ABR)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, JPEG_HUFFMAN)


REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, NCHENC_HAL)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, JPEG_NCH)

REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, JXENC_HAL)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, JPEG_JX)

REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, REP_HAL)

REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, VBUS_HAL)

REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, ISC_HAL)

REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, IMC_HAL)

REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, FB_MEM)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, FB_LCD)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, FB_COMB)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, FB_MANAGER)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, FB_DEV)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, FB_VIR)

//================================================//
//        	   VSTREAM 传输模块打印			      //
//================================================//
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, TRUE, VSTREAM_RECEIVER)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, TRUE, VSTREAM_SENDER)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, TRUE, KWT_VIDEO)

//================================================//
//        	  视频播放器打印				      //
//  debug 置 TRUE 才输出运行细节（解复用/送帧/上屏）  //
//================================================//
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, VIDEO_MP4)
REGISTER_LOG_TAG(FALSE, FALSE, TRUE, TRUE, TRUE, FALSE, VIDEO_ANI)

