#pragma once
#include "boot/boot_info.h"
#include <stddef.h>
#include <stdint.h>

#define PAGE_SIZE 4096
#define MAX_ORDER 11

void pmm_init(boot_info_t *boot_info);
void *pmm_alloc_pages(size_t order);
void pmm_free_pages(void *addr, size_t order);
size_t pmm_get_free_memory(void);
size_t pmm_get_total_memory(void);
