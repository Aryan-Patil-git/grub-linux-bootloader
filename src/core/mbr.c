#include "mbr.h"
#include "../utils/io.h"

#include <stdio.h>
#include <string.h>

void lba_to_chs(uint32_t lba, uint16_t heads, uint16_t sectors_per_track, ChsAddress *out) {
    if (!out) {
        return;
    }
    if (heads == 0) {
        heads = 255;
    }
    if (sectors_per_track == 0) {
        sectors_per_track = 63;
    }
    uint32_t cylinder = lba / ((uint32_t)heads * (uint32_t)sectors_per_track);
    uint32_t temp = lba % ((uint32_t)heads * (uint32_t)sectors_per_track);
    uint32_t head = temp / sectors_per_track;
    uint32_t sector = (temp % sectors_per_track) + 1u;

    if (cylinder > 1023u) {
        out->cylinder = 1023u;
        out->head = 254u;
        out->sector = 63u;
    } else {
        out->cylinder = (uint16_t)cylinder;
        out->head = (uint8_t)head;
        out->sector = (uint8_t)sector;
    }
}

void encode_chs(const ChsAddress *chs, uint8_t out[3]) {
    if (!chs || !out) {
        return;
    }
    uint16_t cyl = chs->cylinder > 1023u ? 1023u : chs->cylinder;
    uint8_t sec = chs->sector & 0x3Fu;
    out[0] = chs->head;
    out[1] = (uint8_t)(sec | (((cyl >> 8) & 0x03u) << 6));
    out[2] = (uint8_t)(cyl & 0xFFu);
}

void decode_chs(const uint8_t in[3], ChsAddress *out) {
    if (!in || !out) {
        return;
    }
    out->head = in[0];
    out->sector = (uint8_t)(in[1] & 0x3Fu);
    out->cylinder = (uint16_t)(((uint16_t)(in[1] & 0xC0u) << 2) | (uint16_t)in[2]);
}

void mbr_init_empty(MbrSector *mbr) {
    if (!mbr) {
        return;
    }
    memset(mbr, 0, sizeof(*mbr));
    mbr->signature = MBR_SIGNATURE_MAGIC;
}

int mbr_parse(const uint8_t raw[MBR_SIZE], MbrSector *out) {
    if (!raw || !out) {
        return -1;
    }
    memcpy(out->bootstrap, raw, MBR_BOOTSTRAP_SIZE);
    for (size_t i = 0; i < MBR_PARTITION_COUNT; ++i) {
        const uint8_t *p = raw + MBR_PARTITION_OFFSET + i * 16u;
        MbrPartition *dst = &out->partitions[i];
        dst->status = p[0];
        memcpy(dst->first_chs, p + 1, 3);
        dst->part_type = p[4];
        memcpy(dst->last_chs, p + 5, 3);
        dst->first_lba = read_le32(p + 8);
        dst->sector_count = read_le32(p + 12);
    }
    out->signature = read_le16(raw + MBR_SIGNATURE_OFFSET);
    return 0;
}

int mbr_serialize(const MbrSector *mbr, uint8_t out_raw[MBR_SIZE]) {
    if (!mbr || !out_raw) {
        return -1;
    }
    memcpy(out_raw, mbr->bootstrap, MBR_BOOTSTRAP_SIZE);
    for (size_t i = 0; i < MBR_PARTITION_COUNT; ++i) {
        uint8_t *p = out_raw + MBR_PARTITION_OFFSET + i * 16u;
        const MbrPartition *src = &mbr->partitions[i];
        p[0] = src->status;
        memcpy(p + 1, src->first_chs, 3);
        p[4] = src->part_type;
        memcpy(p + 5, src->last_chs, 3);
        write_le32(p + 8, src->first_lba);
        write_le32(p + 12, src->sector_count);
    }
    write_le16(out_raw + MBR_SIGNATURE_OFFSET, mbr->signature);
    return 0;
}

