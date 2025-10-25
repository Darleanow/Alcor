#include "vmm.h"
#include "pmm.h"
#include "bootstrap_alloc.h"

extern int printf(const char *format, ...);

static address_space_t kernel_as;
static address_space_t *current_as = NULL;
static int use_bootstrap = 1;

#define KMAP_SLOTS 128

static struct {
    uintptr_t virt_base;
    void *phys_pages[KMAP_SLOTS];
    int used[KMAP_SLOTS];
    int initialized;
} kmap_pool;

void vmm_flush_tlb(uintptr_t virt) {
    asm volatile("invlpg (%0)" :: "r"(virt) : "memory");
}

static void flush_tlb_all(void) {
    asm volatile("mov %%cr3, %%eax; mov %%eax, %%cr3" ::: "eax");
}

void vmm_init(void) {
    printf("\n[VMM] Initializing virtual memory...\n");

    uintptr_t pd_phys;
    asm volatile("mov %%cr3, %0" : "=r"(pd_phys));

    kernel_as.physical_addr = pd_phys;
    kernel_as.page_directory = NULL;
    current_as = &kernel_as;

    uint32_t *pd = (uint32_t *)PHYS_TO_VIRT(pd_phys);

    uint32_t want = (pd_phys & PAGE_FRAME_MASK) | PAGE_PRESENT | PAGE_WRITE;
    if ((pd[RECURSIVE_PD_INDEX] & PAGE_FRAME_MASK) != (pd_phys & PAGE_FRAME_MASK)) {
        pd[RECURSIVE_PD_INDEX] = want;
        asm volatile("mov %0, %%cr3" :: "r"(pd_phys) : "memory");
        printf("[VMM] Recursive PD set at index %u\n", RECURSIVE_PD_INDEX);
    }

    vmm_extend_direct_mapping(LOWMEM_END);
    printf("[VMM] Direct mapping ready up to 0x%08x\n", (uint32_t)LOWMEM_END);
}

void kmap_init(void) {
    kmap_pool.virt_base = KMAP_START;
    kmap_pool.initialized = 1;
    
    for (int i = 0; i < KMAP_SLOTS; i++) {
        kmap_pool.phys_pages[i] = NULL;
        kmap_pool.used[i] = 0;
    }
    
    uint32_t *pd = GET_PAGE_DIRECTORY();
    
    for (uintptr_t virt = KMAP_START; virt < KMAP_END; virt += (1024 * PAGE_SIZE)) {
        uint32_t pd_idx = PD_INDEX(virt);
        
        if (!(pd[pd_idx] & PAGE_PRESENT)) {
            uint32_t *pt_phys = (uint32_t *)bootstrap_alloc_page();
            if (!pt_phys) {
                printf("[VMM] ERROR: Failed to allocate PT for kmap!\n");
                return;
            }
            
            pd[pd_idx] = (uintptr_t)pt_phys | PAGE_PRESENT | PAGE_WRITE;
            
            uint32_t *pt = GET_PAGE_TABLE(pd_idx);
            vmm_flush_tlb((uintptr_t)pt);
            
            for (int i = 0; i < 1024; i++) {
                pt[i] = 0;
            }
        }
    }
    
    printf("[VMM] kmap pool initialized: %d slots\n", KMAP_SLOTS);
}

void *kmap(void *phys_page) {
    if (!kmap_pool.initialized) return NULL;
    
    if (IS_LOWMEM((uintptr_t)phys_page)) {
        return PHYS_TO_VIRT(phys_page);
    }
    
    for (int i = 0; i < KMAP_SLOTS; i++) {
        if (!kmap_pool.used[i]) {
            uintptr_t virt = kmap_pool.virt_base + (i * PAGE_SIZE);
            
            if (vmm_map_page(&kernel_as, virt, (uintptr_t)phys_page,
                           PAGE_PRESENT | PAGE_WRITE) != 0) {
                return NULL;
            }
            
            kmap_pool.phys_pages[i] = phys_page;
            kmap_pool.used[i] = 1;
            
            return (void *)virt;
        }
    }
    
    return NULL;
}

