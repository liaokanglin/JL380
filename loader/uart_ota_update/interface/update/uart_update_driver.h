
#ifndef _UART_INTERACTIVE_DEV_
#define _UART_INTERACTIVE_DEV_

#include "typedef.h"
// #include "gpio.h"

void update_interactive_uart_hw_init(int *uart_dev, const char *ut_tx, const char *ut_rx, void (*cb)(void *, u32));
void update_interactive_uart_set_baud(int uart_dev, u32 baudrate);
u32 update_interactive_uart_read(int uart_dev, u8 *data, u32 len, u32 timeout_ms);
u32 update_interactive_uart_read_no_timeout(int uart_dev, u8 *data, u32 len);
u32 update_interactive_uart_write(int uart_dev, u8 *data, u32 len, u32 timeout_ms);
void update_interactive_uart_set_dir(int uart_dev, u8 mode);
void update_interactive_uart_close_deal(int uart_dev);

///////////////////////////////
void update_interactive_uart_init();
void update_interactive_uart_exit(void);
// int update_interactive_uart_set_ops(void *op_hdl, void *info);
// u32 update_interactive_uart_get_machine_num(u8 *name, u32 name_len);
// bool update_interactive_uart_send_update_ready();
// bool update_interactive_uart_get_sta(void);
// void update_interactive_set_offset_addr(u32 offset);

#endif

