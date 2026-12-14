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

GDB_PORT="${GDB_PORT:-1234}"

if (exec 3<>"/dev/tcp/127.0.0.1/$GDB_PORT") 2>/dev/null; then
    exec 3>&-
    echo "GDB port $GDB_PORT is already in use. Stop the old QEMU/debug task first." >&2
    exit 1
fi

echo "Starting QEMU with GDB stub on port $GDB_PORT"

qemu-system-i386                \
    "${ACCEL_ARGS[@]}"          \
    -kernel "$ELF_FILE"         \
    -display none               \
    -serial stdio               \
    -monitor none               \
    -no-reboot                  \
    -gdb "tcp::$GDB_PORT"       \
    -S &
QEMU_PID=$!

cleanup() {
    kill "$QEMU_PID" 2>/dev/null || true
    wait "$QEMU_PID" 2>/dev/null || true
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

READY=false
for ((attempt = 0; attempt < 100; attempt++)); do
    if ! kill -0 "$QEMU_PID" 2>/dev/null; then
        echo "QEMU exited before its GDB port was ready" >&2
        exit 1
    fi

    if (exec 3<>"/dev/tcp/127.0.0.1/$GDB_PORT") 2>/dev/null; then
        exec 3>&-
        echo "QEMU_READY"
        READY=true
        break
    fi
    sleep 0.05
done

if [[ "$READY" != true ]]; then
    echo "Timed out waiting for QEMU GDB port $GDB_PORT" >&2
    exit 1
fi

wait "$QEMU_PID"

#-kernel build/fos.elf          让 QEMU 读取 ELF, 并根据 Multiboot 头加载内核
#-display none                  不创建图形窗口
#-serial stdio                  把 COM1 串口连接到当前终端
#-monitor none                  关闭 QEMU 监控器, 避免它和串口争用标准输入
#-no-reboot                     内核异常重启时直接退出, 便于发现问题
#-gdb tcp::1234                 在本机 1234 端口开放 GDB 调试服务
#-S                             QEMU 加载内核后立即暂停, 等待 GDB 连接

# QEMU_READY 只是给 VS Code 的后台任务一个"已经准备好"的信号, 不是内核输出, 内核真正的输出仍然是 "FOS stage 1: ..."