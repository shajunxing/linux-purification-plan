VirtualBox环境下，MBR/FAT16格式硬盘引导测试，

<https://docs.linuxkernel.org.cn/arch/x86/boot.html> 内核引导协议提到一个最小 Linux 引导加载程序 <http://sebastian-plotz.blogspot.de>，不需要两阶段加载。

MBR 设置 Linux 内核启动参数，例如 root=/dev/sda1 rootfstype=vfat rw init=/init。

https://www.cnblogs.com/theissky/p/19913751 FAT16 文件系统读写测试程序设计与实现

https://www.cnblogs.com/smartjourneys/p/8413616.html FAT文件系统规范v1.03学习笔记---1.保留区之启动扇区与BPB

测试raw文件
apt install dosfstools
apt install mtools
fsck.fat -vn fat16.raw
-n 表示不修改文件系统，-v 输出详细信息。它可以检查 FAT 表、簇链、目录项以及引导扇区参数。
mdir -i fat16.raw ::/
mtype -i fat16.raw ::INIT > init.out
mcopy ...
mshowfat -i fat16.raw ::INIT
cmp .. .. 比较文件内容

挂载raw镜像
mkdir -p /tmp/fat16
mount -o loop,ro fat16.raw /tmp/fat16
ls -l /tmp/fat16
cmp init /tmp/fat16/init
cmp vmlinuz /tmp/fat16/vmlinuz
umount /tmp/fat16

挂载vdi：
lsblk
blkid -p /dev/sdb
mount -t vfat -o ro /dev/sdb /tmp/fat16

注意tinycore的内核是32位的，无法加载64位init

SATA_AHCI depends on: ATA PCI
ATA depends on: BLOCK
/*
SATA link down (SStatus 0 SControl 300) 一直循环
*/
BLK_DEV_SD
/*
VFS: Cannot open root device "sda" or unknown-block(8,0): error -19
Please append a correct "root=" boot options:
here are the available partitions:
0800 2315 sda driver:sd
SATA 已经正常了，磁盘已经被识别为 /dev/sda
表示：
主设备号 8
次设备号 0
SCSI disk 驱动 sd
块设备 /dev/sda
容量约 2315 MB
找到原因：内核参数要改为rootfstype=msdos，因为选择的是msdos而不是vfat
*/
MSDOS_FS
/*
FAT-fs (sda): codepage cp437 not found
*/
NLS_CODEPAGE_437
/*
Run /init as init process Kernel panic - not syncing: Requested init /init failed (error -2)   
*/
从msdos驱动换到vfat就没问题了，需要file systems -> native language support 里面额外加上 NLS ISO 8859-1 （都在最底下）

进一步测试，msdos驱动的时候，fat16存储的文件名必须全部大写，然后它读出的时候才转成小写，比如init，存进去必须是INIT才行。
（用fsck.fat， mount 之类的都没问题，唯独内核fat驱动有此问题）

chatgpt顺着源代码查到的原因：<内核fat驱动问题.md>

内核参数 rootfstype=msdos 删掉现在也能正常启动






VGA_CONSOLE 依赖 TTY/VT ，还是不能删除后者

可试验EARLY_PRINTK，earlyprintk=vga,keep

研究用户空间：socketpair
和 pipe 类似，但是双向：
socketpair(AF_UNIX, SOCK_STREAM,...)

大量重复消息：clocksource: timekeeping watchdog on CPU0: acpi_pm retried 3 times before success
内核参数加上： clocksource=tsc tsc=reliable
原因：
Linux timekeeping
        |
        |
  clocksource接口
        |
  +-----+-------+------+
  |             |      |
 TSC           HPET   ACPI PM
TSC CPU内部：
优点：读取非常快；不需要访问外部芯片；精度高；现代 CPU 支持 invariant TSC（恒定频率）。
缺点：老 CPU 上：CPU 变频可能导致速度变化；多核 CPU 的 TSC 可能不同步；睡眠恢复后可能跳变。
HPET High Precision Event Timer 主板芯片提供
优点：独立硬件时钟；比老 TSC 可靠。
缺点：访问慢；需要 MMIO。
ACPI PM Timer 来自 ACPI 固件
特点：固定频率；很稳定；但是只有约 3.579545 MHz；读取慢。
所以 Linux 一般排序：
tsc       ← 最优
hpet
acpi_pm   ← 兜底




