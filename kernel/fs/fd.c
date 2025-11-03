#include "fd.h"
#include "drivers/input/keyboard.h"
#include "drivers/vga/vga_console.h"
#include "kernel/memory/kheap.h"
#include "kernel/fs/vfs/vfs.h"
#include <kernel/standard/string.h>
#include <kernel/io/io.h>
#include <stddef.h>

// ============================================================================
// STDIO operations (stdin, stdout, stderr)
// ============================================================================

static int stdin_read(file_descriptor_t *fd, void *buf, size_t count) {
    (void)fd;
    if (!buf || count == 0) return -1;
    return keyboard_read_blocking((char *)buf, count);
}

static int stdin_write(file_descriptor_t *fd, const void *buf, size_t count) {
    (void)fd; (void)buf; (void)count;
    return -1; // Can't write to stdin
}

static int stdin_close(file_descriptor_t *fd) {
    (void)fd;
    return 0; // Standard streams don't actually close
}

static int stdout_read(file_descriptor_t *fd, void *buf, size_t count) {
    (void)fd; (void)buf; (void)count;
    return -1; // Can't read from stdout
}

static int stdout_write(file_descriptor_t *fd, const void *buf, size_t count) {
    (void)fd;
    if (!buf || count == 0) return 0;
    
    const char *str = (const char *)buf;
    for (size_t i = 0; i < count; i++) {
        vga_putchar(str[i]);
    }
    return (int)count;
}

static int stdout_close(file_descriptor_t *fd) {
    (void)fd;
    return 0; // Standard streams don't actually close
}

// ============================================================================
// VFS file operations
// ============================================================================

static int vfs_file_read(file_descriptor_t *fd, void *buf, size_t count) {
    if (!fd || !fd->private_data || !buf) return -1;
    
    vfs_node_t *node = (vfs_node_t *)fd->private_data;
    int bytes_read = vfs_read(node, fd->offset, count, buf);
    
    if (bytes_read > 0) {
        fd->offset += bytes_read;
    }
    
    return bytes_read;
}

static int vfs_file_write(file_descriptor_t *fd, const void *buf, size_t count) {
    if (!fd || !fd->private_data || !buf) return -1;
    
    vfs_node_t *node = (vfs_node_t *)fd->private_data;
    int bytes_written = vfs_write(node, fd->offset, count, buf);
    
    if (bytes_written > 0) {
        fd->offset += bytes_written;
    }
    
    return bytes_written;
}

static int vfs_file_close(file_descriptor_t *fd) {
    if (!fd || !fd->private_data) return -1;
    
    vfs_node_t *node = (vfs_node_t *)fd->private_data;
    vfs_close(node);
    
    // VFS manages the node, we just clear our reference
    fd->private_data = NULL;
    
    return 0;
}

// ============================================================================
// FD table management
// ============================================================================

fd_table_t *fd_table_create(void) {
    fd_table_t *table = (fd_table_t *)kmalloc(sizeof(fd_table_t));
    if (!table) return NULL;
    
    for (int i = 0; i < FD_MAX; i++) {
        table->fds[i] = NULL;
    }
    table->next_fd = 0;
    
    return table;
}

void fd_table_destroy(fd_table_t *table) {
    if (!table) return;
    
    // Close all open file descriptors
    for (int i = 0; i < FD_MAX; i++) {
        if (table->fds[i]) {
            fd_close(table, i);
        }
    }
    
    kfree(table);
}

fd_table_t *fd_table_clone(fd_table_t *src) {
    if (!src) return NULL;
    
    fd_table_t *table = fd_table_create();
    if (!table) return NULL;
    
    // Copy all file descriptors (shallow copy for now)
    // TODO: Implement proper reference counting for VFS files
    for (int i = 0; i < FD_MAX; i++) {
        if (src->fds[i]) {
            table->fds[i] = src->fds[i];
        }
    }
    
    table->next_fd = src->next_fd;
    return table;
}

// ============================================================================
// FD operations
// ============================================================================

int fd_alloc(fd_table_t *table) {
    if (!table) return FD_INVALID;
    
    // Find first available FD
    for (int i = 0; i < FD_MAX; i++) {
        if (!table->fds[i]) {
            return i;
        }
    }
    
    return FD_INVALID; // No free FD
}

int fd_install(fd_table_t *table, int fd, file_descriptor_t *file) {
    if (!table || fd < 0 || fd >= FD_MAX || !file) {
        return -1;
    }
    
    if (table->fds[fd]) {
        return -1; // FD already in use
    }
    
    table->fds[fd] = file;
    return 0;
}

file_descriptor_t *fd_get(fd_table_t *table, int fd) {
    if (!table || fd < 0 || fd >= FD_MAX) {
        return NULL;
    }
    
    return table->fds[fd];
}

