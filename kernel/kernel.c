#include "kernel/arch/x86/idt/idt.h"

#include <kernel/io/io.h>

void kmain(void) {
  clear_screen();
  printf("Kernel booted!\n\n");

  idt_init();

  printf("Testing division by zero...\n");

  volatile int divisor = 0;
  volatile int result = 42 / divisor;
  (void)result;

  printf("Execution continued after exception!\n");
  printf("System is stable.\n");

  while (1) {
    asm volatile("hlt");
  }
}
