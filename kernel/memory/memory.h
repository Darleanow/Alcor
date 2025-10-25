#pragma once

#include <stdint.h>

#define PAGE_SIZE           4096
#define PAGE_SHIFT          12

#define ALIGN_DOWN(addr)    ((addr) & ~(PAGE_SIZE - 1))
#define ALIGN_UP(addr)      (((addr) + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1))

#define KERNEL_VIRTUAL_BASE     0xC0000000
#define KERNEL_PHYSICAL_BASE    0x00100000

#define LOWMEM_END              0x38000000
#define VMALLOC_START           0xD8000000
#define VMALLOC_END             0xDE000000
#define KMAP_START              0xDE000000
#define KMAP_END                0xE0000000

#define IS_LOWMEM(addr)     ((uintptr_t)(addr) < LOWMEM_END)

#define PHYS_TO_VIRT(addr)  ((typeof(addr))((uintptr_t)(addr) + KERNEL_VIRTUAL_BASE))
#define VIRT_TO_PHYS(addr)  ((typeof(addr))((uintptr_t)(addr) - KERNEL_VIRTUAL_BASE))

#define KERNEL_HEAP_START   0xC0200000
#define KERNEL_HEAP_END     0xC1000000
#define KERNEL_HEAP_SIZE    (KERNEL_HEAP_END - KERNEL_HEAP_START)

#define USER_CODE_START     0x08048000
#define USER_CODE_END       0x40000000
#define USER_HEAP_START     0x40000000
#define USER_HEAP_END       0xBFFF0000
#define USER_STACK_TOP      0xC0000000
#define USER_STACK_BOTTOM   0xBFF00000

#define RECURSIVE_PD_INDEX  1023
#define RECURSIVE_PD_ADDR   0xFFFFF000
#define RECURSIVE_PT_BASE   0xFFC00000

#define GET_PAGE_DIRECTORY()    ((uint32_t*)RECURSIVE_PD_ADDR)
#define GET_PAGE_TABLE(index)   ((uint32_t*)(RECURSIVE_PT_BASE + ((index) * PAGE_SIZE)))

#define PAGE_PRESENT        (1 << 0)
#define PAGE_WRITE          (1 << 1)
#define PAGE_USER           (1 << 2)
#define PAGE_WRITETHROUGH   (1 << 3)
#define PAGE_CACHE_DISABLE  (1 << 4)
#define PAGE_ACCESSED       (1 << 5)
#define PAGE_DIRTY          (1 << 6)
#define PAGE_SIZE_4MB       (1 << 7)
#define PAGE_GLOBAL         (1 << 8)

#define PAGE_FRAME_MASK     0xFFFFF000
#define PAGE_FLAGS_MASK     0x00000FFF

#define PD_INDEX(virt)      (((virt) >> 22) & 0x3FF)
#define PT_INDEX(virt)      (((virt) >> 12) & 0x3FF)
#define PAGE_OFFSET(virt)   ((virt) & 0xFFF)

#define MAX_ORDER           11
#define ORDER_SIZE(order)   (PAGE_SIZE << (order))

#define MAX_PHYSICAL_MEMORY (4ULL * 1024 * 1024 * 1024)

#define E820_RAM            1
#define E820_RESERVED       2
#define E820_ACPI           3
#define E820_NVS            4
#define E820_UNUSABLE       5

#define E820_MAX_ENTRIES    32

typedef struct {
    uint64_t base;
    uint64_t length;
    uint32_t type;
    uint32_t acpi_extended;
} __attribute__((packed)) e820_entry_t;

typedef struct {
    uint32_t entry_count;
    e820_entry_t entries[E820_MAX_ENTRIES];
} __attribute__((packed)) boot_info_t;

static inline int is_kernel_address(uintptr_t addr) {
    return addr >= KERNEL_VIRTUAL_BASE && addr < KERNEL_HEAP_END;
}

static inline int is_user_heap(uintptr_t addr) {
    return addr >= USER_HEAP_START && addr < USER_HEAP_END;
}

static inline int is_user_stack(uintptr_t addr) {
    return addr >= USER_STACK_BOTTOM && addr < USER_STACK_TOP;
}