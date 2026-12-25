#ifdef SUPPORT_MS_EXTENSIONS_APP
#pragma bss_seg(".uart_protocol_analyze.data.bss")
#pragma data_seg(".uart_protocol_analyze.data")
#pragma const_seg(".uart_protocol_analyze.text.const")
#pragma code_seg(".uart_protocol_analyze.text")
#endif
#include "gpio.h"
#include "wdt.h"
#include "power/p33.h"
#include "crc.h"
#include "irq.h"
#include "uart.h"
#include "delay.h"
#include "sys_timer.h"
#include "lib_include.h"
#include "uart_protocol_analyze.h"

#include "update_main.h"

#define LOG_TAG_CONST       UT_ANALYZE
#define LOG_TAG             "[UT_ANALYZE]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
/* #define LOG_DUMP_ENABLE */
#define LOG_CLI_ENABLE
#include "debug.h"

#if !UART_UPDATE_ONLY_TEST_MODE



#define UART_BAUDRATE       (100000) //460800//400000//460800
#define DEFLT_UART_BAUDRATE (9600)   // 测试盒默认波特率
#define RETRY_TIME          4//重试n次

//命令
#define CMD_UPDATE_START    0x01
#define CMD_UPDATE_READ     0x02
#define CMD_UPDATE_END      0x03
#define CMD_SEND_UPDATE_LEN 0x04
#define CMD_KEEP_ALIVE      0x05

#define CMD_UART_UPDATE_READY  0x06
#define CMD_UART_GET_MACHINE_NUM      0x08 //设备号交互

#define CMD_BOX_UPDATE      0x20//测试盒升级
//test_item_bitmap(u32)
//

#define PROTOCAL_SIZE       528
#define HEADER_SIZE         4   //协议数据
#define SYNC_SIZE           6
#define DATA_MARK0          0x55
#define DATA_MARK1          0xAA
#define SYNC_MARK0          0xAA
#define SYNC_MARK1          0x55

#define READ_LIT_U16(a)   (*((u8*)(a))  + (*((u8*)(a)+1)<<8))
#define READ_LIT_U32(a)   (*((u8*)(a))  + (*((u8*)(a)+1)<<8) + (*((u8*)(a)+2)<<16) + (*((u8*)(a)+3)<<24))

#define WRITE_LIT_U16(a,src)   {*((u8*)(a)+1) = (u8)(src>>8); *((u8*)(a)+0) = (u8)(src&0xff); }
#define WRITE_LIT_U32(a,src)   {*((u8*)(a)+3) = (u8)((src)>>24);  *((u8*)(a)+2) = (u8)(((src)>>16)&0xff);*((u8*)(a)+1) = (u8)(((src)>>8)&0xff);*((u8*)(a)+0) = (u8)((src)&0xff);}

#define TESTBOX_UART_UPDATE_FLAG           0xAB539610

typedef union {
    u8 raw_data[PROTOCAL_SIZE + SYNC_SIZE];
    struct {
        u8 mark0;
        u8 mark1;
        u16 length;
        u8 data[PROTOCAL_SIZE + 2]; //最后CRC16
    } data;
    struct {
        u8 mark0;
        u8 mark1;
        u8 length;
        u8 data[PROTOCAL_SIZE + 2 + 1]; //最后CRC8
    } d_prot_data;  // default_protocal_data
} protocal_frame_t;

struct file_info {
    u8 cmd;
    u32 addr;
    u32 len;
} __attribute__((packed));


typedef struct _dac_test_info_t {
    u32 chip_id;
    u32 err_bitmap;
    u8 reserved[4];
} dac_test_info_t;


typedef struct _UPDATA_UART {
    u32  control_io_tx;      //<IO口对接
    u32  control_io_rx;      //<IO口对接
    u32  control_baud;        //<波特率
    u32  control_timeout;  //<超时，单位10ms
} UPDATA_UART; /*共12个bytes*/

enum UART_PROTOCAL {
    PROTOCAL_DEFAULT = 0,  // 测试盒和SDK通信的协议
    PROTOCAL_LOADER = 1,   // 测试盒和loader通信的协议
};


