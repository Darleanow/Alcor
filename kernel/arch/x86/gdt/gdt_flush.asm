; gdt_flush.asm
; Assembly routine to load the GDT and update segment registers

[BITS 32]

global gdt_flush

; void gdt_flush(uint32_t gdt_ptr_address);
; Loads the GDT pointer and updates all segment registers
gdt_flush:
    mov eax, [esp + 4]      ; Get GDT pointer address from stack
    lgdt [eax]              ; Load the GDT

    ; Update data segment registers
    mov ax, 0x10            ; Kernel data segment selector
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; Update code segment with a far jump
    jmp 0x08:.flush         ; Jump to kernel code segment

.flush:
    ret
