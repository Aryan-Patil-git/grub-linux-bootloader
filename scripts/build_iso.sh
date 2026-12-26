#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${BUILD_DIR:-build}"
mkdir -p "${BUILD_DIR}/iso/boot/grub"

echo "[1/3] Assembling Stage 1 (MBR) and Stage 2 (Protected Mode) with NASM..."
nasm -f bin src/core/stage1.asm -o "${BUILD_DIR}/stage1.bin"
nasm -f bin src/core/stage2.asm -o "${BUILD_DIR}/stage2.bin"

echo "[2/3] Creating raw BIOS disk image (${BUILD_DIR}/bootdisk.img)..."
dd if=/dev/zero of="${BUILD_DIR}/bootdisk.img" bs=512 count=2880 status=none
dd if="${BUILD_DIR}/stage1.bin" of="${BUILD_DIR}/bootdisk.img" bs=512 count=1 conv=notrunc status=none
dd if="${BUILD_DIR}/stage2.bin" of="${BUILD_DIR}/bootdisk.img" bs=512 seek=1 conv=notrunc status=none

echo "[3/3] Building GRUB2 rescue ISO (${BUILD_DIR}/grub-linux.iso)..."
cp grub/grub.cfg "${BUILD_DIR}/iso/boot/grub/grub.cfg"
if [ -n "${KERNEL_IMAGE:-}" ] && [ -f "${KERNEL_IMAGE}" ]; then
    cp "${KERNEL_IMAGE}" "${BUILD_DIR}/iso/boot/vmlinuz"
fi
if [ -n "${INITRD_IMAGE:-}" ] && [ -f "${INITRD_IMAGE}" ]; then
    cp "${INITRD_IMAGE}" "${BUILD_DIR}/iso/boot/initramfs.cpio.gz"
fi

if command -v grub-mkrescue >/dev/null 2>&1; then
    grub-mkrescue -o "${BUILD_DIR}/grub-linux.iso" "${BUILD_DIR}/iso"
    echo "Built ${BUILD_DIR}/grub-linux.iso"
else
    echo "Warning: grub-mkrescue not found; skipped ISO generation."
fi
