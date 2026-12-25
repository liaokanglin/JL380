












  _SFC_MEMORY_START_ADDR = ABSOLUTE(0x8000000);
  _SFC_MEMORY_END_ADDR = ABSOLUTE(0xfffffff);
  _SFC_MEMORY_CACHE_SIZE = ABSOLUTE(0x20000000);
  _SFC_MMU_START_ADDR = ABSOLUTE(0x6000000);
  _SFC_MMU_SIZE = ABSOLUTE(0x2000000);
  jlfs_image_head = ABSOLUTE(0x7e5ff10);
  _MASK_ROM_ADDR = ABSOLUTE(0x7eb8000);
  _MASK_ROM_END = ABSOLUTE(0x7ec0000);
  flash_context = ABSOLUTE(0x7e5ff70);
  tzflash_cpu2flash_addr = ABSOLUTE(0x7ebfe7c);
  tzflash_flash2cpu_addr = ABSOLUTE(0x7ebfe80);
  tzflash_write_reg = ABSOLUTE(0x7ebfe84);
  tzflash_read_reg = ABSOLUTE(0x7ebfe88);
  tzflash_update_reg = ABSOLUTE(0x7ebfe8c);
  tzflash_read = ABSOLUTE(0x7ebfe90);
  tzflash_write_rom = ABSOLUTE(0x7ebfe94);
  tzflash_erase_rom = ABSOLUTE(0x7ebfe98);
  tzflash_erase_zone_rom = ABSOLUTE(0x7ebfe9c);
  tzflash_spi_init = ABSOLUTE(0x7ebfea0);
  tzflash_sfc_init = ABSOLUTE(0x7ebfea4);
  tzflash_ioctl_rom = ABSOLUTE(0x7ebfea8);
  tzflash_sfc_reinit = ABSOLUTE(0x7ebfeac);
  boot_mmu_init = ABSOLUTE(0x7ebfeb0);
  run_app = ABSOLUTE(0x7ebfeb4);
  app_version_check = ABSOLUTE(0x7ebfeb8);
  sdk_chip_key_verify_v2 = ABSOLUTE(0x7ebfebc);
  jl_sm_decrypt = ABSOLUTE(0x7ebfec0);
  crc16_xmodem_rom = ABSOLUTE(0x7ebfec4);
  __local_irq_enable = ABSOLUTE(0x7ebfec8);
  __local_irq_disable = ABSOLUTE(0x7ebfecc);
  request_irq_rom = ABSOLUTE(0x7ebfed0);
  lp_signature_set = ABSOLUTE(0x7ebfed4);
  memcpy = ABSOLUTE(0x7ebfed8);
  memmove = ABSOLUTE(0x7ebfedc);
  memcmp = ABSOLUTE(0x7ebfee0);
  memset = ABSOLUTE(0x7ebfee4);
  memchr = ABSOLUTE(0x7ebfee8);
  strcmp = ABSOLUTE(0x7ebfeec);
  strchr = ABSOLUTE(0x7ebfef0);
  strncpy = ABSOLUTE(0x7ebfef4);
  strlen = ABSOLUTE(0x7ebfef8);
  strcpy = ABSOLUTE(0x7ebfefc);
  strncmp = ABSOLUTE(0x7ebff00);
  strstr = ABSOLUTE(0x7ebff04);
  strrchr = ABSOLUTE(0x7ebff08);
  strcat = ABSOLUTE(0x7ebff0c);
  msys_soar_ram_pdown_poff_enter = ABSOLUTE(0x7ebff10);
  msys_soar_ram_pdown_poff_exit = ABSOLUTE(0x7ebff14);
  msys_ram_share_ctl = ABSOLUTE(0x7ebff18);
  msys_idle = ABSOLUTE(0x7ebff1c);
  msys_standby = ABSOLUTE(0x7ebff20);
  msys_sleep = ABSOLUTE(0x7ebff24);
  ic_usbpll_init = ABSOLUTE(0x7ebff28);
  sfc_suspend = ABSOLUTE(0x7ebff2c);
  sfc_resume = ABSOLUTE(0x7ebff30);
  sfc_drop_cache = ABSOLUTE(0x7ebff34);
  DcuEnable = ABSOLUTE(0x7ebff38);
  DcuInitial = ABSOLUTE(0x7ebff3c);
  DcuFlushinvAll = ABSOLUTE(0x7ebff40);
  DcuWaitIdle = ABSOLUTE(0x7ebff44);
  DcuSetWayNum = ABSOLUTE(0x7ebff48);
  DcuDisable = ABSOLUTE(0x7ebff4c);
  DcuPfetchRegion = ABSOLUTE(0x7ebff50);
  IcuEnable = ABSOLUTE(0x7ebff54);
  IcuInitial = ABSOLUTE(0x7ebff58);
  IcuFlushinvAll = ABSOLUTE(0x7ebff5c);
  IcuWaitIdle = ABSOLUTE(0x7ebff60);
  IcuSetWayNum = ABSOLUTE(0x7ebff64);
  IcuDisable = ABSOLUTE(0x7ebff68);
  IcuPfetchRegion = ABSOLUTE(0x7ebff6c);
  IcuLockRegion = ABSOLUTE(0x7ebff70);
  chip_crc16_rom = ABSOLUTE(0x7ebff74);
  CrcDecode_rom = ABSOLUTE(0x7ebff78);
  mask_init = ABSOLUTE(0x7ebff7c);
  mask_export_bss_ram_clear = ABSOLUTE(0x7ebff80);
  wdt_clear = ABSOLUTE(0x7ebff84);
  nvram_set_boot_param_with_args = ABSOLUTE(0x7ebff88);
  set_app_version_select_rules = ABSOLUTE(0x7ebff8c);
  chip_reset = ABSOLUTE(0x7ebff90);
  flash_poweron = ABSOLUTE(0x7ebff94);
  flash_poweron_base = ABSOLUTE(0x7ebff98);
  flash_poweroff = ABSOLUTE(0x7ebff9c);
  flash_poweroff_base = ABSOLUTE(0x7ebffa0);
  spi_io_mount = ABSOLUTE(0x7ebffa4);
  spi_io_unmount = ABSOLUTE(0x7ebffa8);
  get_sfc_data_width = ABSOLUTE(0x7ebffac);
  spi_port_io_init = ABSOLUTE(0x7ebffb0);
  spi_port_io_uninit = ABSOLUTE(0x7ebffb4);
  usb_slave_mode = ABSOLUTE(0x7ebffb8);
  rom_uart_up_io = ABSOLUTE(0x7e5ff0d);
  set_vpwr_det_4p2v_en = ABSOLUTE(0x7ebffbc);
  doe = ABSOLUTE(0x7ebffc0);
  _PVK_EFUSE_READ = ABSOLUTE(0x7ebffc4);
  l1i_lock = ABSOLUTE(0x7e5ffa8);
  dcu_lock = ABSOLUTE(0x7e5ffa9);
  ecc_secp256r1_verify = ABSOLUTE(0x7ebffc8);
  ecc_verify_with_sha256 = ABSOLUTE(0x7ebffcc);
  sha256_digest = ABSOLUTE(0x7ebffd0);
  sha256_init = ABSOLUTE(0x7ebffd4);
  sha256_update = ABSOLUTE(0x7ebffd8);
  sha256_finish = ABSOLUTE(0x7ebffdc);
  aes_set_encrypt_key = ABSOLUTE(0x7ebffe0);
  aes_set_decrypt_key = ABSOLUTE(0x7ebffe4);
  aes_encrypt = ABSOLUTE(0x7ebffe8);
  aes_decrypt = ABSOLUTE(0x7ebffec);
  aes_cbc_encrypt = ABSOLUTE(0x7ebfff0);
  aes_cbc_decrypt = ABSOLUTE(0x7ebfff4);
  aes_safe_cbc_encrypt = ABSOLUTE(0x7ebfff8);
  aes_safe_cbc_decrypt = ABSOLUTE(0x7ebfffc);
  _IRQ_MEM_ADDR = ABSOLUTE(0x7fe1e00);
  _RAM_LIMIT_L = ABSOLUTE(0x7ec0000);
  _RAM_LIMIT_H = ABSOLUTE(0x7fc0000);
  _MASK_USED_MEM_END = ABSOLUTE(0x7fbfdc4);
  _MASK_EXPORT_MEM_BEGIN = ABSOLUTE(0x7e5fec0);
  _MASK_EXPORT_MEM_SIZE = ABSOLUTE(0x10a);
  _UBOOT_LOADER_RAM_START = ABSOLUTE(0x7ec0000);
  _UBOOT_LOADER_RAM_END = ABSOLUTE(0x7fbf300);
  _UBOOT_LOADER_RAM_SIZE = ABSOLUTE(0xff300);
  g_boot_soft_flag = ABSOLUTE(0x7e5fec4);
  irq_lock_cnt = ABSOLUTE(0x7e5ff9c);
  efuse_page0 = ABSOLUTE(0x7e5ff4c);
  efuse_page1 = ABSOLUTE(0x7e5ff50);
  efuse_page2 = ABSOLUTE(0x7e5ff54);
  efuse_page3 = ABSOLUTE(0x7e5ff58);
  msysefuse_page0 = ABSOLUTE(0x7e5ff5c);
  msysefuse_page1 = ABSOLUTE(0x7e5ff60);
  msysefuse_page2 = ABSOLUTE(0x7e5ff64);
  msysefuse_page3 = ABSOLUTE(0x7e5ff68);
  msysefuse_page4 = ABSOLUTE(0x7e5ff6c);
  nvram_list = ABSOLUTE(0x7e5fee8);
  exception_irq_handler = ABSOLUTE(0x7eb8004);




EXTERN(
_start








g_mpi_vi_bind_ops
g_mpi_vdec_bind_ops
g_mpi_vpss_bind_ops
g_mpi_vo_bind_ops
g_mpi_venc_bind_ops



gain_node_adapter
sdk_bt_irq_handle



p2bt_irq_handler
source_node_adapter
decoder_node_adapter

sine_dec_plug
pcm_dec_plug



tone_file_plug


ring_file_plug


key_tone_file_plug







mixer_node_adapter
dac_node_adapter






clk_sync_node_adapter
resample_node_adapter
bt_audio_sync_node_adapter



adc_file_plug
sbc_decoder_sw_plug




msbc_decoder_sw_plug
msbc_encoder_plug
cvsd_decoder_plug
sbc_encoder_soft_plug



cvsd_encoder_plug
wav_package



pcm_encoder_plug
wdrc_node_adapter
noisegate_node_adapter
vocal_remover_node_adapter







eq_node_adapter



gain_node_adapter
cvp_node_adapter







g729_dec_plug
fat_vfs_ops







fat_sdfile_fat_ops
sdfile_resfile_ops


sdfile_vfs_ops

ex_sdfile_vfs_ops
channel_expander_node_adapter



channel_merge_node_adapter
packager_adapter



write_file_adapter
fade_node_adapter
limiter_node_adapter
a2dp_1sbc_codec_private
sdfile_resfile_ops

sdfile_vfs_ops


fb_dev_ops
fb_out_dev_ops



);

SRAM_ACTUAL_BEG = _RAM_LIMIT_L + 0;
SRAM_ACTUAL_SIZE = 0x100000 - 0;

UPDATA_SIZE = 0x200;


UPDATA_BEG = (SRAM_ACTUAL_BEG + SRAM_ACTUAL_SIZE) - UPDATA_SIZE;
UPDATA_BREDR_BASE_BEG = 0x4000000;

RAM_LIMIT_L = SRAM_ACTUAL_BEG;
RAM_LIMIT_H = UPDATA_BEG;
PHY_RAM_SIZE = RAM_LIMIT_H - RAM_LIMIT_L;


ISR_BASE = _IRQ_MEM_ADDR;
ROM_RAM_SIZE = _MASK_EXPORT_MEM_SIZE;
ROM_RAM_BEG = _MASK_EXPORT_MEM_BEGIN;

RAM0_BEG = RAM_LIMIT_L;
RAM0_END = RAM_LIMIT_H;
RAM0_SIZE = RAM0_END - RAM0_BEG;

RAM1_BEG = RAM_LIMIT_L;
RAM1_END = RAM0_BEG;
RAM1_SIZE = RAM1_END - RAM1_BEG;


CODE_ENTRY_BEG = 0x8000100;
CODE_ENTRY_SIZE = 8;
PMC_CODE_BEG = CODE_ENTRY_BEG + CODE_ENTRY_SIZE;
PMC_CODE_SIZE = 0x20000;
CODE_BEG = PMC_CODE_BEG + PMC_CODE_SIZE;
CODE_SIZE = 0x1000000 - CODE_ENTRY_SIZE - PMC_CODE_SIZE;

PSRAM_BEGIN = 0x14000000;
FREE_DACHE_WAY = 0;
FREE_IACHE_WAY = 0;
DCACHE_RAM_SIZE = 0;
ICACHE_RAM_SIZE = 0;
PSRAM_SIZE = 0x800000;


PSRAM_END = PSRAM_BEGIN + PSRAM_SIZE;




MEMORY
{
 code_entry(rx) : ORIGIN = CODE_ENTRY_BEG, LENGTH = CODE_ENTRY_SIZE
 code0(rx) : ORIGIN = CODE_BEG, LENGTH = CODE_SIZE
 ram0(rwx) : ORIGIN = RAM0_BEG, LENGTH = RAM0_SIZE




    psram(rwx) : ORIGIN = PSRAM_BEGIN, LENGTH = PSRAM_SIZE
    dcache_ram(rw) : ORIGIN = 0x7D70000+((4-FREE_DACHE_WAY)*8K), LENGTH = DCACHE_RAM_SIZE
    icache_ram(rw) : ORIGIN = 0x7DC0000+((4-FREE_IACHE_WAY)*8K), LENGTH = ICACHE_RAM_SIZE
}


ENTRY(_start1)

