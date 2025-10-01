#include "boot/boot_info.h"
#include "drivers/timer/pit.h"
#include "drivers/vga/vga_console.h"
#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/pic/pic.h"
#include "kernel/io/io.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"

void kmain(boot_info_t *boot_info) {
  vga_console_clear();
  vga_console_set_color(VGA_LIGHT_CYAN, VGA_BLACK);

  printf("=== OS Boot Sequence ===\n");
  printf("[1/6] Initializing IDT and PIC...\n");
  idt_init();

  printf("[2/6] Unmasking IRQs...\n");
  pic_clear_mask(0);
  pic_clear_mask(1);

  printf("[3/6] Initializing PIT...\n");
  pit_init(100);

  printf("[4/6] Initializing PMM...\n");
  pmm_init(boot_info);

  printf("[5/6] Initializing Heap...\n");
  heap_init();

  printf("[6/6] Enabling interrupts...\n");
  asm volatile("sti");
  printf("\n");

  vga_console_set_color(VGA_GREEN, VGA_BLACK);
  printf("\n=== System Ready ===\n");
  vga_console_set_color(VGA_WHITE, VGA_BLACK);

  while (1) {
    asm volatile("hlt");
  }
}
