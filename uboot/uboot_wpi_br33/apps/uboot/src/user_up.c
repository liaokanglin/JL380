#include "user_up.h"
#include "uart.h"

#ifdef __PASSIVE_UPDATE_EN

#define LOG_TAG_CONST       UPGRADE
#define LOG_TAG             "[user]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

#if defined(CONFIG_CPU_BR33)
#define USER_UPDATE_UART_NUM	2
#else
#define USER_UPDATE_UART_NUM	1
#endif

typedef enum {
    UPDATE_SEND_NONE = 0,
    UPDATE_STEP_START,
    UPDATE_STEP_WRITE,
    UPDATE_STEP_VERIFY,
} UPDATE_STEP;

enum {
    UPDATE_SEND_SUCCESS = 0,
    UPDATE_SEND_FAIL,
    UPDATE_SEND_CONTINUE,
};

struct db_param_ext {
    void *upper_buf;
    u32 ubuf_len;
    u8 task_en;
};

static u32 ext_param_buf_len = 512; // 2 * 升级文件大小4K对齐后 / 4K + 12，用于升级过程解密缓存
static u8 *ext_param_buf = NULL;
/*
 * 串口接收缓冲: 上位机每 256B 连续发送, 本机处理一包最长约 37ms(flash 擦写),
 * 期间可能到下一包, 所以接收侧必须能缓存整整两包(512B).
 * 总内存不变: ring 384 + recv 128 = 512, 配合 frame_size=128 时
 * 中断里 "free >= rx_len" 的判定在环写满那一刻仍成立, 不会误判 ovf.
 */
static u32 uart_buf_len = 384;      // 串口接收环形缓冲
static u8 *uart_buf = NULL;
static u32 recv_data_buf_len = 128; // 每次从环形缓冲取出的数据量(= DMA 帧长)
static u8 *recv_data = NULL;
static u32 recv_data_len = 0;
static volatile u8 is_testbox_uart_active = 0;
static volatile u8 rx_timeout_flag = 0; // 收到 RX_TIMEOUT(短包/包尾)
static volatile u8 rx_data_lost = 0;    // 环形缓冲被 DMA 覆盖过, 接收数据流已错位
static UPDATE_STEP update_step = UPDATE_SEND_NONE;
static u32 update_file_size = 0;

extern int pupdate_set_bootinfo(int type);
extern int pupdate_verify_without_crc(void);
extern int pupdate_init(u8 *pack_buf, u32 max_pkt_len, struct db_param_ext *ex_param);
extern int pupdate_write(u8 *data, u32 len, int (*write_complete_cb)(void *priv));
extern u32 check_nvram_boot_state();
extern void *get_global_buffer(u32 size);

static u32 read_32(u8 *p)
{
    return ((u32)(p[3]) << 24) | ((u32)(p[2]) << 16) | ((u32)(p[1]) << 8) | (p[0]);
}

static u8 uart_update_deal(u8 *buff, u32 len)
{
    /* printf("%s, %x\n", __func__, len);	 */
    /* put_buf(buff, len); */
    recv_data_len = len;
    if (0x55 == buff[0] && 0xAA == buff[1] && 0 == update_file_size) {
        update_file_size = read_32(recv_data + 2);
        /* file_crc = read_32(recv_data + 6); */
        update_step = UPDATE_STEP_START;
    }
    if (0xAA == buff[0] && 0x55 == buff[1] && 0 == update_file_size) {
        update_step = UPDATE_STEP_VERIFY;
    }
    is_testbox_uart_active = 1;
    return 0;
}

static int update_send_msg_to_host(u32 msg)
{
    int ret = 0;
    char *str = NULL;
    switch (msg) {
    case UPDATE_SEND_SUCCESS:
        str = "success\r\n";
        break;
    case UPDATE_SEND_FAIL:
        str = "fail\r\n";
        break;
    case UPDATE_SEND_CONTINUE:
        str = "continue\r\n";
        break;
    }

    if (str) {
        uart_send_bytes(USER_UPDATE_UART_NUM, str, strlen(str));
    }
    return ret;
}

