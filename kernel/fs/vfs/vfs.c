#include "vfs.h"
#include "kernel/memory/kheap.h"
#include "drivers/ata/ata.h"
#include <kernel/standard/string.h>
#include <kernel/io/io.h>
#include <stddef.h>

// Global VFS state
static filesystem_type_t *filesystems = NULL;
static mount_point_t *mount_table = NULL;
static vfs_node_t *root_node = NULL;

// Additional string utilities not in standard string.h
static int strncmp(const char *s1, const char *s2, size_t n) {
    while (n && *s1 && *s2 && *s1 == *s2) {
        s1++;
        s2++;
        n--;
    }
    return n ? *s1 - *s2 : 0;
}

static char* strncpy(char *dst, const char *src, size_t n) {
    size_t i;
    for (i = 0; i < n && src[i]; i++) {
        dst[i] = src[i];
    }
    for (; i < n; i++) {
        dst[i] = '\0';
    }
    return dst;
}

// VFS initialization
void vfs_init(void) {
    printf("\n[VFS] Initializing Virtual File System...\n");
    
    filesystems = NULL;
    mount_table = NULL;
    root_node = NULL;
    
    printf("[VFS] Initialized\n");
}

// Filesystem registration
int vfs_register_filesystem(filesystem_type_t *fs) {
    if (!fs || !fs->name) {
        return -1;
    }
    
    // Check if already registered
    filesystem_type_t *current = filesystems;
    while (current) {
        if (strcmp(current->name, fs->name) == 0) {
            printf("[VFS] Filesystem '%s' already registered\n", fs->name);
            return -1;
        }
        current = current->next;
    }
    
    // Add to front of list
    fs->next = filesystems;
    filesystems = fs;
    
    printf("[VFS] Registered filesystem: %s\n", fs->name);
    return 0;
}

filesystem_type_t* vfs_find_filesystem(const char *name) {
    filesystem_type_t *current = filesystems;
    
    while (current) {
        if (strcmp(current->name, name) == 0) {
            return current;
        }
        current = current->next;
    }
    
    return NULL;
}

// Mount/unmount
int vfs_mount(block_device_t *device, const char *mountpoint, const char *fstype, const char *options) {
    if (!mountpoint || !fstype) {
        printf("[VFS] Invalid mount parameters\n");
        return -1;
    }
    
    // Find filesystem type
    filesystem_type_t *fs = vfs_find_filesystem(fstype);
    if (!fs) {
        printf("[VFS] Unknown filesystem type: %s\n", fstype);
        return -1;
    }
    
    // Call filesystem-specific mount function
    vfs_node_t *root = fs->mount(device, options);
    if (!root) {
        printf("[VFS] Failed to mount %s filesystem\n", fstype);
        return -1;
    }
    
    // Create mount point entry
    mount_point_t *mp = (mount_point_t *)kmalloc(sizeof(mount_point_t));
    if (!mp) {
        printf("[VFS] Failed to allocate mount point\n");
        return -1;
    }
    
    strncpy(mp->path, mountpoint, 255);
    mp->path[255] = '\0';
    mp->root = root;
    mp->fs_type = fs;
    mp->device = device;
    mp->next = mount_table;
    mount_table = mp;
    
    // Mark node as mount point
    root->mount_point = mp;
    
    // If mounting at "/", set as root node
    if (strcmp(mountpoint, "/") == 0) {
        root_node = root;
    }
    
    printf("[VFS] Mounted %s at %s\n", fstype, mountpoint);
    return 0;
}

int vfs_unmount(const char *mountpoint) {
    mount_point_t *prev = NULL;
    mount_point_t *current = mount_table;
    
    while (current) {
        if (strcmp(current->path, mountpoint) == 0) {
            // Found it, unmount
            if (current->fs_type->unmount) {
                current->fs_type->unmount(current->root);
            }
            
            // Remove from list
            if (prev) {
                prev->next = current->next;
            } else {
                mount_table = current->next;
            }
            
            kfree(current);
            printf("[VFS] Unmounted %s\n", mountpoint);
            return 0;
        }
        
        prev = current;
        current = current->next;
    }
    
    printf("[VFS] Mount point not found: %s\n", mountpoint);
    return -1;
}