typedef struct testbox_uart_update_info {
    u32 baud;
    u32 uart_update_flag;
    u8  io_port[6];
} TESTBOX_UP_UART;

static UPDATA_UART uart_param;
static struct testbox_uart_update_info testbox_uart_update_parm;

static protocal_frame_t protocal_frame __attribute__((aligned(4)));
static volatile u16 rx_cnt;  //收数据计数
static volatile u8 packet_flag;//收到一包数据标记
static volatile u32 uart_gpio = -1;
static volatile u32 uart_ot_cnt;
static volatile u32 baudrate;
static u32 uart_recv_timeout = 0;
static u8 uart_update_keep_live = 0;
static u32 uart_protocal = PROTOCAL_LOADER;
#ifdef CONFIG_CPU_BR33
static int uart_update_dev = 2; //BR33 的uart1被定义为了PMC_UART1
#else
static int uart_update_dev = 1; //BR31 只有串口1是有DMA功能
#endif

extern UPDATE_ARGS update_args;

static volatile u32 uart_to_cnt = 0;
void uart_set_time_out(u32 cnt)//n_10ms
{
    uart_to_cnt = cnt;
}
void uart_time_out_cnt(void *priv)
{
    if (uart_to_cnt) {
        uart_to_cnt--;
    }
}

u32 uart_time_out(void)
{
    return uart_to_cnt;
}

static u8 loader_crc8(u8 *ptr, u8 len);

extern int uart_update_get_update_mode(void);
extern void update_interactive_uart_hw_init(int *uart_dev, const char *ut_tx, const char *ut_rx, void (*cb)(void *, u32));
extern void update_interactive_uart_set_baud(int uart_dev, u32 baudrate);
const char *gpio_get_name(u32 gpio);
extern s32 uart_set_baudrate(uart_dev uart_num, u32 baud_rate);
extern void update_interactive_uart_close_deal(int uart_dev);
extern u32 update_interactive_uart_write(int uart_dev, u8 *data, u32 len, u32 timeout_ms);

extern void uart_set_time_out(u32 cnt);
extern u32 uart_time_out(void);

u32 maskrom_uart_baud_get(void)
{
    return 10 * 10000;
}

void uart_param_save(void *buf, u8 poweron)
{
    if (buf) {
        memcpy(&uart_param, buf, sizeof(UPDATA_UART));
    }
    log_info("uart_param: tx:%d  rx:%d baud:%d\n", uart_param.control_io_tx, uart_param.control_io_rx, uart_param.control_baud);
    if (poweron) {
#if (0 == UART_UPDATA_USER_MODULE_CONTROL)
        uart_param.control_baud = 9600;     //重新上电讲波特率初始化为9600
#endif
    }
}

void uart_get_testbox_update_info(void *flash_parm_priv)
{
    memcpy((u8 *)&testbox_uart_update_parm, (u8 *)flash_parm_priv, sizeof(struct testbox_uart_update_info));
}

int uart_update_start_mode(int mode)
{
    if (testbox_uart_update_parm.uart_update_flag == TESTBOX_UART_UPDATE_FLAG) {
        if (mode == 0) { // 0 = UPDATE_JUMP
            // 新流程跳转
            return NEW_UPDATE_SDK_JUMP_MODE;
        } else if (mode == 1) { // 1 = UPDATE_POWERON
            // 新流程复位
            return NEW_UPDATE_RESET_POWERON_MODE;
        }
    }

    // 旧流程
    return NORMAL_UPDATE_MODE;
}

static void uart_tx_end(void)
{
    packet_flag = 1;
}

static void uart_data_decode(u8 *buf, u16 len)
{
    u16 crc, crc0, i, ch;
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
                    packet_flag = 1;
                }
            }
        }
    }
}

static void uart_default_protocal_decode_packet(u8 *buf, u16 length)
{
    u8 crc;
    u16 i;
    for (i = 0; i < length; i++) {
__d_recheck:
        //put_u8hex(buf[i]);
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
                if (buf[i] == crc) {
                    packet_flag = 1;
                }
            }
        }
    }
}

static void uart_data_decode_callback(u8 *buf, u16 len)
{
    if (uart_protocal == PROTOCAL_DEFAULT) {
        uart_default_protocal_decode_packet(buf, len);
    } else {
        uart_data_decode(buf, len);
    }
}
static void uart_data_irq_callback(void *buf, u32 len)
{
    uart_data_decode_callback(buf, len);
}

static void uart_close_deal(void)
{
    update_interactive_uart_close_deal(uart_update_dev);
}

static void uart_write(u8 *data, u32 len)
{
    /* printf("send_len:%d\n", len); */
    /* put_buf(data, len); */
    ASSERT(((u32)data) % 4 == 0); //4byte对齐
    packet_flag = 0;

    /* mdelay(1); */

    update_interactive_uart_write(uart_update_dev, data, len, -1);
}

static bool uart_read(u32 timeout)
{
    uart_set_time_out(timeout / 10);
    while (!packet_flag) {
        if (update_args.jlfs_err == UPDATA_JLFS_OK) {
            wdt_clear();
        }
        if (!uart_time_out()) {
            printf("uart read time out\n");
            return FALSE;
        }
        asm volatile("nop");
    }
    return TRUE;
}

static bool uart_send_and_recv_packet(u8 *buf, u16 length, u32 timeout)
{
    bool ret;
    u16 crc;
    u8 *buffer;

    //rw_protect = 1;
    //rw_protect_to = 0;

    buffer = (u8 *)&protocal_frame;
    protocal_frame.data.mark0 = SYNC_MARK0;
    protocal_frame.data.mark1 = SYNC_MARK1;
    protocal_frame.data.length = length;
    memcpy((char *)&buffer[4], buf, length);
    crc = chip_crc16(buffer, length + SYNC_SIZE - 2);
    memcpy(buffer + 4 + length, &crc, 2);
    rx_cnt = 0;
    /* printf("loader send:\n"); */
    /* put_buf(&protocal_frame, length + SYNC_SIZE);; */
    uart_write((u8 *)&protocal_frame, length + SYNC_SIZE);
    rx_cnt = 0;
    ret = uart_read(timeout);

    //rw_protect = 0;

    return ret;
}

u32 uart_dev_receive_data(void *buf, u32 relen, u32 addr)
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

u32 uart_update_send_local_data(void *buf, u32 len)
{
    u8 i;
    for (i = 0; i < RETRY_TIME; i++) {
        if (i > 0) {
            putchar('r');
        }

        if (uart_send_and_recv_packet(buf, len, uart_recv_timeout) == FALSE) {
            continue;
        }

        if (((u8 *)buf)[0] == protocal_frame.data.data[0]) {
            return TRUE;
        }
    }

    return FALSE;
}

u8 uart_update_get_keep_live_flag(void)
{
    return uart_update_keep_live;
}

extern void efuse_update_set_efuse_ch(u8 ch);
void uart_update_recv(u8 cmd, u8 *buf, u32 len)
{
    switch (cmd) {
    case CMD_UPDATE_START:
        memcpy((void *)&baudrate, buf, 4);
        if (len >= 6) {
            uart_update_keep_live = buf[5];
        }
#if (defined(UPDATE_EFUSE) && (UPDATE_EFUSE == 1))
        if (len >= 5) {
            efuse_update_set_efuse_ch(buf[4]);
        }
#endif
        break;

    case CMD_UPDATE_END:
        break;

    case CMD_SEND_UPDATE_LEN:
        break;

    default:
        break;
    }
}

bool uart_update_cmd(u8 cmd, u8 *buf, u32 len)
{
    u8 *pbuf, i;
    for (i = 0; i < RETRY_TIME; i++) {
        pbuf = protocal_frame.data.data;
        pbuf[0] = cmd;
        memcpy(pbuf + 1, buf, len);
        if (uart_send_and_recv_packet(pbuf, len + 1, uart_recv_timeout) == FALSE) {
            continue;
        }
        if (cmd == protocal_frame.data.data[0]) {
            uart_update_recv(cmd, &protocal_frame.data.data[1], protocal_frame.data.length - 1);
            return TRUE;
        }
    }
    putchar('F');
    return FALSE;
}

