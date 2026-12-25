#include "app_config.h"
#include "system/includes.h"
#include "gpio.h"
#include "ui/ui_api.h"
#include "clock_manager/clock_manager.h"
#include "perf_counter/perf_counter.h"


#if (defined CONFIG_LVGL_UI_ENABLE && CONFIG_LVGL_UI_ENABLE)
#include "ui_core.h"
#define TP_TASK_NAME                 "touch_task" ///< 触摸面板任务名
#endif

#if TCFG_TOUCH_PANEL_ENABLE
#if TCFG_TP_CST3530_ENABLE//CST3530_UPGRADE==1


/* 触摸走硬件 IIC: TCFG_TP_PIN_IIC_CH 直接就是硬件 IIC 通道号,
 * 配置表取 hw_iic_cfg_const[TCFG_TP_PIN_IIC_CH] (见 board 的 device_config.c)。 */
#define _IIC_USE_HW
#include "iic_api.h"
#include "ui/lcd/lcd_drive.h"

#define LOG_TAG "[TP]"
#define PRINTF(format, ...)         printf(format, ## __VA_ARGS__)
#if 0
#define log_info(format, ...)       PRINTF(LOG_TAG "info:"  format, ## __VA_ARGS__)
#define log_debug(format, ...)       PRINTF(LOG_TAG "debug:" format, ## __VA_ARGS__)
#define log_error(format, ...)       PRINTF(LOG_TAG "error:" format, ## __VA_ARGS__)
#else
#define log_info(format, ...)       //PRINTF(LOG_TAG "info:"  format, ## __VA_ARGS__)
#define log_debug(format, ...)
#define log_error(format, ...)       PRINTF(LOG_TAG "error:" format, ## __VA_ARGS__)
#endif

#define abs(x)  __builtin_abs(x)//((x)>0?(x):-(x) )

// 触摸信息配置
#define Y_MIRROR  		1
#define X_MIRROR  		1
#define VK_X      		480
#define VK_Y            854
#define TP_FPS			60

#define VK_MIN			(VK_X < VK_Y ? VK_X : VK_Y)
#define VK_MAX			(VK_X > VK_Y ? VK_X : VK_Y)

// 滑屏阈值
#define VK_X_MOVE      	(VK_MIN/5)
#define VK_Y_MOVE   	(VK_MIN/5)
#define VK_X_Y_DIFF    	(VK_MIN/10)
#if defined TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE
#define SINGLE_SLIDING  (10)            //保证只有一个方向滑动阈值
#endif

// 惯性阈值
#define ENERGY_XDISTANCE	4//(VK_MIN/30)
#define ENERGY_YDISTANCE	4//(VK_MIN/30)

#define ENERGY_NUM			3 //取最后n次中最大差值
#define ENERGY_T_MS			(1000000/TP_FPS/1000)

// reset gpio
#define CST3530_RESET_H() gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_OUTPUT_HIGH)
#define CST3530_RESET_L() gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_OUTPUT_LOW)

// iic
#define CST3530_IIC_DELAY   1
#define CST3530_IIC_ADDR  	0x46
#define	SLAVE_DEV_ADDR		(0x15) //固有，不可配置，用于 chipID 读取，固件烧录操作

#define PER_LEN				512
#define CST3530_UPGRADE_ADD (0x6A) /* 7-bit i2c addr */
#define HYN_I2C_ADDR 		0x58 /* 7-bit i2c addr */

#define I2C_MASTER_CI2C0 	0
#define i2c_t 				uint8_t

typedef enum {
    TP_RUN_STEP_STOP = 0,
    TP_RUN_STEP_INIT,
    TP_RUN_STEP_RUN_IDLE,
    TP_RUN_STEP_RUN,
} TP_RUN_STEP_E;

// iic
typedef struct {
    u8 init;
    hw_iic_dev iic_hdl;
} ft_param;

// 惯性
struct touch_kinetic_energy {
    u16 x;
    u16 y;
};

static struct touch_kinetic_energy tke[ENERGY_NUM]; // 惯性

