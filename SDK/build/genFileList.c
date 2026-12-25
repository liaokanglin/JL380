#include "app_config.h"

// *INDENT-OFF*

#if CONFIG_VIDEO_ENABLE

// AVI 解析与封装: 摄像头录像与相册回放共用同一份实现,
// 摄像头或回放任一开启都要编入, 因此只在这里登记一次。
// 音乐封面(TCFG_UI_AVRCP_MUSIC_BG_ENABLE)经 app_playback_video 用到 avilib。
#if TCFG_VIDEO0_ENABLE || TCFG_APP_VIDEO_DEC_EN || TCFG_UI_AVRCP_MUSIC_BG_ENABLE

objs += $(ROOT)/apps/common/video/avilib/avilib.o $(ROOT)/apps/common/video/avilib/platform.o
#endif

#if TCFG_VIDEO0_ENABLE

objs += $(ROOT)/apps/common/video/libmov/api/libmov_alloc.o $(ROOT)/apps/common/video/libmov/api/mp4_file_io.o $(ROOT)/apps/common/video/libmov/api/mp4_muxer.o $(ROOT)/apps/common/video/libmov/src/codec/mpeg4-aac-asc.o $(ROOT)/apps/common/video/libmov/src/codec/mpeg4-aac.o $(ROOT)/apps/common/video/libmov/src/codec/mpeg4-annexbtomp4.o $(ROOT)/apps/common/video/libmov/src/codec/mpeg4-avc.o $(ROOT)/apps/common/video/libmov/src/libmov/fmp4-reader.o $(ROOT)/apps/common/video/libmov/src/libmov/fmp4-writer.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-avc1.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-dinf.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-elst.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-esds.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-ftyp.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-hdlr.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-hdr.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-iods.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-leva.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-mdhd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-mehd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-mfhd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-minf.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-mvhd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-opus.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-reader.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-sidx.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stco.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stsc.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stsd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stss.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stsz.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-stts.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tag.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tfdt.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tfhd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tfra.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tkhd.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-track.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-trex.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-trun.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-tx3g.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-udta.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-vpcc.o $(ROOT)/apps/common/video/libmov/src/libmov/mov-writer.o
// 摄像头侧的 MPI 目录必须逐个登记, 不能用父目录递归:
// tools 下的 find 展开脚本会把 $(shell find) 换成静态 .o 列表, 且只取目录、
// 忽略 -not -path 之类的过滤条件。若写成 mpi_app/ 递归, 会把下面回放块的
// playback/ 与 lvgl_video_obj/ 也一并包进来, 与回放块重复登记导致重复链接。
objs += $(ROOT)/apps/common/video/mpi_app/audio/app_video_audio_rec.o $(ROOT)/apps/common/video/mpi_app/audio/pcm_write_demo.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_display.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_event.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_mpi.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_net_stream.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_osd.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_photo.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_rec.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_src.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_stream_media.o $(ROOT)/apps/common/video/mpi_app/camera/app_camera_uvc.o $(ROOT)/apps/common/video/mpi_app/camera/cam_uvc_jpeg_check.o
objs += 	$(ROOT)/apps/common/video/mpi_app/mpi_camera_demo.o 	$(ROOT)/apps/common/video/mpi_app/mpi_playback_demo.o 
objs += $(ROOT)/apps/common/video/mpi_demo/decoder/mpi_jpeg_vdec.o $(ROOT)/apps/common/video/mpi_demo/decoder/mpi_vdec_vpss.o $(ROOT)/apps/common/video/mpi_demo/encoder/mpi_vi_vpss.o $(ROOT)/apps/common/video/mpi_demo/encoder/mpi_vi_vpss_venc.o $(ROOT)/apps/common/video/mpi_demo/h264/mpi_h264_vpss_vo.o $(ROOT)/apps/common/video/mpi_demo/h264/mpi_vi_vpss_h264.o $(ROOT)/apps/common/video/mpi_demo/h264/mpi_vi_vpss_h264_avi.o
#endif

// 回放后端: 相册回放不依赖摄像头, 未开摄像头时这些文件此前完全不参与编译,
// 只开回放会导致 app_playback_* / lvgl_video_* 未定义。
// 音乐封面(TCFG_UI_AVRCP_MUSIC_BG_ENABLE)只用到 playback/, 用不到 lvgl_video_obj/
// (后者依赖 lvgl.h, JLUI 工程没有 LVGL), 因此两者分开登记。
#if TCFG_VIDEO0_ENABLE || TCFG_APP_VIDEO_DEC_EN || TCFG_UI_AVRCP_MUSIC_BG_ENABLE

objs += $(ROOT)/apps/common/video/mpi_app/playback/app_playback_demux.o $(ROOT)/apps/common/video/mpi_app/playback/app_playback_event.o $(ROOT)/apps/common/video/mpi_app/playback/app_playback_image.o $(ROOT)/apps/common/video/mpi_app/playback/app_playback_mpi.o $(ROOT)/apps/common/video/mpi_app/playback/app_playback_video.o
#endif

#if TCFG_VIDEO0_ENABLE || TCFG_APP_VIDEO_DEC_EN

objs += $(ROOT)/apps/common/video/mpi_app/lvgl_video_obj/lvgl_video_init.o
#endif


#endif


// *INDENT-OFF*

#if EXPORT_LE_AUDIO_SUPPORT

#if (TCFG_LE_AUDIO_APP_CONFIG & (LE_AUDIO_AURACAST_SOURCE_EN | LE_AUDIO_JL_AURACAST_SOURCE_EN | LE_AUDIO_AURACAST_SINK_EN | LE_AUDIO_JL_AURACAST_SINK_EN))
objs += 	$(ROOT)/apps/common/le_audio/big.o
#endif

#if (TCFG_LE_AUDIO_APP_CONFIG & (LE_AUDIO_UNICAST_SOURCE_EN | LE_AUDIO_JL_UNICAST_SOURCE_EN | LE_AUDIO_UNICAST_SINK_EN | LE_AUDIO_JL_UNICAST_SINK_EN))
objs += 	$(ROOT)/apps/common/le_audio/cig.o
#endif

#if TCFG_LE_AUDIO_APP_CONFIG
objs += 	$(ROOT)/apps/common/le_audio/wireless_trans_manager.o
#endif

#endif

// *INDENT-OFF*

#if EXPORT_CONFIG_USB_ENABLE
//usb slave
#if TCFG_USB_SLAVE_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/usb_config.o 	$(ROOT)/apps/common/device/usb/device/descriptor.o 	$(ROOT)/apps/common/device/usb/device/usb_device.o 	$(ROOT)/apps/common/device/usb/device/user_setup.o 	$(ROOT)/apps/common/device/usb/device/task_pc.o 	$(ROOT)/apps/common/device/usb/device/usb_suspend_resume.o 	$(ROOT)/apps/common/device/usb/device/detect_host_type.o 
#endif


// mass storage
#if TCFG_USB_SLAVE_MSD_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/device/msd.o 
#endif

objs += 	$(ROOT)/apps/common/device/usb/device/msd_upgrade.o 
// iap
#if TCFG_USB_APPLE_DOCK_EN
objs += 	$(ROOT)/apps/common/device/usb/device/iap.o 
#endif

// mtp
#if TCFG_USB_SLAVE_MTP_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/device/mtp.o 
#endif

// hid
#if TCFG_USB_SLAVE_HID_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/device/hid.o 
#endif

#if TCFG_USB_CUSTOM_HID_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/device/custom_hid.o 	$(ROOT)/apps/common/device/usb/device/rcsp_hid_inter.o 
#endif


// audio
#if TCFG_USB_SLAVE_AUDIO_SPK_ENABLE || TCFG_USB_SLAVE_AUDIO_MIC_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/device/uac_stream.o

#if (USB_AUDIO_VERSION == USB_AUDIO_VERSION_1_0)
objs += 	$(ROOT)/apps/common/device/usb/device/uac1.o
#endif

