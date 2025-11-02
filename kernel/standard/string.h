/**
 * @file string.h
 * @brief Standard string and memory manipulation functions.
 * This header provides implementations for common string and memory operations
 * such as strlen, strcmp, memset, memcpy, memcmp, strcpy, and strcat.
 * These functions are essential for handling C-style strings and memory blocks
 * in a low-level environment like an operating system kernel.
 */
#pragma once

#include <stddef.h>

/**
 * @brief Calculate the length of a C-style string.
 * @param str Pointer to the null-terminated string.
 * @return Length of the string (number of characters before the null terminator).
 */
int strlen(const char *str);

/**
 * @brief Compare two C-style strings.
 * @param str1 Pointer to the first null-terminated string.
 * @param str2 Pointer to the second null-terminated string.
 * @return An integer less than, equal to, or greater than zero if str1 is found,
 *         respectively, to be less than, to match, or be greater than str2.
 */
int strcmp(const char *s1, const char *s2);

/**
 * @brief Fill a block of memory with a specific value.
 * @param s Pointer to the block of memory to fill.
 * @param c Value to set (converted to an unsigned char).
 * @param n Number of bytes to set.
 * @return Pointer to the memory area s.
 */
void *memset(void *s, int c, size_t n);

/**
 * @brief Copy a block of memory from source to destination.
 * @param dest Pointer to the destination memory area.
 * @param src Pointer to the source memory area.
 * @param n Number of bytes to copy.
 * @return Pointer to the destination memory area dest.
 */
void *memcpy(void *dest, const void *src, size_t n);

/**
 * @brief Compare two blocks of memory.
 * @param s1 Pointer to the first memory area.
 * @param s2 Pointer to the second memory area.
 * @param n Number of bytes to compare.
 * @return An integer less than, equal to, or greater than zero if the first n bytes
 *         of s1 is found, respectively, to be less than, to match, or be greater than s2.
 */
int memcmp(const void *s1, const void *s2, size_t n);

/**
 * @brief Copy a C-style string from source to destination.
 * @param dest Pointer to the destination string buffer.
 * @param src Pointer to the source null-terminated string.
 * @return Pointer to the destination string dest.
 */
char *strcpy(char *dest, const char *src);

/**
 * @brief Concatenate two C-style strings.
 * @param dest Pointer to the destination string buffer (must be large enough).
 * @param src Pointer to the source null-terminated string to append.
 * @return Pointer to the destination string dest.
 */
char *strcat(char *dest, const char *src);
