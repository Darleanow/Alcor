[bits 16]
[org  0x7C00]

start:
	;   Setup segments
	xor ax, ax
	mov ds, ax
	mov es, ax
	mov ss, ax
	mov sp, 0x7C00

	;   Print boot message
	mov si, msg

.print:
	lodsb
	or  al, al
	jz  .load
	mov ah, 0x0E
	int 0x10
	jmp .print

.load:
	;   Load loader at 0x7E00
	mov bx, 0x7E00
	mov ah, 0x02
	mov al, 0x01
	mov ch, 0x00
	mov cl, 0x02
	mov dh, 0x00
	;   DL already contains boot drive from BIOS
	int 0x13
	jc  .error

	;   Jump to loader
	jmp 0x0000:0x7E00

.error:
	mov si, err

.eprint:
	lodsb
	or  al, al
	jz  .halt
	mov ah, 0x0E
	int 0x10
	jmp .eprint

.halt:
	hlt
	jmp .halt

msg db "Booting...", 13, 10, 0
err db "Disk Error", 0

times 510-($-$$) db 0
dw    0xAA55
