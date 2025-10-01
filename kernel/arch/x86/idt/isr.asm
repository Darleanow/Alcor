[bits 32]

extern isr0_handler
global isr0

isr0:
	cli
	push byte 0; err_code (division n'en génère pas)
	push byte 0; int_no (0)

	pusha ; Sauvegarde tous les registres

	push ds; Sauvegarde segment
	mov  ax, 0x10; Charge segment kernel
	mov  ds, ax
	mov  es, ax
	mov  fs, ax
	mov  gs, ax

	push esp; Passe pointeur vers interrupt_frame_t
	call isr0_handler
	add  esp, 4; Nettoie l'argument

	pop  ds; Restaure segment
	popa ; Restaure registres
	add  esp, 8; Nettoie err_code et int_no
	sti
	iret

isr13:

