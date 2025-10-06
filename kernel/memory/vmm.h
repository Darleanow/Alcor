#pragma once
#include <stddef.h>
#include <stdint.h>

// Flags pour les page table entries
#define PAGE_PRESENT    (1 << 0)
#define PAGE_WRITE      (1 << 1)
#define PAGE_USER       (1 << 2)
#define PAGE_WRITETHROUGH (1 << 3)
#define PAGE_CACHE_DISABLE (1 << 4)
#define PAGE_ACCESSED   (1 << 5)
#define PAGE_DIRTY      (1 << 6)
#define PAGE_SIZE_4MB   (1 << 7)

#define PAGE_FRAME_MASK 0xFFFFF000

// Macros pour la pagination
#define PAGE_DIRECTORY_INDEX(virt) (((virt) >> 22) & 0x3FF)
#define PAGE_TABLE_INDEX(virt) (((virt) >> 12) & 0x3FF)
#define PAGE_OFFSET(virt) ((virt) & 0xFFF)

typedef uint32_t page_table_entry_t;
typedef uint32_t page_directory_entry_t;

typedef struct {
    page_table_entry_t entries[1024];
} __attribute__((aligned(4096))) page_table_t;

typedef struct {
    page_directory_entry_t entries[1024];
} __attribute__((aligned(4096))) page_directory_t;

typedef struct {
    page_directory_t *page_directory;
    uintptr_t physical_addr;
} address_space_t;

// Fonctions principales
void vmm_init(void);
address_space_t *vmm_create_address_space(void);
void vmm_destroy_address_space(address_space_t *as);
int vmm_map_page(address_space_t *as, uintptr_t virt, uintptr_t phys, uint32_t flags);
void vmm_unmap_page(address_space_t *as, uintptr_t virt);
void vmm_switch_address_space(address_space_t *as);
address_space_t *vmm_get_kernel_address_space(void);

// Helpers
uintptr_t vmm_get_physical_address(address_space_t *as, uintptr_t virt);
void vmm_flush_tlb(uintptr_t virt_addr);

address_space_t *vmm_get_current_address_space(void);
void vmm_set_current_address_space(address_space_t *as);