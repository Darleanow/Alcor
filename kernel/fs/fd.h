#pragma once

#include <stdint.h>
#include <stddef.h>

// Forward declaration for VFS
typedef struct vfs_node vfs_node_t;

// File descriptor limits
#define FD_MAX 64
#define FD_INVALID -1

// Standard file descriptors
#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

// File descriptor types
typedef enum {
    FD_TYPE_NONE = 0,
    FD_TYPE_STDIN,
    FD_TYPE_STDOUT,
    FD_TYPE_STDERR,
    FD_TYPE_VFS_FILE,      // VFS-backed regular file
    FD_TYPE_PIPE,
    FD_TYPE_SOCKET,
} fd_type_t;

// File descriptor flags
#define FD_FLAG_READ    (1 << 0)
#define FD_FLAG_WRITE   (1 << 1)
#define FD_FLAG_APPEND  (1 << 2)
#define FD_FLAG_NONBLOCK (1 << 3)
#define FD_FLAG_CLOEXEC (1 << 4)

// File descriptor structure
typedef struct file_descriptor {
    fd_type_t type;
    int flags;
    size_t offset;
    void *private_data;  // Type-specific data
    
    // Operations (function pointers)
    int (*read)(struct file_descriptor *fd, void *buf, size_t count);
    int (*write)(struct file_descriptor *fd, const void *buf, size_t count);
    int (*close)(struct file_descriptor *fd);
} file_descriptor_t;

// File descriptor table (per-process)
typedef struct fd_table {
    file_descriptor_t *fds[FD_MAX];
    int next_fd;
} fd_table_t;

// FD table management
fd_table_t *fd_table_create(void);
void fd_table_destroy(fd_table_t *table);
fd_table_t *fd_table_clone(fd_table_t *src);

// FD operations
int fd_alloc(fd_table_t *table);
int fd_install(fd_table_t *table, int fd, file_descriptor_t *file);
file_descriptor_t *fd_get(fd_table_t *table, int fd);
int fd_close(fd_table_t *table, int fd);

// Standard I/O initialization
void fd_init_stdio(fd_table_t *table);

// Generic FD operations (used by syscalls)
int fd_read(fd_table_t *table, int fd, void *buf, size_t count);
int fd_write(fd_table_t *table, int fd, const void *buf, size_t count);

// VFS integration - these replace the ugly bridge
int fd_open_vfs(fd_table_t *table, const char *path, int flags);
file_descriptor_t* fd_create_from_vfs(vfs_node_t *node, int flags);