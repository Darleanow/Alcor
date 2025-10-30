/**
 * @file pic.c
 * @brief Programmable Interrupt Controller (8259 PIC) implementation
 *
 * The 8259 PIC is responsible for managing hardware interrupts (IRQs).
 * We remap the PIC to avoid conflicts with CPU exception vectors 0-31.
 */

#include "pic.h"
#include "kernel/arch/x86/portio.h"

// PIC initialization commands
#define ICW1_INIT 0x10 // Initialization command
#define ICW1_ICW4 0x01 // ICW4 needed
#define ICW4_8086 0x01 // 8086 mode

/**
 * Small delay for PIC operations
 * Writing to port 0x80 is a standard way to waste time
 */
static inline void io_wait(void) { outb(0x80, 0); }

/**
 * Initialize and remap the PIC
 *
 * By default, IRQs 0-7 are mapped to vectors 8-15 and IRQs 8-15 to vectors
 * 70h-77h. This conflicts with CPU exceptions (vectors 0-31), so we remap:
 *   - Master PIC (IRQs 0-7)  -> vectors 32-39
 *   - Slave PIC  (IRQs 8-15) -> vectors 40-47
 */
void pic_init(void) {
  // Save current masks
  uint8_t mask1 = inb(PIC1_DATA);
  uint8_t mask2 = inb(PIC2_DATA);

  // Start initialization sequence (ICW1)
  outb(PIC1_COMMAND, ICW1_INIT | ICW1_ICW4);
  io_wait();
  outb(PIC2_COMMAND, ICW1_INIT | ICW1_ICW4);
  io_wait();

  // Set vector offsets (ICW2)
  outb(PIC1_DATA, IRQ_OFFSET); // Master PIC offset
  io_wait();
  outb(PIC2_DATA, IRQ_OFFSET + 8); // Slave PIC offset
  io_wait();

  // Configure cascade (ICW3)
  outb(PIC1_DATA, 0x04); // Tell master that slave is at IRQ2
  io_wait();
  outb(PIC2_DATA, 0x02); // Tell slave its cascade identity
  io_wait();

  // Set mode (ICW4)
  outb(PIC1_DATA, ICW4_8086); // 8086 mode
  io_wait();
  outb(PIC2_DATA, ICW4_8086); // 8086 mode
  io_wait();

  // Restore masks
  outb(PIC1_DATA, mask1);
  io_wait();
  outb(PIC2_DATA, mask2);
  io_wait();
}

/**
 * Send End-Of-Interrupt signal to PIC
 *
 * Must be called at the end of every IRQ handler to notify the PIC
 * that the interrupt has been processed.
 *
 * @param irq IRQ number (0-15)
 */
void pic_send_eoi(uint8_t irq) {
  // If IRQ came from slave PIC, send EOI to both
  if (irq >= 8) {
    outb(PIC2_COMMAND, PIC_EOI);
  }

  // Always send EOI to master PIC
  outb(PIC1_COMMAND, PIC_EOI);
}

/**
 * Mask (disable) an IRQ line
 *
 * @param irq IRQ number (0-15)
 */
void pic_set_mask(uint8_t irq) {
  uint16_t port;

  // Determine which PIC to use
  if (irq < 8) {
    port = PIC1_DATA;
  } else {
    port = PIC2_DATA;
    irq -= 8;
  }

  // Set the bit corresponding to the IRQ
  uint8_t mask = inb(port) | (1 << irq);
  outb(port, mask);
  io_wait();
}

/**
 * Unmask (enable) an IRQ line
 *
 * @param irq IRQ number (0-15)
 */
void pic_clear_mask(uint8_t irq) {
  uint16_t port;

  // Determine which PIC to use
  if (irq < 8) {
    port = PIC1_DATA;
  } else {
    port = PIC2_DATA;
    irq -= 8;
  }

  // Clear the bit corresponding to the IRQ
  uint8_t mask = inb(port) & ~(1 << irq);
  outb(port, mask);
  io_wait();
}