#if (USB_AUDIO_VERSION == USB_AUDIO_VERSION_2_0)
objs += 	$(ROOT)/apps/common/device/usb/device/uac2.o
#endif

#endif



#if TCFG_USB_SLAVE_CDC_ENABLE
objs +=     $(ROOT)/apps/common/device/usb/device/cdc.o 
#endif

// midi
#if TCFG_USB_SLAVE_MIDI_ENABLE
#if (USB_MIDI_VERSION == USB_MIDI_VERSION_2_0)
objs +=     $(ROOT)/apps/common/device/usb/device/midi2.o
#else
objs +=     $(ROOT)/apps/common/device/usb/device/midi.o
#endif

#endif


// printer
#if TCFG_USB_SLAVE_PRINTER_ENABLE
objs +=     $(ROOT)/apps/common/device/usb/device/printer.o 
#endif

// usb host
#if TCFG_USB_HOST_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/usb_host_config.o 	$(ROOT)/apps/common/device/usb/host/usb_bulk_transfer.o 	$(ROOT)/apps/common/device/usb/host/usb_ctrl_transfer.o 	$(ROOT)/apps/common/device/usb/host/usb_host.o 

#endif


// udisk
#if TCFG_UDISK_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/host/usb_storage.o

#endif

// gamepad
#if TCFG_ADB_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/host/adb.o 
#endif

#if TCFG_HOST_UVC_ENABLE || CONFIG_WATCH_CASE
 objs += 	 $(ROOT)/apps/common/device/usb/host/usb_video.o 	 $(ROOT)/apps/common/device/usb/host/uvc_host.o 	 $(ROOT)/apps/common/device/usb/host/uvc_jpeg_demo.o 	 $(ROOT)/apps/common/device/usb/host/videobuf_stub.o 
#endif

#if TCFG_HOST_WIRELESS_ENABLE || TCFG_HOST_RNDIS_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/host/usbnet.o

#endif

#if TCFG_AOA_ENABLE
objs +=     $(ROOT)/apps/common/device/usb/host/aoa.o 
#endif


#if TCFG_HID_HOST_ENABLE
objs +=     $(ROOT)/apps/common/device/usb/host/hid.o 
#endif

// usb host audio
#if TCFG_HOST_AUDIO_ENABLE
objs +=     $(ROOT)/apps/common/device/usb/host/uac_host.o 
#endif



#if TCFG_USB_SLAVE_ENABLE || TCFG_USB_HOST_ENABLE
objs +=     $(ROOT)/apps/common/device/usb/usb_epbuf_manager.o     $(ROOT)/apps/common/device/usb/usb_task.o     $(ROOT)/apps/common/device/usb/usb_multiplex.o 
#endif


// usb host hub
#if TCFG_HUB_HOST_ENABLE
objs +=     $(ROOT)/apps/common/device/usb/host/hub.o 
#endif

// webusb
#if TCFG_USB_WEBUSB_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/device/webusb.o 
#endif

// uvc (slave)
#if TCFG_USB_SLAVE_UVC_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/device/uvc.o 
#endif

// hci
#if TCFG_USB_SLAVE_HCI_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/device/hci.o 
#endif

// xbox360 gamepad (XInput)
#if TCFG_USB_SLAVE_XBOX360_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/device/xbox360.o 
#endif

// standard keyboard/mouse HID
#if TCFG_USB_SLAVE_HID_KBMOUSE_ENABLE
objs += 	$(ROOT)/apps/common/device/usb/device/hid_kbmouse.o 
#endif

// usb test
#if TCFG_USB_TEST_ENABLE
objs += 		$(ROOT)/apps/common/device/usb/device/usb_test_device.o 		$(ROOT)/apps/common/device/usb/host/usb_test_host.o 
#endif


// demo
#if 0
objs +=     $(ROOT)/apps/common/device/usb/demo/host/udisk_block_test.o
#endif


#endif



// *INDENT-OFF*

#if CONFIG_LV9_ENABLE


#if CONFIG_LVGL_UI_ENABLE

// LVGL 主体(src/examples/demos)已编成静态库 ui_lv9_core.a,
// 输出到 UI_CASE(与原 UI 库同目录),由本目录 Makefile 负责构建。
// examples/porting 下全部源码和 lv_draw_jlgpu.c 依赖板级/方案配置,
// 不编进库,放在 app 侧编译。
objs += $(ROOT)/apps/common/ui/lcd/lcd_lvgl_api.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/jlgpu_filter_test.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/jlgpu_image_filters.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_disp.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_disp_template.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_fs.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_fs_template.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_indev.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_indev_template.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_lcd.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_lcd_stm32_template.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/lv_port_video_disp.o $(ROOT)/apps/common/ui/lvgl_v9/examples/porting/osal/lv_example_osal.o $(ROOT)/apps/common/ui/lvgl_v9/lvgl_v9_deinit.o $(ROOT)/apps/common/ui/lvgl_v9/lvgl_v9_main.o $(ROOT)/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu.o
// JS App 安装/解包公共模块
#if defined(CONFIG_JERRY_SCRIPT_ENABLE) && CONFIG_JERRY_SCRIPT_ENABLE
objs += $(ROOT)/apps/common/ui/js_app_manager/js_app_fs.o $(ROOT)/apps/common/ui/js_app_manager/js_app_jpk.o $(ROOT)/apps/common/ui/js_app_manager/js_app_jpk_manifest.o $(ROOT)/apps/common/ui/js_app_manager/js_app_package.o $(ROOT)/apps/common/ui/js_app_manager/js_app_sd.o $(ROOT)/apps/common/ui/js_app_manager/js_app_source.o
#endif

#endif


#endif



// *INDENT-OFF*



objs += 	$(ROOT)/apps/common/third_party_profile/jieli/online_db/spp_online_db.o 	$(ROOT)/apps/common/third_party_profile/jieli/online_db/online_db_deal.o 	$(ROOT)/apps/common/third_party_profile/jieli/trans_data_demo/spp_trans_data.o 	$(ROOT)/apps/common/third_party_profile/jieli/trans_data_demo/le_trans_data.o 	$(ROOT)/apps/common/third_party_profile/wechat_sport/wechat_sport_demo.o    $(ROOT)/apps/common/third_party_profile/multi_protocol_common.o     $(ROOT)/apps/common/third_party_profile/multi_protocol_event.o     $(ROOT)/apps/common/third_party_profile/multi_protocol_main.o 

objs += 	$(ROOT)/apps/common/third_party_profile/media_spp/media_spp.o 

objs += 	$(ROOT)/apps/common/third_party_profile/common/3th_profile_api.o 	$(ROOT)/apps/common/third_party_profile/common/custom_cfg.o 	$(ROOT)/apps/common/third_party_profile/common/mic_rec.o 

objs += 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/ble_rcsp_multi_common.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/ble_rcsp_server.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/ble_rcsp_multi_client.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/gatt_over_edr_app.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/adv/ble_rcsp_adv.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp_config.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp_task.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp_event.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp_manage.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/rcsp_functions/rcsp_bt_manage.o 