static volatile TP_RUN_STEP_E tp_step = TP_RUN_STEP_STOP;
static u8 tp_last_staus = ELM_EVENT_TOUCH_UP;	// 状态记录
static int tp_down_cnt = 0; // 长按计数
static bool touch_flag = 0; // 触摸标记
static OS_SEM touch_sem; // 触摸中断post

static ft_param module_param = {
#ifdef TCFG_TP_PIN_IIC_CH
    .iic_hdl = TCFG_TP_PIN_IIC_CH,
#else
    .iic_hdl = 0,
#endif
}; // iic
#define __this   (&module_param)

#if CONFIG_LVGL_UI_ENABLE
struct point {
    int x;
    int y;
};
typedef struct {
    struct point point;
    int state;
} lv_touch_data_t;
static lv_touch_data_t g_touch_data;

#define LV_INDEV_STATE_PR  0
#define LV_INDEV_STATE_REL 1
static int vk_state = LV_INDEV_STATE_REL;

#endif /* #if CONFIG_LVGL_UI_ENABLE */


static void cst3530_reset();

static void ctp_delay_us(unsigned int time)
{
    udelay(time);
}
static void ctp_delay_ms(unsigned short time)
{
    if (time >= 10) {
        os_time_dly(time / 10 + 1);
    } else {
        mdelay(time);
    }
}

#if TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE
static void tp_port_wakeup_callback(P33_IO_WKUP_EDGE edge)
{
    log_info("tp_port_wakeup_callback\n");
    bool get_touch_switch_flag(void);
    if (get_screen_saver_status() && get_touch_switch_flag()) {
        ui_screen_recover(1);
        return;
    }
    if (!get_touch_switch_flag()) {
        log_debug("get_touch_switch_flag 0\n");
    }
}

static const struct _p33_io_wakeup_config tp_port = {
    .edge               = FALLING_EDGE,        //唤醒方式选择,可选：上升沿\下降沿\双边沿
    // .filter      		= PORT_FLT_16ms,
    .gpio               = TCFG_TP_INT_IO,     //唤醒口选择
    .callback			= tp_port_wakeup_callback,
};
#endif

/*------------------
 * tp中断配置
 * -----------------*/
static void tp_irq_callback(enum gpio_port port, u32 pin, enum gpio_irq_edge edge)
{
    log_debug("port%d.%d:%d-cb1\n", port, pin, edge);

    touch_flag = 1;
    os_sem_post(&touch_sem);
}

struct gpio_irq_config_st tp_int_irq_config = {
    .pin = NO_CONFIG_PORT,
    .irq_edge = PORT_IRQ_EDGE_FALL,
    .callback = tp_irq_callback,
    .irq_priority = 3,
};

void tp_irq_init(void)
{
    u8 port_x = TCFG_TP_INT_IO / IO_GROUP_NUM;
    u16 port_pin_x = BIT(TCFG_TP_INT_IO % IO_GROUP_NUM);
    tp_int_irq_config.pin =  port_pin_x;
    log_debug("[%s] port_x:%x, port_pin_x:%x", __func__, port_x, port_pin_x);
#if TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE
#if (!TP_POWER_DOWN_EN)
    p33_io_wakeup_port_init(&tp_port);
    p33_io_wakeup_enable(TCFG_TP_INT_IO, 1);
#endif
#endif
    gpio_set_mode(IO_PORT_SPILT(TCFG_TP_INT_IO), PORT_INPUT_PULLUP_10K);
    gpio_irq_config(port_x, &tp_int_irq_config);
}

void tp_irq_deinit(void)
{
    gpio_irq_deinit(IO_PORT_SPILT(TCFG_TP_INT_IO));
    gpio_set_mode(IO_PORT_SPILT(TCFG_TP_INT_IO), PORT_HIGHZ);
}