void kunmap(void *virt) {
    uintptr_t addr = (uintptr_t)virt;
    
    if (addr < KMAP_START || addr >= KMAP_END) return;
    
    int slot = (addr - kmap_pool.virt_base) / PAGE_SIZE;
    
    if (slot >= 0 && slot < KMAP_SLOTS && kmap_pool.used[slot]) {
        vmm_unmap_page(&kernel_as, addr);
        kmap_pool.used[slot] = 0;
        kmap_pool.phys_pages[slot] = NULL;
    }
}

void vmm_extend_direct_mapping(uintptr_t phys_end) {
    uintptr_t map_end = ALIGN_UP(phys_end);
    
    if (map_end > LOWMEM_END) {
        map_end = LOWMEM_END;
    }

    uintptr_t phys = KERNEL_PHYSICAL_BASE;
    uint32_t pages_mapped = 0;

    while (phys < map_end) {
        uintptr_t virt = PHYS_TO_VIRT(phys);

        if (vmm_get_physical(&kernel_as, virt) == 0) {
            if (vmm_map_page(&kernel_as, virt, phys, PAGE_PRESENT | PAGE_WRITE) != 0) {
                printf("[VMM] ERROR: Failed to map page at 0x%x\n", phys);
                break;
            }
            pages_mapped++;
        }
        
        phys += PAGE_SIZE;
    }
    
    printf("[VMM] Direct mapping: %u pages added (%u KB)\n",
           pages_mapped, pages_mapped * 4);
    
    uintptr_t used, total;
    bootstrap_get_stats(&used, &total);
    printf("[VMM] Bootstrap used: %u KB / %u KB\n",
           (uint32_t)(used / 1024), (uint32_t)(total / 1024));
}

void vmm_switch_to_pmm(void) {
    use_bootstrap = 0;
    printf("[VMM] Switched to PMM allocator\n");
}

address_space_t *vmm_create_address_space(void) {
    void *pd_phys = pmm_alloc_pages(0);
    if (!pd_phys) return NULL;

    uint32_t *pd = IS_LOWMEM((uintptr_t)pd_phys)
        ? (uint32_t *)PHYS_TO_VIRT((uintptr_t)pd_phys)
        : (uint32_t *)kmap(pd_phys);
    if (!pd) {
        pmm_free_pages(pd_phys, 0);
        return NULL;
    }

    for (int i = 0; i < 1024; i++) pd[i] = 0;

    pd[RECURSIVE_PD_INDEX] = ((uintptr_t)pd_phys & PAGE_FRAME_MASK) | PAGE_PRESENT | PAGE_WRITE;

    uint32_t *kpd = GET_PAGE_DIRECTORY();
    for (int i = 768; i < 1023; i++) {
        pd[i] = kpd[i];
    }

    if (!IS_LOWMEM((uintptr_t)pd_phys)) kunmap(pd);

    address_space_t *as = (address_space_t *)kmalloc(sizeof(address_space_t));
    if (!as) {
        pmm_free_pages(pd_phys, 0);
        return NULL;
    }
    as->page_directory = NULL;
    as->physical_addr = (uintptr_t)pd_phys;
    return as;
}

void vmm_destroy_address_space(address_space_t *as) {
    if (!as || as == &kernel_as) return;

    uint32_t *pd = IS_LOWMEM(as->physical_addr)
        ? (uint32_t *)PHYS_TO_VIRT(as->physical_addr)
        : (uint32_t *)kmap((void *)as->physical_addr);
    if (!pd) return;

    for (int i = 0; i < 768; i++) {
        if (pd[i] & PAGE_PRESENT) {
            void *pt_phys = (void *)(pd[i] & PAGE_FRAME_MASK);
            pmm_free_pages(pt_phys, 0);
        }
    }

    if (!IS_LOWMEM(as->physical_addr)) kunmap(pd);
    pmm_free_pages((void *)as->physical_addr, 0);
    kfree(as);
}

