#include "pmm.h"
#include "bootstrap_alloc.h"
#include "vmm.h"
#include <stdbool.h>

extern int printf(const char *format, ...);
extern char kernel_physical_end;

#ifndef MIN
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#endif

typedef struct {
    boot_info_t *boot_info;
    uintptr_t memory_start;
    uintptr_t memory_end;
    uint32_t total_pages;

    page_t *mem_map;
    zone_t zones[ZONE_MAX];
    size_t free_pages_accounting;
} pmm_state_t;

static pmm_state_t pmm;

static inline uint32_t page_index(uintptr_t phys) {
    return (uint32_t)((phys - pmm.memory_start) >> PAGE_SHIFT);
}

uintptr_t pmm_page_index_to_phys(uint32_t idx) {
    return pmm.memory_start + ((uintptr_t)idx << PAGE_SHIFT);
}

page_t *pmm_phys_to_page(uintptr_t phys) {
    if (phys < pmm.memory_start || phys >= pmm.memory_end) return NULL;
    return &pmm.mem_map[page_index(phys)];
}

int pmm_phys_is_lowmem(uintptr_t phys) {
    return IS_LOWMEM(phys);
}

zone_t *pmm_get_zone(zone_type_t z) {
    return &pmm.zones[z];
}

page_t *pmm_get_mem_map(void) {
    return pmm.mem_map;
}

uint32_t pmm_get_total_pages(void) {
    return pmm.total_pages;
}

static inline void list_push(page_t **head, page_t *pg) {
    pg->next = *head;
    pg->prev = NULL;
    if (*head) (*head)->prev = pg;
    *head = pg;
}

static inline void list_remove(page_t **head, page_t *pg) {
    if (pg->prev) pg->prev->next = pg->next;
    if (pg->next) pg->next->prev = pg->prev;
    if (*head == pg) *head = pg->next;
    pg->next = pg->prev = NULL;
}

static inline uint32_t buddy_index(uint32_t idx, size_t order) {
    return idx ^ (1u << order);
}

void pmm_init(boot_info_t *boot_info) {
    printf("\n[PMM] Phase 1: Minimal initialization...\n");

    uintptr_t kernel_end = ALIGN_UP((uintptr_t)&kernel_physical_end);
    uintptr_t highest = 0;
    uint64_t total_ram = 0;

    for (uint32_t i = 0; i < boot_info->entry_count; i++) {
        e820_entry_t *e = &boot_info->entries[i];
        if (e->type != E820_RAM) continue;
        uintptr_t start = ALIGN_UP((uintptr_t)e->base);
        uintptr_t end = ALIGN_DOWN((uintptr_t)(e->base + e->length));
        if (end > highest) highest = end;
        total_ram += e->length;
    }

    if (highest > MAX_PHYSICAL_MEMORY) highest = MAX_PHYSICAL_MEMORY;

    pmm.memory_start = ALIGN_UP(kernel_end);
    pmm.memory_end   = ALIGN_DOWN(highest);
    
    if (pmm.memory_end <= pmm.memory_start) {
        printf("[PMM] ERROR: No free physical memory.\n");
        while (1) { asm volatile("hlt"); }
    }

    uintptr_t boot_avail_start = pmm.memory_start;
    uintptr_t boot_avail_end   = MIN(pmm.memory_start + 16*1024*1024, pmm.memory_end);
    bootstrap_init(boot_avail_start, boot_avail_end);

    pmm.total_pages = (uint32_t)((pmm.memory_end - pmm.memory_start) >> PAGE_SHIFT);
    size_t mem_map_bytes = (size_t)pmm.total_pages * sizeof(page_t);
    size_t mem_map_pages = (ALIGN_UP(mem_map_bytes) >> PAGE_SHIFT);
    
    uintptr_t mem_map_phys = (uintptr_t)bootstrap_alloc_page();
    if (!mem_map_phys) {
        printf("[PMM] ERROR: bootstrap_alloc_page failed for mem_map.\n");
        while (1) { asm volatile("hlt"); }
    }
    
    for (size_t i = 1; i < mem_map_pages; i++) {
        void *p = bootstrap_alloc_page();
        if (!p) {
            printf("[PMM] ERROR: Insufficient bootstrap space for mem_map.\n");
            while (1) { asm volatile("hlt"); }
        }
    }

    pmm.mem_map = (page_t*)PHYS_TO_VIRT(mem_map_phys);

    pmm.zones[ZONE_NORMAL] = (zone_t){
        .name = "ZONE_NORMAL",
        .start = pmm.memory_start,
        .end   = MIN(pmm.memory_end, LOWMEM_END),
        .first_page = 0,
        .page_count = 0,
        .free_pages = 0
    };
    
    pmm.zones[ZONE_HIGHMEM] = (zone_t){
        .name = "ZONE_HIGHMEM",
        .start = (pmm.memory_end > LOWMEM_END) ? LOWMEM_END : pmm.memory_end,
        .end   = pmm.memory_end,
        .first_page = 0,
        .page_count = 0,
        .free_pages = 0
    };

    for (int z = 0; z < ZONE_MAX; z++) {
        zone_t *zone = &pmm.zones[z];
        if (zone->end <= zone->start) continue;
        zone->first_page = page_index(zone->start);
        zone->page_count = (uint32_t)((zone->end - zone->start) >> PAGE_SHIFT);
    }

    printf("[PMM] Detected RAM: %u MiB (usable: [%#x, %#x))\n",
        (uint32_t)(total_ram >> 20), (uint32_t)pmm.memory_start, (uint32_t)pmm.memory_end);
    printf("[PMM] ZONE_NORMAL: [%#x, %#x) pages=%u\n",
        (uint32_t)pmm.zones[ZONE_NORMAL].start, (uint32_t)pmm.zones[ZONE_NORMAL].end,
        pmm.zones[ZONE_NORMAL].page_count);
    printf("[PMM] ZONE_HIGHMEM: [%#x, %#x) pages=%u\n",
        (uint32_t)pmm.zones[ZONE_HIGHMEM].start, (uint32_t)pmm.zones[ZONE_HIGHMEM].end,
        pmm.zones[ZONE_HIGHMEM].page_count);

    pmm.boot_info = boot_info;
    printf("[PMM] Phase 1 complete\n");
}

