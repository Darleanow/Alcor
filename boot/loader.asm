[bits 16]
[org  0x7E00]

start_loader:
	cli
	xor ax, ax
	mov ds, ax
	mov ss, ax
	mov sp, 0x9000

	;    Message pour debug
	mov  si, loading_msg
	call print_string

	;   Charger le kernel à 0x10000
	mov ax, 0x1000
	mov es, ax
	xor bx, bx

	mov ah, 0x02
	mov al, 10; 10 secteurs (5KB) - suffisant pour votre kernel de 2605 octets
	mov ch, 0
	mov cl, 3; Secteur 3
	mov dh, 0
	;   Ne pas toucher DL
	int 0x13
	jc  disk_error

	;    Message succès
	mov  si, ok_msg
	call print_string

	;   Activer A20
	in  al, 0x92
	or  al, 2
	out 0x92, al

	;    Charger GDT
	lgdt [gdt_descriptor]

	;   Passer en mode protégé
	mov eax, cr0
	or  eax, 1
	mov cr0, eax

	jmp 0x08:protected_mode

[bits 32]

protected_mode:
	;   Configurer les segments
	mov ax, 0x10
	mov ds, ax
	mov es, ax
	mov fs, ax
	mov gs, ax
	mov ss, ax
	mov esp, 0x90000

	;   Sauter au point d'entrée du kernel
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
	jmp  $

loading_msg db "Loading kernel...", 13, 10, 0
ok_msg      db "OK!", 13, 10, 0
err_msg     db "Disk error!", 13, 10, 0

	;     GDT
	align 8

gdt_start:
	;  Null descriptor
	dq 0x0000000000000000

	;  Code segment (base=0, limit=4GB)
	dw 0xFFFF; Limit low
	dw 0x0000; Base low
	db 0x00; Base middle
	db 10011010b; Access
	db 11001111b; Granularity
	db 0x00; Base high

	;  Data segment (base=0, limit=4GB)
	dw 0xFFFF; Limit low
	dw 0x0000; Base low
	db 0x00; Base middle
	db 10010010b; Access
	db 11001111b; Granularity
	db 0x00; Base high

gdt_end:

gdt_descriptor:
	dw gdt_end - gdt_start - 1
	dd gdt_start

	times 512-($-$$) db 0
