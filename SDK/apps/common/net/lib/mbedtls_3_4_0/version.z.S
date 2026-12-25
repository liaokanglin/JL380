.section .mbedtls_3_4_0.text.const, "ax"
.global lib_mbedtls_3_4_0_version
lib_mbedtls_3_4_0_version:
.long 345951010 
.asciz "MBEDTLS_3_4_0-@20261218-$16b295a7-$d8775a8"

.section .version.private, "ax"
.asciz "MBEDTLS_3_4_0-jenkins-lvgl临时避归死机问题，后续业聪处理"


.section .net.text, "ax"
.global get_lib_mbedtls_3_4_0_version
.type get_lib_mbedtls_3_4_0_version, @function
get_lib_mbedtls_3_4_0_version:
    r0=lib_mbedtls_3_4_0_version
    rts