SECTIONS
{
    . = ORIGIN(ram0);


    .mmu_tlb ALIGN(0x4000):
    {
        *(.mmu_tlb_segment);
        _mmu_tlb_begin = .;
        . = . + ((2 * 1024 * 1024) / 256) * 2;
        _mmu_tlb_end = .;
    } > ram0

 .boot_info ALIGN(32):
 {
        *(.boot_info)
        . = ALIGN(256);

        . = ALIGN(4);
 } > ram0

 .irq_stack ALIGN(32):
    {
        _cpu0_sstack_begin = .;
        *(.cpu0_stack)
        _cpu0_sstack_end = .;
  . = ALIGN(4);

        _cpu1_sstack_begin = .;
        *(.cpu1_stack)
        _cpu1_sstack_end = .;
  . = ALIGN(4);

    } > ram0







 .bss ALIGN(32):SUBALIGN(4)
    {
        . = ALIGN(4);


        . = ALIGN(4);
        *(.bss)

        . = ALIGN(4);
        *(.volatile_ram)

  *(.btstack_pool)

        *(.mem_heap)



        . = ALIGN(4);
  lp_data_save_bss_begin = .;
        *(.power_driver.data.bss.overlay)

  lp_data_save_bss_src_end = .;
  . = (lp_data_save_bss_begin + 4800);

  lp_data_save_bss_end = .;
  lp_data_save_bss_size = lp_data_save_bss_end - lp_data_save_bss_begin;

        . = ALIGN(4);
        *(.usb.data.bss.exchange)

        . = ALIGN(4);
  *(.non_volatile_ram)

  *(.cmac_sch_bss)
  *(.cmac_lib_bss)
  *(.cmac_app_bss)
  *(.bt_lbuf_bss)
  *(.ble_rf_bss)
  *(.cmac_lbuf_pool)


        . = ALIGN(4);



        btctler_bss_start = .;

  . = ALIGN(4);
        bredr_static_ram_start = .;
        bredr_static_ram_end = bredr_static_ram_start + (8*1024);
        . = bredr_static_ram_end + 8;

  . = ALIGN(4);
  *(.ble_static_ram)
        btctler_bss_end = .;


        *(.uECC_bss)
        *(.ECDH_sample_bss)
        *(.crypto_bss)
 . = ALIGN(32);

    } > ram0

 .data ALIGN(32):SUBALIGN(4)
 {

        common_code_run_addr = .;


        . = ALIGN(4);
        *(.data_magic)

         . = ALIGN(4);
         __a2dp_movable_slot_start = .;
         *(.movable.slot.1);
         __a2dp_movable_slot_end = .;

  . = ALIGN(4);
        app_mode_begin = .;
  KEEP(*(.app_mode))
        app_mode_end = .;

  *(.cmac_sch_data)
  *(.cmac_lib_data)
  *(.cmac_app_data)
  *(.bt_lbuf_data)
  *(.ble_rf_data)


  . = ALIGN(4);



     *(.crypto_ecdh_data)
     *(.crypto_data)
     *(.uECC_data)
     *(.ECDH_sample_data)

        . = ALIGN(4);


  . = ALIGN(4);
 } > ram0


 .data_code ALIGN(32):SUBALIGN(4)
 {
  data_code_pc_limit_begin = .;
        *(.must_ram_code)
        *(.cache)
  *(.flushinv_icache)

  *(.lz4_code)


  *(.cmac_ram_const)
  *(.cmac_ram_code)
  *(.cmac_sch_ram_code)

  *(.bt_lbuf_code)
  *(.bt_lbuf_const)










    . = ALIGN(4);
 cvp_data_code_begin = . ;
    . = ALIGN(4);
    cvp_data_code_end = . ;
    cvp_data_code_size = cvp_data_code_end - cvp_data_code_begin ;

    media_data_code_start = .;
    . = ALIGN(4);
    *(.kws_common_data_multi_26k)
    *(.jlsp_kws_music_code)
    *(.jlsp_kws_music_const)
    *(.jlsp_far_keyword_const)
    *(.jlsp_far_keyword_code)
    *(.jlsp_far_front_code)
    *(.jlsp_far_front_const)





    *(.msbc_enc)
    *(.msbc_code)
    *(.msbc_const)
    *(.msbc_codec_code)
    *(.msbc_codec_const)
    *(.msbc_codec.cache.L2.const)
    *(.msbc_codec.cache.L2.code)


    *(.cvsd_codec)
    *(.cvsd_code)
    *(.cvsd_const)
    aac_dec_code_begin = .;
    *(.bt_aac_dec_code)
    *(.bt_aac_dec_sparse_code)
    *(.bt_aac_dec.text.cache.L2.run)
    aac_dec_code_end = .;
    aac_dec_code_size = aac_dec_code_end - aac_dec_code_begin ;

    . = ALIGN(4);
    bt_aac_dec_const_begin = .;
    *(.bt_aac_dec_const)
    *(.bt_aac_dec_sparse_const)
*(.bt_aac_dec.text.cache.L2.const)
    bt_aac_dec_const_end = .;
    bt_aac_dec_const_size = bt_aac_dec_const_end - bt_aac_dec_const_begin ;

    . = ALIGN(4);
    *(.aac_mem)
    *(.aac_ctrl_mem)
    . = ALIGN(4);
    *(.pSOUND360TD_cal_sparse_code)
    *(.pSOUND360TD_cal_code)
    *(.pSOUND360TD_cal_const)
    *(.spatial_mem)
    *(.TDSpatial.text)
    *(.TDSpatial.text.cache.L2)
    *(.TDSpatial.text.cache.L2.code)
    *(.ldac_dec.text)
    *(.ldac_dec.text.const)
    *(.ldac.text)
    *(.ldac.text.const)
    *(.ldac_dec.text.cache.L2.run)
    *(.ldac_dec.text.cache.L2.const)

 *(.mhdc_dec.text.cache.L2)
    . = ALIGN(4);
    *(.jla_dec.text.const)
    *(.jla_dec.text)
    *(.jla_enc.text.const)
    *(.jla_enc.text)
    *(.jla_codec_c_const)
    *(.jla_codec_c_code)
    *(.jla_codec_c_sparse_code)
    *(.jla_codec_d_code)
    *(.jla_codec_e_code)
    . = ALIGN(4);
 *(.jl_codec_c_const)
 *(.jl_codec_c_code)
 *(.jl_codec_ari_c_const)
 *(.jl_codec_ari_c_code)
 *(.jl_codec_c_sparse_code)
 *(.jl_codec_d_code)
 *(.jl_codec_e_code)
 *(.jl_codec_const)
 *(.jl_codec_t8k_code)
 *(.jl_codec_t16k_code)
 *(.jl_codec_t24k_code)
 *(.jl_codec_t32k_code)
 *(.jl_codec_t441k_code)
 *(.dac_io_irq_handler.text.cache.L2)
    . = ALIGN(4);
    media_data_code_end = .;
    media_data_code_size = media_data_code_end - media_data_code_start;


  *(.os_critical_code)
  *(.os.text*)

  *(.volatile_ram_code)
  *(.chargebox_code)
  *(.movable.stub.1)

  *(.*.text.cache.L1)

  *(.memory.text.cache.L1)

  *(.clock.text.cache.L1)
  *(.sfc.text.cache.L1)
  *(.movable.text.cache.L1)
  *(.usb.text.cache.L1)
  *(.gptimer.text.cache.L1)
  *(.ipc_spin_lock.text.cache.L1)

        *(.ui_ram)
        *(.math_fast_funtion_code)


  data_code_no_overlay_pc_limit_end = .;


         . = ALIGN(4);
         __fm_movable_slot_start = .;
         *(.movable.slot.1);
         __fm_movable_slot_end = .;

         __bt_movable_slot_start = .;
         *(.movable.slot.2);
         __bt_movable_slot_end = .;

         . = ALIGN(4);
         __aac_movable_slot_start = .;
         *(.movable.slot.3)
         __aac_movable_slot_end = .;

         . = ALIGN(4);
         __aec_movable_slot_start = .;
         *(.movable.slot.4)
         __aec_movable_slot_end = .;

   . = ALIGN(4);
         __mic_eff_movable_slot_start = .;
         *(.movable.slot.5)
         __mic_eff_movable_slot_end = .;
  . = ALIGN(4);

         __sbc_movable_slot_start = .;
         *(.movable.slot.7)
         __sbc_movable_slot_end = .;

         . = ALIGN(4);
        *(.movable.stub.1)
        *(.movable.stub.2)
        *(.movable.stub.3)
        *(.movable.stub.4)
        *(.movable.stub.5)
        *(.movable.stub.7)

  . = ALIGN(4);
 } > ram0

 __report_overlay_begin = .;

 .noinit_ram ALIGN(32):SUBALIGN(4)
 {
        *(.debug_record)
        . = ALIGN(4);
        KEEP(*(.noinit_ram))
 } > ram0





    bank_code_run_addr = .;

    OVERLAY : AT(0x300000) SUBALIGN(4)
    {
        .overlay_bank0
        {
            *(.bank.code.0*)
            *(.bank.const.0*)
            . = ALIGN(4);
        }
        .overlay_bank1
        {
            *(.bank.code.1*)
            *(.bank.const.1*)
            . = ALIGN(4);
        }
        .overlay_bank2
        {
            *(.bank.code.2*)
            *(.bank.const.2*)
            *(.bank.ecdh.*)
            . = ALIGN(4);
        }
        .overlay_bank3
        {
            *(.bank.code.3*)
            *(.bank.const.3*)
            *(.bank.enc.*)
            . = ALIGN(4);
        }
        .overlay_bank4
        {
            *(.bank.code.4*)
            *(.bank.const.4*)
            . = ALIGN(4);
        }
        .overlay_bank5
        {
            *(.bank.code.5*)
            *(.bank.const.5*)
            . = ALIGN(4);
        }
        .overlay_bank6
        {
            *(.bank.code.6*)
            *(.bank.const.6*)
            . = ALIGN(4);
        }
        .overlay_bank7
        {
            *(.bank.code.7*)
            *(.bank.const.7*)
            . = ALIGN(4);
        }
        .overlay_bank8
        {
            *(.bank.code.8*)
            *(.bank.const.8*)
            . = ALIGN(4);
        }
        .overlay_bank9
        {
            *(.bank.code.9*)
            *(.bank.const.9*)
            . = ALIGN(4);
        }
    } > ram0


 data_code_pc_limit_end = .;
 __report_overlay_end = .;

 _HEAP_BEGIN = . ;



 _HEAP_END = RAM0_END;

 _LCD_BUF_STATIC_START = _HEAP_END;
 _LCD_BUF_STATIC_END = RAM0_END;

    . = ORIGIN(psram);
    .ps_ram_data_code ALIGN(32):
    {
        *(.psram_data)
        *(.psram_code)
        . = ALIGN(4);
    } > psram

    .ps_ram_bss ALIGN(32):
    {
        *(.psram_bss)

  *(.memp_memory_x)

        . = ALIGN(4);
    } > psram

    .ps_ram_noinit ALIGN(32):
    {
        *(.psram_noinit)
        . = ALIGN(4);
    } > psram

    _PSRAM_HEAP_BEGIN = .;
    _PSRAM_HEAP_END = PSRAM_END;


 . = ORIGIN(code_entry);
 .startup_entry ALIGN(4):
 {
        *(.startup_entry.text)
  . = ALIGN(4);
    } > code_entry

    . = ORIGIN(code0);
    .text ALIGN(4):SUBALIGN(4)
    {
        PROVIDE(text_rodata_begin = .);

        *(.startup.text)
        . = ALIGN(4);
        _SFC_TRIM_CODE_START = . ;
        *(.sfc_trim_code)
        . = ALIGN(4);
        _SFC_TRIM_CODE_END = . ;
        . = ALIGN(32);
        *(.sfc_trim_verify_data)

        *(.startup_func.text)

     bsp_export_begin = .;
        KEEP(*(.sec.bsp_export))
     bsp_export_end = .;

  *(.text)
  . = ALIGN(4);

  *(.*.cache.L2*)
  . = ALIGN(4);

     update_target_begin = .;
     PROVIDE(update_target_begin = .);
     KEEP(*(.update_target))
     update_target_end = .;
     PROVIDE(update_target_end = .);

  . = ALIGN(4);
        PROVIDE(text_rodata_end = .);



        clock_critical_handler_begin = .;
        KEEP(*(.clock_critical_txt))
        clock_critical_handler_end = .;

        hsb_critical_handler_begin = .;
        KEEP(*(.hsb_critical_txt))
        hsb_critical_handler_end = .;

        lsb_critical_handler_begin = .;
        KEEP(*(.lsb_critical_txt))
        lsb_critical_handler_end = .;

        chargestore_handler_begin = .;
        KEEP(*(.chargestore_callback_txt))
        chargestore_handler_end = .;

        . = ALIGN(4);
        app_msg_handler_begin = .;
  KEEP(*(.app_msg_handler))
        app_msg_handler_end = .;

        . = ALIGN(4);
        app_msg_prob_handler_begin = .;
  KEEP(*(.app_msg_prob_handler))
        app_msg_prob_handler_end = .;

        . = ALIGN(4);
        app_charge_handler_begin = .;
  KEEP(*(.app_charge_handler.0))
  KEEP(*(.app_charge_handler.1))
        app_charge_handler_end = .;

        . = ALIGN(4);
        scene_ability_begin = .;
  KEEP(*(.scene_ability))
        scene_ability_end = .;

     . = ALIGN(4);
        _ctp_mapping_tab_begin = .;
        PROVIDE(ctp_mapping_tab_begin = .);

        . = ALIGN(4);
        _ctp_mapping_tab_system_cmd_begin = .;
        PROVIDE(ctp_mapping_tab_system_cmd_begin = .);
        KEEP(*(.ctp_system_cmd))
        KEEP(*(.ctp_system_cmd.*))
        _ctp_mapping_tab_system_cmd_end = .;
        PROVIDE(ctp_mapping_tab_system_cmd_end = .);

        . = ALIGN(4);
        _ctp_mapping_tab_video_cmd_begin = .;
        PROVIDE(ctp_mapping_tab_video_cmd_begin = .);
        KEEP(*(.ctp_video_cmd))
        KEEP(*(.ctp_video_cmd.*))
        _ctp_mapping_tab_video_cmd_end = .;
        PROVIDE(ctp_mapping_tab_video_cmd_end = .);

        . = ALIGN(4);
        _ctp_mapping_tab_photo_cmd_begin = .;
        PROVIDE(ctp_mapping_tab_photo_cmd_begin = .);
        KEEP(*(.ctp_photo_cmd))
        KEEP(*(.ctp_photo_cmd.*))
        _ctp_mapping_tab_photo_cmd_end = .;
        PROVIDE(ctp_mapping_tab_photo_cmd_end = .);

  . = ALIGN(4);
        _ctp_mapping_tab_screen_mirror_cmd_begin = .;
        PROVIDE(ctp_mapping_tab_screen_mirror_cmd_begin = .);
        KEEP(*(.ctp_screen_mirror_cmd))
        KEEP(*(.ctp_screen_mirror_cmd.*))
        _ctp_mapping_tab_screen_mirror_cmd_end = .;
        PROVIDE(ctp_mapping_tab_screen_mirror_cmd_end = .);

        . = ALIGN(4);
        _ctp_mapping_tab_end = .;
        PROVIDE(ctp_mapping_tab_end = .);



        . = ALIGN(4);
        stream_node_adapter_begin = .;
        KEEP(*(.stream_node_adapter))
        stream_node_adapter_end = .;

        . = ALIGN(4);
        source_node_plug_begin = .;
        KEEP(*(.source_node_plug))
        source_node_plug_end = .;

        . = ALIGN(4);
        decoder_plug_begin = .;
        KEEP(*(.decoder_plug))
        decoder_plug_end = .;

        . = ALIGN(4);
        encoder_plug_begin = .;
        KEEP(*(.encoder_plug))
        encoder_plug_end = .;

        . = ALIGN(4);
        audio_package_begin = .;
        KEEP(*(.audio_package_handler))
        audio_package_end = .;

  . = ALIGN(4);
  tool_interface_begin = .;
  KEEP(*(.tool_interface))
  tool_interface_end = .;

  . = ALIGN(4);
        effects_online_adjust_begin = .;
        KEEP(*(.effects_online_adjust))
        effects_online_adjust_end = .;

        . = ALIGN(4);
        tws_tone_cb_begin = .;
        KEEP(*(.tws_tone_callback))
        tws_tone_cb_end = .;

        . = ALIGN(4);
        vm_reg_id_begin = .;
        KEEP(*(.vm_manage_id_text))
        vm_reg_id_end = .;

  . = ALIGN(4);
        *(.gpio.text.cache.L2)
  *(.LED_code)
  *(.LED_const)
  . = ALIGN(4);

        __fm_movable_region_start = .;
        *(.movable.region.1)
        __fm_movable_region_end = .;
        __fm_movable_region_size = ABSOLUTE(__fm_movable_region_end - __fm_movable_region_start);

  . = ALIGN(4);
        __bt_movable_region_start = .;
        *(.movable.region.2)
        __bt_movable_region_end = .;
        __bt_movable_region_size = ABSOLUTE(__bt_movable_region_end - __bt_movable_region_start);

  . = ALIGN(4);
        __aac_movable_region_start = .;
        *(.movable.region.3)
        __aac_movable_region_end = .;
        __aac_movable_region_size = ABSOLUTE(__aac_movable_region_end - __aac_movable_region_start);
        . = ALIGN(4);
        *(.bt_aac_dec_const)
        *(.bt_aac_dec_sparse_const)

  . = ALIGN(4);
        __aec_movable_region_start = .;
        *(.movable.region.4)
        __aec_movable_region_end = .;
        __aec_movable_region_size = ABSOLUTE(__aec_movable_region_end - __aec_movable_region_start);

  . = ALIGN(4);
        __mic_eff_movable_region_start = .;
        *(.movable.region.5)
        __mic_eff_movable_region_end = .;
        __mic_eff_movable_region_size = ABSOLUTE(__mic_eff_movable_region_end - __mic_eff_movable_region_start);

  . = ALIGN(4);
        __sbc_movable_region_start = .;
        *(.movable.region.7)
        __sbc_movable_region_end = .;
        __sbc_movable_region_size = ABSOLUTE(__sbc_movable_region_end - __sbc_movable_region_start);


        *(.opcore_table_maskrom)
        *(.bfilt_table_maskroom)
        *(.bfilt_code)
        *(.bfilt_const)


  *(.cmac_lib_code)
  *(.cmac_lib_const)
  *(.cmac_app_code)
  *(.cmac_app_const)


    cmac_sch_begin = .;
  *(.cmac_sch_code)
  *(.cmac_sch_const)
    cmac_sch_end = .;
  cmac_sch_size = cmac_sch_end - cmac_sch_begin;

  *(.ble_ll_code)
  *(.ble_rf_code)


  . = ALIGN(4);
  __VERSION_BEGIN = .;
        KEEP(*(.sys.version))
        __VERSION_END = .;

        *(.noop_version)

  . = ALIGN(4);
         __a2dp_text_cache_L2_start = .;
         *(.movable.region.1);
         . = ALIGN(4);
         __a2dp_text_cache_L2_end = .;
         . = ALIGN(4);



  *(.crypto_ecdh_code)
     *(.crypto_ecdh_const)

     *(.crypto_bigint_code)
     *(.crypto_bigint_const)

     *(.crypto_code)
     *(.crypto_const)

     *(.ECDH_sample_code)
     *(.ECDH_sample_const)

     *(.uECC_code)
     *(.uECC_const)

     *(.hmac_code)
     *(.hmac_const)

     *(.hash_sample_code)
     *(.hash_sample_const)

     *(.aes_cmac_sample_code)
  *(.aes_cmac_sample_const)

  . = ALIGN(4);
        tws_sync_call_begin = .;
        KEEP(*(.tws_sync_call))
        tws_sync_call_end = .;

  . = ALIGN(4);
        tws_func_stub_begin = .;
        KEEP(*(.tws_func_stub))
        tws_func_stub_end = .;

  . = ALIGN(4);
        tlcap_channel_begin = .;
        KEEP(*(.tlcap_channel))
        tlcap_channel_end = .;

        . = ALIGN(4);
  _record_handle_begin = .;
  PROVIDE(record_handle_begin = .);
  KEEP(*(.debug_record_handle_ops))
  _record_handle_end = .;
  PROVIDE(record_handle_end = .);

        . = ALIGN(4);
  wireless_trans_ops_begin = .;
  KEEP(*(.wireless_trans))
  wireless_trans_ops_end = .;




        *(.text.*)
        . = ALIGN(4);


        . = ALIGN(32);
   } > code0




    . = ORIGIN(dcache_ram);
    .dcache_ram_data ALIGN(32):SUBALIGN(4)
    {
     *(.dch_ram_data)
  . = ALIGN(4);
    } > dcache_ram

    .dcache_ram_bss ALIGN(32):SUBALIGN(4)
    {



        *(.dcache_bss)
     *(.dch_ram_bss)
  . = ALIGN(4);


  dcache_ram_bss_remain_begin = .;
  . = ORIGIN(dcache_ram) + LENGTH(dcache_ram);
  dcache_ram_bss_remain_end = .;
  . = ALIGN(4);
    } > dcache_ram

    . = ORIGIN(icache_ram);
    .icache_ram_data_code ALIGN(32):SUBALIGN(4)
    {
  icache_ram_data_code_pc_limit_begin = .;
     *(.ich_ram_code)




  . = ALIGN(4);
        *(.icache_code)
  . = ALIGN(4);
  icache_ram_data_code_pc_limit_end = .;
    } > icache_ram
    .icache_ram_bss ALIGN(32):SUBALIGN(4)
    {
     *(.ich_ram_bss)



  . = ALIGN(4);


  icache_ram_bss_remain_begin = .;
  . = ORIGIN(icache_ram) + LENGTH(icache_ram);
  icache_ram_bss_remain_end = .;
  . = ALIGN(4);
    } > icache_ram
}




