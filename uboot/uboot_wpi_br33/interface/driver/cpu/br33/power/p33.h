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


#define IOVDD28_VOL_MIN_VAL  16 // 1.6v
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
void iovdd18_vol_sel(enum IOVDD18_VOL vol);

#endif




