/**
 * @file pic.h
 * @brief Programmable Interrupt Controller (8259 PIC) management
 */

#ifndef PIC_H
#define PIC_H

#include <stdint.h>

// PIC I/O ports
#define PIC1_COMMAND 0x20 // Master PIC command port
#define PIC1_DATA 0x21    // Master PIC data port
#define PIC2_COMMAND 0xA0 // Slave PIC command port
#define PIC2_DATA 0xA1    // Slave PIC data port

// PIC commands
#define PIC_EOI 0x20 // End-Of-Interrupt command

// IRQ remapping offset (to avoid conflicts with CPU exceptions)
#define IRQ_OFFSET 32 // Map IRQs to interrupt vectors 32-47

// Initialize and remap the PIC
void pic_init(void);

// Send End-Of-Interrupt signal
void pic_send_eoi(uint8_t irq);

// Mask (disable) an IRQ line
void pic_set_mask(uint8_t irq);

// Unmask (enable) an IRQ line
void pic_clear_mask(uint8_t irq);

#endif // PIC_H