SECTIONS
{
    .text : ALIGN(4)
    {
        gsensor_dev_begin = .;
        KEEP(*(.gsensor_dev))
        gsensor_dev_end = .;

        imusensor_dev_begin = .;
        KEEP(*(.imusensor_dev))
        imusensor_dev_end = .;

        fm_dev_begin = .;
        KEEP(*(.fm_dev))
        fm_dev_end = .;

        fm_emitter_dev_begin = .;
        KEEP(*(.fm_emitter_dev))
        fm_emitter_dev_end = .;

        storage_device_begin = .;
        KEEP(*(.storage_device))
        storage_device_end = .;

  . = ALIGN(4);
     key_ops_begin = .;
        KEEP(*(.key_operation))
     key_ops_end = .;

        . = ALIGN(4);
        key_callback_begin = .;
  KEEP(*(.key_cb))
        key_callback_end = .;

        . = ALIGN(4);
  _watch_syscfg_begin = .;
  PROVIDE(watch_syscfg_begin = .);
  KEEP(*(.watch_syscfg))
  _watch_syscfg_end = .;
  PROVIDE(watch_syscfg_end = .);

        . = ALIGN(4);
        flashdb_partition_begin = .;
  KEEP(*(.flashdb_partition))
        flashdb_partition_end = .;

  . = ALIGN(4);
        sport_health_module_begin = .;
  KEEP(*(.sport_health_module))
        sport_health_module_end = .;

  . = ALIGN(4);
        sensor_service_begin = .;
  KEEP(*(.sensor_service))
        sensor_service_end = .;

  . = ALIGN(4);
        sensor_dev_begin = .;
  KEEP(*(.sensor_dev))
        sensor_dev_end = .;

  . = ALIGN(4);
        sensor_hal_begin = .;
  KEEP(*(.sensor_hal))
        sensor_hal_end = .;

  . = ALIGN(4);
        ui_effect_module_begin = .;
  KEEP(*(.ui_effect_module))
        ui_effect_module_end = .;

  . = ALIGN(4);
        charge_ic_begin = .;
        KEEP(*(.charge_ic))
        charge_ic_end = .;

  . = ALIGN(4);
     pt_module_begin = .;
     PROVIDE(pt_module_begin = .);
     KEEP(*(.pt_module))
     pt_module_end = .;
     PROVIDE(pt_module_end = .);

  . = ALIGN(4);
        camera_device_module_begin = .;
        KEEP(*(.camera_device))
        camera_device_module_end = .;

  . = ALIGN(4);
        jlstm_tx_response_begin = .;
        KEEP(*(.jlstm_tx_response_operation))
        jlstm_tx_response_end = .;

  . = ALIGN(4);
        jlstm_rx_response_begin = .;
        KEEP(*(.jlstm_rx_response_operation))
        jlstm_rx_response_end = .;

  . = ALIGN(4);
        jlstm_rx_push_begin = .;
        KEEP(*(.jlstm_rx_push_operation))
        jlstm_rx_push_end = .;



  . = ALIGN(32);
    }

 .data ALIGN(32):
 {
 } > ram0

 .bss ALIGN(32):
    {
    } > ram0

 .data_code ALIGN(32):
 {
 } > ram0

}
SECTIONS
{
    .data : ALIGN(4)
    {

        update_data_start = .;

        update_data_end = .;
 } > ram0

    .bss (NOLOAD) :ALIGN(4)
    {

        update_bss_start = .;

        *(.update_bss)
        update_bss_end = .;
 } > ram0

    .text : ALIGN(4)
    {

  update_code_start = .;

  *(.bt_updata_ram_code)
  *(.update_const)
  *(.update_code)
  . = ALIGN(4);
  passive_update_fun_begin = .;
  *(.passive_update_fun)
  passive_update_fun_end = .;
  . = ALIGN(4);

  update_code_end = .;

  . = ALIGN(4);
 } > code0


    UPDATE_CODE_TOTAL_SIZE = update_code_end - update_code_start;
}
SECTIONS
{
    .data : ALIGN(4)
    {
        btstack_data_start = .;
        *(.bt_stack_data)
        *(.ble_db_data)
        *(.ble_sm_data)
        *(.ble_att_data)
        *(.ble_gatt_data)
        *(.fmna_stack_data)
        *(.fmna_plaform_data)
        *(.fmna_crypto_data)


        BTSTACK_LE_HOST_MESH_DATA_START = .;
  . = (. +3) & ~ 3;
        _net_buf_pool_list = .;
        *(._net_buf_pool.static.*)

        *(.ble_mesh_data)
        *(.ble_mesh_tinycrypt_data)
        BTSTACK_LE_HOST_MESH_DATA_SIZE = ABSOLUTE(. - BTSTACK_LE_HOST_MESH_DATA_START);

        btstack_data_end = .;

    } > ram0

    .bss (NOLOAD) :ALIGN(4)
    {
        btstack_bss_start = .;
        *(.bt_stack_bss)
        *(.ble_db_bss)
        *(.ble_sm_bss)
        *(.ble_att_bss)
        *(.ble_gatt_bss)
        *(.btstack_pool)
        *(.fmna_stack_bss)
        *(.fmna_plaform_bss)
        *(.fmna_crypto_bss)


        BTSTACK_LE_HOST_MESH_BSS_START = .;
        *(.ble_mesh_bss)
        *(.ble_mesh_tinycrypt_bss)
        BTSTACK_LE_HOST_MESH_BSS_SIZE = ABSOLUTE(. - BTSTACK_LE_HOST_MESH_BSS_START);

        btstack_bss_end = .;
    } > ram0

    .text : ALIGN(4)
    {
        btstack_code_start = .;

        . = ALIGN(4);

        a2dp_source_media_codec_begin = .;
        KEEP(*(.a2dp_source_media_codec))
            a2dp_source_media_codec_end = .;
        a2dp_sink_media_probe_begin = .;
        KEEP(*(.a2dp_sink_media_probe))
            a2dp_sink_media_probe_end = .;

        a2dp_sink_media_codec_begin = .;
        KEEP(*(.a2dp_sink_media_codec))
            a2dp_sink_media_codec_end = .;

        a2dp_event_handler_begin = .;
        KEEP(*(.a2dp_event_handler))
            a2dp_event_handler_end = .;

        sdp_record_item_begin = .;
        KEEP(*(.sdp_record_item))
            sdp_record_item_end = .;

        bt_sleep_begin = .;
        KEEP(*(.bt_sleep))
            bt_sleep_end = .;

  *(.bt_stack_const)
  *(.bt_stack_code)
        *(.ble_db_const)
        *(.ble_db_code)
        *(.ble_sm_const)
        *(.ble_sm_code)
        *(.ble_att_const)
        *(.ble_att_code)
        *(.ble_gatt_const)
        *(.ble_gatt_code)
        *(.fmna_stack_const)
        *(.fmna_stack_code)
        *(.fmna_plaform_const)
        *(.fmna_plaform_code)
        *(.fmna_crypto_const)
        *(.fmna_crypto_code)


        BTSTACK_LE_HOST_MESH_CODE_START = .;
        *(.ble_mesh_code)
        *(.ble_mesh_tinycrypt_code)

        *(.ble_mesh_const)
        *(.ble_mesh_tinycrypt_const)
        BTSTACK_LE_HOST_MESH_CODE_SIZE = ABSOLUTE(. - BTSTACK_LE_HOST_MESH_CODE_START);

        btstack_code_end = .;
  . = ALIGN(4);
    } > code0
}

BTSTACK_LE_HOST_MESH_RAM_TOTAL = BTSTACK_LE_HOST_MESH_DATA_SIZE + BTSTACK_LE_HOST_MESH_BSS_SIZE;
BTSTACK_LE_HOST_MESH_FLASH_TOTAL = BTSTACK_LE_HOST_MESH_CODE_SIZE;

