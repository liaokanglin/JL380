#ifndef __RCSP_AI_DIALOGUE_CALL_H__
#define __RCSP_AI_DIALOGUE_CALL_H__

#if RCSP_AI_DIALOGUE_ENABLE
/* Call from app_core before opening call audio. Returns 0 if the existing
 * RCSP recording could not be released; the caller must not open ESCO then.
 * On success, releases RCSP-owned AI and enabled translator recording
 * synchronously, without waiting for an APP reply. Other MIC owners are
 * outside this interface's scope. */
int rcsp_ai_dialogue_prepare_call(void);

/* Covers both HFP call state and an already-open SCO recorder (e.g. Siri). */
int rcsp_ai_dialogue_call_is_busy(void);

#endif /* RCSP_AI_DIALOGUE_ENABLE */

#endif /* __RCSP_AI_DIALOGUE_CALL_H__ */
