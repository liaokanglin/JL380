#include "typedef.h"
#include "app_config.h"
#include "ui.h"
#include "asm/gpio_hw.h"
#include "asm/psram_api.h"
#include "ui/lcd_spi/lcd_drive.h"
#include "ui/ui_draw_arc.h"
#include "update_status.h"
#include "ui_entry.h"
#include "ui/ui_api.h"

/* #pragma bss_seg(".ui_entry_bss") */
/* #pragma data_seg(".ui_entry_data") */
/* #pragma const_seg(".ui_entry_const") */
/* #pragma code_seg(".ui_entry_code") */
/* #pragma str_literal_override(".ui_entry_code") */

struct _user_api_param_t {
    u8 version;         //版本号：0
    u8 progress_bar;    //等待中的循环进度，可用于ui显示
    u8 addr[6];         //蓝牙地址
} user_api_param;

/* extern int _bss_begin[]; */
/* extern int _bss_size[]; */


void get_text_rect(enum FILE_ENCODE file_encode, u8 *str, int len, int *width, int  *height);
void ui_draw_text(enum FILE_ENCODE file_encode, int x, int y, int width, int height, int color, u8 *str, u8 str_len);
void ui_draw_rect(int x, int y, int width, int height, int color);


ex_api_t *p_ex_api = NULL;

static void (*my_irq_enable)(void) = NULL;
static void (*my_irq_disable)(void) = NULL;
static void (*my_mdelay)(u32) = NULL;

typedef struct _user_api_t {
    char magic[8];
    void (*ex_api_reg_hdl)(ex_api_t *api);
    void (*ui_disp_hdl)(UPDATA_STATUS st, u32 param);
} user_api_t;

struct ui_display {
    struct lcd_interface *lcd;
};
static struct ui_display display = {0};
#define __this (&display)

const int CONFIG_CPU_UNMASK_IRQ_ENABLE = 1;
const int config_printf_time         = 1;

/* enum ui_devices_type { */
/* LED_7, */
/* LCD_SEG3X9, */
/* TFT_LCD,//彩屏 */
/* DOT_LCD,//点阵屏 */
/* }; */

//板级配置数据结构
/* struct ui_devices_cfg { */
/* enum ui_devices_type type; */
/* void *private_data; */
/* }; */


void my_irq_enable_func(void)
{
    if (my_irq_enable) {
        my_irq_enable();
    }
}

void my_irq_disable_func(void)
{
    if (my_irq_disable) {
        my_irq_disable();
    }
}

int printf(const char *format, ...)
{
#if LOG_DEBUG_ENABLE
    if (p_ex_api && p_ex_api->print) {
        va_list args;
        va_start(args, format);
        int ret = p_ex_api->print(NULL, 0, format, args);
        va_end(args);
        return ret;
    }
#endif//LOG_DEBUG_ENABLE
    return 0;
}

#if 1
void put_buf(const u8 *buf, int len)
{
    int i;
    for (i = 0; i < len; i++) {
        if (i && (i % 0x10 == 0)) {
            printf(" \n");
        }
        printf("%02x ", buf[i]);
    }
    printf(" \n");
}
#endif

#if 1
int puts(const char *out)
{
    return printf("%s\r\n", out);
}
#endif


void delay_2ms(int cnt)
{
    int count;
    for (int i = 0; i < cnt; i++) {
        if (my_mdelay) {
            my_mdelay(2);
        } else {
            count = 110 * 50;
            while (count--) {
                __asm__ volatile("nop");
                __asm__ volatile("nop");
                __asm__ volatile("nop");
            }
        }
    }

}


static void delay_nop(int cnt)
{
    while (cnt--) {
        __asm__ volatile("nop");
    }
}

static void ui_flash_handler(void)
{
    if (p_ex_api && p_ex_api->printf) {
        p_ex_api->printf("@");
    }
}

/* 布局按 320 行高编写，屏更矮时等比缩小，避免 DBI 的 ystart/yend 越界(如 320x240) */
static int ui_layout_y(int y, int height)
{
    return (height >= 320) ? y : y * height / 320;
}

