#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".uart_update_driver.data.bss")
#pragma data_seg(".uart_update_driver.data")
#pragma const_seg(".uart_update_driver.text.const")
#pragma code_seg(".uart_update_driver.text")
#endif
#include "power/p33.h"
#include "irq.h"
#include "gpio.h"
#include "clock.h"
#include "wdt.h"
#include "uart.h"

#define UART_NUM_IN_CPU  3
typedef struct {
    u8 uart_update_init_succ;//初始化成功标志
    /* int update_uart_sel;//uart 0、1、2选择 */
    void (*uart_update_isr_callback)(void *buf, u32 len); //回调函数
    /* u8 *uart_dma_buf; //传入uart驱动的DMAbuf */
} UART_UP_CTL;

static UART_UP_CTL uart_up_ctl[UART_NUM_IN_CPU] = {0};
#define __this(x)  (&uart_up_ctl[x])

#define UART_DMA_LEN        544 //512 + 32  2的n次倍且大于句柄 protocal_frame 528+6
/* #define UART_NUM            -1 //-1表示uart返回可选的uart0\1\2,可能存在其他CPU需要手动选择 */
#define UART_DEFAULT_BAUD   9600
static u8 uart_dma_buf[UART_DMA_LEN] ALIGNED(32);
static u8 uart_rx_buf[UART_DMA_LEN] ALIGNED(32);

void update_interactive_uart_set_dir(int uart_dev, u8 mode)
{
}

static u8 __uart_num_check(u32 uart_num)
{
    u8 res = 0;
    if (uart_num > UART_NUM_IN_CPU) {
        printf(">>>[test]:uart_num over cur: %d, max: %d\n", uart_num, UART_NUM_IN_CPU);
        res = 1;
    }
    return res;
}

static void update_interactive_uart_irq_func(int uart_dev, enum uart_event event)
{
    if (event & UART_EVENT_TX_DONE) {
        /* printf("uart[%d] tx done", uart_dev); */
    }

    if (event & (UART_EVENT_RX_DATA | UART_EVENT_RX_TIMEOUT)) {
        /* printf("uart[%d] rx data", uart_dev); */
        /* printf(">>>[test]:uart_rx len = %d, event = %d\n", len, event); */
        int rx_len = uart_recv_bytes(uart_dev, uart_rx_buf, UART_DMA_LEN);
        if (rx_len > 0) {
            if (__this(uart_dev)->uart_update_isr_callback) {
                __this(uart_dev)->uart_update_isr_callback(uart_rx_buf, rx_len);
            }
        }
    }

    if (event & UART_EVENT_RX_FIFO_OVF) {
        printf("uart[%d] rx fifo ovf", uart_dev);
    }
}

u32 update_interactive_uart_write(int uart_dev, u8 *data, u32 len, u32 timeout_ms)
{
    /* printf(">>>[test]:data = 0x%x, len = %d, timeout_ms = %d\n", data, len, timeout_ms); */
    u32 ret = 0;
    if (__uart_num_check(uart_dev)) {
        return -1;
    }
    if (__this(uart_dev)->uart_update_init_succ) {
        ret = uart_send_blocking(uart_dev, data, len, timeout_ms);
    }
    return ret;
}

u32 update_interactive_uart_read(int uart_dev, u8 *data, u32 len, u32 timeout_ms)
{
    /* printf(">>>[test]:data = 0x%x, len = %d, timeout_ms = %d\n", data, len, timeout_ms); */
    u32 ret = 0;
    if (__uart_num_check(uart_dev)) {
        return -1;
    }
    if (__this(uart_dev)->uart_update_init_succ) {
        ret = uart_recv_blocking(uart_dev, data, len, timeout_ms);
    }
    return ret;
}

u32 update_interactive_uart_read_no_timeout(int uart_dev, u8 *data, u32 len)
{
    /* printf(">>>[test]:data = 0x%x, len = %d, timeout_ms = %d\n", data, len, timeout_ms); */
    u32 ret = 0;
    if (__uart_num_check(uart_dev)) {
        return -1;
    }
    if (__this(uart_dev)->uart_update_init_succ) {
        ret = uart_recv_bytes(uart_dev, data, len);
    }
    return ret;
}


void update_interactive_uart_set_baud(int uart_dev, u32 baudrate)
{
    printf(">>>[test]:baud = %d\n", baudrate);
    if (__uart_num_check(uart_dev)) {
        return;
    }
    if (__this(uart_dev)->uart_update_init_succ) {
        uart_set_baudrate(uart_dev, baudrate);
        u32 timeout_thresh = 1 * 1000000 * 10 * 5 / baudrate; // 1 / baudrate * 1000000 * 10 * n字节（5-10）设置完波特率之后，修改rx起pend的时间
        printf(">>>[test]: timeout_thresh = %d\n", timeout_thresh);
        uart_set_rx_timeout_thresh(uart_dev, timeout_thresh);
    }
}

