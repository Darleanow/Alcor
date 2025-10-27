#include "scheduler.h"
#include "kernel/memory/kheap.h"
#include "kernel/memory/memory.h"
#include "kernel/arch/x86/gdt/gdt.h"
#include "drivers/timer/pit.h"
#include <stddef.h>

extern int printf(const char *format, ...);
extern void context_switch(uint32_t **old_esp, uint32_t *new_esp);
extern void context_switch_first(uint32_t *esp);
extern void tss_set_kernel_stack(uint32_t esp0);

// Scheduler State
typedef struct {
    task_t *task_list;
    task_t *current_task;
    task_t *idle_task;
    uint32_t next_pid;
    uint32_t total_tasks;
    uint32_t ticks_since_boot;
    int scheduler_started;
    int preemption_enabled;
} scheduler_state_t;

static scheduler_state_t sched = {0};

// Helper Functions

static void string_copy(char *dest, const char *src, size_t max_len) {
    size_t i;
    for (i = 0; i < max_len - 1 && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    dest[i] = '\0';
}

static inline uint32_t calculate_time_slice(uint8_t priority) {
    return (priority + 1);
}

// Task List Management

static void task_list_add(task_t *task) {
    task->next = sched.task_list;
    task->prev = NULL;
    
    if (sched.task_list) {
        sched.task_list->prev = task;
    }
    
    sched.task_list = task;
    sched.total_tasks++;
}

static void task_list_remove(task_t *task) {
    if (task->prev) {
        task->prev->next = task->next;
    } else {
        sched.task_list = task->next;
    }
    
    if (task->next) {
        task->next->prev = task->prev;
    }
    
    sched.total_tasks--;
}

// Idle Task

static void idle_task_entry(void) {
    while (1) {
        // Just halt until next interrupt
        asm volatile("hlt");
    }
}

static void create_idle_task(void) {
    sched.idle_task = task_create_kernel("idle", idle_task_entry, 0);
    if (!sched.idle_task) {
        printf("[SCHED] FATAL: Failed to create idle task!\n");
        while (1) asm volatile("hlt");
    }
    printf("[SCHED] Idle task created (PID %u)\n", sched.idle_task->pid);
}

// Task Selection

static task_t *pick_next_task(void) {
    // First check for sleeping tasks that need to wake up
    uint64_t current_ticks = pit_get_ticks();
    
    task_t *iter = sched.task_list;
    while (iter) {
        if (iter->state == TASK_STATE_SLEEPING && current_ticks >= iter->sleep_until) {
            iter->state = TASK_STATE_READY;
        }
        iter = iter->next;
    }
    
    // Find highest priority ready task
    // Start from current task's next for round-robin within priority level
    task_t *best = NULL;
    int8_t best_priority = -1;
    
    // Search from current->next to end
    if (sched.current_task) {
        iter = sched.current_task->next;
        while (iter) {
            if (iter->state == TASK_STATE_READY && iter->priority > best_priority) {
                best = iter;
                best_priority = iter->priority;
            }
            iter = iter->next;
        }
    }
    
    // Search from beginning to current
    iter = sched.task_list;
    while (iter && iter != sched.current_task) {
        if (iter->state == TASK_STATE_READY && iter->priority > best_priority) {
            best = iter;
            best_priority = iter->priority;
        }
        iter = iter->next;
    }
    
    // If current task is ready and same priority as best, keep it (round-robin)
    if (sched.current_task && 
        sched.current_task->state == TASK_STATE_READY &&
        sched.current_task->priority == best_priority &&
        sched.current_task->time_slice > 0) {
        return sched.current_task;
    }
    
    // If no ready task found, return idle
    if (!best) {
        return sched.idle_task;
    }
    
    return best;
}

// Context Switching

static void switch_to_task(task_t *next) {
    task_t *prev = sched.current_task;
    
    if (!next) {
        printf("[SCHED] FATAL: switch_to_task called with NULL!\n");
        while (1) asm volatile("hlt");
    }
    
    if (next == prev) {
        return; // Already running this task
    }
    
    // Validate task state
    if (next->state != TASK_STATE_READY && next->state != TASK_STATE_RUNNING) {
        printf("[SCHED] WARNING: Switching to task '%s' in state %d\n", 
               next->name, next->state);
    }
    
    // Validate stack pointer
    if (!next->kernel_stack_ptr) {
        printf("[SCHED] FATAL: Task '%s' has NULL stack pointer!\n", next->name);
        while (1) asm volatile("hlt");
    }
    
    // Update statistics
    if (prev && prev->state == TASK_STATE_RUNNING) {
        prev->state = TASK_STATE_READY;
    }
    
    next->state = TASK_STATE_RUNNING;
    next->time_slice = calculate_time_slice(next->priority);
    next->switches++;
    
    sched.current_task = next;
    
    // Switch address space if needed (for user tasks)
    if (next->address_space) {
        vmm_switch_address_space(next->address_space);
    } else {
        // Kernel task - use kernel address space
        vmm_switch_address_space(vmm_get_kernel_address_space());
    }
    
    // Update TSS ESP0 for user mode tasks
    if (next->type == TASK_TYPE_USER) {
        // Set kernel stack for when user task traps/interrupts
        tss_set_kernel_stack((uint32_t)next->kernel_stack_ptr);
    }
    
    // Debug: print context switch (comment out for production)
    // printf("[SCHED] %s -> %s\n", prev ? prev->name : "none", next->name);
    
    // Perform the actual context switch
    if (prev) {
        context_switch(&prev->kernel_stack_ptr, next->kernel_stack_ptr);
    } else {
        // First time switching to this task
        context_switch_first(next->kernel_stack_ptr);
    }
}

// Task Creation

static task_t *task_create_common(const char *name, void (*entry)(void), 
                                   uint8_t priority, task_type_t type) {
    // Validate parameters
    if (priority > SCHEDULER_MAX_PRIORITY) {
        priority = SCHEDULER_MAX_PRIORITY;
    }
    
    if (sched.total_tasks >= SCHEDULER_MAX_TASKS) {
        printf("[SCHED] ERROR: Max tasks reached\n");
        return NULL;
    }
    
    // Allocate task structure
    task_t *task = (task_t *)kmalloc(sizeof(task_t));
    if (!task) {
        printf("[SCHED] ERROR: Failed to allocate task structure\n");
        return NULL;
    }
    
    // Initialize basic fields
    task->pid = sched.next_pid++;
    string_copy(task->name, name ? name : "unnamed", SCHEDULER_TASK_NAME_LEN);
    task->type = type;
    task->state = TASK_STATE_READY;
    task->priority = priority;
    task->time_slice = calculate_time_slice(priority);
    task->sleep_until = 0;
    task->total_runtime = 0;
    task->switches = 0;
    task->next = NULL;
    task->prev = NULL;
    task->user_stack_ptr = NULL;
    task->user_stack_base = NULL;
    task->address_space = NULL;
    
    // Allocate kernel stack
    size_t kstack_size = (type == TASK_TYPE_KERNEL) ? 
                         TASK_KERNEL_STACK_SIZE : TASK_USER_KSTACK_SIZE;
    
    void *kstack = kmalloc(kstack_size);
    if (!kstack) {
        printf("[SCHED] ERROR: Failed to allocate kernel stack\n");
        kfree(task);
        return NULL;
    }
    
    task->kernel_stack_base = kstack;
    
    // Setup kernel stack
    uint32_t *esp = (uint32_t *)((uintptr_t)kstack + kstack_size);
    
    if (type == TASK_TYPE_KERNEL) {
        // Kernel task stack setup
        // Stack for context_switch_first: EDI...EAX, EFLAGS, EIP (ret jumps to entry)
        
        *(--esp) = (uint32_t)task_entry_wrapper;
        *(--esp) = (uint32_t)entry;
        *(--esp) = 0x202;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        
        task->kernel_stack_ptr = esp;
    } else {
        // User task - create address space and user stack
        task->address_space = vmm_create_address_space();
        if (!task->address_space) {
            printf("[SCHED] ERROR: Failed to create address space\n");
            kfree(kstack);
            kfree(task);
            return NULL;
        }
        
        // Allocate and map user stack
        void *user_stack_phys = kmalloc(TASK_USER_STACK_SIZE);
        if (!user_stack_phys) {
            printf("[SCHED] ERROR: Failed to allocate user stack\n");
            vmm_destroy_address_space(task->address_space);
            kfree(kstack);
            kfree(task);
            return NULL;
        }
        
        task->user_stack_base = user_stack_phys;
        uintptr_t user_stack_virt = USER_STACK_TOP - TASK_USER_STACK_SIZE;
        
        for (size_t offset = 0; offset < TASK_USER_STACK_SIZE; offset += PAGE_SIZE) {
            uintptr_t virt = user_stack_virt + offset;
            uintptr_t phys = (uintptr_t)user_stack_phys + offset;
            
            if (vmm_map_page(task->address_space, virt, phys, 
                           PAGE_PRESENT | PAGE_WRITE | PAGE_USER) != 0) {
                printf("[SCHED] ERROR: Failed to map user stack\n");
                kfree(user_stack_phys);
                vmm_destroy_address_space(task->address_space);
                kfree(kstack);
                kfree(task);
                return NULL;
            }
        }
        
        task->user_stack_ptr = (uint32_t *)USER_STACK_TOP;
        
        // Setup kernel stack for IRET to user mode
        *(--esp) = USER_DS;
        *(--esp) = USER_STACK_TOP;
        *(--esp) = 0x202;
        *(--esp) = USER_CS;
        *(--esp) = (uint32_t)entry;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        *(--esp) = 0;
        
        task->kernel_stack_ptr = esp;
    }
    
    // Add to task list
    task_list_add(task);
    
    printf("[SCHED] Created %s task '%s' (PID %u, priority %u)\n",
           type == TASK_TYPE_KERNEL ? "kernel" : "user",
           task->name, task->pid, task->priority);
    
    return task;
}

task_t *task_create_kernel(const char *name, void (*entry)(void), uint8_t priority) {
    return task_create_common(name, entry, priority, TASK_TYPE_KERNEL);
}

task_t *task_create_user(const char *name, void (*entry)(void), uint8_t priority) {
    return task_create_common(name, entry, priority, TASK_TYPE_USER);
}

// Scheduler Core Functions

void scheduler_init(void) {
    printf("\n[SCHED] Initializing scheduler...\n");
    
    sched.task_list = NULL;
    sched.current_task = NULL;
    sched.next_pid = 1;
    sched.total_tasks = 0;
    sched.ticks_since_boot = 0;
    sched.scheduler_started = 0;
    sched.preemption_enabled = 1;
    
    // Create idle task
    create_idle_task();
    
    printf("[SCHED] Scheduler initialized\n");
}

void scheduler_start(void) {
    if (sched.scheduler_started) {
        printf("[SCHED] ERROR: Scheduler already started\n");
        return;
    }
    
    printf("[SCHED] Starting scheduler...\n");
    sched.scheduler_started = 1;
    
    // Pick first task to run
    task_t *first = pick_next_task();
    if (!first) {
        printf("[SCHED] FATAL: No task to run!\n");
        while (1) asm volatile("hlt");
    }
    
    printf("[SCHED] Starting with task '%s' (PID %u)\n", first->name, first->pid);
    
    // Switch to first task (does not return)
    switch_to_task(first);
    
    // Should never reach here
    while (1) asm volatile("hlt");
}

void scheduler_tick(void) {
    if (!sched.scheduler_started) {
        return;
    }
    
    sched.ticks_since_boot++;
    
    task_t *current = sched.current_task;
    if (!current) {
        return;
    }
    
    // Update runtime statistics
    current->total_runtime++;
    
    // Decrement time slice
    if (current->time_slice > 0) {
        current->time_slice--;
    }
    
    // If time slice expired or higher priority task is ready, reschedule
    if (current->time_slice == 0 || current->state != TASK_STATE_RUNNING) {
        task_t *next = pick_next_task();
        if (next && next != current) {
            switch_to_task(next);
        } else if (next == current) {
            // Refresh time slice
            current->time_slice = calculate_time_slice(current->priority);
        }
    }
}

// Task Control Functions

void task_yield(void) {
    if (!sched.scheduler_started) {
        return;
    }
    
    // Force time slice to expire
    if (sched.current_task) {
        sched.current_task->time_slice = 0;
    }
    
    // Trigger reschedule
    scheduler_tick();
}

void task_sleep(uint32_t ms) {
    if (!sched.scheduler_started || !sched.current_task) {
        return;
    }
    
    task_t *current = sched.current_task;
    
    // Calculate wake up time
    uint64_t ticks = (ms * 100) / 1000; // Assuming 100 Hz timer
    current->sleep_until = pit_get_ticks() + ticks;
    current->state = TASK_STATE_SLEEPING;
    
    // Force reschedule
    task_yield();
}

void task_block(void) {
    if (!sched.scheduler_started || !sched.current_task) {
        return;
    }
    
    sched.current_task->state = TASK_STATE_BLOCKED;
    task_yield();
}

void task_wake(task_t *task) {
    if (!task) {
        return;
    }
    
    if (task->state == TASK_STATE_BLOCKED || task->state == TASK_STATE_SLEEPING) {
        task->state = TASK_STATE_READY;
    }
}

void task_entry_wrapper(void) {
    // If a task's entry function returns, terminate it
    task_exit();
}

void task_exit(void) {
    if (!sched.current_task) {
        while (1) asm volatile("hlt");
    }
    
    task_t *current = sched.current_task;
    
    printf("[SCHED] Task '%s' (PID %u) exiting\n", current->name, current->pid);
    
    // Mark as terminated
    current->state = TASK_STATE_TERMINATED;
    
    // Free resources
    if (current->kernel_stack_base) {
        kfree(current->kernel_stack_base);
    }
    
    if (current->user_stack_base) {
        kfree(current->user_stack_base);
    }
    
    if (current->address_space) {
        vmm_destroy_address_space(current->address_space);
    }
    
    // Remove from task list
    task_list_remove(current);
    
    // Free task structure
    kfree(current);
    
    // Pick next task
    sched.current_task = NULL;
    task_t *next = pick_next_task();
    
    if (next) {
        switch_to_task(next);
    }
    
    // Should never reach here
    while (1) asm volatile("hlt");
}

int task_kill(uint32_t pid) {
    task_t *task = task_get_by_pid(pid);
    if (!task) {
        return -1;
    }
    
    // Don't allow killing idle task
    if (task == sched.idle_task) {
        return -1;
    }
    
    // If it's the current task, just exit
    if (task == sched.current_task) {
        task_exit();
    }
    
    // Mark as terminated and remove
    task->state = TASK_STATE_TERMINATED;
    
    if (task->kernel_stack_base) {
        kfree(task->kernel_stack_base);
    }
    
    if (task->user_stack_base) {
        kfree(task->user_stack_base);
    }
    
    if (task->address_space) {
        vmm_destroy_address_space(task->address_space);
    }
    
    task_list_remove(task);
    kfree(task);
    
    return 0;
}

task_t *task_get_current(void) {
    return sched.current_task;
}

task_t *task_get_by_pid(uint32_t pid) {
    task_t *iter = sched.task_list;
    while (iter) {
        if (iter->pid == pid) {
            return iter;
        }
        iter = iter->next;
    }
    return NULL;
}

// Debug/Info Functions

static const char *state_to_string(task_state_t state) {
    switch (state) {
        case TASK_STATE_READY:      return "READY";
        case TASK_STATE_RUNNING:    return "RUNNING";
        case TASK_STATE_BLOCKED:    return "BLOCKED";
        case TASK_STATE_SLEEPING:   return "SLEEPING";
        case TASK_STATE_TERMINATED: return "TERMINATED";
        default:                    return "UNKNOWN";
    }
}

void scheduler_print_tasks(void) {
    printf("\n=== Task List ===\n");
    printf("PID  | Name              | Type   | State     | Prio | Switches\n");
    printf("-----|-------------------|--------|-----------|------|---------\n");
    
    task_t *iter = sched.task_list;
    while (iter) {
        printf("%-4u | %-17s | %-6s | %-9s | %4u | %llu\n",
               iter->pid,
               iter->name,
               iter->type == TASK_TYPE_KERNEL ? "KERNEL" : "USER",
               state_to_string(iter->state),
               iter->priority,
               iter->switches);
        iter = iter->next;
    }
    
    printf("\nCurrent task: %s (PID %u)\n", 
           sched.current_task ? sched.current_task->name : "none",
           sched.current_task ? sched.current_task->pid : 0);
    printf("Total tasks: %u\n", sched.total_tasks);
    printf("System ticks: %llu\n\n", sched.ticks_since_boot);
}

void scheduler_get_stats(uint32_t *total_tasks, uint32_t *ready_tasks, uint32_t *running_tasks) {
    if (total_tasks) {
        *total_tasks = sched.total_tasks;
    }
    
    if (ready_tasks || running_tasks) {
        uint32_t ready = 0;
        uint32_t running = 0;
        
        task_t *iter = sched.task_list;
        while (iter) {
            if (iter->state == TASK_STATE_READY) ready++;
            if (iter->state == TASK_STATE_RUNNING) running++;
            iter = iter->next;
        }
        
        if (ready_tasks) *ready_tasks = ready;
        if (running_tasks) *running_tasks = running;
    }
}