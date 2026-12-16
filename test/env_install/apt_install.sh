#!/usr/bin/env bash
set -euo pipefail

sudo apt update
sudo apt install -y                 \
  build-essential                   \
  cmake make ninja-build            \
  gdb git python3                   \
  gcc-multilib g++-multilib         \
  qemu-system-x86                   \
  nasm                              \
  grub-pc-bin grub-efi-amd64-bin    \
  xorriso mtools


# build-essential:                    GCC, G++, Make, libc 开发包等基础工具
# cmake, ninja-build:                 项目构建系统
# gdb:                                后续进行内核源码级调试
# gcc-multilib, `g++-multilib:        提供 32-bit 编译和链接支持
# qemu-system-x86:                    运行 x86/x86-64 虚拟机；Ubuntu 26.04 使用这个包名
# nasm:                               编写 x86 汇编, 如果全部使用 GCC 的 GNU 汇编语法, 可以不装
# grub-pc-bin, grub-efi-amd64-bin:    后续制作 BIOS/UEFI 启动镜像时使用
# xorriso, mtools                     后续制作 ISO 和操作 FAT 镜像时使用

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
