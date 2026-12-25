#ifndef _USER_CFG_ID_H_
#define _USER_CFG_ID_H_

/*
 * VM 配置项 ID 分区(与 interface/utils/syscfg_id.h 对齐):
 * 注: 部分芯片(如 br67)的 VM 实现在 maskrom 内, 索引上限固定 256,
 *     因此本文件只使用 [1 ~ 49] 和 [180 ~ 252], 不使用 256 以上 ID。
 *   [1   ~ 49 ]  用户自定义(本文件 APP CASE 相关), 只存 VM
 *   [50  ~ 179]  SDK 保留(50~99 只存VM; 100~127 VM+bin+btif; 128~177 库保留), 本文件不得占用
 *   [180 ~ 230]  SDK 拓展项
 *   [231 ~ 241]  用户自定义项
 *   [242 ~ 252]  空闲保留(本文件可用)
 *   [253 ~ 255]  SDK 保留(在线调试/保存项), 本文件不得占用
 *   [256 ~ 511]  SDK 保留/空闲, 为兼容 256 索引的 VM 实现不使用
 *   [512 ~ 700]  只存 sys_cfg.bin, 本文件不得占用
 * 注意: 本次调整改变了部分配置项的 ID, 与旧固件的 VM 数据不兼容, 升级时需重置对应配置。
 */

//=================================================================================//
//                            与APP CASE相关配置项[1 ~ 49]                          //
//=================================================================================//
#define 	CFG_EARTCH_ENABLE_ID	        1
#define 	CFG_PBG_MODE_INFO		        2
#define     VM_FM_INFO				        3
#define    	CFG_SCENE_INDEX                 4
#define     VM_LP_NFC_TAG_BUF_DATA          5
#define     CFG_SPK_EQ_SEG_SAVE             6
#define     CFG_SPK_EQ_GLOBAL_GAIN_SAVE     7
#define 	CFG_BCS_MAP_WEIGHT	    	    8
#define     ADV_SEQ_RAND                    9
#define 	CFG_HAVE_MASS_STORAGE           10
#define     CFG_MUSIC_MODE                  11
#define		LP_KEY_EARTCH_TRIM_VALUE        12

#define     CFG_RCSP_ADV_ANC_VOICE          13
#define     CFG_RCSP_ADV_ANC_VOICE_MODE     14
#define     CFG_RCSP_ADV_ANC_VOICE_KEY      15
#define     CFG_VOLUME_ENHANCEMENT_MODE     16
#define 	CFG_UI_SYS_INFO		            17
#define     CFG_DMS_MALFUNC_STATE_ID        18//dms故障麦克风检测默认使用哪个mic的参数id
#define     CFG_EQ0_INDEX                   19
#define     CFG_MIC_EFF_VOLUME_INDEX        20
#define 	VM_WATCH_SELECT				    21
#define 	VM_UI_SYS_INFO				    22
#define     VM_UI_FILE_LIST				    23
#define     VM_RESET_EX_FLASH_FLAG          24

#define     CFG_LE_AUDIO_EN             	25  //原 50, 与 syscfg 的 50~99 SDK 保留区冲突

#define     CFG_DACLDO_TRIM                 31//保存DACLDO配置参数id

#define     VM_CHARGE_PROGI_VOLT            37	//保留的progi口的恒流时候电压

// findmy
#define     CFG_FMNA_BLE_ADDRESS_INFO       38
#define     CFG_FMNA_SOFTWARE_AUTH_START    39
#define     CFG_FMNA_SOFTWARE_AUTH_END      (CFG_FMNA_SOFTWARE_AUTH_START + 4)
#define     CFG_FMNA_SOFTWARE_AUTH_FLAG     44
#define     CFG_FMY_INFO                    45

#define     PT_TEST_RESULT             		46//
#define     CFG_VBG_TRIM                    47	//保存VBG配置参数id

#define     CFG_DIAL_TYPE_SEL                    48	//表盘类型选择
#define     CFG_DUER_ACCESS_TOKEN                    49	//小度token
//MAX49

