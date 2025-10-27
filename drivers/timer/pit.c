#include "pit.h"
#include "kernel/arch/x86/pic/pic.h"
#include "kernel/arch/x86/portio.h"

extern int printf(const char *format, ...);
extern void scheduler_tick(void);

static uint64_t system_ticks = 0;
static uint32_t pit_frequency = 0;

void pit_handler(void) {
    system_ticks++;
    
    // Call scheduler on every tick
    scheduler_tick();
    
    // Send EOI to PIC
    pic_send_eoi(0);
}

void pit_init(uint32_t frequency) {
    printf("[PIT] Initializing at %u Hz...\n", frequency);
    
    pit_frequency = frequency;
    
    // Calculate divisor
    uint32_t divisor = PIT_FREQUENCY / frequency;
    
    // Send command byte: channel 0, lohi, mode 2 (rate generator), binary
    outb(PIT_COMMAND, 0x36);
    
    // Send frequency divisor
    outb(PIT_CHANNEL_0, divisor & 0xFF);
    outb(PIT_CHANNEL_0, (divisor >> 8) & 0xFF);
    
    printf("[PIT] Initialized (divisor=%u)\n", divisor);
}

void pit_set_frequency(uint32_t frequency) {
    pit_init(frequency);
}

uint64_t pit_get_ticks(void) {
    return system_ticks;
}

void pit_sleep(uint32_t ms) {
    uint64_t target = system_ticks + (ms * pit_frequency / 1000);
    while (system_ticks < target) {
        asm volatile("hlt");
    }
}