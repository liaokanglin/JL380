#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".video_dec_key_msg_table.data.bss")
#pragma data_seg(".video_dec_key_msg_table.data")
#pragma const_seg(".video_dec_key_msg_table.text.const")
#pragma code_seg(".video_dec_key_msg_table.text")
#endif
#include "key_driver.h"
#include "app_main.h"
#include "system/includes.h"
#include "app_config.h"

#if TCFG_APP_VIDEO_DEC_EN

#if TCFG_IOKEY_ENABLE
const int key_video_dec_io_num0_msg_table[KEY_ACTION_MAX] = {
    /* CLICK */ APP_MSG_VIDEO_DEC_BACK,
    /* LONG  */ APP_MSG_NULL,//APP_MSG_CHANGE_MODE,
    /* HOLD  */ APP_MSG_NULL,
    /* UP    */ APP_MSG_NULL,
    /* DOUBLE*/ APP_MSG_NULL,
    /* TRIPLE*/ APP_MSG_NULL,
};
const int key_video_dec_io_num1_msg_table[KEY_ACTION_MAX] = {
    /* CLICK */ APP_MSG_VIDEO_DEC_PLAY,
    /* LONG  */ APP_MSG_VIDEO_DEC_SHOW_DEL_MENU,
    /* HOLD  */ APP_MSG_NULL,
    /* UP    */ APP_MSG_NULL,
    /* DOUBLE*/ APP_MSG_VIDEO_DEC_NEXT,
    /* TRIPLE*/ APP_MSG_NULL,
};
const int key_video_dec_io_num2_msg_table[KEY_ACTION_MAX] = {
    /* CLICK */ APP_MSG_VIDEO_DEC_NEXT,
    /* LONG  */ APP_MSG_VIDEO_DEC_BACK,
    /* HOLD  */ APP_MSG_NULL,
    /* UP    */ APP_MSG_NULL,
    /* DOUBLE*/ APP_MSG_VIDEO_DEC_PREV,
    /* TRIPLE*/ APP_MSG_NULL,
};
#endif

#if TCFG_ADKEY_ENABLE
#ifdef CONFIG_BOARD_AC5617A_DEMO
/* 样机板 5 AD 键: AD0=确认(播放/暂停, 长按删除菜单) AD1=上 AD2=下 AD3=左(上一个) AD4=右(下一个);
 * 删除菜单内的上/下导航由 ui_action_key_handler.c 发 APP_MSG_VIDEO_DEC_DEL_MENU_NAV 驱动, 不走本表 */
const int key_video_dec_ad_num0_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_VIDEO_DEC_PLAY, APP_MSG_VIDEO_DEC_SHOW_DEL_MENU, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL,
};
const int key_video_dec_ad_num1_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL,
};
const int key_video_dec_ad_num2_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL,
};
const int key_video_dec_ad_num3_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_VIDEO_DEC_PREV, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL,
};
const int key_video_dec_ad_num4_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_VIDEO_DEC_NEXT, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL, APP_MSG_NULL,
};
#else
const int key_video_dec_ad_num0_msg_table[KEY_ACTION_MAX] = {
    /* CLICK */ APP_MSG_VIDEO_DEC_PREV,
    /* LONG  */ APP_MSG_NULL,
    /* HOLD  */ APP_MSG_NULL,
    /* UP    */ APP_MSG_NULL,
    /* DOUBLE*/ APP_MSG_NULL,
    /* TRIPLE*/ APP_MSG_NULL,
};
const int key_video_dec_ad_num1_msg_table[KEY_ACTION_MAX] = {
    /* CLICK */ APP_MSG_VIDEO_DEC_PLAY,
    /* LONG  */ APP_MSG_VIDEO_DEC_SHOW_DEL_MENU,
    /* HOLD  */ APP_MSG_NULL,
    /* UP    */ APP_MSG_NULL,
    /* DOUBLE*/ APP_MSG_NULL,
    /* TRIPLE*/ APP_MSG_NULL,
};
const int key_video_dec_ad_num2_msg_table[KEY_ACTION_MAX] = {
    /* CLICK */ APP_MSG_VIDEO_DEC_NEXT,
    /* LONG  */ APP_MSG_NULL,
    /* HOLD  */ APP_MSG_NULL,
    /* UP    */ APP_MSG_NULL,
    /* DOUBLE*/ APP_MSG_VIDEO_DEC_ZOOM_CYCLE,
    /* TRIPLE*/ APP_MSG_NULL,
};
#endif
#endif

const struct key_remap_table video_dec_mode_key_table[] = {
#if TCFG_IOKEY_ENABLE
    { .key_value = KEY_IO_NUM0, .remap_table = key_video_dec_io_num0_msg_table },
    { .key_value = KEY_IO_NUM1, .remap_table = key_video_dec_io_num1_msg_table },
    { .key_value = KEY_IO_NUM2, .remap_table = key_video_dec_io_num2_msg_table },
#endif
#if TCFG_ADKEY_ENABLE
    { .key_value = KEY_AD_NUM0, .remap_table = key_video_dec_ad_num0_msg_table },
    { .key_value = KEY_AD_NUM1, .remap_table = key_video_dec_ad_num1_msg_table },
    { .key_value = KEY_AD_NUM2, .remap_table = key_video_dec_ad_num2_msg_table },
#ifdef CONFIG_BOARD_AC5617A_DEMO
    { .key_value = KEY_AD_NUM3, .remap_table = key_video_dec_ad_num3_msg_table },
    { .key_value = KEY_AD_NUM4, .remap_table = key_video_dec_ad_num4_msg_table },
#endif
#endif
    { .key_value = 0xff }
};

#endif /* #if TCFG_APP_VIDEO_DEC_EN */
