#pragma once

#include <stddef.h>

void kheap_init(void);

void *kmalloc(size_t size);
void kfree(void *ptr);
void *kcalloc(size_t nmemb, size_t size);
void *krealloc(void *ptr, size_t size);

size_t kheap_get_used(void);
size_t kheap_get_free(void);