BTSTACK_CODE_SIZE = (btstack_code_end - btstack_code_start) + (btstack_data_end - btstack_data_start);
SECTIONS
{
    .data ALIGN(4):SUBALIGN(4)
    {
        driver_data_start = .;

        CLOCK_DATA_START = .;
        *(.clock_data)
        CLOCK_DATA_SIZE = ABSOLUTE(. - CLOCK_DATA_START);

        *(.debug_data)

        *(.uart_data)

        *(.power_driver.data)

        driver_data_end = .;
        . = ALIGN(32);
    } > ram0

    .data_code ALIGN(4):SUBALIGN(4)
    {

        *(.power_driver.text.cache.L1)


    } > ram0

    .bss ALIGN(4):SUBALIGN(4)
    {
        driver_bss_start = .;

        CLOCK_BSS_START = .;
        *(.clock_bss)
        CLOCK_BSS_SIZE = ABSOLUTE(. - CLOCK_BSS_START);

        *(.debug_bss)

        *(.power_driver.data.bss)

        *(.uart_bss)

        *(.sd_var)

        . = ALIGN(4);
        driver_bss_end = .;
    } > ram0

    .text ALIGN(4):SUBALIGN(4)
    {
        driver_code_start = .;

        *(.fm_code)

        CLOCK_CODE_START = .;
        *(.clock_code)
        *(.clock_const)
        CLOCK_CODE_SIZE = ABSOLUTE(. - CLOCK_CODE_START);

        *(.debug_code)
        *(.debug_const)


        _TZSPI_CODE_START = . ;
        *(.tzflash_text_cache)
        . = ALIGN(4);
        _TZSPI_CODE_END = . ;
        . = ALIGN(4);

        . = ALIGN(4);
        tzspi_target_begin = .;
        PROVIDE(tzspi_target_begin = .);
        KEEP(*(.tzspi_target))
        tzspi_target_end = .;
        PROVIDE(tzspi_target_end = .);

        . = ALIGN(4);
        *(.hsafe.code*)

        *(.power_driver.text)
        *(.power_driver.text.const)

        . = ALIGN(4);
        lp_target_begin = .;
        PROVIDE(lp_target_begin = .);
        KEEP(*(.lp_target))
        lp_target_end = .;
        PROVIDE(lp_target_end = .);

        . = ALIGN(4);
        lp_request_begin = .;
        PROVIDE(lp_request_begin = .);
        KEEP(*(.lp_request))
        lp_request_end = .;
        PROVIDE(lp_request_end = .);

        . = ALIGN(4);
        pdrv_text_cache_l2_begin = .;
        PROVIDE(pdrv_text_cache_l2_begin = .);

        deepsleep_target_begin = .;
        PROVIDE(deepsleep_target_begin = .);
        KEEP(*(.deepsleep_target))
        deepsleep_target_end = .;
        PROVIDE(deepsleep_target_end = .);

        *(.power_driver.text.cache.fetch)

        pdrv_text_cache_l2_end = .;
        PROVIDE(pdrv_text_cache_l2_end = .);

        . = ALIGN(4);
        sleep_target_begin = .;
        PROVIDE(sleep_target_begin = .);
        KEEP(*(.sleep_target))
        sleep_target_end = .;
        PROVIDE(sleep_target_end = .);

        . = ALIGN(4);
        p2m_msg_handler_begin = .;
        PROVIDE(p2m_msg_handler_begin = .);
        KEEP(*(.p2m_msg_handler))
        PROVIDE(p2m_msg_handler_end = .);
        p2m_msg_handler_end = .;

        . = ALIGN(4);
        phw_begin = .;
        PROVIDE(phw_begin = .);
        KEEP(*(.phw_operation))
        PROVIDE(phw_end = .);
        phw_end = .;

        . = ALIGN(4);
        __usb_class_start = .;
        PROVIDE(__usb_class_start = .);
        KEEP(*(.usb.class))
        PROVIDE(__usb_class_end = .);
        __usb_class_end = .;

        . = ALIGN(4);
        __usb_host_class_start = .;
        PROVIDE(__usb_host_class_start = .);
        KEEP(*(.usb.host.class))
        PROVIDE(__usb_host_class_end = .);
        __usb_host_class_end = .;

     . = ALIGN(4);
        *(.uart_code)
        *(.uart_const)

        driver_code_end = .;
        . = ALIGN(4);
    } > code0


    DRIVER_RAM_TOTAL = (driver_data_end - driver_data_start) + (driver_bss_end - driver_bss_start);
    DRIVER_CODE_TOTAL = (driver_code_end - driver_code_start);
}
SECTIONS
{
    .data : ALIGN(4)
    {

        utils_data_start = .;
        *(.utils_data)
        utils_data_end = .;
  . = ALIGN(4);
 } > ram0

    .bss (NOLOAD) :ALIGN(4)
    {

        utils_bss_start = .;
        *(.utils_bss)
        utils_bss_end = .;
  . = ALIGN(4);
 } > ram0

    .text : ALIGN(4)
    {

        utils_text_start = .;
        *(.utils_text)

  . = ALIGN(4);
  vfs_ops_begin = .;
  KEEP(*(.vfs_operations))
  vfs_ops_end = .;

  . = ALIGN(4);
     _resfile_ops_begin = .;
  PROVIDE(resfile_ops_begin = .);
     KEEP(*(.resfile_ops))
     _resfile_ops_end = .;
     PROVIDE(resfile_ops_end = .);

  . = ALIGN(4);
  *(.utils_data_code)

        utils_text_end = .;
  . = ALIGN(4);
 } > code0

 .data_code ALIGN(4):
 {

  . = ALIGN(4);
 } > ram0
}

SECTIONS
{
    .data : ALIGN(4)
    {
        system_ui_data_start = .;

        system_ui_font_data_start = .;
        *(.font_Arabic.data)
        *(.font_ascii.data)
        *(.font_big5.data)
        *(.font_gbk.data)
        *(.font_Hebrew.data)
        *(.font_ksc.data)
        *(.font_other_language.data)
        *(.font_sdfs.data)
        *(.font_sjis.data)
        *(.font_textout.data)
        *(.font_thai.data)
        *(.font_utf8_2_unicode.data)
        system_ui_font_data_end = .;
        system_ui_font_data_total_size = system_ui_font_data_end - system_ui_font_data_start;

        system_ui_framework_data_start = .;
        *(.layer.data)
        *(.layout.data)
        *(.lyrics.data)
        *(.ui_battery.data)
        *(.ui_button.data)
        *(.ui_core.data)
        *(.ui_core_api.data)
        *(.ui_core_dot.data)
        *(.ui_file_attrs.data)
        *(.ui_file_browser.data)
        *(.ui_grid.data)
        *(.ui_number.data)
        *(.ui_p.data)
        *(.ui_pic.data)
        *(.ui_progress.data)
        *(.ui_progress_multi.data)
        *(.ui_rotatable_pic.data)
        *(.ui_rotate.data)
        *(.ui_slider.data)
        *(.ui_slider_vert.data)
        *(.ui_text.data)
        *(.ui_time.data)
        *(.ui_watch.data)
        *(.window.data)
        system_ui_framework_data_end = .;
        system_ui_framework_data_total_size = system_ui_framework_data_end - system_ui_framework_data_start;

        system_ui_resource_data_start = .;
        *(.ascii.data)
        *(.memvar.data)
        *(.quicklz.data)
        *(.resfile.data)
        *(.rle.data)
        system_ui_resource_data_end = .;
        system_ui_resource_data_total_size = system_ui_resource_data_end - system_ui_resource_data_start;

        system_ui_timer_data_start = .;
        *(.timer.data)
        system_ui_timer_data_end = .;
        system_ui_timer_data_total_size = system_ui_timer_data_end - system_ui_timer_data_start;

        system_ui_draw_data_start = .;
        *(.buffer_manager.data)
        *(.image_process.data)
        *(.ui_bar_chart.data)
        *(.ui_circle.data)
        *(.ui_figure.data)
        *(.ui_wave.data)
        system_ui_draw_data_end = .;
        system_ui_draw_data_total_size = system_ui_draw_data_end - system_ui_draw_data_start;

        system_ui_simple_data_start = .;
        *(.ap_res.data)
        system_ui_simple_data_end = .;
        system_ui_simple_data_total_size = system_ui_simple_data_end - system_ui_simple_data_start;

        system_ui_vm_data_start = .;
        *(.ui_vm_common.data)
        system_ui_vm_data_end = .;
        system_ui_vm_data_total_size = system_ui_vm_data_end - system_ui_vm_data_start;

        system_lv_ui_core_data_start = .;
        *(.lv_ui_core.data)
        system_lv_ui_core_data_end = .;
        system_lv_ui_core_data_total_size = system_lv_ui_core_data_end - system_lv_ui_core_data_start;

        system_lv_ui_generated_data_start = .;
        *(.lv_ui_generated.data)
        system_lv_ui_generated_data_end = .;
        system_lv_ui_generated_data_total_size = system_lv_ui_generated_data_end - system_lv_ui_generated_data_start;

  . = ALIGN(4);
        system_lcd_device_data_start = .;
        lcd_device_begin = .;
        KEEP(*(.lcd_device_info))
        lcd_device_end = .;
        system_lcd_device_data_end = .;
        system_lcd_device_data_total_size = system_lcd_device_data_end - system_lcd_device_data_start;

        . = ALIGN(4);
        system_tp_device_data_start = .;
        tp_device_begin = .;
        KEEP(*(.tp_device_info))
        tp_device_end = .;
        system_tp_device_data_end = .;
        system_tp_device_data_total_size = system_tp_device_data_end - system_tp_device_data_start;

        . = ALIGN(4);
        system_ui_data_end = .;
    } > ram0

    .bss (NOLOAD) :ALIGN(4)
    {
        system_ui_bss_start = .;

PROVIDE(ui_varable_reg_begin = .);


. = ALIGN(4); PROVIDE(ui_varable_reg_begin_10 = .); KEEP(*(.ui_varable_reg_10)) PROVIDE(ui_varable_reg_end_10 = .);
. = ALIGN(4); PROVIDE(ui_varable_reg_begin_11 = .); KEEP(*(.ui_varable_reg_11)) PROVIDE(ui_varable_reg_end_11 = .);
. = ALIGN(4); PROVIDE(ui_varable_reg_begin_12 = .); KEEP(*(.ui_varable_reg_12)) PROVIDE(ui_varable_reg_end_12 = .);


PROVIDE(ui_varable_reg_end = .);

        system_ui_font_data_bss_start = .;
        *(.font_Arabic.data.bss)
        *(.font_ascii.data.bss)
        *(.font_big5.data.bss)
        *(.font_gbk.data.bss)
        *(.font_Hebrew.data.bss)
        *(.font_ksc.data.bss)
        *(.font_other_language.data.bss)
        *(.font_sdfs.data.bss)
        *(.font_sjis.data.bss)
        *(.font_textout.data.bss)
        *(.font_thai.data.bss)
        *(.font_utf8_2_unicode.data.bss)
        system_ui_font_data_bss_end = .;
        system_ui_font_data_bss_total_size = system_ui_font_data_bss_end - system_ui_font_data_bss_start;

        system_ui_framework_data_bss_start = .;
        *(.layer.data.bss)
        *(.layout.data.bss)
        *(.lyrics.data.bss)
        *(.ui_battery.data.bss)
        *(.ui_button.data.bss)
        *(.ui_core.data.bss)
        *(.ui_core_api.data.bss)
        *(.ui_core_dot.data.bss)
        *(.ui_file_attrs.data.bss)
        *(.ui_file_browser.data.bss)
        *(.ui_grid.data.bss)
        *(.ui_number.data.bss)
        *(.ui_p.data.bss)
        *(.ui_pic.data.bss)
        *(.ui_progress.data.bss)
        *(.ui_progress_multi.data.bss)
        *(.ui_rotatable_pic.data.bss)
        *(.ui_rotate.data.bss)
        *(.ui_slider.data.bss)
        *(.ui_slider_vert.data.bss)
        *(.ui_text.data.bss)
        *(.ui_time.data.bss)
        *(.ui_watch.data.bss)
        *(.window.data.bss)
        system_ui_framework_data_bss_end = .;
        system_ui_framework_data_bss_total_size = system_ui_framework_data_bss_end - system_ui_framework_data_bss_start;

        system_ui_resource_data_bss_start = .;
        *(.ascii.data.bss)
        *(.mem_var.data.bss)
        *(.quicklz.data.bss)
        *(.resfile.data.bss)
        *(.rle.data.bss)
        system_ui_resource_data_bss_end = .;
        system_ui_resource_data_bss_total_size = system_ui_resource_data_bss_end - system_ui_resource_data_bss_start;

        system_ui_timer_data_bss_start = .;
        *(.timer.data.bss)
        system_ui_timer_data_bss_end = .;
        system_ui_timer_data_bss_total_size = system_ui_timer_data_bss_end - system_ui_timer_data_bss_start;

        system_ui_draw_data_bss_start = .;
        *(.buffer_manager.data.bss)
        *(.image_process.data.bss)
        *(.ui_bar_chart.data.bss)
        *(.ui_circle.data.bssa)
        *(.ui_figure.data.bss)
        *(.ui_wave.data.bss)
        system_ui_draw_data_bss_end = .;
        system_ui_draw_data_bss_total_size = system_ui_draw_data_bss_end - system_ui_draw_data_bss_start;

        system_ui_simple_data_bss_start = .;
        *(.ap_res.data.bss)
        system_ui_simple_data_bss_end = .;
        system_ui_simple_data_bss_total_size = system_ui_simple_data_bss_end - system_ui_simple_data_bss_start;

        system_ui_vm_data_bss_start = .;
        *(.ui_vm_common.data.bss)
        system_ui_vm_data_bss_end = .;
        system_ui_vm_data_bss_total_size = system_ui_vm_data_bss_end - system_ui_vm_data_bss_start;

        system_lv_ui_core_data_bss_start = .;
        *(.lv_ui_core.data.bss)
        system_lv_ui_core_data_bss_end = .;
        system_lv_ui_core_data_bss_total_size = system_lv_ui_core_data_bss_end - system_lv_ui_core_data_bss_start;

        system_lv_ui_generated_data_bss_start = .;
        *(.lv_ui_generated.data.bss)
        system_lv_ui_generated_data_bss_end = .;
        system_lv_ui_generated_data_bss_total_size = system_lv_ui_generated_data_bss_end - system_lv_ui_generated_data_bss_start;

        . = ALIGN(4);
        system_ui_bss_end = .;
    } > ram0

    .text : ALIGN(4)
    {
        system_ui_text_start = .;

        system_ui_font_text_start = .;
        *(.ui_ram)
        *(.font_Arabic.text)
        *(.font_Arabic.text.const)
        *(.font_ascii.text)
        *(.font_ascii.text.const)
        *(.font_big5.text)
        *(.font_big5.text.const)
        *(.font_gbk.text)
        *(.font_gbk.text.const)
        *(.font_Hebrew.text)
        *(.font_Hebrew.text.const)
        *(.font_ksc.text)
        *(.font_ksc.text.const)
        *(.font_other_language.text)
        *(.font_other_language.text.const)
        *(.font_sdfs.text)
        *(.font_sdfs.text.const)
        *(.font_sjis.text)
        *(.font_sjis.text.const)
        *(.font_textout.text)
        *(.font_textout.text.const)
        *(.font_thai.text)
        *(.font_thai.text.const)
        *(.font_utf8_2_unicode.text)
        *(.font_utf8_2_unicode.text.const)
        system_ui_font_text_end = .;
        system_ui_font_text_total_size = system_ui_font_text_end - system_ui_font_text_start;

        system_ui_framework_text_start = .;
        *(.layer.text)
        *(.layout.text)
        *(.lyrics.text)
        *(.ui_battery.text)
        *(.ui_button.text)
        *(.ui_core.text)
        *(.ui_core_api.text)
        *(.ui_core_dot.text)
        *(.ui_file_attrs.text)
        *(.ui_file_browser.text)
        *(.ui_grid.text)
        *(.ui_number.text)
        *(.ui_p.text)
        *(.ui_pic.text)
        *(.ui_progress.text)
        *(.ui_progress_multi.text)
        *(.ui_rotatable_pic.text)
        *(.ui_rotate.text)
        *(.ui_slider.text)
        *(.ui_slider_vert.text)
        *(.ui_text.text)
        *(.ui_time.text)
        *(.ui_watch.text)
        *(.window.text)
        *(.layer.text.const)
        *(.layout.text.const)
        *(.lyrics.text.const)
        *(.ui_battery.text.const)
        *(.ui_button.text.const)
        *(.ui_core.text.const)
        *(.ui_core_api.text.const)
        *(.ui_core_dot.text.const)
        *(.ui_file_attrs.text.const)
        *(.ui_file_browser.text.const)
        *(.ui_grid.text.const)
        *(.ui_number.text.const)
        *(.ui_p.text.const)
        *(.ui_pic.text.const)
        *(.ui_progress.text.const)
        *(.ui_progress_multi.text.const)
        *(.ui_rotatable_pic.text.const)
        *(.ui_rotate.text.const)
        *(.ui_slider.text.const)
        *(.ui_slider_vert.text.const)
        *(.ui_text.text.const)
        *(.ui_time.text.const)
        *(.ui_watch.text.const)
        *(.window.text.const)
        system_ui_framework_text_end = .;
        system_ui_framework_text_total_size = system_ui_framework_text_end - system_ui_framework_text_start;

        system_ui_resource_text_start = .;
        *(.ascii.text)
        *(.mem_var.text)
        *(.quicklz.text)
        *(.resfile.text)
        *(.rle.text)
        *(.ascii.text.const)
        *(.memvar.text.const)
        *(.quicklz.text.const)
        *(.resfile.text.const)
        *(.rle.text.const)
        system_ui_resource_text_end = .;
        system_ui_resource_text_total_size = system_ui_resource_text_end - system_ui_resource_text_start;

        system_ui_timer_text_start = .;
        *(.timer.text)
        *(.timer.text.const)
        system_ui_timer_text_end = .;
        system_ui_timer_text_total_size = system_ui_timer_text_end - system_ui_timer_text_start;

        system_ui_draw_text_start = .;
        *(.buffer_manager.text)
        *(.image_process.text)
        *(.ui_bar_chart.text)
        *(.ui_circle.text)
        *(.ui_figure.text)
        *(.ui_wave.text)
        *(.buffer_manager.text.const)
        *(.image_process.text.const)
        *(.ui_bar_chart.text.const)
        *(.ui_circle.text.const)
        *(.ui_figure.text.const)
        *(.ui_wave.text.const)
        system_ui_draw_text_end = .;
        system_ui_draw_text_total_size = system_ui_draw_text_end - system_ui_draw_text_start;

        system_ui_simple_text_start = .;
        *(.ap_res.text)
        *(.ap_res.text.const)
        system_ui_simple_text_end = .;
        system_ui_simple_text_total_size = system_ui_simple_text_end - system_ui_simple_text_start;

        system_ui_vm_text_start = .;
        *(.ui_vm_common.text)
        *(.ui_vm_common.text.const)
        system_ui_vm_text_end = .;
        system_ui_vm_text_total_size = system_ui_vm_text_end - system_ui_vm_text_start;

        system_lv_ui_core_text_start = .;
        *(.lv_ui_core.text)
        *(.lv_ui_core.text.const)
        system_lv_ui_core_text_end = .;
        system_lv_ui_core_text_total_size = system_lv_ui_core_text_end - system_lv_ui_core_text_start;

        system_lv_ui_generated_text_start = .;
        *(.lv_ui_generated.text)
        *(.lv_ui_generated.text.const)
        system_lv_ui_generated_text_end = .;
        system_lv_ui_generated_text_total_size = system_lv_ui_generated_text_end - system_lv_ui_generated_text_start;

        . = ALIGN(4);
        lcd_interface_begin = .;
        KEEP(*(.lcd_if_info))
        lcd_interface_end = .;


  ui_style_begin = .;
  KEEP(*(.ui_style))
  ui_style_end = .;


        elm_event_handler_begin_JL = .;
        KEEP(*(.elm_event_handler_JL))
  elm_event_handler_end_JL = .;

        elm_event_handler_begin_UPGRADE = .;
        KEEP(*(.elm_event_handler_UPGRADE))
        elm_event_handler_end_UPGRADE = .;



  elm_event_handler_begin_DIAL = .;
        KEEP(*(.elm_event_handler_DIAL))
  elm_event_handler_end_DIAL = .;


  control_event_handler_begin = .;
        KEEP(*(.control_event_handler))
  control_event_handler_end = .;

        control_ops_begin = .;
        KEEP(*(.control_ops))
        control_ops_end = .;

        ui_effect_ops_begin = .;
        KEEP(*(.ui_effect_ops))
        ui_effect_ops_end = .;

  . = ALIGN(4);
        model_registry_begin = .;
        KEEP(*(.model_registry))
        model_registry_end = .;

        battery_notify_begin = .;
        *(.battery_notify)
        battery_notify_end = .;

  . = ALIGN(4);
        lcd_sleep_ctrl_headler_begin = .;
        KEEP(*(.lcd_sleep_headler))
        lcd_sleep_ctrl_headler_end = .;



         PROVIDE(ui_varable_reg_tab_begin = .);
         KEEP(*(.ui_varable_reg_tab))
         PROVIDE(ui_varable_reg_tab_end = .);

        ui_module_event_handler_begin = .;
        KEEP(*(.ui_module_event_handler))
  ui_module_event_handler_end = .;

        ui_screen_action_handler_begin = .;
        KEEP(*(.ui_screen_action_handler))
  ui_screen_action_handler_end = .;

        ui_key_event_handler_begin = .;
        KEEP(*(.ui_key_event_handler))
        ui_key_event_handler_end = .;
  _plugin_begin = .;
  PROVIDE(plugin_begin = .);
  *(.pipeline_plugin)
  _plugin_end = .;
  PROVIDE(plugin_end = .);

        _mpi_bind_ops_begin = .;
  PROVIDE(mpi_bind_ops_begin = .);
  *(.mpi_bind_ops)
  _mpi_bind_ops_end = .;
  PROVIDE(mpi_bind_ops_end = .);


        . = ALIGN(4);
        system_ui_text_end = .;
    } > code0

 .data_code ALIGN(32):
 {
        system_ui_data_text_start = .;
        system_ui_data_text_end = .;
 } > ram0

}

