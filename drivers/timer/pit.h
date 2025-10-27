#pragma once

#include <stdint.h>

// PIT channels and commands
#define PIT_CHANNEL_0   0x40
#define PIT_CHANNEL_1   0x41
#define PIT_CHANNEL_2   0x42
#define PIT_COMMAND     0x43

// PIT frequency (1.193182 MHz)
#define PIT_FREQUENCY   1193182

void pit_init(uint32_t frequency);
void pit_set_frequency(uint32_t frequency);
uint64_t pit_get_ticks(void);
void pit_sleep(uint32_t ms);

// Interrupt handler
void pit_handler(void);