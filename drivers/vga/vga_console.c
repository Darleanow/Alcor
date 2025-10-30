/**
 * @file vga_console.c
 * @brief VGA text mode console driver implementation
 *
 * This driver provides text output for VGA-compatible displays in 80x25
 * text mode. It supports colors, cursor positioning, and scrolling.
 */

#include "vga_console.h"
#include "kernel/arch/x86/portio.h"
#include <stddef.h>

// VGA hardware registers
#define VGA_CTRL_REGISTER 0x3D4
#define VGA_DATA_REGISTER 0x3D5
#define VGA_CURSOR_HIGH 0x0E
#define VGA_CURSOR_LOW 0x0F

// VGA text buffer address
#define VGA_MEMORY 0xB8000

// VGA text buffer pointer
static volatile uint16_t *vga_buffer = (uint16_t *)VGA_MEMORY;

// Console state
static uint8_t cursor_x = 0;
static uint8_t cursor_y = 0;
static uint8_t color_attr = 0;

/**
 * Create a VGA character entry (character + attribute)
 */
static inline uint16_t vga_entry(char c, uint8_t attr) {
  return (uint16_t)c | ((uint16_t)attr << 8);
}

/**
 * Create a color attribute byte from foreground and background colors
 */
static inline uint8_t vga_color_attr(vga_color_t fg, vga_color_t bg) {
  return (uint8_t)fg | ((uint8_t)bg << 4);
}

/**
 * Update hardware cursor position
 */
static void vga_update_cursor(void) {
  uint16_t pos = cursor_y * VGA_WIDTH + cursor_x;

  outb(VGA_CTRL_REGISTER, VGA_CURSOR_LOW);
  outb(VGA_DATA_REGISTER, (uint8_t)(pos & 0xFF));

  outb(VGA_CTRL_REGISTER, VGA_CURSOR_HIGH);
  outb(VGA_DATA_REGISTER, (uint8_t)((pos >> 8) & 0xFF));
}

/**
 * Scroll the screen up by one line
 */
static void vga_scroll(void) {
  // Move all lines up by one
  for (uint16_t y = 1; y < VGA_HEIGHT; y++) {
    for (uint16_t x = 0; x < VGA_WIDTH; x++) {
      vga_buffer[(y - 1) * VGA_WIDTH + x] = vga_buffer[y * VGA_WIDTH + x];
    }
  }

  // Clear the last line
  for (uint16_t x = 0; x < VGA_WIDTH; x++) {
    vga_buffer[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = vga_entry(' ', color_attr);
  }

  // Move cursor to last line
  cursor_y = VGA_HEIGHT - 1;
}

/**
 * Initialize the VGA console
 */
void vga_init(void) {
  vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
  vga_clear();
}

/**
 * Clear the entire screen
 */
void vga_clear(void) {
  for (uint16_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++) {
    vga_buffer[i] = vga_entry(' ', color_attr);
  }

  cursor_x = 0;
  cursor_y = 0;
  vga_update_cursor();
}

/**
 * Set foreground and background colors
 */
void vga_set_color(vga_color_t fg, vga_color_t bg) {
  color_attr = vga_color_attr(fg, bg);
}

/**
 * Set cursor position
 *
 * @param x Column (0-79)
 * @param y Row (0-24)
 */
void vga_set_cursor(uint8_t x, uint8_t y) {
  if (x >= VGA_WIDTH) {
    x = VGA_WIDTH - 1;
  }
  if (y >= VGA_HEIGHT) {
    y = VGA_HEIGHT - 1;
  }

  cursor_x = x;
  cursor_y = y;
  vga_update_cursor();
}

/**
 * Get current cursor position
 *
 * @param x Pointer to store column
 * @param y Pointer to store row
 */
void vga_get_cursor(uint8_t *x, uint8_t *y) {
  if (x)
    *x = cursor_x;
  if (y)
    *y = cursor_y;
}

/**
 * Advance cursor to next position, handling line wrap and scrolling
 */
static void vga_advance_cursor(void) {
  cursor_x++;

  if (cursor_x >= VGA_WIDTH) {
    cursor_x = 0;
    cursor_y++;

    if (cursor_y >= VGA_HEIGHT) {
      vga_scroll();
    }
  }
}

/**
 * Write a single character at current cursor position
 *
 * Special characters:
 *   \n - New line
 *   \r - Carriage return
 *   \t - Tab (4 spaces)
 */
void vga_putchar(char c) {
  switch (c) {
  case '\n':
    // New line
    cursor_x = 0;
    cursor_y++;
    if (cursor_y >= VGA_HEIGHT) {
      vga_scroll();
    }
    break;

  case '\r':
    // Carriage return
    cursor_x = 0;
    break;

  case '\t': {
    // Tab - align to next multiple of 4
    uint8_t next_tab = (cursor_x + 4) & ~3;

    if (next_tab >= VGA_WIDTH) {
      cursor_x = 0;
      cursor_y++;
      if (cursor_y >= VGA_HEIGHT) {
        vga_scroll();
      }
    } else {
      // Fill with spaces until next tab stop
      while (cursor_x < next_tab) {
        vga_buffer[cursor_y * VGA_WIDTH + cursor_x] =
            vga_entry(' ', color_attr);
        cursor_x++;
      }
    }
    break;
  }

  case '\b':
    // Backspace
    if (cursor_x > 0) {
      cursor_x--;
      vga_buffer[cursor_y * VGA_WIDTH + cursor_x] = vga_entry(' ', color_attr);
    }
    break;

  default:
    // Regular character
    if (c >= 32 && c <= 126) { // Printable ASCII only
      vga_buffer[cursor_y * VGA_WIDTH + cursor_x] = vga_entry(c, color_attr);
      vga_advance_cursor();
    }
    break;
  }

  vga_update_cursor();
}

/**
 * Write a null-terminated string
 */
void vga_puts(const char *str) {
  if (!str) {
    return;
  }

  while (*str) {
    vga_putchar(*str++);
  }
}

/**
 * Write a string with specified length
 *
 * @param str String to write
 * @param len Number of characters to write
 */
void vga_write(const char *str, size_t len) {
  if (!str) {
    return;
  }

  for (size_t i = 0; i < len; i++) {
    vga_putchar(str[i]);
  }
}
