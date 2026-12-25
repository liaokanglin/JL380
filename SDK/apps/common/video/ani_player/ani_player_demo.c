/**
 * @file ani_player_demo.c
 * @brief Minimal macro-configured ANI playback demo.
 *
 * Set ANI_PLAYER_DEMO_ENABLE to 1 and call the entry once the filesystem is
 * mounted (e.g. from app_main or a key handler); declare it at the call site:
 *     extern int  ani_player_demo_start(const char *path);
 *     extern void ani_player_demo_stop(void);
 *
 * Path, loop mode, display mode and target rect all come from the macros
 * below, so no UI work is needed for the first bring-up.
 */
#include "app_config.h"
#include "ani_player.h"

#define LOG_TAG_CONST       VIDEO_ANI
#define LOG_TAG             "[ANI]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

/* ------------------------- demo configuration ------------------------- */
#ifndef ANI_PLAYER_DEMO_ENABLE
#define ANI_PLAYER_DEMO_ENABLE      0
#endif
#ifndef ANI_PLAYER_DEMO_PATH
#define ANI_PLAYER_DEMO_PATH        CONFIG_ROOT_PATH"ani/demo.ani"
#endif
#ifndef ANI_PLAYER_DEMO_REPEAT
#define ANI_PLAYER_DEMO_REPEAT      ANI_REPEAT_INFINITE
#endif
#ifndef ANI_PLAYER_DEMO_SINK_MODE
#define ANI_PLAYER_DEMO_SINK_MODE   ANI_SINK_MODE_FB_DIRECT
#endif
#ifndef ANI_PLAYER_DEMO_X
#define ANI_PLAYER_DEMO_X           0
#endif
#ifndef ANI_PLAYER_DEMO_Y
#define ANI_PLAYER_DEMO_Y           0
#endif
#ifndef ANI_PLAYER_DEMO_W
#define ANI_PLAYER_DEMO_W           466     /* screen 466x466 */
#endif
#ifndef ANI_PLAYER_DEMO_H
#define ANI_PLAYER_DEMO_H           466
#endif
#ifndef ANI_PLAYER_DEMO_FB_NAME
#define ANI_PLAYER_DEMO_FB_NAME     NULL    /* -> "fb5" */
#endif

#if ANI_PLAYER_DEMO_ENABLE

static u8 g_ani_demo_started;

int ani_player_demo_start(const char *path)
{
    struct ani_player_cfg cfg;
    int ret;

    if (g_ani_demo_started) {
        return 0;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.path = path ? path : ANI_PLAYER_DEMO_PATH;
    cfg.repeat = ANI_PLAYER_DEMO_REPEAT;
    cfg.sink.mode = ANI_PLAYER_DEMO_SINK_MODE;
    cfg.sink.x = ANI_PLAYER_DEMO_X;
    cfg.sink.y = ANI_PLAYER_DEMO_Y;
    cfg.sink.width = ANI_PLAYER_DEMO_W;
    cfg.sink.height = ANI_PLAYER_DEMO_H;
    cfg.sink.fb_name = ANI_PLAYER_DEMO_FB_NAME;

    log_info("demo start: %s mode=%u %ux%u at %d,%d repeat=%d",
             cfg.path, cfg.sink.mode, cfg.sink.width, cfg.sink.height,
             cfg.sink.x, cfg.sink.y, cfg.repeat);

    ret = ani_player_open(&cfg);
    if (ret != 0) {
        log_error("demo open failed (%d)", ret);
        return ret;
    }

    ret = ani_player_start();
    if (ret != 0) {
        log_error("demo start failed (%d)", ret);
        ani_player_close();
        return ret;
    }

    g_ani_demo_started = 1;
    return 0;
}

void ani_player_demo_stop(void)
{
    if (!g_ani_demo_started) {
        return;
    }
    ani_player_close();
    g_ani_demo_started = 0;
    log_info("demo stopped");
}

#endif /* ANI_PLAYER_DEMO_ENABLE */