static void cst3530_reset()
{
    CST3530_RESET_H();
    log_debug("cst3530_reset_h\n");
    ctp_delay_ms(10);
    CST3530_RESET_L();
    log_debug("cst3530_reset_l\n");
    ctp_delay_ms(10);
    CST3530_RESET_H();
    log_debug("cst3530_reset_h\n");
    //ctp_delay_us(5000);//5ms
    ctp_delay_ms(10);
}

static void ctp_sleep_cst3530(void)
{
    system_iic_deinit(__this->iic_hdl);

#if (defined TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE) && TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE
    // gpio_set_mode(IO_PORT_SPILT(TCFG_TP_INT_IO), PORT_HIGHZ);
#else
    gpio_set_mode(IO_PORT_SPILT(TCFG_TP_INT_IO), PORT_HIGHZ);
#endif
    gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_HIGHZ);

    log_info("ctp_sleep_cst3530");
}

static void ctp_wakeup_cst3530(void)
{
    /* #ifdef  RESET_PIN_WAKEUP */
    cst3530_reset();
#if (defined TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE) && TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE
    // gpio_set_mode(IO_PORT_SPILT(TCFG_TP_INT_IO), PORT_INPUT_PULLUP_10K);
#else
    gpio_set_mode(IO_PORT_SPILT(TCFG_TP_INT_IO), PORT_INPUT_PULLUP_10K);
#endif
    system_iic_init(__this->iic_hdl, get_iic_config(__this->iic_hdl));
    /* #endif */
    /* #ifdef INT_PIN_WAKEUP */
    /*     bl_ts_int_wakeup(); */
    /* #endif */
    /* bl_ts_set_intmode(1);//开io中断 */
    log_info("ctp_wakeup_cst3530");
}


#if (!CONFIG_LVGL_UI_ENABLE)

static void tke_start(int x, int y)
{
    memcpy(&tke[0], &tke[1], sizeof(struct touch_kinetic_energy) * (ENERGY_NUM - 1));

    tke[ENERGY_NUM - 1].x = x;
    tke[ENERGY_NUM - 1].y = y;
    log_info("tke start %d, %d\n", x, y);
}

static void tke_stop(int x, int y, struct touch_event *up_t)
{
    struct touch_event t = {0};
    int tke_x = 0;
    int tke_y = 0;
    u8 xdir, ydir;

    for (int i = 0; i < (ENERGY_NUM - 1); i++) {
        if ((tke[i].x == 0xffff) || (tke[i].y == 0xffff)) {
            continue;
        }
        int tmp_x = (int)tke[i + 1].x - (int)tke[i].x;
        int tmp_y = (int)tke[i + 1].y - (int)tke[i].y;
        if (abs(tke_x) < abs(tmp_x)) {
            tke_x = tmp_x;
        }
        if (abs(tke_y) < abs(tmp_y)) {
            tke_y = tmp_y;
        }
        log_info("[%d], x:0x%x, y:0x%x", i, tke[i].x, tke[i].y);
        log_info("stke %d, %d\n", tke_x, tke_y);
    }
    log_info("stke end %d, %d\n", tke_x, tke_y);

    if (((abs(tke_x) >= ENERGY_XDISTANCE) || abs(tke_y) >= ENERGY_YDISTANCE)) {
        up_t->has_energy = 1;
        ui_touch_msg_post(up_t);

        if (abs(tke_x) < ENERGY_XDISTANCE) {
            tke_x = 0;
        }
        if (abs(tke_y) < ENERGY_YDISTANCE) {
            tke_y = 0;
        }
        xdir = (tke_x < 0) ? 1 : 2;
        ydir = (tke_y < 0) ? 1 : 2;
        /* printf("xdir %d, ydir %d\n", xdir, ydir); */

        t.event = ELM_EVENT_TOUCH_ENERGY;
        t.x = (tke_x << 16) | (ENERGY_T_MS & 0xffff);
        t.y = (tke_y << 16) | (ydir << 8) | (xdir & 0xff);
        ui_touch_msg_post(&t);

        /* printf("tke out %d, %d, %d, %d, %d\n", (t.x & 0xffff), (t.x >> 16), (t.y >> 16), (t.y & 0xff), (t.y >> 8) & 0xff); */

    } else {
        //在这里发送up消息，因为没有惯性，所以直接发送
        ui_touch_msg_post(up_t);
    }

    memset(&tke, 0xff, sizeof(tke));

}


