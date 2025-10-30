/**
 * @file idt.h
 * @brief Interrupt Descriptor Table (IDT) management for x86
 */

#ifndef IDT_H
#define IDT_H

#include <stdint.h>

// Page fault handler return codes
#define PAGE_FAULT_HANDLED 0
#define PAGE_FAULT_FATAL 1

// IDT entry count
#define IDT_ENTRIES 256

// Interrupt vector offsets
#define IRQ_BASE 32 // IRQs remapped to vectors 32-47

/**
 * Interrupt stack frame
 *
 * This structure represents the CPU state when an interrupt occurs.
 * The layout matches what's pushed by our ISR/IRQ stubs in assembly.
 */
typedef struct {
  // Segment registers
  uint32_t ds;

  // Pushed by pusha
  uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;

  // Interrupt number and error code (pushed by stub)
  uint32_t int_no, err_code;

  // Pushed by CPU automatically
  uint32_t eip, cs, eflags, useresp, ss;
} __attribute__((packed)) interrupt_frame_t;

// Initialize the IDT with exception and IRQ handlers
void idt_init(void);

// Exception and IRQ handlers (called from assembly stubs)
void isr_handler(interrupt_frame_t *frame);
void irq_handler(interrupt_frame_t *frame);

// Page fault specific handler
int handle_page_fault(interrupt_frame_t *frame);

// Assembly ISR stubs for CPU exceptions
extern void isr0(void);  // Division by zero
extern void isr6(void);  // Invalid opcode
extern void isr8(void);  // Double fault
extern void isr13(void); // General protection fault
extern void isr14(void); // Page fault

// Assembly IRQ stubs (hardware interrupts)
extern void irq0(void);  // PIT timer
extern void irq1(void);  // Keyboard
extern void irq2(void);  // Cascade
extern void irq3(void);  // COM2
extern void irq4(void);  // COM1
extern void irq5(void);  // LPT2
extern void irq6(void);  // Floppy
extern void irq7(void);  // LPT1
extern void irq8(void);  // RTC
extern void irq9(void);  // Free
extern void irq10(void); // Free
extern void irq11(void); // Free
extern void irq12(void); // PS/2 Mouse
extern void irq13(void); // FPU
extern void irq14(void); // Primary ATA
extern void irq15(void); // Secondary ATA

#endif // IDT_H
