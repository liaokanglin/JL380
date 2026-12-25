#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".aab22_vacc.data.bss")
#pragma data_seg(".aab22_vacc.data")
#pragma const_seg(".aab22_vacc.text.const")
#pragma code_seg(".aab22_vacc.text")
#endif

#include "aab22_vacc.h"
#include "clock.h"
#include "system/includes.h"
#include "app_config.h"
#include "iic_api.h"

#if TCFG_AAB22_VACC_ENABLE

typedef struct {
    u8 iic_hdl;
    u8 sa0;
    u8 mode;
    u8 range;
    u8 mapping;
    u8 inited;
    u32 scl_io;
    u32 sda_io;
    u32 io_mode;
} AAB22_VAR;

static AAB22_VAR aab22_var;

#define __this  (&aab22_var)

#define AAB22_I2C_HALF_NOPS     70
#define AAB22_I2C_BUF_NOPS      300
#define AAB22_I2C_TXN_GAP_NOPS  10000
#define AAB22_I2C_SETUP_NOPS    (AAB22_I2C_HALF_NOPS * 2)

#define AAB22_SCL_H()    gpio_set_mode(IO_PORT_SPILT(__this->scl_io), __this->io_mode)
#define AAB22_SCL_L()    gpio_set_mode(IO_PORT_SPILT(__this->scl_io), PORT_OUTPUT_LOW)
#define AAB22_SDA_H()    gpio_set_mode(IO_PORT_SPILT(__this->sda_io), __this->io_mode)
#define AAB22_SDA_L()    gpio_set_mode(IO_PORT_SPILT(__this->sda_io), PORT_OUTPUT_LOW)
#define AAB22_SDA_READ() gpio_read(__this->sda_io)

static void aab22_i2c_delay(void)
{
    delay_nops(AAB22_I2C_HALF_NOPS);
}

static void aab22_i2c_start(void)
{
    delay_nops(AAB22_I2C_BUF_NOPS);
    AAB22_SDA_H();
    aab22_i2c_delay();
    AAB22_SCL_H();
    aab22_i2c_delay();
    AAB22_SDA_L();
    aab22_i2c_delay();
    AAB22_SCL_L();
    aab22_i2c_delay();
}

static void aab22_i2c_stop(void)
{
    AAB22_SDA_L();
    aab22_i2c_delay();
    AAB22_SCL_H();
    aab22_i2c_delay();
    AAB22_SDA_H();
    aab22_i2c_delay();
}

/* 发送一个字节*/
static u8 aab22_i2c_tx(u8 byte)
{
    u8 ack;
    u8 i;

    local_irq_disable();
    AAB22_SCL_L();
    for (i = 0; i < 8; i++) {
        if (byte & 0x80) {
            AAB22_SDA_H();
        } else {
            AAB22_SDA_L();
        }
        byte <<= 1;
        delay_nops(AAB22_I2C_SETUP_NOPS);

        AAB22_SCL_H();
        aab22_i2c_delay();
        AAB22_SCL_L();
        aab22_i2c_delay();
    }

    AAB22_SDA_H();
    delay_nops(AAB22_I2C_SETUP_NOPS);
    AAB22_SCL_H();
    aab22_i2c_delay();
    ack = (AAB22_SDA_READ() == 0) ? 1 : 0;
    AAB22_SCL_L();
    aab22_i2c_delay();
    local_irq_enable();

    return ack;
}

/* 读一个字节*/
static u8 aab22_i2c_rx(u8 ack)
{
    u8 byte = 0;
    u8 i;

    local_irq_disable();
    AAB22_SDA_H();
    for (i = 0; i < 8; i++) {
        byte <<= 1;
        aab22_i2c_delay();
        AAB22_SCL_H();
        aab22_i2c_delay();
        if (AAB22_SDA_READ()) {
            byte |= 1;
        }
        AAB22_SCL_L();
        aab22_i2c_delay();
    }

    if (ack) {
        AAB22_SDA_L();
    } else {
        AAB22_SDA_H();
    }
    aab22_i2c_delay();
    AAB22_SCL_H();
    aab22_i2c_delay();
    AAB22_SCL_L();
    aab22_i2c_delay();
    AAB22_SDA_H();
    local_irq_enable();

    return byte;
}

/* 总线恢复*/
static void aab22_i2c_bus_recover(void)
{
    u8 i;

    AAB22_SDA_H();
    for (i = 0; i < 9; i++) {
        AAB22_SCL_L();
        aab22_i2c_delay();
        AAB22_SCL_H();
        aab22_i2c_delay();
    }

    AAB22_SCL_L();
    aab22_i2c_delay();
    aab22_i2c_stop();
}

