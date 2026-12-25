#ifndef SYS_EVENT_H
#define SYS_EVENT_H

#include "generic/typedef.h"
#include "generic/list.h"
#include "generic/rect.h"

/*
 * 事件模块使能开关（弱引用）：
 * event.c 中声明 `extern const u8 EVENT_MODULE_ENABLE __attribute__((weak));`。
 * 外部工程定义同名强符号并置 1 时启用：
 *     const u8 EVENT_MODULE_ENABLE __attribute__((used)) = 1;
 * 未定义时弱引用地址为 0，事件模块保持关闭：不创建事件任务、不分配事件池；
 * 此时调用事件模块接口会触发断言，提示定义 EVENT_MODULE_ENABLE = 1。
 */



#define SYS_ALL_EVENT           0xffff
#define SYS_KEY_EVENT 			0x0001
#define SYS_TOUCH_EVENT 		0x0002
#define SYS_DEVICE_EVENT 		0x0004
#define SYS_NET_EVENT 		    0x0008
#define SYS_BT_EVENT 		    0x0010
#define SYS_IR_EVENT 		    0x0020
#define SYS_PBG_EVENT           0x0040
#define SYS_BT_AI_EVENT 		0x0080
#define SYS_AI_EVENT 		    0x0100
#define SYS_MATRIX_KEY_EVENT    0x0200
#define SYS_TOUCHPAD_EVENT      0x0400
#define SYS_ADT_EVENT           0x0800
#define SYS_AUD_EVENT           0x1000
#define SYS_FMNA_EVENT          0x2000




#define DEVICE_EVENT_FROM_AT_UART      (('A' << 24) | ('T' << 16) | ('U' << 8) | '\0')
#define DEVICE_EVENT_FROM_CHARGE	   (('C' << 24) | ('H' << 16) | ('G' << 8) | '\0')
#define DEVICE_EVENT_FROM_POWER		   (('P' << 24) | ('O' << 16) | ('W' << 8) | '\0')
#define DEVICE_EVENT_FROM_CI_UART	   (('C' << 24) | ('I' << 16) | ('U' << 8) | '\0')
#define DEVICE_EVENT_FROM_CI_TWS 	   (('C' << 24) | ('I' << 16) | ('T' << 8) | '\0')
#define DEVICE_EVENT_CHARGE_STORE	   (('S' << 24) | ('T' << 16) | ('O' << 8) | '\0')
#define DEVICE_EVENT_UMIDIGI_CHARGE_STORE	   (('Q' << 24) | ('C' << 16) | ('Y' << 8) | '\0')
#define DEVICE_EVENT_TEST_BOX    	   (('T' << 24) | ('S' << 16) | ('B' << 8) | '\0')
#define DEVICE_EVENT_FROM_FM		   (('F' << 24) | ('M' << 16) | ('\0'<< 8) | '\0')
#define KEY_EVENT_FROM_TWS             (('T' << 24) | ('W' << 16) | ('S' << 8) | '\0')
#define SYS_BT_EVENT_FROM_TWS          (('T' << 24) | ('W' << 16) | ('S' << 8) | '\0')
#define DEVICE_EVENT_FROM_LINEIN	   (('A' << 24) | ('U' << 16) | ('X' << 8) | '\0')
#define DRIVER_EVENT_FROM_SD0          (('S' << 24) | ('D' << 16) | ('0' << 8) | '\0')
#define DRIVER_EVENT_FROM_SD1          (('S' << 24) | ('D' << 16) | ('1' << 8) | '\0')
#define DRIVER_EVENT_FROM_SD2          (('S' << 24) | ('D' << 16) | ('2' << 8) | '\0')
#define DEVICE_EVENT_FROM_MUSIC		   (('M' << 24) | ('S' << 16) | ('C' << 8) | '\0')
#define DEVICE_EVENT_FROM_USB_HOST     (('U' << 24) | ('H' << 16) | '\0' | '\0')
#define DEVICE_EVENT_FROM_OTG          (('O' << 24) | ('T' << 16) | ('G' << 8) | '\0')
#define DEVICE_EVENT_FROM_PC		   (('P' << 24) | ('C' << 16) | '\0' | '\0')
#define DEVICE_EVENT_FROM_UAC          (('U' << 24) | ('A' << 16) | ('C' << 8) | '\0')
#define DEVICE_EVENT_FROM_ALM		   (('A' << 24) | ('L' << 16) | ('M' << 8) | '\0')
#define SYS_BT_EVENT_TYPE_CON_STATUS   (('C' << 24) | ('O' << 16) | ('N' << 8) | '\0')
#define SYS_BT_EVENT_TYPE_HCI_STATUS   (('H' << 24) | ('C' << 16) | ('I' << 8) | '\0')
#define SYS_BT_OTA_EVENT_TYPE_STATUS   (('O' << 24) | ('T' << 16) | ('A' << 8) | '\0')
#define SYS_BT_EVENT_BLE_STATUS        (('B' << 24) | ('L' << 16) | ('E' << 8) | '\0')
#define SYS_BT_EVENT_FORM_COMMON       (('C' << 24) | ('M' << 16) | ('M' << 8) | '\0')
#define DEVICE_EVENT_FROM_KEY		   (('K' << 24) | ('E' << 16) | ('Y' << 8) | '\0')
#define DEVICE_EVENT_FROM_CUSTOM	   (('C' << 24) | ('S' << 16) | ('T' << 8) | '\0')
#define SYS_BT_AI_EVENT_TYPE_STATUS    (('B' << 24) | ('A' << 16) | ('I' << 8) | '\0')
#define DEVICE_EVENT_FROM_UART_RX_OVERFLOW		(('U' << 24) | ('R' << 16) | ('F' << 8) | '\0')
#define DEVICE_EVENT_FROM_UART_RX_OUTTIME		(('U' << 24) | ('R' << 16) | ('T' << 8) | '\0')
#define DEVICE_EVENT_FROM_DAC		   (('D' << 24) | ('A' << 16) | ('C' << 8) | '\0')
#define SYS_EVENT_FROM_CTRLER          (('C' << 24) | ('T' << 16) | ('R' << 8) | '\0')
#define SYS_EVENT_FROM_RECORD          (('R' << 24) | ('E' << 16) | ('C' << 8) | '\0')
#define DEVICE_EVENT_FROM_ENDLESS_LOOP_DEBUG          (('E' << 24) | ('L' << 16) | ('D' << 8) | '\0')
#define DEVICE_EVENT_FROM_EARTCH	   (('E' << 24) | ('T' << 16) | ('H' << 8) | '\0')
#define DEVICE_EVENT_FROM_EAR_DETECT   (('E' << 24) | ('A' << 16) | ('R' << 8) | '\0')
#define DEVICE_EVENT_ONLINE_DATA	   (('O' << 24) | ('L' << 16) | ('D' << 8) | '\0')
#define SYS_BT_EVENT_FROM_KEY       (('K' << 24) | ('E' << 16) | ('Y' << 8) | '\0')
#define SYS_BT_EVENT_FORM_SELF  (('S' << 24) | ('E' << 16) | ('F' << 8) | '\0')
#define DEVICE_EVENT_FROM_ANC   	   (('A' << 24) | ('N' << 16) | ('C' << 8) | '\0')
#define SYS_BT_EVENT_FORM_AT          (('I' << 24) | ('A' << 16) | ('T' << 8) | '\0')
#define DEVICE_EVENT_FROM_ADAPTER      (('A' << 24) | ('D' << 16) | ('A' << 8) | '\0')
#define DEVICE_EVENT_FROM_BOARD_UART   (('B' << 24) | ('D' << 16) | ('U' << 8) | '\0')
#define AUDIO_EVENT_TRIM_IMU_START       (('A' << 24) | ('T' << 16) | ('S' << 8) | '\0')
#define AUDIO_EVENT_TRIM_IMU_STOP       (('A' << 24) | ('T' << 16) | ('E' << 8) | '\0')


