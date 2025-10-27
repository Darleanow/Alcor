// Example kernel.c - Demonstrates scheduler usage with multiple priority tasks

#include "kernel/scheduler/scheduler.h"
#include "kernel/memory/kheap.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/vmm.h"
#include "kernel/arch/x86/tss/tss.h"
#include "kernel/arch/x86/gdt/gdt.h"
#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/pic/pic.h"
#include "drivers/timer/pit.h"
#include "drivers/vga/vga_console.h"
#include <kernel/io/io.h>

// Test Task Functions

void high_priority_task(void) {
    printf("[HIGH] Task started (priority 7)\n");
    
    for (int i = 0; i < 30; i++) {
        printf("[HIGH] Iteration %d\n", i);
        
        // Simulate some work
        for (volatile int j = 0; j < 300000; j++);
        
        // Yield occasionally to let other tasks run
        if (i % 10 == 0) {
            printf("[HIGH] Yielding CPU...\n");
            task_yield();
        }
    }
    
    printf("[HIGH] Task finished!\n");
}

void medium_priority_task(void) {
    printf("[MEDIUM] Task started (priority 4)\n");
    
    for (int i = 0; i < 20; i++) {
        printf("[MEDIUM] Iteration %d\n", i);
        
        // Simulate some work
        for (volatile int j = 0; j < 500000; j++);
        
        // Print task statistics every 5 iterations
        if (i % 5 == 0) {
            task_t *current = task_get_current();
            printf("[MEDIUM] Current task: %s (PID %u, switches: %llu)\n",
                   current->name, current->pid, current->switches);
        }
    }
    
    printf("[MEDIUM] Task finished!\n");
}

void low_priority_task(void) {
    printf("[LOW] Task started (priority 1)\n");
    
    for (int i = 0; i < 15; i++) {
        printf("[LOW] Iteration %d\n", i);
        
        // Simulate some work
        for (volatile int j = 0; j < 800000; j++);
        
        // Print all tasks every 5 iterations
        if (i % 5 == 0) {
            printf("[LOW] Printing task list...\n");
            scheduler_print_tasks();
        }
    }
    
    printf("[LOW] Task finished!\n");
}

void sleep_test_task(void) {
    printf("[SLEEP] Task started\n");
    
    for (int i = 0; i < 5; i++) {
        printf("[SLEEP] Awake! Count: %d\n", i);
        printf("[SLEEP] Sleeping for 500ms...\n");
        task_sleep(500);
    }
    
    printf("[SLEEP] Task finished!\n");
}

void cooperative_task(void) {
    printf("[COOP] Task started\n");
    
    for (int i = 0; i < 25; i++) {
        printf("[COOP] Count: %d ", i);
        
        // Yield after every iteration (very cooperative!)
        if (i % 5 == 4) {
            printf("(yielding)\n");
            task_yield();
        } else {
            printf("\n");
        }
        
        // Small work simulation
        for (volatile int j = 0; j < 200000; j++);
    }
    
    printf("[COOP] Task finished!\n");
}

// Main Kernel Function

void kmain(boot_info_t *boot_info) {
    // Initialize VGA console
    vga_console_clear();
    vga_console_set_color(VGA_LIGHT_CYAN, VGA_BLACK);

    printf("=== Advanced Scheduler Test ===\n");
    printf("Features: Priority scheduling, sleep, yield, per-task address spaces\n\n");
    
    // Initialize GDT
    printf("[1/10] Initializing GDT...\n");
    gdt_init();

    // Initialize IDT and PIC
    printf("[2/10] Initializing IDT and PIC...\n");
    idt_init();
    pic_clear_mask(0);  // Enable timer IRQ
    pic_clear_mask(1);  // Enable keyboard IRQ

    // Initialize PIT (100 Hz = 10ms ticks)
    printf("[3/10] Initializing PIT at 100 Hz...\n");
    pit_init(100);

    // Initialize memory
    printf("[4/10] Initializing PMM...\n");
    pmm_init(boot_info);

    printf("[5/10] Initializing VMM...\n");
    vmm_init();
    vmm_extend_direct_mapping(pmm_get_memory_end());

    printf("[6/10] Initializing kmap...\n");
    kmap_init();

    printf("[7/10] Finalizing PMM...\n");
    pmm_finalize_init();
    vmm_switch_to_pmm();

    printf("[8/10] Initializing Heap...\n");
    kheap_init();

    printf("[9/10] Initializing TSS...\n");
    tss_init();

    printf("[10/10] Enabling interrupts...\n");
    asm volatile("sti");

    // Show system status
    vga_console_set_color(VGA_GREEN, VGA_BLACK);
    printf("\n=== System Ready ===\n");
    printf("Memory: %u KB free / %u KB total\n",
           (uint32_t)(pmm_get_free_memory() / 1024),
           (uint32_t)(pmm_get_total_memory() / 1024));
    
    vga_console_set_color(VGA_WHITE, VGA_BLACK);

    // Initialize scheduler
    printf("\n=== Initializing Scheduler ===\n");
    scheduler_init();

    // Create test tasks with different priorities
    printf("\n=== Creating Test Tasks ===\n");
    
    task_t *t_high = task_create_kernel("HighPriority", high_priority_task, 7);
    task_t *t_med = task_create_kernel("MediumPriority", medium_priority_task, 4);
    task_t *t_low = task_create_kernel("LowPriority", low_priority_task, 1);
    task_t *t_sleep = task_create_kernel("SleepTest", sleep_test_task, 3);
    task_t *t_coop = task_create_kernel("Cooperative", cooperative_task, 2);

    if (!t_high || !t_med || !t_low || !t_sleep || !t_coop) {
        printf("ERROR: Failed to create tasks!\n");
        while (1) asm volatile("hlt");
    }

    // Show what we created
    printf("\nCreated tasks:\n");
    printf("  - HighPriority    (PID %u, priority 7)\n", t_high->pid);
    printf("  - MediumPriority  (PID %u, priority 4)\n", t_med->pid);
    printf("  - SleepTest       (PID %u, priority 3)\n", t_sleep->pid);
    printf("  - Cooperative     (PID %u, priority 2)\n", t_coop->pid);
    printf("  - LowPriority     (PID %u, priority 1)\n", t_low->pid);

    // Start the scheduler
    vga_console_set_color(VGA_YELLOW, VGA_BLACK);
    printf("\n=== Starting Scheduler ===\n");
    printf("Scheduler Type: Priority-based Round Robin\n");
    printf("Time Slices: Priority-dependent (higher priority = more slices)\n");
    printf("Timer Frequency: 100 Hz (10ms per tick)\n");
    printf("\nWatch how higher priority tasks get more CPU time!\n\n");
    vga_console_set_color(VGA_WHITE, VGA_BLACK);

    // This will not return
    scheduler_start();

    // Should never reach here
    printf("ERROR: Scheduler returned!\n");
    while (1) {
        asm volatile("hlt");
    }
}

// Note: User mode tasks require syscall interface (INT 0x80) to be fully functional
// Once syscalls are implemented, create user tasks with task_create_user()