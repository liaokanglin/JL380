#ifndef  __EFUSE_H__
#define  __EFUSE_H__

#define CHIP_VERSION_A      0x00
#define CHIP_VERSION_B      0x01
#define CHIP_VERSION_C      0x02

typedef struct {
    u32 k;
    u32 offset;
    u16 iovdd_vol;      //烧写时IOVDD电压, 单位mV
} ocp_trim_info_t;

/**************************************************************************************************
  efuse maskrom启动配置
  确认人：driver-maskrom
  确认日期（有日期则为已确认）：
  备注：
**************************************************************************************************/
u8 efuse_get_msys_efusee_block_en();

u8 efuse_get_mclr_en();
u8 efuse_get_pin_reset_en();
u8 efuse_get_fast_up();
u8 efuse_get_sfc_startup_sel();
u8 efuse_get_flash_reset();
u8 efuse_get_flash_io_select();
u8 efuse_get_safe_startup();
u8 efuse_get_maskrom_pu_clk_sel();

u8 efuse_get_vbg_act();
u8 efuse_get_lvd_bg_trim();
u8 efuse_get_mvbg_lev();
u8 efuse_get_en_wvbg_lev();
u8 efuse_get_x32k_dis();

void efuse_init();

/**************************************************************************************************
  efuse SDK功能控制
  确认人：app
  确认日期（有日期则为已确认）：
  备注：
**************************************************************************************************/
u32 get_chip_version();
u32 get_chip_hw_version();
u8 efuse_get_efuse_version();

u8 efuse_get_cp_pass();
u8 efuse_get_ft_pass();

u32 efuse_get_chip_id();
u16 get_chip_id();

u8 efuse_get_lvd_act();
u8 efuse_get_vddio_lvd_lev();
u8 efuse_get_vio_act();
u8 efuse_get_vddio_lev();

u8 efuse_get_dcvdd_ovp_dis();
u8 efuse_get_dcvdd_ovp_flt_sel();
u8 efuse_get_dcvdd_ovp_s();

void efuse_test();

u16 efuse_get_io_pu_200k(void);
u16 efuse_get_io_pu_10k(void);
u16 efuse_get_io1_pu_200k(void);
u16 efuse_get_io1_pu_10k(void);
u32 efuse_get_ntc_io_pu_200k_ohm(u32 io);
u32 efuse_get_ntc_io_pu_ohm(u32 io);
u32 efuse_get_io_pu_10k_resistance_ohm(void);
u32 efuse_get_io1_pu_10k_resistance_ohm(void);

/**************************************************************************************************
  efuse 时钟模块使用
  确认人：driver-clock
  确认日期（有日期则为已确认）：
  备注：
**************************************************************************************************/
u8 efuse_get_xosc_pin_mode();
u8 efuse_get_usb_upgrade_mode();
u8 efuse_get_xosc_ext_init();
u8 efuse_get_xosc_adaptive_low_power();
u8 efuse_get_xosc_ldo();
u8 efuse_get_ctrim_act();
u8 efuse_get_tfll_act();
u8 efuse_get_pll_vco_caps();
u8 efuse_get_pll_ldo11a_s();
u8 efuse_get_usbpll_vco_caps();
u8 efuse_get_usbpll_ldo11a_s();
u8 efuse_get_psrampll_vco_caps();
u8 efuse_get_psrampll_ldo11a_s();
u8 efuse_get_fll_res_s();
u8 efuse_get_fll_vr11_s();
u8 efuse_get_fll_cap_s();
u8 efuse_get_hstx_res();
u8 efuse_get_mipipll_vco_caps();
u8 efuse_get_mipipll_ldo11a_s();
u8 efuse_get_flash_pwr_sel();

/**************************************************************************************************
  efuse 低功耗模块使用
  确认人：driver-lowpower
  确认日期（有日期则为已确认）：
  备注：
**************************************************************************************************/
u8 efuse_get_wvdd_level_trim();
u8 efuse_get_wvdd_level_sel();
u8 efuse_get_vpwr_det_vrefs();
u8 efuse_get_vpwr_det_hyst();
u8 efuse_get_dcdc18_vp17_vol_trim();
u8 efuse_get_dcdc12_vp17_vol_trim();

/**************************************************************************************************
  efuse gpadc模块使用
  确认人：driver-gpadc
  确认日期（有日期则为已确认）：
  备注：
**************************************************************************************************/
u32 efuse_get_gpadc_vbg_trim();
u32 efuse_get_vbat_3700();
u32 efuse_get_vbat_trim_iovdd_voltage(void);
u8 efuse_get_res_current_trim();
#define IO_2P5V_TRIM_CAL_MV     2500
#define IO_2P5V_TRIM_CAL_IOVDD_MV   3300
u32 efuse_get_io_2p5v_ref();
const ocp_trim_info_t *efuse_get_ocp_trim_info();

/**************************************************************************************************
  efuse 充电模块使用
  确认人：charge
  确认日期（有日期则为已确认）：
  备注：
**************************************************************************************************/
u8 efuse_get_tchg_act();
u8 efuse_get_vbat_trim_4p2(void);
u8 efuse_get_vbat_trim_4p4(void);
u8 efuse_get_charge_cur_trim(void);
u8 efuse_get_chg_ft_act();

/**************************************************************************************************
  efuse 音频模块使用
  确认人：media
  确认日期（有日期则为已确认）：
  备注：
**************************************************************************************************/
u8 efuse_get_audio_bg();
u8 efuse_get_vad_en();
u8 efuse_get_vad_bg();
u8 efuse_get_atrim_act();
u8 efuse_get_htrim_act();
u8 efuse_get_vbg_ft_act();
u8 efuse_get_mvbg_trim_ft();


/**************************************************************************************************
  efuse 蓝牙模块使用
  确认人：bt
  确认日期（有日期则为已确认）：
  备注：
**************************************************************************************************/
u8 efuse_get_bttx_pwr_trim();

#endif  /*EFUSE_H*/
