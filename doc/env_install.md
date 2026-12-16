# FOS 玩具内核开发环境安装

本文档只负责**安装环境与基础验证**，不展开内核启动、QEMU 调试和 ISO 制作。

安装完成后的学习入口：

- [总体纲领](stage/00_title.md)
- [第一阶段：第一个能输出、能调试的内核](stage/01_first_kernel.md)

## 1. 安装目标

当前机器环境为 x86-64 Linux，使用 Bash 和 code-server，不需要图形桌面。

开发目标是构建一个 **x86 32-bit 保护模式玩具内核**。第一阶段使用 CMake 生成带符号的 ELF，在 ELF 中放置最小 Multiboot 1 头，再由 QEMU 的 `-kernel` 加载；GRUB 和 ISO 放到后续阶段，因此相关工具虽然安装，但现在不必学习其用法。

## 2. 安装基础工具

执行：

```bash
sudo apt update
sudo apt install -y \
  build-essential \
  cmake make ninja-build \
  gdb git python3 \
  gcc-multilib g++-multilib \
  qemu-system-x86 \
  nasm \
  grub-pc-bin grub-efi-amd64-bin \
  xorriso mtools
```

各组件的作用：

| 组件 | 用途 |
|---|---|
| `build-essential` | GCC、G++、Make、libc 开发包等基础工具 |
| `cmake`、`ninja-build` | 项目构建系统 |
| `gdb` | 后续进行内核源码级调试 |
| `gcc-multilib`、`g++-multilib` | 提供 32-bit 编译和链接支持 |
| `qemu-system-x86` | 运行 x86/x86-64 虚拟机；Ubuntu 26.04 使用这个包名 |
| `nasm` | 编写 x86 汇编；如果全部使用 GCC 的 GNU 汇编语法，可以不装 |
| `grub-pc-bin`、`grub-efi-amd64-bin` | 后续制作 BIOS/UEFI 启动镜像时使用 |
| `xorriso`、`mtools` | 后续制作 ISO 和操作 FAT 镜像时使用 |

暂时不需要安装 Linux 内核头文件、Qt、VirtualBox 或 VMware。内核使用 freestanding 方式编译，不链接宿主机的 glibc。

## 3. 验证工具安装

执行：

```bash
gcc --version
g++ --version
ld --version
cmake --version
ninja --version
gdb --version
nasm -v
qemu-system-x86_64 --version
qemu-system-i386 --version
grub-mkrescue --version
xorriso -version 2>&1 | head -n 3
```

能够显示版本号即表示对应命令可用。

## 4. 验证 32-bit freestanding 工具链

当前 `test/env_install/build.sh` 已经包含这项验证。执行：

```bash
bash test/env_install/build.sh
file test/env_install/probe.elf
```

预期输出包含：

```text
ELF 32-bit LSB executable
```

这个探针不会输出文字，也不会制作 ISO。它只验证：

- GCC 能生成 32-bit 目标文件。
- 链接器能生成 32-bit ELF。
- 当前参数适合 freestanding 内核。

如果手动重新执行，等价命令是：

```bash
gcc -m32 \
  -ffreestanding \
  -fno-pie \
  -fno-stack-protector \
  -nostdlib \
  -no-pie \
  -Wl,-e,_start \
  -Wl,--build-id=none \
  -o test/env_install/probe.elf \
  test/env_install/probe.c
```

## 5. 验证 KVM

KVM 不是必需条件。没有 KVM 时，QEMU 可以使用 TCG 软件模拟，足够完成本教程。

检查设备：

```bash
ls -l /dev/kvm
```

如果设备存在但当前用户不可访问，可以执行：

```bash
sudo usermod -aG kvm "$USER"
```

然后退出当前会话并重新登录，使组权限生效。

测试 KVM：

```bash
timeout 3s qemu-system-x86_64 \
  -accel kvm \
  -display none \
  -nodefaults \
  -monitor none \
  -serial none \
  -S
```

返回码为 `124` 表示 QEMU 正常运行了 3 秒，随后被 `timeout` 结束，通常说明 KVM 可用。

如果出现：

```text
Could not access KVM kernel module
```

或者当前是容器、嵌套虚拟化不可用，直接使用 TCG 即可。第一阶段脚本会自动处理，不需要现在修改任何系统配置。

## 6. 安装阶段常见问题

### `qemu-system-x86_64: command not found`

Ubuntu 26.04 应安装：

```bash
sudo apt install qemu-system-x86
```

不要只安装名字相似的 `qemu-system-x86-64`，这个系统上可能不存在该包。

### 编译 32-bit 代码时缺少头文件或运行库

执行：

```bash
sudo apt install gcc-multilib g++-multilib
```

### 链接时出现 i386/x86-64 架构不匹配

确认编译和链接阶段都使用 `-m32`。当前 `test/env_install/build.sh` 已经同时包含编译和链接参数，可以直接作为参考。

### 后续提示缺少 GRUB、`xorriso` 或 `mtools`

这些是制作 ISO 时才需要的工具：

```bash
sudo apt install grub-pc-bin grub-efi-amd64-bin xorriso mtools
```

安装即可，不需要在第一阶段学习它们。

## 7. 安装完成检查清单

- [ ] `gcc -m32` 可以编译 freestanding 代码。
- [ ] `bash test/env_install/build.sh` 能生成 `test/env_install/probe.elf`。
- [ ] `file test/env_install/probe.elf` 显示 32-bit ELF。
- [ ] `cmake --version` 和 `ninja --version` 正常。
- [ ] `qemu-system-x86_64 --version` 和 `qemu-system-i386 --version` 正常。
- [ ] `gdb --version` 正常。
- [ ] 已知 KVM 当前可用，或知道可以退回 TCG。

完成后进入 [第一阶段教程](stage/01_first_kernel.md)，开始构建第一个有实际输出的内核。
