#include "idt.h"

#include <kernel/io/io.h>
#include <stdint.h>

typedef struct {
  uint16_t offset_low;
  uint16_t selector;
  uint8_t zero;
  uint8_t type_attr;
  uint16_t offset_high;
} __attribute__((packed)) idt_entry_t;

typedef struct {
  uint16_t limit;
  uint32_t base;
} __attribute__((packed)) idt_ptr_t;

idt_entry_t idt[256];
idt_ptr_t idt_ptr;

extern void isr0();

void set_idt_entry(int n, uint32_t handler) {
  idt[n].offset_low = handler & 0xFFFF;
  idt[n].selector = 0x08;
  idt[n].zero = 0;
  idt[n].type_attr = 0x8E;
  idt[n].offset_high = (handler >> 16) & 0xFFFF;
}

void idt_init() {
  // Initialise toute la table à zéro
  for (int i = 0; i < 256; i++) {
    idt[i].offset_low = 0;
    idt[i].selector = 0;
    idt[i].zero = 0;
    idt[i].type_attr = 0;
    idt[i].offset_high = 0;
  }

  set_idt_entry(0, (uintptr_t)isr0);

  idt_ptr.limit = sizeof(idt) - 1;
  idt_ptr.base = (uintptr_t)&idt;

  asm volatile("lidt %0" : : "m"(idt_ptr));

  printf("IDT initialized (256 entries)\n");
}

void isr0_handler(interrupt_frame_t *frame) {
  printf("\n=== EXCEPTION: Division by Zero ===\n");
  printf("EIP: 0x%p\n", (void *)frame->eip);
  printf("EAX: 0x%p  EBX: 0x%p\n", (void *)frame->eax, (void *)frame->ebx);
  printf("ECX: 0x%p  EDX: 0x%p\n", (void *)frame->ecx, (void *)frame->edx);
  printf("ESP: 0x%p  EBP: 0x%p\n", (void *)frame->esp, (void *)frame->ebp);

  frame->eip += 2;

  printf("Skipping instruction, resuming at 0x%p\n", (void *)frame->eip);
  printf("===================================\n\n");
}