编译gcc：
apt install wget
注意必须在gcc源码顶层目录执行：./contrib/download_prerequisites 下载需要的 gmp mpfr mpc 并创建符号链接
configure --prefix=/root/gcc --enable-languages=c --disable-bootstrap
make -j$(nproc)
错误：configure: error: Specified CC_FOR_BUILD doesn't seem to work
定位错误：grep -R -n -B 10 -A 15 'Specified CC_FOR_BUILD'，发现 implicit declaration of ... exit(0);
原因：较新的 GCC 会对未声明的函数调用报错；旧版 GMP 的配置测试代码如果调用 exit() 却没有包含 <stdlib.h>，就出现这个错误
修复：文本编辑器打开 gmp/configure ,把 exit(0); 全部替换为 return 0;
再次 configure make
又是新的错误：
error: Cannot determine executable suffix
make[1]: *** [Makefile:4239: configure-gmp] Error 1
检查发现还有 exit (0); 注意空格，需要替换
再次 configure make
又是新的错误：
/usr/bin/ld: gen-bases.c:(.text+0x1ed6): undefined reference to `log'
collect2: error: ld returned 1 exit status
原因是链接命令没有链接数学库 libm
还有更多错误，放弃。
最合适的是 Debian 7（Wheezy），默认 GCC 版本为 4.7.2，低于 GCC 4.7.4。
放弃，还是使用当前版本gcc吧。




x11-xserver-utils必装
https://github.com/ystk/debian-x11-xserver-utils
必须的命令：
xset r rate 250 33
xrdb -merge ~/.Xresources
当然也可学习源代码自己写
文本模式：kbdrate -d 250 -r 33
struct kbd_repeat {
    int delay;  /* 毫秒 */
    int period; /* 毫秒 */
};
ioctl(fd, KDKBDREP, &repeat)
不过，该接口并非所有架构和驱动都支持，而且通常需要 CAP_SYS_TTY_CONFIG 权限。
图形模式：
查看xkbset_repeatrate()源代码

.Xresources里面要区分XTerm和UXTerm类名：
https://manpages.debian.org/unstable/xterm/uxterm.1.en.html
uxterm is a wrapper around the xterm(1) program that invokes the latter program with the “UXTerm” X resource class set.

xfd -fn cursor 会显示整个 cursor 字体中的光标字形

xterm支持模拟Tektronix 4014图形终端，能绘图，以下是绘制正弦曲线的例子：
{ printf '\033[?38h\033\014'; awk 'function p(d,x,y,a,b,c,e,f){if(d)printf "%c%c",29,7;else printf "%c",29;a=32+int(y/128)%32;b=96+(y%4)*4+x%4;c=96+int(y/4)%32;e=32+int(x/128)%32;f=64+int(x/4)%32;printf "%c%c%c%c%c",a,b,c,e,f} BEGIN{for(i=0;i<=100;i++){x=100+i*38;y=1500+900*sin(i*atan2(0,-1)/50);p(i>0,x,y)}}'; printf '\037\033\003'; }
"4014 使用一种特殊的 CRT，叫 Storage Tube（存储型显像管）。它不是把图像存到 RAM 里，而是利用显像管内部靶面的电荷状态，把绘制过的图案保留下来。" 很有趣




编译musl
./configure --prefix="$HOME/musl" --exec-prefix="$HOME/musl" --syslibdir="$HOME/musl/lib"
make -j"$(nproc)"
make install
在 ~/.bashrc 中添加：
```
use_glibc()
{
    unset CC
    unset LIBRARY_PATH
    unset CPATH
    unset C_INCLUDE_PATH
    unset CPLUS_INCLUDE_PATH
    hash -r
}
use_musl()
{
    export CC="$HOME/musl/bin/musl-gcc"
    export PATH="$HOME/musl/bin:$PATH"
    unset LIBRARY_PATH
    unset CPATH
    unset C_INCLUDE_PATH
    unset CPLUS_INCLUDE_PATH
    hash -r
}
```
重新打开 xterm 或者 source ~/.bashrc ，之后就可以：use_musl 切换到 musl 编译环境
编译一个测试程序：
```
#include <stdio.h>
int main(void)
{
    puts("Hello from musl");
    return 0;
}
```
use_musl
musl-gcc hello.c -o hello
readelf -l hello | grep interpreter
./hello
/root/musl/lib/ld-musl-x86_64.so.1 --list ./hello 替换 ldd 命令，后者会报错 error while loading shared libraries: /lib/x86_64-linux-gnu/libc.so: invalid ELF header，因为 /usr/bin/ldd 是 shell 脚本，硬编码了 glibc 动态加载器的路径： RTLDLIST="/lib64/ld-linux-x86-64.so.2 /lib/ld-linux.so.2 /libx32/ld-linux-x32.so.2"

.bashrc增加的内容可以调整为：
```
echo Currently in gcc envirment, type \'musl\' to switch to musl.
musl() {
	export CC="$HOME/musl/bin/musl-gcc"
	export PATH="$HOME/musl/bin:$PATH"
	#unset LIBRARY_PATH
	#unset CPATH
	#unset C_INCLUDE_PATH
	#unset CPLUS_INCLUDE_PATH
	#hash -r
	alias ld.so='$HOME/musl/lib/ld-musl-x86_64.so.1'
	alias ldd='ld.so --list'
	echo Done setting musl environment, use \'musl-gcc\' instead of \'gcc\'.
	unset -f musl
}
```

对于启动时候的一些警告信息：
    acpi PNP0A03:00: fail to add MMCONFIG information,
    can't access extended PCI configuration space under this bridge.
CONFIG_PCI_MMCONFIG=n

    ACPI: Failed to create genetlink family for ACPI event
CONFIG_NET=y（包含了generic netlink）

    Warning: Processor Platform Limit event detected, but not handled.
    Consider compiling CPUFreq support into your kernel.
CONFIG_CPU_FREQ=y

    tsc: Unable to calibrate processor.
CONFIG_X86_TSC=y
CONFIG_HPET_TIMER=y
其实都已经y了
后续关键日志是：
    <6>tsc: Refined TSC clocksource calibration: 2711.999 MHz
    <6>clocksource: tsc: mask: 0xffffffffffffffff ...
    <4>clocksource: Switched to clocksource tsc
这说明：
- TSC 校准成功，频率约为 2.712 GHz。
- 内核成功注册了 TSC clocksource。
- 内核最终切换到了 TSC，而不是继续使用 HPET 或 ACPI PM Timer。
所以，之前看到的：
    tsc: Unable to calibrate processor.
并不意味着最终校准失败。后续的 Refined TSC clocksource calibration 已经证明内核找到了可用的校准方式。
结论：CONFIG_X86_TSC 和 CONFIG_HPET_TIMER 都不需要修改。
可以修改 Linux 4.19.325 的： arch/x86/kernel/tsc.c
把：
    pr_warn("Unable to calibrate against PIT\n");
改成：
    pr_debug("Unable to calibrate against PIT\n");
这样保留完整的校准逻辑，只是不再把预期中的 PIT 失败显示为警告。
还是会有别的警告
    APIC calibration not consistent with PM-TIMER: 112ms instead of 100ms
在 VirtualBox 这样的虚拟机中，虚拟 APIC 定时器和 PM Timer 的计时可能受到虚拟化调度影响，测量结果不完全一致。12% 的偏差比较明显，但内核已经有纠正机制。
懒得再折腾，反正虚拟机里用不到
把 arch/x86/Kconfig.cpu 中的：
    config X86_TSC
        def_bool y
改成：
    config X86_TSC
        def_bool n
保留后面的 depends on 条件不动。
然后直接执行：
    make
不能直接修改 .config 里的 X86_TSC=n ，没用的， make 的时候又会改回来
启动干净了，但查看内核日志依旧有
    <6>clocksource: tsc: mark: 0xffffffffffffffff max_cycles: 0x27177d9a62a, max_idle_ns: 440795216551 ns
    <6>clocksource: Switched to clocksource tsc
    <4>clocksource: timekeeping watchdog on CPU0: acpi_pm retried 2 times before success
    ...重复...
    <6>tsc: Marking TSC unstable due to clocksource watchdog
    <6>clocksource: Switched to clocksource acpi_pm
chatgpt 查了 Linux 4.19.325 的 arch/x86/kernel/tsc.c，发现 notsc 参数有两种不同实现：
    #ifdef CONFIG_X86_TSC
    int __init notsc_setup(char *str)
    {
        mark_tsc_unstable("boot parameter notsc");
        return 1;
    }
    #else
    int __init notsc_setup(char *str)
    {
        setup_clear_cpu_cap(X86_FEATURE_TSC);
        return 1;
    }
    #endif
现在只需要在内核启动参数中加入：notsc 
但又会出现 no MSR PMU driver.
chatgpt重新查了源码，Linux 的 arch/x86/events/msr.c 中，初始化函数明确写着：
    if (!boot_cpu_has(X86_FEATURE_TSC)) {
        pr_cont("no MSR PMU driver.\n");
        return 0;
    }
算了，回滚到最前面改 pr_debug 部分，继续打开 arch/x86/kernel/apic/apic.c ， 找到 APIC calibration not consistent 对应行，改成 pr_debug







内核支持ipv4网络，支持vmware默认的intel pro 1000 网卡：
[*] Networking support (CONFIG_NET) --->
    Networking options --->
        [*] TCP/IP networking (CONFIG_INET)
Device Drivers --->
    [*] Network device support (CONFIG_NETDEVICES) --->
        [ ] Network core driver support (CONFIG_NET_CORE) 这个似乎没用
        [*] Ethernet driver support (NEW) (CONFIG_ETHERNET) --->
            [*] Intel devices (CONFIG_NET_VENDOR_INTEL)
            [*] Intel(R) PRO/1000 Gigabit Ethernet support (CONFIG_E1000)
Bus options (PCI etc.)  --->
    [*] PCI support 这个之前已经选上了

musl环境编译iproute2 <https://www.kernel.org/pub/linux/utils/net/iproute2/> 的ip命令：
1. 清理旧配置
    make distclean
2. 使用 musl-gcc 配置
    CC=musl-gcc sh configure
3. 修正 setns 检测（如果 configure 没有正确检测）
检查：
    grep -E 'HAVE_SETNS|HAVE_MNL' config.mk
如果没有检测到 `setns()`，需要确保编译时定义 `HAVE_SETNS`，避免与 musl 冲突。
4. 只编译 lib 和 ip
    make CC=musl-gcc SUBDIRS="lib ip"
最终生成：
ip/ip

ip link只有lo看不见虚拟机网卡
下载编译lspci <https://github.com/pciutils/pciutils>
    make clean
    make CC=musl-gcc lspci
但没有pci.ids，编译的lspci -nn只能显示id。
- lspci：负责读取 PCI 配置空间。
- pci.ids：负责把厂商 ID、设备 ID 翻译成名称。
chatgpt把我绕死。我把所有intel驱动都勾上，问题就解决了。
然后我恢复到原来的，把CONFIG_NET_CORE也删掉，还是可以
把intel驱动都删掉，就不行了
只加CONFIG_NET_VENDOR_INTEL CONFIG_E1000，又行了
活见鬼

VirtualBox 默认 NAT 模式：
- 虚拟机 IP 通常是 10.0.2.15
- 默认网关是 10.0.2.2
- DNS 通常是 10.0.2.3
- 宿主机对应的特殊地址是 10.0.2.2
    ip addr add 10.0.2.15/24 dev eth0
    ip link set eth0 up
    ip route add default via 10.0.2.2

编译ping命令
新版本iputils使用了ninja和meson构建系统，弃用
找到旧版本 <https://github.com/iputils/iputils/releases/tag/s20180629>
    make ping CC=musl-gcc USE_CAP=no USE_SYSFS=no USE_IDN=no WITHOUT_IFADDRS=yes USE_NETTLE=no USE_GCRYPT=no USE_CRYPTO=no USE_RESOLV=yes ENABLE_PING6_RTHDR=no ENABLE_RDISC_SERVER=no
ping.c: In function ‘main’:
ping.c:212:37: error: ‘AI_CANONIDN’ undeclared (first use in this function); did you mean ‘AI_CANONNAME’?
  212 |                 hints.ai_flags &= ~ AI_CANONIDN;
      |                                     ^~~~~~~~~~~
      |                                     AI_CANONNAME
ping.c:212:37: note: each undeclared identifier is reported only once for each f
找到 ping.c 第 211-212 行：
	if (!strcmp(setlocale(LC_ALL, NULL), "C"))
		hints.ai_flags &= ~ AI_CANONIDN;
改成：
    #ifdef AI_CANONIDN
	if (!strcmp(setlocale(LC_ALL, NULL), "C"))
		hints.ai_flags &= ~ AI_CANONIDN;
    #endif
这样：
- glibc 环境仍然保留原有行为。
- musl 环境没有 AI_CANONIDN 时跳过该操作。
- 不影响普通 IPv4 DNS 解析。
为什么这样处理是合理的？
AI_CANONIDN 用于国际化域名的规范名称转换。你已经设置 USE_IDN=no，不需要这项功能。
ping6_common.c:99: multiple definition of `device'; ping.o:/root/iputils-s20180629/ping.c:106: first defined here
collect2: error: ld returned 1 exit status
make: *** [Makefile:137: ping] Error 1
源码中重复定义了全局变量 device，而新版 GCC 不再默认允许这种写法。
ping.c 第 101 行：
    char *device;
