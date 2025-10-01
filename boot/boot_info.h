#pragma once
#include <stdint.h>

#define E820_MAX_ENTRIES 32

typedef struct {
  uint64_t base;
  uint64_t length;
  uint32_t type;
  uint32_t acpi_extended;
} __attribute__((packed)) e820_entry_t;

typedef struct {
  uint32_t entry_count;
  e820_entry_t entries[E820_MAX_ENTRIES];
} __attribute__((packed)) boot_info_t;
