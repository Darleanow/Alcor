[bits 32]

extern exception_handler

global isr0, isr6, isr8, isr13, isr14

isr0:
	cli
	push byte 0; Dummy error code
	push byte 0
	jmp  isr_common

isr6:
	cli
	push byte 0
	push byte 6
	jmp  isr_common

isr8:
	cli
	push byte 8
	jmp  isr_common

isr13:
	cli
	push byte 13
	jmp  isr_common

isr14:
	cli
	push byte 14
	jmp  isr_common

isr_common:
	pusha

	push ds
	mov  ax, 0x10
	mov  ds, ax
	mov  es, ax
	mov  fs, ax
	mov  gs, ax

	push esp
	call exception_handler
	add  esp, 4

	pop ds
	popa
	add esp, 8
	iret
