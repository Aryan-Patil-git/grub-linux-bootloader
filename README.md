# GRUB & x86 Linux Bootloader (`grub-linux-bootloader`)

[![CI](https://github.com/Aryan-Patil-git/grub-linux-bootloader/actions/workflows/ci.yml/badge.svg)](https://github.com/Aryan-Patil-git/grub-linux-bootloader/actions/workflows/ci.yml)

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

## Boot Chain Architecture

```mermaid
flowchart LR
    BIOS["x86 BIOS\n(0x7C00)"] --> S1["Stage 1 MBR\n(stage1.asm: A20 + INT 13h LBA)"]
    S1 --> S2["Stage 2 Loader\n(stage2.asm: Flat 32-bit GDT\nReal -> Protected Mode)"]
    S2 --> GRUB["GRUB2 / Multiboot1 &\nLinux bzImage Zero-Page\n(linux_boot.c, multiboot.h)"]
    Tools["bootctl CLI\n(inspect/create MBR,\ninspect bzImage, gen-grub-cfg)"] -.-> S1 & GRUB
```

## Reproducible Verification Output

Reproduce locally:
```bash
make all && make test
./build/bootctl create-mbr build/demo.img 2048 131072 133120 262144
./build/bootctl inspect-mbr build/demo.img
```

Observed output:
```text
Wrote valid 512-byte MBR to build/demo.img
MBR Image: build/demo.img
Signature: 0xaa55 (VALID)
Partitions (2 used, 1 active):
  #1  boot=*  type=0x83 (Linux native)  start_lba=2048        sectors=131072      CHS=0/32/33..8/73/1
  #2  boot=-  type=0x83 (Linux native)  start_lba=133120      sectors=262144      CHS=8/73/2..24/154/2
  #3  boot=-  type=0x00 (Empty       )  start_lba=0           sectors=0           CHS=0/0/0..0/0/0
  #4  boot=-  type=0x00 (Empty       )  start_lba=0           sectors=0           CHS=0/0/0..0/0/0
Validation: OK

Running grub-linux-bootloader unit tests...
  [PASS] test_chs_lba_roundtrip
  [PASS] test_mbr_build_parse_and_validate
  [PASS] test_mbr_rejects_overlap_and_bad_signature
  [PASS] test_linux_bzimage_header_and_zero_page
All grub-linux-bootloader tests passed!
```

## Known Limitations & Future Improvements

- **BIOS/MBR focus:** `stage1.asm` / `stage2.asm` target legacy 16-bit x86 BIOS Real Mode to 32-bit Protected Mode handoff, not 64-bit UEFI/Long Mode.
- **ISO/QEMU build dependencies:** Full assembly (`nasm`), GRUB2 ISO creation (`grub-mkrescue`, `xorriso`), and emulation (`qemu-system-i386`) require Linux or the provided `Dockerfile`.
- **Future work:** Add Long Mode (x86-64) paging setup, automated QEMU serial-console boot verification in CI, and GPT partition inspection in `bootctl`.
