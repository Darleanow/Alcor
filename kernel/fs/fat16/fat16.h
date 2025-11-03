#pragma once

#include "kernel/fs/vfs/vfs.h"
#include <stdint.h>

// FAT16 Boot Sector structure
typedef struct __attribute__((packed)) {
    uint8_t  jump[3];              // 0x00: Jump instruction
    uint8_t  oem_name[8];          // 0x03: OEM name
    uint16_t bytes_per_sector;     // 0x0B: Bytes per sector (usually 512)
    uint8_t  sectors_per_cluster;  // 0x0D: Sectors per cluster
    uint16_t reserved_sectors;     // 0x0E: Reserved sectors (including boot sector)
    uint8_t  num_fats;             // 0x10: Number of FAT copies (usually 2)
    uint16_t root_entries;         // 0x11: Number of root directory entries
    uint16_t total_sectors_16;     // 0x13: Total sectors (if < 65536)
    uint8_t  media_type;           // 0x15: Media descriptor
    uint16_t sectors_per_fat;      // 0x16: Sectors per FAT
    uint16_t sectors_per_track;    // 0x18: Sectors per track
    uint16_t num_heads;            // 0x1A: Number of heads
    uint32_t hidden_sectors;       // 0x1C: Hidden sectors
    uint32_t total_sectors_32;     // 0x20: Total sectors (if >= 65536)
    
    // Extended boot record (FAT12/16)
    uint8_t  drive_number;         // 0x24: Drive number
    uint8_t  reserved;             // 0x25: Reserved
    uint8_t  boot_signature;       // 0x26: Extended boot signature (0x28 or 0x29)
    uint32_t volume_id;            // 0x27: Volume serial number
    uint8_t  volume_label[11];     // 0x2B: Volume label
    uint8_t  fs_type[8];           // 0x36: Filesystem type ("FAT16   ")
    uint8_t  boot_code[448];       // 0x3E: Boot code
    uint16_t boot_signature_end;   // 0x1FE: 0xAA55
} fat16_boot_sector_t;

// FAT16 Directory Entry structure
typedef struct __attribute__((packed)) {
    uint8_t  name[8];              // Short filename (padded with spaces)
    uint8_t  ext[3];               // Extension (padded with spaces)
    uint8_t  attributes;           // File attributes
    uint8_t  reserved;             // Reserved (for NT)
    uint8_t  creation_time_ms;     // Creation time (milliseconds)
    uint16_t creation_time;        // Creation time
    uint16_t creation_date;        // Creation date
    uint16_t access_date;          // Last access date
    uint16_t first_cluster_high;   // High word of first cluster (FAT32)
    uint16_t modify_time;          // Last modification time
    uint16_t modify_date;          // Last modification date
    uint16_t first_cluster_low;    // Low word of first cluster
    uint32_t file_size;            // File size in bytes
} fat16_dir_entry_t;

// Directory entry attributes
#define FAT_ATTR_READ_ONLY  0x01
#define FAT_ATTR_HIDDEN     0x02
#define FAT_ATTR_SYSTEM     0x04
#define FAT_ATTR_VOLUME_ID  0x08
#define FAT_ATTR_DIRECTORY  0x10
#define FAT_ATTR_ARCHIVE    0x20
#define FAT_ATTR_LFN        0x0F  // Long filename entry

// Special FAT values
#define FAT16_FREE_CLUSTER      0x0000
#define FAT16_RESERVED_START    0xFFF0
#define FAT16_BAD_CLUSTER       0xFFF7
#define FAT16_EOC_START         0xFFF8  // End of chain
#define FAT16_EOC               0xFFFF

// FAT16 filesystem context
typedef struct {
    block_device_t *device;
    
    // Boot sector info
    uint32_t bytes_per_sector;
    uint32_t sectors_per_cluster;
    uint32_t reserved_sectors;
    uint32_t num_fats;
    uint32_t root_entries;
    uint32_t sectors_per_fat;
    uint32_t total_sectors;
    
    // Calculated values
    uint32_t first_fat_sector;         // LBA of first FAT
    uint32_t first_root_dir_sector;    // LBA of root directory
    uint32_t first_data_sector;        // LBA of first data sector
    uint32_t root_dir_sectors;         // Size of root directory in sectors
    uint32_t data_sectors;             // Number of data sectors
    uint32_t total_clusters;           // Number of clusters
    
    // FAT cache (optional but recommended)
    uint16_t *fat_cache;               // Cached FAT table
    int fat_cache_valid;               // Is cache valid?
} fat16_context_t;

// FAT16-specific node data
typedef struct {
    uint32_t first_cluster;            // First cluster of file/directory
    uint32_t dir_cluster;              // Parent directory cluster (0 for root)
    uint32_t dir_index;                // Index in parent directory
} fat16_node_data_t;

// FAT16 API
void fat16_init(void);
vfs_node_t* fat16_mount(block_device_t *dev, const char *options);
void fat16_unmount(vfs_node_t *root);

// Internal functions (exposed for testing)
int fat16_read_boot_sector(fat16_context_t *ctx);
int fat16_read_fat(fat16_context_t *ctx);
uint16_t fat16_get_fat_entry(fat16_context_t *ctx, uint16_t cluster);
int fat16_set_fat_entry(fat16_context_t *ctx, uint16_t cluster, uint16_t value);
uint32_t fat16_cluster_to_lba(fat16_context_t *ctx, uint16_t cluster);
int fat16_read_cluster(fat16_context_t *ctx, uint16_t cluster, void *buffer);
int fat16_write_cluster(fat16_context_t *ctx, uint16_t cluster, const void *buffer);

// Directory operations
vfs_node_t* fat16_create_node_from_entry(fat16_context_t *ctx, fat16_dir_entry_t *entry, 
                                         uint32_t dir_cluster, uint32_t dir_index);
int fat16_read_dir_entry(fat16_context_t *ctx, uint32_t cluster, uint32_t index, 
                         fat16_dir_entry_t *entry);

// Utility functions
void fat16_format_filename(const char *name, char *output);
void fat16_parse_filename(const fat16_dir_entry_t *entry, char *output);
int fat16_match_filename(const fat16_dir_entry_t *entry, const char *name);