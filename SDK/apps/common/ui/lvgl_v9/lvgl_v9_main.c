#if 0
#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".lv_ui_core.data.bss")
#pragma data_seg(".lv_ui_core.data")
#pragma const_seg(".lv_ui_core.text.const")
#pragma code_seg(".lv_ui_core.text")
#endif
#endif

#include "lv_conf.h"
#include "system/includes.h"
#include "clock.h"
#include "clock_manager/clock_manager.h"
#include "lvgl.h"
#include "demos/benchmark/lv_demo_benchmark.h"
#include "demos/widgets/lv_demo_widgets.h"
#include "key_driver.h"
#include "event.h"
#include "rect.h"
#include "time.h"
#include "ui_key_remap.h"
#include "lv_port_disp.h"
#include "lv_port_indev.h"
#include "lv_port_fs.h"
#include "lv_ui.h"
#include "lcd/lcd_lvgl_api.h"
#include "lvgl_v9_deinit.h"
#include "lvgl_v9_deinit_internal.h"

#if defined CONFIG_VIDEO_CLK_ALONE
#include "vdo_eva.h"
#endif

#define LVGL_TASK_NAME 	"ui"
LV_IMG_DECLARE(img_cogwheel_argb);
LV_IMG_DECLARE(img_cogwheel_rgb);


#include "jlgpu_def.h"
#include "hwGpu.h"

#include "examples/porting/lv_port_disp.h"
#include "examples/porting/lv_port_indev.h"
#include "draw/jlgpu/lv_draw_jlgpu.h"

extern uint32_t timer_get_ms(void);
extern void lv_port_fs_init(void);

#define LVGL_TASK_NAME 	"ui"

void msleep(unsigned int ms);

static char lvgl_suspend_flag = 1;
static char lvgl_wake_resume_pending; //按键唤醒的 RESUME 是否已投递
/* ui 任务存活标志：1 = 任务已初始化并运行中，0 = 未启动/正在卸载/已退出。
 * 跨线程的外部投递(lvgl_rpc_post_func / module_msg / 触摸等)据此判断能否 post，
 * 避免卸载后往已销毁的任务队列投消息。 */
static volatile char lvgl_ui_alive = 0;
static bool module_group_in_deal = false;
static bool module_msg_in_deal = false;
volatile static char lvgl_timerout_msg_remain_flag = 2;
static char lvgl_touch_msg_remain_cnt;
static char lvgl_key_msg_remain_cnt;
static char lvgl_touch_timer_status; //0:轮询定时器关闭  1:轮询定时器打开
static int lvgl_touch_timeout_id;

static u16 lvgl_timeout_id = 0;

/* 亮屏期间 UI 的基础时钟请求（动态调频下限） */
#define UI_SHOW_BASE_CLK    (64 * MHz)

/* 动画与切页检测，用于无触摸时刷新时钟 */
static u16 lvgl_anim_clk_cnt;
static lv_obj_t *lvgl_last_act_scr;

int clock_lock(const char *name, u32 clk);

enum {
    UI_MSG_TOUCH = 1,
    UI_MSG_ENCODER,
    UI_MSG_KEY,
    UI_MSG_TIMER_TIMEOUT,
    UI_MSG_MODULE_CHANGE,
    UI_MSG_MODULE_CHANGE_REFRESH_NOW,
    UI_MSG_SUSPEND,
    UI_MSG_RESUME,
    UI_MSG_RPC_FUNC,
    UI_MSG_DEINIT,
};
#if 1
struct touch_event {
    int32_t x;
    int32_t y;
    uint8_t status;
};
#endif

enum LVGL_Q_USER_TYPE {
    LVGL_Q_USER_TYPE_TOUCH = 0x10000,//从这个立即数开始是为了删消息池使用,不可更改
    LVGL_Q_USER_TYPE_KEY = 0x20000,
};

static struct key_event s_drop_key;
static struct key_event s_last_key;
static u16 lvgl_drop_key_hande_timeout_id;


void lv_port_get_touch_x_y_status(void *user_data, u16 *x, u16 *y, u8 *status)
{
    struct touch_event *e = (struct touch_event *)user_data;
    *x = e->x;
    *y = e->y;
    *status = e->status;
}

static void lvgl_key_drop_key_handle_timeout_cb(void *p)
{
    int msg[2 + sizeof(struct key_event) / 4];
    msg[0] = UI_MSG_KEY;
    memcpy(&msg[1], &s_drop_key, sizeof(struct key_event));


    if (os_taskq_post_type(LVGL_TASK_NAME, Q_USER, ARRAY_SIZE(msg), msg)) {
        puts("lvgl_key_event_handler post failed 0\n");
        lvgl_drop_key_hande_timeout_id = sys_timeout_add_2_task(NULL, lvgl_key_drop_key_handle_timeout_cb, 30, LVGL_TASK_NAME);
    } else {
        ++lvgl_key_msg_remain_cnt;
        lvgl_drop_key_hande_timeout_id = 0;
    }
}


/*
 * down事件不发给UI,等到按键抬起后up事件拆分为2次事件发给UI
 * 这样做的好处是能区分出短按和长按,例如按键短按和长按分别有不同UI功能时
 * */

static int lvgl_key_event_handler(struct key_event *key)
{

    int msg_p[2 + sizeof(struct key_event) / 4];

    //编码器旋钮
    if (key->event == KEY_ACTION_RDEC_ROTATE) {
        msg_p[0] = UI_MSG_ENCODER;
        memcpy(&msg_p[1], key, sizeof(struct key_event));
        int key_value_test =  key->value;

        if (os_taskq_post_type(LVGL_TASK_NAME, Q_USER, ARRAY_SIZE(msg_p), msg_p)) {
            puts("lvgl_key_event_handler post failed 4");
            goto  __retry;
        } else {
            s_last_key.value = key->value;
            ++lvgl_key_msg_remain_cnt;
        }

        return 1;//接管事件
    }

    if ((key->event == KEY_ACTION_UP) && (key->value != s_last_key.value)) {
        puts("lvgl_key_event_handler post failed 1\n");
        return 1;
    }

    if (key->event == KEY_ACTION_LVGL_DOWN) {
        //按下事件不发给UI
        s_last_key.value = key->value;
        s_last_key.event = key->event;
        return -EINVAL;
    }

    if (lvgl_drop_key_hande_timeout_id) {
        puts("lvgl_key_event_handler post failed 2\n");
        return 1;
    }

    if (lvgl_key_msg_remain_cnt > 2) {
        puts("lvgl_key_event_handler post failed 3\n");
        goto __retry;
    }


    if (key->event == KEY_ACTION_UP) {
        u8 event_split = 2;

        if (s_last_key.event == KEY_ACTION_HOLD || s_last_key.event == KEY_ACTION_LONG) {
            //长按后的抬起UI只响应一次up
            event_split = 1;
        }
        //按键抬起后才开始分发2次key事件,一次down 一次up
        s_last_key.event = key->event;
        for (int i = 0; i < event_split; i++) {
            msg_p[0] = UI_MSG_KEY;
            if (event_split == 2) {
                key->event = (i == 0) ? KEY_ACTION_LVGL_DOWN : KEY_ACTION_UP;
            }

            memcpy(&msg_p[1], key, sizeof(struct key_event));

            if (os_taskq_post_type(LVGL_TASK_NAME, Q_USER, ARRAY_SIZE(msg_p), msg_p))   {
                puts("lvgl_key_event_handler post failed 4");
                goto  __retry;
            } else {
                s_last_key.value = key->value;
                ++lvgl_key_msg_remain_cnt;
            }
        }
    } else if (key->event == KEY_ACTION_LONG || key->event == KEY_ACTION_HOLD || key->event == KEY_ACTION_CLICK ||
               key->event == KEY_ACTION_DOUBLE_CLICK || key->event == KEY_ACTION_TRIPLE_CLICK) {

        msg_p[0] = UI_MSG_KEY;
        memcpy(&msg_p[1], key, sizeof(struct key_event));

        s_last_key.event = key->event;
        /*printf("lvgl key event->type:%d  key->event:%d  key->value:%d", key->type, key->event, key->value); */
        if (os_taskq_post_type(LVGL_TASK_NAME, Q_USER, ARRAY_SIZE(msg_p), msg_p)) {
            puts("lvgl_key_event_handler post failed 4");
            goto  __retry;
        } else {
            s_last_key.value = key->value;
            ++lvgl_key_msg_remain_cnt;
        }
    }

    return 1;

__retry:

    if ((key->event == KEY_ACTION_UP) && (key->value == s_last_key.value)) {
        memcpy(&s_drop_key, key, sizeof(struct key_event));
        lvgl_drop_key_hande_timeout_id = sys_timeout_add(NULL, lvgl_key_drop_key_handle_timeout_cb, 30);
    }

    return 1;
}
void lv_set_touch_timer_status(uint8_t status)
{
    lvgl_touch_timer_status = status;
}

