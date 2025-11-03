#include "ata.h"
#include "kernel/arch/x86/portio.h"
#include <kernel/io/io.h>

#define NULL 0

static ata_device_t devices[4];

static void ata_wait_400ns(uint16_t control) {
  for (int i = 0; i < 4; i++) {
    inb(control);
  }
}

static void ata_wait_bsy(uint16_t base) {
  while (inb(base + ATA_REG_STATUS) & ATA_STATUS_BSY)
    ;
}

static void ata_wait_drq(uint16_t base) {
  while (!(inb(base + ATA_REG_STATUS) & ATA_STATUS_DRQ))
    ;
}

static int ata_identify(ata_device_t *dev) {
  outb(dev->base_io + ATA_REG_DRIVE, dev->drive);
  ata_wait_400ns(dev->control);

  outb(dev->base_io + ATA_REG_SECCOUNT, 0);
  outb(dev->base_io + ATA_REG_LBA_LOW, 0);
  outb(dev->base_io + ATA_REG_LBA_MID, 0);
  outb(dev->base_io + ATA_REG_LBA_HIGH, 0);
  outb(dev->base_io + ATA_REG_COMMAND, ATA_CMD_IDENTIFY);

  uint8_t status = inb(dev->base_io + ATA_REG_STATUS);
  if (status == 0) {
    return 0;
  }

  ata_wait_bsy(dev->base_io);

  uint8_t lba_mid = inb(dev->base_io + ATA_REG_LBA_MID);
  uint8_t lba_high = inb(dev->base_io + ATA_REG_LBA_HIGH);

  if (lba_mid != 0 || lba_high != 0) {
    return 0;
  }

  status = inb(dev->base_io + ATA_REG_STATUS);
  if (status & ATA_STATUS_ERR) {
    return 0;
  }

  ata_wait_drq(dev->base_io);

  uint16_t identify_data[256];
  for (int i = 0; i < 256; i++) {
    identify_data[i] = inw(dev->base_io + ATA_REG_DATA);
  }

  (void)identify_data; // Suppress unused variable warning

  return 1;
}

void ata_init(void) {
  printf("\n[ATA] Initializing ATA driver...\n");

  devices[0].base_io = ATA_PRIMARY_IO;
  devices[0].control = ATA_PRIMARY_CONTROL;
  devices[0].drive = ATA_MASTER;

  devices[1].base_io = ATA_PRIMARY_IO;
  devices[1].control = ATA_PRIMARY_CONTROL;
  devices[1].drive = ATA_SLAVE;

  devices[2].base_io = ATA_SECONDARY_IO;
  devices[2].control = ATA_SECONDARY_CONTROL;
  devices[2].drive = ATA_MASTER;

  devices[3].base_io = ATA_SECONDARY_IO;
  devices[3].control = ATA_SECONDARY_CONTROL;
  devices[3].drive = ATA_SLAVE;

  for (int i = 0; i < 4; i++) {
    devices[i].exists = ata_identify(&devices[i]);
    if (devices[i].exists) {
      printf("[ATA] Found device %d: %s %s\n", i,
             (i < 2) ? "Primary" : "Secondary",
             (i % 2 == 0) ? "Master" : "Slave");
    }
  }
}

int ata_read_sectors(uint8_t drive, uint32_t lba, uint8_t count, void *buffer) {
  if (drive >= 4) {
    printf("[ATA] Invalid drive number: %u\n", drive);
    return -1;
  }

  ata_device_t *dev = &devices[drive];
  
  // CHECK IF DEVICE EXISTS
  if (!dev->exists) {
    printf("[ATA] Drive %u does not exist\n", drive);
    return -1;
  }

  uint16_t *buf = (uint16_t *)buffer;

  outb(dev->base_io + ATA_REG_DRIVE,
       (dev->drive & 0xF0) | ((lba >> 24) & 0x0F));
  ata_wait_400ns(dev->control);

  outb(dev->base_io + ATA_REG_SECCOUNT, count);
  outb(dev->base_io + ATA_REG_LBA_LOW, (uint8_t)lba);
  outb(dev->base_io + ATA_REG_LBA_MID, (uint8_t)(lba >> 8));
  outb(dev->base_io + ATA_REG_LBA_HIGH, (uint8_t)(lba >> 16));
  outb(dev->base_io + ATA_REG_COMMAND, ATA_CMD_READ_PIO);

  for (int s = 0; s < count; s++) {
    ata_wait_bsy(dev->base_io);
    
    // Check for errors
    uint8_t status = inb(dev->base_io + ATA_REG_STATUS);
    if (status & ATA_STATUS_ERR) {
      printf("[ATA] Read error on drive %u\n", drive);
      return -1;
    }
    
    ata_wait_drq(dev->base_io);

    for (int i = 0; i < 256; i++) {
      buf[s * 256 + i] = inw(dev->base_io + ATA_REG_DATA);
    }
  }

  return 0;
}

int ata_write_sectors(uint8_t drive, uint32_t lba, uint8_t count,
                      void *buffer) {
  if (drive >= 4) {
    printf("[ATA] Invalid drive number: %u\n", drive);
    return -1;
  }

  ata_device_t *dev = &devices[drive];
  
  // CHECK IF DEVICE EXISTS
  if (!dev->exists) {
    printf("[ATA] Drive %u does not exist\n", drive);
    return -1;
  }

  uint16_t *buf = (uint16_t *)buffer;

  outb(dev->base_io + ATA_REG_DRIVE,
       (dev->drive & 0xF0) | ((lba >> 24) & 0x0F));
  ata_wait_400ns(dev->control);

  outb(dev->base_io + ATA_REG_SECCOUNT, count);
  outb(dev->base_io + ATA_REG_LBA_LOW, (uint8_t)lba);
  outb(dev->base_io + ATA_REG_LBA_MID, (uint8_t)(lba >> 8));
  outb(dev->base_io + ATA_REG_LBA_HIGH, (uint8_t)(lba >> 16));
  outb(dev->base_io + ATA_REG_COMMAND, ATA_CMD_WRITE_PIO);

  for (int s = 0; s < count; s++) {
    ata_wait_bsy(dev->base_io);
    
    // Check for errors
    uint8_t status = inb(dev->base_io + ATA_REG_STATUS);
    if (status & ATA_STATUS_ERR) {
      printf("[ATA] Write error on drive %u\n", drive);
      return -1;
    }
    
    ata_wait_drq(dev->base_io);

    for (int i = 0; i < 256; i++) {
      outw(dev->base_io + ATA_REG_DATA, buf[s * 256 + i]);
    }
  }

  outb(dev->base_io + ATA_REG_COMMAND, 0xE7);
  ata_wait_bsy(dev->base_io);
  return 0;
}

ata_device_t *ata_get_device(uint8_t drive) {
  if (drive >= 4 || !devices[drive].exists) {
    return NULL;
  }
  return &devices[drive];
}