#pragma once

#include "kernel/fs/vfs/vfs.h"
#include "kernel/fs/fat16/fat16.h"

// Filesystem subsystem initialization
void fs_init(void);

// Helper function to mount a FAT16 partition
int fs_mount_fat16(uint8_t drive, uint32_t start_lba, uint32_t num_sectors, const char *mountpoint);

// Get root filesystem node
vfs_node_t* fs_get_root(void);