#include "drivers/ata/ata.h"
#include "drivers/timer/pit.h"
#include "drivers/vga/vga_console.h"
#include "kernel/arch/x86/gdt/gdt.h"
#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/pic/pic.h"
#include "kernel/arch/x86/tss/tss.h"
#include "kernel/memory/kheap.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/vmm.h"
#include "kernel/memory/memory.h"
#include <kernel/io/io.h>

void kmain(boot_info_t *boot_info) {
  vga_console_clear();
  vga_console_set_color(VGA_LIGHT_CYAN, VGA_BLACK);

  printf("=== OS Boot Sequence ===\n");
  printf("[1/13] Initializing GDT...\n");
  gdt_init();

  printf("[2/13] Initializing IDT and PIC...\n");
  idt_init();

  printf("[3/13] Unmasking IRQs...\n");
  pic_clear_mask(0);
  pic_clear_mask(1);

  printf("[4/13] Initializing PIT...\n");
  pit_init(100);

  printf("[5/13] Initializing PMM (Phase 1)...\n");
  pmm_init(boot_info);

  printf("[6/13] Initializing VMM...\n");
  vmm_init();

  printf("[7/13] Extending direct mapping...\n");
  vmm_extend_direct_mapping(pmm_get_memory_end());

  printf("[8/13] Initializing kmap pool...\n");
  kmap_init();

  printf("[9/13] Finalizing PMM (Phase 2)...\n");
  pmm_finalize_init();

  printf("[10/13] Switching to buddy allocator...\n");
  vmm_switch_to_pmm();

  printf("[11/13] Initializing Heap...\n");
  kheap_init();

  // printf("[12/13] Initializing TSS...\n");
  // tss_init();

  // printf("[13/13] Initializing ATA...\n");
  // ata_init();

  printf("[14/13] Enabling interrupts...\n");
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