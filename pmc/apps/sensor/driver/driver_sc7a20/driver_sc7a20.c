#include "sdk_config.h"
#include "sensor_driver.h"

/* L0/L1/L2 → RAM；L3 → Flash（FIFO 类同向，函数级 AT 覆盖） */
#if TCFG_SENSOR_GSENSOR_LEVEL <= 2
#pragma bss_seg(".sensor_bss.L1")
#pragma data_seg(".sensor_data.L1")
#pragma code_seg(".sensor_code.L1")
#else
#pragma bss_seg(".sensor_bss.L2")
#pragma data_seg(".sensor_data.L2")
#pragma code_seg(".sensor_code.L2")
#endif
#pragma const_seg(".sensor_const")
#include "sensor_seg.h"

#define LOG_TAG_CONST       SENSOR_DRIVER
#define LOG_TAG     		"[SENSOR_MANAGER]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_CLI_ENABLE
#define __DEBUG
#include "log.h"

#if CONFIG_SENSOR_DRIVER_ENABLE && TCFG_SC7A20_ENABLE

/***使用驱动前请根据实际接线情况配置（7bit）IIC地址******/
/**SC7A20的SDO 脚接地：            0x18****************/
/**SC7A20的SDO 脚接电源：           0x19****************/
#define IIC_ADDR_W          (0x19U << 1 | 0x0)
#define IIC_ADDR_R          (0x19U << 1 | 0x1)
/*******************************************************/
/* 上层 sensor_driver_run* 的取数缓冲固定 30 帧（u16 data[30*3]） */
#define SENSOR_FIFO_MAX_FRAMES  30
/* 基准 50 帧；SENSOR_FIFO_DEPTH 按 REQ-002 预留 1.2 倍余量（50 -> 60），reader 数不变 */
static axis_data_t accel_data[SENSOR_FIFO_DEPTH(50)];  //accel data buffer
static p11_cbuffer_t  accel_cbuffer;
static cbuffer_child_t entry[3];//支持3个成员读取
static sensor_info_t sensor_info = {
    .type = SENSOR_DRV_ACCELER,
    .name = "sc7a20",
    .range = {2, 4, 8, 16},
    .odr = {10, 25, 50, 100},
    .cbuffer = 0,
};
static s8 sensor_open(u16 range, u16 odr);
static const sensor_regs_t sensor_regs_array[] = {
    {0x57, 0x04},   // DIG_CTRL bit2=1 关 GS 内部 SDA/SCL 上拉，总线只用外部 4.7K
    {0x1f, 0x00},
    {0x20, 0x3F},
    {0x21, 0x70},
    {0x23, 0x10},
    {0x24, 0x40},
    {0x2E, 0x8F},
    {0x22, 0x00},
};

/* 初始化/低频函数放 flash（COLD 类，L1~L3 走 .sensor_code.L2，XIP 运行，省 SRAM） */
AT_GSENSOR_COLD static s8 sensor_check(void)
{
    u8 dev_id = 0;
    sensor_read(IIC_ADDR_R, 0x70, &dev_id, 1, 0);

    if (sensor_info.cbuffer == NULL) {
        sensor_info.cbuffer = &accel_cbuffer;
        cbuf_mult_read_init(sensor_info.cbuffer, accel_data, sizeof(accel_data), 3, entry);
    }
    log_info("[SC7A20]dev_id=%02x cbuf=%x", dev_id, (u32)sensor_info.cbuffer);
    return ((dev_id == 0x28 || dev_id == 0x11) && sensor_info.cbuffer) ? RET_OK : RET_ERR;
}

AT_GSENSOR_COLD static s8 sensor_read_config(void)
{
    u8 reg_val = 0;
    for (u8 i = 0; i < sizeof(sensor_regs_array) / sizeof(sensor_regs_t); i++) {
        if (sensor_read(IIC_ADDR_R, sensor_regs_array[i].addr, &reg_val, 1, 0) == RET_ERR) {
            return RET_ERR;
        }
        log_debug("reg %02x = %02x", sensor_regs_array[i].addr, reg_val);
    }
    return RET_OK;
}

