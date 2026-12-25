#!/bin/sh
# 由 tools/export_src_lib.py 生成,用于在导出包内做干净环境自检。
set -e
SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
cd "$SCRIPT_DIR/../../../../.."
CC="${CC:-/opt/reltool/pi32v2/bin/clang}"
CXX="${CXX:-/opt/reltool/pi32v2/bin/clang}"
AR="${AR:-/opt/pi32v2/bin/lto-ar}"
LIB="cpu/br33/liba/mbedtls_3_4_0.a"
RSP="$SCRIPT_DIR/mbedtls_3_4_0_flags.rsp"

mkdir -p "$(dirname "cpu/br33/liba/mbedtls_3_4_0.a")"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/Hacl_Curve25519_joined.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/Hacl_Curve25519_joined.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/Hacl_Curve25519_joined.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/everest.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/everest.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/everest.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/x25519.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/x25519.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/x25519.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aes.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/aes.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aes.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aesce.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/aesce.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aesce.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aesni.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/aesni.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aesni.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aria.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/aria.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aria.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/asn1parse.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/asn1parse.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/asn1parse.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/asn1write.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/asn1write.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/asn1write.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/base64.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/base64.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/base64.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/bignum.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum_core.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/bignum_core.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum_core.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum_mod.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/bignum_mod.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum_mod.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum_mod_raw.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/bignum_mod_raw.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum_mod_raw.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/camellia.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/camellia.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/camellia.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ccm.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ccm.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ccm.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/chacha20.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/chacha20.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/chacha20.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/chachapoly.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/chachapoly.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/chachapoly.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/cipher.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/cipher.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/cipher.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/cipher_wrap.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/cipher_wrap.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/cipher_wrap.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/cmac.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/cmac.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/cmac.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/constant_time.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/constant_time.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/constant_time.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ctr_drbg.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ctr_drbg.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ctr_drbg.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/debug.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/debug.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/debug.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/des.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/des.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/des.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/dhm.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/dhm.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/dhm.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecdh.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ecdh.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecdh.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecdsa.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ecdsa.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecdsa.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecjpake.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ecjpake.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecjpake.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ecp.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecp.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecp_curves.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ecp_curves.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecp_curves.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/entropy.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/entropy.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/entropy.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/entropy_poll.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/entropy_poll.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/entropy_poll.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/gcm.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/gcm.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/gcm.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/hash_info.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/hash_info.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/hash_info.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/hkdf.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/hkdf.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/hkdf.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/hmac_drbg.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/hmac_drbg.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/hmac_drbg.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/lmots.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/lmots.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/lmots.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/lms.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/lms.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/lms.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/md.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/md.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/md.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/md5.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/md5.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/md5.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/memory_buffer_alloc.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/memory_buffer_alloc.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/memory_buffer_alloc.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/mps_reader.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/mps_reader.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/mps_reader.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/mps_trace.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/mps_trace.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/mps_trace.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/net_sockets.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/net_sockets.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/net_sockets.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/nist_kw.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/nist_kw.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/nist_kw.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/oid.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/oid.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/oid.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/padlock.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/padlock.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/padlock.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pem.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/pem.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pem.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pk.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/pk.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pk.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pk_wrap.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/pk_wrap.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pk_wrap.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkcs12.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/pkcs12.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkcs12.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkcs5.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/pkcs5.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkcs5.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkcs7.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/pkcs7.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkcs7.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkparse.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/pkparse.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkparse.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkwrite.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/pkwrite.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkwrite.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/platform.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/platform.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/platform.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/platform_util.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/platform_util.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/platform_util.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/poly1305.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/poly1305.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/poly1305.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_aead.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_aead.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_aead.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_cipher.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_cipher.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_cipher.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_client.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_client.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_client.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_ecp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_ecp.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_ecp.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_hash.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_hash.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_hash.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_mac.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_mac.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_mac.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_pake.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_pake.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_pake.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_rsa.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_rsa.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_rsa.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_se.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_se.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_se.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_slot_management.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_slot_management.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_slot_management.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_storage.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_storage.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_storage.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_its_file.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_its_file.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_its_file.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_util.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/psa_util.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_util.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ripemd160.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ripemd160.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ripemd160.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/rsa.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/rsa.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/rsa.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/rsa_alt_helpers.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/rsa_alt_helpers.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/rsa_alt_helpers.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/sha1.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/sha1.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/sha1.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/sha256.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/sha256.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/sha256.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/sha512.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/sha512.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/sha512.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_cache.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_cache.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_cache.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_ciphersuites.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_ciphersuites.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_ciphersuites.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_client.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_client.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_client.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_cookie.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_cookie.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_cookie.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_debug_helpers.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_debug_helpers.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_debug_helpers.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_msg.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_msg.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_msg.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_ticket.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_ticket.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_ticket.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls12_client.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls12_client.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls12_client.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls12_server.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls12_server.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls12_server.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_client.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_client.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_client.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_generic.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_generic.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_generic.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_keys.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_keys.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_keys.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_server.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_server.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_server.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/threading.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/threading.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/threading.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/timing.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/timing.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/timing.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/version.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/version.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/version.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/x509.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_create.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/x509_create.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_create.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_crl.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/x509_crl.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_crl.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_crt.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/x509_crt.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_crt.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_csr.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/x509_csr.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_csr.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509write_crt.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/x509write_crt.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509write_crt.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509write_csr.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/library/x509write_csr.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509write_csr.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/aes_alt.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/port/aes_alt.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/aes_alt.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/dirent.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/port/dirent.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/dirent.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/sha1_alt.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/port/sha1_alt.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/sha1_alt.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/sha256_alt.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/port/sha256_alt.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/sha256_alt.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/tests/src/certs.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/mbedtls_3_4_0/tests/src/certs.c" -o "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/tests/src/certs.c.o"
mkdir -p "$(dirname "obj/mbedtls_3_4_0/version.z.o")"
"$CC" @"$RSP" -D__ASSEMBLY__ -c "apps/common/net/lib/mbedtls_3_4_0/version.z.S" -o "obj/mbedtls_3_4_0/version.z.o"

: > mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/Hacl_Curve25519_joined.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/everest.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/3rdparty/everest/library/x25519.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aes.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aesce.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aesni.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/aria.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/asn1parse.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/asn1write.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/base64.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum_core.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum_mod.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/bignum_mod_raw.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/camellia.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ccm.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/chacha20.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/chachapoly.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/cipher.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/cipher_wrap.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/cmac.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/constant_time.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ctr_drbg.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/debug.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/des.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/dhm.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecdh.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecdsa.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecjpake.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecp.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ecp_curves.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/entropy.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/entropy_poll.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/gcm.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/hash_info.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/hkdf.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/hmac_drbg.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/lmots.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/lms.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/md.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/md5.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/memory_buffer_alloc.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/mps_reader.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/mps_trace.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/net_sockets.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/nist_kw.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/oid.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/padlock.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pem.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pk.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pk_wrap.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkcs12.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkcs5.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkcs7.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkparse.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/pkwrite.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/platform.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/platform_util.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/poly1305.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_aead.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_cipher.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_client.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_ecp.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_hash.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_mac.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_pake.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_rsa.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_se.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_slot_management.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_crypto_storage.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_its_file.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/psa_util.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ripemd160.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/rsa.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/rsa_alt_helpers.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/sha1.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/sha256.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/sha512.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_cache.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_ciphersuites.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_client.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_cookie.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_debug_helpers.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_msg.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_ticket.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls12_client.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls12_server.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_client.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_generic.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_keys.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/ssl_tls13_server.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/threading.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/timing.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/version.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_create.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_crl.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_crt.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509_csr.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509write_crt.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/library/x509write_csr.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/aes_alt.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/dirent.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/sha1_alt.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/port/sha256_alt.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/apps/common/net/lib/mbedtls_3_4_0/tests/src/certs.c.o" >> mbedtls_3_4_0_objs.rsp
echo "obj/mbedtls_3_4_0/version.z.o" >> mbedtls_3_4_0_objs.rsp
rm -f "$LIB"
"$AR" -r -s "$LIB" @mbedtls_3_4_0_objs.rsp
rm -f mbedtls_3_4_0_objs.rsp
echo "Library rebuilt: $LIB"
