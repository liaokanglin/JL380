
@echo off
@echo copy head

set NEED_PMC_REBUILD=0

set "PMC_CFG_DIR="
if exist "..\..\..\git_pmc\C51\br33_pmc_q32f\apps\bsp\cpu\br33\" set "PMC_CFG_DIR=..\..\..\git_pmc\C51\br33_pmc_q32f\apps\bsp\cpu\br33\config"
if not defined PMC_CFG_DIR if exist "..\..\..\git_pmc\br33_pmc_q32f\apps\bsp\cpu\br33\" set "PMC_CFG_DIR=..\..\..\git_pmc\br33_pmc_q32f\apps\bsp\cpu\br33\config"
if not defined PMC_CFG_DIR if exist "..\..\..\..\pmc\apps\bsp\cpu\br33\" set "PMC_CFG_DIR=..\..\..\..\pmc\apps\bsp\cpu\br33\config"

if defined PMC_CFG_DIR (
    @echo find pmc path: %PMC_CFG_DIR%
    fc /b ..\..\..\cpu\br33\msys_pmc_app.h "%PMC_CFG_DIR%\msys_pmc_app.h" >nul 2>&1
    if errorlevel 1 set NEED_PMC_REBUILD=1
    copy ..\..\..\cpu\br33\msys_pmc_app.h "%PMC_CFG_DIR%\msys_pmc_app.h"
    (
    echo #ifndef MSYS_SDK_CONFIG_H
    echo #define MSYS_SDK_CONFIG_H
    echo.
    findstr /R /C:"^#define SUB_CASE_TYPE_" ..\..\..\apps\watch\board\br33\board_config.h
    echo.
    findstr /C:"#define TCFG_SUB_CASE_TYPE" ..\..\..\apps\watch\board\br33\sdk_config.h
    echo.
    findstr /R /C:"^#define TCFG_IIC_OFFSET_" /C:"^#define TCFG_HW_PMC_I2C" /C:"^#define TCFG_LPTOUCH_ENABLE" ..\..\..\apps\watch\board\br33\sdk_config.h
    echo.
    findstr /C:"#define TCFG_SPORT_HEALTH_MANAGER_ENABLE" ..\..\..\apps\watch\board\br33\sdk_config.h
    echo.
    findstr /R /C:"^#define TCFG_GSENSOR_" ..\..\..\apps\watch\board\br33\sdk_config.h
    echo.
    findstr /R /C:"^#define TCFG_HRSENSOR_" ..\..\..\apps\watch\board\br33\sdk_config.h
    echo.
    findstr /R /C:"^#define TCFG_SENSOR_" ..\..\..\apps\watch\board\br33\sdk_config.h
    findstr /C:"#define TCFG_SPORT_HEALTH_PMC_SAMPLE_ENABLE" /C:"#define TCFG_SPORT_HEALTH_SAVE_ON_POWEROFF" ..\..\..\apps\watch\board\br33\sdk_config.h
    echo.
    findstr /R /C:"^#define TCFG_SPORT_HEALTH_" ..\..\..\apps\watch\board\br33\sdk_config.h | findstr /V /C:"TCFG_SPORT_HEALTH_MANAGER_ENABLE" /C:"TCFG_SPORT_HEALTH_PMC_SAMPLE_ENABLE" /C:"TCFG_SPORT_HEALTH_SAVE_ON_POWEROFF"
    echo.
    findstr /R /C:"^#define TCFG_BLE_MASTER_MAX_CONN" /C:"^#define TCFG_BLE_SLAVE_MAX_CONN" ..\..\..\apps\watch\include\app_config.h
    echo.
    findstr /R /C:"^#define TCFG_BLE_AUDIO_EN" ..\..\..\apps\watch\include\app_config.h
    echo.
    findstr /C:"#define TCFG_HRSENSOR_INT_PIN" ..\..\..\apps\watch\board\br33\sdk_config.h >nul 2>&1
    if errorlevel 1 (
        echo.
        echo #ifndef TCFG_HRSENSOR_INT_PIN
        echo #define TCFG_HRSENSOR_INT_PIN                     ^(-1^)
        echo #endif
    )
    echo.
    echo #endif
    ) > ..\..\..\cpu\br33\msys_sdk_config.h
    fc /b ..\..\..\cpu\br33\msys_sdk_config.h "%PMC_CFG_DIR%\msys_sdk_config.h" >nul 2>&1
    if errorlevel 1 set NEED_PMC_REBUILD=1
    copy ..\..\..\cpu\br33\msys_sdk_config.h "%PMC_CFG_DIR%\msys_sdk_config.h"
    del ..\..\..\cpu\br33\msys_sdk_config.h
)

if exist "..\..\..\..\loader\update_ui\apps\watch\board\br33\" (
    @echo find ota ui path
    if exist ..\..\..\cpu\br33\msys_tmp_ui.h del ..\..\..\cpu\br33\msys_tmp_ui.h
    %SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe -NoProfile -NoLogo -NonInteractive -Command "$sc=Get-Content -Encoding UTF8 ..\..\..\apps\watch\board\br33\sdk_config.h; $ui=$false; $ui_lines=@(); foreach($l in $sc){ if($l -match '^#define TCFG_UI_ENABLE\b'){$ui=$true}; if($ui){$ui_lines+=$l}; if($l -match '^#endif // TCFG_UI_ENABLE'){$ui=$false} }; [System.IO.File]::WriteAllLines('..\..\..\cpu\br33\msys_tmp_ui.h', [string[]]$ui_lines)"
    if not exist ..\..\..\cpu\br33\msys_tmp_ui.h (
        echo ERROR: generate msys_tmp_ui.h failed, check powershell environment!
        exit 1
    )
    (
    echo #ifndef MSYS_SDK_CONFIG_H
    echo #define MSYS_SDK_CONFIG_H
    echo.
    findstr /R /C:"^#define SUB_CASE_TYPE_" ..\..\..\apps\watch\board\br33\board_config.h
    echo.
    findstr /C:"#define TCFG_SUB_CASE_TYPE" ..\..\..\apps\watch\board\br33\sdk_config.h
    echo.
    findstr /C:"#define TCFG_PSRAM_DEV_ENABLE" ..\..\..\apps\watch\board\br33\sdk_config.h
    findstr /C:"#define TCFG_PSRAM_SIZE" ..\..\..\apps\watch\board\br33\sdk_config.h
    echo.
    findstr /C:"#define TCFG_CLOCK_OSC_HZ" ..\..\..\apps\watch\board\br33\sdk_config.h
    echo.
    type ..\..\..\cpu\br33\msys_tmp_ui.h
    echo.
    echo #endif
    ) > ..\..\..\cpu\br33\msys_sdk_config.h
    copy ..\..\..\cpu\br33\msys_sdk_config.h ..\..\..\..\loader\update_ui\apps\watch\board\br33\msys_sdk_config.h
    del ..\..\..\cpu\br33\msys_sdk_config.h
    del ..\..\..\cpu\br33\msys_tmp_ui.h
)

if "%NEED_PMC_REBUILD%"=="1" (
    echo.
    echo !!!!!!!!!!!!
    echo !!!!!! ERROR: pmc project needs to be rebuilt! Note: this prompt is shown only once after configuration changes. !!!!!!
    echo !!!!!!!!!!!!
    echo.
    exit 1
)

::pause