static void tpd_down(int raw_x, int raw_y, int x, int y, int p)
{
    struct touch_event t;
    static int first_x = 0;
    static int first_y = 0;
    static u8 move_flag = 0;

    if (x < 0) {
        x = 0;
    }
    if (x > (VK_X - 1)) {
        x = VK_X - 1;
    }
    if (y < 0) {
        y = 0;
    }
    if (y > (VK_Y - 1)) {
        y = VK_Y - 1;
    }
#if Y_MIRROR
    x = VK_X - x - 1;
#endif

#if X_MIRROR
    y = VK_Y - y - 1;
#endif

    if ((tp_last_staus == ELM_EVENT_TOUCH_DOWN) && (x == first_x) && (y == first_y)) {
        tp_down_cnt++;
        if (tp_down_cnt < 30) {
            return;
        }
        tp_last_staus = ELM_EVENT_TOUCH_HOLD;
        tp_down_cnt = 0;

        t.event = tp_last_staus;
        t.x = x;
        t.y = y;
        ui_touch_msg_post(&t);
        return;
    }

    log_info("D[%4d %4d %4d]\n", x, y, p);
    if (tp_last_staus != ELM_EVENT_TOUCH_UP) {
        int x_move = abs(x - first_x);
        int y_move = abs(y - first_y);

        if (!move_flag && (x_move >= VK_X_MOVE || y_move >= VK_Y_MOVE) && (abs(x_move - y_move) >= VK_X_Y_DIFF)) {
            if (x_move > y_move) {
                if (x > first_x) {
#if TCFG_COLOR_SCREEN_CHARGING_CASE_ENABLE
                    if (y_move < SINGLE_SLIDING) {
                        tp_last_staus = ELM_EVENT_TOUCH_R_MOVE;
                    }
#else
                    tp_last_staus = ELM_EVENT_TOUCH_R_MOVE;
#endif
                } else {
                    tp_last_staus = ELM_EVENT_TOUCH_L_MOVE;
                }

            } else {

                if (y > first_y) {
                    tp_last_staus = ELM_EVENT_TOUCH_D_MOVE;
                } else {
                    tp_last_staus = ELM_EVENT_TOUCH_U_MOVE;
                }
            }
            move_flag = 1;
        } else {
            if ((x == first_x) && (y == first_y)) {
                return;
            }
            tp_last_staus = ELM_EVENT_TOUCH_MOVE;
            /* return; */
        }
        /* tp_last_staus = ELM_EVENT_TOUCH_HOLD; */
        tke_start(x, y);
    } else {
        tp_last_staus = ELM_EVENT_TOUCH_DOWN;
        first_x = x;
        first_y = y;
        move_flag = 0;
        tke_start(x, y);
    }

    t.event = tp_last_staus;
    t.x = x;
    t.y = y;
    ui_touch_msg_post(&t);
}



static void tpd_up(int raw_x, int raw_y, int x, int y, int p)
{
    struct touch_event t = {0};

    if (tp_last_staus == ELM_EVENT_TOUCH_UP) {
        return ; // 重复
    }

    if (x < 0) {
        x = 0;
    }
    if (x > (VK_X - 1)) {
        x = VK_X - 1;
    }
    if (y < 0) {
        y = 0;
    }
    if (y > (VK_Y - 1)) {
        y = VK_Y - 1;
    }

#if Y_MIRROR
    x = VK_X - x - 1;
#endif

#if X_MIRROR
    y = VK_Y - y - 1;
#endif

    log_info("U[%4d %4d %4d]\n", x, y, 0);
    tp_last_staus = ELM_EVENT_TOUCH_UP;
    tp_down_cnt = 0;
    t.event = tp_last_staus;
    t.x = x;
    t.y = y;

    //不在这里发送up消息，在tke_stop里面!!!
    /* ui_touch_msg_post(&t); */

    tke_stop(x, y, &t);

}