static u8 aab22_i2c_probe(u8 addr8)
{
    u8 ack;

    aab22_i2c_start();
    ack = aab22_i2c_tx(addr8);
    aab22_i2c_stop();

    return ack;
}

static void aab22_i2c_check_idle(void)
{
    AAB22_SCL_H();
    AAB22_SDA_H();
    aab22_i2c_delay();
    printf("i2c idle: scl(io%d)=%d sda(io%d)=%d\n",
           __this->scl_io, gpio_read(__this->scl_io),
           __this->sda_io, gpio_read(__this->sda_io));
}

static void aab22_i2c_scan(void)
{
    u8 addr;

    printf("i2c scan:");
    for (addr = 0x08; addr <= 0x77; addr++) {
        if (aab22_i2c_probe((u8)(addr << 1))) {
            printf(" 0x%02x", addr);
        }
    }
    printf("\n");
}

/* 连续写寄存器*/
static int aab22_i2c_write_raw(u8 reg, const u8 *buf, u8 len)
{
    u8 addr = AAB22_I2C_ADDR_8BIT(__this->sa0);
    u8 attempt;
    u8 i;
    u8 ok;

    if (!__this->inited) {
        return AAB22_ERR_STATE;
    }

    for (attempt = 0; attempt < 2; attempt++) {
        if (attempt) {
            aab22_i2c_bus_recover();
        }
        delay_nops(AAB22_I2C_TXN_GAP_NOPS);

        ok = 1;
        aab22_i2c_start();
        if (!aab22_i2c_tx(addr & 0xfe)) {
            ok = 0;
        } else if (!aab22_i2c_tx(reg)) {
            ok = 0;
        } else {
            for (i = 0; i < len; i++) {
                if (!aab22_i2c_tx(buf[i])) {
                    ok = 0;
                    break;
                }
            }
        }
        aab22_i2c_stop();

        if (ok) {
            return AAB22_OK;
        }
        if (!attempt) {
            printf("i2c write reg 0x%02x no ack, retry\n", reg);
        }
    }

    printf("i2c write reg 0x%02x failed\n", reg);
    return AAB22_ERR_IIC;
}

/* 连续读寄存器*/
static int aab22_i2c_read_raw(u8 reg, u8 *buf, u8 len)
{
    u8 addr = AAB22_I2C_ADDR_8BIT(__this->sa0);
    u8 attempt;
    u8 i;
    u8 ok;

    if (!__this->inited) {
        return AAB22_ERR_STATE;
    }

    for (attempt = 0; attempt < 2; attempt++) {
        if (attempt) {
            aab22_i2c_bus_recover();
        }
        delay_nops(AAB22_I2C_TXN_GAP_NOPS);

        ok = 1;
        aab22_i2c_start();
        if (!aab22_i2c_tx(addr & 0xfe)) {
            ok = 0;
        } else if (!aab22_i2c_tx(reg)) {
            ok = 0;
        } else {
            aab22_i2c_start();
            if (!aab22_i2c_tx(addr | 0x01)) {
                ok = 0;
            } else {
                for (i = 0; i < len; i++) {
                    buf[i] = aab22_i2c_rx(i < (u8)(len - 1));
                }
            }
        }
        aab22_i2c_stop();

        if (ok) {
            return AAB22_OK;
        }
        if (!attempt) {
            printf("i2c read reg 0x%02x no ack, retry\n", reg);
        }
    }

    printf("i2c read reg 0x%02x failed\n", reg);
    return AAB22_ERR_IIC;
}

int aab22_reg_write(u8 reg, u8 val)
{
    return aab22_i2c_write_raw(reg, &val, 1);
}

int aab22_reg_read(u8 reg, u8 *val)
{
    if (!val) {
        return AAB22_ERR_PARAM;
    }
    return aab22_i2c_read_raw(reg, val, 1);
}

int aab22_reg_reads(u8 reg, u8 *buf, u8 len)
{
    if (!buf || !len) {
        return AAB22_ERR_PARAM;
    }
    return aab22_i2c_read_raw(reg, buf, len);
}

/* 读-改-写*/
int aab22_reg_update(u8 reg, u8 mask, u8 val)
{
    u8 tmp;
    int ret;

    ret = aab22_reg_read(reg, &tmp);
    if (ret) {
        return ret;
    }

    tmp = (u8)((tmp & (u8)~mask) | (val & mask));
    return aab22_reg_write(reg, tmp);
}

