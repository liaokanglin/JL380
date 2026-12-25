/* BF20A6 DVP 驱动 —— 自 dv25 video_sdk(apps/common/camera/bf20a6, 源头 WL83)移植
 * 器件: ID 0x20 0xa6 (reg 0xfc/0xfd)，IIC 8bit 地址 0xdc/0xdd(7bit 0x6e)
 * 接口: DVP 并口 8bit，YUV422(UYVY) 直出，固定 640x480@30fps
 *
 * 寄存器表与官方行为对齐 dv25 验证版(166 条写入, 含 0x16=0x74), 差异仅在平台适配:
 * - IIC 访问从 dv25 的 dev_open("iic")/dev_ioctl 改为 br33 的 hw_iic 接口
 *   (i2c_master_*_nbytes_to_device_reg)，总线/引脚取板级 TCFG_CAMERA_DVP_SCL/SDA
 * - 摄像头 VCC 在 check 时上电并保持, power_ctl 与 dv25 一致为空实现
 * - 结构对齐 apps/common/device/sensor/nt99141(同为 DVP 8bit YUV 单文件驱动，
 *   无 AE/AWB/IQ 三件套，ISP 调参走平台默认值) */

#include "asm/iic_hw.h"
#include "isp_dev.h"
#include "iic_api.h"
#include "gpio.h"
#include "generic/jiffies.h"
#include "device/device.h"
#include "app_config.h"
#include "asm/power/p33/p33_api.h"
#include "device/sdmmc/sdmmc.h"
#include "bf20a6.h"

#if TCFG_VIDEO0_ENABLE && TCFG_CAMERA_DVP_ENABLE

#define CONFIG_INPUT_FPS    30

static hw_iic_dev iic_dev = HW_IIC_0;
static enum iic_state_enum iic_init_state = -1;
static u8 bf20a6_reset_io[2] = {-1, -1};
static u8 bf20a6_power_io[2] = {-1, -1};

/* 调试: sensor 内部测试图案/时钟相位覆盖, 0 或 0xFF = 按正常配置
 * TEST_MODE(0xb6): 0x30 水平渐变, 0x40 固定图案(颜色由 0xb7 定义)
 * MANR(0xb7): 固定图案的 R/G/B 值(8bit), 用于验证采集链路丢的是高位还是低位
 * VCLK: 0xFF 默认(0xe1 反相), 0 不反相, 1~3 = VCLK delay 档位 */
u8 g_bf20a6_dbg_test = 0;
u8 g_bf20a6_dbg_manr = 0x80;
u8 g_bf20a6_dbg_vclk = 0xFF;
u8 g_bf20a6_dbg_freeze_ae = 0;   /* 1=关闭 AEC/AGC/AWB, 用手动图案做确定性测试 */
u8 g_bf20a6_dbg_f0 = 0xFF;       /* 覆盖 0xf0(P_OE_SEL+INT_MAX), 0xFF=用表值 0x83 */
u8 g_bf20a6_dbg_dgain = 0xFF;    /* 覆盖 0x99(DIG_GAIN), 0xFF=不覆盖 */

static unsigned char rd_bf20a6_reg(unsigned char regID, unsigned char *regDat);
static unsigned char wr_bf20a6_reg(unsigned char regID, unsigned char regDat);

/* 调试: 从 app 侧读/写 sensor 寄存器(读 Y_AVER、运行时改增益等用) */
u8 bf20a6_dbg_rd_reg(u8 reg)
{
    u8 val = 0;

    rd_bf20a6_reg(reg, &val);
    return val;
}

void bf20a6_dbg_wr_reg(u8 reg, u8 val)
{
    wr_bf20a6_reg(reg, val);
}

#define BF20A6_WRCMD 0xdc
#define BF20A6_RDCMD 0xdd

#define BF20A6_GPIO_NONE 0xFF

