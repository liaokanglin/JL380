/*
 * Privileged & confidential  All Rights/Copyright Reserved by FocalTech.
 *       ** Source code released bellows and hereby must be retained as
 * FocalTech's copyright and with the following disclaimer accepted by
 * Receiver.
 *
 * "THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO
 * EVENT SHALL THE FOCALTECH'S AND ITS AFFILIATES'DIRECTORS AND OFFICERS BE
 * LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
 * CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
 * SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE."
 */

/*****************************************************************************
*
*    The initial work you should do is to implement the i2c communication function based on your platform:
*  platform_i2c_write() and platform_i2c_read().
*
*    In your system, you should register a interrupt at initialization stage(The interrupt trigger mode is
* falling-edge mode), then interrupt handler will run while host detects the falling-edge of INT port.
*
*
*****************************************************************************/

/*****************************************************************************
* Included header files
*****************************************************************************/
/* #include "touch_panel/ft3x68/ft3x68.h" */
#include "ft3x68.h"
#if TCFG_TOUCH_PANEL_ENABLE && TCFG_TP_FT3X68_ENABLE

#if defined(TCFG_TP_PIN_IIC_CH) && (TCFG_TP_PIN_IIC_CH >= TCFG_IIC_OFFSET_SOFT)
#define _IIC_USE_SOFT
#else
#define _IIC_USE_HW
#endif
#include "iic_api.h"
#include "ui/lcd/lcd_drive.h"
#include "ui/lcd/ui_lowpower.h"
#if TCFG_TP_COMMON_EN
#include "tp_api.h"
#include "tp_drive.h"
#include "tp_i2c.h"
#define TP_UI_POST(e)  tp_common_post_event(e)
#else
#define TP_UI_POST(e)  ui_touch_msg_post(e)
#endif

#if (defined CONFIG_LVGL_UI_ENABLE && CONFIG_LVGL_UI_ENABLE)
#include "ui_core.h"
#define TP_TASK_NAME                 "touch_task" ///< 触摸面板任务名
#endif


#define LOG_TAG "[TP]"
#define PRINTF(format, ...)         printf(format, ## __VA_ARGS__)
#if 0
#define log_info(format, ...)       PRINTF(LOG_TAG "info:"  format, ## __VA_ARGS__)
#define log_debug(format, ...)       PRINTF(LOG_TAG "debug:" format, ## __VA_ARGS__)
#define log_error(format, ...)       PRINTF(LOG_TAG "error:" format, ## __VA_ARGS__)
#define FTS_INFO(fmt, ...)			//printf("[FTS/I]%s:"fmt"\n", __func__, ##__VA_ARGS__)
#define FTS_ERROR(fmt, ...)			//printf("[FTS/E]%s:"fmt"\n", __func__,  ##__VA_ARGS__)
#define FTS_DEBUG(fmt, ...)	   		//printf("[FTS/D]%s:"fmt"\n", __func__, ##__VA_ARGS__)


#else
#define log_info(format, ...)       //PRINTF(LOG_TAG "info:"  format, ## __VA_ARGS__)
#define log_debug(format, ...)
#define log_error(format, ...)       //PRINTF(LOG_TAG "error:" format, ## __VA_ARGS__)
#define FTS_INFO(fmt, ...)							//printf("[FTS/I]%s:"fmt"\n", __func__, ##__VA_ARGS__)
#define FTS_ERROR(fmt, ...)							//printf("[FTS/E]%s:"fmt"\n", __func__,  ##__VA_ARGS__)
#define FTS_DEBUG(fmt, ...)	    					//printf("[FTS/D]%s:"fmt"\n", __func__, ##__VA_ARGS__)


#endif

#define abs(x)  __builtin_abs(x)//((x)>0?(x):-(x) )



/*****************************************************************************
* Private constant and macro definitions using #define
*****************************************************************************/
#define FTS_CMD_START_DELAY                 		12
#define FTS_DEV_SLAVE_ADDR                    		(0x38<<1)
/* register address */
#define FTS_REG_WORKMODE                    		0x00
#define FTS_REG_WORKMODE_FACTORY_VALUE      		0x40
#define FTS_REG_WORKMODE_SCAN_VALUE					0xC0
#define FTS_REG_FLOW_WORK_CNT               		0x91
#define FTS_REG_POWER_MODE                  		0xA5
#define FTS_REG_GESTURE_EN                  		0xD0
#define FTS_REG_GESTURE_ENABLE              		0x01
#define FTS_REG_GESTURE_OUTPUT_ADDRESS      		0xD3

/*Max point numbers of gesture trace*/
#define MAX_POINTS_GESTURE_TRACE                	6
/*Length of gesture information*/
#define MAX_LEN_GESTURE_INFO            			(MAX_POINTS_GESTURE_TRACE * 4 + 2)

/*Max point numbers of touch trace*/
#define MAX_POINTS_TOUCH_TRACE                  	2
/*Length of touch information*/
#define MAX_LEN_TOUCH_INFO            			    (MAX_POINTS_TOUCH_TRACE * 6 + 2)

/*Max touch points that touch controller supports*/
#define	FTS_MAX_POINTS_SUPPORT						1

#define TP_FPS			60
#define TP_HOLD_MOVE_TOLERANCE	8	/*! HOLD 事件判定: 允许的抖动像素容差 */


#define VK_MIN			(VK_X < VK_Y ? VK_X : VK_Y)
#define VK_MAX			(VK_X > VK_Y ? VK_X : VK_Y)

// 滑屏阈值
/* #define VK_X_MOVE      	(VK_MIN/5) */
/* #define VK_Y_MOVE   	(VK_MIN/5) */
/* #define VK_X_Y_DIFF    	(VK_MIN/10) */

// 惯性阈值
/* #define ENERGY_XDISTANCE	4//(VK_MIN/30) */
/* #define ENERGY_YDISTANCE	4//(VK_MIN/30) */

#define ENERGY_NUM			3 //取最后n次中最大差值
#define ENERGY_T_MS			(1000000/TP_FPS/1000)

// reset gpio
#define CST816S_RESET_H() gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_OUTPUT_HIGH)
#define CST816S_RESET_L() gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_OUTPUT_LOW)

// iic
#define CST816S_IIC_DELAY   1
#define CST816S_IIC_ADDR  	0x46
#define	SLAVE_DEV_ADDR		(0x15) //固有，不可配置，用于 chipID 读取，固件烧录操作