/* 工作/掉电控制: on=1 正常工作, 0 掉电(仅 I2C 工作) */
int aab22_set_power(u8 on)
{
    return aab22_reg_update(AAB22_REG_SYS, AAB22_SYS_PD,
                            on ? 0 : AAB22_SYS_PD);
}

/* 设置工作模式: 0 低噪(0~2kHz) / 1 低功耗(0~0.8kHz) */
int aab22_set_mode(u8 mode)
{
    __this->mode = mode ? AAB22_MODE_LOW_POWER : AAB22_MODE_LOW_NOISE;
    return aab22_reg_update(AAB22_REG_SYS, AAB22_SYS_LPM,
                            __this->mode ? AAB22_SYS_LPM : 0);
}

/* 设置量程: 0 = ±4.30g / 1 = ±6.45g */
int aab22_set_range(u8 range)
{
    __this->range = range ? AAB22_RANGE_6G : AAB22_RANGE_4G;
    return aab22_reg_update(AAB22_REG_CFG, AAB22_CFG_RANGE_6G,
                            __this->range ? AAB22_CFG_RANGE_6G : 0);
}

/* 自检结果输出使能(ST_OK_EN) */
int aab22_set_st_ok_en(u8 en)
{
    return aab22_reg_update(AAB22_REG_CFG, AAB22_CFG_ST_OK_EN,
                            en ? AAB22_CFG_ST_OK_EN : 0);
}

/* 使能/关闭 X/Z 轴的数据通路和 TDM 输出 */
int aab22_set_axis_en(u8 axis, u8 on)
{
    u8 mask = 0;
    u8 val = 0;

    if (axis & AAB22_AXIS_X) {
        mask |= AAB22_CFG_AXISX_EN;
        if (on) {
            val |= AAB22_CFG_AXISX_EN;
        }
    }
    if (axis & AAB22_AXIS_Z) {
        mask |= AAB22_CFG_AXISZ_EN;
        if (on) {
            val |= AAB22_CFG_AXISZ_EN;
        }
    }

    if (!mask) {
        return AAB22_ERR_PARAM;
    }

    return aab22_reg_update(AAB22_REG_CFG, mask, val);
}

/* TDM 输出开关: on=1 开启, 0 关闭(寄存器 TDM_PD 是反极性) */
int aab22_set_tdm_en(u8 on)
{
    /* TDM_PD: 1 = 关闭 TDM; 0 = 开启 TDM */
    return aab22_reg_update(AAB22_REG_CFG, AAB22_CFG_TDM_PD,
                            on ? 0 : AAB22_CFG_TDM_PD);
}

/* 设置 TDM SLOT 映射: 0 = SLOT0/2, 1 = SLOT4/6 */
int aab22_set_tdm_mapping(u8 mapping)
{
    __this->mapping = mapping ? AAB22_TDM_MAP_SLOT4_SLOT6
                      : AAB22_TDM_MAP_SLOT0_SLOT2;
    return aab22_reg_update(AAB22_REG_CFG, AAB22_CFG_MAPPING,
                            __this->mapping ? AAB22_CFG_MAPPING : 0);
}

/* TDM 延迟: 0 无延迟, 1 延迟一个 BCLK */
int aab22_set_tdm_delayd(u8 on)
{
    return aab22_reg_update(AAB22_REG_CFG, AAB22_CFG_DELAYD,
                            on ? AAB22_CFG_DELAYD : 0);
}

/* TDM 采样沿: 0 = BCLK 上升沿, 1 = 下降沿 */
int aab22_set_tdm_data_valid(u8 edge)
{
    return aab22_reg_update(AAB22_REG_CFG, AAB22_CFG_DATA_VALID,
                            edge ? AAB22_CFG_DATA_VALID : 0);
}

