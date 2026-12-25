// *INDENT-OFF*
#include "maskrom_stubs.h"

if [ ! -d  "output" ]; then
    mkdir -p "output"
fi

${OBJCOPY} -O binary -j .text ${OUTPUT_ELF} output/loader.bin
${OBJCOPY} -O binary -j .version ${OUTPUT_ELF} output/loader.version
${OBJDUMP} -d -print-imm-hex -print-dbg ${OUTPUT_ELF} > output/sdk.lst
${OBJDUMP} -h ${OUTPUT_ELF}

${OBJSIZEDUMP} -lite -skip-zero -enable-dbg-info ${OUTPUT_ELF} | sort -k 1 > output/symbol_tbl.txt

run_addr=__UBOOT_LOADER_RAM_START

if [ ${APP_MODE} = "uart_loader" ]; then
    uart_loader_enc output/loader.bin output/${CPU}loader.uart
    if [ ${__1to8_mode} = "n" ]; then
        /opt/utils/latest_tools/uboot_package_1.0.4 --info output/loader.version --uboot output/${CPU}loader.uart --output output/${CPU}loader.uart -s ${run_addr}
    fi
    echo "${CPU}loader.uart size : $(wc -c < output/${CPU}loader.uart) byte"
    host-client -project ${CPU}_sdk_new_fpga -f output/${CPU}loader.uart
else
    usb_loader_enc output/loader.bin output/${CPU}loader.bin
    if [ ${__1to8_mode} = "n" ]; then
        /opt/utils/latest_tools/uboot_package_1.0.4 --info output/loader.version --uboot output/${CPU}loader.bin --output output/${CPU}loader.bin -s ${run_addr}
    fi

    echo "${CPU}loader.bin size : $(wc -c < output/${CPU}loader.bin) byte"
    host-client -project ${NICKNAME} -f output/${CPU}loader.bin
fi

if [ $(whoami) = 'chenrixin' ]; then
    sdk_path=/data/chenrixin/work_space/code_refacter/wsdk/watch_sdk/cpu/br35/tools/
elif [ $(whoami) = 'luokaijie' ]; then
    /* sdk_path=/home/luokaijie/workspace/br35/br35_workspace/br35_sdk_new/watch_sdk/cpu/br35/tools/ */
    sdk_path=/home/luokaijie/workspace/${CPU}/${CPU}_workspace/sdk_${CPU}_compile_new/watch_sdk
elif [ $(whoami) = 'huxi' ]; then
    /* sdk_path=/home/luokaijie/workspace/br35/br35_workspace/br35_sdk_new/watch_sdk/cpu/br35/tools/ */
    /* sdk_path=/home/luokaijie/workspace/${CPU}/${CPU}_workspace/sdk_${CPU}_compile_new/watch_sdk */
    sdk_path=/home/huxi/work/repo/br33_all_new/watch_sdk

elif [ $(whoami) = 'weijiabao' ]; then

    sdk_path=~/br33_sdk_commit/watch_sdk

elif [ $(whoami) = 'laiyuanqin' ]; then
    sdk_path=~/br33_0922/watch_sdk

fi

if [ -e output/${CPU}loader.uart ];then
if [ ${MCPU_CORE_NUM} -eq 2 ]; then
    cp output/${CPU}loader.uart ${sdk_path}/cpu/${CPU}/tools/${CPU}loader_d.uart
else
    cp output/${CPU}loader.uart ${sdk_path}/cpu/${CPU}/tools/${CPU}loader_s.uart
fi
fi

if [ -e output/${CPU}loader.bin ];then

if [ ${MCPU_CORE_NUM} -eq 2 ]; then
    cp output/${CPU}loader.bin ${sdk_path}/cpu/${CPU}/tools/${CPU}loader_d.bin
else
    cp output/${CPU}loader.bin ${sdk_path}/cpu/${CPU}/tools/${CPU}loader_s.bin
fi
fi
