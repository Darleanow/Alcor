/**
 * @file gdt.c
 * @brief Global Descriptor Table implementation
 */

#include "gdt.h"

#define GDT_ENTRY_COUNT 6

// The actual GDT table
static gdt_entry_t gdt[GDT_ENTRY_COUNT];
static gdt_ptr_t gdt_ptr;

// Assembly function to flush GDT and reload segment registers
extern void gdt_flush(uint32_t gdt_ptr_address);

/**
 * Set a GDT entry with the specified parameters
 */
void gdt_set_entry(uint32_t index, uint32_t base, uint32_t limit,
                   uint8_t access, uint8_t granularity) {
  if (index >= GDT_ENTRY_COUNT) {
    return;
  }

  // Set base address
  gdt[index].base_low = (base & 0xFFFF);
  gdt[index].base_middle = (base >> 16) & 0xFF;
  gdt[index].base_high = (base >> 24) & 0xFF;

  // Set limit
  gdt[index].limit_low = (limit & 0xFFFF);
  gdt[index].granularity = (limit >> 16) & 0x0F;

  // Set granularity flags
  gdt[index].granularity |= (granularity & 0xF0);

  // Set access flags
  gdt[index].access = access;
}

/**
 * Initialize the GDT with standard kernel and user segments
 */
void gdt_init(void) {
  // Set up GDT pointer
  gdt_ptr.limit = (sizeof(gdt_entry_t) * GDT_ENTRY_COUNT) - 1;
  gdt_ptr.base = (uint32_t)&gdt;

  // Entry 0: Null descriptor (required by x86)
  gdt_set_entry(0, 0, 0, 0, 0);

  // Entry 1: Kernel code segment (selector 0x08)
  // Ring 0, readable, executable, 32-bit, 4GB limit
  gdt_set_entry(1, 0, 0xFFFFFFFF,
                GDT_ACCESS_PRESENT | GDT_ACCESS_RING0 | GDT_ACCESS_CODE |
                    GDT_ACCESS_WRITABLE,
                GDT_GRAN_4K | GDT_GRAN_32BIT);

  // Entry 2: Kernel data segment (selector 0x10)
  // Ring 0, writable, 32-bit, 4GB limit
  gdt_set_entry(2, 0, 0xFFFFFFFF,
                GDT_ACCESS_PRESENT | GDT_ACCESS_RING0 | GDT_ACCESS_DATA |
                    GDT_ACCESS_WRITABLE,
                GDT_GRAN_4K | GDT_GRAN_32BIT);

  // Entry 3: User code segment (selector 0x18, with RPL=3 -> 0x1B)
  // Ring 3, readable, executable, 32-bit, 4GB limit
  gdt_set_entry(3, 0, 0xFFFFFFFF,
                GDT_ACCESS_PRESENT | GDT_ACCESS_RING3 | GDT_ACCESS_CODE |
                    GDT_ACCESS_WRITABLE,
                GDT_GRAN_4K | GDT_GRAN_32BIT);

  // Entry 4: User data segment (selector 0x20, with RPL=3 -> 0x23)
  // Ring 3, writable, 32-bit, 4GB limit
  gdt_set_entry(4, 0, 0xFFFFFFFF,
                GDT_ACCESS_PRESENT | GDT_ACCESS_RING3 | GDT_ACCESS_DATA |
                    GDT_ACCESS_WRITABLE,
                GDT_GRAN_4K | GDT_GRAN_32BIT);

  // Entry 5: TSS (selector 0x28) - configured later by tss_init()
  gdt_set_entry(5, 0, 0, 0, 0);

  // Load the GDT and update segment registers
  gdt_flush((uint32_t)&gdt_ptr);
}

/**
 * Get a pointer to the TSS entry for external configuration
 */
gdt_entry_t *gdt_get_tss_entry(void) { return &gdt[5]; }