int fd_close(fd_table_t *table, int fd) {
    if (!table || fd < 0 || fd >= FD_MAX) {
        return -1;
    }
    
    file_descriptor_t *file = table->fds[fd];
    if (!file) {
        return -1; // FD not open
    }
    
    int result = 0;
    if (file->close) {
        result = file->close(file);
    }
    
    // TODO: Decrement reference count, only free if count reaches 0
    kfree(file);
    table->fds[fd] = NULL;
    
    return result;
}

// ============================================================================
// Standard I/O initialization
// ============================================================================

void fd_init_stdio(fd_table_t *table) {
    if (!table) return;
    
    // Create STDIN (fd 0)
    file_descriptor_t *stdin_fd = (file_descriptor_t *)kmalloc(sizeof(file_descriptor_t));
    if (stdin_fd) {
        stdin_fd->type = FD_TYPE_STDIN;
        stdin_fd->flags = FD_FLAG_READ;
        stdin_fd->offset = 0;
        stdin_fd->private_data = NULL;
        stdin_fd->read = stdin_read;
        stdin_fd->write = stdin_write;
        stdin_fd->close = stdin_close;
        fd_install(table, STDIN_FILENO, stdin_fd);
    }
    
    // Create STDOUT (fd 1)
    file_descriptor_t *stdout_fd = (file_descriptor_t *)kmalloc(sizeof(file_descriptor_t));
    if (stdout_fd) {
        stdout_fd->type = FD_TYPE_STDOUT;
        stdout_fd->flags = FD_FLAG_WRITE;
        stdout_fd->offset = 0;
        stdout_fd->private_data = NULL;
        stdout_fd->read = stdout_read;
        stdout_fd->write = stdout_write;
        stdout_fd->close = stdout_close;
        fd_install(table, STDOUT_FILENO, stdout_fd);
    }
    
    // Create STDERR (fd 2) - same as stdout for now
    file_descriptor_t *stderr_fd = (file_descriptor_t *)kmalloc(sizeof(file_descriptor_t));
    if (stderr_fd) {
        stderr_fd->type = FD_TYPE_STDERR;
        stderr_fd->flags = FD_FLAG_WRITE;
        stderr_fd->offset = 0;
        stderr_fd->private_data = NULL;
        stderr_fd->read = stdout_read;
        stderr_fd->write = stdout_write;
        stderr_fd->close = stdout_close;
        fd_install(table, STDERR_FILENO, stderr_fd);
    }
}

// ============================================================================
// Generic FD operations (used by syscalls)
// ============================================================================

int fd_read(fd_table_t *table, int fd, void *buf, size_t count) {
    file_descriptor_t *file = fd_get(table, fd);
    if (!file) return -1;
    
    if (!(file->flags & FD_FLAG_READ)) {
        return -1; // File not open for reading
    }
    
    if (!file->read) {
        return -1; // No read operation
    }
    
    return file->read(file, buf, count);
}

int fd_write(fd_table_t *table, int fd, const void *buf, size_t count) {
    file_descriptor_t *file = fd_get(table, fd);
    if (!file) return -1;
    
    if (!(file->flags & FD_FLAG_WRITE)) {
        return -1; // File not open for writing
    }
    
    if (!file->write) {
        return -1; // No write operation
    }
    
    return file->write(file, buf, count);
}

// ============================================================================
// VFS integration - PROPRE !
// ============================================================================

file_descriptor_t* fd_create_from_vfs(vfs_node_t *node, int flags) {
    if (!node) return NULL;
    
    file_descriptor_t *fd = (file_descriptor_t *)kmalloc(sizeof(file_descriptor_t));
    if (!fd) return NULL;
    
    fd->type = FD_TYPE_VFS_FILE;
    fd->flags = 0;
    fd->offset = 0;
    fd->private_data = node;
    
    // Set flags based on open mode
    if (flags & 0x01) fd->flags |= FD_FLAG_READ;   // O_RDONLY or O_RDWR
    if (flags & 0x02) fd->flags |= FD_FLAG_WRITE;  // O_WRONLY or O_RDWR
    if (flags & 0x08) fd->flags |= FD_FLAG_APPEND; // O_APPEND
    
    // Set operations
    fd->read = vfs_file_read;
    fd->write = vfs_file_write;
    fd->close = vfs_file_close;
    
    return fd;
}

int fd_open_vfs(fd_table_t *table, const char *path, int flags) {
    if (!table || !path) return -1;
    
    // Open file via VFS
    vfs_node_t *node = vfs_open(path, flags);
    if (!node) {
        return -1;
    }
    
    // Create file descriptor
    file_descriptor_t *fd = fd_create_from_vfs(node, flags);
    if (!fd) {
        vfs_close(node);
        return -1;
    }
    
    // Allocate FD number
    int fd_num = fd_alloc(table);
    if (fd_num < 0) {
        kfree(fd);
        vfs_close(node);
        return -1;
    }
    
    // Install FD
    if (fd_install(table, fd_num, fd) != 0) {
        kfree(fd);
        vfs_close(node);
        return -1;
    }
    
    return fd_num;
}