#define PER_LEN				512
#define CST816S_UPGRADE_ADD (0x6A) /* 7-bit i2c addr */
#define HYN_I2C_ADDR 		0x15 /* 7-bit i2c addr */ //0x38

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
    /* u16 iic_delay; */
    hw_iic_dev iic_hdl;
} ft_param;

#if !TCFG_TP_COMMON_EN
// 惯性
struct touch_kinetic_energy {
    u16 x;
    u16 y;
};

static struct touch_kinetic_energy tke[ENERGY_NUM]; // 惯性

static volatile TP_RUN_STEP_E tp_step = TP_RUN_STEP_STOP;
/* static u8 tp_last_staus = ELM_EVENT_TOUCH_UP;	// 状态记录 */
/* static int tp_down_cnt = 0; // 长按计数 */
static bool touch_flag = 0; // 触摸标记
static OS_SEM touch_sem; // 触摸中断post

static ft_param module_param = {
#ifdef TCFG_TP_PIN_IIC_CH
#if (TCFG_TP_PIN_IIC_CH >= TCFG_IIC_OFFSET_SOFT)
    .iic_hdl = TCFG_TP_PIN_IIC_CH - TCFG_IIC_OFFSET_SOFT,
#else
    .iic_hdl = TCFG_TP_PIN_IIC_CH,
#endif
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

#endif /* #if CONFIG_LVGL_UI_ENABLE */
#endif /* !TCFG_TP_COMMON_EN */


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



/*****************************************************************************
* Private variables/functions
*****************************************************************************/
#if !TCFG_TP_COMMON_EN
static struct fts_ts_data _fts_data = {
    .suspended = 0,
    .gesture_support = FTS_GESTURE_EN,
    .esd_support = 1,
    /* .iic_hdl = 0, */
    .iic_delay = 70,
    .int_io_init = 0,
};

static int fts_gpio_interrupt_handler(void);
/*****************************************************************************
* Global variable or extern global variabls/functions
*****************************************************************************/
struct fts_ts_data *fts_data = &_fts_data;
void mdelay(u32 ms);
void delay(volatile u32 t);
/*delay, unit: millisecond */
void fts_msleep(unsigned long msec)
{
    ctp_delay_ms(msec);
}

/*****************************************************************************
  platform_tp_deal
*****************************************************************************/
void ctp_enter_sleep(void)
{
    fts_ts_suspend();
}
void ctp_exit_sleep(void)
{
    fts_ts_resume();
}

static u8 tp_last_staus = ELM_EVENT_TOUCH_UP;
static int tp_down_cnt = 0;
static int s_tp_last_x;
static int s_tp_last_y;
extern u8 get_screen_saver_status(void);
#ifndef abs
#define abs(x)  ((x)>0?(x):-(x) )
#endif



#define ENERGY_XDISTANCE	15
#define ENERGY_YDISTANCE	15
#define ENERGY_TIME			20 //ms
/* struct touch_kinetic_energy { */
/*     int t1; */
/*     int x1; */
/*     int y1; */

/*     int t2; */
/*     int x2; */
/*     int y2; */
/* }; */
/* static struct touch_kinetic_energy tke = {0}; */

static void touch_info_reset()
{
    tp_last_staus = ELM_EVENT_TOUCH_UP;
    tp_down_cnt = 0;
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
        TP_UI_POST(up_t);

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
        TP_UI_POST(&t);

        /* printf("tke out %d, %d, %d, %d, %d\n", (t.x & 0xffff), (t.x >> 16), (t.y >> 16), (t.y & 0xff), (t.y >> 8) & 0xff); */

    } else {
        //在这里发送up消息，因为没有惯性，所以直接发送
        TP_UI_POST(up_t);
    }

    memset(&tke, 0xff, sizeof(tke));

}
#endif


#endif /* !TCFG_TP_COMMON_EN */

struct touch_info {
    int y;
    int x;
    int p;
    int id;
    int count;
};
extern const int touch_move_fliter_distance ;
#if defined(TCFG_LCD_FLIP_ENABLE) && TCFG_LCD_FLIP_ENABLE
#define Y_MIRROR  1
#define X_MIRROR  1
#else
#define Y_MIRROR  0
#define X_MIRROR  0
#endif
#define SW_X_Y	  0
#define VK_Y      		466
#define VK_X      		466
#define VK_Y_MOVE   	100//227
#define VK_X_MOVE      	100//227
#define VK_X_Y_DIFF    	47
#define X_SINGLE_MOVE   0 //单次滑动距离上限阈值，用于过滤多点触摸时误发L/R_MOVE事件 0 关闭 ；阈值，根据tp实际情况调整
#define Y_SINGLE_MOVE   0 //y方向过滤
#define XY_MOVE_MIN		touch_move_fliter_distance //最少滑动像素

