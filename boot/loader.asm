	[bits 16]
	ORG   0x7E00

.initialize:
	mov si, hello

.print_char:
	lodsb
	or al, al
	jz .done

	mov ah, 0x0E
	mov bh, 0
	mov bl, 0x07

	int 0x10

	jmp .print_char

.done:
	hlt
	jmp .done

hello db "Hello From Loader !", 0

times 512-($-$$) db 0
