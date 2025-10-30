; isr.asm
; Interrupt Service Routines for CPU exceptions

[bits 32]

extern isr_handler 

global isr0, isr6, isr8, isr13, isr14

; Macro to create ISR stub without error code
%macro ISR_NO_ERR 1
    cli
    push byte 0              ; Push dummy error code
    push byte %1             ; Push interrupt number
    jmp isr_common
%endmacro

; Macro to create ISR stub with error code (CPU pushes it automatically)
%macro ISR_ERR 1
    cli
    push byte %1             ; Push interrupt number
    jmp isr_common
%endmacro

; Exception handlers
isr0:                        ; Division by zero
    ISR_NO_ERR 0

isr6:                        ; Invalid opcode
    ISR_NO_ERR 6

isr8:                        ; Double fault
    ISR_ERR 8

isr13:                       ; General protection fault
    ISR_ERR 13

isr14:                       ; Page fault
    ISR_ERR 14

; Common ISR handler
; Stack layout at this point:
;   [esp+0]  = interrupt number
;   [esp+4]  = error code (or dummy 0)
;   [esp+8]  = EIP
;   [esp+12] = CS
;   [esp+16] = EFLAGS
;   [esp+20] = ESP (if privilege change)
;   [esp+24] = SS (if privilege change)
isr_common:
    ; Save all general purpose registers
    pusha

    ; Save data segment
    push ds
    
    ; Load kernel data segment
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    ; Push pointer to interrupt frame for C handler
    push esp
    call isr_handler
    add esp, 4

    ; Restore data segment
    pop ds
    
    ; Restore general purpose registers
    popa
    
    ; Clean up error code and interrupt number
    add esp, 8
    
    ; Return from interrupt
    iret