#if !TCFG_TP_COMMON_EN
#if (!CONFIG_LVGL_UI_ENABLE)
static void tpd_down(int raw_x, int raw_y, int x, int y, int p)
{
    struct touch_event t;
    static int first_x = 0;
    static int first_y = 0;
    static int last_x = 0;
    static int last_y = 0;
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

    s_tp_last_x = x;
    s_tp_last_y = y;

    /*
     * X、Y 在容差范围内视为未移动。
     * 若要求严格相等, 466 屏因采样抖动很难连续命中, 导致 HOLD 事件无法触发。
     */
    if ((tp_last_staus == ELM_EVENT_TOUCH_DOWN) &&
        (x >= first_x - TP_HOLD_MOVE_TOLERANCE && x <= first_x + TP_HOLD_MOVE_TOLERANCE) &&
        (y >= first_y - TP_HOLD_MOVE_TOLERANCE && y <= first_y + TP_HOLD_MOVE_TOLERANCE)) {
        tp_down_cnt++;
        if (tp_down_cnt < 30) {
            return;
        }
        tp_last_staus = ELM_EVENT_TOUCH_HOLD;
        tp_down_cnt = 0;

        t.event = tp_last_staus;
        t.x = x;
        t.y = y;
        TP_UI_POST(&t);
        return;
    }

    log_info("D[%4d %4d %4d]\n", x, y, p);
    if (tp_last_staus != ELM_EVENT_TOUCH_UP) {
        int x_move = abs(x - first_x);
        int y_move = abs(y - first_y);
        int x_single_move = abs(x - last_x);
        int y_single_move = abs(y - last_y);
        if ((x_move * x_move + y_move * y_move) <= (XY_MOVE_MIN * XY_MOVE_MIN))
            /* if((x_single_move*x_single_move+y_single_move*y_single_move)<=(XY_MOVE_MIN*XY_MOVE_MIN)) */
        {
            return;
        }
        last_x = x;
        last_y = y;
        if (!move_flag && (x_move >= VK_X_MOVE || y_move >= VK_Y_MOVE) && (abs(x_move - y_move) >= VK_X_Y_DIFF)) {
            if (x_move > y_move) {
                if (x > first_x) {
                    tp_last_staus = ELM_EVENT_TOUCH_R_MOVE;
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
        last_x  = x;
        last_y = y;
        move_flag = 0;
        tke_start(x, y);
    }

    t.event = tp_last_staus;
    t.x = x;
    t.y = y;
    TP_UI_POST(&t);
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
    /* TP_UI_POST(&t); */

    tke_stop(x, y, &t);

}

void tp_force_release(void)
{
    struct touch_event t = {0};

    if (tp_last_staus == ELM_EVENT_TOUCH_UP) {
        return;
    }
    if (get_screen_saver_status()) {
        return;
    }

    tp_last_staus = ELM_EVENT_TOUCH_UP;
    tp_down_cnt = 0;
    t.event = ELM_EVENT_TOUCH_UP;
    t.x = s_tp_last_x;
    t.y = s_tp_last_y;
    TP_UI_POST(&t);
    memset(tke, 0xff, sizeof(tke));
}
#endif





/*****************************************************************************
* reset chip
*****************************************************************************/
static int fts_hw_reset(uint8_t msec)
{
    /*firsty. set reset_pin low, and then delay 10ms*/
    gpio_write(TCFG_TP_RESET_IO, 0);
    fts_msleep(10);

    /*secondly. set reset_pin high, and then delay 200ms*/
    gpio_write(TCFG_TP_RESET_IO, 1);
    fts_msleep(msec);
    return 0;
}

/*****************************************************************************
* Initialize i2c
*****************************************************************************/
static int platform_i2c_init(void)
{
    /*Initialize I2C bus, you should implement it based on your platform*/
    /* iic_init(fts_data->iic_hdl); */
    return 0;
}

/*****************************************************************************
* Initialize reset pin
*****************************************************************************/
static int platform_reset_pin_cfg(void)
{
    /*Initialize reset_pin,  you should implement it based on your platform*/

    /*firstly,set the reset_pin to output mode*/
    /*secondly,set the reset_pin to low */
    if (TCFG_TP_RESET_IO == NO_CONFIG_PORT) {
        return -1;
    }
    /* gpio_set_hd0(TCFG_TP_RESET_IO, 1); //set_strengh 0x01 */
    gpio_hw_set_direction(IO_PORT_SPILT(TCFG_TP_RESET_IO), 0); //set dir_output
    return 0;
}

/*****************************************************************************
* Initialize gpio interrupt, and set trigger mode to falling edge.
*****************************************************************************/
static int platform_interrupt_gpio_init(void)
{
    /*Initialize gpio interrupt , and the corresponding interrupt function is fts_gpio_interrupt_handler,
    you should implement it based on your platform*/


    /*firstly,set int_pin to input mode with pull-up*/
    /*secondly,and set int_pin's trigger mode to falling edge trigger */
    if (TCFG_TP_INT_IO == NO_CONFIG_PORT) {
        return -1;
    }
    if (fts_data->int_io_init == 0) {
        /* port_edge_wkup_set_callback_by_index(1,   fts_gpio_interrupt_handler); // 序号需要和板级配置中的wk_param对应上 */
        fts_data->int_io_init = 1;
    } else {
        /* power_wakeup_index_enable(1, true);//中断使能 */
    }
    /* gpio_set_pull_up(TCFG_TP_INT_IO, 1); */
    /* gpio_set_die(TCFG_TP_INT_IO, 1); */
    return 0;
}

/*****************************************************************************
* TP power on
*****************************************************************************/
static void fts_power_on(void)
{
    /*refer to ic datasheet*/
    /* if (TCFG_TP_POWER_IO == NO_CONFIG_PORT) { */
    /* return ; */
    /* } */
    printf("fts power on\n");
    /* gpio_hw_direction_output(IO_PORT_SPILT(TCFG_TP_POWER_IO), 1); */
}

/*****************************************************************************
* Initialize timer and set to interrupt mode which period is 1 second
*****************************************************************************/
static int platform_interrupt_timer_init(void)
{

    /*Initialize timer and set to interrupt mode which period is 1 second,
    and the corresponding interrupt function is fts_timer_interrupt_handler,
    you should implement it based on your platform*/
    return 0;
}
/* ------------------------------------------------------------------------------------*/
//* @brief platform_i2c_write
/* ------------------------------------------------------------------------------------*/
int platform_i2c_write(u8 *buf, u16 len)
{
    u16 i = 0;
    iic_start(__this->iic_hdl);
    if (0 == iic_tx_byte(__this->iic_hdl, FTS_DEV_SLAVE_ADDR)) {
        iic_stop(__this->iic_hdl);
        FTS_ERROR("%s tx slave_addr error\n", __func__);
        return -1;
    }

    for (i = 0; i < len; i++) {
        /* delay(fts_data ->iic_delay); */
        delay(70);
        if (0 == iic_tx_byte(__this->iic_hdl, buf[i])) {
            iic_stop(__this->iic_hdl);
            FTS_ERROR("%s tx buf error\n", __func__);
            return -2;
        }
    }
    iic_stop(__this->iic_hdl);
    return i;
}
/* ------------------------------------------------------------------------------------*/
//* @brief platform_i2c_read
/* ------------------------------------------------------------------------------------*/
int platform_i2c_read(u8 *buf, u16 len)
{
    u16 i = 0;
    iic_start(__this->iic_hdl);
    if (0 == iic_tx_byte(__this->iic_hdl,  FTS_DEV_SLAVE_ADDR + 1)) {
        iic_stop(__this->iic_hdl);
        FTS_ERROR("%s tx slave_addr error\n", __func__);
        return -1;
    }
    for (i = 0; i < len - 1; i++) {
        /* delay(fts_data->iic_delay); */
        delay(70);
        *buf++ = iic_rx_byte(__this->iic_hdl, 1, NULL);
    }
    i++;
    *buf = iic_rx_byte(__this->iic_hdl, 0, NULL);
    iic_stop(__this->iic_hdl);

    return i;
}
/*****************************************************************************
* Name: fts_write
* Brief:
*   Write function via I2C bus, you should implement it based on your platform.
*
*   The code below is only a sample code, a pseudo code. you must implement it
*  following standard I2C protocol based on your platform
*
*
* Input: @addr: the command or register address
*        @data: the data buffer, data buffer can be NULL for commands without data fields.
*        @datalen: length of data buffer
* Output:
* Return:
*   return 0 if success, otherwise error code.
*****************************************************************************/
int fts_write(uint8_t addr, uint8_t *data, uint16_t datalen)
{
    /*TODO based your platform*/
    int ret = 0;
    uint8_t txbuf[256] = { 0 };
    uint16_t txlen = 0;
    int i = 0;

    if (datalen >= 256) {
        FTS_ERROR("txlen(%d) fails", datalen);
        return -1;
    }

    memcpy(&txbuf[0], &addr, 1);
    txlen = 1;
    if (data && datalen) {
        memcpy(&txbuf[txlen], data, datalen);
        txlen += datalen;
    }

    /*call platform_i2c_write function to transfer I2C package to TP controller
     *platform_i2c_write() is different for different platform, based on your platform.
     */
    for (i = 0; i < 3; i++) {
        ret = platform_i2c_write(txbuf, txlen);
        if (ret < 0) {
            FTS_ERROR("platform_i2c_write(%d) fails,ret:%d,retry:%d", addr, ret, i);
            continue;
        } else {
            ret = 0;
            break;
        }
    }

    return ret;
}

/*****************************************************************************
* Name: fts_read
* Brief:
*   Read function via I2C bus, you should implement it based on your platform.
*
*   The code below is only a sample code, a pseudo code. you must implement it
*  following standard I2C protocol based on your platform
*
*
* Input: @addr: the command or register data
*        @datalen: length of data buffer
* Output:
*        @data: the data buffer read from TP controller
* Return:
*   return 0 if success, otherwise error code.
*****************************************************************************/
int fts_read(uint8_t addr, uint8_t *data, uint16_t datalen)
{
    /*TODO based your platform*/
    int ret = 0;
    int i = 0;

    if (!data || !datalen) {
        FTS_ERROR("data is null, or datalen is 0");
        return -1;
    }

    for (i = 0; i < 3; i++) {
        /*call platform_i2c_write function to transfer I2C package to TP controller
         *platform_i2c_write() is different for different platform, based on your platform.
         */
        ret = platform_i2c_write(&addr, 1);
        /* ret = system_iic_read_nbytes(__this->iic_hdl, HYN_I2C_ADDR, &addr, 1, data, datalen); */
        if (ret < 0) {
            FTS_ERROR("platform_i2c_write(0x%x) fails,ret:%d,retry:%d", addr, ret, i);
            continue;
        }


        /*call platform_i2c_read function to transfer I2C package to read data from TP controller
         *platform_i2c_read() is different for different platform, based on your platform.
         */
        ret = platform_i2c_read(data, datalen);
        if (ret < 0) {
            FTS_ERROR("platform_i2c_read(0x%x) fails,ret:%d,retry:%d", addr, ret, i);
            continue;
        }

        ret = 0;
        break;
    }

    return ret;
}

/*****************************************************************************
* Name: fts_write_reg
* Brief:
*   write function via I2C bus, you should implement it based on your platform.
*
*   The code below is only a sample code, a pseudo code. you must implement it
*  following standard I2C protocol based on your platform
*
*
* Input: @addr: the command or register address
*        @val: the data write to TP controller
* Return:
*   return 0 if success, otherwise error code.
*****************************************************************************/
int fts_write_reg(uint8_t addr, uint8_t val)
{
    return fts_write(addr, &val, 1);
}

/*****************************************************************************
* Name: fts_read_reg
* Brief:
*   read function via I2C bus, you should implement it based on your platform.
*
*   The code below is only a sample code, a pseudo code. you must implement it
*  following standard I2C protocol based on your platform
*
*
* Input: @addr: the command or register address
* Output:
*        @val: the data read from TP controller
* Return:
*   return 0 if success, otherwise error code.
*****************************************************************************/
int fts_read_reg(uint8_t addr, uint8_t *val)
{
    return fts_read(addr, val, 1);
}

/*****************************************************************************
* Name: fts_check_id
* Brief:
*   The function is used to check id.
* Input:
* Output:
* Return:
*   return 0 if check id successfully, otherwise error code.
*****************************************************************************/
static int fts_check_id(void)
{
    int ret = 0;

    uint8_t chip_id[2] = { 0 };


    /*delay 200ms,wait fw*/
    fts_msleep(200);

    /*get chip id*/
    fts_read_reg(FTS_REG_CHIP_ID, &chip_id[0]);
    fts_read_reg(FTS_REG_CHIP_ID2, &chip_id[1]);
    if ((FTS_CHIP_IDH == chip_id[0]) && (FTS_CHIP_IDL == chip_id[1])) {
        FTS_INFO("get ic information, chip id = 0x%02x%02x",  chip_id[0], chip_id[1]);
        return 0;
    }

    /*get boot id*/
    FTS_INFO("fw is invalid, need read boot id");
    ret = fts_write_reg(0x55, 0xAA);
    if (ret < 0) {
        FTS_ERROR("start cmd write fail");
        return ret;
    }

    fts_msleep(FTS_CMD_START_DELAY);
    ret = fts_read(FTS_CMD_READ_ID, chip_id, 2);
    if ((ret == 0) && ((FTS_CHIP_IDH == chip_id[0]) && (FTS_CHIP_IDL == chip_id[1]))) {
        FTS_INFO("get ic information, boot id = 0x%02x%02x", chip_id[0], chip_id[1]);
        ret = 0;
    } else {
        FTS_ERROR("read boot id fail,read:0x%02x%02x", chip_id[0], chip_id[1]);
        return -1;
    }

    return ret;
}

/*****************************************************************************
*  Name: fts_esdcheck_algorithm
*  Brief:
*    The function is use to esd check.It should be called in timer interrupt handler.
*  Input:
*  Output:
*  Return:
*****************************************************************************/
static void fts_esdcheck_process(void)
{
    uint8_t reg_value = 0;
    static uint8_t flow_work_hold_cnt = 0;
    static uint8_t flow_work_cnt_last = 0;

    /* 1. check power state, if suspend, no need check esd */
    if (fts_data->suspended == 1) {
        FTS_DEBUG("In suspend, not check esd");
        /* because in suspend state, when upgrade FW, will
         * active ESD check(active = 1); when resume, don't check ESD again
         */
        return ;
    }

    /* 2. In factory mode, can't check esd */
    fts_read_reg(FTS_REG_WORKMODE, &reg_value);
    if ((reg_value == FTS_REG_WORKMODE_FACTORY_VALUE) || (reg_value == FTS_REG_WORKMODE_SCAN_VALUE)) {
        FTS_DEBUG("in factory mode(%x), no check esd", reg_value);
        return ;
    }

    /* 3. get Flow work cnt: 0x91 If no change for 5 times, then ESD and reset */
    fts_read_reg(FTS_REG_FLOW_WORK_CNT, &reg_value);
    if (flow_work_cnt_last == reg_value) {
        flow_work_hold_cnt++;
    } else {
        flow_work_hold_cnt = 0;
    }

    flow_work_cnt_last = reg_value;

    /* 4. If need hardware reset, then handle it here */
    if (flow_work_hold_cnt >= 5) {
        FTS_DEBUG("ESD, Hardware Reset");
        flow_work_hold_cnt = 0;
        fts_hw_reset(200);
    }
}


/*****************************************************************************
* Name: fts_gesture_process
* Brief:
*   The function is used to read and parse gesture information. It should be
*  called in gpio interrupt handler while system is in suspend state.
* Input:
* Output:
* Return:
*   return 0 if getting and parsing gesture successfully,
*   return 1 if gesture isn't enabled in FW,
*   otherwise error code.
*****************************************************************************/
static int fts_gesture_process(void)
{
    int ret = 0;
    uint8_t i = 0;
    uint8_t base = 0;
    uint8_t regaddr = 0;
    uint8_t value = 0xFF;
    uint8_t buf[MAX_LEN_GESTURE_INFO] = { 0 };
    uint8_t gesture_id = 0;

    /*Read a byte from register 0xD0 to confirm gesture function in FW is enabled*/
    ret = fts_read_reg(FTS_REG_GESTURE_EN, &value);
    if ((ret < 0) || (value != FTS_REG_GESTURE_ENABLE)) {
        FTS_DEBUG("gesture isn't enable in fw, don't process gesture");
        return 1;
    }

    /*Read 26 bytes from register 0xD3 to get gesture information*/
    regaddr = FTS_REG_GESTURE_OUTPUT_ADDRESS;
    ret = fts_read(regaddr, buf, MAX_LEN_GESTURE_INFO);
    if (ret < 0) {
        FTS_DEBUG("read gesture information from reg0xD3 fails");
        return ret;
    }

    /*get gesture_id, and the gestrue_id table provided by our technicians */
    gesture_id = buf[0];

    /* Now you have parsed the gesture information, you can recognise the gesture type based on gesture id.
     * You can do anything you want to do, for example,
     *     gesture id 0x24, so the gesture type id "Double Tap", now you can inform system to wake up
     *     from gesture mode.
     */

    /*TODO...(report gesture to system)*/

    return 0;
}


/*****************************************************************************
* print touch buffer read from register address 0x01
*****************************************************************************/
static void log_touch_buf(uint8_t *buf, uint32_t buflen)
{
    int i = 0;
    int count = 0;
    char tmpbuf[512] = { 0 };

    for (i = 0; i < buflen; i++) {
        count += snprintf(tmpbuf + count, 1024 - count, "%02X,", buf[i]);
        if (count >= 1024) {
            break;
        }
    }
    FTS_DEBUG("point buffer:%s", tmpbuf);
}


/*****************************************************************************
* print touch points information of this interrupt
*****************************************************************************/
static void log_touch_info(struct fts_ts_event *events, uint8_t event_nums)
{
    uint8_t i = 0;

    for (i = 0; i < event_nums; i++) {
        FTS_DEBUG("[%d][%d][%d,%d,%d]%d", events[i].id, events[i].type, events[i].x,
                  events[i].y, events[i].p, events[i].area);
    }
}

/*****************************************************************************
* Name: fts_touch_process
* Brief:
*   The function is used to read and parse touch points information. It should be
*  called in gpio interrupt handler while system is in display(normal) state.
* Input:
* Output:
* Return:
*   return 0 if getting and parsing touch points successfully, otherwise error code.
*****************************************************************************/
#if (!CONFIG_LVGL_UI_ENABLE)
static int fts_touch_process(void)
{
    int ret = 0;
    uint8_t i = 0;
    uint8_t base = 0;
    uint8_t regaddr = 0x01;
    uint8_t buf[MAX_LEN_TOUCH_INFO];/*A maximum of two points are supported*/
    uint8_t point_num = 0;
    uint8_t touch_event_nums = 0;
    uint8_t point_id = 0;
    struct fts_ts_event events[FTS_MAX_POINTS_SUPPORT];    /* multi-touch */


    /*read touch information from reg0x01*/
    ret = fts_read(regaddr, buf, MAX_LEN_TOUCH_INFO);
    if (ret < 0) {
        FTS_DEBUG("Read touch information from reg0x01 fails");
        return ret;
    }

    /*print touch buffer, for debug usage*/
    log_touch_buf(buf, MAX_LEN_TOUCH_INFO);

    if ((buf[1] == 0xFF) && (buf[2] == 0xFF) && (buf[3] == 0xFF)) {
        FTS_INFO("FW initialization, need recovery");
        if (fts_data->gesture_support && fts_data->suspended) {
            fts_write_reg(FTS_REG_GESTURE_EN, FTS_REG_GESTURE_ENABLE);
        }
    }

    /*parse touch information based on register map*/
    memset(events, 0xFF, sizeof(struct fts_ts_event) * FTS_MAX_POINTS_SUPPORT);
    point_num = buf[1] & 0x0F;
    if (point_num > FTS_MAX_POINTS_SUPPORT) {
        FTS_DEBUG("invalid point_num(%d)", point_num);
        /* 协议异常不是总线故障：返回 0，避免公共层误触发 I2C 恢复 */
        return 0;
    }

    /* events[] 只按 FTS_MAX_POINTS_SUPPORT 分配，循环上界必须与之一致；
     * 原先按 MAX_POINTS_TOUCH_TRACE(2) 遍历会越界写触摸任务栈。 */
    for (i = 0; i < FTS_MAX_POINTS_SUPPORT; i++) {
        base = 2 + i * 6;
        point_id = buf[base + 2] >> 4;
        if (point_id >= FTS_MAX_POINTS_SUPPORT) {
            break;
        }

        events[i].x = ((buf[base] & 0x0F) << 8) + buf[base + 1];
        events[i].y = ((buf[base + 2] & 0x0F) << 8) + buf[base + 3];
        events[i].id = point_id;
        events[i].type = (buf[base] >> 6) & 0x03;
        events[i].p = buf[base + 4];
        events[i].area = buf[base + 5];
        if (((events[i].type == 0) || (events[i].type == 2)) & (point_num == 0)) {
            FTS_DEBUG("abnormal touch data from fw");
            /* 数据异常按“本帧无有效触点”处理，不上抛为总线错误 */
            return 0;
        }

        touch_event_nums++;
    }

    if (touch_event_nums == 0) {
        FTS_DEBUG("no touch point information(%02x)", buf[1]);
        /* 无触点属正常空闲态，返回 0 而不是错误 */
        return 0;
    }

    /*print touch information*/
    log_touch_info(events, touch_event_nums);

    /*Now you have get the touch information, you can report anything(X/Y coordinates...) you want to system*/
    /*TODO...(report touch information to system)*/
    /*Below sample code is a pseudo code*/
    for (i = 0; i < touch_event_nums; i++) {
        if ((events[i].type == 0) || (events[i].type == 2)) {
            /* The event of point(point id is events[i].id) is down event, the finger of this id stands for is
             * pressing on the screen.*/
            /*TODO...(down event)*/
#if SW_X_Y
            tpd_down(events[i].y, events[i].x, events[i].y, events[i].x, 0);
#else
            tpd_down(events[i].x, events[i].y, events[i].x, events[i].y, 0);
#endif
        } else {
            /*TODO...(up event)*/
#if SW_X_Y
            tpd_up(events[i].y, events[i].x, events[i].y, events[i].x, 0);
#else
            tpd_up(events[i].x, events[i].y, events[i].x, events[i].y, 0);
#endif
        }
    }

    return 0;
}
#endif


#if CONFIG_LVGL_UI_ENABLE
void get_touch_x_y_status(int32_t *x, int32_t *y, uint8_t *status)
{
    *x = g_touch_data.point.x;
    *y = g_touch_data.point.y;
    *status = g_touch_data.state;
}

static bool fts_lvgl_read(lv_touch_data_t *data)
{
    u8 buf[MAX_LEN_TOUCH_INFO];
    u8 regaddr = 0x01;
    u8 type;

    if (fts_read(regaddr, buf, MAX_LEN_TOUCH_INFO) < 0) {
        return false;
    }

#if SW_X_Y
    data->point.y = ((buf[2] & 0x0F) << 8) + buf[3];
    data->point.x = ((buf[4] & 0x0F) << 8) + buf[5];
#else
    data->point.x = ((buf[2] & 0x0F) << 8) + buf[3];
    data->point.y = ((buf[4] & 0x0F) << 8) + buf[5];
#endif

    type = (buf[2] >> 6) & 0x03;
    data->state = ((type == 0) || (type == 2)) ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;

    return false; /* no more data to read */
}

static void FTS_get_touch_xy(void)
{
    if (!touch_flag) {
        return ;
    }

    touch_flag = 0;

    lv_touch_data_t touch_data;
    fts_lvgl_read(&touch_data);

    struct lcd_info lcdinfo = {0};
    lcd_drv_get_info(&lcdinfo);

    g_touch_data.state = (touch_data.state == LV_INDEV_STATE_PR) ? 1 : 0;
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
}


__attribute__((weak)) int lcd_touch_interrupt_event(const char *tp_task_name, u16 x, u16 y, u8 status)
{
    log_info("Please implement this function to post coordinate data to UI!");
    return 0;
}
#endif /* #if CONFIG_LVGL_UI_ENABLE */


/*****************************************************************************
* An interrupt handler, will be called while the voltage of INT Port changes from high to low(falling-edge trigger mode).
* The program reads touch data or gesture data from TP controller, and then sends it into system.
*****************************************************************************/
static int fts_gpio_interrupt_handler(void)
{
    int ret = 0;

    if (fts_data->gesture_support && fts_data->suspended) {
        /*if gesture is enabled, interrupt handler should process gesture at first*/
        ret = fts_gesture_process();
        if (ret == 0) {
            FTS_DEBUG("success to process gesture.");
            return 1;
        }
    }

    /*if gesture isn't enabled, the handler should process touch points*/
#if (!CONFIG_LVGL_UI_ENABLE)
    fts_touch_process();
#endif

    return 0;
}


/*****************************************************************************
* An interrupt handler, will be called while the timer interrupt trigger , the code based on your platform.
* The program use to check esd.
*****************************************************************************/
static void fts_timer_interrupt_handler(void)
{
    /* esd check */
    fts_esdcheck_process();

}

/*****************************************************************************
*  Name: fts_suspend
*  Brief: System suspends and update the suspended state
*  Input:
*  Output:
*  Return:
*     return 0 if enter suspend successfully, otherwise error code
*****************************************************************************/
int fts_ts_suspend(void)
{
    int ret = 0;

    if (fts_data->suspended) {
        FTS_INFO("Already in suspend state");
        return 0;
    }

    if (fts_data->gesture_support) {
        /*Host writes 0x01 to register address 0xD0 to enable gesture function while system suspends.*/
        ret = fts_write_reg(FTS_REG_GESTURE_EN, FTS_REG_GESTURE_ENABLE);
        if (ret < 0) {
            FTS_ERROR("enable gesture fails.ret:%d", ret);
        } else {
            FTS_INFO("enable gesture success.");
        }
    } else {
        /*Host writes 0x03 to register address 0xA5 to enter into sleep mode.*/
        ret = fts_write_reg(FTS_REG_POWER_MODE, 0x03);
        if (ret < 0) {
            FTS_ERROR("system enter sleep mode fails.ret:%d", ret);
        } else {
            FTS_INFO("system enter sleep mode success.");
        }
    }

    fts_data->suspended = 1;
    return 0;
}

/*****************************************************************************
*  Name: fts_resume
*  Brief: System resume and update the suspended state
*  Input:
*  Output:
*  Return:
*    return 0 if enter resume successfully, otherwise error code
*****************************************************************************/
int fts_ts_resume(void)
{
    if (!fts_data->suspended) {
        FTS_INFO("Already in resume state");
        return 0;
    }

    fts_data->suspended = 0;
    fts_hw_reset(200);
    touch_info_reset();
    return 0;
}

/* static void ctp_delay_us(unsigned int time) */
/* { */
/*     udelay(time); */
/* } */
/* static void ctp_delay_ms(unsigned short time) */
/* { */
/*     if (time >= 10) { */
/*         os_time_dly(time / 10 + 1); */
/*     } else { */
/*         mdelay(time); */
/*     } */
/* } */

/*------------------
 * tp中断配置
 * -----------------*/
static void tp_irq_callback(enum gpio_port port, u32 pin, enum gpio_irq_edge edge)
{
    /* printf("port%d.%d:%d-cb1\n", port, pin, edge); */

    touch_flag = 1;
    os_sem_post(&touch_sem);
}

struct gpio_irq_config_st tp_int_irq_config = {
    .pin = NO_CONFIG_PORT,
    .irq_edge = PORT_IRQ_EDGE_FALL,
    .callback = tp_irq_callback,
    .irq_priority = 3,
};

#if TCFG_TP_LP_WAKE_EN
static u8 s_tp_wake_inited;

static void tp_port_wakeup_callback(P33_IO_WKUP_EDGE edge)
{
    (void)edge;
    touch_flag = 1;
    os_sem_post(&touch_sem);
}

/* TP INT 作为 P33 数字唤醒源；filter 必须与现有 GS/HR 一致（DISABLE），
 * 否则 p33_io_edge 会 POWER_ASSERT。 */
static const struct _p33_io_wakeup_config tp_lp_port = {
    .edge = FALLING_EDGE,
    .filter = PORT_FLT_DISABLE,
    .gpio = TCFG_TP_INT_IO,
    .callback = tp_port_wakeup_callback,
};
#endif

void tp_irq_init(void)
{
    u8 port_x = TCFG_TP_INT_IO / IO_GROUP_NUM;
    u16 port_pin_x = BIT(TCFG_TP_INT_IO % IO_GROUP_NUM);
    tp_int_irq_config.pin = port_pin_x;

    log_debug("[%s] port_x:%x, port_pin_x:%x", __func__, port_x, port_pin_x);
    gpio_set_mode(IO_PORT_SPILT(TCFG_TP_INT_IO), PORT_INPUT_PULLUP_10K);
    gpio_irq_config(port_x, &tp_int_irq_config);

#if TCFG_TP_LP_WAKE_EN
    if (!s_tp_wake_inited) {
        p33_io_wakeup_port_init(&tp_lp_port);
        s_tp_wake_inited = 1;
    }
    p33_io_wakeup_enable(TCFG_TP_INT_IO, 1);
#endif
}

void tp_irq_deinit(void)
{
#if TCFG_TP_LP_WAKE_EN
    p33_io_wakeup_enable(TCFG_TP_INT_IO, 0);
#endif
    gpio_irq_deinit(IO_PORT_SPILT(TCFG_TP_INT_IO));
    gpio_set_mode(IO_PORT_SPILT(TCFG_TP_INT_IO), PORT_HIGHZ);
}

static void fts_ts_hw_init(void)
{
    u8 buf[1];
    u8 reg_addr[1];
    int i;
    int ret;

    memset(&tke, 0xff, sizeof(tke));

    printf("fts3x68 init...\n");
    ret = system_iic_init(__this->iic_hdl, get_iic_config(__this->iic_hdl));
    printf("[%s] iic_init ret:%d", __func__, ret);

    platform_reset_pin_cfg();

    fts_power_on();

    fts_hw_reset(0);
    touch_info_reset();
    /* 复位冲激已把芯片拉出 sleep，清挂起标志，保证每次息屏都能重新挂起 */
    fts_data->suspended = 0;
    /* ctp_delay_ms(100); */

    fts_check_id();
    /* buf[0] = 0; */
    /* reg_addr[0] = 0xa7; */
    /* system_iic_read_nbytes(__this->iic_hdl, HYN_I2C_ADDR, &reg_addr[0], 1, &buf[0], 1); */
    /* printf("tp id : 0x%x\n", buf[0]); */

    /* buf[0] = 0; */
    /* reg_addr[0] = 0xa9; */
    /* system_iic_read_nbytes(__this->iic_hdl, HYN_I2C_ADDR, &reg_addr[0], 1, &buf[0], 1); */
    /* printf("tp version : 0x%x\n", buf[0]); */

    /* if (!fts_ts_upgrade()) { */
    /* log_error("fts3x68 upgrade fail!\n"); */
    /* } */

    /* fts_hw_reset(2); */
}

static void touch_interupt_task(void *p)
{
    int sem_timeout = 0;

    fts_ts_hw_init();
    os_sem_create(&touch_sem, 0);
    tp_irq_init();

    while (1) {
        tp_step = TP_RUN_STEP_RUN_IDLE;
        os_sem_pend(&touch_sem, sem_timeout);
        tp_step = TP_RUN_STEP_RUN;

#if CONFIG_LVGL_UI_ENABLE

        FTS_get_touch_xy(); //每次都读出触摸坐标，防止延迟读取读的是旧坐标

        if (lcd_touch_interrupt_event(TP_TASK_NAME, g_touch_data.point.x, g_touch_data.point.y, g_touch_data.state)) { //UI线程跑得慢，触摸事件处理不过来
            sem_timeout = 2; //按压坐标可丢失，抬起事件不可丢失，特意延后20ms再次读取坐标推送事件
            continue;
        }

        sem_timeout = 0;

#else /* #if CONFIG_LVGL_UI_ENABLE */

        if (touch_flag) {
            touch_flag = 0;
            /* fts_read(); */
            fts_touch_process();
            /* fts_esdcheck_process(); */
        }
#endif /* #if CONFIG_LVGL_UI_ENABLE */

    }
}


void fts_ts_wait_init()
{
    while (tp_step == TP_RUN_STEP_INIT) {
        os_time_dly(1);
    }
}

void fts_ts_init(void)
{
    tp_step = TP_RUN_STEP_INIT;
    task_create(touch_interupt_task, NULL, "touch_task");
}

void fts_ts_deinit()
{
    fts_ts_wait_init();
    tp_irq_deinit();
    while (tp_step == TP_RUN_STEP_RUN) {
        os_time_dly(1);
    }
    int ret = task_kill("touch_task");
    ASSERT(!ret);
    os_sem_del(&touch_sem, OS_DEL_ALWAYS);

    /* 息屏挂起：FTS_GESTURE_EN=0 时 fts_ts_suspend() 写 0xA5=0x03 进 sleep；
     * 不下发这颗命令，芯片会保持 active 扫描（复位脚高阻 + 外部上拉 = 一直在跑）。 */
    fts_ts_suspend();
    printf("ft3x68 enter sleep(%d)\n", fts_data->suspended);

    system_iic_deinit(__this->iic_hdl);

    gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_HIGHZ);

    tp_step = TP_RUN_STEP_STOP;

}

static u8 tp_idle_query(void)
{
#if TCFG_TP_LP_WAKE_EN && TCFG_UI_LOWPOWER_EN && (defined CONFIG_JL_UI_ENABLE && CONFIG_JL_UI_ENABLE)
    return ui_lp_is_idle();
#else
    return !tp_step;
#endif
}
REGISTER_LP_TARGET(tp_lp_target) = {
    .name = "tp_cst816d",
    .is_idle = tp_idle_query,
};



#endif /* !TCFG_TP_COMMON_EN */

#if TCFG_TP_COMMON_EN && TCFG_TOUCH_PANEL_ENABLE
static void ft_probe_reset(void)
{
    if (TCFG_TP_RESET_IO != NO_CONFIG_PORT) {
        gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_OUTPUT_LOW);
        ctp_delay_ms(10);
        gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_OUTPUT_HIGH);
        ctp_delay_ms(200);
    }
}

