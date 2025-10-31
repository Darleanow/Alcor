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

start:
    ; Initialize segment registers to 0
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    
    ; Initialize stack pointer below bootloader
    mov sp, 0x7C00
    
    ; Save boot drive number from BIOS (in DL)
    mov [boot_drive], dl
   
    ; Enable A20 line via fast method (port 0x92)
    in al, 0x92
    or al, 2                        ; Set bit 1 to enable A20
    out 0x92, al
    
    ; Detect available memory using E820
    call detect_memory_e820
    
    ; Load kernel from disk to temporary location
    call load_kernel
    
    ; Disable interrupts before mode switch
    cli
    
    ; Load GDT descriptor
    lgdt [gdt_descriptor]
    
    ; Enable protected mode by setting PE bit in CR0
    mov eax, cr0
    or eax, 1                       ; Set PE (Protection Enable) bit
    mov cr0, eax
    
    ; Far jump to flush CPU pipeline and load CS
    jmp GDT_CODE_SEGMENT:protected_mode_entry

; Load kernel from disk to temporary location
; Uses BIOS INT 13h to read sectors from disk
load_kernel:
    ; Set up segment for temporary kernel location
    mov ax, 0x1000              ; Temporary segment (0x10000 linear)
    mov es, ax
    xor bx, bx                  ; Offset 0 within segment
    
    ; Set up BIOS disk read parameters
    mov ah, 0x02                ; BIOS function: read sectors
    mov al, KERNEL_SECTORS      ; Number of sectors to read
    mov ch, 0                   ; Cylinder number (0)
    mov cl, 2                   ; Sector number (start after bootloader)
    mov dh, 0                   ; Head number (0)
    mov dl, [boot_drive]        ; Drive number from BIOS
    
    ; Execute BIOS disk read
    int 0x13
    jc .error                   ; Jump if carry flag set (error)
    
    ret

.error:
    ; Halt system on disk read error
    cli
    hlt
    jmp .error                  ; Infinite loop in case of NMI

; Detect memory using BIOS E820 function
; Output stored at BOOT_INFO_ADDR:
;   [0-1]: uint16_t entry_count
;   [4+]:  memory_entry[] entries (24 bytes each)
detect_memory_e820:
    ; Save registers that will be modified
    push es
    push di
    
    ; Set up destination for memory map
    xor ax, ax
    mov es, ax
    mov di, BOOT_INFO_ADDR + 4  ; Start after entry count field
    
    ; Initialize E820 call parameters
    xor ebx, ebx                ; Continuation value (0 = first call)
    xor bp, bp                  ; Entry counter
    mov edx, 0x534D4150         ; 'SMAP' signature required by BIOS
    
.loop:
    ; Call BIOS E820 function
    mov eax, 0xE820             ; E820 function code
    mov ecx, 24                 ; Size of buffer (24 bytes per entry)
    int 0x15                    ; BIOS memory detection interrupt
    
    ; Check if call failed or completed
    jc .done                    ; Carry set = end of list or error
    
    ; Verify BIOS returned correct signature
    cmp eax, 0x534D4150         ; Check for 'SMAP' signature
    jne .done                   ; Invalid signature = abort
    
    ; Skip zero-length entries
    test ecx, ecx               ; Check if entry size is 0
    jz .skip
    
    ; Count this valid entry
    inc bp                      ; Increment entry counter
    add di, 24                  ; Move pointer to next entry slot
    
    ; Check if we've reached maximum entries
    cmp bp, MAX_MEMORY_ENTRIES  ; Compare with limit
    jge .done                   ; Stop if limit reached
    
.skip:
    ; Check if more entries exist
    test ebx, ebx               ; EBX = 0 means last entry
    jnz .loop                   ; Continue if more entries
    
.done:
    ; Store total number of entries
    mov [BOOT_INFO_ADDR], bp    ; Write entry count to boot info
    
    ; Restore saved registers
    pop di
    pop es
    ret

; Protected mode entry point
; Relocates kernel and jumps to it
[bits 32]
protected_mode_entry:
    ; Initialize all segment registers with data segment
    mov ax, GDT_DATA_SEGMENT
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    
    ; Set up kernel stack at 576KB
    mov esp, 0x90000
    
    ; Copy kernel from temporary to final location
    mov esi, KERNEL_TEMP_ADDR   ; Source: temporary location
    mov edi, KERNEL_LOAD_ADDR   ; Destination: 1MB mark
    mov ecx, (KERNEL_SECTORS * 512) / 4  ; Size in dwords
    cld                         ; Clear direction flag (forward copy)
    rep movsd                   ; Copy kernel
    
    ; Pass boot information address to kernel
    mov ebx, BOOT_INFO_ADDR     ; Kernel expects boot info in EBX
    
    ; Transfer control to kernel
    jmp KERNEL_LOAD_ADDR

[bits 16]

boot_drive: 
    db 0                        ; Storage for boot drive number

; Global Descriptor Table
align 8
gdt_start:
    ; Null descriptor (required by CPU)
    dq 0x0000000000000000

    ; Code segment descriptor (selector 0x08)
    ; Base=0, Limit=4GB, Ring 0, Execute/Read
    dw 0xFFFF                   ; Limit bits 0-15
    dw 0x0000                   ; Base bits 0-15
    db 0x00                     ; Base bits 16-23
    db 10011010b                ; Access: P=1, DPL=00, S=1, Type=1010
    db 11001111b                ; Flags: G=1, D=1 + Limit bits 16-19
    db 0x00                     ; Base bits 24-31

    ; Data segment descriptor (selector 0x10)
    ; Base=0, Limit=4GB, Ring 0, Read/Write
    dw 0xFFFF                   ; Limit bits 0-15
    dw 0x0000                   ; Base bits 0-15
    db 0x00                     ; Base bits 16-23
    db 10010010b                ; Access: P=1, DPL=00, S=1, Type=0010
    db 11001111b                ; Flags: G=1, D=1 + Limit bits 16-19
    db 0x00                     ; Base bits 24-31

gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1  ; GDT size minus 1
    dd gdt_start                ; GDT linear base address

; Boot sector signature
times 510-($-$$) db 0
dw 0xAA55                       ; Magic boot signature