/* br33 gpio 接口映射（底层为 gpio_hw_* + IO_PORT_SPILT） */
#define gpio_set_die(gpio, value)           gpio_hw_set_die(IO_PORT_SPILT(gpio), value)
#define gpio_direction_output(gpio, value)  gpio_hw_direction_output(IO_PORT_SPILT(gpio), value)
#define gpio_direction_input(gpio)          gpio_hw_direction_input(IO_PORT_SPILT(gpio))
#define gpio_set_pull_up(gpio, value)       gpio_hw_set_pull_up(IO_PORT_SPILT(gpio), value)
#define gpio_set_pull_down(gpio, value)     gpio_hw_set_pull_down(IO_PORT_SPILT(gpio), value)
#define gpio_set_direction(gpio, value)     gpio_hw_set_direction(IO_PORT_SPILT(gpio), value)

static s32 bf20a6_set_output_size(u8 isp_dev, u16 *width, u16 *height, u8 *freq);

static unsigned char wr_bf20a6_reg(unsigned char regID, unsigned char regDat)
{
    s32 ret;

    ret = i2c_master_write_nbytes_to_device_reg(iic_dev, BF20A6_WRCMD,
          &regID, 1, &regDat, 1);
    if (ret < 0) {
        return 0;
    }
    return 1;
}

static unsigned char rd_bf20a6_reg(unsigned char regID, unsigned char *regDat)
{
    s32 ret;

    ret = i2c_master_read_nbytes_from_device_reg(iic_dev, BF20A6_WRCMD,
          &regID, 1, regDat, 1);
    if (ret < 0) {
        return 0;
    }
    return 1;
}