objs += 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_cmd_recieve.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_cmd_recieve_no_respone.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_cmd_respone.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_data_recieve.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_data_recieve_no_respone.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_data_respone.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_cmd_user.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/rcsp_command.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_switch_device.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/rcsp_setting_opt.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/rcsp_setting_sync.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/rcsp_adv_bluetooth.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/rcsp_screen_box_earphone_info.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_eq_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_high_low_vol_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_music_info_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_vol_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_color_led_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_karaoke_eq_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_karaoke_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_anc_voice.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_anc_voice_key.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_hearing_aid_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_bt_name_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_key_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_led_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_mic_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_time_stamp_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_work_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_adaptive_noise_reduction.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_ai_no_pick.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_scene_noise_reduction.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_wind_noise_detection.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_voice_enhancement_mode.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/adv_1t2_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_misc_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_misc_reverbration_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_setting_opt/settings/rcsp_misc_drc_setting.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/rcsp_device_feature.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/rcsp_device_status.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_fm_func.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_rtc_func.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_music_func.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_linein_func.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_bt_func.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/device_info/device_status_cmd/rcsp_pc_func.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_update/rcsp_update.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_update/rcsp_update_tws.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/rcsp_update/rcsp_ch_loader_download.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/external_flash/rcsp_extra_flash_cmd.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/external_flash/rcsp_extra_flash_opt.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/file_transfer.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/file_delete.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/dev_format.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/file_trans_back.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/file_bluk_trans_prepare.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/file_transfer/file_simple_transfer.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/sensors_data_opt.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/sport_data_func.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/sensor_log_notify.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/nfc_data_opt.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/sport_info_opt.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/sensors/sport_info_sync.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/browser/rcsp_browser.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/watch_expand/rcsp_watch_info.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/watch_expand/rcsp_watch_device_config.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/watch_expand/rcsp_common_info_res_file_handler.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/stream_media/stream_media.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/stream_media/jlstm_spp.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/stream_media/audio_video_control.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/stream_media/ai_dialogue_control.o

#if RCSP_MODE && RCSP_TRANSLATOR_ENABLE
objs += 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/translator/rcsp_translator.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/server/functions/translator/rcsp_translator_audio.o
#endif


objs += 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/client/rcsp_c_cmd_recieve.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/client/rcsp_c_cmd_recieve_no_response.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/client/rcsp_c_cmd_response.o 	$(ROOT)/apps/common/third_party_profile/jieli/rcsp/client/rcsp_m_update/rcsp_update_master.o 
objs += 	$(ROOT)/apps/common/third_party_profile/jieli/screen_trans/screen_ear_protocol_received.o 	$(ROOT)/apps/common/third_party_profile/jieli/screen_trans/smartbox_user_app.o 	$(ROOT)/apps/common/third_party_profile/jieli/stream_media/stream_media_core.o 	$(ROOT)/apps/common/third_party_profile/jieli/stream_media/stream_media_device_config.o 	$(ROOT)/apps/common/third_party_profile/jieli/stream_media/stream_media_protocol.o 


objs +=     $(ROOT)/apps/common/third_party_profile/swift_pair/swift_pair_protocol.o 

objs +=     $(ROOT)/apps/common/third_party_profile/custom_protocol_demo/custom_protocol.o     $(ROOT)/apps/common/third_party_profile/custom_protocol_demo/custom_protocol_ble_multi.o     $(ROOT)/apps/common/third_party_profile/custom_protocol_demo/custom_ble_master_demo.o     $(ROOT)/apps/common/third_party_profile/custom_protocol_demo/custom_ble_master_test.o 

#if EXPORT_FMNA_ENABLE
objs +=     $(ROOT)/apps/common/third_party_profile/bt_fmy/ble_fmy.o     $(ROOT)/apps/common/third_party_profile/bt_fmy/ble_fmy_fmna.o     $(ROOT)/apps/common/third_party_profile/bt_fmy/ble_fmy_ota.o     $(ROOT)/apps/common/third_party_profile/bt_fmy/ble_fmy_modet.o 
#endif

objs +=     $(ROOT)/apps/common/third_party_profile/interface/app_protocol_api.o     $(ROOT)/apps/common/third_party_profile/interface/app_protocol_ota.o     $(ROOT)/apps/common/third_party_profile/interface/app_protocol_common.o 	$(ROOT)/apps/common/third_party_profile/interface/app_protocol_gma.o 	$(ROOT)/apps/common/third_party_profile/interface/app_protocol_dma.o 	$(ROOT)/apps/common/third_party_profile/interface/app_protocol_mma.o 	$(ROOT)/apps/common/third_party_profile/interface/app_protocol_tme.o 
#ifdef CONFIG_NET_ENABLE
objs += 	$(ROOT)/apps/common/third_party_profile/alipay/le_alipay.o 
#endif




// *INDENT-OFF*



objs +=       $(ROOT)/audio/framework/plugs/source/adc_file.o       $(ROOT)/audio/framework/nodes/volume_node.o       $(ROOT)/audio/framework/node_list.o 
#if TCFG_PLC_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/plc_node.o
#endif

#if TCFG_AUDIO_DEBUG_NODE_ENABLE
objs += 	  $(ROOT)/audio/framework/nodes/audio_debug_node.o

#endif


#if (TCFG_ESCO_RX_NODE_ENABLE || TCFG_ESCO_TX_NODE_ENABLE)
objs +=       $(ROOT)/audio/framework/plugs/source/esco_file.o       $(ROOT)/audio/framework/nodes/esco_tx_node.o
#endif

#if TCFG_BT_SUPPORT_A2DP
objs +=       $(ROOT)/audio/framework/plugs/source/a2dp_file.o       $(ROOT)/audio/framework/plugs/source/a2dp_streamctrl.o
#endif

#if TCFG_VIRTUAL_UDISK_NODE
objs +=       $(ROOT)/audio/framework/nodes/virtual_udisk_node.o
#endif

#if TCFG_MULTI_MIC_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/plugs/source/multi_mic_file.o       $(ROOT)/audio/framework/plugs/source/audio_multi_mic.o
#endif

#if TCFG_NS_NODE_ENABLE || TCFG_NS_NODE_LITE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/ns_node.o
#endif

#if TCFG_CHANNEL_SWAP_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/channle_swap_node.o
#endif

#if (TCFG_EFFECT_DEV0_NODE_ENABLE ||           TCFG_EFFECT_DEV1_NODE_ENABLE ||           TCFG_EFFECT_DEV2_NODE_ENABLE ||           TCFG_EFFECT_DEV3_NODE_ENABLE ||           TCFG_EFFECT_DEV4_NODE_ENABLE)
objs +=       $(ROOT)/audio/framework/nodes/effect_dev_node_common.o
#endif

#if TCFG_EFFECT_DEV0_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/effect_dev0_node.o
#endif
#if TCFG_EFFECT_DEV1_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/effect_dev1_node.o
#endif
#if TCFG_EFFECT_DEV2_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/effect_dev2_node.o
#endif
#if TCFG_EFFECT_DEV3_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/effect_dev3_node.o
#endif
#if TCFG_EFFECT_DEV4_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/effect_dev4_node.o
#endif
#if TCFG_SINK_DEV0_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/sink_dev0_node.o
#endif
#if TCFG_SINK_DEV1_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/sink_dev1_node.o
#endif
#if TCFG_SINK_DEV2_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/sink_dev2_node.o
#endif
#if TCFG_SINK_DEV3_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/sink_dev3_node.o
#endif
#if TCFG_SINK_DEV4_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/sink_dev4_node.o
#endif

#if TCFG_SOURCE_DEV0_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/plugs/source/source_dev0_file.o
#endif
#if TCFG_SOURCE_DEV1_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/plugs/source/source_dev1_file.o
#endif
#if TCFG_SOURCE_DEV2_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/plugs/source/source_dev2_file.o
#endif
#if TCFG_SOURCE_DEV3_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/plugs/source/source_dev3_file.o
#endif
#if TCFG_SOURCE_DEV4_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/plugs/source/source_dev4_file.o
#endif

#if TCFG_AGC_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/agc_node.o
#endif

#if TCFG_SURROUND_DEMO_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/surround_demo_node.o
#endif

#if TCFG_LHDC_X_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/lhdc_x_node.o
#endif

#if TCFG_AUDIO_CVP_SMS_ANS_MODE || TCFG_AUDIO_CVP_SMS_DNS_MODE
objs +=       $(ROOT)/audio/framework/nodes/cvp_sms_node.o
#endif

objs +=       $(ROOT)/audio/framework/nodes/cvp_dms_node.o

#if TCFG_AUDIO_CVP_3MIC_MODE
objs +=       $(ROOT)/audio/framework/nodes/cvp_3mic_node.o
#endif

#if TCFG_AUDIO_CVP_DEVELOP_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/cvp_develop_node.o
#endif