void pmm_finalize_init(void) {
    printf("\n[PMM] Phase 2: Building buddy free lists...\n");

    for (uint32_t i = 0; i < pmm.total_pages; i++) {
        page_t *pg = &pmm.mem_map[i];
        pg->flags = PAGE_FLAG_FREE;
        pg->order = (uint16_t)~0u;
        pg->zone_id = (i < pmm.zones[ZONE_HIGHMEM].first_page) ? ZONE_NORMAL : ZONE_HIGHMEM;
        pg->next = pg->prev = NULL;
        pg->index = i;
    }

    for (uint32_t i = 0; i < pmm.total_pages; i++) {
        uintptr_t phys = pmm_page_index_to_phys(i);
        int is_ram = 0;
        for (uint32_t j = 0; j < pmm.boot_info->entry_count; j++) {
            e820_entry_t *e = &pmm.boot_info->entries[j];
            if (e->type != E820_RAM) continue;
            uintptr_t start = ALIGN_UP((uintptr_t)e->base);
            uintptr_t end   = ALIGN_DOWN((uintptr_t)(e->base + e->length));
            if (phys >= start && (phys + PAGE_SIZE) <= end) {
                is_ram = 1;
                break;
            }
        }
        if (!is_ram) {
            pmm.mem_map[i].flags &= ~PAGE_FLAG_FREE;
        }
    }

    for (int z = 0; z < ZONE_MAX; z++) {
        zone_t *zone = &pmm.zones[z];
        if (zone->page_count == 0) continue;

        uint32_t begin = zone->first_page;
        uint32_t end   = begin + zone->page_count;
        uint32_t idx = begin;

        for (size_t o = 0; o <= MAX_ORDER; o++) zone->free_area[o].head = NULL;

        while (idx < end) {
            if (!(pmm.mem_map[idx].flags & PAGE_FLAG_FREE)) {
                idx++;
                continue;
            }

            size_t order = 0;
            for (;;) {
                if (order == MAX_ORDER) break;
                uint32_t block_pages = 1u << order;
                if ((idx & (block_pages - 1)) != 0) break;
                if (idx + block_pages > end) break;
                
                bool all_free = true;
                for (uint32_t k = 0; k < block_pages; k++) {
                    if (!(pmm.mem_map[idx + k].flags & PAGE_FLAG_FREE)) {
                        all_free = false;
                        break;
                    }
                }
                if (!all_free) break;
                order++;
            }
            if (order > 0) order--;

            page_t *pg = &pmm.mem_map[idx];
            pg->order = (uint16_t)order;
            list_push(&zone->free_area[order].head, pg);
            zone->free_pages += (1u << order);
            pmm.free_pages_accounting += (1u << order);

            uint32_t block_pages = 1u << order;
            for (uint32_t k = 1; k < block_pages; k++) {
                pmm.mem_map[idx + k].order = (uint16_t)~0u;
            }

            idx += block_pages;
        }
    }

    printf("[PMM] Free pages: NORMAL=%zu HIGHMEM=%zu TOTAL=%zu\n",
           pmm.zones[ZONE_NORMAL].free_pages, pmm.zones[ZONE_HIGHMEM].free_pages,
           pmm.free_pages_accounting);
}

