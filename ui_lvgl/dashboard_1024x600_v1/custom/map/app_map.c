/*********************
 *      INCLUDES
 *********************/
#include "system/includes.h"
//#include "littlevgl2rtt.h" // 思澈平台头文件
//#include "lv_ext_resource_manager.h"
//#include "gui_app_fwk.h" // 思澈GUI框架，需适配JL
//#include "custom_trans_anim.h"
#include "gui_stub.h" // 思澈GUI框架桩函数
#include "gfx_pub.h"
#include "map_task.h"
#include "mlpfile.h"
#include "map_port.h"
#include "xml_lib.h"
#include "trk_api.h"
#include "yzl_file.h"
#include "map_v8_compat.h"

/* LVGL v9 兼容宏：v8 的 LV_CANVAS_BUF_SIZE_TRUE_COLOR(w,h) == w*h*2 字节 (RGB565)。 */
#define LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h)  lv_canvas_buf_size((w), (h), 16, 1)

extern int gfx_wdth;
extern int gfx_hght;



//打印
#define LOG_TYPE_ERROR 		"[ERROR]"
#define LOG_TYPE_WARNING 	"[WARNING]"
#define LOG_TYPE_INFO 		"[INFO]"
#define LOG_TYPE_DEBUG 		"[DEBUG]"

//#define printf( fmt, ...) do {printf("%s [%s], %s, %d: " fmt "\n", type, __FILE__, __func__, __LINE__, ##__VA_ARGS__);} while (0)




#define CANVAS_WIDTH (LV_HOR_RES)
#define CANVAS_HEIGHT (LV_VER_RES)

/****************** 图片部分 **********************/
#if 0
LV_IMG_DECLARE(map_enlarge);		//放大按钮
LV_IMG_DECLARE(map_reduce);			//缩小按钮
LV_IMG_DECLARE(map_menu);			//菜单按钮
LV_IMG_DECLARE(map_scale);			//比例尺图片
LV_IMG_DECLARE(map_cur_point);		//当前点
LV_IMG_DECLARE(map_current);		//回到当前按钮
LV_IMG_DECLARE(img_map);
LV_IMG_DECLARE(map_start_point);	//当前点
LV_IMG_DECLARE(map_end_point);		//回到当前按钮
LV_IMG_DECLARE(map_north);			//回到当前按钮
LV_IMG_DECLARE(map_nav0);			//回到当前按钮
LV_IMG_DECLARE(map_nav1);			//回到当前按钮
LV_IMG_DECLARE(map_out_trk);		//回到当前按钮
LV_IMG_DECLARE(map_time_use);		//回到当前按钮

#endif







/****************** 文本部分 **********************/



//LV_IMG_DECLARE(img_stocks);
//LV_IMG_DECLARE(img_settings);
//LV_IMG_DECLARE(dn);
//LV_IMG_DECLARE(bluetooth);
//LV_IMG_DECLARE(airplane);
//LV_IMG_DECLARE(clock_40);
//LV_IMG_DECLARE(clock_80);
//LV_IMG_DECLARE(clock_100);
//LV_IMG_DECLARE(img_stocks);
//LV_IMG_DECLARE(img_settings);


enum {
    BTN_MAP_ENLARGE = 0,		    // 按钮-放大
    BTN_MAP_REDUCE = 1,	            // 按钮-缩小
    BTN_MAP_MENU,		            // 按钮-地图菜单
    BTN_MAP_CURRENT,			    // 按钮-回到当前点
    BTN_MAP_NAV0,		            // 按钮-地图菜单
    BTN_MAP_NAV1,			    	// 按钮-回到当前点
    BTN_MAP_OUT_TRK,			    	// 图片-指北针

    NUM_MAP_BTN,                    // 按钮总数
};

enum {
    IMG_MAP_CUR_POINT = 0,              // 图片-当前点
    IMG_MAP_SCALE = 1,			        // 图片-比例尺
    IMG_MAP_START_POINT,            // 图片-当前点
    IMG_MAP_END_POINT,			    // 图片-比例尺
    IMG_MAP_NORTH,			    	// 图片-指北针
    IMG_MAP_TIME_USE,			    	// 图片-指北针

    NUM_MAP_IMG,                    // 图片总数
};

#define NUM_MAP_TXT 6


/**
 *  description of app map
 *
 */
typedef struct {
    lv_obj_t *main_window;				        //主界面
    lv_timer_t *task;					        //定时器
    lv_obj_t *btn[NUM_MAP_BTN];					//按钮数组
    lv_color_t *cbuf[3];		                //3个buffer
    lv_obj_t *img[NUM_MAP_IMG];					//图片数组
    lv_obj_t *selected_lang;
    lv_obj_t *show_canvas;				        //展示的画布
    lv_obj_t *list1;
    lv_obj_t *lbl[NUM_MAP_TXT];
    lv_obj_t *time;
    lv_obj_t *use_time;
    lv_obj_t *label_tip;
} app_map_t;

//地图界面UI全局
static app_map_t *p_app_map = NULL;

//地图画布
lv_obj_t *origin_canvas = NULL;


//static uint8_t canvas_buffer[LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(CANVAS_WIDTH, CANVAS_HEIGHT)];

static lv_obj_t *get_main_win(void);

//lv_color_t* map_buf = NULL;

//******************3个缓冲区指针（面向底层绘画）*******************
lv_color_t *cbuf = NULL;
lv_color_t *cbuf11 = NULL;
lv_color_t *cbuf2 = NULL;

//*********** 地图全局信息 **************************************************
extern struct gps_map_t gps_map_info;

//************** 当前地图绘制状态 *******************************************
draw_status_t map_status;

//************** 当前地图功能模式 *******************************************
extern page_mode_t m_mode;


//************** 地图当前中心点 *******************************************
extern utl_geo_coord_t m_draw_coord;


//************** 当前GPS定位点 *******************************************
extern utl_geo_coord_t m_cur_coord;

extern bool revert_pos;

#if 0
extern void get_map_building_contour(gps_map_name_t* building, gps_map_contour_t* contour, int index);
#else
extern void get_map_building_contour(gps_map_name_t* building, gps_map_contour_t* contour, gps_map_road_name_t* roads, int index);
extern void get_map_building_contour_new(gps_map_name_t* building, gps_map_road_name_t* roads, gps_map_name_t* poi, int index);

// 1. 修改缓冲区类型
// 如果LV_COLOR_DEPTH=32，使用uint32_t；如果是16位，可能需要调整
#define CHAR_IMG_W  30  // 稍微增大确保能容纳字符
#define CHAR_IMG_H  30

// 单个字符画布
lv_obj_t *char_canvas = NULL;
// 修改缓冲区类型
static uint32_t char_img_buf[CHAR_IMG_W * CHAR_IMG_H];  // 32位像素缓冲区

#endif
int auto_reflash_flag = 0;

static uint8_t map_running_flag = 0;

// uint8_t get_map_run_status(void)
// {
// 	return map_running_flag;
// }





