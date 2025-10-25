[bits 32]

extern kmain

global _start

KERNEL_VIRTUAL_BASE equ 0xC0000000
PAGE_PRESENT equ 0x1
PAGE_WRITE equ 0x2

section .bss
align 4096

boot_page_directory:
    resb 4096

boot_page_table_low:
    resb 4096

boot_page_table_high:
    resb 4096

section .text

_start:
    cli
    
    mov [boot_info_ptr - KERNEL_VIRTUAL_BASE], ebx
    mov esp, 0x90000
    
    mov edi, boot_page_directory - KERNEL_VIRTUAL_BASE
    xor eax, eax
    mov ecx, 1024
    rep stosd
    
    mov edi, boot_page_table_low - KERNEL_VIRTUAL_BASE
    xor eax, eax
    mov ecx, 1024
.loop1:
    mov edx, eax
    or edx, (PAGE_PRESENT | PAGE_WRITE)
    mov [edi], edx
    add eax, 4096
    add edi, 4
    loop .loop1
    
    mov eax, boot_page_table_low - KERNEL_VIRTUAL_BASE
    or eax, (PAGE_PRESENT | PAGE_WRITE)
    mov [boot_page_directory - KERNEL_VIRTUAL_BASE], eax
    
    mov edi, boot_page_table_high - KERNEL_VIRTUAL_BASE
    xor eax, eax
    mov ecx, 1024
.loop2:
    mov edx, eax
    or edx, (PAGE_PRESENT | PAGE_WRITE)
    mov [edi], edx
    add eax, 4096
    add edi, 4
    loop .loop2
    
    mov eax, boot_page_table_high - KERNEL_VIRTUAL_BASE
    or eax, (PAGE_PRESENT | PAGE_WRITE)
    mov [boot_page_directory - KERNEL_VIRTUAL_BASE + 768*4], eax
    
    mov eax, boot_page_directory - KERNEL_VIRTUAL_BASE
    or eax, (PAGE_PRESENT | PAGE_WRITE)
    mov [boot_page_directory - KERNEL_VIRTUAL_BASE + 1023*4], eax
    
    mov eax, boot_page_directory - KERNEL_VIRTUAL_BASE
    mov cr3, eax
    
    mov eax, cr0
    or eax, 0x80000000
    mov cr0, eax
    
    lea eax, [higher_half]
    jmp eax

higher_half:
    mov esp, stack_top
    
    mov ebx, [boot_info_ptr]
    add ebx, KERNEL_VIRTUAL_BASE
    
    push ebx
    call kmain
    add esp, 4
    
    cli
.hang:
    hlt
    jmp .hang

section .data
boot_info_ptr:
    dd 0

section .bss
align 16
stack_bottom:
    resb 16384
stack_top: