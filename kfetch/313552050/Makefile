PWD := $(CURDIR)
obj-m += kfetch_mod.o  # 指定模块名
.PHONY: all load unload clean
# 使用源文件构建目标模块
kfetch_mod-objs := kfetch_mod_313552050.o

# 默认目标，编译内核模块
all: 
	$(MAKE) -C /lib/modules/$(shell uname -r)/build M=$(PWD) modules

# 加载内核模块
load:
	sudo insmod kfetch_mod.ko

# 卸载内核模块
unload:
	sudo rmmod kfetch_mod

# 清理生成的文件
clean:
	$(MAKE) -C /lib/modules/$(shell uname -r)/build M=$(PWD) clean
	rm -f Module.symvers modules.order