static void lv_set_timer_read_touch_mode(int32_t x, int32_t y, uint8_t status)
{
    struct touch_event event;
    event.x = x;
    event.y = y;
    event.status = status;
    lv_indev_timer_read_touch(&event);
    lv_indev_set_touch_timer_en(1);
}

int lcd_touch_interrupt_event(const char *tp_task_name, int32_t x, int32_t y, uint8_t status)
{
    int err;

    if (!lvgl_ui_alive) {
        return 0;
    }
    if (lvgl_suspend_flag) {
        //挂起期间不处理触摸。当前板级 TP 和 LCD 同电源(TCFG_LCD_TP_USE_SAME_PWR)，
        //深睡时 TP 一起掉电，不会产生触摸中断；若以后改成 TP 独立供电，
        //这里需要投递消息让 ui 线程自己唤醒(参考 jlui 的 ui_touch_msg_post)。
        return 0;
    }

    lv_ui_auto_shut_down_re_run();

    if (status) {
        //检测到触摸,创建定时器启用轮询
        if (!lvgl_touch_timer_status) {//这个标志是用来防止多次发消息
            int msg[4];
            msg[0] = UI_MSG_TOUCH;
            msg[1] = (int)x;
            msg[2] = (int)y;
            msg[3] = (int)status;

            err = os_taskq_post_type(LVGL_TASK_NAME, Q_USER, ARRAY_SIZE(msg), msg);
            if (err) {
                printf("lvgl touch msg drop2 err = %d\n", err);
                return err;
            }
            lvgl_touch_timer_status = 1;
        }

        return 0;
    }

    return 0;

}

static void lvgl_timer_event_timeout(void *p)
{
    int err;
    int msg[2];
    msg[0] = UI_MSG_TIMER_TIMEOUT;
    lvgl_timeout_id = 0;
    err =  task_queue_post_event(LVGL_TASK_NAME,  msg, ARRAY_SIZE(msg));
    if (err) {
        printf("lvgl_timer_event_timeout post_ui_msg err=%d\n", err);
    } else {
        /*printf("lvgl post timeout msg ok.\r\n");*/
        lvgl_timerout_msg_remain_flag = 1;
    }
}


_WEAK_ int gui_scr_action_cb_ext(int page_id, int action)
{
    return 0;
}
void gui_scr_action_cb(int page_id, int action)
{
#ifdef CONFIG_VIDEO_CLK_ALONE
    /* 切页后快速统计一次 */
    clock_refurbish_timeout(50);
#endif
    for (const struct ui_screen_action_handler *p = ui_screen_action_handler_begin; p < ui_screen_action_handler_end; p++) {
        if (p->page_id == page_id) {
            p->onchange(action);
            break;
        }
    }
    gui_scr_action_cb_ext(page_id, action);
}

_WEAK_ int gui_msg_action_change_ext(int32_t msg_id, int access, void *data)
{
    return 0;
}
_WEAK_ void gui_msg_action_change_guider(int32_t msg_id, int access, void *data)
{
}

typedef enum {
    VALUE_INT = 1,
    VALUE_CHAR,
    VALUE_SHORT,
    VALUE_COORD,
    VALUE_BOOL,
    VALUE_STRING,
    VALUE_COLOR,
    VALUE_DATE,
    VALUE_POINT,
    VALUE_TIME,
    VALUE_ARRAY,
} gui_msg_data_type_t;

typedef union {
    int32_t value_int;
    lv_coord_t value_coord;
    bool value_bool;
    char *value_string;
    lv_color_t value_color;
    lv_calendar_date_t value_date;
    lv_point_t value_point;
    struct tm value_time;
    struct {
        void *ptr;
        int32_t len;
    } value_array;
} gui_msg_data_t;

static void gui_varable_reg_action_change(const struct ui_varable_reg_t *p, int access, gui_msg_data_t *data, gui_msg_data_type_t data_type)
{
    if (access == 0 && p->get_set_value_cb) {
        p->get_set_value_cb(0);
    }

    switch (data_type) {
    case VALUE_CHAR:
    case VALUE_BOOL:
        if (access == 0) {
            data->value_int = *(u8 *)p->ptr;
        } else if (access == 1) {
            *(u8 *)p->ptr = data->value_int;
        }
        break;
    case VALUE_SHORT:
        if (access == 0) {
            data->value_int = *(u16 *)p->ptr;
        } else if (access == 1) {
            *(u16 *)p->ptr = data->value_int;
        }
        break;
    case VALUE_INT:
        if (access == 0) {
            data->value_int = *(u32 *)p->ptr;
        } else if (access == 1) {
            *(u32 *)p->ptr = data->value_int;
        }
        break;
    case VALUE_COORD:
        if (access == 0) {
            data->value_int = *(lv_coord_t *)p->ptr;
        } else if (access == 1) {
            *(lv_coord_t *)p->ptr = data->value_int;
        }
        break;
    case VALUE_STRING:
        if (access == 0) {
            data->value_string = p->ptr;
        } else if (access == 1) {
            strcpy(p->ptr, (char *)data->value_string);
        }
        break;
    case VALUE_COLOR:
        if (access == 0) {
            data->value_color = *(lv_color_t *)p->ptr;
        } else if (access == 1) {
            *(lv_color_t *)p->ptr = data->value_color;
        }
        break;
    case VALUE_POINT:
        if (access == 0) {
            data->value_point = *(lv_point_t *)p->ptr;
        } else if (access == 1) {
            *(lv_point_t *)p->ptr = data->value_point;
        }
        break;

    case VALUE_DATE:
        if (access == 0) {
            data->value_date = *(lv_calendar_date_t *)p->ptr;
        } else if (access == 1) {
            *(lv_calendar_date_t *)p->ptr = data->value_date;
        }
        break;
    case VALUE_TIME:
        if (access == 0) {
            data->value_time = *(struct tm *)p->ptr;
        } else if (access == 1) {
            *(struct tm *)p->ptr = data->value_time;
        }
        break;
    case VALUE_ARRAY:
        if (access == 0) {
            data->value_array.ptr = p->ptr;
            data->value_array.len = p->len;
        } else if (access == 1) {
            memcpy(p->ptr, (char *)data->value_array.ptr, data->value_array.len);
        }
        break;
    }

    if (access == 1 && p->get_set_value_cb) {
        p->get_set_value_cb(1);
    }
}

