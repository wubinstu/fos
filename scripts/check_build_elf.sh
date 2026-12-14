#!/bin/bash

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

# 预期输出 ELF 32-bit LSB executable
file $SCRIPT_DIR/../build/fos.elf

# 如果没有任何输出且返回码为 0, 表示 Multiboot 1 头有效, 这里只把 GRUB 当作格式检查工具, 不制作 ISO
grub-file --is-x86-multiboot $SCRIPT_DIR/../build/fos.elf