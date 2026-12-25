# 总的 Makefile，用于调用目录下各个子工程对应的 Makefile
# 注意： Linux 下编译方式：
# 1. 从 http://pkgman.jieliapp.com/doc/all 处找到下载链接
# 2. 下载后，解压到 /opt/jieli 目录下，保证
#   /opt/jieli/common/bin/clang 存在（注意目录层次）
# 3. 确认 ulimit -n 的结果足够大（建议大于8096），否则链接可能会因为打开文件太多而失败
#   可以通过 ulimit -n 8096 来设置一个较大的值
# 支持的目标
# make ac638n
# make ac632n
# make ac636n
# make ac635n

.PHONY: all clean ac638n ac632n ac636n ac635n clean_ac638n clean_ac632n clean_ac636n clean_ac635n

all: ac638n ac632n ac636n ac635n
	@echo +ALL DONE

clean: clean_ac638n clean_ac632n clean_ac636n clean_ac635n
	@echo +CLEAN DONE

ac638n:
	$(MAKE) -C bsp/AC638N -f Makefile

clean_ac638n:
	$(MAKE) -C bsp/AC638N -f Makefile clean

ac632n:
	$(MAKE) -C bsp/AC632N -f Makefile

clean_ac632n:
	$(MAKE) -C bsp/AC632N -f Makefile clean

ac636n:
	$(MAKE) -C bsp/AC636N -f Makefile

clean_ac636n:
	$(MAKE) -C bsp/AC636N -f Makefile clean

ac635n:
	$(MAKE) -C bsp/AC635N -f Makefile

clean_ac635n:
	$(MAKE) -C bsp/AC635N -f Makefile clean