void app_ls_map_origin_init(void)
{

    auto_reflash_flag = 1;

    //设置分辨率
    set_map_wdth_hght(520, 520);

    //printf("app_ls_map_origin_init \n");
    lv_coord_t w = gfx_wdth;
    lv_coord_t h = gfx_hght;
#if (CONFIGE_ONE_BUF == 1)
    if (NULL == cbuf) {
        printf("");
#if 0
        origin_map_cache = app_canvas_mem_alloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
#else
        cbuf = app_canvas_mem_alloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));

        printf("B_LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h) = %d \n", LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
#endif
        if (!cbuf) {
            //printf("app_ls_display_map_init malloc fail \n");
            ASSERT(cbuf);
        }
        memset(cbuf, 0, LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
    }
    gps_map_info.map_ratio[0].buff = cbuf;
#else
    if (NULL == cbuf) {
        printf("");
#if 0
        origin_map_cache = app_canvas_mem_alloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
#else
        cbuf = app_canvas_mem_alloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));

        printf("B_LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h) = %d \n", LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
#endif
        if (!cbuf) {
            //printf("app_ls_display_map_init malloc fail \n");
            ASSERT(cbuf);
        }
        memset(cbuf, 0, LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
    }
    if (NULL == cbuf11) {
        printf("");
#if 0
        origin_map_cache = app_canvas_mem_alloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
#else
        cbuf11 = app_canvas_mem_alloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
#endif
        if (!cbuf11) {
            //printf("app_ls_display_map_init malloc fail \n");
            ASSERT(cbuf11);
        }
        memset(cbuf11, 0, LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
    }
    if (NULL == cbuf2) {
        printf("");
#if 0
        origin_map_cache = app_canvas_mem_alloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
#else
        cbuf2 = app_canvas_mem_alloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
#endif
        if (!cbuf2) {
            //printf("app_ls_display_map_init malloc fail \n");
            ASSERT(cbuf2);
        }
        memset(cbuf2, 0, LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
    }

    gps_map_info.map_ratio[0].buff = cbuf;
    gps_map_info.map_ratio[1].buff = cbuf11;
    gps_map_info.map_ratio[2].buff = cbuf2;
#endif

}




#ifdef EN_SWITCH_JLINK_DBGUART
static uint8_t app_setting_dvlp_get_jlink_status(void)
{
    uint32_t *pa18_pinmux = (uint32_t *)0x5000307c; //PAD_PA18
    uint32_t *pa19_pinmux = (uint32_t *)0x50003080; //PAD_PA19

    if ((0x02 == ((*pa18_pinmux) & 0xF)) && (0x02 == ((*pa19_pinmux) & 0xF))) {
        return 1;
    } else {
        return 0;
    }
}

static void app_setting_dlvp_set_jlink_uart_switch(lv_event_t *e)
{
    uint32_t *pa18_pinmux = (uint32_t *)0x5000307c; //PAD_PA18
    uint32_t *pa19_pinmux = (uint32_t *)0x50003080; //PAD_PA19

    //printf("app_setting_dlvp_set_jlink_uart_switch(PA18=%x,PA19=%x)", *pa18_pinmux, *pa19_pinmux);


    lv_obj_t *obj = lv_event_get_target(e);
    lv_event_code_t event = lv_event_get_code(e);

    if (LV_EVENT_VALUE_CHANGED == event) {
        if ((lv_obj_get_state(obj)&LV_STATE_CHECKED)) { // ON
            //printf("Switch to Jlink");
            //HAL_PIN_Set(PAD_PA18, SWDIO, PIN_PULLDOWN, 1);
            //HAL_PIN_Set(PAD_PA19, SWCLK, PIN_PULLDOWN, 1);
            *pa18_pinmux = 0x2D2;
            *pa19_pinmux = 0x2D2;

#if 0//def FINSH_USING_MSH
            msh_set_console("segger");
#endif /* FINSH_USING_MSH */
        } else { //off
            //printf("Switch to DBG UART");
            //HAL_PIN_Set(PAD_PA18, USART1_RXD, PIN_PULLUP, 1);
            //HAL_PIN_Set(PAD_PA19, USART1_TXD, PIN_PULLUP, 1);
            *pa18_pinmux = 0x2F4;
            *pa19_pinmux = 0x2B4;

#if 0//def FINSH_USING_MSH
            msh_set_console("uart1");
#endif /* FINSH_USING_MSH */
        }


        if (lv_obj_get_state(obj)&LV_STATE_CHECKED) {
            lv_obj_add_state(obj, LV_STATE_PRESSED);
        }
    }
}

#endif /* EN_SWITCH_JLINK_DBGUART */


static void btn_close_event_callback(lv_event_t *e)
{
    lv_event_code_t event = lv_event_get_code(e);

    if (LV_EVENT_SHORT_CLICKED == event) {
        gui_app_goback();

    }
}

// if enable elm, initialize and mount it as soon as possible
extern int elm_init(void);
extern void register_nand_device(uint32_t flash_base, uint32_t offset, uint32_t size, char *name);

#define NAND_MTD_NAME    "mpi3"


// dfs_file_open stub: see gui_stub.h

extern int search_map_dir(char *path);



//int scale_count = 18;
extern int scale_count;

//void canvas_reflash();


//当前地图控件的展示状态
static int widget_show_status = 1;

lv_timer_t *reflash_task1 = NULL;


/***********************************************
*
*功能描述：隐藏所有的控件，便于展示对应的小界面
*
*
************************************************/
void map_hide_all(void)
{
    widget_show_status = 0;

    lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(lv_scr_act(), LV_OBJ_FLAG_HIDDEN);
//	lv_obj_add_flag(origin_canvas, LV_OBJ_FLAG_HIDDEN);
    lv_timer_del(reflash_task1);
    reflash_task1 = NULL;

}

/***********************************************
*
*功能描述：展示所有的控件
*
*
************************************************/
void map_show_all()
{
    widget_show_status = 1;

    lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(lv_scr_act(), LV_OBJ_FLAG_HIDDEN);
//	lv_obj_clear_flag(origin_canvas, LV_OBJ_FLAG_HIDDEN);
}



void app_jump_trail(void);
void app_jump_tool(void);




static void map_tool_event_callback(lv_event_t *e)
{

    lv_obj_t *obj = lv_event_get_target(e);
    lv_event_code_t event = lv_event_get_code(e);

    if (LV_EVENT_SHORT_CLICKED == event) {
        //printf("MAP_TOOL \n");
        map_hide_all();
//		lv_obj_del(origin_canvas);
//		origin_canvas = NULL;
        if (gui_app_is_page_present("tool")) {
            //printf("1283716782 \n");
            gui_app_goback_to_page("tool");
        } else {
            //printf("907865756785 \n");
            app_jump_tool();
        }
    }
    if (LV_EVENT_FOCUSED == event) {
        //TODO:
        //lv_group_focus_obj(obj);
        //lv_list_focus(obj, LV_ANIM_ON);
    }
}




static void map_return_event_callback(lv_event_t *e)
{

    lv_obj_t *obj = lv_event_get_target(e);
    lv_event_code_t event = lv_event_get_code(e);

    if (LV_EVENT_RELEASED == event) {
        printf("MAP_CURRENT \n");
        //将当前点赋值给地图中心点，即即将要绘制的地图中心点就是当前点
//	    m_draw_coord = m_cur_coord;
//	    //设置地图状态，需要在刷新的时候，能够触发line：648的map_draw重新绘制
//	    map_status = IDLE_STATUS;
//	    // 刷新canvas
//	    lv_obj_invalidate(origin_canvas);
//		map_draw(scale_count);
//		canvas_reflash();
        return_cur_pos_handle();

    }
    if (LV_EVENT_FOCUSED == event) {
        //TODO:
        //lv_group_focus_obj(obj);
        //lv_list_focus(obj, LV_ANIM_ON);
    }

}





/*********************** 这个函数的作用是将parent对象的所有子对象添加到默认的组中 **********************************/
static void add_childrens_to_group(const lv_obj_t *parent)
{
    lv_group_t *list_group = lv_group_get_default();

    for (int32_t id = 0; id < lv_obj_get_child_cnt(parent); id++) {
        lv_group_add_obj(list_group, lv_obj_get_child(parent, id));
    }
}

/*********************** 这个函数的作用是移除parent对象的所有子对象 **********************************/
static void rm_childrens_from_group(const lv_obj_t *parent)
{
    lv_group_t *list_group = lv_group_get_default();

    for (int32_t id = 0; id < lv_obj_get_child_cnt(parent); id++) {
        lv_group_remove_obj(lv_obj_get_child(parent, id));
    }
}

static void coord_scale()
{
    //printf("coord_scale:the_scale_count = %d \n", scale_count);
    for (int i = 0 ; i < NUM_MAP_TXT; i++) {
        //printf("kkkasdu = %d \n",scale_count - 13);
        if (p_app_map->lbl[i] == NULL) {
            //printf("JHJKHJHJH \n");
            break;
        }
        if (i == scale_count - 13) {
            //printf("ttttt = %d \n",i);
            lv_obj_clear_flag(p_app_map->lbl[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(p_app_map->lbl[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
}


char scale_num[6][5] = {"1km", "500m", "200m", "100m", "50m", "20m"};

#include <time.h>
struct tm *time_info;
struct tm time_use;

time_t time_use_sec = 0;
time_t time_use_start = 0;


//typedef struct
//{
//	time_t time_record;
//	time_t time_return;
//	time_t time_nav;
//}time_start;
//
//time_start map_start_time;



//static void get_record_time(tm* cur)
//{
//
//
//}

//static void set_record_time()
//{
//	time_t raw_time;
//    time(&raw_time);
//    time_source = localtime(&raw_time);
//	//printf("time_source_reset_time:  %d:%d:%d - %d:%d:%d - %d\n", time_source->tm_year, time_source->tm_mon, time_source->tm_mday, time_source->tm_hour, time_source->tm_min, time_source->tm_sec, time_source->tm_wday);
//}

typedef struct {
    int hours;
    int minutes;
    int seconds;
} TimeDifference;

TimeDifference calculate_time_difference(time_t start, time_t end)
{
//	if(mode == NAV_MODE)
//	{
//		time_t diff = end - start.time_nav;
//	}
//	else if(mode == REC_MODE)
//	{
//		time_t diff = end - start.time_record;
//	}
//	else if(mode == RET_MODE)
//	{
//		time_t diff = end - start.time_return;
//	}
    TimeDifference result;
    //printf("oooooooooooooo \n");
    if (start == 0) {
        result.hours = 0;
        result.minutes = 0;
        result.seconds = 0;
        return result;
    }
    //printf("1qqqqqqqqqqqqqqqq \n");
    time_t diff = end - start;

    int hours = diff / 3600;
    int minutes = (diff % 3600) / 60;
    int seconds = diff % 60;
    //printf("65555555555555 \n");
    result.hours = hours;
    result.minutes = minutes;
    result.seconds = seconds;

    return result;
}

#if 0

extern int read_point(touch_msg_t p_msg);
extern int init(void);

#endif

/**
 * @brief updata_task1_cb 数据更新回调任务
 *
 * @param tmr
 */
void updata_task1_cb(lv_timer_t *tmr)
{
//    ESP_LOGI(TAG, "Enter lv_timer cb");

    /*更新显示数据*/
//    lv_label_set_text_fmt(ui_accex, "%.2f", acce.acce_x);
//    lv_label_set_text_fmt(ui_accey, "%.2f", acce.acce_y);
//    lv_label_set_text_fmt(ui_accez, "%.2f", acce.acce_z);
//
//    lv_label_set_text_fmt(ui_gyrox, "%.2f", gyro.gyro_x);
//    lv_label_set_text_fmt(ui_gyroy, "%.2f", gyro.gyro_y);
//    lv_label_set_text_fmt(ui_gyroz, "%.2f", gyro.gyro_z);
//
//    lv_label_set_text_fmt(ui_CalenderScreen_Label7, "Mpu_T: %.2f°", temp.temp);

    time_t raw_time;
    time(&raw_time);
    time_info = localtime(&raw_time);
    lv_label_set_text_fmt(p_app_map->time, "%02d:%02d", time_info->tm_hour, time_info->tm_min);
    //printf("service_reset_time_info:  %d:%d:%d - %d:%d:%d - %d\n", time_info->tm_year, time_info->tm_mon, time_info->tm_mday, time_info->tm_hour, time_info->tm_min, time_info->tm_sec, time_info->tm_wday);

    time_use_start = get_rec_starttime();
    time_use_sec = time(NULL);
    TimeDifference time_now = calculate_time_difference(time_use_start, time_use_sec);

    //printf("LLL_the_time_use_sec = %d \n",time_use_sec);
    //printf("LLL_the_time_use_start = %d \n",time_use_start);

    lv_label_set_text_fmt(p_app_map->use_time, "%02d:%02d:%02d", time_now.hours, time_now.minutes, time_now.seconds);

}




void app_map_reset_time(void *parameter)
{

#ifdef WIN32
    __time32_t raw_time;
    _time32(&raw_time);
    time_info = _localtime32(&raw_time);
#else
    time_t raw_time;
    time(&raw_time);
    time_info = localtime(&raw_time);

//	time_t raw_time_use_time;
//    time(&time_use_sec);

    time_use_sec = time(NULL);
    //printf("LLL_the_time_use_sec = %d \n",time_use_sec);
    //printf("LLL_the_time_use_start = %d \n",time_use_start);

    TimeDifference time_now = calculate_time_difference(time_use_start, time_use_sec);

    //printf("28376426367 \n");
    gmtime_r(&time_use_sec, &time_use);

    //printf("903485907329842893 \n");
    //printf("service_reset_time_now:  %d:%d:%d \n", time_now.hours,time_now.minutes,time_now.seconds);
#endif
//    latched_clock = clock();
//    total_milliseconds = (((time_info->tm_hour * 60) + time_info->tm_min) * 60 + time_info->tm_sec) * 1000;

    //printf("20934898728 \n");
//	lv_label_set_text_fmt(p_app_map->time, "%02d:%02d", time_info->tm_hour, time_info->tm_min);
    //printf("odufw73897 \n");
//	lv_label_set_text_fmt(p_app_map->use_time, "%02d:%02d:%02d", time_info->tm_hour,time_info->tm_min, time_info->tm_sec);

//	lv_label_set_text_fmt(p_app_map->use_time, "%02d:%02d:%02d", time_now.hours,time_now.minutes,time_now.seconds);
//	lv_label_set_text_fmt(p_app_map->use_time, "%02d \n 用时",time_now.seconds);

    //printf("service_reset_time_info:  %d:%d:%d - %d:%d:%d - %d\n", time_info->tm_year, time_info->tm_mon, time_info->tm_mday, time_info->tm_hour, time_info->tm_min, time_info->tm_sec, time_info->tm_wday);

}

static u16 map_timer_handle = 0; /* JL: 用sys_timer代替rt_timer */

static int map_timer_start(void)
{
    if (map_timer_handle == 0) {
        map_timer_handle = sys_timer_add(NULL, app_map_reset_time, 1000);
    }
    return map_timer_handle ? 0 : -1;
}

static int map_timer_stop(void)
{
    if (map_timer_handle) {
        sys_timer_del(map_timer_handle);
        map_timer_handle = 0;
    }
    return 0;
}


static void map_timer_create(void)
{
    if (map_timer_handle == 0) {
        map_timer_handle = sys_timer_add(NULL, app_map_reset_time, 1000);
        ASSERT(map_timer_handle);
    }

    map_timer_start();
}


static void map_nav_select_event_callback(lv_event_t *e)
{

    lv_obj_t *obj = lv_event_get_target(e);
    lv_event_code_t event = lv_event_get_code(e);

    if (LV_EVENT_SHORT_CLICKED == event) {
        //printf("kkkkkkkkkkk \n");
        lv_obj_add_flag(p_app_map->btn[BTN_MAP_NAV0], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(p_app_map->btn[BTN_MAP_NAV1], LV_OBJ_FLAG_HIDDEN);
    }
    if (LV_EVENT_FOCUSED == event) {

    }
}

static void map_nav_select1_event_callback(lv_event_t *e)
{

    lv_obj_t *obj = lv_event_get_target(e);
    lv_event_code_t event = lv_event_get_code(e);

    if (LV_EVENT_SHORT_CLICKED == event) {
        //printf("kkkkkkkkkkk \n");
        lv_obj_add_flag(p_app_map->btn[BTN_MAP_NAV0], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(p_app_map->btn[BTN_MAP_NAV1], LV_OBJ_FLAG_HIDDEN);
        change_start_point_handle();

    }
    if (LV_EVENT_FOCUSED == event) {

    }
}


static void map_out_trk_event_callback(lv_event_t *e)
{

    lv_obj_t *obj = lv_event_get_target(e);
    lv_event_code_t event = lv_event_get_code(e);

    if (LV_EVENT_SHORT_CLICKED == event) {
        //printf("uuuuuuuuu \n");
        lv_obj_add_flag(p_app_map->btn[BTN_MAP_OUT_TRK], LV_OBJ_FLAG_HIDDEN);
    }
    if (LV_EVENT_FOCUSED == event) {

    }
}


void canvas_flash_fun();


lv_timer_t *updata_task1 = NULL;







void app_map_init(app_map_t* parent)
{
    printf("");

    //创建放大按钮
    parent->btn[BTN_MAP_ENLARGE] = lv_button_create(lv_layer_top());
    //lv_imgbtn_set_src(parent->btn[BTN_MAP_ENLARGE], LV_IMGBTN_STATE_RELEASED, NULL, LV_EXT_IMG_GET(map_enlarge), NULL);
    lv_obj_set_pos(parent->btn[BTN_MAP_ENLARGE], 280, 100);
    lv_obj_set_size(parent->btn[BTN_MAP_ENLARGE], 64, 64);
    lv_obj_add_event_cb(parent->btn[BTN_MAP_ENLARGE], enlarge_event_callback, LV_EVENT_ALL, 0);

    printf("");
    //创建缩小按钮
    parent->btn[BTN_MAP_REDUCE] = lv_button_create(lv_layer_top());
    // lv_imgbtn_set_src(parent->btn[BTN_MAP_REDUCE], LV_IMGBTN_STATE_RELEASED, NULL, LV_EXT_IMG_GET(map_reduce), NULL);
    lv_obj_set_pos(parent->btn[BTN_MAP_REDUCE], 280, 300);
    lv_obj_set_size(parent->btn[BTN_MAP_REDUCE], 64, 64);
    lv_obj_add_event_cb(parent->btn[BTN_MAP_REDUCE], reduce_event_callback, LV_EVENT_ALL, 0);

    //创建地图工具箱按钮
    parent->btn[BTN_MAP_MENU] = lv_button_create(lv_layer_top());
    //lv_imgbtn_set_src(parent->btn[BTN_MAP_MENU], LV_IMGBTN_STATE_RELEASED, NULL, LV_EXT_IMG_GET(map_menu), NULL);
    lv_obj_set_pos(parent->btn[BTN_MAP_MENU], 50, 100);
    lv_obj_set_size(parent->btn[BTN_MAP_MENU], 64, 64);
    lv_obj_add_event_cb(parent->btn[BTN_MAP_MENU], map_tool_event_callback, LV_EVENT_ALL, 0);

    printf("");
    //创建回到当前点按钮
    parent->btn[BTN_MAP_CURRENT] = lv_button_create(lv_layer_top());
    //lv_imgbtn_set_src(parent->btn[BTN_MAP_CURRENT], LV_IMGBTN_STATE_RELEASED, NULL, LV_EXT_IMG_GET(map_current), NULL);
    lv_obj_set_pos(parent->btn[BTN_MAP_CURRENT], 50, 300);
    lv_obj_set_size(parent->btn[BTN_MAP_CURRENT], 64, 64);
    lv_obj_add_event_cb(parent->btn[BTN_MAP_CURRENT], map_return_event_callback, LV_EVENT_ALL, 0);

    //创建回到当前点按钮
    parent->btn[BTN_MAP_NAV0] = lv_button_create(lv_layer_top());
    //lv_imgbtn_set_src(parent->btn[BTN_MAP_NAV0], LV_IMGBTN_STATE_RELEASED, NULL, LV_EXT_IMG_GET(map_nav0), NULL);
    lv_obj_set_pos(parent->btn[BTN_MAP_NAV0], 84, 150);
    lv_obj_set_size(parent->btn[BTN_MAP_NAV0], 200, 60);
    lv_obj_add_flag(parent->btn[BTN_MAP_NAV0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(parent->btn[BTN_MAP_NAV0], map_nav_select_event_callback, LV_EVENT_ALL, 0);

    //创建回到当前点按钮
    parent->btn[BTN_MAP_NAV1] = lv_button_create(lv_layer_top());
    //lv_imgbtn_set_src(parent->btn[BTN_MAP_NAV1], LV_IMGBTN_STATE_RELEASED, NULL, LV_EXT_IMG_GET(map_nav1), NULL);
    lv_obj_set_pos(parent->btn[BTN_MAP_NAV1], 84, 250);
    lv_obj_set_size(parent->btn[BTN_MAP_NAV1], 200, 60);
    lv_obj_add_flag(parent->btn[BTN_MAP_NAV1], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(parent->btn[BTN_MAP_NAV1], map_nav_select1_event_callback, LV_EVENT_ALL, 0);



    printf("");
    parent->img[IMG_MAP_NORTH] = lv_image_create(lv_layer_top());
    //lv_image_set_src(parent->img[IMG_MAP_NORTH], LV_EXT_IMG_GET(map_north));
    lv_obj_set_pos(parent->img[IMG_MAP_NORTH], 60, 50);
    lv_obj_set_size(parent->img[IMG_MAP_NORTH], 16, 28);

    printf("");
    parent->img[IMG_MAP_SCALE] = lv_image_create(lv_layer_top());
    //lv_image_set_src(parent->img[IMG_MAP_SCALE],LV_EXT_IMG_GET(map_scale));
    lv_obj_set_pos(parent->img[IMG_MAP_SCALE], 153, 370);
    lv_obj_set_size(parent->img[IMG_MAP_SCALE], 62, 6);

//	printf("");
//	parent->img[IMG_MAP_TIME_USE] = lv_image_create(lv_layer_top());
//	lv_image_set_src(parent->img[IMG_MAP_TIME_USE],LV_EXT_IMG_GET(map_time_use));
//    lv_obj_set_pos(parent->img[IMG_MAP_TIME_USE], 59, 100);
//	lv_obj_set_size(parent->img[IMG_MAP_TIME_USE], 250, 150);

    printf("");
    parent->btn[BTN_MAP_OUT_TRK] = lv_button_create(lv_layer_top());
    //lv_image_set_src(parent->btn[BTN_MAP_OUT_TRK],LV_EXT_IMG_GET(map_out_trk));
    lv_obj_set_pos(parent->btn[BTN_MAP_OUT_TRK], 84, 370);
    lv_obj_set_size(parent->btn[BTN_MAP_OUT_TRK], 200, 60);
    lv_obj_add_flag(parent->btn[BTN_MAP_OUT_TRK], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(parent->btn[BTN_MAP_OUT_TRK], map_out_trk_event_callback, LV_EVENT_ALL, 0);

    printf("");
    parent->label_tip = lv_label_create(parent->btn[BTN_MAP_OUT_TRK]);

    lv_obj_add_flag(parent->btn[BTN_MAP_OUT_TRK], LV_OBJ_FLAG_HIDDEN);


//	p_app_map->task = lv_task_create(img_animation, 50, LV_TASK_PRIO_MID, (void *)0);



//	parent->img[IMG_MAP_NAV_SELECT] = lv_image_create(lv_layer_top());
//	lv_image_set_src(parent->img[IMG_MAP_NAV_SELECT],LV_EXT_IMG_GET(map_nav_select));
//    lv_obj_set_pos(parent->img[IMG_MAP_NAV_SELECT], 0, 0);
//	lv_obj_set_size(parent->img[IMG_MAP_NAV_SELECT], 368, 448);
//	lv_obj_add_flag(parent->img[IMG_MAP_NAV_SELECT], LV_OBJ_FLAG_HIDDEN);



    for (int i = 0; i < NUM_MAP_TXT; i++) {
//		//printf("7891278917268 \n");
        parent->lbl[i] = lv_label_create(lv_layer_top());
//		//printf("12312312312 \n");
//		lv_obj_set_pos(parent->lbl[i], 195, 340);

//		//printf("634323 \n");
        lv_label_set_text(parent->lbl[i], scale_num[i]);

        lv_obj_align_to(parent->lbl[i], parent->img[IMG_MAP_SCALE], LV_ALIGN_CENTER, 0, -10);
//		//printf("892019379 \n");
//			lv_obj_add_flag(parent->lbl[i], LV_OBJ_FLAG_HIDDEN);
//		//printf("098986877 \n");
    }
//	printf("");





    //****************** 展示当前时间 *****************************
    parent->time = lv_label_create(lv_layer_top());
    lv_label_set_text_fmt(parent->time, "%02d : %02d", time_info->tm_hour, time_info->tm_min);
//		lv_obj_add_style(parent->time, &data->style_txt[0], LV_PART_MAIN);
    lv_obj_align(parent->time, LV_ALIGN_CENTER, 0, -150);

    //****************** 展示已用时间 *****************************
    parent->use_time = lv_label_create(lv_layer_top());
    lv_label_set_text_fmt(parent->use_time, "%02d : %02d : %02d", 0, 0, 0);
//		lv_obj_add_style(parent->time, &data->style_txt[0], LV_PART_MAIN);
    lv_obj_align(parent->use_time, LV_ALIGN_CENTER, 0, -120);


    origin_canvas = lv_canvas_create(lv_scr_act());
//	lv_obj_add_flag(origin_canvas,LV_OBJ_FLAG_FLOATING);
//	lv_obj_set_x(origin_canvas,-40);
//	lv_obj_set_y(origin_canvas,0);

//		map_timer_create();
//		app_map_reset_time();

    updata_task1 = lv_timer_create(updata_task1_cb, 1000, 0);

    //增加地图拖动
//	lv_example_btn_all();




}




extern int map_task_start(void);

static void on_start(void)
{
    printf("");
    if (p_app_map == NULL) {
        //申请3buffer的内存空间
        app_ls_map_origin_init();
        // set_map_run_status(1);
        //地图控件展示状态置1
        widget_show_status = 1;

        printf("wjcioewiocnwenb \n");
        //    ASSERT(NULL == p_app_map);
        p_app_map = (app_map_t *) lv_malloc(sizeof(app_map_t));
        memset(p_app_map, 0, sizeof(app_map_t));


        app_map_init(p_app_map);

        //创建地图任务
        map_task_start();
    } else {
//		//printf("re_create_canvas \n");
        origin_canvas = lv_canvas_create(lv_scr_act());
    }







#if 0
    cust_trans_anim_config(CUST_ANIM_TYPE_0, NULL);
#else
    /******************* 动画配置 ************************/
    gui_app_trans_anim_t enter_anim_cfg, exit_anim_cfg;

    gui_app_trans_anim_init_cfg(&enter_anim_cfg, GUI_APP_TRANS_ANIM_NONE);
    gui_app_trans_anim_init_cfg(&exit_anim_cfg, GUI_APP_TRANS_ANIM_NONE);
    gui_app_set_enter_trans_anim(&enter_anim_cfg);
    gui_app_set_exit_trans_anim(&exit_anim_cfg);
    gui_app_set_trans_anim_prio(1, -1);
#endif

}





//************** 蓝色指北针的位置 ********************************************
int point_x = 0;
int point_y = 0;


void show_cur_scale(lv_obj_t* canvas)
{
    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    //		label_dsc.font = &font28;
//		label_dsc.font = &lv_font_myfont_16;
//		label_dsc.ofs_x = 0;
//		label_dsc.ofs_y = 0;
    label_dsc.color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_bg_color = lv_color_make(0x00, 0x00, 0x00);

    lv_draw_image_dsc_t draw_dsc;

    lv_draw_image_dsc_init(&draw_dsc);


    lv_canvas_draw_img(canvas, 400, 150, LV_EXT_IMG_GET(map_scale), &draw_dsc);

    char scale_num[6][5] = {"1km", "500m", "200m", "100m", "50m", "20m"};

    int show_index = scale_count - 13;

    lv_canvas_draw_text(canvas, 400, 150, 50, &label_dsc, scale_num[show_index]);

}

#define TEST_CHAR_TI_IMG (1)


#if TEST_CHAR_TI_IMG


//建筑物名称
static gps_map_name_t map_show_building_new[MAP_BUILDING_COUNT_NEW];
//POI名称
static gps_map_name_t map_show_poi_new[MAP_BUILDING_COUNT_NEW];
//道路名称
static gps_map_road_name_t map_show_roads_new[MAP_BUILDING_COUNT_NEW];


// UTF-8字符信息结构体
typedef struct {
    uint8_t bytes[4];    // 存储字符的UTF-8字节
    int length;          // 字符占用的字节数（1-4）
    char display[5];     // 用于显示字符（需要4个字节+1个终止符）
} UTF8Char;

// UTF-8字符串解析结果
typedef struct {
    UTF8Char *characters;  // 字符数组
    int count;             // 字符个数
    int total_bytes;       // 总字节数
} UTF8StringInfo;

// 判断UTF-8字符的字节数
int get_utf8_char_length(uint8_t first_byte)
{
    if ((first_byte & 0x80) == 0x00) {        // 0xxxxxxx - 1字节
        return 1;
    } else if ((first_byte & 0xE0) == 0xC0) { // 110xxxxx - 2字节
        return 2;
    } else if ((first_byte & 0xF0) == 0xE0) { // 1110xxxx - 3字节
        return 3;
    } else if ((first_byte & 0xF8) == 0xF0) { // 11110xxx - 4字节
        return 4;
    }
    return 0; // 无效的UTF-8起始字节
}

// 解析UTF-8字符串并返回详细信息
UTF8StringInfo parse_utf8_string(const uint8_t* utf8_str)
{
    UTF8StringInfo result = { NULL, 0, 0 };

    if (!utf8_str) {
        return result;
    }

    // 先遍历一次计算字符数
    int char_count = 0;
    int i = 0;
    while (utf8_str[i]) {
        int char_len = get_utf8_char_length(utf8_str[i]);
        if (char_len == 0 || utf8_str[i] == '\0') {
            break; // 无效UTF-8或结束符
        }
        char_count++;
        i += char_len;
    }

    // 分配内存存储字符信息
    result.total_bytes = i;
    result.count = char_count;
    result.characters = (UTF8Char*)malloc(char_count * sizeof(UTF8Char));

    if (!result.characters) {
        result.count = 0;
        return result;
    }

    // 第二次遍历提取字符信息
    i = 0;
    for (int idx = 0; idx < char_count; idx++) {
        int char_len = get_utf8_char_length(utf8_str[i]);

        // 存储字符字节
        result.characters[idx].length = char_len;
        for (int j = 0; j < char_len; j++) {
            result.characters[idx].bytes[j] = utf8_str[i + j];
            result.characters[idx].display[j] = utf8_str[i + j];
        }
        result.characters[idx].display[char_len] = '\0'; // 添加终止符

        i += char_len;
    }

    return result;
}


// 打印UTF-8字符串的解析结果
void print_utf8_string_info(const UTF8StringInfo* info)
{
    if (!info || !info->characters) {
        printf("无效的字符串信息\n");
        return;
    }

    printf("字符总数: %d\n", info->count);
    printf("总字节数: %d\n", info->total_bytes);
    printf("平均每个字符字节数: %.2f\n", info->count > 0 ?
           (float)info->total_bytes / info->count : 0.0);

    printf("\n详细字符信息:\n");
    printf("============\n");

    for (int i = 0; i < info->count; i++) {
        const UTF8Char* ch = &info->characters[i];

        // 判断字符类型
        const char *type_str;
        if (ch->length == 1) {
            type_str = "ASCII";
        } else if (ch->length == 2) {
            type_str = "2字节UTF-8";
        } else if (ch->length == 3) {
            type_str = "3字节UTF-8 (如中文)";
        } else {
            type_str = "4字节UTF-8 (如表情)";
        }

        printf("字符 #%d:\n", i + 1);
        printf("  显示: %s\n", ch->display);
        printf("  字节数: %d\n", ch->length);
        printf("  类型: %s\n", type_str);
        printf("  字节序列: ");
        for (int j = 0; j < ch->length; j++) {
            printf("0x%02X ", ch->bytes[j]);
        }
        printf("\n  二进制: ");
        for (int j = 0; j < ch->length; j++) {
            printf("%c%c%c%c%c%c%c%c ",
                   (ch->bytes[j] & 0x80) ? '1' : '0',
                   (ch->bytes[j] & 0x40) ? '1' : '0',
                   (ch->bytes[j] & 0x20) ? '1' : '0',
                   (ch->bytes[j] & 0x10) ? '1' : '0',
                   (ch->bytes[j] & 0x08) ? '1' : '0',
                   (ch->bytes[j] & 0x04) ? '1' : '0',
                   (ch->bytes[j] & 0x02) ? '1' : '0',
                   (ch->bytes[j] & 0x01) ? '1' : '0');
        }
        printf("\n");
    }
}

// 释放UTF8StringInfo结构体内存
void free_utf8_string_info(UTF8StringInfo* info)
{
    if (info && info->characters) {
        free(info->characters);
        info->characters = NULL;
        info->count = 0;
        info->total_bytes = 0;
    }
}

extern void display_kept_elements(gps_map_name_t buildings[], int building_size, int building_keep[],
                                  gps_map_name_t pois[], int poi_size, int poi_keep[],
                                  gps_map_road_name_new_t roads[], int road_size, int road_keep[]);
extern int cycle_filter_to_10_elements(gps_map_name_t buildings[], int building_size, int building_keep[],
                                       gps_map_name_t pois[], int poi_size, int poi_keep[],
                                       gps_map_road_name_new_t roads[], int road_size, int road_keep[]);
extern gps_map_road_name_new_t map_roads_new_new[3][MAP_BUILDING_COUNT_NEW];



void show_name_and_contour_new(lv_obj_t* canvas)
{
    printf("TEST0203:show_name_and_contour_new! \n");

    // return ;

#if CANVAS_TEST_CONFIG

    return ;

#endif

    int map_index = gps_map_info.show_index;

    // for(int i = 0; i < 5; i++)
    // {
    // 	// lv_obj_add_flag(test_label[i], LV_OBJ_FLAG_HIDDEN);
    // }

    lv_draw_rect_dsc_t rect_dsc;
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.bg_opa = LV_OPA_50;
    rect_dsc.border_width = 1;
    rect_dsc.border_opa = LV_OPA_COVER;
    rect_dsc.border_color = lv_color_black();


    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    // 检查字体是否正确初始化
    label_dsc.font = NULL /* TODO: lv_my_font */;  // 确保这个字体已正确加载

    // 调试：打印字体信息
    printf("Font address: %p\n", label_dsc.font);
    printf("Font line height: %d\n", label_dsc.font->line_height);
    printf("Font baseline: %d\n", label_dsc.font->base_line);
    label_dsc.ofs_x = 0;
    label_dsc.ofs_y = 0;
    label_dsc.color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_bg_color = lv_color_make(0x00, 0x00, 0x00);

    memset(map_show_building_new, 0, sizeof(map_show_building_new));
    memset(map_show_poi_new, 0, sizeof(map_show_poi_new));
    memset(map_show_roads_new, 0, sizeof(map_show_roads_new));
    get_map_building_contour_new(map_show_building_new, map_show_roads_new, map_show_poi_new, map_index);


    // 竖直展示道路名字
    extern mlp_map_module_t m_modules[8];
    extern void shp_draw_roads_name_utf8_full_debug(mlp_map_module_t* pmodule, int map_index);
    shp_draw_roads_name_utf8_full_debug(&m_modules[0], map_index);


    //不直接展示，先获取道路名称的字符范围和面积，再进行绘制







    int road_size = 5;
    int building_size = 5;
    int poi_size = 5;

    // 2. 定义保留标记数组（与原始数组长度一致）
    int building_keep[5] = {0};
    int poi_keep[5] = {0};
    int road_keep[5] = {0};



    printf("TEST0203:All_name_arry! \n");
    for (int i = 0; i < MAP_BUILDING_COUNT_NEW; i++) {
        printf("Building=%s-[%d]-[%d,%d],[%d,%d] \n",
               map_show_building_new[i].building_name, i,
               map_show_building_new[i].building_text_region[0].x,
               map_show_building_new[i].building_text_region[0].y,
               map_show_building_new[i].building_text_region[1].x,
               map_show_building_new[i].building_text_region[1].y
              );
    }
    for (int i = 0; i < MAP_BUILDING_COUNT_NEW; i++) {
        printf("POI=%s-[%d]-[%d,%d],[%d,%d] \n",
               map_show_poi_new[i].building_name, i,
               map_show_poi_new[i].building_text_region[0].x,
               map_show_poi_new[i].building_text_region[0].y,
               map_show_poi_new[i].building_text_region[1].x,
               map_show_poi_new[i].building_text_region[1].y
              );
    }
    for (int i = 0; i < MAP_BUILDING_COUNT_NEW; i++) {
        printf("ROADS=%s-[%d]-[%d,%d],[%d,%d] \n",
               map_show_poi_new[i].building_name, i,
               map_show_poi_new[i].building_text_region[0].x,
               map_show_poi_new[i].building_text_region[0].y,
               map_show_poi_new[i].building_text_region[1].x,
               map_show_poi_new[i].building_text_region[1].y
              );
    }






    // 3. 调用优化后的筛选函数（按循环顺序凑够 10 个）
    int kept_count = cycle_filter_to_10_elements(map_show_building_new, building_size, building_keep,
                     map_show_poi_new, poi_size, poi_keep,
                     map_roads_new_new[map_index], road_size, road_keep);

    for (int i = 0; i < MAP_BUILDING_COUNT_NEW; i++) {
        printf("building_keep[%d]-[%d] \n", i, building_keep[i]);
    }
    for (int i = 0; i < MAP_BUILDING_COUNT_NEW; i++) {
        printf("poi_keep[%d]-[%d] \n", i, poi_keep[i]);
    }
    for (int i = 0; i < MAP_BUILDING_COUNT_NEW; i++) {
        printf("road_keep[%d]-[%d] \n", i, road_keep[i]);
    }



    // 4. 输出结果并显示合法要素
    printf("Actually left kept_count = %d \n", kept_count);
    display_kept_elements(map_show_building_new, building_size, building_keep,
                          map_show_poi_new, poi_size, poi_keep,
                          map_roads_new_new[map_index], road_size, road_keep);


    for (int i = 0; i < MAP_BUILDING_COUNT_NEW; i++) {
        // 获取建筑物名
        char *name = map_show_poi_new[i].building_name;
        int len = strlen(name);
        int keep_flag = poi_keep[i];
        printf("SHOW_POI:_map_index = %d,name = %s,len = %d ,keep_flag = %d \n", map_index, map_show_poi_new[i].building_name, len, keep_flag);
        // 如果没有建筑物名，或者建筑物名太偏，则不予显示
        if (len <= 0 || map_show_poi_new[i].building_coord.x > gfx_wdth || (0 == keep_flag)) {
            continue;
        }

        printf("SHOW_POI:TEST____TEST_Over ! \n");
        // lv_canvas_draw_text(canvas, map_show_poi_new[i].building_coord.x - 50, map_show_poi_new[i].building_coord.y - 10, len*8, &label_dsc, name);
        int building_x = map_show_poi_new[i].building_text_region[0].x; // 最小x坐标
        int building_y = map_show_poi_new[i].building_text_region[0].y; // 最小y坐标


        lv_canvas_draw_text(canvas, building_x, building_y, len * 8, &label_dsc, name);
    }

    for (int i = 0; i < MAP_BUILDING_COUNT_NEW; i++) {
        // 获取建筑物名
        char *name = map_show_building_new[i].building_name;
        int len = strlen(name);
        int keep_flag = building_keep[i];
        printf("SHOW_BUILDING:_map_index = %d,name = %s,len = %d ,keep_flag = %d \n", map_index, map_show_building_new[i].building_name, len, keep_flag);

        // 如果没有建筑物名，或者建筑物名太偏，则不予显示
        if (len <= 0 || map_show_building_new[i].building_coord.x > gfx_wdth || (0 == keep_flag)) {
            continue;
        }
#if 1
#if 1	// 获取建筑物名的字符16进制数据

        int len_tmp = strlen(name);
        printf("The_name: \"%s\"\n", name);
        printf("The_len: %d bytes\n", len_tmp);
        printf("The_Hex:\n");

        for (int i = 0; i < len_tmp; i++) {
            printf("%02X ", (unsigned char)name[i]);
            if ((i + 1) % 16 == 0) {
                printf("\n");
            }
        }
        printf("\n");

        // 以C语言字符串格式输出
        printf("The_name_transform_to_C: ");
        for (int i = 0; i < len_tmp; i++) {
            printf("\\x%02X", (unsigned char)name[i]);
        }
        printf("\n");
#endif


        // 接下来就是获取这个字符串数据的单个字符表示
        UTF8StringInfo info = parse_utf8_string((uint8_t*)name);

        // 绘制
        for (int i = 0 ; i < info.count; i ++) {
            const UTF8Char* ch = &info.characters[i];
            char *name_tmp = (char*)ch->bytes;
            // printf("TEST0119: name_tmp = %s \n",name_tmp);
            // lv_canvas_draw_text(canvas, i*70, i*70, 60, &label_dsc, name_tmp);
        }

        // 释放
        if (info.characters) {
            print_utf8_string_info(&info);
            free_utf8_string_info(&info);
        }

        printf("SHOW_BUILDING:TEST____TEST_Over ! \n");
        // lv_canvas_draw_text(canvas, map_show_building_new[i].building_coord.x - 50, map_show_building_new[i].building_coord.y - 10, len*8, &label_dsc, name);
        int building_x = map_show_building_new[i].building_text_region[0].x; // 最小x坐标
        int building_y = map_show_building_new[i].building_text_region[0].y; // 最小y坐标
        lv_canvas_draw_text(canvas, building_x, building_y, len * 8, &label_dsc, name);
#else
        /************************ 运用长模式，建筑物名自动换行 ************************************/
        lv_obj_clear_flag(test_label[i], LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(test_label[i], name);
        lv_obj_set_pos(test_label[i], map_show_building[i].building_coord.x - 50, map_show_building[i].building_coord.y - 10);
        lv_label_set_long_mode(test_label[i], LV_LABEL_LONG_MODE_WRAP);

#endif
    }


    // ============== 结束 ==============
}





void test_draw_char(char* str, int char_x, int char_y, int last_x, int last_y)
{

    printf("TEST0202:test_draw_char:str=%s,[%d,%d] \n", str, char_x, char_y);
    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    // 检查字体是否正确初始化
    label_dsc.font = NULL /* TODO: lv_my_font */;  // 确保这个字体已正确加载

    // 调试：打印字体信息
    printf("Font address: %p\n", label_dsc.font);
    printf("Font line height: %d\n", label_dsc.font->line_height);
    printf("Font baseline: %d\n", label_dsc.font->base_line);
    label_dsc.ofs_x = 0;
    label_dsc.ofs_y = 0;
    label_dsc.color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_bg_color = lv_color_make(0x00, 0x00, 0x00);


    // 绘制单个的字符
    // lv_canvas_draw_text(origin_canvas,char_x, char_y, /*len**/8, &label_dsc, str);

    double ro_angle = 0;
    if (0 == last_x && 0 == last_y) {
        // ro_angle = 0;
    } else {
        ro_angle = slope_to_angle_road_pos(last_x, last_y, char_x, char_y);
    }

    printf("TEST0210:ro_angle = %f \n", ro_angle);

    draw_rotated_char(origin_canvas, str, char_x, char_y, ro_angle);
    // draw_rotated_char_transparent(origin_canvas,str,char_x, char_y,90);
}

//建筑物名称
static gps_map_name_t map_show_building[5];

//等高线
static gps_map_contour_t map_show_contour[10];


extern int name_show_flag;
/*********************************************************************
 *
 *  功能描述
 *    展示建筑物与等高线的接口
 *
 **********************************************************************/

void show_name_and_contour(lv_obj_t* canvas)
{
//	map_view_data_t *canvas_data = data->user_data;

//	if(name_show_flag == 0)
//	{
//		return ;
//	}
//	else
//	{
//		name_show_flag = 0;
//	}

    int map_index = gps_map_info.show_index;

//	lv_obj_t *canvas = NULL;
//	canvas = (lv_obj_t *)canvas_data->canvas[map_index];

    // 初始化字体样式
//		lv_style_init(&style_font);
//	//		lv_style_set_text_font(&style_font, &font28);
//		lv_style_set_text_font(&style_font,&lv_font_unscii_8);
//		lv_style_set_text_color(&style_font, lv_color_black());

    lv_draw_rect_dsc_t rect_dsc;
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.bg_opa = LV_OPA_50;
    rect_dsc.border_width = 1;
    rect_dsc.border_opa = LV_OPA_COVER;
    rect_dsc.border_color = lv_color_black();


    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    //		label_dsc.font = &font28;
//		label_dsc.font = &lv_font_unscii_8;
    label_dsc.ofs_x = 0;
    label_dsc.ofs_y = 0;
    label_dsc.color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_color = lv_color_make(0x00, 0x00, 0x00);
    label_dsc.sel_bg_color = lv_color_make(0x00, 0x00, 0x00);

    memset(map_show_building, 0, sizeof(map_show_building));
    memset(map_show_contour, 0, sizeof(map_show_contour));
    get_map_building_contour(map_show_building, map_show_contour, NULL, map_index);


    // 暂时每个画布最多显示5个建筑物名字
    for (int i = 0; i < 10; i++) {
        // 获取等高线
        char *name = map_show_contour[i].contour_size;
//		//printf("AX_map_index = %d,name = %s \n",map_index,gps_map_info.map_ratio[map_index].map_contour[i].contour_size);
        // 如果没有等高线，或者等高线太偏，则不予显示
        if (strlen(name) <= 0 || map_show_contour[i].contour_coord.x > 368) {
            continue;
        }

        // 在画布上画字符
        lv_canvas_draw_rect(canvas, map_show_contour[i].contour_coord.x - 5, map_show_contour[i].contour_coord.y - 5, 60, 30, &rect_dsc);

        lv_canvas_draw_text(canvas, map_show_contour[i].contour_coord.x, map_show_contour[i].contour_coord.y - 10, 60, &label_dsc, name);
    }

    for (int i = 0; i < 5; i++) {
        // 获取建筑物名
        char *name = map_show_building[i].building_name;
        int len = strlen(name);
//		printf("OK_map_index = %d,name = %s,len = %d \n",map_index,map_show_building[i].building_name,len);
        // 如果没有建筑物名，或者建筑物名太偏，则不予显示
        if (len <= 0 || map_show_building[i].building_coord.x > 368) {
            continue;
        }


        // 在画布上画字符
        lv_canvas_draw_rect(canvas, map_show_building[i].building_coord.x - 55, map_show_building[i].building_coord.y - 10, len * 8, 34, &rect_dsc);

        lv_canvas_draw_text(canvas, map_show_building[i].building_coord.x - 50, map_show_building[i].building_coord.y - 10, len * 8, &label_dsc, name);
    }


}



static int touch_status = 1;

static lv_obj_t *label = NULL;






//绘制其它的地图【向任务发送补充绘制的消息】
void draw_other_map(int map_index)
{
#if (CONFIGE_ONE_BUF == 1)
    return;
#else
//	printf("map_index=%d,scale_array_done[scale_count-13]=%d",map_index,gps_map_info.scale_array_done[scale_count - 13]);
    //当前画面绘制完成后，且当前点也绘制完成后，才会进行绘制补偿
    if (gps_map_info.scale_array_done[scale_count - 13] != 0) {
        printf("qqqqq \n");
        //如果更高|更低一级比例尺已经绘制，则无需补充绘制
        int other_scale = scale_count;
        if (other_scale == 13) {
            other_scale++;
        } else if (other_scale == 18) {
            other_scale--;
        }
//		printf("map_index=%d,scale_array_done[scale_count-12]=%d",other_scale - 12,gps_map_info.scale_array_done[other_scale - 12]);
//		printf("map_index=%d,scale_array_done[scale_count-14]=%d",other_scale - 14,gps_map_info.scale_array_done[other_scale - 14]);
        if (gps_map_info.scale_array_done[other_scale - 12] && gps_map_info.scale_array_done[other_scale - 14]) {

        } else {
            extern void map_draw_again();
            map_draw_again();
        }
    }
#endif
}



void other_map_func()
{
    if (map_status == FINISH_STATUS) {
        void *cur_thread = NULL; /* JL: 无rt_thread_self，调试用 */
//		//printf("yyyy_the_cur_thread = %s \n","unknown");
        set_map_page(PAGE_MAP);
        int cur_index = judge_buf_index(scale_count);
        draw_other_map(cur_index);
    }
}





void canvas_flash_fun()
{
    printf("widget_show_status=%d \n", widget_show_status);
//	if(origin_canvas !=NULL)
    if (1) {

        //add_childrens_to_group(p_app_map->list1);
        //创建画布
        if (widget_show_status == 0) {
            origin_canvas = lv_canvas_create(lv_scr_act());
        }
        lv_obj_invalidate(origin_canvas);
        int cur_index = judge_buf_index(scale_count);
        printf("cur_index=%d \n", cur_index);

        printf("gfx_hght=%d,gfx_wdth=%d \n", gfx_hght, gfx_wdth);
        lv_color_t *map_show_buf = gps_map_info.map_ratio[cur_index].buff;
        lv_canvas_set_buffer(origin_canvas, (void*)map_show_buf, gfx_wdth, gfx_hght, LV_COLOR_FORMAT_NATIVE);


        lv_obj_invalidate(origin_canvas);

//	lv_obj_add_flag(origin_canvas,LV_OBJ_FLAG_FLOATING);
//	lv_obj_set_x(origin_canvas,-40);
//	lv_obj_set_y(origin_canvas,0);
        // set_map_run_status(1);

//	printf("map_status = %d m_mode = %d m_data_ready = 0x%02x cur_index = %d \n", map_status, m_mode, map_data_ready(),cur_index);

        //只有等地图地图绘制完后，才画轨迹
        if ((map_data_ready() & 0x01) && map_status == MAP_STATUS) {
//		//printf("ppppppppp \n");
            map_draw_trk_and_dash();
        }

        lv_draw_image_dsc_t draw_dsc;

        lv_draw_image_dsc_init(&draw_dsc);

        void *cur_thread = NULL; /* JL: 无rt_thread_self，调试用 */
//	//printf("yyyy_the_cur_thread = %s \n","unknown");

        //************ 画出当前点 *********************************************
        if (map_status == FLUSH_STATUS) {

//		parent->img[IMG_MAP_CUR_POINT]
            gfx_point_t cur;
//		printf("*SOHDHIU_cur_coord.lat = %f , lon = %f \n", m_cur_coord.latitude, m_cur_coord.longitude);
//		printf("www_gps_map_info.map_ratio[%d].m_coord_min_track_arry.lon = %f ,lat = %f \n", cur_index, gps_map_info.map_ratio[cur_index].m_coord_min_track_arry.longitude, gps_map_info.map_ratio[cur_index].m_coord_min_track_arry.latitude);

            map_coord_get_pos(m_cur_coord, &cur);
//		printf("JJJ_x = %d ,y = %d \n", cur.x, cur.y);
//
            point_x = cur.x - 23;
            point_y = gfx_hght - cur.y - 25;
            map_status = FINISH_STATUS;

//		printf("point_x=%d,point_y=%d，widget_show_status=%d \n",point_x,point_y,widget_show_status);
            lv_canvas_draw_img(origin_canvas, point_x, point_y, LV_EXT_IMG_GET(map_cur_point), &draw_dsc);

//		show_cur_scale(origin_canvas);

            if (m_mode == NAV_MODE) {
                if (touch_status) {
                    touch_status = 0;
//				printf("9843089j \n");
                    lv_obj_clear_flag(p_app_map->btn[BTN_MAP_NAV0], LV_OBJ_FLAG_HIDDEN);
                    lv_obj_clear_flag(p_app_map->btn[BTN_MAP_NAV1], LV_OBJ_FLAG_HIDDEN);
                }
                int out_tip = nav_offset(m_cur_coord);
                if (out_tip) {
//				//printf("oiquidhqwui \n");
                    lv_obj_clear_flag(p_app_map->btn[BTN_MAP_OUT_TRK], LV_OBJ_FLAG_HIDDEN);
                    char xx[20] = {0};
                    printf("ZAX");
                    snprintf(xx, sizeof(xx), "偏离路线%dm", out_tip);
                    printf("FWD");
                    lv_label_set_text(p_app_map->label_tip, xx);
                    lv_obj_center(p_app_map->label_tip);
                } else {
//				//printf("289420730 \n");
                    lv_obj_add_flag(p_app_map->btn[BTN_MAP_OUT_TRK], LV_OBJ_FLAG_HIDDEN);
                }
            }

            if (m_mode == NAV_MODE || m_mode == RET_MODE) {
//			//printf("qiojwudi \n");
                gfx_point_t start, end, cur, cur_point;
                extern void map_trk_get_pos(gfx_point_t *start, gfx_point_t *end);
                map_trk_get_pos(&start, &end);

                //	    draw_dsc.pivot.x = pivot_x;
                //	    draw_dsc.pivot.y = pivot_y;
                //	    draw_dsc.zoom = scale;
                //	    draw_dsc.angle = angle;
                printf("L_start.x=%d,y=%d, end.x=%d,y=%d ,revert_pos = %d \n", start.x, start.y, end.x, end.y, revert_pos);

//			//起始点转换
                if (revert_pos) {
                    lv_canvas_draw_img(origin_canvas, start.x - 20, start.y - 40, LV_EXT_IMG_GET(map_start_point), &draw_dsc);
                    lv_canvas_draw_img(origin_canvas, end.x - 20, end.y - 40, LV_EXT_IMG_GET(map_end_point), &draw_dsc);
                } else {
                    lv_canvas_draw_img(origin_canvas, end.x - 20, end.y - 40, LV_EXT_IMG_GET(map_start_point), &draw_dsc);
                    lv_canvas_draw_img(origin_canvas, start.x - 20, start.y - 40, LV_EXT_IMG_GET(map_end_point), &draw_dsc);
                }

//			lv_canvas_draw_img(origin_canvas,end.x,end.y-40,LV_EXT_IMG_GET(map_end_point),&draw_dsc);
            }

            if (m_mode == REC_MODE) {
//			//printf("qiojwudi \n");
                gfx_point_t start, end, cur, cur_point;
                extern void map_trk_get_pos(gfx_point_t *start, gfx_point_t *end);
                map_trk_get_pos(&start, &end);
                lv_canvas_draw_img(origin_canvas, start.x - 20, start.y - 40, LV_EXT_IMG_GET(map_start_point), &draw_dsc);
            }

//		if(m_mode == REC_MODE)
//		{
////			//printf("huiahduaihuidhsi \n");
//			gfx_point_t start, end;
//			extern void map_trk_get_pos(gfx_point_t *start, gfx_point_t *end);
//			map_trk_get_pos(&start, &end);
//			lv_canvas_draw_img(origin_canvas,start.x-20,start.y-40,LV_EXT_IMG_GET(map_start_point),&draw_dsc);
//		}


//		lv_obj_set_pos(p_app_map->img[IMG_MAP_CUR_POINT], point_x, point_y);
//		lv_obj_align(p_app_map->img[IMG_MAP_CUR_POINT], LV_ALIGN_TOP_LEFT, point_x, point_y);

            coord_scale();
        }

        if (map_status == FINISH_STATUS) {
            set_map_page(PAGE_MAP);

            // show_name_and_contour(origin_canvas);
            show_name_and_contour_new(origin_canvas);
            draw_other_map(cur_index);
        }
//	lv_canvas_draw_img(origin_canvas,point_x,point_y,LV_EXT_IMG_GET(map_cur_point),&draw_dsc);


////	//如果地图展示状态为0，则需要全部展示
//	//printf("LLLL_the_auto_reflash_flag = %d \n",auto_reflash_flag);
        if ((0 == widget_show_status) && auto_reflash_flag) {
            map_show_all();
        }
    }

}

int draw_flag_1031 = 0;

static uint8_t 		down_flag = 0;
static uint8_t 		up_flag = 0;

static lv_point_t 	m_down_pos;
static lv_point_t   m_up_pos;


void canvas_flash_fun1(lv_timer_t *tmr)
{
    if (draw_flag_1031) {
        canvas_flash_fun();
        draw_flag_1031 = 0;
    }
}




static void on_resume(void)
{
    draw_flag_1031 = 1;
    if (reflash_task1 == NULL) {
        reflash_task1 = lv_timer_create(canvas_flash_fun1, 100, 0);
    }
}



static void on_pause(void)
{
    //rm_childrens_from_group(p_app_map->list1);

    printf("");
//	map_hide_all();
}

extern void map_task_close(void);

static int real_out_flag = 0;

/****************** 删除页面 ***********************/
static void on_stop(void)
{
    printf("");

//	if(real_out_flag)
    {
        if (p_app_map) {
            printf("NJNJ0 \n");
            //p_app_map->canvas = NULL;
            if (p_app_map->task) {
                lv_timer_del(p_app_map->task);
                p_app_map->task = NULL;
            }
            printf("NJNJ1 \n");
            lv_obj_del(p_app_map->main_window);
            p_app_map->main_window = NULL;

            printf("NJNJ2 \n");
            lv_free(p_app_map);
            p_app_map = NULL;
        }

//		printf("NJNJ3 \n");
//		if(updata_task1)
//		{
//			lv_timer_del(p_app_map->task);
//		}
//		printf("NJNJ4 \n");
//		if(reflash_task1)
//		{
//			lv_timer_del(p_app_map->task);
//		}
        printf("NJNJ5 \n");
        map_task_close();
        /* map_ratio[i].buff 与 cbuf/cbuf11/cbuf2 是同一批指针(见
         * app_ls_map_origin_init)。原来这里把同一块内存释放两次，堆块头
         * 被破坏，之后任意一次分配/释放都会触发 heap_psram 的 magic 断言。
         * 现在每个缓冲只释放一次，并把所有别名一起清空——否则下次进入
         * 地图页面时 "if (NULL == cbuf)" 判断失效，不会重新申请，
         * map_buf 会指向已释放内存，渲染时把地图像素写进别人的堆块。 */
#if (CONFIGE_ONE_BUF == 1)
        app_canvas_mem_free(cbuf);
        cbuf = NULL;
#else
        app_canvas_mem_free(cbuf);
        app_canvas_mem_free(cbuf11);
        app_canvas_mem_free(cbuf2);
        cbuf = NULL;
        cbuf11 = NULL;
        cbuf2 = NULL;
#endif

        for (int i = 0; i < 3; i++) {
            gps_map_info.map_ratio[i].buff = NULL;
        }
        map_buf = NULL;
    }
    // set_map_run_status(0);
}


void close_map_view()
{
    printf("");
    on_stop();
}


static void msg_handler(gui_app_msg_type_t msg, void *param)
{
    switch (msg) {
    case GUI_APP_MSG_ONSTART:
        on_start();
        break;

    case GUI_APP_MSG_ONRESUME:
        on_resume();
        break;

    case GUI_APP_MSG_ONPAUSE:
        on_pause();
        break;

    case GUI_APP_MSG_ONSTOP:
        on_stop();
        break;
    default:
        break;
    }
}

#define APP_ID "map"

typedef void *intent_t; /* 思澈平台类型桩 */
static int app_main(intent_t i)
{
    gui_app_regist_msg_handler(APP_ID, msg_handler);

    return 0;
}


// BUILTIN_APP_EXPORT(LV_EXT_STR_ID(map), LV_EXT_IMG_GET(img_map), APP_ID, app_main);


void app_jump_map(void)
{
//	//printf("L_app_jump_map \n");
    gui_app_create_page("map", msg_handler);
}

#endif /* TEST_CHAR_TI_IMG */


