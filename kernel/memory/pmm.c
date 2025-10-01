#include "pmm.h"
#include <kernel/io/io.h>

typedef struct free_block {
  struct free_block *next;
} free_block_t;

static free_block_t *free_lists[MAX_ORDER + 1];
static uint8_t *bitmap;
static uintptr_t memory_start;
static uintptr_t memory_end;
static size_t total_pages;
static size_t free_pages;

#define E820_RAM 1
#define E820_RESERVED 2
#define E820_ACPI 3
#define E820_NVS 4
#define E820_UNUSABLE 5

extern char kernel_end;

static inline size_t get_buddy_index(uintptr_t addr, size_t order) {
  return (addr - memory_start) / (PAGE_SIZE << order);
}

static inline uintptr_t get_buddy_address(uintptr_t addr, size_t order) {
  return addr ^ (PAGE_SIZE << order);
}

static void bitmap_set(size_t page_index) {
  bitmap[page_index / 8] |= (1 << (page_index % 8));
}

static void bitmap_clear(size_t page_index) {
  bitmap[page_index / 8] &= ~(1 << (page_index % 8));
}

static int bitmap_test(size_t page_index) {
  return (bitmap[page_index / 8] & (1 << (page_index % 8))) != 0;
}

void pmm_init(boot_info_t *boot_info) {
  printf("\n[PMM] Initializing Physical Memory Manager...\n");

  uintptr_t highest_addr = 0;
  size_t total_usable_memory = 0;

  for (uint32_t i = 0; i < boot_info->entry_count; i++) {
    e820_entry_t *e = &boot_info->entries[i];
    if (e->type == E820_RAM) {
      uintptr_t end = e->base + e->length;
      if (end > highest_addr) {
        highest_addr = end;
      }
      total_usable_memory += e->length;
    }
  }

  memory_start = ((uintptr_t)&kernel_end + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
  memory_end = highest_addr & ~(PAGE_SIZE - 1);

  total_pages = (memory_end - memory_start) / PAGE_SIZE;
  free_pages = total_pages;

  printf("[PMM] Kernel ends at: 0x%p\n", &kernel_end);
  printf("[PMM] Memory start: 0x%p, end: 0x%p\n", (void *)memory_start,
         (void *)memory_end);
  printf("[PMM] Total usable RAM: %d MB\n",
         (int)(total_usable_memory / (1024 * 1024)));
  printf("[PMM] Total pages: %d (%d MB)\n", (int)total_pages,
         (int)(total_pages * PAGE_SIZE / (1024 * 1024)));

  bitmap = (uint8_t *)memory_start;
  size_t bitmap_size = (total_pages + 7) / 8;

  memory_start =
      ((uintptr_t)bitmap + bitmap_size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

  printf("[PMM] Bitmap at 0x%p (%d bytes)\n", bitmap, (int)bitmap_size);
  printf("[PMM] Free memory starts at: 0x%p\n", (void *)memory_start);

  for (size_t i = 0; i < bitmap_size; i++) {
    bitmap[i] = 0;
  }

  for (int i = 0; i <= MAX_ORDER; i++) {
    free_lists[i] = NULL;
  }

  size_t bitmap_pages = (bitmap_size + PAGE_SIZE - 1) / PAGE_SIZE;
  for (size_t i = 0; i < bitmap_pages; i++) {
    bitmap_set(i);
    free_pages--;
  }

  for (uint32_t i = 0; i < boot_info->entry_count; i++) {
    e820_entry_t *e = &boot_info->entries[i];
    if (e->type != E820_RAM) {
      continue;
    }

    uintptr_t region_start = (e->base < memory_start) ? memory_start : e->base;
    region_start = (region_start + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    uintptr_t region_end = e->base + e->length;
    if (region_end > memory_end) {
      region_end = memory_end;
    }
    region_end = region_end & ~(PAGE_SIZE - 1);

    if (region_start >= region_end) {
      continue;
    }

    for (uintptr_t addr = region_start; addr < region_end;) {
      size_t order = 0;
      while (order < MAX_ORDER && (addr % (PAGE_SIZE << (order + 1))) == 0 &&
             addr + (PAGE_SIZE << (order + 1)) <= region_end) {
        order++;
      }

      free_block_t *block = (free_block_t *)addr;
      block->next = free_lists[order];
      free_lists[order] = block;

      addr += PAGE_SIZE << order;
    }
  }

  printf("[PMM] Buddy allocator initialized (%d KB free)\n",
         (int)(free_pages * PAGE_SIZE / 1024));
}

void *pmm_alloc_pages(size_t order) {
  if (order > MAX_ORDER) {
    return NULL;
  }

  size_t current_order = order;
  while (current_order <= MAX_ORDER && free_lists[current_order] == NULL) {
    current_order++;
  }

  if (current_order > MAX_ORDER) {
    return NULL;
  }

  free_block_t *block = free_lists[current_order];
  free_lists[current_order] = block->next;

  while (current_order > order) {
    current_order--;
    uintptr_t buddy = (uintptr_t)block + (PAGE_SIZE << current_order);
    free_block_t *buddy_block = (free_block_t *)buddy;
    buddy_block->next = free_lists[current_order];
    free_lists[current_order] = buddy_block;
  }

  size_t num_pages = 1 << order;
  for (size_t i = 0; i < num_pages; i++) {
    size_t idx = ((uintptr_t)block - memory_start) / PAGE_SIZE + i;
    bitmap_set(idx);
    free_pages--;
  }

  return block;
}

void pmm_free_pages(void *addr, size_t order) {
  if (!addr || order > MAX_ORDER) {
    return;
  }

  uintptr_t block_addr = (uintptr_t)addr;

  size_t num_pages = 1 << order;
  for (size_t i = 0; i < num_pages; i++) {
    size_t idx = (block_addr - memory_start) / PAGE_SIZE + i;
    bitmap_clear(idx);
    free_pages++;
  }

  while (order < MAX_ORDER) {
    uintptr_t buddy_addr = get_buddy_address(block_addr, order);

    if (buddy_addr < memory_start || buddy_addr >= memory_end) {
      break;
    }

    size_t buddy_idx = get_buddy_index(buddy_addr, order);
    if (bitmap_test(buddy_idx)) {
      break;
    }

    free_block_t **prev = &free_lists[order];
    while (*prev && (uintptr_t)*prev != buddy_addr) {
      prev = &(*prev)->next;
    }

    if (!*prev) {
      break;
    }

    *prev = (*prev)->next;

    if (buddy_addr < block_addr) {
      block_addr = buddy_addr;
    }
    order++;
  }

  free_block_t *block = (free_block_t *)block_addr;
  block->next = free_lists[order];
  free_lists[order] = block;
}

size_t pmm_get_free_memory(void) { return free_pages * PAGE_SIZE; }

size_t pmm_get_total_memory(void) { return total_pages * PAGE_SIZE; }
