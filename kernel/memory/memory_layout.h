#pragma once
#include <stdint.h>

// === KERNEL SPACE (identity mapped, ring 0) ===
#define KERNEL_START        0x00100000
#define KERNEL_END          0x01000000  // 16MB

// === USER SPACE (virtual, ring 3) ===
#define USER_CODE_START     0x08048000
#define USER_CODE_END       0x10000000

#define USER_HEAP_START     0x10000000
#define USER_HEAP_END       0xB0000000

#define USER_STACK_TOP      0xC0000000  // Stack descend
#define USER_STACK_BOTTOM   0xBFF00000  // 1MB de stack
#define USER_STACK_SIZE     (USER_STACK_TOP - USER_STACK_BOTTOM)

// Helper pour vérifier les zones
static inline int is_user_address(uintptr_t addr) {
    return addr >= USER_CODE_START && addr < USER_STACK_TOP;
}

static inline int is_user_stack(uintptr_t addr) {
    return addr >= USER_STACK_BOTTOM && addr < USER_STACK_TOP;
}

static inline int is_user_heap(uintptr_t addr) {
    return addr >= USER_HEAP_START && addr < USER_HEAP_END;
}

static inline int is_kernel_address(uintptr_t addr) {
    return addr >= KERNEL_START && addr < KERNEL_END;
}