#if TCFG_UART_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/uart_node.o
#endif

#if TCFG_AUDIO_CVP_V3_MODE
objs +=       $(ROOT)/audio/framework/nodes/cvp_v3_node.o
#endif

#if TCFG_AUDIO_CVP_SMS_VF_MODE
objs +=       $(ROOT)/audio/framework/nodes/cvp_sms_vf_node.o
#endif

#if TCFG_AEC_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/aec_node.o
#endif

#if TCFG_DNS_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/dns_node.o
#endif

#if TCFG_AI_TX_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/ai_tx_node.o       $(ROOT)/audio/framework/nodes/a2dp_tx_node.o
#endif

#if TCFG_INTERCOM_TX_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/intercom_tx_node.o
#endif

#if TCFG_VIDEO_TX_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/video_tx_node.o       $(ROOT)/audio/interface/recoder/video_voice_recoder.o
#endif

#if TCFG_VIDEO_RX_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/video_rx_file.o       $(ROOT)/audio/interface/player/video_rx_player.o
#endif

#if TCFG_AI_RX_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/ai_rx_file.o 	  $(ROOT)/audio/interface/player/ai_rx_player.o
#endif

#if TCFG_INTERCOM_RX_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/intercom_rx_file.o 	  $(ROOT)/audio/interface/player/intercom_rx_player.o
#endif

#if TCFG_HOST_AUDIO_ENABLE
objs +=     $(ROOT)/audio/framework/plugs/source/usb_host_spk_file.o     $(ROOT)/audio/framework/nodes/usb_host_mic_node.o     $(ROOT)/audio/interface/player/usb_host_spk_player.o     $(ROOT)/audio/interface/recoder/usb_host_mic_recorder.o
#endif

#if TCFG_DATA_EXPORT_NODE_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/data_export_node.o
#endif

#if TCFG_LOCAL_TWS_ENABLE
objs +=       $(ROOT)/audio/framework/nodes/local_tws_source_node.o       $(ROOT)/audio/framework/plugs/source/local_tws_file.o 	  $(ROOT)/audio/interface/player/local_tws_player.o
#endif

#if EXPORT_PLATFORM_AUDIO_PDM_ENABLE
#if TCFG_PDM_NODE_ENABLE
objs +=     $(ROOT)/audio/framework/plugs/source/pdm_mic_file.o
#endif
#endif

#if EXPORT_PLATFORM_AUDIO_SPDIF_ENABLE
#if TCFG_APP_SPDIF_EN
objs += 	  $(ROOT)/audio/framework/plugs/source/spdif_file.o
#endif
#endif


// Audio Test Tool Kit
#if TCFG_AUDIO_MIC_DUT_ENABLE
objs += 	  $(ROOT)/audio/test_tools/mic_dut_process.o
#endif

#if AUDIO_ENC_MPT_SELF_ENABLE
objs += 	  $(ROOT)/audio/test_tools/audio_enc_mpt_self.o 	  $(ROOT)/audio/test_tools/audio_enc_mpt_cvp_ctr.o
#endif

#if TCFG_AEC_TOOL_ONLINE_ENABLE
objs += 	  $(ROOT)/audio/test_tools/cvp_tool.o
#endif

#if TCFG_AUDIO_DUT_ENABLE
objs += 	  $(ROOT)/audio/test_tools/audio_dut_control.o 	  $(ROOT)/audio/test_tools/audio_dut_control_old.o
#endif

// Audio Common
objs += 	  $(ROOT)/audio/common/audio_node_config.o 	  $(ROOT)/audio/common/audio_dvol.o 	  $(ROOT)/audio/common/audio_general.o 	  $(ROOT)/audio/common/audio_build_needed.o 	  $(ROOT)/audio/common/online_debug/aud_data_export.o 	  $(ROOT)/audio/common/online_debug/audio_online_debug.o 	  $(ROOT)/audio/common/online_debug/audio_capture.o 	  $(ROOT)/audio/common/audio_plc.o 	  $(ROOT)/audio/common/audio_noise_gate.o 	  $(ROOT)/audio/common/audio_ns.o 	  $(ROOT)/audio/common/audio_utils.o 	  $(ROOT)/audio/common/audio_export_demo.o 	  $(ROOT)/audio/common/amplitude_statistic.o 	  $(ROOT)/audio/common/frame_length_adaptive.o 	  $(ROOT)/audio/common/bt_audio_energy_detection.o 	  $(ROOT)/audio/common/audio_event_handler.o 	  $(ROOT)/audio/common/debug/audio_debug.o 	  $(ROOT)/audio/common/power/mic_power_manager.o 	  $(ROOT)/audio/common/audio_volume_mixer.o 	  $(ROOT)/audio/common/tws_frame_sync.o 	  $(ROOT)/audio/common/pcm_data/sine_pcm.o           $(ROOT)/audio/common/codec/codec_test_data.o 
#if AUDIO_IIS_LRCLK_CAPTURE_EN
objs += 	  $(ROOT)/audio/common/audio_iis_lrclk_capture.o
#endif

#if TCFG_AUDIO_MIC_DUT_ENABLE
objs += 	  $(ROOT)/audio/common/online_debug/aud_mic_dut.o
#endif

#if (TCFG_AUDIO_DATA_EXPORT_DEFINE == AUDIO_DATA_EXPORT_VIA_UART)
objs += 	  $(ROOT)/audio/common/uartPcmSender.o
#endif

#if 0
objs += 	  $(ROOT)/audio/common/demo/codec_demo/audio_enc_file_demo.o 	  $(ROOT)/audio/common/demo/codec_demo/audio_file_dec_demo.o 	  $(ROOT)/audio/common/demo/codec_demo/audio_frame_codec_demo.o 	  $(ROOT)/audio/common/demo/audio_eq_demo.o 	  $(ROOT)/audio/common/demo/codec_demo/audio_msbc_hw_codec_demo.o 	  $(ROOT)/audio/common/demo/codec_demo/audio_msbc_sw_codec_demo.o 	  $(ROOT)/audio/common/demo/codec_demo/audio_sbc_codec_demo.o 	  $(ROOT)/audio/common/demo/audio_alink_demo.o 	  $(ROOT)/audio/common/demo/codec_demo/audio_speex_codec_demo.o 	  $(ROOT)/audio/common/demo/codec_demo/audio_opus_codec_demo.o 
#endif

#if EXPORT_PLATFORM_HW_MATH_VERSION == 2
objs += 	  $(ROOT)/audio/common/demo/hw_math_v2_demo.o
#endif


#if EXPORT_PLATFORM_AUDIO_WM8978_ENABLE
#if 0
objs += 	  $(ROOT)/audio/common/wm8978/wm8978.o 	  $(ROOT)/audio/common/wm8978/iic.o
#endif
#endif

// Audio Player
#if TCFG_APP_IIS_EN || TCFG_APP_DSP_EN
objs += 	  $(ROOT)/audio/interface/player/iis_player.o
#endif

objs += 	  $(ROOT)/audio/interface/player/tone_player.o 	  $(ROOT)/audio/interface/player/ring_player.o 	  $(ROOT)/audio/interface/player/a2dp_player.o 	  $(ROOT)/audio/interface/player/esco_player.o 	  $(ROOT)/audio/interface/player/key_tone_player.o 	  $(ROOT)/audio/interface/player/dev_flow_player.o 	  $(ROOT)/audio/interface/player/adda_loop_player.o       $(ROOT)/audio/interface/player/reference_time.o 
#if TCFG_APP_LINEIN_EN
objs += 	  $(ROOT)/audio/interface/player/linein_player.o
#endif

#if TCFG_APP_LOUDSPEAKER_EN
objs += 	  $(ROOT)/audio/interface/player/loudspeaker_iis_player.o 	  $(ROOT)/audio/interface/player/loudspeaker_mic_player.o
#endif

#if TCFG_APP_MIC_EN || TCFG_APP_DSP_EN
objs += 	  $(ROOT)/audio/interface/player/mic_player.o
#endif