static void bf20a6_config_sensor(u16 *width, u16 *height, u8 *format, u8 *frame_freq)
{
    puts("bf20a6_config_sensor \n");
    wr_bf20a6_reg(0xf2, 0x01);
    wr_bf20a6_reg(0x12, 0x20);
    wr_bf20a6_reg(0x16, 0x74);  /* dv25 验证版有这条, 移植时曾漏掉 */
    wr_bf20a6_reg(0x3a, 0x00);
    wr_bf20a6_reg(0xe1, 0x92);
    wr_bf20a6_reg(0xe3, 0x02);
    wr_bf20a6_reg(0xe0, 0x00);
    wr_bf20a6_reg(0x2a, 0x98);

    wr_bf20a6_reg(0x0e, 0x47);
    wr_bf20a6_reg(0x0f, 0x60);
    wr_bf20a6_reg(0x10, 0x57);
    wr_bf20a6_reg(0x11, 0x60);
    wr_bf20a6_reg(0x30, 0x61);
    wr_bf20a6_reg(0x62, 0xcd);
    wr_bf20a6_reg(0x63, 0x1a);
    wr_bf20a6_reg(0x64, 0x38);
    wr_bf20a6_reg(0x65, 0x52);
    wr_bf20a6_reg(0x66, 0x68);
    wr_bf20a6_reg(0x67, 0xc2);
    wr_bf20a6_reg(0x68, 0xa7);
    wr_bf20a6_reg(0x69, 0xab);
    wr_bf20a6_reg(0x6a, 0xad);
    wr_bf20a6_reg(0x6b, 0xa9);
    wr_bf20a6_reg(0x6c, 0xc4);
    wr_bf20a6_reg(0x6d, 0xc5);
    wr_bf20a6_reg(0x6e, 0x18);
    wr_bf20a6_reg(0xc0, 0x20);
    wr_bf20a6_reg(0xc1, 0x24);
    wr_bf20a6_reg(0xc2, 0x29);
    wr_bf20a6_reg(0xc3, 0x25);
    wr_bf20a6_reg(0xc4, 0x28);
    wr_bf20a6_reg(0xc5, 0x2a);
    wr_bf20a6_reg(0xc6, 0x41);
    wr_bf20a6_reg(0xca, 0x23);
    wr_bf20a6_reg(0xcd, 0x34);
    wr_bf20a6_reg(0xce, 0x32);
    wr_bf20a6_reg(0xcf, 0x35);
    wr_bf20a6_reg(0xd0, 0x6c);
    wr_bf20a6_reg(0xd1, 0x6e);
    wr_bf20a6_reg(0xd2, 0xcb);

    /* wr_bf20a6_reg(0xe2, 0x09); */
    wr_bf20a6_reg(0xe4, 0x73);
    wr_bf20a6_reg(0xe5, 0x22);
    wr_bf20a6_reg(0xe6, 0x24);
    wr_bf20a6_reg(0xe7, 0x64);
    /* wr_bf20a6_reg(0xe8, 0xa6); */
    wr_bf20a6_reg(0xe8, 0xa2);  /* DVP:a2; SPI:f2; VDDIO=1.8V时E8[2]=1, 2.8V时 0 */
    wr_bf20a6_reg(0x4a, 0x00);
    wr_bf20a6_reg(0x00, 0x03);
    wr_bf20a6_reg(0x1f, 0x02);
    wr_bf20a6_reg(0x22, 0x02);
    wr_bf20a6_reg(0x0c, 0x31);

    wr_bf20a6_reg(0x00, 0x00);
    wr_bf20a6_reg(0x60, 0x81);
    wr_bf20a6_reg(0x61, 0x81);

    wr_bf20a6_reg(0xa0, 0x08);
    wr_bf20a6_reg(0x01, 0x1a);
    wr_bf20a6_reg(0x01, 0x1a);
    wr_bf20a6_reg(0x01, 0x1a);
    wr_bf20a6_reg(0x02, 0x15);
    wr_bf20a6_reg(0x02, 0x15);
    wr_bf20a6_reg(0x02, 0x15);
    wr_bf20a6_reg(0x13, 0x08);
    wr_bf20a6_reg(0x8a, 0x96);
    wr_bf20a6_reg(0x8b, 0x06);
    wr_bf20a6_reg(0x87, 0x18);

    wr_bf20a6_reg(0x34, 0x48);  /* lens */
    wr_bf20a6_reg(0x35, 0x40);
    wr_bf20a6_reg(0x36, 0x40);

    wr_bf20a6_reg(0x71, 0x44);
    wr_bf20a6_reg(0x72, 0x48);
    wr_bf20a6_reg(0x74, 0xa2);
    wr_bf20a6_reg(0x75, 0xa9);
    wr_bf20a6_reg(0x78, 0x12);
    wr_bf20a6_reg(0x79, 0xa0);
    wr_bf20a6_reg(0x7a, 0x94);
    wr_bf20a6_reg(0x7c, 0x97);
    wr_bf20a6_reg(0x40, 0x30);
    wr_bf20a6_reg(0x41, 0x30);
    wr_bf20a6_reg(0x42, 0x28);
    wr_bf20a6_reg(0x43, 0x1f);
    wr_bf20a6_reg(0x44, 0x1c);
    wr_bf20a6_reg(0x45, 0x16);
    wr_bf20a6_reg(0x46, 0x13);
    wr_bf20a6_reg(0x47, 0x10);
    wr_bf20a6_reg(0x48, 0x0D);
    wr_bf20a6_reg(0x49, 0x0C);
    wr_bf20a6_reg(0x4B, 0x0A);
    wr_bf20a6_reg(0x4C, 0x0B);
    wr_bf20a6_reg(0x4E, 0x09);
    wr_bf20a6_reg(0x4F, 0x08);
    wr_bf20a6_reg(0x50, 0x08);

    wr_bf20a6_reg(0x5f, 0x29);
    wr_bf20a6_reg(0x23, 0x33);
    wr_bf20a6_reg(0xa1, 0x10);  /* AWB */
    wr_bf20a6_reg(0xa2, 0x0d);
    wr_bf20a6_reg(0xa3, 0x30);
    wr_bf20a6_reg(0xa4, 0x06);
    wr_bf20a6_reg(0xa5, 0x22);
    wr_bf20a6_reg(0xa6, 0x56);
    wr_bf20a6_reg(0xa7, 0x18);
    wr_bf20a6_reg(0xa8, 0x1a);
    wr_bf20a6_reg(0xa9, 0x12);
    wr_bf20a6_reg(0xaa, 0x12);
    wr_bf20a6_reg(0xab, 0x16);
    wr_bf20a6_reg(0xac, 0xb1);
    wr_bf20a6_reg(0xba, 0x12);
    wr_bf20a6_reg(0xbb, 0x12);
    wr_bf20a6_reg(0xad, 0x12);
    wr_bf20a6_reg(0xae, 0x56);
    wr_bf20a6_reg(0xaf, 0x0a);
    wr_bf20a6_reg(0x3b, 0x30);
    wr_bf20a6_reg(0x3c, 0x12);
    wr_bf20a6_reg(0x3d, 0x22);
    wr_bf20a6_reg(0x3e, 0x3f);
    wr_bf20a6_reg(0x3f, 0x28);
    wr_bf20a6_reg(0xb8, 0xc3);
    wr_bf20a6_reg(0xb9, 0xA3);
    wr_bf20a6_reg(0x39, 0x47);  /* pure color threshold */
    wr_bf20a6_reg(0x26, 0x13);
    wr_bf20a6_reg(0x27, 0x16);
    wr_bf20a6_reg(0x28, 0x14);
    wr_bf20a6_reg(0x29, 0x18);
    wr_bf20a6_reg(0xee, 0x0d);

    wr_bf20a6_reg(0x13, 0x05);
    wr_bf20a6_reg(0x24, 0x3C);
    wr_bf20a6_reg(0x81, 0x20);
    wr_bf20a6_reg(0x82, 0x40);
    wr_bf20a6_reg(0x83, 0x30);
    wr_bf20a6_reg(0x84, 0x58);
    wr_bf20a6_reg(0x85, 0x30);
    wr_bf20a6_reg(0x92, 0x08);
    wr_bf20a6_reg(0x86, 0xA0);
    wr_bf20a6_reg(0x8a, 0x96);
    wr_bf20a6_reg(0x91, 0xff);
    wr_bf20a6_reg(0x94, 0x62);
    wr_bf20a6_reg(0x9a, 0x18);  /* outdoor threshold */
    wr_bf20a6_reg(0xf0, 0x83);
    wr_bf20a6_reg(0x51, 0x17);  /* color normal */
    wr_bf20a6_reg(0x52, 0x03);
    wr_bf20a6_reg(0x53, 0x5F);
    wr_bf20a6_reg(0x54, 0x47);
    wr_bf20a6_reg(0x55, 0x66);
    wr_bf20a6_reg(0x56, 0x0F);
    wr_bf20a6_reg(0x7e, 0x14);
    wr_bf20a6_reg(0x57, 0x36);  /* A光color */
    wr_bf20a6_reg(0x58, 0x2A);
    wr_bf20a6_reg(0x59, 0xAA);
    wr_bf20a6_reg(0x5a, 0xA8);
    wr_bf20a6_reg(0x5b, 0x43);
    wr_bf20a6_reg(0x5c, 0x10);
    wr_bf20a6_reg(0x5d, 0x00);
    wr_bf20a6_reg(0x7d, 0x36);
    wr_bf20a6_reg(0x5e, 0x10);

    wr_bf20a6_reg(0xd6, 0x88);  /* contrast */
    wr_bf20a6_reg(0xd5, 0x20);  /* 低光加亮度 */
    wr_bf20a6_reg(0xb0, 0x84);  /* 灰色区域降饱和度 */
    wr_bf20a6_reg(0xb5, 0x08);  /* 低光降饱和度阈值 */
    wr_bf20a6_reg(0xb1, 0xc8);  /* saturation */
    wr_bf20a6_reg(0xb2, 0xc0);
    wr_bf20a6_reg(0xb3, 0xd0);
    wr_bf20a6_reg(0xb4, 0xB0);

    wr_bf20a6_reg(0x32, 0x00);

    wr_bf20a6_reg(0xa0, 0x09);

    wr_bf20a6_reg(0x00, 0x03);

    wr_bf20a6_reg(0x0b, 0x02);

    /* 调试覆盖: 必须在主配置表之后写, 否则会被表内默认值覆盖 */
    if (g_bf20a6_dbg_test) {
        if (g_bf20a6_dbg_test >= 0x40 && g_bf20a6_dbg_test <= 0x5f) {
            wr_bf20a6_reg(0xb7, g_bf20a6_dbg_manr);  /* 固定图案颜色 */
        }
        wr_bf20a6_reg(0xb6, g_bf20a6_dbg_test);  /* TEST_MODE */
    }
    if (g_bf20a6_dbg_freeze_ae) {
        wr_bf20a6_reg(0x13, 0x00);   /* COM8: AEC/AGC 关, 冻结曝光/增益 */
        wr_bf20a6_reg(0xa0, 0x08);   /* AWB_CTR_SET: AWB 关 */
    }
    if (g_bf20a6_dbg_f0 != 0xFF) {
        wr_bf20a6_reg(0xf0, g_bf20a6_dbg_f0);  /* P_OE_SEL + INT_MAX */
    }
    if (g_bf20a6_dbg_dgain != 0xFF) {
        wr_bf20a6_reg(0x99, g_bf20a6_dbg_dgain);  /* DIG_GAIN_I2C 手动数字增益 */
    }
    if (g_bf20a6_dbg_vclk != 0xFF) {
        if (g_bf20a6_dbg_vclk == 0) {
            wr_bf20a6_reg(0xe1, 0x82);            /* VCLK 不反相 */
            wr_bf20a6_reg(0xe2, 0x01);            /* VCLK delay 0 */
        } else {
            wr_bf20a6_reg(0xe1, 0x92);
            wr_bf20a6_reg(0xe2, (u8)(0x01 | ((g_bf20a6_dbg_vclk & 0x3) << 3)));
        }
    }

    /* 调试: 配置后回读 0x00~0xFF, 与上表写入值核对, 验证 IIC 写入是否真正生效。
     * 只 dump 一次, 避免每次重开 sensor 都刷屏 */
    {
        static u8 reg_dump_done;

        if (!reg_dump_done) {
            u16 r;

            reg_dump_done = 1;
            printf("BF20A6 reg dump:\n");
            for (r = 0; r <= 0xf0; r += 16) {
                u16 k;

                printf("  %02x:", r);
                for (k = 0; k < 16; k++) {
                    u8 val = 0xff;

                    rd_bf20a6_reg((u8)(r + k), &val);
                    printf(" %02x", val);
                }
                printf("\n");
            }
        }
    }
}

