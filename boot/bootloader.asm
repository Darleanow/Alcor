; bootloader.asm
; Stage 1 bootloader: loads kernel, detects memory, switches to protected mode

[bits 16]
[org 0x7C00]

; Configuration constants
KERNEL_LOAD_ADDR    equ 0x100000    ; Final kernel location (1MB)
KERNEL_TEMP_ADDR    equ 0x10000     ; Temporary load location (64KB)
BOOT_INFO_ADDR      equ 0x8000      ; Boot information structure
KERNEL_SECTORS      equ 64          ; Kernel size in sectors
MAX_MEMORY_ENTRIES  equ 32          ; Maximum E820 entries

; GDT segment selectors
GDT_CODE_SEGMENT    equ 0x08
GDT_DATA_SEGMENT    equ 0x10

; ==============================================================================
; Entry Point
; ==============================================================================
start:
    ; Initialize segment registers and stack
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    
    ; Save boot drive number
    mov [boot_drive], dl
   
    ; Enable A20 line (fast method via port 0x92)
    in al, 0x92
    or al, 2
    out 0x92, al
    
    ; Detect available memory
    call detect_memory_e820
    
    ; Load kernel from disk
    call load_kernel
    
    ; Switch to protected mode
    cli
    lgdt [gdt_descriptor]
    
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    
    ; Far jump to flush CPU pipeline and enter protected mode
    jmp GDT_CODE_SEGMENT:protected_mode_entry

; ==============================================================================
; Real Mode Functions
; ==============================================================================

;------------------------------------------------------------------------------
; Load kernel from disk to temporary location
;------------------------------------------------------------------------------
load_kernel:
    mov ax, 0x1000              ; Temporary segment (0x10000 linear)
    mov es, ax
    xor bx, bx                  ; Offset 0
    
    mov ah, 0x02                ; BIOS read sectors
    mov al, KERNEL_SECTORS      ; Number of sectors
    mov ch, 0                   ; Cylinder 0
    mov cl, 2                   ; Start at sector 2
    mov dh, 0                   ; Head 0
    mov dl, [boot_drive]        ; Boot drive
    
    int 0x13
    jc .error
    
    ret

.error:
    ; Halt on disk error
    cli
    hlt
    jmp .error

;------------------------------------------------------------------------------
; Detect memory using BIOS E820 function
; Stores entries at BOOT_INFO_ADDR in format:
;   [0-1]: uint16_t entry_count
;   [4+]:  memory_entry[] entries (24 bytes each)
;------------------------------------------------------------------------------
detect_memory_e820:
    push es
    push di
    
    xor ax, ax
    mov es, ax
    mov di, BOOT_INFO_ADDR + 4  ; Skip entry count field
    xor ebx, ebx                ; Continuation value (0 on first call)
    xor bp, bp                  ; Entry counter
    mov edx, 0x534D4150         ; 'SMAP' signature
    
.loop:
    mov eax, 0xE820             ; E820 function
    mov ecx, 24                 ; Buffer size
    int 0x15
    
    jc .done                    ; Carry set = end of list or error
    
    cmp eax, 0x534D4150         ; Verify 'SMAP' signature
    jne .done
    
    test ecx, ecx               ; Skip zero-length entries
    jz .skip
    
    inc bp                      ; Increment entry count
    add di, 24                  ; Move to next entry slot
    
    cmp bp, MAX_MEMORY_ENTRIES  ; Check max entries limit
    jge .done
    
.skip:
    test ebx, ebx               ; ebx=0 means last entry
    jnz .loop
    
.done:
    mov [BOOT_INFO_ADDR], bp    ; Store total entry count
    
    pop di
    pop es
    ret

; ==============================================================================
; Protected Mode Entry Point
; ==============================================================================

[bits 32]
protected_mode_entry:
    ; Set up segment registers for protected mode
    mov ax, GDT_DATA_SEGMENT
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000            ; Set up kernel stack
    
    ; Relocate kernel from temporary to final location
    mov esi, KERNEL_TEMP_ADDR
    mov edi, KERNEL_LOAD_ADDR
    mov ecx, (KERNEL_SECTORS * 512) / 4
    cld
    rep movsd
    
    ; Pass boot info address to kernel in EBX
    mov ebx, BOOT_INFO_ADDR
    
    ; Jump to kernel entry point
    jmp KERNEL_LOAD_ADDR

; ==============================================================================
; Data Section
; ==============================================================================

[bits 16]

boot_drive: 
    db 0

; Global Descriptor Table
align 8
gdt_start:
    ; Null descriptor (required)
    dq 0x0000000000000000

    ; Code segment (selector 0x08)
    ; Base=0, Limit=4GB, Present, Ring 0, Code, Readable
    dw 0xFFFF               ; Limit 0-15
    dw 0x0000               ; Base 0-15
    db 0x00                 ; Base 16-23
    db 10011010b            ; Access: P=1, DPL=00, S=1, Type=1010 (code, readable)
    db 11001111b            ; Flags: G=1, D=1, L=0, AVL=0 + Limit 16-19
    db 0x00                 ; Base 24-31

    ; Data segment (selector 0x10)
    ; Base=0, Limit=4GB, Present, Ring 0, Data, Writable
    dw 0xFFFF               ; Limit 0-15
    dw 0x0000               ; Base 0-15
    db 0x00                 ; Base 16-23
    db 10010010b            ; Access: P=1, DPL=00, S=1, Type=0010 (data, writable)
    db 11001111b            ; Flags: G=1, D=1, L=0, AVL=0 + Limit 16-19
    db 0x00                 ; Base 24-31

gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1  ; GDT size - 1
    dd gdt_start                ; GDT base address

; Boot signature
times 510-($-$$) db 0
dw 0xAA55