static bool cst3530_read(void)
{
    unsigned char buf[10];
    buf[0] = 0xd0;
    buf[1] = 0x07;
    buf[2] = 0x00;
    buf[3] = 0x00;
    system_iic_write_nbytes(__this->iic_hdl, HYN_I2C_ADDR, NULL, 0, &buf[0], 4);

    system_iic_read_nbytes(__this->iic_hdl, HYN_I2C_ADDR, NULL, 0, &buf[0], 10);
    int point_x = buf[4] | ((buf[7] & 0x0F) << 8);
    int point_y = buf[5] | ((buf[7] & 0xF0) << 4);
    if (buf[8] == 0x20) {
        tpd_down(0, 0, point_x, point_y, 0);
    } else {
        tpd_up(0, 0, point_x, point_y, 0);
    }

    buf[0] = 0xd0;
    buf[1] = 0x00;
    buf[2] = 0x02;
    buf[3] = 0xab;
    system_iic_write_nbytes(__this->iic_hdl, HYN_I2C_ADDR, NULL, 0, &buf[0], 4);

    return true;
}
#endif

#if CONFIG_LVGL_UI_ENABLE
void get_touch_x_y_status(int32_t *x, int32_t *y, uint8_t *status)
{
    *x = g_touch_data.point.x;
    *y = g_touch_data.point.y;
    *status = g_touch_data.state;
}

static bool cst3530_lvgl_read(lv_touch_data_t *data)
{
    unsigned irq_state;
    unsigned char buf[10];
    int update = 0;
    static int x_last, y_last;

    buf[0] = 0xd0;
    buf[1] = 0x07;
    buf[2] = 0x00;
    buf[3] = 0x00;
    system_iic_write_nbytes(__this->iic_hdl, HYN_I2C_ADDR, NULL, 0, &buf[0], 4);

    system_iic_read_nbytes(__this->iic_hdl, HYN_I2C_ADDR, NULL, 0, &buf[0], 10);
    data->point.x = buf[4] | ((buf[7] & 0x0F) << 8);
    data->point.y = buf[5] | ((buf[7] & 0xF0) << 4);
    x_last = data->point.x;
    y_last = data->point.y;
    data->state = (buf[8] == 0x20) ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
    log_debug("finger:%d, (%d, %d), %s\n", buf[0], data->point.x, data->point.y, (data->state == LV_INDEV_STATE_PR) ? "pressed" : "released");
    if ((data->point.x == VK_X) && (data->point.y == VK_Y)) {
        vk_state = data->state;
    }

    buf[0] = 0xd0;
    buf[1] = 0x00;
    buf[2] = 0x02;
    buf[3] = 0xab;
    system_iic_write_nbytes(__this->iic_hdl, HYN_I2C_ADDR, NULL, 0, &buf[0], 4);

    return false; /* no more data to read */
}

static void cst3530_get_touch_xy(void)
{
    if (!touch_flag) {
        return ;
    }

    touch_flag = 0;

    lv_touch_data_t touch_data;
    cst3530_lvgl_read(&touch_data);

    struct lcd_info lcdinfo = {0};
    lcd_drv_get_info(&lcdinfo);

    /* 屏在 lcd 驱动里配了 .rotate = LCD_ROTATE_90, LVGL 的逻辑坐标是横屏 854x480,
     * 而 TP 上报的是屏的物理坐标 480x854(竖屏)。lcd 侧 LCD_ROTATE_90 的映射是
     *     物理x = (逻辑h-1) - 逻辑y,  物理y = 逻辑x
     * 反解出逻辑坐标: 逻辑x = 物理y, 逻辑y = (逻辑h-1) - 物理x。
     * 不转的话横向滑动会变成纵向、点击位置整体错位。
     * 若屏改回不旋转, 把下面这段和 LCD_ROTATE_90 一起去掉。 */
    if (lcdinfo.rotate == LCD_ROTATE_90) {
        int32_t raw_x = touch_data.point.x;
        int32_t raw_y = touch_data.point.y;
        g_touch_data.point.x = raw_y;
        g_touch_data.point.y = (VK_X - 1) - raw_x;   /* VK_X = 旋转前的物理宽度 480 = 旋转后的逻辑高度 */
    } else if (lcdinfo.rotate == LCD_ROTATE_270) {
        int32_t raw_x = touch_data.point.x;
        int32_t raw_y = touch_data.point.y;
        g_touch_data.point.x = (VK_Y - 1) - raw_y;
        g_touch_data.point.y = raw_x;   /* VK_X = 旋转前的物理宽度 480 = 旋转后的逻辑高度 */
    } else {
        g_touch_data.point.x = touch_data.point.x;
        g_touch_data.point.y = touch_data.point.y;
    }


    g_touch_data.state = (touch_data.state == LV_INDEV_STATE_PR) ? 1 : 0;
}


