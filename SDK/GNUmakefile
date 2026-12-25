# 总的 Makefile，用于调用目录下各个子工程对应的 Makefile
# 注意： Linux 下编译方式：
# 1. 从 http://pkgman.jieliapp.com/doc/all 处找到下载链接
# 2. 下载后，解压到 /opt/jieli 目录下，保证
#   /opt/jieli/common/bin/clang 存在（注意目录层次）
# 3. 确认 ulimit -n 的结果足够大（建议大于8096），否则链接可能会因为打开文件太多而失败
#   可以通过 ulimit -n 8096 来设置一个较大的值
# 支持的目标
# make            (默认只编译主工程 jl380n)
# make jl380n
# make lvgl_v9
# make mbedtls_3_4_0
# make lwip_2_2_0
# make all        (编译全部工程，模块在前，主工程最后)
# make clean      (默认只清理主工程 jl380n)
# make clean_all  (清理全部工程)

.PHONY: all clean jl380n lvgl_v9 mbedtls_3_4_0 lwip_2_2_0 clean_jl380n clean_lvgl_v9 clean_mbedtls_3_4_0 clean_lwip_2_2_0 clean_all

.DEFAULT_GOAL := jl380n

all: lvgl_v9 mbedtls_3_4_0 lwip_2_2_0 jl380n
	@echo +ALL DONE

ifneq ($(filter all,$(MAKECMDGOALS)),)
jl380n: lvgl_v9 mbedtls_3_4_0 lwip_2_2_0
endif

clean: clean_jl380n
	@echo +CLEAN DONE

clean_all: clean_jl380n clean_lvgl_v9 clean_mbedtls_3_4_0 clean_lwip_2_2_0
	@echo +CLEAN ALL DONE

jl380n:
	$(MAKE) -C . -f Makefile.jl380n

clean_jl380n:
	$(MAKE) -C . -f Makefile.jl380n clean

lvgl_v9:
	$(MAKE) -C apps/common/ui/lvgl_v9 -f Makefile

clean_lvgl_v9:
	$(MAKE) -C apps/common/ui/lvgl_v9 -f Makefile clean

mbedtls_3_4_0:
	$(MAKE) -C apps/common/net/lib/mbedtls_3_4_0 -f Makefile

clean_mbedtls_3_4_0:
	$(MAKE) -C apps/common/net/lib/mbedtls_3_4_0 -f Makefile clean

lwip_2_2_0:
	$(MAKE) -C apps/common/net/lib/lwip_2_2_0 -f Makefile

clean_lwip_2_2_0:
	$(MAKE) -C apps/common/net/lib/lwip_2_2_0 -f Makefile clean
