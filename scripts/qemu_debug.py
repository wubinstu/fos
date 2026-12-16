#!/usr/bin/env python3
"""Start QEMU with a GDB stub and wait until VS Code can connect."""

import signal
import socket
import subprocess
import sys
import time

sys.dont_write_bytecode = True

from qemu_common import (
    load_gdb_address,
    qemu_command,
    report_error,
    resolve_elf_file,
)


def address_is_open(host, port):
    try:
        with socket.create_connection((host, port), timeout=0.2):
            return True
    except OSError:
        return False


def handle_sigterm(_signum, _frame):
    raise SystemExit(143)


def handle_sigint(_signum, _frame):
    raise KeyboardInterrupt


def stop_qemu(process):
    if process.poll() is not None:
        return
    process.terminate()
    try:
        process.wait(timeout=5)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()


def main():
    if len(sys.argv) > 2:
        print("Usage: qemu_debug.py [kernel.elf]", file=sys.stderr)
        return 2

    process = None
    try:
        elf_file = resolve_elf_file(sys.argv[1] if len(sys.argv) == 2 else None)
        host, port = load_gdb_address()

        if address_is_open(host, port):
            raise RuntimeError(
                f"GDB address {host}:{port} is already in use. "
                "Stop the old QEMU/debug task first."
            )

        print(f"Starting QEMU with GDB stub on {host}:{port}", flush=True)
        command = qemu_command(elf_file)
        command.extend(["-gdb", f"tcp:{host}:{port}", "-S"])
        process = subprocess.Popen(command)

        signal.signal(signal.SIGTERM, handle_sigterm)
        signal.signal(signal.SIGINT, handle_sigint)

        for _ in range(100):
            return_code = process.poll()
            if return_code is not None:
                raise RuntimeError(
                    f"QEMU exited before its GDB port was ready (exit code {return_code})"
                )
            if address_is_open(host, port):
                print("QEMU_READY", flush=True)
                return process.wait()
            time.sleep(0.05)

        raise RuntimeError(f"Timed out waiting for QEMU GDB address {host}:{port}")
    except KeyboardInterrupt:
        return 130
    except (OSError, RuntimeError) as error:
        report_error(error)
        return 1
    finally:
        if process is not None:
            stop_qemu(process)


if __name__ == "__main__":
    sys.exit(main())
