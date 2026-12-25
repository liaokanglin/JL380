#ifndef __UART_PROTOCOL_ANALYZE_H__
#define __UART_PROTOCOL_ANALYZE_H__

enum {
    NORMAL_UPDATE_MODE = 0,   // 旧的串口升级流程: flash和ram的sdk_jump_flag均不为SDK_JUMP_FLAG
    NEW_UPDATE_SDK_JUMP_MODE = 0xFA002020, // 新串口升级流程,从SDK跳转: flash和ram的sdk_jump_flag均为SDK_JUMP_FLAG
    NEW_UPDATE_RESET_POWERON_MODE = 0xFA003030,  // 新串口升级流程,复位或者重新上电: flash为SDK_JUMP_FLAG, ram不为SDK_JUMP_FLAG
};

void uart_update_init(void *buf, u32 len);
void uart_update_set_gpio(u8 *gpio);
int uart_send_update_len(u32 update_len);
u32 uart_dev_receive_data(void *buf, u32 relen, u32 addr);
bool uart_update_stop(u8 *buf, u32 len);
void uart_param_save(void *buf, u8 poweron);

u8 uart_update_get_keep_live_flag(void);
bool uart_keep_alive(u8 *buf, u32 len);

#endif //__UART_PROTOCOL_ANALYZE_H__