static int ft_read_regs_retry(u8 reg, u8 *buf, u16 len)
{
    int i;
    int ret = -1;

    for (i = 0; i < 3; i++) {
        ret = tp_i2c_read_regs_stop_start(0x38, &reg, 1, buf, len);
        if (ret == 0) {
            break;
        }
    }
    return ret;
}

static int ft_check_id(void)
{
    u8 idh = 0;
    u8 idl = 0;
    int ret;

    ret = ft_read_regs_retry(FTS_REG_CHIP_ID, &idh, 1);
    if (ret != 0) {
        return TP_CHECK_IOERR;
    }
    ret = ft_read_regs_retry(FTS_REG_CHIP_ID2, &idl, 1);
    if (ret != 0) {
        return TP_CHECK_IOERR;
    }
    if (idh == FTS_CHIP_IDH && idl == FTS_CHIP_IDL) {
        return TP_CHECK_OK;
    }
    return TP_CHECK_MISMATCH;
}

static int ft_probe_recover(void)
{
    u8 reg = 0x55;
    u8 val = 0xAA;
    u8 buf[2] = {0, 0};
    int i;
    int ret = -1;

    for (i = 0; i < 3; i++) {
        ret = tp_i2c_write_regs(0x38, &reg, 1, &val, 1);
        if (ret == 0) {
            break;
        }
    }
    if (ret != 0) {
        return TP_CHECK_IOERR;
    }
    ctp_delay_ms(FTS_CMD_START_DELAY);
    ret = ft_read_regs_retry(FTS_CMD_READ_ID, buf, 2);
    if (ret != 0) {
        return TP_CHECK_IOERR;
    }
    if (buf[0] == FTS_CHIP_IDH && buf[1] == FTS_CHIP_IDL) {
        return TP_CHECK_OK;
    }
    return TP_CHECK_MISMATCH;
}