// Audio Recoder
objs += 	  $(ROOT)/audio/interface/recoder/esco_recoder.o 	  $(ROOT)/audio/interface/recoder/dev_flow_recoder.o 
#if (BT_MIC_EN || TCFG_APP_AI_TOOLS)
objs += 	  $(ROOT)/audio/interface/recoder/ai_voice_recoder.o
#endif

#if TCFG_INTERCOM_TX_NODE_ENABLE
objs += 	  $(ROOT)/audio/interface/recoder/intercom_voice_recoder.o
#endif

objs += 	  $(ROOT)/audio/interface/user_defined/audio_dsp_low_latency_player.o

#if EXPORT_PLATFORM_LE_AUDIO_ENABLE
#if TCFG_LE_AUDIO_APP_CONFIG
objs += 	$(ROOT)/audio/interface/player/le_audio_player.o 	$(ROOT)/audio/framework/nodes/le_audio_source.o 	$(ROOT)/audio/framework/plugs/source/le_audio_file.o 	$(ROOT)/audio/le_audio/le_audio_stream.o 	$(ROOT)/audio/interface/recoder/le_audio_recorder.o 	$(ROOT)/audio/interface/recoder/le_audio_mix_mic_recorder.o 	$(ROOT)/audio/le_audio/le_audio_plc_test.o
#endif
#endif

objs += 	$(ROOT)/audio/midi/midi_event.o 	$(ROOT)/audio/midi/midi_lib_api.o 	$(ROOT)/audio/midi/midi_play.o 	$(ROOT)/audio/midi/audio_midi.o 	$(ROOT)/audio/midi/audio_dec_midi_file.o 	$(ROOT)/audio/midi/audio_dec_midi_ctrl.o

#if TCFG_MIDI_CONTROLLER_NODE_ENABLE
objs += 	$(ROOT)/audio/framework/plugs/source/midi_controller_file.o

#endif

// Audio Effects
objs +=       $(ROOT)/audio/effect/eq_config.o 	  $(ROOT)/audio/effect/spk_eq.o 	  $(ROOT)/audio/effect/audio_voice_changer_api.o 	  $(ROOT)/audio/effect/esco_ul_voice_changer.o 	  $(ROOT)/audio/effect/bass_treble.o 	  $(ROOT)/audio/effect/audio_dc_offset_remove.o 	  $(ROOT)/audio/effect/effects_adj.o 	  $(ROOT)/audio/effect/user_effects_adj.o 	  $(ROOT)/audio/effect/effects_dev.o 	  $(ROOT)/audio/effect/effects_default_param.o 	  $(ROOT)/audio/effect/node_param_update.o 	  $(ROOT)/audio/effect/scene_update.o 
// ICSD
#if EXPORT_PLATFORM_ICSD_ENABLE
#if TCFG_AUDIO_ANC_ENABLE
objs += 	$(ROOT)/audio/common/icsd/adt/icsd_adt.o 	$(ROOT)/audio/common/icsd/adt/icsd_adt_app.o 	$(ROOT)/audio/common/icsd/adt/icsd_adt_config.o 	$(ROOT)/audio/common/icsd/adt/icsd_adt_alg.o 	$(ROOT)/audio/common/icsd/adt/icsd_adt_demo.o 	$(ROOT)/audio/common/icsd/anc/icsd_anc_app.o 	$(ROOT)/audio/common/icsd/anc/icsd_anc_board.o 	$(ROOT)/audio/common/icsd/anc/icsd_anc_data.o 	$(ROOT)/audio/common/icsd/anc/icsd_anc_interactive.o 	$(ROOT)/audio/common/icsd/common/icsd_common.o 	$(ROOT)/audio/common/icsd/dot/icsd_dot_app.o 	$(ROOT)/audio/common/icsd/dot/icsd_dot.o 	$(ROOT)/audio/common/icsd/common_v2/icsd_common_v2.o 	$(ROOT)/audio/common/icsd/common_v2/icsd_common_v2_app.o 	$(ROOT)/audio/common/icsd/anc_v2/icsd_anc_v2.o 	$(ROOT)/audio/common/icsd/anc_v2/icsd_anc_v2_app.o 	$(ROOT)/audio/common/icsd/anc_v2/icsd_anc_v2_interactive.o 	$(ROOT)/audio/common/icsd/config/icsd_anc_v2_config.o 	$(ROOT)/audio/common/icsd/rt_anc/rt_anc.o 	$(ROOT)/audio/common/icsd/rt_anc/rt_anc_app.o 	$(ROOT)/audio/common/icsd/rt_anc/rt_anc_config.o 	$(ROOT)/audio/common/icsd/tool/anc_ext_tool.o 	$(ROOT)/audio/common/icsd/tool/anc_ext_tool_file.o 	$(ROOT)/audio/common/icsd/aeq/icsd_aeq_app.o 	$(ROOT)/audio/common/icsd/aeq/icsd_aeq.o 	$(ROOT)/audio/common/icsd/aeq/icsd_aeq_config.o 	$(ROOT)/audio/common/icsd/afq/icsd_afq_app.o 	$(ROOT)/audio/common/icsd/afq/icsd_afq.o 	$(ROOT)/audio/common/icsd/afq/icsd_afq_config.o 	$(ROOT)/audio/common/icsd/cmp/icsd_cmp_app.o 	$(ROOT)/audio/common/icsd/cmp/icsd_cmp_config.o 	$(ROOT)/audio/common/icsd/demo/icsd_demo.o 	$(ROOT)/audio/common/icsd/ein/icsd_ein_config.o 	$(ROOT)/audio/common/icsd/vdt/icsd_vdt_config.o 	$(ROOT)/audio/common/icsd/wat/icsd_wat_config.o 	$(ROOT)/audio/common/icsd/wind/icsd_wind_config.o 	$(ROOT)/audio/common/icsd/avc/icsd_avc_config.o 
#endif
#endif

// Audio ANC
#if EXPORT_PLATFORM_ANC_ENABLE
#if TCFG_AUDIO_ANC_ENABLE
objs += 	  $(ROOT)/audio/anc/audio_anc_fade_ctr.o 	  $(ROOT)/audio/anc/audio_anc_common_plug.o 	  $(ROOT)/audio/anc/audio_anc_debug_tool.o 	  $(ROOT)/audio/anc/audio_anc_mult_scene.o 	  $(ROOT)/audio/anc/audio_anc_common.o 
#endif
#endif

// Smart Voice
#if EXPORT_PLATFORM_AUDIO_SMART_VOICE_ENABLE
#if TCFG_SMART_VOICE_ENABLE
objs += 	$(ROOT)/audio/smart_voice/smart_voice_core.o 	$(ROOT)/audio/smart_voice/smart_voice_config.o 	$(ROOT)/audio/smart_voice/jl_kws_platform.o 	$(ROOT)/audio/smart_voice/user_asr.o 	$(ROOT)/audio/smart_voice/voice_mic_data.o 	$(ROOT)/audio/smart_voice/voice_mic_aec.o 	$(ROOT)/audio/smart_voice/kws_event.o 	$(ROOT)/audio/smart_voice/nn_vad.o

#endif
#endif

// KWS(yes/no)
#if TCFG_KWS_VOICE_RECOGNITION_ENABLE
objs += 	$(ROOT)/audio/jl_kws/jl_kws_main.o 	$(ROOT)/audio/jl_kws/jl_kws_audio.o 	$(ROOT)/audio/jl_kws/jl_kws_algo.o 	$(ROOT)/audio/jl_kws/jl_kws_event.o 
#endif


