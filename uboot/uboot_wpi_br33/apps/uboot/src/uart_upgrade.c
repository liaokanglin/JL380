#if __UART_VENDOR_UPGRADE
#include "norflash.h"
#include "gpio.h"
#include "wdt.h"
#include "circular_buf.h"
#include "jiffies.h"
#include "uart.h"
#include "power/p33.h"
#include "delay.h"
#include "gmssl/md5.h"
#include "crc.h"
#include "upgrade.h"

#define LOG_TAG_CONST       UPGRADE
#define LOG_TAG             "[upgrade]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"
#define     UART_DEV_NUM    1


struct uart_playload {
    u16 crc;
    u16 len;
    u8 cmd;
    u8 data[0];
} __attribute__((packed)) ;

struct ack_cmd {
    u16 crc;
    u16 seq;
    u32 state;
};

static u32 uart_rx_dma_fifo[1024 / 4];
static struct uart_playload playload;
static u8 data_recv;
struct ack_cmd ack_cmd;
static void uart_rsp(u32 state)
{
    if (state) {
        ack_cmd.state = state;
    } else {
        ack_cmd.state = upgrade_get_status();
    }
    ack_cmd.seq ++;
    ack_cmd.crc = chip_crc16(&ack_cmd.seq, sizeof(ack_cmd) - 2);

    uart_send_bytes(UART_DEV_NUM, &ack_cmd, sizeof(ack_cmd));
}
static void uart_rx_data_handle()
{

    int fifo_size = upgrade_get_fifo_size();
    int len = uart_get_recv_len(UART_DEV_NUM);
    if (fifo_size > 0 && len > 5) {

        uart_recv_bytes(UART_DEV_NUM, &playload, 5);

        len = MIN(fifo_size, playload.len);

        void *p = upgrade_alloc_buff();

        len  = uart_recv_bytes(UART_DEV_NUM, p, len);

        u16 crc = chip_crc16(p, len);
        if (len != playload.len || crc != playload.crc) {
            upgrade_state_reset();
            log_error("crc %x %x %d %d\n", crc, playload.crc, len, playload.len);
            uart_rsp(UPGRADE_STATUS_XFER_ERROR);
        } else {
            if (playload.cmd == 1) {
                upgrade_state_reset();
                uart_dma_rx_reset(UART_DEV_NUM);
            } else if (playload.cmd == 2) {
            } else if (playload.cmd == 3) {
                upgrade_update_buff(len);
            } else if (playload.cmd == 4) {
                upgrade_verify_all();
            } else if (playload.cmd == 5) {
                chip_reset();
            }
            uart_rsp(0);
        }
    }
}
static void uart_irq_func(int uart_num, enum uart_event event)
{
    if (event & UART_EVENT_TX_DONE) {
        log_info("uart[%d] tx done", uart_num);
    }

    if (event & UART_EVENT_RX_TIMEOUT) {
        /* printf("uart[%d] rx timerout data", uart_num); */
        data_recv = 1;
    }

    if (event & UART_EVENT_RX_FIFO_OVF) {
        log_error("uart[%d] rx fifo ovf", uart_num);
        uart_dma_rx_reset(UART_DEV_NUM);
        upgrade_state_reset();
        uart_rsp(UPGRADE_STATUS_FIFO_OVERFLOW);
    }
}

void uart_up_init()
{
    const u32 baud = 1000000;
    const struct uart_config uart_config = {
        .baud_rate = baud,
        .tx_pin = IO_PORTB_03,
        .rx_pin = IO_PORTB_01,
        .tx_wait_mutex = 0,//1:不支持中断调用,互斥,0:支持中断,不互斥
    };

    uart_init(UART_DEV_NUM, &uart_config);

    const struct uart_dma_config dma = {
        .rx_timeout_thresh = 3 * 10000000 / baud, //单位:us,公式：3*10000000/baud(ot:3个byte时间)
        .event_mask = UART_EVENT_RX_FIFO_OVF | UART_EVENT_RX_TIMEOUT,
        .irq_priority = 3,
        .irq_callback = uart_irq_func,
        .rx_cbuffer = uart_rx_dma_fifo,
        .rx_cbuffer_size = sizeof(uart_rx_dma_fifo),
        .frame_size = sizeof(uart_rx_dma_fifo),
    };
    uart_dma_init(UART_DEV_NUM, &dma);
}

void user_check_upgrade(u32 err)
{
    /* gpio_set_mode(IO_PORTB_01, PORT_INPUT_PULLUP_10K); */
    /* u32 v = gpio_read(IO_PORTB_01);                    */
    /* if ((err == 0) && (v == 1)) {                      */
    /*     return;                                        */
    /* }                                                  */
    void sdk_entry_uboot_upgrade();
    u32 r = check_nvram_boot_state();
    if ((err == 0) && (r == 0)) {
        /* sdk_entry_uboot_upgrade(); */
        return;
    }
    log_info("upgrade....\n");

    uart_up_init();
    /* uart_dump(); */
    OS_Tick_Timer_Init();

    void *buffer = upgrade_init();

    u32 prev_stamp = jiffies_msec();
    ack_cmd.seq = 1;

    while (1) {
        __asm_idle();

        u32 cur_stamp = jiffies_msec();

        //30s没收到升级数据，就重启
        //避免误操作进入升级后无法退出
        if ((cur_stamp > prev_stamp) && (cur_stamp - prev_stamp > 30 * 1000)) {
            chip_reset();
        }

        wdt_clear();

        //收到数据重置计时
        if (data_recv == 1) {
            uart_rx_data_handle();
            prev_stamp = jiffies_msec();
        }
        data_recv = 0;


        u32 state_code = upgrade_process(4096);

        if (state_code == UPGRADE_STATUS_IDLE) {
            continue;
        }


        if (state_code > UPGRADE_STATUS_VERIFIED_SUCCESS) {
            //error handler
            upgrade_state_reset();
            uart_dma_rx_reset(UART_DEV_NUM);
        }

    }
}
#endif
