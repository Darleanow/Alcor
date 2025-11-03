#include "fat16.h"
#include "kernel/memory/kheap.h"
#include "drivers/ata/ata.h"
#include <stddef.h>
#include <kernel/standard/string.h>
#include <kernel/io/io.h>

// GLOBAL CONTEXT FOR SINGLE MOUNT
static fat16_context_t *global_fat16_ctx = NULL;

// Forward declarations
static int fat16_file_open(vfs_node_t *node, uint32_t flags);
static int fat16_file_close(vfs_node_t *node);
static int fat16_file_read(vfs_node_t *node, uint32_t offset, uint32_t size, uint8_t *buffer);
static int fat16_file_write(vfs_node_t *node, uint32_t offset, uint32_t size, const uint8_t *buffer);
static vfs_node_t* fat16_dir_lookup(vfs_node_t *parent, const char *name);
static int fat16_dir_readdir(vfs_node_t *node, uint32_t index, dirent_t *dirent);

// VFS operations tables
static vfs_operations_t fat16_file_ops = {
    .open = fat16_file_open,
    .close = fat16_file_close,
    .read = fat16_file_read,
    .write = fat16_file_write,
    .lookup = NULL,
    .readdir = NULL,
    .create = NULL,
    .mkdir = NULL,
    .unlink = NULL
};

static vfs_operations_t fat16_dir_ops = {
    .open = fat16_file_open,
    .close = fat16_file_close,
    .read = NULL,
    .write = NULL,
    .lookup = fat16_dir_lookup,
    .readdir = fat16_dir_readdir,
    .create = NULL,
    .mkdir = NULL,
    .unlink = NULL
};

// Block device I/O wrapper
static int block_read(block_device_t *dev, uint32_t lba, uint32_t count, void *buffer) {
    if (!dev || !buffer) {
        printf("[FAT16] ERROR: block_read: invalid parameters\n");
        return -1;
    }

    if (!dev->read_sectors) {
        printf("[FAT16] ERROR: No read_sectors callback on device!\n");
        return -1;
    }

    return dev->read_sectors(dev, lba, count, buffer);
}

// FAT16 initialization
static filesystem_type_t fat16_fs_type;

void fat16_init(void) {
    printf("[FAT16] Registering FAT16 filesystem\n");
    
    fat16_fs_type.name = "fat16";
    fat16_fs_type.mount = fat16_mount;
    fat16_fs_type.unmount = fat16_unmount;
    fat16_fs_type.fs_data = NULL;
    fat16_fs_type.next = NULL;
    
    vfs_register_filesystem(&fat16_fs_type);
}

// Read boot sector
int fat16_read_boot_sector(fat16_context_t *ctx) {
    if (!ctx || !ctx->device) {
        printf("[FAT16] ERROR: Invalid context or device\n");
        return -1;
    }
    
    uint8_t sector[512];
    
    printf("[FAT16] Reading boot sector from drive %u...\n", ctx->device->drive);
    
    if (block_read(ctx->device, 0, 1, sector) != 0) {
        printf("[FAT16] ERROR: Failed to read boot sector\n");
        return -1;
    }
    
    fat16_boot_sector_t *bs = (fat16_boot_sector_t *)sector;
    
    // Verify signature
    if (bs->boot_signature_end != 0xAA55) {
        printf("[FAT16] ERROR: Invalid boot signature: 0x%04X\n", bs->boot_signature_end);
        return -1;
    }
    
    // Extract parameters
    ctx->bytes_per_sector = bs->bytes_per_sector;
    ctx->sectors_per_cluster = bs->sectors_per_cluster;
    ctx->reserved_sectors = bs->reserved_sectors;
    ctx->num_fats = bs->num_fats;
    ctx->root_entries = bs->root_entries;
    ctx->sectors_per_fat = bs->sectors_per_fat;
    
    // Total sectors
    if (bs->total_sectors_16 != 0) {
        ctx->total_sectors = bs->total_sectors_16;
    } else {
        ctx->total_sectors = bs->total_sectors_32;
    }
    
    // Calculate derived values
    ctx->first_fat_sector = ctx->reserved_sectors;
    ctx->first_root_dir_sector = ctx->first_fat_sector + (ctx->num_fats * ctx->sectors_per_fat);
    ctx->root_dir_sectors = ((ctx->root_entries * 32) + (ctx->bytes_per_sector - 1)) / ctx->bytes_per_sector;
    ctx->first_data_sector = ctx->first_root_dir_sector + ctx->root_dir_sectors;
    ctx->data_sectors = ctx->total_sectors - ctx->first_data_sector;
    ctx->total_clusters = ctx->data_sectors / ctx->sectors_per_cluster;
    
    printf("[FAT16] Boot sector info:\n");
    printf("  Bytes/sector: %u\n", ctx->bytes_per_sector);
    printf("  Sectors/cluster: %u\n", ctx->sectors_per_cluster);
    printf("  Reserved sectors: %u\n", ctx->reserved_sectors);
    printf("  FATs: %u\n", ctx->num_fats);
    printf("  Root entries: %u\n", ctx->root_entries);
    printf("  Sectors/FAT: %u\n", ctx->sectors_per_fat);
    printf("  Total sectors: %u\n", ctx->total_sectors);
    printf("  First data sector: %u\n", ctx->first_data_sector);
    printf("  Data clusters: %u\n", ctx->total_clusters);
    
    return 0;
}

