#ifndef __AAB22_VACC_H__
#define __AAB22_VACC_H__

#include "generic/typedef.h"

#ifndef TCFG_AAB22_VACC_ENABLE
#if defined(EXPORT_PLATFORM_AUDIO_AAB22_VACC_ENABLE)
#define TCFG_AAB22_VACC_ENABLE  EXPORT_PLATFORM_AUDIO_AAB22_VACC_ENABLE
#else
#define TCFG_AAB22_VACC_ENABLE  0
#endif
#endif

#define AAB22_OK                0
#define AAB22_ERR_PARAM         (-1)
#define AAB22_ERR_IIC           (-2)
#define AAB22_ERR_ID            (-3)
#define AAB22_ERR_SELFTEST      (-4)
#define AAB22_ERR_STATE         (-5)

/* ------------------------------------------------------------------ */
/* I2C 从机地址                                                        */
/* ------------------------------------------------------------------ */
#define AAB22_SA0_GND           0
#define AAB22_SA0_VDD           1

/* 7bit 地址: SA0=0 -> 0x18, SA0=1 -> 0x19 */
#define AAB22_I2C_ADDR_7BIT(sa0)    (0x18 | ((sa0) & 0x01))
/* 8bit 地址(寄存器读写用): SA0=0 -> 写 0x30/读 0x31, SA0=1 -> 写 0x32/读 0x33 */
#define AAB22_I2C_ADDR_8BIT(sa0)    (AAB22_I2C_ADDR_7BIT(sa0) << 1)

#define AAB22_REG_SELF_TEST     0x40
#define AAB22_REG_SYS           0x41
#define AAB22_REG_CFG           0x42
#define AAB22_REG_WHO_AM_I      0x45
#define AAB22_REG_STATUS        0x46
#define AAB22_REG_OUTX_ST1_H    0x47
#define AAB22_REG_OUTX_ST1_L    0x48
#define AAB22_REG_OUTX_ST2_H    0x49
#define AAB22_REG_OUTX_ST2_L    0x4A
#define AAB22_REG_OUTZ_ST1_H    0x4B
#define AAB22_REG_OUTZ_ST1_L    0x4C
#define AAB22_REG_OUTZ_ST2_H    0x4D
#define AAB22_REG_OUTZ_ST2_L    0x4E

#define AAB22_WHO_AM_I_VALUE    0x20
#define AAB22_SELF_TEST_CMD     0x27

#define AAB22_SYS_PD            BIT(1)  /* 1: power down, 仅 I2C 工作; 0: 正常工作 */
#define AAB22_SYS_LPM           BIT(0)  /* 1: low power mode; 0: low noise mode(默认) */

#define AAB22_CFG_ST_OK_EN      BIT(7)  /* 1: 自检结果输出到 0x46 */
#define AAB22_CFG_RANGE_6G      BIT(6)  /* 1: ±6g; 0: ±4g(默认) */
#define AAB22_CFG_TDM_PD        BIT(5)  /* 1: 关闭 TDM; 0: 开启 TDM(默认) */
#define AAB22_CFG_DELAYD        BIT(4)  /* 1: TDM 延迟使能; 0: 关闭(默认) */
#define AAB22_CFG_DATA_VALID    BIT(3)  /* 0: BCLK 上升沿采集(默认); 1: 下降沿采集 */
#define AAB22_CFG_MAPPING       BIT(2)  /* 0: SLOT0/SLOT2(默认); 1: SLOT4/SLOT6 */
#define AAB22_CFG_AXISX_EN      BIT(1)  /* X 轴通路及 TDM 输出使能, 默认开启 */
#define AAB22_CFG_AXISZ_EN      BIT(0)  /* Z 轴通路及 TDM 输出使能, 默认开启 */

#define AAB22_STATUS_AMP_OK_X   BIT(7)  /* 0: X 轴幅度饱和; 1: 正常 */
#define AAB22_STATUS_ST_OK_X    BIT(6)  /* 0: X 轴自检异常; 1: 自检正常 */
#define AAB22_STATUS_AMP_OK_Z   BIT(5)  /* 0: Z 轴幅度饱和; 1: 正常 */
#define AAB22_STATUS_ST_OK_Z    BIT(4)  /* 0: Z 轴自检异常; 1: 自检正常 */

#define AAB22_LSB_PER_G_4G      7620
#define AAB22_LSB_PER_G_6G      5080

enum aab22_mode {
    AAB22_MODE_LOW_NOISE = 0,
    AAB22_MODE_LOW_POWER = 1,
};

enum aab22_range {
    AAB22_RANGE_4G = 0,
    AAB22_RANGE_6G = 1,
};

enum aab22_tdm_mapping {
    AAB22_TDM_MAP_SLOT0_SLOT2 = 0,
    AAB22_TDM_MAP_SLOT4_SLOT6 = 1,
};

enum aab22_tdm_edge {
    AAB22_TDM_RISING_EDGE  = 0,
    AAB22_TDM_FALLING_EDGE = 1,
};

enum aab22_axis {
    AAB22_AXIS_X  = BIT(0),
    AAB22_AXIS_Z  = BIT(1),
    AAB22_AXIS_XZ = AAB22_AXIS_X | AAB22_AXIS_Z,
};

struct iic_master_config;

struct aab22_vacc_config {
    u8  iic_hdl;
    const struct iic_master_config *iic_config;
    u8  sa0;
    u8  mode;
    u8  range;
    u8  tdm_mapping;
    u8  tdm_delayd;
    u8  tdm_data_valid;
    u8  axis_en;
    u8  st_ok_en;
    u8  self_test_en;
};

struct aab22_self_test_value {
    u16 outx_st1;
    u16 outx_st2;
    u16 outz_st1;
    u16 outz_st2;
};

struct aab22_self_test_result {
    u8  status;
    u8  st_ok_x;
    u8  st_ok_z;
    u8  amp_ok_x;
    u8  amp_ok_z;
    struct aab22_self_test_value value;
};

struct aab22_sample {
    s16 x;
    s16 z;
};

int aab22_vacc_default_config(struct aab22_vacc_config *cfg);

int aab22_vacc_init(const struct aab22_vacc_config *cfg);
int aab22_vacc_deinit(void);
int aab22_vacc_check_id(void);
int aab22_vacc_dump_regs(void);

int aab22_reg_write(u8 reg, u8 val);
int aab22_reg_read(u8 reg, u8 *val);
int aab22_reg_reads(u8 reg, u8 *buf, u8 len);
int aab22_reg_update(u8 reg, u8 mask, u8 val);

int aab22_set_power(u8 on);
int aab22_set_mode(u8 mode);
int aab22_set_range(u8 range);
int aab22_set_st_ok_en(u8 en);
int aab22_set_axis_en(u8 axis, u8 on);

int aab22_set_tdm_en(u8 on);
int aab22_set_tdm_mapping(u8 mapping);
int aab22_set_tdm_delayd(u8 on);
int aab22_set_tdm_data_valid(u8 edge);
int aab22_set_tdm(u8 mapping, u8 delayd, u8 data_valid, u8 axis_en);

int aab22_read_status(u8 *status);
int aab22_read_selftest(struct aab22_self_test_value *val);
int aab22_self_test(struct aab22_self_test_result *res);

int aab22_parse_tdm(const u16 *slots, u8 slot_num, u8 mapping, struct aab22_sample *sample);
s32 aab22_raw_to_mg(s16 raw, u8 range);

#endif  /* __AAB22_VACC_H__ */