void uart_update_set_gpio(u8 *gpio)
{
    uart_gpio = gpio_get_port((const char *)gpio);
    log_info("uart update io = %s, %d\n", gpio, uart_gpio);
}

bool uart_update_start(u8 *buf, u32 len)
{
    return uart_update_cmd(CMD_UPDATE_START, buf, len);
}


bool uart_update_stop(u8 *buf, u32 len)
{
    return uart_update_cmd(CMD_UPDATE_END, buf, len);
}

bool uart_keep_alive(u8 *buf, u32 len)
{
    return uart_update_cmd(CMD_KEEP_ALIVE, buf, len);
}

int uart_send_update_len(u32 update_len)
{
    u8 cmd[4];
    WRITE_LIT_U32(&cmd[0], update_len);
    printf("notify_send len:%d\n", update_len);
    ex_api_set_total_len(update_len);
    return (int)uart_update_cmd(CMD_SEND_UPDATE_LEN, cmd, 4);
}










/* if ((page[0] & page0_mask) && (page[1] & page1_mask)) {     //efuse test no err */
/*     log_info("efuse ok!\n"); */
/* }else{ */
/*     log_info("efuse err!\n"); */
/* } */




static void uart_update_set_protocal(u8 protocal)
{
    uart_protocal = protocal;
}

