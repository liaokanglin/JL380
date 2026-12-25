#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".tp_i2c.data.bss")
#pragma data_seg(".tp_i2c.data")
#pragma const_seg(".tp_i2c.text.const")
#pragma code_seg(".tp_i2c.text")
#endif

#include "app_config.h"
#include "system/includes.h"
#include "gpio.h"
#include "iic_api.h"
#include "tp_i2c.h"

#if TCFG_TP_COMMON_EN && TCFG_TOUCH_PANEL_ENABLE

static u8 s_bus_inited;
static u8 s_mutex_inited;
static OS_MUTEX s_bus_mutex;

static void tp_i2c_lock(void)
{
    if (!s_mutex_inited) {
        os_mutex_create(&s_bus_mutex);
        s_mutex_inited = 1;
    }
    os_mutex_pend(&s_bus_mutex, 0);
}

static void tp_i2c_unlock(void)
{
    os_mutex_post(&s_bus_mutex);
}

static int tp_i2c_backend_read(u8 idx, u8 dev7, const u8 *reg, u8 reg_len, u8 *buf, u16 len)
{
#if defined(TCFG_TP_PIN_IIC_CH) && (TCFG_TP_PIN_IIC_CH >= TCFG_IIC_OFFSET_SOFT)
    return soft_i2c_master_read_nbytes_from_device_reg(idx, (u8)(dev7 << 1),
            (unsigned char *)reg, reg_len, buf, len);
#else
    return system_iic_read_nbytes(idx, dev7, (unsigned char *)reg, reg_len, buf, len);
#endif
}

static int tp_i2c_backend_write(u8 idx, u8 dev7, const u8 *reg, u8 reg_len, const u8 *buf, u16 len)
{
#if defined(TCFG_TP_PIN_IIC_CH) && (TCFG_TP_PIN_IIC_CH >= TCFG_IIC_OFFSET_SOFT)
    return soft_i2c_master_write_nbytes_to_device_reg(idx, (u8)(dev7 << 1),
            (unsigned char *)reg, reg_len, (unsigned char *)buf, len);
#else
    return system_iic_write_nbytes(idx, dev7, (unsigned char *)reg, reg_len, (unsigned char *)buf, len);
#endif
}

static int tp_i2c_check_bus_cfg(void)
{
    struct iic_master_config *cfg;
    u8 idx;

#if defined(TCFG_TP_PIN_IIC_CH) && (TCFG_TP_PIN_IIC_CH >= TCFG_IIC_OFFSET_SOFT)
    idx = TCFG_TP_PIN_IIC_CH - TCFG_IIC_OFFSET_SOFT;
    if (idx >= MAX_SOFT_IIC_NUM) {
        return IIC_ERROR_INDEX_ERROR;
    }
    cfg = get_soft_iic_config(idx);
#else
    idx = TCFG_TP_PIN_IIC_CH;
#if defined(TCFG_IIC_OFFSET_PMC)
    if (idx >= TCFG_IIC_OFFSET_PMC) {
        return IIC_ERROR_INDEX_ERROR;
    }
#endif
    if (idx >= MAX_HW_IIC_NUM) {
        return IIC_ERROR_INDEX_ERROR;
    }
    cfg = get_hw_iic_config(idx);
#endif
    if (!cfg) {
        return IIC_ERROR_PARAM_ERROR;
    }
    if (cfg->role != IIC_MASTER || cfg->scl_io == NO_CONFIG_PORT ||
        cfg->sda_io == NO_CONFIG_PORT || cfg->scl_io == cfg->sda_io ||
        cfg->master_frequency == 0) {
        return IIC_ERROR_PARAM_ERROR;
    }
    return IIC_OK;
}

int tp_i2c_init(void)
{
    struct iic_master_config *cfg;
    u8 idx;
    int ret;

    if (s_bus_inited) {
        return 0;
    }
    ret = tp_i2c_check_bus_cfg();
    if (ret != IIC_OK) {
        return ret;
    }

#if defined(TCFG_TP_PIN_IIC_CH) && (TCFG_TP_PIN_IIC_CH >= TCFG_IIC_OFFSET_SOFT)
    idx = TCFG_TP_PIN_IIC_CH - TCFG_IIC_OFFSET_SOFT;
    cfg = get_soft_iic_config(idx);
    ret = soft_iic_init(idx, cfg);
    if (ret != IIC_OK) {
        return ret;
    }
#else
    idx = TCFG_TP_PIN_IIC_CH;
    cfg = get_hw_iic_config(idx);
    ret = system_iic_init(idx, cfg);
    if (ret != 0) {
        system_iic_deinit(idx);
        return ret;
    }
#endif
    s_bus_inited = 1;
    return 0;
}

