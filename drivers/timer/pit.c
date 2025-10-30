/**
 * @file pit.c
 * @brief Programmable Interval Timer implementation
 *
 * The PIT generates periodic interrupts (IRQ0) at a configurable frequency.
 * This is used for system timekeeping and scheduling.
 */

#include "pit.h"
#include "kernel/arch/x86/portio.h"

// External dependencies
extern int printf(const char *format, ...);
extern void scheduler_tick(void);

// PIT command byte flags
#define PIT_CMD_BINARY 0x00   // Binary mode (not BCD)
#define PIT_CMD_MODE2 0x04    // Mode 2: Rate generator
#define PIT_CMD_LOHI 0x30     // Access mode: lobyte/hibyte
#define PIT_CMD_CHANNEL0 0x00 // Select channel 0

// System state
static volatile uint32_t system_ticks = 0;
static uint32_t timer_frequency = 0;

/**
 * PIT interrupt handler (called from IRQ0)
 *
 * This is called on every timer tick. It increments the tick counter
 * and triggers the scheduler.
 */
void pit_handler(void) {
  system_ticks++;

  // Trigger scheduler on every tick
  scheduler_tick();
}

/**
 * Initialize the PIT with specified frequency
 *
 * @param frequency Desired timer frequency in Hz (e.g., 100 for 100 Hz)
 */
void pit_init(uint32_t frequency) {
  printf("[PIT] Initializing at %u Hz...\n", frequency);

  // Store frequency for sleep calculations
  timer_frequency = frequency;

  // Calculate divisor for desired frequency
  uint32_t divisor = PIT_BASE_FREQ / frequency;

  // Send command byte: channel 0, lobyte/hibyte, mode 2, binary
  uint8_t command =
      PIT_CMD_CHANNEL0 | PIT_CMD_LOHI | PIT_CMD_MODE2 | PIT_CMD_BINARY;
  outb(PIT_COMMAND, command);

  // Send divisor (low byte, then high byte)
  outb(PIT_CHANNEL_0, (uint8_t)(divisor & 0xFF));
  outb(PIT_CHANNEL_0, (uint8_t)((divisor >> 8) & 0xFF));

  printf("[PIT] Configured with divisor %u (actual freq: %u Hz)\n", divisor,
         PIT_BASE_FREQ / divisor);
}

/**
 * Change PIT frequency
 *
 * @param frequency New timer frequency in Hz
 */
void pit_set_frequency(uint32_t frequency) { pit_init(frequency); }

/**
 * Get system tick count since boot
 *
 * @return Number of timer ticks since initialization
 */
uint32_t pit_get_ticks(void) { return system_ticks; }

/**
 * Get current PIT frequency
 *
 * @return Timer frequency in Hz
 */
uint32_t pit_get_frequency(void) { return timer_frequency; }

/**
 * Sleep for specified milliseconds
 *
 * Uses HLT instruction to save power while waiting.
 * Note: This is a busy-wait that depends on interrupts being enabled.
 *
 * @param ms Milliseconds to sleep
 */
void pit_sleep(uint32_t ms) {
  if (timer_frequency == 0) {
    return; // PIT not initialized
  }

  // Calculate target tick count
  uint32_t ticks_to_wait = (ms * timer_frequency) / 1000;
  uint32_t target_ticks = system_ticks + ticks_to_wait;

  // Wait until target reached (using HLT for power saving)
  while (system_ticks < target_ticks) {
    asm volatile("hlt");
  }
}
