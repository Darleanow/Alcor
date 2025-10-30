; irq.asm
; Hardware Interrupt Request handlers (IRQ 0-15)

[bits 32]

extern irq_handler

global irq0, irq1, irq2, irq3, irq4, irq5, irq6, irq7
global irq8, irq9, irq10, irq11, irq12, irq13, irq14, irq15

; Macro to create IRQ stub
; IRQs are mapped to interrupt vectors 32-47
%macro IRQ 2
    cli
    push byte 0              ; Push dummy error code
    push byte %1             ; Push interrupt vector number
    jmp irq_common
%endmacro

; Hardware IRQ handlers (mapped to vectors 32-47)
irq0:                        ; PIT timer
    IRQ 32, 0

irq1:                        ; Keyboard
    IRQ 33, 1

irq2:                        ; Cascade (internal)
    IRQ 34, 2

irq3:                        ; COM2
    IRQ 35, 3

irq4:                        ; COM1
    IRQ 36, 4

irq5:                        ; LPT2
    IRQ 37, 5

irq6:                        ; Floppy disk
    IRQ 38, 6

irq7:                        ; LPT1
    IRQ 39, 7

irq8:                        ; RTC
    IRQ 40, 8

irq9:                        ; Free
    IRQ 41, 9

irq10:                       ; Free
    IRQ 42, 10

irq11:                       ; Free
    IRQ 43, 11

irq12:                       ; PS/2 Mouse
    IRQ 44, 12

irq13:                       ; FPU / Coprocessor
    IRQ 45, 13

irq14:                       ; Primary ATA
    IRQ 46, 14

irq15:                       ; Secondary ATA
    IRQ 47, 15

; Common IRQ handler
; Stack layout at this point:
;   [esp+0]  = interrupt number
;   [esp+4]  = error code (dummy 0)
;   [esp+8]  = EIP
;   [esp+12] = CS
;   [esp+16] = EFLAGS
;   [esp+20] = ESP (if privilege change)
;   [esp+24] = SS (if privilege change)
irq_common:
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
    call irq_handler
    add esp, 4

    ; Restore data segment
    pop ds
    
    ; Restore general purpose registers
    popa
    
    ; Clean up error code and interrupt number
    add esp, 8
    
    ; Return from interrupt
    iret