// Read FAT table
int fat16_read_fat(fat16_context_t *ctx) {
    if (!ctx) return -1;
    
    uint32_t fat_size = ctx->sectors_per_fat * ctx->bytes_per_sector;
    ctx->fat_cache = (uint16_t *)kmalloc(fat_size);
    if (!ctx->fat_cache) {
        printf("[FAT16] ERROR: Failed to allocate FAT cache\n");
        return -1;
    }
    
    printf("[FAT16] Reading FAT table (%u sectors at LBA %u)...\n", 
           ctx->sectors_per_fat, ctx->first_fat_sector);
    
    if (block_read(ctx->device, ctx->first_fat_sector, ctx->sectors_per_fat, ctx->fat_cache) != 0) {
        printf("[FAT16] ERROR: Failed to read FAT\n");
        kfree(ctx->fat_cache);
        ctx->fat_cache = NULL;
        return -1;
    }
    
    ctx->fat_cache_valid = 1;
    printf("[FAT16] FAT cached successfully\n");
    return 0;
}

// Get FAT entry
uint16_t fat16_get_fat_entry(fat16_context_t *ctx, uint16_t cluster) {
    if (!ctx || !ctx->fat_cache || cluster < 2) {
        return FAT16_EOC;
    }
    
    if (cluster >= ctx->total_clusters + 2) {
        return FAT16_EOC;
    }
    
    return ctx->fat_cache[cluster];
}

// Convert cluster to LBA
uint32_t fat16_cluster_to_lba(fat16_context_t *ctx, uint16_t cluster) {
    if (cluster < 2) return 0;
    return ctx->first_data_sector + ((cluster - 2) * ctx->sectors_per_cluster);
}

// Read cluster
int fat16_read_cluster(fat16_context_t *ctx, uint16_t cluster, void *buffer) {
    if (!ctx || !buffer || cluster < 2) {
        printf("[FAT16] ERROR: Invalid cluster read parameters\n");
        return -1;
    }
    
    uint32_t lba = fat16_cluster_to_lba(ctx, cluster);
    return block_read(ctx->device, lba, ctx->sectors_per_cluster, buffer);
}

// Format 8.3 filename
void fat16_format_filename(const char *name, char *output) {
    memset(output, ' ', 11);
    output[11] = '\0';
    
    const char *dot = NULL;
    for (const char *p = name; *p; p++) {
        if (*p == '.') {
            dot = p;
            break;
        }
    }
    
    // Copy name part
    int i = 0;
    while (name[i] && name[i] != '.' && i < 8) {
        output[i] = (name[i] >= 'a' && name[i] <= 'z') ? name[i] - 32 : name[i];
        i++;
    }
    
    // Copy extension
    if (dot) {
        dot++;
        for (int j = 0; j < 3 && *dot; j++, dot++) {
            output[8 + j] = (*dot >= 'a' && *dot <= 'z') ? *dot - 32 : *dot;
        }
    }
}

// Parse 8.3 filename
void fat16_parse_filename(const fat16_dir_entry_t *entry, char *output) {
    int i, j = 0;
    
    // Copy name (remove trailing spaces)
    for (i = 0; i < 8 && entry->name[i] != ' '; i++) {
        output[j++] = entry->name[i];
    }
    
    // Add dot if there's an extension
    if (entry->ext[0] != ' ') {
        output[j++] = '.';
        for (i = 0; i < 3 && entry->ext[i] != ' '; i++) {
            output[j++] = entry->ext[i];
        }
    }
    
    output[j] = '\0';
}

