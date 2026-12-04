| First code of the loaded image: the boot block jumps here.
	.section .start,"ax"
	.globl _start
_start:
	lea	stack_top,%sp
	jsr	main
1:	bra.s	1b
	.bss
	.balign 4
	.space 4096
stack_top:
