#ifdef SUPPORT_MS_EXTENSIONS_APP
#pragma bss_seg(".mutual_uart_api.data.bss")
#pragma data_seg(".mutual_uart_api.data")
#pragma const_seg(".mutual_uart_api.text.const")
#pragma code_seg(".mutual_uart_api.text")
#endif
#include "power/p33.h"
#include "irq.h"
#include "gpio.h"
#include "clock.h"
#include "wdt.h"
#include "uart.h"
#include "update_main.h"
#include "uart_update_driver.h"

#include "lite_mutual_loader/mutual_uart_update.h"
#include "lite_mutual_loader/mutual_jlfs.h"

/* #define LOG_TAG_CONST       UT_UPDATE_DRIVER */
/* #define LOG_TAG             "[UT_UPDATE_DRIVER]" */
/* #define LOG_ERROR_ENABLE */
/* #define LOG_DEBUG_ENABLE */
/* #define LOG_INFO_ENABLE */
/* #<{(| #define LOG_DUMP_ENABLE |)}># */
/* #define LOG_CLI_ENABLE */
/* #include "debug.h" */

#define UPDATE_UART  JL_UART1

#define UPDATE_DEFALT_BAUD  9600
#define UPDATE_RESET_BAUD  100000

#define UART_READ_LEN        544 //512+32
#define UART_TIMEOUT_MS      100

static u8 ut_device_buf[UART_READ_LEN] ALIGNED(32);
//////////////////////package body ///////////////////
//封装接口，便于替换多种协议

#ifdef CONFIG_CPU_BR33
static int uart_update_dev = 2; //BR33 的uart1被定义为了PMC_UART1
#else
static int uart_update_dev = 1; //BR31 只有串口1是有DMA功能
#endif
static void update_interactive_uart_package_init(const char *ut_tx, const char *ut_rx, void (*cb)(void *, u32))
{
    update_interactive_uart_hw_init(&uart_update_dev, ut_tx, ut_rx, (void *)cb);
}

static void update_interactive_uart_package_set_baud(u32 baudrate)
{
    jlfs_printf(">>>[test]:set baudrate = %d\n", baudrate);
    update_interactive_uart_set_baud(uart_update_dev, baudrate);
}

static u32 update_interactive_uart_package_read_no_timeout(u8 *data, u32 len)
{
    u32 rlen = update_interactive_uart_read_no_timeout(uart_update_dev, data, len);
    return rlen;
}

static u32 update_interactive_uart_package_write(u8 *data, u32 len, u32 timeout_ms)
{
    u32 wlen = update_interactive_uart_write(uart_update_dev, data, len, timeout_ms);
    return wlen;
}

static void update_interactive_uart_package_close(void)
{
    update_interactive_uart_close_deal(uart_update_dev);
}
///////////////////////////////// ///////////////////

//////////////////////////////////////////////////
static u32 mutual_offset = 0;
static u8 packet_flag = 0;
#define RETRY_TIME          4//重试n次
//命令
#define CMD_UPDATE_START    0x01
#define CMD_UPDATE_READ     0x02
#define CMD_UPDATE_END      0x03
#define CMD_BOX_UPDATE      0x20
static u32 uart_recv_timeout = 0;
static volatile u16 rx_cnt;  //收数据计数
#define SYNC_SIZE           6
#define HEADER_SIZE         4   //协议数据
#define DATA_MARK0          0x55
#define DATA_MARK1          0xAA
#define SYNC_MARK0          0xAA
#define SYNC_MARK1          0x55

#define MAX_RX_DATA         512
static protocal_frame_t protocal_frame __attribute__((aligned(4)));
extern u16 chip_crc16(void *ptr, u32 len);

static void uart_data_decode(u8 *data_buf, u32 data_len)
{
    u16 crc, crc0, i, ch;

    u8 *buf = NULL;
    u32 len = 0;
    u8 malloc_flag = 0;
    if (data_buf == NULL || data_len == 0) {
        buf = ut_device_buf;
        len = update_interactive_uart_package_read_no_timeout(buf, UART_READ_LEN);
        if (len == (u32) -1) {
            return;
        }
        malloc_flag = 1;
    } else {
        buf = data_buf;
        len = data_len;
    }

    /* printf("decode_len:%d\n", len); */
    /* put_buf(buf, len); */
    for (i = 0; i < len; i++) {
        ch = buf[i];
__recheck:
        if (rx_cnt == 0) {
            if (ch == SYNC_MARK0) {
                protocal_frame.raw_data[rx_cnt++] = ch;
            }
        } else if (rx_cnt == 1) {
            protocal_frame.raw_data[rx_cnt++] = ch;
            if (ch != SYNC_MARK1) {
                rx_cnt = 0;
                goto __recheck;
            }
        } else if (rx_cnt < 4) {
            protocal_frame.raw_data[rx_cnt++] = ch;
        } else {
            protocal_frame.raw_data[rx_cnt++] = ch;
            if (rx_cnt == (protocal_frame.data.length + SYNC_SIZE)) {
                rx_cnt = 0;
                crc = chip_crc16(protocal_frame.raw_data, protocal_frame.data.length + SYNC_SIZE - 2);
                memcpy(&crc0, &protocal_frame.raw_data[protocal_frame.data.length + SYNC_SIZE - 2], 2);
                if (crc0 == crc) {
                    /* jlfs_printf(">>>[test]:crc succ\n"); */
                    packet_flag = 1;
                }
            }
        }
    }
}

