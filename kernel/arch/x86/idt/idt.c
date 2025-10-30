/**
 * @file idt.c
 * @brief Interrupt Descriptor Table implementation
 */

#include "idt.h"
#include "kernel/arch/x86/gdt/gdt.h"
#include "kernel/memory/memory.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/vmm.h"
#include <stdint.h>

// External dependencies
extern int printf(const char *fmt, ...);
extern void pic_init(void);
extern void pic_send_eoi(uint8_t irq);
extern void pit_handler(void);
extern void keyboard_irq(void);

// IDT entry flags
#define IDT_PRESENT 0x80 // Segment is present
#define IDT_DPL_0 0x00   // Ring 0
#define IDT_DPL_3 0x60   // Ring 3
#define IDT_GATE_32 0x0E // 32-bit interrupt gate

// Standard IDT entry flags (present, ring 0, 32-bit interrupt gate)
#define IDT_FLAGS (IDT_PRESENT | IDT_DPL_0 | IDT_GATE_32)

/**
 * IDT entry structure (8 bytes)
 */
typedef struct {
  uint16_t offset_low;  // Handler address bits 0-15
  uint16_t selector;    // Code segment selector
  uint8_t zero;         // Reserved, must be 0
  uint8_t type_attr;    // Type and attributes
  uint16_t offset_high; // Handler address bits 16-31
} __attribute__((packed)) idt_entry_t;

/**
 * IDT pointer for LIDT instruction
 */
typedef struct {
  uint16_t limit; // Size of IDT - 1
  uint32_t base;  // Address of IDT
} __attribute__((packed)) idt_ptr_t;

// The actual IDT
static idt_entry_t idt[IDT_ENTRIES];
static idt_ptr_t idt_ptr;

// Exception names for debugging
static const char *exception_messages[] = {"Division by Zero",
                                           "Debug",
                                           "Non-Maskable Interrupt",
                                           "Breakpoint",
                                           "Overflow",
                                           "Bound Range Exceeded",
                                           "Invalid Opcode",
                                           "Device Not Available",
                                           "Double Fault",
                                           "Coprocessor Segment Overrun",
                                           "Invalid TSS",
                                           "Segment Not Present",
                                           "Stack-Segment Fault",
                                           "General Protection Fault",
                                           "Page Fault",
                                           "Reserved",
                                           "x87 Floating-Point Exception"};

/**
 * Set an IDT entry with the given handler address
 */
static void idt_set_gate(uint32_t index, uint32_t handler, uint8_t flags) {
  idt[index].offset_low = handler & 0xFFFF;
  idt[index].selector = GDT_KERNEL_CODE;
  idt[index].zero = 0;
  idt[index].type_attr = flags;
  idt[index].offset_high = (handler >> 16) & 0xFFFF;
}

/**
 * Initialize the IDT with exception and IRQ handlers
 */
void idt_init(void) {
  // Zero out the entire IDT
  for (int i = 0; i < IDT_ENTRIES; i++) {
    idt[i].offset_low = 0;
    idt[i].selector = 0;
    idt[i].zero = 0;
    idt[i].type_attr = 0;
    idt[i].offset_high = 0;
  }

  // Install exception handlers
  idt_set_gate(0, (uintptr_t)isr0, IDT_FLAGS);   // Division by zero
  idt_set_gate(6, (uintptr_t)isr6, IDT_FLAGS);   // Invalid opcode
  idt_set_gate(8, (uintptr_t)isr8, IDT_FLAGS);   // Double fault
  idt_set_gate(13, (uintptr_t)isr13, IDT_FLAGS); // General protection fault
  idt_set_gate(14, (uintptr_t)isr14, IDT_FLAGS); // Page fault

  // Initialize PIC (8259) and remap IRQs to vectors 32-47
  pic_init();

  // Install hardware IRQ handlers
  idt_set_gate(32, (uintptr_t)irq0, IDT_FLAGS);  // PIT timer
  idt_set_gate(33, (uintptr_t)irq1, IDT_FLAGS);  // Keyboard
  idt_set_gate(34, (uintptr_t)irq2, IDT_FLAGS);  // Cascade
  idt_set_gate(35, (uintptr_t)irq3, IDT_FLAGS);  // COM2
  idt_set_gate(36, (uintptr_t)irq4, IDT_FLAGS);  // COM1
  idt_set_gate(37, (uintptr_t)irq5, IDT_FLAGS);  // LPT2
  idt_set_gate(38, (uintptr_t)irq6, IDT_FLAGS);  // Floppy
  idt_set_gate(39, (uintptr_t)irq7, IDT_FLAGS);  // LPT1
  idt_set_gate(40, (uintptr_t)irq8, IDT_FLAGS);  // RTC
  idt_set_gate(41, (uintptr_t)irq9, IDT_FLAGS);  // Free
  idt_set_gate(42, (uintptr_t)irq10, IDT_FLAGS); // Free
  idt_set_gate(43, (uintptr_t)irq11, IDT_FLAGS); // Free
  idt_set_gate(44, (uintptr_t)irq12, IDT_FLAGS); // PS/2 Mouse
  idt_set_gate(45, (uintptr_t)irq13, IDT_FLAGS); // FPU
  idt_set_gate(46, (uintptr_t)irq14, IDT_FLAGS); // Primary ATA
  idt_set_gate(47, (uintptr_t)irq15, IDT_FLAGS); // Secondary ATA

  // Load the IDT
  idt_ptr.limit = sizeof(idt) - 1;
  idt_ptr.base = (uintptr_t)&idt;
  asm volatile("lidt %0" : : "m"(idt_ptr));

  printf("[IDT] Initialized with %d entries (exceptions + IRQs)\n",
         IDT_ENTRIES);
}

