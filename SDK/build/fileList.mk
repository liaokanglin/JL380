










objs += $(ROOT)/apps/common/video/avilib/avilib.o $(ROOT)/apps/common/video/avilib/platform.o




objs += $(ROOT)/apps/common/video/libmov/api/libmov_alloc.o $(ROOT)/apps/common/video/libmov/api/mp4_file_io.o $(ROOT)/apps/common/video/libmov/api/mp4_muxer.o $(ROOT)/apps/common/video/libmov/src/codec/mpeg4-aac-asc.o $(ROOT)/apps/common/video/libmov/src/codec/mpeg4-aac.o $(ROOT)/apps/common/video/libmov/src/codec/mpeg4-annexbtomp4.o $(ROOT)/apps/common/video/libmov/src/codec/mpeg4-avc.o $(ROOT)/apps/common/video/libmov/src/libmov/fmp4-reader.o $(ROOT)/apps/common/video/libmov/src/libmov/fmp4-writer.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-avc1.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-dinf.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-elst.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-esds.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-ftyp.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-hdlr.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-hdr.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-iods.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-leva.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-mdhd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-mehd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-mfhd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-minf.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-mvhd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-opus.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-reader.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-sidx.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stco.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stsc.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stsd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stss.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stsz.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stts.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tag.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tfdt.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tfhd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tfra.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tkhd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-track.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-trex.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-trun.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tx3g.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-udta.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-vpcc.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-writer.o




objs += $(ROOT)/apps/common/video/mpi_app/audio/app_video_audio_rec.o $(ROOT)/apps/common/video/mpi_app/audio/pcm_write_demo.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_display.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_event.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_mpi.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_net_stream.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_osd.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_photo.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_rec.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_src.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_stream_media.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_uvc.o $(ROOT)/apps/common/video/mpi_app/camera/cam_uvc_jpeg_check.o
objs += $(ROOT)/apps/common/video/mpi_app/mpi_camera_demo.o $(ROOT)/apps/common/video/mpi_app/mpi_playback_demo.o
objs += $(ROOT)/apps/common/video/mpi_demo/decoder/mpi_jpeg_vdec.o $(ROOT)/apps/common/video/mpi_demo/decoder/mpi_vdec_vpss.o $(ROOT)/apps/common/video/mpi_demo/encoder/mpi_vi_vpss.o $(ROOT)/apps/common/video/mpi_demo/encoder/mpi_vi_vpss_venc.o $(ROOT)/apps/common/video/mpi_demo/h264/mpi_h264_vpss_vo.o $(ROOT)/apps/common/video/mpi_demo/h264/mpi_vi_vpss_h264.o $(ROOT)/apps/common/video/mpi_demo/h264/mpi_vi_vpss_h264_avi.o
objs += $(ROOT)/apps/common/video/mpi_app/playback/app_playback_demux.o $(ROOT)/apps/common/video/mpi_app/playback/app_playback_event.o $(ROOT)/apps/common/video/mpi_app/playback/app_playback_image.o $(ROOT)/apps/common/video/mpi_app/playback/app_playback_mpi.o $(ROOT)/apps/common/video/mpi_app/playback/app_playback_video.o




objs += $(ROOT)/apps/common/video/mpi_app/lvgl_video_obj/lvgl_video_init.o
objs += $(ROOT)/apps/common/device/usb/device/msd_upgrade.o
objs += $(ROOT)/apps/common/device/usb/usb_host_config.o $(ROOT)/apps/common/device/usb/host/usb_bulk_transfer.o $(ROOT)/apps/common/device/usb/host/usb_ctrl_transfer.o $(ROOT)/apps/common/device/usb/host/usb_host.o






objs += $(ROOT)/apps/common/device/usb/host/usb_storage.o
 objs += $(ROOT)/apps/common/device/usb/host/usb_video.o $(ROOT)/apps/common/device/usb/host/uvc_host.o $(ROOT)/apps/common/device/usb/host/uvc_jpeg_demo.o $(ROOT)/apps/common/device/usb/host/videobuf_stub.o



