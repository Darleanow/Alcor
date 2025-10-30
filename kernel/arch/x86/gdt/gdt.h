/**
 * @file gdt.h
 * @brief Global Descriptor Table management for x86 protected mode
 */

#ifndef GDT_H
#define GDT_H

#include <stdint.h>

// Segment selectors - values to load into segment registers
#define GDT_KERNEL_CODE 0x08 // Ring 0 code segment
#define GDT_KERNEL_DATA 0x10 // Ring 0 data segment
#define GDT_USER_CODE 0x18   // Ring 3 code segment
#define GDT_USER_DATA 0x20   // Ring 3 data segment
#define GDT_TSS 0x28         // Task State Segment

// User mode selectors with RPL=3 bits set
#define GDT_USER_CODE_RPL 0x1B // User code with RPL=3
#define GDT_USER_DATA_RPL 0x23 // User data with RPL=3

// Access byte flags
#define GDT_ACCESS_PRESENT 0x80  // Segment is present
#define GDT_ACCESS_RING0 0x00    // Ring 0 (kernel)
#define GDT_ACCESS_RING3 0x60    // Ring 3 (user)
#define GDT_ACCESS_CODE 0x18     // Code segment
#define GDT_ACCESS_DATA 0x10     // Data segment
#define GDT_ACCESS_WRITABLE 0x02 // Writable (data) / Readable (code)

// Granularity byte flags
#define GDT_GRAN_4K 0x80    // 4KB granularity
#define GDT_GRAN_BYTE 0x00  // Byte granularity
#define GDT_GRAN_32BIT 0x40 // 32-bit mode
#define GDT_GRAN_16BIT 0x00 // 16-bit mode

// GDT entry structure (8 bytes)
typedef struct {
  uint16_t limit_low;  // Limit bits 0-15
  uint16_t base_low;   // Base bits 0-15
  uint8_t base_middle; // Base bits 16-23
  uint8_t access;      // Access flags
  uint8_t granularity; // Limit bits 16-19 + flags
  uint8_t base_high;   // Base bits 24-31
} __attribute__((packed)) gdt_entry_t;

// GDT pointer for LGDT instruction
typedef struct {
  uint16_t limit; // Size of GDT - 1
  uint32_t base;  // Address of GDT
} __attribute__((packed)) gdt_ptr_t;

// Initialize the GDT with default segments
void gdt_init(void);

// Set a GDT entry (for advanced usage like TSS)
void gdt_set_entry(uint32_t index, uint32_t base, uint32_t limit,
                   uint8_t access, uint8_t granularity);

// Get pointer to TSS entry for configuration
gdt_entry_t *gdt_get_tss_entry(void);

#endif // GDT_H
