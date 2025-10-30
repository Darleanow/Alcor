/**
 * @file keyboard.c
 * @brief PS/2 keyboard driver implementation
 *
 * This driver handles PS/2 keyboard input, converting scancodes to ASCII
 * characters and storing them in a circular buffer. Supports blocking reads
 * for syscalls and tracks modifier keys (Shift, Ctrl, Alt).
 */

#include "keyboard.h"
#include "kernel/arch/x86/portio.h"
#include "kernel/scheduler/scheduler.h"
#include <stddef.h>

// PS/2 keyboard ports
#define KBD_DATA_PORT 0x60
#define KBD_STATUS_PORT 0x64

// Special scancodes
#define SCANCODE_LSHIFT 0x2A
#define SCANCODE_RSHIFT 0x36
#define SCANCODE_CTRL 0x1D
#define SCANCODE_ALT 0x38
#define SCANCODE_RELEASED 0x80 // OR'd with scancode on key release

// Scancode to ASCII mapping (AZERTY layout)
static const char azerty_normal[] = {
    0,   27,  '&',  '2',  '"',  '\'', '(', '-', '8', '_', '9', '0',
    ')', '=', '\b', '\t', 'a',  'z',  'e', 'r', 't', 'y', 'u', 'i',
    'o', 'p', '^',  '$',  '\n', 0,    'q', 's', 'd', 'f', 'g', 'h',
    'j', 'k', 'l',  'm',  'u',  '2',  0,   '*', 'w', 'x', 'c', 'v',
    'b', 'n', ',',  ';',  ':',  '!',  0,   '*', 0,   ' ', 0};

static const char azerty_shift[] = {
    0,   27,  '1',  '2',  '3',  '4', '5', '6', '7', '8', '9', '0',
    'd', '+', '\b', '\t', 'A',  'Z', 'E', 'R', 'T', 'Y', 'U', 'I',
    'O', 'P', 'u',  'p',  '\n', 0,   'Q', 'S', 'D', 'F', 'G', 'H',
    'J', 'K', 'L',  'M',  '%',  '~', 0,   'u', 'W', 'X', 'C', 'V',
    'B', 'N', '?',  '.',  '/',  's', 0,   '*', 0,   ' ', 0};

// Keyboard state
static struct {
  // Circular buffer
  char buffer[KEYBOARD_BUFFER_SIZE];
  volatile size_t read_pos;
  volatile size_t write_pos;
  volatile size_t count;

  // Modifier key states
  uint8_t shift_pressed;
  uint8_t ctrl_pressed;
  uint8_t alt_pressed;

  // Current layout
  keyboard_layout_t layout;

  // Task waiting for input (blocking read)
  task_t *waiting_task;
} kbd = {0};

/**
 * Get available space in buffer
 */
static inline size_t buffer_space(void) {
  return KEYBOARD_BUFFER_SIZE - kbd.count;
}

/**
 * Add character to buffer
 */
static inline void buffer_put(char c) {
  if (kbd.count >= KEYBOARD_BUFFER_SIZE) {
    return; // Buffer full, drop character
  }

  kbd.buffer[kbd.write_pos] = c;
  kbd.write_pos = (kbd.write_pos + 1) % KEYBOARD_BUFFER_SIZE;
  kbd.count++;
}

/**
 * Get character from buffer
 *
 * @return 1 if character read, 0 if buffer empty
 */
static inline int buffer_get(char *c) {
  if (kbd.count == 0) {
    return 0;
  }

  *c = kbd.buffer[kbd.read_pos];
  kbd.read_pos = (kbd.read_pos + 1) % KEYBOARD_BUFFER_SIZE;
  kbd.count--;
  return 1;
}

/**
 * Initialize the keyboard driver
 */
void keyboard_init(void) {
  kbd.read_pos = 0;
  kbd.write_pos = 0;
  kbd.count = 0;

  kbd.shift_pressed = 0;
  kbd.ctrl_pressed = 0;
  kbd.alt_pressed = 0;

  kbd.layout = KEYBOARD_LAYOUT_AZERTY;
  kbd.waiting_task = NULL;
}