static u8 loader_crc8(u8 *ptr, u8 len)
{
    u8 i, crc;
    crc = 0;
    while (len--) {
        crc ^= *ptr++;
        for (i = 0; i < 8; i++) {
            if (crc & 0x01) {
                crc = (crc >> 1) ^ 0x8c;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc;
}

static void uart_default_protocal_decode_packet(u8 *data_buf, u32 data_len)
{
    u8 crc;
    u16 i;

    u8 *buf = NULL;
    u32 length = 0;
    u8 malloc_flag = 0;
    if (data_buf == NULL || data_len == 0) {
        buf = ut_device_buf;
        length = update_interactive_uart_package_read_no_timeout(buf, UART_READ_LEN);
        if (length == (u32) -1) {
            return;
        }
        malloc_flag = 1;
    } else {
        buf = data_buf;
        length = data_len;
    }

    /* printf("decode_len:%d\n", length); */
    /* put_buf(buf, length); */
    for (i = 0; i < length; i++) {
__d_recheck:
        //put_u8hex(buf[i]);
        /* printf(">>>[test]:rx_cbt = %d, i = %d\n", rx_cnt, i); */
        if (rx_cnt == 0) {
            if (buf[i] == DATA_MARK0) {
                protocal_frame.raw_data[rx_cnt++] = buf[i];
            }
        } else if (rx_cnt == 1) {
            protocal_frame.raw_data[rx_cnt++] = buf[i];
            if (buf[i] != DATA_MARK1) {
                rx_cnt = 0;
                goto __d_recheck;
            }
        } else {
            protocal_frame.raw_data[rx_cnt++] = buf[i];
            if (rx_cnt == (protocal_frame.d_prot_data.length + HEADER_SIZE)) {
                crc = loader_crc8(protocal_frame.raw_data, protocal_frame.d_prot_data.length + HEADER_SIZE - 1);
                rx_cnt = 0;
                /* printf(">>>[test]:--- 0x%x : 0x%x\n", buf[i] , crc); */
                if (buf[i] == crc) {
                    packet_flag = 1;
                }
            }
        }
    }
}


enum UART_PROTOCAL {
    PROTOCAL_DEFAULT = 0,  // 测试盒和SDK通信的协议
    PROTOCAL_LOADER = 1,   // 测试盒和loader通信的协议
};
static u32 uart_protocal = PROTOCAL_LOADER;
static void uart_data_decode_callback(void *buf, u32 len)
{
    if (uart_protocal == PROTOCAL_DEFAULT) {
        uart_default_protocal_decode_packet(buf, len);
    } else {
        uart_data_decode(buf, len);
    }
}

static const u8 ack_cmd[6] = {0x55, 0xaa, 0x02, 0x20, 0xAA, 0xAA};
static void uart_update_send_ack(void)
{
    u32 tx_buf[2];
    u32 wlen;

    memcpy(tx_buf, ack_cmd, sizeof(ack_cmd));
    /* ut_device_tx_data((u8 *)tx_buf, sizeof(ack_cmd)); */
    wlen = update_interactive_uart_package_write((u8 *)tx_buf, sizeof(ack_cmd), UART_TIMEOUT_MS);
    if (wlen != sizeof(ack_cmd)) {
        printf(">>>[test]:send ack error, wlen = %d\n", wlen);
    }
}



static volatile u32 uart_to_cnt = 0;
static void uart_set_time_out(u32 cnt)//n_10ms
{
    uart_to_cnt = cnt;
}
static void uart_time_out_cnt()
{
    if (uart_to_cnt) {
        uart_to_cnt--;
    }
}

void sys_timer_cbfunc(void)
{
    uart_time_out_cnt();
}

static bool uart_read(u32 timeout)
{
    uart_set_time_out(timeout / 2); //2ms 跑一次cnt--
    while (!packet_flag) { //等待拿到数, 死等
        wdt_clear();
        if (!uart_to_cnt) {
            return FALSE;
        }
        asm volatile("nop");
    }
    packet_flag = 0;

    return TRUE;
}

static bool uart_send_and_recv_packet(u8 *buf, u16 length, u32 timeout)
{
    bool ret;
    u16 crc;
    u32 wlen;
    u8 *buffer;

    buffer = (u8 *)&protocal_frame;
    protocal_frame.data.mark0 = SYNC_MARK0;
    protocal_frame.data.mark1 = SYNC_MARK1;
    protocal_frame.data.length = length;
    memcpy((char *)&buffer[4], buf, length);
    crc = chip_crc16(buffer, length + SYNC_SIZE - 2);
    memcpy(buffer + 4 + length, &crc, 2);

    /* printf("loader send:\n"); */
    /* put_buf(&protocal_frame, length + SYNC_SIZE);; */
    /* ut_device_tx_data((u8 *)&protocal_frame, length + SYNC_SIZE); */
    wlen = update_interactive_uart_package_write((u8 *)&protocal_frame, length + SYNC_SIZE, UART_TIMEOUT_MS);
    if (wlen != (u32)(length + SYNC_SIZE)) {
        printf(">>>[test]:uart send error, wlen = %d\n", wlen);
        return FALSE;
    }
    rx_cnt = 0;

    ret = uart_read(timeout);

    return ret;
}


static int uart_dev_receive_data(void *buf, u32 relen, u32 addr)
{
    u8 i;
    struct file_info file_cmd;
    for (i = 0; i < RETRY_TIME; i++) {
        if (i > 0) {
            putchar('r');
        }
        file_cmd.cmd = CMD_UPDATE_READ;
        file_cmd.addr = addr;
        file_cmd.len = relen;
        if (uart_send_and_recv_packet((u8 *)&file_cmd, sizeof(file_cmd), uart_recv_timeout) == FALSE) {
            continue;
        }
        memcpy(&file_cmd, protocal_frame.data.data, sizeof(file_cmd));
        if ((file_cmd.cmd != CMD_UPDATE_READ) || (file_cmd.addr != addr) || (file_cmd.len != relen)) {
            continue;
        }
        memcpy(buf, &protocal_frame.data.data[sizeof(file_cmd)], protocal_frame.data.length - sizeof(file_cmd));
        return (protocal_frame.data.length - sizeof(file_cmd));
    }
    putchar('R');
    return -1;
}

u32 mutual_f_open(void *fp, char *path, u8 mode)
{
    return 0;
}

u32 mutual_f_seek(void *fp, u32 offsize)
{
    mutual_offset = offsize;
    return 0;
}

u32 mutual_f_read(void *fp, void *buff, u32 btr)
{
    if (btr <= MAX_RX_DATA) {
        u32 len = uart_dev_receive_data(buff, btr, mutual_offset);
        if (len == -1) {
            return -1;
        }
        mutual_offset += len;
    } else {
        u32 rx_len = MAX_RX_DATA;
        for (int i = 0; i < btr;) {
            if ((i + rx_len) > btr) {
                rx_len = btr - i;
            }
            u32 len = uart_dev_receive_data((u8 *)buff + i, rx_len, mutual_offset);
            if (len == -1) {
                return -1;
            }
            i += rx_len;
            mutual_offset += rx_len;
        }
    }
    return btr;
}

#define SDK_JUMP_FLAG                  "SDKJUMP"
#define OTA_JUMP_FLAG                  "OTAJUMP"
static u8 uart_update_judge_startup_mode(void)
{
    if (strcmp((u8 *)UART_UPDATE_FLAG_ADDR, SDK_JUMP_FLAG) == 0) {
        memcpy((u8 *)UART_UPDATE_FLAG_ADDR, OTA_JUMP_FLAG, sizeof(OTA_JUMP_FLAG));
        return 0;  // 由SDK跳转
    } else {
        memset((u8 *)UART_UPDATE_FLAG_ADDR, 0, 4);
    }

    return 1;  // 复位或者断电重启
}

static bool uart_update_wait_testbox_update_cmd(void)
{
    u8 retry_cnt = 200;
    rx_cnt = 0;
    while (retry_cnt) {
        if (TRUE == uart_read(uart_recv_timeout)) {
            if (protocal_frame.d_prot_data.data[0] == CMD_BOX_UPDATE) {
                uart_update_send_ack();
                putchar('A');
                return TRUE;
            }
        }
        putchar('B');
        retry_cnt--;
    }
    return FALSE;
}

static u8 defalt_baud_by_ini_get(u32 *defalt_baud)
{
    u8 *jlfs_get_isd_cfg_ptr(void);
    u8 dec_isd_cfg_ini(const char *cfg, void *value, u8 * ptr);
    u8 *ptr = jlfs_get_isd_cfg_ptr();
    char usbd[8] = {0};
    u8 usbd_len = 0;

    if (ptr == NULL) {
        return 0;
    }
    usbd_len = dec_isd_cfg_ini("USBD", usbd, ptr);
    if (defalt_baud && usbd_len > 0) {
        memcpy(defalt_baud, usbd, 4);
        return usbd_len;
    }
    return 0;
}


extern void chip_reset();
extern void set_first_step_uart_result(u16 type, u16 result);
void uart_update_init(const char *ut_tx, const char *ut_rx, u32 baud)
{

    u32 defalt_baud_by_ini = UPDATE_DEFALT_BAUD;
    if (0 == defalt_baud_by_ini_get(&defalt_baud_by_ini)) {
        defalt_baud_by_ini = UPDATE_DEFALT_BAUD;
    }

    if (uart_update_judge_startup_mode()) {
        baud = defalt_baud_by_ini;
    }

    update_interactive_uart_package_init(ut_tx, ut_rx, uart_data_decode_callback);
    update_interactive_uart_package_set_baud(baud);

    /* uart_recv_timeout  = 200 + (600 * 1000) / (baud / 10);     //200ms预留时间 + 理论接收UART_DMA_LEN需要的时间 */
    // 当前timeout计时器为tick，每个tick为10ms，200ms设置为20即可
    uart_recv_timeout  = 20;     //200ms预留时间 + 理论接收UART_DMA_LEN需要的时间

    if (baud == defalt_baud_by_ini) {
        uart_protocal = PROTOCAL_DEFAULT;
        if (uart_update_wait_testbox_update_cmd() == FALSE) {
            jlfs_printf("wait testbox update cmd timeout, reset system!\n");
            set_first_step_uart_result(UART_UPDATA, UPDATA_DEV_ERR);
            chip_reset();
        }
        uart_protocal = PROTOCAL_LOADER;
        update_interactive_uart_package_set_baud(UPDATE_RESET_BAUD);
        // 等待测试盒准备好
        mdelay(20);
    }

}

void uart_close()
{
    return update_interactive_uart_package_close();
}