/* 一次写完 0x42 的 TDM 配置并打开 TDM 输出 */
int aab22_set_tdm(u8 mapping, u8 delayd, u8 data_valid, u8 axis_en)
{
    u8 val = 0;

    __this->mapping = mapping ? AAB22_TDM_MAP_SLOT4_SLOT6
                      : AAB22_TDM_MAP_SLOT0_SLOT2;

    if (__this->mapping) {
        val |= AAB22_CFG_MAPPING;
    }
    if (delayd) {
        val |= AAB22_CFG_DELAYD;
    }
    if (data_valid) {
        val |= AAB22_CFG_DATA_VALID;
    }
    if (axis_en & AAB22_AXIS_X) {
        val |= AAB22_CFG_AXISX_EN;
    }
    if (axis_en & AAB22_AXIS_Z) {
        val |= AAB22_CFG_AXISZ_EN;
    }

    /* TDM_PD 清零 => 开启 TDM 输出 */
    return aab22_reg_update(AAB22_REG_CFG,
                            AAB22_CFG_MAPPING | AAB22_CFG_DELAYD |
                            AAB22_CFG_DATA_VALID | AAB22_CFG_AXISX_EN |
                            AAB22_CFG_AXISZ_EN | AAB22_CFG_TDM_PD,
                            val);
}

/* 读状态寄存器 0x46 */
int aab22_read_status(u8 *status)
{
    return aab22_reg_read(AAB22_REG_STATUS, status);
}

/* 读自检输出值 0x47~0x4E */
int aab22_read_selftest(struct aab22_self_test_value *val)
{
    u8 buf[8];
    int ret;

    if (!val) {
        return AAB22_ERR_PARAM;
    }

    /* 0x47~0x4E: OUTX_ST1/OUTX_ST2/OUTZ_ST1/OUTZ_ST2, 寄存器地址自增可连续读 */
    ret = aab22_reg_reads(AAB22_REG_OUTX_ST1_H, buf, sizeof(buf));
    if (ret) {
        return ret;
    }

    val->outx_st1 = ((u16)buf[0] << 8) | buf[1];
    val->outx_st2 = ((u16)buf[2] << 8) | buf[3];
    val->outz_st1 = ((u16)buf[4] << 8) | buf[5];
    val->outz_st2 = ((u16)buf[6] << 8) | buf[7];

    return AAB22_OK;
}

/* 执行自检: 打开 ST_OK_EN -> 写 0x27 -> 等待 -> 读状态和自检值 */
int aab22_self_test(struct aab22_self_test_result *res)
{
    u8 status = 0;
    int ret;

    if (!res) {
        return AAB22_ERR_PARAM;
    }

    memset(res, 0, sizeof(struct aab22_self_test_result));

    /* 1) 打开自检结果输出, 否则 0x46 里的 ST_OK 不会刷新 */
    ret = aab22_set_st_ok_en(1);
    if (ret) {
        return ret;
    }

    /* 2) 0x40 写 0x27 启动自检 */
    ret = aab22_reg_write(AAB22_REG_SELF_TEST, AAB22_SELF_TEST_CMD);
    if (ret) {
        return ret;
    }

    /* 3) 自检耗时 21.5ms(LNM) / 43ms(LPM), 留 2ms 余量 */
    mdelay(__this->mode == AAB22_MODE_LOW_POWER ? 45 : 24);

    /* 4) 读状态判断自检结果 */
    ret = aab22_read_status(&status);
    if (ret) {
        return ret;
    }

    res->status   = status;
    res->st_ok_x  = (status & AAB22_STATUS_ST_OK_X) ? 1 : 0;
    res->st_ok_z  = (status & AAB22_STATUS_ST_OK_Z) ? 1 : 0;
    res->amp_ok_x = (status & AAB22_STATUS_AMP_OK_X) ? 1 : 0;
    res->amp_ok_z = (status & AAB22_STATUS_AMP_OK_Z) ? 1 : 0;

    /* 自检输出值, 单位 mg, 正常范围 300~950mg(规格书表 2) */
    return aab22_read_selftest(&res->value);
}

/* 从一帧 SLOT 数据里取出 X/Z 原始值 */
int aab22_parse_tdm(const u16 *slots, u8 slot_num, u8 mapping,
                    struct aab22_sample *sample)
{
    u8 x_slot;
    u8 z_slot;

    if (!slots || !sample) {
        return AAB22_ERR_PARAM;
    }

    if (mapping == AAB22_TDM_MAP_SLOT4_SLOT6) {
        x_slot = 4;
        z_slot = 6;
    } else {
        x_slot = 0;
        z_slot = 2;
    }

    /* 帧长不够, 说明主机 TDM 配置的 SLOT 数和芯片不一致 */
    if (slot_num <= z_slot) {
        printf("slot_num(%d) too small for mapping %d\n", slot_num, mapping);
        return AAB22_ERR_PARAM;
    }

