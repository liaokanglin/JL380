#include "btstack/avctp_user.h"
#include "app_msg.h"
#include "node_uuid.h"
#include "le_common.h"
#include "poweroff.h"
#include "iic_api.h"

/* AU1311 definitions */
#define AU1311_DEVICE_ADDR                      0x30
#define AU1311_REG_ID                           0x00
#define AU1311_REG_SRST                         0x01
#define AU1311_REG_ODR_SEL                      0x02
#define AU1311_REG_POWER_MODE                   0x03
#define AU1311_REG_TDM                          0x05
#define AU1311_REG_CMAX                         0x06
#define AU1311_REG_CHOPPER                      0x6F
#define AU1311_REG_TDM_ODR                      0x73
#define AU1311_REG_FS_SEL                       0x74
#define PWR_MODE_STDBY                          0x00u
#define PWR_MODE_NORMA                          0x01u
#define PWR_MODE_MASK                           0x03u

static u8 reg_buf;
static u8 write_buf[2];
static u8 read_buf[2];
/* mapping to mcu i2c read/write interface */
extern void hal_i2c_write_byte(uint8_t addr, uint8_t reg, uint8_t data);
extern void hal_i2c_read_byte(uint8_t addr, uint8_t reg, uint8_t *pdata);
extern void mdelay(u32 ms);


#define IIC_SCL_IO IO_PORTA_05
#define IIC_SDA_IO IO_PORTA_06

struct iic_master_config iic_config_test = {
    .role = IIC_MASTER,
    .scl_io = IIC_SCL_IO,
    .sda_io = IIC_SDA_IO,
    .io_mode = PORT_INPUT_PULLUP_10K,//上拉或浮空
    .hdrive = PORT_DRIVE_STRENGT_2p4mA,   //enum GPIO_HDRIVE 0:2.4MA, 1:8MA, 2:26.4MA, 3:40MA
    .master_frequency = 100000, //软件iic频率不准(hz)
    .io_filter = 1,  //软件无效
};

static void au1311_iic_init()
{
    enum iic_state_enum iic_init_state = iic_init(0, &iic_config_test);
    if (iic_init_state == IIC_OK) {
        y_printf("iic master init ok");
    } else {
        y_printf("iic master init fail");
        return;
    }

}

void au1311_i2c_write_byte(uint8_t reg, uint8_t data)
{
    reg_buf = reg;
    write_buf[0] = data;
    i2c_master_write_nbytes_to_device_reg(0, AU1311_DEVICE_ADDR << 1, &reg_buf, 1, write_buf, 1) ;
}
// hal_i2c_write_byte(AU1311_DEVICE_ADDR, reg, data)
void au1311_i2c_read_byte(uint8_t reg, uint8_t *pdata)
{
    reg_buf = reg;
    i2c_master_read_nbytes_from_device_reg(0, AU1311_DEVICE_ADDR << 1, &reg_buf, 1, pdata, 1);
}
#define AU1311_DEBUG    1
/* AU1311 init, call before retrieving audio stream data */
void au1311_init(void)
{
    /* init mcu i2c */
    au1311_iic_init();
    /* reset AU1311 */
    // while(1)
    {
        au1311_i2c_write_byte(AU1311_REG_SRST, 0x01);
        /* AU1311 setup time 10ms */
        mdelay(10);
    }
    /* set CMAX to 0x7F (BCLK/WCLK=0x7F+1) */
    au1311_i2c_write_byte(AU1311_REG_CMAX, 0x7F);
    /* open chopper to reduce noise */
    au1311_i2c_write_byte(AU1311_REG_CHOPPER, 0x80);
    /* full-scale */
    au1311_i2c_write_byte(AU1311_REG_FS_SEL, 0x04);  //full-scale 0x04(+/-4g)
    /* set TDM delay_en */
    au1311_i2c_write_byte(AU1311_REG_TDM, 0x80);
    // au1311_i2c_write_byte(AU1311_REG_TDM, 0x90); //lock data for clock sync test, X=0xA5A5/Y=0x5A5A/Z=0xA5A5
    /* select ODR clock */
    au1311_i2c_write_byte(AU1311_REG_ODR_SEL, 0x04); // ODR=16K/BCLK=2.048M
    /* set TDM ODR */
    au1311_i2c_write_byte(AU1311_REG_TDM_ODR, 0x01); // TDM ODR=16K

#ifdef AU1311_DEBUG
    uint8_t data;
    /* read device ID, always 0x78 */
    au1311_i2c_read_byte(AU1311_REG_ID, &data);
    printf("AU1311 device ID: reg0x%X=0x%X", AU1311_REG_ID, data);
    /* read back and check config */
    au1311_i2c_read_byte(AU1311_REG_CMAX, &data);
    printf("AU1311 CMAX: reg0x%X=0x%X", AU1311_REG_CMAX, data);
    au1311_i2c_read_byte(AU1311_REG_CHOPPER, &data);
    printf("AU1311 chopper: reg0x%X=0x%X", AU1311_REG_CHOPPER, data);
    au1311_i2c_read_byte(AU1311_REG_FS_SEL, &data);
    printf("AU1311 full-scale: reg0x%X=0x%X", AU1311_REG_FS_SEL, data);
    au1311_i2c_read_byte(AU1311_REG_TDM, &data);
    printf("AU1311 TDM: reg0x%X=0x%X", AU1311_REG_TDM, data);
    au1311_i2c_read_byte(AU1311_REG_ODR_SEL, &data);
    printf("AU1311 Clock freq: reg0x%X=0x%X", AU1311_REG_ODR_SEL, data);
    au1311_i2c_read_byte(AU1311_REG_TDM_ODR, &data);
    printf("AU1311 TDM ODR: reg0x%X=0x%X", AU1311_REG_TDM_ODR, data);
#endif

    /* set normal mode to start measurement */
    au1311_i2c_write_byte(AU1311_REG_POWER_MODE, 0x01);
#ifdef AU1311_DEBUG
    au1311_i2c_read_byte(AU1311_REG_POWER_MODE, &data);
    printf("AU1311 power mode: reg0x%X=0x%X", AU1311_REG_POWER_MODE, data);
#endif
}

/* AU1311 deinit, call after retrieving audio stream data */
void au1311_deinit(void)
{
    /* standby mode, stop measurement */
    uint8_t data;
    au1311_i2c_read_byte(AU1311_REG_POWER_MODE, &data);
    data &= ~PWR_MODE_MASK;
    data |= PWR_MODE_STDBY;
    au1311_i2c_write_byte(AU1311_REG_POWER_MODE, data);

    /* Currently some AU1311 samples fail to standby, need a reset into standby!!! */
    /* Delay 5ms before reset, otherwise reset may not take effect. */
    mdelay(5);
    au1311_i2c_write_byte(AU1311_REG_SRST, 0x01);

    enum iic_state_enum iic_init_state = iic_deinit(0);
    if (iic_init_state == IIC_OK) {
        printf("iic master uninit ok");
    } else {
        printf("iic master uninit fail");
    }
}

