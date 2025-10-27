#include "fd.h"
#include "kernel/memory/kheap.h"
#include "drivers/input/keyboard.h"
#include "drivers/vga/vga_console.h"
#include <stddef.h>

extern int printf(const char *format, ...);

// STDIN operations
static int stdin_read(file_descriptor_t *fd, void *buf, size_t count) {
    (void)fd;
    
    if (!buf || count == 0) {
        return -1;
    }
    
    // Read from keyboard buffer (blocking)
    return keyboard_wait_for_input((char *)buf, count);
}

static int stdin_write(file_descriptor_t *fd, const void *buf, size_t count) {
    (void)fd;
    (void)buf;
    (void)count;
    return -1; // Can't write to stdin
}

static int stdin_close(file_descriptor_t *fd) {
    (void)fd;
    return 0; // Standard streams don't actually close
}

// STDOUT/STDERR operations
static int stdout_read(file_descriptor_t *fd, void *buf, size_t count) {
    (void)fd;
    (void)buf;
    (void)count;
    return -1; // Can't read from stdout
}

static int stdout_write(file_descriptor_t *fd, const void *buf, size_t count) {
    (void)fd;
    
    if (!buf || count == 0) {
        return 0;
    }
    
    const char *str = (const char *)buf;
    for (size_t i = 0; i < count; i++) {
        vga_console_putchar(str[i]);
    }
    
    return (int)count;
}

static int stdout_close(file_descriptor_t *fd) {
    (void)fd;
    return 0; // Standard streams don't actually close
}

// FD table management
fd_table_t *fd_table_create(void) {
    fd_table_t *table = (fd_table_t *)kmalloc(sizeof(fd_table_t));
    if (!table) {
        return NULL;
    }
    
    for (int i = 0; i < FD_MAX; i++) {
        table->fds[i] = NULL;
    }
    table->next_fd = 0;
    
    return table;
}

void fd_table_destroy(fd_table_t *table) {
    if (!table) {
        return;
    }
    
    // Close all open file descriptors
    for (int i = 0; i < FD_MAX; i++) {
        if (table->fds[i]) {
            fd_close(table, i);
        }
    }
    
    kfree(table);
}

fd_table_t *fd_table_clone(fd_table_t *src) {
    if (!src) {
        return NULL;
    }
    
    fd_table_t *table = fd_table_create();
    if (!table) {
        return NULL;
    }
    
    // Copy all file descriptors (shallow copy for now)
    // Later: implement proper reference counting for files
    for (int i = 0; i < FD_MAX; i++) {
        if (src->fds[i]) {
            // For now, just copy the pointer
            // TODO: Increment reference count
            table->fds[i] = src->fds[i];
        }
    }
    
    table->next_fd = src->next_fd;
    return table;
}

// FD operations
int fd_alloc(fd_table_t *table) {
    if (!table) {
        return FD_INVALID;
    }
    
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

// Standard I/O initialization
void fd_init_stdio(fd_table_t *table) {
    if (!table) {
        return;
    }
    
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

// Generic FD operations (used by syscalls)
int fd_read(fd_table_t *table, int fd, void *buf, size_t count) {
    file_descriptor_t *file = fd_get(table, fd);
    if (!file) {
        return -1; // Bad file descriptor
    }
    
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
    if (!file) {
        return -1; // Bad file descriptor
    }
    
    if (!(file->flags & FD_FLAG_WRITE)) {
        return -1; // File not open for writing
    }
    
    if (!file->write) {
        return -1; // No write operation
    }
    
    return file->write(file, buf, count);
}