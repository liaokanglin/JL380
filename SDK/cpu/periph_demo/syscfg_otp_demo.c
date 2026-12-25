#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".otp_demo.data.bss")
#pragma data_seg(".otp_demo.data")
#pragma const_seg(".otp_demo.text.const")
#pragma code_seg(".otp_demo.text")
#endif
#include "system/includes.h"
#include "uart.h"
#include "tzflash_api.h"
#include "votp_cfg.h"

/* #define LOG_TAG_CONST   UART */
#define LOG_TAG         "[otp_demo]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

u32 syscfg_read_otp(u32 id, u8 *buf, u32 len);
void sdfile_get_vm_info(struct vm_info *arg);
static u32 g_flash_test_err_cnt = 0;

#define FLASH_TEST_ERR_INC(fmt, ...) do { \
    g_flash_test_err_cnt++; \
    log_error("[FLASH_TEST_ERR] " fmt, ##__VA_ARGS__); \
} while (0)


typedef struct {
    u32 id;
    u32 len;
    u32 skip_verify_len;
} otp_test_case_t;


/* OTP test items */
static const otp_test_case_t otp_test_table[] = {

    {139,  69, 4},
    {1159, 225, 4},

    /* add new test case here */
    // {2000, 128},
    // {3000, 64},
};


static void otp_verify_data(const u8 *buf, u32 skip_verify_len, u32 len, const u8 *uuid)
{
    for (u32 i = skip_verify_len; i < len; i++) {

        u8 expect = (i ^ uuid[i % 16]) ^ len;

        if (buf[i] != expect) {

            log_error("check error idx:%d data:%02x expect:%02x",
                      i,
                      buf[i],
                      expect);
            FLASH_TEST_ERR_INC();
        }
    }
}


void otp_test_uuid(const u8 *uuid)
{
    log_info("*******check otp uuid*******");

    for (u32 i = 0; i < ARRAY_SIZE(otp_test_table); i++) {

        const otp_test_case_t *tc = &otp_test_table[i];

        log_info("test[%d] id:%d len:%d",
                 i,
                 tc->id,
                 tc->len);

        u8 *buf = (u8 *)zalloc(tc->len);

        if (!buf) {
            log_error("malloc failed");
            continue;
        }

        int r = syscfg_read_otp(tc->id, buf, tc->len);

        if (r != tc->len) {

            log_error("read otp fail id:%d ret:%d expect:%d",
                      tc->id,
                      r,
                      tc->len);
            FLASH_TEST_ERR_INC();

            free(buf);
            continue;
        }

        put_buf(buf, tc->skip_verify_len);
        /* put_buf(buf, tc->len); */

        otp_verify_data(buf, tc->skip_verify_len, tc->len, uuid);

        free(buf);
    }
}

int syscfg_check_otp_uuid(void)
{
    int ret = 0;

    tzflash_otp_dump();/* raw 数据 dump, item 解析交给上位机工具 */

    u8 *uuid_fast0 = tzflash_get_uuid();
    u8 *uuid_fast1 = get_norflash_uuid();

    u8 uuid[16] = {0};

    tzflash_ioctl(NULL, IOCTL_READ_FLASH_UUID, (u32)uuid);

    if (memcmp(uuid_fast0, uuid, sizeof(uuid)) != 0) {

        log_error("uuid_fast0 compare fail");

        log_info("uuid_fast0:");
        put_buf((u8 *)uuid_fast0, sizeof(uuid));

        log_info("uuid_read:");
        put_buf(uuid, sizeof(uuid));
        FLASH_TEST_ERR_INC();

        ret = -1;
    }

    if (memcmp(uuid_fast1, uuid, sizeof(uuid)) != 0) {

        log_error("uuid_fast1 compare fail");

        log_info("uuid_fast1:");
        put_buf((u8 *)uuid_fast1, sizeof(uuid));

        log_info("uuid_read:");
        put_buf(uuid, sizeof(uuid));
        FLASH_TEST_ERR_INC();

        ret = -1;
    }

    log_info("flash uuid:");
    put_buf(uuid, sizeof(uuid));

    otp_test_uuid(uuid);

    return ret;
}

static int flash_write_read_check(u32 addr, int expect_equal)
{
    const u32 test_len = 32;

    u8 w_buf[test_len];
    u8 r_buf[test_len];

    for (u32 i = 0; i < test_len; i++) {
        w_buf[i] = JL_RAND->R64L;
    }

    memset(r_buf, 0xFF, sizeof(r_buf));

    tzflash_ioctl(NULL, IOCTL_ERASE_SECTOR, addr);

    tzflash_write(NULL, w_buf, sizeof(w_buf), addr);
    tzflash_read(NULL, r_buf, sizeof(r_buf), addr);

    int equal = (memcmp(w_buf, r_buf, sizeof(w_buf)) == 0);

    if (equal != expect_equal) {

        log_error("write protect check fail addr:0x%x expect:%d actual:%d",
                  addr,
                  expect_equal,
                  equal);

        put_buf(w_buf, sizeof(w_buf));
        put_buf(r_buf, sizeof(r_buf));

        FLASH_TEST_ERR_INC();
        return -1;
    }

    log_info("write protect check ok addr:0x%x", addr);

    return 0;
}


