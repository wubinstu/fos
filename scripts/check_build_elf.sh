#!/usr/bin/env bash

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ELF_FILE="$ROOT_DIR/build/fos.elf"

# 预期输出 ELF 32-bit LSB executable
file $ELF_FILE

# 如果没有任何输出且返回码为 0, 表示 Multiboot 1 头有效, 这里只把 GRUB 当作格式检查工具, 不制作 ISO
grub-file --is-x86-multiboot $ELF_FILE