static int ft_hw_init(void)
{
    return 0;
}

static int ft_read_point(struct tp_point *pt)
{
    u8 buf[MAX_LEN_TOUCH_INFO];
    u8 point_num;
    u8 point_id;
    u8 type;
    int x, y;
    int ret;

    ret = ft_read_regs_retry(0x01, buf, sizeof(buf));
    if (ret != 0) {
        return (ret < 0) ? ret : TP_CHECK_IOERR;
    }
    point_num = buf[1] & 0x0F;
    if (point_num > FTS_MAX_POINTS_SUPPORT) {
        return 0;
    }
    point_id = buf[4] >> 4;
    if (point_id >= FTS_MAX_POINTS_SUPPORT) {
        return 0;
    }
    type = (buf[2] >> 6) & 0x03;
    x = ((buf[2] & 0x0F) << 8) + buf[3];
    y = ((buf[4] & 0x0F) << 8) + buf[5];
    if ((type == 0 || type == 2) && point_num == 0) {
        return 0;
    }
    pt->x = (s16)x;
    pt->y = (s16)y;
    pt->pressed = (type == 0 || type == 2) ? 1 : 0;
    return 1;
}

static void ft_enter_sleep(void)
{
#if FTS_GESTURE_EN
    u8 reg = FTS_REG_GESTURE_EN;
    u8 val = FTS_REG_GESTURE_ENABLE;
#else
    u8 reg = FTS_REG_POWER_MODE;
    u8 val = 0x03;
#endif
    tp_i2c_write_regs(0x38, &reg, 1, &val, 1);
}

