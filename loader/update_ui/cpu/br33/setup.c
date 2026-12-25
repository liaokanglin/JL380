// *INDENT-OFF*
// ==================================================================
// loader(loader_ui) 不独立运行: 由主系统(host)加载后直接经 .api_tab
// (ui_entry.c 的 user_api_ins) 调用, 不需要 _start/startup 等入口。
// 原 setup.c 中的独立启动引导(setup_arch/system_main/system_start/
// app_main/cpu1_*/usb_pll/cache·maskrom init 等) 已全部裁减。
// 此处仅保留被 ui_entry 调用链实际使用到的运行期接口:
//   - eva_init_code() / eva_clock_init(): board_init() 里初始化显示
//     (EVA) 引擎时钟与总线映射;
//   - cpu_assert_debug(): ASSERT()/assert_printf 的断言死机处理。
// ==================================================================
#include "asm/includes.h"
#include "system/includes.h"
#include "app_config.h"
#include "sdk_config.h"

#include "asm/eva_sfr.h"
#include "asm/eva_rocache.h"

void cpu_assert_debug()
{
#if 1//CONFIG_DEBUG_ENABLE
    log_flush();
    local_irq_disable();
    while (1);
#else
    P3_PCNT_SET0 = 0xac;
    cpu_reset();
#endif
}

void eva_clock_init(void)
{

    SFR(JL_VDOCOM->EVA_CON, 0, 4, 1);
    SFR(JL_VDOCOM->EVA_CON, 9, 1, 1);
    SFR(JL_VDOCOM->EVA_CON, 10, 1, 1);
    SFR(JL_IOMC->VDO_IOMC, 1, 2, 2);
}

void eva_init_code(void)
{
#if (defined TCFG_UI_ENABLE &&  TCFG_UI_ENABLE) || (defined TCFG_VIDEO0_ENABLE && TCFG_VIDEO0_ENABLE)
    //eva init code
    eva_clock_init();
    EcuInitial(); //eva cache init

    //==========================================
    //      x2c setting
    //==========================================
    //  x2c ch0
    //**************************
#define xchid 0
    x2c_rmst_cfg(RID_GPU_INST, xchid, 0);
    x2c_rmst_cfg(RID_GPU_TEXT, xchid, 0);
    x2c_wmst_cfg(WID_DMM, xchid, 0);
    x2c_rmst_cfg(RID_DMM, xchid, 0);
    x2c_rmst_cfg(RID_DBI, xchid, 0);
#undef xchid

    //  x2c ch1
    //**************************
#define xchid 1
    x2c_rmst_cfg(RID_REP, xchid, 0);
    x2c_rmst_cfg(RID_GXDEC, xchid, 0);
    x2c_rmst_cfg(RID_GPU_MASK, xchid, 0);
    x2c_rmst_cfg(RID_GPU_RDMA, xchid, 0);
#undef xchid

    //  x2c ch2
    //**************************
#define xchid 2
    x2c_wmst_cfg(WID_JPG, xchid, 0);
    x2c_rmst_cfg(RID_JPG, xchid, 0);
    x2c_wmst_cfg(WID_JXENC, xchid, 0);
    x2c_wmst_cfg(WID_GPU_WDMA, xchid, 0);
#undef xchid

    //  x2c ch3
    //**************************
#define xchid 3
    x2c_wmst_cfg(WID_GXDMA, xchid, 0);
    x2c_rmst_cfg(RID_GXDMA, xchid, 0);
    x2c_wmst_cfg(WID_IMC_DST0, xchid, 0);
    x2c_wmst_cfg(WID_IMC_DST1, xchid, 0);
    x2c_rmst_cfg(RID_IMC_OSD0, xchid, 0);
#undef xchid

    //==========================================
    //      x2a write setting
    //==========================================
    //  x2a write ch0
    //**************************
#define xchid 0
    x2a_wmst_cfg(WID_IMC_DST0, xchid, 0);
    x2a_wmst_cfg(WID_JPG, xchid, 0);
    x2a_wmst_cfg(WID_GPU_WDMA, xchid, 0);
#undef xchid

    //  x2a write ch1
    //**************************
#define xchid 1
    x2a_wmst_cfg(WID_IMC_DST1, xchid, 0);
    x2a_wmst_cfg(WID_JXENC, xchid, 0);
    x2a_wmst_cfg(WID_GXDMA, xchid, 0);
    x2a_wmst_cfg(WID_DMM, xchid, 0);
#undef xchid

    //==========================================
    //      x2a read setting
    //==========================================
    //  x2a read ch0
    //**************************
#define xchid 0
    x2a_rmst_cfg(RID_REP, xchid, 0);
    x2a_rmst_cfg(RID_IMC_OSD0, xchid, 0);
    x2a_rmst_cfg(RID_JPG, xchid, 0);
#undef xchid

    //  x2a read ch1
    //**************************
#define xchid 1
    x2a_rmst_cfg(RID_GPU_INST, xchid, 0);
    x2a_rmst_cfg(RID_GPU_TEXT, xchid, 0);
    x2a_rmst_cfg(RID_GPU_MASK, xchid, 0);
    x2a_rmst_cfg(RID_GPU_RDMA, xchid, 0);
    x2a_rmst_cfg(RID_GXDEC, xchid, 0);
    x2a_rmst_cfg(RID_GXDMA, xchid, 0);
    x2a_rmst_cfg(RID_DMM, xchid, 0);
    x2a_rmst_cfg(RID_DBI, xchid, 0);
#undef xchid
#endif
}