static int upgrade_loop(void)
{
    log_info("%s\n", __func__);
    while (1) {
        wdt_clear();

        /* 空闲时从环形缓冲取数据: 中断里绝不写 recv_data, 避免覆盖主循环正在处理的包 */
        if (!is_testbox_uart_active) {
            s32 avail = uart_get_recv_len(USER_UPDATE_UART_NUM);
            u8 timeout = rx_timeout_flag;

            rx_timeout_flag = 0;
            /* 够一次取出的量就取; 带 RX_TIMEOUT 说明是短包(包尾/命令包), 有数据就取 */
            if (avail > 0 && (avail >= (s32)recv_data_buf_len || timeout)) {
                u32 len = uart_recv_bytes(USER_UPDATE_UART_NUM, recv_data, recv_data_buf_len);
                if (len) {
                    uart_update_deal(recv_data, len);
                }
            }
        }

        if (is_testbox_uart_active) {
            switch (update_step) {
            case UPDATE_STEP_START:
                printf("UPDATE_STEP_START\n");
                rx_data_lost = 0;
                struct db_param_ext ext_ptr = {
                    .upper_buf = ext_param_buf,
                    .ubuf_len = ext_param_buf_len,
                };

                if (pupdate_init(recv_data, recv_data_buf_len, &ext_ptr)) {
                    update_send_msg_to_host(UPDATE_SEND_FAIL);
                } else {
                    update_send_msg_to_host(UPDATE_SEND_SUCCESS);
                    update_step = UPDATE_STEP_WRITE;
                }
                break;
            case UPDATE_STEP_WRITE:
                /* 环形缓冲被 DMA 覆盖过: 接收字节流已经错位, 继续处理只会把错误数据写进 flash */
                if (rx_data_lost) {
                    log_error("rx data lost, abort update\n");
                    update_send_msg_to_host(UPDATE_SEND_FAIL);
                    return -1;
                }

                printf("UPDATE_STEP_WRITE\n");
                if (pupdate_write(recv_data, recv_data_len, NULL)) {
                    update_send_msg_to_host(UPDATE_SEND_FAIL);
                } else {
                    update_send_msg_to_host(UPDATE_SEND_CONTINUE);
                    update_file_size -= recv_data_len;
                }
                recv_data_len = 0;
                break;
            case UPDATE_STEP_VERIFY:
                printf("UPDATE_STEP_VERIFY\n");
                if (pupdate_verify_without_crc()) {
                    update_send_msg_to_host(UPDATE_SEND_FAIL);
                    return -1;
                } else {
                    pupdate_set_bootinfo(0);
                    update_send_msg_to_host(UPDATE_SEND_SUCCESS);
                    return 0;
                }
                break;
            default:
                break;
            }
            is_testbox_uart_active = 0;
        }
    }
    return 0;
}

static void uart_update_isr_hook(uart_dev uart_num, enum uart_event event)
{
    /* 中断里只记状态, 不动 recv_data: 后者归主循环独占, 否则会覆盖正在处理的包 */
    if (event & UART_EVENT_RX_FIFO_OVF) {
        rx_data_lost = 1;   /* 环形缓冲被 DMA 覆盖, 接收数据已丢失 */
    }
    if (event & UART_EVENT_RX_TIMEOUT) {
        rx_timeout_flag = 1;
    }
}

static int uart_update_recv_data_alloc(void)
{
    u8 *tmp_buf = (u8 *)get_global_buffer(ext_param_buf_len + uart_buf_len + recv_data_buf_len);
    if (NULL == tmp_buf) {
        return -1;
    }
    uart_buf = tmp_buf;
    recv_data = uart_buf + uart_buf_len;
    ext_param_buf = recv_data + recv_data_buf_len;
    return 0;
}