ui_ld_data_size = system_ui_data_end - system_ui_data_start;
ui_ld_bss_size = system_ui_bss_end - system_ui_bss_start;
ui_ld_text_size = system_ui_text_end - system_ui_text_start;
ui_ld_data_text_size = system_ui_data_text_end - system_ui_data_text_start;

ui_ld_code_size = ui_ld_data_size + ui_ld_text_size + ui_ld_data_text_size;
ui_ld_ram_size = ui_ld_data_size + ui_ld_bss_size + ui_ld_data_text_size;

SECTIONS
{
    .data ALIGN(32):SUBALIGN(4)
    {

        audio_cvp_data_begin = .;
     . = ALIGN(4);
        *(.jlsp_aec_data)
        *(.jlsp_nlp_data)
        *(.jlsp_dns_data)
        *(.jlsp_enc_data)
        *(.jlsp_prep_data)
        *(.jlsp_wn_data)
        *(.jlsp_tri_data)
        *(.jlsp_algv5_data)
        *(.jlsp_agc_data)
        *(.jlsp_dms_hybrid_data)
        *(.jlsp_dms_awn_data)
        *(.sms_data)
        *(.smsvf_data)
        *(.sms_stereo_data)
        *(.dms_data)
        *(.data._*)
        *(.aec_data)
        *(.res_data)
        *(.ns_data)
        *(.jlsp_data)
        *(.nlp_data)
        *(.der_data)
        *(.qmf_data)
        *(.fft_data)
        audio_cvp_data_end = .;
        audio_cvp_data_size = audio_cvp_data_end - audio_cvp_data_begin ;
     . = ALIGN(4);
 } > ram0

    .bss (NOLOAD):SUBALIGN(4)
    {

     audio_cvp_bss_begin = .;
        . = ALIGN(4);
        *(.sms_bss)
        *(.smsvf_bss)
        *(.sms_stereo_bss)
        *(.aec_bss)
        *(.nlp_bss)
        *(.res_bss)
        *(.ns_bss)
        *(.der_bss)
        . = ALIGN(4);
        *(.jlsp_bss)
        *(.jlsp_aec_bss)
        *(.jlsp_nlp_bss)
        *(.jlsp_dns_bss)
        *(.jlsp_enc_bss)
        *(.jlsp_prep_bss)
        *(.jlsp_wn_bss)
        *(.jlsp_tri_bss)
        *(.jlsp_algv5_bss)
        *(.jlsp_agc_bss)
        *(.jlsp_dms_hybrid_bss)
        *(.jlsp_dms_awn_bss)
     audio_cvp_bss_end = .;
     audio_cvp_bss_size = audio_cvp_bss_end - audio_cvp_bss_begin ;
 } > ram0

    .text ALIGN(32):SUBALIGN(4)
    {

        . = ALIGN(4);
        cvp_code_begin = . ;
        *(.dns_16k_data)
        *(.dns_8k_data)
        . = ALIGN(4);
  *(.jlsp_const)
  *(.jlsp_code)
        *(.jlsp_dns_code)
        *(.jlsp_dns_const)
        *(.dns_param_data_wind)
        *(.dns_common_data_wind)

  *(.ns_sparse_code )
  *(.aec_sparse_code)
  *(.nlp_sparse_code)
  *(.der_sparse_code)
  *(.qmf_sparse_code)
        *(.sms_sparse_code)
        *(.smsvf_sparse_code)
        *(.sms_stereo_sparse_code)
        *(.dms_sparse_code)
        *(.opcore_maskrom)

        . = ALIGN(4);
        *(.text._*)


        *(.jlsp_aec_code)
  *(.jlsp_aec_const)


        *(.nlp_code)
        *(.nlp_const)
  *(.qmf_code)
  *(.qmf_const)
        *(.jlsp_nlp_code)
  *(.jlsp_nlp_const)


  *(.ns_code)
  *(.ns_const)


  . = ALIGN(4);
        *(.aec_mux)
  *(.aec_code)
  *(.aec_const)
  *(.res_code)
  *(.res_const)
        *(.bark_const)
        *(.der_code)
        *(.der_const)

  *(.fft_code)
  *(.fft_const)

     . = ALIGN(4);
        *(.dns_common_data)
        *(.dns_param_data_single)
        *(.dns_param_data_dual)
     . = ALIGN(4);


        *(.agc_code)
        *(.agc_const)
        *(.jlsp_agc_code)
        *(.jlsp_agc_const)


        *(.dms_code)
        *(.dms_const)
        *(.jlsp_enc_code)
        *(.jlsp_enc_const)
        *(.jlsp_dms_hybrid_code)
        *(.jlsp_dms_hybrid_const)
  *(.jlsp_dms_awn_code)
        *(.jlsp_dms_awn_const)


        *(.sms_const)
        *(.smsvf_const)
        *(.sms_code)
        *(.smsvf_code)
        *(.sms_stereo_const)
        *(.sms_stereo_code)



        *(.jlsp_prep_code)
        *(.jlsp_prep_const)


        *(.jlsp_wn_code)
        *(.jlsp_wn_const)


        *(.jlsp_tri_code)
        *(.jlsp_tri_const)
        *(.jlsp_algv5_code)
        *(.jlsp_algv5_const)


        . = ALIGN(4);
        *(.ele_data_o1)
        *(.ele_code_o1)


        . = ALIGN(32);
        nn_tab_begin = .;
        KEEP(*(.conv_params))
        KEEP(*(.seq_params))
        . = ALIGN(32);
        nn_tab_end = .;

  . = ALIGN(4);
  cvp_code_end = . ;
  cvp_code_size = cvp_code_end - cvp_code_begin ;
 } > code0

}
SECTIONS {
    .data ALIGN(32): SUBALIGN(4)
    {
        media_lib_data_begin = .;
        . = ALIGN(4);


 . = ALIGN(4);
 audio_sync_data_begin = .;
        *(.audio_sync_data)
 audio_sync_data_end = .;
 . = ALIGN(4);
    *(.pSOUND360TD_cal_data)

    *(.jlsp_kws_yesno_data)
    *(.jlsp_kws_common_data)
    *(.jlsp_kws_music_bss)
    *(.jlsp_kws_phone_call_data)
    *(.jlsp_kws_india_english_music_data)
    *(.jlsp_kws_india_english_phone_call_data)
    *(.jlsp_far_keyword_data)
    *(.jlsp_far_front_data)

 *(.lhdc.data)
 *(.lhdcv4_dec.data)
 *(.lhdc_v5.data)
 *(.lhdcv5_dec.data)
    *(.ldac.data)
    *(.ldac_enc.data)
    *(.ldac_dec.data)

*(.mhdc_dec.data)
*(.mhdc.data)
    *(.msbc_data)
    *(.cvsd_data)
    *(.sbc_data)
    *(.sbc_dec.data)
    *(.bt_aac_dec.data)
 *(.bt_aac_dec_data)
    *(.btaac_rom_dec.data)
    *(.aac.data)
    *(.aac_data)
    *(.aac_enc.data)
 *(.sbc_eng_data)
 *(.bt_audioplc_data)
 *(.lc3_dec.data)
 *(.lc3_enc.data)



 *(.lc3plus_flt_codec_c_data)
 *(.jla_codec_c_data)
 *(.jl_codec_c_data)
 *(.jla_lw_codec_data)
 *(.jla_lw.data)
 *(.jla_ll_codec.data)
 *(.jla_ll.data)

 *(.jla_v2_dec_data)
 *(.jla_v2_enc_data)
 *(.jla_v2_codec_c_data)
 *(.jla_v2_codec_ari_c_data)
    *(.jla_v2_plc_c_data)


 *(.mp3_dec.data)
 *(.mp3.data)
    *(.mp3tsy_dec.data)
 *(.mp3_data)
 *(.mp3_dec_data)
    *(.mp3tsy_dec_data)
    *(.mp3tsy_data)
 *(.wma_dec.data)
 *(.wma.data)
 *(.wma_data)
 *(.wma_dec_data)
    *(.wav_dec.data)
    *(.wav.data)
    *(.wav_dec_data)
 *(.wav_data)
 *(.flac_dec.data)
 *(.flac.data)
 *(.flac_data)
 *(.flac_dec_data)
    *(.mty.data)
 *(.f2a_dec.data)
 *(.f2a.data)
 *(.opus_enc.data)
 *(.opus.data)
 *(.ogg_opus_dec.data)
 *(.ogg.data)
 *(.ogg_vorbis_dec.data)
    *(.aptx_dec.data)
    *(.wtg_dec.data)
    *(.g729.data)
    *(.wtgv2_dec.data)
    *(.wtgv2_data)
    *(.wtgv2dec_data)
    *(.wts.data)
    *(.dts_dec.data)
    *(.dts.data)
 *(.f2a_dec.data)
 *(.f2a.data)
 *(.m4a_dec.data)
 *(.m4a.data)
 *(.m4a_dec_data)
 *(.m4a_data)
 *(.alac.data)
 *(.amr_dec.data)
 *(.alac_data)
 *(.amr_dec_data)
 *(.amr.data)
 *(.alac_data)
 *(.ape_dec.data)
 *(.ape.data)
 *(.ape_dec_data)
 *(.ape_data)
 *(.llns_dns.data)
 *(.jlvodecode.data)
 *(.jlvoencode.data)

 *(.audio_track_data)
 *(.audio_eq_data)
    *(.audio_drc_data)
    *(.audio_vbass_data)
    *(.audio_surround_data)
 *(.audio_pitch_data)
 *(.audio_pitchspeed_data)
    *(.pitchshifter_data)
 *(.audio_noisegate_data)
 *(.howlings_phf_data)
    *(.audio_reverb_data)
    *(.audio_echo_data)

 *(.anc_data)
 *(.anc_core_data)
 *(.anc_user_data)
 *(.anc_box_data)
 *(.anc_btspp_data)
 *(.anc_debug_data)

 *(.aec_mem)
 media_lib_data_end = .;
        media_lib_data_size = media_lib_data_end - media_lib_data_begin ;
        . = ALIGN(4);
    } > ram0

    .bss(NOLOAD): SUBALIGN(4)
    {
        media_lib_bss_begin = .;
        . = ALIGN(4);


 . = ALIGN(4);
 audio_sync_bss_begin = .;
    *(.audio_sync_bss)
 audio_sync_bss_end = .;

 . = ALIGN(4);
    *(.jlsp_kws_yesno_bss)
    *(.jlsp_kws_common_bss)
    *(.jlsp_kws_music_bss)
    *(.jlsp_kws_phone_call_bss)
    *(.jlsp_kws_india_english_music_bss)
    *(.jlsp_kws_india_english_phone_call_bss)
    *(.jlsp_far_keyword_bss)
    *(.jlsp_far_front_bss)

 *(.lhdc.data.bss)
 *(.lhdcv4dec_data.bss)
 *(.lhdc_v5.data.bss)
 *(.lhdcv5_dec.data.bss)
    *(.ldac_dec.data.bss)
    *(.ldac.data.bss)
    *(.ldac_enc.data.bss)

    *(.mhdc.data.bss)
    *(.cvsd_bss)
 *(.bt_aac_dec_bss)
    *(.bt_aac_dec.data.bss)
    *(.btaac_ron_dec.data.bss)
    *(.aac.data.bss)
 *(.sbc_eng_bss)
 *(.sbc_bss)
 *(.sbc_dec.data.bss)
 *(.bt_audioplc_bss)
 *(.lc3_dec.data.bss)
 *(.lc3_enc.data.bss)



 *(.lc3plus_flt_codec_c_bss)
 *(.jla_codec_c_bss)
 *(.jl_codec_c_bss)
 *(.jla_lw_codec_bss)
 *(.jla_lw.bss)
 *(.jla_ll.bss)

 *(.jla_v2_dec_bss)
 *(.jla_v2_enc_bss)
 *(.jla_v2_codec_c_bss)
 *(.jla_v2_codec_ari_c_bss)
    *(.jla_v2_plc_c_bss)


 *(.mp3_dec.data.bss)
 *(.mp3.data.bss)
 *(.mp3tsy.data.bss)
 *(.mty.data.bss)
 *(.flac_dec.data.bss)
 *(.flac.data.bss)
 *(.wma_dec.data.bss)
 *(.wma.data.bss)
 *(.wav.data.bss)
 *(.wav_dec.data.bss)
  *(.f2a_dec.data.bss)
  *(.f2a.data.bss)
  *(.opus_enc.data.bss)
  *(.opus.data.bss)
 *(.ogg_opus_dec.bss)
  *(.ogg.data.bss)
 *(.ogg_vorbis_dec.bss)
    *(.aptx_dec.data.bss)
    *(.wtg_dec.data.bss)
    *(.g729.data.bss)
    *(.wtgv2_dec.data.bss)
    *(.wts.data.bss)
    *(.dts_dec.data.bss)
    *(.dts.data.bss)
 *(.ape_dec.data.bss)
 *(.ape.data.bss)
 *(.amr_dec.data.bss)
 *(.amr.data.bss)
 *(.m4a_dec.data.bss)
 *(.m4a.data.bss)
 *(.alac.data.bss)
 *(.llns_dns.bss)

 *(.audio_track_bss)

 *(.anc_bss)
 *(.anc_core_bss)
 *(.anc_user_bss)
 *(.anc_box_bss)
 *(.anc_btspp_bss)
 *(.anc_debug_bss)

    *(.jlsp_model_bss)
    *(.jlsp_ahs_bss)
 media_lib_bss_end = .;
        media_lib_bss_size = media_lib_bss_end - media_lib_bss_begin ;
        . = ALIGN(4);
    } > ram0

    .text ALIGN(32): SUBALIGN(4)
    {
        media_lib_text_begin = .;
        . = ALIGN(4);


    . = ALIGN(4);
    media_text_start = .;
    audio_sync_code_begin = .;
    *(.audio_sync_code)
    audio_sync_code_end = .;



    *(.jlsp_kws_common_code)
    *(.jlsp_kws_common_const)



    *(.jlsp_kws_yesno_code)
    *(.jlsp_kws_yesno_const)
    *(.kws_common_data_multi_57k)
    *(.jlsp_kws_phone_call_code)
    *(.jlsp_kws_phone_call_const)



    *(.jlsp_kws_india_english_music_code)
    *(.jlsp_kws_india_english_music_const)
    *(.jlsp_kws_india_english_phone_call_code)
    *(.jlsp_kws_india_english_phone_call_const)
    . = ALIGN(4);
    *(.bt_audioplc_code)
    *(.bt_audioplc_sparse_code)
    *(.bt_audioplc_const)
    *(.lf_audioplc_code)
    *(.lf_audioplc_sparse_code)
    *(.lf_audioplc_const)
    *(.lfaudio_plc.text.L2.run)

    . = ALIGN(4);
    *(.pcm_code)
    *(.pcm_const)


    *(.lhdc.text.const)
    *(.lhdc.text)
    *(.lhdc_dec.text.cache.L2.run)
    *(.lhdcv4_dec.text)
    *(.lhdcv4_dec.const)
 *(.lhdcv4_dec.text.cache.L2.run)
    . = ALIGN(4);



    *(.lhdc_v5.text.const)
    *(.lhdc_v5.text)
    *(.lhdc_v5_dec.text.cache.L2.run)

    *(.lhdcv5_dec.text)
    *(.lhdcv5_dec.const)
 *(.lhdcv5_dec.text.cache.L2.run)
    *(.ldac_enc.text)
    *(.ldac_enc.text.const)


    sbc_dec_code_begin = .;
    *(.sbc_code)
    *(.sbc_dec.text)
    *(.sbc_dec.text.cache.L2.run)
    . = ALIGN(4);
    sbc_dec_code_end = .;
    sbc_dec_code_size = sbc_dec_code_end - sbc_dec_code_begin ;
    sbc_dec_const_begin = .;
    *(.sbc_const)
    *(.sbc_dec.text.cache.L2.const)
    . = ALIGN(4);
    sbc_dec_const_end = .;
    sbc_dec_const_size = sbc_dec_const_end - sbc_dec_const_begin ;


    *(.sbc_eng_code)
    *(.sbc_eng_const)
    *(.bt_aac_dec.text)
    *(.bt_aac_dec.text.const)
    *(.btaac_rom_dec.text)
    *(.aac.text.const)
    *(.aac.text)
    *(.aac_code)
    *(.aac_const)
    *(.bt_aac_dec_core_sparse_code)
    *(.bt_aac_dec_eng_code)
    *(.bt_aac_dec_core_code)
    *(.bt_aac_dec_eng_const)
    *(.aac_encode_code)
    *(.aac_encode_const)
    *(.aac_enc.text.cache.L2.run)
    *(.aac_enc.text.cache.L2.const)
    *(.plc_code)
    *(.plc_const)

    *(.wtg_dec.text)
    *(.g729.text)
    *(.g729.text.const)
    *(.g729_code)
    *(.g729_const)
    *(.wtgv2_code)
    *(.wtgv2_const)
    *(.wtgv2dec_code)
    *(.wtgv2dec_const)
    *(.wtgv2dec_str)
    *(.wtg_decv2_sparse_code)
    *(.wtgv2_dec.text)
    *(.wts.text)
    *(.wts.text.const)
    *(.f2a_dec.text)
    *(.f2a.text)
    *(.f2a.text.const)

    *(.mp3_dec.text)
    *(.mp3.text)
    *(.mp3.text.const)
    *(.mp3tsy_dec.text)
    *(.mp3_code)
    *(.mp3_const)
    *(.mp3_decstream_const)
    *(.mp3_decstream_code)
    *(.mp3_decstream_sparse_code)
    *(.mp3_decstream_sparse_const)
    *(.mp3_dec_sparse_code)
    *(.mp3_dec_sparse_const)
    *(.mp3_dec_code)
    *(.mp3_dec_const)
    *(.mp3tsy_dec_code)
    *(.mty_code)
    *(.mp3tsy_dec_sparse_code)
    *(.mp3tsy_dec_const)
    *(.mty.text)
    *(.mty.text.const)
    *(.f2a_dec.text)
    *(.f2a.text)
    *(.f2a.text.const)

    *(.opus_enc.text)
    *(.opus_enc.text.const)
    *(.opus.text)
    *(.opus.text.const)
    *(.ogg_opus_dec.text)
    *(.ogg.text)
    *(.ogg.text.const)
    *(.ogg_vorbis_dec.text)
    *(.jlvodecode.text)
 *(.jlvodecode.text.const)
 *(.jlvodecode.text.cache.L2.code)
    *(.jlvoencode.text)
    *(.jlvoencode.text.const)
    *(.jlvoencode.text.cache.L2.code)

    *(.ape_dec.text)
    *(.ape_dec.text.const)
    *(.ape.text)
    *(.ape.text.const)
    *(.ape_dec_sparse_code)
    *(.ape_dec_sparse_const)
    *(.ape_dec_code)
    *(.ape_dec_const)
    *(.ape_const)
    *(.ape_code)

    *(.alac_const)
    *(.alac_code)
    *(.alac_dec_code)
    *(.wma_dec.text)
    *(.wma.text)
    *(.wma.text.const)
    *(.wma_code)
    *(.wma_const)
    *(.wma_dec_code)
    *(.wma_dec_const)
    *(.wma_dec_sparse_code)
    *(.wma_dec_sparse_const)
    *(.wma_decstream_const)
    *(.wma_decstream_code)
    *(.wma_decstream_sparse_code)
    *(.wma_decstream_sparse_const)

    *(.wav_dec.text)
    *(.wav.text)
    *(.wav.text.const)
    *(.wav_dec_sparse_code)
    *(.wav_dec_sparse_const)

    *(.wav_dec_code)
    *(.wav_dec_const)
    *(.wav_const)
    *(.wav_code)

    *(.wtg_dec_code )
    *(.wtg_dec_const)
    *(.wtg_dec_sparse_code)

    *(.sine_code)
    *(.sine_const)


    *(.aptx_dec.text)
    *(.aptx_dec.text.const)
    *(.amr_dec.text)
    *(.amr_dec.text.const)
    *(.amr.text)
    *(.amr.text.const)
    *(.amr_code)
    *(.amr_const)
    *(.amr_dec_sparse_code)
    *(.amr_dec_sparse_const)
    *(.amr_dec_const)
    *(.amr_dec_code)
 *(.amr_encode_code)
 *(.amr_encode_const)
    *(.audio_decoder_code)
    *(.audio_decoder_const)
    *(.audio_track_const)
    *(.audio_track_code)

    *(.dts_dec.text)
    *(.dts_dec.text.const)
    *(.dts.text)
    *(.dts.text.const)
    *(.dts_dec_ff_const)
    *(.dts_dec_sparse_code)
    *(.dts_dec_sparse_const)
    *(.dts_dec_const)
    *(.dts_code)
    *(.dts_dec_code)
    *(.flac_dec.text)
    *(.flac_dec.text.const)
    *(.flac.text)
    *(.flac.text.const)
    *(.flac_code)
    *(.flac_dec_code)
    *(.flac_dec_const)
    *(.flac_dec_sparse_code)
    *(.m4a_dec.text)
    *(.m4a_dec.text.const)
    *(.m4a_dec.bt_aac.text.const)
    *(.m4a.text)
    *(.m4a.text.const)
    *(.m4a_dec_code)
    *(.m4a_dec_ff_const)
    *(.m4a_dec_const)
    *(.m4a_const)
    *(.m4a_code)
    *(.m4a_dec_sparse_code)
    *(.m4a_dec_sparse_const)
    *(.alac.text)
    *(.alac.text.const)

    *(.mp3_encode_code)
    *(.mp3_encode_const)
    *(.mp3_enc_code)
    *(.mp3_enc_const)
    *(.mp3_enc_sparse_code)
    *(.mp3_enc_sparse_const)
    . = ALIGN(4);
    *(.mp2_encode_code)
    *(.mp2_encode_const)
    *(.mp2_encode_sparse_code)
    *(.mp2_encode_sparse_const)
    . = ALIGN(4);
    *(.adpcm_encode_code)
    *(.adpcm_encode_const)
    *(.adpcm_encode_sparse_code)
    *(.adpcm_encode_sparse_const)
    . = ALIGN(4);
    . = ALIGN(4);

    *(.lc3_dec.text.const)
    *(.lc3_dec.text)
    *(.lc3_enc.text.const)
    *(.lc3_enc.text)
    *(.lc3_enc.text.cache.L2.run)
    *(.lc3_dec.text.cache.L2.run)
    *(.lc3_codec_c_const)
    *(.lc3_codec_c_code)
    *(.lc3_codec_c_sparse_code)
    *(.lc3_codec_d_code)
    *(.lc3_codec_e_code)
 *(.lc3_plc_c_const)
 *(.lc3_plc_c_code)
    . = ALIGN(4);
 *(.jla_lw_codec_const)
 *(.jla_lw_codec_code)
 *(.jla_lw.const)
 *(.jla_lw.code)

 *(.jla_ll.const)
 *(.jla_ll.code)
 *(.jla_ll_codec.text)
 *(.jla_ll_codec.text.const)
 *(.jla_ll_codec.text.cache.L2.decode)
 *(.jla_ll_codec.text.cache.L2.const)
 *(.jla_ll_codec.text.cache.L2.run)


 *(.jla_v2_enc_const)
 *(.jla_v2_enc_code)
 *(.jla_v2_dec_const)
 *(.jla_v2_dec_code)
 *(.jla_v2_codec_c_const)
 *(.jla_v2_codec_c_code)
 *(.jla_v2_codec_ari_c_const)
 *(.jla_v2_codec_ari_c_code)
 *(.jla_v2_codec_c_sparse_code)
 *(.jla_v2_codec_e_code)
 *(.jla_v2_decoder_const)
 *(.jla_v2_decoder_code)
 *(.jla_v2_codec_d_code)
    *(.jla_v2_plc_c_const)
    *(.jla_v2_plc_c_code)

 *(.lc3plus_dec.text.cache.L2.run)
 *(.lc3plus_enc.text.cache.L2.run)
 *(.lc3plus_flt_codec_c_code)
    *(.lc3plus_flt_codec_c_const)
    *(.lc3plus_flt_codec_c_code)
 *(.lc3plus_flt_codec_c_sparse_code)
 *(.lc3plus_flt_codec_d_code)
 *(.lc3plus_flt_codec_e_code)
 *(.lc3plus_flt_codec_c_code)
    *(.speex_code)
    *(.speex_encoder_code)
    *(.opus_code)
    *(.opus_encoder_code)

    *(.audio_codec_code)



    *(.llns_dns_barktab.const)
    *(.llns_dns.const)
    *(.llns_dns.code)
    *(.seq2_params)





    *(.media_device_code)
    *(.media_device_const)
    *(.audio_encoder_code)
    *(.audio_encoder_const)
    *(.mixer_code)
    *(.mixer_const)
    *(.dec_server_code)
    *(.dec_server_const)
    *(.rec_server_code)
    *(.rec_server_const)
    *(.auto_mute_code)
    *(.auto_mute_const)
    *(.wireless_sync_code)
    *(.wireless_sync_const)

    anc_code_begin = .;
    *(.anc_user_const)
    *(.anc_user_code)
    *(.anc_const)
    *(.anc_code)
    *(.anc_core_const)
    *(.anc_core_code)
    *(.anc_box_const)
    *(.anc_box_code)
    *(.anc_btspp_const)
    *(.anc_btspp_code)
    *(.anc_debug_const)
    *(.anc_debug_code)
    anc_code_end = .;
    anc_code_size = anc_code_end - anc_code_begin;


    *(.bt_compressor_sparse_const)
    *(.bt_compressor_sparse_code)
    *(.compressor_sparse_code)
    *(.compressor_sparse_const)
    *(.drc_sparse_code)
    *(.drc_sparse_const)

    *(.bt_limiter_sparse_const)
    *(.bt_limiter_sparse_code)
    *(.limiter_sparse_code)
    *(.limiter_sparse_const)

    *(.bt_crossOver_sparse_const)
    *(.bt_crossOver_sparse_code)
    *(.crossOver_sparse_code)
    *(.crossOver_sparse_const)
    *(.reverb_cal_sparse_code)


    *(.reverb_cal_code)
    *(.reverb_cal_const)
    *(.platereverb_code)
    *(.platereverb_const)
    *(.audio_reverb_code)
    *(.audio_reverb_const)
    *(.reverb0_code)
    *(.reverb0_const)



    *(.audio_echo_code)
    *(.audio_echo_const)
    *(.echo_cal_code)
    *(.echo_cal_const)



    *(.audio_eq_code)
    *(.audio_eq_const)


    *(.audio_drc_code)
    *(.audio_drc_const)
    *(.drc_const)
    *(.drc_code)
    *(.sw_drc_code)
    *(.sw_drc_const)



    *(.howlings_phf_code)
    *(.howlings_phf_const)

    *(.notchhowling_code)
    *(.notchhowling_const)
    *(.notchhowling_sparse_code)
    *(.notchhowling_sparse_const)

    *(.howlings_phf_sparse_code)


    *(.audio_noisegate_code)
    *(.audio_noisegate_const)

    *(.noisegate_code)
    *(.noisegate_const)
    *(.noisegate_sparse_code)
    *(.noisegate_sparse_const)



    *(.audio_gain_code)
    *(.audio_gain_const)



    *(.dynamic_eq_code)
    *(.dynamic_eq_const)
    *(.dynamic_eq_detect_code)
    *(.dynamic_eq_detect_const)
    *(.dynamic_eq_sparse_code)
    *(.dynamic_eq_sparse_const)
    *(.dynamic_eq_detect_sparse_code)
    *(.dynamic_eq_detect_sparse_const)




    *(.audio_mic_effect_const)
    *(.audio_mic_effect_code)


    *(.audio_mic_stream_const)
    *(.audio_mic_stream_code)


    *(.audio_effect_adj_const)
    *(.audio_effect_adj_code)



    *(.audio_vbass_code)
    *(.audio_vbass_const)
    *(.vbss_code)
    *(.vbss_const)
    *(.vbss_sparse_code)
    *(.vbss_sparse_const)


    *(.pitchshifter_code)
    *(.pitchshifter_const)
    *(.audio_pitch_code)
    *(.audio_pitch_const)
    *(.audio_pitchspeed_code)
    *(.audio_pitchspeed_const)
    *(.pitchshifter_sparse_code)


    *(.audio_surround_code)
    *(.audio_surround_const)
    *(.sur_cal_common_code)
    *(.sur_TYPE0_cal_code)
    *(.sur_TYPE1_cal_code)
    *(.sur_TYPE0_cal_const)
    *(.sur_TYPE1_cal_const)

    *(.sur_LRDRIFT2_cal_code)
    *(.sur_LRDRIFT2_cal_const)
    *(.sur_ROTATE_cal_code)
    *(.sur_ROTATE_cal_const)
    *(.sur_LRDRIFT_cal_code)
    *(.sur_LRDRIFT_cal_const)
    *(.sur_cal_sparse_code)

 *(.limiter.text)
    *(.limiter.text.const)
 *(.limiter.text.cache.L2.code)
 *(.limiter.text.cache.L2.const)


 *(.multiband_limiter.text)
 *(.multiband_limiter.text.const)


    *(.multiband_crossover.text)
 *(.multiband_crossover.text.const)


    *(.multiband_drc.text)
 *(.multiband_drc.text.const)


 *(.virtual_surround_pro.text)
 *(.virtual_surround_pro.text.const)
 *(.sas.text.cache.L2.code)
 *(.sas.text.cache.L2.const)
    *(.sas.text)
    *(.sas.text.code)


    *(.iir_filter.text.cache.L2.code)
    *(.iir_filter.text.cache.L2.const)
    *(.iir_filter.text)
    *(.iir_filter.text.const)
 *(.sof_eq.text)
 *(.sof_eq.text.const)



 *(.Phaser.text.cache.L2.code)






 *(.flanger.text.cache.L2.code)





 *(.chorus_adv.text.cache.L2.code)





 *(.pingpong_echo.text.cache.L2.code)





 *(.distortion.text.cache.L2.code)
 *(.distortion.text.cache.L2.const)





 *(.freq_compressor.text.cache.L2.code)
 *(.freq_compressor.text.cache.L2.const)



 *(.gain_mix.text.cache.L2.code)
 *(.gain_mix.text.cache.L2.const)



    *(.jlsp_model_data)
    *(.jlsp_model_const)
    *(.jlsp_model_code)
    *(.jlsp_ahs_data)
    *(.jlsp_ahs_const)
    *(.jlsp_ahs_code)

    . = ALIGN(4);
    media_code_begin = .;
    *(.media.*.text)
    . = ALIGN(4);

    *(.app_audio_code)
    *(.app_audio_const)

    *(.compressor_code)
    *(.compressor_const)
    *(.bt_compressor_const)
    *(.bt_compressor_code)

    *(.crossOver_code)
    *(.crossOver_const)
    *(.bt_crossOver_const)
    *(.bt_crossOver_code)

    *(.limiter_code)
    *(.limiter_const)
    *(.bt_limiter_const)
    *(.bt_limiter_code)
    *(.drc_const)
    *(.drc_code)

    *(.audio_gain_code)
    *(.audio_gain_const)

    *(.vbss_code)
    *(.vbss_const)
    *(.vbss_sparse_code)
    *(.vbss_sparse_const)

    *(.specshow_code)
    *(.specshow_const)
    *(.specshow_sparse_code)
    *(.specshow_sparse_const)
    *(.spectrum_fft_code)
    *(.spectrum_fft_const)
    *(.spectrum_eq_code)
    *(.spectrum_eq_const)
    *(.audio_vocal_remove_code)


    . = ALIGN(4);
    *(.sur_cal_const)
    *(.sur_cal_code)
    . = ALIGN(4);
    *(.lib_pitchshift_code)
    *(.lib_pitchshift_const)
    *(.resample_fastcal_sparse_code)
    *(.resample_fastcal_code)
    *(.resample_fastcal_const)

 . = ALIGN(4);
 user_effects_online_adjust_begin = .;
    KEEP(*(.user_effects_online_adjust))
 user_effects_online_adjust_end = .;

    . = ALIGN(4);
    _audio_decoder_begin = .;
    PROVIDE(audio_decoder_begin = .);
KEEP(*(.audio_decoder))
    _audio_decoder_end = .;
    PROVIDE(audio_decoder_end = .);

    _audio_encoder_begin = .;
    PROVIDE(audio_encoder_begin = .);
KEEP(*(.audio_encoder))
    _audio_encoder_end = .;
    PROVIDE(audio_encoder_end = .);

    _audio_package_begin = .;
    PROVIDE(audio_package_begin = .);
KEEP(*(.audio_package))
    _audio_package_end = .;
    PROVIDE(audio_package_end = .);

    _audio_dev_begin = .;
    PROVIDE(audio_dev_begin = .);
KEEP(*(.audio_device))
    _audio_dev_end = .;
    PROVIDE(audio_dev_end = .);

    _audio_hwaccel_begin = .;
    PROVIDE(audio_hwaccel_begin = .);
KEEP(*(.audio_hwaccel))
    _audio_hwaccel_end = .;
    PROVIDE(audio_hwaccel_end = .);

    media_code_end = .;
    . = ALIGN(4);
    media_code_size = media_code_end - media_code_begin;

    . = ALIGN(4);
    media_text_end = .;
 media_lib_text_end = .;
        media_lib_text_size = media_lib_text_end - media_lib_text_begin ;
        . = ALIGN(4);
    } > code0
}