static const u8 ack_cmd[6] = {0x55, 0xaa, 0x02, 0x20, 0xAA, 0xAA};
static void uart_update_send_ack(void)
{
    u32 tx_buf[2];
    memcpy(tx_buf, ack_cmd, sizeof(ack_cmd));
    uart_write((u8 *)tx_buf, sizeof(ack_cmd));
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

static int uart_retry_cnt_get(UPDATA_PARM *p)
{
    int cnt = 0;
    u8 *retry = update_param_ext_get(p, EXT_RESET_TIME_WITHOUT_CONN);
    if (retry) {
        memcpy(&cnt, retry, 4);
        printf("retry_cnt = %d\n", cnt);
    }
    return cnt;
}

extern u32 get_flash_id(void);
void uart_update_init(void *buf, u32 len)
{
    /* u32 uart_timeout; */
    int mode = ((int *)buf)[0];
    (void)mode; // 避免cppcheck报错
    int update_mode = 0;
    (void)update_mode; // 避免cppcheck报错

#if UART_UPDATA_USER_MODULE_CONTROL
    if (uart_param.control_baud && (uart_param.control_io_rx >= IO_PORTA_00 && uart_param.control_io_rx < IO_PORT_MAX)) {
        if (mode) {
            baudrate = DEFLT_UART_BAUDRATE;
        } else {
            baudrate = uart_param.control_baud;
        }
        if (uart_param.control_io_rx == uart_param.control_io_tx) {
            uart_gpio = uart_param.control_io_tx;
        }
        printf(">>>uart_gpio tx:%d rx:%d  baud:%d\n", uart_param.control_io_tx, uart_param.control_io_rx,  baudrate);
    } else
#endif
    {
        u32 maskrom_uart_baud = maskrom_uart_baud_get();
        if (maskrom_uart_baud < UART_BAUDRATE && (maskrom_uart_baud != 0)) {
            baudrate = maskrom_uart_baud;
        } else {
            baudrate = UART_BAUDRATE;
        }

#if UART_UPDATA_MODULE_CONTROL
        // 新串口升级流程重新更改波特率
        update_mode = uart_update_start_mode(mode);
        if ((update_mode == NEW_UPDATE_SDK_JUMP_MODE) && testbox_uart_update_parm.baud != 0) {
            baudrate = testbox_uart_update_parm.baud;
        }
        if (update_mode == NEW_UPDATE_RESET_POWERON_MODE) {
#if !defined(UART_USE_SEC_MODE)
            // 由于bd47缺ram, 只能采用特殊流程, 无法使用二级loader
            baudrate = DEFLT_UART_BAUDRATE;
#else
            baudrate = UART_BAUDRATE; //二级LOADER处理断电情况
#endif
        }
#endif
    }

    /* uart_recv_timeout  = 200 + (600 * 1000) / (baudrate / 10);     //200ms预留时间 + 理论接收UART_DMA_LEN需要的时间 */
    // 当前timeout计时器为tick，每个tick为10ms，200ms设置为20即可
    uart_recv_timeout  = 20;     //200ms预留时间 + 理论接收UART_DMA_LEN需要的时间
    printf(">>>[test]:recv time = %d\n", uart_recv_timeout);

#if !UART_UPDATA_USER_MODULE_CONTROL && (0 == UART_UPDATE_ONLY_TEST_MODE)
    if ((int)uart_gpio < 0) {
        log_info("uart gpio err!\n");
        return;
    }
#endif


    log_info("uart hw init:%d\n", baudrate);

#if UART_UPDATA_USER_MODULE_CONTROL
    u8 tx[6] = {0};
    u8 rx[6] = {0};
    memcpy(tx, gpio_get_name(uart_param.control_io_tx), strlen(gpio_get_name(uart_param.control_io_tx)));
    memcpy(rx, gpio_get_name(uart_param.control_io_rx), strlen(gpio_get_name(uart_param.control_io_rx)));
    update_interactive_uart_hw_init(&uart_update_dev, (const char *)tx, (const char *)rx, uart_data_irq_callback);
    update_interactive_uart_set_baud(uart_update_dev, baudrate);
#else
#ifdef UART_USE_UPDATE_PARAM_IO
    // 使用升级参数里面的io配置,避免新旧固件的io不同,导致升级中断后ini中的UTRX被改为新固件io,导致中断后无法继续升级
    update_interactive_uart_hw_init(&uart_update_dev, testbox_uart_update_parm.io_port, testbox_uart_update_parm.io_port, uart_data_irq_callback);
#else
    update_interactive_uart_hw_init(&uart_update_dev, gpio_get_name(uart_gpio), gpio_get_name(uart_gpio), uart_data_irq_callback);
#endif
    update_interactive_uart_set_baud(uart_update_dev, baudrate);
#endif

    sys_timer_add(NULL,  uart_time_out_cnt, 10);

    // 新串口流程,并且是loader重启过了
    //二級LOADER在一级中已经处理断电情况，以下部分不需要
#if (!defined(UART_USE_SEC_MODE) && UART_UPDATA_MODULE_CONTROL)
    // 由于bd47缺ram, 只能采用特殊流程, 无法使用二级loader
    if (update_mode == NEW_UPDATE_RESET_POWERON_MODE) {
        uart_update_set_protocal(PROTOCAL_DEFAULT);
        if (uart_update_wait_testbox_update_cmd() == FALSE) {
            log_info("wait testbox update cmd timeout, reset system!\n");
            uart_close_deal();
            cpu_reset();
        }
        uart_update_set_protocal(PROTOCAL_LOADER);
        u32 maskrom_baud = maskrom_uart_baud_get();
        if (maskrom_baud < UART_BAUDRATE && (maskrom_baud != 0)) {
            baudrate = maskrom_baud;
        } else {
            baudrate = UART_BAUDRATE;
        }
        update_interactive_uart_set_baud(uart_update_dev, baudrate);
        // 等待测试盒准备好
        mdelay(20);
    }
#endif
    //初始波特率 start





    //dac_info->err_bitmap = 0xffff; //for test


#if UART_UPDATA_USER_MODULE_CONTROL
    printf(">>>[test]:---------mode = %d\n", mode);
    if (mode == UPDATE_POWERON) {
        int timer_out = 100;
        u8 pbuf[32] = {0};
        pbuf[0] = CMD_UART_GET_MACHINE_NUM;
        UPDATA_PARM *p = (UPDATA_PARM *)UPDATE_FLAG_ADDR;
        u8 *dev_update_name = update_param_ext_get((UPDATA_PARM *)p, EXT_MUTIL_UPDATE_NAME);
        int retry_cnt = uart_retry_cnt_get(p);
        if (retry_cnt < 6) {
            retry_cnt = 6;
        }
        if (dev_update_name) {
            printf(">>>[test]:----dev_num = %s\n", dev_update_name);
        }
        u32 bak_timeout = uart_recv_timeout;
        if (dev_update_name) {
            u16 name_len = strlen(dev_update_name);
            printf(">>>[test]:name len = %d\n", name_len);
            memcpy(&pbuf[1], dev_update_name, name_len);
            /* update_interactive_uart_set_baud(uart_update_dev, DEFLT_UART_BAUDRATE); */
__again:
            update_interactive_uart_set_baud(uart_update_dev, 9600);
            for (int i = 0; i < retry_cnt; i++) {
                //100ms 发一次，重复n次
                if (uart_send_and_recv_packet(pbuf, name_len + 1, timer_out) == TRUE) { //主机不会回
                    mdelay(10);
                    /* printf(">>>[test]:protocal_frame.data.data[0] = 0x%x\n", protocal_frame.data.data[0]); */
                    /* put_buf(&protocal_frame.data.data[0], PROTOCAL_SIZE + 2); */
                    if (CMD_UART_UPDATE_READY == protocal_frame.data.data[0]) {
                        uart_recv_timeout = 100;
                        if (uart_update_start(NULL, 0)) {
                            update_interactive_uart_set_baud(uart_update_dev, baudrate);
                            goto __next;
                        }
                    }
                }
            }
            update_interactive_uart_set_baud(uart_update_dev, baudrate);//如果固定了波特率，不能使用默认9600通信,而且必须设置回来，避免通信失败

            int i;
            for (i = 0; i < retry_cnt; i++) {
                //100ms 发一次，重复n次
                if (uart_send_and_recv_packet(pbuf, name_len + 1, timer_out) == TRUE) { //主机不会回
                    mdelay(10);
                    if (CMD_UART_UPDATE_READY == protocal_frame.data.data[0]) {
                        uart_recv_timeout = 100;
                        if (uart_update_start(NULL, 0)) {
                            update_interactive_uart_set_baud(uart_update_dev, baudrate);
                            goto __next;
                        }
                    }
                }
            }
            if (i == retry_cnt) {
                if (update_args.jlfs_err == UPDATA_JLFS_ERR) {
                    timer_out = 300;
                    goto __again;
                }
                log_info("mutil cpu update, uart send name ,master no answer!!!!!!!\n");
                uart_close_deal();
                update_reset();
            }
        }
__next:
        uart_recv_timeout = bak_timeout;
    }
#endif


    if (update_args.jlfs_err == UPDATA_JLFS_ERR) {
        uart_recv_timeout  = 40;     //
        while (1) {
            if (uart_update_start(NULL, 0) == TRUE) {
                break;
            }
        }
    } else {
        if (uart_update_start(NULL, 0) == FALSE) {
            log_info("start err(0), reset system!\n");
            uart_close_deal();
            update_reset();
            //JL_CLOCK->PWR_CON |= BIT(4);
        }
    }

    update_interactive_uart_set_baud(uart_update_dev, baudrate);
    log_info("change baudrate : %d\n", baudrate);

    /* uart_recv_timeout  = 500 + (600 * 1000) / (baudrate / 10);     //200ms预留时间 + 理论接收UART_DMA_LEN需要的时间 */
    uart_recv_timeout  = 50;     //200ms预留时间 + 理论接收UART_DMA_LEN需要的时间
    log_info("uart_recv_timeout：%d\n", uart_recv_timeout);
    //切换波特率 start
    if (uart_update_start(NULL, 0) == FALSE) {
        log_info("start err(1), reset system!\n");
        uart_close_deal();
        update_reset();
        //JL_CLOCK->PWR_CON |= BIT(4);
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

/* void uart_close(void) */
/* { */
/*     uart_close_deal(); */
/* } */

#endif