#if EXPORT_PLATFORM_AUDIO_SPATIAL_EFFECT_ENABLE
#if TCFG_SPATIAL_AUDIO_ENABLE
objs += 	$(ROOT)/audio/framework/nodes/spatial_effects_node.o 	$(ROOT)/audio/common/online_debug/aud_spatial_effect_dut.o 
objs += 	$(ROOT)/audio/effect/spatial_effect/spatial_effect.o 	$(ROOT)/audio/effect/spatial_effect/spatial_effect_imu.o 	$(ROOT)/audio/effect/spatial_effect/spatial_effect_tws.o 	$(ROOT)/audio/effect/spatial_effect/spatial_imu_trim.o 	$(ROOT)/audio/effect/spatial_effect/spatial_effects_process.o 
#endif
#endif

#if EXPORT_SOMATOSENSORY_ENABLE
objs += 	$(ROOT)/audio/effect/somatosensory/audio_somatosensory.o 
#endif

// Clear Voice Process(AEC/NLP/NS/AGC...)
objs += 	  $(ROOT)/audio/CVP/audio_aec.o 	  $(ROOT)/audio/CVP/audio_cvp.o 	  $(ROOT)/audio/CVP/audio_cvp_dms.o 	  $(ROOT)/audio/CVP/audio_cvp_online.o 	  $(ROOT)/audio/CVP/audio_cvp_ref_task.o 	  $(ROOT)/audio/CVP/audio_cvp_config.o 

#if defined(TCFG_CVP_DEVELOP_ENABLE) && (CVP_THIRD_ALGO_TYPE & CVP_ELEVOC_ALGO_BITMAP)
objs += 	  $(ROOT)/audio/CVP/audio_cvp_elevoc.o
#endif

#if defined(TCFG_CVP_DEVELOP_ENABLE) && (CVP_THIRD_ALGO_TYPE & CVP_AURA_ALGO_BITMAP)
objs += 	  $(ROOT)/audio/CVP/audio_cvp_au.o 	  $(ROOT)/audio/common/vpu/aura/au1311_config.o
#endif

#if EXPORT_PLATFORM_AUDIO_AAB22_VACC_ENABLE
#if 0
objs += 	  $(ROOT)/audio/common/vpu/aac/aab22_vacc.o
#endif
#endif

#if TCFG_AUDIO_CVP_SYNC
objs += 	  $(ROOT)/audio/CVP/audio_cvp_sync.o
#endif

#if defined(TCFG_CVP_DEVELOP_ENABLE) && (TCFG_CVP_DEVELOP_ENABLE == CVP_CFG_USER_DEFINED)
objs += 	  $(ROOT)/audio/CVP/audio_cvp_develop.o
#endif

#if TCFG_AUDIO_CVP_V3_MODE
objs += 	  $(ROOT)/audio/CVP/audio_cvp_v3.o
#endif

#if TCFG_AUDIO_CVP_SMS_VF_MODE
objs += 	  $(ROOT)/audio/CVP/audio_cvp_sms_vf.o
#endif

#if 0
objs +=   $(ROOT)/audio/CVP/audio_cvp_demo.o
#endif

#if TCFG_AUDIO_TRIPLE_MIC_ENABLE
objs += 	  $(ROOT)/audio/CVP/audio_cvp_3mic.o
#endif

#if defined(TCFG_CVP_DEVELOP_ENABLE) && (TCFG_CVP_DEVELOP_ENABLE == CVP_CFG_AIS_3MIC)
objs += 	  $(ROOT)/audio/CVP/audio_cvp_ais_3mic.o
#endif

#if TCFG_USER_TWS_ENABLE
objs += 	  $(ROOT)/audio/interface/player/tws_tone_player.o
#endif

// ALINK BUILD
#if EXPORT_PLATFORM_AUDIO_ALINK_ENABLE
#if TCFG_IIS_NODE_ENABLE || TCFG_TDM_TX_NODE_ENABLE
objs += 	  $(ROOT)/audio/framework/nodes/iis_node.o
#endif

#if TCFG_IIS_RX_NODE_ENABLE || TCFG_TDM_RX_NODE_ENABLE
objs += 	  $(ROOT)/audio/framework/plugs/source/iis_file.o
#endif

#if TCFG_MULTI_CH_IIS_NODE_ENABLE
objs += 	  $(ROOT)/audio/framework/nodes/multi_ch_iis_node.o
#endif
#if TCFG_MULTI_CH_IIS_RX_NODE_ENABLE
objs += 	  $(ROOT)/audio/framework/plugs/source/multi_ch_iis_file.o
#endif

#endif

// SPDIF BUILD
#if EXPORT_PLATFORM_AUDIO_SPDIF_ENABLE
#if TCFG_SPDIF_MASTER_NODE_ENABLE
objs += 	  $(ROOT)/audio/framework/nodes/spdif_node.o
#endif
#endif

#if TCFG_APP_FM_EN
objs += 	  $(ROOT)/audio/interface/player/fm_player.o 	  $(ROOT)/audio/framework/plugs/source/fm_file.o 
#endif

#if EXPORT_PLATFORM_AUDIO_TDM_ENABLE
objs += 	  $(ROOT)/audio/interface/player/tdm_player.o 	  $(ROOT)/audio/framework/plugs/source/tdm_file.o 	  $(ROOT)/audio/framework/nodes/tdm_node.o 
#endif

#if TCFG_APP_MUSIC_EN || TCFG_APP_RECORD_EN
objs +=       $(ROOT)/audio/interface/player/file_player.o 
#endif

#if TCFG_APP_RECORD_EN || TCFG_MIX_RECORD_ENABLE
objs +=       $(ROOT)/audio/interface/recoder/file_recorder.o 
#endif

objs += 	  $(ROOT)/audio/framework/plugs/source/linein_file.o 
#if TCFG_USB_SLAVE_AUDIO_SPK_ENABLE
objs += 	  $(ROOT)/audio/framework/plugs/source/pc_spk_file.o 	  $(ROOT)/audio/interface/player/pc_spk_player.o 
#endif

#if TCFG_USB_SLAVE_AUDIO_MIC_ENABLE
objs += 	  $(ROOT)/audio/framework/nodes/pc_mic_node.o 	  $(ROOT)/audio/interface/recoder/pc_mic_recoder.o 
#endif

#if TCFG_PITCH_SPEED_NODE_ENABLE
objs += 	  $(ROOT)/audio/effect/audio_pitch_speed_api.o 
#endif



#if TCFG_AUDIO_VAD_NODE_ENABLE
objs +=         $(ROOT)/audio/framework/nodes/vad_node.o 
#endif

// Audio Effects params update demo
#if EXPORT_PLATFORM_AUDIO_EFFECT_DEMO_ENABLE
#if 0
objs +=       $(ROOT)/audio/effect/demo/autotune_demo.o       $(ROOT)/audio/effect/demo/bass_treble_demo.o       $(ROOT)/audio/effect/demo/chorus_demo.o       $(ROOT)/audio/effect/demo/crossover_demo.o       $(ROOT)/audio/effect/demo/drc_advance_demo.o       $(ROOT)/audio/effect/demo/drc_demo.o       $(ROOT)/audio/effect/demo/dynamic_eq_demo.o       $(ROOT)/audio/effect/demo/echo_demo.o       $(ROOT)/audio/effect/demo/energy_detect_demo.o       $(ROOT)/audio/effect/demo/eq_demo.o       $(ROOT)/audio/effect/demo/frequency_shift_howling_demo.o       $(ROOT)/audio/effect/demo/gain_demo.o       $(ROOT)/audio/effect/demo/harmonic_exciter_demo.o       $(ROOT)/audio/effect/demo/multiband_drc_demo.o       $(ROOT)/audio/effect/demo/noisegate_demo.o       $(ROOT)/audio/effect/demo/notch_howling_demo.o       $(ROOT)/audio/effect/demo/pitch_speed_demo.o       $(ROOT)/audio/effect/demo/reverb_advance_demo.o       $(ROOT)/audio/effect/demo/reverb_demo.o       $(ROOT)/audio/effect/demo/spectrum_demo.o       $(ROOT)/audio/effect/demo/stereo_widener_demo.o       $(ROOT)/audio/effect/demo/surround_demo.o       $(ROOT)/audio/effect/demo/virtual_bass_demo.o       $(ROOT)/audio/effect/demo/voice_changer_demo.o       $(ROOT)/audio/effect/demo/lhdc_x_demo.o 
#endif
#endif