mount_point_t* vfs_find_mount(const char *path) {
    if (!path) return NULL;
    
    mount_point_t *best_match = NULL;
    size_t best_match_len = 0;
    
    mount_point_t *current = mount_table;
    while (current) {
        size_t mp_len = strlen(current->path);
        
        // Check if path starts with this mount point
        if (strncmp(path, current->path, mp_len) == 0) {
            // Make sure it's a proper prefix (followed by '/' or end of string)
            if (path[mp_len] == '/' || path[mp_len] == '\0' || mp_len == 1) {
                if (mp_len > best_match_len) {
                    best_match = current;
                    best_match_len = mp_len;
                }
            }
        }
        
        current = current->next;
    }
    
    return best_match;
}

// Path utilities
int vfs_is_absolute_path(const char *path) {
    return path && path[0] == '/';
}

void vfs_normalize_path(const char *path, char *output) {
    // Simple normalization (remove double slashes, trailing slash)
    const char *src = path;
    char *dst = output;
    
    while (*src) {
        if (*src == '/' && *(src + 1) == '/') {
            src++; // Skip double slash
            continue;
        }
        *dst++ = *src++;
    }
    
    // Remove trailing slash (unless it's root)
    if (dst > output + 1 && *(dst - 1) == '/') {
        dst--;
    }
    
    *dst = '\0';
}

void vfs_get_parent_path(const char *path, char *parent) {
    strcpy(parent, path);
    
    // Remove trailing slash
    size_t len = strlen(parent);
    if (len > 1 && parent[len - 1] == '/') {
        parent[len - 1] = '\0';
        len--;
    }
    
    // Find last slash
    for (int i = len - 1; i >= 0; i--) {
        if (parent[i] == '/') {
            if (i == 0) {
                parent[1] = '\0'; // Parent is root
            } else {
                parent[i] = '\0';
            }
            return;
        }
    }
    
    // No slash found, parent is current dir
    strcpy(parent, ".");
}

void vfs_get_filename(const char *path, char *filename) {
    const char *last_slash = path;
    const char *p = path;
    
    while (*p) {
        if (*p == '/') {
            last_slash = p + 1;
        }
        p++;
    }
    
    strcpy(filename, last_slash);
}

// Path resolution
vfs_node_t* vfs_resolve_path(const char *path) {
    if (!path) {
        printf("[VFS] NULL path\n");
        return NULL;
    }
    
    // Must be absolute path
    if (!vfs_is_absolute_path(path)) {
        printf("[VFS] Relative paths not yet supported\n");
        return NULL;
    }
    
    // Find mount point
    mount_point_t *mp = vfs_find_mount(path);
    if (!mp) {
        printf("[VFS] No mount point for path: %s\n", path);
        return NULL;
    }
    
    printf("[VFS DEBUG] Found mount: '%s' for path '%s'\n", mp->path, path);
    
    // Special case: if path IS the mount point, return root directly
    if (strcmp(path, mp->path) == 0) {
        printf("[VFS DEBUG] Path is mount point, returning root\n");
        return mp->root;
    }
    
    // Calculate relative path from mount point
    size_t mp_len = strlen(mp->path);
    const char *relative = path + mp_len;
    
    // Skip leading slash ONLY if mount point doesn't end with /
    // (mount point "/" already includes the slash)
    if (mp_len > 0 && mp->path[mp_len - 1] != '/' && *relative == '/') {
        relative++;
    }
    
    printf("[VFS DEBUG] Relative path: '%s'\n", relative);
    
    // If relative path is empty after adjustment, return root
    if (*relative == '\0') {
        printf("[VFS DEBUG] Relative path empty, returning root\n");
        return mp->root;
    }
    
    // Use filesystem's lookup to resolve the rest
    printf("[VFS DEBUG] Resolving from root: '%s'\n", relative);
    return vfs_resolve_path_from(mp->root, relative);
}

