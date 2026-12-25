# 需要编译的 .c 文件
c_SRC_FILES := \
	3rdparty/everest/library/Hacl_Curve25519_joined.c \
	3rdparty/everest/library/everest.c \
	3rdparty/everest/library/x25519.c \
	library/aes.c \
	library/aesce.c \
	library/aesni.c \
	library/aria.c \
	library/asn1parse.c \
	library/asn1write.c \
	library/base64.c \
	library/bignum.c \
	library/bignum_core.c \
	library/bignum_mod.c \
	library/bignum_mod_raw.c \
	library/camellia.c \
	library/ccm.c \
	library/chacha20.c \
	library/chachapoly.c \
	library/cipher.c \
	library/cipher_wrap.c \
	library/cmac.c \
	library/constant_time.c \
	library/ctr_drbg.c \
	library/debug.c \
	library/des.c \
	library/dhm.c \
	library/ecdh.c \
	library/ecdsa.c \
	library/ecjpake.c \
	library/ecp.c \
	library/ecp_curves.c \
	library/entropy.c \
	library/entropy_poll.c \
	library/gcm.c \
	library/hash_info.c \
	library/hkdf.c \
	library/hmac_drbg.c \
	library/lmots.c \
	library/lms.c \
	library/md.c \
	library/md5.c \
	library/memory_buffer_alloc.c \
	library/mps_reader.c \
	library/mps_trace.c \
	library/net_sockets.c \
	library/nist_kw.c \
	library/oid.c \
	library/padlock.c \
	library/pem.c \
	library/pk.c \
	library/pk_wrap.c \
	library/pkcs12.c \
	library/pkcs5.c \
	library/pkcs7.c \
	library/pkparse.c \
	library/pkwrite.c \
	library/platform.c \
	library/platform_util.c \
	library/poly1305.c \
	library/psa_crypto.c \
	library/psa_crypto_aead.c \
	library/psa_crypto_cipher.c \
	library/psa_crypto_client.c \
	library/psa_crypto_ecp.c \
	library/psa_crypto_hash.c \
	library/psa_crypto_mac.c \
	library/psa_crypto_pake.c \
	library/psa_crypto_rsa.c \
	library/psa_crypto_se.c \
	library/psa_crypto_slot_management.c \
	library/psa_crypto_storage.c \
	library/psa_its_file.c \
	library/psa_util.c \
	library/ripemd160.c \
	library/rsa.c \
	library/rsa_alt_helpers.c \
	library/sha1.c \
	library/sha256.c \
	library/sha512.c \
	library/ssl_cache.c \
	library/ssl_ciphersuites.c \
	library/ssl_client.c \
	library/ssl_cookie.c \
	library/ssl_debug_helpers.c \
	library/ssl_msg.c \
	library/ssl_ticket.c \
	library/ssl_tls.c \
	library/ssl_tls12_client.c \
	library/ssl_tls12_server.c \
	library/ssl_tls13_client.c \
	library/ssl_tls13_generic.c \
	library/ssl_tls13_keys.c \
	library/ssl_tls13_server.c \
	library/threading.c \
	library/timing.c \
	library/version.c \
	library/x509.c \
	library/x509_create.c \
	library/x509_crl.c \
	library/x509_crt.c \
	library/x509_csr.c \
	library/x509write_crt.c \
	library/x509write_csr.c \
	port/aes_alt.c \
	port/dirent.c \
	port/sha1_alt.c \
	port/sha256_alt.c \
	tests/src/certs.c \


# 需要编译的 .S 文件
S_SRC_FILES :=


# 需要编译的 .s 文件
s_SRC_FILES :=


# 需要编译的 .cpp 文件
cpp_SRC_FILES :=


# 需要编译的 .cc 文件
cc_SRC_FILES :=


# 需要编译的 .cxx 文件
cxx_SRC_FILES :=


# 链接参数

