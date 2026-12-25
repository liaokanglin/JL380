// *INDENT-OFF*
#include "sdk_config.h"
#include "power/pmc/pmc_mmap.h"

rem @echo off

@echo *****************************************************************
@echo SDK BR33 P11
@echo *****************************************************************
@echo %date%

cd %~dp0

set OBJDUMP=C:\JL\pi32\bin\llvm-objdump.exe
set OBJSIZEDUMP=C:\JL\pi32\bin\llvm-objsizedump.exe
set OBJCOPY=C:\JL\pi32\bin\llvm-objcopy.exe
set BANKLINK=.\BankLink.exe
set ELFFILE=p11.elf

REM %OBJDUMP% -D -address-mask=0x1ffffff -print-imm-hex -print-dbg %ELFFILE% > p11.lst

%OBJCOPY% -O binary -j .text %ELFFILE% pmc1_dat_code.bin
%OBJCOPY% -O binary -j .data %ELFFILE% pmc1_data.bin
%OBJCOPY% -O binary -j .reset %ELFFILE% pmc1_rst.bin
%OBJCOPY% -O binary -j .flash_code %ELFFILE% pmc_code.bin
%OBJCOPY% -O binary -j .ram2_text %ELFFILE% pmc1_code2.bin
%OBJCOPY% -O binary -j .ram2_data %ELFFILE% pmc1_data2.bin
/* %OBJCOPY% -O binary -j .p11_poweroff_code %ELFFILE% p11_poweroff_code.bin */
%OBJCOPY% -O binary -j .overlay_bank_demo_init %ELFFILE% bank_demo_init.bin
%OBJCOPY% -O binary -j .overlay_bank_demo_normal0 %ELFFILE% bank_demo_normal0.bin
%OBJCOPY% -O binary -j .overlay_bank_demo_normal1 %ELFFILE% bank_demo_normal1.bin
%OBJCOPY% -O binary -j .overlay_bank_demo_normal2 %ELFFILE% bank_demo_normal2.bin

%OBJCOPY% -O binary -j .overlay_bank_sensor_init %ELFFILE% bank_sensor_init.bin
%OBJCOPY% -O binary -j .overlay_bank_sensor_normal0 %ELFFILE% bank_sensor_normal0.bin
%OBJCOPY% -O binary -j .overlay_bank_sensor_normal1 %ELFFILE% bank_sensor_normal1.bin



%OBJDUMP% -section-headers -address-mask=0x1ffffff %ELFFILE%
%OBJDUMP% -t %ELFFILE% > symbol_tbl.txt

%OBJSIZEDUMP% -dump-stack-size -enable-dbg-info %ELFFILE% > dump_stack_size.txt
%OBJSIZEDUMP% -dump-function-call -enable-dbg-info %ELFFILE% > dump_func_call.txt

copy /b pmc1_dat_code.bin + pmc1_data.bin pmc1_text.bin

copy /b pmc1_code2.bin + pmc1_data2.bin pmc1_text2.bin

#if CONFIG_PMU_DEBUG_ENABLE
copy pmu_dbg.bin pmu_text.bin
#else
copy pmu_rlse.bin pmu_text.bin
#endif

#if TCFG_BLE_AUDIO_EN
#if CONFIG_PMU_DEBUG_ENABLE
copy pmu_dbg_le.bin pmu_text.bin
#else
copy pmu_rlse_le.bin pmu_text.bin
#endif
#endif

set /a PMC1_TEXT2_S=P11_RAM1_BEGIN-P11_RAM_BASE
set "_pmc1_v=%PMC1_TEXT2_S%"
set "_pmc1_hex=0123456789abcdef"
set "PMC1_TEXT2_S="
:__pmc1_text_hex
set /a "_pmc1_d=_pmc1_v & 15, _pmc1_v >>= 4"
call set "PMC1_TEXT2_S=%%_pmc1_hex:~%_pmc1_d%,1%%%PMC1_TEXT2_S%"
if %_pmc1_v% gtr 0 goto __pmc1_text_hex
set "PMC1_TEXT2_S=0x%PMC1_TEXT2_S%"

set LZ4_PACKET=.\lz4_packet.exe

set bank_files=%bank_files% 0x404 pmu_text.bin
%LZ4_PACKET% -input pmu_text.bin 0 -o pmu_text.lz4
set bank_lz4_files=%bank_lz4_files% 0x404 pmu_text.lz4

set bank_files=%bank_files% 0x200 pmc1_rst.bin
%LZ4_PACKET% -input pmc1_rst.bin 0 -o pmc1_rst.lz4
set bank_lz4_files=%bank_lz4_files% 0x200 pmc1_rst.lz4

set bank_files=%bank_files% %PMC1_TEXT2_S% pmc1_text.bin
%LZ4_PACKET% -input pmc1_text.bin 0 -o pmc1_text.lz4
set bank_lz4_files=%bank_lz4_files% %PMC1_TEXT2_S% pmc1_text.lz4