objs += 	$(ROOT)/audio/cpu/common.o 


// *INDENT-OFF*

objs +=     $(ROOT)/audio/cpu/br33/audio_setup.o 	$(ROOT)/audio/cpu/br33/audio_config.o 

/* #if TCFG_AUDIO_ANC_ENABLE */
/* objs += \ */
	  /* $(ROOT)/audio/cpu/br33/audio_anc.o \ */
	  /* $(ROOT)/audio/cpu/br33/icsd_anc_user.o */
/* #endif */


//Audio Accelerator
objs +=     $(ROOT)/audio/cpu/br33/audio_accelerator/hw_fft.o 
objs +=     $(ROOT)/audio/cpu/br33/audio_vad/vad_mic.o 
//Audio Demo Files
#if EXPORT_PLATFORM_AUDIO_DEMO
objs +=     $(ROOT)/audio/cpu/br33/audio_demo/audio_dac_demo.o     $(ROOT)/audio/cpu/br33/anpu_demo/anpu_example.o     $(ROOT)/audio/cpu/br33/anpu_demo/anpu_performance_test.o 
#if TCFG_AUDIO_ADC_ENABLE
objs +=     $(ROOT)/audio/cpu/br33/audio_demo/audio_adc_demo.o     $(ROOT)/audio/cpu/br33/audio_demo/audio_adc_pt.o 
#endif

#endif



// *INDENT-OFF*

objs +=     $(ROOT)/apps/watch/ble/bt_ble.o     $(ROOT)/apps/watch/ble/ble_adv.o


objs +=     $(ROOT)/apps/watch/battery/charge.o     $(ROOT)/apps/watch/battery/charge_device_handle.o

#if 1//TCFG_SYS_LVD_EN
objs +=     $(ROOT)/apps/watch/battery/battery_level.o     $(ROOT)/apps/watch/battery/battery_offset.o
#endif


#if (TCFG_CHARGESTORE_ENABLE || TCFG_TEST_BOX_ENABLE)
objs +=     $(ROOT)/apps/watch/battery/charge_store.o
#endif



#if TCFG_KWS_VOICE_RECOGNITION_ENABLE
objs += 	$(ROOT)/apps/watch/mode/bt/bt_call_kws_handler.o     $(ROOT)/apps/watch/mode/bt/kws_voice_event_deal.o
#endif


#if TCFG_MIC_EFFECT_ENABLE
objs +=     $(ROOT)/apps/watch/mode/mic_effect/mic_effect.o 
#endif

#if TCFG_APP_PC_EN
objs +=     $(ROOT)/apps/watch/mode/pc/pc.o     $(ROOT)/apps/watch/mode/pc/pc_app_msg_handler.o     $(ROOT)/apps/watch/mode/pc/pc_key_msg_table.o 
#endif


#if TCFG_APP_VIDEO_REC_EN
objs +=     $(ROOT)/apps/watch/mode/video_rec/video_rec.o     $(ROOT)/apps/watch/mode/video_rec/video_rec_worker.o     $(ROOT)/apps/watch/mode/video_rec/video_rec_key_msg_table.o     $(ROOT)/apps/watch/mode/video_rec/video_rec_app_msg_handler.o

/* mode/video_rec/video_rec_ui.c 是 kid_camera 的界面实现，依赖该工程的字体；
 * 手表相册在 custom 下提供同名接口的 watch_album_video_rec_ui.c，二者只能编入一个。 */
#if !TCFG_WATCH_ALBUM_ENABLE
objs +=     $(ROOT)/apps/watch/mode/video_rec/video_rec_ui.o
#endif

#endif

/* 仪表预览页录像支持（DVP/UVC），由 TCFG_CAMERA_PAGE_REC_ENABLE 独立控制 */
#if TCFG_CAMERA_PAGE_REC_ENABLE
objs +=     $(ROOT)/apps/watch/mode/video_rec/camera_page_rec.o
#endif

#if TCFG_APP_VIDEO_DEC_EN
objs +=     $(ROOT)/apps/watch/mode/video_dec/video_dec.o     $(ROOT)/apps/watch/mode/video_dec/video_dec_key_msg_table.o     $(ROOT)/apps/watch/mode/video_dec/video_dec_app_msg_handler.o

/* 同上：kid_camera 的 video_dec_ui.c 与相册的 watch_album_video_dec_ui.c 实现同一组接口。 */
#if !TCFG_WATCH_ALBUM_ENABLE
objs +=     $(ROOT)/apps/watch/mode/video_dec/video_dec_ui.o
#endif

#endif

#if TCFG_VSTREAM_TRANSFER
objs +=     $(ROOT)/apps/watch/video/transfer/kid_wt_app.o     $(ROOT)/apps/watch/video/transfer/spp_transfer.o     $(ROOT)/apps/watch/video/transfer/transfer_stubs.o     $(ROOT)/apps/watch/video/transfer/vstream_chat.o     $(ROOT)/apps/watch/video/transfer/vstream_cmd.o     $(ROOT)/apps/watch/video/transfer/vstream_receiver.o     $(ROOT)/apps/watch/video/transfer/vstream_sender.o     $(ROOT)/apps/watch/video/transfer/vstream_h264.o     $(ROOT)/apps/watch/video/transfer/fps_counts.o     $(ROOT)/apps/watch/video/transfer/audio_app.o     $(ROOT)/apps/watch/video/transfer/kid_page_uart.o

/* KWT video pipeline: both implementations are always compiled.  Each file
 * guards itself with `#if TCFG_VSTREAM_TRANSFER && [KWT_USE_H264]`, so exactly
 * one defines the video_ops table (kid_wt_video_common.h) and the other
 * produces an empty object. */
objs +=     $(ROOT)/apps/watch/video/transfer/kid_wt_video.o     $(ROOT)/apps/watch/video/transfer/kid_wt_video_h264.o

#endif

/* jpeg_soft_pipeline.c 的大尺寸拍照路径同样使用 KWT_* 调试分配器;
 * VSTREAM 打开或 VIDEO0 软解路径都需要, 只登记一次。 */
#if TCFG_VSTREAM_TRANSFER || TCFG_VIDEO0_ENABLE
objs +=     $(ROOT)/apps/watch/video/transfer/kid_mem_dbg.o
#endif

#if TCFG_APP_PHOTO_EN
objs +=     $(ROOT)/apps/watch/mode/video_photo/video_photo.o     $(ROOT)/apps/watch/mode/video_photo/video_photo_key_msg_table.o     $(ROOT)/apps/watch/mode/video_photo/video_photo_app_msg_handler.o

/* 同上：kid_camera 的 video_photo_ui.c 与相册的 watch_album_video_photo_ui.c 实现同一组接口。 */
#if !TCFG_WATCH_ALBUM_ENABLE
objs +=     $(ROOT)/apps/watch/mode/video_photo/video_photo_ui.o
#endif

#endif

#if TCFG_APP_VIDEO_EN
objs +=     $(ROOT)/apps/watch/mode/video/video_player.o     $(ROOT)/apps/watch/mode/video/video_key_msg_table.o

#endif

#if TCFG_APP_RECORD_EN
objs +=     $(ROOT)/apps/watch/mode/record/record.o     $(ROOT)/apps/watch/mode/record/record_app_msg_handler.o     $(ROOT)/apps/watch/mode/record/record_key_msg_table.o 
#endif

#if TCFG_HOST_AUDIO_ENABLE
objs +=     $(ROOT)/apps/watch/audio/usb_host_audio_control.o     $(ROOT)/apps/watch/audio/usb_host_audio.o

#if TCFG_APP_USB_HOST_EN && !USB_HOST_NO_APP_MODE
objs +=     $(ROOT)/apps/watch/mode/usb_host_audio/usb_host_audio.o     $(ROOT)/apps/watch/mode/usb_host_audio/usb_host_key_msg_table.o
#endif
#endif

