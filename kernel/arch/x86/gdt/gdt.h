#pragma once
#include <stdint.h>

// Selectors de segments
#define KERNEL_CS  0x08  // Code kernel (entry 1)
#define KERNEL_DS  0x10  // Data kernel (entry 2)
#define USER_CS    0x1B  // Code user (entry 3 | RPL=3)
#define USER_DS    0x23  // Data user (entry 4 | RPL=3)
#define TSS_SEL    0x28  // TSS (entry 5)

// Structure d'une entrée GDT
typedef struct {
    uint16_t limit_low;    // Limite 0-15
    uint16_t base_low;     // Base 0-15
    uint8_t base_middle;   // Base 16-23
    uint8_t access;        // Flags d'accès
    uint8_t granularity;   // Limite 16-19 + flags
    uint8_t base_high;     // Base 24-31
} __attribute__((packed)) gdt_entry_t;

// Pointeur GDT pour l'instruction lgdt
typedef struct {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed)) gdt_ptr_t;

void gdt_init(void);
void gdt_set_gate(int num, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran);


// La GDT elle-même (6 entrées)
extern gdt_entry_t gdt[6];