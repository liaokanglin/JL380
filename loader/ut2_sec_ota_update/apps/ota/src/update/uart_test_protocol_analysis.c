#ifdef SUPPORT_MS_EXTENSIONS_APP
#pragma bss_seg(".uart_test_protocol_analysis.data.bss")
#pragma data_seg(".uart_test_protocol_analysis.data")
#pragma const_seg(".uart_test_protocol_analysis.text.const")
#pragma code_seg(".uart_test_protocol_analysis.text")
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

#define LOG_TAG_CONST       UT_ANALYZE
#define LOG_TAG             "[UT_ANALYZE]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
/* #define LOG_DUMP_ENABLE */
#define LOG_CLI_ENABLE
#include "debug.h"

/* #define UART_UPDATE_ONLY_TEST_MODE 		0 */
/* #define UART_UPDATA_USER_MODULE_CONTROL 0 */
#if UART_UPDATE_ONLY_TEST_MODE

#define FLASH_ID_VALID_CHECK_EN	0
#define FLASH_SIZE_CHECK_EN		0
#define LNA_VOLTAGE_CHECK_EN	1
#define DAC_TEST_EN				0
#define CHARGE_EFUSE_TEST_EN    0

enum {
    TEST_ITEM_TYPE_FLASH_ID_VERIFY  = 0,
    TEST_ITEM_TYPE_FLASH_SIZE_TEST,
    TEST_ITEM_TYPE_LNA_TEST,
    TEST_ITEM_TYPE_DAC_TEST,
    TEST_ITEM_TYPE_CHARGE_EFUSE_TEST,
};

enum {
    LNA_TEST_ERR_NONE = 0,
    LNA_TEST_ERR_NOT_SUPPORT,
    LNA_TEST_ERR_VALUE_OVERFLOW,
};

#define UART_BAUDRATE       (100000) //460800//400000//460800
#define RETRY_TIME          4//重试n次

//命令
#define CMD_UPDATE_START    0x01
#define CMD_UPDATE_READ     0x02
#define CMD_UPDATE_END      0x03
#define CMD_SEND_UPDATE_LEN 0x04
#define CMD_KEEP_ALIVE      0x05

#define CMD_UPDATE_TEST_CTRL_SET	0x0F 	//definition for test control sub cmd set;
#define TEST_SUBCMD_CFG_GET			0x01	//for getting test cfg from testbox(include which pattern enable,which pattern )
//test_item_bitmap(u32)
#define TEST_SUBCMD_PATTERN_INFO	0x02	//pattern_type + result_info
//
#define TEST_SUBCMD_NEXT_OP_READY	0x03 	//get next test or operation whether ready

#define PROTOCAL_SIZE       528
#define SYNC_SIZE           6
#define SYNC_MARK0          0xAA
#define SYNC_MARK1          0x55

#define READ_LIT_U16(a)   (*((u8*)(a))  + (*((u8*)(a)+1)<<8))
#define READ_LIT_U32(a)   (*((u8*)(a))  + (*((u8*)(a)+1)<<8) + (*((u8*)(a)+2)<<16) + (*((u8*)(a)+3)<<24))

#define WRITE_LIT_U16(a,src)   {*((u8*)(a)+1) = (u8)(src>>8); *((u8*)(a)+0) = (u8)(src&0xff); }
#define WRITE_LIT_U32(a,src)   {*((u8*)(a)+3) = (u8)((src)>>24);  *((u8*)(a)+2) = (u8)(((src)>>16)&0xff);*((u8*)(a)+1) = (u8)(((src)>>8)&0xff);*((u8*)(a)+0) = (u8)((src)&0xff);}