enum {
    DEVICE_EVENT_IN,
    DEVICE_EVENT_OUT,
    DEVICE_EVENT_ONLINE,
    DEVICE_EVENT_OFFLINE,
    DEVICE_EVENT_CHANGE,
};


//*********************************************************************************//
//                               NET_EVENT                                         //
//*********************************************************************************//

enum net_event_from {
    NET_EVENT_FROM_USER = 1,
    NET_EVENT_FROM_WIFI,
    NET_EVENT_FROM_ETH,
    NET_EVENT_FROM_LTE,
    NET_EVENT_FROM_EXT_WIFI,
    NET_EVENT_FROM_BT,
};

enum {
    NET_EVENT_CMD,
    NET_EVENT_DATA,
    NET_EVENT_CONNECTED,
    NET_EVENT_DISCONNECTED,
    NET_EVENT_SMP_CFG_TIMEOUT,
    NET_EVENT_SMP_CFG_FINISH,
    NET_EVENT_SMP_CFG_FIRST,
    NET_CONNECT_TIMEOUT_NOT_FOUND_SSID,
    NET_CONNECT_ASSOCIAT_FAIL,
    NET_CONNECT_ASSOCIAT_TIMEOUT,
    NET_SMP_CFG_COMPLETED,
    NET_EVENT_DISCONNECTED_AND_REQ_CONNECT,
    NET_NTP_GET_TIME_SUCC,
    NET_EVENT_SCAN_REQ,
    NET_SCR_EVENT_DISCONNECTED,
};

struct net_event {
    u8 event;
    void *arg;
};

int net_event_notify(enum net_event_from from, struct net_event *event);

struct ir_event {
    u8 event;
};

struct msg_event {
    u8 event;
    u8 value;
};

// struct device_event {
// u8 event;
// int value;
// };