    /* TDM 输出是 16bit 有符号数, 转成 s16 后即为加速度原始值 */
    sample->x = (s16)slots[x_slot];
    sample->z = (s16)slots[z_slot];

    return AAB22_OK;
}

/* 原始值换算成 mg */
s32 aab22_raw_to_mg(s16 raw, u8 range)
{
    s32 lsb_per_g = (range == AAB22_RANGE_6G) ? AAB22_LSB_PER_G_6G
                    : AAB22_LSB_PER_G_4G;

    return ((s32)raw * 1000) / lsb_per_g;
}

/* 填充默认配置 */
int aab22_vacc_default_config(struct aab22_vacc_config *cfg)
{
    if (!cfg) {
        return AAB22_ERR_PARAM;
    }

    memset(cfg, 0, sizeof(struct aab22_vacc_config));

    cfg->iic_hdl       = 0;
    cfg->iic_config    = NULL;                          /* 必须由调用者填 I2C 引脚 */
    cfg->sa0           = AAB22_SA0_GND;                 /* 地址 0x18 */
    cfg->mode          = AAB22_MODE_LOW_NOISE;          /* 低噪模式 */
    cfg->range         = AAB22_RANGE_4G;                /* ±4.30g */
    cfg->tdm_mapping   = AAB22_TDM_MAP_SLOT0_SLOT2;     /* X->0, Z->2 */
    cfg->tdm_delayd    = 0;                             /* 无延迟 */
    cfg->tdm_data_valid = AAB22_TDM_RISING_EDGE;        /* BCLK 上升沿 */
    cfg->axis_en       = AAB22_AXIS_XZ;                 /* 双轴使能 */
    cfg->st_ok_en      = 0;                             /* 平时不输出自检标志 */
    cfg->self_test_en  = 1;                             /* init 时做自检 */

    return AAB22_OK;
}

/* 读 WHO_AM_I, 确认芯片在位(固定 0x20) */
int aab22_vacc_check_id(void)
{
    u8 id = 0;
    int ret;

    ret = aab22_reg_read(AAB22_REG_WHO_AM_I, &id);
    if (ret) {
        return ret;
    }

    if (id != AAB22_WHO_AM_I_VALUE) {
        printf("who am i mismatch: 0x%02x, expect 0x%02x\n",
               id, AAB22_WHO_AM_I_VALUE);
        return AAB22_ERR_ID;
    }

    printf("who am i: 0x%02x\n", id);
    return AAB22_OK;
}