ping6_common.c 第 94 行：
    char *device;
而 ping.h 第 159 行已经有：
    extern char *device;
删掉 ping6_common.c 中的
ping: setuid: Function not implemented
内核选项 CONFIG_MULTIUSER 要开
还有：内核允许所有常规 GID 使用 ICMP ping socket：
修改 net/ipv4/af_inet.c
    net->ipv4.ping_group_range.range[0] = make_kgid(&init_user_ns, 1);
    net->ipv4.ping_group_range.range[1] = make_kgid(&init_user_ns, 0);
将其改为：
    net->ipv4.ping_group_range.range[0] = make_kgid(&init_user_ns, 0);
    net->ipv4.ping_group_range.range[1] = make_kgid(&init_user_ns, GID_T_MAX);
这样就不需要 procfs 的：
    echo "0 2147483647" > /proc/sys/net/ipv4/ping_group_range






修改内核对脚本 shebang 的策略，如果解释器是相对路径，那么以脚本所在位置而非当前目录为基准。
打开 fs/binfmt_script.c ，替换 load_script() 函数：

```
#include <linux/dcache.h>
#include <linux/slab.h>
#include <linux/limits.h>
static int load_script(struct linux_binprm *bprm)
{
	const char *i_arg, *i_name;
	char *cp, *buf_end, *slash, *resolved = NULL;
	struct file *file;
	size_t len, name_len;
	int retval;

	/* Not ours to exec if we don't start with "#!". */
	if ((bprm->buf[0] != '#') || (bprm->buf[1] != '!'))
		return -ENOEXEC;

	/*
	 * If the script filename will be inaccessible after exec, typically
	 * because it is a "/dev/fd/<fd>/.." path against an O_CLOEXEC fd, give
	 * up now (on the assumption that the interpreter will want to load
	 * this file).
	 */
	if (bprm->interp_flags & BINPRM_FLAGS_PATH_INACCESSIBLE)
		return -ENOENT;

	/*
	 * This section handles parsing the #! line into separate
	 * interpreter path and argument strings. We must be careful
	 * because bprm->buf is not yet guaranteed to be NUL-terminated
	 * (though the buffer will have trailing NUL padding when the
	 * file size was smaller than the buffer size).
	 *
	 * We do not want to exec a truncated interpreter path, so either
	 * we find a newline (which indicates nothing is truncated), or
	 * we find a space/tab/NUL after the interpreter path (which
	 * itself may be preceded by spaces/tabs). Truncating the
	 * arguments is fine: the interpreter can re-read the script to
	 * parse them on its own.
	 */
	buf_end = bprm->buf + sizeof(bprm->buf) - 1;
	cp = strnchr(bprm->buf, sizeof(bprm->buf), '\n');
	if (!cp) {
		cp = next_non_spacetab(bprm->buf + 2, buf_end);
		if (!cp)
			return -ENOEXEC; /* Entire buf is spaces/tabs */
		/*
		 * If there is no later space/tab/NUL we must assume the
		 * interpreter path is truncated.
		 */
		if (!next_terminator(cp, buf_end))
			return -ENOEXEC;
		cp = buf_end;
	}
	/* NUL-terminate the buffer and any trailing spaces/tabs. */
	*cp = '\0';
	while (cp > bprm->buf) {
		cp--;
		if ((*cp == ' ') || (*cp == '\t'))
			*cp = '\0';
		else
			break;
	}
	for (cp = bprm->buf + 2; (*cp == ' ') || (*cp == '\t'); cp++)
		;
	if (*cp == '\0')
		return -ENOEXEC; /* No interpreter name found */
	i_name = cp;
	i_arg = NULL;
	for (; *cp && (*cp != ' ') && (*cp != '\t'); cp++)
		;
	while ((*cp == ' ') || (*cp == '\t'))
		*cp++ = '\0';
	if (*cp)
		i_arg = cp;

	/*
	 * Resolve relative interpreter path against script directory.
	 */
	if (i_name[0] != '/') {
		resolved = kmalloc(PATH_MAX, GFP_KERNEL);
		if (!resolved)
			return -ENOMEM;

		cp = d_path(&bprm->file->f_path, resolved, PATH_MAX);
		if (IS_ERR(cp)) {
			retval = PTR_ERR(cp);
			goto out;
		}

		if (cp[0] != '/') {
			retval = -ENOENT;
			goto out;
		}

		slash = strrchr(cp, '/');
		if (!slash) {
			retval = -ENOENT;
			goto out;
		}

		len = slash - cp + 1;
		name_len = strlen(i_name);
		if (len + name_len >= PATH_MAX) {
			retval = -ENAMETOOLONG;
			goto out;
		}

		memmove(resolved, cp, len);
		memcpy(resolved + len, i_name, name_len + 1);
		i_name = resolved;
	}

	/* Release since we are not mapping a binary into memory. */
	allow_write_access(bprm->file);
	fput(bprm->file);
	bprm->file = NULL;

	/*
	 * OK, we've parsed out the interpreter name and
	 * (optional) argument.
	 * Splice in (1) the interpreter's name for argv[0]
	 *           (2) (optional) argument to interpreter
	 *           (3) filename of shell script (replace argv[0])
	 *
	 * This is done in reverse order, because of how the
	 * user environment and arguments are stored.
	 */
	retval = remove_arg_zero(bprm);
	if (retval)
		goto out;

	retval = copy_strings_kernel(1, &bprm->interp, bprm);
	if (retval < 0)
		goto out;
	bprm->argc++;

	if (i_arg) {
		retval = copy_strings_kernel(1, &i_arg, bprm);
		if (retval < 0)
			goto out;
		bprm->argc++;
	}

	retval = copy_strings_kernel(1, &i_name, bprm);
	if (retval)
		goto out;
	bprm->argc++;

	retval = bprm_change_interp(i_name, bprm);
	if (retval < 0)
		goto out;

	/*
	 * OK, now restart the process with the interpreter's dentry.
	 */
	file = open_exec(i_name);
	kfree(resolved);

	if (IS_ERR(file))
		return PTR_ERR(file);

	bprm->file = file;
	retval = prepare_binprm(bprm);
	if (retval < 0)
		return retval;
	return search_binary_handler(bprm);

out:
	kfree(resolved);
	return retval;
}
```

