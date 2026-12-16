#!/usr/bin/env python3
"""Shared helpers for the QEMU launch scripts."""

import json
import os
import sys
from pathlib import Path

ROOT_DIR = Path(__file__).resolve().parent.parent
SETTINGS_FILE = ROOT_DIR / ".vscode" / "settings.json"
DEFAULT_ELF_FILE = ROOT_DIR / "build" / "fos.elf"


def strip_jsonc_comments(text):
    """Remove JSONC comments without touching comment-like text in strings."""
    output = []
    index = 0
    in_string = False
    escaped = False

    while index < len(text):
        char = text[index]
        next_char = text[index + 1] if index + 1 < len(text) else ""

        if in_string:
            output.append(char)
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == '"':
                in_string = False
            index += 1
            continue

        if char == '"':
            in_string = True
            output.append(char)
            index += 1
        elif char == "/" and next_char == "/":
            index += 2
            while index < len(text) and text[index] not in "\r\n":
                index += 1
        elif char == "/" and next_char == "*":
            index += 2
            while index < len(text):
                if text[index] == "*" and text[index + 1:index + 2] == "/":
                    index += 2
                    break
                if text[index] in "\r\n":
                    output.append(text[index])
                index += 1
            else:
                raise RuntimeError("Unterminated block comment in JSONC input")
        else:
            output.append(char)
            index += 1

    return "".join(output)


def strip_trailing_commas(text):
    """Remove commas before a closing object/array, except inside strings."""
    output = []
    index = 0
    in_string = False
    escaped = False

    while index < len(text):
        char = text[index]

        if in_string:
            output.append(char)
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == '"':
                in_string = False
            index += 1
            continue

        if char == '"':
            in_string = True
            output.append(char)
            index += 1
            continue

        if char == ",":
            lookahead = index + 1
            while lookahead < len(text) and text[lookahead].isspace():
                lookahead += 1
            if lookahead < len(text) and text[lookahead] in "}]":
                index += 1
                continue

        output.append(char)
        index += 1

    return "".join(output)


def load_jsonc(path):
    """Load the JSONC format used by VS Code settings files."""
    try:
        text = path.read_text(encoding="utf-8-sig")
        text = strip_trailing_commas(strip_jsonc_comments(text))
        return json.loads(text)
    except json.JSONDecodeError as error:
        raise RuntimeError(f"Invalid JSONC in {path}: {error}") from error


def load_gdb_address():
    """Read the single GDB host/port definition from the workspace settings."""
    try:
        settings = load_jsonc(SETTINGS_FILE)
    except (OSError, RuntimeError) as error:
        raise RuntimeError(f"Cannot read {SETTINGS_FILE}: {error}") from error

    try:
        host = settings["fos.gdbHost"]
        port = settings["fos.gdbPort"]
    except KeyError as error:
        raise RuntimeError(f"Missing setting {error.args[0]} in {SETTINGS_FILE}") from error

    if not isinstance(host, str) or not host or any(char.isspace() for char in host):
        raise RuntimeError("fos.gdbHost must be a non-empty host without whitespace")
    if isinstance(port, bool) or not isinstance(port, int) or not 1 <= port <= 65535:
        raise RuntimeError("fos.gdbPort must be an integer between 1 and 65535")

    return host, port


def resolve_elf_file(argument):
    """Resolve and validate the kernel ELF path."""
    elf_file = Path(argument).expanduser() if argument else DEFAULT_ELF_FILE
    if not elf_file.is_file():
        raise RuntimeError(f"Missing {elf_file}. Run: cmake --build build")
    return str(elf_file.resolve())


def acceleration_args():
    """Use KVM only when the current user can access /dev/kvm."""
    kvm_device = Path("/dev/kvm")
    if kvm_device.exists() and os.access(kvm_device, os.R_OK | os.W_OK):
        return ["-accel", "kvm"]
    return []


def qemu_command(elf_file):
    """Build the common qemu-system-i386 argument vector."""
    return [
        "qemu-system-i386",
        *acceleration_args(),
        "-kernel",
        elf_file,
        "-display",
        "none",
        "-serial",
        "stdio",
        "-monitor",
        "none",
        "-no-reboot",
    ]


def report_error(error):
    print(f"Error: {error}", file=sys.stderr)
