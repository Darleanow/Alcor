#pragma once

#include "memory.h"
#include <stdint.h>

void bootstrap_init(uintptr_t start, uintptr_t end);
void *bootstrap_alloc_page(void);
void bootstrap_get_stats(uintptr_t *used, uintptr_t *total);