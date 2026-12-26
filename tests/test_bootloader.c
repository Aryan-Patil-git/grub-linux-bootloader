#include "../src/core/mbr.h"
#include "../src/core/multiboot.h"
#include "../src/utils/io.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_chs_lba_roundtrip(void) {
    ChsAddress chs;
    uint8_t encoded[3];
    ChsAddress decoded;

    lba_to_chs(0, 255, 63, &chs);
    assert(chs.cylinder == 0 && chs.head == 0 && chs.sector == 1);
    encode_chs(&chs, encoded);
    decode_chs(encoded, &decoded);
    assert(decoded.cylinder == 0 && decoded.head == 0 && decoded.sector == 1);

    lba_to_chs(2048, 255, 63, &chs);
    encode_chs(&chs, encoded);
    decode_chs(encoded, &decoded);
    assert(decoded.cylinder == chs.cylinder);
    assert(decoded.head == chs.head);
    assert(decoded.sector == chs.sector);

    /* Large LBA saturates CHS to 1023/254/63 per MBR spec */
    lba_to_chs(50000000u, 255, 63, &chs);
    assert(chs.cylinder == 1023u && chs.head == 254u && chs.sector == 63u);
    printf("  [PASS] test_chs_lba_roundtrip\n");
}

static void test_mbr_build_parse_and_validate(void) {
    MbrSector mbr;
    mbr_init_empty(&mbr);
    assert(mbr_set_partition(&mbr, 0, true, PART_TYPE_LINUX, 2048, 102400) == 0);
    assert(mbr_set_partition(&mbr, 1, false, PART_TYPE_LINUX_SWAP, 104448, 65536) == 0);

    uint8_t raw[MBR_SIZE];
    assert(mbr_serialize(&mbr, raw) == 0);
    assert(raw[510] == 0x55 && raw[511] == 0xAA);

    MbrSector parsed;
    assert(mbr_parse(raw, &parsed) == 0);
    assert(parsed.signature == MBR_SIGNATURE_MAGIC);
    assert(parsed.partitions[0].status == PART_STATUS_BOOTABLE);
    assert(parsed.partitions[0].first_lba == 2048u);
    assert(parsed.partitions[0].sector_count == 102400u);
    assert(parsed.partitions[1].part_type == PART_TYPE_LINUX_SWAP);

    MbrValidation val;
    assert(mbr_validate(&parsed, 200000u, &val));
    assert(val.valid_signature);
    assert(val.used_count == 2);
    assert(val.active_count == 1);
    assert(val.active_index == 0);
    assert(!val.has_overlap);
    printf("  [PASS] test_mbr_build_parse_and_validate\n");
}

static void test_mbr_rejects_overlap_and_bad_signature(void) {
    MbrSector mbr;
    mbr_init_empty(&mbr);
    mbr_set_partition(&mbr, 0, true, PART_TYPE_LINUX, 2048, 10000);
    mbr_set_partition(&mbr, 1, false, PART_TYPE_LINUX, 5000, 10000);

    MbrValidation val;
    assert(!mbr_validate(&mbr, 100000u, &val));
    assert(val.has_overlap);

    mbr_init_empty(&mbr);
    mbr.signature = 0x1234u;
    assert(!mbr_validate(&mbr, 100000u, &val));
    assert(!val.valid_signature);
    printf("  [PASS] test_mbr_rejects_overlap_and_bad_signature\n");
}

static void test_linux_bzimage_header_and_zero_page(void) {
    uint8_t fake_bzimage[4096];
    memset(fake_bzimage, 0, sizeof(fake_bzimage));

    fake_bzimage[LINUX_SETUP_SECTS_OFFSET] = 4u;
    write_le16(fake_bzimage + LINUX_BOOT_FLAG_OFFSET, LINUX_BOOT_FLAG_MAGIC);
    write_le32(fake_bzimage + LINUX_HEADER_MAGIC_OFFSET, LINUX_HEADER_MAGIC);
    write_le16(fake_bzimage + LINUX_VERSION_OFFSET, 0x020Fu);
    fake_bzimage[LINUX_LOADFLAGS_OFFSET] = LINUX_LOADFLAG_LOADED_HIGH;
    write_le32(fake_bzimage + LINUX_CODE32_START_OFFSET, 0x00100000u);
    write_le32(fake_bzimage + LINUX_KERNEL_ALIGN_OFFSET, 0x00200000u);
    fake_bzimage[LINUX_RELOCATABLE_OFFSET] = 1u;

    LinuxSetupHeader hdr;
    assert(linux_parse_setup_header(fake_bzimage, sizeof(fake_bzimage), &hdr) == 0);
    LinuxKernelValidation val;
    assert(linux_validate_setup_header(&hdr, sizeof(fake_bzimage), &val));
    assert(val.valid_boot_flag && val.valid_hdrs_magic && val.supports_high_load);
    assert(val.protected_mode_offset == 2560u);

    uint8_t zero_page[LINUX_ZERO_PAGE_SIZE];
    assert(linux_build_zero_page(fake_bzimage, sizeof(fake_bzimage),
                                 0x00020000u, 0x01000000u, 1048576u, zero_page) == 0);
    assert(zero_page[LINUX_TYPE_OF_LOADER_OFFSET] == LINUX_LOADER_ID_CUSTOM);
    assert(read_le32(zero_page + LINUX_CMD_LINE_PTR_OFFSET) == 0x00020000u);
    assert(read_le32(zero_page + LINUX_RAMDISK_IMAGE_OFFSET) == 0x01000000u);
    assert(read_le32(zero_page + LINUX_RAMDISK_SIZE_OFFSET) == 1048576u);

    uint32_t flags = MULTIBOOT_FLAG_ALIGN | MULTIBOOT_FLAG_MEMINFO;
    uint32_t csum = multiboot_checksum(flags);
    assert((uint32_t)(MULTIBOOT_HEADER_MAGIC + flags + csum) == 0u);
    printf("  [PASS] test_linux_bzimage_header_and_zero_page\n");
}

int main(void) {
    printf("Running grub-linux-bootloader unit tests...\n");
    test_chs_lba_roundtrip();
    test_mbr_build_parse_and_validate();
    test_mbr_rejects_overlap_and_bad_signature();
    test_linux_bzimage_header_and_zero_page();
    printf("All grub-linux-bootloader tests passed!\n");
    return 0;
}
