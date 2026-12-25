# 需要编译的 .c 文件
c_SRC_FILES := \
	apps/cdp/cdp_server.c \
	apps/ctp/ctp_client.c \
	apps/ctp/ctp_clinent.c \
	apps/ctp/ctp_server.c \
	apps/dhcp_srv/dhcp_srv.c \
	apps/ntp/ntp.c \
	apps/ntp/time.c \
	apps/sock_api/sock_api.c \
	src/api/api_lib.c \
	src/api/api_msg.c \
	src/api/err.c \
	src/api/if_api.c \
	src/api/netbuf.c \
	src/api/netdb.c \
	src/api/netifapi.c \
	src/api/sockets.c \
	src/api/tcpip.c \
	src/core/altcp.c \
	src/core/altcp_alloc.c \
	src/core/altcp_tcp.c \
	src/core/def.c \
	src/core/dns.c \
	src/core/inet_chksum.c \
	src/core/init.c \
	src/core/ip.c \
	src/core/ipv4/acd.c \
	src/core/ipv4/autoip.c \
	src/core/ipv4/dhcp.c \
	src/core/ipv4/etharp.c \
	src/core/ipv4/icmp.c \
	src/core/ipv4/igmp.c \
	src/core/ipv4/ip4.c \
	src/core/ipv4/ip4_addr.c \
	src/core/ipv4/ip4_frag.c \
	src/core/ipv6/dhcp6.c \
	src/core/ipv6/ethip6.c \
	src/core/ipv6/icmp6.c \
	src/core/ipv6/inet6.c \
	src/core/ipv6/ip6.c \
	src/core/ipv6/ip6_addr.c \
	src/core/ipv6/ip6_frag.c \
	src/core/ipv6/mld6.c \
	src/core/ipv6/nd6.c \
	src/core/mem.c \
	src/core/memp.c \
	src/core/memp_config_default.c \
	src/core/netif.c \
	src/core/pbuf.c \
	src/core/raw.c \
	src/core/stats.c \
	src/core/sys.c \
	src/core/tcp.c \
	src/core/tcp_in.c \
	src/core/tcp_out.c \
	src/core/timeouts.c \
	src/core/udp.c \
	src/netif/bridgeif.c \
	src/netif/bridgeif_fdb.c \
	src/netif/ethernet.c \
	src/netif/lowpan6.c \
	src/netif/lowpan6_ble.c \
	src/netif/lowpan6_common.c \
	src/netif/ppp/auth.c \
	src/netif/ppp/ccp.c \
	src/netif/ppp/chap-md5.c \
	src/netif/ppp/chap-new.c \
	src/netif/ppp/chap_ms.c \
	src/netif/ppp/demand.c \
	src/netif/ppp/eap.c \
	src/netif/ppp/ecp.c \
	src/netif/ppp/eui64.c \
	src/netif/ppp/fsm.c \
	src/netif/ppp/ipcp.c \
	src/netif/ppp/ipv6cp.c \
	src/netif/ppp/lcp.c \
	src/netif/ppp/magic.c \
	src/netif/ppp/mppe.c \
	src/netif/ppp/multilink.c \
	src/netif/ppp/polarssl/arc4.c \
	src/netif/ppp/polarssl/des.c \
	src/netif/ppp/polarssl/md4.c \
	src/netif/ppp/polarssl/md5.c \
	src/netif/ppp/polarssl/sha1.c \
	src/netif/ppp/ppp.c \
	src/netif/ppp/pppapi.c \
	src/netif/ppp/pppcrypt.c \
	src/netif/ppp/pppoe.c \
	src/netif/ppp/pppol2tp.c \
	src/netif/ppp/pppos.c \
	src/netif/ppp/upap.c \
	src/netif/ppp/utils.c \
	src/netif/ppp/vj.c \
	src/netif/slipif.c \
	src/netif/zepif.c \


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