AT_GSENSOR_COLD static s8 sensor_open(u16 range, u16 odr)
{
    const u8 config_range[4] = {0x00, 0x10, 0x20, 0x30};
    const u8 config_odr[4]   = {0x2F, 0x3F, 0x4F, 0x5F};

    u8 acc_conf_odr   = 0x3F;  //默认 25hz
    u8 acc_conf_range = 0x10;  //默认 +-4g

    /* SC7A20 上电后需过 tPOR 才响应 I2C，PMC 启动即访问会 NACK 致 open 失败且无自愈路径；
     * 这里补「等芯片就绪」并整轮重试，3×20ms 覆盖 tPOR 典型值。 */
    s8 wret = RET_ERR;
    u8 fail_idx = 0;
    for (u8 retry = 0; retry < 3; retry++) {
        wret = RET_OK;
        for (u8 i = 0; i < sizeof(sensor_regs_array) / sizeof(sensor_regs_t); i++) {
            if (sensor_write(IIC_ADDR_W, sensor_regs_array[i].addr, (u8 *)&sensor_regs_array[i].value, 1) == RET_ERR) {
                wret = RET_ERR;
                fail_idx = i;
                break;
            }
        }
        if (wret == RET_OK) {
            break;
        }
        log_error("[SC7A20] open retry %d: reg 0x%02x write fail",
                  retry + 1, sensor_regs_array[fail_idx].addr);
        mdelay(20);
    }
    if (wret != RET_OK) {
        return RET_ERR;
    }

    for (u8 i = 0; i < 4; i++) {
        if (sensor_info.range[i] == range) {
            acc_conf_range = config_range[i];
        }
        if (sensor_info.odr[i] == odr) {
            acc_conf_odr = config_odr[i];
        }
    }

    sensor_write(IIC_ADDR_W, 0x20, &acc_conf_odr, 1);
    sensor_write(IIC_ADDR_W, 0x23, &acc_conf_range, 1);
#if TCFG_GSENSOR_IO_INT_EN
    /* INT1 输出 FIFO 水印（WTM）：FIFO(FTH=15) 与 0x24/0x2E 已在初始化表配好 */
    u8 int1_cfg = 0x04;
    if (sensor_write(IIC_ADDR_W, 0x22, &int1_cfg, 1) == RET_ERR) {
        log_error("[SC7A20] config WTM int fail");
        return RET_ERR;
    }
#endif
    return RET_OK;
}


AT_GSENSOR_COLD static s8 sensor_close(void)
{
    u8 val = 0;
    return sensor_write(IIC_ADDR_W, 0x20, &val, 1);
}

/* 高频：定时器轮询或 INT1 水印中断调用 → FIFO 类（L0~L2 SRAM / L3 Flash） */
AT_SENSOR_FIFO static s8 sensor_read_fifo_data(void *arg, u16 *len)
{
    u8 fifo_len = 0;
    u8 store_len = 0;
    u8 temp_arry[6];
    axis_data_t *accel = arg;

    sensor_read(IIC_ADDR_R, 0x2f, &fifo_len, 1, 0);
    fifo_len = fifo_len & 0x1f;
    log_debug("%s fifo:%d", __func__, fifo_len);
    /* 超出上层缓冲的帧照读丢弃，保证 FIFO 清空不堵 */
    store_len = (fifo_len > SENSOR_FIFO_MAX_FRAMES) ? SENSOR_FIFO_MAX_FRAMES : fifo_len;
    for (u8 i = 0; i < fifo_len; i++) {
        sensor_read(IIC_ADDR_R, 0xa8, temp_arry, 6, 0);
        if (i >= store_len) {
            continue;
        }
        accel[i].x = (((s16)((s16)temp_arry[1] * 256 + temp_arry[0])) >> 3);
        accel[i].y = -(((s16)((s16)temp_arry[3] * 256 + temp_arry[2])) >> 3);
        accel[i].z = (((s16)((s16)temp_arry[5] * 256 + temp_arry[4])) >> 3);

        /* printf(" xyz(%d,%d): %d %d %d", fifo_len, i, accel[i].x, accel[i].y,  accel[i].z); */
    }
    if (store_len) {
        log_debug(" xyz(%d): %d %d %d", fifo_len,  accel[0].x, accel[0].y, accel[0].z);
    }
    fifo_len = store_len * sizeof(axis_data_t);

    if ((fifo_len > 0) && (sensor_info.cbuffer)) {

        if (!cbuf_mult_is_write_able(sensor_info.cbuffer, fifo_len)) {
            cbuf_mult_read_alloc_len_updata(sensor_info.cbuffer, 0, fifo_len);
            cbuf_mult_read_alloc_len_updata(sensor_info.cbuffer, 1, fifo_len);
            log_debug("cbuf update");
        }
        u32 wlen = cbuf_mult_write(sensor_info.cbuffer, arg, fifo_len);
        log_debug("cbuf wlen=%d glen=%d", wlen, fifo_len);
    }
    *len = fifo_len;
    return RET_OK;
}


