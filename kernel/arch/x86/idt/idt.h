#pragma once

#include <stdint.h>

typedef struct {
  uint32_t ds;
  uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
  uint32_t err_code, int_no;
  uint32_t eip, cs, eflags, useresp, ss;
} __attribute__((packed)) interrupt_frame_t;

void idt_init();
void isr0_handler(interrupt_frame_t *frame);
