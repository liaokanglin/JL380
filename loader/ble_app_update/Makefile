
# make 编译并下载
# make VERBOSE=1 显示编译详细过程
# make clean 清除编译临时文件
#
# 注意： Linux 下编译方式：
#     1. 从 http://pkgman.jieliapp.com/doc/all 处找到下载链接
#     2. 下载后，解压到 /opt/jieli 目录下，保证
#       /opt/jieli/common/bin/clang 存在（注意目录层次）
#     3. 确认 ulimit -n 的结果足够大（建议大于8096），否则链接可能会因为打开文件太多而失败
#       可以通过 ulimit -n 8096 来设置一个较大的值
#

# 工具路径设置
ifeq ($(OS), Windows_NT)
# Windows 下工具链位置
TOOL_DIR := C:/JL/pi32/bin
CC    := clang.exe
CXX   := clang.exe
LD    := pi32v2-lto-wrapper.exe
AR    := llvm-ar.exe
MKDIR := mkdir_win -p
RM    := rm -rf

SYS_LIB_DIR := C:/JL/pi32/pi32v2-lib/r3
SYS_INC_DIR := C:/JL/pi32/pi32v2-include
EXT_CFLAGS  := # Windows 下不需要 -D__SHELL__
export PATH:=$(TOOL_DIR);$(PATH)

## 后处理脚本
POST_SCRIPT     := cpu/br33/tools/download.bat
RUN_POST_SCRIPT := cpu\br33\tools\download.bat
else
# Linux 下工具链位置
TOOL_DIR := /opt/jieli/pi32v2/bin
CC    := clang
CXX   := clang
LD    := lto-wrapper
AR    := lto-ar
MKDIR := mkdir -p
RM    := rm -rf
export OBJDUMP := $(TOOL_DIR)/objdump
export OBJCOPY := $(TOOL_DIR)/objcopy
export OBJSIZEDUMP := $(TOOL_DIR)/objsizedump

SYS_LIB_DIR := $(TOOL_DIR)/../lib/r3
SYS_INC_DIR := $(TOOL_DIR)/../include
EXT_CFLAGS  := -D__SHELL__ # Linux 下需要这个保证正确处理 download.c
export PATH:=$(TOOL_DIR):$(PATH)

## 后处理脚本
POST_SCRIPT     := cpu/br33/tools/download.sh
RUN_POST_SCRIPT := bash $(POST_SCRIPT)
endif

CC  := $(TOOL_DIR)/$(CC)
CXX := $(TOOL_DIR)/$(CXX)
LD  := $(TOOL_DIR)/$(LD)
AR  := $(TOOL_DIR)/$(AR)
# 输出文件设置
OUT_ELF   := cpu/br33/tools/sdk.elf
OBJ_FILE  := $(OUT_ELF).objs.txt
# 编译路径设置
BUILD_DIR := objs

# 编译参数设置
CFLAGS := \
	-target pi32v2 \
	-mcpu=r3 \
	-integrated-as \
	-flto \
	-fno-common \
	-integrated-as \
	-Oz \
	-g \
	-flto \
	-fallow-pointer-null \
	-fprefer-gnu-section \
	-fms-extensions \
	-W \
	-Werror \
	-Werror-implicit-function-declaration \
	-Wno-unused-parameter \
	-Wno-constant-conversion \
	-Wno-sign-compare \
	-Wno-missing-field-initializers \
	-Wno-self-assign \
	-Wno-pointer-sign \
	-Wno-unused-variable \
	-Wno-unused-function \
	-Wno-unused-value \
	-Wno-ignored-qualifiers \
	-Wno-incompatible-pointer-types-discards-qualifiers \
	-Wno-implicit-function-declaration \
	-Wno-format \
	-Wno-int-conversion \


# C++额外的编译参数
CXXFLAGS :=


