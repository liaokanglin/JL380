#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".uart_test.data.bss")
#pragma data_seg(".uart_test.data")
#pragma const_seg(".uart_test.text.const")
#pragma code_seg(".uart_test.text")
#endif
#include "system/includes.h"
#include "uart.h"

#define LOG_TAG             "[uart_dmeo]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

static void uart_irq_func(int uart_num, enum uart_event event)
{
    if (event & UART_EVENT_TX_DONE) {
        printf("uart[%d] tx done", uart_num);
    }

    if (event & UART_EVENT_RX_DATA) {
        printf("uart[%d] rx data", uart_num);
    }

    if (event & UART_EVENT_RX_TIMEOUT) {
        printf("uart[%d] rx timerout data", uart_num);
    }

    if (event & UART_EVENT_RX_FIFO_OVF) {
        printf("uart[%d] rx fifo ovf", uart_num);
    }
}

struct uart_frame {
    u16 crc;
    u16 length;
    u8 data[0];
};
void uart_sync_demo(void *p)
{
    const struct uart_config config = {
        .baud_rate = 1000000,//如果uart没有dma:波特率越小接收越稳(<256000),适当提高中断优先级
        .tx_pin = IO_PORTA_03,
        .rx_pin = IO_PORTA_02,
        .parity = UART_PARITY_DISABLE,
        .tx_wait_mutex = 0,//1:不支持中断调用,互斥,0:支持中断,不互斥
    };

    void *uart_rx_ptr = dma_malloc(768);

    const struct uart_dma_config dma = {
        .rx_timeout_thresh = 3 * 10000000 / config.baud_rate, //单位:us,公式：3*10000000/baud(ot:3个byte时间)
        .event_mask = UART_EVENT_TX_DONE | UART_EVENT_RX_FIFO_OVF | UART_EVENT_RX_TIMEOUT | UART_EVENT_RX_DATA, //uart没有dma:没有UART_EVENT_RX_TIMEOUT模式
        .irq_priority = 3,
        .irq_callback = uart_irq_func,
        .rx_cbuffer = uart_rx_ptr,
        .rx_cbuffer_size = 768,
        .frame_size = 768,//uart有dma:frame_size=rx_cbuffer_size; 无dma:接收固定长度，frame_size=固定长度
    };

    printf("************uart demo***********\n");
    int ut = uart_init(-1, &config);
    if (ut < 0) {
        printf("uart(%d) init error\n", ut);
        while (1) {
            wdt_clear();
        }
    } else {
        printf("uart(%d) init ok\n", ut);
    }
    int r = uart_dma_init(ut, &dma);
    if (r < 0) {
        printf("uart(%d) dma init error\n", ut);
        while (1) {
            wdt_clear();
        }
    } else {
        printf("uart(%d) dma init ok\n", ut);
    }

    uart_dump();
    struct uart_frame *frame = (struct uart_frame *)dma_malloc(512);

    while (1) {
        r = uart_recv_blocking(ut, frame, 512, 10);
        if (r > 0) { //ok
            printf("r:%d\n", r);
            printf_buf((u8 *)frame, r);
            r = uart_send_blocking(ut, frame, r, 20);
        }
        os_time_dly(10);
        /* wdt_clear(); */
    }
}
void uart_demo()
{
    int err = task_create(uart_sync_demo, NULL, "periph_demo");
    if (err != OS_NO_ERR) {
        r_printf("creat fail %x\n", err);
    }
}