void gui_msg_action_change(int32_t msg_id, int access, void *data, gui_msg_data_type_t data_type)
{
    ASSERT(!(data == NULL && (access == 0 || access == 1)), "gui_msg_action_change data==NULL");

    char found = 0;
    for (const struct ui_module_event_handler *p = ui_module_event_handler_begin; p < ui_module_event_handler_end; p++) {
        if (p->msg_id == msg_id) {
            p->onchange(access, data);
            found = 1;
            break;
        }
    }

    if (!found) {
        for (const struct ui_varable_reg_t *p = ui_varable_reg_tab_begin; p < ui_varable_reg_tab_end; p++) {
            if (p->msg_id == msg_id) {
                gui_varable_reg_action_change(p, access, data, data_type);
                found = 1;
                break;
            }
        }
    }

    gui_msg_action_change_ext(msg_id, access, data);

    if (!found) {
        gui_msg_action_change_guider(msg_id, access, data);
    }
}


////////
_WEAK_ int gui_msg_send(int32_t msg_id, void *value, int32_t len)
{
    puts("MUST DEFINE gui_msg_send function !!!");
    return 0;
}
////////
static struct list_head list_head = LIST_HEAD_INIT(list_head);
static struct list_head group_list_head = LIST_HEAD_INIT(group_list_head);
static spinlock_t list_spinlock;
static spinlock_t group_list_spinlock;

enum LVGL_MODULE_MSG_TYPE {
    LVGL_MODULE_MSG_CONST_OR_VALUE = 0x10000,//从这个立即数开始是为了删消息池使用,不可更改
    LVGL_MODULE_MSG_PTR = 0x20000,
    LVGL_MODULE_MSG_GROUP = 0x40000,
};

typedef struct {
    struct list_head entry;
    u32 msg_id;
    u32 msg_len;
    enum LVGL_MODULE_MSG_TYPE msg_type;
    char data[];
} lvgl_module_msg_t;

typedef struct {
    struct list_head entry;
    struct list_head head;
    spinlock_t spinlock;
    u32 group_id;
} lvgl_module_msg_group_t;

int lvgl_module_msg_send_global_ptr(unsigned int msg_id, const void *ptr, unsigned int len, char refr_now)
{
    if (!lvgl_ui_alive) {
        /* ui 任务未启动/已卸载：丢弃，避免向已销毁的任务队列投递 */
        return -1;
    }
    if (lvgl_suspend_flag) {
        printf("lvgl_module_msg_send_global_ptr_or_value suspended \n");
        return -1;
    }


    if (!strcmp(os_current_task(), LVGL_TASK_NAME)) {
        int error = 0;
        if (!module_msg_in_deal) {
            module_msg_in_deal = true;
            if (gui_msg_send(msg_id, (void *)ptr, len)) {
                printf("%s[%d] gui msg_id[%d] had unsubscribe\r\n", __func__, __LINE__, msg_id);
                error = -1;
            }
            module_msg_in_deal = false;
            return error;
        }
    }


    int err;
    int msg[5];
    msg[0] = refr_now ? UI_MSG_MODULE_CHANGE_REFRESH_NOW : UI_MSG_MODULE_CHANGE;
    msg[1] = LVGL_MODULE_MSG_CONST_OR_VALUE;
    msg[2] = msg_id;
    msg[3] = (int)ptr;
    msg[4] = len;

    err = os_taskq_del_type(LVGL_TASK_NAME, Q_MSG | LVGL_MODULE_MSG_CONST_OR_VALUE | msg_id);
    if (err == 0) {
        printf("lvgl_module_msg_send_global_ptr_or_value[%u] del\n", msg_id);
    }
    err =  os_taskq_post_type(LVGL_TASK_NAME, Q_MSG | LVGL_MODULE_MSG_CONST_OR_VALUE | msg_id, ARRAY_SIZE(msg), msg);
    if (err) {
        printf("lvgl_module_msg_send_global_ptr_or_value err=%d\n", err);
    }
    return err;

}
int lvgl_module_msg_send_string(unsigned int msg_id, const char *string, char refr_now)
{
    return lvgl_module_msg_send_global_ptr(msg_id, (const void *)string, 4, refr_now);
}
int lvgl_module_msg_send_value(unsigned int msg_id, unsigned int value, char refr_now)
{
    return lvgl_module_msg_send_global_ptr(msg_id, (const void *)value, 4, refr_now);
}
void *lvgl_module_msg_get_ptr(unsigned int msg_id, unsigned int len)
{
    if (lvgl_suspend_flag) {
        printf("lvgl_module_msg_get_ptr suspended \n");
        return NULL;
    }

    lvgl_module_msg_t *p = malloc(sizeof(lvgl_module_msg_t) + len);
    LV_ASSERT_MALLOC(p);
    p->msg_id = msg_id;
    p->msg_len = len;
    return p->data;
}

