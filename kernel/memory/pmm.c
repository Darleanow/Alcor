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

  // Calculate available memory more carefully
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

  printf("[PMM] Kernel ends at: 0x%p\n", &kernel_end);
  printf("[PMM] Memory start: 0x%p, end: 0x%p\n", (void *)memory_start,
         (void *)memory_end);
  printf("[PMM] Total usable RAM: %d MB\n",
         (int)(total_usable_memory / (1024 * 1024)));

  // Place bitmap safely after kernel
  bitmap = (uint8_t *)memory_start;
  size_t bitmap_size = (total_pages + 7) / 8;

  // Advance memory_start past bitmap
  memory_start =
      ((uintptr_t)bitmap + bitmap_size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

  printf("[PMM] Bitmap at 0x%p (%d bytes)\n", bitmap, (int)bitmap_size);
  printf("[PMM] Free memory starts at: 0x%p\n", (void *)memory_start);

  // Initialiser le bitmap (tout libre)
  for (size_t i = 0; i < bitmap_size; i++) {
    bitmap[i] = 0;
  }

  // Initialiser les listes libres
  for (int i = 0; i <= MAX_ORDER; i++) {
    free_lists[i] = NULL;
  }

  // Marquer les régions occupées (kernel + bitmap)
  for (uintptr_t addr = memory_start; addr < (uintptr_t)bitmap + bitmap_size;
       addr += PAGE_SIZE) {
    size_t idx = (addr - memory_start) / PAGE_SIZE;
    bitmap_set(idx);
    free_pages--;
  }

  // Ajouter toute la RAM libre au buddy allocator
  for (uintptr_t addr = (uintptr_t)bitmap + bitmap_size; addr < memory_end;) {
    // Trouver l'ordre maximum pour ce bloc
    size_t order = 0;
    while (order < MAX_ORDER && (addr % (PAGE_SIZE << (order + 1))) == 0 &&
           addr + (PAGE_SIZE << (order + 1)) <= memory_end) {
      order++;
    }

    free_block_t *block = (free_block_t *)addr;
    block->next = free_lists[order];
    free_lists[order] = block;

    addr += PAGE_SIZE << order;
  }

  printf("[PMM] Buddy allocator initialized (%d KB free)\n",
         (int)(free_pages * PAGE_SIZE / 1024));
}

void *pmm_alloc_pages(size_t order) {
  if (order > MAX_ORDER) {
    return NULL;
  }

  // Chercher un bloc libre de la bonne taille
  size_t current_order = order;
  while (current_order <= MAX_ORDER && free_lists[current_order] == NULL) {
    current_order++;
  }

  if (current_order > MAX_ORDER) {
    return NULL; // Pas de mémoire
  }

  // Retirer le bloc de la liste
  free_block_t *block = free_lists[current_order];
  free_lists[current_order] = block->next;

  // Diviser les blocs si nécessaire
  while (current_order > order) {
    current_order--;
    uintptr_t buddy = (uintptr_t)block + (PAGE_SIZE << current_order);
    free_block_t *buddy_block = (free_block_t *)buddy;
    buddy_block->next = free_lists[current_order];
    free_lists[current_order] = buddy_block;
  }

  // Marquer les pages comme utilisées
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

  // Marquer les pages comme libres
  size_t num_pages = 1 << order;
  for (size_t i = 0; i < num_pages; i++) {
    size_t idx = (block_addr - memory_start) / PAGE_SIZE + i;
    bitmap_clear(idx);
    free_pages++;
  }

  // Fusionner avec le buddy si possible
  while (order < MAX_ORDER) {
    uintptr_t buddy_addr = get_buddy_address(block_addr, order);

    // Vérifier si le buddy est libre
    size_t buddy_idx = get_buddy_index(buddy_addr, order);
    if (bitmap_test(buddy_idx)) {
      break; // Buddy occupé, on arrête
    }

    // Retirer le buddy de la free list
    free_block_t **prev = &free_lists[order];
    while (*prev && (uintptr_t)*prev != buddy_addr) {
      prev = &(*prev)->next;
    }

    if (!*prev) {
      break; // Buddy pas dans la liste
    }

    *prev = (*prev)->next;

    // Fusionner
    if (buddy_addr < block_addr) {
      block_addr = buddy_addr;
    }
    order++;
  }

  // Ajouter le bloc fusionné à la liste
  free_block_t *block = (free_block_t *)block_addr;
  block->next = free_lists[order];
  free_lists[order] = block;
}

size_t pmm_get_free_memory(void) { return free_pages * PAGE_SIZE; }

size_t pmm_get_total_memory(void) { return total_pages * PAGE_SIZE; }
