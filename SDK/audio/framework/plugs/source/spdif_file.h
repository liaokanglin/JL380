#ifndef __SPDIF_FILE_H
#define __SPDIF_FILE_H



#define SPDIF_RX_CLK		    320 * 1000000UL
/* #define SPDIF_DEC_DATA_BUF_LEN  1024*4 */
// SPDIF 一个包是192个，设置为768则是4个包的数据
//16bit:x*2*2*2, 24bit:192*4*2*2
#if defined(TCFG_VIRTUAL_SURROUND_EFF_MODULE_NODE_ENABLE) && TCFG_VIRTUAL_SURROUND_EFF_MODULE_NODE_ENABLE
#define SPDIF_DATA_DMA_LEN     (192 * 2 * 2 * 2 * 2)
#else
#define SPDIF_DATA_DMA_LEN     (192 * 2 * 2 * 2)
#endif
#define SPDIF_INF_DMA_LEN	   (192 * 2 * 2 / 2)
enum hdmi_det_mode_enum {
    HDMI_DET_UNUSED,
    HDMI_DET_BY_IO,
    HDMI_DET_BY_CEC,
};
enum audio_spdif_state_enum {
    AUDIO_SPDIF_STATE_CLOSE,
    AUDIO_SPDIF_STATE_INIT,
    AUDIO_SPDIF_STATE_START,
    AUDIO_SPDIF_STATE_STOP,
};
/*
 * 每个输入源在配置工具界面里有两个 IO 槽位：
 *   [0] 模拟口，[1] 数字口。
 * 界面上的“端口类型”选项直接选择槽位：模拟 -> [0]，数字 -> [1]。
 * 选中的槽位未配置（0xff）时回落到另一槽位并打错误日志。
 */
#define SPDIF_PORT_SLOT_ANALOG  0
#define SPDIF_PORT_SLOT_DIGITAL 1
#define SPDIF_PORT_SLOT_NUM     2

/* 端口类型（配置工具界面选择），同时决定使用哪个槽位 */
enum spdif_port_type {
    SPDIF_PORT_TYPE_ANALOG = 0,     /* 模拟：使用 [0] 口，走模拟输入通路 */
    SPDIF_PORT_TYPE_DIGITAL,        /* 数字：使用 [1] 口，走数字输入通路 */
    SPDIF_PORT_TYPE_NUM,
};

/*
 * cfg_tool.bin spdif RX 参数结构。
 * 字段按配置工具的分组顺序排列，每个分组首位是 4 字节端口类型（int）：
 *   CFG_SPDIF_CFG_ID (18B): hdmi_port_type ~ iic_num
 *   CFG_OPT_CFG_ID   (8B) : opt_port_type ~ opt_port[1]
 *   CFG_COAL_CFG_ID  (8B) : coal_port_type ~ coal_port[1]
 * 配置工具里三个“端口类型”项必须定义为 4 字节，
 * 取值 0=模拟（使用 [0] 口）、1=数字（使用 [1] 口）。
 */
struct spdif_file_cfg {
    //HDMI ARC配置
    int  hdmi_port_type;     // 0=模拟([0])，1=数字([1])
    u16 hdmi_port[2];
    u8  hdmi_det_mode;
    u16 hdmi_det_port;
    u16 cec_io_port;
    u16 iic_scl_port;
    u16 iic_sda_port;
    u8  iic_num;
    //OPT/COAL
    int  opt_port_type;      // 0=模拟([0])，1=数字([1])
    u16 opt_port[2];
    int coal_port_type;     // 0=模拟([0])，1=数字([1])
    u16 coal_port[2];
} __attribute__((packed));
//
void audio_spdif_file_init(void);
//获取spdif 节点配置参数
struct spdif_file_cfg *audio_spdif_file_get_cfg(void);

//获取spdif 节点配置的CEC IO
int get_hdmi_cec_io(void);
/* spdif_init
 * @description: 初始化spdif
 * @note: 无
 */
void *spdif_init(void);


/* spdif_release
 * @description: 释放掉spdif_init 申请的内存
 * @return：无
 * @note: 无
 */
void spdif_release();


/* spdif_start
 * @description: 打开spdif，此时spdif 数据中断开始有数据输入
 * @return：无
 * @note:
 */
void spdif_start(void);


/* spdif_stop
 * @description: 关闭spdif，停止spdif 数据中断数据输入
 * @return：返回0表示成功
 * @note:
 */
int spdif_stop(void);


//提供给外部用于设置默认启动的spdif io 的接口,spdif_init前设置
void set_spdif_default_io(u8 port, u8 port_mode);
/* 提供给外部用于切换 spdif io 的接口
 * port:      比如 IO_PORTA_06
 * port_mode: 比如 SPDIF_IN_ANALOG_PORT_A 或者 SPDIF_IN_DIGITAL_PORT_A(详见 SPDIF_SLAVE_CH 枚举)
 */
void spdif_io_port_switch(u8 port, u8 port_mode);

/*循环切换配置文件里配置的输入IO*/
void spdif_io_loop_switch(void);


/* 获取当前输入源是否是HDMI */
int spdif_is_hdmi_source(void);

/* 如果当前为HDMI数据源时，需等CEC通信后数据稳定了，由外部控制是否往后面推数*/
void spdif_hdmi_set_push_data_en(u8 en);

/* 获取 spdif 输入源的IO */
u8 get_spdif_source_io(void);

/* spdif 数据清零设置函数 */
void spdif_set_data_clean(u8 on);

/* spdif 数据清零标志位获取函数 */
u8 spdif_get_data_clean_flag(void);

/* 当前HDMI是否插入(HDMI检测脚检测), 500ms更新值 */
extern u8 hdmi_is_online(void);

/* 通过消息队列重启 spdif 数据流 */
extern int spdif_restart_by_taskq(void);

/* 通过消息队列重启 spdif 数据流 */
extern int spdif_open_player_by_taskq(int delay_us);

/* 获取 spdif 数据流是否处于打开状态 */
extern bool spdif_player_runing(void);

//spdif 切源的时候解mute
extern void spdif_switch_source_unmute();

//设置spdif source
extern void spdif_set_port_by_index(u8 index);

//获取当前spdif source
extern u8 spdif_get_cur_port_index();


u8 is_spdif_file_stream_run(void);

int get_spdif_driver_state(void);

extern int spdif_open_le_audio_by_taskq(void);
extern int spdif_le_audio_music_stop_by_taskq(void);
extern int spdif_first_in_flag;

void spdif_stream_start(void);
void spdif_stream_stop(void);
void spdif_stream_run_open_player(void);

void spdif_fade_in_again();

bool spdif_fmt_complete(void);
#endif

