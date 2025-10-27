#pragma once

#include <stdint.h>
#include <stddef.h>

// Keyboard buffer configuration
#define KBD_BUFFER_SIZE 256

// Keyboard initialization and IRQ handler
void keyboard_init(void);
void keyboard_irq(void);

// Keyboard buffer operations
int keyboard_buffer_read(char *buf, size_t count);
int keyboard_buffer_has_data(void);
size_t keyboard_buffer_available(void);
void keyboard_buffer_clear(void);

// Blocking read support for syscalls
int keyboard_wait_for_input(char *buf, size_t count);