#include "idt.h"
#include "drivers/keyboard/keyboard.h"
#include "drivers/timer/pit.h"
#include "kernel/arch/x86/pic/pic.h"
#include "kernel/memory/vmm.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/memory_layout.h"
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

void set_idt_entry(int n, uint32_t handler) {
  idt[n].offset_low = handler & 0xFFFF;
  idt[n].selector = 0x08;
  idt[n].zero = 0;
  idt[n].type_attr = 0x8E;
  idt[n].offset_high = (handler >> 16) & 0xFFFF;
}

void idt_init() {
  for (int i = 0; i < 256; i++) {
    idt[i].offset_low = 0;
    idt[i].selector = 0;
    idt[i].zero = 0;
    idt[i].type_attr = 0;
    idt[i].offset_high = 0;
  }

  set_idt_entry(0, (uintptr_t)isr0);
  set_idt_entry(6, (uintptr_t)isr6);
  set_idt_entry(8, (uintptr_t)isr8);
  set_idt_entry(13, (uintptr_t)isr13);
  set_idt_entry(14, (uintptr_t)isr14);

  pic_init();

  set_idt_entry(32, (uintptr_t)irq0);
  set_idt_entry(33, (uintptr_t)irq1);
  set_idt_entry(34, (uintptr_t)irq2);
  set_idt_entry(35, (uintptr_t)irq3);
  set_idt_entry(36, (uintptr_t)irq4);
  set_idt_entry(37, (uintptr_t)irq5);
  set_idt_entry(38, (uintptr_t)irq6);
  set_idt_entry(39, (uintptr_t)irq7);
  set_idt_entry(40, (uintptr_t)irq8);
  set_idt_entry(41, (uintptr_t)irq9);
  set_idt_entry(42, (uintptr_t)irq10);
  set_idt_entry(43, (uintptr_t)irq11);
  set_idt_entry(44, (uintptr_t)irq12);
  set_idt_entry(45, (uintptr_t)irq13);
  set_idt_entry(46, (uintptr_t)irq14);
  set_idt_entry(47, (uintptr_t)irq15);

  idt_ptr.limit = sizeof(idt) - 1;
  idt_ptr.base = (uintptr_t)&idt;

  asm volatile("lidt %0" : : "m"(idt_ptr));

  printf("IDT initialized (exceptions + IRQs)\n");
  printf("PIC remapped to IRQ 32-47\n");
}

void exception_handler(interrupt_frame_t *frame) {
    // Pour les page faults, traiter spécialement
    if (frame->int_no == 14) {
        int result = handle_page_fault(frame);
        if (result == PAGE_FAULT_HANDLED) {
            return; // Reprendre l'exécution sans afficher
        }
        // Sinon tomber dans l'affichage fatal ci-dessous
    }
    
    // Affichage complet pour les exceptions fatales
    printf("\n========== EXCEPTION ==========\n");
    
    if (frame->int_no < 17) {
        printf("Type: %s\n", exception_messages[frame->int_no]);
    } else {
        printf("Type: Unknown Exception #%d\n", frame->int_no);
    }
    
    printf("Error Code: 0x%p\n", (void *)frame->err_code);
    printf("EIP: 0x%p\n", (void *)frame->eip);
    printf("CS:  0x%p  EFLAGS: 0x%p\n", (void *)frame->cs, (void *)frame->eflags);
    
    switch (frame->int_no) {
    case 0: // Division by zero
        frame->eip += 2;
        printf("Skipping instruction at 0x%p\n", (void *)frame->eip);
        printf("===============================\n\n");
        return;
        
    case 14: // Page Fault fatal
        {
            uint32_t faulting_addr;
            asm volatile("mov %%cr2, %0" : "=r"(faulting_addr));
            printf("Faulting address: 0x%p\n", (void*)faulting_addr);
        }
        break;
        
    default:
        break;
    }
    
    printf("SYSTEM HALTED\n");
    printf("Registers:\n");
    printf("EAX: 0x%p  EBX: 0x%p\n", (void*)frame->eax, (void*)frame->ebx);
    printf("ECX: 0x%p  EDX: 0x%p\n", (void*)frame->ecx, (void*)frame->edx);
    printf("ESP: 0x%p  EBP: 0x%p\n", (void*)frame->esp, (void*)frame->ebp);
    printf("ESI: 0x%p  EDI: 0x%p\n", (void*)frame->esi, (void*)frame->edi);
    printf("===============================\n");
    
    while (1) {
        asm volatile("cli; hlt");
    }
}

