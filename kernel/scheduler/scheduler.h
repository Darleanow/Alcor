#pragma once

#include <stdint.h>
#include <stddef.h>
#include "kernel/memory/vmm.h"

typedef struct fd_table fd_table_t;

// Configuration
#define SCHEDULER_MAX_TASKS         64
#define SCHEDULER_MAX_PRIORITY      7
#define SCHEDULER_TIME_SLICE_MS     20
#define SCHEDULER_TASK_NAME_LEN     32

#define TASK_KERNEL_STACK_SIZE      (8 * 1024)
#define TASK_USER_KSTACK_SIZE       (4 * 1024)
#define TASK_USER_STACK_SIZE        (8 * 1024)

// Task States
typedef enum {
    TASK_STATE_READY,
    TASK_STATE_RUNNING,
    TASK_STATE_BLOCKED,
    TASK_STATE_SLEEPING,
    TASK_STATE_TERMINATED,
} task_state_t;

// Task Types
typedef enum {
    TASK_TYPE_KERNEL,
    TASK_TYPE_USER,
} task_type_t;

// CPU context saved during context switch
typedef struct {
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t esp_dummy;
    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;
    uint32_t eflags;
    uint32_t eip;
} __attribute__((packed)) cpu_context_t;

// Task Control Block
typedef struct task {
    uint32_t pid;
    char name[SCHEDULER_TASK_NAME_LEN];
    task_type_t type;
    task_state_t state;
    uint8_t priority;
    uint32_t time_slice;
    uint64_t sleep_until;
    uint32_t *kernel_stack_ptr;
    void *kernel_stack_base;
    uint32_t *user_stack_ptr;
    void *user_stack_base;
    address_space_t *address_space;
    fd_table_t *fd_table;        // File descriptor table
    struct task *next;
    struct task *prev;
    uint64_t total_runtime;
    uint64_t switches;
} task_t;

// Scheduler API
void scheduler_init(void);
task_t *task_create_kernel(const char *name, void (*entry)(void), uint8_t priority);
task_t *task_create_user(const char *name, void (*entry)(void), uint8_t priority);
void scheduler_start(void) __attribute__((noreturn));
void scheduler_tick(void);
void task_yield(void);
void task_sleep(uint32_t ms);
void task_block(void);
void task_wake(task_t *task);
void task_exit(void) __attribute__((noreturn));
int task_kill(uint32_t pid);
task_t *task_get_current(void);
task_t *task_get_by_pid(uint32_t pid);
void scheduler_print_tasks(void);
void scheduler_get_stats(uint32_t *total_tasks, uint32_t *ready_tasks, uint32_t *running_tasks);
void task_entry_wrapper(void) __attribute__((noreturn));