void update_interactive_uart_hw_init(int *uart_dev, const char *ut_tx, const char *ut_rx, void (*cb)(void *, u32))
{
    printf(">>>[test]:tx,rx:%s,%s\n", ut_tx, ut_rx);


    struct uart_config uart_up_config = {-1};
    uart_up_config.baud_rate = UART_DEFAULT_BAUD; //默认初始波特率为9600
    uart_up_config.tx_pin = gpio_get_port(ut_tx);
    uart_up_config.rx_pin = gpio_get_port(ut_rx);
    printf(">>>[test]:tx:0x%x, rx:0x%x, buad = %d\n", gpio_get_port(ut_tx), gpio_get_port(ut_rx), uart_up_config.baud_rate);

#ifdef CONFIG_CPU_BR33
    if (IO_PORTP_00 == uart_up_config.tx_pin) {
        if (IO_PORTP_00 == uart_up_config.rx_pin) {
            *uart_dev = 1;
        } else {
            printf(">>>[test]:error io used !!!!!!!!\n");
            return;
        }
    }
#endif

    memset((void *)uart_dma_buf, 0, UART_DMA_LEN);
    struct uart_dma_config uart_up_dma = {
        .rx_timeout_thresh = 3 * 10000000 / UART_DEFAULT_BAUD, //单位:us,公式：3*10000000/baud(ot:3个byte时间)
        .frame_size = UART_DMA_LEN,
        .event_mask = UART_EVENT_TX_DONE | UART_EVENT_RX_DATA | UART_EVENT_RX_FIFO_OVF | UART_EVENT_RX_TIMEOUT,
        /* .tx_wait_mutex = 0, */
        .irq_priority = 3,
        .irq_callback = update_interactive_uart_irq_func,
        .rx_cbuffer = uart_dma_buf,
        .rx_cbuffer_size = UART_DMA_LEN,
    };

    int uart_sel = uart_init(*uart_dev, &uart_up_config);
    printf(">>>[test]:init uart = %d\n", uart_sel);
    if (uart_sel < 0) {
        printf("uart_init error %d", uart_sel);
        return;
    }
    *uart_dev = uart_sel;
    if (__uart_num_check(*uart_dev)) {
        return;
    }
    int r = uart_dma_init(*uart_dev, &uart_up_dma);
    if (r < 0) {
        printf("uart_dma_init error %d", r);
        return;
    }

#if defined(CONFIG_CPU_BR33)
    // 测试盒串口引脚强驱(64mA)，改善波形边沿/抗干扰
    extern void uart_pin_high_drive(u32 io);
    uart_pin_high_drive(uart_up_config.tx_pin);
    uart_pin_high_drive(uart_up_config.rx_pin);
    printf("uart pin drive, tx=0x%x, rx=0x%x\n", uart_up_config.tx_pin, uart_up_config.rx_pin);
#endif

    /* uart_dump(); */
    __this(*uart_dev)->uart_update_init_succ = 1;
    __this(*uart_dev)->uart_update_isr_callback = cb;


#if 0
    u8 *frame = (u8 *)dma_malloc(512);
    int cnt = 0;

    while (1) {
        cnt += 2;
        memset(frame, 0, 512);
        r = uart_recv_blocking(uart_dev, frame, 512, 0);
        printf(">>>[test]:recv r = %d\n", r);
        put_buf(frame, 16);

        memset(frame, cnt & 0xff, 512);
        r = uart_send_blocking(uart_dev, frame, 512, 0);
        printf(">>>[test]:send r = %d\n", r);
        put_buf(frame, 16);
    }
#endif
}



void update_interactive_uart_close_deal(int uart_dev)
{
    if (__uart_num_check(uart_dev)) {
        return;
    }
    /* if (__this(uart_dev)->uart_dma_buf) { */
    /*     dma_free(__this(uart_dev)->uart_dma_buf); */
    /*     __this(uart_dev)->uart_dma_buf = NULL; */
    /* } */
    if (__this(uart_dev)->uart_update_init_succ) {
        uart_deinit(uart_dev);
    }
    __this(uart_dev)->uart_update_init_succ = 0;
}

/* void uart_close(void) */
/* { */
/*     uart_close_deal(); */
/* } */