static s32 bf20a6_set_output_size(u8 isp_dev, u16 *width, u16 *height, u8 *freq)
{
    /* BF20A6 固定输出 640x480，无缩放/分档寄存器，此处不处理 */
    (void)isp_dev;
    (void)width;
    (void)height;
    (void)freq;
    return 0;
}

/* 摄像头 VCC 电源控制, 与 nt99141 同源:
 *   IO_PORT_LDO28  -> LDO28 供电(AC5617A 原理图: AVDD2.8V 由 LDO28 供, 2.8V)
 *   SD_PWR_SDPG    -> SDPG 供电
 *   普通 GPIO      -> GPIO 强驱供电(高/低电平使能见 TCFG_CAMERA_DVP_POWER_IO_CTRL) */
static void bf20a6_vcc_power_set(u8 on_off)
{
#if (TCFG_CAMERA_DVP_VCC == IO_PORT_LDO28)
    iovdd28_config(on_off, IOVDD28_VOL_2P8V);
#elif (TCFG_CAMERA_DVP_VCC == SD_PWR_SDPG)
    if (on_off) {
        sdpg_config(SDPG_IO_OUTPUT_H_HD_HD0_SDPG_USER);
    } else {
        sdpg_config(SDPG_IO_HI_Z);
    }
#elif (TCFG_CAMERA_DVP_VCC != NO_CONFIG_PORT)
    if (on_off) {
        gpio_set_drive_strength(IO_PORT_SPILT(TCFG_CAMERA_DVP_VCC), PORT_DRIVE_STRENGT_8p0mA);
        gpio_set_mode(IO_PORT_SPILT(TCFG_CAMERA_DVP_VCC), TCFG_CAMERA_DVP_POWER_IO_CTRL);
        udelay(200);
        gpio_set_drive_strength(IO_PORT_SPILT(TCFG_CAMERA_DVP_VCC), PORT_DRIVE_STRENGT_64p0mA);
    } else {
        gpio_set_mode(IO_PORT_SPILT(TCFG_CAMERA_DVP_VCC), !TCFG_CAMERA_DVP_POWER_IO_CTRL);
    }
#endif
}

