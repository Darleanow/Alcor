#pragma once
#include <stdint.h>

#define CACHE_SIZE 32
#define SECTOR_SIZE 512

typedef struct {
  uint8_t drive;
  uint32_t sector;
  uint8_t data[SECTOR_SIZE];
  uint8_t valid;
  uint8_t dirty;
  uint32_t last_access;
} cache_entry_t;

void cache_init(void);
int cache_read_sector(uint8_t drive, uint32_t sector, void *buffer);
int cache_write_sector(uint8_t drive, uint32_t sector, const void *buffer);
int cache_flush(void);
int cache_flush_sector(uint8_t drive, uint32_t sector);
void cache_invalidate(uint8_t drive, uint32_t sector);
void cache_invalidate_all(void);