int lvgl_module_msg_send_ptr(void *ptr, char refr_now)
{
    if (ptr == NULL) {
        return -1;
    }

    if (lvgl_suspend_flag) {
        printf("lvgl_module_msg_send_ptr suspended \n");
        free(ptr);
        return -1;
    }

    lvgl_module_msg_t *p = (lvgl_module_msg_t *)ptr - 1;

    if (!strcmp(os_current_task(), LVGL_TASK_NAME)) {
        int error = 0;
        if (!module_msg_in_deal) {
            module_msg_in_deal = true;
            if (gui_msg_send(p->msg_id, (void *)p->data, p->msg_len)) {
                printf("%s[%d] gui msg_id[%d] had unsubscribe\r\n", __func__, __LINE__, p->msg_id);
                error = -1;
            }
            free(p);
            module_msg_in_deal = false;
            return error;
        }
    }

    spin_lock(&list_spinlock);
    list_add_tail(&p->entry, &list_head);
    spin_unlock(&list_spinlock);

    int err;
    int msg[3];
    msg[0] = refr_now ? UI_MSG_MODULE_CHANGE_REFRESH_NOW : UI_MSG_MODULE_CHANGE;
    msg[1] = LVGL_MODULE_MSG_PTR;
    msg[2] = (int)p;

    err = os_taskq_del_type(LVGL_TASK_NAME, Q_MSG | LVGL_MODULE_MSG_PTR | p->msg_id);
    if (err == 0) {
        printf("lvgl_module_msg[%d] del\n", p->msg_id);

        //同时把链表里面的节点内存释放掉
        struct list_head *pos, *node;
        lvgl_module_msg_t *oldp;
        char find = 0;
        spin_lock(&list_spinlock);
        list_for_each_safe(pos, node, &list_head) {
            oldp = list_entry(pos, lvgl_module_msg_t, entry);
            if (oldp && oldp->msg_id == p->msg_id) {
                list_del(&oldp->entry);
                spin_unlock(&list_spinlock);
                free(oldp);
                find = 1;
                break;
            }
        }
        ASSERT(find, "%s list_del failed!\n", __FUNCTION__);
        if (!find) {
            spin_unlock(&list_spinlock);
        }

    }
    err =  os_taskq_post_type(LVGL_TASK_NAME, Q_MSG | LVGL_MODULE_MSG_PTR | p->msg_id, ARRAY_SIZE(msg), msg);
    if (err) {
        printf("lvgl_module_msg_send err=%d\n", err);

        spin_lock(&list_spinlock);
        list_del(&p->entry);
        spin_unlock(&list_spinlock);
        free(p);
    }
    return err;
}


void *lvgl_module_group_create(unsigned int group_id)
{
    if (lvgl_suspend_flag) {
        printf("lvgl_module_msg_group_create suspended \n");
        return NULL;
    }

    lvgl_module_msg_group_t *pgroup = malloc(sizeof(lvgl_module_msg_group_t));
    LV_ASSERT_MALLOC(pgroup);

    spin_lock_init(&pgroup->spinlock);
    INIT_LIST_HEAD(&pgroup->head);
    pgroup->group_id = group_id;

    spin_lock(&group_list_spinlock);
    list_add_tail(&pgroup->entry, &group_list_head);
    spin_unlock(&group_list_spinlock);

    return pgroup;

}

int lvgl_module_msg_group_add_global_ptr(void *group, unsigned int msg_id, const void *ptr, unsigned int len)
{
    if (group == NULL) {
        return -1;
    }

    if (lvgl_suspend_flag) {
        printf("lvgl_module_msg_group_add_global_ptr_or_value suspended \n");
        return -1;
    }

    lvgl_module_msg_group_t *pgroup = group;

    lvgl_module_msg_t *p = malloc(sizeof(lvgl_module_msg_t) + 4);
    LV_ASSERT_MALLOC(p);
    p->msg_type = LVGL_MODULE_MSG_CONST_OR_VALUE;
    p->msg_id = msg_id;
    p->msg_len = len;
    *(int *)p->data = (int)ptr;

    spin_lock(&pgroup->spinlock);
    list_add_tail(&p->entry, &pgroup->head);
    spin_unlock(&pgroup->spinlock);

    return 0;
}
int lvgl_module_msg_group_add_value(void *group, unsigned int msg_id, unsigned int value)
{
    return lvgl_module_msg_group_add_global_ptr(group, msg_id, (void *)value, 4);
}

int lvgl_module_msg_group_add_string(void *group, unsigned int msg_id, const char *string)
{
    return lvgl_module_msg_group_add_global_ptr(group, msg_id, (const void *)string, 4);
}

void *lvgl_module_msg_group_add_ptr(void *group, unsigned int msg_id, unsigned int len)
{
    if (group == NULL) {
        return NULL;
    }

    if (lvgl_suspend_flag) {
        printf("lvgl_module_msg_group_add_ptr suspended \n");
        return NULL;
    }

    lvgl_module_msg_group_t *pgroup = group;

    lvgl_module_msg_t *p = malloc(sizeof(lvgl_module_msg_t) + len);
    LV_ASSERT_MALLOC(p);
    p->msg_type = LVGL_MODULE_MSG_PTR;
    p->msg_id = msg_id;
    p->msg_len = len;

    spin_lock(&pgroup->spinlock);
    list_add_tail(&p->entry, &pgroup->head);
    spin_unlock(&pgroup->spinlock);

    return p->data;
}

int lvgl_module_msg_group_send(void *group, char refr_now)
{
    if (group == NULL) {
        return -1;
    }

    lvgl_module_msg_group_t *pgroup = group;

    if (lvgl_suspend_flag) {
        printf("lvgl_module_msg_group_send suspended \n");

        spin_lock(&group_list_spinlock);
        list_del(&pgroup->entry);
        spin_unlock(&group_list_spinlock);

        lvgl_module_msg_t *p, *n;
        list_for_each_entry_safe(p, n, &pgroup->head, entry) {
            free(p);
        }

        free(pgroup);

        return -1;
    }

    if (!strcmp(os_current_task(), LVGL_TASK_NAME)) {
        if (!module_group_in_deal) {
            module_group_in_deal = true;

            spin_lock(&group_list_spinlock);
            list_del(&pgroup->entry);
            spin_unlock(&group_list_spinlock);

            lvgl_module_msg_t *p, *n;
            int error = 0;
            list_for_each_entry_safe(p, n, &pgroup->head, entry) {
                if (p->msg_type == LVGL_MODULE_MSG_CONST_OR_VALUE) {
                    if (gui_msg_send(p->msg_id, (void *)(*(int *)p->data), p->msg_len)) {
                        printf("%s[%d] gui msg_id[%d] had unsubscribe\r\n", __func__, __LINE__, p->msg_id);
                        error = -1;
                    }
                } else if (p->msg_type == LVGL_MODULE_MSG_PTR) {
                    if (gui_msg_send(p->msg_id, (void *)p->data, p->msg_len)) {
                        printf("%s[%d] gui msg_id[%d] had unsubscribe\r\n", __func__, __LINE__, p->msg_id);
                        error = -1;
                    }
                }
                free(p);
            }
            free(pgroup);

            module_group_in_deal = false;
            return error;
        }
    }

    int err;
    int msg[3];
    msg[0] = refr_now ? UI_MSG_MODULE_CHANGE_REFRESH_NOW : UI_MSG_MODULE_CHANGE;
    msg[1] = LVGL_MODULE_MSG_GROUP;
    msg[2] = (int)pgroup;

    err = os_taskq_del_type(LVGL_TASK_NAME, Q_MSG | LVGL_MODULE_MSG_GROUP | pgroup->group_id);
    if (err == 0) {
        printf("lvgl_module_msg[%d] del\n", pgroup->group_id);

        //同时把组链表里面的节点内存释放掉
        struct list_head *pos, *node;
        lvgl_module_msg_group_t *oldg;
        char find = 0;
        spin_lock(&group_list_spinlock);
        list_for_each_safe(pos, node, &group_list_head) {
            oldg = list_entry(pos, lvgl_module_msg_group_t, entry);
            if (oldg && oldg->group_id == pgroup->group_id) {
                list_del(&oldg->entry);
                spin_unlock(&group_list_spinlock);

                lvgl_module_msg_t *oldp;
                //同时把链表里面的节点内存释放掉,链表已经脱钩,不需要保护
                list_for_each_safe(pos, node, &oldg->head) {
                    oldp = list_entry(pos, lvgl_module_msg_t, entry);
                    list_del(&oldp->entry);
                    free(oldp);
                }

                free(oldg);
                find = 1;
                break;
            }
        }
        ASSERT(find, "%s list_del failed!\n", __FUNCTION__);
        if (!find) {
            spin_unlock(&group_list_spinlock);
        }

    }
    err =  os_taskq_post_type(LVGL_TASK_NAME, Q_MSG | LVGL_MODULE_MSG_GROUP | pgroup->group_id, ARRAY_SIZE(msg), msg);
    if (err) {
        printf("lvgl_module_group_send err=%d\n", err);

        spin_lock(&group_list_spinlock);
        list_del(&pgroup->entry);
        spin_unlock(&group_list_spinlock);

        lvgl_module_msg_t *p, *n;
        list_for_each_entry_safe(p, n, &pgroup->head, entry) {
            free(p);
        }

        free(pgroup);
    }
    return err;
}

