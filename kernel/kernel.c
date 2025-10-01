#include "boot/boot_info.h"
#include "drivers/ata/ata.h"
#include "drivers/timer/pit.h"
#include "drivers/vga/vga_console.h"
#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/pic/pic.h"
#include "kernel/memory/buffer_cache.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"
#include <kernel/io/io.h>

void kmain(boot_info_t *boot_info) {
  vga_console_clear();
  vga_console_set_color(VGA_LIGHT_CYAN, VGA_BLACK);

  printf("=== OS Boot Sequence ===\n");
  printf("[1/7] Initializing IDT and PIC...\n");
  idt_init();

  printf("[2/7] Unmasking IRQs...\n");
  pic_clear_mask(0);
  pic_clear_mask(1);

  printf("[3/7] Initializing PIT...\n");
  pit_init(100);

  printf("[4/7] Initializing PMM...\n");
  pmm_init(boot_info);

  printf("[5/7] Initializing Heap...\n");
  heap_init();

  printf("[6/7] Initializing ATA...\n");
  ata_init();

  printf("[7/8] Initializing Buffer Cache...\n");
  cache_init();

  // Test du cache
  uint8_t test_data[512];
  for (int i = 0; i < 512; i++) {
    test_data[i] = i % 256;
  }

  printf("Writing via cache...\n");
  cache_write_sector(1, 0, test_data);
  cache_flush(); // Force l'écriture

  printf("Reading via cache...\n");
  uint8_t read_buffer[512];
  cache_read_sector(1, 0, read_buffer);

  printf("First bytes: 0x%p 0x%p 0x%p 0x%p\n", (void *)(uint32_t)read_buffer[0],
         (void *)(uint32_t)read_buffer[1], (void *)(uint32_t)read_buffer[2],
         (void *)(uint32_t)read_buffer[3]);

  printf("[7/7] Enabling interrupts...\n");
  asm volatile("sti");
  printf("\n");

  vga_console_set_color(VGA_GREEN, VGA_BLACK);
  printf("\n=== System Ready ===\n");
  vga_console_set_color(VGA_WHITE, VGA_BLACK);

  while (1) {
    asm volatile("hlt");
  }
}