SECTIONS
{
    .data : ALIGN(4)
    {
  . = ALIGN(4);
        system_data_start = .;

  _video_subdev_begin = .;
  PROVIDE(video_subdev_begin = .);
  KEEP(*(.video_subdev.0))
  KEEP(*(.video_subdev.1))
  KEEP(*(.video_subdev.2))
  KEEP(*(.video_subdev.3))
  KEEP(*(.video_subdev.4))
  KEEP(*(.video_subdev.5))
  _video_subdev_end = .;
  PROVIDE(video_subdev_end = .);

  _audio_subdev_begin = .;
  PROVIDE(audio_subdev_begin = .);
  KEEP(*(.audio_subdev.0))
  KEEP(*(.audio_subdev.1))
  KEEP(*(.audio_subdev.2))
  KEEP(*(.audio_subdev.3))
  _audio_subdev_end = .;
  PROVIDE(audio_subdev_end = .);

  _iic_device_begin = .;
  PROVIDE(iic_device_begin = .);
  KEEP(*(.iic))
  _iic_device_end = .;
  PROVIDE(iic_device_end = .);

        _avin_spi_device_begin = .;
  PROVIDE(avin_spi_device_begin = .);
  KEEP(*(.sw_spi))
  _avin_spi_device_end = .;
  PROVIDE(avin_spi_device_end = .);

        _camera_dev_begin = .;
        PROVIDE(camera_dev_begin = .);
  KEEP(*(.camera_dev))
        _camera_dev_end = .;
        PROVIDE(camera_dev_end = .);

  _video_dev_begin = .;
  PROVIDE(video_dev_begin = .);
  KEEP(*(.video_device))
  _video_dev_end = .;
  PROVIDE(video_dev_end = .);

  _key_driver_ops_begin = .;
  PROVIDE(key_driver_ops_begin = .);
  KEEP(*(.key_driver_ops))
  _key_driver_ops_end = .;
  PROVIDE(key_driver_ops_end = .);

  _touch_driver_begin = .;
  PROVIDE(touch_driver_begin = .);
  KEEP(*(.touch_driver))
  _touch_driver_end = .;
  PROVIDE(touch_driver_end = .);

  _static_hi_timer_begin = .;
  PROVIDE(static_hi_timer_begin = .);
  KEEP(*(.hi_timer))
  _static_hi_timer_end = .;
  PROVIDE(static_hi_timer_end = .);

  _sys_cpu_timer_begin = .;
  PROVIDE(sys_cpu_timer_begin = .);
  KEEP(*(.sys_cpu_timer))
  _sys_cpu_timer_end = .;
  PROVIDE(sys_cpu_timer_end = .);

     _sys_config_begin = .;
     PROVIDE(sys_config_begin = .);
     KEEP(*(.sys_cfg))
     _sys_config_end = .;
     PROVIDE(sys_config_end = .);

     _sys_fat_begin = .;
     PROVIDE(sys_fat_begin = .);
     KEEP(*(.fs_fat))
     _sys_fat_end = .;
     PROVIDE(sys_fat_end = .);

  _app_begin = .;
  PROVIDE(app_begin = .);
  KEEP(*(.app))
  _app_end = .;
  PROVIDE(app_end = .);

     *(.crypto_ecdh_data)
     *(.crypto_data)

     *(.mem_data)
        *(.os_port_data)

  *(.os_str)
        *(.os_data)

     *(.uECC_data)
     *(.ECDH_sample_data)

 . = ALIGN(4);
         __movable_slot_start = .;
         *(movable.slot.*);
         __movable_slot_end = .;

 . = ALIGN(32);
        system_data_end = .;


        *(.data*)
        *(.*.data)

        . = ALIGN(32);
    } > ram0

    .bss (NOLOAD) :ALIGN(4)
    {
        system_bss_start = .;
        . = ALIGN(4);
        *(.os_bss)
        *(.mem_heap)
        *(.mem_bss)
        *(.os_port_bss)

        *(.uECC_bss)
        *(.ECDH_sample_bss)
 . = ALIGN(4);

        system_bss_end = .;

        *(.*.bss)
        *(.bss.*)
        *(.*.data.bss)
        . = ALIGN(4);
        *(.*.data.bss.nv)

        . = ALIGN(32);
    } > ram0

    .text : ALIGN(4)
    {
  . = ALIGN(4);
        system_text_start = .;

   _device_node_begin = .;
     PROVIDE(device_node_begin = .);
     KEEP(*(.device))
     _device_node_end = .;
     PROVIDE(device_node_end = .);

  config_target_begin = .;
     PROVIDE(config_target_begin = .);
     KEEP(*(.config_target))
  config_target_end = .;
     PROVIDE(config_target_end = .);

     system_code_begin = .;
     KEEP(*(.system.*.text))
     system_code_end = .;
  . = ALIGN(4);
  system_code_size = system_code_end - system_code_begin;

     _lib_version_begin = .;
     PROVIDE(lib_version_begin = .);
     KEEP(*(.lib_version))
     _lib_version_end = .;
     PROVIDE(lib_version_end = .);

  _initcall_begin = .;
  PROVIDE(initcall_begin = .);
     KEEP(*(.initcall))
  _initcall_end = .;
  PROVIDE(initcall_end = .);

  _early_initcall_begin = .;
  PROVIDE(early_initcall_begin = .);
  KEEP(*(.early.initcall))
  _early_initcall_end = .;
  PROVIDE(early_initcall_end = .);

  _late_initcall_begin = .;
  PROVIDE(late_initcall_begin = .);
  KEEP(*(.late.initcall))
  _late_initcall_end = .;
  PROVIDE(late_initcall_end = .);

  _platform_initcall_begin = .;
  PROVIDE(platform_initcall_begin = .);
  KEEP(*(.platform.initcall))
  _platform_initcall_end = .;
  PROVIDE(platform_initcall_end = .);

  _module_initcall_begin = .;
  PROVIDE(module_initcall_begin = .);
  KEEP(*(.module.initcall))
  _module_initcall_end = .;
  PROVIDE(module_initcall_end = .);

  platform_uninitcall_begin = .;
  KEEP(*(.platform.uninitcall))
  platform_uninitcall_end = .;

  _sys_event_handler_begin = .;
  PROVIDE(sys_event_handler_begin = .);
  KEEP(*(.sys_event.4.handler))
  KEEP(*(.sys_event.3.handler))
  KEEP(*(.sys_event.2.handler))
  KEEP(*(.sys_event.1.handler))
  KEEP(*(.sys_event.0.handler))
  _sys_event_handler_end = .;
  PROVIDE(sys_event_handler_end = .);

  _syscfg_arg_begin = .;
  PROVIDE(syscfg_arg_begin = .);
  KEEP(*(.syscfg.arg))
  _syscfg_arg_end = .;
  PROVIDE(syscfg_arg_end = .);

  _syscfg_handler_begin = .;
  PROVIDE(syscfg_handler_begin = .);
  KEEP(*(.syscfg.handler))
  _syscfg_handler_end = .;
  PROVIDE(syscfg_handler_end = .);

  _syscfg_ops_begin = .;
  PROVIDE(syscfg_ops_begin = .);
  KEEP(*(.syscfg.2.ops))
  KEEP(*(.syscfg.1.ops))
  KEEP(*(.syscfg.0.ops))
  _syscfg_ops_end = .;
  PROVIDE(syscfg_ops_end = .);

  _server_info_begin = .;
  PROVIDE(server_info_begin = .);
  KEEP(*(.server_info))
  _server_info_end = .;
  PROVIDE(server_info_end = .);

  _bus_device_begin = .;
  PROVIDE(bus_device_begin = .);
  KEEP(*(.bus_device))
  _bus_device_end = .;
  PROVIDE(bus_device_end = .);

     _sys_power_hal_ops_begin = .;
     PROVIDE(sys_power_hal_ops_begin = .);
     KEEP(*(.sys_power_hal_ops))
     _sys_power_hal_ops_end = .;
     PROVIDE(sys_power_hal_ops_end = .);


        memory_defrag_lock_begin = .;
  KEEP(*(.memory_defrag_lock))
  memory_defrag_lock_end = .;


     crypto_begin = .;
     *(.crypto_ecdh_code)
     *(.crypto_ecdh_const)

     *(.crypto_bigint_code)
     *(.crypto_bigint_const)

     *(.crypto_code)
     *(.crypto_const)

     *(.ECDH_sample_code)
     *(.ECDH_sample_const)

     *(.uECC_code)
     *(.uECC_const)

     *(.hmac_code)
     *(.hmac_const)

     *(.hash_sample_code)
     *(.hash_sample_const)

     *(.aes_cmac_sample_code)
     *(.aes_cmac_sample_const)
     crypto_end = .;
     crypto_size = . - crypto_begin;

        *(.mem_code)
        *(.mem_const)

        *(.os_port_code)
        *(.os_port_const)

        *(.os_const)

  . = ALIGN(4);
  *(.os_code)
  . = ALIGN(4);

        *(.math_fast_funtion_code)

        *(.bank_critical_code)

        __movable_function_start = .;
        *(movable.text.*);
        *(movable.stub.*);
        *(movable.region.*);

 . = ALIGN(4);
        __movable_function_end = .;
        __movable_function_size = __movable_function_end - __movable_function_start;

        system_text_end = .;


        system_code_total_size = system_text_end - system_text_start;


  *(.*.text)
  *(.*.text.const)
        *(.*.text.const.cache.L2)
        *(.*.text.cache.L2*)
  *(.*.text.cache.L1*)
  *(.*.const)
        *(.text.*)
        *(.const.*)

  . = ALIGN(4);

  *(.LOG_TAG_CONST*)
        *(.rodata*)
  . = ALIGN(32);
    } > code0

 .data_code ALIGN(32):
 {
  . = ALIGN(32);
    } > ram0
}