内核添加 shebang 支持
Executable file formats  --->
    [*] Kernel support for scripts starting with #! (CONFIG_BINFMT_SCRIPT)


vscode 1.31.1 for debian 需要 libnss3 libasound2
对我的 debian 虚拟机还是太大，512m内存直接死机，请chatgpt帮找能够 ctrl+/ 注释/取消注释的编辑器，有 geany 和 scite ，后者我用过，很喜欢，可深度定制。chatgpt帮我加上了功能：

我重新对照了 Scintilla 的 API 文档，并逐段检查了逻辑。这里有一个重要细节：普通流式选择模式的值确实是 `0`，多重选区数量可以通过 `editor.Selections` 检查；因此不需要再单独检查 `SelectionIsRectangle`，因为选择模式检查已经覆盖矩形、按行和薄矩形模式。

[image](https://www.google.com/s2/favicons?domain=https://scintilla.org\&sz=32)

scintilla.org+1



另外，我保留了你之前确定的行为：空行也参与判断；只要有一行没有注释，就给所有选中行添加注释符号。

## 完整代码

放入 `SciTEStartup.lua`：

```

function toggle_line_comment()
    -- only handle a single stream selection
    if editor.SelectionMode ~= 0 or editor.Selections ~= 1 then return end

    local language = props["Language"]
    if not language or language == "" or language == "null" then return end

    local marker = props["comment.block." .. language]
    if not marker or marker == "" then return end

    marker = marker:gsub("~$", "")
    if marker == "" then return end

    -- save selection endpoints as line and column
    local anchor_line = editor:LineFromPosition(editor.Anchor)
    local anchor_col = editor.Column[editor.Anchor]
    local current_line = editor:LineFromPosition(editor.CurrentPos)
    local current_col = editor.Column[editor.CurrentPos]

    local first = editor:LineFromPosition(editor.SelectionStart)
    local last = editor:LineFromPosition(editor.SelectionEnd)

    -- exclude the last line if selection ends at its beginning
    if last > first and
        editor.SelectionEnd == editor:PositionFromLine(last) then
        last = last - 1
    end

    local lines = {}
    local all_commented = true

    for line = first, last do
        local text = editor:GetLine(line)
        local indent = text:match("^[ \t]*")
        local pos = editor:PositionFromLine(line) + #indent
        local commented = text:sub(#indent + 1, #indent + #marker) == marker

        lines[#lines + 1] = {pos, commented}
        if not commented then all_commented = false end
    end

    editor:BeginUndoAction()

    for i = #lines, 1, -1 do
        local item = lines[i]

        if all_commented then
            if item[2] then
                editor:DeleteRange(item[1], #marker)
            end
        else
            editor:InsertText(item[1], marker)
        end
    end

    editor:EndUndoAction()

    -- restore selection using original line and column
    editor:SetSel(
        editor:FindColumn(anchor_line, anchor_col),
        editor:FindColumn(current_line, current_col)
    )
end

```

## 快捷键配置

放入 `SciTEUser.properties`：

```
command.name.10.*=Toggle Line Comment
command.subsystem.10.*=3
command.10.*=toggle_line_comment
command.mode.10.*=savebefore:no
command.shortcut.10.*=Ctrl+Slash
```

## 最终检查结果

| 检查项              | 结果 |
| ---------------- | -- |
| 仅处理普通流式选择        | 正确 |
| 排除矩形、薄矩形、按行选择    | 正确 |
| 排除多重选区           | 正确 |
| 根据当前语言读取注释符号     | 正确 |
| 去除配置末尾的 `~`      | 正确 |
| 保留原有缩进           | 正确 |
| 混合注释状态统一添加一层     | 正确 |
| 全部已注释时统一去掉一层     | 正确 |
| 排除选区末尾恰好位于行首的下一行 | 正确 |
| 保持选区原来的方向和行列位置   | 正确 |
| 合并为一次 Undo       | 正确 |

我认为这版可以作为最终版本。 没有为了缩短代码而引入额外抽象，也没有改变你之前确定的行为。唯一需要说明的是，我做的是代码和 API 层面的检查，尚未在你的 SciTE 环境中实际运行验证。




对内核启动之后的VT的研究：

```
static void test_vt()
{
    struct stat st;
    if (fstat(STDIN_FILENO, &st) < 0) {
        trace("%s", posix_error_string(errno));
        return;
    }
    /*
    1. st_mode = 8576
    转换成十六进制：
    8576 = 0x2180
    其中：
    - 0x2000：S_IFCHR，字符设备。
    - 0x0180：权限 0600。
    */
    trace_expr("%u", st.st_mode);
    /*
    2. st_dev = 0:1
    这是设备文件所在的文件系统的设备号，不是 stdin 本身的设备号。
    st_dev 表示文件存储在哪个文件系统上。
    这里的 0:1 很可能对应一个内存文件系统，例如 devtmpfs。
    */
    trace_expr("%u %u", major(st.st_dev), minor(st.st_dev));
    /*
    3. st_rdev = 5:1
    这是最关键的结果。
    st_rdev 表示字符设备自身的设备号：
    主设备号	次设备号	设备
    4	0	/dev/tty0
    4	1	/dev/tty1
    4	2	/dev/tty2
    5	0	/dev/tty
    5	1	/dev/console
    */
    trace_expr("%u %u", major(st.st_rdev), minor(st.st_rdev));
    /*
    这说明一个很有意思的情况：
    - fstat(STDIN_FILENO) 得到 5:1，说明 stdin 对应的设备节点是 /dev/console。
    - ioctl(STDIN_FILENO, TIOCGDEV, &dev) 得到 4:1，说明终端驱动报告的设备号是 /dev/tty1。
    两者并不矛盾，它们描述的不是同一层面的东西。
    为什么会这样？
    Linux 中：
    - /dev/console（主设备号 5，次设备号 1）是控制台入口。
    - /dev/tty1（主设备号 4，次设备号 1）是具体的虚拟终端。
    内核通过 /dev/console 提供标准输入输出，但实际底层控制台可能是 VT1。
    TIOCGDEV 获取的是终端驱动报告的设备号，因此你得到 4:1。
    */
    unsigned dev;
    if (ioctl(STDIN_FILENO, TIOCGDEV, &dev) < 0) {
        trace("%s", posix_error_string(errno));
        return;
    }
    trace_expr("%u %u", major((dev_t)dev), minor((dev_t)dev));
    int vt;
    if (ioctl(STDIN_FILENO, VT_OPENQRY, &vt) < 0) {
        trace("%s", posix_error_string(errno));
        return;
    }
    trace_expr("available VT: %d", vt);
    if (ioctl(STDIN_FILENO, VT_ACTIVATE, vt) < 0) {
        trace("%s", posix_error_string(errno));
        return;
    }
    if (ioctl(STDIN_FILENO, VT_WAITACTIVE, vt) < 0) {
        trace("%s", posix_error_string(errno));
        return;
    }
    /*
    依旧写在VT1，找不到一个不创建文件系统 mount point就能得到VT2 fd的办法
    */
    write(STDOUT_FILENO, "Hello VT2!\n", 11);
    /*
    二、你当前 stdin 究竟是怎么来的？
    这里我专门查了你使用的 Linux 4.19 源码，而不是只看最新版。
    1. 内核实际上创建过 /dev/console
    在 Linux 4.19 的：
    init/noinitramfs.c
    有一段非常关键的代码：
    err = ksys_mkdir("/dev", 0755);
    err = ksys_mknod("/dev/console",
                    S_IFCHR | S_IRUSR | S_IWUSR,
                    new_encode_dev(MKDEV(5, 1)));
    也就是说，即使没有 initramfs，内核也会在初始 rootfs 中创建 /dev/console，设备号为 5:1。
    GitHub
    随后，init/main.c 中的 console_on_rootfs() 会打开 /dev/console，并把这个文件描述符复制给 0、1、2。
    之后内核才继续启动用户空间、准备真正的根文件系统。
    这意味着：
    你的 stdin 很可能是内核在初始 rootfs 中打开的 /dev/console，而不是你当前根文件系统中的某个设备节点。
    即使后来切换根文件系统，已经打开的文件描述符仍然有效。
    这也解释了为什么你现在没有 /dev，却依然可以操作 VT。
    */
}
```




实现DNS和DHCP
musl的dns查询在文件 src/network/resolvconf.c 里面，很简单就一个函数
我想过几种改造办法：
1、设置全局静态变量 struct resolvconf
2、设置全局静态字符串存放 /etc/resolv.conf 的内容
3、设置全局静态字符串存放配置文件的 path
4、设置环境变量存放配置文件的 path
chatgpt后来提醒
    不过有一个重要的实现细节需要纠正前面讨论中的理解：
    即使多个程序动态链接同一个 libc.so，它们的 libc 全局变量也不是跨进程共享的。每个进程都有自己的地址空间。
    因此，你的 setresolvconf() 如果保存数据在 libc 的 static 变量中，只影响调用它的进程。
所以还只能用环境变量，另外其中失败回退到127.0.0.1的隐式行为应该删掉。

```
#include "lookup.h"
#include "stdio_impl.h"
#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <netinet/in.h>

int __get_resolv_conf(struct resolvconf *conf, char *search, size_t search_sz)
{
    char line[256];
    unsigned char _buf[256];
    char *fn = NULL;
    FILE *f, _f;
    int nns = 0;
    conf->ndots = 1;
    conf->timeout = 5;
    conf->attempts = 2;
    if (search) *search = 0;
    fn = getenv("RESOLV_CONF");
    if (!fn) return -1;
    f = __fopen_rb_ca(fn, &_f, _buf, sizeof _buf);
    if (!f) return -1;
    while (fgets(line, sizeof line, f)) {
        char *p, *z;
        if (!strchr(line, '\n') && !feof(f)) {
            /* Ignore lines that get truncated rather than
             * potentially misinterpreting them. */
            int c;
            do c = getc(f);
            while (c != '\n' && c != EOF);
            continue;
        }
        if (!strncmp(line, "options", 7) && isspace(line[7])) {
            p = strstr(line, "ndots:");
            if (p && isdigit(p[6])) {
                p += 6;
                unsigned long x = strtoul(p, &z, 10);
                if (z != p) conf->ndots = x > 15 ? 15 : x;
            }
            p = strstr(line, "attempts:");
            if (p && isdigit(p[9])) {
                p += 9;
                unsigned long x = strtoul(p, &z, 10);
                if (z != p) conf->attempts = x > 10 ? 10 : x;
            }
            p = strstr(line, "timeout:");
            if (p && (isdigit(p[8]) || p[8] == '.')) {
                p += 8;
                unsigned long x = strtoul(p, &z, 10);
                if (z != p) conf->timeout = x > 60 ? 60 : x;
            }
            continue;
        }
        if (!strncmp(line, "nameserver", 10) && isspace(line[10])) {
            if (nns >= MAXNS) continue;
            for (p = line + 11; isspace(*p); p++);
            for (z = p; *z && !isspace(*z); z++);
            *z = 0;
            if (__lookup_ipliteral(conf->ns + nns, p, AF_UNSPEC) > 0)
                nns++;
            continue;
        }
        if (!search) continue;
        if ((strncmp(line, "domain", 6) && strncmp(line, "search", 6))
            || !isspace(line[6]))
            continue;
        for (p = line + 7; isspace(*p); p++);
        size_t l = strlen(p);
        /* This can never happen anyway with chosen buffer sizes. */
        if (l >= search_sz) continue;
        memcpy(search, p, l + 1);
    }
    __fclose_ca(f);
    conf->nns = nns;
    return 0;
}
```





找一个源代码是纯c自包含无外部依赖的、是经过时间和用户考验的非常成熟的tui文本编辑器，chatgpt推荐joe和microemacs，但后者分支很多良莠不齐。
尝试修改编译joe。 `./configure --disable-curses --disable-termcap`
    main.c: In function ‘main’:
    main.c:758:31: error: assignment of read-only variable ‘stdin’
    758 |                         stdin = fopen("/dev/tty", "rb");
        |                               ^
musl不支持重新赋值stdin，且还有更重要的问题：我的极简linux没有虚拟文件系统，没有"/dev/tty"，问了chatgpt，joe是为了支持类似 `cat file | joe` 这种方式，那么就都删掉。
在joe/main.c里面找 `idleout` ，这个变量==0意味着stdin不是控制终端，那就应该 goto exit_errors。
太他妈难用了。
换dte。 `make CC=musl-gcc ICONV_DISABLE=1 && strip dte && cp dte ../linux-purification-plan/bin/edit && ./dte`
在极简Linux运行会出错 Error creating //.dte: Invalid argument
打开 src/main.c 删除 main 函数的 -R -H -r 开关， read_rc load_and_save_history 改为 falses
    if (mkdir(cfgdir, 0755) != 0 && errno != EEXIST) {
        error_msg("Error creating %s: %s", cfgdir, strerror(errno));
        load_and_save_history = false;
        e->options.lock_files = false;
    }
这段注释掉，加上 e->options.lock_files = false;
config/binding/default 可修改默认案件绑定，#注释，需要注意ctrl组合键的安全性，虽然dte支持kitty新规范，但内核控制台不支持。可以用 dte -K 逐个验证实际收到的按键
以下是chatgpt给出的建议：

ctrl修饰的，哪些是安全的？哪些是不安全的？

如果以 Linux 内核控制台 + dte 1.11.1 + 传统键盘编码 为标准，可以这样分类。

关键是区分两件事：
1. Ctrl 组合键是否能产生独立字节。
2. 这个字节是否与其他常用按键冲突，或者被终端驱动截获。
1. Ctrl+A 到 Ctrl+Z
组合键	字节	判断	原因
Ctrl+A	0x01	安全	无常见按键冲突
Ctrl+B	0x02	安全	无常见按键冲突
Ctrl+C	0x03	注意	可能触发 SIGINT
Ctrl+D	0x04	注意	可能被当作 EOF
Ctrl+E	0x05	安全	无常见按键冲突
Ctrl+F	0x06	安全	无常见按键冲突
Ctrl+G	0x07	安全	BEL
Ctrl+H	0x08	冲突	Backspace
Ctrl+I	0x09	冲突	Tab
Ctrl+J	0x0A	注意	LF，部分终端配置可能与 Enter 混淆
Ctrl+K	0x0B	安全	无常见按键冲突
Ctrl+L	0x0C	安全	无常见按键冲突
Ctrl+M	0x0D	冲突	Enter
Ctrl+N	0x0E	安全	无常见按键冲突
Ctrl+O	0x0F	安全	无常见按键冲突
Ctrl+P	0x10	安全	无常见按键冲突
Ctrl+Q	0x11	注意	XON 流控
Ctrl+R	0x12	安全	无常见按键冲突
Ctrl+S	0x13	注意	XOFF 流控
Ctrl+T	0x14	安全	无常见按键冲突
Ctrl+U	0x15	安全	无常见按键冲突
Ctrl+V	0x16	安全	无常见按键冲突
Ctrl+W	0x17	安全	无常见按键冲突
Ctrl+X	0x18	安全	无常见按键冲突
Ctrl+Y	0x19	安全	无常见按键冲突
Ctrl+Z	0x1A	注意	可能触发 SIGTSTP

这里的信号和流控问题取决于 TTY 的 ISIG、IXON 等设置。如果 dte 的 raw 模式关闭了这些处理，相应限制就不存在。
2. Ctrl+标点
传统编码下也有这些映射：
组合键	字节	冲突
Ctrl+@ / Ctrl+Space	0x00	NUL
Ctrl+[	0x1B	Esc
Ctrl+\	0x1C	无常见按键冲突
Ctrl+]	0x1D	无常见按键冲突
Ctrl+^	0x1E	无常见按键冲突
Ctrl+_	0x1F	Ctrl+/ 在某些终端也映射到这里
Ctrl+?	0x7F	Backspace（常见配置）

Ctrl+数字和其他标点的编码并不统一，不能假定每个终端都会产生独立组合键。

kitty+1

3. 我的建议
如果你想给 dte 设计一套尽可能兼容 Linux 内核控制台的快捷键，我建议优先选择：
优先推荐
Ctrl+A、Ctrl+B、Ctrl+E、Ctrl+F、Ctrl+G、Ctrl+K、Ctrl+L、Ctrl+N、Ctrl+O、Ctrl+P、Ctrl+R、Ctrl+T、Ctrl+U、Ctrl+V、Ctrl+W、Ctrl+X、Ctrl+Y

尽量避开：
- Ctrl+H、Ctrl+I、Ctrl+M：与 Backspace、Tab、Enter 冲突。
- Ctrl+[：与 Esc 冲突。
- Ctrl+Q、Ctrl+S：传统 TTY 流控问题。
- Ctrl+C、Ctrl+Z：传统 TTY 信号问题。
特别提醒： 这里的安全是指传统编码下的按键可区分性，不代表每个组合键在 dte 中都一定没有其他用途。你可以用 dte -K 在内核控制台逐个验证实际收到的按键。

mk/build.mk 里面注释掉所有语法高亮支持，又可以省下100多k。

linux内核控制台，$TERM=linux，对应 src/terminal/terminal.c 里是8色，xterm也是8色，不过可以加上后缀 16color，比如 linux-16color ，不过还是算了吧，就8色。

dte编译时候会把config目录所有文件编进可执行程序，类似虚拟文件系统。为删减功能，config目录只保留rc，别的都可以删掉，然后在rc里面自定义。mk/build.mk里面BUILTIN_CONFIGS也要相应删减。

make会提示
    src/config.c: In function ‘exec_builtin_color_reset’:
    src/config.c:143:42: error: ‘builtin_color_reset’ undeclared 
是因为删除了color/reset这个文件的缘故，没关系，搜exec_builtin_color_reset，都删掉，cmd_hi里面的调用，返回错误"参数太少"即可

src/screen-prompt.c里面show_dialog调整了对话框尺寸，默认太丑，并尝试修改支持多行文本，TermOutputBuffer本质上是一个带有水平裁剪能力的行输出接口

question 替换为 text 更符合语义

全项目范围替换：unsigned int -> unsigned

修改show_dialog支持多行

修改dialog_prompt，把其中的show_message放在show_dialog前面，这样dialog布满term->height的时候，就不会被底部command行覆盖了。

dialog_prompt和status_prompt的循环，在窗口缩放时候也能正常重绘，是因为SIGWINCH事件会使阻塞函数read()返回-1且errno=EINTR。https://man7.org/linux/man-pages/man7/signal.7.html If a blocked call to one of the following interfaces is interrupted by a signal handler, then the call is automatically restarted after the signal handler returns if the SA_RESTART flag was used; otherwise the call fails with the error EINTR: read(2), ...

且用do while精简代码

get_choice的case KEY_ENTER:改为return 0，首先我认为就不应该响应回车键，因为完整的对话框回车键是配合tab键选择按钮的，这里根本没这个功能，所以干脆不要，其次也自然适配了choice=""的情形，无选项的对话框，esc关闭就行了。

src/commands.c里添加命令 help，弹出dialog显示帮助信息。rc里bind F1 help

内核控制台进入后左下角多出字符q，退出后提示符前面多出q4m的bug：

src/terminal/terminal.c的term_enable_private_modes() 和 term_restore_private_modes() 中，跳过 Linux 控制台的 modifyOtherKeys 设置和恢复，修改最后的else分支，加上 if (!(features & LINUX))

src/terminal/output.c的term_set_cursor_style() 开头加：if (term->features & TFLAG_LINUX) return; 这样 Linux 控制台下不再发送 DECSCUSR 和 OSC 112，其他终端不受影响。






# 重新设计 Linux VFS 的 Mount 机制

## 设计动机与现有痛点

Linux 现有的 mount 机制要求挂载目标目录必须预先存在。这带来了一些不必要的限制：

- **动态设备：** U 盘、移动硬盘等设备可能在系统运行期间随时插拔，无法提前确定需要创建哪些挂载目录。
- **只读文件系统：** 如果根文件系统是只读的，就无法在其中创建新的挂载目录。
- **不可修改的文件系统：** 例如固件、ROM 或只读镜像，其目录结构无法修改，也就无法为后续挂载预先准备目录。
- **精简系统：** 为了满足挂载要求，必须在文件系统中预先创建一批空目录，增加了不必要的目录结构和维护工作。
- **动态服务：** 某些挂载路径只有在相应设备或服务出现时才有意义，没有必要提前创建对应目录。

这些问题的共同点是：挂载操作依赖于预先准备好的目录结构，但目录结构本身不一定能够提前确定，也不一定允许修改。

因此，我希望改变 Linux 现有的 mount 逻辑，使挂载路径由 VFS 自身管理，而不再依赖父文件系统中的预先存在的目录。

现有逻辑是：

> 挂载目标目录必须预先存在，存在则允许挂载，不存在则失败。

我希望改成：

> 挂载目标路径不需要预先存在；只要求所有挂载路径唯一。

## 一、Linux 现有的挂载机制

Linux 现有的挂载关系依赖一棵挂载树。

在 `struct mount` 中：

- `mnt_parent`：指向父挂载实例。
- `mnt_mountpoint`：指向父挂载中的挂载点 `dentry`。
- `mnt.mnt_root`：指向当前挂载实例所使用的文件系统根 `dentry`。

其中，`mnt_mountpoint` 属于父文件系统，而 `mnt_root` 属于新挂载的文件系统。

通过这些数据结构，Linux 将不同文件系统连接起来。路径遍历遇到挂载点时，VFS 根据这套关系切换到新挂载文件系统的根目录。

这种设计要求挂载目标目录必须事先存在于父文件系统中。

## 二、新的挂载模型

我的想法是取消对父文件系统挂载点 `dentry` 的依赖。

所有挂载实例统一登记在一张挂载表中，每条记录包含：

- 字符串格式的挂载路径（path）。
- 对应的挂载实例（mount）。

挂载路径由 VFS 的挂载表管理，不再要求它对应父文件系统中预先存在的目录对象。

挂载成功后，该路径直接归属于对应的挂载实例，由新挂载文件系统提供其根目录对象。

因此，挂载路径不再依赖父文件系统中的目录，也不需要通过 `mnt_mountpoint` 将两个文件系统的目录对象关联起来。

## 三、规则

- 挂载路径采用规范化的绝对路径表示。
- 已登记的所有挂载路径必须唯一。只有完全相同的路径才构成冲突，父子路径之间不构成冲突。
- 原先由内核始终维护的根对象，其功能也统一纳入挂载表管理。根挂载不再是一个必须始终存在的特殊对象，因此允许挂载表为空的情况。内核启动流程无需改变，原先需要挂载什么文件系统，仍然按照原有流程进行挂载，只是挂载操作不再要求目标目录预先存在。
- 挂载路径由 VFS 挂载表独占管理，不属于普通文件系统目录项，不能通过普通文件操作创建、改名或删除。
- 只有执行卸载操作才能移除对应的挂载记录。
- 路径查找时，首先根据挂载表进行最长路径组件前缀匹配（Longest Prefix Match），确定所属挂载实例，然后再进入该文件系统进行内部路径查找。

例如：

- `/virtual` 对应第一个挂载实例。
- `/virtual/system` 对应第二个挂载实例。

访问 `/virtual/system/file` 时，匹配到更具体的 `/virtual/system`，进入第二个挂载实例的根目录。

访问 `/virtual/other` 时，则匹配 `/virtual`，进入第一个挂载实例。

路径匹配必须以完整路径组件为边界，不能将 `/virtual/system` 错误匹配到 `/virtual/systematic`。

最长匹配保证了更具体的挂载路径优先级高于其父级挂载路径。

## 四、路径语义与实现范围

当前模型以规范化的绝对路径为基础。相对路径、符号链接、`..`、进程 root、当前工作目录以及 mount namespace 等路径语义，需要在内核实现阶段进一步处理。

这些问题不改变挂载表的基本原则：挂载路径唯一，路径查找采用最长路径组件前缀匹配。

（然而这个设计存在的问题：chroot，以及..顺着目录树walk，会有相当大给改动。）

# Linux VFS 挂载机制改进方案（二）：虚拟挂载点 Dentry

## 一、设计动机

Linux 现有的挂载机制要求挂载目标目录预先存在于父文件系统中。例如：

```sh
mount xxx /virtual/system
```

如果 `/virtual/system` 不存在，挂载就会失败。

这带来一些不便：

- 动态设备（U盘、移动硬盘等）无法提前确定需要创建哪些挂载目录。
- 只读文件系统、ROM、固件镜像无法预先创建挂载目录。
- 精简系统需要额外维护一批仅用于挂载的空目录。
- 某些挂载路径只有在设备或服务出现时才有意义。

希望在不改变 Linux 原有挂载树和路径遍历机制的前提下，取消挂载目标必须预先存在的限制。

## 二、核心设计：虚拟挂载点 Dentry

Linux 现有挂载机制通过 `struct mount` 维护挂载关系：

- `mnt_parent`：父挂载实例。
- `mnt_mountpoint`：父文件系统中的挂载点 dentry。
- `mnt.mnt_root`：新挂载文件系统的根 dentry。

原有机制要求 `mnt_mountpoint` 指向父文件系统中真实存在的目录项。

新方案不改变上述结构，只改变挂载点 dentry 的来源：

**如果目标目录真实存在，就使用原有机制；如果目标目录不存在，就由 VFS 在内存中创建一个虚拟 dentry，使其表现得像父文件系统中真实存在的目录。**

例如：

```text
第一个挂载 A：

/
└── virtual
    └── system    ← VFS 人工创建的虚拟 dentry

第二个挂载 B：

/
└── data
    └── foo
```

执行：

```sh
mount xxx /virtual/system
```

如果 `/virtual/system` 不存在：

1. 找到 `/virtual` 对应的父目录 dentry。
2. 在其 `d_subdirs` 中创建名为 `system` 的 dentry。
3. 为该 dentry 创建一个仅存在于内存中的目录 inode。
4. 将它加入 dcache，使其成为正常的 positive dentry。
5. 按照原有机制建立挂载关系，让 `mnt_mountpoint` 指向这个新 dentry。

访问 `/virtual/system/data/foo` 时，路径遍历仍然沿用 Linux 原有逻辑：

1. 找到 `virtual`。
2. 找到虚拟 dentry `system`。
3. 发现它是挂载点，切换到第二个文件系统 B 的根目录。
4. 在 B 中继续查找 `data/foo`。

因此，无需修改底层文件系统，也无需在磁盘上创建目录项。

## 三、与现有机制兼容

本方案采用向后兼容的方式扩展：

| 挂载目标情况 | 处理方式 |
|---|---|
| 目标真实存在且为目录 | 完全沿用原有挂载机制 |
| 目标不存在，但父目录存在 | 创建虚拟 dentry 和内存 inode |
| 目标存在但不是目录 | 沿用原有错误处理 |
| 父目录不存在 | 沿用原有错误处理 |
| 权限错误、I/O 错误 | 原样返回，不应当当作目录不存在 |

只对最后一级目录缺失进行虚拟创建，不自动创建整条缺失路径。

另外，可以研究复用已有的 negative dentry：如果 lookup 已经确认目标不存在，可以考虑将其转换为代表虚拟目录的 positive dentry，而不是重新分配一个同名 dentry。

## 四、虚拟 Dentry 的生命周期

虚拟 dentry 由 VFS 独占管理，不属于底层文件系统。

需要保证：

- 虚拟 dentry 在挂载期间不会被 dcache 随意回收。
- 普通文件操作不能删除或重命名虚拟挂载点。
- 底层文件系统不能绕过 VFS 保护，在挂载期间创建同名目录项。
- 卸载时先解除原有挂载关系，再删除虚拟 dentry。
- dentry 和 inode 的释放遵循正常引用计数及 dcache 回收机制，不能直接释放仍被引用的对象。

注意：Linux 原有卸载逻辑并不是简单清空 dentry 中的 `mnt_mountpoint` 字段。`mnt_mountpoint` 属于 `struct mount`，卸载时还涉及挂载树、mount hash、挂载点引用以及延迟释放。因此，新方案应在原有卸载流程完成相应解除操作后，额外回收人工创建的虚拟 dentry。

## 五、需要进一步研究的问题

1. 虚拟 dentry 如何创建和实例化，是否可以复用 negative dentry。
2. 如何保证其 dcache 哈希查找、inode 和挂载流程兼容。
3. 如何阻止普通 `unlink()`、`rename()` 等操作修改虚拟挂载点。
4. `readdir()` 是否需要显示虚拟目录。路径查找命中 dentry，并不意味着父文件系统的目录枚举会自动显示它。
5. 如何处理底层文件系统后来出现同名真实目录的冲突。
6. 如何处理并发挂载、卸载及 dentry 引用生命周期。

初步判断：不需要改变 Linux 原有挂载树、跨挂载路径遍历、`..`、`chroot` 等基本机制。主要改动集中在挂载目标解析、虚拟 dentry 的创建与保护，以及卸载后的回收。

---

## 六、其他操作系统的参考

### 1. NuttX

NuttX 是面向嵌入式和实时系统的操作系统。

其 NSH shell 的 `mount` 命令可以自动创建挂载目标路径所需的伪目录。例如，即使 `/mnt` 不存在，也可以直接执行：

```text
mount -t vfat /dev/ram0 /mnt/fs
```

随后可以访问 `/mnt/fs`。

卸载后，该挂载路径不再存在。

特点：

- 不要求用户事先创建完整挂载路径。
- 通过 pseudo filesystem（伪文件系统）提供挂载路径。
- 自动创建目标路径。

但需要注意，文档描述的是 shell 命令的行为，不能据此断言其底层实现与 Linux 虚拟 dentry 方案相同。它可能是在底层挂载前先创建伪目录。

### 2. Zephyr

Zephyr 是另一个面向嵌入式设备的实时操作系统。

它的文件系统挂载结构 `struct fs_mount_t` 使用字符串保存挂载点：

```c
struct fs_mount_t {
    sys_dnode_t node;
    int type;
    const char *mnt_point;
    void *fs_data;
};
```

其路径分派机制会遍历挂载表，根据请求路径选择最长匹配的挂载路径，即 Longest Prefix Match（最长路径前缀匹配）。

例如：

```text
/virtual         → 文件系统 A
/virtual/system  → 文件系统 B
```

访问 `/virtual/system/data` 时，选择 `/virtual/system` 对应的文件系统 B。

特点：

- 挂载点是字符串，而不是父文件系统中的真实目录对象。
- 不要求在父文件系统中预先创建挂载目录。
- 通过挂载表和最长前缀匹配实现路径分派。

它与此前考虑的 Linux 字符串挂载表方案非常接近，但 Zephyr 的文件系统抽象比 Linux VFS 简单，不能直接照搬其实现。

---

## 七、总结与初步判断

目前可以归纳出三种不同思路：

| 方案 | 挂载点表示 | 是否要求父文件系统存在真实目录 |
|---|---|---|
| 传统 Linux / BSD | dentry / vnode | 是 |
| Zephyr | 字符串挂载路径 + 挂载表 | 否 |
| 本方案 | VFS 人工创建的虚拟 dentry | 否 |

NuttX 则提供了另一种参考：由挂载命令自动创建伪文件系统中的挂载路径。

本方案的主要优势在于：

**保留 Linux 原有的 dentry 树、mount tree 和路径遍历机制，只扩展挂载点的来源。真实目录存在时完全沿用原有逻辑；真实目录不存在时，由 VFS 创建一个只存在于内存中的虚拟目录项。**

这是一种比全面改造路径解析机制更局部的扩展方向，值得以 Linux 4.19.325 为基础进一步验证和实现。

