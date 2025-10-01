#include "drivers/timer/pit.h"
#include "drivers/vga/vga_console.h"
#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/pic/pic.h"
#include "kernel/io/io.h"

void kmain(void) {
  vga_console_clear();
  vga_console_set_color(VGA_LIGHT_CYAN, VGA_BLACK);

  printf("=== OS Boot Sequence ===\n\n");

  printf("[1/4] Initializing IDT and PIC...\n");
  idt_init();
  printf("      Done\n\n");

  printf("[2/4] Unmasking IRQs...\n");
  pic_clear_mask(0); // Timer
  pic_clear_mask(1); // Keyboard
  printf("      IRQ 0 and 1 unmasked\n\n");

  printf("[3/4] Initializing PIT...\n");
  pit_init(100);
  printf("      Done\n\n");

  printf("[4/4] Enabling interrupts (sti)...\n");
  asm volatile("sti");
  printf("      System live!\n\n");

  vga_console_set_color(VGA_YELLOW, VGA_BLACK);
  printf("========================\n");
  printf("System Ready. Timer: ");
  vga_console_set_color(VGA_WHITE, VGA_BLACK);

  // Boucle principale
  while (1) {
    asm volatile("hlt");
  }
}
