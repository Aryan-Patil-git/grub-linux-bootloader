# GRUB & x86 Linux Bootloader (`grub-linux-bootloader`)

Reference project inspired by **Project: Coding a GRUB bootloader for booting Linux** (`https://youtu.be/ukIajayMv5U`).

Implements both the low-level x86 BIOS/MBR boot chain (`stage1.asm` $\rightarrow$ `stage2.asm` protected-mode transition) and GRUB2 / Linux x86 Boot Protocol tooling (`bootctl`, MBR/CHS/LBA parser & validator, Linux `bzImage` setup-header & zero-page builder, and GRUB rescue ISO builder).

## Architecture

```text
grub-linux-bootloader/
├── src/
│   ├── core/
│   │   ├── stage1.asm      # 512-byte x86 MBR at 0x7C00 (A20 gate, INT 13h LBA DAP read)
│   │   ├── stage2.asm      # Flat 32-bit GDT & Real Mode -> Protected Mode handoff
│   │   ├── mbr.h / mbr.c   # MBR partition table parser, CHS/LBA math, overlap validator
│   │   ├── multiboot.h     # Multiboot1 & Linux x86 boot_params protocol definitions
│   │   └── linux_boot.c    # Linux bzImage header parser & 4KB zero-page builder
│   ├── interfaces/
│   │   └── bootctl.c       # CLI: inspect-mbr, create-mbr, inspect-bzimage, gen-grub-cfg
│   └── utils/
│       └── io.h / io.c     # Endian helpers, binary I/O, hexdump
├── grub/grub.cfg           # GRUB2 menu configuration with serial + VGA console
├── scripts/
│   ├── build_iso.sh        # Builds raw MBR disk image (nasm) + GRUB2 ISO (grub-mkrescue)
│   └── run_qemu.sh         # Boots raw disk or GRUB ISO in QEMU
├── tests/test_bootloader.c # Native C unit tests
├── Dockerfile              # Full Linux toolchain (nasm, gcc, grub-pc-bin, xorriso, qemu)
└── Makefile
```

## Quickstart

### Host C Tooling & Unit Tests (Windows / Linux / macOS)

```bash
gcc -std=c11 -Wall -Wextra -Werror -O2 -o build/bootctl src/core/mbr.c src/core/linux_boot.c src/utils/io.c src/interfaces/bootctl.c
gcc -std=c11 -Wall -Wextra -Werror -O2 -o build/test_bootloader src/core/mbr.c src/core/linux_boot.c src/utils/io.c tests/test_bootloader.c
./build/test_bootloader
```

### Full x86 Assembly + GRUB2 ISO Build (Linux or Docker)

```bash
docker build -t grub-linux-bootloader .
# Or natively on Linux with nasm + grub-mkrescue + qemu-system-i386:
bash scripts/build_iso.sh
bash scripts/run_qemu.sh disk
```