// Match filename
int fat16_match_filename(const fat16_dir_entry_t *entry, const char *name) {
    char formatted[12];
    fat16_format_filename(name, formatted);
    
    for (int i = 0; i < 8; i++) {
        if (entry->name[i] != formatted[i]) return 0;
    }
    
    for (int i = 0; i < 3; i++) {
        if (entry->ext[i] != formatted[8 + i]) return 0;
    }
    
    return 1;
}

// Read directory entry
int fat16_read_dir_entry(fat16_context_t *ctx, uint32_t cluster, uint32_t index, 
                        fat16_dir_entry_t *entry) {
    if (!ctx || !entry) return -1;
    
    uint32_t entries_per_sector = ctx->bytes_per_sector / sizeof(fat16_dir_entry_t);
    uint32_t sector = index / entries_per_sector;
    uint32_t offset = index % entries_per_sector;
    
    uint8_t sector_buf[512];
    
    if (cluster == 0) {
        // Root directory
        if (sector >= ctx->root_dir_sectors) {
            return -1;
        }
        
        if (block_read(ctx->device, ctx->first_root_dir_sector + sector, 1, sector_buf) != 0) {
            return -1;
        }
    } else {
        // Regular directory (in clusters) - not implemented
        return -1;
    }
    
    memcpy(entry, &sector_buf[offset * sizeof(fat16_dir_entry_t)], sizeof(fat16_dir_entry_t));
    return 0;
}

// Create node from directory entry
vfs_node_t* fat16_create_node_from_entry(fat16_context_t *ctx, fat16_dir_entry_t *entry, 
                                         uint32_t dir_cluster, uint32_t dir_index) {
    if (!ctx || !entry) return NULL;
    
    vfs_node_t *node = (vfs_node_t *)kmalloc(sizeof(vfs_node_t));
    if (!node) return NULL;
    
    // Parse filename
    fat16_parse_filename(entry, node->name);
    
    // Set type
    if (entry->attributes & FAT_ATTR_DIRECTORY) {
        node->type = VFS_DIRECTORY;
        node->ops = &fat16_dir_ops;
    } else {
        node->type = VFS_FILE;
        node->ops = &fat16_file_ops;
    }
    
    // Set other fields
    node->inode = entry->first_cluster_low;
    node->size = entry->file_size;
    node->flags = 0;
    node->open_count = 0;
    node->fs = &fat16_fs_type;
    node->mount_point = NULL;
    
    // Allocate and set FAT16-specific data
    fat16_node_data_t *node_data = (fat16_node_data_t *)kmalloc(sizeof(fat16_node_data_t));
    if (node_data) {
        node_data->first_cluster = entry->first_cluster_low;
        node_data->dir_cluster = dir_cluster;
        node_data->dir_index = dir_index;
        node->fs_data = node_data;
    }
    
    return node;
}

// File operations
static int fat16_file_open(vfs_node_t *node, uint32_t flags) {
    (void)flags;
    if (!node) return -1;
    return 0;
}

static int fat16_file_close(vfs_node_t *node) {
    if (!node) return -1;
    return 0;
}

