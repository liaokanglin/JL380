#ifdef SUPPORT_MS_EXTENSIONS_LIB_SYSTEM
#pragma bss_seg(".misc.data.bss")
#pragma data_seg(".misc.data")
#pragma const_seg(".misc.text.const")
#pragma code_seg(".misc.text")
#endif
#include "typedef.h"
#include "list.h"
#include "lib_include.h"
#include "msg.h"
#include "lbuf.h"

#define LOG_TAG_CONST       MISC
#define LOG_TAG             "[MISC]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
/* #define LOG_DUMP_ENABLE */
#define LOG_CLI_ENABLE
#include "debug.h"

extern void cpu_reset(void);
extern void chip_restart(void);

void cpu_assert_debug()
{
    cpu_reset();
}

void bt_flip_access_addr(uint8_t *dest, uint8_t *src)
{
    dest[0] = src[4];
    dest[1] = src[3];
    dest[2] = src[2];
    dest[3] = src[1];
    dest[4] = src[0];
}

/**
 * @brief Length of a bluetooth device address.
 */
#ifndef BLE_UPDATA_SUPPORT_CONNECT
#define BD_ADDR_LEN 6
typedef uint8_t bd_addr_t[BD_ADDR_LEN];
#endif

bool is_tws_cur_conn()
{
    return FALSE;
}

static void (*bt_schedule_hdl)(void) = NULL;
void reg_schedule_hdl(void *hdl)
{
    bt_schedule_hdl = hdl;
}

void bt_sys_timer_schedule(void)
{
    if (bt_schedule_hdl) {
        bt_schedule_hdl();
    }
}

void log_flush()
{
    u32 rets, reti, sp, usp, ssp;
    __asm__ volatile("%0 = rets":"=r"(rets));
    __asm__ volatile("%0 = reti":"=r"(reti));

    printf("\nRETS=0x%x\n", rets);
    printf("\nRETI=0x%x\n", reti);
}

/* void __attribute__((weak)) log_print(int level, const char *tag, const char *format, ...) */
/* { */
/*     printf("%s",format); */
/* } */

u8 power_is_poweroff_post(void)
{
    /*-TODO-*/
    return 0;
}