/**
 * Set keyboard layout
 */
void keyboard_set_layout(keyboard_layout_t layout) { kbd.layout = layout; }

/**
 * Convert scancode to ASCII character
 *
 * @return ASCII character or 0 if unmapped
 */
static char scancode_to_ascii(uint8_t scancode) {
  // Only AZERTY supported for now
  if (scancode >= sizeof(azerty_normal)) {
    return 0;
  }

  return kbd.shift_pressed ? azerty_shift[scancode] : azerty_normal[scancode];
}

/**
 * Keyboard IRQ handler (IRQ1)
 *
 * Reads scancode, updates modifier state, converts to ASCII,
 * and adds to buffer. Wakes any waiting task.
 */
void keyboard_irq(void) {
  uint8_t scancode = inb(KBD_DATA_PORT);

  // Handle key release (bit 7 set)
  if (scancode & SCANCODE_RELEASED) {
    scancode &= 0x7F;

    switch (scancode) {
    case SCANCODE_LSHIFT:
    case SCANCODE_RSHIFT:
      kbd.shift_pressed = 0;
      break;
    case SCANCODE_CTRL:
      kbd.ctrl_pressed = 0;
      break;
    case SCANCODE_ALT:
      kbd.alt_pressed = 0;
      break;
    }
    return;
  }

  // Handle modifier key press
  switch (scancode) {
  case SCANCODE_LSHIFT:
  case SCANCODE_RSHIFT:
    kbd.shift_pressed = 1;
    return;

  case SCANCODE_CTRL:
    kbd.ctrl_pressed = 1;
    return;

  case SCANCODE_ALT:
    kbd.alt_pressed = 1;
    return;
  }

  // Convert scancode to ASCII
  char c = scancode_to_ascii(scancode);
  if (c == 0) {
    return; // Unmapped key
  }

  // Handle special key combinations
  if (kbd.ctrl_pressed && c == 'c') {
    // TODO: Send SIGINT to foreground process
    return;
  }

  // Add to buffer if space available
  if (buffer_space() > 0) {
    buffer_put(c);

    // Wake any task waiting for input
    if (kbd.waiting_task) {
      task_wake(kbd.waiting_task);
      kbd.waiting_task = NULL;
    }
  }
}

/**
 * Read characters from keyboard buffer (non-blocking)
 *
 * @param buffer Destination buffer
 * @param count Maximum number of characters to read
 * @return Number of characters read, or -1 on error
 */
int keyboard_read(char *buffer, size_t count) {
  if (!buffer || count == 0) {
    return -1;
  }

  size_t read = 0;
  while (read < count && kbd.count > 0) {
    if (!buffer_get(&buffer[read])) {
      break;
    }
    read++;
  }

  return (int)read;
}

/**
 * Check if keyboard buffer has data available
 *
 * @return 1 if data available, 0 otherwise
 */
int keyboard_has_data(void) { return kbd.count > 0; }

/**
 * Get number of characters available in buffer
 *
 * @return Number of characters in buffer
 */
size_t keyboard_available(void) { return kbd.count; }

/**
 * Clear the keyboard buffer
 */
void keyboard_clear(void) {
  kbd.read_pos = 0;
  kbd.write_pos = 0;
  kbd.count = 0;
}

/**
 * Blocking read - waits until data is available
 *
 * Used by syscalls to block until keyboard input is ready.
 *
 * @param buffer Destination buffer
 * @param count Maximum number of characters to read
 * @return Number of characters read, or -1 on error
 */
int keyboard_read_blocking(char *buffer, size_t count) {
  if (!buffer || count == 0) {
    return -1;
  }

  // Try immediate read first
  int read = keyboard_read(buffer, count);
  if (read > 0) {
    return read;
  }

  // No data available - block current task
  task_t *current = task_get_current();
  if (!current) {
    return -1; // Not in task context
  }

  // Mark task as waiting and block
  kbd.waiting_task = current;
  task_block();

  // When we wake up, data should be available
  return keyboard_read(buffer, count);
}
