/**
 * @file tss.h
 * @brief Task State Segment (TSS) management for x86 hardware task switching
 */

#ifndef TSS_H
#define TSS_H

#include <stdint.h>

/**
 * Task State Segment structure (x86 32-bit)
 * 
 * The TSS is used by the CPU during privilege level changes (e.g., system calls).
 * Most fields are unused in modern flat memory model, except esp0/ss0 which
 * define the kernel stack used when transitioning from ring 3 to ring 0.
 */
typedef struct {
    uint32_t prev_tss;      // Previous TSS (unused in flat model)
    uint32_t esp0;          // Ring 0 stack pointer (CRITICAL for syscalls)
    uint32_t ss0;           // Ring 0 stack segment
    uint32_t esp1;          // Ring 1 stack pointer (unused)
    uint32_t ss1;           // Ring 1 stack segment (unused)
    uint32_t esp2;          // Ring 2 stack pointer (unused)
    uint32_t ss2;           // Ring 2 stack segment (unused)
    uint32_t cr3;           // Page directory base (unused in flat model)
    uint32_t eip;           // Instruction pointer (unused)
    uint32_t eflags;        // CPU flags (unused)
    uint32_t eax;           // General purpose registers (unused)
    uint32_t ecx;
    uint32_t edx;
    uint32_t ebx;
    uint32_t esp;
    uint32_t ebp;
    uint32_t esi;
    uint32_t edi;
    uint32_t es;            // Segment selectors (unused)
    uint32_t cs;
    uint32_t ss;
    uint32_t ds;
    uint32_t fs;
    uint32_t gs;
    uint32_t ldt;           // LDT selector (unused)
    uint16_t trap;          // Trap flag for debugging
    uint16_t iomap_base;    // I/O permission bitmap base offset
} __attribute__((packed)) tss_t;

// Initialize the TSS and load it into the CPU
void tss_init(void);

// Update the kernel stack pointer (used for per-process kernel stacks)
void tss_set_kernel_stack(uint32_t esp0);

#endif // TSS_H