# 宏定义
DEFINES := \
	-DSUPPORT_MS_EXTENSIONS \
	-D__SHELL__ \
	-D__HOST_OS_LINUX__ \
	-DCONFIG_RELEASE_ENABLE \
	-DFPGA_BR33_COMPILE_DEBUG \
	-DEXT_RAM_BOOT \
	-DUBOOT_BT_LITE \
	-DBREDR_SDK_CODE \
	-DCONFIG_CPU_BR33 \
	-DUSB_HW_20 \
	-DUSB_EP_PROTECT=0 \
	-DCONFIG_SOFT_BASEBAND_ENABLE \
	-DCONFIG_BLE_SOFT_BASEBAND_ENABLE \
	-DCONFIG_CMAC_SCH_INCMAC \
	-DCONFIG_CMAC_LOW_POWER_INCMAC \
	-DCONFIG_NEW_BREDR_ENABLE \
	-DCONFIG_NEW_MODEM_ENABLE \
	-DCONFIG_NEW_TWS_FORWARD_ENABLE \
	-DCONFIG_UCOS_ENABLE \
	-DCONFIG_EQ_SUPPORT_ASYNC \
	-DEQ_CORE_V1 \
	-DCONFIG_AAC_CODEC_FFT_USE_MUTEX \
	-DCONFIG_MMU_ENABLE \
	-DCONFIG_OS_IN_MASKROM \
	-DCONFIG_SBC_CODEC_HW \
	-DCONFIG_MSBC_CODEC_HW \
	-DCONFIG_AEC_M=256 \
	-DCONFIG_AUDIO_ONCHIP \
	-DCONFIG_MEDIA_NEW_ENABLE \
	-DCONFIG_SUPPORT_EX_TWS_ADJUST \
	-D__GCC_PI32V2__ \
	-DCONFIG_NEW_ECC_ENABLE \
	-DCPU_CORE_NUM=2 \
	-DROM_SECURE_BOOT \
	-D__UART_VENDOR_UPGRADE \
	-D__USE_MASK_API__ \
	-D__SUPPORT_NAND_FLASH \
	-D__SUPPORT_NAND_FLASH_FTL \
	-D__FLASH_PARAMS_V3_WP \
	-D__DEBUG \
	-DOTA_P11_BIN=\"p11_code_ble_app_debug.bin\" \
	-DP11_SIZE=34804 \
	-DCONFIG_PMC_MMAP_Q32F \
	-D__FLASH_SUPPORT_4BIT_MODE \
	-D__SUPPORT_OUTSIDE_FLASH \
	-DCONFIG_BTCTRLE_V2_ENABLE \
	-DBLE_GATT_UPDATA_MODULE_CONTROL \
	-DCONFIG_BT_NAME=\"BR33_BLE_UPDATE\" \
	-DOTA_LOADER_SEC_DEAL=0 \
	-DCONFIG_LOAD_PMC_ENABLE \
	-DCONFIG_PMC_BIN_ALONE=0 \
	-D__APP_OTA \
	-DCONFIG_POFF_ENABLE=0 \
	-DCONFIG_PDOWN_ENABLE=0 \
	-D__UPDATE_RUN_RAM \
	-DNO_SEC_OTA_MODULE \
	-D__USB_ENABLE=1 \


DEFINES += $(EXT_CFLAGS) # 额外的一些定义

# 头文件搜索路径
INCLUDES := \
	-Iapps/ota/include \
	-Iapps/common/device \
	-Iinterface/system \
	-Iinterface/system/os \
	-Iinterface/system/jlfs \
	-Iinterface/system/lz4 \
	-Iinterface/system/generic \
	-Iinterface/system/device \
	-Iinterface/system/crypto \
	-Iinterface/system/fatfs_lite \
	-Iinterface/driver/cpu \
	-Iinterface/driver/cpu/br33 \
	-Iinterface/driver/cpu/br33/periph \
	-Iinterface/driver/cpu/br33/hal \
	-Iinterface/driver/cpu/br33/eva_hal \
	-Iinterface/driver/device \
	-Iinterface/driver/device/periph \
	-Iinterface/driver/device/norflash \
	-Iinterface/driver/device/nandflash \
	-Iinterface/driver/device/sdmmc \
	-Iinterface/driver/device/eeprom \
	-Iinterface/update \
	-Iapps/ota \
	-Iapps/ota/include/cpu/br33 \
	-Iinterface \
	-Iinterface/btctrler_v2 \
	-Iinterface/btctrler_v2/port/br33 \
	-Iinterface/jl_rcsp \
	-I$(SYS_INC_DIR) \


