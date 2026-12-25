
echo copy head

need_pmc_rebuild=0

# PMC 工程位置: 优先当前仓库内的 git_pmc 布局, 兼容旧的外部 pmc 目录
PMC_CFG_DIR=
if [ -d "${ROOT}/git_pmc/C51/br33_pmc_q32f/apps/bsp/cpu/br33" ]; then
    PMC_CFG_DIR=${ROOT}/git_pmc/C51/br33_pmc_q32f/apps/bsp/cpu/br33/config
elif [ -d "${ROOT}/git_pmc/br33_pmc_q32f/apps/bsp/cpu/br33" ]; then
    PMC_CFG_DIR=${ROOT}/git_pmc/br33_pmc_q32f/apps/bsp/cpu/br33/config
elif [ -d "../../../../pmc/apps/bsp/cpu/br33" ]; then
    PMC_CFG_DIR=../../../../pmc/apps/bsp/cpu/br33/config
fi

if [ -n "$PMC_CFG_DIR" ]; then
    echo "find pmc path: $PMC_CFG_DIR"
    if ! cmp -s ../../../cpu/br33/msys_pmc_app.h "$PMC_CFG_DIR/msys_pmc_app.h"; then
        need_pmc_rebuild=1
    fi
    cp ../../../cpu/br33/msys_pmc_app.h "$PMC_CFG_DIR/msys_pmc_app.h"
    {
    echo "#ifndef MSYS_SDK_CONFIG_H"
    echo "#define MSYS_SDK_CONFIG_H"
    echo ""
    sed -n "/^#define SUB_CASE_TYPE_/p" ../../../apps/watch/board/br33/board_config.h
    echo ""
    grep "#define TCFG_SUB_CASE_TYPE" ../../../apps/watch/board/br33/sdk_config.h
    echo ""
    grep -E "^#define (TCFG_IIC_OFFSET_|TCFG_HW_PMC_I2C|TCFG_LPTOUCH_ENABLE)" ../../../apps/watch/board/br33/sdk_config.h
    echo ""
    grep -E "^#define TCFG_SPORT_HEALTH_MANAGER_ENABLE" ../../../apps/watch/board/br33/sdk_config.h
    echo ""
    grep -E "^#define TCFG_GSENSOR_" ../../../apps/watch/board/br33/sdk_config.h
    echo ""
    grep -E "^#define TCFG_HRSENSOR_" ../../../apps/watch/board/br33/sdk_config.h
    echo ""
    grep -E "^#define TCFG_SENSOR_" ../../../apps/watch/board/br33/sdk_config.h
    grep -E "^#define (TCFG_SPORT_HEALTH_PMC_SAMPLE_ENABLE|TCFG_SPORT_HEALTH_SAVE_ON_POWEROFF)" ../../../apps/watch/board/br33/sdk_config.h
    echo ""
    grep -E "^#define TCFG_SPORT_HEALTH_" ../../../apps/watch/board/br33/sdk_config.h | grep -vE "TCFG_SPORT_HEALTH_(MANAGER_ENABLE|PMC_SAMPLE_ENABLE|SAVE_ON_POWEROFF)"
    echo ""
    grep -E "^#define TCFG_BLE_(MASTER|SLAVE)_MAX_CONN" ../../../apps/watch/include/app_config.h
    echo ""
    grep -E "^#define TCFG_BLE_AUDIO_EN" ../../../apps/watch/include/app_config.h
    echo ""
    if ! grep -q "^#define TCFG_HRSENSOR_INT_PIN" ../../../apps/watch/board/br33/sdk_config.h; then
        echo ""
        echo "#ifndef TCFG_HRSENSOR_INT_PIN"
        echo "#define TCFG_HRSENSOR_INT_PIN                     (-1)"
        echo "#endif"
    fi
    echo ""
    echo "#endif"
    } > ../../../cpu/br33/msys_sdk_config.h
    if ! cmp -s ../../../cpu/br33/msys_sdk_config.h "$PMC_CFG_DIR/msys_sdk_config.h"; then
        need_pmc_rebuild=1
    fi
    cp ../../../cpu/br33/msys_sdk_config.h "$PMC_CFG_DIR/msys_sdk_config.h"
    rm ../../../cpu/br33/msys_sdk_config.h

fi


if [ -d "../../../../loader/update/apps/watch/board/br33" ]; then
    echo find ota ui path
    {
    echo "#ifndef MSYS_SDK_CONFIG_H"
    echo "#define MSYS_SDK_CONFIG_H"
    echo ""
    sed -n "/^#define SUB_CASE_TYPE_/p" ../../../apps/watch/board/br33/board_config.h
    echo ""
    grep "#define TCFG_SUB_CASE_TYPE" ../../../apps/watch/board/br33/sdk_config.h
    echo ""
    grep -E "#define TCFG_PSRAM_DEV_ENABLE|#define TCFG_PSRAM_SIZE" ../../../apps/watch/board/br33/sdk_config.h
    echo ""
    grep "#define TCFG_CLOCK_OSC_HZ" ../../../apps/watch/board/br33/sdk_config.h
    echo ""
    sed -n "/^#define TCFG_UI_ENABLE\b/,/^#endif \/\/ TCFG_UI_ENABLE/p" ../../../apps/watch/board/br33/sdk_config.h
    echo ""
    echo "#endif"
    } > ../../../cpu/br33/msys_sdk_config.h
    cp ../../../cpu/br33/msys_sdk_config.h ../../../../loader/update/apps/watch/board/br33/msys_sdk_config.h
    rm ../../../cpu/br33/msys_sdk_config.h

fi

if [ "$need_pmc_rebuild" = "1" ]; then
    echo ""
    echo "!!!!!!!!!!!!"
    echo "!!!!!! ERROR: pmc project needs to be rebuilt! Note: this prompt is shown only once after configuration changes. !!!!!!"
    echo "!!!!!!!!!!!!"
    echo ""
    exit 1
fi