void tzflash_write_protect_test(void)
{
    /****************** 写保护功能测试 **********************/

    u32 flash_size = 0;

    log_info("********* norflash write protect test *********");

    tzflash_ioctl(NULL, IOCTL_GET_CAPACITY, (u32)&flash_size);

    u32 test_addr = flash_size - 4096;
    log_info("request protect end addr : 0x%x", test_addr);

    /* 全解保护 */
    int ret = tzflash_set_write_protect(0, 0, 0xffffffff);

    log_info("unlock ret:%d (-3 means all unlock)", ret);

    if ((ret != 0) && (ret != -3)) {
        log_error("unlock flash write protect fail");
        FLASH_TEST_ERR_INC();
        return;
    }

    /****************** 设置写保护 **********************/

    /*
     * 返回值为实际保护结束地址，<0 表示失败
     * 实际保护范围可能 <= 用户传入地址
     */
    int wp_ret = tzflash_set_write_protect(1, 0, test_addr);

    if (wp_ret < 4096) {
        log_error("set flash write protect fail ret:%d", wp_ret);
        FLASH_TEST_ERR_INC();
        return;
    }

    u32 wp_end_addr = (u32)wp_ret;

    log_info("request wp end addr : 0x%x", test_addr);
    log_info("actual  wp end addr : 0x%x", wp_end_addr);

    tzflash_dump();

    /****************** 测试保护区 **********************/

    /*
     * 0 地址:
     * 必须被保护
     */
    if (flash_write_read_check(0, 0) != 0) {
        log_error("protect area test fail");
        FLASH_TEST_ERR_INC();
        return;
    }

    /*
     * wp_end_addr - 4K:
     * 属于保护区
     */
    u32 protect_last_sector = wp_end_addr - 4096;

    if (flash_write_read_check(protect_last_sector, 0) != 0) {

        log_error("protect boundary test fail");
        FLASH_TEST_ERR_INC();
        return;

    }

    /*
     * wp_end_addr:
     * 应该未保护
     */
    if (flash_write_read_check(wp_end_addr, 1) != 0) {

        log_error("unprotect area test fail");
        FLASH_TEST_ERR_INC();
        return;

    }

    log_info("write protect verify success");


    /****************** 解保护测试 **********************/

    ret = tzflash_set_write_protect(0, 0, 0xffffffff);

    log_info("unlock ret:%d", ret);

    if ((ret != 0) && (ret != -3)) {

        log_error("unlock fail");
        FLASH_TEST_ERR_INC();
        return;

    }

    /*
     * 解保护后:
     * 原保护区应可正常写入
     */
    if (flash_write_read_check(protect_last_sector, 1) != 0) {

        log_error("unlock verify boundary test fail");
        FLASH_TEST_ERR_INC();
        return;

    }

    if (flash_write_read_check(wp_end_addr, 1) != 0) {

        log_error("unlock verify unprotect area test fail");
        FLASH_TEST_ERR_INC();
        return;

    }

    log_info("unlock verify success");
    log_info("norflash write protect test success");
}

/*获取认证码(三元组、序列号)信息demo*/
void read_authenticator_info(void)
{
    auth_header_t *info = rsv_auth_analysis();
    log_info("auth_len : %d\n", info->data_len);
    log_info_hexdump((u8 *)info->data_p, info->data_len);
}

void run_all_flash_test()
{
    syscfg_check_otp_uuid();
    tzflash_write_protect_test();

    log_info("================================");
    log_info("FLASH TEST FINISH");
    log_info("error count: %d", g_flash_test_err_cnt);
    log_info("================================");

    while (1) {
        wdt_clear();
    }
}



//////////////////////////////////////////////////////////////////////////
#if 0
#include "typedef.h"

struct flash_ops_config {
    u32 lock: 1;      //0：不锁otp, 1:锁otp
    u32 res: 31;
};

struct flash_ops {
    u32 flash_id;       //flash id
    u32 seq;            //烧写序号
    u32 timestamp;      //时间戳
    u8 *uuid;           //芯片uuid
    u8 *out_enc_data;
    u32 len;
    struct flash_ops_config config;
};

u8 data_table[1024 * 4] = {
    0x11, 0x44, 0x45, 0x65,
    0x33, 0x78, 0x23, 0x98,
} ;


int c_main(struct flash_ops *ops)
{
    /* const int enc_data_len = 225;//for id:1159 */

    const int enc_data_len = 69;//for id:139

    if (ops->len < enc_data_len) {
        return -1;
    }

    memcpy(ops->out_enc_data, &ops->timestamp, 4); // 随机数

    for (int i = 4; i < enc_data_len; i++) {
        u8 expect = (i ^ uuid[i % 16]);
        ops->out_enc_data[i] = expect ^ enc_data_len;
    }

    return enc_data_len;
}
#endif
//////////////////////////////////////////////////////////////////////////
