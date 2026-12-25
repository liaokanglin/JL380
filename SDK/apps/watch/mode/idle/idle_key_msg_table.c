#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".idle_key_msg_table.data.bss")
#pragma data_seg(".idle_key_msg_table.data")
#pragma const_seg(".idle_key_msg_table.text.const")
#pragma code_seg(".idle_key_msg_table.text")
#endif
#include "key_driver.h"
#include "app_main.h"
#include "init.h"


#if TCFG_ADKEY_ENABLE
//短按                  //长按                  //hold                       //长按抬起                  //双击                       //三击
const int key_idle_ad_num0_msg_table[KEY_ACTION_MAX] = {
#ifdef CONFIG_BOARD_AC5617A_DEMO
    /* 样机板 AD0 是确认键(主页面由 LVGL 发 ENTER 激活焦点按钮), 开关机挪到 K2(IO0) */
    APP_MSG_NULL,     			APP_MSG_NULL,      			APP_MSG_NULL,      			APP_MSG_NULL,           	 APP_MSG_NULL,        APP_MSG_NULL,
#else
    APP_MSG_NULL,     			APP_MSG_KEY_POWER_ON,       APP_MSG_KEY_POWER_ON_HOLD,  APP_MSG_NULL,           	 APP_MSG_NULL,        APP_MSG_NULL,
#endif
};
const int key_idle_ad_num1_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ad_num2_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ad_num3_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ad_num4_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ad_num5_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ad_num6_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ad_num7_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ad_num8_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ad_num9_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
#endif

#if TCFG_IRKEY_ENABLE
//短按                //长按                  //hold                       //长按抬起                   //双击                       //三击
const int key_idle_ir_num0_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     	APP_MSG_KEY_POWER_ON,       APP_MSG_KEY_POWER_ON_HOLD,  APP_MSG_NULL,           	 APP_MSG_NULL,           	APP_MSG_NULL,
};
const int key_idle_ir_num1_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num2_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num3_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num4_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num5_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num6_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num7_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num8_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num9_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num10_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num11_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num12_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num13_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num14_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num15_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num16_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num17_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num18_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num19_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_ir_num20_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
#endif

#if TCFG_IOKEY_ENABLE
//短按                //长按                  //hold                       //长按抬起                   //双击                       //三击
const int key_idle_io_num0_msg_table[KEY_ACTION_MAX] = {
#ifdef CONFIG_BOARD_AC5617A_DEMO
    /* 样机板 K2 长按=关机(UI 兜底已处理), 不再走应用层开机手势, 避免一次按键双路 */
    APP_MSG_NULL,     			APP_MSG_NULL,      			APP_MSG_NULL,      			APP_MSG_NULL,           	 APP_MSG_NULL,        APP_MSG_NULL,
#else
    APP_MSG_NULL,     			APP_MSG_KEY_POWER_ON,       APP_MSG_KEY_POWER_ON_HOLD,  APP_MSG_NULL,           	 APP_MSG_NULL,        APP_MSG_NULL,
#endif
};
const int key_idle_io_num1_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_io_num2_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_io_num3_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_io_num4_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_io_num5_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_io_num6_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_io_num7_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_io_num8_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
const int key_idle_io_num9_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,     		APP_MSG_NULL,       	APP_MSG_NULL,       	APP_MSG_NULL,            APP_MSG_NULL,           APP_MSG_NULL,
};
#endif
#if TCFG_LPTOUCH_ENABLE
//ch0-ch7,目前只用到ch3,ch4,ch5
const int key_idle_lptouch_num0_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,  APP_MSG_NULL,  APP_MSG_NULL,
};

const int key_idle_lptouch_num1_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,  APP_MSG_NULL,  APP_MSG_NULL,
};

const int key_idle_lptouch_num2_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,  APP_MSG_NULL,  APP_MSG_NULL,
};

const int key_idle_lptouch_num3_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,  APP_MSG_NULL,  APP_MSG_NULL,
};

const int key_idle_lptouch_num4_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,  APP_MSG_NULL,  APP_MSG_NULL,
};

const int key_idle_lptouch_num5_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,  APP_MSG_NULL,  APP_MSG_NULL,
};

const int key_idle_lptouch_num6_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,  APP_MSG_NULL,  APP_MSG_NULL,
};

const int key_idle_lptouch_num7_msg_table[KEY_ACTION_MAX] = {
    APP_MSG_NULL,  APP_MSG_NULL,  APP_MSG_NULL,
};

/* 滑动手势消息表: 仅 KEY_ACTION_SWIPE 索引有效, 其余为 APP_MSG_NULL */
const int key_idle_lptouch_swipe_forward_msg_table[KEY_ACTION_MAX] = {
    [KEY_ACTION_SWIPE] = APP_MSG_NULL,
};

const int key_idle_lptouch_swipe_backward_msg_table[KEY_ACTION_MAX] = {
    [KEY_ACTION_SWIPE] = APP_MSG_NULL,
};
/* 双指长按消息表: 依次触发的时长阈值 */
const int key_idle_lptouch_two_finger_msg_table[KEY_ACTION_MAX] = {
    [KEY_ACTION_HOLD_2SEC] = APP_MSG_NULL,
    [KEY_ACTION_HOLD_3SEC] = APP_MSG_NULL,
    [KEY_ACTION_HOLD_5SEC] = APP_MSG_NULL,
};
#endif