# 需要编译的 .c 文件
c_SRC_FILES := \
	apps/common/device/usb/device/cdc.c \
	apps/common/device/usb/device/custom_hid.c \
	apps/common/device/usb/device/descriptor.c \
	apps/common/device/usb/device/usb_config.c \
	apps/common/device/usb/device/usb_device.c \
	apps/common/device/usb/device/user_setup.c \
	apps/common/device/usb/device/webusb.c \
	apps/common/device/usb/host/usb_bulk_transfer.c \
	apps/common/device/usb/host/usb_ctrl_transfer.c \
	apps/common/device/usb/host/usb_host.c \
	apps/common/device/usb/host/usb_storage.c \
	apps/common/device/usb/usb_epbuf_manager.c \
	apps/common/device/usb/usb_host_config.c \
	apps/common/log/debug_uart.c \
	apps/common/log/log_config.c \
	apps/ota/src/common/custom_cfg.c \
	apps/ota/src/common/misc.c \
	apps/ota/src/common/msg.c \
	apps/ota/src/common/my_malloc.c \
	apps/ota/src/common/rcsp/rcsp_auth.c \
	apps/ota/src/common/rcsp/rcsp_control.c \
	apps/ota/src/common/sys_timer.c \
	apps/ota/src/common/version.c \
	apps/ota/src/exception_handle.c \
	apps/ota/src/le_module/le_server_moudle.c \
	apps/ota/src/lib_btctrler_config.c \
	apps/ota/src/lib_system_config.c \
	apps/ota/src/loader_main.c \
	apps/ota/src/ota_loader_test.c \
	apps/ota/src/update/app_update/app_update.c \
	apps/ota/src/update/update_main.c \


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
LFLAGS := \
	--plugin-opt=-pi32v2-always-use-itblock=false \
	--plugin-opt=-enable-ipra=true \
	--plugin-opt=-pi32v2-merge-max-offset=4096 \
	--plugin-opt=-pi32v2-enable-simd=true \
	--plugin-opt=mcpu=r3v2 \
	--plugin-opt=-global-merge-on-const \
	--plugin-opt=-inline-threshold=5 \
	--plugin-opt=-inline-max-allocated-size=32 \
	--plugin-opt=-inline-normal-into-special-section=true \
	--plugin-opt=-dont-used-symbol-list=malloc,free,putchar,puts,printf,vsnprintf,snprintf,vprintf,sprintf \
	--plugin-opt=save-temps \
	--plugin-opt=-pi32v2-enable-rep-memop \
	--plugin-opt=-warn-stack-size=256 \
	--sort-common \
	--dont-complain-call-overflow \
	--gc-sections \
	--start-group \
	apps/ota/liba/br33_bsp.a \
	lib/private_liba/jl_sm_br33.a \
	--end-group \
	-Tcpu/br33/sdk.ld \
	-M=cpu/br33/tools/sdk.map \
	--plugin-opt=mcpu=r3 \
	--plugin-opt=-mattr=+fprev1 \


LIBPATHS := \
	-L$(SYS_LIB_DIR) \


LIBS := \
	$(SYS_LIB_DIR)/libm.a \
	$(SYS_LIB_DIR)/libc.a \
	$(SYS_LIB_DIR)/libm.a \
	$(SYS_LIB_DIR)/libcompiler-rt.a \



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


VERBOSE ?= 0
ifeq ($(VERBOSE), 1)
QUITE :=
else
QUITE := @
endif

# 一些旧的 make 不支持 file 函数，需要 make 的时候指定 LINK_AT=0 make
LINK_AT ?= 1

# 表示下面的不是一个文件的名字，无论是否存在 all, clean, pre_build 这样的文件
# 还是要执行命令
# see: https://www.gnu.org/software/make/manual/html_node/Phony-Targets.html
.PHONY: all clean pre_build

# 不要使用 make 预设置的规则
# see: https://www.gnu.org/software/make/manual/html_node/Suffix-Rules.html
.SUFFIXES:

all: pre_build $(OUT_ELF)
	$(info +POST-BUILD)
	$(QUITE) $(RUN_POST_SCRIPT) sdk

pre_build:
	$(info +PRE-BUILD)
	$(QUITE) $(CC) $(CFLAGS) $(DEFINES) $(INCLUDES) -D__LD__ -E -P cpu/br33/sdk_ld.c -o cpu/br33/sdk.ld
	$(QUITE) $(CC) $(CFLAGS) $(DEFINES) $(INCLUDES) -D__LD__ -E -P cpu/br33/tools/download.c -o cpu/br33/tools/download.sh

clean:
	$(QUITE) $(RM) $(OUT_ELF)
	$(QUITE) $(RM) $(BUILD_DIR)



ifeq ($(LINK_AT), 1)
$(OUT_ELF): $(OBJS)
	$(info +LINK $@)
	$(shell $(MKDIR) $(@D))
	$(file >$(OBJ_FILE), $(OBJS))
	$(QUITE) $(LD) -o $(OUT_ELF) @$(OBJ_FILE) $(LFLAGS) $(LIBPATHS) $(LIBS)
else
$(OUT_ELF): $(OBJS)
	$(info +LINK $@)
	$(shell $(MKDIR) $(@D))
	$(QUITE) $(LD) -o $(OUT_ELF) $(OBJS) $(LFLAGS) $(LIBPATHS) $(LIBS)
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
