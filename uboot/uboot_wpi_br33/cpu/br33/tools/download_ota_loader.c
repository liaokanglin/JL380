// *INDENT-OFF*
#include "maskrom_stubs.h"
#ifdef __SHELL__

##!/bin/sh

if [ ! -d  "output" ]; then
    mkdir -p "output"
fi

${OBJCOPY} -O binary -j .text ${OUTPUT_ELF} output/text.bin
${OBJCOPY} -O binary -j .data ${OUTPUT_ELF} output/data.bin
${OBJCOPY} -O binary -j .version ${OUTPUT_ELF} output/ota_loader.version
${OBJDUMP} -D -print-imm-hex -print-dbg ${OUTPUT_ELF} > output/sdk_ota.lst
${OBJSIZEDUMP} -lite -skip-zero -enable-dbg-info ${OUTPUT_ELF} | sort -k 1 > output/symbol_tbl.txt
${OBJDUMP} -h ${OUTPUT_ELF}

#if defined(__UPDATE_RUN_RAM)
${OBJDUMP} -section-headers -address-mask=0x7ffffff ${TARGET_ELF} > output/segment_list.txt
/opt/utils/report_segment_usage --sdk_path ${ROOT} \
--tbl_file output/symbol_tbl.txt \
--seg_file output/segment_list.txt \
--map_file output/sdk.map \
--module_depth "{\"app\":1,\"lib\":2,\"[lib]\":2}"

rm output/segment_list.txt


cat output/text.bin > output/${PROJECT_TYPE}.bin
#else
cat output/text.bin output/data.bin > output/${PROJECT_TYPE}.bin
#endif

/* cmp_cfg="compression" */
cmp_cfg="-1" //一次性压缩

//二级loader靠后生成
cmd="/opt/utils/ota_loader"; \
[ -f output/uart_ota2.bin ] && cmd="$cmd 0x7EF8000 output/uart_ota2.bin $cmp_cfg ram"; \
[ -f output/sd_update2.bin ] && cmd="$cmd 0x7EF8000 output/sd_update2.bin $cmp_cfg ram"; \
[ -f output/usb_update2.bin ] && cmd="$cmd 0x7EF8000 output/usb_update2.bin $cmp_cfg ram"; \
[ -f output/edr_ota2.bin ] && cmd="$cmd 0x7EC2000 output/edr_ota2.bin $cmp_cfg ram"; \
[ -f output/ble_ota.bin ] && cmd="$cmd 0x7EC2000 output/ble_ota.bin $cmp_cfg ram"; \
[ -f output/ble_app_ota.bin ] && cmd="$cmd 0x7EC2000 output/ble_app_ota.bin $cmp_cfg ram"; \
[ -f output/uart_user.bin ] && cmd="$cmd 0x7EC2000 output/uart_user.bin $cmp_cfg ram"; \
[ -f output/ut2_sec_ota.bin ] && cmd="$cmd 0x7EC2000 output/ut2_sec_ota.bin nocompression ram"; \
[ -f output/sd_sec_ota.bin ] && cmd="$cmd 0x7EC2000 output/sd_sec_ota.bin nocompression ram"; \
[ -f output/usb_sec_ota.bin ] && cmd="$cmd 0x7EC2000 output/usb_sec_ota.bin nocompression ram"; \
eval $cmd

/* /opt/utils/ota_loader \ */
/*         0x7EF9000 output/uart_ota2.bin compression ram \ */
/*         0x7EC2000 output/ut2_sec_ota.bin nocompression ram \ */

        /* 0x8000100 output/sd_update2.bin nocompression sfc \ */

mv ota.bin output/ota.bin

/opt/utils/latest_tools/uboot_package_1.0.4 --info output/ota_loader.version --uboot output/ota.bin --output output/ota.bin

if [ ${HOST_CLIENT_OUTPUT} = y ]; then
host-client -project ${NICKNAME}  -f output/ota.bin
fi

#else

#endif