int handle_page_fault(interrupt_frame_t *frame) {
    uint32_t faulting_addr;
    asm volatile("mov %%cr2, %0" : "=r"(faulting_addr));
    
    int user = frame->err_code & 0x4;
    
    // Kernel qui fault dans kernel = FATAL
    if (!user && is_kernel_address(faulting_addr)) {
        printf("\n[PF FATAL] Kernel page fault at 0x%p\n", (void*)faulting_addr);
        return PAGE_FAULT_FATAL;
    }
    
    // Lazy allocation pour heap/stack user
    if (is_user_heap(faulting_addr) || is_user_stack(faulting_addr)) {
        uintptr_t page_addr = faulting_addr & ~0xFFF;
        
        // Allouer
        void *phys = pmm_alloc_pages(0);
        if (!phys) {
            printf("\n[PF FATAL] Out of memory\n");
            return PAGE_FAULT_FATAL;
        }
        
        // Mapper
        address_space_t *as = vmm_get_current_address_space();
        if (vmm_map_page(as, page_addr, (uintptr_t)phys,
                        PAGE_PRESENT | PAGE_WRITE | PAGE_USER) == 0) {
            // Succès - message simple
            printf("[PF] Lazy alloc 0x%p\n", (void*)page_addr);
            return PAGE_FAULT_HANDLED;
        }
        
        pmm_free_pages(phys, 0);
        printf("\n[PF FATAL] Map failed\n");
        return PAGE_FAULT_FATAL;
    }
    
    // Accès invalide
    printf("\n[PF FATAL] Invalid access to 0x%p\n", (void*)faulting_addr);
    return PAGE_FAULT_FATAL;
}

int try_lazy_allocate_heap(uintptr_t faulting_addr) {
    address_space_t *as = vmm_get_current_address_space();
    if (!as) {
        return 0;
    }
    
    uintptr_t page_addr = faulting_addr & ~0xFFF;
    
    if (vmm_get_physical_address(as, page_addr) != 0) {
        return 0;
    }
    
    void *phys_page = pmm_alloc_pages(0);
    if (!phys_page) {
        return 0;
    }
    
    if (vmm_map_page(as, page_addr, (uintptr_t)phys_page,
                     PAGE_PRESENT | PAGE_WRITE | PAGE_USER) != 0) {
        pmm_free_pages(phys_page, 0);
        return 0;
    }
    
    return 1;
}

int try_lazy_allocate_stack(uintptr_t faulting_addr) {
    address_space_t *as = vmm_get_current_address_space();
    if (!as) {
        return 0;
    }
    
    uintptr_t page_addr = faulting_addr & ~0xFFF;
    
    if (vmm_get_physical_address(as, page_addr) != 0) {
        return 0;
    }
    
    void *phys_page = pmm_alloc_pages(0);
    if (!phys_page) {
        return 0;
    }
    
    if (vmm_map_page(as, page_addr, (uintptr_t)phys_page,
                     PAGE_PRESENT | PAGE_WRITE | PAGE_USER) != 0) {
        pmm_free_pages(phys_page, 0);
        return 0;
    }
    
    return 1;
}

void irq_handler(interrupt_frame_t *frame) {
  uint8_t irq = frame->int_no - 32;

  switch (irq) {
  case 0: // Timer
    pit_handler();
    break;
  case 1: // Clavier
    keyboard_irq();
    break;
  }

  pic_send_eoi(irq);
}
