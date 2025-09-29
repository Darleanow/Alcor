	[bits 16]
	ORG   0x7C00

.initialize:
	mov ax, 0
	mov es, ax

	mov si, hello
	mov sp, 0x7C00

.print_char:
	lodsb
	or al, al
	jz .read_loader

	mov ah, 0x0E
	mov bh, 0
	mov bl, 0x07

	int 0x10

	jmp .print_char

.read_loader:
	mov bx, 0x7E00
	mov ah, 0x02
	mov al, 0x01
	mov ch, 0x00
	mov cl, 0x02
	mov dh, 0x00
	mov dl, 0x80

	int 0x13
	jc  .disk_error

	jmp 0x0000:0x7E00

.disk_error:
	mov si, error_msg

.print_error:
	lodsb
	or al, al
	jz .done

	mov ah, 0x0E
	mov bl, 0x0C
	int 0x10
	jmp .print_error

.done:
	hlt
	jmp .done

hello db "Hello, World", 0
error_msg db "Error: Failed to read sector (Loader: 0x7E00).", 0

times 510-($-$$) db 0
dw    0xAA55