static void ui_disp(UPDATA_STATUS st, u32 param);
/***************************************************
                    屏初始化
***************************************************/
void lcd_screen_init(void *arg)
{
    struct lcd_info info = {0};
    __this->lcd = lcd_get_hdl();
    ASSERT(__this->lcd);
    if (__this->lcd->power_ctrl) {
        __this->lcd->power_ctrl(true);
    }
    if (__this->lcd->init) {
        __this->lcd->init(arg);
    }
    if (__this->lcd->get_screen_info) {
        __this->lcd->get_screen_info(&info);
    }
    if (__this->lcd->clear_screen) {
        __this->lcd->clear_screen(0x000000, 0, info.width - 1, 0, info.height - 1);
    }
    if (__this->lcd->backlight_ctrl) {
        __this->lcd->backlight_ctrl(100);
    }
    if (__this->lcd->buffer_malloc) {
        u8 *buf = NULL;
        u32 len;
        __this->lcd->buffer_malloc(&buf, &len);
        ui_buffer_init(buf, len, &info);
    }

    printf("%s succ!!!\n", __func__);


#if 0
    u32 color_tab[] = {0xff0000, 0x00ff00, 0x0000ff, 0xffff00, 0xff00ff, 0x00ffff};
    int color_index = 0;
    while (1) {

        __this->lcd->clear_screen(color_tab[color_index++], 0, info.width - 1, 0, info.height - 1);
        if (color_index == sizeof(color_tab) / sizeof(color_tab[0])) {
            color_index = 0;
        }
        my_mdelay(1000);
        wdt_clear();
    }
#endif
}


extern u8 update_text_buf[10][20];
#define DRAW_POINT_MAX  10

static enum FILE_ENCODE file_encoding_detect()
{
    u8 str[3 + 1] = {0};
    memcpy(str, (const char *)"升", sizeof((const char *)"升"));

    if (strlen((const char *)str) == 3) {
        if ((str[0] == 0xe5) && (str[1] == 0x8d) && (str[2] == 0x87)) {
            return FILE_ENCODE_UTF8;
        }
    } else if (strlen((const char *)str) == 2) {
        if ((str[0] == 0xc9) && (str[1] == 0xfd)) {
            return FILE_ENCODE_GBK;
        }
    } else {
        return FILE_ENCODE_UNKNOWN;
    }

    return FILE_ENCODE_UNKNOWN;
}

