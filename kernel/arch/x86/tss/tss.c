#include "tss.h"
#include "kernel/arch/x86/gdt/gdt.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/memory.h"
#include <kernel/io/io.h>

static tss_t tss;
static uint32_t kernel_stack;

static inline void load_tss(uint16_t tss_segment) {
    asm volatile("ltr %0" : : "r"(tss_segment));
}

void tss_init(void) {
    printf("\n[TSS] Initializing Task State Segment...\n");
    
    void *phys = pmm_alloc_pages(1);
    if (!phys) {
        printf("[TSS] Failed to allocate kernel stack!\n");
        return;
    }
    
    kernel_stack = (uint32_t)PHYS_TO_VIRT(phys);
    kernel_stack += (2 * PAGE_SIZE);
    
    printf("[TSS] Kernel stack allocated at 0x%x (8KB)\n", kernel_stack);
    
    uint8_t *tss_ptr = (uint8_t*)&tss;
    for (uint32_t i = 0; i < sizeof(tss_t); i++) {
        tss_ptr[i] = 0;
    }
    
    tss.ss0 = KERNEL_DS;
    tss.esp0 = kernel_stack;
    tss.iomap_base = sizeof(tss_t);
    
    printf("[TSS] ESP0 = 0x%x, SS0 = 0x%x\n", tss.esp0, tss.ss0);
    
    gdt_set_gate(5, (uint32_t)&tss, sizeof(tss_t) - 1, 0xE9, 0x00);
    
    printf("[TSS] Added to GDT at entry 5 (selector 0x28)\n");
    
    load_tss(TSS_SEL);
    
    printf("[TSS] TSS loaded successfully!\n");
}

void tss_set_kernel_stack(uint32_t esp0) {
    tss.esp0 = esp0;
}