int lvgl_module_varable_reg_send(unsigned int msg_id, char refr_now)
{
    for (const struct ui_varable_reg_t *p = ui_varable_reg_tab_begin; p < ui_varable_reg_tab_end; p++) {
        if (p->msg_id == msg_id) {
            lvgl_module_msg_send_global_ptr(msg_id, p->ptr, p->len, refr_now);
            break;
        }
    }

    return 0;
}


int lvgl_module_varable_reg_group_add(void *group, unsigned int msg_id)
{
    for (const struct ui_varable_reg_t *p = ui_varable_reg_tab_begin; p < ui_varable_reg_tab_end; p++) {
        if (p->msg_id == msg_id) {
            lvgl_module_msg_group_add_global_ptr(group, msg_id, p->ptr, p->len);
            break;
        }
    }

    return 0;
}

int lvgl_module_varable_reg_group_send(void *group, char refr_now)
{
    return lvgl_module_msg_group_send(group, refr_now);
}

static void lvgl_module_msg_deal(int *msg)
{
    if (msg[1] == LVGL_MODULE_MSG_CONST_OR_VALUE) {
        if (gui_msg_send(msg[2], (void *)msg[3], msg[4])) {
            printf("%s[%d] gui msg_id[%d] had unsubscribe\r\n", __func__, __LINE__, msg[2]);
        }

    } else if (msg[1] == LVGL_MODULE_MSG_PTR) {
        lvgl_module_msg_t *p = (lvgl_module_msg_t *)msg[2];
        if (gui_msg_send(p->msg_id, (void *)p->data, p->msg_len)) {
            printf("%s[%d] gui msg_id[%d] had unsubscribe\r\n", __func__, __LINE__, p->msg_id);
        }
        spin_lock(&list_spinlock);
        list_del(&p->entry);
        spin_unlock(&list_spinlock);
        free(p);
    } else if (msg[1] == LVGL_MODULE_MSG_GROUP) {
        lvgl_module_msg_group_t *pgroup = (lvgl_module_msg_group_t *)msg[2];

        spin_lock(&group_list_spinlock);
        list_del(&pgroup->entry);
        spin_unlock(&group_list_spinlock);

        lvgl_module_msg_t *p, *n;
        list_for_each_entry_safe(p, n, &pgroup->head, entry) {
            if (p->msg_type == LVGL_MODULE_MSG_CONST_OR_VALUE) {
                if (gui_msg_send(p->msg_id, (void *)(*(int *)p->data), p->msg_len)) {
                    printf("%s[%d] gui msg_id[%d] had unsubscribe\r\n", __func__, __LINE__, p->msg_id);
                }
            } else if (p->msg_type == LVGL_MODULE_MSG_PTR) {
                if (gui_msg_send(p->msg_id, (void *)p->data, p->msg_len)) {
                    printf("%s[%d] gui msg_id[%d] had unsubscribe\r\n", __func__, __LINE__, p->msg_id);
                }
            }
            free(p);
        }
        free(pgroup);
    }
}

static void lvgl_rpc_post_func_deal(int msg[])
{
    if (msg[1] == 0) {
        ((void (*)(void))msg[2])();
    } else if (msg[1] == 1) {
        ((void (*)(int))msg[2])(msg[3]);
    } else if (msg[1] == 2) {
        ((void (*)(int, int))msg[2])(msg[3], msg[4]);
    } else if (msg[1] == 3) {
        ((void (*)(int, int, int))msg[2])(msg[3], msg[4], msg[5]);
    } else if (msg[1] == 4) {
        ((void (*)(int, int, int, int))msg[2])(msg[3], msg[4], msg[5], msg[6]);
    } else if (msg[1] == 5) {
        ((void (*)(int, int, int, int, int))msg[2])(msg[3], msg[4], msg[5], msg[6], msg[7]);
    }
}

int lvgl_rpc_post_func(void (*rpc_func)(void *, ...), int argc, ...)
{
    int err;

    if (!lvgl_ui_alive) {
        /* ui 任务未启动/已卸载：丢弃，避免向已销毁的任务队列投递 */
        return -1;
    }
    if (lvgl_suspend_flag) {
        printf("lvgl_rpc_post suspended \n");
        return -1;
    }

    int msg[8];

    msg[0] = UI_MSG_RPC_FUNC;
    msg[1] = argc;
    msg[2] = (int)rpc_func;

    ASSERT(argc <= ARRAY_SIZE(msg) - 3, "%s argc too long!\n", __FUNCTION__);

    va_list argptr;
    va_start(argptr, argc);
    for (int i = 0; i < argc; i++) {
        msg[i + 3] = va_arg(argptr, int);
    }
    va_end(argptr);


_RETRY:
    err = os_taskq_post_type(LVGL_TASK_NAME, Q_USER, ARRAY_SIZE(msg), msg);
    if (err) {
        printf("lvgl_rpc_post_func err=%d\n", err);
        msleep(20);
        goto _RETRY;
    }
    return 0;
}



/**
 * @brief    lvgl 暂停函数
 * @param:   state: 1:开 0:关
 * @param:   cb: 执行成功的回调函数
 * @return:  none
 **/
void lvgl_ui_task_suspend_resume(uint8_t state)
{
    OS_SEM sem_wait;
    int err;
    int msg[2];
    u8 is_need_wait = 1;
    msg[0] = state ? UI_MSG_RESUME : UI_MSG_SUSPEND;
    msg[1] = (int)&sem_wait;

    if (!lvgl_ui_alive) {
        return;
    }
    if (!strcmp(os_current_task(), LVGL_TASK_NAME)) {
        //当前如果不在lvgl线程则需要等待
        is_need_wait = 0;
        msg[1] = 0;
    }


    os_sem_create(&sem_wait, 0);
    err =  os_taskq_post_type(LVGL_TASK_NAME, Q_MSG, ARRAY_SIZE(msg), msg);
    if (err) {
        printf("lvgl_ui_start_stop post err=%d\n", err);
    } else {
        if (is_need_wait) {
            err = os_sem_pend(&sem_wait, 300);
            ASSERT(err != OS_TIMEOUT, "%s %s no response\n", __FUNCTION__, state ? "RESUME" : "SUSPEND");
        }
    }
    os_sem_del(&sem_wait, OS_DEL_ALWAYS);
}

