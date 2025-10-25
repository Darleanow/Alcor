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

void idt_init(void);

extern void isr0(void);
extern void isr6(void);
extern void isr8(void);
extern void isr13(void);
extern void isr14(void);

extern void irq0(void);
extern void irq1(void);
extern void irq2(void);
extern void irq3(void);
extern void irq4(void);
extern void irq5(void);
extern void irq6(void);
extern void irq7(void);
extern void irq8(void);
extern void irq9(void);
extern void irq10(void);
extern void irq11(void);
extern void irq12(void);
extern void irq13(void);
extern void irq14(void);
extern void irq15(void);

void exception_handler(interrupt_frame_t *frame);
void irq_handler(interrupt_frame_t *frame);
int handle_page_fault(interrupt_frame_t *frame);