/**
 * Handle CPU exceptions
 */
void isr_handler(interrupt_frame_t *frame) {
  // Try to handle page faults
  if (frame->int_no == 14) {
    int result = handle_page_fault(frame);
    if (result == PAGE_FAULT_HANDLED) {
      return;
    }
  }

  printf("\n========== EXCEPTION ==========\n");

  // Print exception name
  if (frame->int_no < 17) {
    printf("Type: %s\n", exception_messages[frame->int_no]);
  } else {
    printf("Type: Unknown Exception #%d\n", frame->int_no);
  }

  printf("Error Code: 0x%x\n", frame->err_code);
  printf("EIP: 0x%x\n", frame->eip);
  printf("CS:  0x%x  EFLAGS: 0x%x\n", frame->cs, frame->eflags);

  // Special handling for division by zero (skip instruction)
  if (frame->int_no == 0) {
    frame->eip += 2;
    printf("Skipping division at 0x%x\n", frame->eip);
    printf("===============================\n\n");
    return;
  }

  // Print faulting address for page faults
  if (frame->int_no == 14) {
    uint32_t faulting_addr;
    asm volatile("mov %%cr2, %0" : "=r"(faulting_addr));
    printf("Faulting address: 0x%x\n", faulting_addr);
  }

  // Print register dump
  printf("\nRegisters:\n");
  printf("EAX: 0x%08x  EBX: 0x%08x\n", frame->eax, frame->ebx);
  printf("ECX: 0x%08x  EDX: 0x%08x\n", frame->ecx, frame->edx);
  printf("ESP: 0x%08x  EBP: 0x%08x\n", frame->esp, frame->ebp);
  printf("ESI: 0x%08x  EDI: 0x%08x\n", frame->esi, frame->edi);
  printf("===============================\n");
  printf("SYSTEM HALTED\n");

  // Halt the system
  asm volatile("cli");
  while (1) {
    asm volatile("hlt");
  }
}

/**
 * Handle page faults with lazy allocation
 */
int handle_page_fault(interrupt_frame_t *frame) {
  uint32_t faulting_addr;
  asm volatile("mov %%cr2, %0" : "=r"(faulting_addr));

  // Check if fault occurred in user mode
  int user_mode = frame->err_code & 0x4;

  // Kernel faults in kernel space are fatal
  if (!user_mode && is_kernel_address(faulting_addr)) {
    printf("\n[PF FATAL] Kernel fault at 0x%x\n", faulting_addr);
    return PAGE_FAULT_FATAL;
  }

  // Try lazy allocation for heap and stack
  if (is_user_heap(faulting_addr) || is_user_stack(faulting_addr)) {
    uintptr_t page_addr = faulting_addr & ~0xFFF;

    // Allocate physical page
    void *phys = pmm_alloc_pages(0);
    if (!phys) {
      printf("\n[PF FATAL] Out of memory\n");
      return PAGE_FAULT_FATAL;
    }

    // Map the page
    address_space_t *as = vmm_get_current_address_space();
    if (vmm_map_page(as, page_addr, (uintptr_t)phys,
                     PAGE_PRESENT | PAGE_WRITE | PAGE_USER) == 0) {
      printf("[PF] Lazy allocation at 0x%x\n", page_addr);
      return PAGE_FAULT_HANDLED;
    }

    // Mapping failed, free the page
    pmm_free_pages(phys, 0);
    printf("\n[PF FATAL] Map failed\n");
    return PAGE_FAULT_FATAL;
  }

  // Invalid access
  printf("\n[PF FATAL] Invalid access to 0x%x\n", faulting_addr);
  return PAGE_FAULT_FATAL;
}

/**
 * Handle hardware IRQs
 */
void irq_handler(interrupt_frame_t *frame) {
  uint8_t irq = frame->int_no - IRQ_BASE;

  // Dispatch to specific handlers
  switch (irq) {
  case 0: // Timer
    pit_handler();
    break;
  case 1: // Keyboard
    keyboard_irq();
    break;
  }

  // Send End-Of-Interrupt to PIC
  pic_send_eoi(irq);
}
