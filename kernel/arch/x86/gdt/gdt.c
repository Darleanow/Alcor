#include <stdint.h>

typedef struct {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_middle;
    uint8_t access;
    uint8_t granularity;
    uint8_t base_high;
} __attribute__((packed)) gdt_entry_t;

typedef struct {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed)) gdt_ptr_t;

// GDT avec 6 entrées: null, kcode, kdata, ucode, udata, tss
gdt_entry_t gdt[6];
gdt_ptr_t gdt_ptr;

// Fonction en assembleur pour recharger les segments
extern void gdt_flush(uint32_t gdt_ptr_addr);

void gdt_set_gate(int num, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran) {
    gdt[num].base_low = (base & 0xFFFF);
    gdt[num].base_middle = (base >> 16) & 0xFF;
    gdt[num].base_high = (base >> 24) & 0xFF;
    
    gdt[num].limit_low = (limit & 0xFFFF);
    gdt[num].granularity = (limit >> 16) & 0x0F;
    gdt[num].granularity |= gran & 0xF0;
    gdt[num].access = access;
}

void gdt_init(void) {
    gdt_ptr.limit = (sizeof(gdt_entry_t) * 6) - 1;
    gdt_ptr.base = (uint32_t)&gdt;
    
    // Entry 0: Null descriptor
    gdt_set_gate(0, 0, 0, 0, 0);
    
    // Entry 1: Kernel code segment (0x08)
    // Base=0, Limit=0xFFFFFFFF, Access=0x9A (present, ring 0, code, readable)
    // Granularity=0xCF (4KB granularity, 32-bit)
    gdt_set_gate(1, 0, 0xFFFFFFFF, 0x9A, 0xCF);
    
    // Entry 2: Kernel data segment (0x10)
    // Access=0x92 (present, ring 0, data, writable)
    gdt_set_gate(2, 0, 0xFFFFFFFF, 0x92, 0xCF);
    
    // Entry 3: User code segment (0x18, with RPL=3 -> 0x1B)
    // Access=0xFA (present, ring 3, code, readable)
    gdt_set_gate(3, 0, 0xFFFFFFFF, 0xFA, 0xCF);
    
    // Entry 4: User data segment (0x20, with RPL=3 -> 0x23)
    // Access=0xF2 (present, ring 3, data, writable)
    gdt_set_gate(4, 0, 0xFFFFFFFF, 0xF2, 0xCF);
    
    // Entry 5: TSS (0x28) - sera rempli par tss_init()
    gdt_set_gate(5, 0, 0, 0, 0);
    
    gdt_flush((uint32_t)&gdt_ptr);
}