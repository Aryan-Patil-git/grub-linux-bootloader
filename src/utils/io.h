#ifndef BOOT_IO_H
#define BOOT_IO_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

static inline uint16_t read_le16(const uint8_t *buf) {
    return (uint16_t)((uint16_t)buf[0] | ((uint16_t)buf[1] << 8));
}

static inline uint32_t read_le32(const uint8_t *buf) {
    return (uint32_t)buf[0]
         | ((uint32_t)buf[1] << 8)
         | ((uint32_t)buf[2] << 16)
         | ((uint32_t)buf[3] << 24);
}

static inline void write_le16(uint8_t *buf, uint16_t val) {
    buf[0] = (uint8_t)(val & 0xFFu);
    buf[1] = (uint8_t)((val >> 8) & 0xFFu);
}

static inline void write_le32(uint8_t *buf, uint32_t val) {
    buf[0] = (uint8_t)(val & 0xFFu);
    buf[1] = (uint8_t)((val >> 8) & 0xFFu);
    buf[2] = (uint8_t)((val >> 16) & 0xFFu);
    buf[3] = (uint8_t)((val >> 24) & 0xFFu);
}

int read_file_bytes(const char *path, uint8_t *out_buf, size_t max_len, size_t *out_read);
int write_file_bytes(const char *path, const uint8_t *buf, size_t len);
void hexdump(FILE *stream, const uint8_t *buf, size_t len, uint32_t base_offset);

#endif /* BOOT_IO_H */
