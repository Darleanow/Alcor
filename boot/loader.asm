[bits 16]
[org  0x7E00]

BOOT_INFO_ADDR equ 0x8000

start_loader:
	cli
	xor ax, ax
	mov ds, ax
	mov es, ax
	mov ss, ax
	mov sp, 0x9000

	mov  si, loading_msg
	call print_string

	;   Charger le kernel AVANT E820
	mov ax, 0x1000
	mov es, ax
	xor bx, bx
	mov ah, 0x02
	mov al, 30
	mov ch, 0
	mov cl, 3
	mov dh, 0
	int 0x13
	jc  disk_error

	mov  si, ok_msg
	call print_string

	;    Maintenant essayer E820 (non-critique)
	call detect_memory_e820
	jnc  .e820_ok

	;   E820 a échoué - mettre un count de 0
	mov word [BOOT_INFO_ADDR], 0
	jmp .continue

.e820_ok:
	mov  si, mem_ok_msg
	call print_string

.continue:
	;   A20
	in  al, 0x92
	or  al, 2
	out 0x92, al

	lgdt [gdt_descriptor]

	mov eax, cr0
	or  eax, 1
	mov cr0, eax

	jmp 0x08:protected_mode

detect_memory_e820:
	push es
	push di

	xor ax, ax
	mov es, ax
	mov di, BOOT_INFO_ADDR + 4
	xor ebx, ebx
	xor bp, bp
	mov edx, 0x534D4150

.loop:
	mov eax, 0xE820
	mov ecx, 24
	int 0x15
	jc  .failed

	cmp eax, 0x534D4150
	jne .failed

	jcxz .skip

	inc bp
	add di, 24

	cmp bp, 32
	jge .done

.skip:
	test ebx, ebx
	jnz  .loop

.done:
	mov [BOOT_INFO_ADDR], bp
	pop di
	pop es
	clc
	ret

.failed:
	xor bp, bp
	mov [BOOT_INFO_ADDR], bp
	pop di
	pop es
	stc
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

	mov ebx, BOOT_INFO_ADDR
	jmp 0x10000

[bits 16]

print_string:
	pusha

.loop:
	lodsb
	or  al, al
	jz  .done
	mov ah, 0x0E
	mov bx, 0x0007
	int 0x10
	jmp .loop

.done:
	popa
	ret

disk_error:
	mov  si, err_msg
	call print_string
	cli
	hlt

	loading_msg db "Loading kernel...", 13, 10, 0
	ok_msg db "OK!", 13, 10, 0
	mem_ok_msg db "E820 OK!", 13, 10, 0
	err_msg db "Disk error!", 13, 10, 0

	align 8

gdt_start:
	dq 0x0000000000000000
	dw 0xFFFF, 0x0000
	db 0x00, 10011010b, 11001111b, 0x00
	dw 0xFFFF, 0x0000
	db 0x00, 10010010b, 11001111b, 0x00

gdt_end:

gdt_descriptor:
	dw gdt_end - gdt_start - 1
	dd gdt_start

	times 512-($-$$) db 0
