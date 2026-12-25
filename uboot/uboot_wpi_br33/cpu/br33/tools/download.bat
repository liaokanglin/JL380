


@echo off

cd %~dp0

set PATH=%cd%\tools\utils;%PATH%


cd cpu\br33\tools

if not exist output mkdir output

set OBJDUMP=C:\JL\pi32\bin\llvm-objdump.exe
set OBJCOPY=C:\JL\pi32\bin\llvm-objcopy.exe
set OUTPUT_ELF=sdk.elf

%OBJCOPY% -O binary -j .text %OUTPUT_ELF% output\text.bin
%OBJCOPY% -O binary -j .data %OUTPUT_ELF% output\data.bin
%OBJCOPY% -O binary -j .version %OUTPUT_ELF% output\uboot.version


%OBJDUMP% -d -print-imm-hex -print-dbg %OUTPUT_ELF% > output\sdk.lst
%OBJDUMP% -h %OUTPUT_ELF%


set run_addr=0x8000000
set load_addr=__UBOOT_LOAD_RAM_START
set mask_addr=__MASK_ROM_START_ADDR

set uboot_compress=n


if "%uboot_compress%"=="y" (
    echo "uboot_compress >>>>>"
    uboot_lz4.exe output\uboot.bin output\uboot.lz4 %run_addr% %load_addr% rom.image %mask_addr%
    BankLink.exe %run_addr% output\uboot.lz4 output\uboot.boot
    del output\uboot.lz4
    uboot_package.exe -c --info output\uboot.version --uboot output\uboot.boot --output output\uboot.boot
) else (
    echo "uboot_origin >>>>>"
    copy /b output\text.bin + output\data.bin output\uboot.bin
    BankLink.exe %run_addr% output\uboot.bin output\uboot.boot
    uboot_package.exe --info output\uboot.version --uboot output\uboot.boot --output output\uboot.boot
)
cd output

for /f %%A in ('forfiles /m uboot.bin /c "cmd /c echo @fsize"') do set UBOOT_BIN_SIZE=%%A
for /f %%A in ('forfiles /m uboot.boot /c "cmd /c echo @fsize"') do set UBOOT_BOOT_SIZE=%%A


move uboot.boot ../
cd ..
move sdk.elf* output/
move sdk.map output/

echo uboot.bin size : %UBOOT_BIN_SIZE% byte
echo uboot.boot size : %UBOOT_BOOT_SIZE% byte

del output\text.bin
del output\data.bin
del output\uboot.version
del output\uboot.bin








mv sdk.elf* output/
mv sdk.map output/