static s32 bf20a6_power_ctl(u8 isp_dev, u8 is_work)
{
    /* dv25 验证版为空实现: 摄像头 VCC 保持常开, 避免 close 断电后重开出现
     * IIC 不应答/寄存器写不进的问题。VCC 在 bf20a6_check 里上电并保持。 */
    (void)isp_dev;
    (void)is_work;
    return 0;
}

static s32 bf20a6_id_check(void)
{
    u8 pid = 0x00;
    u8 ver = 0x00;
    u8 i;

    for (i = 0; i < 10; i++) {
        rd_bf20a6_reg(0xfc, &pid);
        rd_bf20a6_reg(0xfd, &ver);

        printf("bf20a6 sensor id : 0x%x %x\n", pid, ver);
        if (pid == 0x20 && ver == 0xa6) {
            return 0;
        }
    }

    return -1;
}

static void bf20a6_power_io_ctl(u32 _power_gpio, u32 on_off)
{
    gpio_direction_output(_power_gpio, on_off);
}

static void bf20a6_reset(u8 isp_dev)
{
    u8 res_io;
    u8 powd_io;

    puts("BF20A6 reset\n");

    res_io = bf20a6_reset_io[isp_dev];
    powd_io = bf20a6_power_io[isp_dev];

    printf("reset io: %x, power io: %x\n", res_io, powd_io);

    /* 板级 pwdn_gpio 配 -1(接 GND，软件不控制)时跳过该脚 */
    if (powd_io != BF20A6_GPIO_NONE) {
        bf20a6_power_io_ctl((u32)powd_io, 0);
    }
    if (res_io != BF20A6_GPIO_NONE) {
        /* 模组第 23 脚名为 RESET，但 BF20A6 裸片没有 RESET 引脚，实际是 XPD：
         * XPD=1 进入 power-down(内部时钟停止，IIC 不应答)，XPD=0 正常工作。
         * 因此先拉高做复位，再拉低释放，最后必须停在低电平。 */
        printf("BF20A6 reset: XPD high\n");
        gpio_direction_output(res_io, 1);
        os_time_dly(8);     /* 80ms: 进入 power-down */
        printf("BF20A6 reset: XPD low\n");
        gpio_direction_output(res_io, 0);
        os_time_dly(8);     /* 80ms: > Min35ms 上电稳定 */
        printf("BF20A6 reset: done\n");
    }
}

