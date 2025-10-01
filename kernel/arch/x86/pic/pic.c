#include "pic.h"
#include "kernel/arch/x86/portio.h"

static inline void io_wait(void) { outb(0x80, 0); }

void pic_init(void) {
  outb(PIC1_COMMAND, 0x11);
  io_wait();
  outb(PIC2_COMMAND, 0x11);
  io_wait();

  outb(PIC1_DATA, IRQ_OFFSET);
  io_wait();
  outb(PIC2_DATA, IRQ_OFFSET + 8);
  io_wait();

  outb(PIC1_DATA, 0x04);
  io_wait();
  outb(PIC2_DATA, 0x02);
  io_wait();

  outb(PIC1_DATA, 0x01);
  io_wait();
  outb(PIC2_DATA, 0x01);
  io_wait();

  outb(PIC1_DATA, 0xFF);
  io_wait();
  outb(PIC2_DATA, 0xFF);
  io_wait();
}

void pic_send_eoi(uint8_t irq) {
  if (irq >= 8) {
    outb(PIC2_COMMAND, PIC_EOI);
  }
  outb(PIC1_COMMAND, PIC_EOI);
}

void pic_set_mask(uint8_t irq) {
  uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
  if (irq >= 8)
    irq -= 8;

  uint8_t value = inb(port) | (1 << irq);
  outb(port, value);
  io_wait();
}

void pic_clear_mask(uint8_t irq) {
  uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
  if (irq >= 8)
    irq -= 8;

  uint8_t value = inb(port) & ~(1 << irq);
  outb(port, value);
  io_wait();
}
