#ifndef _AI_TUNE_H_
#define _AI_TUNE_H_

#include "typedef.h"

#define PIPELINE_UUID_AI_TUNE           0x88ED
#define NODE_NAME_AIEQ0_UUID            0x70B5 //name转换的uuid

#define AI_TUNE_UPDATE_FADE             BIT(0)
#define AI_TUNE_UPDATE_XFADE            BIT(1) //资源消耗多，效果切换平滑度更优
#define AI_TUNE_UPDATE_FORCE            BIT(2) //强制执行一次效果更新

#define AI_TUNE_UPDATE_MODE             AI_TUNE_UPDATE_XFADE
#define AI_TUNE_UPDATE_MODE_FORCE       (AI_TUNE_UPDATE_MODE | AI_TUNE_UPDATE_FORCE)

int ai_tune_process(s16 cur_vol, s16 max_vol, u8 mode);
int ai_tune_tool_packet_len();
void ai_tune_tool_packet_fill(u8 *packet, s16 cur_vol, s16 max_vol);


#endif
