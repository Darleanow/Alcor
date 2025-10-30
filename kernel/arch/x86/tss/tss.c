/**
 * @file tss.c
 * @brief Task State Segment implementation
 */

#include "tss.h"
#include "kernel/arch/x86/gdt/gdt.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/memory.h"
#include <kernel/io/io.h>

// TSS access byte for GDT entry
#define TSS_ACCESS_BYTE    0xE9  // Present, Ring 0, TSS (non-busy)

// Number of pages to allocate for kernel stack
#define KERNEL_STACK_PAGES 2     // 8KB stack

static tss_t tss;
static uint32_t kernel_stack_top;

/**
 * Load TSS selector into task register
 */
static inline void load_tss(uint16_t tss_selector) {
    asm volatile("ltr %0" : : "r"(tss_selector));
}

/**
 * Initialize the Task State Segment
 * 
 * This function:
 * 1. Allocates a kernel stack
 * 2. Zeros the TSS structure
 * 3. Configures ring 0 stack pointer and segment
 * 4. Adds TSS to GDT
 * 5. Loads TSS into CPU
 */
void tss_init(void) {
    printf("\n[TSS] Initializing Task State Segment...\n");
    
    // Allocate physical pages for kernel stack
    void *phys = pmm_alloc_pages(KERNEL_STACK_PAGES);
    if (!phys) {
        printf("[TSS] ERROR: Failed to allocate kernel stack!\n");
        return;
    }
    
    // Convert to virtual address and point to top of stack
    kernel_stack_top = (uint32_t)PHYS_TO_VIRT(phys);
    kernel_stack_top += (KERNEL_STACK_PAGES * PAGE_SIZE);
    
    printf("[TSS] Kernel stack allocated at 0x%x (%dKB)\n", 
           kernel_stack_top, (KERNEL_STACK_PAGES * PAGE_SIZE) / 1024);
    
    // Zero-initialize the entire TSS
    uint8_t *tss_ptr = (uint8_t*)&tss;
    for (uint32_t i = 0; i < sizeof(tss_t); i++) {
        tss_ptr[i] = 0;
    }
    
    // Configure ring 0 stack (used during privilege transitions)
    tss.ss0 = GDT_KERNEL_DATA;
    tss.esp0 = kernel_stack_top;
    
    // Set I/O map base to end of TSS (no I/O permissions bitmap)
    tss.iomap_base = sizeof(tss_t);
    
    printf("[TSS] ESP0 = 0x%x, SS0 = 0x%x\n", tss.esp0, tss.ss0);
    
    // Add TSS descriptor to GDT (entry 5, selector 0x28)
    gdt_set_entry(5, (uint32_t)&tss, sizeof(tss_t) - 1, 
                  TSS_ACCESS_BYTE, 0x00);
    
    printf("[TSS] Added to GDT at entry 5 (selector 0x%x)\n", GDT_TSS);
    
    // Load TSS into CPU
    load_tss(GDT_TSS);
    
    printf("[TSS] TSS loaded successfully!\n");
}

/**
 * Update the kernel stack pointer in the TSS
 * 
 * This should be called when switching between processes to ensure
 * each process has its own kernel stack for handling interrupts/syscalls.
 * 
 * @param esp0 New ring 0 stack pointer
 */
void tss_set_kernel_stack(uint32_t esp0) {
    tss.esp0 = esp0;
}
