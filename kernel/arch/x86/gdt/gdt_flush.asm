[bits 32]

global gdt_flush

gdt_flush:
    mov eax, [esp + 4]    ; Récupérer l'adresse de gdt_ptr depuis la stack
    lgdt [eax]            ; Charger la nouvelle GDT
    
    ; Recharger tous les segments de données avec le kernel data segment (0x10)
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    
    ; Far jump pour recharger CS (code segment) avec kernel code (0x08)
    jmp 0x08:flush_cs
    
flush_cs:
    ret