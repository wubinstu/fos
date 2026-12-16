#!/usr/bin/env bash

timeout 3s qemu-system-x86_64   \
  -accel kvm                    \
  -display none                 \
  -nodefaults                   \
  -monitor none                 \
  -serial none                  \
  -S
