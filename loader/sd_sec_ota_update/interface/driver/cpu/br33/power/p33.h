#ifndef __P33_H__
#define __P33_H__


#include "typedef.h"

#include "p33_sfr.h"

#include "p33_app.h"


//
//
//					lvd
//
//
//
/****************************************************************/
typedef enum {
    LVD_RESET_MODE,		//复位模式
    LVD_EXCEPTION_MODE, //异常模式，进入异常中断
    LVD_WAKEUP_MODE,    //唤醒模式，进入唤醒中断，callback参数为回调函数
} LVD_MODE;

typedef enum {
    VLVD_SEL_166V = 0,
    VLVD_SEL_177V,
    VLVD_SEL_188V,
    VLVD_SEL_199V,
    VLVD_SEL_210V,
    VLVD_SEL_221V,
    VLVD_SEL_232V,
    VLVD_SEL_243V,
    VLVD_SEL_254V,
    VLVD_SEL_265V,
    VLVD_SEL_276V,
    VLVD_SEL_287V,
    VLVD_SEL_298V,
    VLVD_SEL_309V,
    VLVD_SEL_320V,
    VLVD_SEL_331V,
} LVD_VOL;

void lvd_config(LVD_VOL vol, u8 expin_en, LVD_MODE mode, void (*callback));
void reset_pin_open(void);
void reset_pin_close(void);
void gpio_longpress_pin0_reset_config(u32 pin, u32 level, u32 time, u32 release, enum gpio_mode pullup_down_mode, u32 latch_en);
void gpio_longpress_pin1_reset_config(u32 pin, u32 level, u32 time, u32 release);

void chip_reset();

void set_vddio_level(u8 level);

void set_dvdd_leve(u8 level);

void set_dcvdd_leve(u8 level);

void p33_soft_reset(void);

void latch_reset(void);


#define IOVDD28_VOL_MIN_VAL   1600 // mv，1.6v
#define IOVDD28_VOL_STEP_VAL  100 //
#define IOVDD28_VOL_MAX_VAL   3600 // mv，3.6v
enum IOVDD28_VOL {
    IOVDD28_VOL_1P6V,
    IOVDD28_VOL_1P7V,
    IOVDD28_VOL_1P8V,
    IOVDD28_VOL_1P9V,
    IOVDD28_VOL_2P0V,
    IOVDD28_VOL_2P1V,
    IOVDD28_VOL_2P2V,
    IOVDD28_VOL_2P3V,
    IOVDD28_VOL_2P4V,
    IOVDD28_VOL_2P5V,
    IOVDD28_VOL_2P6V,
    IOVDD28_VOL_2P7V,
    IOVDD28_VOL_2P8V,
    IOVDD28_VOL_2P9V,
    IOVDD28_VOL_3P0V,
    IOVDD28_VOL_3P1V,
    IOVDD28_VOL_3P2V,
    IOVDD28_VOL_3P3V,
    IOVDD28_VOL_3P4V,
    IOVDD28_VOL_3P5V,
    IOVDD28_VOL_3P6V,
};


#define VIO18_VOL_MIN		1550
#define VIO18_VOL_STEP		50
#define VIO18_VOL_MAX		2300 // mv，对应 IOVDD18_VOL_2P30V
enum IOVDD18_VOL {
    IOVDD18_VOL_1P55V,
    IOVDD18_VOL_1P60V,
    IOVDD18_VOL_1P65V,
    IOVDD18_VOL_1P70V,
    IOVDD18_VOL_1P75V,
    IOVDD18_VOL_1P80V,
    IOVDD18_VOL_1P85V,
    IOVDD18_VOL_1P90V,
    IOVDD18_VOL_1P95V,
    IOVDD18_VOL_2P00V,
    IOVDD18_VOL_2P05V,
    IOVDD18_VOL_2P10V,
    IOVDD18_VOL_2P15V,
    IOVDD18_VOL_2P20V,
    IOVDD18_VOL_2P25V,
    IOVDD18_VOL_2P30V,
};

void iovdd28_config(u32 enable, enum IOVDD28_VOL vol);
void iovdd28_short_iovdd(u32 en);
void iovdd18_vol_sel(enum IOVDD18_VOL vol);
enum IOVDD18_VOL get_iovdd18_vol_sel(void);
u32 get_iovdd18_mvol(void);

enum DCVDD_VOL {
    DCVDD_VOL_1025MV = 0,
    DCVDD_VOL_1050MV,
    DCVDD_VOL_1075MV,
    DCVDD_VOL_1100MV,
    DCVDD_VOL_1125MV,
    DCVDD_VOL_1150MV,
    DCVDD_VOL_1175MV,
    DCVDD_VOL_1200MV,
    DCVDD_VOL_1225MV,
    DCVDD_VOL_1250MV,
    DCVDD_VOL_1275MV,
    DCVDD_VOL_1300MV,
    DCVDD_VOL_1325MV,
    DCVDD_VOL_1350MV,
    DCVDD_VOL_1375MV,
    DCVDD_VOL_1400MV,
};

enum DVDD_VOL {
    DVDD_VOL_0780MV = 0,
    DVDD_VOL_0810MV,
    DVDD_VOL_0840MV,
    DVDD_VOL_0870MV,
    DVDD_VOL_0900MV,
    DVDD_VOL_0930MV,
    DVDD_VOL_0960MV,
    DVDD_VOL_0990MV,
    DVDD_VOL_1020MV,
    DVDD_VOL_1050MV,
    DVDD_VOL_1080MV,
    DVDD_VOL_1110MV,
    DVDD_VOL_1140MV,
    DVDD_VOL_1170MV,
    DVDD_VOL_1200MV,
    DVDD_VOL_1230MV,
    DVDD_VOL_1260MV,
    DVDD_VOL_1290MV,
    DVDD_VOL_1320MV,
    DVDD_VOL_1350MV,
};

#endif