objs +=     $(ROOT)/apps/watch/mode/rtc/rtc.o     $(ROOT)/apps/watch/mode/rtc/rtc_app_msg_handler.o     $(ROOT)/apps/watch/mode/rtc/rtc_key_msg_table.o     $(ROOT)/apps/watch/mode/rtc/alarm_api.o     $(ROOT)/apps/watch/mode/rtc/alarm_user.o 

#if (TCFG_BT_AI_SEL_PROTOCOL&LE_AUDIO_CIS_RX_EN) // LE AUDIO协议选择
objs += 	$(ROOT)/apps/watch/mode/bt/le_audio/cig/app_le_connected.o 	$(ROOT)/apps/watch/mode/bt/le_audio/cig/le_connected.o 	$(ROOT)/apps/watch/mode/bt/le_audio/cig/le_connected_config.o 	$(ROOT)/apps/watch/mode/bt/le_audio/cig/le_connected_data_interchange.o 	$(ROOT)/apps/watch/mode/bt/le_audio/le_audio_common.o 
#endif

#ifdef CONFIG_NET_ENABLE
objs += 	$(ROOT)/apps/watch/net/net_event.o 
#endif


// *INDENT-OFF*

#if CONFIG_JLUI_ENABLE

#if EXPORT_WATCH_JLUI_APP_CODE_ENABLE

#if CONFIG_JL_UI_ENABLE

objs +=         $(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_draw_demo.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_animation_demo.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_alipay.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_compass.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_password.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_set.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_shortcut_menu.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_stopwatch.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_timer.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_voice_assistant.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_menu_manage.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_dial.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_dial_sel.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_dial_mode.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_menu_list.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_menu_waterfalls.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_batchtcharge.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_indoor_sports.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_momentum.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_outdoor_sports.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_sport_result.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_sport_target.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_sporting.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_sport_intensity_action.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_sport_target_set.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_upgrate.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_music.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_weather.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_photogragh.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_heart.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_oxygen.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_runlight.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_breathtrain.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_sleep.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_bloodpress.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_calendar.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_heat.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_phone.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_phone_keypad.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_phone_call_status.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_sleepaid.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_alarm_clock.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_calculator.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_mense_manage.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_notice.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_pullup_menu.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_sidebar.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_football.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_cube.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_cube_reflection.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_hexagon.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_hexagon_reflection.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_bedside_watch.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_flashlight.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_engineering_mode.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_rubiks_cube.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_findmy.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_bt_emitter.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_sd_music.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_smartwin.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_netapp_iflytek.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_iflytek.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_aidial.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_uvc_show.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_camera.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_music_bg.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_video_player.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_product_test.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_WATCH_PUBLIC_MOLDS/ui_action_demo_show.o 
#endif

#endif

#endif



// *INDENT-OFF*

#if CONFIG_JLUI_ENABLE

#if EXPORT_CSC_JLUI_APP_CODE_ENABLE

#if CONFIG_JL_UI_ENABLE

objs +=         $(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/language_text.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_bg_manage.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_charging.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_eq.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_find_earphone.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_language_select.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_lock_select.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_music.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_denoise.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_phone_call_status.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_setting.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_take_picture.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_topbar.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_volue_controls.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_weather.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_cube.o         $(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_cube_reflection.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_football_menu.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_hexagon.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_hexagon_reflection.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_dial.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_menu_list.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_set.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_menu_manage.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_alarm_clock.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_time_set.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/smartbox_info_manager.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_upgrade.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_dial_sel.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_sd_music.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_bt_emitter.o 		$(ROOT)/apps/watch/ui/jlui_app/STYLE_CSC_PUBLIC_MOLDS/ui_notice.o 

#endif


#endif

#endif


// *INDENT-OFF*

#if CONFIG_LV9_ENABLE

#if EXPORT_KID_INTERCOM_LVGL_APP_CODE_ENABLE

#if CONFIG_LVGL_UI_ENABLE

objs +=     $(patsubst %.c, %.o, $(shell find  $(ROOT)/apps/$(APP_CASE)/ui/lvgl_ui_app/lvgl_v9/kid_intercom_240x320_v1/custom -name '*.c' -print))     $(patsubst %.c, %.o, $(shell find  $(ROOT)/apps/$(APP_CASE)/ui/lvgl_ui_app/lvgl_v9/kid_intercom_240x320_v1/generated -name '*.c' -print))     $(ROOT)/apps/$(APP_CASE)/ui/lvgl_ui_app/lvgl_v9/kid_intercom_240x320_v1/ui_action.o 

#endif

#endif

#endif



// *INDENT-OFF*

#if CONFIG_LV9_ENABLE

#if EXPORT_WATCH_LVGL_APP_CODE_ENABLE

#if CONFIG_LVGL_UI_ENABLE

objs +=     $(patsubst %.c, %.o, $(shell find  $(ROOT)/apps/$(APP_CASE)/ui/lvgl_ui_app/lvgl_v9/watch_320x385_v1/custom -name '*.c' -print))     $(patsubst %.c, %.o, $(shell find  $(ROOT)/apps/$(APP_CASE)/ui/lvgl_ui_app/lvgl_v9/watch_320x385_v1/generated -name '*.c' -print))     $(ROOT)/apps/$(APP_CASE)/ui/lvgl_ui_app/lvgl_v9/watch_320x385_v1/ui_action.o 

#endif


#endif

#endif

// *INDENT-OFF*

#if CONFIG_LV9_ENABLE

#if EXPORT_KID_CAMERA_LVGL_APP_CODE_ENABLE

#if CONFIG_LVGL_UI_ENABLE

objs +=     $(patsubst %.c, %.o, $(shell find  $(ROOT)/apps/$(APP_CASE)/ui/lvgl_ui_app/lvgl_v9/kid_camera_320x240_v1/custom -name '*.c' -print))     $(patsubst %.c, %.o, $(shell find  $(ROOT)/apps/$(APP_CASE)/ui/lvgl_ui_app/lvgl_v9/kid_camera_320x240_v1/generated -name '*.c' -print))     $(ROOT)/apps/$(APP_CASE)/ui/lvgl_ui_app/lvgl_v9/kid_camera_320x240_v1/ui_action.o 

#endif

#endif

#endif



// *INDENT-OFF*

#if CONFIG_LV9_ENABLE

#if EXPORT_DASHBOARD_LVGL_APP_CODE_ENABLE

#if CONFIG_LVGL_UI_ENABLE

objs += $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/camera_display_ui.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/camera_rec_page_action.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/custom.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/dashboard_i18n.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/hardware_test.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/map/app_map.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/map/gfx_fill.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/map/gfx_port.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/map/map_gui_fonts.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/map/map_port.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/map/map_task.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/map/map_v8_compat.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/map/trk_api.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/map/ui_action_home.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/map/yzl_file.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/ui_action_music_bg.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/ui_action_page_map.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/ui_action_page_map_navi.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/ui_music_page_music.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/ui_music_page_video.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/ui_page_map_navi.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/custom/ui_update_page.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_events/callback_handler.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_events/events_init.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_events/i18n_handler.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_events/screen_handler.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_fonts/gui_fonts.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_fonts/lv_font_simsun_32.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_group/gui_group.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_guider.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_msg/gui_model_msg.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_msg/gui_msg.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_msg/gui_music_msg.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_msg/gui_sys_model_msg.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_res/res_common.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_scr/setup_scr_camera_rec_page.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_scr/setup_scr_hardware_test.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_scr/setup_scr_page_app_select.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_scr/setup_scr_page_map.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_scr/setup_scr_page_meter.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_scr/setup_scr_page_music.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_scr/setup_scr_page_video.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_scr/setup_scr_upgrade_page.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_scr/ui_scr_manager.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_scr/ui_style.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/gui_timelines/gui_timelines.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/generated/i18n/lv_i18n.o $(ROOT)/apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1/ui_action.o

#endif


#endif

#endif