ASSERT(ADDR(.mmu_tlb) <= (0x7EC4000+0),"mmu tlb location unreasonable !!!");


ASSERT(FREE_DACHE_WAY <= 3,"cache ram size config err !!!");
ASSERT(FREE_IACHE_WAY <= 3,"cache ram size config err !!!");



text_begin = ADDR(.text);
text_size = SIZEOF(.text);
text_end = text_begin + text_size;
ASSERT((text_size % 4) == 0,"!!! text_size Not Align 4 Bytes !!!");

_sdk_text_addr = text_begin;
_sdk_text_size = text_size;
_sdk_text_addr_end = _sdk_text_addr + _sdk_text_size;


bss_begin = ADDR(.bss);
bss_size = SIZEOF(.bss);
bss_end = bss_begin + bss_size;
ASSERT((bss_size % 4) == 0,"!!! bss_size Not Align 4 Bytes !!!");

boot_info_addr = ADDR(.boot_info);
boot_info_size = SIZEOF(.boot_info);


data_addr = ADDR(.data);
data_begin = text_begin + text_size;
data_size = SIZEOF(.data);
ASSERT((data_size % 4) == 0,"!!! data_size Not Align 4 Bytes !!!");

data_code_addr = ADDR(.data_code);
data_code_begin = data_begin + data_size;
data_code_size = SIZEOF(.data_code);
ASSERT((data_code_size % 4) == 0,"!!! data_code_size Not Align 4 Bytes !!!");
ps_ram_data_code_begin = data_code_begin + data_code_size;