u8 user_check_upgrade_handle(u32 jlfs_err)
{
    if ((jlfs_err)
#if USE_UPGRADE_MAGIC
        || (check_nvram_boot_state())
#endif
       ) {
    } else {
        return 0;
    }

    if (uart_update_recv_data_alloc()) {
        log_error("%s alloc fail\n", __func__);
        return -1;
    }
    update_file_size = 0;

#if (defined(CONFIG_CPU_SH59) || defined(CONFIG_CPU_MC03) || defined(CONFIG_CPU_BR31) || defined(CONFIG_CPU_BR33))
    OS_Tick_Timer_Init();
#endif

    log_info("%s[jlfs_err:%d]", __func__, jlfs_err);
    struct uart_config uart_update_config = {
        .baud_rate = 1000000,
        .tx_pin = gpio_get_port("PA01"),
        .rx_pin = gpio_get_port("PA02"),
        .parity = UART_PARITY_DISABLE,
        .tx_wait_mutex = 0,
    };
    int ret = uart_init(USER_UPDATE_UART_NUM, &uart_update_config);
    if (ret < 0) {
        return -1;
    }

    struct uart_dma_config uart_update_dma = {
        .rx_timeout_thresh = 1070,
        /* 帧长 128: 环 384 时, 处理一包期间到达的下一包可以整帧收下而不会被
           中断里 "free >= rx_len" 的判定误判成溢出 */
        .frame_size = recv_data_buf_len,
        /* .frame_size = sizeof(recv_data), */
        .event_mask = UART_EVENT_TX_DONE | UART_EVENT_RX_DATA | UART_EVENT_RX_FIFO_OVF | UART_EVENT_RX_TIMEOUT,
        .irq_callback = uart_update_isr_hook,
        .rx_cbuffer = uart_buf,
        .rx_cbuffer_size = uart_buf_len,
        /* .rx_cbuffer_size = sizeof(uart_buf), */
    };

    ret = uart_dma_init(USER_UPDATE_UART_NUM, &uart_update_dma);
    if (ret != 0) {
        return ret;
    }
    p33_get_reset_pin();
    reset_pin_close();
    p33_get_reset_pin();

    return upgrade_loop();
}

static int user_up_get_file_by_inflash_demo_init(u8 *demo_buff[], u32 demo_buff_len)
{
    *demo_buff = (u8 *)get_global_buffer(ext_param_buf_len + uart_buf_len + recv_data_buf_len + demo_buff_len);
    if (NULL == (*demo_buff)) {
        log_error("%s alloc fail\n", __func__);
        return -1;
    }
    uart_buf = *demo_buff + demo_buff_len;
    recv_data = uart_buf + uart_buf_len;
    ext_param_buf = recv_data + recv_data_buf_len;

    struct db_param_ext ext_ptr = {
        .upper_buf = ext_param_buf,
        .ubuf_len = ext_param_buf_len,
    };

    if (pupdate_init(recv_data, recv_data_buf_len, &ext_ptr)) {
        return -1;
    }
    return 0;
}

static int user_up_get_file_by_inflash_demo_write(u8 *buffer, u32 buffer_len)
{
    if (pupdate_write(buffer, buffer_len, NULL)) {
        return -1;
    }
    return 0;
}

static int user_up_get_file_by_inflash_demo_verify(void)
{
    if (pupdate_verify_without_crc()) {
        log_error("%s, verify fail\n", __func__);
        return -1;
    }
    if (pupdate_set_bootinfo(0)) {
        log_error("%s, bootinfo set fail\n", __func__);
        return -1;
    }
    printf("update succ\n");
    return 0;
}

int user_up_get_file_by_inflash_demo(u32 inflash_start_addr, u32 file_len)
{
    u8 *demo_buff = NULL;
    u32 demo_buff_len = 256;

    if (user_up_get_file_by_inflash_demo_init(&demo_buff, demo_buff_len)) {
        return -1;
    }

    extern int tzflash_read(void *device, void *buffer, u32 len, u32 addr);
    for (u32 offset = 0, data_len = 0; offset < file_len; offset += data_len) {
        data_len = file_len - offset;
        data_len = data_len > demo_buff_len ? demo_buff_len : data_len;
        tzflash_read(NULL, demo_buff, data_len, inflash_start_addr + offset);
        if (user_up_get_file_by_inflash_demo_write(demo_buff, data_len)) {
            log_error("demo_write %x, %x , %x fail\n", inflash_start_addr, offset, data_len);
            return -1;
        }
    }
    if (user_up_get_file_by_inflash_demo_verify()) {
        return -1;
    }
    return 0;
}

#endif