const struct key_remap_table idle_mode_key_table[] = {
#if TCFG_ADKEY_ENABLE
    { .key_value = KEY_AD_NUM0, .remap_table = key_idle_ad_num0_msg_table },
    { .key_value = KEY_AD_NUM1, .remap_table = key_idle_ad_num1_msg_table },
    { .key_value = KEY_AD_NUM2, .remap_table = key_idle_ad_num2_msg_table },
    { .key_value = KEY_AD_NUM3, .remap_table = key_idle_ad_num3_msg_table },
    { .key_value = KEY_AD_NUM4, .remap_table = key_idle_ad_num4_msg_table },
    { .key_value = KEY_AD_NUM5, .remap_table = key_idle_ad_num5_msg_table },
    { .key_value = KEY_AD_NUM6, .remap_table = key_idle_ad_num6_msg_table },
    { .key_value = KEY_AD_NUM7, .remap_table = key_idle_ad_num7_msg_table },
    { .key_value = KEY_AD_NUM8, .remap_table = key_idle_ad_num8_msg_table },
    { .key_value = KEY_AD_NUM9, .remap_table = key_idle_ad_num9_msg_table },
#endif
#if TCFG_IRKEY_ENABLE
    { .key_value = KEY_IR_NUM0, .remap_table = key_idle_ir_num0_msg_table },
    { .key_value = KEY_IR_NUM1, .remap_table = key_idle_ir_num1_msg_table },
    { .key_value = KEY_IR_NUM2, .remap_table = key_idle_ir_num2_msg_table },
    { .key_value = KEY_IR_NUM3, .remap_table = key_idle_ir_num3_msg_table },
    { .key_value = KEY_IR_NUM4, .remap_table = key_idle_ir_num4_msg_table },
    { .key_value = KEY_IR_NUM5, .remap_table = key_idle_ir_num5_msg_table },
    { .key_value = KEY_IR_NUM6, .remap_table = key_idle_ir_num6_msg_table },
    { .key_value = KEY_IR_NUM7, .remap_table = key_idle_ir_num7_msg_table },
    { .key_value = KEY_IR_NUM8, .remap_table = key_idle_ir_num8_msg_table },
    { .key_value = KEY_IR_NUM9, .remap_table = key_idle_ir_num9_msg_table },
    { .key_value = KEY_IR_NUM10, .remap_table = key_idle_ir_num10_msg_table },
    { .key_value = KEY_IR_NUM11, .remap_table = key_idle_ir_num11_msg_table },
    { .key_value = KEY_IR_NUM12, .remap_table = key_idle_ir_num12_msg_table },
    { .key_value = KEY_IR_NUM13, .remap_table = key_idle_ir_num13_msg_table },
    { .key_value = KEY_IR_NUM14, .remap_table = key_idle_ir_num14_msg_table },
    { .key_value = KEY_IR_NUM15, .remap_table = key_idle_ir_num15_msg_table },
    { .key_value = KEY_IR_NUM16, .remap_table = key_idle_ir_num16_msg_table },
    { .key_value = KEY_IR_NUM17, .remap_table = key_idle_ir_num17_msg_table },
    { .key_value = KEY_IR_NUM18, .remap_table = key_idle_ir_num18_msg_table },
    { .key_value = KEY_IR_NUM19, .remap_table = key_idle_ir_num19_msg_table },
    { .key_value = KEY_IR_NUM20, .remap_table = key_idle_ir_num20_msg_table },
#endif
#if TCFG_IOKEY_ENABLE
    { .key_value = KEY_IO_NUM0, .remap_table = key_idle_io_num0_msg_table },
    { .key_value = KEY_IO_NUM1, .remap_table = key_idle_io_num1_msg_table },
    { .key_value = KEY_IO_NUM2, .remap_table = key_idle_io_num2_msg_table },
    { .key_value = KEY_IO_NUM3, .remap_table = key_idle_io_num3_msg_table },
    { .key_value = KEY_IO_NUM4, .remap_table = key_idle_io_num4_msg_table },
    { .key_value = KEY_IO_NUM5, .remap_table = key_idle_io_num5_msg_table },
    { .key_value = KEY_IO_NUM6, .remap_table = key_idle_io_num6_msg_table },
    { .key_value = KEY_IO_NUM7, .remap_table = key_idle_io_num7_msg_table },
    { .key_value = KEY_IO_NUM8, .remap_table = key_idle_io_num8_msg_table },
    { .key_value = KEY_IO_NUM9, .remap_table = key_idle_io_num9_msg_table },
#endif
#if TCFG_LPTOUCH_ENABLE
    /* 单通道触摸按键 ch0~ch7 */
    { .key_value = KEY_LPTOUCH_NUM0, .remap_table = key_idle_lptouch_num0_msg_table },
    { .key_value = KEY_LPTOUCH_NUM1, .remap_table = key_idle_lptouch_num1_msg_table },
    { .key_value = KEY_LPTOUCH_NUM2, .remap_table = key_idle_lptouch_num2_msg_table },
    { .key_value = KEY_LPTOUCH_NUM3, .remap_table = key_idle_lptouch_num3_msg_table },
    { .key_value = KEY_LPTOUCH_NUM4, .remap_table = key_idle_lptouch_num4_msg_table },
    { .key_value = KEY_LPTOUCH_NUM5, .remap_table = key_idle_lptouch_num5_msg_table },
    { .key_value = KEY_LPTOUCH_NUM6, .remap_table = key_idle_lptouch_num6_msg_table },
    { .key_value = KEY_LPTOUCH_NUM7, .remap_table = key_idle_lptouch_num7_msg_table },
    /* 滑动手势 */
    { .key_value = KEY_LPTOUCH_SWIPE_FORWARD,  .remap_table = key_idle_lptouch_swipe_forward_msg_table },
    { .key_value = KEY_LPTOUCH_SWIPE_BACKWARD, .remap_table = key_idle_lptouch_swipe_backward_msg_table },
    /* 双指长按 */
    { .key_value = KEY_LPTOUCH_TWO_FINGER,     .remap_table = key_idle_lptouch_two_finger_msg_table },
#endif

    { .key_value = 0xff }
};


