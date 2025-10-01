#include "pit.h"
#include "kernel/arch/x86/portio.h"
#include <kernel/io/io.h>

static volatile uint64_t timer_ticks = 0;
static uint32_t timer_frequency = 0;

void pit_init(uint32_t frequency) {
  timer_frequency = frequency;

  uint32_t divisor = PIT_FREQUENCY / frequency;

  outb(PIT_COMMAND, 0x36);

  outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xFF));
  outb(PIT_CHANNEL0, (uint8_t)((divisor >> 8) & 0xFF));

  printf("PIT initialized at %d Hz (divisor: %d)\n", frequency, divisor);
}

uint64_t pit_get_ticks(void) { return timer_ticks; }

void pit_handler(void) {
  timer_ticks++;

  if (timer_ticks % 100 == 0) {
    printf(".");
  }
}