/* struct net_event { */
// u8 event;
// u8 value;
/* }; */

struct axis_event {
    u8 event;
    s16 x;
    s16 y;
};

struct codesw_event {
    u8 event;
    s8 value;
};

struct uart_msg_event {
    void *ut_bus;
};

struct uart_cmd_msg_event {
    u8 type;
    u8 cmd;
};


struct adt_event {
    u8 event;
    u8 args[3];
};



struct ai_event {
    u32 value;
};

struct ear_event {
    u8 value;
};

struct rcsp_event {
    u8 event;
    u8 args[6];
    u8 size;
};

struct chargebox_event {
    u8 event;
};

/* struct fmna_event 由 interface/btstack/third_party/fmna/fmna_api.h 提供 */

struct notify_433 {
    u8 event;
    u8 *packet;
    u8 size;
};

struct notify_nfc {
    u8 event;
    u8 *packet;
    u8 size;
};

struct notify_onepa {
    u8 event;
    u8 *packet;
    u8 size;
};

struct dg_ota_event {
    u8 event;
    void *packet;
};

struct matrix_key_event {
    u16 args[6];            //最多推6个按键出来，如果需要推多个按键需要自行修改，每个u16 低八位标识row 高八位标识col
    u8 *map;
};

struct touchpad_event {
    u8 gesture_event;       //手势事件
    s8 x;
    s8 y;
};

#if 0
struct sys_event {
    u16 type;
    u8 consumed;
    void *arg;
    union {
        struct axis_event axis;
        struct codesw_event codesw;
#if EVENT_TOUCH_ENABLE_CONFIG
        struct touch_event 	touch;
#endif
        struct device_event dev;
        struct net_event 	net;
        struct msg_event 	msg;
        struct ir_event     ir;
        struct ai_event     ai;
        struct ear_event    ear;
        struct rcsp_event	rcsp;
        struct chargebox_event chargebox;
        struct matrix_key_event  matrix_key;
        struct touchpad_event touchpad;
        struct adt_event    adt;
    } u;
};
#else

/* 事件来源/标签保持旧接口的 void *arg 语义。
 * 注意：payload 必须紧跟在 sizeof(struct sys_event) 处，event.c 中
 *       "struct sys_event event; u8 payload[32];" 依赖该内存连续性。 */
struct sys_event {
    u16 type;
    u8 len;
    void *arg;
    u8 payload[0];
};
#endif



// struct static_event_handler {
// int event_type;
// void (*handler)(struct sys_event *);
// int (*prob_handler)(struct sys_event *);
// void (*post_handler)(struct sys_event *);
// };

struct static_event_handler {
    u16 event_type;
    int (*prob_handler)(struct sys_event *);
    void (*post_handler)(struct sys_event *);
};


/*
 * 静态事件处理器按优先级放入 .sys_event.<pri>.handler 段，
 * 链接脚本按 4/3/2/1/0 顺序收集，优先级大的先处理。
 */
#if defined(__GNUC__)
#define SYS_EVENT_STATIC_HANDLER_SECTION(pri) \
        __attribute__((section(".sys_event." #pri ".handler"), used))
#else
#define SYS_EVENT_STATIC_HANDLER_SECTION(pri)
#endif

#define SYS_EVENT_STATIC_HANDLER_REGISTER(fn,pri) \
	const struct static_event_handler __static_event_##fn \
        SYS_EVENT_STATIC_HANDLER_SECTION(pri)

extern struct static_event_handler sys_event_handler_begin[];
extern struct static_event_handler sys_event_handler_end[];

/*
 * 兼容旧接口：SYS_EVENT_HANDLER(type, fn, pri)
 * 旧处理器签名为 void fn(struct sys_event *)，这里生成一个返回 0 的包装函数
 * 作为 prob_handler，保持旧调用方式不变。
 */
#define SYS_EVENT_HANDLER(type, fn, pri)                          \
	static int __sys_event_handler_##fn(struct sys_event *e)      \
	{                                                             \
		fn(e);                                                    \
		return 0;                                                 \
	}                                                             \
	SYS_EVENT_STATIC_HANDLER_REGISTER(fn, pri) = {                \
		.event_type     = (type),                                 \
		.prob_handler   = __sys_event_handler_##fn,               \
		.post_handler   = NULL,                                   \
	}

#define list_for_each_static_event_handler(p) \
	for (p = sys_event_handler_begin; p < sys_event_handler_end; p++)



int register_sys_event_handler(int event_type, void* from, u8 priority,
                               void (*handler)(struct sys_event *));


void unregister_sys_event_handler(void (*handler)(struct sys_event *));


/*
 * 事件通知函数,系统有事件发生时调用此函数
 */
int sys_event_notify(u16 type, void* from, void *event, u8 len);

void sys_event_clear(u16 type, void* from);

/*
 * 事件处理超时设置/查询，单位 10ms
 */
void sys_event_timeout_set(int timeout);
int sys_event_timeout_get(void);


#endif
