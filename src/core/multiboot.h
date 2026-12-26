#ifndef BOOT_MULTIBOOT_H
#define BOOT_MULTIBOOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Multiboot v1 specification constants */
#define MULTIBOOT_HEADER_MAGIC      0x1BADB002u
#define MULTIBOOT_BOOTLOADER_MAGIC  0x2BADB002u
#define MULTIBOOT_FLAG_ALIGN        (1u << 0)
#define MULTIBOOT_FLAG_MEMINFO      (1u << 1)

/* Linux x86 Boot Protocol constants (Documentation/arch/x86/boot.rst) */
#define LINUX_BOOT_FLAG_OFFSET      0x01FEu
#define LINUX_BOOT_FLAG_MAGIC       0xAA55u
#define LINUX_SETUP_SECTS_OFFSET    0x01F1u
#define LINUX_HEADER_MAGIC_OFFSET   0x0202u
#define LINUX_HEADER_MAGIC          0x53726448u /* "HdrS" little-endian */
#define LINUX_VERSION_OFFSET        0x0206u
#define LINUX_TYPE_OF_LOADER_OFFSET 0x0210u
#define LINUX_LOADFLAGS_OFFSET      0x0211u
#define LINUX_CODE32_START_OFFSET   0x0214u
#define LINUX_RAMDISK_IMAGE_OFFSET  0x0218u
#define LINUX_RAMDISK_SIZE_OFFSET   0x021Cu
#define LINUX_HEAP_END_PTR_OFFSET   0x0224u
#define LINUX_CMD_LINE_PTR_OFFSET   0x0228u
#define LINUX_INITRD_ADDR_MAX_OFF   0x022Cu
#define LINUX_KERNEL_ALIGN_OFFSET   0x0230u
#define LINUX_RELOCATABLE_OFFSET    0x0234u
#define LINUX_CMDLINE_SIZE_OFFSET   0x0238u

#define LINUX_LOADFLAG_LOADED_HIGH  (1u << 0)
#define LINUX_LOADFLAG_CAN_USE_HEAP (1u << 7)
#define LINUX_MIN_HEADER_BYTES      0x0250u
#define LINUX_ZERO_PAGE_SIZE        4096u
#define LINUX_LOADER_ID_CUSTOM      0xFFu

typedef struct {
    uint8_t  setup_sects;
    uint16_t boot_flag;
    uint32_t header_magic;
    uint16_t protocol_version;
    uint8_t  type_of_loader;
    uint8_t  loadflags;
    uint32_t code32_start;
    uint32_t ramdisk_image;
    uint32_t ramdisk_size;
    uint16_t heap_end_ptr;
    uint32_t cmd_line_ptr;
    uint32_t initrd_addr_max;
    uint32_t kernel_alignment;
    uint8_t  relocatable_kernel;
    uint32_t cmdline_size;
} LinuxSetupHeader;

typedef struct {
    bool valid_boot_flag;
    bool valid_hdrs_magic;
    bool supports_high_load;
    uint32_t setup_bytes;
    uint32_t protected_mode_offset;
    char error_msg[128];
} LinuxKernelValidation;

int  linux_parse_setup_header(const uint8_t *image, size_t image_len, LinuxSetupHeader *out);
bool linux_validate_setup_header(const LinuxSetupHeader *hdr, size_t image_len,
                                 LinuxKernelValidation *report);
int  linux_build_zero_page(const uint8_t *image, size_t image_len,
                           uint32_t cmdline_addr, uint32_t initrd_addr, uint32_t initrd_size,
                           uint8_t out_zero_page[LINUX_ZERO_PAGE_SIZE]);
uint32_t multiboot_checksum(uint32_t flags);

#endif /* BOOT_MULTIBOOT_H */
