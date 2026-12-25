#include "asm/includes.h"
#include "msg.h"
#include "dual_bank_update_uart.h"


static void user_msg_handler()
{
#if (DUAL_BANK_UPDATE_BY_UFW)
    update_download_opt();
#endif

#if (USE_KEY_DRIVER == 1)

    int msg = get_msg();
    if (msg == NO_MSG) {
        return;
    }

    switch (msg) {
    case MSG_TEST_IO_KEY1_SHORT:
        log_info("IO_KEY1_SHOURT");
        break;
    case MSG_TEST_IO_KEY1_LONG:
        log_info("IO_KEY1___LONG");
        break;
    case MSG_TEST_IO_KEY1_HOLD:
        log_info("IO_KEY1_HOLD");
        break;
    case MSG_TEST_IO_KEY1_LONG_HOLD_UP:
        log_info("IO_KEY1_LONG_HOLD_UP");
        break;
    default:
        break;
    }

#endif
}

int user_main()
{
#if (USE_KEY_DRIVER == 1)
    key_driver_init(&iokey_para);
#endif

#if (DUAL_BANK_UPDATE_BY_UFW)
    dual_bank_update_init();
#endif

    while (1) {
        wdt_clear();

//        user_msg_handler();
//
//        __asm__ volatile("idle");
    }

    return 0;
}
