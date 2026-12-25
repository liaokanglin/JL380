#ifdef SUPPORT_MS_EXTENSIONS_APP
#pragma bss_seg(".uart_update.data.bss")
#pragma data_seg(".uart_update.data")
#pragma const_seg(".uart_update.text.const")
#pragma code_seg(".uart_update.text")
#endif
#include "update_main.h"
#include "power/p33.h"
#include "common.h"
#include "crc.h"
#include "uart_protocol_analyze.h"
#include "lib_include.h"

#define LOG_TAG_CONST       UT_UPDATE
#define LOG_TAG             "[UT_UPDATE]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
/* #define LOG_DUMP_ENABLE */
#define LOG_CLI_ENABLE
#include "debug.h"

#if (defined(UPDATE_EFUSE) && (UPDATE_EFUSE == 1))
#define MALLOC_POOL_SIZE    (1024 * 4)
u32 malloc_pool[MALLOC_POOL_SIZE / 4];
u32 malloc_pool_size = MALLOC_POOL_SIZE;
#endif
#define UPDATE_READ_ONCE_LIMIT_SIZE 512

static volatile u32 file_offset = 0;
static volatile u32 mutil_ufw_offset = 0;
static int testbox_uart_update_mode = 0;

extern void dynamic_mem_init(void *malloc_pool, int malloc_size);

static u16 uart_f_open(void);
static u16 uart_f_read(void *fp, u8 *buf, u32 relen);
static int uart_f_seek(void *fp, u8 type, u32 offset);
static void uart_update_state_cbk(u32 status, void *priv);
static void uart_update_check_and_clr_ram_parm(void);
static int uart_update_judge_startup_mode(UPDATA_PARM *flash_p);

int uart_send_update_len_port(u32 update_len)
{
    ex_api_set_total_len(update_len);
    return uart_send_update_len(update_len);
}

update_op_api_t uart_op_api = {
    .f_open = uart_f_open,
    .f_read = uart_f_read,
    .f_seek = uart_f_seek,
    .notify_update_content_size = uart_send_update_len_port,
};

update_mode_info_t update_mode_info = {
    .type      = UART_UPDATA,
    .state_cbk = uart_update_state_cbk,
    .file_op   = &uart_op_api,
};

/* void *get_save_frame_ptr() */
/* { */
/*     return NULL; */
/* } */

u16 uart_f_open(void)
{
    return 0;
}

#if UPDATE_READ_ONCE_LIMIT_SIZE
u16 uart_f_read(void *fp, u8 *buf, u32 relen)
{
    u16 read_len = 0;
    for (u16 offset = 0, data_len = 0, ret = 0; offset < relen; offset += data_len) {
        data_len = (relen - offset) > UPDATE_READ_ONCE_LIMIT_SIZE ? UPDATE_READ_ONCE_LIMIT_SIZE : (relen - offset);
        ret = uart_dev_receive_data(buf + offset, data_len, file_offset);
        if (ret != data_len) {
            read_len = ret;
            break;
        } else {
            read_len += data_len;
            file_offset += data_len;
        }
    }
    ex_api_process_step(relen);
    return read_len;
}
#else
u16 uart_f_read(void *fp, u8 *buf, u32 relen)
{
    u32 len;
    wdt_clear();
    len = uart_dev_receive_data(buf, relen, file_offset);
    if (len == (u32) - 1) {
        return (u16) - 1;
    }
    file_offset += len;
    return len;
}
#endif


int uart_f_seek(void *fp, u8 type, u32 offset)
{
    if (type == SEEK_SET) {
        offset += mutil_ufw_offset;
        file_offset = offset;
    } else if (type == SEEK_CUR) {
        file_offset += offset;
    }
    return 0;//FR_OK;
}

//ufw嵌套ufw格式处理
void mutil_cpu_set_offset(u32 offset)
{
    mutil_ufw_offset = offset;
    file_offset = mutil_ufw_offset; //预先设置好偏移
}

void uart_update_result_report(u8 err)
{
    u8 res;
    switch (err) {
    case UPDATE_ERR_NONE:
        res = BT_UPDATE_OVER;
        break;

    case UPDATE_ERR_KEY_ERR:
        res = BT_UPDATE_KEY_ERR;
        break;

    default:
        res = fs_update_result_transition(err);
        break;
    }

    log_info("uart_stop:%x\n", res);
    uart_update_stop(&res, 1);
}

extern void mdelay(u32 msec);
static void uart_update_succ_handle(void)
{
    while (uart_update_get_keep_live_flag()) {
        wdt_clear();
        putchar('s');
        mdelay(500);
        if (FALSE == uart_keep_alive(NULL, 0)) {
            /* cpu_reset(); */
            update_reset();
        }
        //deg_puts("w");
    }
}

void uart_update_state_cbk(u32 status, void *priv)
{
    switch (status) {
    case UPDATE_PARM:       //升级需要的参数
        UPDATA_PARM *p = (UPDATA_PARM *)priv;
        (void)p;  // 避免cppcheck报错
#if UART_UPDATA_USER_MODULE_CONTROL
        extern void uart_param_save(void *buf, u8 poweron);
        uart_param_save(p->parm_priv, 1);
#endif

#if UART_UPDATA_MODULE_CONTROL
        if (p) {
            extern void uart_get_testbox_update_info(void *flash_parm_priv);    // 获取启动loader的方式
            uart_get_testbox_update_info(p->parm_priv);
        }
#endif

        break;
    case UPDATE_START:      //测试盒edr升级需要根据priv判断是否恢复基带
        log_info("UART_UPDATE_START...\n");
#if (defined(UPDATE_EFUSE) && (UPDATE_EFUSE == 1))
        dynamic_mem_init(malloc_pool, malloc_pool_size);
#endif
        /* void _pll_init(); */
        /* _pll_init(); */

#if !UART_UPDATA_USER_MODULE_CONTROL
#if (UART_UPDATE_ONLY_TEST_MODE == 0)
        u8 *jlfs_get_isd_cfg_ptr(void);
        u8 dec_isd_cfg_ini(const char *cfg, void *value, u8 * ptr);
        u8 *ptr = jlfs_get_isd_cfg_ptr();
        char utrx[8] = {0};
        u8 utrx_len = dec_isd_cfg_ini("UTRX", utrx, ptr);
        if (utrx_len > 0) {
            uart_update_set_gpio((u8 *)utrx);
        } else {
            uart_update_set_gpio((u8 *)"PP00");
        }
#else
        uart_update_set_gpio((u8 *)"PP00");
#endif
#endif

        uart_update_init(priv, 1);
        break;
    case UPDATE_END:		//升级结束需要保存结果到Ram给SDK获取，并回复主机升级结果
        ex_api_process_finish();
        uart_update_result_report(*((u8 *)priv));
        if (*((u8 *)priv) == UPDATE_ERR_NONE) {
            set_updata_result(UART_UPDATA, UPDATA_SUCCESSFULLY);
            uart_update_succ_handle(); // 升级成功停留
        } else {
            set_updata_result(UART_UPDATA, UPDATA_DEV_ERR);
        }
        /* uart_update_result_report(*((u8 *)priv)); */
        /* cpu_reset(); */
        update_reset();
        break;
    }
}

