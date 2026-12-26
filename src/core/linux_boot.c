#include "multiboot.h"
#include "../utils/io.h"

#include <stdio.h>
#include <string.h>

int linux_parse_setup_header(const uint8_t *image, size_t image_len, LinuxSetupHeader *out) {
    if (!image || !out || image_len < LINUX_MIN_HEADER_BYTES) {
        return -1;
    }
    memset(out, 0, sizeof(*out));
    out->setup_sects        = image[LINUX_SETUP_SECTS_OFFSET];
    out->boot_flag          = read_le16(image + LINUX_BOOT_FLAG_OFFSET);
    out->header_magic       = read_le32(image + LINUX_HEADER_MAGIC_OFFSET);
    out->protocol_version   = read_le16(image + LINUX_VERSION_OFFSET);
    out->type_of_loader     = image[LINUX_TYPE_OF_LOADER_OFFSET];
    out->loadflags          = image[LINUX_LOADFLAGS_OFFSET];
    out->code32_start       = read_le32(image + LINUX_CODE32_START_OFFSET);
    out->ramdisk_image      = read_le32(image + LINUX_RAMDISK_IMAGE_OFFSET);
    out->ramdisk_size       = read_le32(image + LINUX_RAMDISK_SIZE_OFFSET);
    out->heap_end_ptr       = read_le16(image + LINUX_HEAP_END_PTR_OFFSET);
    out->cmd_line_ptr       = read_le32(image + LINUX_CMD_LINE_PTR_OFFSET);
    out->initrd_addr_max    = read_le32(image + LINUX_INITRD_ADDR_MAX_OFF);
    out->kernel_alignment   = read_le32(image + LINUX_KERNEL_ALIGN_OFFSET);
    out->relocatable_kernel = image[LINUX_RELOCATABLE_OFFSET];
    out->cmdline_size       = read_le32(image + LINUX_CMDLINE_SIZE_OFFSET);
    return 0;
}

bool linux_validate_setup_header(const LinuxSetupHeader *hdr, size_t image_len,
                                 LinuxKernelValidation *report) {
    LinuxKernelValidation local;
    memset(&local, 0, sizeof(local));

    if (!hdr) {
        snprintf(local.error_msg, sizeof(local.error_msg), "NULL setup header");
        if (report) {
            *report = local;
        }
        return false;
    }

    local.valid_boot_flag = (hdr->boot_flag == LINUX_BOOT_FLAG_MAGIC);
    local.valid_hdrs_magic = (hdr->header_magic == LINUX_HEADER_MAGIC);
    local.supports_high_load = (hdr->loadflags & LINUX_LOADFLAG_LOADED_HIGH) != 0;

    uint32_t sects = (hdr->setup_sects == 0) ? 4u : (uint32_t)hdr->setup_sects;
    local.setup_bytes = (sects + 1u) * 512u;
    local.protected_mode_offset = local.setup_bytes;

    bool ok = true;
    if (!local.valid_boot_flag) {
        ok = false;
        snprintf(local.error_msg, sizeof(local.error_msg),
                 "Invalid boot_flag 0x%04x (expected 0xAA55)", hdr->boot_flag);
    } else if (!local.valid_hdrs_magic) {
        ok = false;
        snprintf(local.error_msg, sizeof(local.error_msg),
                 "Invalid Linux setup magic 0x%08x (expected 'HdrS')", hdr->header_magic);
    } else if (hdr->protocol_version < 0x0206u) {
        ok = false;
        snprintf(local.error_msg, sizeof(local.error_msg),
                 "Unsupported Linux boot protocol 0x%04x (need >= 0x0206)", hdr->protocol_version);
    } else if (image_len > 0 && image_len < local.protected_mode_offset) {
        ok = false;
        snprintf(local.error_msg, sizeof(local.error_msg),
                 "Truncated bzImage: %lu bytes < setup size %u bytes",
                 (unsigned long)image_len, local.protected_mode_offset);
    }

    if (report) {
        *report = local;
    }
    return ok;
}

int linux_build_zero_page(const uint8_t *image, size_t image_len,
                          uint32_t cmdline_addr, uint32_t initrd_addr, uint32_t initrd_size,
                          uint8_t out_zero_page[LINUX_ZERO_PAGE_SIZE]) {
    if (!image || !out_zero_page || image_len < LINUX_MIN_HEADER_BYTES) {
        return -1;
    }
    LinuxSetupHeader hdr;
    if (linux_parse_setup_header(image, image_len, &hdr) != 0) {
        return -1;
    }
    LinuxKernelValidation val;
    if (!linux_validate_setup_header(&hdr, image_len, &val)) {
        return -1;
    }

    memset(out_zero_page, 0, LINUX_ZERO_PAGE_SIZE);
    size_t copy_len = image_len < 0x0290u ? image_len : 0x0290u;
    if (copy_len > 0x01F1u) {
        memcpy(out_zero_page + 0x01F1u, image + 0x01F1u, copy_len - 0x01F1u);
    }

    out_zero_page[LINUX_TYPE_OF_LOADER_OFFSET] = LINUX_LOADER_ID_CUSTOM;
    out_zero_page[LINUX_LOADFLAGS_OFFSET] =
        (uint8_t)(hdr.loadflags | LINUX_LOADFLAG_LOADED_HIGH | LINUX_LOADFLAG_CAN_USE_HEAP);
    write_le16(out_zero_page + LINUX_HEAP_END_PTR_OFFSET, 0xFE00u - 0x0200u);
    write_le32(out_zero_page + LINUX_CMD_LINE_PTR_OFFSET, cmdline_addr);
    write_le32(out_zero_page + LINUX_RAMDISK_IMAGE_OFFSET, initrd_addr);
    write_le32(out_zero_page + LINUX_RAMDISK_SIZE_OFFSET, initrd_size);
    return 0;
}

uint32_t multiboot_checksum(uint32_t flags) {
    return (uint32_t)(0u - (MULTIBOOT_HEADER_MAGIC + flags));
}
