#include "keyboard.h"
#include "kernel/arch/x86/portio.h"
#include "kernel/scheduler/scheduler.h"
#include <stddef.h>

// Scancode to ASCII mapping (AZERTY French keyboard)
static const char scancode_to_ascii[] = {
    0,   27,  '&', '2', '"',  '\'', '(',  '-',
    '8', '_', '9', '0', ')',  '=',  '\b', '\t',
    'a', 'z', 'e', 'r', 't',  'y',  'u',  'i',
    'o', 'p', '^', '$', '\n', 0,    'q',  's',
    'd', 'f', 'g', 'h', 'j',  'k',  'l',  'm',
    'u', '2', 0,   '*', 'w',  'x',  'c',  'v',
    'b', 'n', ',', ';', ':',  '!',  0,    '*',
    0,   ' ', 0
};

static const char scancode_to_ascii_shift[] = {
    0,   27,  '1', '2', '3',  '4', '5',  '6',
    '7', '8', '9', '0', 'd',  '+', '\b', '\t',
    'A', 'Z', 'E', 'R', 'T',  'Y', 'U',  'I',
    'O', 'P', 'u', 'p', '\n', 0,   'Q',  'S',
    'D', 'F', 'G', 'H', 'J',  'K', 'L',  'M',
    '%', '~', 0,   'u', 'W',  'X', 'C',  'V',
    'B', 'N', '?', '.', '/',  's', 0,    '*',
    0,   ' ', 0
};

// Keyboard state
static struct {
    char buffer[KBD_BUFFER_SIZE];
    volatile size_t read_pos;
    volatile size_t write_pos;
    volatile size_t count;
    
    int shift_pressed;
    int ctrl_pressed;
    int alt_pressed;
    
    task_t *waiting_task;  // Task blocked on read
} kbd_state = {0};

// Internal helpers
static inline size_t buffer_space(void) {
    return KBD_BUFFER_SIZE - kbd_state.count;
}

static inline void buffer_put(char c) {
    if (kbd_state.count >= KBD_BUFFER_SIZE) {
        return; // Buffer full
    }
    
    kbd_state.buffer[kbd_state.write_pos] = c;
    kbd_state.write_pos = (kbd_state.write_pos + 1) % KBD_BUFFER_SIZE;
    kbd_state.count++;
}

static inline int buffer_get(char *c) {
    if (kbd_state.count == 0) {
        return 0; // Buffer empty
    }
    
    *c = kbd_state.buffer[kbd_state.read_pos];
    kbd_state.read_pos = (kbd_state.read_pos + 1) % KBD_BUFFER_SIZE;
    kbd_state.count--;
    return 1;
}

// Public API
void keyboard_init(void) {
    kbd_state.read_pos = 0;
    kbd_state.write_pos = 0;
    kbd_state.count = 0;
    kbd_state.shift_pressed = 0;
    kbd_state.ctrl_pressed = 0;
    kbd_state.alt_pressed = 0;
    kbd_state.waiting_task = NULL;
}

void keyboard_irq(void) {
    uint8_t scancode = inb(0x60);
    
    // Handle key release (bit 7 set)
    if (scancode & 0x80) {
        scancode &= 0x7F;
        
        switch (scancode) {
            case 0x2A: // Left Shift
            case 0x36: // Right Shift
                kbd_state.shift_pressed = 0;
                break;
            case 0x1D: // Ctrl
                kbd_state.ctrl_pressed = 0;
                break;
            case 0x38: // Alt
                kbd_state.alt_pressed = 0;
                break;
        }
        return;
    }
    
    // Handle key press
    switch (scancode) {
        case 0x2A: // Left Shift
        case 0x36: // Right Shift
            kbd_state.shift_pressed = 1;
            break;
            
        case 0x1D: // Ctrl
            kbd_state.ctrl_pressed = 1;
            break;
            
        case 0x38: // Alt
            kbd_state.alt_pressed = 1;
            break;
            
        default: {
            // Convert scancode to ASCII
            if (scancode >= sizeof(scancode_to_ascii)) {
                break;
            }
            
            char c = kbd_state.shift_pressed ? 
                     scancode_to_ascii_shift[scancode] : 
                     scancode_to_ascii[scancode];
            
            if (c == 0) {
                break; // Unmapped key
            }
            
            // Handle Ctrl+C (signal later)
            if (kbd_state.ctrl_pressed && c == 'c') {
                // TODO: Send SIGINT to foreground process
                break;
            }
            
            // Add to buffer
            if (buffer_space() > 0) {
                buffer_put(c);
                
                // Wake waiting task if any
                if (kbd_state.waiting_task) {
                    task_wake(kbd_state.waiting_task);
                    kbd_state.waiting_task = NULL;
                }
            }
            
            break;
        }
    }
}

int keyboard_buffer_read(char *buf, size_t count) {
    if (!buf || count == 0) {
        return -1;
    }
    
    size_t read = 0;
    while (read < count && kbd_state.count > 0) {
        if (!buffer_get(&buf[read])) {
            break;
        }
        read++;
    }
    
    return (int)read;
}

int keyboard_buffer_has_data(void) {
    return kbd_state.count > 0;
}

size_t keyboard_buffer_available(void) {
    return kbd_state.count;
}

void keyboard_buffer_clear(void) {
    kbd_state.read_pos = 0;
    kbd_state.write_pos = 0;
    kbd_state.count = 0;
}

int keyboard_wait_for_input(char *buf, size_t count) {
    if (!buf || count == 0) {
        return -1;
    }
    
    // Try to read immediately
    int read = keyboard_buffer_read(buf, count);
    if (read > 0) {
        return read;
    }
    
    // No data available - block current task
    task_t *current = task_get_current();
    if (!current) {
        return -1; // Not in task context
    }
    
    kbd_state.waiting_task = current;
    task_block(); // This will reschedule
    
    // When we wake up, try reading again
    return keyboard_buffer_read(buf, count);
}