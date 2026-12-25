#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".audio_path_volume.data.bss")
#pragma data_seg(".audio_path_volume.data")
#pragma const_seg(".audio_path_volume.text.const")
#pragma code_seg(".audio_path_volume.text")
#endif

#include "app_config.h"
#include "jlstream.h"
#include "volume_node.h"
#include "audio_path_volume.h"

int set_path_volume(const char *name, s16 volume)
{
    struct volume_cfg limits;
    struct volume_cfg cfg = {0};
    int ret;

    /* The framework and volume nodes store names in 16-byte buffers. */
    if (!name || !name[0] || strlen(name) >= 16 || volume < 0) {
        return -EINVAL;
    }
    ret = volume_ioc_get_cfg(name, &limits);
    if (ret) {
        printf("[PATH-VOL] config missing: %s, ret=%d\n", name, ret);
        return ret;
    }
    if (volume > limits.cfg_level_max) {
        printf("[PATH-VOL] %s level=%d exceeds max=%u\n",
               name, volume, limits.cfg_level_max);
        return -EINVAL;
    }

    cfg.bypass = VOLUME_NODE_CMD_SET_VOL;
    cfg.cur_vol = volume;
    ret = jlstream_set_node_param(NODE_UUID_VOLUME_CTRLER,
                                  name, &cfg, sizeof(cfg));
    printf("[PATH-VOL] %s level=%d/%u, node_ret=%d\n",
           name, volume, limits.cfg_level_max, ret);

    /* volume_ioc_update_parm() returns true only with an active dvol handle. */
    if (ret == 1) {
        return 0;
    }
    return ret < 0 ? ret : -EFAULT;
}

int set_iis_volume(s16 volume)
{
    return set_path_volume(AUDIO_PATH_VOLUME_IIS, volume);
}

int set_bt_volume(s16 volume)
{
    return set_path_volume(AUDIO_PATH_VOLUME_BT_MUSIC, volume);
}

int set_tone_volume(s16 volume)
{
    return set_path_volume(AUDIO_PATH_VOLUME_TONE, volume);
}
