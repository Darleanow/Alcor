[bits 32]

extern kmain

global _start

_start:
	mov esp, 0x90000

	push ebx
	call kmain
	add  esp, 4

	cli

.hang:
	hlt
	jmp .hang
