// *INDENT-OFF*
#include "maskrom_stubs.h"
#ifdef __SHELL__

##!/bin/sh

if [ ! -d  "output" ]; then
    mkdir -p "output"
fi

${OBJCOPY} -O binary -j .text ${OUTPUT_ELF} output/text.bin
${OBJCOPY} -O binary -j .data ${OUTPUT_ELF} output/data.bin
${OBJCOPY} -O binary -j .version ${OUTPUT_ELF} output/uboot.version
${OBJDUMP} -D -print-imm-hex -print-dbg ${OUTPUT_ELF} > output/sdk.lst
${OBJSIZEDUMP} -lite -skip-zero -enable-dbg-info ${OUTPUT_ELF} | sort -k 1 > output/symbol_tbl.txt
${OBJDUMP} -h ${OUTPUT_ELF}

cat output/text.bin output/data.bin > output/uboot.bin

run_addr=__SFC_MEMORY_START_ADDR


/* echo "uboot_origin >>>>>" */
/* BankLink ${run_addr} output/uboot.bin output/uboot.boot */
/* uECC_sign -gen-key secp256r1 */
echo "uboot_sign >>>>>"
uECC_sign -sign sha256 ../../../tools/utils/secp256r1_private.pem output/uboot.bin
BankLink ${run_addr} output/uboot.bin.sign output/uboot.boot


/opt/utils/latest_tools/uboot_package_1.0.4 --info output/uboot.version --uboot output/uboot.boot --output output/uboot.boot


echo "uboot.bin  size : $(wc -c < output/uboot.bin) byte"
echo "uboot.boot size : $(wc -c < output/uboot.boot) byte"


if [ $(whoami) = 'chenrixin' ]; then
    echo "don't copy "

elif [ $(whoami) = 'luokaijie' ]; then
    /* cp output/uboot.boot /home/luokaijie/workspace/br35/br35_workspace/br35_sdk_new/watch_sdk/cpu/br35/tools/ */
    sdk_path=/home/luokaijie/workspace/${CPU}/${CPU}_workspace/sdk_${CPU}_compile_new/watch_sdk
elif [ $(whoami) = 'huxi' ]; then
    /* cp output/uboot.boot /home/luokaijie/workspace/br35/br35_workspace/br35_sdk_new/watch_sdk/cpu/br35/tools/ */
    /* sdk_path=/home/luokaijie/workspace/${CPU}/${CPU}_workspace/sdk_${CPU}_compile_new/watch_sdk */
    sdk_path=/home/huxi/work/repo/br33_all_new/watch_sdk

elif [ $(whoami) = 'weijiabao' ]; then

    sdk_path=~/br33_sdk_commit/watch_sdk

elif [ $(whoami) = 'laiyuanqin' ]; then
    sdk_path=~/br33_1103/watch_sdk
fi

/* 仅 FPGA 平台区分 _d/_s 双核/单核镜像，芯片平台统一不带后缀 */
#ifdef CONFIG_FPGA_ENABLE
if [ ${MCPU_CORE_NUM} -eq 2 ]; then
    uboot_suffix="_d"
else
    uboot_suffix="_s"
fi
#else
uboot_suffix=""
#endif

cp output/uboot.boot ${sdk_path}/cpu/${CPU}/tools/uboot${uboot_suffix}.boot

host-client -project ${NICKNAME}  -f output/uboot.boot

#else
// host is windows
@echo off

set PATH=%cd%\tools\utils;%PATH%


cd cpu\sh59\tools\

mkdir output

set OBJDUMP=C:\JL\pi32\bin\llvm-objdump.exe
set OBJCOPY=C:\JL\pi32\bin\llvm-objcopy.exe
set OUTPUT_ELF=sdk.elf

%OBJCOPY% -O binary -j .text %OUTPUT_ELF% output/uboot.bin
%OBJCOPY% -O binary -j .version %OUTPUT_ELF% output/uboot.version
llvm-objsizedump.exe -lite -skip-zero -enable-dbg-info %OUTPUT_ELF% > output/symbol_tbl.txt
%OBJDUMP% -d -print-imm-hex -print-dbg %OUTPUT_ELF% > output/sdk.lst
%OBJDUMP% -h %OUTPUT_ELF%

set run_addr=__SFC_MEMORY_START_ADDR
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

#endif