u8 lvgl_ui_is_suspended(void)
{
    return lvgl_suspend_flag;
}

/**
 * @brief   非 ui 线程请求亮屏（异步）
 *
 * 深睡（屏保）时 lvgl_rpc_post_func() 会因为 lvgl_suspend_flag 直接丢包，
 * 蓝牙来电这类外部事件要先调本接口把 ui 任务唤起来。只投递 RESUME 消息、
 * 不等待 ui 线程完成，避免阻塞 bt/app_core 线程；ui 线程处理 RESUME 时会
 * 退出屏保、恢复背光并清掉 suspend 标志。页面内容由调用方在唤醒后自行补齐
 * （RPC 会被丢，不能依赖唤醒前投递的 RPC）。
 *
 * @return 0 已投递；-1 当前未挂起，不需要唤醒
 */
int lvgl_ui_wakeup_async(void)
{
    int msg[2];

    if (!lvgl_suspend_flag) {
        return -1;
    }

    msg[0] = UI_MSG_RESUME;
    msg[1] = 0;     /* 无信号量：ui 线程处理完不回报 */

    return os_taskq_post_type(LVGL_TASK_NAME, Q_MSG, ARRAY_SIZE(msg), msg);
}

_WEAK_ void jl_gui_init(void)
{
#if LV_USE_MONKEY != 0
    /*Create pointer monkey test*/
    lv_monkey_config_t monkey_pointer_config;
    monkey_pointer_config.type = LV_INDEV_TYPE_POINTER;
    monkey_pointer_config.period_range.min = 20;
    monkey_pointer_config.period_range.max = 20;
    lv_monkey_set_enable(lv_monkey_create(&monkey_pointer_config), true);

    /*Create keypad monkey test*/
    lv_monkey_config_t monkey_keypad_config;
    monkey_keypad_config.type = LV_INDEV_TYPE_KEYPAD;
    monkey_keypad_config.period_range.min = 20;
    monkey_keypad_config.period_range.max = 20;
    lv_monkey_set_enable(lv_monkey_create(&monkey_keypad_config), true);

    /*Create encoder monkey test*/
    lv_monkey_config_t monkey_encode_config;
    monkey_encode_config.type = LV_INDEV_TYPE_ENCODER;
    monkey_encode_config.period_range.min = 20;
    monkey_encode_config.period_range.max = 20;
    monkey_encode_config.input_range.min = -5;
    monkey_encode_config.input_range.max = 5;
    lv_monkey_set_enable(lv_monkey_create(&monkey_encode_config), true);
#endif

#if LV_USE_DEMO_BENCHMARK
    lv_demo_benchmark();
#elif LV_USE_DEMO_WIDGETS
    lv_demo_widgets();
#else
    puts("\r\n\r\n LVGL APP NOT DEFINE...");
#endif
}

/*
 * bt trim 期间 flash 被占用, 等 trim 完成再初始化lvgl。
 * syscfg_read 返回值<=0 表示 CFG_BT_TRIM_INFO 还没写入, 即 trim 未完成。
 */
#define LVGL_BT_TRIM_WAIT_TIMEOUT_MS    5000
#define LVGL_BT_TRIM_WAIT_POLL_TICKS    10      /* 约 100ms, tick = 10ms */

static int bt_trim_info_len_refresh(void)
{
#if TCFG_APP_BT_EN
    u8 tmp[256] = {0};

    return syscfg_read(CFG_BT_TRIM_INFO, tmp, (u16)sizeof(tmp));
#else
    return 1;
#endif
}

static void lvgl_wait_bt_trim_done(void)
{
    u32 start_ms = timer_get_ms();
    int len;

    while ((len = bt_trim_info_len_refresh()) <= 0) {
        if (timer_get_ms() - start_ms >= LVGL_BT_TRIM_WAIT_TIMEOUT_MS) {
            printf("[LVGL] wait bt trim timeout(%d ms), force init\n",
                   LVGL_BT_TRIM_WAIT_TIMEOUT_MS);
            return;
        }
        os_time_dly(LVGL_BT_TRIM_WAIT_POLL_TICKS);
    }

    printf("[LVGL] bt trim done, len=%d, wait %d ms\n",
           len, timer_get_ms() - start_ms);
}