/* 初始化: 确认 ID -> 配置 SYSTEM -> 自检 -> 打开 TDM 和轴 */
int aab22_vacc_init(const struct aab22_vacc_config *cfg)
{
    int ret;
    u8 retry;

    if (!cfg) {
        return AAB22_ERR_PARAM;
    }

    memset(__this, 0, sizeof(AAB22_VAR));
    __this->iic_hdl = cfg->iic_hdl;
    __this->sa0     = (cfg->sa0 == AAB22_SA0_VDD) ? AAB22_SA0_VDD
                      : AAB22_SA0_GND;
    __this->mode    = cfg->mode;
    __this->range   = cfg->range;
    __this->mapping = cfg->tdm_mapping;

    /* 取 I2C 引脚并配置成空闲态(输入上拉), 必须由调用者提供 */
    const struct iic_master_config *iic_cfg = cfg->iic_config;
    if (!iic_cfg || (iic_cfg->scl_io == iic_cfg->sda_io)) {
        printf("iic config error\n");
        return AAB22_ERR_PARAM;
    }
    __this->scl_io  = iic_cfg->scl_io;
    __this->sda_io  = iic_cfg->sda_io;
    /* 内部上拉取最强档(5K), 减小 SDA 上升时间; 外部仍建议 2.5k */
    __this->io_mode = PORT_INPUT_PULLUP_5K;

    AAB22_SCL_H();
    AAB22_SDA_H();
    __this->inited = 1;

    /* MCLK 刚起来时芯片还没准备好, 等一会儿再访问 I2C */
    mdelay(20);
    aab22_i2c_check_idle();

    /* b) 确认 I2C 通信正常; 先重试几次, 仍失败再换另一个 SA0 地址 */
    for (retry = 0; retry < 3; retry++) {
        ret = aab22_vacc_check_id();
        if (!ret) {
            break;
        }
        mdelay(5);
    }
    if (ret) {
        u8 other_sa0 = __this->sa0 ? AAB22_SA0_GND : AAB22_SA0_VDD;

        printf("addr 0x%02x no ack, try 0x%02x\n",
               AAB22_I2C_ADDR_7BIT(__this->sa0), AAB22_I2C_ADDR_7BIT(other_sa0));
        if (aab22_i2c_probe(AAB22_I2C_ADDR_8BIT(other_sa0))) {
            printf("found device at 0x%02x, switch sa0\n",
                   AAB22_I2C_ADDR_7BIT(other_sa0));
            __this->sa0 = other_sa0;
            ret = aab22_vacc_check_id();
        }
        if (ret) {
            aab22_i2c_scan();
            goto __err;
        }
    }

    /* c) SYSTEM 配置: 正常工作 + 低噪/低功耗 + 量程 + 自检标志输出 */
    ret = aab22_set_power(1);
    if (ret) {
        goto __err;
    }
    ret = aab22_set_mode(cfg->mode);
    if (ret) {
        goto __err;
    }
    ret = aab22_set_range(cfg->range);
    if (ret) {
        goto __err;
    }
    ret = aab22_set_st_ok_en(cfg->st_ok_en ? 1 : 0);
    if (ret) {
        goto __err;
    }

    /* d) 自检: 只有两轴 ST_OK 都正常才继续往下配置 TDM */
    if (cfg->self_test_en) {
        struct aab22_self_test_result st;

        ret = aab22_self_test(&st);
        if (ret) {
            goto __err;
        }
        if (!st.st_ok_x || !st.st_ok_z) {
            printf("self test failed, status 0x%02x\n", st.status);
            ret = AAB22_ERR_SELFTEST;
            goto __err;
        }
        printf("self test ok, x1=%d x2=%d z1=%d z2=%d\n",
               st.value.outx_st1, st.value.outx_st2,
               st.value.outz_st1, st.value.outz_st2);

        /* 自检过程会强制打开 ST_OK_EN, 用户没要求输出就恢复为关闭 */
        if (!cfg->st_ok_en) {
            aab22_set_st_ok_en(0);
        }
    }

    /* e) TDM 配置并使能对应轴, 此时芯片开始往 SOUT 输出加速度数据 */
    ret = aab22_set_tdm(cfg->tdm_mapping, cfg->tdm_delayd,
                        cfg->tdm_data_valid, cfg->axis_en);
    if (ret) {
        goto __err;
    }

    printf("init ok, mode=%d range=%d mapping=%d axis=0x%02x\n",
           __this->mode, __this->range, __this->mapping, cfg->axis_en);

    return AAB22_OK;

__err:
    aab22_vacc_deinit();
    return ret;
}

/* 去初始化: 关轴和 TDM -> 掉电 -> 释放 I2C 引脚 */
int aab22_vacc_deinit(void)
{
    if (!__this->inited) {
        return AAB22_OK;
    }

    /* 先关轴和 TDM, 再进入 power down */
    aab22_set_axis_en(AAB22_AXIS_XZ, 0);
    aab22_set_tdm_en(0);
    aab22_set_power(0);

    /* 释放 I2C 引脚(高阻), 外部上拉会把总线拉回空闲高电平 */
    gpio_set_mode(IO_PORT_SPILT(__this->scl_io), PORT_HIGHZ);
    gpio_set_mode(IO_PORT_SPILT(__this->sda_io), PORT_HIGHZ);
    __this->inited = 0;

    return AAB22_OK;
}

int aab22_vacc_dump_regs(void)
{
    static const u8 regs[] = {
        AAB22_REG_SYS,
        AAB22_REG_CFG,
        AAB22_REG_WHO_AM_I,
        AAB22_REG_STATUS,
        AAB22_REG_OUTX_ST1_H, AAB22_REG_OUTX_ST1_L,
        AAB22_REG_OUTX_ST2_H, AAB22_REG_OUTX_ST2_L,
        AAB22_REG_OUTZ_ST1_H, AAB22_REG_OUTZ_ST1_L,
        AAB22_REG_OUTZ_ST2_H, AAB22_REG_OUTZ_ST2_L,
    };
    u32 i;
    u8 val;
    int ret = AAB22_OK;

    for (i = 0; i < sizeof(regs); i++) {
        val = 0;
        if (aab22_reg_read(regs[i], &val) == AAB22_OK) {
            printf("[AAB22] REG 0x%02X = 0x%02X\n", regs[i], val);
        } else {
            ret = AAB22_ERR_IIC;
        }
    }

    return ret;
}

#endif  /* TCFG_AAB22_VACC_ENABLE */
