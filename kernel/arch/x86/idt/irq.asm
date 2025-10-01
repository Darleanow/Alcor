[bits 32]

extern irq_handler

global irq0, irq1, irq2, irq3, irq4, irq5, irq6, irq7
global irq8, irq9, irq10, irq11, irq12, irq13, irq14, irq15

irq0:
	cli
	push byte 0
	push byte 32
	jmp  irq_common

irq1:
	cli
	push byte 0
	push byte 33
	jmp  irq_common

irq2:
	cli
	push byte 0
	push byte 34
	jmp  irq_common

irq3:
	cli
	push byte 0
	push byte 35
	jmp  irq_common

irq4:
	cli
	push byte 0
	push byte 36
	jmp  irq_common

irq5:
	cli
	push byte 0
	push byte 37
	jmp  irq_common

irq6:
	cli
	push byte 0
	push byte 38
	jmp  irq_common

irq7:
	cli
	push byte 0
	push byte 39
	jmp  irq_common

irq8:
	cli
	push byte 0
	push byte 40
	jmp  irq_common

irq9:
	cli
	push byte 0
	push byte 41
	jmp  irq_common

irq10:
	cli
	push byte 0
	push byte 42
	jmp  irq_common

irq11:
	cli
	push byte 0
	push byte 43
	jmp  irq_common

irq12:
	cli
	push byte 0
	push byte 44
	jmp  irq_common

irq13:
	cli
	push byte 0
	push byte 45
	jmp  irq_common

irq14:
	cli
	push byte 0
	push byte 46
	jmp  irq_common

irq15:
	cli
	push byte 0
	push byte 47
	jmp  irq_common

irq_common:
	pusha

	push ds
	mov  ax, 0x10
	mov  ds, ax
	mov  es, ax
	mov  fs, ax
	mov  gs, ax

	push esp
	call irq_handler
	add  esp, 4

	pop ds
	popa
	add esp, 8
	iret
