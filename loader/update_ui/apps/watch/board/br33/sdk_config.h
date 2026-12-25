#ifndef SDK_CONFIG_H
#define SDK_CONFIG_H

#include "msys_sdk_config.h"

#if !TCFG_UI_ENABLE
#error "TCFG_UI_ENABLE must be 1 for loader_ui"
#endif

#endif
