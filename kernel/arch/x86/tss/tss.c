#include "tss.h"
#include "kernel/arch/x86/gdt/gdt.h"
#include "kernel/memory/pmm.h"
#include <kernel/io/io.h>

static tss_t tss;
static uint32_t kernel_stack;

static inline void load_tss(uint16_t tss_segment) {
    asm volatile("ltr %0" : : "r"(tss_segment));
}

void tss_init(void) {
    printf("\n[TSS] Initializing Task State Segment...\n");
    
    // Allouer une stack kernel de 8KB pour les interruptions depuis ring 3
    kernel_stack = (uint32_t)pmm_alloc_pages(1); // 2 pages = 8KB
    if (!kernel_stack) {
        printf("[TSS] Failed to allocate kernel stack!\n");
        return;
    }
    
    // La stack grandit vers le bas, donc on pointe vers le haut
    kernel_stack += (2 * PAGE_SIZE);
    
    printf("[TSS] Kernel stack allocated at 0x%p (8KB)\n", (void*)kernel_stack);
    
    // Initialiser le TSS à zéro
    uint8_t *tss_ptr = (uint8_t*)&tss;
    for (int i = 0; i < sizeof(tss_t); i++) {
        tss_ptr[i] = 0;
    }
    
    // Configurer les champs importants
    tss.ss0 = KERNEL_DS;      // Kernel data segment (0x10)
    tss.esp0 = kernel_stack;  // Stack kernel pour les interruptions
    tss.iomap_base = sizeof(tss_t);  // Pas de I/O permission bitmap
    
    printf("[TSS] ESP0 = 0x%p, SS0 = 0x%x\n", (void*)tss.esp0, tss.ss0);
    
    // Ajouter le TSS à la GDT (entrée 5 = selector 0x28)
    // Access byte: 0xE9 = Present, Ring 0, TSS 32-bit available
    gdt_set_gate(5, (uint32_t)&tss, sizeof(tss_t) - 1, 0xE9, 0x00);
    
    printf("[TSS] Added to GDT at entry 5 (selector 0x28)\n");
    
    // Charger le TSS
    load_tss(TSS_SEL);
    
    printf("[TSS] TSS loaded successfully!\n");
}

void tss_set_kernel_stack(uint32_t esp0) {
    tss.esp0 = esp0;
}