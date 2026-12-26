#include "../core/mbr.h"
#include "../core/multiboot.h"
#include "../utils/io.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog) {
    fprintf(stderr,
            "Usage:\n"
            "  %s inspect-mbr <image_file>\n"
            "  %s create-mbr <out_file> <boot_start_lba> <boot_sectors> [root_start_lba root_sectors]\n"
            "  %s inspect-bzimage <bzImage_file>\n"
            "  %s gen-grub-cfg <out_file> <kernel_path> <initrd_path> <root_dev>\n",
            prog, prog, prog, prog);
}

static int cmd_inspect_mbr(const char *path) {
    uint8_t raw[MBR_SIZE];
    size_t n = 0;
    if (read_file_bytes(path, raw, sizeof(raw), &n) != 0 || n < MBR_SIZE) {
        fprintf(stderr, "Error: could not read 512-byte MBR from '%s' (read %lu bytes)\n", path, (unsigned long)n);
        return 1;
    }
    MbrSector mbr;
    mbr_parse(raw, &mbr);
    MbrValidation val;
    bool ok = mbr_validate(&mbr, 0, &val);

    printf("MBR Image: %s\n", path);
    printf("Signature: 0x%04x (%s)\n", mbr.signature, val.valid_signature ? "VALID" : "INVALID");
    printf("Partitions (%d used, %d active):\n", val.used_count, val.active_count);
    for (size_t i = 0; i < MBR_PARTITION_COUNT; ++i) {
        const MbrPartition *p = &mbr.partitions[i];
        ChsAddress start_chs, end_chs;
        decode_chs(p->first_chs, &start_chs);
        decode_chs(p->last_chs, &end_chs);
        printf("  #%u  boot=%s  type=0x%02x (%-12s)  start_lba=%-10u  sectors=%-10u  CHS=%u/%u/%u..%u/%u/%u\n",
               (unsigned)(i + 1),
               p->status == PART_STATUS_BOOTABLE ? "*" : "-",
               p->part_type,
               mbr_partition_type_name(p->part_type),
               p->first_lba,
               p->sector_count,
               start_chs.cylinder, start_chs.head, start_chs.sector,
               end_chs.cylinder, end_chs.head, end_chs.sector);
    }
    if (!ok) {
        fprintf(stderr, "Validation FAILED: %s\n", val.error_msg);
        return 2;
    }
    printf("Validation: OK\n");
    return 0;
}

static int cmd_create_mbr(int argc, char **argv) {
    if (argc < 5) {
        print_usage(argv[0]);
        return 1;
    }
    const char *out_path = argv[2];
    uint32_t boot_lba = (uint32_t)strtoul(argv[3], NULL, 0);
    uint32_t boot_cnt = (uint32_t)strtoul(argv[4], NULL, 0);

    MbrSector mbr;
    mbr_init_empty(&mbr);
    mbr_set_partition(&mbr, 0, true, PART_TYPE_LINUX, boot_lba, boot_cnt);

    if (argc >= 7) {
        uint32_t root_lba = (uint32_t)strtoul(argv[5], NULL, 0);
        uint32_t root_cnt = (uint32_t)strtoul(argv[6], NULL, 0);
        mbr_set_partition(&mbr, 1, false, PART_TYPE_LINUX, root_lba, root_cnt);
    }

    MbrValidation val;
    if (!mbr_validate(&mbr, 0, &val)) {
        fprintf(stderr, "Error: invalid partition layout: %s\n", val.error_msg);
        return 1;
    }

    uint8_t raw[MBR_SIZE];
    mbr_serialize(&mbr, raw);
    if (write_file_bytes(out_path, raw, sizeof(raw)) != 0) {
        fprintf(stderr, "Error: failed to write '%s'\n", out_path);
        return 1;
    }
    printf("Wrote valid 512-byte MBR to %s\n", out_path);
    return 0;
}

static int cmd_inspect_bzimage(const char *path) {
    uint8_t buf[4096];
    size_t n = 0;
    if (read_file_bytes(path, buf, sizeof(buf), &n) != 0 || n < LINUX_MIN_HEADER_BYTES) {
        fprintf(stderr, "Error: could not read Linux bzImage header from '%s'\n", path);
        return 1;
    }
    LinuxSetupHeader hdr;
    linux_parse_setup_header(buf, n, &hdr);
    LinuxKernelValidation val;
    bool ok = linux_validate_setup_header(&hdr, 0, &val);

    printf("Linux Kernel Image: %s\n", path);
    printf("  boot_flag        : 0x%04x (%s)\n", hdr.boot_flag, val.valid_boot_flag ? "OK" : "BAD");
    printf("  header_magic     : 0x%08x (%s)\n", hdr.header_magic, val.valid_hdrs_magic ? "HdrS" : "BAD");
    printf("  protocol_version : %u.%02u (0x%04x)\n",
           (hdr.protocol_version >> 8) & 0xFFu, hdr.protocol_version & 0xFFu, hdr.protocol_version);
    printf("  setup_sects      : %u (protected-mode offset: 0x%x)\n",
           hdr.setup_sects, val.protected_mode_offset);
    printf("  loadflags        : 0x%02x (LOADED_HIGH=%s)\n",
           hdr.loadflags, val.supports_high_load ? "yes" : "no");
    printf("  code32_start     : 0x%08x\n", hdr.code32_start);
    printf("  relocatable      : %u (align=0x%x)\n", hdr.relocatable_kernel, hdr.kernel_alignment);
    if (!ok) {
        fprintf(stderr, "Validation FAILED: %s\n", val.error_msg);
        return 2;
    }
    printf("Validation: OK\n");
    return 0;
}

static int cmd_gen_grub_cfg(const char *out_path, const char *kernel, const char *initrd, const char *root_dev) {
    FILE *fp = fopen(out_path, "wb");
    if (!fp) {
        fprintf(stderr, "Error: cannot open '%s' for writing\n", out_path);
        return 1;
    }
    fprintf(fp,
            "set timeout=5\n"
            "set default=0\n"
            "serial --unit=0 --speed=115200 --word=8 --parity=no --stop=1\n"
            "terminal_input console serial\n"
            "terminal_output console serial\n\n"
            "menuentry \"Custom Linux (GRUB Bootloader)\" {\n"
            "    insmod gzio\n"
            "    insmod part_msdos\n"
            "    insmod ext2\n"
            "    linux %s root=%s ro console=tty0 console=ttyS0,115200n8\n"
            "    initrd %s\n"
            "}\n\n"
            "menuentry \"Custom Linux (Recovery Shell)\" {\n"
            "    linux %s root=%s rw init=/bin/sh console=tty0 console=ttyS0,115200n8\n"
            "    initrd %s\n"
            "}\n",
            kernel, root_dev, initrd,
            kernel, root_dev, initrd);
    fclose(fp);
    printf("Generated GRUB config at %s\n", out_path);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }
    if (strcmp(argv[1], "inspect-mbr") == 0 && argc >= 3) {
        return cmd_inspect_mbr(argv[2]);
    }
    if (strcmp(argv[1], "create-mbr") == 0) {
        return cmd_create_mbr(argc, argv);
    }
    if (strcmp(argv[1], "inspect-bzimage") == 0 && argc >= 3) {
        return cmd_inspect_bzimage(argv[2]);
    }
    if (strcmp(argv[1], "gen-grub-cfg") == 0 && argc >= 6) {
        return cmd_gen_grub_cfg(argv[2], argv[3], argv[4], argv[5]);
    }
    print_usage(argv[0]);
    return 1;
}