static void ft_exit_sleep(void)
{
    if (TCFG_TP_RESET_IO != NO_CONFIG_PORT) {
        gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_OUTPUT_LOW);
        ctp_delay_ms(10);
        gpio_set_mode(IO_PORT_SPILT(TCFG_TP_RESET_IO), PORT_OUTPUT_HIGH);
        ctp_delay_ms(200);
    }
}

static void ft_hw_deinit(void)
{
    ft_enter_sleep();
}

REGISTER_TP_DEVICE(ft3x68_drive) = {
    .name = "ft3x68",
    .probe_priority = 20,
    .reset = ft_probe_reset,
    .check_id = ft_check_id,
    .probe_recover = ft_probe_recover,
    .hw_init = ft_hw_init,
    .hw_recover = NULL,
    .hw_deinit = ft_hw_deinit,
    .read_point = ft_read_point,
    .enter_sleep = ft_enter_sleep,
    .exit_sleep = ft_exit_sleep,
    .config = {
        .vk_x = VK_X,
        .vk_y = VK_Y,
        .x_mirror = Y_MIRROR,
        .y_mirror = X_MIRROR,
        .sw_x_y = 0,
        .tp_fps = TP_FPS,
        .vk_x_move = VK_X_MOVE,
        .vk_y_move = VK_Y_MOVE,
        .vk_x_y_diff = VK_X_Y_DIFF,
        .energy_xdistance = 15,
        .energy_ydistance = 15,
        .hold_move_tolerance = TP_HOLD_MOVE_TOLERANCE,
        .hold_count = 30,
        .single_sliding = 0,
        .use_global_move_filter = 1,
        .move_filter_distance = 0,
        .lvgl_rotate = 1,
        .sleep_release_bus = 0,
        .sleep_highz_reset = 0,
        .sleep_highz_int = 0,
        .lp_use_ui_idle = 1,
        .recover_on_ioerr = 0,
    },
};
#endif /* TCFG_TP_COMMON_EN && TCFG_TOUCH_PANEL_ENABLE */


#endif