#if CONFIG_SENSOR_SLEEP_ENABLE
/* ODR 编码：0x2x=10Hz 0x3x=25Hz 0x4x=50Hz 0x5x=100Hz 0x6x=200Hz，bit3=LPen(低功耗 8bit) */
static const sensor_regs_t sensor_wakeup_regs_array[] = {
    {0x20, 0x2F},   //10Hz 低功耗(8bit)：ODR 最低采样档，翻腕峰值持续 >100ms 可被采到
    {0x23, 0x80},   //+-2g(16mg/LSB)+BDU，关 HR 保持低功耗
    {0x21, 0x31},   //HPF 配置(实测本传感器 AOI 不滤除重力)
    {0x22, 0x40},   //AOI 中断 on INT1
    {0x25, 0x00},   //INT1 高有效
    {0x24, 0x10},   //LIR_INT1 锁存：q32f 处理有延迟，不锁存则翻腕结束后读 0x31 已无事件
    {0x2E, 0x00},   //FIFO bypass：休眠期只需 AOI 中断，不攒 FIFO
    {0x32, 0x44},   //门限 1088mg(16mg/LSB)：静态单轴最大 1g，余量 88mg；翻腕动态分量可越过
    {0x33, 0x00},   //无持续时间要求，超阈立即中断
    {0x30, 0x2a},   //x,y,z 高事件或检测；最后使能，避免用复位默认门限
};

AT_SENSOR_COLD static s8 sensor_wakeup_enable(void)
{
    log_info("sensor_wakeup_enable start");
    for (u8 i = 0; i < sizeof(sensor_wakeup_regs_array) / sizeof(sensor_regs_t); i++) {
        if (sensor_write(IIC_ADDR_W, sensor_wakeup_regs_array[i].addr, (u8 *)&sensor_wakeup_regs_array[i].value, 1) == RET_ERR) {
            log_error("[SC7A20] sleep cfg fail at reg 0x%02x", sensor_wakeup_regs_array[i].addr);
            return RET_ERR;
        }
    }
    /* 配置期间可能产生瞬态事件被 latch 住，延时后读 0x31 一并清掉，
     * 避免刚进休眠就被自身配置唤醒。 */
    mdelay(200);
    u8 src = 0;
    sensor_read(IIC_ADDR_R, 0x31, &src, 1, 0);
    log_info("sensor_wakeup_enable done src@200ms=0x%02x", src);
    return RET_OK;
}

AT_SENSOR_COLD __attribute__((weak)) s8 driver_sc7a20_is_wake(void)
{
    u8 reg_val = 0;
    if (sensor_read(IIC_ADDR_R, 0x31, &reg_val, 1, 0) == RET_ERR) {
        log_error("[SC7A20] read int1_src fail");
        return RET_ERR;
    }
    log_info("[SC7A20] int1_src=0x%02x", reg_val);
    if (!(reg_val & 0x2a)) {
        return RET_ERR;             /* 无 AOI 事件，继续休眠 */
    }
    if (sensor_open(4, 25) != RET_OK) {
        log_error("[SC7A20] reopen after wake fail");
        return RET_ERR;
    }
    return RET_OK;
}
#endif

REGISTER_SENSOR(sensor_acc) = {
    .info    = &sensor_info,
    .online  = sensor_check,
    .open    = sensor_open,
    .close   = sensor_close,
    .run     = sensor_read_fifo_data,
#if CONFIG_SENSOR_SLEEP_ENABLE
    .sleep   = sensor_wakeup_enable,
#endif
};

#endif