c_OBJS    := $(c_SRC_FILES:%.c=%.c.o)
S_OBJS    := $(S_SRC_FILES:%.S=%.S.o)
s_OBJS    := $(s_SRC_FILES:%.s=%.s.o)
cpp_OBJS  := $(cpp_SRC_FILES:%.cpp=%.cpp.o)
cxx_OBJS  := $(cxx_SRC_FILES:%.cxx=%.cxx.o)
cc_OBJS   := $(cc_SRC_FILES:%.cc=%.cc.o)

OBJS      := $(c_OBJS) $(S_OBJS) $(s_OBJS) $(cpp_OBJS) $(cxx_OBJS) $(cc_OBJS)
DEP_FILES := $(OBJS:%.o=%.d)


OBJS      := $(addprefix $(BUILD_DIR)/, $(OBJS))
DEP_FILES := $(addprefix $(BUILD_DIR)/, $(DEP_FILES))


# 表示下面的不是一个文件的名字，无论是否存在 all, clean, pre_build 这样的文件
# 还是要执行命令
# see: https://www.gnu.org/software/make/manual/html_node/Phony-Targets.html
.PHONY: all clean pre_build

# 不要使用 make 预设置的规则
# see: https://www.gnu.org/software/make/manual/html_node/Suffix-Rules.html
.SUFFIXES:

all: pre_build $(OUT_ELF)
	$(info +POST-BUILD)

pre_build:
	$(info +PRE-BUILD)

ifeq ($(LINK_AT), 1)
$(OUT_ELF): $(OBJS)
	$(info +AR $@)
	$(shell $(MKDIR) $(@D))
	$(file >$(OBJ_FILE), $(OBJS))
	$(QUITE) $(AR) rs $(OUT_ELF) @$(OBJ_FILE)
else
$(OUT_ELF): $(OBJS)
	$(info +AR $@)
	$(shell $(MKDIR) $(@D))
	$(QUITE) $(AR) rs $(OUT_ELF) $(OBJS)
endif


$(BUILD_DIR)/%.c.o : %.c
	$(info +CC $<)
	$(QUITE) $(MKDIR) $(@D)
	$(QUITE) $(CC) $(CFLAGS) $(DEFINES) $(INCLUDES) -MMD -MF $(@:.o=.d) -c $< -o $@

$(BUILD_DIR)/%.S.o : %.S
	$(info +AS $<)
	$(QUITE) $(MKDIR) $(@D)
	$(QUITE) $(CC) $(CFLAGS) $(DEFINES) $(INCLUDES) -MMD -MF $(@:.o=.d) -c $< -o $@

$(BUILD_DIR)/%.s.o : %.s
	$(info +AS $<)
	$(QUITE) $(MKDIR) $(@D)
	$(QUITE) $(CC) $(CFLAGS) $(DEFINES) $(INCLUDES) -MMD -MF $(@:.o=.d) -c $< -o $@

$(BUILD_DIR)/%.cpp.o : %.cpp
	$(info +CXX $<)
	$(QUITE) $(MKDIR) $(@D)
	$(QUITE) $(CXX) $(CXXFLAGS) $(CFLAGS) $(DEFINES) $(INCLUDES) -MMD -MF $(@:.o=.d) -c $< -o $@

$(BUILD_DIR)/%.cxx.o : %.cxx
	$(info +CXX $<)
	$(QUITE) $(MKDIR) $(@D)
	$(QUITE) $(CXX) $(CXXFLAGS) $(CFLAGS) $(DEFINES) $(INCLUDES) -MMD -MF $(@:.o=.d) -c $< -o $@

$(BUILD_DIR)/%.cc.o : %.cc
	$(info +CXX $<)
	$(QUITE) $(MKDIR) $(@D)
	$(QUITE) $(CXX) $(CXXFLAGS) $(CFLAGS) $(DEFINES) $(INCLUDES) -MMD -MF $(@:.o=.d) -c $< -o $@

-include $(DEP_FILES)
