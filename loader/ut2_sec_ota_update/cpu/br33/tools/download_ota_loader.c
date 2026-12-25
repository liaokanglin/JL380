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
#if (OTA_LOADER_SEC_DEAL == 1)
//一级loader单独输出lst，避免与二级loader的sdk_ota.lst互相覆盖
${OBJDUMP} -D -print-imm-hex -print-dbg ${OUTPUT_ELF} > output/sdk_first_ota.lst
#else
${OBJDUMP} -D -print-imm-hex -print-dbg ${OUTPUT_ELF} > output/sdk_ota.lst
#endif
${OBJSIZEDUMP} -lite -skip-zero -enable-dbg-info ${OUTPUT_ELF} | sort -k 1 > output/symbol_tbl.txt
${OBJDUMP} -h ${OUTPUT_ELF}

${OBJDUMP} -section-headers -address-mask=0x7ffffff ${TARGET_ELF} > output/segment_list.txt
/opt/utils/report_segment_usage --sdk_path ${ROOT} \
--tbl_file output/symbol_tbl.txt \
--seg_file output/segment_list.txt \
--map_file output/sdk.map \
--module_depth "{\"app\":1,\"lib\":2,\"[lib]\":2}"

rm output/segment_list.txt

#if (defined(CONFIG_LOAD_PMC_ENABLE) && (!CONFIG_PMC_BIN_ALONE))
/* p11 文件由 apps/ota/app_cfg.mk 按 PROJECT_TYPE + __DEBUG 选定（BLE OTA/BLE APP OTA
 * 使用各自 BLE p11，ble_sec_ota 复用 ble_ota；__DEBUG=y 时优先 <name>_debug.bin）。
 * 这里直接使用 OTA_P11_BIN，保证追加的文件与 P11_SIZE 预留完全一致。 */
#ifndef OTA_P11_BIN
#define OTA_P11_BIN "p11_code.bin"
#endif
p11_bin=OTA_P11_BIN
echo "p11 code: ${p11_bin}"
if [ ! -f "${p11_bin}" ]; then
    echo "ERROR: ${p11_bin} not found for PROJECT_TYPE=${PROJECT_TYPE}"
    exit 1
fi
#endif

#if defined(__UPDATE_RUN_RAM)
#if (defined(CONFIG_LOAD_PMC_ENABLE) && (!CONFIG_PMC_BIN_ALONE))
cat output/text.bin "${p11_bin}" > output/${PROJECT_TYPE}.bin
#else
cat output/text.bin > output/${PROJECT_TYPE}.bin
#endif
#else
#if (defined(CONFIG_LOAD_PMC_ENABLE) && (!CONFIG_PMC_BIN_ALONE))
cat output/text.bin output/data.bin "${p11_bin}" > output/${PROJECT_TYPE}.bin
#else
cat output/text.bin output/data.bin > output/${PROJECT_TYPE}.bin
#endif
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
[ -f output/nor_ota.bin ] && cmd="$cmd 0x7EC2000 output/nor_ota.bin $cmp_cfg ram"; \
[ -f output/lcflash_ota.bin ] && cmd="$cmd 0x7EC2000 output/lcflash_ota.bin $cmp_cfg ram"; \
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
