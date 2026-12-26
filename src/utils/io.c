#include "io.h"

#include <ctype.h>

int read_file_bytes(const char *path, uint8_t *out_buf, size_t max_len, size_t *out_read) {
    if (!path || !out_buf || max_len == 0) {
        return -1;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return -1;
    }
    size_t n = fread(out_buf, 1, max_len, fp);
    int err = ferror(fp);
    fclose(fp);
    if (err) {
        return -1;
    }
    if (out_read) {
        *out_read = n;
    }
    return 0;
}

int write_file_bytes(const char *path, const uint8_t *buf, size_t len) {
    if (!path || (!buf && len > 0)) {
        return -1;
    }
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        return -1;
    }
    size_t written = (len > 0) ? fwrite(buf, 1, len, fp) : 0;
    int err = ferror(fp);
    fclose(fp);
    if (err || written != len) {
        return -1;
    }
    return 0;
}

void hexdump(FILE *stream, const uint8_t *buf, size_t len, uint32_t base_offset) {
    if (!stream || !buf) {
        return;
    }
    for (size_t i = 0; i < len; i += 16) {
        fprintf(stream, "%08x  ", (unsigned)(base_offset + i));
        for (size_t j = 0; j < 16; ++j) {
            if (i + j < len) {
                fprintf(stream, "%02x ", buf[i + j]);
            } else {
                fprintf(stream, "   ");
            }
            if (j == 7) {
                fputc(' ', stream);
            }
        }
        fputs(" |", stream);
        for (size_t j = 0; j < 16 && i + j < len; ++j) {
            unsigned char c = buf[i + j];
            fputc(isprint(c) ? (int)c : '.', stream);
        }
        fputs("|\n", stream);
    }
}
