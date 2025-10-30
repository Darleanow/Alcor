/**
 * @file vga_console.h
 * @brief VGA text mode console driver (80x25)
 */

#ifndef VGA_CONSOLE_H
#define VGA_CONSOLE_H

#include <stddef.h>
#include <stdint.h>

// VGA text mode dimensions
#define VGA_WIDTH 80
#define VGA_HEIGHT 25

// VGA color palette (4-bit color)
typedef enum {
  VGA_COLOR_BLACK = 0,
  VGA_COLOR_BLUE = 1,
  VGA_COLOR_GREEN = 2,
  VGA_COLOR_CYAN = 3,
  VGA_COLOR_RED = 4,
  VGA_COLOR_MAGENTA = 5,
  VGA_COLOR_BROWN = 6,
  VGA_COLOR_LIGHT_GREY = 7,
  VGA_COLOR_DARK_GREY = 8,
  VGA_COLOR_LIGHT_BLUE = 9,
  VGA_COLOR_LIGHT_GREEN = 10,
  VGA_COLOR_LIGHT_CYAN = 11,
  VGA_COLOR_LIGHT_RED = 12,
  VGA_COLOR_LIGHT_MAGENTA = 13,
  VGA_COLOR_YELLOW = 14,
  VGA_COLOR_WHITE = 15
} vga_color_t;

// Initialize the VGA console
void vga_init(void);

// Clear the entire screen
void vga_clear(void);

// Set foreground and background colors
void vga_set_color(vga_color_t fg, vga_color_t bg);

// Set cursor position
void vga_set_cursor(uint8_t x, uint8_t y);

// Get current cursor position
void vga_get_cursor(uint8_t *x, uint8_t *y);

// Write a single character at current cursor position
void vga_putchar(char c);

// Write a null-terminated string
void vga_puts(const char *str);

// Write a string with specified length
void vga_write(const char *str, size_t len);

#endif // VGA_CONSOLE_H