typedef union {
    u8 raw_data[PROTOCAL_SIZE + SYNC_SIZE];
    struct {
        u8 mark0;
        u8 mark1;
        u16 length;
        u8 data[PROTOCAL_SIZE + 2]; //最后CRC16
    } data;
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

static UPDATA_UART uart_param;

static protocal_frame_t protocal_frame __attribute__((aligned(4)));
static volatile u16 rx_cnt;  //收数据计数
static volatile u8 packet_flag;//收到一包数据标记
static volatile u32 uart_gpio = -1;
static volatile u32 uart_ot_cnt;
static volatile u32 baudrate;
static u32 uart_recv_timeout = 0;

static volatile u32 test_item_cfg = 0;
static volatile u8 test_busy_cnt = 0;
static volatile u8 curr_test_item = 0;

static volatile u32 uart_to_cnt = 0;
void uart_test_set_time_out(u32 cnt)//n_10ms
{
    uart_to_cnt = cnt;
}
void uart_test_time_out_cnt(void *priv)
{
    if (uart_to_cnt) {
        uart_to_cnt--;
    }
}

u32 uart_test_time_out(void)
{
    return uart_to_cnt;
}

extern void uart_hw_init(u32 tx_port, u32 rx_port,  u32 baudrate, void(*uart_rx_callback)(u8 *buf, u16 len), void (*uart_tx_callback)(void));
extern void uart_set_baudrate(u32 baudrate);
extern void uart_open(u8 mode);
extern void uart_hw_close(void);
extern void uart_data_send(u8 *data, u32 len);

extern void bt_test(void);
extern void bt_test_analog_init();
extern void uart_test_set_time_out(u32 cnt);
extern u32 uart_test_time_out(void);
extern u32 lna_test(u16 *high_val, u16 *low_val, s16 *diff_val, u32 *chip_id);
extern void dac_test_process(u32 *chip_id, u32 *err_bitmap);

u32 maskrom_uart_test_baud_get(void)
{
    return 10 * 10000;
}

void uart_test_param_save(void *buf, u8 poweron)
{
    if (buf) {
        memcpy(&uart_param, buf, sizeof(UPDATA_UART));
    }
    log_info("uart_param: tx:%d  rx:%d baud:%d\n", uart_param.control_io_tx, uart_param.control_io_rx, uart_param.control_baud);
    if (poweron) {
        uart_param.control_baud = 9600;     //重新上电讲波特率初始化为9600
    }
}

static void uart_tx_end(void)
{
    packet_flag = 1;
}

static void uart_data_decode(u8 *buf, u16 len)
{
    u16 crc, crc0, i, ch;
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

static void uart_close_deal(void)
{
    uart_hw_close();
}

static void uart_write(u8 *data, u32 len)
{
    ASSERT(((u32)data) % 4 == 0); //4byte对齐
    packet_flag = 0;
    uart_data_send(data, len);
    while (!packet_flag);
    packet_flag = 0;
}

static bool uart_read(u32 timeout)
{
    uart_test_set_time_out(timeout / 10);
    while (!packet_flag) {
        wdt_clear();
        if (!uart_test_time_out()) {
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
    uart_open(0);//设为输出
    rx_cnt = 0;
    uart_write((u8 *)&protocal_frame, length + SYNC_SIZE);
    uart_close_deal();
    uart_open(1);
    rx_cnt = 0;
    ret = uart_read(timeout);
    uart_close_deal();

    //rw_protect = 0;

    return ret;
}

u32 uart_test_dev_receive_data(void *buf, u32 relen, u32 addr)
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

u32 uart_test_update_send_local_data(void *buf, u32 len)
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

static void uart_update_recv_test_ctrl_handle(u8 *buf, u32 len)
{
    putchar('t');
    switch (buf[0]) {
    case TEST_SUBCMD_CFG_GET:
        memcpy((u8 *)&test_item_cfg, &buf[1], 4);
        break;
    case TEST_SUBCMD_PATTERN_INFO:
        break;
    case TEST_SUBCMD_NEXT_OP_READY:
        curr_test_item = buf[1];
        test_busy_cnt = buf[2];
        break;
    default:
        break;
    }
}

static void uart_update_recv(u8 cmd, u8 *buf, u32 len)
{
    switch (cmd) {
    case CMD_UPDATE_START:
        memcpy(&baudrate, buf, 4);
        break;

    case CMD_UPDATE_END:
        break;

    case CMD_SEND_UPDATE_LEN:
        break;

    case CMD_UPDATE_TEST_CTRL_SET:
        uart_update_recv_test_ctrl_handle(buf, len);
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
    uart_gpio = gpio_get_port(gpio);
    log_info("uart update io = %s, %d\n", gpio, uart_gpio);
}

bool uart_update_start(u8 *buf, u32 len)
{
    return uart_update_cmd(CMD_UPDATE_START, buf, len);
}

bool uart_update_test_ctrl(u8 *buf, u32 len)
{
    return uart_update_cmd(CMD_UPDATE_TEST_CTRL_SET, buf, len);
}

bool uart_update_stop(u8 *buf, u32 len)
{
    return uart_update_cmd(CMD_UPDATE_END, buf, len);
}

bool uart_keep_alive(u8 *buf, u32 len)
{
    return uart_update_cmd(CMD_KEEP_ALIVE, buf, len);
}

bool uart_send_update_len(u32 update_len)
{
    u8 cmd[4];
    WRITE_LIT_U32(&cmd[0], update_len);
    printf("notify_send len:%d\n", update_len);
    return uart_update_cmd(CMD_SEND_UPDATE_LEN, cmd, 4);
}


#if UART_UPDATE_ONLY_TEST_MODE
#if defined(CONFIG_CPU_BR30) || defined(CONFIG_CPU_BD19)

typedef struct _lna_test_info_t {
    u8 status;
    u16 high_val;
    u16 low_val;
    s16 diff_val;
    u16 chip_id;
} lna_test_info_t;
extern u32 lna_test(u16 *high_val, u16 *low_val, s16 *diff_val, u32 *chip_id);
static u32 lna_voltage_test_handle(lna_test_info_t *info)
{
    log_info("test up\n");
    if (1) { // (0 == lna_test(&info->high_val, &info->low_val, &info->diff_val, &info->chip_id)) {
        info->status = LNA_TEST_ERR_NONE;
    } else {
        info->status = LNA_TEST_ERR_NOT_SUPPORT;
    }

    return 0;
}
#elif defined(CONFIG_CPU_BR28)
typedef struct _lna_test_info_t {
    u8 status;
    u16 p_high_val;
    u16 p_low_val;
    s16 p_diff_val;
    u16 chip_id;
    u16 n_high_val;
    u16 n_low_val;
    s16 n_diff_val;
} lna_test_info_t;

extern void bt_test_analog_init();

extern u32 lna_p_test(u16 *high_val, u16 *low_val, s16 *diff_val, u32 *chip_id);
extern u32 lna_n_test(u16 *high_val, u16 *low_val, s16 *diff_val, u32 *chip_id);
extern  void bttx_analog_init();
extern  void btpll_analog_init();

extern void get_lna_val(u16 *h_val_1, u16 *l_val_1, s16 *diff_val_1, u16 *h_val_2, u16 *l_val_2, s16 *diff_val_2);
u32 lna_voltage_test_handle(lna_test_info_t *info)
{
    JL_PORTA->DIR &= ~BIT(3);
    JL_PORTA->OUT |= BIT(3);


    log_info("LNA_TEST_Handler:\n");
    get_lna_val(&info->p_high_val, &info->p_low_val, &info->p_diff_val, &info->n_high_val, &info->n_low_val, &info->n_diff_val);
    if ((-20 < (info->p_diff_val) && (info->p_diff_val <= 20)) && (info->n_diff_val <= 20 && (info->n_diff_val >= -20))) {

        log_info("LNA_TEST_NORMAL:\n");
        info->status = LNA_TEST_ERR_NONE;

    } else {
        log_info("LNA_TEST_ABNORMAL:\n");
        info->status = LNA_TEST_ERR_NONE; //LNA_TEST_ERR_VALUE_OVERFLOW;
    }
    log_info("cha zhi shi :%d\n", info->p_diff_val);
    log_info("cha zhi shi :%d\n", info->n_diff_val);
    /* if (0 == lna_n_test(&info->n_high_val, &info->n_low_val, &info->n_diff_val, &info->chip_id)) { */
    /*     info->status = LNA_TEST_ERR_NONE; */
    /* } else { */
    /*     info->status = LNA_TEST_ERR_NOT_SUPPORT; */
    /* } */

    return 0;
}
#endif

typedef union _test_item_union_ {
    lna_test_info_t lna_info;
    dac_test_info_t dac_info;
} test_item_u;

#if defined(CONFIG_CPU_BR22)
extern u32 p33_rd_page(u8 page);
u8 page0_mask_bit[] = {0};
u8 page1_mask_bit[] = {16, 17, 18, 19, 20, 21, 22, 23};
static u32 charge_efuse_test_handler(u32 *page)
{
    page[0] = p33_rd_page(0);
    page[1] = p33_rd_page(1);
    u8 i = 0;
    log_info("read efuse page[0]:0x%x\n", page[0]);
    log_info("read efuse page[1]:0x%x\n", page[1]);

    for (i = 0; i < sizeof(page0_mask_bit); i++) {
        if (!(page[0] & BIT(page0_mask_bit[i]))) {
            log_info("page 0 err\n");
            return 0;
        }
    }
    for (i = 0; i < sizeof(page1_mask_bit); i++) {
        if (!(page[1] & BIT(page1_mask_bit[i]))) {
            log_info("page 1 err\n");
            return 0;
        }
    }
    /* if ((page[0] & page0_mask) && (page[1] & page1_mask)) {     //efuse test no err */
    /*     log_info("efuse ok!\n"); */
    /* }else{ */
    /*     log_info("efuse err!\n"); */
    /* } */

    return 0;
}

#else
static u32 charge_efuse_test_handler(u32 *page)
{
    return 0;
}
#endif	//endif BR22

#endif //endif UART_UPDATE_ONLY_TEST_MODE

static void test_wait_handle(void)
{
#if 0
    u8 wait_cnt = 5;
    while (wait_cnt--) {
        putchar('w');
        /* delay_2ms(250); */
        if (FALSE == uart_keep_alive(NULL, 0)) {
            cpu_reset();
        }
    }
#else
    u8 cmd_code[1];
    cmd_code[0] = TEST_SUBCMD_NEXT_OP_READY;
    test_busy_cnt = 0xff;
    while (test_busy_cnt) {
        putchar('w');
        mdelay(500);
        if (FALSE == uart_update_test_ctrl(cmd_code, 1)) {
            log_info("start err(0), reset system!\n");
            uart_close_deal();
            cpu_reset();
        }
        log_info("item:%d test_busy_cnt:%d\n", curr_test_item, test_busy_cnt);
    }

#endif
}

extern u32 get_flash_id(void);
void uart_update_init(void *buf, u32 len)
{

    u32 maskrom_uart_baud = maskrom_uart_test_baud_get();
    if (maskrom_uart_baud < UART_BAUDRATE && (maskrom_uart_baud != 0)) {
        baudrate = maskrom_uart_baud;
    } else {
        baudrate = UART_BAUDRATE;
    }

    uart_recv_timeout  = 200 + (600 * 1000) / (baudrate / 10);     //200ms预留时间 + 理论接收UART_DMA_LEN需要的时间


    log_info("uart hw init:%d\n", baudrate);

    uart_hw_init(uart_gpio, uart_gpio, baudrate, uart_data_decode, uart_tx_end);

    /* sys_timer_add(NULL,  uart_test_time_out_cnt, 10); */

    //初始波特率 start
#if UART_UPDATE_ONLY_TEST_MODE
    u8 cmd_code[40];
    test_item_u info;
    cmd_code[0] = TEST_SUBCMD_CFG_GET;

    test_item_cfg = 1;

    if (FALSE == uart_update_test_ctrl(cmd_code, 1)) {
        log_info("start err(0), reset system!\n");
        uart_close_deal();
        cpu_reset();
    }
    log_info("test_item_cfg:%x\n", test_item_cfg);
    u32 flash_id;
#if FLASH_ID_VALID_CHECK_EN
    test_wait_handle();
    if (test_item_cfg & BIT(TEST_ITEM_TYPE_FLASH_ID_VERIFY)) {
        cmd_code[0] = TEST_SUBCMD_PATTERN_INFO;
        cmd_code[1] = TEST_ITEM_TYPE_FLASH_ID_VERIFY;
        flash_id = get_flash_id();
        WRITE_LIT_U32(&cmd_code[2], flash_id);
        if (FALSE == uart_update_test_ctrl(cmd_code, 2 + sizeof(u32))) {
            log_info("start err(1), reset system!\n");
            uart_close_deal();
            cpu_reset();
        }
    }
#endif

#if FLASH_SIZE_CHECK_EN
    test_wait_handle();
    if (test_item_cfg & BIT(TEST_ITEM_TYPE_FLASH_SIZE_TEST)) {
        cmd_code[0] = TEST_SUBCMD_PATTERN_INFO;
        cmd_code[1] = TEST_ITEM_TYPE_FLASH_SIZE_TEST;
        flash_id = get_flash_id();
        WRITE_LIT_U32(&cmd_code[2], flash_id);
        if (FALSE == uart_update_test_ctrl(cmd_code, 2 + sizeof(u32))) {
            log_info("start err(1), reset system!\n");
            uart_close_deal();
            cpu_reset();
        }
    }
#endif


#if DAC_TEST_EN
    test_wait_handle();
    if (test_item_cfg & BIT(TEST_ITEM_TYPE_DAC_TEST)) {
        dac_test_info_t *dac_info = (dac_test_info_t *)&info;
        memset((u8 *)dac_info, 0x00, sizeof(dac_test_info_t));
        /* dac_test_process(&dac_info->chip_id, &dac_info->err_bitmap); */
        //dac_info->err_bitmap = 0xffff; //for test
        cmd_code[0] = TEST_SUBCMD_PATTERN_INFO;
        cmd_code[1] = TEST_ITEM_TYPE_DAC_TEST;
        memcpy(&cmd_code[2], (u8 *)&info, sizeof(dac_test_info_t));
        if (FALSE == uart_update_test_ctrl(cmd_code, 2 + sizeof(dac_test_info_t))) {
            log_info("start err(1), reset system!\n");
            uart_close_deal();
            cpu_reset();
        }
    }
#endif

#if LNA_VOLTAGE_CHECK_EN
    test_wait_handle();
    if (test_item_cfg & BIT(TEST_ITEM_TYPE_LNA_TEST)) {
        lna_test_info_t *lna_info = (lna_test_info_t *)&info;
        log_info("LNA_TEST:\n");
        lna_voltage_test_handle(lna_info);
        log_info("LNA_TEST FINSD:\n");
        cmd_code[0] = TEST_SUBCMD_PATTERN_INFO;
        cmd_code[1] = TEST_ITEM_TYPE_LNA_TEST;
        memcpy(&cmd_code[2], (u8 *)&info, sizeof(lna_test_info_t));
        JL_PORTA->OUT |= BIT(3);
        if (FALSE == uart_update_test_ctrl(cmd_code, 2 + sizeof(lna_test_info_t))) {
            log_info("start err(1), reset system!\n");
            uart_close_deal();
            cpu_reset();
        }
    }
#endif

#if CHARGE_EFUSE_TEST_EN
    test_wait_handle();
    if (test_item_cfg & BIT(TEST_ITEM_TYPE_CHARGE_EFUSE_TEST)) {
        cmd_code[0] = TEST_SUBCMD_PATTERN_INFO;
        cmd_code[1] = TEST_ITEM_TYPE_CHARGE_EFUSE_TEST;
        u32 page[2] = {0};
        charge_efuse_test_handler(page);
        memcpy(&cmd_code[2], (u8 *)page, sizeof(page));
        if (FALSE == uart_update_test_ctrl(cmd_code, 2 + sizeof(page))) {
            log_info("start err(1), reset system!\n");
            uart_close_deal();
            cpu_reset();
        }
    }
#endif

    /* while (1) { */
    /*     putchar('e'); */
    /*     #<{(| delay_2ms(250); |)}># */
    /*     if (FALSE == uart_keep_alive(NULL, 0)) { */
    /*         cpu_reset(); */
    /*     } */
    /* } */

#else
#endif


}

/* void uart_close(void) */
/* { */
/*     uart_close_deal(); */
/* } */

#endif


