#ifndef AUDIO_PATH_VOLUME_H
#define AUDIO_PATH_VOLUME_H

#include "generic/typedef.h"

#define AUDIO_PATH_VOLUME_IIS       "Vol_IISMusic"
#define AUDIO_PATH_VOLUME_BT_MUSIC  "Vol_BtmMusic"
#define AUDIO_PATH_VOLUME_TONE      "Vol_SysTone"
#define AUDIO_PATH_VOLUME_KEY_TONE  "Vol_SysKTone"
#define AUDIO_PATH_VOLUME_RING      "Vol_SysRing"

/*
 * Call from app_core after the target stream has started.
 * volume is a node-specific level, not a linear amplitude percentage.
 * Return 0 on success, a negative error on failure. No VM/state update;
 * apply the desired level again after reopening the target stream.
 */
int set_path_volume(const char *name, s16 volume);

/* Named-path wrappers with the same return values and calling requirements.
 * Current tool configuration: IIS/BT 0..100, TONE 0..16.
 * The exported node configuration determines the allowed maximum.
 */
int set_iis_volume(s16 volume);
int set_bt_volume(s16 volume);
int set_tone_volume(s16 volume);

#endif