vfs_node_t* vfs_resolve_path_from(vfs_node_t *base, const char *path) {
    if (!base || !path || *path == '\0') {
        return base;
    }
    
    // Parse path component by component
    char component[256];
    const char *p = path;
    vfs_node_t *current = base;
    
    while (*p) {
        // Skip leading slashes
        while (*p == '/') p++;
        if (*p == '\0') break;
        
        // Extract next component
        size_t i = 0;
        while (*p && *p != '/' && i < 255) {
            component[i++] = *p++;
        }
        component[i] = '\0';
        
        // Special cases
        if (strcmp(component, ".") == 0) {
            continue; // Stay at current
        }
        
        if (strcmp(component, "..") == 0) {
            printf("[VFS] '..' not yet supported\n");
            return NULL;
        }
        
        // Lookup component
        if (!current->ops || !current->ops->lookup) {
            printf("[VFS] No lookup operation for node\n");
            return NULL;
        }
        
        current = current->ops->lookup(current, component);
        if (!current) {
            return NULL; // Component not found
        }
    }
    
    return current;
}

// File operations
vfs_node_t* vfs_open(const char *path, uint32_t flags) {
    vfs_node_t *node = vfs_resolve_path(path);
    if (!node) {
        return NULL;
    }
    
    if (node->ops && node->ops->open) {
        if (node->ops->open(node, flags) != 0) {
            return NULL;
        }
    }
    
    node->open_count++;
    return node;
}

int vfs_close(vfs_node_t *node) {
    if (!node) return -1;
    
    if (node->open_count > 0) {
        node->open_count--;
    }
    
    if (node->open_count == 0 && node->ops && node->ops->close) {
        return node->ops->close(node);
    }
    
    return 0;
}

int vfs_read(vfs_node_t *node, uint32_t offset, uint32_t size, void *buffer) {
    if (!node || !buffer) return -1;
    
    if (node->type != VFS_FILE) {
        return -1; // Can't read from non-file
    }
    
    if (!node->ops || !node->ops->read) {
        return -1; // No read operation
    }
    
    return node->ops->read(node, offset, size, (uint8_t *)buffer);
}

int vfs_write(vfs_node_t *node, uint32_t offset, uint32_t size, const void *buffer) {
    if (!node || !buffer) return -1;
    
    if (node->type != VFS_FILE) {
        return -1; // Can't write to non-file
    }
    
    if (!node->ops || !node->ops->write) {
        return -1; // No write operation
    }
    
    return node->ops->write(node, offset, size, (const uint8_t *)buffer);
}

// Directory operations
int vfs_readdir(vfs_node_t *node, uint32_t index, dirent_t *dirent) {
    if (!node || !dirent) return -1;
    
    if (node->type != VFS_DIRECTORY) {
        return -1; // Not a directory
    }
    
    if (!node->ops || !node->ops->readdir) {
        return -1; // No readdir operation
    }
    
    return node->ops->readdir(node, index, dirent);
}

vfs_node_t* vfs_lookup(vfs_node_t *parent, const char *name) {
    if (!parent || !name) return NULL;
    
    if (parent->type != VFS_DIRECTORY) {
        return NULL; // Not a directory
    }
    
    if (!parent->ops || !parent->ops->lookup) {
        return NULL; // No lookup operation
    }
    
    return parent->ops->lookup(parent, name);
}

// Block device helpers
block_device_t* vfs_create_block_device(uint8_t drive, uint32_t start_lba, uint32_t num_sectors) {
    block_device_t *dev = (block_device_t *)kmalloc(sizeof(block_device_t));
    if (!dev) return NULL;
    
    dev->drive = drive;
    dev->start_lba = start_lba;
    dev->num_sectors = num_sectors;
    dev->read_sectors = NULL;  // Will be set by caller
    dev->write_sectors = NULL;
    
    return dev;
}

void vfs_destroy_block_device(block_device_t *dev) {
    if (dev) {
        kfree(dev);
    }
}

// Debug
void vfs_print_mounts(void) {
    printf("\n[VFS] Mount table:\n");
    
    mount_point_t *mp = mount_table;
    while (mp) {
        printf("  %s -> %s\n", mp->path, mp->fs_type->name);
        mp = mp->next;
    }
}