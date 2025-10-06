#include "vmm.h"
#include "kheap.h"
#include "pmm.h"
#include <kernel/io/io.h>

static address_space_t kernel_address_space;
static address_space_t *current_address_space = NULL;
extern char kernel_start;
extern char kernel_end;

static inline void enable_paging(uintptr_t page_directory_phys) {
    asm volatile(
        "mov %0, %%cr3\n"
        "mov %%cr0, %%eax\n"
        "or $0x80000001, %%eax\n"  // PE + PG bits
        "mov %%eax, %%cr0\n"
        :: "r"(page_directory_phys) : "eax"
    );
}

void vmm_flush_tlb(uintptr_t virt_addr) {
    asm volatile("invlpg (%0)" :: "r"(virt_addr) : "memory");
}

static inline void flush_tlb_all(void) {
    asm volatile(
        "mov %%cr3, %%eax\n"
        "mov %%eax, %%cr3\n"
        ::: "eax"
    );
}

void vmm_init(void) {
    printf("\n[VMM] Initializing Virtual Memory Manager...\n");

    // Allouer le page directory du kernel
    page_directory_t *pd = (page_directory_t *)pmm_alloc_pages(0);
    if (!pd) {
        printf("[VMM] Failed to allocate page directory!\n");
        return;
    }

    kernel_address_space.page_directory = pd;
    kernel_address_space.physical_addr = (uintptr_t)pd;

    // Initialiser toutes les entrées comme non présentes
    for (int i = 0; i < 1024; i++) {
        pd->entries[i] = 0;
    }

    printf("[VMM] Page directory at 0x%p\n", pd);

    // Identity map les premiers 16MB (kernel + VGA + devices)
    // On va mapper 0x00000000 - 0x01000000 (16MB)
    printf("[VMM] Identity mapping first 16MB...\n");
    
    for (uintptr_t virt = 0; virt < 0x01000000; virt += PAGE_SIZE) {
        vmm_map_page(&kernel_address_space, virt, virt, 
                     PAGE_PRESENT | PAGE_WRITE);
    }

    // Activer la pagination
    printf("[VMM] Enabling paging...\n");
    enable_paging(kernel_address_space.physical_addr);

    current_address_space = &kernel_address_space;

    printf("[VMM] Paging enabled successfully!\n");
}

address_space_t *vmm_create_address_space(void) {
    address_space_t *as = (address_space_t *)kmalloc(sizeof(address_space_t));
    if (!as) {
        return NULL;
    }

    page_directory_t *pd = (page_directory_t *)pmm_alloc_pages(0);
    if (!pd) {
        kfree(as);
        return NULL;
    }

    as->page_directory = pd;
    as->physical_addr = (uintptr_t)pd;

    // Initialiser toutes les entrées comme non présentes
    for (int i = 0; i < 1024; i++) {
        pd->entries[i] = 0;
    }

    // Copier les mappings du kernel (premiers 16MB)
    // Les 16 premières entrées du page directory
    for (int i = 0; i < 16; i++) {
        pd->entries[i] = kernel_address_space.page_directory->entries[i];
    }

    return as;
}

void vmm_destroy_address_space(address_space_t *as) {
    if (!as || as == &kernel_address_space) {
        return;
    }

    // Libérer toutes les page tables (sauf celles du kernel)
    for (int i = 16; i < 1024; i++) {
        if (as->page_directory->entries[i] & PAGE_PRESENT) {
            page_table_t *pt = (page_table_t *)(as->page_directory->entries[i] & PAGE_FRAME_MASK);
            pmm_free_pages(pt, 0);
        }
    }

    // Libérer le page directory
    pmm_free_pages(as->page_directory, 0);
    kfree(as);
}

int vmm_map_page(address_space_t *as, uintptr_t virt, uintptr_t phys, uint32_t flags) {
    uint32_t pd_index = PAGE_DIRECTORY_INDEX(virt);
    uint32_t pt_index = PAGE_TABLE_INDEX(virt);

    page_directory_t *pd = as->page_directory;

    // Vérifier si la page table existe
    if (!(pd->entries[pd_index] & PAGE_PRESENT)) {
        // Allouer une nouvelle page table
        page_table_t *pt = (page_table_t *)pmm_alloc_pages(0);
        if (!pt) {
            return -1;
        }

        // Initialiser la page table
        for (int i = 0; i < 1024; i++) {
            pt->entries[i] = 0;
        }

        // Ajouter au page directory
        pd->entries[pd_index] = ((uintptr_t)pt & PAGE_FRAME_MASK) | 
                                PAGE_PRESENT | PAGE_WRITE | (flags & PAGE_USER);
    }

    // Récupérer la page table
    page_table_t *pt = (page_table_t *)(pd->entries[pd_index] & PAGE_FRAME_MASK);

    // Mapper la page
    pt->entries[pt_index] = (phys & PAGE_FRAME_MASK) | flags | PAGE_PRESENT;

    // Flush TLB pour cette adresse
    vmm_flush_tlb(virt);

    return 0;
}

void vmm_unmap_page(address_space_t *as, uintptr_t virt) {
    uint32_t pd_index = PAGE_DIRECTORY_INDEX(virt);
    uint32_t pt_index = PAGE_TABLE_INDEX(virt);

    page_directory_t *pd = as->page_directory;

    if (!(pd->entries[pd_index] & PAGE_PRESENT)) {
        return;
    }

    page_table_t *pt = (page_table_t *)(pd->entries[pd_index] & PAGE_FRAME_MASK);
    pt->entries[pt_index] = 0;

    vmm_flush_tlb(virt);
}

void vmm_switch_address_space(address_space_t *as) {
    current_address_space = as;
    asm volatile("mov %0, %%cr3" :: "r"(as->physical_addr));
}

address_space_t *vmm_get_kernel_address_space(void) {
    return &kernel_address_space;
}

uintptr_t vmm_get_physical_address(address_space_t *as, uintptr_t virt) {
    uint32_t pd_index = PAGE_DIRECTORY_INDEX(virt);
    uint32_t pt_index = PAGE_TABLE_INDEX(virt);

    page_directory_t *pd = as->page_directory;

    if (!(pd->entries[pd_index] & PAGE_PRESENT)) {
        return 0;
    }

    page_table_t *pt = (page_table_t *)(pd->entries[pd_index] & PAGE_FRAME_MASK);

    if (!(pt->entries[pt_index] & PAGE_PRESENT)) {
        return 0;
    }

    return (pt->entries[pt_index] & PAGE_FRAME_MASK) | PAGE_OFFSET(virt);
}

address_space_t *vmm_get_current_address_space(void) {
    return current_address_space;
}

void vmm_set_current_address_space(address_space_t *as) {
    current_address_space = as;
}