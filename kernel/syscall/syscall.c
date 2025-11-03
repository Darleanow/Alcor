#include "syscall.h"
#include "kernel/scheduler/scheduler.h"
#include "kernel/fs/fd.h"
#include "kernel/memory/memory.h"
#include "kernel/memory/vmm.h"
#include <stddef.h>

extern int printf(const char *format, ...);

// Syscall table
static syscall_handler_t syscall_table[SYSCALL_MAX] = {NULL};

// Security: Validate user-space pointers
int validate_user_read_ptr(const void *ptr, size_t len) {
    if (!ptr || len == 0) {
        return -1;
    }
    
    uintptr_t addr = (uintptr_t)ptr;
    
    // Check it's in user space (below kernel base)
    if (addr >= KERNEL_VIRTUAL_BASE) {
        return -1;
    }
    
    // Check it doesn't wrap around
    if (addr + len < addr) {
        return -1;
    }
    
    if (addr + len > KERNEL_VIRTUAL_BASE) {
        return -1;
    }
    
    // Check pages are mapped in current task's address space
    task_t *current = task_get_current();
    if (!current || !current->address_space) {
        // Kernel task - allow (for testing)
        return 0;
    }
    
    // Verify at least start and end are mapped
    if (!vmm_get_physical(current->address_space, addr)) {
        return -1;
    }
    
    if (len > PAGE_SIZE) {
        if (!vmm_get_physical(current->address_space, addr + len - 1)) {
            return -1;
        }
    }
    
    return 0;
}

int validate_user_write_ptr(void *ptr, size_t len) {
    // Same as read validation for now
    // TODO: Check PAGE_WRITE flag
    return validate_user_read_ptr(ptr, len);
}

int validate_user_string(const char *str, size_t max_len) {
    if (!str) {
        return -1;
    }
    
    // Check string is in user space and null-terminated within max_len
    for (size_t i = 0; i < max_len; i++) {
        if (validate_user_read_ptr(&str[i], 1) != 0) {
            return -1;
        }
        
        if (str[i] == '\0') {
            return 0; // Valid string
        }
    }
    
    return -1; // String too long or not null-terminated
}

// Syscall handlers
int sys_exit(int status) {
    (void)status;
    task_exit();
    return 0; // Never reached
}

int sys_read(int fd, void *buf, size_t count) {
    // Validate buffer
    if (validate_user_write_ptr(buf, count) != 0) {
        return -1;
    }
    
    // Get current task's FD table
    task_t *current = task_get_current();
    if (!current || !current->fd_table) {
        return -1;
    }
    
    return fd_read(current->fd_table, fd, buf, count);
}

int sys_write(int fd, const void *buf, size_t count) {
    // Validate buffer
    if (validate_user_read_ptr(buf, count) != 0) {
        return -1;
    }
    
    // Get current task's FD table
    task_t *current = task_get_current();
    if (!current || !current->fd_table) {
        return -1;
    }
    
    return fd_write(current->fd_table, fd, buf, count);
}

int sys_open(const char *pathname, int flags, int mode) {
    (void)mode;
    
    if (validate_user_string(pathname, 4096) != 0) {
        return -1;
    }
    
    task_t *current = task_get_current();
    if (!current || !current->fd_table) {
        return -1;
    }

    return fd_open_vfs(current->fd_table, pathname, flags);
}


int sys_close(int fd) {
    task_t *current = task_get_current();
    if (!current || !current->fd_table) {
        return -1;
    }
    
    return fd_close(current->fd_table, fd);
}

int sys_getpid(void) {
    task_t *current = task_get_current();
    if (!current) {
        return -1;
    }
    
    return (int)current->pid;
}

int sys_kill(int pid, int sig) {
    (void)sig;
    
    // Simple implementation: just kill the task
    return task_kill((uint32_t)pid);
}

int sys_yield(void) {
    task_yield();
    return 0;
}

int sys_sleep(uint32_t milliseconds) {
    task_sleep(milliseconds);
    return 0;
}

// Syscall dispatcher
int syscall_dispatch(uint32_t syscall_num, uint32_t arg1, uint32_t arg2,
                     uint32_t arg3, uint32_t arg4, uint32_t arg5) {
    // Validate syscall number
    if (syscall_num >= SYSCALL_MAX) {
        printf("[SYSCALL] Invalid syscall number: %u\n", syscall_num);
        return -1;
    }
    
    syscall_handler_t handler = syscall_table[syscall_num];
    if (!handler) {
        printf("[SYSCALL] Unimplemented syscall: %u\n", syscall_num);
        return -1;
    }
    
    // Call handler
    return handler(arg1, arg2, arg3, arg4, arg5);
}

// Syscall initialization
void syscall_init(void) {
    printf("[SYSCALL] Initializing syscall table...\n");
    
    // Initialize syscall table
    for (int i = 0; i < SYSCALL_MAX; i++) {
        syscall_table[i] = NULL;
    }
    
    // Register syscalls
    syscall_table[SYS_EXIT] = (syscall_handler_t)sys_exit;
    syscall_table[SYS_READ] = (syscall_handler_t)sys_read;
    syscall_table[SYS_WRITE] = (syscall_handler_t)sys_write;
    syscall_table[SYS_OPEN] = (syscall_handler_t)sys_open;
    syscall_table[SYS_CLOSE] = (syscall_handler_t)sys_close;
    syscall_table[SYS_GETPID] = (syscall_handler_t)sys_getpid;
    syscall_table[SYS_KILL] = (syscall_handler_t)sys_kill;
    syscall_table[SYS_YIELD] = (syscall_handler_t)sys_yield;
    syscall_table[SYS_SLEEP] = (syscall_handler_t)sys_sleep;
    
    printf("[SYSCALL] Registered %d syscalls\n", 9);
}