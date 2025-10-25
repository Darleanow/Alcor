#include "bootstrap_alloc.h"
#include <stdint.h>
#include <stddef.h>

extern int printf(const char *format, ...);

static struct {
    uintptr_t start;
    uintptr_t end;
    uintptr_t current;
    size_t pages_allocated;
} bootstrap;

void bootstrap_init(uintptr_t start, uintptr_t end) {
    bootstrap.start = ALIGN_UP(start);
    bootstrap.end = ALIGN_DOWN(end);
    bootstrap.current = bootstrap.start;
    bootstrap.pages_allocated = 0;
    
    printf("[BOOTSTRAP] Allocator ready: 0x%x - 0x%x (%u KB)\n",
           bootstrap.start, bootstrap.end,
           (uint32_t)((bootstrap.end - bootstrap.start) / 1024));
}

void *bootstrap_alloc_page(void) {
    if (bootstrap.current + PAGE_SIZE > bootstrap.end) {
        printf("[BOOTSTRAP] ERROR: Out of memory!\n");
        return NULL;
    }
    
    uintptr_t page = bootstrap.current;
    bootstrap.current += PAGE_SIZE;
    bootstrap.pages_allocated++;
    
    return (void *)page;
}

void bootstrap_get_stats(uintptr_t *used, uintptr_t *total) {
    if (used) *used = bootstrap.current - bootstrap.start;
    if (total) *total = bootstrap.end - bootstrap.start;
}