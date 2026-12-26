#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-disk}"
BUILD_DIR="${BUILD_DIR:-build}"

if [ "${MODE}" = "iso" ]; then
    qemu-system-i386 -cdrom "${BUILD_DIR}/grub-linux.iso" -m 256M -nographic -serial mon:stdio
else
    qemu-system-i386 -drive format=raw,file="${BUILD_DIR}/bootdisk.img" -m 128M
fi
