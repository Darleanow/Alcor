#pragma once
#include <stdint.h>

// Structure du Task State Segment (x86 32-bit)
typedef struct {
    uint32_t prev_tss;   // Lien vers le TSS précédent (non utilisé en mode flat)
    uint32_t esp0;       // Stack pointer ring 0 (CRITIQUE pour syscalls)
    uint32_t ss0;        // Stack segment ring 0
    uint32_t esp1;       // Stack pointer ring 1 (non utilisé)
    uint32_t ss1;        // Stack segment ring 1 (non utilisé)
    uint32_t esp2;       // Stack pointer ring 2 (non utilisé)
    uint32_t ss2;        // Stack segment ring 2 (non utilisé)
    uint32_t cr3;        // Page directory (non utilisé en mode flat)
    uint32_t eip;        // Instruction pointer (non utilisé)
    uint32_t eflags;     // Flags (non utilisé)
    uint32_t eax;        // Registres généraux (non utilisés)
    uint32_t ecx;
    uint32_t edx;
    uint32_t ebx;
    uint32_t esp;
    uint32_t ebp;
    uint32_t esi;
    uint32_t edi;
    uint32_t es;         // Segments (non utilisés)
    uint32_t cs;
    uint32_t ss;
    uint32_t ds;
    uint32_t fs;
    uint32_t gs;
    uint32_t ldt;        // LDT selector (non utilisé)
    uint16_t trap;       // Trap flag
    uint16_t iomap_base; // I/O map base address
} __attribute__((packed)) tss_t;

void tss_init(void);
void tss_set_kernel_stack(uint32_t esp0);