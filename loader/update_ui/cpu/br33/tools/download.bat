



@echo off
Setlocal enabledelayedexpansion
@echo ********************************************************************************
@echo SDK BR33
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


set case_suffix=_watch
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
