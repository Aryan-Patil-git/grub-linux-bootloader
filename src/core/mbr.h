#ifndef BOOT_MBR_H
#define BOOT_MBR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MBR_SIZE              512u
#define MBR_BOOTSTRAP_SIZE    446u
#define MBR_PARTITION_COUNT   4u
#define MBR_PARTITION_OFFSET  446u
#define MBR_SIGNATURE_OFFSET  510u
#define MBR_SIGNATURE_MAGIC   0xAA55u

#define PART_STATUS_INACTIVE  0x00u
#define PART_STATUS_BOOTABLE  0x80u

#define PART_TYPE_EMPTY       0x00u
#define PART_TYPE_FAT16       0x06u
#define PART_TYPE_FAT32_LBA   0x0Cu
#define PART_TYPE_LINUX_SWAP  0x82u
#define PART_TYPE_LINUX       0x83u
#define PART_TYPE_EXTENDED    0x05u

typedef struct {
    uint16_t cylinder;
    uint8_t  head;
    uint8_t  sector; /* 1-based (1..63) */
} ChsAddress;

typedef struct {
    uint8_t  status;
    uint8_t  first_chs[3];
    uint8_t  part_type;
    uint8_t  last_chs[3];
    uint32_t first_lba;
    uint32_t sector_count;
} MbrPartition;

typedef struct {
    uint8_t      bootstrap[MBR_BOOTSTRAP_SIZE];
    MbrPartition partitions[MBR_PARTITION_COUNT];
    uint16_t     signature;
} MbrSector;

typedef struct {
    bool valid_signature;
    int  active_count;
    int  active_index; /* -1 if none */
    int  used_count;
    bool has_overlap;
    bool has_invalid_status;
    char error_msg[128];
} MbrValidation;

void lba_to_chs(uint32_t lba, uint16_t heads, uint16_t sectors_per_track, ChsAddress *out);
void encode_chs(const ChsAddress *chs, uint8_t out[3]);
void decode_chs(const uint8_t in[3], ChsAddress *out);

int  mbr_parse(const uint8_t raw[MBR_SIZE], MbrSector *out);
int  mbr_serialize(const MbrSector *mbr, uint8_t out_raw[MBR_SIZE]);
void mbr_init_empty(MbrSector *mbr);
int  mbr_set_partition(MbrSector *mbr, size_t index, bool bootable, uint8_t part_type,
                       uint32_t first_lba, uint32_t sector_count);
bool mbr_validate(const MbrSector *mbr, uint32_t total_disk_sectors, MbrValidation *report);
const char *mbr_partition_type_name(uint8_t part_type);

#endif /* BOOT_MBR_H */
