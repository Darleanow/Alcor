#pragma once

#include "memory.h"
#include <stddef.h>
#include <stdint.h>

/* ---------- Zones ---------- */
typedef enum {
    ZONE_NORMAL = 0,   /* Permanently mapped lowmem (<= LOWMEM_END) */
    ZONE_HIGHMEM = 1,  /* > LOWMEM_END, requires kmap/kunmap */
    ZONE_MAX
} zone_type_t;

/* ---------- Page descriptor (Linux-like minimal) ---------- */
typedef struct page {
    uint32_t flags;         /* free/allocated, zone id, etc. */
    uint16_t order;         /* buddy order if free, ~0u otherwise */
    uint16_t zone_id;       /* ZONE_NORMAL or ZONE_HIGHMEM */
    struct page *next;      /* intrusive list pointers for free_area lists */
    struct page *prev;
    uint32_t index;         /* page index from pmm.memory_start */
} page_t;

#define PAGE_FLAG_FREE   (1u << 0)

/* One free list per order per zone */
typedef struct free_area {
    page_t *head;
} free_area_t;

typedef struct zone {
    const char *name;
    uintptr_t start;     /* physical range (clamped to detected RAM) */
    uintptr_t end;
    uint32_t first_page; /* index of the first page in mem_map belonging to this zone */
    uint32_t page_count; /* number of pages in this zone */
    free_area_t free_area[MAX_ORDER + 1];
    size_t free_pages;   /* accounting */
} zone_t;

/* ---------- PMM public API ---------- */
void pmm_init(boot_info_t *boot_info);
void pmm_finalize_init(void);

/* Default kernel allocations come from ZONE_NORMAL. */
void *pmm_alloc_pages(size_t order);
void pmm_free_pages(void *addr, size_t order);

/* Explicit highmem allocation when the caller plans to kmap(). */
void *pmm_alloc_highmem_pages(size_t order);
void pmm_free_highmem_pages(void *addr, size_t order);

/* Introspection */
size_t pmm_get_free_memory(void);
size_t pmm_get_total_memory(void);
uintptr_t pmm_get_memory_end(void);

/* Helpers exposed for VMM / debugging */
uintptr_t pmm_page_index_to_phys(uint32_t idx);
page_t *pmm_phys_to_page(uintptr_t phys);
int pmm_phys_is_lowmem(uintptr_t phys);
zone_t *pmm_get_zone(zone_type_t z);
page_t *pmm_get_mem_map(void);
uint32_t pmm_get_total_pages(void);