static page_t *zone_alloc(zone_t *zone, size_t order) {
    if (order > MAX_ORDER) return NULL;

    size_t current = order;
    while (current <= MAX_ORDER && !zone->free_area[current].head) {
        current++;
    }
    if (current > MAX_ORDER) return NULL;

    page_t *block = zone->free_area[current].head;
    list_remove(&zone->free_area[current].head, block);

    while (current > order) {
        current--;
        uint32_t left_idx  = block->index;
        uint32_t right_idx = left_idx ^ (1u << current);
        page_t *right = &pmm.mem_map[right_idx];

        right->order = (uint16_t)current;
        list_push(&zone->free_area[current].head, right);
    }

    block->order = (uint16_t)~0u;
    zone->free_pages -= (1u << order);
    pmm.free_pages_accounting -= (1u << order);
    return block;
}

static void zone_free(zone_t *zone, page_t *pg, size_t order) {
    uint32_t idx = pg->index;
    
    while (order < MAX_ORDER) {
        uint32_t buddy_idx = buddy_index(idx, order);
        if (buddy_idx < zone->first_page || buddy_idx >= zone->first_page + zone->page_count) break;
        
        page_t *buddy = &pmm.mem_map[buddy_idx];
        if (buddy->order != order) break;

        list_remove(&zone->free_area[order].head, buddy);
        if (buddy_idx < idx) idx = buddy_idx;
        order++;
    }

    page_t *head = &pmm.mem_map[idx];
    head->order = (uint16_t)order;
    list_push(&zone->free_area[order].head, head);

    zone->free_pages += (1u << order);
    pmm.free_pages_accounting += (1u << order);
}

void *pmm_alloc_pages(size_t order) {
    zone_t *zone = &pmm.zones[ZONE_NORMAL];
    page_t *pg = zone_alloc(zone, order);
    if (!pg) return NULL;
    return (void*)(uintptr_t)pmm_page_index_to_phys(pg->index);
}

void pmm_free_pages(void *addr, size_t order) {
    uintptr_t phys = (uintptr_t)addr;
    page_t *pg = pmm_phys_to_page(phys);
    if (!pg) return;
    zone_t *zone = &pmm.zones[pg->zone_id];
    zone_free(zone, pg, order);
}

void *pmm_alloc_highmem_pages(size_t order) {
    zone_t *zone = &pmm.zones[ZONE_HIGHMEM];
    page_t *pg = zone_alloc(zone, order);
    if (!pg) return NULL;
    return (void*)(uintptr_t)pmm_page_index_to_phys(pg->index);
}

void pmm_free_highmem_pages(void *addr, size_t order) {
    uintptr_t phys = (uintptr_t)addr;
    page_t *pg = pmm_phys_to_page(phys);
    if (!pg) return;
    if (pg->zone_id != ZONE_HIGHMEM) return;
    zone_t *zone = &pmm.zones[ZONE_HIGHMEM];
    zone_free(zone, pg, order);
}

size_t pmm_get_free_memory(void) {
    return pmm.free_pages_accounting * PAGE_SIZE;
}

size_t pmm_get_total_memory(void) {
    return pmm.total_pages * PAGE_SIZE;
}

uintptr_t pmm_get_memory_end(void) {
    return pmm.memory_end;
}