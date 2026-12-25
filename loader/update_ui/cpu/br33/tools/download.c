// *INDENT-OFF*
#include "app_config.h"

#ifdef __SHELL__

##!/bin/sh

${OBJDUMP} -D -address-mask=0xfffffff -print-imm-hex -print-dbg -mcpu=r3 $1.elf > $1.lst
${OBJCOPY} -O binary -j .text $1.elf text.bin
${OBJCOPY} -O binary -j .data  $1.elf data.bin
${OBJCOPY} -O binary -j .data_code $1.elf data_code.bin

${OBJDUMP} -section-headers -address-mask=0x7ffffff $1.elf > segment_list.txt
${OBJSIZEDUMP} -lite -skip-zero -enable-dbg-info $1.elf | sort -k 1 >  symbol_tbl.txt


cat segment_list.txt

/opt/utils/report_segment_usage --sdk_path ${ROOT} \
--tbl_file symbol_tbl.txt \
--seg_file segment_list.txt \
--map_file $1.map \
--module_depth "{\"apps\":1,\"lib\":2,\"[lib]\":2}"


cat text.bin data.bin data_code.bin > user_api.bin

/* if [ -f version ]; then */
    /* host-client -project ${NICKNAME}$2 -f app.bin version $1.elf p11_code.bin br28loader.bin br28loader.uart uboot.boot uboot.boot_debug ota.bin ota_debug.bin isd_config.ini */
/* else */
    /* host-client -project ${NICKNAME}$2 -f app.bin $1.elf  p11_code.bin br28loader.bin br28loader.uart uboot.boot uboot.boot_debug ota.bin ota_debug.bin isd_config.ini */

/* fi */

/* /opt/utils/strip-ini -i isd_config.ini -o isd_config.ini */

files="user_api.bin"
//files="app.bin isd_config.ini"


host-client -project ${NICKNAME}$2 -f ${files} $1.elf

#else

@echo off
Setlocal enabledelayedexpansion
@echo ********************************************************************************
@echo           SDK BR33
@echo ********************************************************************************
@echo %date%

cd /d %~dp0

set OBJDUMP=C:\JL\pi32\bin\llvm-objdump.exe
set OBJCOPY=C:\JL\pi32\bin\llvm-objcopy.exe
set ELFFILE=sdk.elf

%OBJDUMP% -D -address-mask=0x1ffffff -print-dbg %ELFFILE% > %ELFFILE%.lst
%OBJCOPY% -O binary -j .text %ELFFILE% text.bin
%OBJCOPY% -O binary -j .data %ELFFILE% data.bin
%OBJCOPY% -O binary -j .data_code %ELFFILE% data_code.bin


%OBJDUMP% -section-headers -address-mask=0x1ffffff %ELFFILE%
REM %OBJDUMP% -t %ELFFILE% > symbol_tbl.txt

copy /b text.bin + data.bin + data_code.bin user_api.bin

#if (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_WATCH)
set case_suffix=_watch
#elif (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_AI_GLASSES)
set case_suffix=_ai_glasses
#elif (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_DASHBOARD)
set case_suffix=_dashboard
#elif (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_CAMERA)
set case_suffix=_kid_camera
#elif (TCFG_SUB_CASE_TYPE == SUB_CASE_TYPE_KID_INTERCOM)
set case_suffix=_kid_intercom
#endif
copy user_api.bin user_api%case_suffix%.bin

del data_code.bin
del data.bin
del text.bin


set target="..\..\..\..\..\SDK\cpu\br33\tools"
if exist %target% (
	copy user_api.bin %target%
	copy user_api%case_suffix%.bin %target%
	echo copy user_api.bin to %target%
)

if exist %target%"\download.bat" (
    call %target%"\download.bat"
)

#endif

