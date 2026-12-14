#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ELF_FILE="${1:-$ROOT_DIR/build/fos.elf}"

if [[ ! -f "$ELF_FILE" ]]; then
    echo "Missing $ELF_FILE. Run: cmake --build build" >&2
    exit 1
fi

ACCEL_ARGS=()
if [[ -r /dev/kvm && -w /dev/kvm ]]; then
    ACCEL_ARGS=(-accel kvm)
fi

exec qemu-system-i386           \
    "${ACCEL_ARGS[@]}"          \
    -kernel     "$ELF_FILE"     \
    -display    none            \
    -serial     stdio           \
    -monitor    none            \
    -no-reboot

#-kernel build/fos.elf          让 QEMU 读取 ELF, 并根据 Multiboot 头加载内核
#-display none                  不创建图形窗口
#-serial stdio                  把 COM1 串口连接到当前终端
#-monitor none                  关闭 QEMU 监控器, 避免它和串口争用标准输入
#-no-reboot                     内核异常重启时直接退出, 便于发现问题