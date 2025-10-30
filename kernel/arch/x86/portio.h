/**
 * @file portio.h
 * @brief x86 port I/O operations for hardware communication
 */

#ifndef PORTIO_H
#define PORTIO_H

#include <stdint.h>

/**
 * Write a byte to an I/O port
 *
 * @param port I/O port number
 * @param value Byte value to write
 */
static inline void outb(uint16_t port, uint8_t value) {
  asm volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

/**
 * Read a byte from an I/O port
 *
 * @param port I/O port number
 * @return Byte value read from port
 */
static inline uint8_t inb(uint16_t port) {
  uint8_t value;
  asm volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
  return value;
}

/**
 * Write a word (16-bit) to an I/O port
 *
 * @param port I/O port number
 * @param value Word value to write
 */
static inline void outw(uint16_t port, uint16_t value) {
  asm volatile("outw %0, %1" : : "a"(value), "Nd"(port));
}

/**
 * Read a word (16-bit) from an I/O port
 *
 * @param port I/O port number
 * @return Word value read from port
 */
static inline uint16_t inw(uint16_t port) {
  uint16_t value;
  asm volatile("inw %1, %0" : "=a"(value) : "Nd"(port));
  return value;
}

/**
 * Write a double word (32-bit) to an I/O port
 *
 * @param port I/O port number
 * @param value Double word value to write
 */
static inline void outl(uint16_t port, uint32_t value) {
  asm volatile("outl %0, %1" : : "a"(value), "Nd"(port));
}

/**
 * Read a double word (32-bit) from an I/O port
 *
 * @param port I/O port number
 * @return Double word value read from port
 */
static inline uint32_t inl(uint16_t port) {
  uint32_t value;
  asm volatile("inl %1, %0" : "=a"(value) : "Nd"(port));
  return value;
}

#endif // PORTIO_H
