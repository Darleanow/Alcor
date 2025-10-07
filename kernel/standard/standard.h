/**
 * @file standard.h
 * @brief Header file for standard utility functions.
 * This header declares the itoa and atoi functions for integer-string conversions.
 */

#pragma once

/**
 * @brief Convert an integer to a string.
 * @param num The integer to convert.
 * @param str Pointer to the buffer where the resulting string will be stored.
 * The buffer should be large enough to hold the resulting string and the null terminator.
 * @return None. The result is stored in the provided buffer.
 */
void itoa(int num, char *str);

/**
 * @brief Convert a string to an integer.
 * @param str Pointer to the null-terminated string to convert.
 * The string can optionally start with '+' or '-' to indicate the sign of the number.
 * @return The converted integer value. If the string does not represent a valid integer,
 * the behavior is undefined.
 */
int atoi(const char *str);
