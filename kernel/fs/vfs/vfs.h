#pragma once

#include <stdint.h>
#include <stddef.h>

// VFS node types
typedef enum {
    VFS_FILE = 0,
    VFS_DIRECTORY,
    VFS_CHARDEVICE,
    VFS_BLOCKDEVICE,
    VFS_PIPE,
    VFS_SYMLINK,
    VFS_MOUNTPOINT
} vfs_node_type_t;

// Forward declarations
typedef struct vfs_node vfs_node_t;
typedef struct vfs_operations vfs_operations_t;
typedef struct filesystem_type filesystem_type_t;
typedef struct mount_point mount_point_t;
typedef struct block_device block_device_t;
typedef struct dirent dirent_t;

// Directory entry (for readdir)
struct dirent {
    char name[256];
    uint32_t inode;
    vfs_node_type_t type;
};

// VFS operations (function pointers for filesystem-specific implementations)
struct vfs_operations {
    // File operations
    int (*open)(vfs_node_t *node, uint32_t flags);
    int (*close)(vfs_node_t *node);
    int (*read)(vfs_node_t *node, uint32_t offset, uint32_t size, uint8_t *buffer);
    int (*write)(vfs_node_t *node, uint32_t offset, uint32_t size, const uint8_t *buffer);
    
    // Directory operations
    vfs_node_t* (*lookup)(vfs_node_t *parent, const char *name);
    int (*readdir)(vfs_node_t *node, uint32_t index, dirent_t *dirent);
    
    // Node operations
    int (*create)(vfs_node_t *parent, const char *name, uint32_t mode);
    int (*mkdir)(vfs_node_t *parent, const char *name, uint32_t mode);
    int (*unlink)(vfs_node_t *parent, const char *name);
};

// VFS node (represents a file, directory, etc.)
struct vfs_node {
    char name[256];                  // Node name
    vfs_node_type_t type;            // Node type
    uint32_t inode;                  // Inode number (filesystem-specific)
    uint32_t size;                   // File size
    uint32_t flags;                  // Flags
    uint32_t open_count;             // Number of open handles
    
    vfs_operations_t *ops;           // Operations table
    filesystem_type_t *fs;           // Filesystem this node belongs to
    void *fs_data;                   // Filesystem-specific data
    
    mount_point_t *mount_point;      // If this is a mount point
};

// Block device abstraction (for mounting filesystems)
struct block_device {
    uint8_t drive;                   // ATA drive number (0-3)
    uint32_t start_lba;              // Starting LBA sector
    uint32_t num_sectors;            // Number of sectors
    
    int (*read_sectors)(block_device_t *dev, uint32_t lba, uint32_t count, void *buffer);
    int (*write_sectors)(block_device_t *dev, uint32_t lba, uint32_t count, const void *buffer);
};

// Filesystem type registration
struct filesystem_type {
    const char *name;                                    // "fat16", "ext2", etc.
    vfs_node_t* (*mount)(block_device_t *dev, const char *options);
    void (*unmount)(vfs_node_t *root);
    void *fs_data;                                       // Filesystem-specific global data
    filesystem_type_t *next;                             // Linked list
};

// Mount point
struct mount_point {
    char path[256];                  // Mount path (e.g., "/", "/home")
    vfs_node_t *root;                // Root node of mounted FS
    filesystem_type_t *fs_type;      // Filesystem type
    block_device_t *device;          // Block device (NULL for tmpfs)
    mount_point_t *next;             // Linked list
};

// VFS initialization
void vfs_init(void);

// Filesystem registration
int vfs_register_filesystem(filesystem_type_t *fs);
filesystem_type_t* vfs_find_filesystem(const char *name);

// Mount/unmount
int vfs_mount(block_device_t *device, const char *mountpoint, const char *fstype, const char *options);
int vfs_unmount(const char *mountpoint);
mount_point_t* vfs_find_mount(const char *path);

// Path resolution
vfs_node_t* vfs_resolve_path(const char *path);
vfs_node_t* vfs_resolve_path_from(vfs_node_t *base, const char *path);

// File operations (high-level API)
vfs_node_t* vfs_open(const char *path, uint32_t flags);
int vfs_close(vfs_node_t *node);
int vfs_read(vfs_node_t *node, uint32_t offset, uint32_t size, void *buffer);
int vfs_write(vfs_node_t *node, uint32_t offset, uint32_t size, const void *buffer);

// Directory operations
int vfs_readdir(vfs_node_t *node, uint32_t index, dirent_t *dirent);
vfs_node_t* vfs_lookup(vfs_node_t *parent, const char *name);

// Utility functions
int vfs_is_absolute_path(const char *path);
void vfs_normalize_path(const char *path, char *output);
void vfs_get_parent_path(const char *path, char *parent);
void vfs_get_filename(const char *path, char *filename);

// Block device helpers
block_device_t* vfs_create_block_device(uint8_t drive, uint32_t start_lba, uint32_t num_sectors);
void vfs_destroy_block_device(block_device_t *dev);

// Debug
void vfs_print_mounts(void);