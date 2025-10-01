#pragma once
#include <stdint.h>

#define ATA_PRIMARY_IO 0x1F0
#define ATA_PRIMARY_CONTROL 0x3F6
#define ATA_SECONDARY_IO 0x170
#define ATA_SECONDARY_CONTROL 0x376

#define ATA_REG_DATA 0
#define ATA_REG_ERROR 1
#define ATA_REG_FEATURES 1
#define ATA_REG_SECCOUNT 2
#define ATA_REG_LBA_LOW 3
#define ATA_REG_LBA_MID 4
#define ATA_REG_LBA_HIGH 5
#define ATA_REG_DRIVE 6
#define ATA_REG_STATUS 7
#define ATA_REG_COMMAND 7

#define ATA_CMD_READ_PIO 0x20
#define ATA_CMD_WRITE_PIO 0x30
#define ATA_CMD_IDENTIFY 0xEC

#define ATA_STATUS_BSY 0x80
#define ATA_STATUS_DRDY 0x40
#define ATA_STATUS_DRQ 0x08
#define ATA_STATUS_ERR 0x01

#define ATA_MASTER 0xE0
#define ATA_SLAVE 0xF0

#define SECTOR_SIZE 512

typedef struct {
  uint16_t base_io;
  uint16_t control;
  uint8_t drive;
  int exists;
} ata_device_t;

void ata_init(void);
int ata_read_sectors(uint8_t drive, uint32_t lba, uint8_t count, void *buffer);
int ata_write_sectors(uint8_t drive, uint32_t lba, uint8_t count, void *buffer);
ata_device_t *ata_get_device(uint8_t drive);
