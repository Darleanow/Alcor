/**
 * @file keyboard.h
 * @brief PS/2 keyboard driver with circular buffer
 */

#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stddef.h>
#include <stdint.h>

// Keyboard buffer size (power of 2 recommended for efficiency)
#define KEYBOARD_BUFFER_SIZE 256

// Keyboard layout types
typedef enum {
  KEYBOARD_LAYOUT_AZERTY, // French AZERTY
  KEYBOARD_LAYOUT_QWERTY  // US QWERTY
} keyboard_layout_t;

// Initialize the keyboard driver
void keyboard_init(void);

// Set keyboard layout
void keyboard_set_layout(keyboard_layout_t layout);

// IRQ1 interrupt handler (internal)
void keyboard_irq(void);

// Read characters from keyboard buffer (non-blocking)
int keyboard_read(char *buffer, size_t count);

// Check if keyboard buffer has data available
int keyboard_has_data(void);

// Get number of characters available in buffer
size_t keyboard_available(void);

// Clear the keyboard buffer
void keyboard_clear(void);

// Blocking read (for syscalls) - waits until data is available
int keyboard_read_blocking(char *buffer, size_t count);

#endif // KEYBOARD_H