int mbr_set_partition(MbrSector *mbr, size_t index, bool bootable, uint8_t part_type,
                      uint32_t first_lba, uint32_t sector_count) {
    if (!mbr || index >= MBR_PARTITION_COUNT) {
        return -1;
    }
    MbrPartition *p = &mbr->partitions[index];
    memset(p, 0, sizeof(*p));
    if (part_type == PART_TYPE_EMPTY || sector_count == 0) {
        return 0;
    }
    p->status = bootable ? PART_STATUS_BOOTABLE : PART_STATUS_INACTIVE;
    p->part_type = part_type;
    p->first_lba = first_lba;
    p->sector_count = sector_count;

    ChsAddress start_chs;
    ChsAddress end_chs;
    lba_to_chs(first_lba, 255, 63, &start_chs);
    uint32_t last_lba = first_lba + sector_count - 1u;
    lba_to_chs(last_lba, 255, 63, &end_chs);
    encode_chs(&start_chs, p->first_chs);
    encode_chs(&end_chs, p->last_chs);
    return 0;
}

bool mbr_validate(const MbrSector *mbr, uint32_t total_disk_sectors, MbrValidation *report) {
    MbrValidation local;
    memset(&local, 0, sizeof(local));
    local.active_index = -1;

    if (!mbr) {
        snprintf(local.error_msg, sizeof(local.error_msg), "NULL MBR pointer");
        if (report) {
            *report = local;
        }
        return false;
    }

    local.valid_signature = (mbr->signature == MBR_SIGNATURE_MAGIC);
    bool ok = local.valid_signature;
    if (!local.valid_signature) {
        snprintf(local.error_msg, sizeof(local.error_msg),
                 "Invalid MBR signature: 0x%04x (expected 0xAA55)", mbr->signature);
    }

    for (size_t i = 0; i < MBR_PARTITION_COUNT; ++i) {
        const MbrPartition *p = &mbr->partitions[i];
        if (p->part_type == PART_TYPE_EMPTY && p->sector_count == 0) {
            continue;
        }
        local.used_count++;
        if (p->status != PART_STATUS_INACTIVE && p->status != PART_STATUS_BOOTABLE) {
            local.has_invalid_status = true;
            ok = false;
            snprintf(local.error_msg, sizeof(local.error_msg),
                     "Partition %u has invalid status byte 0x%02x", (unsigned)(i + 1), p->status);
        }
        if (p->status == PART_STATUS_BOOTABLE) {
            local.active_count++;
            if (local.active_index < 0) {
                local.active_index = (int)i;
            }
        }
        if (p->first_lba == 0 || p->sector_count == 0) {
            ok = false;
            snprintf(local.error_msg, sizeof(local.error_msg),
                     "Partition %u has invalid LBA range (start=%u, count=%u)",
                     (unsigned)(i + 1), p->first_lba, p->sector_count);
        }
        uint64_t end_i = (uint64_t)p->first_lba + (uint64_t)p->sector_count;
        if (total_disk_sectors > 0 && end_i > (uint64_t)total_disk_sectors) {
            ok = false;
            snprintf(local.error_msg, sizeof(local.error_msg),
                     "Partition %u exceeds disk size (%lu > %u sectors)",
                     (unsigned)(i + 1), (unsigned long)end_i, total_disk_sectors);
        }
        for (size_t j = i + 1; j < MBR_PARTITION_COUNT; ++j) {
            const MbrPartition *q = &mbr->partitions[j];
            if (q->part_type == PART_TYPE_EMPTY && q->sector_count == 0) {
                continue;
            }
            uint64_t start_i = p->first_lba;
            uint64_t start_j = q->first_lba;
            uint64_t end_j = (uint64_t)q->first_lba + (uint64_t)q->sector_count;
            if (start_i < end_j && start_j < end_i) {
                local.has_overlap = true;
                ok = false;
                snprintf(local.error_msg, sizeof(local.error_msg),
                         "Partitions %u and %u overlap", (unsigned)(i + 1), (unsigned)(j + 1));
            }
        }
    }

    if (local.active_count > 1) {
        ok = false;
        snprintf(local.error_msg, sizeof(local.error_msg),
                 "Multiple active bootable partitions (%d)", local.active_count);
    }

    if (report) {
        *report = local;
    }
    return ok;
}

const char *mbr_partition_type_name(uint8_t part_type) {
    switch (part_type) {
        case PART_TYPE_EMPTY:      return "Empty";
        case PART_TYPE_FAT16:      return "FAT16";
        case PART_TYPE_FAT32_LBA:  return "FAT32 (LBA)";
        case PART_TYPE_EXTENDED:   return "Extended";
        case PART_TYPE_LINUX_SWAP: return "Linux swap";
        case PART_TYPE_LINUX:      return "Linux native";
        default:                   return "Other";
    }
}
