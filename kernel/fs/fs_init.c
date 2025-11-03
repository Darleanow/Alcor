#include "fs_init.h"
#include "drivers/ata/ata.h"

extern int printf(const char *format, ...);

// ATA wrapper for block device
static int ata_read_wrapper(block_device_t *dev, uint32_t lba, uint32_t count, void *buffer) {
    if (!dev || !buffer) return -1;
    
    // Add start_lba offset to requested LBA
    uint32_t actual_lba = dev->start_lba + lba;
    
    // Check bounds
    if (lba + count > dev->num_sectors) {
        printf("[FS] Read beyond partition: lba=%u, count=%u, max=%u\n", 
               lba, count, dev->num_sectors);
        return -1;
    }
    
    return ata_read_sectors(dev->drive, actual_lba, count, buffer);
}

static int ata_write_wrapper(block_device_t *dev, uint32_t lba, uint32_t count, const void *buffer) {
    if (!dev || !buffer) return -1;
    
    // Add start_lba offset to requested LBA
    uint32_t actual_lba = dev->start_lba + lba;
    
    // Check bounds
    if (lba + count > dev->num_sectors) {
        printf("[FS] Write beyond partition: lba=%u, count=%u, max=%u\n", 
               lba, count, dev->num_sectors);
        return -1;
    }
    
    return ata_write_sectors(dev->drive, actual_lba, count, (void *)buffer);
}

void fs_init(void) {
    printf("\n=== Filesystem Initialization ===\n");
    
    // Initialize VFS
    vfs_init();
    
    // Register filesystems
    fat16_init();
    
    printf("=== Filesystem Ready ===\n\n");
}

int fs_mount_fat16(uint8_t drive, uint32_t start_lba, uint32_t num_sectors, const char *mountpoint) {
    // Create block device
    block_device_t *dev = vfs_create_block_device(drive, start_lba, num_sectors);
    if (!dev) {
        printf("[FS] Failed to create block device\n");
        return -1;
    }
    
    // Set up ATA callbacks - THIS IS THE FIX
    dev->read_sectors = ata_read_wrapper;
    dev->write_sectors = ata_write_wrapper;
    
    // Mount filesystem
    if (vfs_mount(dev, mountpoint, "fat16", NULL) != 0) {
        printf("[FS] Failed to mount FAT16 at %s\n", mountpoint);
        vfs_destroy_block_device(dev);
        return -1;
    }
    
    printf("[FS] Mounted FAT16 (drive %u, LBA %u) at %s\n", drive, start_lba, mountpoint);
    return 0;
}

vfs_node_t* fs_get_root(void) {
    mount_point_t *root_mount = vfs_find_mount("/");
    if (!root_mount) {
        return NULL;
    }
    return root_mount->root;
}