static int fat16_file_read(vfs_node_t *node, uint32_t offset, uint32_t size, uint8_t *buffer) {
    if (!node || !buffer) {
        printf("[FAT16] ERROR: Invalid read parameters\n");
        return -1;
    }
    
    if (node->type != VFS_FILE) {
        printf("[FAT16] ERROR: Not a file\n");
        return -1;
    }
    
    fat16_context_t *ctx = global_fat16_ctx;
    if (!ctx) {
        printf("[FAT16] ERROR: No context\n");
        return -1;
    }
    
    fat16_node_data_t *node_data = (fat16_node_data_t *)node->fs_data;
    if (!node_data) {
        printf("[FAT16] ERROR: No node data\n");
        return -1;
    }
    
    // Bounds check
    if (offset >= node->size) {
        return 0; // EOF
    }
    
    if (offset + size > node->size) {
        size = node->size - offset;
    }
    
    printf("[FAT16] Reading file '%s': offset=%u, size=%u, file_size=%u\n",
           node->name, offset, size, node->size);
    
    uint32_t bytes_per_cluster = ctx->bytes_per_sector * ctx->sectors_per_cluster;
    uint32_t start_cluster_idx = offset / bytes_per_cluster;
    uint32_t start_offset = offset % bytes_per_cluster;
    uint32_t bytes_read = 0;
    
    // Allocate cluster buffer
    uint8_t *cluster_buf = (uint8_t *)kmalloc(bytes_per_cluster);
    if (!cluster_buf) {
        printf("[FAT16] ERROR: Failed to allocate cluster buffer\n");
        return -1;
    }
    
    // Find starting cluster
    uint16_t current_cluster = node_data->first_cluster;
    
    // Special case: empty file or invalid cluster
    if (current_cluster == 0 || current_cluster >= FAT16_EOC_START) {
        printf("[FAT16] File has no valid clusters (first_cluster=0x%04X)\n", current_cluster);
        kfree(cluster_buf);
        return 0;
    }
    
    // Skip to starting cluster
    for (uint32_t i = 0; i < start_cluster_idx && current_cluster < FAT16_EOC_START; i++) {
        current_cluster = fat16_get_fat_entry(ctx, current_cluster);
        if (current_cluster == 0 || current_cluster >= FAT16_BAD_CLUSTER) {
            printf("[FAT16] ERROR: Bad cluster chain at skip\n");
            kfree(cluster_buf);
            return -1;
        }
    }
    
    // Read data
    while (bytes_read < size && current_cluster < FAT16_EOC_START && current_cluster >= 2) {
        // Read current cluster
        if (fat16_read_cluster(ctx, current_cluster, cluster_buf) != 0) {
            printf("[FAT16] ERROR: Failed to read cluster %u\n", current_cluster);
            kfree(cluster_buf);
            return bytes_read > 0 ? bytes_read : -1;
        }
        
        // Calculate how much to copy from this cluster
        uint32_t cluster_offset = (bytes_read == 0) ? start_offset : 0;
        uint32_t bytes_in_cluster = bytes_per_cluster - cluster_offset;
        uint32_t bytes_to_copy = (size - bytes_read < bytes_in_cluster) ? 
                                 (size - bytes_read) : bytes_in_cluster;
        
        // Copy data to buffer
        memcpy(buffer + bytes_read, cluster_buf + cluster_offset, bytes_to_copy);
        bytes_read += bytes_to_copy;
        
        // Next cluster if needed
        if (bytes_read < size) {
            current_cluster = fat16_get_fat_entry(ctx, current_cluster);
        }
    }
    
    kfree(cluster_buf);
    printf("[FAT16] Successfully read %u bytes\n", bytes_read);
    return bytes_read;
}

static int fat16_file_write(vfs_node_t *node, uint32_t offset, uint32_t size, const uint8_t *buffer) {
    (void)node; (void)offset; (void)size; (void)buffer;
    printf("[FAT16] Write not implemented\n");
    return -1;
}

// Directory operations
static vfs_node_t* fat16_dir_lookup(vfs_node_t *parent, const char *name) {
    if (!parent || !name || parent->type != VFS_DIRECTORY) {
        return NULL;
    }
    
    fat16_context_t *ctx = global_fat16_ctx;
    if (!ctx) {
        printf("[FAT16] ERROR: No context\n");
        return NULL;
    }
    
    // Only handle root directory for now
    if (strcmp(parent->name, "/") == 0) {
        // Root directory is special - it's not in clusters
        uint32_t root_size = ctx->root_dir_sectors * ctx->bytes_per_sector;
        uint8_t *root_buf = (uint8_t *)kmalloc(root_size);
        if (!root_buf) return NULL;
        
        if (block_read(ctx->device, ctx->first_root_dir_sector, ctx->root_dir_sectors, root_buf) != 0) {
            printf("[FAT16] ERROR: Failed to read root directory\n");
            kfree(root_buf);
            return NULL;
        }
        
        fat16_dir_entry_t *entries = (fat16_dir_entry_t *)root_buf;
        uint32_t max_entries = ctx->root_entries;
        
        for (uint32_t i = 0; i < max_entries; i++) {
            if (entries[i].name[0] == 0x00) break; // End of directory
            if (entries[i].name[0] == 0xE5) continue; // Deleted
            if (entries[i].attributes & FAT_ATTR_VOLUME_ID) continue; // Volume label
            if (entries[i].attributes & FAT_ATTR_LFN) continue; // LFN entry
            
            if (fat16_match_filename(&entries[i], name)) {
                vfs_node_t *node = fat16_create_node_from_entry(ctx, &entries[i], 0, i);
                kfree(root_buf);
                return node;
            }
        }
        
        kfree(root_buf);
    } else {
        printf("[FAT16] Subdirectory lookup not implemented\n");
    }
    
    printf("[FAT16] File '%s' not found\n", name);
    return NULL;
}

