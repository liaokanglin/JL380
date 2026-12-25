@echo off
setlocal
cd /d "%~dp0..\..\..\..\.."
set CC=C:\JL\pi32\bin\clang.exe
set CXX=C:\JL\pi32\bin\clang.exe
set AR=C:\JL\pi32\bin\pi32v2-lto-ar.exe
set LIB=cpu\br33\liba\mbedtls_3_4_0.a
set RSP=%~dp0mbedtls_3_4_0_flags_win.rsp

del /q "%LIB%" 2>nul

if not exist "cpu\br33\liba" mkdir "cpu\br33\liba"
if not exist "obj\mbedtls_3_4_0" mkdir "obj\mbedtls_3_4_0"
if not exist "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library" mkdir "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library"
if not exist "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library" mkdir "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library"
if not exist "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\port" mkdir "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\port"
if not exist "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\tests\src" mkdir "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\tests\src"

"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library\Hacl_Curve25519_joined.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library\Hacl_Curve25519_joined.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library\everest.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library\everest.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library\x25519.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library\x25519.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\aes.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\aes.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\aesce.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\aesce.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\aesni.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\aesni.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\aria.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\aria.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\asn1parse.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\asn1parse.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\asn1write.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\asn1write.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\base64.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\base64.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\bignum.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\bignum.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\bignum_core.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\bignum_core.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\bignum_mod.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\bignum_mod.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\bignum_mod_raw.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\bignum_mod_raw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\camellia.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\camellia.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ccm.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ccm.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\chacha20.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\chacha20.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\chachapoly.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\chachapoly.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\cipher.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\cipher.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\cipher_wrap.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\cipher_wrap.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\cmac.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\cmac.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\constant_time.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\constant_time.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ctr_drbg.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ctr_drbg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\debug.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\debug.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\des.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\des.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\dhm.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\dhm.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ecdh.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ecdh.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ecdsa.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ecdsa.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ecjpake.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ecjpake.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ecp.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ecp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ecp_curves.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ecp_curves.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\entropy.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\entropy.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\entropy_poll.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\entropy_poll.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\gcm.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\gcm.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\hash_info.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\hash_info.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\hkdf.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\hkdf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\hmac_drbg.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\hmac_drbg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\lmots.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\lmots.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\lms.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\lms.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\md.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\md.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\md5.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\md5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\memory_buffer_alloc.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\memory_buffer_alloc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\mps_reader.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\mps_reader.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\mps_trace.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\mps_trace.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\net_sockets.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\net_sockets.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\nist_kw.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\nist_kw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\oid.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\oid.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\padlock.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\padlock.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\pem.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pem.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\pk.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pk.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\pk_wrap.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pk_wrap.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\pkcs12.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pkcs12.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\pkcs5.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pkcs5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\pkcs7.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pkcs7.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\pkparse.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pkparse.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\pkwrite.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pkwrite.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\platform.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\platform.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\platform_util.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\platform_util.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\poly1305.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\poly1305.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_aead.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_aead.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_cipher.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_cipher.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_client.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_client.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_ecp.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_ecp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_hash.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_hash.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_mac.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_mac.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_pake.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_pake.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_rsa.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_rsa.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_se.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_se.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_slot_management.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_slot_management.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_storage.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_storage.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_its_file.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_its_file.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\psa_util.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_util.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ripemd160.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ripemd160.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\rsa.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\rsa.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\rsa_alt_helpers.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\rsa_alt_helpers.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\sha1.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\sha1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\sha256.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\sha256.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\sha512.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\sha512.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_cache.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_cache.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_ciphersuites.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_ciphersuites.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_client.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_client.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_cookie.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_cookie.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_debug_helpers.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_debug_helpers.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_msg.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_msg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_ticket.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_ticket.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls12_client.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls12_client.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls12_server.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls12_server.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_client.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_client.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_generic.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_generic.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_keys.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_keys.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_server.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_server.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\threading.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\threading.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\timing.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\timing.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\version.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\version.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\x509.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\x509_create.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509_create.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\x509_crl.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509_crl.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\x509_crt.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509_crt.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\x509_csr.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509_csr.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\x509write_crt.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509write_crt.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\library\x509write_csr.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509write_csr.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\port\aes_alt.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\port\aes_alt.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\port\dirent.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\port\dirent.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\port\sha1_alt.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\port\sha1_alt.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\port\sha256_alt.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\port\sha256_alt.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\mbedtls_3_4_0\tests\src\certs.c" -o "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\tests\src\certs.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -D__ASSEMBLY__ -c "apps\common\net\lib\mbedtls_3_4_0\version.z.S" -o "obj\mbedtls_3_4_0\version.z.o"
if errorlevel 1 goto :failed

"%AR%" -r "%LIB%" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library\Hacl_Curve25519_joined.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library\everest.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\3rdparty\everest\library\x25519.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\aes.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\aesce.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\aesni.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\aria.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\asn1parse.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\asn1write.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\base64.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\bignum.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\bignum_core.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\bignum_mod.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\bignum_mod_raw.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\camellia.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ccm.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\chacha20.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\chachapoly.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\cipher.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\cipher_wrap.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\cmac.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\constant_time.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ctr_drbg.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\debug.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\des.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\dhm.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ecdh.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ecdsa.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ecjpake.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ecp.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ecp_curves.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\entropy.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\entropy_poll.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\gcm.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\hash_info.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\hkdf.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\hmac_drbg.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\lmots.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\lms.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\md.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\md5.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\memory_buffer_alloc.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\mps_reader.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\mps_trace.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\net_sockets.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\nist_kw.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\oid.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\padlock.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pem.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pk.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pk_wrap.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pkcs12.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pkcs5.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pkcs7.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pkparse.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\pkwrite.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\platform.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\platform_util.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\poly1305.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_aead.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_cipher.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_client.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_ecp.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_hash.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_mac.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_pake.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_rsa.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_se.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_slot_management.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_crypto_storage.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_its_file.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\psa_util.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ripemd160.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\rsa.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\rsa_alt_helpers.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\sha1.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\sha256.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\sha512.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_cache.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_ciphersuites.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_client.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_cookie.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_debug_helpers.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_msg.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_ticket.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls12_client.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls12_server.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_client.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_generic.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_keys.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\ssl_tls13_server.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\threading.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\timing.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\version.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509_create.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509_crl.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509_crt.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509_csr.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509write_crt.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\library\x509write_csr.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\port\aes_alt.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\port\dirent.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\port\sha1_alt.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\port\sha256_alt.c.o" "obj\mbedtls_3_4_0\apps\common\net\lib\mbedtls_3_4_0\tests\src\certs.c.o" "obj\mbedtls_3_4_0\version.z.o"
if errorlevel 1 goto :failed
"%AR%" -s "%LIB%"
if errorlevel 1 goto :failed

echo Library rebuilt: "%LIB%"
exit /b 0
:failed
echo ERROR: library build failed.
exit /b 1
