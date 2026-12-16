#!/usr/bin/env python3
"""Build the QEMU command line and replace this process with QEMU."""

import os
import sys

sys.dont_write_bytecode = True

from qemu_common import qemu_command, report_error, resolve_elf_file


def main():
    if len(sys.argv) > 2:
        print("Usage: qemu_run.py [kernel.elf]", file=sys.stderr)
        return 2

    try:
        elf_file = resolve_elf_file(sys.argv[1] if len(sys.argv) == 2 else None)
        command = qemu_command(elf_file)
        os.execvp(command[0], command)
    except (OSError, RuntimeError) as error:
        report_error(error)
        return 1


if __name__ == "__main__":
    sys.exit(main())
