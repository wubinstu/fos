#!/usr/bin/env bash

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

gcc -m32                      \
    -ffreestanding            \
    -fno-pie                  \
    -fno-stack-protector      \
    -nostdlib                 \
    -no-pie                   \
    -Wl,-e,_start             \
    -Wl,--build-id=none       \
    -o $SCRIPT_DIR/probe.elf  \
    $SCRIPT_DIR/probe.c