set bank_files=%bank_files% 0x80000 pmc1_text2.bin
%LZ4_PACKET% -input pmc1_text2.bin 0 -o pmc1_text2.lz4
set bank_lz4_files=%bank_lz4_files% 0x80000 pmc1_text2.lz4


for %%a in (bank_demo_init.bin) do if %%~za gtr 0 (
set bank_files=%bank_files% 0xAA55AA55 bank_demo_init.bin
%LZ4_PACKET% -input bank_demo_init.bin 0 -o bank_demo_init.lz4
set bank_lz4_files=%bank_lz4_files% 0xAA55AA55 bank_demo_init.lz4
)

for %%a in (bank_demo_normal0.bin) do if %%~za gtr 0 (
set bank_files=%bank_files% 0xAA55AA55 bank_demo_normal0.bin
%LZ4_PACKET% -input bank_demo_normal0.bin 0 -o bank_demo_normal0.lz4
set bank_lz4_files=%bank_lz4_files% 0xAA55AA55 bank_demo_normal0.lz4
)

for %%a in (bank_demo_normal1.bin) do if %%~za gtr 0 (
set bank_files=%bank_files% 0xAA55AA55 bank_demo_normal1.bin
%LZ4_PACKET% -input bank_demo_normal1.bin 0 -o bank_demo_normal1.lz4
set bank_lz4_files=%bank_lz4_files% 0xAA55AA55 bank_demo_normal1.lz4
)

for %%a in (bank_sensor_init.bin) do if %%~za gtr 0 (
set bank_files=%bank_files% 0xAA55AA55 bank_sensor_init.bin
%LZ4_PACKET% -input bank_sensor_init.bin 0 -o bank_sensor_init.lz4
set bank_lz4_files=%bank_lz4_files% 0xAA55AA55 bank_sensor_init.lz4
)

for %%a in (bank_sensor_normal0.bin) do if %%~za gtr 0 (
set bank_files=%bank_files% 0xAA55AA55 bank_sensor_normal0.bin
%LZ4_PACKET% -input bank_sensor_normal0.bin 0 -o bank_sensor_normal0.lz4
set bank_lz4_files=%bank_lz4_files% 0xAA55AA55 bank_sensor_normal0.lz4
)

for %%a in (bank_sensor_normal1.bin) do if %%~za gtr 0 (
set bank_files=%bank_files% 0xAA55AA55 bank_sensor_normal1.bin
%LZ4_PACKET% -input bank_sensor_normal1.bin 0 -o bank_sensor_normal1.lz4
set bank_lz4_files=%bank_lz4_files% 0xAA55AA55 bank_sensor_normal1.lz4
)

for %%a in (bank_sys_init.bin) do if %%~za gtr 0 (
set bank_files=%bank_files% 0xAA55AA55 bank_sys_init.bin
%LZ4_PACKET% -input bank_sys_init.bin 0 -o bank_sys_init.lz4
set bank_lz4_files=%bank_lz4_files% 0xAA55AA55 bank_sys_init.lz4
)

for %%a in (bank_sys_normal0.bin) do if %%~za gtr 0 (
set bank_files=%bank_files% 0xAA55AA55 bank_sys_normal0.bin
%LZ4_PACKET% -input bank_sys_normal0.bin 0 -o bank_sys_normal0.lz4
set bank_lz4_files=%bank_lz4_files% 0xAA55AA55 bank_sys_normal0.lz4
)

echo %bank_files%
echo %bank_lz4_files%

%BANKLINK% %bank_files% p11_bank_code.bin
%BANKLINK% %bank_lz4_files% p11_bank_code.lz4

copy p11_bank_code.bin p11_code.bin
copy p11_bank_code.lz4 p11_code.lz4

#if defined(PMC_APP_CASE_DONGLE)
set case_suffix=_dongle
#elif defined(PMC_APP_CASE_WATCH) && (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_WATCH)
set case_suffix=_watch
#elif defined(PMC_APP_CASE_WATCH) && (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_AI_GLASSES)
set case_suffix=_ai_glasses
#elif defined(PMC_APP_CASE_WATCH) && (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_DASHBOARD)
set case_suffix=_dashboard
#elif defined(PMC_APP_CASE_WATCH) && (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_CAMERA)
set case_suffix=_kid_camera
#elif defined(PMC_APP_CASE_WATCH) && (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_INTERCOM)
set case_suffix=_kid_intercom
#endif
#if defined(PMC_APP_CASE_WATCH) || defined(PMC_APP_CASE_DONGLE)
copy pmc_code.bin pmc_code%case_suffix%.bin
copy p11_code.bin p11_code%case_suffix%.bin
copy p11_code.lz4 p11_code%case_suffix%.lz4
#endif

call download_wid_call.bat