ps_ram_data_code_addr = ADDR(.ps_ram_data_code);
ps_ram_data_code_size = SIZEOF(.ps_ram_data_code);


dcache_ram_bss_begin = ADDR(.dcache_ram_bss);
dcache_ram_bss_size = SIZEOF(.dcache_ram_bss);
dcache_ram_bss_end = dcache_ram_bss_begin + dcache_ram_bss_size;
ASSERT((dcache_ram_bss_size % 4) == 0,"!!! dcache_ram_bss_size Not Align 4 Bytes !!!");

dcache_ram_data_addr = ADDR(.dcache_ram_data);
dcache_ram_data_begin = ps_ram_data_code_begin + ps_ram_data_code_size;
dcache_ram_data_size = SIZEOF(.dcache_ram_data);
ASSERT((dcache_ram_data_size % 4) == 0,"!!! dcache_ram_data_size Not Align 4 Bytes !!!");


icache_ram_bss_begin = ADDR(.icache_ram_bss);
icache_ram_bss_size = SIZEOF(.icache_ram_bss);
icache_ram_bss_end = icache_ram_bss_begin + icache_ram_bss_size;
ASSERT((icache_ram_bss_size % 4) == 0,"!!! icache_ram_bss_size Not Align 4 Bytes !!!");

icache_ram_data_code_addr = ADDR(.icache_ram_data_code);
icache_ram_data_code_begin = dcache_ram_data_begin + dcache_ram_data_size;
icache_ram_data_code_size = SIZEOF(.icache_ram_data_code);
ASSERT((icache_ram_data_code_size % 4) == 0,"!!! icache_ram_data_code_size Not Align 4 Bytes !!!");



bank_code_load_addr = icache_ram_data_code_begin + icache_ram_data_code_size;





ASSERT(0x1000000 > text_size,"check sdk_config.h CONFIG_FLASH_SIZE < text_size");
ASSERT(_HEAP_BEGIN >= bss_begin,"_HEAP_BEGIN < bss_begin");
ASSERT(_HEAP_BEGIN >= data_addr,"_HEAP_BEGIN < data_addr");
ASSERT(_HEAP_BEGIN >= data_code_addr,"_HEAP_BEGIN < data_code_addr");



PROVIDE(HEAP_BEGIN = _HEAP_BEGIN);
PROVIDE(HEAP_END = _HEAP_END);
_MALLOC_SIZE = _HEAP_END - _HEAP_BEGIN;
PROVIDE(MALLOC_SIZE = _HEAP_END - _HEAP_BEGIN);

ASSERT(MALLOC_SIZE >= 0x8000, "heap space too small !")




report_text_beign = ADDR(.text);
report_text_size = SIZEOF(.text);
report_text_end = report_text_beign + report_text_size;

report_mmu_tlb_begin = ADDR(.mmu_tlb);
report_mmu_tlb_size = SIZEOF(.mmu_tlb);
report_mmu_tlb_end = report_mmu_tlb_begin + report_mmu_tlb_size;

report_boot_info_begin = ADDR(.boot_info);
report_boot_info_size = SIZEOF(.boot_info);
report_boot_info_end = report_boot_info_begin + report_boot_info_size;

report_irq_stack_begin = ADDR(.irq_stack);
report_irq_stack_size = SIZEOF(.irq_stack);
report_irq_stack_end = report_irq_stack_begin + report_irq_stack_size;

report_data_begin = ADDR(.data);
report_data_size = SIZEOF(.data);
report_data_end = report_data_begin + report_data_size;

report_bss_begin = ADDR(.bss);
report_bss_size = SIZEOF(.bss);
report_bss_end = report_bss_begin + report_bss_size;

report_data_code_begin = ADDR(.data_code);
report_data_code_size = SIZEOF(.data_code);
report_data_code_end = report_data_code_begin + report_data_code_size;

report_overlay_begin = __report_overlay_begin;
report_overlay_size = __report_overlay_end - __report_overlay_begin;
report_overlay_end = __report_overlay_end;

report_heap_beign = _HEAP_BEGIN;
report_heap_size = _HEAP_END - _HEAP_BEGIN;
report_heap_end = _HEAP_END;

ps_ram_bss_addr = ADDR(.ps_ram_bss);
ps_ram_bss_size = SIZEOF(.ps_ram_bss);

ps_ram_noinit_addr = ADDR(.ps_ram_noinit);
ps_ram_noinit_size = SIZEOF(.ps_ram_noinit);

ps_ram_size = PSRAM_SIZE;

PROVIDE(PSRAM_HEAP_BEGIN = _PSRAM_HEAP_BEGIN);
PROVIDE(PSRAM_HEAP_END = _PSRAM_HEAP_END);
_PSRAM_MALLOC_SIZE = _PSRAM_HEAP_END - _PSRAM_HEAP_BEGIN;
PROVIDE(PSRAM_MALLOC_SIZE = _PSRAM_HEAP_END - _PSRAM_HEAP_BEGIN);


br33_PHY_RAM_SIZE = PHY_RAM_SIZE;
br33_SDK_RAM_SIZE = report_mmu_tlb_size + report_boot_info_size + report_irq_stack_size + report_data_size + report_bss_size + report_overlay_size + report_data_code_size + report_heap_size;






PMC_RAM_BEG = 0x7E40000;
PMC_RAM_END = 0x7E60000;



PMC_RAM_SIZE = 0;


MEMORY {
    pmc_ram(rwx) : ORIGIN = PMC_RAM_BEG, LENGTH = PMC_RAM_SIZE
    }

    SECTIONS {
    . = ORIGIN(pmc_ram);
    .pmc_ram_data_code ALIGN(32):
    {
        *(.pmc_ram_data)
        * (.pmc_ram_code)
        . = ALIGN(4);
    } > pmc_ram

    .pmc_ram_bss ALIGN(32):
    {
        *(.pmc_bss)
        . = ALIGN(4);
    } > pmc_ram

    .pmc_ram_noinit ALIGN(32):
    {
        *(.pmc_noinit)
        . = ALIGN(4);
    } > pmc_ram

    _PMC_RAM_HEAP_BEGIN = .;
    _PMC_RAM_HEAP_END = PMC_RAM_END;
}

pmc_ram_bss_begin = ADDR(.pmc_ram_bss);
pmc_ram_bss_size = SIZEOF(.pmc_ram_bss);
pmc_ram_bss_end = pmc_ram_bss_begin + pmc_ram_bss_size;
ASSERT((pmc_ram_bss_size % 4) == 0, "!!! pmc_ram_bss_size Not Align 4 Bytes !!!");

pmc_ram_data_code_begin = icache_ram_data_code_begin + icache_ram_data_code_size;
pmc_ram_data_code_addr = ADDR(.pmc_ram_data_code);
pmc_ram_data_code_size = SIZEOF(.pmc_ram_data_code);
ASSERT((pmc_ram_data_code_size % 4) == 0, "!!! pmc_ram_data_code_size Not Align 4 Bytes !!!");

