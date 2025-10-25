; Bootloader unifié pour Higher Half Kernel (0xC0000000)
; Combine MBR + Loader en un seul fichier

[bits 16]
[org 0x7C00]

KERNEL_LOAD_ADDR    equ 0x100000   ; Adresse physique où charger le kernel (1MB)
KERNEL_TEMP_ADDR    equ 0x10000    ; Adresse temporaire pour le buffer (64KB)
BOOT_INFO_ADDR      equ 0x8000     ; Adresse pour boot_info
KERNEL_SECTORS      equ 64         ; Nombre de secteurs du kernel

start:
    ; Configuration des segments
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    
    ; Sauvegarder le disque de boot
    mov [boot_drive], dl
    
    ; Afficher message de boot
    mov si, msg_booting
    call print_string
    
    ; Activer A20 (méthode rapide)
    in al, 0x92
    or al, 2
    out 0x92, al
    
    ; Détecter la mémoire avec E820
    call detect_memory_e820
    
    ; Charger le kernel
    mov si, msg_loading
    call print_string
    
    ; On va charger le kernel en plusieurs fois car on ne peut pas charger
    ; directement au-dessus de 1MB en mode réel
    call load_kernel_to_temp
    
    ; Passer en mode protégé
    cli
    lgdt [gdt_descriptor]
    
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    
    jmp 0x08:protected_mode

;==============================================================================
; Fonction pour charger le kernel dans le buffer temporaire
;==============================================================================
load_kernel_to_temp:
    ; Reset segments pour le buffer
    mov ax, 0x1000      ; Segment 0x1000 = adresse 0x10000
    mov es, ax
    xor bx, bx          ; Offset 0
    
    mov ah, 0x02        ; Fonction BIOS read
    mov al, KERNEL_SECTORS ; Nombre de secteurs
    mov ch, 0           ; Cylindre 0
    mov cl, 2           ; Secteur 2 (après le MBR)
    mov dh, 0           ; Tête 0
    mov dl, [boot_drive]
    
    int 0x13
    jc disk_error
    
    mov si, msg_ok
    call print_string
    ret

;==============================================================================
; Détection mémoire E820
;==============================================================================
detect_memory_e820:
    push es
    push di
    
    xor ax, ax
    mov es, ax
    mov di, BOOT_INFO_ADDR + 4  ; Skip count field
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

;==============================================================================
; Fonction d'affichage en mode réel
;==============================================================================
print_string:
    pusha
.loop:
    lodsb
    or al, al
    jz .done
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp .loop
.done:
    popa
    ret

;==============================================================================
; Gestion d'erreur disque
;==============================================================================
disk_error:
    mov si, msg_disk_error
    call print_string
    cli
    hlt

;==============================================================================
; Mode protégé 32 bits
;==============================================================================
[bits 32]
protected_mode:
    ; Configurer les segments
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000
    
    ; Copier le kernel de 0x10000 vers 0x100000
    mov esi, KERNEL_TEMP_ADDR
    mov edi, KERNEL_LOAD_ADDR
    mov ecx, (KERNEL_SECTORS * 512) / 4  ; Copier par dwords
    cld
    rep movsd
    
    ; Préparer boot_info dans EBX
    mov ebx, BOOT_INFO_ADDR
    
    ; Sauter au kernel (qui va configurer sa propre pagination)
    jmp KERNEL_LOAD_ADDR

;==============================================================================
; Données
;==============================================================================
[bits 16]
boot_drive:         db 0
msg_booting:        db "Higher Half Kernel Bootloader v2.0", 13, 10, 0
msg_loading:        db "Loading kernel to 1MB... ", 0
msg_ok:             db "OK!", 13, 10, 0
msg_disk_error:     db "Disk error!", 13, 10, 0

;==============================================================================
; GDT (Global Descriptor Table)
;==============================================================================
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

;==============================================================================
; Padding et signature de boot
;==============================================================================
times 510-($-$$) db 0
dw 0xAA55