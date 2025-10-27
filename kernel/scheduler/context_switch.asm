; context_switch.asm - Context switching routines

global context_switch
global context_switch_first

; context_switch: Switch from one task to another
; Parameters: [esp+4] = uint32_t **old_esp, [esp+8] = uint32_t *new_esp
context_switch:
    ; Save current task context
    pushfd
    push eax
    push ecx
    push edx
    push ebx
    push esp
    push ebp
    push esi
    push edi
    
    ; Save ESP to old task (parameters at ESP+40, ESP+44 after 9 pushes)
    mov eax, [esp + 40]
    mov [eax], esp
    
    ; Load new task ESP
    mov esp, [esp + 44]
    
    ; Restore new task context
    pop edi
    pop esi
    pop ebp
    add esp, 4
    pop ebx
    pop edx
    pop ecx
    pop eax
    popfd
    
    ret

; context_switch_first: Switch to a task for the first time
; Parameter: [esp+4] = uint32_t *new_esp
context_switch_first:
    mov esp, [esp + 4]
    
    pop edi
    pop esi
    pop ebp
    add esp, 4
    pop ebx
    pop edx
    pop ecx
    pop eax
    
    ; Check if user task (CS = 0x1B on stack)
    cmp dword [esp], 0x1B
    je .user_task
    
    ; Kernel task
    popfd
    ret
    
.user_task:
    ; User task - use IRET
    add esp, 4
    iret

; Alternative explicit versions
global context_switch_first_kernel
global context_switch_first_user

context_switch_first_kernel:
    mov esp, [esp + 4]
    pop edi
    pop esi
    pop ebp
    add esp, 4
    pop ebx
    pop edx
    pop ecx
    pop eax
    popfd
    ret

context_switch_first_user:
    mov esp, [esp + 4]
    pop edi
    pop esi
    pop ebp
    add esp, 4
    pop ebx
    pop edx
    pop ecx
    pop eax
    add esp, 4
    iret