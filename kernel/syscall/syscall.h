#pragma once

#include <stdint.h>
#include <stddef.h>

// Syscall numbers (Linux-compatible where possible)
#define SYS_EXIT        1
#define SYS_READ        3
#define SYS_WRITE       4
#define SYS_OPEN        5
#define SYS_CLOSE       6
#define SYS_GETPID      20
#define SYS_KILL        37
#define SYS_YIELD       158  // sched_yield in Linux
#define SYS_SLEEP       162  // nanosleep simplified

// Max syscall number
#define SYSCALL_MAX     200

// Syscall handler function type
typedef int (*syscall_handler_t)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);

// Initialize syscall system
void syscall_init(void);

// Syscall dispatcher (called from assembly)
int syscall_dispatch(uint32_t syscall_num, uint32_t arg1, uint32_t arg2, 
                     uint32_t arg3, uint32_t arg4, uint32_t arg5);

// Individual syscall handlers
int sys_exit(int status);
int sys_read(int fd, void *buf, size_t count);
int sys_write(int fd, const void *buf, size_t count);
int sys_open(const char *pathname, int flags, int mode);
int sys_close(int fd);
int sys_getpid(void);
int sys_kill(int pid, int sig);
int sys_yield(void);
int sys_sleep(uint32_t milliseconds);

// Pointer validation (security)
int validate_user_read_ptr(const void *ptr, size_t len);
int validate_user_write_ptr(void *ptr, size_t len);
int validate_user_string(const char *str, size_t max_len);