static void ui_disp(UPDATA_STATUS st, u32 param)
{
    printf("[%s] st : %d, param : %d\n", __FUNCTION__, st, param);
    /* return; */

    struct lcd_info info = {0};
    __this->lcd = lcd_get_hdl();
    if (__this->lcd && __this->lcd->get_screen_info) {
        __this->lcd->get_screen_info(&info);
        ASSERT(info.width * info.height);
    }

    /* printf("info.width = %d, info.height = %d\n", info.width, info.height); */

    /* 圆环半径取短边一半：方形/竖屏不变，横屏(如 320x240)也能整环落在屏内 */
    int ring_r = (info.width < info.height ? info.width : info.height) / 2;

    static u8 last_status = 0;
    int text_x, text_y, text_width, text_height;
    u8 str_buf[32] = {0};
    int i = 0;
    u8 need_frame = 0;
    enum FILE_ENCODE file_encode = file_encoding_detect();
    /* printf("file_encode : %d\n", file_encode); */
    ASSERT(file_encode != FILE_ENCODE_UNKNOWN, ", unknow encode, file_encode : %d\n", file_encode);

    /* 整帧屏(MIPI 视频模式)一次 UI 更新只在后台 buffer 上绘制、结束时整帧推送一次，
    ** 避免屏扫到绘制中的显存；分块屏这里为空操作，仍按块局部推送。 */
    need_frame = (st == UPDATE_PROCESS) || (st == UPDATE_START) ||
                 (st == EX_API_UPDATE_TIPS_WAIT_CONN) ||
                 (st == EX_API_UPDATE_TIPS_WAIT_UPDATE) ||
                 (st == EX_API_UPDATE_TIPS_WAIT_START_UPDATE) ||
                 (st == EX_API_UPDATE_TIPS_UPDATEING);
    if (need_frame) {
        disp_frame_begin();
    }

    switch (st) {
    case UPDATE_PROCESS:
        printf("UPDATE_PROCESS.\n");
        draw_ring(info.width / 2, info.height / 2, ring_r, 0x07e0, param / 100);
        break;

    case UPDATE_START:
        printf("UPDATE_START.param:%d\n", param);
        if (param == 0) {
            ui_draw_rect(0, 0, info.width, info.height, 0x0000);
            draw_ring(info.width / 2, info.height / 2, ring_r, 0x07e0, 0);
        } else if (param == 1) {
            ui_draw_rect(0, 0, info.width, info.height, 0);
            get_text_rect(file_encode, &update_text_buf[7][0], strlen(&update_text_buf[7][0]), &text_width, &text_height);
            text_x = info.width / 2 - text_width / 2;
            text_x = (text_x < 0) ? 0 : text_x;
            text_y = info.height / 2 - text_height / 2;
            ui_draw_text(file_encode, text_x, text_y, text_width, text_height, 0xffff, &update_text_buf[7][0], strlen(&update_text_buf[7][0]));

        } else if (param == 2) {
            ui_draw_rect(0, 0, info.width, info.height, 0);
            get_text_rect(file_encode, &update_text_buf[8][0], strlen(&update_text_buf[8][0]), &text_width, &text_height);
            text_x = info.width / 2 - text_width / 2;
            text_x = (text_x < 0) ? 0 : text_x;
            text_y = info.height / 2 - text_height / 2;
            ui_draw_text(file_encode, text_x, text_y, text_width, text_height, 0xffff, &update_text_buf[8][0], strlen(&update_text_buf[8][0]));

        }
        break;


    case UPDATE_STOP:
        printf("UPDATE_STOP.\n");
        if (param == UPDATE_ERR_NONE) {

        } else {
            printf("error code:0x%x\n", param);
        }
        break;
    case EX_API_UPDATE_TIPS_WAIT_CONN:
        if ((!user_api_param.progress_bar) || (last_status != st)) {
            ui_draw_rect(0, 0, info.width, info.height, 0);
        }

        printf("EX_API_UPDATE_TIPS_WAIT_CONN\n");
        printf("ADDR:%X:%X:%X:%X:%X:%X", user_api_param.addr[0], user_api_param.addr[1], user_api_param.addr[2], user_api_param.addr[3], user_api_param.addr[4], user_api_param.addr[5]);
        memcpy(&user_api_param, param, sizeof(struct _user_api_param_t));

        get_text_rect(file_encode, &update_text_buf[0][0], strlen(&update_text_buf[0][0]), &text_width, &text_height);
        text_x = info.width / 2 - text_width / 2;
        ui_draw_text(file_encode, text_x, ui_layout_y(100, info.height), text_width, text_height, 0xffff, &update_text_buf[0][0], strlen(&update_text_buf[0][0]));

        memcpy(str_buf, &update_text_buf[4][0], strlen(&update_text_buf[4][0]));
        bt_addr_to_str(&str_buf[strlen(str_buf)], user_api_param.addr);

//		printf("str_buf[%d]",strlen(str_buf));
//		put_buf(str_buf,strlen(str_buf));
        get_text_rect(file_encode, str_buf, strlen(str_buf), &text_width, &text_height);
        text_x = info.width / 2 - text_width / 2;
        ui_draw_text(file_encode, text_x, ui_layout_y(160, info.height), text_width, text_height, 0xffff, str_buf, strlen(str_buf));

        for (i = 0; i < user_api_param.progress_bar; i++) {
            get_text_rect(file_encode, &update_text_buf[6][0], strlen(&update_text_buf[6][0]), &text_width, &text_height);
            ui_draw_text(file_encode, 50 + (text_width + 5) * i, ui_layout_y(220, info.height), text_width, text_height, 0xffff, &update_text_buf[6][0], strlen(&update_text_buf[6][0]));
        }

        break;
    case EX_API_UPDATE_TIPS_WAIT_UPDATE:
        if ((!user_api_param.progress_bar) || (last_status != st)) {
            ui_draw_rect(0, 0, info.width, info.height, 0);
        }
        printf("EX_API_UPDATE_TIPS_WAIT_UPDATE\n");
        memcpy(&user_api_param, param, sizeof(struct _user_api_param_t));

        get_text_rect(file_encode, &update_text_buf[1][0], strlen(&update_text_buf[1][0]), &text_width, &text_height);
        text_x = info.width / 2 - text_width / 2;
        ui_draw_text(file_encode, text_x, ui_layout_y(100, info.height), text_width, text_height, 0xffff, &update_text_buf[1][0], strlen(&update_text_buf[1][0]));

        memcpy(str_buf, &update_text_buf[4][0], strlen(&update_text_buf[4][0]));
        bt_addr_to_str(&str_buf[strlen(str_buf)], user_api_param.addr);

        get_text_rect(file_encode, str_buf, strlen(str_buf), &text_width, &text_height);
        text_x = info.width / 2 - text_width / 2;
        ui_draw_text(file_encode, text_x, ui_layout_y(160, info.height), text_width, text_height, 0xffff, str_buf, strlen(str_buf));
        for (i = 0; i < user_api_param.progress_bar; i++) {
            get_text_rect(file_encode, &update_text_buf[6][0], strlen(&update_text_buf[6][0]), &text_width, &text_height);
            ui_draw_text(file_encode, 50 + (text_width + 5) * i, ui_layout_y(220, info.height), text_width, text_height, 0xffff, &update_text_buf[6][0], strlen(&update_text_buf[6][0]));
        }
        break;
    case EX_API_UPDATE_TIPS_WAIT_START_UPDATE:
        if ((!user_api_param.progress_bar) || (last_status != st)) {
            ui_draw_rect(0, 0, info.width, info.height, 0);
        }
        printf("EX_API_UPDATE_TIPS_WAIT_START_UPDATE\n");
        memcpy(&user_api_param, param, sizeof(struct _user_api_param_t));

        get_text_rect(file_encode, &update_text_buf[2][0], strlen(&update_text_buf[2][0]), &text_width, &text_height);
        text_x = info.width / 2 - text_width / 2;
        ui_draw_text(file_encode, text_x, ui_layout_y(80, info.height), text_width, text_height, 0xffff, &update_text_buf[2][0], strlen(&update_text_buf[2][0]));

        get_text_rect(file_encode, &update_text_buf[3][0], strlen(&update_text_buf[3][0]), &text_width, &text_height);
        text_x = info.width / 2 - text_width / 2;
        ui_draw_text(file_encode, text_x, ui_layout_y(140, info.height), text_width, text_height, 0xffff, &update_text_buf[3][0], strlen(&update_text_buf[3][0]));
        memcpy(str_buf, &update_text_buf[4][0], strlen(&update_text_buf[4][0]));
        bt_addr_to_str(&str_buf[strlen(str_buf)], user_api_param.addr);

        //put_buf(str_buf,strlen(str_buf));
        get_text_rect(file_encode, str_buf, strlen(str_buf), &text_width, &text_height);
        text_x = info.width / 2 - text_width / 2;
        ui_draw_text(file_encode, text_x, ui_layout_y(200, info.height), text_width, text_height, 0xffff, str_buf, strlen(str_buf));

        for (i = 0; i < user_api_param.progress_bar; i++) {
            get_text_rect(file_encode, &update_text_buf[6][0], strlen(&update_text_buf[6][0]), &text_width, &text_height);
            ui_draw_text(file_encode, 50 + (text_width + 5) * i, ui_layout_y(260, info.height), text_width, text_height, 0xffff, &update_text_buf[6][0], strlen(&update_text_buf[6][0]));
        }
        break;
    case EX_API_UPDATE_TIPS_UPDATEING:
        printf("EX_API_UPDATE_TIPS_UPDATEING\n");
        memcpy(&user_api_param, param, sizeof(struct _user_api_param_t));
        if ((last_status != st)) {
            ui_draw_rect(0, 0, info.width, info.height, 0);

            get_text_rect(file_encode, &update_text_buf[9][0], strlen(&update_text_buf[9][0]), &text_width, &text_height);
            text_x = info.width / 2 - text_width / 2;
            ui_draw_text(file_encode, text_x, ui_layout_y(100, info.height), text_width, text_height, 0xffff, &update_text_buf[9][0], strlen(&update_text_buf[9][0]));
            memcpy(str_buf, &update_text_buf[4][0], strlen(&update_text_buf[4][0]));
            bt_addr_to_str(&str_buf[strlen(str_buf)], user_api_param.addr);

            put_buf(str_buf, strlen(str_buf));
            get_text_rect(file_encode, str_buf, strlen(str_buf), &text_width, &text_height);
            text_x = info.width / 2 - text_width / 2;
            ui_draw_text(file_encode, text_x, ui_layout_y(160, info.height), text_width, text_height, 0xffff, str_buf, strlen(str_buf));
//            get_text_rect(&update_text_buf[6][0],strlen(&update_text_buf[6][0]), &text_width, &text_height);
//            for(int point = 0;point<DRAW_POINT_MAX;point++){
//                ui_draw_text(file_encode, 100 + (text_width+4) * point,320,text_width,text_height,0xffff,&update_text_buf[6][0],strlen(&update_text_buf[6][0]));
//            }
        }
        //printf("%x %x %x %x",update_text_buf[9][0],update_text_buf[9][1],update_text_buf[9][2],update_text_buf[9][3]);

        int count = user_api_param.progress_bar % (2 * DRAW_POINT_MAX);


        get_text_rect(file_encode, &update_text_buf[6][0], strlen(&update_text_buf[6][0]), &text_width, &text_height);
        if (count % 2 == 1) {
            ui_draw_text(file_encode, 50 + (text_width + 5) * count / 2, ui_layout_y(220, info.height), text_width, text_height, 0xffff, &update_text_buf[6][0], strlen(&update_text_buf[6][0]));
        } else {
            ui_draw_rect(50 + (text_width + 5) * count / 2, ui_layout_y(220, info.height), text_width, text_height, 0);
        }

    default:

        break;
    }

    if (need_frame) {
        disp_frame_end();
    }
    last_status = st;
}
extern void wdt_clear(void);
extern void wdt_disable();
extern int bss_begin, bss_end, bss_size;
void board_init();
static void ex_api_register(ex_api_t *api)
{
    p_ex_api = api; // must be initialized first!!! printf function requires this variable.
    /* wdt_disable(); */

    /* 回调必须在 board_init() 之前注入：PSRAM/LCD 初始化期间驱动时序
    ** 直接调用 ex_api->mdelay 做真实延时，delay_2ms 走 my_mdelay */
    if (api->irq_disable) {
        my_irq_disable = api->irq_disable;
    }

    if (api->irq_enable) {
        my_irq_enable = api->irq_enable;
    }

    if (api->mdelay) {
        my_mdelay = api->mdelay;
    }

    board_init();

    /* printf("bss_begin :0x%x, bss_size : 0x%x\n", _bss_begin, _bss_size); */
    //p_ex_api->printf("bss_begin :0x%x, bss_size : 0x%x\n", _bss_begin, _bss_size);

    //memset((void *)_bss_begin, 0, (int)_bss_size);

    //printf("[%s] 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x\n", __FUNCTION__, api->printf, api->put_buf, api->sys_timer_add, api->sys_timeout_add, api->sys_timer_del, api->irq_disable, api->irq_enable, api->mdelay, api->request_irq_func);

    extern const struct ui_devices_cfg ui_cfg_data;
    lcd_screen_init(&ui_cfg_data);



#if 0 // ota ui test
    ui_disp(UPDATE_START, 0);
    for (int percent = 0; percent <= 100; percent++) {
        ui_disp(UPDATE_PROCESS, percent * 100);
        my_mdelay(100);
        wdt_clear();
    }
    ui_disp(UPDATE_STOP, 0);
#endif

#if 0
    int second = 0;
    while (1) {
        my_mdelay(1000);
        wdt_clear();
    }
    //draw_ring(160, 160, 160, 0x07e0, 100);
#endif
};

__attribute__((section(".api_tab"), used))
static  const user_api_t user_api_ins = {
    .magic = {'E', 'X', 'A', 'P',},
    .ex_api_reg_hdl = ex_api_register,
    .ui_disp_hdl = ui_disp,
};


