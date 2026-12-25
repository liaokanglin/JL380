#include "uart.h"

#define     TCFG_DEBUG_UART_BAUDRATE    2000000
#define     DEBUG_UART_NUM              0
#define     TCFG_DEBUG_UART_TX_PIN      IO_PORTA_04

void debug_uart_init(const char *tx_pin, u32 baud)
{
    if (baud == 0) {
        return;
    }
    const struct uart_config debug_uart_config = {
        .baud_rate = baud,
        .tx_pin = gpio_get_port(tx_pin),
        .rx_pin = -1,
        /* .baud_rate = TCFG_DEBUG_UART_BAUDRATE, */
        /* .tx_pin = TCFG_DEBUG_UART_TX_PIN, */
        /* .rx_pin = IO_PORTB_05, */
        .tx_wait_mutex = 0,//1:不支持中断调用,互斥,0:支持中断,不互斥
    };

    uart_init(DEBUG_UART_NUM, &debug_uart_config);
//    JL_PORTA->DIR &= ~BIT(4);
//    JL_OMAP->PA4_OUT = FO_UART0_TX;
}

/* #define     tx_byte(a,b)  uart_putbyte(a,b) */
#define     tx_byte(a,b)  log_byte(a,b)


int putchar(int a)
{
    /* old_putchar(a); */
    if (a == '\n') {
        tx_byte(DEBUG_UART_NUM, '\r');
    } else if (a == '\r') {
        return a;
    }
    tx_byte(DEBUG_UART_NUM, a);
    return a;
}
void debug_uart_close()
{
    uart_deinit(DEBUG_UART_NUM);
}