static void lvgl_main_task(void *priv)
{
    lvgl_wait_bt_trim_done();

#ifdef CONFIG_VIDEO_CLK_ALONE
    /* 叠加基础时钟，不锁最大频率 */
    clock_alloc("ui_show", UI_SHOW_BASE_CLK);
#else
    clock_lock("ui_show", clk_get_max_frequency());
#endif
#if defined CONFIG_VIDEO_CLK_ALONE
    /* UI 存活期间常驻持有 EVA */
    vdo_eva_enable(VDO_EVA_DEV_GPU, 1);
#endif
    lv_init();
    lv_tick_set_cb(&timer_get_ms);

    lv_port_disp_init();
    lv_port_indev_init();
    lv_port_fs_init();

    lvgl_ui_key_set_send_event_cb(lvgl_key_event_handler);
    lvgl_suspend_flag = 0;

    //初始化息屏(深睡)管理，注册自动息屏定时器
    lv_screen_manage_init();

    jl_gui_init();

#if defined CONFIG_VIDEO_CLK_ALONE
    vdo_eva_enable(VDO_EVA_DEV_GPU, 0);
#endif
    /* 初始化完成，标记 ui 任务存活，允许跨线程投递 */
    lvgl_ui_alive = 1;

    /* 【关键】复位刷新/调度相关的文件级静态状态。这些变量是 static（不随任务重建归零），
     * LVGL 整体卸载→重建后若是残留旧值会导致主循环刷新节拍逻辑错乱：
     *   - lvgl_key_msg_remain_cnt 残留>0 → "if(<=0) 设超时"判假 → 不再注册刷新超时；
     *   - lvgl_timerout_msg_remain_flag 残留0/1 → 超时消息状态机错位；
     *   - lvgl_timeout_id 残留旧定时器 id。
     * 表现为"画面完全卡住：按键有响应但不刷新/不翻页"。冷启动时它们本就是初值，
     * 这里显式复位对冷启动无副作用、对重建是关键修复。 */
    lvgl_key_msg_remain_cnt = 0;
    lvgl_timerout_msg_remain_flag = 2;
    lvgl_timeout_id = 0;

    /* RPC 消息: 类型占 1 槽, 数据 8 槽 (argc=5: rpc+5 vararg) 需 9 槽, 8 槽会丢第 5 个 vararg */
    int msg[12] = {0};
    int ret;
    lvgl_touch_timer_status = 0;
    char lvgl_task_pend_timeout_refr_flag = 0;
    u32 time_till_next;
    u8 timeout = 3;

    //刷新第一帧不需要事件触发
    time_till_next = lv_timer_handler();
    printf("@@@@@@@@@@@ time_till_next: %d\n", time_till_next);
    if (time_till_next != 0xFFFFFFFF) {
        /* 【关键】首次刷新的超时也必须存 id：原先裸调 sys_hi_timeout_add 不留 id，
         * LVGL 整体卸载时无法删除它。若卸载恰好发生在这个首帧超时触发之前(park)，
         * 这个残留超时会在重建后继续触发 lvgl_timer_event_timeout，与新 ui 任务自己
         * 的刷新节拍(lvgl_timeout_id)互相覆盖 → 刷新节拍丢失 → 重建后画面完全卡住
         * (按键有响应但不刷新/不翻页)。存 id 后 DEINIT 分支的 sys_timeout_del 统一清掉。 */
        lvgl_timeout_id = sys_hi_timeout_add(NULL, lvgl_timer_event_timeout, time_till_next);
    }


    while (1) {
        ret = os_taskq_pend_timeout(NULL, msg, ARRAY_SIZE(msg), timeout); //超时是为了模型改变，但未触发刷屏，设置最大延时30毫秒
        /* printf("%s() %d, ret: %d\n", __FUNCTION__, __LINE__, ret); */
        if (ret != OS_TASKQ && ret != OS_TIMEOUT) {
            printf("lvgl_main_task os_taskq_pend err=%d %d\n", ret, msg[0]);
            continue;
        }


        if (ret == OS_TIMEOUT) {
            if (lvgl_task_pend_timeout_refr_flag == 0) {
                /*puts("ui task pend timeout, nothing happend\r\n");*/
                continue; //如果没有模型改变消息，不需要刷新屏幕
            } else {
                puts("ui task pend timeout, module change happend\r\n");
            }
            lvgl_task_pend_timeout_refr_flag = 0;
        } else if (msg[1] == UI_MSG_TOUCH) {
            lv_set_timer_read_touch_mode((u16)msg[2], (u16)msg[3], (u8)msg[4]);
        } else if (msg[1] == UI_MSG_KEY) {
            --lvgl_key_msg_remain_cnt;

            if (lv_get_screen_saver_status()) {
                //深睡中：这个按键只用来唤醒，不再作为按键事件下发给 UI
                /* 一次短按会被拆成 down+up 两条 UI_MSG_KEY, 而 screen_saver_status
                 * 要等 RESUME 处理完才清零, 这里保证只投递一次。 */
                if (!lvgl_wake_resume_pending) {
                    lvgl_wake_resume_pending = 1;
                    lvgl_ui_task_suspend_resume(1);
                }
                continue;
            } else {
                //亮屏时的按键活动重新计时，推迟自动息屏
                lv_ui_auto_shut_down_re_run();
            }
            if (lvgl_suspend_flag) {
                continue;
            }

#ifdef CONFIG_VIDEO_CLK_ALONE
            /* 按键驱动 UI：先拉满并重开统计 */
            clock_refurbish();
#endif
            /*printf("lvgl_key_msg_remain_cnt = %d\r\n", lvgl_key_msg_remain_cnt);*/
            struct key_event *e = (struct key_event *)&msg[2];
            lv_indev_timer_read_key(e);
        } else if (msg[1] == UI_MSG_ENCODER) {
            --lvgl_key_msg_remain_cnt;
#ifdef CONFIG_VIDEO_CLK_ALONE
            /* 编码器驱动 UI：同上 */
            clock_refurbish();
#endif
            struct key_event *e = (struct key_event *)&msg[2];
            lv_indev_timer_read_encoder(e);
        } else if (msg[1] == UI_MSG_MODULE_CHANGE || msg[1] == UI_MSG_MODULE_CHANGE_REFRESH_NOW) {

            lvgl_module_msg_deal(&msg[1]);

            if (msg[1] == UI_MSG_MODULE_CHANGE) {

                if (timer_get_ms() - lv_get_timer_handler_start_time_ms() < 20) {//对于不需要立刻刷屏的模型改变的消息,限制最大间隔20毫秒刷屏一次
                    /*printf("UI_MSG_MODULE_CHANGE DELAY");*/
                    lvgl_task_pend_timeout_refr_flag = 1;
                    continue;
                } else {
                    /*printf("UI_MSG_MODULE_CHANGE REFRESH NOW");*/
                }
            }

        } else if (msg[1] == UI_MSG_TIMER_TIMEOUT) {
            lvgl_timerout_msg_remain_flag = 2; //标记LVGL定时器超时消息已经消耗掉
        } else if (msg[1] == UI_MSG_SUSPEND) {
            /* 挂起后 lv_timer_handler() 整个不跑(见下方 time_till_next = 0xFFFFFFFF), 特效状态机
             * 会被冻住 -> effect_busy 卡在 1 -> 唤醒后推屏恢复不了。所以在冻结前主动收尾:
             * 先存快照(必须在 force_reset 之前, 它会清掉转场信息), 再排干在飞的推屏帧
             * (收尾会 free 特效 ctx, 不排干会 use-after-free), 最后强行拉回干净态。 */
            lv_page_effect_snapshot_save(" suspend");
            lv_jlgpu_run_disp_drain();
            lv_page_effect_force_reset(" suspend");
            timeout = 0;
            lvgl_suspend_flag = 1;
#ifdef CONFIG_VIDEO_CLK_ALONE
            /* 清检测状态，避免恢复时误触发 */
            lvgl_anim_clk_cnt = 0;
            lvgl_last_act_scr = NULL;
#endif

            if (msg[2]) {
                os_sem_post((OS_SEM *)msg[2]);
            }
            continue;
        } else if (msg[1] == UI_MSG_RESUME) {
            timeout = 3;
            lvgl_suspend_flag = 0;
            lvgl_wake_resume_pending = 0;
            //退出屏保：LCD 重新初始化 + 唤醒 app 层背光 + 全屏重刷
            lv_screen_recover();
            /* 按快照重播挂起时在跑的转场。必须在 lv_screen_recover() 之后: 重播要重建页面对象,
             * 而 LCD 重初始化期间创建的屏幕对象无效。重播只发起一次切页, 动画要等下一轮
             * lv_timer_handler() 才真正进特效。 */
            lv_page_effect_snapshot_replay(" resume");
#ifdef CONFIG_VIDEO_CLK_ALONE
            /* 补刷帧之后快速评估一次 */
            clock_refurbish_timeout(300);
#endif
            if (msg[2]) {
                os_sem_post((OS_SEM *)msg[2]);
            }
        } else if (msg[1] == UI_MSG_RPC_FUNC) {
            lvgl_rpc_post_func_deal(&msg[1]);
        } else if (msg[1] == UI_MSG_DEINIT) {
            /* 卸载请求：先把 alive 置 0 挡住其它线程继续投递，再取消待跑的 LVGL
             * 超时定时器，最后执行完整卸载序列。 */
            lvgl_ui_alive = 0;
            if (lvgl_timeout_id) {
                sys_timeout_del(lvgl_timeout_id);
                lvgl_timeout_id = 0;
            }
            lvgl_ui_teardown_in_task();
            if (msg[2]) {
                os_sem_post((OS_SEM *)msg[2]);
            }
            /* 【关键】RTOS 任务函数绝不能 return：本任务是 task_create 创建的常驻
             * 循环，若在此 break 出 while(1) 后让函数返回，返回地址无效，PC 会跳到
             * 非法地址 → "cpu0 instruction fetch hmem exception" 崩溃(已在实机复现)。
             * 卸载(FrameBuffer/页面/jlgpu/字库均已释放)完成后，这里挂起本任务空转，
             * 由外部 lvgl_ui_deinit() 在收到 sem 之后调用 task_kill("ui") 强制回收。
             * 外部随后可安全 lvgl_ui_init() 重新 task_create 同名 "ui" 任务。 */
            printf("[LVGL] teardown complete, park task waiting task_kill\n");
            while (1) {
                os_time_dly(100);
            }
        }

        if (lvgl_suspend_flag) {
            time_till_next = 0xFFFFFFFF;
        } else {
            time_till_next = lv_timer_handler();

#ifdef CONFIG_VIDEO_CLK_ALONE
            /* 无触摸动画：起止时刷新时钟（采样窗口 7 次后停止） */
            u16 anim_cnt = lv_anim_count_running();
            if (anim_cnt && !lvgl_anim_clk_cnt) {
                clock_refurbish();
            } else if (!anim_cnt && lvgl_anim_clk_cnt) {
                clock_refurbish_timeout(50);
            }
            lvgl_anim_clk_cnt = anim_cnt;

            /* 任意来源的切页都刷新一次（即时加载不产生 lv_anim） */
            lv_obj_t *act_scr = lv_screen_active();
            if (act_scr != lvgl_last_act_scr) {
                lvgl_last_act_scr = act_scr;
                clock_refurbish();
            }
#endif
        }

        if (time_till_next == 0) {//没有时间释放CPU了
            /*printf("lvgl time_till_next == 0\r\n");*/
        }

        if (lvgl_key_msg_remain_cnt <= 0) { //如果按键事件还没消耗完，利用按键事件来调度运行，不需要超时事件来调度, LVGL任务会持续运转
            /*printf("lvgl time_till_next %d ms, lvgl_timerout_msg_remain_flag=%d\r\n", time_till_next,lvgl_timerout_msg_remain_flag); */
            if (time_till_next != 0xFFFFFFFF) {//如果LVGL内部有注册超时定时器
                if (lvgl_timerout_msg_remain_flag == 2) { //定时器超时消息已经被消耗掉
                    lvgl_timerout_msg_remain_flag = 0;
                    /* printf("lvgl add timeout msg %d\r\n",time_till_next); */
                    lvgl_timeout_id = sys_timeout_add(NULL, lvgl_timer_event_timeout, time_till_next < 3 ? 3 : time_till_next); //FIX_ME:系统未支持1ms时间超时释放cpu
                } else if (lvgl_timerout_msg_remain_flag == 1) { //超时函数已跑起，并且post消息成功，但是消息还在队列内未消耗
                    lvgl_timerout_msg_remain_flag = 0;
                    if (os_taskq_del_type(LVGL_TASK_NAME, Q_EVENT)) {
                        //puts("lvgl_timeout_event_del err\r\n"); //有可能由于超时定时器和lvgl任务不同gpu导致lvgl_timerout_msg_remain_flag执行乱序,不过不会造成不良影响
                    }
                    /* printf("lvgl add timeout msg %d\r\n", time_till_next); */
                    lvgl_timeout_id = sys_timeout_add(NULL, lvgl_timer_event_timeout, time_till_next < 3 ? 3 : time_till_next); //FIX_ME:系统未支持1ms时间超时释放cpu
                } else { //超时函数未跑起
                    if (lvgl_timeout_id) {
                        sys_timer_modify(lvgl_timeout_id, time_till_next < 3 ? 3 : time_till_next); //有可能由于超时函数已经跑起修改不成功,但是也没所谓,  主要担心修改到其他ID的注册定时器
                    }
                }
            }
        }

    } // while (1)
}

