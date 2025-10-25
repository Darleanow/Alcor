#pragma once

#include "memory.h"
#include <stdint.h>

typedef struct {
    /* We avoid storing a persistent mapped PD pointer.
       Use physical address + kmap-on-demand for manipulation. */
    uint32_t *page_directory; /* may be NULL; use only for kernel_as which is mapped */
    uintptr_t physical_addr;
} address_space_t;

void vmm_init(void);
void vmm_extend_direct_mapping(uintptr_t phys_end);
void vmm_switch_to_pmm(void);

void kmap_init(void);
void *kmap(void *phys_page);
void kunmap(void *virt);

address_space_t *vmm_create_address_space(void);
void vmm_destroy_address_space(address_space_t *as);

int vmm_map_page(address_space_t *as, uintptr_t virt, uintptr_t phys, uint32_t flags);
void vmm_unmap_page(address_space_t *as, uintptr_t virt);
uintptr_t vmm_get_physical(address_space_t *as, uintptr_t virt);

void vmm_switch_address_space(address_space_t *as);
address_space_t *vmm_get_kernel_address_space(void);
address_space_t *vmm_get_current_address_space(void);

void vmm_flush_tlb(uintptr_t virt);
