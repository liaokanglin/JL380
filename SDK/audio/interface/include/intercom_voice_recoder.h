#ifndef INTERCOM_VOICE_RECODER_H
#define INTERCOM_VOICE_RECODER_H

#include "jlstream.h"

int intercom_voice_recoder_open(u32 code_type, u8 ai_type);
void intercom_voice_recoder_close();
void intercom_voice_recoder_set_intercom_tx_node_func(int (*func)(u8 *, u32));

/* Tool preset indices, not VOICE_CHANGER_MODE enum values.
 * Read preset items from mode 0 of VoiceChang72931, in exported tool order.
 * Count returns 0 if no presets/node disabled, or a negative resource error.
 * The SDK supports indices 0..127. Index 0 is reserved for original voice. */
int intercom_voice_recoder_voice_change_get_count(void);
u8 intercom_voice_recoder_voice_change_get_index(void);

/* Serialize with recorder open/close in the audio control task.
 * Stopped: validate and save index. Running: apply the tool parameters now.
 * Power-on defaults to index 0; close/open retains the selected index.
 * Returns 0 on success; errors leave the selection unchanged. */
int intercom_voice_recoder_voice_change_set_index(u8 index);

/* Advance in tool preset order and wrap to 0; skip unsupported algorithms.
 * Tool preset count, order and parameters are not hardcoded in the interface. */
int intercom_voice_recoder_voice_change_next(void);

#endif