int vmm_map_page(address_space_t *as, uintptr_t virt, uintptr_t phys, uint32_t flags) {
    uint32_t pd_idx = PD_INDEX(virt);
    uint32_t pt_idx = PT_INDEX(virt);

    int is_current = (as == current_as);

    uint32_t *pd;
    if (is_current) {
        pd = GET_PAGE_DIRECTORY();
    } else {
        pd = IS_LOWMEM(as->physical_addr)
            ? (uint32_t *)PHYS_TO_VIRT(as->physical_addr)
            : (uint32_t *)kmap((void *)as->physical_addr);
        if (!pd) return -1;
    }

    if (!(pd[pd_idx] & PAGE_PRESENT)) {
        void *pt_phys = use_bootstrap ? bootstrap_alloc_page() : pmm_alloc_pages(0);
        if (!pt_phys) {
            if (!is_current && !IS_LOWMEM(as->physical_addr)) kunmap(pd);
            return -1;
        }

        pd[pd_idx] = (uintptr_t)pt_phys | PAGE_PRESENT | PAGE_WRITE | (flags & PAGE_USER);

        uint32_t *pt = GET_PAGE_TABLE(pd_idx);
        if (is_current) {
            vmm_flush_tlb((uintptr_t)pt);
        }
        for (int i = 0; i < 1024; i++) pt[i] = 0;
    }

    uint32_t *pt = GET_PAGE_TABLE(pd_idx);
    pt[pt_idx] = (ALIGN_DOWN(phys) & PAGE_FRAME_MASK) | PAGE_PRESENT | 
                 (flags & (PAGE_USER | PAGE_WRITE | PAGE_GLOBAL));

    if (!is_current && !IS_LOWMEM(as->physical_addr)) kunmap(pd);
    if (is_current) vmm_flush_tlb(virt);
    return 0;
}

void vmm_unmap_page(address_space_t *as, uintptr_t virt) {
    uint32_t pd_idx = PD_INDEX(virt);
    uint32_t pt_idx = PT_INDEX(virt);

    int is_current = (as == current_as);

    uint32_t *pd;
    if (is_current) {
        pd = GET_PAGE_DIRECTORY();
    } else {
        pd = IS_LOWMEM(as->physical_addr)
            ? (uint32_t *)PHYS_TO_VIRT(as->physical_addr)
            : (uint32_t *)kmap((void *)as->physical_addr);
        if (!pd) return;
    }

    if (!(pd[pd_idx] & PAGE_PRESENT)) {
        if (!is_current && !IS_LOWMEM(as->physical_addr)) kunmap(pd);
        return;
    }

    uint32_t *pt = GET_PAGE_TABLE(pd_idx);
    pt[pt_idx] = 0;

    if (!is_current && !IS_LOWMEM(as->physical_addr)) kunmap(pd);
    if (is_current) vmm_flush_tlb(virt);
}

uintptr_t vmm_get_physical(address_space_t *as, uintptr_t virt) {
    uint32_t pd_idx = PD_INDEX(virt);
    uint32_t pt_idx = PT_INDEX(virt);

    int is_current = (as == current_as);

    uint32_t *pd;
    if (is_current) {
        pd = GET_PAGE_DIRECTORY();
    } else {
        pd = IS_LOWMEM(as->physical_addr)
            ? (uint32_t *)PHYS_TO_VIRT(as->physical_addr)
            : (uint32_t *)kmap((void *)as->physical_addr);
        if (!pd) return 0;
    }

    if (!(pd[pd_idx] & PAGE_PRESENT)) {
        if (!is_current && !IS_LOWMEM(as->physical_addr)) kunmap(pd);
        return 0;
    }

    uint32_t *pt = GET_PAGE_TABLE(pd_idx);
    uintptr_t phys = pt[pt_idx] & PAGE_FRAME_MASK;

    if (!is_current && !IS_LOWMEM(as->physical_addr)) kunmap(pd);
    return phys | PAGE_OFFSET(virt);
}

void vmm_switch_address_space(address_space_t *as) {
    current_as = as;
    asm volatile("mov %0, %%cr3" :: "r"(as->physical_addr));
}

address_space_t *vmm_get_kernel_address_space(void) {
    return &kernel_as;
}

address_space_t *vmm_get_current_address_space(void) {
    return current_as;
}