static s32 bf20a6_check(u8 isp_dev, u32 _reset_gpio, u32 _power_gpio, char *iic_name)
{
    (void)iic_name;

    if (isp_dev > 1) {
        return -1;
    }

    /* 每次 check 都重新上电: close 时 power_ctrl(0) 会关 VCC, 重开时必须再打开,
     * 否则会出现 IIC ID 能读但配置寄存器写不进(no ack)的情况 */
    bf20a6_vcc_power_set(1);

    if (iic_init_state == -1) {
        struct iic_master_config iic_config = {
            .role = IIC_MASTER,
            .scl_io = TCFG_CAMERA_DVP_SCL,
            .sda_io = TCFG_CAMERA_DVP_SDA,
            .io_mode = PORT_INPUT_PULLUP_10K,
            .hdrive = PORT_DRIVE_STRENGT_2p4mA,
            .master_frequency = TCFG_HW_I2C0_CLK,
            .io_filter = 1,
        };

        iic_init_state = iic_init(iic_dev, &iic_config);
        printf("bf20a6 iic init state: %d\n", iic_init_state);
    }

    /* 双摄切换时同一个 isp_dev 会换到另一颗摄, 复位/电源脚必须每次按当前 platform_data
     * 更新; 只在首次 iic_init 分支里赋值会一直沿用第一颗摄的脚, 切到前摄就复位不到它 */
    bf20a6_reset_io[isp_dev] = (u8)_reset_gpio;
    bf20a6_power_io[isp_dev] = (u8)_power_gpio;

    if (iic_init_state != IIC_OK) {
        printf("BF20A6 iic open err!!!\n\n");
        return -1;
    }

    bf20a6_reset(isp_dev);

    if (0 != bf20a6_id_check()) {
        printf("-------not BF20A6------\n\n");
        iic_deinit(iic_dev);
        iic_init_state = -1;
        return -1;
    }

    printf("-------hello BF20A6------\n\n");
    return 0;
}

