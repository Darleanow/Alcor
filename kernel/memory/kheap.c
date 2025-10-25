#include "kheap.h"
#include "memory.h"
#include "pmm.h"
#include "vmm.h"
#include <stdint.h>

extern int printf(const char *format, ...);

typedef struct block_header {
    size_t size;
    int is_free;
    struct block_header *next;
    struct block_header *prev;
} block_header_t;

static block_header_t *heap_head = NULL;
static uintptr_t heap_start = KERNEL_HEAP_START;
static uintptr_t heap_end = KERNEL_HEAP_START;
static size_t used_memory = 0;

#define MIN_BLOCK_SIZE 16
#define HEADER_SIZE sizeof(block_header_t)

static int expand_heap(size_t size) {
    size = ALIGN_UP(size);
    
    if (heap_end + size > KERNEL_HEAP_END) {
        return -1;
    }
    
    address_space_t *kas = vmm_get_kernel_address_space();
    
    for (uintptr_t addr = heap_end; addr < heap_end + size; addr += PAGE_SIZE) {
        void *phys = pmm_alloc_pages(0);
        if (!phys) return -1;
        
        if (vmm_map_page(kas, addr, (uintptr_t)phys, PAGE_PRESENT | PAGE_WRITE) != 0) {
            pmm_free_pages(phys, 0);
            return -1;
        }
    }
    
    heap_end += size;
    return 0;
}

void kheap_init(void) {
    printf("\n[HEAP] Initializing kernel heap...\n");
    
    size_t initial_size = 1024 * 1024;
    
    if (expand_heap(initial_size) != 0) {
        printf("[HEAP] Failed to initialize!\n");
        return;
    }
    
    heap_head = (block_header_t *)heap_start;
    heap_head->size = initial_size - HEADER_SIZE;
    heap_head->is_free = 1;
    heap_head->next = NULL;
    heap_head->prev = NULL;
    
    printf("[HEAP] Initialized: 0x%x - 0x%x (%u KB)\n",
           heap_start, heap_end, initial_size / 1024);
}

void *kmalloc(size_t size) {
    if (size == 0) return NULL;
    
    size = (size + 7) & ~7;
    
    block_header_t *current = heap_head;
    
    while (current) {
        if (current->is_free && current->size >= size) {
            if (current->size >= size + HEADER_SIZE + MIN_BLOCK_SIZE) {
                block_header_t *new_block = (block_header_t *)((char *)current + HEADER_SIZE + size);
                new_block->size = current->size - size - HEADER_SIZE;
                new_block->is_free = 1;
                new_block->next = current->next;
                new_block->prev = current;
                
                if (current->next) {
                    current->next->prev = new_block;
                }
                
                current->size = size;
                current->next = new_block;
            }
            
            current->is_free = 0;
            used_memory += current->size + HEADER_SIZE;
            
            return (void *)((char *)current + HEADER_SIZE);
        }
        current = current->next;
    }
    
    size_t expand_size = size + HEADER_SIZE;
    if (expand_size < 65536) expand_size = 65536;
    
    if (expand_heap(expand_size) != 0) {
        return NULL;
    }
    
    block_header_t *last = heap_head;
    while (last->next) last = last->next;
    
    if (last->is_free) {
        last->size += expand_size;
        return kmalloc(size);
    }
    
    block_header_t *new_block = (block_header_t *)(heap_end - expand_size);
    new_block->size = expand_size - HEADER_SIZE;
    new_block->is_free = 1;
    new_block->next = NULL;
    new_block->prev = last;
    last->next = new_block;
    
    return kmalloc(size);
}

void kfree(void *ptr) {
    if (!ptr) return;
    
    block_header_t *header = (block_header_t *)((char *)ptr - HEADER_SIZE);
    header->is_free = 1;
    
    used_memory -= header->size + HEADER_SIZE;
    
    if (header->next && header->next->is_free) {
        header->size += HEADER_SIZE + header->next->size;
        header->next = header->next->next;
        if (header->next) {
            header->next->prev = header;
        }
    }
    
    if (header->prev && header->prev->is_free) {
        header->prev->size += HEADER_SIZE + header->size;
        header->prev->next = header->next;
        if (header->next) {
            header->next->prev = header->prev;
        }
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
    if (!ptr) return kmalloc(size);
    if (size == 0) {
        kfree(ptr);
        return NULL;
    }
    
    block_header_t *header = (block_header_t *)((char *)ptr - HEADER_SIZE);
    
    if (header->size >= size) {
        return ptr;
    }
    
    void *new_ptr = kmalloc(size);
    if (!new_ptr) return NULL;
    
    char *src = ptr;
    char *dst = new_ptr;
    for (size_t i = 0; i < header->size; i++) {
        dst[i] = src[i];
    }
    
    kfree(ptr);
    return new_ptr;
}

size_t kheap_get_used(void) {
    return used_memory;
}

size_t kheap_get_free(void) {
    return (heap_end - heap_start) - used_memory;
}