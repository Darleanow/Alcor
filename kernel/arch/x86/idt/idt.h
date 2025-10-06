#pragma once

#include <stdint.h>

#define PAGE_FAULT_HANDLED 0
#define PAGE_FAULT_FATAL 1

typedef struct {
  uint32_t ds;
  uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
  uint32_t int_no, err_code;
  uint32_t eip, cs, eflags, useresp, ss;
} __attribute__((packed)) interrupt_frame_t;

void idt_init();

extern void isr0();
extern void isr6();
extern void isr8();
extern void isr13();
extern void isr14();

extern void irq0();
extern void irq1();
extern void irq2();
extern void irq3();
extern void irq4();
extern void irq5();
extern void irq6();
extern void irq7();
extern void irq8();
extern void irq9();
extern void irq10();
extern void irq11();
extern void irq12();
extern void irq13();
extern void irq14();
extern void irq15();

int handle_page_fault(interrupt_frame_t *frame);
int try_lazy_allocate_stack(uintptr_t faulting_addr);
int try_lazy_allocate_heap(uintptr_t faulting_addr);