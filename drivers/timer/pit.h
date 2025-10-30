/**
 * @file pit.h
 * @brief Programmable Interval Timer (8253/8254 PIT) driver
 */

#ifndef PIT_H
#define PIT_H

#include <stdint.h>

// PIT I/O ports
#define PIT_CHANNEL_0 0x40 // Channel 0 (system timer)
#define PIT_CHANNEL_1 0x41 // Channel 1 (unused)
#define PIT_CHANNEL_2 0x42 // Channel 2 (PC speaker)
#define PIT_COMMAND 0x43   // Mode/Command register

// PIT base frequency (1.193182 MHz)
#define PIT_BASE_FREQ 1193182

#define PIT_FREQ_1000HZ 1000 // 1000 Hz (1ms per tick)

// Initialize the PIT with specified frequency
void pit_init(uint32_t frequency);

// Change PIT frequency
void pit_set_frequency(uint32_t frequency);

// Get system tick count since boot
uint32_t pit_get_ticks(void);

// Get current PIT frequency
uint32_t pit_get_frequency(void);

// Sleep for specified milliseconds
void pit_sleep(uint32_t ms);

// IRQ0 interrupt handler (internal)
void pit_handler(void);

#endif // PIT_H