__attribute__((weak)) int lcd_touch_interrupt_event(const char *tp_task_name, u16 x, u16 y, u8 status)
{
    log_info("Please implement this function to post coordinate data to UI!");
    return 0;
}
#endif /* #if CONFIG_LVGL_UI_ENABLE */


static void cst3530_hw_init(void)
{
    memset(&tke, 0xff, sizeof(tke));

    log_info("cst3530 init...\n");
    system_iic_init(__this->iic_hdl, get_iic_config(__this->iic_hdl));
    log_debug("[%s] iic_init ret:%d", __func__, ret);

    cst3530_reset();
    ctp_delay_ms(100);
}

static void touch_interupt_task(void *p)
{
    int sem_timeout = 0;

    cst3530_hw_init();

    os_sem_create(&touch_sem, 0);
    tp_irq_init();

    while (1) {
        tp_step = TP_RUN_STEP_RUN_IDLE;
        os_sem_pend(&touch_sem, sem_timeout);
        tp_step = TP_RUN_STEP_RUN;

#if CONFIG_LVGL_UI_ENABLE
        cst3530_get_touch_xy(); //每次都读出触摸坐标，防止延迟读取读的是旧坐标

        if (lcd_touch_interrupt_event(TP_TASK_NAME, g_touch_data.point.x, g_touch_data.point.y, g_touch_data.state)) { //UI线程跑得慢，触摸事件处理不过来
            sem_timeout = 2; //按压坐标可丢失，抬起事件不可丢失，特意延后20ms再次读取坐标推送事件
            continue;
        }

        sem_timeout = 0;

#else /* #if CONFIG_LVGL_UI_ENABLE */

        if (touch_flag) {
            touch_flag = 0;
            cst3530_read();
        }
#endif /* #if CONFIG_LVGL_UI_ENABLE */

    }
}



void ctp_enter_sleep(void)
{
    ctp_sleep_cst3530();
}
void ctp_exit_sleep(void)
{
    ctp_wakeup_cst3530();
}

void cst3530_wait_init()
{
    while (tp_step == TP_RUN_STEP_INIT) {
        os_time_dly(1);
    }
}

void cst3530_init()
{
    tp_step = TP_RUN_STEP_INIT;
    task_create(touch_interupt_task, NULL, "touch_task");
}

void cst3530_deinit()
{
    cst3530_wait_init();

    tp_irq_deinit();
    while (tp_step == TP_RUN_STEP_RUN) {
        os_time_dly(1);
    }
    int ret = task_kill("touch_task");
    ASSERT(!ret);
    os_sem_del(&touch_sem, OS_DEL_ALWAYS);
    system_iic_deinit(__this->iic_hdl);

    gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_HIGHZ);

    tp_step = TP_RUN_STEP_STOP;
}
static u8 tp_idle_query(void)
{
    return !tp_step;
}

#if (!TP_DOUBLE_CLICK_WAKEUP)
REGISTER_LP_TARGET(tp_lp_target) = {
    .name = "tp_cst3530",
    .is_idle = tp_idle_query,
};
#endif


#endif  //CST3530_COB==1

#endif