objs += $(ROOT)/apps/common/device/usb/host/usbnet.o
objs += $(ROOT)/apps/common/device/usb/usb_epbuf_manager.o $(ROOT)/apps/common/device/usb/usb_task.o $(ROOT)/apps/common/device/usb/usb_multiplex.o
objs += $(ROOT)/apps/common/ui/lcd/lcd_lvgl_api.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/jlgpu_filter_test.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/jlgpu_image_filters.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_disp.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_disp_template.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_fs.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_fs_template.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_indev.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_indev_template.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_lcd.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_lcd_stm32_template.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_video_disp.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/osal/lv_example_osal.o $(ROOT)/apps/common/ui/lvgl_v9/lvgl_v9_deinit.o $(ROOT)/apps/common/ui/lvgl_v9/lvgl_v9_main.o $(ROOT)/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu.o
objs += $(ROOT)/apps/common/third_party_profile/jieli/online_db/spp_online_db.o $(ROOT)/apps/common/third_party_profile/jieli/online_db/online_db_deal.o $(ROOT)/apps/common/third_party_profile/jieli/trans_data_demo/spp_trans_data.o $(ROOT)/apps/common/third_party_profile/jieli/trans_data_demo/le_trans_data.o $(ROOT)/apps/common/third_party_profile/wechat_sport/wechat_sport_demo.o $(ROOT)/apps/common/third_party_profile/multi_protocol_common.o $(ROOT)/apps/common/third_party_profile/multi_protocol_event.o $(ROOT)/apps/common/third_party_profile/multi_protocol_main.o

objs += $(ROOT)/apps/common/third_party_profile/media_spp/media_spp.o

objs += $(ROOT)/apps/common/third_party_profile/common/3th_profile_api.o $(ROOT)/apps/common/third_party_profile/common/custom_cfg.o $(ROOT)/apps/common/third_party_profile/common/mic_rec.o

objs += $(ROOT)/apps/common/third_party_profile/jieli/rcsp/ble_rcsp_multi_common.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/ble_rcsp_server.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/ble_rcsp_multi_client.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/gatt_over_edr_app.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/adv/ble_rcsp_adv.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp_config.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp_task.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp_event.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp_manage.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp_bt_manage.o


objs += $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_cmd_recieve.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_cmd_recieve_no_respone.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_cmd_respone.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_data_recieve.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_data_recieve_no_respone.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_data_respone.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_cmd_user.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_command.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_switch_device.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/rcsp_setting_opt.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/rcsp_setting_sync.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/rcsp_adv_bluetooth.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/rcsp_screen_box_earphone_info.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_eq_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_high_low_vol_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_music_info_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_vol_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_color_led_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_karaoke_eq_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_karaoke_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_anc_voice.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_anc_voice_key.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_hearing_aid_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_bt_name_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_key_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_led_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_mic_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_time_stamp_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_work_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_adaptive_noise_reduction.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_ai_no_pick.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_scene_noise_reduction.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_wind_noise_detection.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_voice_enhancement_mode.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_1t2_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_misc_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_misc_reverbration_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_misc_drc_setting.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/rcsp_device_feature.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/rcsp_device_status.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_fm_func.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_rtc_func.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_music_func.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_linein_func.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_bt_func.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_pc_func.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_update/rcsp_update.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_update/rcsp_update_tws.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_update/rcsp_ch_loader_download.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/external_flash/rcsp_extra_flash_cmd.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/external_flash/rcsp_extra_flash_opt.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/file_transfer.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/file_delete.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/dev_format.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/file_trans_back.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/file_bluk_trans_prepare.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/file_simple_transfer.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/sensors_data_opt.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/sport_data_func.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/sensor_log_notify.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/nfc_data_opt.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/sport_info_opt.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/sport_info_sync.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/browser/rcsp_browser.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/watch_expand/rcsp_watch_info.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/watch_expand/rcsp_watch_device_config.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/watch_expand/rcsp_common_info_res_file_handler.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/stream_media/stream_media.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/stream_media/jlstm_spp.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/stream_media/audio_video_control.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/stream_media/ai_dialogue_control.o






objs += $(ROOT)/apps/common/third_party_profile/jieli/rcsp/client/rcsp_c_cmd_recieve.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/client/rcsp_c_cmd_recieve_no_response.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/client/rcsp_c_cmd_response.o $(ROOT)/apps/common/third_party_profile/jieli/rcsp/client/rcsp_m_update/rcsp_update_master.o
objs += $(ROOT)/apps/common/third_party_profile/jieli/screen_trans/screen_ear_protocol_received.o $(ROOT)/apps/common/third_party_profile/jieli/screen_trans/smartbox_user_app.o $(ROOT)/apps/common/third_party_profile/jieli/stream_media/stream_media_core.o $(ROOT)/apps/common/third_party_profile/jieli/stream_media/stream_media_device_config.o $(ROOT)/apps/common/third_party_profile/jieli/stream_media/stream_media_protocol.o


