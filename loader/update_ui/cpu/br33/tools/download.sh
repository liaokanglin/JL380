



##!/bin/sh

${OBJDUMP} -D -address-mask=0xfffffff -print-imm-hex -print-dbg -mcpu=r3 $1.elf > $1.lst
${OBJCOPY} -O binary -j .text $1.elf text.bin
${OBJCOPY} -O binary -j .data $1.elf data.bin
${OBJCOPY} -O binary -j .data_code $1.elf data_code.bin

${OBJDUMP} -section-headers -address-mask=0x7ffffff $1.elf > segment_list.txt
${OBJSIZEDUMP} -lite -skip-zero -enable-dbg-info $1.elf | sort -k 1 > symbol_tbl.txt


cat segment_list.txt

/opt/utils/report_segment_usage --sdk_path ${ROOT} --tbl_file symbol_tbl.txt --seg_file segment_list.txt --map_file $1.map --module_depth "{\"apps\":1,\"lib\":2,\"[lib]\":2}"






cat text.bin data.bin data_code.bin > user_api.bin
files="user_api.bin"



host-client -project ${NICKNAME}$2 -f ${files} $1.elf