static s32 bf20a6_init(u8 isp_dev, u16 *width, u16 *height, u8 *format, u8 *frame_freq)
{
    puts("\n\n bf20a6_init \n\n");

    bf20a6_config_sensor(width, height, format, frame_freq);

    return 0;
}

void set_rev_sensor_bf20a6(u16 rev_flag)
{
    if (iic_init_state != IIC_OK) {
        printf("no iic \n");
        return;
    }
    if (!rev_flag) {
        wr_bf20a6_reg(0x1e, 0x30);
    } else {
        wr_bf20a6_reg(0x1e, 0x00);
    }
}

u16 bf20a6_dvp_rd_reg(u8 isp_dev, u16 addr)
{
    u8 val = 0;

    rd_bf20a6_reg((u8)addr, &val);
    return val;
}

void bf20a6_dvp_wr_reg(u8 isp_dev, u16 addr, u16 val)
{
    /* BF20A6 是 8bit 寄存器地址/数据，传入 u16 时做截断处理 */
    wr_bf20a6_reg((u8)addr, (u8)val);
}

// *INDENT-OFF*
REGISTER_CAMERA(BF20A6) = {
    .logo               =   "BF20A6D",
    .isp_dev            =   ISP_DEV_NONE,
    .in_format          =   SEN_IN_FORMAT_UYVY,
    .out_format         =   ISP_OUT_FORMAT_YUV,
    .mbus_type          =   SEN_MBUS_PARALLEL,
    .mbus_config        =   SEN_MBUS_DATA_WIDTH_8B  | SEN_MBUS_HSYNC_ACTIVE_HIGH | \
                            SEN_MBUS_PCLK_SAMPLE_FALLING | SEN_MBUS_VSYNC_ACTIVE_HIGH,

    .fps                =   CONFIG_INPUT_FPS,
    .sen_size           =   {BF20A6_DVP_INPUT_W, BF20A6_DVP_INPUT_H},
    .isp_size           =   {BF20A6_DVP_INPUT_W, BF20A6_DVP_INPUT_H},

    .cap_fps            =   CONFIG_INPUT_FPS,
    .sen_cap_size       =   {BF20A6_DVP_INPUT_W, BF20A6_DVP_INPUT_H},
    .isp_cap_size       =   {BF20A6_DVP_INPUT_W, BF20A6_DVP_INPUT_H},

    .ops                =   {
        .avin_fps           =   NULL,
        .avin_valid_signal  =   NULL,
        .avin_mode_det      =   NULL,
        .sensor_check       =   bf20a6_check,
        .init               =   bf20a6_init,
        .set_size_fps       =   bf20a6_set_output_size,
        .power_ctrl         =   bf20a6_power_ctl,

        /* 无 AE/AWB/IQ 三件套：留 NULL 走 ISP 平台默认值（同 NT99141） */
        .get_ae_params      =   NULL,
        .get_awb_params     =   NULL,
        .get_iq_params      =   NULL,

        .sleep              =   NULL,
        .wakeup             =   NULL,
        .write_reg          =   bf20a6_dvp_wr_reg,
        .read_reg           =   bf20a6_dvp_rd_reg,
    }
};
/* *INDENT-ON* */

#endif /* TCFG_VIDEO0_ENABLE && TCFG_CAMERA_DVP_ENABLE */