objs += $(ROOT)/apps/common/third_party_profile/swift_pair/swift_pair_protocol.o

objs += $(ROOT)/apps/common/third_party_profile/custom_protocol_demo/custom_protocol.o $(ROOT)/apps/common/third_party_profile/custom_protocol_demo/custom_protocol_ble_multi.o $(ROOT)/apps/common/third_party_profile/custom_protocol_demo/custom_ble_master_demo.o $(ROOT)/apps/common/third_party_profile/custom_protocol_demo/custom_ble_master_test.o


objs += $(ROOT)/apps/common/third_party_profile/bt_fmy/ble_fmy.o $(ROOT)/apps/common/third_party_profile/bt_fmy/ble_fmy_fmna.o $(ROOT)/apps/common/third_party_profile/bt_fmy/ble_fmy_ota.o $(ROOT)/apps/common/third_party_profile/bt_fmy/ble_fmy_modet.o


objs += $(ROOT)/apps/common/third_party_profile/interface/app_protocol_api.o $(ROOT)/apps/common/third_party_profile/interface/app_protocol_ota.o $(ROOT)/apps/common/third_party_profile/interface/app_protocol_common.o $(ROOT)/apps/common/third_party_profile/interface/app_protocol_gma.o $(ROOT)/apps/common/third_party_profile/interface/app_protocol_dma.o $(ROOT)/apps/common/third_party_profile/interface/app_protocol_mma.o $(ROOT)/apps/common/third_party_profile/interface/app_protocol_tme.o

objs += $(ROOT)/apps/common/third_party_profile/alipay/le_alipay.o
objs += $(ROOT)/audio/framework/plugs/source/adc_file.o $(ROOT)/audio/framework/nodes/volume_node.o $(ROOT)/audio/framework/node_list.o

objs += $(ROOT)/audio/framework/nodes/plc_node.o
objs += $(ROOT)/audio/framework/plugs/source/esco_file.o $(ROOT)/audio/framework/nodes/esco_tx_node.o



objs += $(ROOT)/audio/framework/plugs/source/a2dp_file.o $(ROOT)/audio/framework/plugs/source/a2dp_streamctrl.o
objs += $(ROOT)/audio/framework/nodes/cvp_sms_node.o


objs += $(ROOT)/audio/framework/nodes/cvp_dms_node.o
objs += $(ROOT)/audio/framework/nodes/ai_tx_node.o $(ROOT)/audio/framework/nodes/a2dp_tx_node.o







objs += $(ROOT)/audio/framework/nodes/video_tx_node.o $(ROOT)/audio/interface/recoder/video_voice_recoder.o



objs += $(ROOT)/audio/framework/nodes/video_rx_file.o $(ROOT)/audio/interface/player/video_rx_player.o



objs += $(ROOT)/audio/framework/nodes/ai_rx_file.o $(ROOT)/audio/interface/player/ai_rx_player.o
objs += $(ROOT)/audio/common/audio_node_config.o $(ROOT)/audio/common/audio_dvol.o $(ROOT)/audio/common/audio_general.o $(ROOT)/audio/common/audio_build_needed.o $(ROOT)/audio/common/online_debug/aud_data_export.o $(ROOT)/audio/common/online_debug/audio_online_debug.o $(ROOT)/audio/common/online_debug/audio_capture.o $(ROOT)/audio/common/audio_plc.o $(ROOT)/audio/common/audio_noise_gate.o $(ROOT)/audio/common/audio_ns.o $(ROOT)/audio/common/audio_utils.o $(ROOT)/audio/common/audio_export_demo.o $(ROOT)/audio/common/amplitude_statistic.o $(ROOT)/audio/common/frame_length_adaptive.o $(ROOT)/audio/common/bt_audio_energy_detection.o $(ROOT)/audio/common/audio_event_handler.o $(ROOT)/audio/common/debug/audio_debug.o $(ROOT)/audio/common/power/mic_power_manager.o $(ROOT)/audio/common/audio_volume_mixer.o $(ROOT)/audio/common/tws_frame_sync.o $(ROOT)/audio/common/pcm_data/sine_pcm.o $(ROOT)/audio/common/codec/codec_test_data.o
objs += $(ROOT)/audio/interface/player/tone_player.o $(ROOT)/audio/interface/player/ring_player.o $(ROOT)/audio/interface/player/a2dp_player.o $(ROOT)/audio/interface/player/esco_player.o $(ROOT)/audio/interface/player/key_tone_player.o $(ROOT)/audio/interface/player/dev_flow_player.o $(ROOT)/audio/interface/player/adda_loop_player.o $(ROOT)/audio/interface/player/reference_time.o
objs += $(ROOT)/audio/interface/recoder/esco_recoder.o $(ROOT)/audio/interface/recoder/dev_flow_recoder.o
objs += $(ROOT)/audio/interface/user_defined/audio_dsp_low_latency_player.o







