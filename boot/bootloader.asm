[bits 16]
[org 0x7C00]

KERNEL_LOAD_ADDR    equ 0x100000
KERNEL_TEMP_ADDR    equ 0x10000
BOOT_INFO_ADDR      equ 0x8000
KERNEL_SECTORS      equ 64

start:
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    
    mov [boot_drive], dl
   
    ; Fast A20 activation
    in al, 0x92
    or al, 2
    out 0x92, al
    
    ; Available RAM Detection 
    call detect_memory_e820
    
    call load_kernel_to_temp
    
    cli
    lgdt [gdt_descriptor]
   
    ; enable CR0 bit for paging
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    
    jmp 0x08:protected_mode

; Loads kernel image from disk
load_kernel_to_temp:
    mov ax, 0x1000
    mov es, ax
    xor bx, bx
    
    mov ah, 0x02
    mov al, KERNEL_SECTORS
    mov ch, 0
    mov cl, 2
    mov dh, 0
    mov dl, [boot_drive]
    
    int 0x13
    jc disk_error
    
    ret

detect_memory_e820:
    push es
    push di
    
    xor ax, ax
    mov es, ax
    mov di, BOOT_INFO_ADDR + 4   ; Skip count field
    xor ebx, ebx                 ; Continuation value
    xor bp, bp                   ; Counter
    mov edx, 0x534D4150          ; 'SMAP'
    
.loop:
    mov eax, 0xE820
    mov ecx, 24                  ; Size of buffer
    int 0x15
    jc .failed
    
    cmp eax, 0x534D4150          ; Check 'SMAP' signature
    jne .failed
    
    jcxz .skip                   ; Skip if size is 0
    
    inc bp                       ; Increment entry count
    add di, 24                   ; Move to next entry
    
    cmp bp, 32                   ; Maximum entries
    jge .done
    
.skip:
    test ebx, ebx                ; Check if more entries
    jnz .loop
    
.done:
    mov [BOOT_INFO_ADDR], bp     ; Store count
    pop di
    pop es
    ret
    
.failed:
    xor bp, bp
    mov [BOOT_INFO_ADDR], bp     ; Set count to 0 on failure
    pop di
    pop es
    ret

[bits 32]
protected_mode:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000
    
    mov esi, KERNEL_TEMP_ADDR
    mov edi, KERNEL_LOAD_ADDR
    mov ecx, (KERNEL_SECTORS * 512) / 4
    cld
    rep movsd
    
    mov ebx, BOOT_INFO_ADDR
    
    jmp KERNEL_LOAD_ADDR

[bits 16]

align 8
gdt_start:
    ; Null descriptor
    dq 0x0000000000000000

    ; Code segment (0x08)
    dw 0xFFFF           ; Limit low
    dw 0x0000           ; Base low
    db 0x00             ; Base middle
    db 10011010b        ; Access (exec/read)
    db 11001111b        ; Flags + Limit high
    db 0x00             ; Base high

    ; Data segment (0x10)
    dw 0xFFFF           ; Limit low
    dw 0x0000           ; Base low
    db 0x00             ; Base middle
    db 10010010b        ; Access (read/write)
    db 11001111b        ; Flags + Limit high
    db 0x00             ; Base high
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

times 510-($-$$) db 0
dw 0xAA55
