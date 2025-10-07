#include "boot/boot_info.h"
#include "drivers/ata/ata.h"
#include "drivers/timer/pit.h"
#include "drivers/vga/vga_console.h"
#include "kernel/arch/x86/gdt/gdt.h"
#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/pic/pic.h"
#include "kernel/arch/x86/tss/tss.h"
#include "kernel/memory/buffer_cache.h"
#include "kernel/memory/kheap.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/vmm.h"
#include "kernel/memory/memory_layout.h"
#include <kernel/io/io.h>

void kmain(boot_info_t *boot_info) {
  vga_console_clear();
  vga_console_set_color(VGA_LIGHT_CYAN, VGA_BLACK);

  printf("=== OS Boot Sequence ===\n");
  printf("[1/11] Initializing GDT...\n");
  gdt_init();

  printf("[2/11] Initializing IDT and PIC...\n");
  idt_init();

  printf("[3/11] Unmasking IRQs...\n");
  pic_clear_mask(0);
  pic_clear_mask(1);

  printf("[4/11] Initializing PIT...\n");
  pit_init(100);

  printf("[5/11] Initializing PMM...\n");
  pmm_init(boot_info);

  printf("[6/11] Initializing Heap...\n");
  kheap_init();

  printf("[7/11] Initializing VMM...\n");
  vmm_init();

  printf("[8/11] Initializing TSS...\n");
  tss_init();

  printf("[9/11] Initializing ATA...\n");
  ata_init();

  printf("[10/11] Initializing Buffer Cache...\n");
  cache_init();

  printf("[11/11] Enabling interrupts...\n");
  asm volatile("sti");
  printf("\n");

  vga_console_set_color(VGA_GREEN, VGA_BLACK);
  
  printf("\n=== System Ready ===\n");
  printf("Memory: %d KB free / %d KB total\n",
         (int)(pmm_get_free_memory() / 1024),
         (int)(pmm_get_total_memory() / 1024));
  printf("TSS loaded - Ready for ring 3!\n");

  vga_console_set_color(VGA_WHITE, VGA_BLACK);

  while (1) {
    asm volatile("hlt");
  }
}