void tp_i2c_deinit(void)
{
    u8 idx;

    if (!s_bus_inited) {
        return;
    }
    tp_i2c_lock();
#if defined(TCFG_TP_PIN_IIC_CH) && (TCFG_TP_PIN_IIC_CH >= TCFG_IIC_OFFSET_SOFT)
    idx = TCFG_TP_PIN_IIC_CH - TCFG_IIC_OFFSET_SOFT;
    soft_iic_deinit(idx);
#else
    idx = TCFG_TP_PIN_IIC_CH;
    system_iic_deinit(idx);
#endif
    s_bus_inited = 0;
    tp_i2c_unlock();
}

int tp_i2c_reset(void)
{
    u8 idx;

    if (!s_bus_inited) {
        return IIC_ERROR_NO_INIT;
    }
    tp_i2c_lock();
#if defined(TCFG_TP_PIN_IIC_CH) && (TCFG_TP_PIN_IIC_CH >= TCFG_IIC_OFFSET_SOFT)
    idx = TCFG_TP_PIN_IIC_CH - TCFG_IIC_OFFSET_SOFT;
    soft_iic_reset(idx);
#else
    idx = TCFG_TP_PIN_IIC_CH;
    system_iic_reset(idx);
#endif
    tp_i2c_unlock();
    return 0;
}

static int tp_i2c_do_read(u8 dev7, const u8 *reg, u8 reg_len, u8 *buf, u16 len)
{
    u8 idx;
    int r;

#if defined(TCFG_TP_PIN_IIC_CH) && (TCFG_TP_PIN_IIC_CH >= TCFG_IIC_OFFSET_SOFT)
    idx = TCFG_TP_PIN_IIC_CH - TCFG_IIC_OFFSET_SOFT;
#else
    idx = TCFG_TP_PIN_IIC_CH;
#endif
    r = tp_i2c_backend_read(idx, dev7, reg, reg_len, buf, len);
    if (r == (int)len) {
        return 0;
    }
    return (r < 0) ? r : IIC_ERROR_MASTER_ERROR;
}

static int tp_i2c_do_write(u8 dev7, const u8 *reg, u8 reg_len, const u8 *buf, u16 len)
{
    u8 idx;
    int r;

#if defined(TCFG_TP_PIN_IIC_CH) && (TCFG_TP_PIN_IIC_CH >= TCFG_IIC_OFFSET_SOFT)
    idx = TCFG_TP_PIN_IIC_CH - TCFG_IIC_OFFSET_SOFT;
#else
    idx = TCFG_TP_PIN_IIC_CH;
#endif
    r = tp_i2c_backend_write(idx, dev7, reg, reg_len, buf, len);
    if (r == (int)len) {
        return 0;
    }
    return (r < 0) ? r : IIC_ERROR_MASTER_ERROR;
}

int tp_i2c_read_regs(u8 dev7, const u8 *reg, u8 reg_len, u8 *buf, u16 len)
{
    int ret;

    if (!s_bus_inited) {
        return IIC_ERROR_NO_INIT;
    }
    if (dev7 > 0x7F || len == 0 || !buf || (reg_len && !reg)) {
        return IIC_ERROR_PARAM_ERROR;
    }
    tp_i2c_lock();
    ret = tp_i2c_do_read(dev7, reg, reg_len, buf, len);
    tp_i2c_unlock();
    return ret;
}

int tp_i2c_write_regs(u8 dev7, const u8 *reg, u8 reg_len, const u8 *buf, u16 len)
{
    int ret;

    if (!s_bus_inited) {
        return IIC_ERROR_NO_INIT;
    }
    if (dev7 > 0x7F || (reg_len == 0 && len == 0) || (reg_len && !reg) ||
        (len && !buf)) {
        return IIC_ERROR_PARAM_ERROR;
    }
    tp_i2c_lock();
    ret = tp_i2c_do_write(dev7, reg, reg_len, buf, len);
    tp_i2c_unlock();
    return ret;
}

int tp_i2c_read_regs_stop_start(u8 dev7, const u8 *reg, u8 reg_len, u8 *buf, u16 len)
{
    int ret;

    if (!s_bus_inited) {
        return IIC_ERROR_NO_INIT;
    }
    if (dev7 > 0x7F || !reg || reg_len == 0 || len == 0 || !buf) {
        return IIC_ERROR_PARAM_ERROR;
    }
    tp_i2c_lock();
    ret = tp_i2c_do_write(dev7, reg, reg_len, NULL, 0);
    if (ret == 0) {
        ret = tp_i2c_do_read(dev7, NULL, 0, buf, len);
    }
    tp_i2c_unlock();
    return ret;
}

#endif /* TCFG_TP_COMMON_EN && TCFG_TOUCH_PANEL_ENABLE */