//=================================================================================//
//            	SDK配置拓展配置项 使用 [180 ~ 230]        	                       //
//=================================================================================//
#define		CFG_RCSP_ADV_HIGH_LOW_VOL		 		180
#define     CFG_RCSP_ADV_EQ_MODE_SETTING     		181
#define     CFG_RCSP_ADV_EQ_DATA_SETTING     		182
#define     CFG_RCSP_ADV_TIME_STAMP          		183
#define     CFG_RCSP_ADV_WORK_SETTING        		184
#define     CFG_RCSP_ADV_MIC_SETTING         		185
#define     CFG_RCSP_ADV_LED_SETTING         		186
#define     CFG_RCSP_ADV_KEY_SETTING         		187
#define     CFG_RCSP_MISC_DRC_SETTING        		188
#define     CFG_RCSP_MISC_REVERB_ON_OFF      		189
#define     VM_COLOR_LED_SETTING			 		190
#define     VM_EXTRA_FLASH_UPDATE_FLAG		 		191
#define     VM_EXTRA_FLASH_ALL_UPDATE_FLAG	 		192
#define     USER_PASSWORD                    		193    // 用户开机密码
#define     USER_PASSWORD_ON                 		194    // 用户开机密码功能是否开启
#define     VM_SPORT_INFO_SWITCH_FLAG        		195
#define     VM_SPORT_INFO_MODE_FLAG          		196
#define     VM_SPORT_INFO_EXERCISE_HEART_RATE 		197
#define     VM_SPORT_INFO_PERSONAL_INFO_FLAG 		198
#define     VM_SPORT_INFO_SEDENTARY          		199
#define     VM_SPORT_INFO_SLEEP_DETECTION	 		200
#define     VM_SPORT_INFO_FALL_DETECTION     		201
#define     VM_SPORT_INFO_RAISE_WRIST        		202
#define 	VM_SPORT_INFO_DAILY_DATA		 		203
#define 	VM_SHM_DAILY_ACTIVE						204
#define 	VM_SHM_DAILY_ACTIVE_TARGET				205
#define 	VM_MENSE_INFO							206
/*手表应用数据存储*/
#define     VM_SMALL_FILE_MANAGER                   207
#define     VM_SMALL_FILE_PHONEBOOK                 208
#define     VM_SMALL_FILE_CALL_LOG                  209
#define     VM_SMALL_FILE_WEATHER                   210
#define     VM_SMALL_FILE_MESSAGE_0                 211
#define     VM_SMALL_FILE_MESSAGE_1                 212
#define     VM_SMALL_FILE_MESSAGE_2                 213
#define     VM_SMALL_FILE_MESSAGE_3                 214
#define     VM_SMALL_FILE_MESSAGE_4                 215
#define     VM_SMALL_FILE_SPORTRECORD_0             216
#define     VM_SMALL_FILE_SPORTRECORD_1             217
#define     VM_SMALL_FILE_BLOOD_OXYGEN_0            218
#define     VM_SMALL_FILE_BLOOD_OXYGEN_1            219
#define     VM_SMALL_FILE_BLOOD_OXYGEN_2            220
#define     VM_SMALL_FILE_BLOOD_OXYGEN_3            221
#define     VM_SMALL_FILE_SLEEP_0                   222
#define     VM_SMALL_FILE_SLEEP_1                   223
#define     VM_SMALL_FILE_SLEEP_2                   224
#define     VM_SMALL_FILE_SLEEP_3                   225
#define     VM_SMALL_FILE_HEART						226
#define     VM_SMALL_FILE_START						VM_SMALL_FILE_MANAGER
#define     VM_SMALL_FILE_END						VM_SMALL_FILE_HEART
/*手表应用数据存储*/
#define		VM_BATTERY_INFO  						227
/*蓝牙耳机列表数据*/
#define     CFG_BT_PAGE_LIST                        228
/*手表升级相关数据*/
#define		VM_REUSABLE_SPECIAL_UPDATE_INFO 		229		// 用于记录先推loader再升级资源的状态位
#define     CFG_VBG_I_TRIM                          230
//MAX230

//=================================================================================//
//             用户自定义配置项 使用 [231 ~ 241]            		               //
//=================================================================================//

#define 	VM_ID_MODE_MEMORY  						231

/*彩屏仓配置 begin*/
#define     VM_CSBG_SEQUENCE                       	232
#define     CFG_CHGBOX_ADDR                        	233//记忆耳机的mac地址
#define     VM_BAT_PRESENT                         	234//记忆电量
#define     FIRST_START_INFO                       	235//首次上电
/*彩屏仓配置 end*/


#define     VM_ID_KIDCAM_SETTINGS                   236

/*HTTP OTA预留区(UI资源,单备份)升级"进行中"标记; 掉电后开机直入升级页*/
#define     VM_HTTP_OTA_INSTALL_FLAG                237

/*系统提示音(tone)/通话音量: 与 CFG_MUSIC_VOL 一样掉电记忆。
 * 之前这两个通道只改 RAM 不落盘, 每次开机都被 Vol_SysTone/Vol_BtcCall 的配置默认值覆盖*/
#define     CFG_TONE_VOL                			238
#define     CFG_CALL_VOL                			239

/* 儿童对讲机(KWT)配对记录。注意: 不能用 105/106 —— 那是 SDK 保留的
 * VM_OLD_RTC_TIME/VM_OLD_REAL_TIME, RTC 驱动(rtc_lptmr_save_context)会在每次软关机时
 * 用 48 字节 RTC 上下文覆写 VM 105, 导致配对记录丢失、开机误判为"未配对"。 */
#define     CFG_KWT_REMOTE_ADDR_INFO                240   //配对的对端 MAC(6 字节)
#define     CFG_KWT_MASTER_ROLE_INFO                241   //主从角色(1 字节, 1=主设备/配对发起方)

/* dashboard 多国语言选择: 1 字节索引(0=zh_cn 1=en 2=ja 3=ko), 掉电记忆 */
#define     VM_ID_DASHBOARD_LANG                    242
//MAX242

#endif /* #ifndef _USER_CFG_ID_H_ */