static int fat16_dir_readdir(vfs_node_t *node, uint32_t index, dirent_t *dirent) {
    if (!node || !dirent || node->type != VFS_DIRECTORY) {
        return -1;
    }
    
    fat16_context_t *ctx = global_fat16_ctx;
    if (!ctx) return -1;
    
    // Only handle root directory for now
    if (strcmp(node->name, "/") == 0) {
        // Skip entries until we find a valid one at the requested index
        uint32_t valid_count = 0;
        uint32_t current_idx = 0;
        
        while (current_idx < ctx->root_entries) {
            fat16_dir_entry_t entry;
            if (fat16_read_dir_entry(ctx, 0, current_idx, &entry) != 0) {
                return -1;
            }
            
            current_idx++;
            
            if (entry.name[0] == 0x00) {
                return -1; // End of directory
            }
            
            if (entry.name[0] == 0xE5) {
                continue; // Deleted
            }
            
            if (entry.attributes & (FAT_ATTR_VOLUME_ID | FAT_ATTR_LFN)) {
                continue; // Skip volume label and LFN
            }
            
            if (valid_count == index) {
                // Found the entry we want
                fat16_parse_filename(&entry, dirent->name);
                dirent->inode = entry.first_cluster_low;
                dirent->type = (entry.attributes & FAT_ATTR_DIRECTORY) ? VFS_DIRECTORY : VFS_FILE;
                return 0;
            }
            
            valid_count++;
        }
    }
    
    return -1; // Not found or subdirectories not implemented
}

// Mount FAT16 filesystem
vfs_node_t* fat16_mount(block_device_t *dev, const char *options) {
    (void)options;
    
    if (!dev) {
        printf("[FAT16] ERROR: No block device\n");
        return NULL;
    }
    
    printf("[FAT16] Mounting filesystem (drive %u)...\n", dev->drive);
    
    // Allocate context
    fat16_context_t *ctx = (fat16_context_t *)kmalloc(sizeof(fat16_context_t));
    if (!ctx) {
        printf("[FAT16] ERROR: Failed to allocate context\n");
        return NULL;
    }
    
    memset(ctx, 0, sizeof(fat16_context_t));
    ctx->device = dev;
    
    // Read boot sector
    if (fat16_read_boot_sector(ctx) != 0) {
        printf("[FAT16] ERROR: Failed to read boot sector\n");
        kfree(ctx);
        return NULL;
    }
    
    // Read FAT
    if (fat16_read_fat(ctx) != 0) {
        printf("[FAT16] ERROR: Failed to read FAT\n");
        kfree(ctx);
        return NULL;
    }
    
    // Store global context
    global_fat16_ctx = ctx;
    
    // Create root node
    vfs_node_t *root = (vfs_node_t *)kmalloc(sizeof(vfs_node_t));
    if (!root) {
        printf("[FAT16] ERROR: Failed to allocate root node\n");
        if (ctx->fat_cache) kfree(ctx->fat_cache);
        kfree(ctx);
        global_fat16_ctx = NULL;
        return NULL;
    }
    
    strcpy(root->name, "/");
    root->type = VFS_DIRECTORY;
    root->inode = 0;
    root->size = ctx->root_entries * 32;
    root->flags = 0;
    root->open_count = 0;
    root->ops = &fat16_dir_ops;
    root->fs = &fat16_fs_type;
    root->fs_data = NULL; // Root doesn't need node_data
    root->mount_point = NULL;
    
    // Store context in filesystem type
    fat16_fs_type.fs_data = ctx;
    
    printf("[FAT16] Mount successful\n");
    return root;
}

// Unmount FAT16 filesystem
void fat16_unmount(vfs_node_t *root) {
    if (!root) return;
    
    fat16_context_t *ctx = global_fat16_ctx;
    if (ctx) {
        if (ctx->fat_cache) {
            kfree(ctx->fat_cache);
        }
        kfree(ctx);
        global_fat16_ctx = NULL;
    }
    
    kfree(root);
    printf("[FAT16] Unmounted\n");
}