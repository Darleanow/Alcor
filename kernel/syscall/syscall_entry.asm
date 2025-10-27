global syscall_entry
extern syscall_dispatch

; Syscall calling convention (Linux-style):
; EAX = syscall number
; EBX = arg1
; ECX = arg2
; EDX = arg3
; ESI = arg4
; EDI = arg5
; Return value in EAX

syscall_entry:
    ; Save all registers (we're entering kernel mode)
    push ebp
    push edi
    push esi
    push edx
    push ecx
    push ebx
    push eax
    
    ; Save segment registers
    push ds
    push es
    push fs
    push gs
    
    ; Set kernel data segment
    mov ax, 0x10     ; Kernel data segment
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    
    ; Push arguments for syscall_dispatch (C calling convention)
    ; syscall_dispatch(syscall_num, arg1, arg2, arg3, arg4, arg5)
    push edi         ; arg5
    push esi         ; arg4
    push edx         ; arg3
    push ecx         ; arg2
    push ebx         ; arg1
    push eax         ; syscall_num
    
    ; Call syscall dispatcher
    call syscall_dispatch
    
    ; Clean up arguments (6 * 4 bytes)
    add esp, 24
    
    ; Save return value
    mov [esp + 40], eax  ; Overwrite saved EAX with return value
    
    ; Restore segment registers
    pop gs
    pop fs
    pop es
    pop ds
    
    ; Restore all registers (EAX now contains return value)
    pop eax          ; Return value
    pop ebx
    pop ecx
    pop edx
    pop esi
    pop edi
    pop ebp
    
    ; Return to user space
    iret