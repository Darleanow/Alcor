#include "kheap.h"
#include "pmm.h"
#include <kernel/io/io.h>

typedef struct block_header {
  size_t size;
  int is_free;
  struct block_header *next;
} block_header_t;

static block_header_t *heap_start = NULL;

void kheap_init(void) {
  // Allouer 1MB initial pour le heap
  void *heap_mem = pmm_alloc_pages(4); // 2^8 * 4KB = 1MB
  if (!heap_mem) {
    printf("[HEAP] Failed to allocate initial heap!\n");
    return;
  }

  heap_start = (block_header_t *)heap_mem;
  heap_start->size = (1 << 8) * PAGE_SIZE - sizeof(block_header_t);
  heap_start->is_free = 1;
  heap_start->next = NULL;

  printf("[HEAP] Initialized with 1MB at 0x%p\n", heap_mem);
}

void *kmalloc(size_t size) {
  if (size == 0) {
    return NULL;
  }

  // Aligner sur 8 bytes
  size = (size + 7) & ~7;

  block_header_t *current = heap_start;
  while (current) {
    if (current->is_free && current->size >= size) {
      // Diviser le bloc si trop grand
      if (current->size >= size + sizeof(block_header_t) + 8) {
        block_header_t *new_block =
            (block_header_t *)((char *)current + sizeof(block_header_t) + size);
        new_block->size = current->size - size - sizeof(block_header_t);
        new_block->is_free = 1;
        new_block->next = current->next;

        current->size = size;
        current->next = new_block;
      }

      current->is_free = 0;
      return (void *)((char *)current + sizeof(block_header_t));
    }
    current = current->next;
  }

  return NULL; // Pas de mémoire
}

void kfree(void *ptr) {
  if (!ptr) {
    return;
  }

  block_header_t *header =
      (block_header_t *)((char *)ptr - sizeof(block_header_t));
  header->is_free = 1;

  // Fusionner avec le bloc suivant si libre
  if (header->next && header->next->is_free) {
    header->size += sizeof(block_header_t) + header->next->size;
    header->next = header->next->next;
  }
}

void *kcalloc(size_t nmemb, size_t size) {
  size_t total = nmemb * size;
  void *ptr = kmalloc(total);
  if (ptr) {
    char *p = ptr;
    for (size_t i = 0; i < total; i++) {
      p[i] = 0;
    }
  }
  return ptr;
}

void *krealloc(void *ptr, size_t size) {
  if (!ptr) {
    return kmalloc(size);
  }

  block_header_t *header =
      (block_header_t *)((char *)ptr - sizeof(block_header_t));

  if (header->size >= size) {
    return ptr; // Déjà assez grand
  }

  void *new_ptr = kmalloc(size);
  if (new_ptr) {
    char *src = ptr;
    char *dst = new_ptr;
    for (size_t i = 0; i < header->size; i++) {
      dst[i] = src[i];
    }
    kfree(ptr);
  }

  return new_ptr;
}
