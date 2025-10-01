#include "buffer_cache.h"
#include "drivers/ata/ata.h"
#include "kernel/string/string.h"
#include <kernel/io/io.h>

static cache_entry_t cache[CACHE_SIZE];
static uint32_t access_counter = 0;

void cache_init(void) {
  for (int i = 0; i < CACHE_SIZE; i++) {
    cache[i].valid = 0;
    cache[i].dirty = 0;
    cache[i].last_access = 0;
  }
  printf("[CACHE] Initialized with %d entries (%d KB)\n", CACHE_SIZE,
         (CACHE_SIZE * SECTOR_SIZE) / 1024);
}

static cache_entry_t *cache_find(uint8_t drive, uint32_t sector) {
  for (int i = 0; i < CACHE_SIZE; i++) {
    if (cache[i].valid && cache[i].drive == drive &&
        cache[i].sector == sector) {
      return &cache[i];
    }
  }
  return NULL;
}

static cache_entry_t *cache_get_lru(void) {
  cache_entry_t *lru = &cache[0];
  for (int i = 1; i < CACHE_SIZE; i++) {
    if (!cache[i].valid) {
      return &cache[i];
    }
    if (cache[i].last_access < lru->last_access) {
      lru = &cache[i];
    }
  }
  return lru;
}

static int cache_evict(cache_entry_t *entry) {
  if (entry->dirty) {
    if (ata_write_sectors(entry->drive, entry->sector, 1, entry->data) != 0) {
      return -1;
    }
    entry->dirty = 0;
  }
  entry->valid = 0;
  return 0;
}

int cache_read_sector(uint8_t drive, uint32_t sector, void *buffer) {
  cache_entry_t *entry = cache_find(drive, sector);

  if (entry) {
    entry->last_access = access_counter++;
    memcpy(buffer, entry->data, SECTOR_SIZE);
    return 0;
  }

  entry = cache_get_lru();

  if (entry->valid && cache_evict(entry) != 0) {
    return -1;
  }

  if (ata_read_sectors(drive, sector, 1, entry->data) != 0) {
    return -1;
  }

  entry->drive = drive;
  entry->sector = sector;
  entry->valid = 1;
  entry->dirty = 0;
  entry->last_access = access_counter++;

  memcpy(buffer, entry->data, SECTOR_SIZE);
  return 0;
}

int cache_write_sector(uint8_t drive, uint32_t sector, const void *buffer) {
  cache_entry_t *entry = cache_find(drive, sector);

  if (entry) {
    memcpy(entry->data, buffer, SECTOR_SIZE);
    entry->dirty = 1;
    entry->last_access = access_counter++;
    return 0;
  }

  entry = cache_get_lru();

  if (entry->valid && cache_evict(entry) != 0) {
    return -1;
  }

  entry->drive = drive;
  entry->sector = sector;
  entry->valid = 1;
  entry->dirty = 1;
  entry->last_access = access_counter++;
  memcpy(entry->data, buffer, SECTOR_SIZE);

  return 0;
}

int cache_flush(void) {
  int errors = 0;
  for (int i = 0; i < CACHE_SIZE; i++) {
    if (cache[i].valid && cache[i].dirty) {
      if (ata_write_sectors(cache[i].drive, cache[i].sector, 1,
                            cache[i].data) != 0) {
        errors++;
      } else {
        cache[i].dirty = 0;
      }
    }
  }
  return errors;
}

int cache_flush_sector(uint8_t drive, uint32_t sector) {
  cache_entry_t *entry = cache_find(drive, sector);
  if (!entry || !entry->dirty) {
    return 0;
  }

  if (ata_write_sectors(entry->drive, entry->sector, 1, entry->data) != 0) {
    return -1;
  }

  entry->dirty = 0;
  return 0;
}

void cache_invalidate(uint8_t drive, uint32_t sector) {
  cache_entry_t *entry = cache_find(drive, sector);
  if (entry) {
    entry->valid = 0;
    entry->dirty = 0;
  }
}

void cache_invalidate_all(void) {
  for (int i = 0; i < CACHE_SIZE; i++) {
    cache[i].valid = 0;
    cache[i].dirty = 0;
  }
}