int lvgl_ui_init(void)
{
    puts("lvgl9_main_task_init \n\n");
    /* 每次(重新)初始化前复位任务级状态：suspend 先置挂起(初始化完才放开)，
     * alive 先清 0(初始化完成由任务自己置 1)。 */
    lvgl_suspend_flag = 1;
    lvgl_ui_alive = 0;
    lvgl_wake_resume_pending = 0;
    return task_create(lvgl_main_task, NULL, LVGL_TASK_NAME);
}

int lvgl_ui_is_alive(void)
{
    return lvgl_ui_alive ? 1 : 0;
}

/**
 * @brief 请求卸载 LVGL（A1）。在调用线程发起，内部投递 UI_MSG_DEINIT 给 "ui" 任务，
 *        由其执行完整卸载序列后退出任务。同步等待完成。
 */
int lvgl_ui_deinit(uint32_t timeout_ms)
{
    OS_SEM sem;
    int msg[2];
    int err;

    if (!lvgl_ui_alive) {
        printf("[LVGL] deinit: ui not alive, nothing to do\n");
        return 0;
    }

    if (timeout_ms == 0) {
        timeout_ms = 2000;
    }
    /* os_sem_pend 的超时单位是 tick(OS_TICKS_PER_SEC=100，即 10ms)，此处把 ms 换算成 tick */
    int timeout_tick = (int)((timeout_ms + 9) / 10);

    /* ui 任务内自己调用：直接置标志，不能阻塞等待自己 */
    if (!strcmp(os_current_task(), LVGL_TASK_NAME)) {
        lvgl_ui_alive = 0;
        if (lvgl_timeout_id) {
            sys_timeout_del(lvgl_timeout_id);
            lvgl_timeout_id = 0;
        }
        lvgl_ui_teardown_in_task();
        /* 注意：在 ui 任务内调用本函数不会让任务循环 break，调用方需自行 return 出循环。
         * 正常卸载请从外部线程调用。 */
        return 0;
    }

    os_sem_create(&sem, 0);
    msg[0] = UI_MSG_DEINIT;
    msg[1] = (int)&sem;

    err = os_taskq_post_type(LVGL_TASK_NAME, Q_MSG, ARRAY_SIZE(msg), msg);
    if (err) {
        printf("[LVGL] deinit: post err=%d\n", err);
        os_sem_del(&sem, OS_DEL_ALWAYS);
        return -1;
    }

    if (os_sem_pend(&sem, timeout_tick) != OS_ERR_NONE) {
        printf("[LVGL] deinit: wait timeout\n");
        os_sem_del(&sem, OS_DEL_ALWAYS);
        return -2;
    }
    os_sem_del(&sem, OS_DEL_ALWAYS);

    /* ui 任务收到 DEINIT 后已执行卸载并 break 退出循环。为保证"任务名"在重新
     * lvgl_ui_init() 之前彻底回收(避免 task_create 撞名)，这里(外部线程)再 task_kill
     * 一次兜底：任务若已自然结束，kill 是无害的空操作；若尚未完全回收，则在此等它
     * 结束。与 SDK 里 task_kill("dl_task") 等处的用法一致。 */
    lvgl_ui_alive = 0;
    task_kill(LVGL_TASK_NAME);

    return 0;
}