objs += $(ROOT)/audio/midi/midi_event.o $(ROOT)/audio/midi/midi_lib_api.o $(ROOT)/audio/midi/midi_play.o $(ROOT)/audio/midi/audio_midi.o $(ROOT)/audio/midi/audio_dec_midi_file.o $(ROOT)/audio/midi/audio_dec_midi_ctrl.o







objs += $(ROOT)/audio/effect/eq_config.o $(ROOT)/audio/effect/spk_eq.o $(ROOT)/audio/effect/audio_voice_changer_api.o $(ROOT)/audio/effect/esco_ul_voice_changer.o $(ROOT)/audio/effect/bass_treble.o $(ROOT)/audio/effect/audio_dc_offset_remove.o $(ROOT)/audio/effect/effects_adj.o $(ROOT)/audio/effect/user_effects_adj.o $(ROOT)/audio/effect/effects_dev.o $(ROOT)/audio/effect/effects_default_param.o $(ROOT)/audio/effect/node_param_update.o $(ROOT)/audio/effect/scene_update.o
objs += $(ROOT)/audio/CVP/audio_aec.o $(ROOT)/audio/CVP/audio_cvp.o $(ROOT)/audio/CVP/audio_cvp_dms.o $(ROOT)/audio/CVP/audio_cvp_online.o $(ROOT)/audio/CVP/audio_cvp_ref_task.o $(ROOT)/audio/CVP/audio_cvp_config.o
objs += $(ROOT)/audio/framework/nodes/iis_node.o



objs += $(ROOT)/audio/framework/plugs/source/iis_file.o
objs += $(ROOT)/audio/framework/plugs/source/linein_file.o
objs += $(ROOT)/audio/cpu/common.o




objs += $(ROOT)/audio/cpu/br33/audio_setup.o $(ROOT)/audio/cpu/br33/audio_config.o
objs += $(ROOT)/audio/cpu/br33/audio_accelerator/hw_fft.o
objs += $(ROOT)/audio/cpu/br33/audio_vad/vad_mic.o


objs += $(ROOT)/audio/cpu/br33/audio_demo/audio_dac_demo.o $(ROOT)/audio/cpu/br33/anpu_demo/anpu_example.o $(ROOT)/audio/cpu/br33/anpu_demo/anpu_performance_test.o

objs += $(ROOT)/audio/cpu/br33/audio_demo/audio_adc_demo.o $(ROOT)/audio/cpu/br33/audio_demo/audio_adc_pt.o
objs += $(ROOT)/apps/watch/ble/bt_ble.o $(ROOT)/apps/watch/ble/ble_adv.o


objs += $(ROOT)/apps/watch/battery/charge.o $(ROOT)/apps/watch/battery/charge_device_handle.o


objs += $(ROOT)/apps/watch/battery/battery_level.o $(ROOT)/apps/watch/battery/battery_offset.o
objs += $(ROOT)/apps/watch/video/transfer/kid_mem_dbg.o
objs += $(ROOT)/apps/watch/mode/rtc/rtc.o $(ROOT)/apps/watch/mode/rtc/rtc_app_msg_handler.o $(ROOT)/apps/watch/mode/rtc/rtc_key_msg_table.o $(ROOT)/apps/watch/mode/rtc/alarm_api.o $(ROOT)/apps/watch/mode/rtc/alarm_user.o






objs += $(ROOT)/apps/watch/net/net_event.o
















c_SRC_FILES += $(shell find apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom -name '*.c' -print) $(shell find apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated -name '*.c' -print) apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/ui_action.c
